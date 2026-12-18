#pragma once

#include <functional>
#include <string>
#include <vector>

namespace UiLayout {

// Shared design-space layout box used by both native and Lua GUI primitives.
// Anchors are offsets from the named viewport edge/center; min/max constrain
// the size; the resolved rect is clamped inside the viewport so essential
// controls remain reachable.
struct Box {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
    float minW = 0.0f;
    float maxW = 0.0f;
    float minH = 0.0f;
    float maxH = 0.0f;
    std::string anchorX = "left";
    std::string anchorY = "top";
};

void resolveBox(Box& box, float viewportW, float viewportH, float margin = 0.0f);

// Word-wrap text to maxWidthPx using the caller's shared measure function
// (uiMeasureText or an equivalent role-aware measurement path).
std::vector<std::string> wrapText(
    const std::string& text, float maxWidthPx, float scale,
    const std::function<float(const char*, float)>& measure);

}  // namespace UiLayout
