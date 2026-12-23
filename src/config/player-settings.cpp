#include "config/player-settings.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <cstdio>

#include <nlohmann/json.hpp>

#include "camera.h"
#include "effects/hit-effects.h"
#include "config/runtime-paths.h"

using json = nlohmann::json;

namespace {
PlayerSettings gSettings;

std::string legacyConfigPath(const std::string& account)
{
    return "config/accounts/" + account + ".json";
}

std::string profileRelativePath(const std::string& account)
{
    return "accounts/" + account + ".json";
}

template <typename T>
void readValue(const json& j, const char* name, T& value)
{
    if (j.contains(name))
        value = j[name].get<T>();
}
}

PlayerSettings& GetPlayerSettings()
{
    return gSettings;
}

bool LoadPlayerSettings(const std::string& account)
{
    std::string text;
    if (!MimitaPaths::readProfileOrDefault(profileRelativePath(account),
                                           legacyConfigPath(account), text))
        return false;

    try {
        json root = json::parse(text, nullptr, true, true);
        const json& j = root.contains("settings") ? root["settings"] : root;
        readValue(j, "fov", gSettings.fov);
        readValue(j, "master_volume", gSettings.masterVolume);
        readValue(j, "music_volume", gSettings.musicVolume);
        readValue(j, "sfx_volume", gSettings.sfxVolume);
        readValue(j, "sensitivity", gSettings.sensitivity);
        readValue(j, "equipped_slot", gSettings.equippedSlot);
        readValue(j, "outfit_png", gSettings.outfitPath);
        readValue(j, "avatar_name", gSettings.avatarName);
        readValue(j, "character_name", gSettings.characterName);
        readValue(j, "collision_seam_tolerance", gSettings.collisionSeamTolerance);
        readValue(j, "collision_movement_bias", gSettings.collisionMovementBias);
        readValue(j, "weapon_sway_strength", gSettings.weaponSwayStrength);
        readValue(j, "weapon_aim_follow_speed", gSettings.weaponAimFollowSpeed);
        readValue(j, "weapon_recoil_strength", gSettings.weaponRecoilStrength);
        readValue(j, "weapon_weight", gSettings.weaponWeight);
        readValue(j, "weapon_recoil_decay", gSettings.weaponRecoilDecay);
        readValue(j, "freecam_speed", gSettings.freecamSpeed);
        readValue(j, "music_muted", gSettings.musicMuted);
        readValue(j, "debug_combat", gSettings.debugCombat);
        readValue(j, "bloodfx", gSettings.bloodFX);
        readValue(j, "resolution", gSettings.resolution);
        readValue(j, "graphics_preset", gSettings.graphicsPreset);

        gSettings.fov = std::clamp(gSettings.fov, 60.0f, 140.0f);
        if (!std::isfinite(gSettings.sensitivity) || gSettings.sensitivity < 0.0f)
            gSettings.sensitivity = 0.15f; // R-MOUSE-SENS-01
        gSettings.equippedSlot = std::clamp(gSettings.equippedSlot, 0, 10);
        CAMERA_SENS = gSettings.sensitivity;
        gBloodFXEnabled = gSettings.bloodFX;
        return true;
    } catch (const std::exception& e) {
        printf("[PLAYER SETTINGS] load failed: %s\n", e.what());
        return false;
    }
}

bool SavePlayerSettings(const std::string& account)
{
    const std::string path = MimitaPaths::profilePath(profileRelativePath(account));
    json root = json::object();

    {
        std::string existing;
        if (MimitaPaths::readText(path, existing)) {
            try { root = json::parse(existing); } catch (...) { root = json::object(); }
        }
    }

    json& j = root["settings"];
    j["fov"] = gSettings.fov;
    j["master_volume"] = gSettings.masterVolume;
    j["music_volume"] = gSettings.musicVolume;
    j["sfx_volume"] = gSettings.sfxVolume;
    j["sensitivity"] = gSettings.sensitivity;
    j["equipped_slot"] = gSettings.equippedSlot;
    j["outfit_png"] = gSettings.outfitPath;
    j["avatar_name"] = gSettings.avatarName;
    j["character_name"] = gSettings.characterName;
    j["collision_seam_tolerance"] = gSettings.collisionSeamTolerance;
    j["collision_movement_bias"] = gSettings.collisionMovementBias;
    j["weapon_sway_strength"] = gSettings.weaponSwayStrength;
    j["weapon_aim_follow_speed"] = gSettings.weaponAimFollowSpeed;
    j["weapon_recoil_strength"] = gSettings.weaponRecoilStrength;
    j["weapon_weight"] = gSettings.weaponWeight;
    j["weapon_recoil_decay"] = gSettings.weaponRecoilDecay;
    j["freecam_speed"] = gSettings.freecamSpeed;
    j["music_muted"] = gSettings.musicMuted;
    j["debug_combat"] = gSettings.debugCombat;
    j["bloodfx"] = gSettings.bloodFX;
    j["resolution"] = gSettings.resolution;
    j["graphics_preset"] = gSettings.graphicsPreset;

    std::string error;
    if (!MimitaPaths::writeTextAtomic(path, root.dump(2) + "\n", &error)) {
        printf("[PLAYER SETTINGS] save failed: %s\n", error.c_str());
        return false;
    }
    return true;
}
