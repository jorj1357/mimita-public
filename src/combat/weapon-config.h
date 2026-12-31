#pragma once

#include <string>
#include <unordered_map>
#include <chrono>
#include <filesystem>
#include <glm/glm.hpp>

struct WeaponFireAnim {
    float duration = 0.12f;
    glm::vec3 positionOffset{0.0f};
    glm::vec3 rotationOffset{0.0f};
    bool recover = true;
};

struct WeaponReloadPose {
    glm::vec3 position{0.0f};
    glm::vec3 rotation{0.0f};
};

struct WeaponAdsConfig {
    bool enabled = false;
    glm::vec3 positionOffset{0.0f};
    glm::vec3 rotationDegrees{0.0f};
    float blendRate = 16.0f;
    // Preferred ADS blend duration in seconds (time to ~95%). When > 0 this
    // overrides blendRate with rate = 3 / blendSeconds for the camera and body
    // gesture blend so both stay in lockstep.
    float blendSeconds = 0.0f;
    float fov = 0.0f;
};

struct WeaponViewModelConfig {
    std::string modelPath; // empty = use weapon definition's modelPath
    glm::vec3 positionOffset{0.35f, -0.75f, -0.35f};
    glm::vec3 rotationDegrees{0.0f};
    glm::vec3 scale{1.0f};
    bool enabled = true;

    glm::vec3 color{1.0f};  // tint override (only from viewmodel section)

    WeaponFireAnim fireAnim;
    WeaponReloadPose reloadPose;
    WeaponAdsConfig ads;
    bool hasFireAnim = false;
    bool hasReloadPose = false;
};

class WeaponConfig {
public:
    static WeaponConfig& instance();

    const WeaponViewModelConfig* get(const std::string& weaponId) const;
    void pollHotReload();
    void reloadNow();
    // R-TDM-LUAU-WEAPON-01: editable Luau weapon viewmodel/animation overlay.
    // Overrides are checked before the JSON-loaded configs; clearing restores
    // the documented baseline without touching on-disk files.
    void setOverride(const std::string& weaponId,
                     const WeaponViewModelConfig& cfg);
    bool clearOverride(const std::string& weaponId);
    void clearOverrides();

private:
    WeaponConfig();
    void load();

    std::unordered_map<std::string, WeaponViewModelConfig> mConfigs;
    std::unordered_map<std::string, WeaponViewModelConfig> mOverrides;
    std::string mLastSignature;
    std::chrono::steady_clock::time_point mLastCheckTime;
    float mPollInterval = 0.25f;
    bool mLoaded = false;
};
