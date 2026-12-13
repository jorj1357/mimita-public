// Generic JSON-defined gamemode runtime - community mode-pack registry.
//
// One validated catalog owner. Every failure path is atomic: the catalog is
// only replaced after the entire directory has parsed and validated. The
// previous catalog survives any failed reload, and diagnostics name the exact
// pack, field, and capability that failed.

#include "gamemode/mode-pack-registry.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <set>

#include <nlohmann/json.hpp>

#include "debug/debug-log.h"
#include "gamemode/capability-registry.h"
#include "gamemode/disaster-package.h"
#include "gamemode/disaster-script-registry.h"
#include "utils/json-comments.h"

namespace MimitaGamemode {

namespace {

using json = nlohmann::json;

std::string fileNameOf(const std::string& path)
{
    return std::filesystem::path(path).filename().string();
}

std::string optString(const json& root, const char* key, const std::string& fallback = "")
{
    if (root.contains(key) && root[key].is_string())
        return root[key].get<std::string>();
    return fallback;
}

int optInt(const json& root, const char* key, int fallback)
{
    if (root.contains(key) && root[key].is_number())
        return root[key].get<int>();
    return fallback;
}

float optFloat(const json& root, const char* key, float fallback)
{
    if (root.contains(key) && root[key].is_number())
        return root[key].get<float>();
    return fallback;
}

bool optBool(const json& root, const char* key, bool fallback)
{
    if (root.contains(key) && root[key].is_boolean())
        return root[key].get<bool>();
    return fallback;
}

std::vector<std::string> optStringArray(const json& root, const char* key)
{
    std::vector<std::string> out;
    if (!root.contains(key) || !root[key].is_array())
        return out;
    for (const auto& item : root[key]) {
        if (item.is_string())
            out.push_back(item.get<std::string>());
    }
    return out;
}

// Compiled primitive types the catalog may declare. Execution lives in the
// primitive runtime; the catalog only guarantees the type is known so a typo
// rejects one disaster instead of silently doing nothing.
bool isKnownPrimitiveType(const std::string& type)
{
    static const std::set<std::string> known = {
        "spawn_model", "spawn_physics_body", "spawn_npc", "timed_fuse",
        "contact_damage", "area_damage", "projectile_volley", "infection",
        "moving_wall", "safe_zone", "fog", "beam", "decal", "shockwave",
        "sound", "cleanup"};
    return known.count(type) != 0;
}

bool parseDisaster(const std::string& packId, const json& entry,
                   DisasterDefinition& out, std::vector<std::string>& diagnostics)
{
    if (!entry.is_object()) {
        diagnostics.push_back(packId + ": disaster entry must be an object");
        return false;
    }
    out = DisasterDefinition{};
    out.id = optString(entry, "id");
    if (out.id.empty()) {
        diagnostics.push_back(packId + ": disaster missing required field \"id\"");
        return false;
    }
    out.name = optString(entry, "name", out.id);
    out.description = optString(entry, "description");
    out.durationSeconds = optFloat(entry, "duration_seconds", 0.0f);
    if (out.durationSeconds < 5.0f || out.durationSeconds > 120.0f) {
        diagnostics.push_back(packId + ": disaster \"" + out.id +
                              "\" duration_seconds must be within 5..120");
        return false;
    }
    out.weaponPool = optStringArray(entry, "weapon_pool");
    out.winPolicy = optString(entry, "win_policy", "last_actor_alive");
    out.tags = optStringArray(entry, "tags");
    if (entry.contains("reward") && entry["reward"].is_object()) {
        out.rewardSurvivePoints = optInt(entry["reward"], "survive_points", 100);
    }
    if (entry.contains("budget") && entry["budget"].is_object()) {
        const json& budget = entry["budget"];
        out.budget.maxPrimitives = std::max(0, optInt(budget, "max_primitives", 0));
        out.budget.maxPhysicalBodies = std::max(0, optInt(budget, "max_physical_bodies", 0));
        out.budget.maxNpcs = std::max(0, optInt(budget, "max_npcs", 0));
        out.budget.maxParticles = std::max(0, optInt(budget, "max_particles", 0));
    }

    // `hazards` is the accepted legacy alias for `primitives` during migration.
    const char* primitiveKey = entry.contains("primitives") ? "primitives"
        : (entry.contains("hazards") ? "hazards" : nullptr);
    if (primitiveKey) {
        if (!entry[primitiveKey].is_array()) {
            diagnostics.push_back(packId + ": disaster \"" + out.id +
                                  "\" field \"" + primitiveKey + "\" must be an array");
            return false;
        }
        for (const auto& primitiveEntry : entry[primitiveKey]) {
            if (!primitiveEntry.is_object()) {
                diagnostics.push_back(packId + ": disaster \"" + out.id +
                                      "\" primitive entry must be an object");
                return false;
            }
            DisasterPrimitive primitive;
            primitive.type = optString(primitiveEntry, "type");
            if (primitive.type.empty()) {
                diagnostics.push_back(packId + ": disaster \"" + out.id +
                                      "\" primitive missing required field \"type\"");
                return false;
            }
            if (!isKnownPrimitiveType(primitive.type)) {
                diagnostics.push_back(packId + ": disaster \"" + out.id +
                                      "\" unknown primitive type \"" + primitive.type + "\"");
                return false;
            }
            primitive.count = std::max(0, optInt(primitiveEntry, "count", 1));
            primitive.startSeconds = std::max(0.0f, optFloat(primitiveEntry, "start_seconds", 0.0f));
            primitive.intervalSeconds = std::max(0.0f, optFloat(primitiveEntry, "interval_seconds", 0.0f));
            primitive.durationSeconds = std::max(0.0f, optFloat(primitiveEntry, "duration_seconds", 0.0f));
            primitive.region = optString(primitiveEntry, "region");
            primitive.cleanup = optString(primitiveEntry, "cleanup");
            out.primitives.push_back(std::move(primitive));
        }
    }

    if (out.budget.maxPrimitives > 0 &&
        (int)out.primitives.size() > out.budget.maxPrimitives) {
        diagnostics.push_back(packId + ": disaster \"" + out.id +
                              "\" exceeds max_primitives");
        return false;
    }
    return true;
}

// Parse one manifest. Returns false and appends a diagnostic on any problem.
// `diagnostics` lines always start with the pack id (or filename when the id is
// missing) so a failure points at the exact owner.
bool parsePack(const std::string& path, ModePack& out, std::vector<std::string>& diagnostics)
{
    const std::string file = fileNameOf(path);

    std::ifstream stream(path);
    if (!stream.is_open()) {
        diagnostics.push_back(file + ": cannot open file");
        return false;
    }

    json root;
    try {
        root = parseJsonConfig(stream);
    } catch (const json::parse_error& e) {
        diagnostics.push_back(file + ": malformed JSON: " + e.what());
        return false;
    } catch (const std::exception& e) {
        diagnostics.push_back(file + ": JSON error: " + e.what());
        return false;
    }

    if (!root.is_object()) {
        diagnostics.push_back(file + ": root must be a JSON object");
        return false;
    }

    const int schema = optInt(root, "schema_version", optInt(root, "schema", 0));
    if (schema != ModePackRegistry::kSupportedSchemaVersion) {
        diagnostics.push_back(file + ": unsupported schema_version=" + std::to_string(schema) +
                              " (expected " + std::to_string(ModePackRegistry::kSupportedSchemaVersion) + ")");
        return false;
    }

    const std::string id = optString(root, "id");
    if (id.empty()) {
        diagnostics.push_back(file + ": missing required string field \"id\"");
        return false;
    }

    ModePack pack;
    pack.schemaVersion = schema;
    pack.id = id;
    pack.name = optString(root, "name", id);
    pack.description = optString(root, "description");
    pack.gamemodeId = optString(root, "gamemode_id", id);
    pack.enabled = optBool(root, "enabled", true);
    pack.intermissionSeconds = std::max(0, optInt(root, "intermission_seconds", 0));
    pack.countdownSeconds = std::max(0, optInt(root, "countdown_seconds", 0));
    pack.resultsSeconds = std::max(0, optInt(root, "results_seconds", 0));
    pack.hudLayoutId = optString(root, "hud_layout", id);
    pack.bannerAudio = optString(root, "banner_audio");
    pack.referencedMaps = optStringArray(root, "maps");
    pack.referencedWeapons = optStringArray(root, "weapons");
    pack.referencedActors = optStringArray(root, "actors");
    pack.referencedAssets = optStringArray(root, "assets");

    // ── Capabilities: every declared id must be known. ──────────────
    const CapabilityRegistry& capabilities = CapabilityRegistry::instance();
    pack.capabilities = optStringArray(root, "capabilities");
    pack.disasterCatalog = optString(root, "disaster_catalog");
    for (const std::string& capabilityId : pack.capabilities) {
        if (capabilityId.empty() || !capabilities.isKnown(capabilityId)) {
            diagnostics.push_back(id + ": unknown capability \"" + capabilityId +
                                  "\" (field: capabilities)");
            return false;
        }
    }

    // ── Disasters: each must be well-formed and self-consistent. ────
    if (root.contains("disasters")) {
        if (!root["disasters"].is_array()) {
            diagnostics.push_back(id + ": field \"disasters\" must be an array");
            return false;
        }
        for (const auto& d : root["disasters"]) {
            DisasterDefinition disaster;
            if (!parseDisaster(id, d, disaster, diagnostics))
                return false;
            pack.disasters.push_back(std::move(disaster));
        }
    }
    pack.disasterCatalog = optString(root, "disaster_catalog");

    out = std::move(pack);
    return true;
}

} // namespace

ModePackRegistry& ModePackRegistry::instance()
{
    static ModePackRegistry registry;
    return registry;
}

void ModePackRegistry::clear()
{
    mPacks.clear();
    mDiagnostics.clear();
    mDirectory.clear();
    mFileTimes.clear();
    mScriptDisasterRevision = 0;
}

void ModePackRegistry::refreshScriptDisasters()
{
    std::vector<std::string> warnings;
    for (ModePack& pack : mPacks)
    {
        pack.disasters.erase(
            std::remove_if(pack.disasters.begin(), pack.disasters.end(),
                           [](const DisasterDefinition& disaster) {
                               return disaster.fromScript;
                           }),
            pack.disasters.end());
        if (pack.disasterCatalog.empty())
            continue;
        DisasterScriptRegistry::instance().appendDefinitions(
            pack.disasterCatalog, pack.disasters, &warnings);
    }
    for (const std::string& warning : warnings)
        Debug::warn(Debug::Category::Duel, "[DISASTER SCRIPT] %s\n",
                    warning.c_str());
    mScriptDisasterRevision = DisasterScriptRegistry::instance().revision();
}

bool ModePackRegistry::pollReload()
{
    if (mDirectory.empty())
        return false;

    std::error_code ec;
    if (!std::filesystem::is_directory(mDirectory, ec))
        return false;

    std::vector<std::pair<std::string, std::filesystem::file_time_type>> current;
    for (const auto& entry : std::filesystem::directory_iterator(mDirectory, ec)) {
        if (ec) break;
        if (!entry.is_regular_file(ec)) continue;
        if (entry.path().extension() != ".json") continue;
        std::error_code timeEc;
        current.push_back({entry.path().string(),
                           std::filesystem::last_write_time(entry.path(), timeEc)});
    }
    std::sort(current.begin(), current.end(),
        [](const auto& a, const auto& b) { return a.first < b.first; });

    const bool scriptChanged =
        DisasterScriptRegistry::instance().revision() != mScriptDisasterRevision;
    if (!scriptChanged && current == mFileTimes)
        return false;  // nothing changed since the last successful load

    if (current != mFileTimes)
        return loadDirectory(mDirectory);
    refreshScriptDisasters();
    return true;
}

bool ModePackRegistry::loadDirectory(const std::string& dir,
                                     std::vector<std::string>* diagnostics)
{
    std::vector<std::string> problems;

    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec)) {
        problems.push_back(dir + ": mode-pack directory not found");
        mDiagnostics = std::move(problems);
        if (diagnostics) *diagnostics = mDiagnostics;
        return false;
    }

    // Collect candidate files in sorted order so filesystem iteration order can
    // never change diagnostics or catalog ordering.
    std::vector<std::filesystem::path> files;
    std::vector<std::pair<std::string, std::filesystem::file_time_type>> times;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (ec) break;
        if (!entry.is_regular_file(ec)) continue;
        if (entry.path().extension() != ".json") continue;
        files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());
    times.reserve(files.size());
    for (const auto& path : files) {
        std::error_code timeEc;
        times.push_back({path.string(), std::filesystem::last_write_time(path, timeEc)});
    }

    std::vector<ModePack> next;
    std::set<std::string> seenIds;
    bool ok = true;

    for (const auto& path : files) {
        ModePack pack;
        if (!parsePack(path.string(), pack, problems)) {
            ok = false;
            continue;  // collect every problem in one pass
        }
        if (!seenIds.insert(pack.id).second) {
            problems.push_back(pack.id + ": duplicate mode-pack id in " +
                               fileNameOf(path.string()));
            ok = false;
            continue;
        }
        next.push_back(std::move(pack));
    }

    if (!ok) {
        // Atomic failure: keep the previous catalog untouched.
        mDiagnostics = std::move(problems);
        if (diagnostics) *diagnostics = mDiagnostics;
        return false;
    }

    // ── v2 disaster catalogs: append validated package definitions. ──
    // The catalog is a separate atomic unit. A bad package is skipped and never
    // fails the owning mode pack.
    {
        const std::filesystem::path catalogRoot =
            std::filesystem::path(dir).parent_path() / "disasters";
        std::vector<std::string> catalogProblems;
        DisasterCatalog::instance().loadDirectory(catalogRoot.string(),
                                                  &catalogProblems);
        for (const std::string& problem : catalogProblems)
            Debug::warn(Debug::Category::Duel, "[DISASTER CATALOG] %s\n",
                        problem.c_str());
        for (ModePack& pack : next) {
            if (pack.disasterCatalog.empty())
                continue;
            std::vector<std::string> warnings;
            DisasterCatalog::instance().appendDefinitions(
                pack.disasterCatalog, pack.disasters, &warnings);
            for (const std::string& warning : warnings)
                Debug::warn(Debug::Category::Duel, "[DISASTER CATALOG] %s: %s\n",
                            pack.id.c_str(), warning.c_str());
        }
    }

    // Deterministic catalog order, independent of filename or iteration order.
    std::sort(next.begin(), next.end(),
        [](const ModePack& a, const ModePack& b) { return a.id < b.id; });

    mPacks = std::move(next);
    mDiagnostics.clear();
    mDirectory = dir;
    mFileTimes = std::move(times);
    refreshScriptDisasters();
    if (diagnostics) diagnostics->clear();
    return true;
}

const ModePack* ModePackRegistry::get(const std::string& id) const
{
    for (const ModePack& pack : mPacks) {
        if (pack.id == id)
            return &pack;
    }
    return nullptr;
}

bool ModePackRegistry::has(const std::string& id) const
{
    return get(id) != nullptr;
}

std::vector<std::string> ModePackRegistry::ids() const
{
    std::vector<std::string> out;
    out.reserve(mPacks.size());
    for (const ModePack& pack : mPacks)
        out.push_back(pack.id);
    return out;
}

} // namespace MimitaGamemode
