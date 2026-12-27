// 09 10 2026
/* purpose
* Define and load reusable match-role definitions from config/roles.json.
* A role is an ID plus referenced gameplay profile IDs (movement/weapon/behavior).
* Humans and NPCs are assigned roles from this one registry.
* Does NOT assign roles, simulate actors, or own team/scoring state.
* Does NOT fail hard on bad JSON - keeps the last valid data and logs an error.
*/
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>
#include <unordered_map>
#include <optional>

#include "physics/movement/movement-config-types.h"
#include "npc/npc-movement-policy.h"
#include "npc/npc-navigation-settings.h"

struct ActorPresetPresentation
{
    bool hasDamageNumbers = false;
    bool damageNumbers = true;
    bool hasHitEffects = false;
    bool hitEffects = true;
    bool hasWorldImpactEffects = false;
    bool worldImpactEffects = true;
    bool hasBloodEffects = false;
    bool bloodEffects = true;
    bool hasMuzzleFlash = false;
    bool muzzleFlash = true;
    bool hasHitMarkers = false;
    bool hitMarkers = true;
    bool hasHitSounds = false;
    bool hitSounds = true;
};

struct ActorPresetWeaponOverride
{
    bool hasDamage = false;
    float damage = 0.0f;
    bool hasDamageScale = false;
    float damageScale = 1.0f;
    bool hasHeadshotMultiplier = false;
    float headshotMultiplier = 1.0f;
    bool hasSpread = false;
    float spread = 0.0f;
    bool hasRecoil = false;
    float recoil = 0.0f;
    bool hasFireDelay = false;
    float fireDelay = 0.0f;
    bool hasReloadTime = false;
    float reloadTime = 0.0f;
    bool hasMagazineSize = false;
    int magazineSize = 0;
    bool hasReserveAmmo = false;
    int reserveAmmo = 0;
    bool hasHitscan = false;
    bool hitscan = true;
    bool hasBeamThickness = false;
    float beamThickness = 0.0f;
    bool hasWorldThickness = false;
    float worldThickness = 0.0f;
    bool hasSquareSpread = false;
    bool squareSpread = false;
    bool hasRange = false;
    float range = 0.0f;
    bool hasTracerEnabled = false;
    bool tracerEnabled = true;
    bool hasTracerThickness = false;
    float tracerThickness = 0.0f;
    std::vector<std::string> allowedBodyParts;
    ActorPresetPresentation presentation;
};

// Per-role starting ammunition. Weapon sets only list weapon IDs; this owns the
// optional magazine/reserve override used at spawn.
struct RoleWeaponAmmo
{
    int magazine = -1;
    int reserve = -1;
};

struct MatchRoleDefinition
{
    std::string id;
    std::string displayName;
    bool actorPreset = false;
    int team = -1;  // preferred team, -1 = any
    int health = 0; // 0 = no override (use default/legacy max health)
    std::string movementPreset;
    std::string weaponSet;
    std::string startingWeapon;
    std::string behaviorProfile;
    // Hierarchy: a role may reference an actor preset which owns the actual
    // actor configuration (movement/weapons/behavior/presentation).
    std::string actorPresetId;
    // Ordered-team id (e.g. "ct") and named spawn group this role uses.
    std::string teamId;
    std::string spawnGroup;
    // Objective actions this role may perform (e.g. "plant", "defuse",
    // "pickup"). Empty means the objective system's own default policy.
    std::vector<std::string> objectivePermissions;
    std::string avatarName;
    bool avatarForced = false;
    std::vector<std::string> allowedAvatars;
    std::vector<std::string> deniedAvatars;
    std::vector<int> allowedTeams;
    float cameraFov = 0.0f;
    bool forceFov = false;
    bool forceFirstPerson = false;
    bool forceThirdPerson = false;
    ActorPresetPresentation presentation;
    std::unordered_map<std::string, ActorPresetWeaponOverride> weaponOverrides;
    // Optional per-weapon starting ammo overrides for this role.
    std::unordered_map<std::string, RoleWeaponAmmo> weaponAmmo;
    // Generic movement/decision policy parsed from the preset's "npc_behavior".
    // Absent (configured=false) means the legacy NPC brain runs unchanged.
    NpcMovementPolicy movementPolicy;
    // Automatic surface-navigation settings parsed from the preset's
    // "navigation". Absent (configured=false) means shared navigator defaults.
    NpcNavigationSettings navigationSettings;
};

// Case-insensitive avatar policy matcher. Patterns support '*' as a wildcard;
// an empty allowed list means any avatar not matched by the denied list.
bool isAvatarAllowedByPolicy(const std::string& avatar,
                             const std::vector<std::string>& allowed,
                             const std::vector<std::string>& denied);

class MatchRoleRegistry
{
public:
    static MatchRoleRegistry& instance();

    bool load(const std::string& path = "config/roles.json");
    bool loadActorPresets(const std::string& directory = "config/actor-presets");
    bool pollReload();

    const MatchRoleDefinition* get(const std::string& id) const;
    const MatchRoleDefinition* getActorPreset(const std::string& id) const;
    const std::vector<MatchRoleDefinition>& all() const { return mRoles; }
    std::vector<const MatchRoleDefinition*> actorPresets() const;
    const std::string& actorPresetDirectory() const { return mPresetDirectory; }
    // Increments on every successful actor-preset scan; used by the policy log.
    uint64_t actorPresetRevision() const { return mActorPresetRevision; }

    // Stable 1-based role index for the wire: 0 = none, 1..N = mRoles[i-1].
    int indexOf(const std::string& id) const;
    const std::string& idForIndex(int index) const;

private:
    MatchRoleRegistry() = default;

    std::vector<MatchRoleDefinition> mRoles;
    std::unordered_map<std::string, int> mIndexById;
    std::string mPath = "config/roles.json";
    std::filesystem::file_time_type mLastWrite{};
    bool mWatchLogged = false;
    std::string mPresetDirectory = "config/actor-presets";
    std::unordered_map<std::string, std::filesystem::file_time_type> mPresetWrites;
    std::string mSelectedActorPreset;
    uint64_t mActorPresetRevision = 0;
};

// Cache of parsed role movement presets. A preset name is resolved once through
// MovementJsonConfig::loadPresetInto (which reads config/movement/*.json); the
// parsed MovementConfig is then reused every simulation tick. pollReload()
// refreshes any cached preset whose file changed so role movement never keeps
// stale values after a movement hot reload. Entries are updated in place and
// never erased, so returned pointers stay valid for the process lifetime.
class RoleMovementCache
{
public:
    static RoleMovementCache& instance();

    // Returns the cached config for a preset name, or nullptr when the name is
    // empty or unknown (callers fall back to their legacy/default movement).
    const MovementConfig* get(const std::string& preset);
    // Re-reads cached preset files that changed on disk.
    bool pollReload();

private:
    RoleMovementCache() = default;

    struct Entry
    {
        bool valid = false;
        MovementConfig config;
        std::string path;
        std::filesystem::file_time_type write{};
    };

    std::unordered_map<std::string, Entry> mEntries;
};
