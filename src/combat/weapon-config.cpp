#include "weapon-config.h"

#include <algorithm>
#include <cstdio>
#include <fstream>

#include <nlohmann/json.hpp>

#include "devtools/terminal.h"
#include "weapon-json-config.h"
#include "perf/perf-spike.h"

using json = nlohmann::json;

static const char* CONFIG_SOURCE = "config/weapons/";

WeaponConfig& WeaponConfig::instance() {
    static WeaponConfig cfg;
    return cfg;
}

static WeaponViewModelConfig parseOne(const json& root) {
    WeaponViewModelConfig cfg;
    if (root.contains("model") && root["model"].is_object())
        cfg.modelPath = root["model"].value("path", "");

    if (root.contains("viewmodel") && root["viewmodel"].is_object()) {
        auto& vm = root["viewmodel"];
        cfg.enabled = vm.value("enabled", true);
        if (vm.contains("position") && vm["position"].is_array() && vm["position"].size() >= 3)
            cfg.positionOffset = glm::vec3((float)vm["position"][0], (float)vm["position"][1], (float)vm["position"][2]);
        if (vm.contains("rotation_degrees") && vm["rotation_degrees"].is_array() && vm["rotation_degrees"].size() >= 3)
            cfg.rotationDegrees = glm::vec3((float)vm["rotation_degrees"][0], (float)vm["rotation_degrees"][1], (float)vm["rotation_degrees"][2]);
        if (vm.contains("scale") && vm["scale"].is_array() && vm["scale"].size() >= 3)
            cfg.scale = glm::vec3((float)vm["scale"][0], (float)vm["scale"][1], (float)vm["scale"][2]);
        if (vm.contains("color") && vm["color"].is_array() && vm["color"].size() >= 3)
            cfg.color = glm::vec3((float)vm["color"][0], (float)vm["color"][1], (float)vm["color"][2]);
    }

    if (root.contains("ads") && root["ads"].is_object()) {
        const auto& ads = root["ads"];
        cfg.ads.enabled = ads.value("enabled", true);
        if (ads.contains("position") && ads["position"].is_array() && ads["position"].size() >= 3)
            cfg.ads.positionOffset = glm::vec3((float)ads["position"][0], (float)ads["position"][1], (float)ads["position"][2]);
        if (ads.contains("rotation_degrees") && ads["rotation_degrees"].is_array() && ads["rotation_degrees"].size() >= 3)
            cfg.ads.rotationDegrees = glm::vec3((float)ads["rotation_degrees"][0], (float)ads["rotation_degrees"][1], (float)ads["rotation_degrees"][2]);
        cfg.ads.blendRate = std::clamp(ads.value("blend_rate", cfg.ads.blendRate), 1.0f, 60.0f);
        cfg.ads.blendSeconds = std::clamp(ads.value("blend_seconds", cfg.ads.blendSeconds), 0.0f, 2.0f);
        cfg.ads.fov = std::clamp(ads.value("fov", cfg.ads.fov), 0.0f, 180.0f);
    }

    if (root.contains("animations") && root["animations"].is_object()) {
        auto& anims = root["animations"];
        if (anims.contains("fire") && anims["fire"].is_object()) {
            auto& fire = anims["fire"];
            cfg.hasFireAnim = true;
            cfg.fireAnim.duration = fire.value("duration", 0.12f);
            if (fire.contains("position_offset") && fire["position_offset"].is_array() && fire["position_offset"].size() >= 3)
                cfg.fireAnim.positionOffset = glm::vec3((float)fire["position_offset"][0], (float)fire["position_offset"][1], (float)fire["position_offset"][2]);
            if (fire.contains("rotation_offset") && fire["rotation_offset"].is_array() && fire["rotation_offset"].size() >= 3)
                cfg.fireAnim.rotationOffset = glm::vec3((float)fire["rotation_offset"][0], (float)fire["rotation_offset"][1], (float)fire["rotation_offset"][2]);
            cfg.fireAnim.recover = fire.value("recover", true);
        }
        if (anims.contains("reload_pose") && anims["reload_pose"].is_object()) {
            auto& rp = anims["reload_pose"];
            cfg.hasReloadPose = true;
            if (rp.contains("position") && rp["position"].is_array() && rp["position"].size() >= 3)
                cfg.reloadPose.position = glm::vec3((float)rp["position"][0], (float)rp["position"][1], (float)rp["position"][2]);
            if (rp.contains("rotation") && rp["rotation"].is_array() && rp["rotation"].size() >= 3)
                cfg.reloadPose.rotation = glm::vec3((float)rp["rotation"][0], (float)rp["rotation"][1], (float)rp["rotation"][2]);
        }
    }
    return cfg;
}

void WeaponConfig::load() {
    try {
        json fallback;
        const json* rootPtr = nullptr;
        if (WeaponData::hasCachedWeaponDefinitionRoot()) {
            rootPtr = &WeaponData::cachedWeaponDefinitionRoot();
        } else {
            fallback = WeaponData::readWeaponDefinitionRoot();
            rootPtr = &fallback;
        }
        const json& root = *rootPtr;
        std::unordered_map<std::string, WeaponViewModelConfig> candidate;

        for (auto it = root.begin(); it != root.end(); ++it) {
            const std::string& weaponId = it.key();
            if (!it.value().is_object()) continue;
            candidate[weaponId] = parseOne(it.value());
        }

        mConfigs = std::move(candidate);
        mLoaded = true;

        mLastSignature = WeaponData::weaponDefinitionSignature();
        mLastCheckTime = std::chrono::steady_clock::now();

        printf("[WEAPON CONFIG] Loaded %s (%zu weapons)\n", CONFIG_SOURCE, mConfigs.size());
        for (auto& pair : mConfigs) {
            auto& cfg = pair.second;
            printf("[WEAPON CONFIG]   %s: path=%s pos=(%.2f,%.2f,%.2f) rot=(%.1f,%.1f,%.1f) scale=(%.2f,%.2f,%.2f)%s%s\n",
                   pair.first.c_str(),
                   cfg.modelPath.empty() ? "(def)" : cfg.modelPath.c_str(),
                   cfg.positionOffset.x, cfg.positionOffset.y, cfg.positionOffset.z,
                   cfg.rotationDegrees.x, cfg.rotationDegrees.y, cfg.rotationDegrees.z,
                   cfg.scale.x, cfg.scale.y, cfg.scale.z,
                   cfg.hasFireAnim ? " [fire]" : "",
                   cfg.hasReloadPose ? " [reload]" : "");
        }
        Terminal::instance().addLog(std::string("[WEAPON CONFIG] Loaded ") + CONFIG_SOURCE);

    } catch (const std::exception& e) {
        printf("[WEAPON CONFIG ERROR] Failed to parse %s: %s\n", CONFIG_SOURCE, e.what());
        Terminal::instance().addLog(std::string("[WEAPON CONFIG ERROR] ") + e.what());
        if (!mLoaded) {
            mLoaded = true;
        }
    }
}

WeaponConfig::WeaponConfig() {
    load();
}

const WeaponViewModelConfig* WeaponConfig::get(const std::string& weaponId) const {
    auto overrideIt = mOverrides.find(weaponId);
    if (overrideIt != mOverrides.end())
        return &overrideIt->second;
    if (!mLoaded) return nullptr;
    auto it = mConfigs.find(weaponId);
    if (it == mConfigs.end()) return nullptr;
    return &it->second;
}

void WeaponConfig::setOverride(const std::string& weaponId,
                               const WeaponViewModelConfig& cfg)
{
    if (weaponId.empty()) return;
    mOverrides[weaponId] = cfg;
}

bool WeaponConfig::clearOverride(const std::string& weaponId)
{
    return mOverrides.erase(weaponId) > 0;
}

void WeaponConfig::clearOverrides()
{
    mOverrides.clear();
}

void WeaponConfig::reloadNow() {
    load();
}

void WeaponConfig::pollHotReload() {
    if (!mLoaded) {
        load();
        return;
    }

    auto now = std::chrono::steady_clock::now();
    if (std::chrono::duration<float>(now - mLastCheckTime).count() < mPollInterval)
        return;
    mLastCheckTime = now;

    MIMITA_PERF_SCOPE("Config::WeaponViewModelSignature");
    const auto signature = WeaponData::weaponDefinitionSignature();
    if (signature == mLastSignature)
        return;

    printf("[WEAPON CONFIG] Reloaded %s\n", CONFIG_SOURCE);
    Terminal::instance().addLog(std::string("[WEAPON CONFIG] Reloaded ") + CONFIG_SOURCE);
    load();
}
