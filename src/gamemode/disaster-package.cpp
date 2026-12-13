// 2026-12-03
// Disaster package loader + validation. See disaster-package.h.

#include "gamemode/disaster-package.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>
#include <utility>

#include <nlohmann/json.hpp>

#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "utils/json-comments.h"

namespace MimitaGamemode {

namespace {

using json = nlohmann::json;

constexpr int kHardMaxBodies = 256;
constexpr int kHardMaxNpcs = 64;

std::string optString(const json& root, const char* key,
                      const std::string& fallback = "")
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

glm::vec3 optVec3(const json& root, const char* key, const glm::vec3& fallback)
{
    if (!root.contains(key) || !root[key].is_array() || root[key].size() != 3)
        return fallback;
    const json& a = root[key];
    if (!a[0].is_number() || !a[1].is_number() || !a[2].is_number())
        return fallback;
    return glm::vec3(a[0].get<float>(), a[1].get<float>(), a[2].get<float>());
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

bool finitePositive(float value)
{
    return std::isfinite(value) && value > 0.0f;
}

bool finiteNonNegative(float value)
{
    return std::isfinite(value) && value >= 0.0f;
}

bool isSupportedPrimitive(const std::string& type)
{
    // First playable slice. Unknown and not-yet-compiled types are rejected
    // with a diagnostic instead of silently doing nothing.
    return type == "spawn_physics_body" || type == "spawn_npc" ||
           type == "contact_damage" || type == "fog" ||
           type == "cleanup" || type == "luau_script";
}

bool parsePrimitive(const json& node, DisasterPrimitiveDef& out,
                    std::string& error)
{
    if (!node.is_object()) {
        error = "primitive entry must be an object";
        return false;
    }
    out.type = optString(node, "type");
    if (out.type.empty()) {
        error = "primitive missing required string \"type\"";
        return false;
    }
    if (!isSupportedPrimitive(out.type)) {
        error = "unsupported primitive type \"" + out.type + "\"";
        return false;
    }

    out.count = std::max(1, optInt(node, "count", 1));
    out.startSeconds = std::max(0.0f, optFloat(node, "start_seconds", 0.0f));
    out.intervalSeconds = std::max(0.0f, optFloat(node, "interval_seconds", 0.0f));
    out.durationSeconds = std::max(0.0f, optFloat(node, "duration_seconds", 0.0f));
    out.region = optString(node, "region");
    out.cleanup = optString(node, "cleanup", "despawn");

    out.shape = optString(node, "shape", "sphere");
    out.model = optString(node, "model");
    out.radiusM = optFloat(node, "radius_m", 0.5f);
    out.sizeM = optVec3(node, "size_m", glm::vec3(1.0f));
    out.massKg = std::max(0.0f, optFloat(node, "mass_kg", 0.0f));
    out.densityKgM3 = std::max(0.0f, optFloat(node, "density_kg_m3", 0.0f));
    out.friction = optFloat(node, "friction", 0.6f);
    out.restitution = optFloat(node, "restitution", 0.25f);
    out.linearDamping = std::max(0.0f, optFloat(node, "linear_damping", 0.15f));
    out.spawnRegion = optString(node, "spawn_region", "hazard_bounds");
    out.spawnMode = optString(node, "spawn_mode", "random_above");
    out.velocityMps = optVec3(node, "velocity_mps", glm::vec3(0.0f, 0.0f, -30.0f));
    out.angularVelocity = optVec3(node, "angular_velocity", glm::vec3(0.0f));
    out.lifetimeSeconds = std::max(0.0f, optFloat(node, "lifetime_seconds", 20.0f));

    out.role = optString(node, "role");
    out.behaviorProfile = optString(node, "behavior_profile");
    out.target = optString(node, "target", "nearest_actor");
    out.includeNpcs = optBool(node, "include_npcs", true);
    out.despawnOnEnd = optBool(node, "despawn_on_end", true);
    out.friendlyToPlayers = optBool(node, "friendly_to_players", false);
    out.team = optInt(node, "team", 1);
    out.difficulty = std::max(0.0f, optFloat(node, "difficulty", 1.0f));
    out.npcName = optString(node, "name");

    out.source = optString(node, "source", "spawned_bodies");
    out.targetKind = optString(node, "target", "actors");
    out.damageBase = std::max(0.0f, optFloat(node, "damage_base", 0.0f));
    out.damageScale = std::max(0.0f, optFloat(node, "damage_scale", 0.01f));
    out.damageCap = std::max(0.0f, optFloat(node, "damage_cap", 1000000.0f));
    out.knockbackScale = std::max(0.0f, optFloat(node, "knockback_scale", 1.0f));
    out.minimumSpeedMps = std::max(0.0f, optFloat(node, "minimum_speed_mps", 1.0f));
    out.damageIntervalSeconds =
        std::max(0.0f, optFloat(node, "damage_interval_seconds", 0.15f));
    out.effect = optString(node, "effect", "impact_spark");
    out.sound = optString(node, "sound");
    if (node.contains("contact_factor") && node["contact_factor"].is_object()) {
        const json& cf = node["contact_factor"];
        out.contactFactorFace = optFloat(cf, "flat_face", 1.0f);
        out.contactFactorEdge = optFloat(cf, "edge", 1.5f);
        out.contactFactorCorner = optFloat(cf, "corner", 2.0f);
    }

    out.fogStartM = std::max(0.0f, optFloat(node, "start_m", 2.0f));
    out.fogEndM = std::max(out.fogStartM, optFloat(node, "end_m", 10.0f));
    out.fogColor = optVec3(node, "color", glm::vec3(0.0f));
    out.fadeInSeconds = std::max(0.0f, optFloat(node, "fade_in_seconds", 0.5f));
    out.fadeOutSeconds = std::max(0.0f, optFloat(node, "fade_out_seconds", 1.0f));

    if (out.type == "spawn_physics_body") {
        if (out.shape != "sphere" && out.shape != "box") {
            error = "spawn_physics_body shape must be \"sphere\" or \"box\"";
            return false;
        }
        if (out.shape == "sphere" && !finitePositive(out.radiusM)) {
            error = "spawn_physics_body sphere needs radius_m > 0";
            return false;
        }
        if (out.spawnRegion.empty()) {
            error = "spawn_physics_body missing spawn_region";
            return false;
        }
        if (out.count > kHardMaxBodies) {
            error = "spawn_physics_body count exceeds hard cap";
            return false;
        }
        if (out.massKg <= 0.0f && out.densityKgM3 <= 0.0f) {
            // A zero-mass dynamic body is never valid. Derive a safe default
            // only when a shape volume exists; otherwise reject the entry.
            error = "spawn_physics_body needs mass_kg or density_kg_m3 > 0";
            return false;
        }
    } else if (out.type == "spawn_npc") {
        if (out.role.empty()) {
            error = "spawn_npc missing role";
            return false;
        }
        if (out.count > kHardMaxNpcs) {
            error = "spawn_npc count exceeds hard cap";
            return false;
        }
        if (out.spawnRegion.empty())
            out.spawnRegion = "arena_spawns";
    } else if (out.type == "contact_damage") {
        if (out.source != "spawned_bodies") {
            error = "contact_damage currently supports only source=spawned_bodies";
            return false;
        }
        if (!finiteNonNegative(out.damageBase) ||
            !finiteNonNegative(out.damageScale) ||
            !finitePositive(out.damageIntervalSeconds)) {
            error = "contact_damage needs finite non-negative damage and a positive interval";
            return false;
        }
        if (out.contactFactorFace < 1.0f || out.contactFactorEdge < out.contactFactorFace ||
            out.contactFactorCorner < out.contactFactorEdge) {
            error = "contact_factor must satisfy flat_face <= edge <= corner";
            return false;
        }
    } else if (out.type == "fog") {
        if (!finitePositive(out.fogEndM) || out.fogEndM < out.fogStartM) {
            error = "fog needs 0 <= start_m <= end_m";
            return false;
        }
    }
    return true;
}

bool parseEnvironment(const json& root, DisasterEnvironment& out,
                      std::string& error)
{
    if (!root.contains("environment") || !root["environment"].is_object())
        return true;
    const json& env = root["environment"];
    out.music = optString(env, "music");
    out.sky = optString(env, "sky");
    out.announce = optString(env, "announce");
    if (!env.contains("fog") || env["fog"].is_boolean()) {
        if (env.contains("fog") && env["fog"].is_boolean())
            out.hasFog = env["fog"].get<bool>();
        return true;
    }
    if (!env["fog"].is_object()) {
        error = "environment.fog must be an object or boolean";
        return false;
    }
    const json& fog = env["fog"];
    out.hasFog = true;
    out.fogStartM = std::max(0.0f, optFloat(fog, "start_m", out.fogStartM));
    out.fogEndM = std::max(out.fogStartM, optFloat(fog, "end_m", out.fogEndM));
    out.fogColor = optVec3(fog, "color", out.fogColor);
    out.fadeInSeconds = std::max(0.0f, optFloat(fog, "fade_in_seconds",
                                                out.fadeInSeconds));
    out.fadeOutSeconds = std::max(0.0f, optFloat(fog, "fade_out_seconds",
                                                 out.fadeOutSeconds));
    if (!finitePositive(out.fogEndM) || out.fogEndM < out.fogStartM) {
        error = "environment.fog needs 0 <= start_m <= end_m";
        return false;
    }
    return true;
}

} // namespace

bool disasterPackageValidate(DisasterPackage& package, std::string& error)
{
    error.clear();
    if (package.schemaVersion != DisasterCatalog::kSupportedSchemaVersion) {
        error = "unsupported schema_version=" + std::to_string(package.schemaVersion) +
                " (expected " + std::to_string(DisasterCatalog::kSupportedSchemaVersion) + ")";
        return false;
    }
    if (package.id.empty()) {
        error = "missing required string field \"id\"";
        return false;
    }
    if (package.name.empty())
        package.name = package.id;
    if (!std::isfinite(package.durationSeconds) ||
        package.durationSeconds < DisasterCatalog::kMinDurationSeconds ||
        package.durationSeconds > DisasterCatalog::kMaxDurationSeconds) {
        error = "duration_seconds must be within " +
                std::to_string((int)DisasterCatalog::kMinDurationSeconds) + "-" +
                std::to_string((int)DisasterCatalog::kMaxDurationSeconds);
        return false;
    }
    if (package.primitives.empty()) {
        error = "primitives[] must be non-empty";
        return false;
    }
    // A package may omit budget caps; the compiled defaults are the floor, not
    // an invitation to exceed them. Explicit caps are honoured up to the hard
    // caps checked by parsePrimitive.
    if (package.budget.maxPhysicalBodies <= 0)
        package.budget.maxPhysicalBodies = 64;
    if (package.budget.maxNpcs <= 0)
        package.budget.maxNpcs = 16;
    if (package.budget.maxParticles <= 0)
        package.budget.maxParticles = 2000;

    if (package.budget.maxPrimitives > 0 &&
        (int)package.primitives.size() > package.budget.maxPrimitives) {
        error = "primitive budget exceeded: " +
                std::to_string(package.primitives.size()) + " > " +
                std::to_string(package.budget.maxPrimitives);
        return false;
    }

    int bodyCount = 0;
    int npcCount = 0;
    int contactCount = 0;
    for (const DisasterPrimitiveDef& p : package.primitives) {
        if (p.type == "spawn_physics_body")
            bodyCount += p.count;
        else if (p.type == "spawn_npc")
            npcCount += p.count;
        else if (p.type == "contact_damage")
            ++contactCount;
    }
    if (bodyCount > package.budget.maxPhysicalBodies) {
        error = "physical body budget exceeded: " + std::to_string(bodyCount) +
                " > " + std::to_string(package.budget.maxPhysicalBodies);
        return false;
    }
    if (npcCount > package.budget.maxNpcs) {
        error = "NPC budget exceeded: " + std::to_string(npcCount) +
                " > " + std::to_string(package.budget.maxNpcs);
        return false;
    }
    if (bodyCount > 0 && contactCount == 0) {
        // A physics body without contact damage is a valid visual toy, so this
        // is intentionally not an error.
    }
    if (package.survivePoints < 0)
        package.survivePoints = 0;
    return true;
}

bool disasterPackageLoadFile(const std::string& catalog, const std::string& path,
                             DisasterPackage& out, std::string& error)
{
    std::ifstream stream(path);
    if (!stream.is_open()) {
        error = "cannot open file";
        return false;
    }
    json root;
    try {
        root = parseJsonConfig(stream);
    } catch (const json::parse_error& e) {
        error = std::string("malformed JSON: ") + e.what();
        return false;
    } catch (const std::exception& e) {
        error = std::string("JSON error: ") + e.what();
        return false;
    }
    if (!root.is_object()) {
        error = "root must be a JSON object";
        return false;
    }

    DisasterPackage package;
    package.catalog = catalog;
    package.sourcePath = path;
    package.schemaVersion = optInt(root, "schema_version", 2);
    package.id = optString(root, "id");
    package.name = optString(root, "name");
    package.description = optString(root, "description");
    package.durationSeconds = optFloat(root, "duration_seconds", 45.0f);
    package.tags = optStringArray(root, "tags");
    package.weight = std::max(1, optInt(root, "weight", 10));
    package.cooldownRounds = std::max(0, optInt(root, "cooldown_rounds", 8));
    if (root.contains("budget") && root["budget"].is_object()) {
        const json& b = root["budget"];
        package.budget.maxPhysicalBodies =
            std::max(1, optInt(b, "max_physical_bodies", package.budget.maxPhysicalBodies));
        package.budget.maxNpcs =
            std::max(1, optInt(b, "max_npcs", package.budget.maxNpcs));
        package.budget.maxParticles =
            std::max(0, optInt(b, "max_particles", package.budget.maxParticles));
    }
    if (root.contains("reward") && root["reward"].is_object())
        package.survivePoints =
            std::max(0, optInt(root["reward"], "survive_points", 100));

    if (!parseEnvironment(root, package.environment, error))
        return false;

    if (!root.contains("primitives") || !root["primitives"].is_array()) {
        error = "missing required array \"primitives\"";
        return false;
    }
    for (const auto& node : root["primitives"]) {
        DisasterPrimitiveDef primitive;
        std::string primitiveError;
        if (!parsePrimitive(node, primitive, primitiveError)) {
            error = "primitive " + std::to_string(package.primitives.size()) +
                    ": " + primitiveError;
            return false;
        }
        package.primitives.push_back(std::move(primitive));
    }

    if (!disasterPackageValidate(package, error))
        return false;
    out = std::move(package);
    return true;
}

DisasterCatalog& DisasterCatalog::instance()
{
    static DisasterCatalog catalog;
    return catalog;
}

void DisasterCatalog::clear()
{
    mPackages.clear();
    mDiagnostics.clear();
    mDirectory.clear();
    mFileTimes.clear();
}

bool DisasterCatalog::loadOne(const std::string& catalogId, const std::string& path,
                              DisasterPackage& out, std::string& error) const
{
    return disasterPackageLoadFile(catalogId, path, out, error);
}

bool DisasterCatalog::loadDirectory(const std::string& root,
                                    std::vector<std::string>* diagnostics)
{
    std::vector<std::string> problems;
    std::vector<DisasterPackage> next;
    std::vector<std::pair<std::string, long long>> times;
    std::set<std::string> seen;

    std::error_code ec;
    if (!std::filesystem::is_directory(root, ec)) {
        // A missing catalog is an empty catalog, not a mode-pack failure.
        mPackages.clear();
        mDiagnostics.clear();
        mDirectory = root;
        mFileTimes.clear();
        if (diagnostics) diagnostics->clear();
        return true;
    }

    std::vector<std::filesystem::path> catalogs;
    for (const auto& entry : std::filesystem::directory_iterator(root, ec)) {
        if (ec) break;
        if (!entry.is_directory(ec)) continue;
        catalogs.push_back(entry.path());
    }
    std::sort(catalogs.begin(), catalogs.end());

    for (const auto& catalogPath : catalogs) {
        const std::string catalogId = catalogPath.filename().string();
        std::vector<std::filesystem::path> folderCandidates;
        std::vector<std::filesystem::path> fileCandidates;
        std::error_code dirEc;
        for (const auto& entry : std::filesystem::directory_iterator(catalogPath, dirEc)) {
            if (dirEc) break;
            if (entry.is_directory(dirEc)) {
                const std::filesystem::path config = entry.path() / "config.json";
                std::error_code fileEc;
                if (std::filesystem::is_regular_file(config, fileEc))
                    folderCandidates.push_back(config);
            } else if (entry.is_regular_file(dirEc) &&
                       entry.path().extension() == ".json") {
                fileCandidates.push_back(entry.path());
            }
        }
        std::sort(folderCandidates.begin(), folderCandidates.end());
        std::sort(fileCandidates.begin(), fileCandidates.end());
        std::vector<std::filesystem::path> candidates = folderCandidates;
        candidates.insert(candidates.end(), fileCandidates.begin(),
                          fileCandidates.end());
        for (const auto& path : candidates) {
            DisasterPackage package;
            std::string error;
            if (!loadOne(catalogId, path.string(), package, error)) {
                const std::string message =
                    catalogId + "/" + path.filename().string() + ": " + error;
                problems.push_back(message);
                Debug::warn(Debug::Category::Duel, "[DISASTER PACKAGE] %s\n",
                            message.c_str());
                continue;
            }
            // The folder form wins over a single-file form with the same id.
            if (!seen.insert(package.id).second)
                continue;
            std::error_code timeEc;
            times.push_back({path.string(),
                             (long long)std::filesystem::last_write_time(path, timeEc)
                                 .time_since_epoch().count()});
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "disaster.package.loaded", package.id,
                "validated disaster package", 0,
                nlohmann::json{{"catalog", catalogId},
                               {"id", package.id},
                               {"path", path.string()},
                               {"duration", package.durationSeconds},
                               {"primitives", package.primitives.size()},
                               {"bodies", package.budget.maxPhysicalBodies},
                               {"npcs", package.budget.maxNpcs}},
                __FILE__, __LINE__, __FUNCTION__);
            next.push_back(std::move(package));
        }
    }

    std::sort(next.begin(), next.end(),
              [](const DisasterPackage& a, const DisasterPackage& b) {
                  if (a.catalog != b.catalog) return a.catalog < b.catalog;
                  return a.id < b.id;
              });
    std::sort(times.begin(), times.end());
    mPackages = std::move(next);
    mDiagnostics = std::move(problems);
    mDirectory = root;
    mFileTimes = std::move(times);
    if (diagnostics) *diagnostics = mDiagnostics;
    return true;
}

bool DisasterCatalog::pollReload()
{
    if (mDirectory.empty())
        return false;
    std::vector<std::pair<std::string, long long>> current;
    std::error_code ec;
    if (!std::filesystem::is_directory(mDirectory, ec))
        return false;
    for (const auto& catalog : std::filesystem::directory_iterator(mDirectory, ec)) {
        if (ec) break;
        if (!catalog.is_directory(ec)) continue;
        for (const auto& entry : std::filesystem::directory_iterator(catalog.path(), ec)) {
            if (ec) break;
            std::error_code fileEc;
            std::filesystem::path config;
            if (entry.is_directory(fileEc))
                config = entry.path() / "config.json";
            else if (entry.is_regular_file(fileEc) && entry.path().extension() == ".json")
                config = entry.path();
            if (config.empty() || !std::filesystem::is_regular_file(config, fileEc))
                continue;
            current.push_back({config.string(),
                               (long long)std::filesystem::last_write_time(config, fileEc)
                                   .time_since_epoch().count()});
        }
    }
    std::sort(current.begin(), current.end());
    if (current == mFileTimes)
        return false;
    return loadDirectory(mDirectory);
}

const DisasterPackage* DisasterCatalog::find(const std::string& id) const
{
    for (const DisasterPackage& package : mPackages) {
        if (package.id == id)
            return &package;
    }
    return nullptr;
}

std::vector<const DisasterPackage*> DisasterCatalog::forCatalog(
    const std::string& catalog) const
{
    std::vector<const DisasterPackage*> out;
    for (const DisasterPackage& package : mPackages) {
        if (package.catalog == catalog)
            out.push_back(&package);
    }
    return out;
}

void DisasterCatalog::appendDefinitions(const std::string& catalog,
                                        std::vector<DisasterDefinition>& out,
                                        std::vector<std::string>* warnings) const
{
    if (catalog.empty())
        return;
    for (const DisasterPackage* package : forCatalog(catalog)) {
        const auto duplicate = std::find_if(
            out.begin(), out.end(), [&](const DisasterDefinition& d) {
                return d.id == package->id;
            });
        if (duplicate != out.end()) {
            if (warnings)
                warnings->push_back("duplicate disaster id \"" + package->id +
                                    "\" between inline and catalog");
            continue;
        }
        DisasterDefinition definition;
        definition.id = package->id;
        definition.name = package->name.empty() ? package->id : package->name;
        definition.description = package->description;
        definition.durationSeconds = package->durationSeconds;
        // Survival disasters do not require a weapon pool. The inline legacy
        // shape still does.
        definition.winPolicy = "survive_duration";
        definition.tags = package->tags;
        definition.budget = package->budget;
        definition.rewardSurvivePoints = package->survivePoints;
        // The catalog wrapper carries only the shared scheduling fields. The
        // full parameters stay in the validated package, which the primitive
        // runtime resolves by disaster id.
        for (const DisasterPrimitiveDef& primitive : package->primitives) {
            DisasterPrimitive wrapper;
            wrapper.type = primitive.type;
            wrapper.count = primitive.count;
            wrapper.startSeconds = primitive.startSeconds;
            wrapper.intervalSeconds = primitive.intervalSeconds;
            wrapper.durationSeconds = primitive.durationSeconds;
            wrapper.region = primitive.region.empty() ? primitive.spawnRegion
                                                      : primitive.region;
            wrapper.cleanup = primitive.cleanup;
            definition.primitives.push_back(std::move(wrapper));
        }
        out.push_back(std::move(definition));
    }
}

} // namespace MimitaGamemode
