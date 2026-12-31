#include "weapon-json-config.h"

// 2026-11-28T20:55Z build repair: force a fresh source hash after the shared
// link reported WeaponData::shutdownWeaponFileWatch() undefined. No behavior
// change; the owner's weapon config code is preserved.
#include "weapon-data.h"
#include "weapon-registry.h"
#include "weapon-melee-config.h"
#include "actor-preset-weapons.h"
#include "gamemode/match-roles.h"
#include "../debug/debug-log.h"
#include "../debug/structured-log.h"
#include "../network/network-weapons.h"
#include "../utils/path_utils.h"
#include "../utils/json-file-watch.h"
#include "perf/perf-spike.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <vector>

#include <nlohmann/json.hpp>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace WeaponData {
namespace {

using json = nlohmann::json;

// Resolve config/weapons.json across candidate locations so the file is found
// regardless of the process working directory (launcher runs extract the game
// to a different folder than the repo). Candidates are checked in order.
static std::string resolveWeaponConfigPathOnce()
{
    const char* primary = "config/weapons.json";
    std::error_code ec;
    if (std::filesystem::exists(primary, ec) && !ec)
        return primary;

    char exePath[MAX_PATH];
    const DWORD n = GetModuleFileNameA(nullptr, exePath, MAX_PATH);
    if (n > 0 && n < MAX_PATH)
    {
        const std::filesystem::path exeDir = std::filesystem::path(exePath).parent_path();
        const std::vector<std::string> candidates = {
            (exeDir / "config" / "weapons.json").string(),
            (exeDir.parent_path() / "config" / "weapons.json").string(),
        };
        for (const std::string& c : candidates)
        {
            if (std::filesystem::exists(c, ec) && !ec)
                return c;
        }
    }
    return primary;  // fall back to CWD-relative (may fail -> builtin defaults)
}

const std::string& weaponConfigPath()
{
    static const std::string path = resolveWeaponConfigPathOnce();
    return path;
}

json gWeaponConfigRoot = json::object();
std::string gWeaponConfigSignature;
std::string gLastRejectedSignature;
std::unordered_set<std::string> gBuiltinWeaponIds;
using AnimationFileState = std::pair<std::string, std::filesystem::file_time_type>;
std::vector<AnimationFileState> gAnimationLibraryFiles;
bool gAnimationLibraryStateInitialized = false;

namespace {
std::unique_ptr<JsonFileWatch>& weaponWatchHolder()
{
    // Holder so the generation can destroy the watcher and join its thread on
    // unload; function-local static objects leaked one watcher per swap.
    static std::unique_ptr<JsonFileWatch> watch =
        std::make_unique<JsonFileWatch>(
            std::vector<std::string>{
                resolveAssetPath("config/weapons"),
                resolveAssetPath("config/animations/library")},
            std::chrono::milliseconds(500));
    return watch;
}
}  // namespace

JsonFileWatch& weaponFileWatch()
{
    return *weaponWatchHolder();
}

void pruneUnsetFields(json& value)
{
    if (!value.is_object()) return;
    for (auto it = value.begin(); it != value.end();) {
        if (it.value().is_null()) {
            it = value.erase(it);
        } else {
            pruneUnsetFields(it.value());
            ++it;
        }
    }
}

std::filesystem::path perWeaponDirectory()
{
    return std::filesystem::path(weaponConfigPath()).parent_path() / "weapons";
}

bool readAnimationLibraryState(std::vector<AnimationFileState>& state)
{
    MIMITA_PERF_SCOPE("Config::AnimationLibraryScan");
    state.clear();
    const std::filesystem::path root(resolveAssetPath("config/animations/library"));
    std::error_code ec;
    if (!std::filesystem::is_directory(root, ec))
        return !ec;
    for (std::filesystem::recursive_directory_iterator it(root, ec), end;
         it != end; it.increment(ec)) {
        if (ec) return false;
        if (!it->is_regular_file(ec) || ec) {
            if (ec) return false;
            continue;
        }
        if (it->path().extension() != ".json") continue;
        const auto writeTime = it->last_write_time(ec);
        if (ec) return false;
        state.emplace_back(it->path().generic_string(), writeTime);
    }
    if (ec) return false;
    std::sort(state.begin(), state.end(), [](const auto& a, const auto& b) {
        return a.first < b.first;
    });
    return true;
}

bool animationLibraryChanged()
{
    std::vector<AnimationFileState> current;
    if (!readAnimationLibraryState(current)) return false;
    if (!gAnimationLibraryStateInitialized) {
        gAnimationLibraryFiles = std::move(current);
        gAnimationLibraryStateInitialized = true;
        return false;
    }
    if (current == gAnimationLibraryFiles) return false;
    gAnimationLibraryFiles = std::move(current);
    return true;
}

std::string normalizedToken(std::string value)
{
    value.erase(std::remove_if(value.begin(), value.end(), [](unsigned char c) {
        return c == '_' || c == '-' || c == ' ';
    }), value.end());
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return (char)std::tolower(c);
    });
    return value;
}

bool weaponJsonVec3(const json& root, const char* key, glm::vec3& out)
{
    if (!root.contains(key) || !root[key].is_array() || root[key].size() < 3)
        return false;
    out = glm::vec3(root[key][0].get<float>(), root[key][1].get<float>(), root[key][2].get<float>());
    return true;
}

void weaponJsonFloat(const json& root, const char* key, float& out)
{
    if (root.contains(key) && root[key].is_number())
        out = root[key].get<float>();
}

void weaponJsonInt(const json& root, const char* key, int& out)
{
    if (root.contains(key) && root[key].is_number_integer())
        out = root[key].get<int>();
}

void weaponJsonBool(const json& root, const char* key, bool& out)
{
    if (root.contains(key) && root[key].is_boolean())
        out = root[key].get<bool>();
}

void weaponJsonString(const json& root, const char* key, std::string& out)
{
    if (root.contains(key) && root[key].is_string())
        out = root[key].get<std::string>();
}

void weaponJsonFireMode(const json& root, WeaponDefinition& def)
{
    if (!root.contains("fire_mode") || !root["fire_mode"].is_string())
        return;
    const std::string mode = normalizedToken(root["fire_mode"].get<std::string>());
    if (mode == "automatic" || mode == "auto")
        def.fireMode = WeaponFireMode::Automatic;
    else if (mode == "charge")
        def.fireMode = WeaponFireMode::Charge;
    else
        def.fireMode = WeaponFireMode::SemiAuto;
}

void weaponJsonNetworkMode(const json& root, WeaponDefinition& def)
{
    if (!root.contains("network_mode") || !root["network_mode"].is_string())
        return;
    const std::string mode = normalizedToken(root["network_mode"].get<std::string>());
    def.networkMode = mode == "clientonly"
        ? WeaponNetworkMode::ClientOnly
        : WeaponNetworkMode::Normal;
}

void weaponJsonBehaviorType(const json& root, WeaponDefinition& def)
{
    if (!root.contains("behavior_type") || !root["behavior_type"].is_string())
        return;
    const std::string type = normalizedToken(root["behavior_type"].get<std::string>());
    if (type == "none" || type == "nothing" || type == "empty")
        def.behaviorType = WeaponBehaviorType::None;
    else if (type == "projectile")
        def.behaviorType = WeaponBehaviorType::Projectile;
    else if (type == "godball")
        def.behaviorType = WeaponBehaviorType::Godball;
    else if (type == "melee")
        def.behaviorType = WeaponBehaviorType::Melee;
    else if (type == "swordsword")
        def.behaviorType = WeaponBehaviorType::Swordsword;
    else if (type == "hafs")
        def.behaviorType = WeaponBehaviorType::Hafs;
    else if (type == "quickhit" || type == "quick_hit")
        def.behaviorType = WeaponBehaviorType::QuickHit;
    else if (type == "spyknife" || type == "spy_knife")
        def.behaviorType = WeaponBehaviorType::SpyKnife;
    else if (type == "rocketlauncher" || type == "rocket")
        def.behaviorType = WeaponBehaviorType::RocketLauncher;
    else if (type == "grenadelauncher" || type == "grenade")
        def.behaviorType = WeaponBehaviorType::GrenadeLauncher;
    else
        def.behaviorType = WeaponBehaviorType::Hitscan;
}

void applyWeaponExecutionType(WeaponDefinition& def)
{
    def.executionType = weaponExecutionTypeForBehavior(def.behaviorType);
}

void applyWeaponIdentityJson(WeaponDefinition& def, const json& root)
{
    weaponJsonString(root, "id", def.id);
    weaponJsonString(root, "display_name", def.displayName);
    weaponJsonString(root, "displayName", def.displayName);
    weaponJsonInt(root, "slot", def.slot);
    if (root.contains("model") && root["model"].is_object())
        weaponJsonString(root["model"], "path", def.modelPath);
    if (root.contains("viewmodel") && root["viewmodel"].is_object()) {
        const json& view = root["viewmodel"];
        weaponJsonVec3(view, "position", def.viewModelOffset);
        weaponJsonVec3(view, "rotation_degrees", def.viewModelRotation);
        if (view.contains("attachment") && view["attachment"].is_object()) {
            weaponJsonVec3(view["attachment"], "position", def.attachmentOffset);
            weaponJsonVec3(view["attachment"], "rotation_degrees", def.attachmentRotation);
        }
        if (view.contains("scale") && view["scale"].is_number())
            def.weaponScale = view["scale"].get<float>();
        else if (view.contains("scale") && view["scale"].is_array() && view["scale"].size() >= 1)
            def.weaponScale = view["scale"][0].get<float>();
    }
}

void applyWeaponStatsJson(WeaponDefinition& def, const json& root)
{
    weaponJsonInt(root, "damage_animation_mode", def.damageAnimationMode);
    weaponJsonFloat(root, "damage", def.damage);
    weaponJsonFloat(root, "damage_scale", def.damageScale);
    weaponJsonFloat(root, "headshot_multiplier", def.headshotMultiplier);
    weaponJsonFloat(root, "fire_delay", def.fireDelay);
    weaponJsonFloat(root, "reload_time", def.reloadTime);
    weaponJsonInt(root, "magazine_size", def.magazineSize);
    weaponJsonInt(root, "reserve_ammo", def.reserveSize);
    weaponJsonInt(root, "pellet_count", def.pelletCount);
    weaponJsonFloat(root, "spread", def.spread);
    weaponJsonBool(root, "square_spread", def.squareSpread);
    weaponJsonFloat(root, "recoil", def.recoil);
    weaponJsonFloat(root, "projectile_speed", def.projectileSpeed);
    weaponJsonFloat(root, "projectile_radius", def.projectileRadius);
    weaponJsonFloat(root, "projectile_lifetime", def.projectileLifetime);
    weaponJsonFireMode(root, def);
    weaponJsonNetworkMode(root, def);
    weaponJsonBehaviorType(root, def);
    weaponJsonBool(root, "hitscan", def.hitscan);
    weaponJsonFloat(root, "beam_thickness", def.beamThickness);
    weaponJsonFloat(root, "beam_world_thickness", def.beamWorldThickness);
    weaponJsonBool(root, "uses_physics_projectile", def.usesPhysicsProjectile);
    weaponJsonString(root, "pose_id", def.poseId);
    weaponJsonString(root, "animation_profile", def.animationProfile);
    if (def.animationProfile.empty() && root.contains("animation") &&
        root["animation"].is_object() && root["animation"].contains("profile") &&
        root["animation"]["profile"].is_string()) {
        def.animationProfile = root["animation"]["profile"].get<std::string>();
    }
}

void applyWeaponRecoilJson(WeaponDefinition& def, const json& root)
{
    const char* keyName = root.contains("recoil_definition")
        ? "recoil_definition" : "recoil";
    if (!root.contains(keyName) || !root[keyName].is_object())
        return;
    const json& r = root[keyName];
    weaponJsonBool(r, "enabled", def.recoilDefinition.enabled);
    weaponJsonFloat(r, "pitch_per_shot", def.recoilDefinition.pitchPerShot);
    weaponJsonFloat(r, "yaw_per_shot", def.recoilDefinition.yawPerShot);
    weaponJsonFloat(r, "roll_per_shot", def.recoilDefinition.rollPerShot);
    weaponJsonFloat(r, "accumulation_per_shot", def.recoilDefinition.accumulationPerShot);
    weaponJsonFloat(r, "max_accumulation", def.recoilDefinition.maxAccumulation);
    weaponJsonFloat(r, "recovery_delay", def.recoilDefinition.recoveryDelay);
    weaponJsonFloat(r, "recovery_rate", def.recoilDefinition.recoveryRate);
    weaponJsonFloat(r, "camera_scale", def.recoilDefinition.cameraScale);
    weaponJsonFloat(r, "camera_ads_scale", def.recoilDefinition.cameraAdsScale);
    weaponJsonFloat(r, "camera_recovery_rate", def.recoilDefinition.cameraRecoveryRate);
    weaponJsonFloat(r, "viewmodel_back_per_shot", def.recoilDefinition.viewmodelBackPerShot);
    weaponJsonFloat(r, "viewmodel_pitch_per_shot", def.recoilDefinition.viewmodelPitchPerShot);
    weaponJsonFloat(r, "viewmodel_yaw_per_shot", def.recoilDefinition.viewmodelYawPerShot);
    weaponJsonFloat(r, "viewmodel_roll_per_shot", def.recoilDefinition.viewmodelRollPerShot);
    weaponJsonFloat(r, "viewmodel_recovery_rate", def.recoilDefinition.viewmodelRecoveryRate);
    weaponJsonFloat(r, "viewmodel_ads_scale", def.recoilDefinition.viewmodelAdsScale);
    weaponJsonFloat(r, "arm_pitch_per_shot", def.recoilDefinition.armPitchPerShot);
    weaponJsonFloat(r, "arm_yaw_per_shot", def.recoilDefinition.armYawPerShot);
    weaponJsonFloat(r, "arm_roll_per_shot", def.recoilDefinition.armRollPerShot);
    weaponJsonFloat(r, "arm_recovery_rate", def.recoilDefinition.armRecoveryRate);
    weaponJsonFloat(r, "arm_ads_scale", def.recoilDefinition.armAdsScale);

    auto& rdef = def.recoilDefinition;
    rdef.accumulationPerShot = std::max(0.0f, rdef.accumulationPerShot);
    rdef.maxAccumulation = std::max(0.0f, rdef.maxAccumulation);
    rdef.recoveryDelay = std::max(0.0f, rdef.recoveryDelay);
    rdef.recoveryRate = std::max(0.0f, rdef.recoveryRate);
    rdef.cameraRecoveryRate = std::max(0.0f, rdef.cameraRecoveryRate);
    rdef.viewmodelRecoveryRate = std::max(0.0f, rdef.viewmodelRecoveryRate);
    rdef.armRecoveryRate = std::max(0.0f, rdef.armRecoveryRate);
}

void applyWeaponProjectileImpactJson(WeaponDefinition& def, const json& root)
{
    // Top-level keys win; custom_params act as a fallback, matching knockback.
    const auto readFloatKey = [&root](const char* key, float& out) {
        if (root.contains(key) && root[key].is_number())
            out = root[key].get<float>();
        else if (root.contains("custom_params") && root["custom_params"].is_object() &&
                 root["custom_params"].contains(key) &&
                 root["custom_params"][key].is_number())
            out = root["custom_params"][key].get<float>();
    };
    readFloatKey("projectile_mass", def.projectileMass);
    readFloatKey("projectile_density", def.projectileDensity);
    readFloatKey("projectile_base_radius", def.projectileBaseRadius);
    readFloatKey("penetration_scale", def.penetrationScale);
    float penetration = (float)def.penetrationCount;
    readFloatKey("penetration_count", penetration);
    def.penetrationCount = std::max(1, (int)std::lround(penetration));
    float shape = (float)def.projectileShapeId;
    readFloatKey("projectile_shape", shape);
    def.projectileShapeId = (uint32_t)std::max(0.0f, shape);

    // Shared physical world-impact profile. The masterlist resolver merges
    // defaults + named profile + weapon override into this object before this
    // parser runs. Mass is derived from density and volume when the profile
    // does not author it.
    if (root.contains("world_impact") && root["world_impact"].is_object())
    {
        const json& wi = root["world_impact"];
        const auto readProfileFloat = [&wi](const char* key, float& out) {
            if (wi.contains(key) && wi[key].is_number())
                out = wi[key].get<float>();
        };
        float mass = -1.0f;
        float density = -1.0f;
        float diameter = -1.0f;
        float radius = -1.0f;
        float speed = -1.0f;
        float penetrationM = -1.0f;
        readProfileFloat("mass_kg", mass);
        readProfileFloat("density_kg_m3", density);
        readProfileFloat("diameter_m", diameter);
        readProfileFloat("radius_m", radius);
        readProfileFloat("speed_mps", speed);
        readProfileFloat("penetration_m", penetrationM);
        if (radius < 0.0f && diameter > 0.0f)
            radius = diameter * 0.5f;
        if (mass < 0.0f && density > 0.0f && radius > 0.0f)
            mass = density * (4.0f / 3.0f) * 3.14159265358979323846f *
                   radius * radius * radius;
        if (mass >= 0.0f) def.worldImpactMassKg = mass;
        if (density >= 0.0f) def.worldImpactDensityKgM3 = density;
        if (radius >= 0.0f) def.worldImpactRadiusM = radius;
        if (speed >= 0.0f) def.worldImpactSpeedMps = speed;
        if (penetrationM >= 0.0f) def.worldImpactPenetrationM = penetrationM;
        float profileShape = -1.0f;
        readProfileFloat("shape", profileShape);
        if (profileShape >= 0.0f)
            def.projectileShapeId = (uint32_t)profileShape;
    }
}

void applyWeaponKnockbackJson(WeaponDefinition& def, const json& root)
{
    // Top-level keys win; custom_params act as the legacy fallback.
    const auto readKb = [&root](const char* key, float& out) {
        if (root.contains(key) && root[key].is_number())
            out = root[key].get<float>();
        else if (root.contains("custom_params") && root["custom_params"].is_object() &&
                 root["custom_params"].contains(key) &&
                 root["custom_params"][key].is_number())
            out = root["custom_params"][key].get<float>();
    };
    readKb("shooter_knockback", def.shooterKnockback);
    readKb("shooter_knockback_vertical", def.shooterKnockbackVertical);
    readKb("self_impulse_multiplier", def.selfImpulseMultiplier);
    readKb("victim_knockback", def.victimKnockback);
    readKb("victim_knockback_per_damage", def.victimKnockbackPerDamage);
    readKb("victim_knockback_vertical_fraction", def.victimKnockbackVerticalFraction);
    readKb("enemy_impulse_multiplier", def.enemyImpulseMultiplier);
}

void applyWeaponSoundJson(WeaponDefinition& def, const json& root)
{
    if (root.contains("sound") && root["sound"].is_object()) {
        const json& sound = root["sound"];
        weaponJsonString(sound, "shoot", def.soundShoot);
        weaponJsonString(sound, "reload", def.soundReload);
        weaponJsonString(sound, "hit", def.soundHit);
        weaponJsonString(sound, "dry_fire", def.soundDryFire);
        weaponJsonString(sound, "equip", def.soundEquip);
        def.soundPitchVariation = sound.value("pitch_variation", def.soundPitchVariation);
        def.soundVolumeVariation = sound.value("volume_variation", def.soundVolumeVariation);
        def.soundVolume = sound.value("volume", def.soundVolume);
        def.soundPitch = sound.value("pitch", def.soundPitch);
        def.soundStartSeconds = sound.value("start_seconds", def.soundStartSeconds);
        def.soundEndSeconds = sound.value("end_seconds", def.soundEndSeconds);
        def.soundRetrigger = sound.value("retrigger", def.soundRetrigger);
    }
    def.soundPitch = root.value("fireSoundPitch", def.soundPitch);
    def.soundStartSeconds = root.value("fireSoundStartSeconds", def.soundStartSeconds);
    def.soundEndSeconds = root.value("fireSoundEndSeconds", def.soundEndSeconds);
    def.soundRetrigger = root.value("fireSoundRetrigger", def.soundRetrigger);
}

void applyWeaponCustomParamsJson(WeaponDefinition& def, const json& root)
{
    if (root.contains("custom_params") && root["custom_params"].is_object()) {
        for (auto it = root["custom_params"].begin(); it != root["custom_params"].end(); ++it) {
            if (it.value().is_number())
                def.customParams[it.key()] = it.value().get<float>();
        }
    }
}

void applyWeaponGrenadeEffectJson(WeaponDefinition& def, const json& root)
{
    if (!root.contains("grenade_effect") || !root["grenade_effect"].is_object())
        return;
    const json& effect = root["grenade_effect"];
    WeaponGrenadeEffect& out = def.grenadeEffect;
    out.enabled = effect.value("enabled", true);
    const std::string kind = normalizedToken(effect.value("area_kind", std::string{}));
    if (kind == "fire") out.areaKind = WeaponGrenadeAreaKind::Fire;
    else if (kind == "smoke") out.areaKind = WeaponGrenadeAreaKind::Smoke;
    else if (kind == "darkbang" || kind == "flash") out.areaKind = WeaponGrenadeAreaKind::DarkBang;
    else out.areaKind = WeaponGrenadeAreaKind::None;
    out.radius = std::max(0.0f, effect.value("radius", out.radius));
    out.height = std::max(0.0f, effect.value("height", out.height));
    // Ticks are authoritative. The legacy *_seconds fields are accepted only as
    // a load-time convenience and are converted immediately.
    if (effect.contains("duration_ticks"))
        out.durationTicks = std::max(0,
            effect.value("duration_ticks", out.durationTicks));
    else if (effect.contains("duration_seconds"))
        out.durationTicks = std::max(0, (int)std::lround(
            effect.value("duration_seconds", 0.0f) * 60.0f));
    if (effect.contains("fuse_ticks"))
        out.fuseTicks = std::max(1, effect.value("fuse_ticks", out.fuseTicks));
    else if (effect.contains("fuse_seconds"))
        out.fuseTicks = std::max(1, (int)std::lround(
            effect.value("fuse_seconds", 2.0f) * 60.0f));
    out.damagePerTick = std::max(0, effect.value("damage_per_tick", out.damagePerTick));
    out.damageIntervalTicks = std::max(1, effect.value("damage_interval_ticks", out.damageIntervalTicks));
    out.damagesEnemiesOnly = effect.value("damages_enemies_only", out.damagesEnemiesOnly);
    out.spawnsAreaEffect = effect.value("spawns_area_effect",
        out.areaKind != WeaponGrenadeAreaKind::None);
    out.directEffectDistance = std::max(0.0f,
        effect.value("direct_effect_distance", out.directEffectDistance));
    out.maxEffectDistance = std::max(out.directEffectDistance,
        effect.value("max_effect_distance", out.maxEffectDistance));
    out.notLookingMultiplier = std::clamp(
        effect.value("not_looking_multiplier", out.notLookingMultiplier), 0.0f, 1.0f);
    out.noLineOfSightMultiplier = std::clamp(
        effect.value("no_line_of_sight_multiplier", out.noLineOfSightMultiplier), 0.0f, 1.0f);
    out.visualTicks = std::max(0, effect.value("visual_ticks", out.visualTicks));
    out.visualRadius = std::max(0.0f, effect.value("visual_radius", out.visualRadius));
    out.visualAlphaStart = std::clamp(
        effect.value("visual_alpha_start", out.visualAlphaStart), 0.0f, 1.0f);
    out.visualAlphaEnd = std::clamp(
        effect.value("visual_alpha_end", out.visualAlphaEnd), 0.0f, 1.0f);
    if (effect.contains("visual_color_rgb") &&
        effect["visual_color_rgb"].is_array() &&
        effect["visual_color_rgb"].size() >= 3) {
        out.visualColorR = std::clamp(
            effect["visual_color_rgb"][0].get<float>(), 0.0f, 1.0f);
        out.visualColorG = std::clamp(
            effect["visual_color_rgb"][1].get<float>(), 0.0f, 1.0f);
        out.visualColorB = std::clamp(
            effect["visual_color_rgb"][2].get<float>(), 0.0f, 1.0f);
    }
    out.cameraOverlay = effect.value("camera_overlay", out.cameraOverlay);
    out.audioOnApply = effect.value("audio_on_apply", out.audioOnApply);
}

void applyWeaponRenderJson(WeaponDefinition& def, const json& root)
{
    if (root.contains("render") && root["render"].is_object()) {
        const json& render = root["render"];
        weaponJsonVec3(render, "color", def.tint);
        if (render.contains("projectile") && render["projectile"].is_object()) {
            const json& projectile = render["projectile"];
            if (projectile.contains("model") && projectile["model"].is_string())
                def.projectileModelPath = projectile["model"].get<std::string>();
            if (projectile.contains("facingAxis") && projectile["facingAxis"].is_string())
                def.projectileFacingAxis = projectile["facingAxis"].get<std::string>();
            weaponJsonVec3(projectile, "scale", def.projectileModelScale);
            weaponJsonVec3(projectile, "rotationDegrees", def.projectileModelRotation);
            weaponJsonVec3(projectile, "offset", def.projectileModelOffset);
            if (projectile.contains("smokeTexture") && projectile["smokeTexture"].is_string())
                def.projectileSmokeTexture = projectile["smokeTexture"].get<std::string>();
        }
        if (render.contains("explosion") && render["explosion"].is_object()) {
            const json& explosion = render["explosion"];
            if (explosion.contains("markTexture") && explosion["markTexture"].is_string())
                def.explosionMarkTexture = explosion["markTexture"].get<std::string>();
            if (explosion.contains("shockwaveModel") && explosion["shockwaveModel"].is_string())
                def.explosionShockwaveModel = explosion["shockwaveModel"].get<std::string>();
            if (explosion.contains("shockwaveTexture") && explosion["shockwaveTexture"].is_string())
                def.explosionShockwaveTexture = explosion["shockwaveTexture"].get<std::string>();
            if (explosion.contains("shockwaveScale") && explosion["shockwaveScale"].is_number())
                def.explosionShockwaveScale = explosion["shockwaveScale"].get<float>();
            if (explosion.contains("shockwaveLifetimeSeconds") && explosion["shockwaveLifetimeSeconds"].is_number())
                def.explosionShockwaveLifetime = explosion["shockwaveLifetimeSeconds"].get<float>();
            if (explosion.contains("shockwaveStartRotationDeg") && explosion["shockwaveStartRotationDeg"].is_number())
                def.explosionShockwaveStartRotationDeg = explosion["shockwaveStartRotationDeg"].get<float>();
            if (explosion.contains("shockwaveEndRotationDeg") && explosion["shockwaveEndRotationDeg"].is_number())
                def.explosionShockwaveEndRotationDeg = explosion["shockwaveEndRotationDeg"].get<float>();
            if (explosion.contains("shockwaveStartScale") && explosion["shockwaveStartScale"].is_number())
                def.explosionShockwaveStartScale = explosion["shockwaveStartScale"].get<float>();
            else
                def.explosionShockwaveStartScale = def.explosionShockwaveScale;
            if (explosion.contains("shockwaveEndScale") && explosion["shockwaveEndScale"].is_number())
                def.explosionShockwaveEndScale = explosion["shockwaveEndScale"].get<float>();
            else
                def.explosionShockwaveEndScale = def.explosionShockwaveStartScale;
            if (explosion.contains("shockwaveStartAlpha") && explosion["shockwaveStartAlpha"].is_number())
                def.explosionShockwaveStartAlpha = explosion["shockwaveStartAlpha"].get<float>();
            if (explosion.contains("shockwaveEndAlpha") && explosion["shockwaveEndAlpha"].is_number())
                def.explosionShockwaveEndAlpha = explosion["shockwaveEndAlpha"].get<float>();
            weaponJsonVec3(explosion, "shockwaveStartColor", def.explosionShockwaveStartColor);
            weaponJsonVec3(explosion, "shockwaveEndColor", def.explosionShockwaveEndColor);
            weaponJsonBool(explosion, "shockwaveModelNormalize", def.explosionShockwaveNormalize);
            weaponJsonFloat(explosion, "shockwaveModelBaseScale", def.explosionShockwaveModelBaseScale);
            if (explosion.contains("shockwaveRandomRotationMinDeg") && explosion["shockwaveRandomRotationMinDeg"].is_number())
                def.explosionShockwaveRandomRotationMinDeg = explosion["shockwaveRandomRotationMinDeg"].get<float>();
            if (explosion.contains("shockwaveRandomRotationMaxDeg") && explosion["shockwaveRandomRotationMaxDeg"].is_number())
                def.explosionShockwaveRandomRotationMaxDeg = explosion["shockwaveRandomRotationMaxDeg"].get<float>();
        }
    }
    else if (root.contains("color") && root["color"].is_array())
        weaponJsonVec3(root, "color", def.tint);
}

// Parses the optional data-driven Melee move-set component and publishes it in
// the process-wide registry keyed by the definition id. A definition without
// this component is unaffected.
void applyWeaponMeleeJson(WeaponDefinition& def, const json& root)
{
    MeleeMoveSet moveSet;
    if (parseMeleeMoveSet(def.id, root, moveSet))
        MeleeMoveSetRegistry::instance().set(std::move(moveSet));
}

void applyWeaponArmRagdollJson(WeaponDefinition& def, const json& root)
{
    if (!root.contains("components") || !root["components"].is_object())
        return;
    const json& components = root["components"];
    if (!components.contains("melee") || !components["melee"].is_object())
        return;
    const json& melee = components["melee"];
    if (!melee.contains("arm_ragdoll") || !melee["arm_ragdoll"].is_object())
        return;
    const json& arm = melee["arm_ragdoll"];
    ArmRagdollConfig& cfg = def.armRagdoll;
    cfg.enabled = arm.value("enabled", false);
    cfg.actionScoped = arm.value("action_scoped", false);
    cfg.movementSteer = std::clamp(
        arm.value("movement_steer", 0.0f), 0.0f, 1.0f);
    cfg.downwardBias = std::clamp(
        arm.value("downward_bias", 0.0f), 0.0f, 2.0f);
    cfg.extendStrength = std::clamp(
        arm.value("extend_strength", cfg.extendStrength), 0.0f, 10000.0f);
    cfg.extendMaxSpeed = std::clamp(
        arm.value("extend_max_speed", cfg.extendMaxSpeed), 0.0f, 2000.0f);
    cfg.maxStretch = std::clamp(
        arm.value("max_stretch", cfg.maxStretch), 0.0f, 3.0f);
    cfg.stretchForce = std::clamp(
        arm.value("stretch_force", cfg.stretchForce), 0.0f, 10000.0f);
    cfg.weakLookStrength = std::clamp(
        arm.value("weak_look_strength", cfg.weakLookStrength), 0.0f, 1000.0f);
    cfg.angularDamping = std::clamp(
        arm.value("angular_damping", cfg.angularDamping), 0.0f, 1000.0f);
    cfg.gravityScale = std::clamp(
        arm.value("gravity_scale", cfg.gravityScale), 0.0f, 10.0f);

    cfg.worldCollision = arm.value("world_collision", cfg.worldCollision);
    cfg.selfCollision = arm.value("self_collision", cfg.selfCollision);
    cfg.capsuleRadius = arm.value("capsule_radius", cfg.capsuleRadius);
    cfg.capsuleHalfHeight = arm.value("capsule_half_height", cfg.capsuleHalfHeight);
    weaponJsonVec3(arm, "capsule_offset", cfg.capsuleOffset);
    weaponJsonVec3(arm, "aim_rotation_degrees", cfg.aimRotationDegrees);
}

void applyWeaponMeleeContactJson(WeaponDefinition& def, const json& root)
{
    if (!root.contains("melee_contact") || !root["melee_contact"].is_object())
        return;
    const json& contact = root["melee_contact"];
    def.meleeContact.enabled = contact.value("enabled", false);
    def.meleeContact.useWeaponCollisionHitbox =
        contact.value("use_weapon_collision_hitbox", false);
    def.meleeContact.claimToleranceM = std::max(0.0f,
        contact.value("claim_tolerance_m", 0.75f));
    def.meleeContact.targetRadiusM = std::max(0.05f,
        contact.value("target_radius_m", 0.9f));
    def.meleeContact.maxReachM = std::max(0.0f,
        contact.value("max_reach_m", 0.0f));
    def.meleeContact.claimBatchTicks = std::max(1,
        contact.value("claim_batch_ticks", 6));
    def.meleeContact.occlusion = contact.value("occlusion", true);
    def.meleeContact.damageScale = std::max(0.0f,
        contact.value("damage_scale", 1.0f));
    def.meleeContact.forceScale = std::max(0.0f,
        contact.value("force_scale", 1.0f));
}

void applyWeaponJson(WeaponDefinition& def, const json& root){
    if (!root.is_object())
        return;
    applyWeaponIdentityJson(def, root);
    applyWeaponStatsJson(def, root);
    applyWeaponRecoilJson(def, root);
    weaponJsonBehaviorType(root, def);
    applyWeaponExecutionType(def);
    applyWeaponSoundJson(def, root);
    applyWeaponCustomParamsJson(def, root);
    applyWeaponGrenadeEffectJson(def, root);
    applyWeaponKnockbackJson(def, root);
    applyWeaponProjectileImpactJson(def, root);
    applyWeaponRenderJson(def, root);
    applyWeaponMeleeJson(def, root);
    applyWeaponArmRagdollJson(def, root);
    applyWeaponMeleeContactJson(def, root);

}

} // namespace

void shutdownWeaponFileWatch()
{
    // Called by whole-game-entry.cpp on generation unload. See the matching
    // note in player-avatar-animations.cpp: skipping this TU while its caller
    // recompiles produces an undefined-symbol link failure.
    weaponWatchHolder().reset();
}

std::string weaponDefinitionSignature()
{
    MIMITA_PERF_SCOPE("Config::WeaponDefinitionSignature");
    std::vector<std::filesystem::path> files{
        weaponConfigPath(), perWeaponDirectory() / "masterlist" / "weapon-masterlist.json"};
    const auto dir = perWeaponDirectory();
    std::error_code ec;
    if (std::filesystem::is_directory(dir, ec)) {
        for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
            if (ec) break;
            if (entry.is_directory()) {
                const auto file = entry.path() / "config.json";
                if (std::filesystem::is_regular_file(file)) files.push_back(file);
            }
        }
    }
    std::sort(files.begin(), files.end());
    std::string result;
    for (const auto& file : files) {
        const auto stamp = std::filesystem::last_write_time(file, ec);
        result += file.generic_string() + ":";
        result += ec ? "missing" : std::to_string(stamp.time_since_epoch().count());
        result += ";";
        ec.clear();
    }
    return result;
}

nlohmann::json readWeaponDefinitionRoot()
{
    MIMITA_PERF_SCOPE("Config::WeaponDefinitionRead");
    json root = json::object();
    std::ifstream aggregate(weaponConfigPath());
    if (aggregate.is_open()) {
        root = json::parse(aggregate, nullptr, true, true);
        if (!root.is_object())
            throw std::runtime_error("aggregate weapon config must be an object");
    }

    const auto dir = perWeaponDirectory();
    const auto masterPath = dir / "masterlist" / "weapon-masterlist.json";
    json fields;
    json rules;
    json impactDefaults = json::object();
    json impactProfiles = json::object();
    if (std::ifstream master(masterPath); master.is_open()) {
        const json spec = json::parse(master, nullptr, true, true);
        fields = spec.at("fields");
        rules = spec.at("rules");
        if (spec.contains("world_impact_defaults") &&
            spec["world_impact_defaults"].is_object())
            impactDefaults = spec["world_impact_defaults"];
        if (spec.contains("world_impact_profiles") &&
            spec["world_impact_profiles"].is_object())
            impactProfiles = spec["world_impact_profiles"];
        if (!fields.is_array())
            throw std::runtime_error("weapon masterlist fields must be an array");
    } else {
        throw std::runtime_error("weapon masterlist missing: " + masterPath.string());
    }

    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec)) return root;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (ec) throw std::runtime_error("cannot enumerate per-weapon configs");
        if (!entry.is_directory()) continue;
        const auto file = entry.path() / "config.json";
        if (!std::filesystem::is_regular_file(file)) continue;
        std::ifstream stream(file);
        json definition = json::parse(stream, nullptr, true, true);
        if (!definition.is_object())
            throw std::runtime_error(file.string() + " must contain an object");
        const std::string id = entry.path().filename().string();
        if (!definition.contains("id") || !definition["id"].is_string() ||
            definition["id"].get<std::string>() != id)
            throw std::runtime_error(file.string() + " id must match its directory");

        // Resolve the shared physical world-impact profile before validation so
        // the parser sees one merged object. Precedence:
        // master defaults < named profile < weapon world_impact override.
        {
            json resolved = impactDefaults;
            if (definition.contains("world_impact_profile") &&
                !definition["world_impact_profile"].is_null())
            {
                if (!definition["world_impact_profile"].is_string())
                    throw std::runtime_error(file.string() +
                        " world_impact_profile must be a string or null");
                const std::string profileName =
                    definition["world_impact_profile"].get<std::string>();
                const auto profile = impactProfiles.find(profileName);
                if (profile == impactProfiles.end() || !profile->is_object())
                    throw std::runtime_error(file.string() +
                        " unknown world_impact_profile: " + profileName);
                for (auto it = profile->begin(); it != profile->end(); ++it)
                    resolved[it.key()] = it.value();
            }
            if (definition.contains("world_impact") &&
                definition["world_impact"].is_object())
                for (auto it = definition["world_impact"].begin();
                     it != definition["world_impact"].end(); ++it)
                    resolved[it.key()] = it.value();
            if (!resolved.empty())
                definition["world_impact"] = resolved;
        }

        if (definition.contains("damage_animation_mode") &&
            !definition["damage_animation_mode"].is_null() &&
            (!definition["damage_animation_mode"].is_number_integer() ||
             (definition["damage_animation_mode"] != 1 &&
              definition["damage_animation_mode"] != 2)))
            throw std::runtime_error(file.string() +
                " damage_animation_mode must be 1, 2, or null");
        if (fields.is_array()) {
            for (const auto& field : fields) {
                const std::string name = field.get<std::string>();
                const json& rule = rules.at(name);
                if (!definition.contains(name)) {
                    if (rule.value("required", true))
                        throw std::runtime_error(file.string() + " missing masterlist field: " + name);
                    continue;
                }
                const json& value = definition[name];
                if (value.is_null()) {
                    if (!rule.value("nullable", false))
                        throw std::runtime_error(file.string() + " field cannot be null: " + name);
                } else {
                    const std::string type = value.is_boolean() ? "boolean" :
                        value.is_number() ? "number" : value.is_string() ? "string" :
                        value.is_array() ? "array" : value.is_object() ? "object" : "invalid";
                    if (std::find(rule["types"].begin(), rule["types"].end(), type) ==
                        rule["types"].end())
                        throw std::runtime_error(file.string() + " wrong type for field: " + name);
                }
            }
            for (auto it = definition.begin(); it != definition.end(); ++it) {
                if (std::find(fields.begin(), fields.end(), it.key()) == fields.end())
                    throw std::runtime_error(file.string() + " unknown field: " + it.key());
            }
        }
        pruneUnsetFields(definition);
        root[id] = std::move(definition); // per-weapon file is authoritative
    }
    return root;
}

void loadWeaponJsonConfig()
{
    try {
        json candidate = readWeaponDefinitionRoot();
        gWeaponConfigRoot = std::move(candidate);
        gWeaponConfigSignature = weaponDefinitionSignature();
        gLastRejectedSignature.clear();
        invalidateMeleeClipIndex();
        Debug::log(Debug::Category::Weapons,
            "[WEAPON CONFIG] loaded %zu definitions from aggregate and per-weapon files\n",
            gWeaponConfigRoot.size());
        std::vector<AnimationFileState> animationFiles;
        if (readAnimationLibraryState(animationFiles)) {
            gAnimationLibraryFiles = std::move(animationFiles);
            gAnimationLibraryStateInitialized = true;
        }
    } catch (const std::exception& e) {
        const std::string rejected = weaponDefinitionSignature();
        if (rejected != gLastRejectedSignature) {
            gLastRejectedSignature = rejected;
            Debug::warn(Debug::Category::Weapons, "[WEAPON] config rejected; retaining last valid definitions: %s", e.what());
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Errors,
                "config.weapon.invalid", "weapon_definitions",
                "weapon definition snapshot rejected", 0,
                {{"reason", e.what()}, {"retained_previous", !gWeaponConfigRoot.empty()}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }
}

void registerWeaponFromJson(WeaponDefinition def, bool builtin)
{
    if (gWeaponConfigRoot.contains(def.id))
        applyWeaponJson(def, gWeaponConfigRoot[def.id]);
    else
        applyWeaponExecutionType(def);
    if (builtin)
        gBuiltinWeaponIds.insert(def.id);
    WeaponRegistry::instance().registerWeapon(def);
    // Assign a stable network ID for the generic AttackRequest pipeline
    MimitaNet::registerWeaponDefNetworkId(def.id);
}

// Registers any config/weapons.json entry that no builtin constructor created.
// This is the data-only path required by the weapon and Melee specifications:
// adding a definition (for example captain_falcon_moveset) needs only JSON.
// Builtin ids are skipped so their C++ constructor stays the base definition.
void registerWeaponsFromJsonRoot()
{
    for (auto it = gWeaponConfigRoot.begin(); it != gWeaponConfigRoot.end(); ++it) {
        if (!it.value().is_object())
            continue;
        std::string id = it.key();
        if (it.value().contains("id") && it.value()["id"].is_string())
            id = it.value()["id"].get<std::string>();
        if (id.empty())
            continue;

        WeaponDefinition def;
        def.id = id;
        def.displayName = id;
        def.behaviorType = WeaponBehaviorType::Melee;
        def.executionType = WeaponExecutionType::PhysicalContact;
        def.hitscan = false;
        const bool isBuiltin = gBuiltinWeaponIds.find(id) != gBuiltinWeaponIds.end();
        if (!WeaponRegistry::instance().has(id) || !isBuiltin)
            registerWeaponFromJson(std::move(def), false);

        // Builtins and JSON-only definitions already publish the current Melee
        // data through registerWeaponFromJson -> applyWeaponJson. Only parse
        // here if that path did not produce a move set.
        if (WeaponData::MeleeMoveSetRegistry::instance().get(id) == nullptr) {
            WeaponData::MeleeMoveSet moveSet;
            if (WeaponData::parseMeleeMoveSet(id, it.value(), moveSet))
                WeaponData::MeleeMoveSetRegistry::instance().set(std::move(moveSet));
        }
    }
}

bool reloadBuiltinWeaponsIfChanged()
{
    // Config and clip trees are watched off-thread. Only a dirty signal pays
    // for the full signature and library comparison on the gameplay thread.
    if (!weaponFileWatch().consumeDirty())
        return false;

    const bool weaponConfigChanged = weaponDefinitionSignature() != gWeaponConfigSignature;
    const bool animationLibraryWasChanged = animationLibraryChanged();
    if (!weaponConfigChanged && !animationLibraryWasChanged)
        return false;

    registerBuiltinWeapons();
    // Refresh the effective registry overlay (actor preset or mode presentation)
    // so live edits are not hidden behind stale active-definition copies.
    ActorPresetWeapons::refresh();
    Debug::log(Debug::Category::Weapons,
        "[WEAPON] hot reloaded %s%s", weaponConfigPath().c_str(),
        animationLibraryWasChanged ? " after animation library edit" : "");
    return true;
}

const nlohmann::json& cachedWeaponDefinitionRoot()
{
    return gWeaponConfigRoot;
}

bool hasCachedWeaponDefinitionRoot()
{
    return !gWeaponConfigRoot.empty();
}

namespace {
WeaponViewModelConfig parseViewModelSpecForLuau(const json& root)
{
    WeaponViewModelConfig cfg;
    if (root.contains("model") && root["model"].is_object())
        cfg.modelPath = root["model"].value("path", std::string());
    if (root.contains("viewmodel") && root["viewmodel"].is_object())
    {
        const json& vm = root["viewmodel"];
        cfg.enabled = vm.value("enabled", true);
        if (vm.contains("position") && vm["position"].is_array() &&
            vm["position"].size() >= 3)
            cfg.positionOffset = glm::vec3(
                vm["position"][0].get<float>(), vm["position"][1].get<float>(),
                vm["position"][2].get<float>());
        if (vm.contains("rotation_degrees") &&
            vm["rotation_degrees"].is_array() &&
            vm["rotation_degrees"].size() >= 3)
            cfg.rotationDegrees = glm::vec3(
                vm["rotation_degrees"][0].get<float>(),
                vm["rotation_degrees"][1].get<float>(),
                vm["rotation_degrees"][2].get<float>());
        if (vm.contains("scale") && vm["scale"].is_array() &&
            vm["scale"].size() >= 3)
            cfg.scale = glm::vec3(vm["scale"][0].get<float>(),
                                  vm["scale"][1].get<float>(),
                                  vm["scale"][2].get<float>());
        if (vm.contains("color") && vm["color"].is_array() &&
            vm["color"].size() >= 3)
            cfg.color = glm::vec3(vm["color"][0].get<float>(),
                                  vm["color"][1].get<float>(),
                                  vm["color"][2].get<float>());
    }
    if (root.contains("ads") && root["ads"].is_object())
    {
        const json& ads = root["ads"];
        cfg.ads.enabled = ads.value("enabled", true);
        if (ads.contains("position") && ads["position"].is_array() &&
            ads["position"].size() >= 3)
            cfg.ads.positionOffset = glm::vec3(
                ads["position"][0].get<float>(), ads["position"][1].get<float>(),
                ads["position"][2].get<float>());
        if (ads.contains("rotation_degrees") &&
            ads["rotation_degrees"].is_array() &&
            ads["rotation_degrees"].size() >= 3)
            cfg.ads.rotationDegrees = glm::vec3(
                ads["rotation_degrees"][0].get<float>(),
                ads["rotation_degrees"][1].get<float>(),
                ads["rotation_degrees"][2].get<float>());
        cfg.ads.blendRate = std::clamp(
            ads.value("blend_rate", cfg.ads.blendRate), 1.0f, 60.0f);
        cfg.ads.blendSeconds = std::clamp(
            ads.value("blend_seconds", cfg.ads.blendSeconds), 0.0f, 2.0f);
        cfg.ads.fov = std::clamp(
            ads.value("fov", cfg.ads.fov), 0.0f, 180.0f);
    }
    if (root.contains("animations") && root["animations"].is_object())
    {
        const json& anims = root["animations"];
        if (anims.contains("fire") && anims["fire"].is_object())
        {
            const json& fire = anims["fire"];
            cfg.hasFireAnim = true;
            cfg.fireAnim.duration = fire.value("duration", 0.12f);
            if (fire.contains("position_offset") &&
                fire["position_offset"].is_array() &&
                fire["position_offset"].size() >= 3)
                cfg.fireAnim.positionOffset = glm::vec3(
                    fire["position_offset"][0].get<float>(),
                    fire["position_offset"][1].get<float>(),
                    fire["position_offset"][2].get<float>());
            if (fire.contains("rotation_offset") &&
                fire["rotation_offset"].is_array() &&
                fire["rotation_offset"].size() >= 3)
                cfg.fireAnim.rotationOffset = glm::vec3(
                    fire["rotation_offset"][0].get<float>(),
                    fire["rotation_offset"][1].get<float>(),
                    fire["rotation_offset"][2].get<float>());
            cfg.fireAnim.recover = fire.value("recover", true);
        }
        if (anims.contains("reload_pose") &&
            anims["reload_pose"].is_object())
        {
            const json& rp = anims["reload_pose"];
            cfg.hasReloadPose = true;
            if (rp.contains("position") && rp["position"].is_array() &&
                rp["position"].size() >= 3)
                cfg.reloadPose.position = glm::vec3(
                    rp["position"][0].get<float>(),
                    rp["position"][1].get<float>(),
                    rp["position"][2].get<float>());
            if (rp.contains("rotation") && rp["rotation"].is_array() &&
                rp["rotation"].size() >= 3)
                cfg.reloadPose.rotation = glm::vec3(
                    rp["rotation"][0].get<float>(),
                    rp["rotation"][1].get<float>(),
                    rp["rotation"][2].get<float>());
        }
    }
    return cfg;
}

bool validWeaponAssetPath(const json& root, const char* key,
                          std::string& error)
{
    if (!root.contains(key) || !root[key].is_string())
        return true;
    const std::string path = root[key].get<std::string>();
    if (path.empty())
        return true;
    if (path.size() > 260 || path.find("..") != std::string::npos)
    {
        error = std::string("invalid_asset_path:") + key;
        return false;
    }
    return true;
}
} // namespace

bool parseLuauWeaponDefinition(const std::string& id,
                               const json& spec,
                               WeaponDefinition& outDef,
                               WeaponViewModelConfig& outVm,
                               std::string& error)
{
    if (id.empty() || id.size() > 64)
    {
        error = "invalid_weapon_id";
        return false;
    }
    if (!spec.is_object())
    {
        error = "spec_must_be_object";
        return false;
    }
    const WeaponDefinition* base =
        WeaponRegistry::instance().getBase(id);
    if (!base)
    {
        error = "unknown_weapon_id";
        return false;
    }
    if (spec.contains("model") && spec["model"].is_object())
    {
        if (!validWeaponAssetPath(spec["model"], "path", error))
            return false;
    }
    if (spec.contains("render") && spec["render"].is_object())
    {
        const json& render = spec["render"];
        if (render.contains("projectile") && render["projectile"].is_object())
        {
            if (!validWeaponAssetPath(render["projectile"], "model", error))
                return false;
        }
        if (render.contains("explosion") && render["explosion"].is_object())
        {
            const json& explosion = render["explosion"];
            for (const char* key : {"markTexture", "shockwaveModel",
                                    "shockwaveTexture"})
            {
                if (!validWeaponAssetPath(explosion, key, error))
                    return false;
            }
        }
    }
    json overlay = spec;
    overlay["id"] = id;
    WeaponDefinition def = *base;
    applyWeaponJson(def, overlay);
    def.id = id;
    def.executionType = weaponExecutionTypeForBehavior(def.behaviorType);
    auto finite = [](float v) { return std::isfinite(v); };
    if (!finite(def.damage) || def.damage < 0.0f || def.damage > 1.0e6f ||
        !finite(def.damageScale) || !finite(def.headshotMultiplier) ||
        !finite(def.fireDelay) || def.fireDelay < 0.001f ||
        def.fireDelay > 60.0f ||
        !finite(def.reloadTime) || def.reloadTime < 0.0f ||
        def.reloadTime > 60.0f ||
        def.magazineSize < 0 || def.magazineSize > 100000 ||
        def.pelletCount < 1 || def.pelletCount > 64 ||
        !finite(def.spread) || def.spread < 0.0f || def.spread > 180.0f ||
        !finite(def.projectileSpeed) || def.projectileSpeed < 0.0f ||
        def.projectileSpeed > 100000.0f ||
        !finite(def.projectileRadius) || def.projectileRadius < 0.0f ||
        def.projectileRadius > 100.0f ||
        !finite(def.projectileLifetime) || def.projectileLifetime < 0.0f ||
        def.projectileLifetime > 120.0f)
    {
        error = "invalid_gameplay_range";
        return false;
    }
    for (const auto& entry : def.customParams)
    {
        if (!finite(entry.second))
        {
            error = "non_finite_custom_param";
            return false;
        }
    }
    outDef = def;
    outVm = parseViewModelSpecForLuau(overlay);
    return true;
}

bool applyLuauWeaponDefinition(const std::string& id,
                               const json& spec,
                               std::string& error)
{
    WeaponDefinition def;
    WeaponViewModelConfig vm;
    if (!parseLuauWeaponDefinition(id, spec, def, vm, error))
        return false;
    WeaponRegistry::instance().setLuauDefinition(def);
    WeaponConfig::instance().setOverride(id, vm);
    return true;
}

void clearLuauWeaponDefinition(const std::string& id)
{
    WeaponRegistry::instance().clearLuauDefinition(id);
    WeaponConfig::instance().clearOverride(id);
}

void clearLuauWeaponDefinitions()
{
    WeaponRegistry::instance().clearLuauDefinitions();
    WeaponConfig::instance().clearOverrides();
}

} // namespace WeaponData
