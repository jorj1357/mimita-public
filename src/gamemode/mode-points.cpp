#include "gamemode/mode-points.h"

#include <cctype>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

#include <nlohmann/json.hpp>

#include "gamemode/deterministic-rng.h"
#include "utils/json-comments.h"

namespace MimitaGamemode {

namespace {

namespace fs = std::filesystem;
using json = nlohmann::json;

std::string stateRoot()
{
    if (const char* overrideRoot = std::getenv("MIMITA_MODE_STATE_ROOT"))
        if (overrideRoot && *overrideRoot)
            return overrideRoot;
    if (const char* local = std::getenv("LOCALAPPDATA"))
        if (local && *local)
            return (fs::path(local) / "Mimita" / "ServerState").string();
    if (const char* roaming = std::getenv("APPDATA"))
        if (roaming && *roaming)
            return (fs::path(roaming) / "Mimita" / "ServerState").string();
    if (const char* home = std::getenv("HOME"))
        if (home && *home)
            return (fs::path(home) / ".local" / "share" / "Mimita" /
                    "ServerState").string();
    return (fs::current_path() / "userdata" / "ServerState").string();
}

std::string utcNow()
{
    const auto now = std::chrono::system_clock::now();
    const std::time_t value = std::chrono::system_clock::to_time_t(now);
    std::tm utc{};
#if defined(_WIN32)
    gmtime_s(&utc, &value);
#else
    gmtime_r(&value, &utc);
#endif
    char buffer[32] = {};
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", &utc);
    return buffer;
}

} // namespace

std::string modePointPlayerIdentity(uint32_t accountId, const std::string& name)
{
    if (accountId != 0)
        return "acct-" + std::to_string(accountId);
    std::string normalized;
    normalized.reserve(name.size());
    for (char ch : name) {
        if (ch == ' ' || ch == '\t')
            normalized.push_back('_');
        else
            normalized.push_back((char)std::tolower((unsigned char)ch));
    }
    if (normalized.empty())
        normalized = "guest";
    std::ostringstream out;
    out << normalized << "#" << std::hex << std::setw(8) << std::setfill('0')
        << mixSeed(hashString(normalized), 0x9e3779b97f4a7c15ull);
    return out.str();
}

ModePointsLedger& ModePointsLedger::instance()
{
    static ModePointsLedger ledger;
    return ledger;
}

void ModePointsLedger::resetForReload()
{
    mLoaded = false;
    mModeId.clear();
    mServerId.clear();
    mPath.clear();
    mTotals.clear();
    mAwardIds.clear();
    mUnlocks.clear();
}

std::string ModePointsLedger::resolvePath() const
{
    return (fs::path(stateRoot()) / (mModeId + "-points.json")).string();
}

bool ModePointsLedger::configure(const std::string& modeId,
                                 const std::string& serverId,
                                 std::string& error)
{
    error.clear();
    if (modeId.empty() || serverId.empty()) {
        error = "mode id and server id are required";
        return false;
    }
    if (mLoaded && mModeId == modeId && mServerId == serverId)
        return true;

    mModeId = modeId;
    mServerId = serverId;
    mPath = resolvePath();
    mTotals.clear();
    mAwardIds.clear();
    mUnlocks.clear();

    std::error_code ec;
    fs::create_directories(fs::path(mPath).parent_path(), ec);

    if (fs::exists(mPath, ec)) {
        std::ifstream in(mPath);
        if (!in.is_open()) {
            error = "cannot open points ledger: " + mPath;
        } else {
            try {
                const json root = parseJsonConfig(in);
                const std::string storedMode = root.value("mode_id", std::string{});
                if (!storedMode.empty() && storedMode != mModeId)
                    throw std::runtime_error("ledger names another mode");
                if (root.contains("totals") && root["totals"].is_object()) {
                    for (auto it = root["totals"].begin(); it != root["totals"].end(); ++it)
                        if (it.value().is_number())
                            mTotals[it.key()] = it.value().get<uint32_t>();
                }
                if (root.contains("awarded") && root["awarded"].is_object())
                    for (auto it = root["awarded"].begin(); it != root["awarded"].end(); ++it)
                        mAwardIds.insert(it.key());
                if (root.contains("unlocks") && root["unlocks"].is_object()) {
                    for (auto it = root["unlocks"].begin(); it != root["unlocks"].end(); ++it) {
                        if (!it.value().is_array()) continue;
                        auto& tools = mUnlocks[it.key()];
                        for (const auto& tool : it.value())
                            if (tool.is_string())
                                tools.insert(tool.get<std::string>());
                    }
                }
            } catch (const std::exception& e) {
                // Corrupt ledger: keep the file for inspection and start clean.
                error = std::string("corrupt points ledger: ") + e.what();
                const std::string quarantine = mPath + ".corrupt-" +
                    std::to_string((uint64_t)std::chrono::duration_cast<std::chrono::seconds>(
                        std::chrono::system_clock::now().time_since_epoch()).count());
                std::error_code renameEc;
                fs::rename(mPath, quarantine, renameEc);
                mTotals.clear();
                mAwardIds.clear();
                mUnlocks.clear();
            }
        }
    }

    mLoaded = true;
    return error.empty();
}

uint32_t ModePointsLedger::total(const std::string& player) const
{
    const auto it = mTotals.find(player);
    return it == mTotals.end() ? 0 : it->second;
}

bool ModePointsLedger::hasAward(const std::string& awardId) const
{
    return mAwardIds.count(awardId) != 0;
}

bool ModePointsLedger::ownsTool(const std::string& player,
                                const std::string& toolId) const
{
    const auto it = mUnlocks.find(player);
    return it != mUnlocks.end() && it->second.count(toolId) != 0;
}

ModePointAward ModePointsLedger::award(const std::string& roundId,
                                       const std::string& player, int amount,
                                       const std::string& reason)
{
    ModePointAward out;
    if (!mLoaded) {
        out.error = "points ledger is not loaded";
        return out;
    }
    if (player.empty() || amount <= 0) {
        out.error = "player and positive amount are required";
        return out;
    }
    out.awardId = mServerId + ":" + mModeId + ":" + roundId + ":" + player;
    if (mAwardIds.count(out.awardId) != 0) {
        out.status = ModePointAwardStatus::Duplicate;
        out.total = total(player);
        return out;
    }

    mTotals[player] += (uint32_t)amount;
    mAwardIds.insert(out.awardId);
    out.total = mTotals[player];

    std::string saveError;
    if (!save(saveError)) {
        // Keep the in-memory award; surface the persistence failure.
        out.status = ModePointAwardStatus::Failed;
        out.error = saveError;
        return out;
    }
    out.status = ModePointAwardStatus::Accepted;
    return out;
}

ToolUnlock ModePointsLedger::unlockTool(const std::string& player,
                                        const std::string& toolId,
                                        int requiredPoints)
{
    ToolUnlock out;
    out.toolId = toolId;
    if (!mLoaded) {
        out.error = "points ledger is not loaded";
        return out;
    }
    if (player.empty() || toolId.empty()) {
        out.status = ToolUnlockStatus::InvalidTool;
        out.error = "player and tool id are required";
        return out;
    }
    out.total = total(player);
    if (ownsTool(player, toolId)) {
        out.status = ToolUnlockStatus::AlreadyOwned;
        return out;
    }
    if (requiredPoints > 0 && out.total < (uint32_t)requiredPoints) {
        out.status = ToolUnlockStatus::InsufficientPoints;
        return out;
    }

    mUnlocks[player].insert(toolId);
    std::string saveError;
    if (!save(saveError)) {
        out.status = ToolUnlockStatus::Failed;
        out.error = saveError;
        return out;
    }
    out.status = ToolUnlockStatus::Accepted;
    return out;
}

bool ModePointsLedger::save(std::string& error)
{
    error.clear();
    if (mPath.empty()) {
        error = "points ledger path is empty";
        return false;
    }

    json root;
    root["schema_version"] = 1;
    root["mode_id"] = mModeId;
    root["server_id"] = mServerId;
    root["updated_utc"] = utcNow();
    root["totals"] = json::object();
    for (const auto& kv : mTotals)
        root["totals"][kv.first] = kv.second;
    root["awarded"] = json::object();
    for (const auto& id : mAwardIds)
        root["awarded"][id] = true;
    root["unlocks"] = json::object();
    for (const auto& kv : mUnlocks) {
        json tools = json::array();
        for (const auto& tool : kv.second)
            tools.push_back(tool);
        root["unlocks"][kv.first] = std::move(tools);
    }

    const std::string tmp = mPath + ".tmp";
    {
        std::ofstream out(tmp, std::ios::trunc);
        if (!out.is_open()) {
            error = "cannot open points temp file: " + tmp;
            return false;
        }
        out << root.dump(2) << "\n";
        if (!out.good()) {
            error = "points temp write failed: " + tmp;
            return false;
        }
    }

    std::error_code ec;
    fs::copy_file(tmp, mPath, fs::copy_options::overwrite_existing, ec);
    fs::remove(tmp, ec);
    if (ec) {
        error = "points publish failed: " + mPath + ": " + ec.message();
        return false;
    }
    return true;
}

} // namespace MimitaGamemode
