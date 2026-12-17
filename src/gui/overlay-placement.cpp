#include "gui/overlay-placement.h"

#include <algorithm>

namespace UiOverlay {

bool intersects(const UIRect& a, const UIRect& b)
{
    return a.w > 0.0f && a.h > 0.0f && b.w > 0.0f && b.h > 0.0f &&
           a.x < b.x + b.w && a.x + a.w > b.x &&
           a.y < b.y + b.h && a.y + a.h > b.y;
}

std::vector<UIRect> essentialZones(const UIRect& viewport)
{
    const float w = viewport.w;
    const float h = viewport.h;
    return {
        {0.0f, h - 96.0f, w, 96.0f},          // bottom navigation/timeline strip
        {0.0f, 0.0f, 240.0f, 72.0f},          // top-left back affordance
        {viewport.x, viewport.y, 1.0f, h},    // viewport edges
        {viewport.x + w - 1.0f, viewport.y, 1.0f, h}
    };
}

UIRect place(const std::string& preferred, const UIRect& desired,
             const std::vector<UIRect>& avoid, const UIRect& viewport,
             bool* collisionAvoided)
{
    if (collisionAvoided) *collisionAvoided = false;
    const float margin = 12.0f;
    const float w = desired.w;
    const float h = desired.h;
    auto inside = [&](const UIRect& r) {
        return r.x >= viewport.x + margin && r.y >= viewport.y + margin &&
               r.x + r.w <= viewport.x + viewport.w - margin &&
               r.y + r.h <= viewport.y + viewport.h - margin;
    };
    auto free = [&](const UIRect& r) {
        if (!inside(r)) return false;
        for (const auto& zone : avoid)
            if (intersects(r, zone)) return false;
        return true;
    };
    auto make = [&](const std::string& name) -> UIRect {
        if (name == "top-left")
            return {viewport.x + margin, viewport.y + margin, w, h};
        if (name == "top-right")
            return {viewport.x + viewport.w - w - margin, viewport.y + margin, w, h};
        if (name == "bottom-left")
            return {viewport.x + margin, viewport.y + viewport.h - h - margin, w, h};
        if (name == "center-right")
            return {viewport.x + viewport.w - w - margin,
                    viewport.y + (viewport.h - h) * 0.5f, w, h};
        if (name == "bottom-right")
            return {viewport.x + viewport.w - w - margin,
                    viewport.y + viewport.h - h - margin, w, h};
        return {viewport.x + margin, viewport.y + margin, w, h};
    };
    const std::string orderNames[] = {
        preferred, "top-right", "top-left", "center-right", "bottom-left", "bottom-right"};
    UIRect fallback = desired;
    bool haveFallback = false;
    for (const auto& name : orderNames) {
        UIRect candidate = make(name);
        if (free(candidate)) return candidate;
        if (!haveFallback && inside(candidate)) {
            fallback = candidate;
            haveFallback = true;
        }
    }
    if (collisionAvoided) *collisionAvoided = true;
    return haveFallback ? fallback : make("top-right");
}

}  // namespace UiOverlay
