// C03 Lua application UI host: owns the bounded immediate-mode widget display
// list submitted by client/editor Luau scripts, reuses the native ui-system
// widget/drawing/scroll primitives, tracks hover/focus/drag/drop/window drag
// and resize, and exposes deterministic input injection for scenario proof.
// Does NOT own gameplay state or replace native GUI renderers.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

struct GLFWwindow;

namespace LuauAppUi {

struct Widget {
    std::string scriptId;
    std::string appId;
    std::string id;
    std::string type; // window,panel,label,button,checkbox,slider,text_input,
                      // draw_rect,draw_text,scroll_begin,scroll_end,clip_begin,
                      // clip_end,drop_target
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
    std::string title;
    std::string text;
    std::string placeholder;
    std::string imagePath;
    bool reloadImage = false;
    float bgR = 0.12f, bgG = 0.14f, bgB = 0.18f, bgA = 0.92f;
    float fgR = 0.92f, fgG = 0.94f, fgB = 0.98f, fgA = 1.0f;
    float fontSize = 0.36f;
    std::string fontRole; // semantic typography role: body,label,button,heading,small
    // Shared layout primitives (anchors, min/max, wrapping). Defaults preserve
    // existing absolute design-coordinate behavior.
    std::string anchorX = "left";
    std::string anchorY = "top";
    float minW = 0.0f;
    float maxW = 0.0f;
    float minH = 0.0f;
    float maxH = 0.0f;
    bool wrap = false;
    float value = 0.0f;
    float minValue = 0.0f;
    float maxValue = 1.0f;
    bool checked = false;
    bool draggable = true;
    bool resizable = true;
    bool visible = true;
    bool enabled = true;
    float contentHeight = 0.0f;
};

struct WidgetResult {
    bool valid = false;
    bool hovered = false;
    bool pressed = false;
    bool clicked = false;
    bool focused = false;
    bool dragging = false;
    bool resized = false;
    bool checked = false;
    bool userChanged = false;
    float value = 0.0f;
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
    std::string text;
};

struct DropEvent {
    std::vector<std::string> paths;
    std::string target;
};

void ensureScript(const std::string& scriptId);
void forgetScript(const std::string& scriptId);
void clearAll();
void render(GLFWwindow* window);

// Evidence correlation context supplied by the Luau client host before GUI
// rendering/input so emitted GUI events carry a real frame/tick/session/player
// instead of tick 0.
void setEvidenceContext(std::uint64_t tick, std::uint32_t sessionId,
                        std::uint32_t playerId);
nlohmann::json evidenceFields();
std::uint64_t evidenceTick();
int currentFrame();

void beginScriptFrame(const std::string& scriptId, const std::string& appId);
void submitWidget(const std::string& scriptId, const Widget& widget);
WidgetResult result(const std::string& scriptId, const std::string& widgetId);
WidgetResult takeResult(const std::string& scriptId, const std::string& widgetId);
void setFocus(const std::string& scriptId, const std::string& widgetId);

bool registerApp(const std::string& scriptId, const std::string& appId,
                 const std::string& title, float width, float height,
                 bool nav);
bool navigateApp(const std::string& scriptId, const std::string& appId);
std::string activeApp(const std::string& scriptId);
bool scriptDrawing(const std::string& scriptId, const std::string& appId);
std::vector<std::string> appList(const std::string& scriptId);
nlohmann::json appInfo(const std::string& scriptId, const std::string& appId);

// Synthetic/deterministic input used by terminal commands and scenario proof.
void simulatePointerDesign(float designX, float designY);
void simulateMouseButton(bool down);
void simulateKey(const std::string& keyName, bool down);
void simulateChar(unsigned int codepoint);
void simulateScroll(float delta);
void queueDrop(const std::vector<std::string>& paths);
std::vector<DropEvent> takeDrops();
bool keyDown(const std::string& keyName);
bool keyPressed(const std::string& keyName);
bool mouseDown(int button);
bool textInputFocused();
bool handleChar(unsigned int codepoint);
bool handleKey(int key, int action, int mods);
nlohmann::json cursorInfo();
float screenWidth();
float screenHeight();

} // namespace LuauAppUi
