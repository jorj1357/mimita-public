// In-game VR input/UI adapter. No OpenXR headers or XR handles are used here;
// all data arrives in the plain VrFrameV1 snapshot.
#include "game/vr-input-adapter.h"

#include "game/vr-bridge-module.h"
#include "game/resident-state-module.h"
#include "game/game-state.h"
#include "terminal/terminal-state.h"
#include "game/window-bridge-module.h"
#include "input/input-commands.h"
#include "input/input-router.h"
#include "camera.h"
#include "devtools/terminal.h"
#include "gui/ui-system.h"
#include "gui/gui-coord.h"
#include "gui/hud/chat-window.h"
#include "gui/menus/pause-menu.h"
#include "mapeditor/map-editor.h"
#include "debug/structured-log.h"

#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

namespace mimita::game {
namespace {

using mimita::host::VrFrameV1;

constexpr int kKeyboardRows = 4;
constexpr int kKeyboardCols = 10;
constexpr int kKeyboardSpecialCount = 4;
constexpr int kKeyCodeBackspace = 1000;
constexpr int kKeyCodeEnter = 1001;
constexpr int kKeyCodeExitVr = 1002;

const char* const kKeyboardRowsText[kKeyboardRows] = {
    "1234567890",
    "qwertyuiop",
    "asdfghjkl-",
    "zxcvbnm_./"
};
const char* const kKeyboardSpecialLabels[kKeyboardSpecialCount] = {
    "SPACE", "BACKSPACE", "ENTER", "EXIT VR"
};

struct KeyboardLayout {
    float panelX = 0.0f;
    float panelY = 0.0f;
    float panelW = 0.0f;
    float panelH = 0.0f;
    float keyGap = 6.0f;
    float keyW = 0.0f;
    float keyH = 0.0f;
};

KeyboardLayout keyboardLayout(float fbW, float fbH) {
    KeyboardLayout l;
    l.panelW = std::min(std::max(420.0f, fbW * 0.48f), 820.0f);
    l.panelH = std::min(std::max(260.0f, fbH * 0.52f), 520.0f);
    l.panelX = std::max(12.0f, fbW - l.panelW - 18.0f);
    l.panelY = std::max(50.0f, fbH * 0.14f);
    l.keyGap = std::max(3.0f, l.panelH * 0.012f);
    const float pad = l.keyGap * 2.0f;
    const int totalRows = kKeyboardRows + 1;
    l.keyH = (l.panelH - pad * 2.0f - l.keyGap * (totalRows - 1)) / totalRows;
    l.keyW = (l.panelW - pad * 2.0f - l.keyGap * (kKeyboardCols - 1)) / kKeyboardCols;
    return l;
}

int keyboardKeyAt(float fbX, float fbY, float fbW, float fbH) {
    const KeyboardLayout l = keyboardLayout(fbW, fbH);
    const float pad = l.keyGap * 2.0f;
    const float x0 = l.panelX + pad;
    const float y0 = l.panelY + pad;
    if (fbX < x0 || fbY < y0) return -1;
    const float rowF = (fbY - y0) / (l.keyH + l.keyGap);
    const int row = static_cast<int>(std::floor(rowF));
    if (row < 0 || row >= kKeyboardRows + 1) return -1;
    const float inRowY = (fbY - y0) - row * (l.keyH + l.keyGap);
    if (inRowY > l.keyH) return -1;
    if (row < kKeyboardRows) {
        const float colF = (fbX - x0) / (l.keyW + l.keyGap);
        const int col = static_cast<int>(std::floor(colF));
        if (col < 0 || col >= kKeyboardCols) return -1;
        const float inColX = (fbX - x0) - col * (l.keyW + l.keyGap);
        if (inColX > l.keyW) return -1;
        return static_cast<unsigned char>(kKeyboardRowsText[row][col]);
    }
    // Special row: 4 equal-width buttons across the keyboard width.
    const float specialW = (l.panelW - pad * 2.0f - l.keyGap * (kKeyboardSpecialCount - 1)) /
                           kKeyboardSpecialCount;
    const float colF = (fbX - x0) / (specialW + l.keyGap);
    const int col = static_cast<int>(std::floor(colF));
    if (col < 0 || col >= kKeyboardSpecialCount) return -1;
    const float inColX = (fbX - x0) - col * (specialW + l.keyGap);
    if (inColX > specialW) return -1;
    switch (col) {
        case 0: return ' ';
        case 1: return kKeyCodeBackspace;
        case 2: return kKeyCodeEnter;
        default: return kKeyCodeExitVr;
    }
}

glm::quat quatFromArray(const float q[4]) {
    return glm::normalize(glm::quat(q[3], q[0], q[1], q[2]));
}

glm::vec3 vecFromArray(const float p[3]) {
    return glm::vec3(p[0], p[1], p[2]);
}

bool uiContextActive(bool terminalOpen) {
    return terminalOpen || isChatOpen() || PauseMenu::isOpen() ||
           GAME_STATE == GAME_MENU || MapEditor::instance().active();
}

void logInputCleared(const char* reason, uint64_t frameIndex, int sessionGen) {
    nlohmann::json f = {
        {"hand", "both"}, {"source", "shared_vr_input"}, {"reason", reason},
        {"released_actions", 0}, {"held_token_count", 0},
        {"session_gen", sessionGen}, {"tick", 0}, {"frame", frameIndex}
    };
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        "vr.input.cleared", "vr", "VR held input cleared", 0, f,
        __FILE__, __LINE__, __FUNCTION__);
}

void logTextSubmitted(const VrFrameV1& frame, const char* target, bool submitted,
                      uint32_t codepoints, uint32_t backspaces) {
    nlohmann::json f = {
        {"target", target}, {"field_id", "vr_console"}, {"source", "vr_keyboard"},
        {"codepoint_count", codepoints}, {"backspace_count", backspaces},
        {"submitted", submitted}, {"context", target}, {"session_gen", frame.session_generation},
        {"tick", 0}, {"frame", frame.frame_index}
    };
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        "vr.text.submitted", "vr", "VR keyboard submitted text", 0, f,
        __FILE__, __LINE__, __FUNCTION__);
}

struct VrAdapterState {
    bool hadRuntime = false;
    bool inputClearedForFocus = false;
    bool neutralRequired = false;
    bool havePreviousHead = false;
    glm::quat previousHead{1, 0, 0, 0};
    int lastSessionGeneration = -1;
    bool previousLeftMenu = false;
    bool previousRightMenu = false;
    bool uiClickHeld = false;
    bool previousUiClick = false;
    bool hasUiAnchor = false;
    glm::quat uiAnchorHead{1, 0, 0, 0};
    bool haveLastFrame = false;
    uint64_t lastFrameIndex = 0;
    uint32_t typedCodepoints = 0;
    uint32_t typedBackspaces = 0;
};

VrAdapterState& adapterState() {
    static VrAdapterState state;
    return state;
}

void applyTokenValues(const VrFrameV1& frame, bool uiContext, bool neutralBlocked) {
    auto& cmd = InputCommandSystem::instance();
    auto clamp01 = [](float v) { return std::clamp(v, 0.0f, 1.0f); };
    float lt = clamp01(frame.left.trigger);
    float rt = clamp01(frame.right.trigger);
    float lg = clamp01(frame.left.grip);
    float rg = clamp01(frame.right.grip);
    float lsx = std::clamp(frame.left.stick_x, -1.0f, 1.0f);
    float lsy = std::clamp(frame.left.stick_y, -1.0f, 1.0f);
    float rsx = std::clamp(frame.right.stick_x, -1.0f, 1.0f);
    float rsy = std::clamp(frame.right.stick_y, -1.0f, 1.0f);
    auto bit = [](std::uint32_t bits, mimita::host::VrButtonBitsV1 b) {
        return (bits & static_cast<std::uint32_t>(b)) != 0;
    };
    float lPrimary = bit(frame.left.buttons, mimita::host::VrButtonPrimary) ? 1.0f : 0.0f;
    float lSecondary = bit(frame.left.buttons, mimita::host::VrButtonSecondary) ? 1.0f : 0.0f;
    float lMenu = bit(frame.left.buttons, mimita::host::VrButtonMenu) ? 1.0f : 0.0f;
    float lClick = bit(frame.left.buttons, mimita::host::VrButtonStickClick) ? 1.0f : 0.0f;
    float lSelect = bit(frame.left.buttons, mimita::host::VrButtonSelect) ? 1.0f : 0.0f;
    float rPrimary = bit(frame.right.buttons, mimita::host::VrButtonPrimary) ? 1.0f : 0.0f;
    float rSecondary = bit(frame.right.buttons, mimita::host::VrButtonSecondary) ? 1.0f : 0.0f;
    float rMenu = bit(frame.right.buttons, mimita::host::VrButtonMenu) ? 1.0f : 0.0f;
    float rClick = bit(frame.right.buttons, mimita::host::VrButtonStickClick) ? 1.0f : 0.0f;
    float rSelect = bit(frame.right.buttons, mimita::host::VrButtonSelect) ? 1.0f : 0.0f;
    if (neutralBlocked) {
        lt = rt = lg = rg = 0.0f;
        lsx = lsy = rsx = rsy = 0.0f;
        lPrimary = lSecondary = lMenu = lClick = lSelect = 0.0f;
        rPrimary = rSecondary = rMenu = rClick = rSelect = 0.0f;
    }
    if (uiContext) {
        // UI contexts consume pointer/buttons; gameplay actions receive zero
        // so a click cannot also fire a weapon or move the player.
        lt = rt = lg = rg = 0.0f;
        lsx = lsy = rsx = rsy = 0.0f;
        lPrimary = lSecondary = lClick = lSelect = 0.0f;
        rPrimary = rSecondary = rClick = rSelect = 0.0f;
    }
    cmd.setVrControl("vr:left:trigger", lt);
    cmd.setVrControl("vr:right:trigger", rt);
    cmd.setVrControl("vr:left:grip", lg);
    cmd.setVrControl("vr:right:grip", rg);
    cmd.setVrControl("vr:left:stick:x", lsx);
    cmd.setVrControl("vr:left:stick:y", lsy);
    cmd.setVrControl("vr:right:stick:x", rsx);
    cmd.setVrControl("vr:right:stick:y", rsy);
    cmd.setVrControl("vr:left:primary", lPrimary);
    cmd.setVrControl("vr:left:secondary", lSecondary);
    cmd.setVrControl("vr:left:menu", lMenu);
    cmd.setVrControl("vr:left:stick_click", lClick);
    cmd.setVrControl("vr:left:select", lSelect);
    cmd.setVrControl("vr:right:primary", rPrimary);
    cmd.setVrControl("vr:right:secondary", rSecondary);
    cmd.setVrControl("vr:right:menu", rMenu);
    cmd.setVrControl("vr:right:stick_click", rClick);
    cmd.setVrControl("vr:right:select", rSelect);
}

void releasePointer(VrAdapterState& state) {
    if (state.uiClickHeld) {
        InputRouter::ingestMouseButton(GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE,
                                       InputRouter::Source::Vr);
        state.uiClickHeld = false;
    }
    state.previousUiClick = false;
    InputRouter::setVrPointerActive(false);
}

bool rayToPanel(const VrFrameV1& frame, const glm::quat& anchorHeadQ,
                float& outU, float& outV) {
    if (!frame.head_pose.valid || !frame.right_aim.valid) return false;
    const glm::vec3 headPos = vecFromArray(frame.head_pose.position);
    const glm::vec3 aimPos = vecFromArray(frame.right_aim.position);
    const glm::quat aimQ = quatFromArray(frame.right_aim.orientation);
    // The panel is composited camera-locked. While head look is paused in UI
    // contexts, map the hand ray through the head orientation sampled when the
    // UI context began so ray and visible panel share an orientation frame.
    const glm::quat invHead = glm::inverse(anchorHeadQ);
    const glm::vec3 origin = invHead * (aimPos - headPos);
    const glm::quat localAim = invHead * aimQ;
    const glm::vec3 dir = glm::normalize(localAim * glm::vec3(0.0f, 1.0f, 0.0f));
    if (dir.y <= 0.02f) return false;
    const float panelDistance = std::max(0.2f, frame.panel_distance_m);
    const float t = (panelDistance - origin.y) / dir.y;
    if (t <= 0.05f || t > 20.0f) return false;
    const glm::vec3 hit = origin + dir * t;
    const float width = std::max(0.2f, frame.panel_width_m);
    int winW = 1, winH = 1, fbW = 1, fbH = 1;
    if (!hostWindowSize(winW, winH)) return false;
    if (!hostFramebufferSize(fbW, fbH) || fbW <= 0 || fbH <= 0) {
        fbW = winW = std::max(1, winW);
        fbH = winH = std::max(1, winH);
    }
    const float aspect = static_cast<float>(fbH) / static_cast<float>(fbW);
    const float height = width * aspect;
    const float u = (hit.x + width * 0.5f) / width;
    const float v = (height * 0.5f - hit.z) / height;
    if (u < 0.0f || u > 1.0f || v < 0.0f || v > 1.0f) return false;
    outU = u;
    outV = v;
    return true;
}

}  // namespace

void updateVrInputFrame() {
    VrAdapterState& state = adapterState();
    auto& cmd = InputCommandSystem::instance();
    VrFrameV1 frame{};
    if (!hostVrGetFrame(&frame) || frame.structSize < 4u) {
        if (state.hadRuntime) {
            cmd.clearVrControls();
            releasePointer(state);
            if (hostVrRunning() || state.lastSessionGeneration >= 0) {
                logInputCleared("session_end", frame.frame_index,
                                state.lastSessionGeneration);
            }
            state.hadRuntime = false;
            state.inputClearedForFocus = false;
            state.neutralRequired = false;
            state.havePreviousHead = false;
        }
        return;
    }
    state.haveLastFrame = true;
    state.lastFrameIndex = frame.frame_index;
    if (frame.session_generation != state.lastSessionGeneration) {
        state.lastSessionGeneration = frame.session_generation;
        state.havePreviousHead = false;
        state.hasUiAnchor = false;
        state.typedCodepoints = 0;
        state.typedBackspaces = 0;
        state.neutralRequired = true;
    }
    if (frame.app_state != static_cast<std::int32_t>(mimita::host::VrAppStateV1::Running) &&
        frame.app_state != static_cast<std::int32_t>(mimita::host::VrAppStateV1::Suspended)) {
        if (state.hadRuntime) {
            cmd.clearVrControls();
            releasePointer(state);
            logInputCleared("session_end", frame.frame_index, frame.session_generation);
        }
        state.hadRuntime = false;
        state.inputClearedForFocus = false;
        state.neutralRequired = false;
        state.havePreviousHead = false;
        return;
    }
    state.hadRuntime = true;

    const bool terminalOpen = Terminal::instance().isOpen();
    const bool focused = frame.focused != 0 &&
        frame.app_state == static_cast<std::int32_t>(mimita::host::VrAppStateV1::Running);
    if (!focused) {
        if (!state.inputClearedForFocus) {
            cmd.clearVrControls();
            releasePointer(state);
            logInputCleared("focus_lost", frame.frame_index, frame.session_generation);
            state.inputClearedForFocus = true;
        }
        state.neutralRequired = true;
        state.havePreviousHead = false;
        applyTokenValues(frame, true, true);
        return;
    }
    state.inputClearedForFocus = false;

    const bool uiContext = uiContextActive(terminalOpen);

    // Require a neutral sample after focus/session transitions before a held
    // controller can generate a fresh press.
    if (state.neutralRequired) {
        const float release = cmd.vrTriggerRelease();
        const bool neutral =
            frame.left.trigger <= release && frame.right.trigger <= release &&
            frame.left.grip <= release && frame.right.grip <= release &&
            std::fabs(frame.left.stick_x) < 0.1f && std::fabs(frame.left.stick_y) < 0.1f &&
            std::fabs(frame.right.stick_x) < 0.1f && std::fabs(frame.right.stick_y) < 0.1f &&
            frame.left.buttons == 0 && frame.right.buttons == 0;
        if (neutral) state.neutralRequired = false;
    }
    const bool neutralBlocked = state.neutralRequired;

    // Raw button edges for named modal actions bound through the shared owner.
    auto bit = [](std::uint32_t bits, mimita::host::VrButtonBitsV1 b) {
        return (bits & static_cast<std::uint32_t>(b)) != 0;
    };
    const bool leftMenu = bit(frame.left.buttons, mimita::host::VrButtonMenu);
    const bool rightMenu = bit(frame.right.buttons, mimita::host::VrButtonMenu);
    const bool menuEdge = (leftMenu && !state.previousLeftMenu) ||
                          (rightMenu && !state.previousRightMenu);
    state.previousLeftMenu = leftMenu;
    state.previousRightMenu = rightMenu;
    if (menuEdge && !neutralBlocked) {
        bool togglesTerminal = false;
        if (leftMenu && cmd.tokenTriggersAction("vr:left:menu", "terminal.toggle"))
            togglesTerminal = true;
        if (rightMenu && cmd.tokenTriggersAction("vr:right:menu", "terminal.toggle"))
            togglesTerminal = true;
        if (togglesTerminal) Terminal::instance().toggle();
    }

    const bool terminalNowOpen = Terminal::instance().isOpen();
    const bool uiNow = uiContextActive(terminalNowOpen);

    // Head look: apply head rotation delta once to the gameplay camera. Full
    // 6DoF eye pose remains presentation-only in the stereo renderer.
    if (frame.head_pose.valid) {
        const glm::quat headQ = quatFromArray(frame.head_pose.orientation);
        if (uiNow && !state.hasUiAnchor) {
            state.uiAnchorHead = headQ;
            state.hasUiAnchor = true;
        } else if (!uiNow) {
            state.hasUiAnchor = false;
        }
        if (!uiNow && GAME_STATE == GAME_PLAYING && state.havePreviousHead) {
            glm::quat delta = glm::inverse(state.previousHead) * headQ;
            if (delta.w < 0.0f) {
                delta.x = -delta.x; delta.y = -delta.y;
                delta.z = -delta.z; delta.w = -delta.w;
            }
            const float yawDelta = 2.0f * std::atan2(delta.z, delta.w);
            const float pitchDelta = 2.0f * std::atan2(delta.x, delta.w);
            if (std::fabs(yawDelta) < 0.4f && std::fabs(pitchDelta) < 0.4f) {
                if (Camera* camera = cameraPtr()) {
                    camera->yaw += glm::degrees(yawDelta);
                    camera->pitch = glm::clamp(camera->pitch + glm::degrees(pitchDelta),
                                               -89.0f, 89.0f);
                    camera->updateVectors();
                }
            }
        }
        state.previousHead = headQ;
        state.havePreviousHead = true;
    }

    applyTokenValues(frame, uiNow, neutralBlocked);

    // Pointer ray and UI click.
    int winW = 1, winH = 1, fbW = 1, fbH = 1;
    hostWindowSize(winW, winH);
    hostFramebufferSize(fbW, fbH);
    winW = std::max(1, winW); winH = std::max(1, winH);
    fbW = std::max(1, fbW); fbH = std::max(1, fbH);
    if (uiNow && !neutralBlocked) {
        float u = 0.0f, v = 0.0f;
        const bool hit = rayToPanel(frame, state.uiAnchorHead, u, v);
        if (hit) {
            const double winX = static_cast<double>(u) * static_cast<double>(winW);
            const double winY = static_cast<double>(v) * static_cast<double>(winH);
            InputRouter::ingestCursor(winX, winY, InputRouter::Source::Vr);
        } else {
            InputRouter::setVrPointerActive(false);
        }
        const float press = cmd.vrTriggerPress();
        const float release = cmd.vrTriggerRelease();
        const bool triggerDown = frame.right.trigger >= press ||
            bit(frame.right.buttons, mimita::host::VrButtonSelect) ||
            (state.uiClickHeld && frame.right.trigger > release);
        const bool clickPressed = triggerDown && !state.uiClickHeld;
        const bool clickReleased = !triggerDown && state.uiClickHeld;
        InputRouter::ingestMouseButton(GLFW_MOUSE_BUTTON_LEFT,
                                       triggerDown ? GLFW_PRESS : GLFW_RELEASE,
                                       InputRouter::Source::Vr);
        state.uiClickHeld = triggerDown;
        if (hit && terminalNowOpen && clickPressed) {
            const double fbX = static_cast<double>(u) * static_cast<double>(fbW);
            const double fbY = static_cast<double>(v) * static_cast<double>(fbH);
            const int key = keyboardKeyAt(static_cast<float>(fbX), static_cast<float>(fbY),
                                          static_cast<float>(fbW), static_cast<float>(fbH));
            if (key >= 32 && key <= 126) {
                Terminal::instance().handleChar(static_cast<unsigned int>(key));
                ++state.typedCodepoints;
            } else if (key == kKeyCodeBackspace) {
                Terminal::instance().handleKey(GLFW_KEY_BACKSPACE, 0);
                ++state.typedBackspaces;
            } else if (key == kKeyCodeEnter) {
                Terminal::instance().handleKey(GLFW_KEY_ENTER, 0);
                logTextSubmitted(frame, "terminal", true,
                                 state.typedCodepoints, state.typedBackspaces);
                state.typedCodepoints = 0;
                state.typedBackspaces = 0;
            } else if (key == kKeyCodeExitVr) {
                Terminal::instance().execute("vr 0");
                logTextSubmitted(frame, "terminal", true,
                                 state.typedCodepoints, state.typedBackspaces);
                state.typedCodepoints = 0;
                state.typedBackspaces = 0;
            }
        }
        state.previousUiClick = triggerDown;
    } else {
        releasePointer(state);
    }
}

void renderVrOnScreenKeyboard() {
    if (!Terminal::instance().isOpen() || !hostVrRunning()) return;
    const float fbW = uiScreenW();
    const float fbH = uiScreenH();
    if (fbW <= 0.0f || fbH <= 0.0f) return;
    const KeyboardLayout l = keyboardLayout(fbW, fbH);
    const float pad = l.keyGap * 2.0f;
    const float x0 = l.panelX + pad;
    const float y0 = l.panelY + pad;

    double cursorWinX = 0.0, cursorWinY = 0.0;
    bool hasCursor = InputRouter::cursorPos(nullptr, &cursorWinX, &cursorWinY);
    double cursorFbX = 0.0, cursorFbY = 0.0;
    if (hasCursor) {
        const int winW = std::max(1, (int)std::lround(fbW));
        const int winH = std::max(1, (int)std::lround(fbH));
        (void)winW; (void)winH;
        GuiCoordinateSystem::instance().cursorWindowToScreen(
            cursorWinX, cursorWinY, cursorFbX, cursorFbY);
    }

    uiDrawRect({l.panelX, l.panelY, l.panelW, l.panelH},
               {0.025f, 0.035f, 0.055f, 0.94f}, "vr-keyboard-panel");
    uiDrawRect({l.panelX, l.panelY, l.panelW, 2.0f},
               {0.25f, 0.72f, 0.95f, 0.9f}, "vr-keyboard-accent");
    for (int row = 0; row < kKeyboardRows; ++row) {
        for (int col = 0; col < kKeyboardCols; ++col) {
            const float kx = x0 + col * (l.keyW + l.keyGap);
            const float ky = y0 + row * (l.keyH + l.keyGap);
            const bool hover = hasCursor && cursorFbX >= kx && cursorFbX <= kx + l.keyW &&
                cursorFbY >= ky && cursorFbY <= ky + l.keyH;
            uiDrawRect({kx, ky, l.keyW, l.keyH},
                       hover ? glm::vec4(0.22f, 0.36f, 0.50f, 0.96f)
                             : glm::vec4(0.11f, 0.14f, 0.19f, 0.94f),
                       "vr-key");
            char label[2] = {kKeyboardRowsText[row][col], '\0'};
            const float scale = std::max(0.24f, std::min(0.42f, l.keyH * 0.0042f));
            uiDrawText(label, kx + l.keyW * 0.34f, ky + l.keyH * 0.24f,
                       scale, {0.94f, 0.96f, 1.0f, 1.0f});
        }
    }
    const float specialW = (l.panelW - pad * 2.0f - l.keyGap * (kKeyboardSpecialCount - 1)) /
                           kKeyboardSpecialCount;
    const float sy = y0 + kKeyboardRows * (l.keyH + l.keyGap);
    for (int col = 0; col < kKeyboardSpecialCount; ++col) {
        const float kx = x0 + col * (specialW + l.keyGap);
        const bool hover = hasCursor && cursorFbX >= kx && cursorFbX <= kx + specialW &&
            cursorFbY >= sy && cursorFbY <= sy + l.keyH;
        const bool exitKey = col == kKeyboardSpecialCount - 1;
        uiDrawRect({kx, sy, specialW, l.keyH},
                   exitKey ? (hover ? glm::vec4(0.55f, 0.14f, 0.16f, 0.98f)
                                    : glm::vec4(0.34f, 0.10f, 0.12f, 0.96f))
                           : (hover ? glm::vec4(0.22f, 0.36f, 0.50f, 0.96f)
                                    : glm::vec4(0.11f, 0.14f, 0.19f, 0.94f)),
                   "vr-key-special");
        const float scale = exitKey ? 0.30f : 0.27f;
        const float tx = kx + std::max(5.0f, (specialW - uiMeasureText(kKeyboardSpecialLabels[col], scale)) * 0.5f);
        uiDrawText(kKeyboardSpecialLabels[col], tx, sy + l.keyH * 0.28f,
                   scale, {0.94f, 0.96f, 1.0f, 1.0f});
    }
    uiDrawText("VR CONSOLE KEYBOARD - use right hand ray + trigger", l.panelX + 8.0f,
               l.panelY - 26.0f, 0.30f, {0.55f, 0.85f, 1.0f, 0.95f});
}

}  // namespace mimita::game
