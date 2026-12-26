// 2026-10-25
#include "mapeditor/map-editor-config.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>

#include <nlohmann/json.hpp>

#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "utils/json-comments.h"

using json = nlohmann::json;

namespace {

int64_t modifiedTime(const std::string& path)
{
    std::error_code ec;
    const auto time = std::filesystem::last_write_time(path, ec);
    if (ec) return 0;
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        time.time_since_epoch()).count();
}

float readScale(const json& root, const char* key, float fallback)
{
    if (!root.contains(key) || !root[key].is_number()) return fallback;
    return std::clamp(root[key].get<float>(), 0.05f, 4.0f);
}

int readInt(const json& root, const char* key, int fallback, int minimum, int maximum)
{
    if (!root.contains(key) || !root[key].is_number_integer()) return fallback;
    return std::clamp(root[key].get<int>(), minimum, maximum);
}

float readFloat(const json& root, const char* key, float fallback,
                float minimum, float maximum)
{
    if (!root.contains(key) || !root[key].is_number()) return fallback;
    return std::clamp(root[key].get<float>(), minimum, maximum);
}

} // namespace

MapEditorConfig& MapEditorConfig::instance()
{
    static MapEditorConfig config;
    return config;
}

bool MapEditorConfig::load(const std::string& path)
{
    MapEditorConfigData next;
    std::ifstream file(path);
    if (!file.is_open()) {
        Debug::warn(Debug::Category::Render,
            "[MAP EDITOR CONFIG] missing %s; using defaults\n", path.c_str());
        mData = next;
        mPath = path;
        mLastModified = 0;
        return false;
    }

    try {
        const json root = parseJsonConfig(file);
        next.titleScale = readScale(root, "title_scale", next.titleScale);
        next.bodyScale = readScale(root, "body_scale", next.bodyScale);
        next.rowScale = readScale(root, "row_scale", next.rowScale);
        next.helpScale = readScale(root, "help_scale", next.helpScale);
        next.outlinerWidth = readFloat(root, "outliner_width", next.outlinerWidth, 240.0f, 800.0f);
        next.outlinerTop = readFloat(root, "outliner_top", next.outlinerTop, 0.0f, 1000.0f);
        next.outlinerBottomPadding =
            readFloat(root, "outliner_bottom_padding", next.outlinerBottomPadding, 0.0f, 400.0f);
        next.rowHeight = readFloat(root, "row_height", next.rowHeight, 14.0f, 80.0f);
        next.propertiesHeight =
            readFloat(root, "properties_height", next.propertiesHeight, 80.0f, 500.0f);
        next.scrollbarWidth =
            readFloat(root, "scrollbar_width", next.scrollbarWidth, 6.0f, 40.0f);
        next.scrollbarInset =
            readFloat(root, "scrollbar_inset", next.scrollbarInset, 0.0f, 40.0f);
        next.handleLength = readFloat(root, "handle_length", next.handleLength, 0.2f, 40.0f);
        next.handlePickPixels =
            readFloat(root, "handle_pick_pixels", next.handlePickPixels, 4.0f, 160.0f);
        next.handleRadius = readFloat(root, "handle_radius", next.handleRadius, 0.01f, 3.0f);
        next.handleThickness =
            readFloat(root, "handle_thickness", next.handleThickness, 0.01f, 2.0f);
        next.blockWireAlpha =
            readFloat(root, "block_wire_alpha", next.blockWireAlpha, 0.0f, 1.0f);
        next.entityAlpha =
            readFloat(root, "entity_alpha", next.entityAlpha, 0.0f, 1.0f);
        next.blockAlpha =
            readFloat(root, "block_alpha", next.blockAlpha, 0.0f, 1.0f);
        next.chunkPartAlpha =
            readFloat(root, "chunk_part_alpha", next.chunkPartAlpha, 0.0f, 1.0f);
        next.connectorAlpha =
            readFloat(root, "connector_alpha", next.connectorAlpha, 0.0f, 1.0f);
        next.spawnAlpha =
            readFloat(root, "spawn_alpha", next.spawnAlpha, 0.0f, 1.0f);
        next.glbAlpha =
            readFloat(root, "glb_alpha", next.glbAlpha, 0.0f, 1.0f);
        next.bombSiteAlpha =
            readFloat(root, "bomb_site_alpha", next.bombSiteAlpha, 0.0f, 1.0f);
        next.focusMinDistance =
            readFloat(root, "focus_min_distance", next.focusMinDistance, 0.1f, 100.0f);
        next.focusPadding = readFloat(root, "focus_padding", next.focusPadding, 0.5f, 5.0f);
        next.cameraSpeedMultiplier = readFloat(root, "camera_speed_multiplier",
            next.cameraSpeedMultiplier, 0.01f, 1000.0f);
        if (root.contains("auto_reveal_selection") && root["auto_reveal_selection"].is_boolean())
            next.autoRevealSelection = root["auto_reveal_selection"].get<bool>();
        next.gizmoScale = readFloat(root, "gizmo_scale", next.gizmoScale, 0.1f, 4.0f);
        next.autosaveDelayMs =
            readInt(root, "autosave_delay_ms", next.autosaveDelayMs, 0, 10000);
        if (root.contains("snap_enabled") && root["snap_enabled"].is_boolean())
            next.snapEnabled = root["snap_enabled"].get<bool>();
        next.snapIncrementM = readFloat(root, "snap_increment_m",
            next.snapIncrementM, 0.001f, 100.0f);
        if (root.contains("grid_visible") && root["grid_visible"].is_boolean())
            next.gridVisible = root["grid_visible"].get<bool>();
        next.gridSpacingM = readFloat(root, "grid_spacing_m",
            next.gridSpacingM, 0.001f, 100.0f);
        next.gridExtentM = readFloat(root, "grid_extent_m",
            next.gridExtentM, 1.0f, 500.0f);
        next.gridMajorEvery = readInt(root, "grid_major_every",
            next.gridMajorEvery, 1, 100);
        if (root.contains("surface_snap_enabled") &&
            root["surface_snap_enabled"].is_boolean())
            next.surfaceSnapEnabled = root["surface_snap_enabled"].get<bool>();
        if (root.contains("vertex_snap_enabled") &&
            root["vertex_snap_enabled"].is_boolean())
            next.vertexSnapEnabled = root["vertex_snap_enabled"].get<bool>();
        next.vertexSnapPixels = readFloat(root, "vertex_snap_pixels",
            next.vertexSnapPixels, 4.0f, 80.0f);
        next.vertexSnapReleasePixels = readFloat(root, "vertex_snap_release_pixels",
            next.vertexSnapReleasePixels, next.vertexSnapPixels, 120.0f);
        next.vertexSnapHysteresisPixels = readFloat(root,
            "vertex_snap_hysteresis_pixels", next.vertexSnapHysteresisPixels,
            0.0f, 30.0f);
        if (root.contains("angle_snap_enabled") &&
            root["angle_snap_enabled"].is_boolean())
            next.angleSnapEnabled = root["angle_snap_enabled"].get<bool>();
        next.angleSnapDegrees = readFloat(root, "angle_snap_degrees",
            next.angleSnapDegrees, 1.0f, 90.0f);
        if (root.contains("scale_snap_enabled") &&
            root["scale_snap_enabled"].is_boolean())
            next.scaleSnapEnabled = root["scale_snap_enabled"].get<bool>();
        next.scaleSnapIncrementM = readFloat(root, "scale_snap_increment_m",
            next.scaleSnapIncrementM, 0.01f, 100.0f);
        if (root.contains("label_mode") && root["label_mode"].is_string())
            next.labelMode = root["label_mode"].get<std::string>();
        if (next.labelMode != "all" && next.labelMode != "selected" &&
            next.labelMode != "hovered" && next.labelMode != "off")
            next.labelMode = "selected";
        mData = next;
        mPath = path;
        mLastModified = modifiedTime(path);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Gui, StructuredLevel::Important,
            "map-editor.config.loaded", path,
            "map editor config loaded", 0,
            {{"path", path},
             {"properties_height", next.propertiesHeight},
             {"entity_alpha", next.entityAlpha},
             {"block_alpha", next.blockAlpha},
             {"chunk_part_alpha", next.chunkPartAlpha},
             {"connector_alpha", next.connectorAlpha},
             {"spawn_alpha", next.spawnAlpha},
             {"glb_alpha", next.glbAlpha},
             {"bomb_site_alpha", next.bombSiteAlpha},
             {"snap_enabled", next.snapEnabled},
             {"snap_increment_m", next.snapIncrementM},
             {"grid_visible", next.gridVisible}},
            __FILE__, __LINE__, __func__);
        Debug::warn(Debug::Category::Render,
            "[MAP EDITOR CONFIG] loaded %s\n", path.c_str());
        return true;
    } catch (const std::exception& e) {
        Debug::warn(Debug::Category::Render,
            "[MAP EDITOR CONFIG] invalid %s: %s; keeping previous\n", path.c_str(), e.what());
        mPath = path;
        mLastModified = modifiedTime(path);
        return false;
    }
}

bool MapEditorConfig::pollReload()
{
    if (mPath.empty()) return false;
    const int64_t write = modifiedTime(mPath);
    if (write == 0 || write == mLastModified) return false;
    return load(mPath);
}
