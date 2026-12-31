#pragma once

#include "combat/weapon-definition.h"
#include <cstdint>
#include <unordered_map>
#include <vector>
#include <string>

class WeaponRegistry {
public:
    static WeaponRegistry& instance();

    void registerWeapon(const WeaponDefinition& def);
    const WeaponDefinition* get(const std::string& id) const;
    const WeaponDefinition* getBase(const std::string& id) const;
    void setActiveDefinitions(std::unordered_map<std::string, WeaponDefinition> definitions);
    void clearActiveDefinitions();
    // R-MAP-EDITOR-AUTHORED-ACTOR-01: overlay one weapon's model path on the
    // active definition copy without changing base JSON or gameplay stats.
    bool setActiveModelPath(const std::string& id, const std::string& path);
    void restoreBaseModelPath(const std::string& id);
    // R-TDM-LUAU-WEAPON-01: validated editable Luau weapon definition overlay.
    // Checked before preset/active copies; clearing restores the documented
    // baseline definition without touching on-disk config.
    void setLuauDefinition(const WeaponDefinition& def);
    bool clearLuauDefinition(const std::string& id);
    void clearLuauDefinitions();
    bool hasLuauDefinition(const std::string& id) const;
    bool hasActiveDefinitions() const { return !mActiveWeapons.empty(); }
    std::vector<std::string> getAllIds() const;
    const std::unordered_map<std::string, WeaponDefinition>& all() const;
    uint64_t revision() const { return mRevision; }

    bool has(const std::string& id) const;

private:
    WeaponRegistry() = default;
    std::unordered_map<std::string, WeaponDefinition> mWeapons;
    std::unordered_map<std::string, WeaponDefinition> mActiveWeapons;
    std::unordered_map<std::string, WeaponDefinition> mLuauWeapons;
    uint64_t mRevision = 1;
};
