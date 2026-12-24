// 2026-10-28
/* purpose
* Own the local viewer's entity-visibility master switch and category toggles.
* Presentation only: this state never changes gameplay, collision, or packets.
* Defaults are master off with every category available when the master is on.
* Does NOT persist across restarts and does NOT own map authoring data.
*/
#pragma once

#include <string>

#include <glm/glm.hpp>

namespace EntityVisibility {

enum class Category
{
    ActorCapsules = 0,
    WeaponHitboxes,
    NpcPositions,
    MapObjects,
    Count
};

// Distance-based alpha policy for one overlay group. Distances are metres.
// Overlay alpha never changes authored material opacity.
struct FadeSettings
{
    float nearM = 1.0f;
    float farM = 100.0f;
    float nearAlpha = 1.0f;
    float farAlpha = 1.0f;
    bool fadeEnabled = false;
    std::string curve = "linear";
};

struct CategorySettings
{
    bool enabled = true;
    // True means scene geometry may occlude this category's overlay. Global
    // overlay_xray always wins; false keeps that category's overlay visible
    // through geometry (the legacy editor through-wall behavior).
    bool depthOcclusion = true;
    FadeSettings selected;
    FadeSettings other;
};

struct GizmoScaleSettings
{
    bool depthOcclusion = false;
    std::string scaleMode = "screen";
    float screenPx = 96.0f;
    float worldSizeM = 1.0f;
    float pickPx = 16.0f;
    float minWorldM = 0.05f;
    float maxWorldM = 16.0f;
};

bool master();
void setMaster(bool enabled);
bool category(Category category);
void setCategory(Category category, bool enabled);
bool draw(Category category);
const char* categoryName(Category category);
const char* categoryCommand(Category category);
void reset();

// Local presentation policy loaded from config/entity-visibility.json.
// Invalid reloads retain the complete last-valid policy.
bool loadConfig(const char* path = "config/entity-visibility.json");
bool pollReload();
const CategorySettings& settings(Category category);
bool depthOcclusion(Category category);
// Effective depth policy: global X-ray wins, otherwise the category decides
// whether scene geometry occludes its overlay.
bool overlayDepthTested(Category category);
// Category scope used while queuing debug/editor overlay primitives.
void setActiveDrawCategory(Category category);
void clearActiveDrawCategory();
bool activeOverlayDepthTested();
void setActiveMapGizmo(bool active);
bool activeMapGizmoNoDepth();
float fadeAlpha(Category category, bool selected, float distanceMeters);
glm::vec4 applyFade(Category category, bool selected, float distanceMeters,
                    const glm::vec4& color);
const GizmoScaleSettings& mapGizmoScale();
float gizmoWorldLength(const GizmoScaleSettings& settings, float distanceMeters,
                       float fovDegrees, float viewportHeightPixels);
bool overlayXray();
void setOverlayXray(bool enabled);

} // namespace EntityVisibility
