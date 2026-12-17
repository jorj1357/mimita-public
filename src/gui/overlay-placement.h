#pragma once

#include <string>
#include <vector>

#include "gui/ui-system.h"

namespace UiOverlay {

// Placement/visibility policy persisted by overlay owners. The shared helper
// only computes rectangles; drawing and input ownership stay with the owner.
struct Policy {
    bool enabled = true;
    bool dismissed = false;
    std::string placement = "top-right";
};

bool intersects(const UIRect& a, const UIRect& b);

// Candidate layout order: preferred placement first, then other corners/edges.
// Avoids essential navigation/safe areas while keeping the overlay inside the
// design viewport. Returns the chosen rect and whether a collision was avoided.
UIRect place(const std::string& preferred, const UIRect& desired,
             const std::vector<UIRect>& avoid, const UIRect& viewport,
             bool* collisionAvoided = nullptr);

// Standard essential navigation/safe zones in design coordinates for a screen:
// bottom navigation strip and top-left back affordance.
std::vector<UIRect> essentialZones(const UIRect& viewport);

}  // namespace UiOverlay
