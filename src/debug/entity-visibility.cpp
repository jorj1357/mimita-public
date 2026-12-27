// 2026-10-28
/* purpose
* Own the local viewer's entity-visibility master/category switches and the
* hot-reloadable overlay fade/scale policy in config/entity-visibility.json.
* Presentation only: this state never changes gameplay, collision, packets,
* authored material opacity, or saved map data.
* Does NOT render geometry itself.
*/
#include "physics/config.h"
#include "debug/entity-visibility.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include <nlohmann/json.hpp>

#include "debug/structured-log.h"
#include "game/resident-state-module.h"
#include "world/world.h"

#include "world/world-render.h"
namespace EntityVisibility {
namespace {

using json = nlohmann::json;

bool gMaster = false;
std::array<bool, static_cast<std::size_t>(Category::Count)> gCategories{{
    true, true, true, true
}};
std::array<CategorySettings, static_cast<std::size_t>(Category::Count)> gSettings{};
GizmoScaleSettings gMapGizmo{};
bool gOverlayXray = false;
std::string gPath = "config/entity-visibility.json";
std::filesystem::file_time_type gLastWrite{};
std::filesystem::file_time_type gLastAttemptedWrite{};
bool gLoaded = false;
std::uint64_t gPolicyRevision = 0;
int gActiveCategory = -1;
bool gActiveMapGizmo = false;

std::size_t indexOf(Category category)
{
    const auto index = static_cast<std::size_t>(category);
    return index < gCategories.size() ? index : 0;
}

const char* categoryKey(Category category)
{
    switch (category) {
    case Category::ActorCapsules: return "actor_capsules";
    case Category::WeaponHitboxes: return "weapon_hitboxes";
    case Category::NpcPositions: return "npc_positions";
    case Category::MapObjects: return "map_objects";
    default: return "actor_capsules";
    }
}

bool categoryFromKey(const std::string& key, Category& out)
{
    if (key == "actor_capsules") { out = Category::ActorCapsules; return true; }
    if (key == "weapon_hitboxes") { out = Category::WeaponHitboxes; return true; }
    if (key == "npc_positions") { out = Category::NpcPositions; return true; }
    if (key == "map_objects") { out = Category::MapObjects; return true; }
    return false;
}

bool finiteRange(float value, float lo, float hi)
{
    return std::isfinite(value) && value >= lo && value <= hi;
}

float curveValue(const std::string& curve, float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    if (curve == "smoothstep") return t * t * (3.0f - 2.0f * t);
    if (curve == "smootherstep") return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
    if (curve == "ease_in") return t * t;
    if (curve == "ease_out") { const float u = 1.0f - t; return 1.0f - u * u; }
    if (curve == "ease_in_out")
        return t < 0.5f ? 2.0f * t * t : 1.0f - ((-2.0f * t + 2.0f) * (-2.0f * t + 2.0f)) / 2.0f;
    return t;
}

bool readFadeGroup(const json& node, const std::string& section,
                   FadeSettings& out, std::string& error)
{
    if (!node.is_object()) {
        error = section + " must be an object";
        return false;
    }
    for (auto it = node.begin(); it != node.end(); ++it) {
        const std::string& key = it.key();
        if (key == "fade_enabled" || key == "near_m" || key == "far_m" ||
            key == "near_alpha" || key == "far_alpha" || key == "curve")
            continue;
        error = section + "." + key + " is not a supported setting";
        return false;
    }
    if (node.contains("fade_enabled")) {
        if (!node["fade_enabled"].is_boolean()) {
            error = section + ".fade_enabled must be boolean";
            return false;
        }
        out.fadeEnabled = node["fade_enabled"].get<bool>();
    }
    if (node.contains("near_m")) out.nearM = node["near_m"].get<float>();
    if (node.contains("far_m")) out.farM = node["far_m"].get<float>();
    if (node.contains("near_alpha")) out.nearAlpha = node["near_alpha"].get<float>();
    if (node.contains("far_alpha")) out.farAlpha = node["far_alpha"].get<float>();
    if (node.contains("curve")) out.curve = node["curve"].get<std::string>();
    if (!finiteRange(out.nearM, 0.0f, 1000000.0f) ||
        !finiteRange(out.farM, 0.0f, 1000000.0f) || !(out.farM > out.nearM)) {
        error = section + " requires finite 0 <= near_m < far_m";
        return false;
    }
    if (!finiteRange(out.nearAlpha, 0.0f, 1.0f) ||
        !finiteRange(out.farAlpha, 0.0f, 1.0f)) {
        error = section + " alpha values must be within 0..1";
        return false;
    }
    if (out.curve != "linear" && out.curve != "smoothstep" &&
        out.curve != "smootherstep" && out.curve != "ease_in" &&
        out.curve != "ease_out" && out.curve != "ease_in_out") {
        error = section + ".curve is not supported";
        return false;
    }
    return true;
}

bool parseConfig(const std::string& text, std::array<CategorySettings,
                 static_cast<std::size_t>(Category::Count)>& categories,
                 GizmoScaleSettings& mapGizmo, bool& masterDefault,
                 bool& xrayDefault, std::string& error)
{
    json root;
    try {
        root = json::parse(text, nullptr, true, true);
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
    if (!root.is_object()) { error = "root must be an object"; return false; }
    for (auto it = root.begin(); it != root.end(); ++it) {
        const std::string& key = it.key();
        if (key.rfind("comment_", 0) == 0 || key == "version" ||
            key == "master_default" || key == "overlay_xray" ||
            key == "categories" || key == "gizmos")
            continue;
        error = key + " is not a supported root setting";
        return false;
    }
    if (root.contains("version") &&
        (!root["version"].is_number_integer() || root["version"].get<int>() != 1)) {
        error = "version must be 1";
        return false;
    }
    if (root.contains("master_default")) {
        if (!root["master_default"].is_boolean()) {
            error = "master_default must be boolean";
            return false;
        }
        masterDefault = root["master_default"].get<bool>();
    }
    if (root.contains("overlay_xray")) {
        if (!root["overlay_xray"].is_boolean()) {
            error = "overlay_xray must be boolean";
            return false;
        }
        xrayDefault = root["overlay_xray"].get<bool>();
    }
    if (root.contains("categories")) {
        const json& cats = root["categories"];
        if (!cats.is_object()) { error = "categories must be an object"; return false; }
        for (auto it = cats.begin(); it != cats.end(); ++it) {
            Category cat{};
            if (!categoryFromKey(it.key(), cat)) {
                error = "unknown category " + it.key();
                return false;
            }
            const json& entry = it.value();
            if (!entry.is_object()) { error = it.key() + " must be an object"; return false; }
            for (auto field = entry.begin(); field != entry.end(); ++field) {
                const std::string& key = field.key();
                if (key != "enabled" && key != "depth_occlusion" &&
                    key != "selected" && key != "other") {
                    error = it.key() + "." + key + " is not a supported setting";
                    return false;
                }
            }
            CategorySettings settings = categories[indexOf(cat)];
            if (entry.contains("enabled"))
                settings.enabled = entry["enabled"].get<bool>();
            if (entry.contains("depth_occlusion"))
                settings.depthOcclusion = entry["depth_occlusion"].get<bool>();
            if (entry.contains("selected") &&
                !readFadeGroup(entry["selected"], it.key() + ".selected",
                               settings.selected, error))
                return false;
            if (entry.contains("other") &&
                !readFadeGroup(entry["other"], it.key() + ".other",
                               settings.other, error))
                return false;
            categories[indexOf(cat)] = settings;
        }
    }
    if (root.contains("gizmos")) {
        const json& gizmos = root["gizmos"];
        if (!gizmos.is_object()) { error = "gizmos must be an object"; return false; }
        if (gizmos.contains("map_transform")) {
            const json& g = gizmos["map_transform"];
            if (!g.is_object()) { error = "gizmos.map_transform must be an object"; return false; }
            GizmoScaleSettings candidate = mapGizmo;
            if (g.contains("depth_occlusion")) candidate.depthOcclusion = g["depth_occlusion"].get<bool>();
            if (g.contains("scale_mode")) candidate.scaleMode = g["scale_mode"].get<std::string>();
            if (g.contains("screen_px")) candidate.screenPx = g["screen_px"].get<float>();
            if (g.contains("world_size_m")) candidate.worldSizeM = g["world_size_m"].get<float>();
            if (g.contains("pick_px")) candidate.pickPx = g["pick_px"].get<float>();
            if (g.contains("min_world_m")) candidate.minWorldM = g["min_world_m"].get<float>();
            if (g.contains("max_world_m")) candidate.maxWorldM = g["max_world_m"].get<float>();
            if (candidate.scaleMode != "screen" && candidate.scaleMode != "world") {
                error = "gizmos.map_transform.scale_mode must be screen or world";
                return false;
            }
            if (!finiteRange(candidate.screenPx, 1.0f, 512.0f) ||
                !finiteRange(candidate.pickPx, 4.0f, 160.0f) ||
                !finiteRange(candidate.worldSizeM, 0.01f, 1000.0f) ||
                !finiteRange(candidate.minWorldM, 0.001f, 1000.0f) ||
                !finiteRange(candidate.maxWorldM, 0.001f, 1000.0f) ||
                !(candidate.maxWorldM > candidate.minWorldM)) {
                error = "gizmos.map_transform numeric values are out of range";
                return false;
            }
            mapGizmo = candidate;
        }
    }
    return true;
}

std::filesystem::file_time_type writeTime(const std::string& path)
{
    std::error_code ec;
    const auto t = std::filesystem::last_write_time(path, ec);
    return ec ? std::filesystem::file_time_type{} : t;
}

json fadeSnapshot(const FadeSettings& fade)
{
    return json{{"fade_enabled", fade.fadeEnabled},
                {"near_m", fade.nearM}, {"far_m", fade.farM},
                {"near_alpha", fade.nearAlpha},
                {"far_alpha", fade.farAlpha}, {"curve", fade.curve}};
}

json materialOpacitySnapshot()
{
    // Verification-only fingerprint: confirms overlay policy changes never
    // alter authored/uploaded world material opacity or tint alpha.
    const World* world = mimita::game::worldPtr();
    if (!world)
        return json{{"batch_count", 0}, {"opacity_hash", "no_world"}};
    std::uint64_t hash = 1469598103934665603ull;
    for (const auto& batch : world->render().mesh.batches) {
        const float values[2] = {batch.opacity, batch.tint.a};
        for (float value : values) {
            std::uint32_t bits = 0;
            std::memcpy(&bits, &value, sizeof(bits));
            hash ^= bits;
            hash *= 1099511628211ull;
        }
    }
    char hex[32];
    std::snprintf(hex, sizeof(hex), "%016llx",
                  static_cast<unsigned long long>(hash));
    return json{{"batch_count", world->render().mesh.batches.size()},
                {"opacity_hash", hex}};
}

json policySnapshot()
{
    json categories = json::object();
    for (int i = 0; i < static_cast<int>(Category::Count); ++i) {
        const Category category = static_cast<Category>(i);
        const CategorySettings& cat = gSettings[indexOf(category)];
        categories[categoryName(category)] = {
            {"enabled", cat.enabled},
            {"toggle", gCategories[indexOf(category)]},
            {"depth_occlusion", cat.depthOcclusion},
            {"depth_tested", overlayDepthTested(category)},
            {"selected", fadeSnapshot(cat.selected)},
            {"other", fadeSnapshot(cat.other)}};
    }
    return json{{"master", gMaster},
                {"overlay_xray", gOverlayXray},
                {"categories", categories},
                {"gizmo_map_transform",
                 {{"depth_occlusion", gMapGizmo.depthOcclusion},
                  {"depth_tested", !gOverlayXray && gMapGizmo.depthOcclusion},
                  {"scale_mode", gMapGizmo.scaleMode},
                  {"screen_px", gMapGizmo.screenPx},
                  {"world_size_m", gMapGizmo.worldSizeM},
                  {"pick_px", gMapGizmo.pickPx},
                  {"min_world_m", gMapGizmo.minWorldM},
                  {"max_world_m", gMapGizmo.maxWorldM}}}};
}

void emitConfigResult(const std::string& path, bool applied,
                      const std::string& error)
{
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Rendering, StructuredLevel::Important,
        applied ? "entity_visibility.config.applied" : "entity_visibility.config.rejected",
        path, applied ? "validated entity visibility overlay config installed"
                      : "invalid entity visibility overlay config; previous settings retained",
        0,
        json{{"path", path}, {"error", error},
             {"policy_revision", gPolicyRevision},
             {"retained", policySnapshot()},
             {"material_opacity", materialOpacitySnapshot()}},
        __FILE__, __LINE__, __FUNCTION__);
}

}  // namespace

bool master() { return gMaster; }
void setMaster(bool enabled) { gMaster = enabled; }

bool category(Category category) { return gCategories[indexOf(category)]; }
void setCategory(Category category, bool enabled) { gCategories[indexOf(category)] = enabled; }

bool draw(Category cat)
{
    const std::size_t i = indexOf(cat);
    return gMaster && gCategories[i] && gSettings[i].enabled;
}

const char* categoryName(Category category)
{
    switch (category) {
        case Category::ActorCapsules: return "actor_capsules";
        case Category::WeaponHitboxes: return "weapon_hitboxes";
        case Category::NpcPositions: return "npc_positions";
        case Category::MapObjects: return "map_objects";
        default: return "unknown";
    }
}

const char* categoryCommand(Category category)
{
    switch (category) {
        case Category::ActorCapsules: return "entity_visibility_actor_capsules";
        case Category::WeaponHitboxes: return "entity_visibility_weapon_hitboxes";
        case Category::NpcPositions: return "entity_visibility_npc_positions";
        case Category::MapObjects: return "entity_visibility_map_objects";
        default: return "entity_visibility";
    }
}

void reset()
{
    gMaster = false;
    gCategories.fill(true);
}

bool loadConfig(const char* path)
{
    const std::string targetPath = (path && *path) ? path : gPath;
    gLastAttemptedWrite = writeTime(targetPath);
    std::ifstream file(targetPath);
    if (!file.is_open()) {
        // Missing config keeps built-in defaults; do not spam a rejected event.
        gLastWrite = {};
        return false;
    }
    std::stringstream buffer;
    buffer << file.rdbuf();
    auto candidateCategories = gSettings;
    GizmoScaleSettings candidateGizmo = gMapGizmo;
    bool masterDefault = gMaster;
    bool xrayDefault = gOverlayXray;
    std::string error;
    bool parsed = false;
    try {
        parsed = parseConfig(buffer.str(), candidateCategories, candidateGizmo,
                             masterDefault, xrayDefault, error);
    } catch (const std::exception& e) {
        error = e.what();
        parsed = false;
    }
    if (!parsed) {
        emitConfigResult(targetPath, false, error);
        return false;
    }
    const bool xrayChanged = gOverlayXray != xrayDefault;
    gPath = targetPath;
    gOverlayXray = xrayDefault;
    gSettings = candidateCategories;
    gMapGizmo = candidateGizmo;
    // master_default is the startup default; a user toggling the local master
    // via entity_visibility must not lose overlays on a fade policy reload.
    if (!gLoaded)
        gMaster = masterDefault;
    gLastWrite = writeTime(targetPath);
    gLoaded = true;
    ++gPolicyRevision;
    if (xrayChanged) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Rendering, StructuredLevel::Important,
            "overlay.xray.changed", gPath,
            "config reload changed effective overlay depth mode", 0,
            json{{"xray", gOverlayXray},
                 {"depth_tested", !gOverlayXray},
                 {"cause", "config"},
                 {"policy_revision", gPolicyRevision}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    emitConfigResult(targetPath, true, "");
    return true;
}

bool pollReload()
{
    const auto write = writeTime(gPath);
    if (write == std::filesystem::file_time_type{}) return false;
    if (write == gLastAttemptedWrite) return false;
    return loadConfig(gPath.c_str());
}

const CategorySettings& settings(Category category)
{
    return gSettings[indexOf(category)];
}

bool depthOcclusion(Category category)
{
    return gSettings[indexOf(category)].depthOcclusion;
}

bool overlayDepthTested(Category category)
{
    return !gOverlayXray && depthOcclusion(category);
}

void setActiveDrawCategory(Category category)
{
    gActiveCategory = static_cast<int>(category);
}

void clearActiveDrawCategory()
{
    gActiveCategory = -1;
}

bool activeOverlayDepthTested()
{
    if (gOverlayXray) return false;
    if (gActiveMapGizmo) return gMapGizmo.depthOcclusion;
    if (gActiveCategory >= 0 && gActiveCategory < static_cast<int>(Category::Count))
        return depthOcclusion(static_cast<Category>(gActiveCategory));
    return true;
}

void setActiveMapGizmo(bool active) { gActiveMapGizmo = active; }

bool activeMapGizmoNoDepth()
{
    return gActiveMapGizmo && !activeOverlayDepthTested();
}

float fadeAlpha(Category category, bool selected, float distanceMeters)
{
    const CategorySettings& cat = gSettings[indexOf(category)];
    const FadeSettings& fade = selected ? cat.selected : cat.other;
    if (!fade.fadeEnabled || !std::isfinite(distanceMeters)) return 1.0f;
    if (distanceMeters <= fade.nearM) return fade.nearAlpha;
    if (distanceMeters >= fade.farM) return fade.farAlpha;
    const float t = (distanceMeters - fade.nearM) / (fade.farM - fade.nearM);
    return fade.nearAlpha + (fade.farAlpha - fade.nearAlpha) *
        curveValue(fade.curve, t);
}

glm::vec4 applyFade(Category category, bool selected, float distanceMeters,
                    const glm::vec4& color)
{
    const float alpha = std::clamp(color.a * fadeAlpha(category, selected,
                                                       distanceMeters), 0.0f, 1.0f);
    // Bounded live evidence for the selected/other fade policy: at most one
    // record per category/group per two seconds, never per draw call.
    static std::array<long long,
        static_cast<std::size_t>(Category::Count) * 2> lastSampleMs{};
    const std::size_t slot = indexOf(category) * 2 + (selected ? 1 : 0);
    const long long nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    if (slot < lastSampleMs.size() &&
        nowMs - lastSampleMs[slot] >= 2000) {
        lastSampleMs[slot] = nowMs;
        const FadeSettings& fade = selected ? settings(category).selected
                                            : settings(category).other;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Rendering, StructuredLevel::Important,
            "entity_visibility.fade.sample", gPath,
            "overlay fade policy applied to a draw group", 0,
            json{{"category", categoryName(category)},
                 {"selected", selected},
                 {"distance_m", distanceMeters},
                 {"base_alpha", color.a},
                 {"alpha", alpha},
                 {"fade_enabled", fade.fadeEnabled},
                 {"near_m", fade.nearM}, {"far_m", fade.farM},
                 {"curve", fade.curve}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    return {color.r, color.g, color.b, alpha};
}

const GizmoScaleSettings& mapGizmoScale() { return gMapGizmo; }
bool overlayXray() { return gOverlayXray; }
void setOverlayXray(bool enabled) { gOverlayXray = enabled; }

float gizmoWorldLength(const GizmoScaleSettings& scale, float distanceMeters,
                       float fovDegrees, float viewportHeightPixels)
{
    if (scale.scaleMode == "world")
        return std::clamp(scale.worldSizeM, scale.minWorldM, scale.maxWorldM);
    const float fov = std::clamp(fovDegrees, 1.0f, 179.0f);
    const float height = std::max(1.0f, viewportHeightPixels);
    const float halfTan = std::tan(fov * 0.5f * 3.14159265358979323846f / 180.0f);
    const float world = 2.0f * std::max(0.0f, distanceMeters) * halfTan *
        scale.screenPx / height;
    return std::clamp(world, scale.minWorldM, scale.maxWorldM);
}

}  // namespace EntityVisibility
