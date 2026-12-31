#pragma once

#include "combat/weapon-definition.h"
#include "combat/weapon-config.h"
#include <nlohmann/json.hpp>
#include <string>

namespace WeaponData {

void loadWeaponJsonConfig();
nlohmann::json readWeaponDefinitionRoot();
const nlohmann::json& cachedWeaponDefinitionRoot();
bool hasCachedWeaponDefinitionRoot();
std::string weaponDefinitionSignature();
void registerWeaponFromJson(WeaponDefinition def, bool builtin = true);
// Registers any JSON-only weapon/moveset definition whose id has no builtin
// constructor. Called by registerBuiltinWeapons() after the builtin list.
void registerWeaponsFromJsonRoot();

// R-TDM-LUAU-WEAPON-01: validate/apply an editable Luau weapon overlay over
// the documented base definition. Rejecting leaves both WeaponRegistry and
// WeaponConfig untouched; clearing restores the baseline.
bool parseLuauWeaponDefinition(const std::string& id,
                               const nlohmann::json& spec,
                               WeaponDefinition& outDef,
                               WeaponViewModelConfig& outVm,
                               std::string& error);
bool applyLuauWeaponDefinition(const std::string& id,
                               const nlohmann::json& spec,
                               std::string& error);
void clearLuauWeaponDefinition(const std::string& id);
void clearLuauWeaponDefinitions();


// Stops and joins the weapon/animation config watcher thread on unload.
void shutdownWeaponFileWatch();
} // namespace WeaponData
