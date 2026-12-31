// 07 21 2026, 20 39
/* purpose
* Owns the in-memory weapon definition registry used by gameplay and tests.
* Normalizes derived weapon metadata before storing definitions by id.
* Provides lookup helpers for runtime systems without owning simulation behavior.
* Does NOT parse JSON, execute attacks, send network packets, or mutate player state.
* Does NOT own weapon audio, rendering, projectile physics, or damage authority.
* Does NOT specialize registration by client, server, UDP, or ICE launch mode.
*/

#include "weapon-registry.h"
#include <cstdio>
#include <utility>

WeaponRegistry& WeaponRegistry::instance() {
    static WeaponRegistry registry;
    return registry;
}

void WeaponRegistry::registerWeapon(const WeaponDefinition& def) {
    WeaponDefinition normalized = def;
    normalized.executionType =
        weaponExecutionTypeForBehavior(normalized.behaviorType);

    if (normalized.id.empty()) {
        printf("[WEAPON] ERROR: Cannot register weapon with empty ID\n");
        return;
    }
    if (mWeapons.find(normalized.id) != mWeapons.end()) {
        printf("[WEAPON] WARNING: Overwriting existing weapon '%s'\n", normalized.id.c_str());
    }
    mWeapons[normalized.id] = normalized;
    ++mRevision;
    printf("[WEAPON] Registered: %s (slot %d)\n", normalized.id.c_str(), normalized.slot);
}

const WeaponDefinition* WeaponRegistry::get(const std::string& id) const {
    auto luau = mLuauWeapons.find(id);
    if (luau != mLuauWeapons.end())
        return &luau->second;
    auto active = mActiveWeapons.find(id);
    if (active != mActiveWeapons.end())
        return &active->second;
    auto it = mWeapons.find(id);
    if (it != mWeapons.end()) {
        return &it->second;
    }
    return nullptr;
}

const WeaponDefinition* WeaponRegistry::getBase(const std::string& id) const {
    auto it = mWeapons.find(id);
    return it != mWeapons.end() ? &it->second : nullptr;
}

void WeaponRegistry::setActiveDefinitions(
    std::unordered_map<std::string, WeaponDefinition> definitions)
{
    mActiveWeapons = std::move(definitions);
    ++mRevision;
}

void WeaponRegistry::clearActiveDefinitions()
{
    mActiveWeapons.clear();
    ++mRevision;
}

bool WeaponRegistry::setActiveModelPath(const std::string& id,
                                        const std::string& path)
{
    auto base = mWeapons.find(id);
    if (base == mWeapons.end()) return false;
    if (mActiveWeapons.empty()) mActiveWeapons = mWeapons;
    auto it = mActiveWeapons.find(id);
    if (it == mActiveWeapons.end())
        it = mActiveWeapons.emplace(id, base->second).first;
    it->second.modelPath = path;
    ++mRevision;
    return true;
}

void WeaponRegistry::restoreBaseModelPath(const std::string& id)
{
    auto base = mWeapons.find(id);
    if (base == mWeapons.end() || mActiveWeapons.empty()) return;
    auto it = mActiveWeapons.find(id);
    if (it == mActiveWeapons.end()) return;
    it->second.modelPath = base->second.modelPath;
    ++mRevision;
}

void WeaponRegistry::setLuauDefinition(const WeaponDefinition& def)
{
    WeaponDefinition normalized = def;
    normalized.executionType =
        weaponExecutionTypeForBehavior(normalized.behaviorType);
    mLuauWeapons[normalized.id] = std::move(normalized);
    ++mRevision;
}

bool WeaponRegistry::clearLuauDefinition(const std::string& id)
{
    const bool erased = mLuauWeapons.erase(id) > 0;
    if (erased) ++mRevision;
    return erased;
}

void WeaponRegistry::clearLuauDefinitions()
{
    if (mLuauWeapons.empty()) return;
    mLuauWeapons.clear();
    ++mRevision;
}

bool WeaponRegistry::hasLuauDefinition(const std::string& id) const
{
    return mLuauWeapons.find(id) != mLuauWeapons.end();
}

std::vector<std::string> WeaponRegistry::getAllIds() const {
    std::vector<std::string> ids;
    ids.reserve(mWeapons.size());
    for (const auto& pair : mWeapons) {
        ids.push_back(pair.first);
    }
    return ids;
}

const std::unordered_map<std::string, WeaponDefinition>& WeaponRegistry::all() const {
    return mWeapons;
}

bool WeaponRegistry::has(const std::string& id) const {
    return mWeapons.find(id) != mWeapons.end();
}
