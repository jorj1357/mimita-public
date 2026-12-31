#include "gui/ui-scroll-navigation.h"
#include <nlohmann/json.hpp>
#include "gui/ui-system.h"
#include "gui/ui-input-ownership.h"
#include "input/input-router.h"
#include "game/window-bridge-module.h"
#include "gui/ui-system-internal.h"
#include "render/render-command.h"

#include <algorithm>
#include <cstdio>
#include <string>

#include <GLFW/glfw3.h>
#include "gui/gui-coord.h"
#include "gui/ui-scale.h"
#include "gui/ui-typography.h"
#include "gui/font-stuff/font-loader.h"
#include "audio/audio.h"
#include "debug/structured-log.h"

using namespace UISys;

namespace {
// Bounded runtime evidence for one physical press; gameplay behavior remains unchanged.
bool gButtonPressDiagnosticEmitted = false;
}

void debugWidget(const char* type, const char* name, UIRect r, bool hovered, bool pressed);

UIButtonState uiButton(GLFWwindow* win, const char* text, UIRect r, glm::vec4 color,
                        const char* id,
                        const glm::vec4* hoverColorOverride,
                        const glm::vec4* pressedColorOverride,
                        const char* hoverSound,
                        const char* clickSound,
                        float fontSize)
{
    ++gWidgets;

    GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
    UIRect fbR = cs.designToScreen(r);
    UiInputOwnership::instance().registerRegion(
        std::string("ui.button:") + (id ? id : (text ? text : "")), fbR);

    double mx = 0.0, my = 0.0;
    InputRouter::cursorPos(win, &mx, &my);
    double fbx = mx, fby = my;
    cs.cursorWindowToScreen(mx, my, fbx, fby);

    UIButtonState s;
    const bool rawHovered = pointIn(fbx, fby, fbR);
    // Locked gameplay cursors (cursor_mode 2) must never activate UI; raw
    // geometric hover is retained only for the bounded negative diagnostic.
    const bool pointerInteractive = mimita::game::hostCursorMode() != 2;
    s.hovered = pointerInteractive && rawHovered;
    s.pressed = pointerInteractive && rawHovered && gMouseDown;
    s.clicked = pointerInteractive && !gUiEditMode && rawHovered &&
        gMouseClickEdge && !gDropdownModalActive;
    if (s.clicked) {
        gMouseClickEdge = false;
        gMouseClickEdgeFramesRemaining = 0;
    }

    if (!gMouseDown)
        gButtonPressDiagnosticEmitted = false;

    const char* key = id ? id : text;

    if (s.hovered) {
        gHoverOwnerKey = key;
    }

    // Apply colors: custom hover/pressed overrides or default lighten/darken
    glm::vec4 c = color;
    if (s.pressed && pressedColorOverride) {
        c = *pressedColorOverride;
    } else if (s.hovered && hoverColorOverride) {
        c = *hoverColorOverride;
    } else {
        if (s.hovered) c += glm::vec4(0.14f, 0.14f, 0.14f, 0.0f);
        if (s.pressed) c *= glm::vec4(0.75f, 0.75f, 0.75f, 1.0f);
    }

    uiDrawRect(fbR, c, text);
    uiDrawRectOutline(fbR, {1.0f, 1.0f, 1.0f, 0.85f}, "button-border");

    // Use provided fontSize or auto-calculate from button height. Auto sizing
    // derives from the already-scaled button height, so compensate before the
    // shared uiDrawText/uiMeasureText multiplier applies the global UI scale.
    const float userScale = UiScale::geometryScale();
    float textScale = 0.0f;
    if (fontSize > 0.0f) {
        textScale = fontSize;
    } else {
        const float rendered = std::clamp(fbR.h / 110.0f, 0.38f, 1.2f);
        textScale = rendered / std::max(0.01f, userScale);
    }
    const float textW = uiMeasureText(text, textScale);
    const float textH = (float)fontLineHeight * UiTypography::resolveLegacyScale(
        textScale, userScale, (float)fontLineHeight);
    float textX = fbR.x + (fbR.w - textW) * 0.5f;
    float textY = fbR.y + (fbR.h - textH) * 0.5f;
    uiDrawText(text, textX, textY, textScale, {1.0f, 1.0f, 1.0f, 1.0f});
    debugWidget("BUTTON", text, fbR, s.hovered, s.pressed);
    gTrackedWidgets.push_back({key, r, s.hovered, s.pressed});

    if (rawHovered && gMouseDown && !gButtonPressDiagnosticEmitted &&
        StructuredLogger::instance().shouldLog(
            StructuredCategory::Gui, StructuredLevel::Important)) {
        const char* rejectionReason = s.clicked ? "accepted" :
            (!pointerInteractive ? "cursor_locked" :
             (gUiEditMode ? "ui_edit_mode" :
              (!gMouseClickEdge ? "mouse_click_edge_missing" :
               (gDropdownModalActive ? "dropdown_modal_active" : "unknown"))));
        nlohmann::json fields = {
            {"element_id", key ? key : ""},
            {"text", text ? text : ""},
            {"raw_hovered", rawHovered},
            {"pointer_interactive", pointerInteractive},
            {"pressed", s.pressed},
            {"clicked", s.clicked},
            {"mouse_down", gMouseDown},
            {"mouse_click_edge", gMouseClickEdge},
            {"ui_edit_mode", gUiEditMode},
            {"dropdown_modal_active", gDropdownModalActive},
            {"cursor_mode", mimita::game::hostCursorMode()},
            {"frame", UISys::gFrame},
            {"decision", s.clicked ? "accepted" : "rejected"},
            {"rejection_reason", rejectionReason}
        };
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Gui, StructuredLevel::Important,
            "ui.button_input", "UI_BUTTON",
            "UI button press decision at the shared button owner", 0,
            fields, __FILE__, __LINE__, __FUNCTION__);
        gButtonPressDiagnosticEmitted = true;
    }

    if (s.clicked)
    {
        printf("[UI] button clicked: %s\n", text);
        if (clickSound && clickSound[0]) {
            printf("[UI] playing click sound: %s\n", clickSound);
        }
        if (uiCanPlayUISound()) {
            playMenuClick();
        }
    }

    if (s.hovered && hoverSound && hoverSound[0]) {
        printf("[UI] playing hover sound: %s\n", hoverSound);
    }

    return s;
}

bool uiCheckbox(GLFWwindow* win, const char* label, UIRect r, bool* value,
                const char* id)
{
    const char* key = id ? id : label;
    UIButtonState s = uiButton(win, *value ? "ON" : "OFF", r,
        *value ? glm::vec4(0.2f,0.8f,0.35f,1) : glm::vec4(0.7f,0.25f,0.25f,1),
        key);
    GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
    uiDrawText(label, cs.designToScreenX(r.x + r.w + 14.0f),
               cs.designToScreenY(r.y + 10.0f), 0.42f, {0.88f,0.9f,0.94f,1});
    if (s.clicked) *value = !*value;
    debugWidget("CHECKBOX", label, r, s.hovered, s.pressed);
    return s.clicked;
}

static bool drawSlider(GLFWwindow* win, const char* label, UIRect fbR,
                       float* value, float minValue, float maxValue, bool compact)
{
    ++gWidgets;

    GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
    UiInputOwnership::instance().registerRegion(
        std::string("ui.slider:") + (label ? label : ""), fbR);

    double mx = 0.0, my = 0.0;
    InputRouter::cursorPos(win, &mx, &my);
    double fbx = mx, fby = my;
    cs.cursorWindowToScreen(mx, my, fbx, fby);

    const bool pointerInteractive = mimita::game::hostCursorMode() != 2;
    bool hovered = pointerInteractive && pointIn(fbx, fby, fbR);
    if (!gUiEditMode && hovered && gMouseDown) {
        float t = std::clamp((float(fbx) - fbR.x) / fbR.w, 0.0f, 1.0f);
        *value = minValue + t * (maxValue - minValue);
    }

    float t = maxValue > minValue ? std::clamp((*value - minValue) / (maxValue - minValue), 0.0f, 1.0f) : 0.0f;
    uiDrawRect(fbR, {0.12f,0.14f,0.18f,1}, "slider-track");
    uiDrawRect({fbR.x, fbR.y, fbR.w * t, fbR.h}, {0.25f,0.65f,0.95f,1}, "slider-fill");
    uiDrawRectOutline(fbR, {0.9f,0.9f,0.9f,0.9f}, "slider-border");
    char buf[128];
    snprintf(buf, sizeof(buf), "%s %.1f", label, *value);
    uiDrawText(buf, fbR.x + (compact ? 4.0f : 0.0f),
               compact ? fbR.y + 2.0f : fbR.y - 28.0f * UiScale::geometryScale(),
               compact ? 0.24f : 0.42f,
               {0.88f, 0.9f, 0.94f, 1.0f});
    debugWidget("SLIDER", label, fbR, hovered, hovered && gMouseDown);
    return !gUiEditMode && hovered && gMouseDown;
}

bool uiSlider(GLFWwindow* win, const char* label, UIRect r, float* value,
              float minValue, float maxValue, const char* id)
{
    const char* key = id ? id : label;
    uiTrackWidget(key ? key : "slider", r);
    return drawSlider(win, label, GuiCoordinateSystem::instance().designToScreen(r),
                      value, minValue, maxValue, false);
}

bool uiSliderScreen(GLFWwindow* win, const char* label, UIRect r, float* value,
                    float minValue, float maxValue)
{
    return drawSlider(win, label, r, value, minValue, maxValue, true);
}

void uiPlaceholderImageButton(GLFWwindow* win, const char* label, UIRect r)
{
    UIButtonState s = uiButton(win, "IMG", r, {0.35f,0.24f,0.65f,1});
    uiDrawRect({r.x + 10, r.y + 10, r.w - 20, r.h - 20}, {0.95f,0.2f,0.85f,0.35f}, "missing-image");
    uiDrawText("[MISSING TEXTURE]", r.x + 8, r.y + r.h + 8, 0.35f, {1.0f,0.8f,0.2f,1});
    debugWidget("IMAGE_BUTTON", label, r, s.hovered, s.pressed);
}

namespace {
struct ScrollNavigation {
    int key;
    float x, y;
    std::uint64_t frame;
};
std::vector<ScrollNavigation> gScrollNavigation;

void handleScrollbarInput(UIRect fbArea, float viewportHeight, float contentHeight,
                          UIScrollState& scroll, float scrollbarWidth,
                          float scrollbarInset, const char* id)
{
    const float maxScroll = std::max(0.0f, contentHeight - viewportHeight);
    if (maxScroll <= 0.0f || !gWindow) {
        scroll.dragging = false;
        return;
    }
    const float sbW = std::max(4.0f, scrollbarWidth);
    const float sbX = fbArea.x + std::max(0.0f, fbArea.w - sbW - scrollbarInset);
    const float thumbH = std::clamp(fbArea.h * (viewportHeight / contentHeight),
        std::min(44.0f, fbArea.h), fbArea.h);
    const float thumbY = fbArea.y +
        (scroll.scrollY / maxScroll) * (fbArea.h - thumbH);

    double mx = 0.0;
    double my = 0.0;
    InputRouter::cursorPos(gWindow, &mx, &my);
    double fbx = mx;
    double fby = my;
    GuiCoordinateSystem::instance().cursorWindowToScreen(mx, my, fbx, fby);
    const bool inTrack = fbx >= sbX && fbx <= sbX + sbW &&
                         fby >= fbArea.y && fby <= fbArea.y + fbArea.h;
    const bool inThumb = inTrack && fby >= thumbY && fby <= thumbY + thumbH;

    if (gMouseClickEdge && inThumb) {
        scroll.dragging = true;
        scroll.dragStartY = (float)fby;
        scroll.dragScrollStart = scroll.scrollY;
    }
    if (!gMouseDown) scroll.dragging = false;
    if (scroll.dragging && gMouseDown) {
        const float travel = std::max(1.0f, fbArea.h - thumbH);
        scroll.scrollY = std::clamp(
            scroll.dragScrollStart +
                ((float)fby - scroll.dragStartY) * (maxScroll / travel),
            0.0f, maxScroll);
        if (StructuredLogger::instance().shouldLog(
                StructuredCategory::Gui, StructuredLevel::Important)) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Gui, StructuredLevel::Important,
                "ui.scroll.drag", id ? id : "scroll",
                "scrollbar thumb dragged", 0,
                {{"scroll_y", scroll.scrollY},
                 {"max_scroll", maxScroll},
                 {"thumb_y", thumbY},
                 {"thumb_h", thumbH},
                 {"cursor", {(float)fbx, (float)fby}}},
                __FILE__, __LINE__, __func__);
        }
        return;
    }
    if (gMouseClickEdge && inTrack && !inThumb) {
        scroll.scrollY = std::clamp(
            scroll.scrollY + (fby < thumbY ? -fbArea.h * 0.8f : fbArea.h * 0.8f),
            0.0f, maxScroll);
        if (StructuredLogger::instance().shouldLog(
                StructuredCategory::Gui, StructuredLevel::Important)) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Gui, StructuredLevel::Important,
                "ui.scroll.track", id ? id : "scroll",
                "scrollbar track clicked", 0,
                {{"scroll_y", scroll.scrollY},
                 {"max_scroll", maxScroll},
                 {"cursor", {(float)fbx, (float)fby}}},
                __FILE__, __LINE__, __func__);
        }
    }
}

void applyScrollWheel(GLFWwindow* win, UIRect fbArea, float viewportHeight,
                      float contentHeight, UIScrollState& scroll)
{
    const bool hovered = UiInputOwnership::instance().scrollAreaHovered(win, fbArea);
    const auto frame = UiInputOwnership::instance().frameSerial();
    gScrollNavigation.erase(std::remove_if(gScrollNavigation.begin(), gScrollNavigation.end(),
        [frame](const ScrollNavigation& nav) { return frame > nav.frame + 1; }),
        gScrollNavigation.end());
    if (!hovered) return;
    const float maxScroll = std::max(0.0f, contentHeight - viewportHeight);
    for (auto it = gScrollNavigation.begin(); it != gScrollNavigation.end();) {
        if (it->x < fbArea.x || it->x > fbArea.x + fbArea.w ||
            it->y < fbArea.y || it->y > fbArea.y + fbArea.h) {
            ++it;
            continue;
        }
        const int key = it->key;
        it = gScrollNavigation.erase(it);
        const float before = scroll.scrollY;
        switch (key) {
        case GLFW_KEY_PAGE_UP: scroll.scrollY -= viewportHeight; break;
        case GLFW_KEY_PAGE_DOWN: scroll.scrollY += viewportHeight; break;
        case GLFW_KEY_HOME: scroll.scrollY = 0.0f; break;
        case GLFW_KEY_END: scroll.scrollY = maxScroll; break;
        }
        scroll.scrollY = std::clamp(scroll.scrollY, 0.0f, maxScroll);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Gui, StructuredLevel::Important,
            "ui.scroll.navigation", "R-GUI-SCROLL-OWNERSHIP-01", "hovered scroll navigation", 0,
            {{"key", key}, {"before", before}, {"after", scroll.scrollY}, {"max_scroll", maxScroll}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    if (UISys::gScrollYOffset == 0.0) return;
    const double delta = UISys::gScrollYOffset;
    UISys::gScrollYOffset = 0.0;
    const float before = scroll.scrollY;
    scroll.scrollY = std::clamp(before - (float)(delta * 40.0f), 0.0f, maxScroll);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Gui, StructuredLevel::Important,
        "ui.scroll.wheel", "R-GUI-SCROLL-OWNERSHIP-01", "wheel routed to hovered scroll area", 0,
        {{"delta", delta}, {"before", before}, {"after", scroll.scrollY},
         {"max_scroll", maxScroll}, {"area", {fbArea.x, fbArea.y, fbArea.w, fbArea.h}}},
        __FILE__, __LINE__, __FUNCTION__);
}

void drawScrollbar(UIRect track, float fraction, float offset, bool hovered)
{
    const float thumbH = std::clamp(track.h * fraction, std::min(44.0f, track.h), track.h);
    const float thumbY = track.y + offset * (track.h - thumbH);
    uiDrawRect(track, hovered ? glm::vec4{0.17f, 0.27f, 0.38f, 0.85f}
                              : glm::vec4{0.1f, 0.12f, 0.16f, 0.5f}, "scroll-track");
    uiDrawRect({track.x, thumbY, track.w, thumbH},
               hovered ? glm::vec4{0.40f, 0.75f, 1.0f, 1.0f}
                       : glm::vec4{0.3f, 0.5f, 0.7f, 0.7f}, "scroll-thumb");
}

void beginScreenScrollArea(GLFWwindow* win, UIRect area, float contentHeight,
                           UIScrollState& scroll)
{
    UiInputOwnership::instance().beginScrollRegion(area);
    uiFlushBatch();
    namespace r = mimita::game::render;
    r::enable(r::Capability::ScissorTest);
    r::scissor((int)area.x, (int)(UISys::gFbH - area.y - area.h),
               (int)area.w, (int)area.h);

    applyScrollWheel(win, area, area.h, contentHeight, scroll);

    const float maxScroll = std::max(0.0f, contentHeight - area.h);
    scroll.scrollY = std::clamp(scroll.scrollY, 0.0f, maxScroll);
}

void endScreenScrollArea(UIRect area, float contentHeight, UIScrollState& scroll,
                         float scrollbarWidth, float scrollbarInset)
{
    uiFlushBatch();
    namespace r = mimita::game::render;
    r::disable(r::Capability::ScissorTest);

    const float maxScroll = std::max(0.0f, contentHeight - area.h);
    const bool hovered = UiInputOwnership::instance().scrollAreaHovered(gWindow, area);
    UiInputOwnership::instance().endScrollRegion();
    if (maxScroll <= 0.0f) { scroll.dragging = false; return; }
    if (hovered || scroll.dragging)
        handleScrollbarInput(area, area.h, contentHeight, scroll, scrollbarWidth,
                             scrollbarInset, "screen-scroll");

    const float sbW = std::max(4.0f, scrollbarWidth);
    const float sbX = area.x + std::max(0.0f, area.w - sbW - scrollbarInset);
    drawScrollbar({sbX, area.y, sbW, area.h}, area.h / contentHeight,
                  scroll.scrollY / maxScroll, hovered || scroll.dragging);
}

} // namespace

bool uiQueueScrollNavigation(GLFWwindow* win, int key, int mods)
{
    if (mods != 0 || (key != GLFW_KEY_PAGE_UP && key != GLFW_KEY_PAGE_DOWN &&
                      key != GLFW_KEY_HOME && key != GLFW_KEY_END) ||
        !UiInputOwnership::instance().scrollRegionHovered(win))
        return false;
    double x = 0.0, y = 0.0;
    InputRouter::cursorPos(win, &x, &y);
    double fx = x, fy = y;
    GuiCoordinateSystem::instance().cursorWindowToScreen(x, y, fx, fy);
    if (gScrollNavigation.size() < 32)
        gScrollNavigation.push_back({key, static_cast<float>(fx), static_cast<float>(fy),
            UiInputOwnership::instance().frameSerial()});
    return true;
}

void uiBeginScrollArea(GLFWwindow* win, UIRect area, float contentHeight, UIScrollState& scroll)
{
    GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();

    uiFlushBatch();
    const UIRect fbArea = cs.designToScreen(area);
    UiInputOwnership::instance().beginScrollRegion(fbArea);
    namespace r = mimita::game::render;
    r::enable(r::Capability::ScissorTest);
    r::scissor((int)fbArea.x, (int)(UISys::gFbH - fbArea.y - fbArea.h),
               (int)fbArea.w, (int)fbArea.h);

    applyScrollWheel(win, fbArea, area.h, contentHeight, scroll);

    const float maxScroll = std::max(0.0f, contentHeight - area.h);
    scroll.scrollY = std::clamp(scroll.scrollY, 0.0f, maxScroll);
    cs.pushTranslate(scroll.scrollY);
}

void uiEndScrollArea(UIRect area, float contentHeight, UIScrollState& scroll)
{
    GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
    cs.popTranslate();
    const UIRect fbArea = cs.designToScreen(area);
    const bool hovered = UiInputOwnership::instance().scrollAreaHovered(gWindow, fbArea);
    UiInputOwnership::instance().endScrollRegion();

    uiFlushBatch();
    namespace r = mimita::game::render;
    r::disable(r::Capability::ScissorTest);

    const float maxScroll = std::max(0.0f, contentHeight - area.h);
    if (maxScroll <= 0.0f) { scroll.dragging = false; return; }

    if (hovered || scroll.dragging)
        handleScrollbarInput(fbArea, area.h, contentHeight, scroll,
                             8.0f * cs.scaleX(), 4.0f * cs.scaleX(), "design-scroll");
    const float sbW = 8.0f;
    const float sbX = area.x + area.w - sbW - 4.0f;
    drawScrollbar(cs.designToScreen({sbX, area.y, sbW, area.h}),
                  area.h / contentHeight, scroll.scrollY / maxScroll,
                  hovered || scroll.dragging);
}

void uiBeginScreenScrollArea(GLFWwindow* win, UIRect area, float contentHeight,
                             UIScrollState& scroll, float scrollbarWidth,
                             float scrollbarInset)
{
    (void)scrollbarWidth;
    (void)scrollbarInset;
    beginScreenScrollArea(win, area, contentHeight, scroll);
}

void uiEndScreenScrollArea(UIRect area, float contentHeight, UIScrollState& scroll,
                           float scrollbarWidth, float scrollbarInset)
{
    endScreenScrollArea(area, contentHeight, scroll, scrollbarWidth, scrollbarInset);
}
