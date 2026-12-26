// 2026-10-25
/* purpose
* Load the hot-reloadable map-editor presentation and interaction settings.
* Keep font sizes, outliner geometry, handle sizes, focus distance, camera
* speed, label density, and autosave timing out of hardcoded editor code.
* Does NOT own authored map data or editor history.
* Does NOT change gameplay settings outside the editor.
*/
#pragma once

#include <cstdint>
#include <string>

struct MapEditorConfigData
{
    float titleScale = 0.42f;
    float bodyScale = 0.30f;
    float rowScale = 0.28f;
    float helpScale = 0.24f;
    float outlinerWidth = 380.0f;
    float outlinerTop = 112.0f;
    float outlinerBottomPadding = 32.0f;
    float rowHeight = 26.0f;
    float propertiesHeight = 260.0f;
    float scrollbarWidth = 14.0f;
    float scrollbarInset = 6.0f;
    float handleLength = 12.0f;
    float handlePickPixels = 60.0f;
    float handleRadius = 0.80f;
    float handleThickness = 0.48f;
    float blockWireAlpha = 0.5f;
    // Per-category editor overlay opacity (0..1). Presentation only.
    float entityAlpha = 0.85f;
    float blockAlpha = 0.55f;
    float chunkPartAlpha = 0.80f;
    float connectorAlpha = 0.85f;
    float spawnAlpha = 0.90f;
    float glbAlpha = 0.55f;
    float bombSiteAlpha = 0.55f;
    float focusMinDistance = 1.5f;
    float focusPadding = 1.35f;
    float cameraSpeedMultiplier = 1.0f;
    bool autoRevealSelection = true;
    float gizmoScale = 1.0f;
    int autosaveDelayMs = 400;
    // Meters-based snapping and grid. Typed property fields stay exact.
    bool snapEnabled = true;
    float snapIncrementM = 1.0f;
    bool gridVisible = false;
    float gridSpacingM = 1.0f;
    float gridExtentM = 50.0f;
    int gridMajorEvery = 10;
    bool surfaceSnapEnabled = true;
    bool vertexSnapEnabled = true;
    float vertexSnapPixels = 18.0f;
    float vertexSnapReleasePixels = 28.0f;
    float vertexSnapHysteresisPixels = 4.0f;
    bool angleSnapEnabled = true;
    float angleSnapDegrees = 15.0f;
    bool scaleSnapEnabled = false;
    float scaleSnapIncrementM = 0.25f;
    // "all" | "selected" | "hovered" | "off"
    std::string labelMode = "selected";
};

class MapEditorConfig
{
public:
    static MapEditorConfig& instance();
    bool load(const std::string& path = "config/mapeditor.json");
    bool pollReload();
    const MapEditorConfigData& data() const { return mData; }

private:
    MapEditorConfig() = default;
    MapEditorConfigData mData;
    std::string mPath;
    int64_t mLastModified = 0;
};
