#include "luau/luau-app-ui.h"
#include <nlohmann/json.hpp>
#include "luau/luau-object-events.h"

#include "camera.h"
#include "debug/debug-visuals.h"
#include "game/resident-state-module.h"
#include "debug/structured-log.h"
#include "game/window-bridge-module.h"
#include "gui/gui-coord.h"
#include "gui/ui-input-ownership.h"
#include "gui/ui-layout-primitives.h"
#include "gui/ui-scale.h"
#include "gui/ui-typography.h"
#include "gui/ui-system.h"
#include "gui/ui-system-internal.h"
#include "gui/font-stuff/font-loader.h"
#include "gui/ui-text-input.h"
#include "gamemode/map-config.h"
#include "input/input-router.h"
#include "render/render-command.h"

#include <GLFW/glfw3.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <map>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace LuauAppUi {

namespace {

struct AppDef {
    std::string id;
    std::string title;
    float width = 520.0f;
    float height = 360.0f;
    bool nav = true;
};

struct WindowRect {
    float x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f;
    float specX = 0.0f, specY = 0.0f, specW = 0.0f, specH = 0.0f;
    bool initialized = false;
};

struct WidgetRectKey {
    float x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f;
};

struct ScriptUi {
    std::string activeApp;
    std::string requestedApp;
    std::vector<Widget> widgets;
    std::map<std::string, AppDef> apps;
    std::unordered_map<std::string, WidgetResult> resultById;
    std::unordered_map<std::string, WindowRect> windows;
    std::unordered_map<std::string, UIScrollState> scrolls;
    std::unordered_map<std::string, UITextInputState> textInputs;
    std::unordered_map<std::string, std::string> textPrev;
    std::unordered_map<std::string, bool> hoverPrev;
    std::unordered_map<std::string, float> scrollPrev;
    std::map<std::string, WidgetRectKey> dropTargets;
    // Bounded gui.rendered edge cache: key changes only when a visible widget
    // appears, changes geometry/appearance, or disappears.
    std::unordered_map<std::string, std::string> renderedKeys;
    std::unordered_set<std::string> renderedSeen;
    std::unordered_map<std::string, int> buttonStates;
};

struct State {
    std::map<std::string, ScriptUi> scripts;
    std::vector<DropEvent> pendingDrops;
    std::string focusScript;
    std::string focusWidget;
    bool keyboardFocusDirty = false;
    std::unordered_map<std::string, int> pendingActivations;
    std::unordered_map<std::string, float> pendingSliderDelta;
    uint64_t evidenceTick = 0;
    uint32_t sessionId = 0;
    uint32_t playerId = 0;
    int frame = 0;
    struct DragWindow {
        bool active = false;
        bool resize = false;
        std::string scriptId;
        std::string windowKey;
        float offsetX = 0.0f;
        float offsetY = 0.0f;
    } drag;
    bool prevMouseDown = false;
    std::unordered_map<int, bool> keyPrev;
    std::unordered_map<int, bool> keyNow;
};

State& state()
{
    static State value;
    return value;
}

std::string keyJoin(const std::string& a, const std::string& b,
                    const std::string& c = std::string())
{
    std::string out = a;
    out.push_back('\x1f');
    out += b;
    if (!c.empty())
    {
        out.push_back('\x1f');
        out += c;
    }
    return out;
}

void emit(const char* event, const std::string& scriptId,
          const std::string& appId, const std::string& widgetId,
          const char* reason, const nlohmann::json& extra)
{
    nlohmann::json fields = extra.is_object() ? extra : nlohmann::json::object();
    const State& s = state();
    fields["script_id"] = scriptId;
    fields["app_id"] = appId;
    if (!widgetId.empty())
        fields["widget_id"] = widgetId;
    fields["frame"] = s.frame;
    fields["tick"] = s.evidenceTick;
    fields["session_id"] = s.sessionId;
    fields["player_id"] = s.playerId;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Gui, StructuredLevel::Important, event, scriptId,
        reason, static_cast<uint32_t>(s.evidenceTick), fields, __FILE__,
        __LINE__, __func__);
}

bool pointerInteractive()
{
    return mimita::game::hostCursorMode() != 2;
}

std::string widgetRenderKey(const std::string& appId, const Widget& w)
{
    std::string key = appId;
    key.push_back('\x1f');
    key += w.type;
    key += w.enabled ? "|1|" : "|0|";
    key += w.text;
    key.push_back('|');
    key += std::to_string(static_cast<int>(std::lround(w.x * 10.0f)));
    key.push_back(',');
    key += std::to_string(static_cast<int>(std::lround(w.y * 10.0f)));
    key.push_back(',');
    key += std::to_string(static_cast<int>(std::lround(w.w * 10.0f)));
    key.push_back(',');
    key += std::to_string(static_cast<int>(std::lround(w.h * 10.0f)));
    key.push_back('|');
    key += std::to_string(static_cast<int>(std::lround(w.value * 100.0f)));
    key.push_back(w.checked ? '1' : '0');
    return key;
}

glm::vec4 colorOf(const Widget& w, bool text)
{
    return text ? glm::vec4(w.fgR, w.fgG, w.fgB, w.fgA)
                : glm::vec4(w.bgR, w.bgG, w.bgB, w.bgA);
}

void cursorDesign(GLFWwindow* window, float& outX, float& outY)
{
    double wx = 0.0, wy = 0.0;
    InputRouter::cursorPos(window, &wx, &wy);
    double fbx = wx, fby = wy;
    GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
    cs.cursorWindowToScreen(wx, wy, fbx, fby);
    outX = cs.screenToDesignX(static_cast<float>(fbx));
    outY = cs.screenToDesignY(static_cast<float>(fby));
}

int keyFromName(const std::string& name)
{
    std::string lowered;
    for (char c : name)
        lowered.push_back(static_cast<char>(
            std::tolower(static_cast<unsigned char>(c))));
    if (lowered.size() == 1)
    {
        const char c = lowered[0];
        if (c >= 'a' && c <= 'z') return GLFW_KEY_A + (c - 'a');
        if (c >= '0' && c <= '9') return GLFW_KEY_0 + (c - '0');
    }
    if (lowered == "space") return GLFW_KEY_SPACE;
    if (lowered == "enter" || lowered == "return") return GLFW_KEY_ENTER;
    if (lowered == "escape" || lowered == "esc") return GLFW_KEY_ESCAPE;
    if (lowered == "tab") return GLFW_KEY_TAB;
    if (lowered == "backspace") return GLFW_KEY_BACKSPACE;
    if (lowered == "delete") return GLFW_KEY_DELETE;
    if (lowered == "left") return GLFW_KEY_LEFT;
    if (lowered == "right") return GLFW_KEY_RIGHT;
    if (lowered == "up") return GLFW_KEY_UP;
    if (lowered == "down") return GLFW_KEY_DOWN;
    if (lowered == "home") return GLFW_KEY_HOME;
    if (lowered == "end") return GLFW_KEY_END;
    if (lowered == "shift") return GLFW_KEY_LEFT_SHIFT;
    if (lowered == "ctrl") return GLFW_KEY_LEFT_CONTROL;
    if (lowered == "alt") return GLFW_KEY_LEFT_ALT;
    // Normalized controller/gamepad aliases for keyboard-focus activation.
    if (lowered == "controller_a" || lowered == "gamepad_a" ||
        lowered == "controller_accept") return GLFW_KEY_ENTER;
    if (lowered == "controller_b" || lowered == "gamepad_b" ||
        lowered == "controller_cancel") return GLFW_KEY_ESCAPE;
    if (lowered == "controller_start" || lowered == "gamepad_start" ||
        lowered == "controller_select") return GLFW_KEY_TAB;
    if (lowered == "controller_dpad_left" || lowered == "gamepad_dpad_left")
        return GLFW_KEY_LEFT;
    if (lowered == "controller_dpad_right" || lowered == "gamepad_dpad_right")
        return GLFW_KEY_RIGHT;
    if (lowered == "controller_dpad_up" || lowered == "gamepad_dpad_up")
        return GLFW_KEY_UP;
    if (lowered == "controller_dpad_down" || lowered == "gamepad_dpad_down")
        return GLFW_KEY_DOWN;
    if (lowered.size() >= 2 && lowered[0] == 'f')
    {
        const int n = std::atoi(lowered.c_str() + 1);
        if (n >= 1 && n <= 12) return GLFW_KEY_F1 + (n - 1);
    }
    return GLFW_KEY_UNKNOWN;
}

WidgetResult& resultSlot(ScriptUi& script, const std::string& id)
{
    WidgetResult& slot = script.resultById[id];
    return slot;
}

float widgetTextScale(const Widget& w, float legacyScale)
{
    if (!w.fontRole.empty()) {
        const float geometry = std::max(0.01f, UiScale::geometryScale());
        // uiDrawText/uiButton apply geometryScale * textScale * dpi and the
        // minimum-readable clamp; pre-divide so role pixels are exact.
        return UiTypography::rolePixelSize(w.fontRole) /
               ((float)fontLineHeight * geometry);
    }
    return legacyScale;
}

void applySharedWidgetLayout(Widget& w)
{
    if (w.type == "window") return; // windows own drag/resize runtime rect
    UiLayout::Box box{w.x, w.y, w.w, w.h, w.minW, w.maxW, w.minH, w.maxH,
                      w.anchorX, w.anchorY};
    UiLayout::resolveBox(box, 1920.0f, 1080.0f);
    w.x = box.x; w.y = box.y; w.w = box.w; w.h = box.h;
}

void drawLabel(GLFWwindow* window, const Widget& w, const glm::vec4& color,
               const std::string& text, float scale)
{
    (void)window;
    GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
    const float drawScale = widgetTextScale(w, scale);
    const float x = cs.designToScreenX(w.x);
    const float y = cs.designToScreenY(w.y);
    if (!w.wrap || w.w <= 8.0f) {
        uiDrawText(text.c_str(), x, y, drawScale, color);
        return;
    }
    const float linePx = (float)fontLineHeight * UiTypography::resolveLegacyScale(
        drawScale, UiScale::geometryScale(), (float)fontLineHeight);
    const float maxWidthPx = cs.designToScreenX(w.w);
    const std::vector<std::string> lines = UiLayout::wrapText(
        text, maxWidthPx, drawScale,
        [](const char* s, float sc) { return uiMeasureText(s, sc); });
    for (std::size_t i = 0; i < lines.size(); ++i) {
        if (lines[i].empty()) continue;
        uiDrawText(lines[i].c_str(), x, y + linePx * static_cast<float>(i),
                   drawScale, color);
    }
}

void configureRect(const GuiCoordinateSystem& cs, const Widget& w,
                   UIRect& out)
{
    out = cs.designToScreen({w.x, w.y, w.w, w.h});
}

void readJsonColor(const nlohmann::json& spec, const char* key,
                   float& r, float& g, float& b, float& a)
{
    if (!spec.is_object() || !spec.contains(key)) return;
    const nlohmann::json& c = spec[key];
    if (c.is_array() && c.size() >= 3) {
        if (c[0].is_number()) r = c[0].get<float>();
        if (c[1].is_number()) g = c[1].get<float>();
        if (c[2].is_number()) b = c[2].get<float>();
        if (c.size() >= 4 && c[3].is_number()) a = c[3].get<float>();
    } else if (c.is_object()) {
        if (c.contains("r") && c["r"].is_number()) r = c["r"].get<float>();
        if (c.contains("g") && c["g"].is_number()) g = c["g"].get<float>();
        if (c.contains("b") && c["b"].is_number()) b = c["b"].get<float>();
        if (c.contains("a") && c["a"].is_number()) a = c["a"].get<float>();
    }
}

void populateAuthoredMapGui()
{
    State& s = state();
    static const std::string kScriptId = "__map_authored_gui__";
    ScriptUi& script = s.scripts[kScriptId];
    script.widgets.clear();
    script.dropTargets.clear();
    script.activeApp = "map";
    script.requestedApp = "map";
    std::vector<std::string> ids;
    for (const MapAttachment& attachment :
         MapConfigRegistry::instance().attachments()) {
        const std::string& type = attachment.type;
        std::string widgetType;
        if (type == "Frame") widgetType = "panel";
        else if (type == "Label") widgetType = "label";
        else if (type == "Button") widgetType = "button";
        else if (type == "ScreenGui") continue;
        else continue;
        nlohmann::json spec = nlohmann::json::object();
        std::string fallbackText;
        try {
            if (!attachment.value.empty() && attachment.value.front() == '{') {
                nlohmann::json parsed = nlohmann::json::parse(
                    attachment.value, nullptr, false);
                if (!parsed.is_discarded() && parsed.is_object())
                    spec = std::move(parsed);
            } else {
                fallbackText = attachment.value;
            }
        } catch (...) {
            fallbackText = attachment.value;
        }
        Widget w;
        w.scriptId = kScriptId;
        w.appId = "map";
        w.id = attachment.id;
        w.type = widgetType;
        const float fallbackW = widgetType == "label" ? 320.0f
            : (widgetType == "button" ? 190.0f : 300.0f);
        const float fallbackH = widgetType == "button" ? 38.0f
            : (widgetType == "label" ? 28.0f : 160.0f);
        const float scaleW = attachment.localScale.x > 1.01f
            ? attachment.localScale.x : fallbackW;
        const float scaleH = attachment.localScale.y > 1.01f
            ? attachment.localScale.y : fallbackH;
        w.x = spec.value("x", attachment.localPosition.x);
        w.y = spec.value("y", attachment.localPosition.y);
        w.w = spec.value("w", scaleW);
        w.h = spec.value("h", scaleH);
        w.text = spec.value("text", fallbackText.empty()
            ? spec.value("title", std::string()) : fallbackText);
        w.title = spec.value("title", w.text);
        w.visible = spec.value("visible", true);
        w.enabled = spec.value("enabled", true);
        w.fontSize = spec.value("font_size", 0.32f);
        if (widgetType == "label") {
            w.bgR = 0.0f; w.bgG = 0.0f; w.bgB = 0.0f; w.bgA = 0.0f;
            w.fgR = 0.95f; w.fgG = 0.97f; w.fgB = 1.0f; w.fgA = 1.0f;
        } else if (widgetType == "button") {
            w.bgR = 0.16f; w.bgG = 0.34f; w.bgB = 0.58f; w.bgA = 0.96f;
            w.fgR = 0.96f; w.fgG = 0.98f; w.fgB = 1.0f; w.fgA = 1.0f;
        } else {
            w.bgR = 0.08f; w.bgG = 0.10f; w.bgB = 0.16f; w.bgA = 0.92f;
            w.fgR = 0.90f; w.fgG = 0.94f; w.fgB = 1.0f; w.fgA = 1.0f;
        }
        readJsonColor(spec, "color", w.bgR, w.bgG, w.bgB, w.bgA);
        readJsonColor(spec, "background", w.bgR, w.bgG, w.bgB, w.bgA);
        readJsonColor(spec, "text_color", w.fgR, w.fgG, w.fgB, w.fgA);
        readJsonColor(spec, "foreground", w.fgR, w.fgG, w.fgB, w.fgA);
        // World-space persistent project GUI: project the authored world
        // anchor through the shared DebugVis projection into design space.
        const bool worldSpace = spec.value("space", std::string("screen")) == "world";
        const bool surfaceSpace = spec.value("space", std::string("screen")) == "surface";
        if (worldSpace || surfaceSpace) {
            glm::vec3 worldPos = attachment.localPosition;
            if (spec.contains("world_pos") && spec["world_pos"].is_array() &&
                spec["world_pos"].size() >= 3) {
                for (int i = 0; i < 3; ++i)
                    if (spec["world_pos"][i].is_number())
                        worldPos[i] = spec["world_pos"][i].get<float>();
            }
            std::string surfaceParent;
            glm::vec3 surfaceOffset(0.0f);
            if (surfaceSpace) {
                surfaceParent = spec.value("surface_parent", std::string());
                if (spec.contains("surface_offset") &&
                    spec["surface_offset"].is_array() &&
                    spec["surface_offset"].size() >= 3) {
                    for (int i = 0; i < 3; ++i)
                        if (spec["surface_offset"][i].is_number())
                            surfaceOffset[i] =
                                spec["surface_offset"][i].get<float>();
                }
                const MapConfigRegistry& registry =
                    MapConfigRegistry::instance();
                glm::vec3 parentPos(0.0f);
                bool parentFound = false;
                if (const AuthoredBlock* block =
                        registry.findBlock(surfaceParent)) {
                    parentPos = block->position;
                    parentFound = true;
                } else if (const MapEntity* entity =
                               registry.findEntity(surfaceParent)) {
                    parentPos = entity->position;
                    parentFound = true;
                } else if (const MapVehicleSpawn* vehicle =
                               registry.findVehicle(surfaceParent)) {
                    parentPos = vehicle->position;
                    parentFound = true;
                } else {
                    for (const MapAttachment& parent :
                         registry.attachments())
                        if (parent.id == surfaceParent) {
                            parentPos = parent.localPosition;
                            parentFound = true;
                            break;
                        }
                }
                // Surface-anchored GUI follows the live authored object; if the
                // parent is missing after a reload fall back to the saved
                // world_pos/localPosition instead of vanishing silently.
                if (parentFound)
                    worldPos = parentPos + surfaceOffset;
            }
            const float maxDistance = std::max(
                1.0f, static_cast<float>(spec.value("max_distance_m", 40.0)));
            Camera* camera = mimita::game::cameraPtr();
            float screenX = 0.0f, screenY = 0.0f;
            float distance = camera
                ? glm::length(worldPos - camera->pos) : 1.0e9f;
            const bool projected = camera &&
                DebugVis::projectToScreen(*camera, worldPos, screenX, screenY);
            const bool worldVisible = projected && distance <= maxDistance;
            if (!worldVisible)
                w.visible = false;
            else {
                GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
                w.x = cs.screenToDesignX(screenX) - w.w * 0.5f;
                w.y = cs.screenToDesignY(screenY) - w.h * 0.5f;
            }
            static std::unordered_map<std::string, std::uint64_t> lastWorldEmitMs;
            static std::unordered_map<std::string, std::string> lastWorldKey;
            const std::uint64_t nowMs = static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now().time_since_epoch()).count());
            const std::string key = std::to_string(projected ? 1 : 0) + "|" +
                std::to_string(worldVisible ? 1 : 0) + "|" +
                std::to_string((int)std::lround(screenX)) + "|" +
                std::to_string((int)std::lround(screenY)) + "|" +
                std::to_string((int)std::lround(distance * 10.0f)) + "|" +
                (surfaceSpace ? surfaceParent : std::string());
            if (key != lastWorldKey[attachment.id] &&
                nowMs - lastWorldEmitMs[attachment.id] >= 200) {
                lastWorldKey[attachment.id] = key;
                lastWorldEmitMs[attachment.id] = nowMs;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Gui, StructuredLevel::Important,
                    "map-editor.gui.world.rendered", attachment.id,
                    "world-space authored GUI projected into view", 0,
                    nlohmann::json{{"id", attachment.id},
                                   {"type", attachment.type},
                                   {"space", surfaceSpace ? "surface" : "world"},
                                   {"surface_parent", surfaceParent},
                                   {"surface_offset", {surfaceOffset.x,
                                                       surfaceOffset.y,
                                                       surfaceOffset.z}},
                                   {"world_pos", {worldPos.x, worldPos.y, worldPos.z}},
                                   {"screen_x", screenX}, {"screen_y", screenY},
                                   {"design_x", w.x}, {"design_y", w.y},
                                   {"distance_m", distance},
                                   {"max_distance_m", maxDistance},
                                   {"visible", worldVisible}},
                    __FILE__, __LINE__, __func__);
            }
        }
        script.widgets.push_back(std::move(w));
        ids.push_back(attachment.id);
    }
    static std::string lastIdsKey;
    std::string idsKey;
    for (const std::string& id : ids) {
        idsKey += id;
        idsKey.push_back('\x1f');
    }
    if (idsKey != lastIdsKey) {
        lastIdsKey = idsKey;
        nlohmann::json idList = nlohmann::json::array();
        for (const std::string& id : ids) idList.push_back(id);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Gui, StructuredLevel::Important,
            "map-editor.gui.rendered", "__map_authored_gui__",
            "persistent authored GUI objects rendered from map attachments", 0,
            nlohmann::json{{"count", ids.size()}, {"ids", idList}},
            __FILE__, __LINE__, __func__);
    }
}

} // namespace

void ensureScript(const std::string& scriptId)
{
    state().scripts.try_emplace(scriptId);
}

void forgetScript(const std::string& scriptId)
{
    state().scripts.erase(scriptId);
    if (state().drag.active && state().drag.scriptId == scriptId)
        state().drag.active = false;
    if (state().focusScript == scriptId)
    {
        state().focusScript.clear();
        state().focusWidget.clear();
    }
}

void clearAll()
{
    State& s = state();
    s.scripts.clear();
    s.pendingDrops.clear();
    s.focusScript.clear();
    s.focusWidget.clear();
    s.pendingActivations.clear();
    s.pendingSliderDelta.clear();
    s.keyboardFocusDirty = false;
    s.drag = {};
    s.prevMouseDown = false;
}

void setEvidenceContext(std::uint64_t tick, std::uint32_t sessionId,
                        std::uint32_t playerId)
{
    State& s = state();
    s.evidenceTick = tick;
    s.sessionId = sessionId;
    s.playerId = playerId;
}

nlohmann::json evidenceFields()
{
    const State& s = state();
    return nlohmann::json{{"frame", s.frame},
                          {"tick", s.evidenceTick},
                          {"session_id", s.sessionId},
                          {"player_id", s.playerId}};
}

std::uint64_t evidenceTick()
{
    return state().evidenceTick;
}

int currentFrame()
{
    return state().frame;
}

void beginScriptFrame(const std::string& scriptId, const std::string& appId)
{
    State& s = state();
    ScriptUi& script = s.scripts[scriptId];
    script.widgets.clear();
    script.dropTargets.clear();
    if (!appId.empty())
        script.requestedApp = appId;
    if (!script.requestedApp.empty())
        script.activeApp = script.requestedApp;
    if (script.activeApp.empty())
        script.activeApp = "default";
}

void submitWidget(const std::string& scriptId, const Widget& input)
{
    State& s = state();
    ScriptUi& script = s.scripts[scriptId];
    Widget widget = input;
    widget.scriptId = scriptId;
    if (widget.appId.empty())
        widget.appId = script.activeApp.empty() ? "default" : script.activeApp;
    if (widget.id.empty())
    {
        static unsigned counter = 0;
        widget.id = "widget-" + std::to_string(++counter);
    }
    if (widget.type == "drop_target")
    {
        WidgetRectKey key;
        key.x = widget.x;
        key.y = widget.y;
        key.w = widget.w;
        key.h = widget.h;
        script.dropTargets[widget.id] = key;
    }
    script.widgets.push_back(std::move(widget));
}

WidgetResult result(const std::string& scriptId, const std::string& widgetId)
{
    auto found = state().scripts.find(scriptId);
    if (found == state().scripts.end())
        return {};
    auto slot = found->second.resultById.find(widgetId);
    if (slot == found->second.resultById.end())
        return {};
    return slot->second;
}

WidgetResult takeResult(const std::string& scriptId,
                        const std::string& widgetId)
{
    auto found = state().scripts.find(scriptId);
    if (found == state().scripts.end())
        return {};
    auto slot = found->second.resultById.find(widgetId);
    if (slot == found->second.resultById.end())
        return {};
    WidgetResult out = slot->second;
    slot->second.userChanged = false;
    return out;
}

void setFocus(const std::string& scriptId, const std::string& widgetId)
{
    State& s = state();
    s.focusScript = widgetId.empty() ? std::string() : scriptId;
    s.focusWidget = widgetId;
    auto found = s.scripts.find(scriptId);
    if (found != s.scripts.end())
    {
        for (auto& entry : found->second.textInputs)
        {
            if (entry.first == widgetId || entry.first.rfind(widgetId + "\x1f", 0) == 0)
                entry.second.focused = true;
        }
    }
}

bool registerApp(const std::string& scriptId, const std::string& appId,
                 const std::string& title, float width, float height,
                 bool nav)
{
    if (appId.empty() || appId.size() > 64)
        return false;
    ScriptUi& script = state().scripts[scriptId];
    AppDef def;
    def.id = appId;
    def.title = title.empty() ? appId : title;
    def.width = std::clamp(width > 0.0f ? width : 520.0f, 120.0f, 1900.0f);
    def.height = std::clamp(height > 0.0f ? height : 360.0f, 80.0f, 1060.0f);
    def.nav = nav;
    script.apps[appId] = def;
    if (script.activeApp.empty() || script.activeApp == "default")
        script.activeApp = appId;
    emit("luau.app.registered", scriptId, appId, "", "registered",
         {{"title", def.title}, {"width", def.width}, {"height", def.height},
          {"nav", nav}});
    return true;
}

bool navigateApp(const std::string& scriptId, const std::string& appId)
{
    ScriptUi& script = state().scripts[scriptId];
    if (script.apps.find(appId) == script.apps.end())
        return false;
    if (script.activeApp == appId)
        return true;
    script.activeApp = appId;
    script.requestedApp = appId;
    emit("luau.app.navigated", scriptId, appId, "", "navigated", {});
    return true;
}

std::string activeApp(const std::string& scriptId)
{
    auto found = state().scripts.find(scriptId);
    if (found == state().scripts.end())
        return {};
    return found->second.activeApp;
}

bool scriptDrawing(const std::string& scriptId, const std::string& appId)
{
    auto found = state().scripts.find(scriptId);
    if (found == state().scripts.end())
        return false;
    const ScriptUi& script = found->second;
    if (!appId.empty() && script.activeApp != appId)
        return false;
    for (const Widget& widget : script.widgets)
    {
        if (!widget.visible)
            continue;
        if (!widget.appId.empty() && widget.appId != script.activeApp)
            continue;
        return true;
    }
    return false;
}

std::vector<std::string> appList(const std::string& scriptId)
{
    std::vector<std::string> out;
    auto found = state().scripts.find(scriptId);
    if (found == state().scripts.end())
        return out;
    for (const auto& entry : found->second.apps)
        out.push_back(entry.first);
    return out;
}

nlohmann::json appInfo(const std::string& scriptId, const std::string& appId)
{
    auto found = state().scripts.find(scriptId);
    if (found == state().scripts.end())
        return nlohmann::json::object();
    const auto& apps = found->second.apps;
    auto app = apps.find(appId.empty() ? found->second.activeApp : appId);
    if (app == apps.end())
        return nlohmann::json::object();
    return nlohmann::json{{"id", app->second.id},
                          {"title", app->second.title},
                          {"width", app->second.width},
                          {"height", app->second.height},
                          {"nav", app->second.nav},
                          {"active", app->second.id == found->second.activeApp}};
}

void simulatePointerDesign(float designX, float designY)
{
    int winW = 1920, winH = 1080;
    if (!mimita::game::hostWindowSize(winW, winH) || winW <= 0 || winH <= 0)
    {
        winW = static_cast<int>(std::max(1.0f, uiScreenW()));
        winH = static_cast<int>(std::max(1.0f, uiScreenH()));
    }
    const double winX = static_cast<double>(designX) * winW /
                        GuiCoordinateSystem::DESIGN_W;
    const double winY = static_cast<double>(designY) * winH /
                        GuiCoordinateSystem::DESIGN_H;
    InputRouter::ingestCursor(winX, winY, InputRouter::Source::Agent);
}

void simulateMouseButton(bool down)
{
    InputRouter::ingestMouseButton(0, down ? GLFW_PRESS : GLFW_RELEASE,
                                   InputRouter::Source::Agent);
}

void simulateKey(const std::string& keyName, bool down)
{
    const int key = keyFromName(keyName);
    if (key <= 0)
        return;
    InputRouter::ingestKey(key, 0, down ? GLFW_PRESS : GLFW_RELEASE, 0,
                           InputRouter::Source::Agent);
    state().keyNow[key] = down;
    if (down)
        handleKey(key, GLFW_PRESS, 0);
}

void simulateChar(unsigned int codepoint)
{
    InputRouter::ingestText(codepoint, InputRouter::Source::Agent);
    handleChar(codepoint);
}

bool textInputFocused()
{
    for (auto& script : state().scripts)
        for (auto& entry : script.second.textInputs)
            if (entry.second.focused)
                return true;
    return false;
}

bool handleChar(unsigned int codepoint)
{
    bool handled = false;
    for (auto& script : state().scripts)
    {
        for (auto& entry : script.second.textInputs)
        {
            UITextInputState& input = entry.second;
            if (!input.focused)
                continue;
            UITextInputOptions options;
            options.maxLength = 200;
            if (uiTextInputHandleChar(input, codepoint, options))
            {
                input.lastActivityMs = static_cast<uint64_t>(
                    glfwGetTime() * 1000.0);
                handled = true;
            }
        }
    }
    return handled;
}

std::string keyboardFocusKey(const std::string& scriptId,
                             const std::string& widgetId)
{
    return scriptId + "\x1f" + widgetId;
}

bool handleKey(int key, int action, int mods)
{
    bool handled = false;
    GLFWwindow* window = InputRouter::window();
    for (auto& script : state().scripts)
    {
        for (auto& entry : script.second.textInputs)
        {
            UITextInputState& input = entry.second;
            if (!input.focused)
                continue;
            UITextInputOptions options;
            options.maxLength = 200;
            uiTextInputHandleKey(window, input, key, action, mods, options);
            handled = true;
        }
    }
    if (handled)
        return true;
    State& s = state();
    if (action != GLFW_PRESS && action != GLFW_REPEAT)
        return false;
    // Normalized keyboard/controller navigation maps to Tab/arrows/Enter/Space.
    // Locked gameplay cursor (mode 2) owns input; UI cannot activate.
    if (!pointerInteractive())
        return false;
    const bool navKey = key == GLFW_KEY_TAB || key == GLFW_KEY_LEFT ||
                        key == GLFW_KEY_RIGHT || key == GLFW_KEY_UP ||
                        key == GLFW_KEY_DOWN || key == GLFW_KEY_ENTER ||
                        key == GLFW_KEY_KP_ENTER || key == GLFW_KEY_SPACE;
    if (!navKey)
        return false;
    struct FocusEntry { std::string scriptId; std::string widgetId; std::string type; };
    std::vector<FocusEntry> entries;
    for (const auto& scriptEntry : s.scripts)
    {
        if (scriptEntry.first == "__map_authored_gui__")
            continue;
        const ScriptUi& script = scriptEntry.second;
        if (script.widgets.empty())
            continue;
        for (const Widget& w : script.widgets)
        {
            if (!w.appId.empty() && w.appId != script.activeApp)
                continue;
            if (!w.visible || !w.enabled || w.id.empty())
                continue;
            if (w.type != "button" && w.type != "checkbox" &&
                w.type != "slider" && w.type != "text_input")
                continue;
            entries.push_back(FocusEntry{scriptEntry.first, w.id, w.type});
        }
    }
    if (entries.empty())
        return false;
    int current = -1;
    for (int i = 0; i < static_cast<int>(entries.size()); ++i)
    {
        if (entries[i].scriptId == s.focusScript &&
            entries[i].widgetId == s.focusWidget)
        {
            current = i;
            break;
        }
    }
    auto focusEntry = [&](int index) {
        if (index < 0 || index >= static_cast<int>(entries.size()))
            return;
        s.focusScript = entries[index].scriptId;
        s.focusWidget = entries[index].widgetId;
        s.keyboardFocusDirty = true;
    };
    if (key == GLFW_KEY_TAB)
    {
        const int step = (mods & GLFW_MOD_SHIFT) ? -1 : 1;
        int next = current < 0 ? (step > 0 ? 0 : static_cast<int>(entries.size()) - 1)
                               : (current + step + static_cast<int>(entries.size())) %
                                     static_cast<int>(entries.size());
        focusEntry(next);
        return true;
    }
    const bool activateKey = key == GLFW_KEY_ENTER ||
                             key == GLFW_KEY_KP_ENTER || key == GLFW_KEY_SPACE;
    if (activateKey)
    {
        if (current < 0)
            return false;
        const FocusEntry& entry = entries[current];
        if (entry.type == "button" || entry.type == "checkbox")
        {
            s.pendingActivations[keyboardFocusKey(entry.scriptId,
                                                  entry.widgetId)] = key;
            s.keyboardFocusDirty = false;
            return true;
        }
        return false;
    }
    // Arrow keys: focused slider adjusts; otherwise move focus.
    if (current >= 0 && entries[current].type == "slider" &&
        (key == GLFW_KEY_LEFT || key == GLFW_KEY_RIGHT ||
         key == GLFW_KEY_UP || key == GLFW_KEY_DOWN))
    {
        const float delta = (key == GLFW_KEY_LEFT || key == GLFW_KEY_DOWN)
                                ? -0.05f : 0.05f;
        s.pendingSliderDelta[keyboardFocusKey(entries[current].scriptId,
                                              entries[current].widgetId)] += delta;
        return true;
    }
    if (key == GLFW_KEY_LEFT || key == GLFW_KEY_UP || key == GLFW_KEY_RIGHT ||
        key == GLFW_KEY_DOWN)
    {
        const int step = (key == GLFW_KEY_LEFT || key == GLFW_KEY_UP) ? -1 : 1;
        int next = current < 0 ? 0
                               : (current + step + static_cast<int>(entries.size())) %
                                     static_cast<int>(entries.size());
        focusEntry(next);
        return true;
    }
    return false;
}

void simulateScroll(float delta)
{
    UISys::gScrollYOffset = static_cast<double>(delta);
}

void queueDrop(const std::vector<std::string>& paths)
{
    if (paths.empty())
        return;
    DropEvent event;
    event.paths = paths;
    State& s = state();
    float designX = 0.0f, designY = 0.0f;
    GLFWwindow* window = InputRouter::window();
    cursorDesign(window, designX, designY);
    std::string bestScript;
    for (const auto& scriptEntry : s.scripts)
    {
        const ScriptUi& script = scriptEntry.second;
        for (auto it = script.dropTargets.rbegin();
             it != script.dropTargets.rend(); ++it)
        {
            const WidgetRectKey& r = it->second;
            if (designX >= r.x && designX <= r.x + r.w &&
                designY >= r.y && designY <= r.y + r.h)
            {
                event.target = it->first;
                bestScript = scriptEntry.first;
                break;
            }
        }
        if (!event.target.empty())
            break;
    }
    s.pendingDrops.push_back(event);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Gui, StructuredLevel::Important,
        "gui.drop.received", bestScript, event.target.empty() ? "dropped" : "targeted",
        0,
        nlohmann::json{{"script_id", bestScript}, {"target", event.target},
                       {"path_count", event.paths.size()},
                       {"paths", event.paths}},
        __FILE__, __LINE__, __func__);
}

std::vector<DropEvent> takeDrops()
{
    State& s = state();
    std::vector<DropEvent> out;
    out.swap(s.pendingDrops);
    return out;
}

bool keyDown(const std::string& keyName)
{
    const int key = keyFromName(keyName);
    if (key <= 0)
        return false;
    return InputRouter::keyDown(key);
}

bool keyPressed(const std::string& keyName)
{
    const int key = keyFromName(keyName);
    if (key <= 0)
        return false;
    const bool now = InputRouter::keyDown(key);
    State& s = state();
    auto prev = s.keyPrev.find(key);
    const bool was = prev != s.keyPrev.end() ? prev->second : false;
    s.keyNow[key] = now;
    return now && !was;
}

bool mouseDown(int button)
{
    return InputRouter::mouseDown(button);
}

nlohmann::json cursorInfo()
{
    float designX = 0.0f, designY = 0.0f;
    cursorDesign(InputRouter::window(), designX, designY);
    double wx = 0.0, wy = 0.0;
    InputRouter::cursorPos(InputRouter::window(), &wx, &wy);
    return nlohmann::json{{"x", designX},
                          {"y", designY},
                          {"design_x", designX},
                          {"design_y", designY},
                          {"window_x", wx},
                          {"window_y", wy},
                          {"down", InputRouter::mouseDown(0)}};
}

float screenWidth()
{
    return GuiCoordinateSystem::DESIGN_W;
}

float screenHeight()
{
    return GuiCoordinateSystem::DESIGN_H;
}

void render(GLFWwindow* window)
{
    if (!window)
        return;
    populateAuthoredMapGui();
    State& s = state();
    s.frame = UISys::gFrame > 0 ? UISys::gFrame : s.frame + 1;
    const bool interactive = pointerInteractive();
    const bool down = interactive && InputRouter::mouseDown(0);
    const bool downEdge = down && !s.prevMouseDown;
    float pointerX = 0.0f, pointerY = 0.0f;
    cursorDesign(window, pointerX, pointerY);
    GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
    namespace r = mimita::game::render;

    for (auto& scriptEntry : s.scripts)
    {
        const std::string scriptId = scriptEntry.first;
        ScriptUi& script = scriptEntry.second;
        if (script.widgets.empty())
        {
            script.renderedKeys.clear();
            script.renderedSeen.clear();
            continue;
        }
        for (Widget& widget : script.widgets)
            applySharedWidgetLayout(widget);
        // Only the active app's widgets are presented.
        std::vector<const Widget*> list;
        list.reserve(script.widgets.size());
        for (const Widget& widget : script.widgets)
            if (widget.appId.empty() || widget.appId == script.activeApp)
                list.push_back(&widget);
        int visibleCount = 0;
        for (const Widget* item : list)
            if (item->visible) ++visibleCount;
        script.renderedSeen.clear();

        std::vector<Widget> scrollStackWidget;
        struct OpenScroll {
            std::string id;
            std::string appId;
            UIRect area;
            float contentHeight = 0.0f;
            float previousScroll = 0.0f;
        };
        std::vector<OpenScroll> opens;
        int clipDepth = 0;

        for (const Widget* item : list)
        {
            const Widget& w = *item;
            const std::string appId = w.appId.empty() ? script.activeApp : w.appId;
            WidgetResult rslot;
            rslot.valid = true;
            rslot.x = w.x;
            rslot.y = w.y;
            rslot.w = w.w;
            rslot.h = w.h;
            rslot.value = w.value;
            rslot.checked = w.checked;
            rslot.text = w.text;
            if (w.visible && !w.id.empty() && scriptId != "__map_authored_gui__")
            {
                const bool renderType = w.type == "window" || w.type == "panel" ||
                    w.type == "label" || w.type == "button" || w.type == "checkbox" ||
                    w.type == "slider" || w.type == "text_input" || w.type == "image" ||
                    w.type == "draw_rect" || w.type == "draw_text";
                if (renderType)
                {
                    const std::string key = widgetRenderKey(appId, w);
                    auto prev = script.renderedKeys.find(w.id);
                    if (prev == script.renderedKeys.end() || prev->second != key)
                    {
                        script.renderedKeys[w.id] = key;
                        emit("gui.rendered", scriptId, appId, w.id, "rendered",
                             {{"type", w.type},
                              {"x", w.x}, {"y", w.y}, {"w", w.w}, {"h", w.h},
                              {"rect", {{"x", w.x}, {"y", w.y},
                                        {"w", w.w}, {"h", w.h}}},
                              {"enabled", w.enabled},
                              {"visible_count", visibleCount}});
                    }
                    script.renderedSeen.insert(w.id);
                }
            }
            if (!w.visible)
            {
                resultSlot(script, w.id) = rslot;
                continue;
            }
            if (s.keyboardFocusDirty && interactive &&
                s.focusScript == scriptId && s.focusWidget == w.id &&
                (w.type == "button" || w.type == "checkbox" ||
                 w.type == "slider" || w.type == "text_input"))
            {
                s.keyboardFocusDirty = false;
                rslot.focused = true;
                emit("gui.widget.focus", scriptId, appId, w.id, "focus",
                     {{"focused", true}, {"input", "keyboard"}});
            }
            if (w.type == "window")
            {
                const std::string windowKey = keyJoin(appId, w.id);
                WindowRect& rect = script.windows[windowKey];
                const float specW = w.w > 0.0f ? w.w : 520.0f;
                const float specH = w.h > 0.0f ? w.h : 360.0f;
                const bool specChanged = rect.initialized &&
                    (rect.specX != w.x || rect.specY != w.y ||
                     rect.specW != specW || rect.specH != specH);
                if (!rect.initialized || specChanged)
                {
                    if (specChanged && s.drag.active &&
                        s.drag.scriptId == scriptId &&
                        s.drag.windowKey == windowKey)
                        s.drag.active = false;
                    rect.x = w.x;
                    rect.y = w.y;
                    rect.w = specW;
                    rect.h = specH;
                    rect.specX = w.x;
                    rect.specY = w.y;
                    rect.specW = specW;
                    rect.specH = specH;
                    rect.initialized = true;
                }
                const float titleH = 30.0f;
                if (downEdge && !s.drag.active && w.draggable)
                {
                    const bool inTitle = pointerX >= rect.x &&
                        pointerX <= rect.x + rect.w && pointerY >= rect.y &&
                        pointerY <= rect.y + titleH;
                    const bool inCorner = w.resizable &&
                        pointerX >= rect.x + rect.w - 22.0f &&
                        pointerX <= rect.x + rect.w &&
                        pointerY >= rect.y + rect.h - 22.0f &&
                        pointerY <= rect.y + rect.h;
                    if (inTitle || inCorner)
                    {
                        s.drag.active = true;
                        s.drag.resize = inCorner;
                        s.drag.scriptId = scriptId;
                        s.drag.windowKey = windowKey;
                        s.drag.offsetX = pointerX - rect.x;
                        s.drag.offsetY = pointerY - rect.y;
                        emit(inCorner ? "gui.window.resized" : "gui.window.moved",
                             scriptId, appId, w.id,
                             inCorner ? "resize_start" : "move_start",
                             {{"x", rect.x}, {"y", rect.y},
                              {"w", rect.w}, {"h", rect.h}});
                    }
                }
                if (s.drag.active && s.drag.scriptId == scriptId &&
                    s.drag.windowKey == windowKey)
                {
                    if (down)
                    {
                        if (s.drag.resize)
                        {
                            rect.w = std::max(180.0f,
                                pointerX - rect.x);
                            rect.h = std::max(90.0f,
                                pointerY - rect.y);
                        }
                        else
                        {
                            rect.x = pointerX - s.drag.offsetX;
                            rect.y = pointerY - s.drag.offsetY;
                        }
                    }
                    else
                    {
                        emit(s.drag.resize ? "gui.window.resized"
                                           : "gui.window.moved",
                             scriptId, appId, w.id,
                             s.drag.resize ? "resize_end" : "move_end",
                             {{"x", rect.x}, {"y", rect.y},
                              {"w", rect.w}, {"h", rect.h}});
                        s.drag.active = false;
                    }
                }
                Widget draw = w;
                draw.x = rect.x;
                draw.y = rect.y;
                draw.w = rect.w;
                draw.h = rect.h;
                UIRect fb{};
                configureRect(cs, draw, fb);
                UiInputOwnership::instance().registerRegion(
                    "luau.window:" + scriptId + ":" + w.id, fb);
                uiDrawRect(fb, colorOf(draw, false), "luau-app-window");
                uiDrawRectOutline(fb, {0.45f, 0.65f, 0.95f, 0.9f},
                                  "luau-app-window-border");
                uiDrawRect({fb.x, fb.y, fb.w, titleH * cs.scaleY()},
                           {0.16f, 0.22f, 0.34f, 0.98f},
                           "luau-app-window-title");
                if (!w.title.empty())
                {
                    const std::string title = w.title;
                    GuiCoordinateSystem& c = GuiCoordinateSystem::instance();
                    uiDrawText(title.c_str(), c.designToScreenX(draw.x + 12.0f),
                               c.designToScreenY(draw.y + 7.0f),
                               std::max(0.30f, w.fontSize),
                               {0.95f, 0.97f, 1.0f, 1.0f});
                }
                const bool hovered = pointerX >= rect.x &&
                    pointerX <= rect.x + rect.w && pointerY >= rect.y &&
                    pointerY <= rect.y + rect.h;
                rslot.x = rect.x;
                rslot.y = rect.y;
                rslot.w = rect.w;
                rslot.h = rect.h;
                rslot.hovered = hovered;
                rslot.dragging = s.drag.active &&
                    s.drag.scriptId == scriptId &&
                    s.drag.windowKey == windowKey;
                resultSlot(script, w.id) = rslot;
                continue;
            }
            if (w.type == "panel")
            {
                // Panels are also interactive hit targets so Lua-authored
                // timelines can implement drag/click with cursor input while
                // reusing the same widget list/order as native controls.
                const bool hovered = interactive && pointerX >= w.x &&
                    pointerX <= w.x + w.w && pointerY >= w.y &&
                    pointerY <= w.y + w.h;
                rslot.hovered = hovered;
                rslot.pressed = hovered && down;
                rslot.clicked = hovered && downEdge;
                rslot.x = w.x;
                rslot.y = w.y;
                rslot.w = w.w;
                rslot.h = w.h;
                if (scriptId == "__map_authored_gui__")
                {
                    const std::string hoverKey = keyJoin(appId, w.id);
                    const bool wasHovered = script.hoverPrev[hoverKey];
                    if (hovered != wasHovered)
                    {
                        script.hoverPrev[hoverKey] = hovered;
                        emit("gui.widget.hover", scriptId, appId, w.id,
                             hovered ? "enter" : "leave",
                             {{"hovered", hovered}, {"type", w.type}});
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Gui, StructuredLevel::Important,
                            "map-editor.gui.hover", w.id,
                            "persistent authored GUI object hover changed", 0,
                            nlohmann::json{{"id", w.id}, {"event",
                                           hovered ? "hover" : "leave"},
                                           {"type", w.type}},
                            __FILE__, __LINE__, __func__);
                        LuauScriptHost::notifyAuthoredGuiObjectEvent(
                            w.id, hovered ? "hover" : "leave");
                    }
                    if (rslot.clicked)
                    {
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Gui, StructuredLevel::Important,
                            "map-editor.gui.object.clicked", w.id,
                            "persistent authored GUI panel clicked", 0,
                            nlohmann::json{{"id", w.id}, {"type", w.type},
                                           {"x", w.x}, {"y", w.y},
                                           {"w", w.w}, {"h", w.h}},
                            __FILE__, __LINE__, __func__);
                        LuauScriptHost::notifyAuthoredGuiObjectEvent(w.id,
                                                                     "click");
                    }
                }
                UIRect fb{};
                configureRect(cs, w, fb);
                UiInputOwnership::instance().registerRegion(
                    "luau.panel:" + scriptId + ":" + w.id, fb);
                uiDrawRect(fb, colorOf(w, false), "luau-app-panel");
                uiDrawRectOutline(fb, {0.35f, 0.42f, 0.55f, 0.85f},
                                  "luau-app-panel-border");
                resultSlot(script, w.id) = rslot;
                continue;
            }
            if (w.type == "image")
            {
                UIRect fb{};
                configureRect(cs, w, fb);
                if (!w.imagePath.empty())
                {
                    if (w.reloadImage)
                        uiDrawImageReload(w.imagePath.c_str(), fb, colorOf(w, true));
                    else
                        uiDrawImage(w.imagePath.c_str(), fb, colorOf(w, true));
                }
                else
                {
                    uiDrawRect(fb, colorOf(w, false), "luau-app-image-empty");
                }
                resultSlot(script, w.id) = rslot;
                continue;
            }
            if (w.type == "label" || w.type == "draw_text")
            {
                if (scriptId == "__map_authored_gui__")
                {
                    const bool hovered = interactive && pointerX >= w.x &&
                        pointerX <= w.x + w.w && pointerY >= w.y &&
                        pointerY <= w.y + w.h;
                    rslot.hovered = hovered;
                    rslot.clicked = hovered && downEdge;
                    const std::string hoverKey = keyJoin(appId, w.id);
                    const bool wasHovered = script.hoverPrev[hoverKey];
                    if (hovered != wasHovered)
                    {
                        script.hoverPrev[hoverKey] = hovered;
                        emit("gui.widget.hover", scriptId, appId, w.id,
                             hovered ? "enter" : "leave",
                             {{"hovered", hovered}, {"type", w.type}});
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Gui, StructuredLevel::Important,
                            "map-editor.gui.hover", w.id,
                            "persistent authored GUI label hover changed", 0,
                            nlohmann::json{{"id", w.id},
                                           {"event", hovered ? "hover" : "leave"},
                                           {"type", w.type}},
                            __FILE__, __LINE__, __func__);
                        LuauScriptHost::notifyAuthoredGuiObjectEvent(
                            w.id, hovered ? "hover" : "leave");
                    }
                    if (rslot.clicked)
                    {
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Gui, StructuredLevel::Important,
                            "map-editor.gui.object.clicked", w.id,
                            "persistent authored GUI label clicked", 0,
                            nlohmann::json{{"id", w.id},
                                           {"type", w.type},
                                           {"x", w.x}, {"y", w.y},
                                           {"w", w.w}, {"h", w.h}},
                            __FILE__, __LINE__, __func__);
                        LuauScriptHost::notifyAuthoredGuiObjectEvent(w.id,
                                                                     "click");
                    }
                }
                drawLabel(window, w, colorOf(w, true), w.text, w.fontSize);
                resultSlot(script, w.id) = rslot;
                continue;
            }
            if (w.type == "draw_rect")
            {
                UIRect fb{};
                configureRect(cs, w, fb);
                uiDrawRect(fb, colorOf(w, false), "luau-app-rect");
                resultSlot(script, w.id) = rslot;
                continue;
            }
            if (w.type == "button")
            {
                if (!w.enabled)
                {
                    resultSlot(script, w.id) = rslot;
                    continue;
                }
                const std::string trackId =
                    scriptId + ":" + appId + ":" + w.id;
                const UIButtonState clicked = uiButton(
                    window, w.text.c_str(), {w.x, w.y, w.w, w.h},
                    colorOf(w, false), trackId.c_str(), nullptr, nullptr,
                    nullptr, nullptr, widgetTextScale(w, w.fontSize));
                const std::string activationKey =
                    keyboardFocusKey(scriptId, w.id);
                auto pendingActivation =
                    s.pendingActivations.find(activationKey);
                const bool keyboardActivated =
                    pendingActivation != s.pendingActivations.end();
                if (keyboardActivated)
                    s.pendingActivations.erase(pendingActivation);
                rslot.hovered = clicked.hovered;
                rslot.pressed = clicked.pressed;
                rslot.clicked = clicked.clicked || keyboardActivated;
                resultSlot(script, w.id) = rslot;
                if (scriptId != "__map_authored_gui__")
                {
                    const bool onScreen = w.x < screenWidth() &&
                        w.y < screenHeight() && w.x + w.w > 0 &&
                        w.y + w.h > 0 && w.w > 0 && w.h > 0;
                    const int flags = (onScreen ? 1 : 0) |
                        (clicked.hovered ? 2 : 0) | (clicked.pressed ? 4 : 0) |
                        (rslot.clicked ? 8 : 0);
                    const auto previous = script.buttonStates.find(w.id);
                    if (previous == script.buttonStates.end() ||
                        previous->second != flags)
                    {
                        script.buttonStates[w.id] = flags;
                        emit("gui.button.state", scriptId, appId, w.id,
                             "state_changed",
                             {{"visible", w.visible}, {"on_screen", onScreen},
                              {"hovered", clicked.hovered},
                              {"pressed", clicked.pressed},
                              {"clicked", rslot.clicked}});
                    }
                }
                const std::string hoverKey = keyJoin(appId, w.id);
                const bool wasHovered = script.hoverPrev[hoverKey];
                if (clicked.hovered != wasHovered)
                {
                    script.hoverPrev[hoverKey] = clicked.hovered;
                    emit("gui.widget.hover", scriptId, appId, w.id,
                         clicked.hovered ? "enter" : "leave",
                         {{"hovered", clicked.hovered}, {"type", w.type}});
                    if (scriptId == "__map_authored_gui__")
                    {
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Gui, StructuredLevel::Important,
                            "map-editor.gui.hover", w.id,
                            "persistent authored GUI object hover changed",
                            static_cast<uint32_t>(s.evidenceTick),
                            nlohmann::json{{"id", w.id},
                                           {"event", clicked.hovered
                                               ? "hover" : "leave"},
                                           {"type", w.type},
                                           {"frame", s.frame},
                                           {"tick", s.evidenceTick}},
                            __FILE__, __LINE__, __func__);
                        LuauScriptHost::notifyAuthoredGuiObjectEvent(
                            w.id, clicked.hovered ? "hover" : "leave");
                    }
                }
                if (keyboardActivated)
                {
                    s.focusScript = scriptId;
                    s.focusWidget = w.id;
                }
                if (rslot.clicked)
                {
                    emit("gui.button.clicked", scriptId, appId, w.id, "clicked",
                         {{"text", w.text}, {"x", w.x}, {"y", w.y},
                          {"w", w.w}, {"h", w.h},
                          {"input", keyboardActivated ? "keyboard" : "pointer"}});
                    emit("gui.widget.focus", scriptId, appId, w.id, "focus",
                         {{"focused", true},
                          {"input", keyboardActivated ? "keyboard" : "pointer"}});
                    if (scriptId == "__map_authored_gui__") {
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Gui, StructuredLevel::Important,
                            "map-editor.gui.button.clicked", w.id,
                            "persistent authored GUI button clicked",
                            static_cast<uint32_t>(s.evidenceTick),
                            nlohmann::json{{"id", w.id}, {"text", w.text},
                                           {"x", w.x}, {"y", w.y},
                                           {"w", w.w}, {"h", w.h},
                                           {"frame", s.frame},
                                           {"tick", s.evidenceTick}},
                            __FILE__, __LINE__, __func__);
                        LuauScriptHost::notifyAuthoredGuiObjectEvent(w.id,
                                                                     "click");
                    }
                }
                continue;
            }
            if (w.type == "checkbox")
            {
                const std::string activationKey =
                    keyboardFocusKey(scriptId, w.id);
                auto pendingActivation =
                    s.pendingActivations.find(activationKey);
                const bool keyboardActivated =
                    pendingActivation != s.pendingActivations.end();
                if (keyboardActivated)
                    s.pendingActivations.erase(pendingActivation);
                bool value = w.checked;
                UIRect rect{w.x, w.y, w.w, w.h};
                const std::string trackId =
                    scriptId + ":" + appId + ":" + w.id;
                uiCheckbox(window, w.text.c_str(), rect, &value,
                           trackId.c_str());
                const bool pointerToggled = value != w.checked;
                if (keyboardActivated)
                    value = !w.checked;
                rslot.checked = value;
                rslot.userChanged = value != w.checked;
                rslot.value = value ? 1.0f : 0.0f;
                if (value != w.checked)
                    emit("gui.checkbox.toggled", scriptId, appId, w.id,
                         "toggled", {{"checked", value},
                                     {"input", keyboardActivated
                                         ? "keyboard" : "pointer"}});
                (void)pointerToggled;
                resultSlot(script, w.id) = rslot;
                continue;
            }
            if (w.type == "slider")
            {
                const std::string activationKey =
                    keyboardFocusKey(scriptId, w.id);
                auto deltaIt = s.pendingSliderDelta.find(activationKey);
                const bool keyboardAdjusted =
                    deltaIt != s.pendingSliderDelta.end();
                float value = w.value;
                if (keyboardAdjusted)
                {
                    const float span = w.maxValue - w.minValue;
                    value = std::clamp(value + deltaIt->second * span,
                                       w.minValue, w.maxValue);
                    s.pendingSliderDelta.erase(deltaIt);
                }
                UIRect rect{w.x, w.y, w.w, w.h};
                const std::string trackId =
                    scriptId + ":" + appId + ":" + w.id;
                uiSlider(window, w.text.c_str(), rect, &value, w.minValue,
                         w.maxValue, trackId.c_str());
                rslot.value = value;
                rslot.userChanged =
                    std::fabs(value - w.value) > 0.0001f;
                if (std::fabs(value - w.value) > 0.0001f)
                    emit("gui.slider.changed", scriptId, appId, w.id,
                         "changed", {{"value", value}, {"min", w.minValue},
                                     {"max", w.maxValue},
                                     {"input", keyboardAdjusted
                                         ? "keyboard" : "pointer"}});
                resultSlot(script, w.id) = rslot;
                continue;
            }
            if (w.type == "text_input")
            {
                const std::string textKey = keyJoin(appId, w.id);
                UITextInputState& textState = script.textInputs[textKey];
                if (!textState.focused && !w.text.empty() &&
                    textState.value.empty())
                {
                    textState.value = w.text;
                    textState.cursorPos = static_cast<int>(textState.value.size());
                }
                UITextInputOptions options;
                options.maxLength = 200;
                options.placeholder = w.placeholder.empty()
                    ? "type here..." : w.placeholder;
                const std::string qualified =
                    keyJoin(keyJoin(scriptId, appId), w.id);
                if (script.textPrev.find(qualified) == script.textPrev.end())
                    script.textPrev[qualified] = textState.value;
                const bool focused = uiTextInputRender(
                    window, qualified.c_str(), {w.x, w.y, w.w, w.h},
                    textState, options);
                uiTrackWidget((scriptId + ":" + appId + ":" + w.id).c_str(),
                              {w.x, w.y, w.w, w.h});
                rslot.focused = focused;
                rslot.text = textState.value;
                rslot.userChanged = textState.value != w.text;
                auto previous = script.textPrev.find(qualified);
                if (previous != script.textPrev.end() &&
                    previous->second != textState.value)
                {
                    previous->second = textState.value;
                    emit("gui.text_input.changed", scriptId, appId, w.id,
                         "changed", {{"text", textState.value},
                                     {"bytes", textState.value.size()},
                                     {"input", "keyboard"}});
                }
                if (focused && (s.focusScript != scriptId ||
                                s.focusWidget != w.id))
                {
                    s.focusScript = scriptId;
                    s.focusWidget = w.id;
                    emit("gui.widget.focus", scriptId, appId, w.id, "focus",
                         {{"focused", true}});
                }
                resultSlot(script, w.id) = rslot;
                continue;
            }
            if (w.type == "scroll_begin")
            {
                const std::string scrollKey = keyJoin(appId, w.id);
                UIScrollState& scroll = script.scrolls[scrollKey];
                const float previous = scroll.scrollY;
                const UIRect area = cs.designToScreen({w.x, w.y, w.w, w.h});
                OpenScroll open;
                open.id = w.id;
                open.appId = appId;
                open.area = area;
                open.contentHeight = w.contentHeight;
                open.previousScroll = previous;
                opens.push_back(open);
                uiBeginScrollArea(window, {w.x, w.y, w.w, w.h},
                                  w.contentHeight, scroll);
                rslot.value = scroll.scrollY;
                resultSlot(script, w.id) = rslot;
                continue;
            }
            if (w.type == "scroll_end")
            {
                if (!opens.empty())
                {
                    OpenScroll open = opens.back();
                    opens.pop_back();
                    const std::string scrollKey = keyJoin(open.appId, open.id);
                    UIScrollState& scroll = script.scrolls[scrollKey];
                    uiEndScrollArea(open.area, open.contentHeight, scroll);
                    if (std::fabs(scroll.scrollY - open.previousScroll) > 0.5f)
                    {
                        emit("gui.scroll.changed", scriptId, open.appId,
                             open.id, "scroll",
                             {{"scroll_y", scroll.scrollY},
                              {"content_height", open.contentHeight}});
                    }
                    WidgetResult& target = resultSlot(script, open.id);
                    target.valid = true;
                    target.value = scroll.scrollY;
                    target.x = open.area.x;
                    target.y = open.area.y;
                    target.w = open.area.w;
                    target.h = open.area.h;
                }
                continue;
            }
            if (w.type == "clip_begin")
            {
                const UIRect fb = cs.designToScreen({w.x, w.y, w.w, w.h});
                r::enable(r::Capability::ScissorTest);
                r::scissor(static_cast<int>(fb.x),
                           static_cast<int>(uiScreenH() - fb.y - fb.h),
                           static_cast<int>(fb.w), static_cast<int>(fb.h));
                ++clipDepth;
                resultSlot(script, w.id) = rslot;
                continue;
            }
            if (w.type == "clip_end")
            {
                if (clipDepth > 0)
                    --clipDepth;
                if (clipDepth == 0)
                    r::disable(r::Capability::ScissorTest);
                resultSlot(script, w.id) = rslot;
                continue;
            }
            if (w.type == "drop_target")
            {
                // Drop target rectangles are stored at submission time; draw a
                // subtle marker only while a drop is pending.
                if (!s.pendingDrops.empty())
                {
                    UIRect fb{};
                    configureRect(cs, w, fb);
                    uiDrawRectOutline(fb, {0.3f, 0.85f, 0.55f, 0.85f},
                                      "luau-app-drop-target");
                }
                resultSlot(script, w.id) = rslot;
                continue;
            }
            resultSlot(script, w.id) = rslot;
        }
        for (auto it = script.renderedKeys.begin();
             it != script.renderedKeys.end();)
        {
            if (script.renderedSeen.count(it->first) == 0)
            {
                script.buttonStates.erase(it->first);
                it = script.renderedKeys.erase(it);
            }
            else
                ++it;
        }
        while (!opens.empty())
        {
            OpenScroll open = opens.back();
            opens.pop_back();
            const std::string scrollKey = keyJoin(open.appId, open.id);
            UIScrollState& scroll = script.scrolls[scrollKey];
            uiEndScrollArea(open.area, open.contentHeight, scroll);
        }
        if (clipDepth > 0)
            r::disable(r::Capability::ScissorTest);
    }
    s.prevMouseDown = down;
    for (const auto& key : s.keyNow)
        s.keyPrev[key.first] = key.second;
    s.keyNow.clear();
}

} // namespace LuauAppUi
