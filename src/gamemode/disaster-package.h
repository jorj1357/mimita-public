// 2026-12-03
/* purpose
* Define the validated v2 disaster package (config/disasters/<catalog>/<id>/
* config.json) and its catalog loader.
* A package is pure data: identity, duration, primitive descriptors, budget, and
* environment. It does NOT execute gameplay, spawn bodies, or own match state.
* The primitive runtime (disaster-primitives.*) consumes a validated package.
* Does NOT replace mode-pack-registry or inline legacy disasters[].
*/
#pragma once

#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "gamemode/mode-pack.h"

namespace MimitaGamemode {

struct DisasterPrimitiveDef
{
    std::string type;

    // Shared scheduling fields.
    int count = 1;
    float startSeconds = 0.0f;
    float intervalSeconds = 0.0f;
    float durationSeconds = 0.0f;
    std::string region;
    std::string cleanup = "despawn";

    // spawn_physics_body / spawn_model
    std::string shape = "sphere";
    std::string model;
    float radiusM = 0.5f;
    glm::vec3 sizeM{1.0f, 1.0f, 1.0f};
    float massKg = 0.0f;
    float densityKgM3 = 0.0f;
    float friction = 0.6f;
    float restitution = 0.25f;
    float linearDamping = 0.15f;
    std::string spawnRegion = "hazard_bounds";
    std::string spawnMode = "random_above";
    glm::vec3 velocityMps{0.0f, 0.0f, -30.0f};
    glm::vec3 angularVelocity{0.0f};
    float lifetimeSeconds = 20.0f;

    // spawn_npc
    std::string role;
    std::string behaviorProfile;
    std::string target = "nearest_actor";
    bool includeNpcs = true;
    bool despawnOnEnd = true;
    bool friendlyToPlayers = false;
    int team = 1;
    float difficulty = 1.0f;
    std::string npcName;

    // contact_damage
    std::string source = "spawned_bodies";
    std::string targetKind = "actors";
    float damageBase = 0.0f;
    float damageScale = 0.01f;
    float damageCap = 1000000.0f;
    float knockbackScale = 1.0f;
    float minimumSpeedMps = 1.0f;
    float damageIntervalSeconds = 0.15f;
    float contactFactorFace = 1.0f;
    float contactFactorEdge = 1.5f;
    float contactFactorCorner = 2.0f;
    std::string effect = "impact_spark";
    std::string sound;

    // fog
    float fogStartM = 2.0f;
    float fogEndM = 10.0f;
    glm::vec3 fogColor{0.0f, 0.0f, 0.0f};
    float fadeInSeconds = 0.5f;
    float fadeOutSeconds = 1.0f;
};

struct DisasterEnvironment
{
    bool hasFog = false;
    float fogStartM = 2.0f;
    float fogEndM = 10.0f;
    glm::vec3 fogColor{0.0f, 0.0f, 0.0f};
    float fadeInSeconds = 0.5f;
    float fadeOutSeconds = 1.0f;
    std::string music;
    std::string sky;
    std::string announce;
};

struct DisasterPackage
{
    int schemaVersion = 2;
    std::string catalog;
    std::string id;
    std::string name;
    std::string description;
    float durationSeconds = 45.0f;
    std::vector<std::string> tags;
    int weight = 10;
    int cooldownRounds = 8;
    std::vector<DisasterPrimitiveDef> primitives;
    DisasterEnvironment environment;
    DisasterBudget budget;
    int survivePoints = 100;
    std::string sourcePath;
};

// One validated catalog of disaster packages. The catalog is replaced
// atomically only when every package that is individually valid has loaded;
// an invalid package is skipped and reported, never taking the catalog down.
class DisasterCatalog
{
public:
    static constexpr int kSupportedSchemaVersion = 2;
    static constexpr float kMinDurationSeconds = 5.0f;
    static constexpr float kMaxDurationSeconds = 120.0f;

    static DisasterCatalog& instance();

    // Scans `<root>/<catalog>/<id>/config.json` and `<root>/<catalog>/<id>.json`.
    // `root` is `config/disasters`. Returns true when the scan completed; an
    // unreadable root is treated as an empty catalog, not a fatal error.
    bool loadDirectory(const std::string& root,
                       std::vector<std::string>* diagnostics = nullptr);

    bool pollReload();

    const std::string& directory() const { return mDirectory; }
    const DisasterPackage* find(const std::string& id) const;
    std::vector<const DisasterPackage*> forCatalog(const std::string& catalog) const;
    size_t size() const { return mPackages.size(); }

    const std::vector<std::string>& diagnostics() const { return mDiagnostics; }

    // Appends validated package definitions for `catalog` to `out` (legacy
    // DisasterDefinition list consumed by disasterSelect). Invalid packages are
    // skipped and reported; they never fail the owning mode pack.
    void appendDefinitions(const std::string& catalog,
                           std::vector<DisasterDefinition>& out,
                           std::vector<std::string>* warnings = nullptr) const;

    void clear();

private:
    DisasterCatalog() = default;

    bool loadOne(const std::string& catalog, const std::string& path,
                 DisasterPackage& out, std::string& error) const;

    std::vector<DisasterPackage> mPackages;
    std::vector<std::string> mDiagnostics;
    std::string mDirectory;
    std::vector<std::pair<std::string, long long>> mFileTimes;
};

// Parses and validates one package file. Exposed for the no-world self-test.
bool disasterPackageLoadFile(const std::string& catalog, const std::string& path,
                             DisasterPackage& out, std::string& error);

// Pure validation of an already-parsed package. Does not touch the filesystem.
bool disasterPackageValidate(DisasterPackage& package, std::string& error);

} // namespace MimitaGamemode
