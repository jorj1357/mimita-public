#include "gui/ui-layout-primitives.h"

#include <algorithm>
#include <cctype>

namespace UiLayout {

void resolveBox(Box& box, float viewportW, float viewportH, float margin)
{
    if (viewportW <= 0.0f || viewportH <= 0.0f) return;
    if (box.minW > 0.0f) box.w = std::max(box.w, box.minW);
    if (box.maxW > 0.0f) box.w = std::min(box.w, box.maxW);
    if (box.minH > 0.0f) box.h = std::max(box.h, box.minH);
    if (box.maxH > 0.0f) box.h = std::min(box.h, box.maxH);
    box.w = std::min(box.w, viewportW);
    box.h = std::min(box.h, viewportH);
    if (box.anchorX == "right") box.x = viewportW - box.w - box.x;
    else if (box.anchorX == "center") box.x = (viewportW - box.w) * 0.5f + box.x;
    if (box.anchorY == "bottom") box.y = viewportH - box.h - box.y;
    else if (box.anchorY == "middle") box.y = (viewportH - box.h) * 0.5f + box.y;
    box.x = std::clamp(box.x, margin, std::max(margin, viewportW - box.w - margin));
    box.y = std::clamp(box.y, margin, std::max(margin, viewportH - box.h - margin));
}

std::vector<std::string> wrapText(
    const std::string& text, float maxWidthPx, float scale,
    const std::function<float(const char*, float)>& measure)
{
    std::vector<std::string> lines;
    if (!measure || maxWidthPx <= 1.0f) {
        lines.push_back(text);
        return lines;
    }
    std::string line;
    std::string word;
    auto flushLine = [&]() {
        if (!line.empty()) lines.push_back(line);
        line.clear();
    };
    auto flushWord = [&]() {
        if (word.empty()) return;
        const std::string candidate = line.empty() ? word : line + " " + word;
        if (!line.empty() && measure(candidate.c_str(), scale) > maxWidthPx) {
            flushLine();
            line = word;
        } else {
            line = candidate;
        }
        word.clear();
    };
    for (char ch : text) {
        if (ch == '\n') { flushWord(); flushLine(); continue; }
        if (std::isspace(static_cast<unsigned char>(ch))) { flushWord(); continue; }
        word.push_back(ch);
    }
    flushWord();
    flushLine();
    if (lines.empty()) lines.push_back("");
    return lines;
}

}  // namespace UiLayout
