// 07 21 2026, 23 38
/* purpose
* Maps weapon definitions, slots, and stable definition ids to compact network weapon ids.
* Provides family predicates used by generic AttackRequest routing and packet presentation.
* Keeps string weapon ownership at the registry boundary and byte ids at the packet boundary.
* Does NOT own weapon JSON parsing, packet structs, runtime ammo, damage, or cooldown mutation.
* Does NOT send packets, simulate projectiles, render effects, or validate server authority.
* Does NOT infer weapon ids from unordered spawn inventory packet order.
*/

#include "combat/weapon-definition.h"
#include "network/schema/packet-common.h"
#include "network/network-weapons.h"

#include "combat/weapon-registry.h"

namespace MimitaNet {

// DEPRECATED: Do not use for new code. Use weaponDefNetworkIdFor() + WeaponRegistry instead.
uint8_t networkWeaponTypeForDefinition(const WeaponDefinition& definition)
{
    if (definition.id == "revolver" ||
        definition.id == "op_revolver" ||
        definition.id == "admin_revolver" ||
        definition.id == "hitscan_rifle")
        return NETWORK_WEAPON_REVOLVER;
    if (definition.id == "large_machine_gun")
        return NETWORK_WEAPON_LARGE_MACHINE_GUN;
    if (definition.id == "heavy_shotgun")
        return NETWORK_WEAPON_HEAVY_SHOTGUN;
    if (definition.id == "godball")
        return NETWORK_WEAPON_GODBALL;
    if (definition.id == "shotgun")
        return NETWORK_WEAPON_SHOTGUN;
    if (definition.id == "big_shotgun")
        return NETWORK_WEAPON_SHOTGUN;
    if (definition.id == "aa12")
        return NETWORK_WEAPON_AA12;
    if (definition.id == "swordsword" ||
        definition.id == "chainsaw" ||
        definition.id == "mace")
        return NETWORK_WEAPON_SWORDSWORD;
    if (definition.id == "rocket_launcher" || definition.id == "deathball")
        return NETWORK_WEAPON_ROCKET_LAUNCHER;
    if (definition.id == "grenade_launcher")
        return NETWORK_WEAPON_GRENADE_LAUNCHER;
    if (definition.id == "frag" || definition.id == "smoke" ||
        definition.id == "fire" || definition.id == "darkbang")
        return NETWORK_WEAPON_GRENADE_LAUNCHER;
    if (definition.id == "hafs")
        return NETWORK_WEAPON_HAFS;
    if (definition.id == "force_punch")
        return NETWORK_WEAPON_FORCE_PUNCH;
    // R-PROJECTILE-VARIANTS-01: projectile firearms share direct-hit routing.
    if (definition.behaviorType == WeaponBehaviorType::Projectile)
        return NETWORK_WEAPON_PROJECTILE_RIFLE;
    // JSON-defined hitscan weapons (for example ffatest_sniper/ffatest_rifle)
    // use the same direct-hit routing family as revolver/rifle hitscan.
    if (definition.behaviorType == WeaponBehaviorType::Hitscan ||
        definition.executionType == WeaponExecutionType::Hitscan)
        return NETWORK_WEAPON_REVOLVER;
    if (definition.id == "bloodtest_bat")
        return NETWORK_WEAPON_SWORDSWORD;
    return NETWORK_WEAPON_NONE;
}

uint8_t networkWeaponTypeForSlot(int slot)
{
    switch (slot)
    {
    case 1:
    case 5:
    case 9:
    case 15:
        return NETWORK_WEAPON_REVOLVER;
    case 2:
        return NETWORK_WEAPON_GODBALL;
    case 3:
    case 16:
        return NETWORK_WEAPON_SHOTGUN;
    case 6:
        return NETWORK_WEAPON_AA12;
    case 24:
        return NETWORK_WEAPON_HEAVY_SHOTGUN;
    case 7:
        return NETWORK_WEAPON_ROCKET_LAUNCHER;
    case 8:
        return NETWORK_WEAPON_GRENADE_LAUNCHER;
    case 10:
        return NETWORK_WEAPON_HAFS;
    case 4:
    case 11:
        return NETWORK_WEAPON_SWORDSWORD;
    case 25:
    case 26:
        return NETWORK_WEAPON_SWORDSWORD;
    case 27:
        return NETWORK_WEAPON_ROCKET_LAUNCHER;
    default:
        return NETWORK_WEAPON_NONE;
    }
}

// ── Weapon definition network ID (stable uint16 per definition) ─────
// Registered during WeaponData::registerBuiltinWeapons().
static std::unordered_map<std::string, uint16_t> s_weaponDefNetworkIds;
static uint16_t s_nextWeaponDefNetworkId = 1;

uint16_t registerWeaponDefNetworkId(const std::string& weaponId)
{
    auto it = s_weaponDefNetworkIds.find(weaponId);
    if (it != s_weaponDefNetworkIds.end())
        return it->second;
    uint16_t id = s_nextWeaponDefNetworkId++;
    s_weaponDefNetworkIds[weaponId] = id;
    return id;
}

uint16_t weaponDefNetworkIdFor(const std::string& weaponId)
{
    auto it = s_weaponDefNetworkIds.find(weaponId);
    return it != s_weaponDefNetworkIds.end() ? it->second : 0;
}

const std::string* weaponIdForDefNetworkId(uint16_t networkId)
{
    for (const auto& kv : s_weaponDefNetworkIds)
        if (kv.second == networkId)
            return &kv.first;
    return nullptr;
}

const char* weaponDisplayName(uint16_t defNetworkId)
{
    if (defNetworkId == 0) return "unknown";
    const std::string* id = weaponIdForDefNetworkId(defNetworkId);
    if (!id) return "unknown";
    if (const WeaponDefinition* def = WeaponRegistry::instance().get(*id))
        if (!def->displayName.empty())
            return def->displayName.c_str();
    return id->c_str();
}

int slotForNetworkWeaponType(uint8_t type)
{
    switch (type)
    {
    case NETWORK_WEAPON_REVOLVER: return 1;
    case NETWORK_WEAPON_GODBALL: return 2;
    case NETWORK_WEAPON_SHOTGUN: return 3;
    case NETWORK_WEAPON_SWORDSWORD: return 4;
    case NETWORK_WEAPON_AA12: return 6;
    case NETWORK_WEAPON_ROCKET_LAUNCHER: return 7;
    case NETWORK_WEAPON_GRENADE_LAUNCHER: return 8;
    case NETWORK_WEAPON_HAFS: return 10;
    case NETWORK_WEAPON_PROJECTILE_RIFLE: return 14;
    case NETWORK_WEAPON_HEAVY_SHOTGUN: return 24;
    default: return -1;
    }
}

const char* networkWeaponTypeName(uint8_t type)
{
    switch (type)
    {
    case NETWORK_WEAPON_NONE: return "none";
    case NETWORK_WEAPON_REVOLVER: return "revolver";
    case NETWORK_WEAPON_GODBALL: return "godball";
    case NETWORK_WEAPON_SHOTGUN: return "shotgun";
    case NETWORK_WEAPON_SWORDSWORD: return "swordsword";
    case NETWORK_WEAPON_ROCKET_LAUNCHER: return "rocket_launcher";
    case NETWORK_WEAPON_HAFS: return "hafs";
    case NETWORK_WEAPON_GRENADE_LAUNCHER: return "grenade_launcher";
    case NETWORK_WEAPON_AA12: return "aa12";
    case NETWORK_WEAPON_FORCE_PUNCH: return "force_punch";
    case NETWORK_WEAPON_PROJECTILE_RIFLE: return "projectile_rifle";
    case NETWORK_WEAPON_LARGE_MACHINE_GUN: return "large_machine_gun";
    case NETWORK_WEAPON_HEAVY_SHOTGUN: return "heavy_shotgun";
    default: return "unknown";
    }
}

bool networkWeaponTypeIsProjectile(uint8_t type)
{
    return type == NETWORK_WEAPON_ROCKET_LAUNCHER ||
        type == NETWORK_WEAPON_GRENADE_LAUNCHER ||
        type == NETWORK_WEAPON_PROJECTILE_RIFLE;
}

bool networkWeaponTypeIsHitscan(uint8_t type)
{
    return type == NETWORK_WEAPON_REVOLVER ||
        type == NETWORK_WEAPON_SHOTGUN ||
        type == NETWORK_WEAPON_AA12 ||
        type == NETWORK_WEAPON_LARGE_MACHINE_GUN ||
        type == NETWORK_WEAPON_HEAVY_SHOTGUN;
}

bool networkWeaponTypeIsMelee(uint8_t type)
{
    return type == NETWORK_WEAPON_SWORDSWORD ||
        type == NETWORK_WEAPON_HAFS ||
        type == NETWORK_WEAPON_GODBALL ||
        type == NETWORK_WEAPON_SPYKNIFE ||
        type == NETWORK_WEAPON_FORCE_PUNCH;
}

} // namespace MimitaNet
