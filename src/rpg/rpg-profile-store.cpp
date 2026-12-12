#include "rpg/rpg-profile-store.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <exception>
#include <limits>
#include <system_error>
#include <utility>

#include <windows.h>
#include <nlohmann/json.hpp>

#include "worldproject/world-project-store.h"

namespace {
using json = nlohmann::json;
constexpr int kSchemaVersion = 1;
constexpr int64_t kMaxTestValue = 9000000000000000LL;
constexpr size_t kMaxItems = 512;
constexpr size_t kMaxIdLength = 64;

bool safeId(const std::string& id)
{
    if (id.empty() || id.size() > kMaxIdLength) return false;
    for (const unsigned char c : id) {
        if (!(std::isalnum(c) || c == '_' || c == '-' || c == '.')) return false;
    }
    return id != "." && id != "..";
}

std::filesystem::path profilePath(const std::string& world, const std::string& player)
{
    const std::string project = MimitaWorldProject::WorldProjectStore::validProjectId(world)
        ? world : "offline";
    return std::filesystem::path(MimitaWorldProject::WorldProjectStore::instance().root()) /
           project / "profiles" / (player + ".json");
}

// Server-accepted namespace: same world-project root, disjoint directory so
// an editable local test profile can never silently replace accepted state.
std::filesystem::path acceptedProfilePathFor(const std::string& world,
                                             const std::string& accountKey)
{
    const std::string project = MimitaWorldProject::WorldProjectStore::validProjectId(world)
        ? world : "offline";
    return std::filesystem::path(MimitaWorldProject::WorldProjectStore::instance().root()) /
           project / "profiles-server" / (accountKey + ".json");
}

json toJson(const RpgProfileState& state)
{
    json items = json::object();
    for (const auto& [id, quantity] : state.items) items[id] = quantity;
    return json{{"schema_version", kSchemaVersion},
                {"revision", state.revision},
                {"gold", state.gold},
                {"xp", state.xp},
                {"playtime_ticks", state.playtimeTicks},
                {"items", std::move(items)}};
}

bool fromJson(const json& value, RpgProfileState& out, std::string& error)
{
    if (!value.is_object() || value.value("schema_version", 0) != kSchemaVersion) {
        error = "unsupported or malformed profile schema";
        return false;
    }
    if (!value.contains("gold") || !value["gold"].is_number_integer() ||
        !value.contains("xp") || !value["xp"].is_number_integer() ||
        !value.contains("items") || !value["items"].is_object() ||
        (value.contains("playtime_ticks") && !value["playtime_ticks"].is_number_integer())) {
        error = "profile fields have invalid types";
        return false;
    }
    out.revision = value.value("revision", uint64_t{0});
    out.gold = value["gold"].get<int64_t>();
    out.xp = value["xp"].get<int64_t>();
    out.playtimeTicks = value.value("playtime_ticks", int64_t{0});
    if (out.gold < 0 || out.gold > kMaxTestValue || out.xp < 0 || out.xp > kMaxTestValue ||
        out.playtimeTicks < 0 || out.playtimeTicks > kMaxTestValue) {
        error = "gold, XP or playtime is outside the supported test range";
        return false;
    }
    const auto& items = value["items"];
    if (items.size() > kMaxItems) {
        error = "profile contains too many item definitions";
        return false;
    }
    for (auto it = items.begin(); it != items.end(); ++it) {
        if (!safeId(it.key()) || !it.value().is_number_integer()) {
            error = "profile item ID or quantity is invalid";
            return false;
        }
        const int64_t quantity = it.value().get<int64_t>();
        if (quantity < 0 || quantity > kMaxTestValue) {
            error = "item quantity is outside the supported test range";
            return false;
        }
        if (quantity > 0) out.items.emplace(it.key(), quantity);
    }
    return true;
}

bool saveAtomic(const std::string& pathText, const RpgProfileState& state, std::string& error)
{
    const std::filesystem::path path(pathText);
    const std::filesystem::path temporary = path.wstring() + L".tmp";
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    if (ec) { error = "cannot create profile directory: " + ec.message(); return false; }
    {
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        if (!output) { error = "cannot open temporary profile file"; return false; }
        output << toJson(state).dump(2) << '\n';
        output.flush();
        if (!output.good()) { error = "profile write failed"; return false; }
    }
    if (!MoveFileExW(temporary.c_str(), path.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        error = "atomic profile replacement failed (Windows error " +
                std::to_string(GetLastError()) + ")";
        return false;
    }
    return true;
}

bool loadProfile(const std::string& pathText, RpgProfileState& state, std::string& error)
{
    std::error_code sizeError;
    const uintmax_t fileSize = std::filesystem::file_size(pathText, sizeError);
    if (!sizeError && fileSize > 256 * 1024) {
        error = "profile file exceeds 256 KiB limit";
        return false;
    }
    std::ifstream input(pathText, std::ios::binary);
    if (!input) { error = "profile file not found"; return false; }
    try {
        json root;
        input >> root;
        if (!fromJson(root, state, error)) return false;
        return true;
    } catch (const std::exception& exception) {
        error = std::string("profile parse failed: ") + exception.what();
        return false;
    }
}
}

RpgProfileStore& RpgProfileStore::instance()
{
    static RpgProfileStore store;
    return store;
}

RpgProfileStore::RpgProfileStore() : worker_([this] { workerLoop(); }) {}

RpgProfileStore::~RpgProfileStore()
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_ = true;
    }
    wake_.notify_one();
    if (worker_.joinable()) worker_.join();
}

void RpgProfileStore::setScope(const std::string& worldId, const std::string& playerId)
{
    std::lock_guard<std::mutex> lock(mutex_);
    const std::string nextWorld = safeId(worldId) ? worldId : "offline";
    const std::string nextPlayer = safeId(playerId) ? playerId : "local-player";
    if (nextWorld != worldId_ || nextPlayer != playerId_) state_ = RpgProfileState{};
    worldId_ = nextWorld;
    playerId_ = nextPlayer;
}

std::string RpgProfileStore::scopePath() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return profilePath(worldId_, playerId_).string();
}

std::string RpgProfileStore::acceptedAccountKey(uint32_t accountId,
                                                const std::string& playerName)
{
    if (accountId > 0) return "account-" + std::to_string(accountId);
    std::string key;
    key.reserve(playerName.size());
    for (const unsigned char c : playerName) {
        const bool usable = std::isalnum(c) || c == '_' || c == '-';
        key.push_back(usable ? static_cast<char>(c) : '_');
        if (key.size() >= kMaxIdLength) break;
    }
    if (key.empty() || key == "." || key == "..") return {};
    return key;
}

std::string RpgProfileStore::acceptedProfilePath(const std::string& worldId,
                                                 const std::string& accountKey) const
{
    if (!safeId(accountKey)) return {};
    return acceptedProfilePathFor(worldId, accountKey).string();
}

RpgProfileState RpgProfileStore::snapshot() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return state_;
}

bool RpgProfileStore::ownsItem(const std::string& itemId) const
{
    if (itemId.empty()) return false;
    std::lock_guard<std::mutex> lock(mutex_);
    return state_.items.find(itemId) != state_.items.end();
}

bool RpgProfileStore::setGold(int64_t value)
{
    if (value < 0 || value > kMaxTestValue) return false;
    std::lock_guard<std::mutex> lock(mutex_);
    state_.gold = value;
    ++state_.revision;
    return true;
}

bool RpgProfileStore::setXp(int64_t value)
{
    if (value < 0 || value > kMaxTestValue) return false;
    std::lock_guard<std::mutex> lock(mutex_);
    state_.xp = value;
    ++state_.revision;
    return true;
}

bool RpgProfileStore::addGold(int64_t delta)
{
    if (delta <= 0) return false;
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_.gold > kMaxTestValue - delta) return false;
    state_.gold += delta;
    ++state_.revision;
    return true;
}

bool RpgProfileStore::addXp(int64_t delta)
{
    if (delta <= 0) return false;
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_.xp > kMaxTestValue - delta) return false;
    state_.xp += delta;
    ++state_.revision;
    return true;
}

bool RpgProfileStore::setPlaytime(int64_t value)
{
    if (value < 0 || value > kMaxTestValue) return false;
    std::lock_guard<std::mutex> lock(mutex_);
    state_.playtimeTicks = value;
    ++state_.revision;
    return true;
}

bool RpgProfileStore::setItem(const std::string& itemId, int64_t quantity)
{
    if (!safeId(itemId) || quantity < 0 || quantity > kMaxTestValue) return false;
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_.items.find(itemId) == state_.items.end() && quantity > 0 && state_.items.size() >= kMaxItems) return false;
    if (quantity == 0) state_.items.erase(itemId);
    else state_.items[itemId] = quantity;
    ++state_.revision;
    return true;
}

bool RpgProfileStore::applyCurrentProfileSnapshot(const RpgProfileState& profile)
{
    if (profile.gold < 0 || profile.gold > kMaxTestValue ||
        profile.xp < 0 || profile.xp > kMaxTestValue ||
        profile.playtimeTicks < 0 || profile.playtimeTicks > kMaxTestValue ||
        profile.items.size() > kMaxItems)
        return false;
    for (const auto& [id, quantity] : profile.items) {
        if (!safeId(id) || quantity <= 0 || quantity > kMaxTestValue)
            return false;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    if (profile.revision < state_.revision)
        return false;
    if (profile.revision == state_.revision) {
        return profile.gold == state_.gold && profile.xp == state_.xp &&
               profile.playtimeTicks == state_.playtimeTicks &&
               profile.items == state_.items;
    }
    state_ = profile;
    return true;
}

bool RpgProfileStore::storeSessionProfile(const std::string& worldId,
                                          uint32_t playerId,
                                          const RpgProfileState& profile)
{
    if (playerId == 0 || profile.gold < 0 || profile.gold > kMaxTestValue ||
        profile.xp < 0 || profile.xp > kMaxTestValue ||
        profile.playtimeTicks < 0 || profile.playtimeTicks > kMaxTestValue ||
        profile.items.size() > kMaxItems)
        return false;
    for (const auto& [id, quantity] : profile.items) {
        if (!safeId(id) || quantity <= 0 || quantity > kMaxTestValue)
            return false;
    }

    const std::string world = safeId(worldId) ? worldId : "offline";
    std::lock_guard<std::mutex> lock(mutex_);
    auto& roster = sessionProfiles_[world];
    const auto current = roster.find(playerId);
    if (current != roster.end()) {
        if (profile.revision < current->second.revision)
            return false;
        if (profile.revision == current->second.revision) {
            const RpgProfileState& prior = current->second;
            return prior.gold == profile.gold && prior.xp == profile.xp &&
                   prior.playtimeTicks == profile.playtimeTicks &&
                   prior.items == profile.items;
        }
    }
    roster[playerId] = profile;
    return true;
}

uint32_t RpgProfileStore::sessionProfileRevision(const std::string& worldId,
                                                 uint32_t playerId) const
{
    if (playerId == 0) return 0;
    const std::string world = safeId(worldId) ? worldId : "offline";
    std::lock_guard<std::mutex> lock(mutex_);
    const auto found = sessionProfiles_.find(world);
    if (found == sessionProfiles_.end()) return 0;
    const auto player = found->second.find(playerId);
    if (player == found->second.end()) return 0;
    return player->second.revision;
}

std::vector<std::pair<uint32_t, RpgProfileState>>
RpgProfileStore::sessionProfiles(const std::string& worldId) const
{
    const std::string world = safeId(worldId) ? worldId : "offline";
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::pair<uint32_t, RpgProfileState>> result;
    const auto found = sessionProfiles_.find(world);
    if (found == sessionProfiles_.end())
        return result;
    result.reserve(found->second.size());
    for (const auto& entry : found->second)
        result.push_back(entry);
    std::sort(result.begin(), result.end(),
              [](const auto& a, const auto& b) { return a.first < b.first; });
    return result;
}

bool RpgProfileStore::sessionProfileOwnsItem(const std::string& worldId,
                                             uint32_t playerId,
                                             const std::string& itemId) const
{
    if (playerId == 0 || itemId.empty()) return false;
    const std::string world = safeId(worldId) ? worldId : "offline";
    std::lock_guard<std::mutex> lock(mutex_);
    const auto found = sessionProfiles_.find(world);
    if (found == sessionProfiles_.end()) return false;
    const auto player = found->second.find(playerId);
    if (player == found->second.end()) return false;
    return player->second.items.find(itemId) != player->second.items.end();
}

bool RpgProfileStore::purchaseSessionProfile(
    const std::string& worldId, uint32_t playerId, const std::string& offerId,
    int64_t cost, const std::string& itemId, uint32_t requestId,
    RpgShopDecision& out)
{
    if (playerId == 0 || offerId.empty() || !safeId(itemId) || cost < 0 ||
        cost > kMaxTestValue || requestId == 0)
        return false;
    const std::string world = safeId(worldId) ? worldId : "offline";
    const std::string key = world + "|" + std::to_string(playerId) + "|" +
        std::to_string(requestId);
    std::lock_guard<std::mutex> lock(mutex_);

    // Idempotency: a replay returns the stored decision and charges nothing.
    const auto cached = shopDecisions_.find(key);
    if (cached != shopDecisions_.end())
    {
        out = cached->second;
        out.replayed = true;
        return true;
    }

    auto& profiles = sessionProfiles_[world];
    auto player = profiles.find(playerId);
    RpgShopDecision decision;
    decision.offerId = offerId;
    decision.itemId = itemId;
    decision.cost = cost;
    if (player == profiles.end())
    {
        decision.reason = "profile not loaded";
    }
    else
    {
        RpgProfileState& profile = player->second;
        decision.profile = profile;
        const auto owned = profile.items.find(itemId);
        if (owned != profile.items.end() && owned->second > 0)
        {
            decision.reason = "already owned";
        }
        else if (profile.gold < cost)
        {
            decision.reason = "insufficient gold";
        }
        else if (profile.items.size() >= kMaxItems &&
                 owned == profile.items.end())
        {
            decision.reason = "inventory full";
        }
        else
        {
            profile.gold -= cost;
            profile.items[itemId] = 1;
            ++profile.revision;
            decision.applied = true;
            decision.profile = profile;
        }
    }

    shopDecisions_[key] = decision;
    shopDecisionOrder_.push_back(key);
    while (shopDecisionOrder_.size() > 256)
    {
        shopDecisions_.erase(shopDecisionOrder_.front());
        shopDecisionOrder_.pop_front();
    }
    out = decision;
    return true;
}

bool RpgProfileStore::removeSessionItem(const std::string& worldId,
                                        uint32_t playerId,
                                        const std::string& itemId,
                                        RpgProfileState& out,
                                        std::string& reason)
{
    if (playerId == 0 || !safeId(itemId)) return false;
    const std::string world = safeId(worldId) ? worldId : "offline";
    std::lock_guard<std::mutex> lock(mutex_);
    auto& profiles = sessionProfiles_[world];
    const auto player = profiles.find(playerId);
    if (player == profiles.end()) { reason = "profile not loaded"; return false; }
    RpgProfileState& profile = player->second;
    const auto item = profile.items.find(itemId);
    if (item == profile.items.end() || item->second <= 0) {
        reason = "not owned";
        return false;
    }
    if (--item->second <= 0) profile.items.erase(item);
    ++profile.revision;
    out = profile;
    reason.clear();
    return true;
}

bool RpgProfileStore::addSessionItem(const std::string& worldId,
                                     uint32_t playerId,
                                     const std::string& itemId,
                                     RpgProfileState& out,
                                     std::string& reason)
{
    if (playerId == 0 || !safeId(itemId)) return false;
    const std::string world = safeId(worldId) ? worldId : "offline";
    std::lock_guard<std::mutex> lock(mutex_);
    auto& profiles = sessionProfiles_[world];
    const auto player = profiles.find(playerId);
    if (player == profiles.end()) { reason = "profile not loaded"; return false; }
    RpgProfileState& profile = player->second;
    const auto item = profile.items.find(itemId);
    if (item == profile.items.end() && profile.items.size() >= kMaxItems) {
        reason = "inventory full";
        return false;
    }
    profile.items[itemId] += 1;
    ++profile.revision;
    out = profile;
    reason.clear();
    return true;
}

bool RpgProfileStore::applyServerPurchase(int64_t goldAfter, int64_t xpAfter,
                                          uint32_t revision,
                                          const std::string& itemId)
{
    if (goldAfter < 0 || xpAfter < 0 || revision == 0 || !safeId(itemId))
        return false;
    std::lock_guard<std::mutex> lock(mutex_);
    if (revision <= state_.revision) return false;
    state_.gold = std::min<int64_t>(goldAfter, kMaxTestValue);
    state_.xp = std::min<int64_t>(xpAfter, kMaxTestValue);
    state_.items[itemId] = 1;
    state_.revision = revision;
    return true;
}

void RpgProfileStore::removeSessionProfile(const std::string& worldId,
                                           uint32_t playerId)
{
    if (playerId == 0)
        return;
    const std::string world = safeId(worldId) ? worldId : "offline";
    std::lock_guard<std::mutex> lock(mutex_);
    const auto found = sessionProfiles_.find(world);
    if (found == sessionProfiles_.end())
        return;
    found->second.erase(playerId);
    if (found->second.empty())
        sessionProfiles_.erase(found);
}

void RpgProfileStore::clearSessionProfiles(const std::string& worldId)
{
    const std::string world = safeId(worldId) ? worldId : "offline";
    std::lock_guard<std::mutex> lock(mutex_);
    sessionProfiles_.erase(world);
}

bool RpgProfileStore::worldProfileSharingEnabled(const std::string& worldId) const
{
    const std::string world = safeId(worldId) ? worldId : "offline";
    std::lock_guard<std::mutex> lock(mutex_);
    const auto found = worldProfileSharing_.find(world);
    return found != worldProfileSharing_.end() && found->second;
}

void RpgProfileStore::setWorldProfileSharingEnabled(const std::string& worldId,
                                                    bool enabled)
{
    const std::string world = safeId(worldId) ? worldId : "offline";
    std::lock_guard<std::mutex> lock(mutex_);
    worldProfileSharing_[world] = enabled;
    if (!enabled)
        sessionProfiles_.erase(world);
}

uint64_t RpgProfileStore::enqueueSessionSave(const std::string& worldId,
                                             uint32_t playerId,
                                             const std::string& accountKey)
{
    const std::string world = safeId(worldId) ? worldId : "offline";
    if (playerId == 0 || !safeId(accountKey)) return 0;
    std::lock_guard<std::mutex> lock(mutex_);
    if (queue_.size() + completed_.size() + sessionCompleted_.size() +
            (active_ ? 1u : 0u) >= 256)
        return 0;
    const auto found = sessionProfiles_.find(world);
    if (found == sessionProfiles_.end()) return 0;
    const auto player = found->second.find(playerId);
    if (player == found->second.end()) return 0;
    const uint64_t id = nextOperationId_++;
    queue_.push_back({OperationKind::Save, id, player->second.revision,
                      acceptedProfilePathFor(world, accountKey).string(),
                      player->second, true, playerId, world});
    wake_.notify_one();
    return id;
}

uint64_t RpgProfileStore::enqueueSessionLoad(const std::string& worldId,
                                             uint32_t playerId,
                                             const std::string& accountKey)
{
    const std::string world = safeId(worldId) ? worldId : "offline";
    if (playerId == 0 || !safeId(accountKey)) return 0;
    std::lock_guard<std::mutex> lock(mutex_);
    if (queue_.size() + completed_.size() + sessionCompleted_.size() +
            (active_ ? 1u : 0u) >= 256)
        return 0;
    uint64_t currentRevision = 0;
    const auto found = sessionProfiles_.find(world);
    if (found != sessionProfiles_.end()) {
        const auto player = found->second.find(playerId);
        if (player != found->second.end()) currentRevision = player->second.revision;
    }
    const uint64_t id = nextOperationId_++;
    queue_.push_back({OperationKind::Load, id, currentRevision,
                      acceptedProfilePathFor(world, accountKey).string(), {},
                      true, playerId, world});
    wake_.notify_one();
    return id;
}

std::deque<RpgProfileOperationResult> RpgProfileStore::takeSessionResults()
{
    std::lock_guard<std::mutex> lock(mutex_);
    std::deque<RpgProfileOperationResult> results;
    while (!sessionCompleted_.empty()) {
        results.push_back(std::move(sessionCompleted_.front().result));
        sessionCompleted_.pop_front();
    }
    return results;
}

uint64_t RpgProfileStore::enqueueSave()
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (queue_.size() + completed_.size() + (active_ ? 1u : 0u) >= 256) return 0;
    const uint64_t id = nextOperationId_++;
    queue_.push_back({OperationKind::Save, id, state_.revision,
                      profilePath(worldId_, playerId_).string(), state_});
    wake_.notify_one();
    return id;
}

uint64_t RpgProfileStore::enqueueLoad()
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (queue_.size() + completed_.size() + (active_ ? 1u : 0u) >= 256) return 0;
    const uint64_t id = nextOperationId_++;
    queue_.push_back({OperationKind::Load, id, state_.revision,
                      profilePath(worldId_, playerId_).string(), {}});
    wake_.notify_one();
    return id;
}

uint64_t RpgProfileStore::enqueueLoadOrSeed(const RpgProfileState& starter)
{
    if (starter.gold < 0 || starter.gold > kMaxTestValue ||
        starter.xp < 0 || starter.xp > kMaxTestValue ||
        starter.playtimeTicks < 0 || starter.playtimeTicks > kMaxTestValue ||
        starter.items.size() > kMaxItems)
        return 0;
    for (const auto& [id, quantity] : starter.items) {
        if (!safeId(id) || quantity <= 0 || quantity > kMaxTestValue) return 0;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    if (queue_.size() + completed_.size() + (active_ ? 1u : 0u) >= 256) return 0;
    const std::string path = profilePath(worldId_, playerId_).string();
    std::error_code existsError;
    const bool exists = std::filesystem::exists(path, existsError);
    const bool fresh = state_.revision == 0 && state_.gold == 0 &&
                       state_.xp == 0 && state_.playtimeTicks == 0 &&
                       state_.items.empty();
    if (!exists && !existsError && fresh) {
        state_ = starter;
        state_.revision = 1;
        const uint64_t id = nextOperationId_++;
        queue_.push_back({OperationKind::Save, id, state_.revision, path, state_});
        wake_.notify_one();
        return id;
    }

    const uint64_t id = nextOperationId_++;
    queue_.push_back({OperationKind::Load, id, state_.revision, path, {}});
    wake_.notify_one();
    return id;
}

std::deque<RpgProfileOperationResult> RpgProfileStore::takeResults()
{
    std::lock_guard<std::mutex> lock(mutex_);
    std::deque<RpgProfileOperationResult> results;
    while (!completed_.empty()) {
        results.push_back(std::move(completed_.front().result));
        completed_.pop_front();
    }
    return results;
}

std::size_t RpgProfileStore::pendingCount() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.size() + completed_.size() + sessionCompleted_.size() +
           (active_ ? 1u : 0u);
}

void RpgProfileStore::workerLoop()
{
    for (;;) {
        Operation operation;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            wake_.wait(lock, [this] { return stopping_ || !queue_.empty(); });
            if (stopping_ && queue_.empty()) return;
            operation = std::move(queue_.front());
            queue_.pop_front();
            active_ = true;
        }
        CompletedOperation completed;
        completed.result.operationId = operation.id;
        completed.result.revision = operation.revision;
        completed.result.path = operation.path;
        completed.result.action = operation.kind == OperationKind::Save ? "save" : "load";
        if (operation.kind == OperationKind::Save) {
            completed.result.success = saveAtomic(operation.path, operation.snapshot,
                                                  completed.result.message);
            if (completed.result.success) completed.result.message = "profile saved";
        } else {
            completed.result.success = loadProfile(operation.path, completed.loaded,
                                                   completed.result.message);
            if (completed.result.success) {
                // Apply the loaded profile on the worker thread so no render or
                // fixed-tick path has to poll the result queue. A local edit
                // made after the load was queued wins and supersedes the load.
                std::lock_guard<std::mutex> lock(mutex_);
                if (operation.sessionTarget) {
                    // Accepted namespace: apply to the bound session roster.
                    // A change committed after queueing supersedes the load;
                    // a missing entry (rejoin before any upload) is created
                    // from the accepted file. Revision always advances past
                    // both the queued and loaded revisions.
                    completed.result.playerId = operation.sessionPlayerId;
                    completed.result.worldId = operation.worldId;
                    auto& roster = sessionProfiles_[operation.worldId];
                    const auto current = roster.find(operation.sessionPlayerId);
                    const uint64_t currentRevision =
                        current == roster.end() ? 0 : current->second.revision;
                    if (current != roster.end() &&
                        currentRevision != operation.revision) {
                        completed.result.success = false;
                        completed.result.message =
                            "session load superseded by accepted changes";
                    } else {
                        const uint64_t baseRevision =
                            std::max(currentRevision, completed.loaded.revision);
                        if (baseRevision == std::numeric_limits<uint64_t>::max()) {
                            completed.result.success = false;
                            completed.result.message = "profile revision exhausted";
                        } else {
                            completed.loaded.revision = baseRevision + 1;
                            roster[operation.sessionPlayerId] = completed.loaded;
                            completed.result.applied = true;
                            completed.result.revision = completed.loaded.revision;
                        }
                    }
                } else {
                const std::string activePath = profilePath(worldId_, playerId_).string();
                if (state_.revision == operation.revision &&
                    operation.path == activePath) {
                    const uint64_t baseRevision = std::max(
                        state_.revision, completed.loaded.revision);
                    if (baseRevision == std::numeric_limits<uint64_t>::max()) {
                        completed.result.success = false;
                        completed.result.message = "profile revision exhausted";
                    } else {
                        completed.loaded.revision = baseRevision + 1;
                        state_ = std::move(completed.loaded);
                        completed.result.applied = true;
                        completed.result.revision = state_.revision;
                    }
                } else {
                    completed.result.success = false;
                    completed.result.message = "load superseded by local edits";
                }
                }
            }
        }
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (operation.sessionTarget) {
                completed.result.playerId = operation.sessionPlayerId;
                completed.result.worldId = operation.worldId;
                sessionCompleted_.push_back(std::move(completed));
            } else {
                completed_.push_back(std::move(completed));
            }
            active_ = false;
        }
    }
}
