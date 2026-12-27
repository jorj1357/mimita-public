#include "gui/ui-scroll-navigation.h"
#include "input-commands.h"
#include "input/controller-curve.h"
#include "input/gamepad-input.h"
#include "input/input-router.h"
#include "gui/ui-system.h"
#include "gui/gui-coord.h"
#include "gui/gui-layout.h"
#include "gui/gui-bindings.h"
#include "gui/hud/chat-window.h"
#include "devtools/terminal.h"
#include "gui/menus/sign-in-menu.h"
#include "auth/auth-popup.h"
#include "gui/menus/server-info-menu.h"
#include "gui/menus/online-menu.h"
#include "notifications/notifications.h"
#include "update/update-client.h"
#include "gui/menus/pause-menu.h"
#include "gui/password-popup.h"
#include "avatar/avatar-editor.h"
#include "mapeditor/map-editor.h"
#include <GLFW/glfw3.h>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cctype>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

// Defined in terminal/player-commands.cpp
void requestSendChatMessage(const std::string& message);

InputCommandSystem& InputCommandSystem::instance() {
    static InputCommandSystem sInstance;
    return sInstance;
}

void InputCommandSystem::init(GLFWwindow* window) {
    if (mWindow && !mActionToKey.empty()) {
        mWindow = window;
        return;
    }
    mWindow = window;
    InputRouter::setWindow(window);

    // Install GLFW key callback for reliable edge capture
    glfwSetKeyCallback(window, keyCallback);

    mFocused = true;
    setupDefaultBinds();
    printf("[INPUT COMMANDS] Initialized with callback\n");
}

void InputCommandSystem::setKeyboardEnabled(bool enabled) {
    if (mKeyboardEnabled == enabled) return;
    mKeyboardEnabled = enabled;
    if (mWindow && enabled) {
        for (int i = 0; i < 512; i++) {
            mPrevKeyStates[i] = InputRouter::keyDown(i);
            mKeyPressTime[i] = 0.0;
            mKeyReleaseTime[i] = 0.0;
        }
        mJumpBuffer.active = false;
        mDashBuffer.active = false;
        mDownDashBuffer.active = false;
        mPendingPulses.clear();
        mScheduledActionTicks.clear();
    }
}

// GLFW key callback — fires on every press/release, not just polling frames.
// This callback overwrites glfwSetKeyCallback from main.cpp, so it MUST forward
// to Terminal, sign-in, server-info, and online-menu key handlers.
void InputCommandSystem::keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    (void)scancode;
    auto& sys = instance();
    InputRouter::ingestKey(key, scancode, action, mods, InputRouter::Source::Win32);
    ++sys.mKeyCallbackCount;

    if (key >= 0 && key < 512) {
        double now = glfwGetTime();
        if (action == GLFW_PRESS) {
            sys.mKeyPressTime[key] = now;
        } else if (action == GLFW_RELEASE) {
            sys.mKeyReleaseTime[key] = now;
        }
    }

    // Forward to terminal and menu handlers (these were previously called from
    // the main.cpp key callback before it was overwritten).
    // Priority: Terminal → Chat → GUI text input → auth → sign-in → server-info → online menu
    if (action == GLFW_PRESS || action == GLFW_REPEAT) {
        // The in-game pause menu is a terminal-style modal: no chat, menus,
        // bindings, or gameplay handler may see its keyboard input.
        // Escape itself is consumed by the frame-level edge handler so it can
        // reliably close the modal after all current input edges are flushed.
        if (PauseMenu::isOpen())
            return;

        if (PasswordPopup::isOpen())
            return;

        if (!Terminal::instance().isOpen() && !gChatWindowState.open &&
            GuiBindings::instance().focusedId().empty() &&
            !MapEditor::instance().wantsTextInput())
        {
            // A visibly rendered JOIN action owns K before the update prompt;
            // chat, terminal, GUI text and map-editor text never reach here.
            if (key == GLFW_KEY_K &&
                NotificationSystem::instance().activateLatestJoinAction())
                return;
            if (UpdateClient::handlePromptKey(key, action))
                return;
        }

        // If terminal is open, it owns keyboard input exclusively
        if (Terminal::instance().isOpen()) {
            Terminal::instance().handleKey(key, mods);
            return;
        }

        // Chat window key handling (open on /, send on Enter, cancel on Escape)
        std::string chatMsg;
        bool chatConsumed = handleChatWindowKey(gChatWindowState, key, action, mods,
            window, gChatUiTickClock, chatMsg);
        if (!chatMsg.empty())
            requestSendChatMessage(chatMsg);
        if (chatConsumed) return;

        // Avatar editor text input (save/load name field)
        if (avatarEditorHandleKey(key, action, mods)) return;

        // If a GUI text input field is focused, route to the binding system
        if (!GuiBindings::instance().focusedId().empty()) {
            guiBindingsHandleKey(key, action, mods);
            return;
        }

        // The map editor owns its shortcuts while active. Terminal, chat, and
        // text fields above keep priority so typing never triggers editing.
        if (MapEditor::instance().handleTextKey(key, mods, action))
            return;
        if (!MapEditor::instance().wantsTextInput() &&
            uiQueueScrollNavigation(window, key, mods))
            return;
        if (MapEditor::instance().handleKey(key, mods, action))
            return;

        // No text input active: forward to menu/keyboard handlers
        authPopupHandleKey(key, action);
        signInMenuHandleKey(key, action);
        serverInfoMenuHandleKey(key, action, mods);
        onlineMenuHandleKey(key, action);
    }
}

void InputCommandSystem::setupDefaultBinds() {
    mActionToKey.clear();
    mKeyToAction.clear();
    mActionStates.clear();
    mVrActionTokens.clear();

    bindAction("walkforward", GLFW_KEY_W);
    bindAction("walkback", GLFW_KEY_S);
    bindAction("walkleft", GLFW_KEY_A);
    bindAction("walkright", GLFW_KEY_D);
    bindAction("jump", GLFW_KEY_SPACE);
    bindAction("dash", GLFW_KEY_LEFT_SHIFT);
    bindAction("down_dash", GLFW_KEY_Q);
    bindAction("freeze", GLFW_KEY_E);
    bindAction("sprint", GLFW_KEY_LEFT_ALT);
    bindAction("crouch", GLFW_KEY_LEFT_CONTROL);
    bindAction("reload", GLFW_KEY_R);

    mVrActionTokens["walkforward"] = {"vr:left:stick:y"};
    mVrActionTokens["walkback"] = {"vr:left:stick:y"};
    mVrActionTokens["walkleft"] = {"vr:left:stick:x"};
    mVrActionTokens["walkright"] = {"vr:left:stick:x"};
    mVrActionTokens["jump"] = {"vr:right:primary"};
    mVrActionTokens["dash"] = {"vr:right:secondary"};
    mVrActionTokens["down_dash"] = {"vr:left:secondary"};
    mVrActionTokens["freeze"] = {"vr:left:primary"};
    mVrActionTokens["crouch"] = {"vr:left:stick_click"};
    mVrActionTokens["reload"] = {"vr:right:stick_click"};
    mVrActionTokens["primary"] = {"vr:right:trigger"};
    mVrActionTokens["secondary"] = {"vr:left:trigger"};
    mVrActionTokens["interact"] = {"vr:left:grip"};
    mVrActionTokens["terminal.toggle"] = {"vr:left:menu", "vr:right:menu"};

    const char* actions[] = {
        "walkforward", "walkback", "walkleft", "walkright", "jump", "dash",
        "down_dash", "freeze", "sprint", "crouch", "reload", "primary",
        "secondary", "interact", "terminal.toggle"
    };
    for (const char* action : actions) mActionStates[action] = {};
}

void InputCommandSystem::setVrControl(const std::string& token, float value) {
    if (token.empty()) return;
    mVrControlValues[token] = std::isfinite(value) ? value : 0.0f;
}

void InputCommandSystem::clearVrControls() {
    for (auto& kv : mVrControlValues) kv.second = 0.0f;
    updateVirtualActions();
}

bool InputCommandSystem::tokenTriggersAction(const std::string& token,
                                              const std::string& action) const {
    auto it = mVrActionTokens.find(action);
    if (it == mVrActionTokens.end()) return false;
    return std::find(it->second.begin(), it->second.end(), token) != it->second.end();
}

void InputCommandSystem::updateVirtualActions() {
    for (const auto& [action, tokens] : mVrActionTokens) {
        float value = 0.0f;
        const bool movement =
            action == "walkforward" || action == "walkback" ||
            action == "walkleft" || action == "walkright";
        for (const std::string& token : tokens) {
            auto it = mVrControlValues.find(token);
            const float raw = it == mVrControlValues.end() ? 0.0f : it->second;
            const bool xAxis = token.size() >= 2 && token.compare(token.size() - 2, 2, ":x") == 0;
            const bool yAxis = token.size() >= 2 && token.compare(token.size() - 2, 2, ":y") == 0;
            float candidate = 0.0f;
            if (action == "walkforward") {
                if (yAxis && raw > 0.0f) candidate = raw;
            } else if (action == "walkback") {
                if (yAxis && raw < 0.0f) candidate = -raw;
            } else if (action == "walkright") {
                if (xAxis && raw > 0.0f) candidate = raw;
            } else if (action == "walkleft") {
                if (xAxis && raw < 0.0f) candidate = -raw;
            } else {
                candidate = std::clamp(raw, 0.0f, 1.0f);
            }
            value = std::max(value, candidate);
        }
        const bool prev = mVrActionHeld[action];
        const float pressThreshold = movement ? 0.10f : mVrTriggerPress;
        const float releaseThreshold = movement ? 0.05f : mVrTriggerRelease;
        const bool held = prev ? (value > releaseThreshold) : (value >= pressThreshold);
        mVrActionPressed[action] = held && !prev;
        mVrActionReleased[action] = !held && prev;
        mVrActionHeld[action] = held;
        mVrActionValue[action] = held ? value : 0.0f;
        if (mActionStates.find(action) == mActionStates.end()) mActionStates[action] = {};
    }
}

void InputCommandSystem::ingestHostKey(int key, int scancode, int action,
                                       int mods) {
    (void)scancode;
    (void)mods;
    if (key < 0 || key >= 512) return;
    InputRouter::ingestKey(key, scancode, action, mods, InputRouter::Source::Host);
    mHostKeySeen = true;
    mFocused = true;
    ++mKeyCallbackCount;
    const double now = glfwGetTime();
    if (action == GLFW_PRESS || action == GLFW_REPEAT) {
        mHostKeyDown[key] = true;
        mKeyPressTime[key] = now;
    } else if (action == GLFW_RELEASE) {
        mHostKeyDown[key] = false;
        mKeyReleaseTime[key] = now;
    }
}

void InputCommandSystem::beginFrame() {
    mUpdatedThisFrame = false;
}

void InputCommandSystem::update(float dt) {
    (void)dt;
    if (!mWindow) return;
    mUpdatedThisFrame = true;
    updateVirtualActions();

    mCurrentTime = glfwGetTime();

    static bool gamepadConfigLoaded = false;
    if (!gamepadConfigLoaded)
    {
        ControllerCurveSystem::instance().reload();
        GamepadInput::instance().reloadConfig();
        gamepadConfigLoaded = true;
    }
    ControllerCurveSystem::instance().pollReload();
    GamepadInput::instance().setWindowFocused(
        InputRouter::gameWindowFocused());
    GamepadInput::instance().poll();
    {
        static std::uint64_t lastGamepadLogMs = 0;
        const GamepadInput& pad = GamepadInput::instance();
        const auto nowMs = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch())
                .count());
        const bool active =
            pad.throttle() > 0.05f || pad.brake() > 0.05f ||
            std::fabs(pad.steer()) > 0.05f || pad.jump() || pad.boost() ||
            pad.powerslide() || pad.ballCam();
        if (pad.connected() && active && nowMs - lastGamepadLogMs >= 250)
        {
            lastGamepadLogMs = nowMs;
            GamepadInput::instance().logState("gamepad input active");
        }
    }

    // Track focus: when unfocused, held keys stay as they were (don't force-release)
    mFocused = InputRouter::focused();

    for (auto& [actionName, state] : mActionStates) {
        auto keyIt = mActionToKey.find(actionName);
        bool currDown = false;
        bool edgePressed = false;
        bool edgeReleased = false;
        if (keyIt != mActionToKey.end()) {
            const int key = keyIt->second;
            // Use callback timestamps for press/release edges instead of
            // polling, fall back to normalized held state across frames.
            currDown = mKeyboardEnabled && InputRouter::keyDown(key);
            const bool prevDown = mPrevKeyStates[key];
            const double lastPollTime = mCurrentTime - dt;
            const bool callbackPress = mKeyboardEnabled &&
                mKeyPressTime[key] > lastPollTime &&
                mKeyPressTime[key] > mKeyReleaseTime[key];
            const bool callbackRelease = mKeyReleaseTime[key] > lastPollTime &&
                mKeyReleaseTime[key] > mKeyPressTime[key];
            edgePressed = callbackPress || (currDown && !prevDown);
            edgeReleased = callbackRelease || (!currDown && prevDown);
            mPrevKeyStates[key] = currDown;
        }
        const bool vrHeld = mVrActionHeld[actionName];
        const bool vrPressed = mVrActionPressed[actionName];
        const bool vrReleased = mVrActionReleased[actionName];
        const float vrValue = mVrActionValue[actionName];

        state.pressed = edgePressed || vrPressed;
        state.released = edgeReleased || vrReleased;
        state.held = currDown || vrHeld;
        state.value = std::max(currDown ? 1.0f : 0.0f, vrValue);

        // Pending pulses (from terminal commands)
        auto pulse = mPendingPulses.find(actionName);
        if (pulse != mPendingPulses.end() && pulse->second) {
            state.pressed = true;
            state.held = true;
            state.value = 1.0f;
            pulse->second = false;
        }
    }

    // Fill input buffers for critical movement actions
    // A buffered action persists for bufferSeconds so quick presses survive frame drops.
    if (getState("jump").pressed) {
        mJumpBuffer.active = true;
        mJumpBuffer.pressTime = mCurrentTime;
    }
    if (getState("dash").pressed) {
        mDashBuffer.active = true;
        mDashBuffer.pressTime = mCurrentTime;
    }
    if (getState("down_dash").pressed) {
        mDownDashBuffer.active = true;
        mDownDashBuffer.pressTime = mCurrentTime;
    }

    // Expire stale buffered actions
    if (mJumpBuffer.active && (mCurrentTime - mJumpBuffer.pressTime) > mJumpBuffer.bufferSeconds)
        mJumpBuffer.active = false;
    if (mDashBuffer.active && (mCurrentTime - mDashBuffer.pressTime) > mDashBuffer.bufferSeconds)
        mDashBuffer.active = false;
    if (mDownDashBuffer.active && (mCurrentTime - mDownDashBuffer.pressTime) > mDownDashBuffer.bufferSeconds)
        mDownDashBuffer.active = false;
}

bool InputCommandSystem::consumeBufferedJump() {
    if (mJumpBuffer.active) {
        mJumpBuffer.active = false;
        return true;
    }
    return getState("jump").pressed;
}

bool InputCommandSystem::consumeBufferedDash() {
    if (mDashBuffer.active) {
        mDashBuffer.active = false;
        return true;
    }
    return getState("dash").pressed;
}

bool InputCommandSystem::consumeBufferedDownDash() {
    if (mDownDashBuffer.active) {
        mDownDashBuffer.active = false;
        return true;
    }
    return getState("down_dash").pressed;
}

void InputCommandSystem::pulseAction(const std::string& actionName) {
    if (mActionStates.find(actionName) == mActionStates.end())
        mActionStates[actionName] = {};
    mPendingPulses[actionName] = true;
}

void InputCommandSystem::scheduleActionTicks(const std::string& actionName,
                                              uint32_t ticks)
{
    if (ticks == 0) return;
    mScheduledActionTicks[actionName] += ticks;
}

bool InputCommandSystem::consumeScheduledActionTick(const std::string& actionName)
{
    auto it = mScheduledActionTicks.find(actionName);
    if (it == mScheduledActionTicks.end() || it->second == 0)
        return false;
    if (--it->second == 0)
        mScheduledActionTicks.erase(it);
    return true;
}

const InputCommandState& InputCommandSystem::getState(InputAction action) const {
    return getState(inputActionToString(action));
}

const InputCommandState& InputCommandSystem::getState(const std::string& actionName) const {
    static InputCommandState empty;
    auto it = mActionStates.find(actionName);
    return it != mActionStates.end() ? it->second : empty;
}

bool InputCommandSystem::isKeyHeld(int key) const {
    if (!mWindow || !mKeyboardEnabled || (!mFocused && !mHostKeySeen))
        return false;
    if (mHostKeySeen || InputRouter::hasHostKeys())
        return InputRouter::keyDown(key);
    return InputRouter::keyDown(key);
}

glm::vec2 InputCommandSystem::getMoveVector() const {
    return {0.0f, 0.0f};
}

float InputCommandSystem::getMovementHoldDuration() const
{
    int moveKeys[] = {GLFW_KEY_W, GLFW_KEY_A, GLFW_KEY_S, GLFW_KEY_D};
    double earliestPress = 1e30;
    bool anyHeld = false;
    for (int key : moveKeys) {
        if (key < 0 || key >= 512) continue;
        if (!mPrevKeyStates[key]) continue;
        anyHeld = true;
        if (mKeyPressTime[key] < earliestPress)
            earliestPress = mKeyPressTime[key];
    }
    if (!anyHeld) return 0.0f;
    return (float)(mCurrentTime - earliestPress);
}

bool InputCommandSystem::isJumpHeld() const {
    return getState("jump").held;
}

bool InputCommandSystem::isDashPressed() const {
    return getState("dash").pressed || mDashBuffer.active;
}

bool InputCommandSystem::isGroundReturnPressed() const {
    return getState("ground_return").pressed;
}

bool InputCommandSystem::isDownDashPressed() const {
    return getState("down_dash").pressed || mDownDashBuffer.active;
}

bool InputCommandSystem::isFreezeHeld() const {
    return getState("freeze").held;
}

bool InputCommandSystem::isCrouchHeld() const {
    return getState("crouch").held;
}

void InputCommandSystem::drawInputDebug()
{
    if (!mInputDebug) return;

    float x = 10.0f;
    float y = 80.0f;
    float lineH = 16.0f;
    auto& cs = GuiCoordinateSystem::instance();

    auto drawLine = [&](const char* text, glm::vec4 color = {1,1,1,1}) {
        uiDrawText(text, x, y, 0.26f, color);
        y += lineH;
    };

    char buf[256];
    y = 80.0f;

    // Draw key states for movement-critical keys
    struct KeyDebug {
        const char* name;
        int glfwKey;
    };
    KeyDebug keys[] = {
        {"W", GLFW_KEY_W}, {"A", GLFW_KEY_A}, {"S", GLFW_KEY_S}, {"D", GLFW_KEY_D},
        {"Space", GLFW_KEY_SPACE}, {"Shift", GLFW_KEY_LEFT_SHIFT},
        {"Q", GLFW_KEY_Q}, {"E", GLFW_KEY_E}, {"R", GLFW_KEY_R}
    };

    uiDrawRect({(float)x, (float)y - 4, 380.0f, (float)(sizeof(keys)/sizeof(keys[0]) * lineH + lineH + 20)},
               {0.0f, 0.0f, 0.0f, 0.75f}, "input-debug-bg");

    snprintf(buf, sizeof(buf), "Frame: %d  Focused: %s",
             (int)(mCurrentTime * 60.0), mFocused ? "yes" : "no");
    drawLine(buf, {0.3f, 1.0f, 0.5f, 1});

    for (auto& k : keys) {
        bool held = InputRouter::keyDown(k.glfwKey);
        bool pressed = mKeyPressTime[k.glfwKey] > mKeyReleaseTime[k.glfwKey] &&
                       (mCurrentTime - mKeyPressTime[k.glfwKey]) < 0.1;
        snprintf(buf, sizeof(buf), "%s: held=%s  pressed=%s  callback=%.3fs",
                 k.name, held ? "YES" : "no", pressed ? "YES" : "no",
                 mKeyPressTime[k.glfwKey]);
        glm::vec4 col = held ? glm::vec4(0.3f,1,0.3f,1) : glm::vec4(0.7f,0.7f,0.7f,1);
        drawLine(buf, col);
    }

    // Buffer states
    y += 4.0f;
    snprintf(buf, sizeof(buf), "JumpBuffer: %s  (%.0fms)",
             mJumpBuffer.active ? "ACTIVE" : "idle",
             mJumpBuffer.active ? (mCurrentTime - mJumpBuffer.pressTime) * 1000.0 : 0.0);
    drawLine(buf, mJumpBuffer.active ? glm::vec4(0.3f,1,0.3f,1) : glm::vec4(0.7f,0.7f,0.7f,1));

    snprintf(buf, sizeof(buf), "DashBuffer: %s  (%.0fms)",
             mDashBuffer.active ? "ACTIVE" : "idle",
             mDashBuffer.active ? (mCurrentTime - mDashBuffer.pressTime) * 1000.0 : 0.0);
    drawLine(buf, mDashBuffer.active ? glm::vec4(0.3f,1,0.3f,1) : glm::vec4(0.7f,0.7f,0.7f,1));

    snprintf(buf, sizeof(buf), "DownDashBuffer: %s  (%.0fms)",
             mDownDashBuffer.active ? "ACTIVE" : "idle",
             mDownDashBuffer.active ? (mCurrentTime - mDownDashBuffer.pressTime) * 1000.0 : 0.0);
    drawLine(buf, mDownDashBuffer.active ? glm::vec4(0.3f,1,0.3f,1) : glm::vec4(0.7f,0.7f,0.7f,1));
}

std::string glfwToKeyName(int key);

void InputCommandSystem::bindAction(const std::string& actionName, int key) {
    auto oldActionIt = mKeyToAction.find(key);
    if (oldActionIt != mKeyToAction.end()) {
        mActionToKey.erase(oldActionIt->second);
    }

    auto oldKeyIt = mActionToKey.find(actionName);
    if (oldKeyIt != mActionToKey.end()) {
        mKeyToAction.erase(oldKeyIt->second);
    }

    mActionToKey[actionName] = key;
    mKeyToAction[key] = actionName;

    if (mActionStates.find(actionName) == mActionStates.end()) {
        mActionStates[actionName] = {};
    }

    printf("[INPUT COMMANDS] Bound %s = %s\n", actionName.c_str(), glfwToKeyName(key).c_str());
}

void InputCommandSystem::bindAction(InputAction action, int key) {
    bindAction(inputActionToString(action), key);
}

int InputCommandSystem::getKeyForAction(InputAction action) const {
    return getKeyForAction(inputActionToString(action));
}

int InputCommandSystem::getKeyForAction(const std::string& actionName) const {
    auto it = mActionToKey.find(actionName);
    return it != mActionToKey.end() ? it->second : -1;
}

const char* inputActionToString(InputAction action) {
    switch (action) {
        case InputAction::MoveForward: return "walkforward";
        case InputAction::MoveBack: return "walkback";
        case InputAction::MoveLeft: return "walkleft";
        case InputAction::MoveRight: return "walkright";
        case InputAction::Jump: return "jump";
        case InputAction::Dash: return "dash";
        case InputAction::GroundReturn: return "ground_return";
        case InputAction::Freeze: return "freeze";
        case InputAction::DownDash: return "down_dash";
        default: return "unknown";
    }
}

InputAction stringToInputAction(const std::string& str) {
    if (str == "walkforward" || str == "move_forward") return InputAction::MoveForward;
    if (str == "walkback" || str == "move_back") return InputAction::MoveBack;
    if (str == "walkleft" || str == "move_left") return InputAction::MoveLeft;
    if (str == "walkright" || str == "move_right") return InputAction::MoveRight;
    if (str == "jump") return InputAction::Jump;
    if (str == "dash") return InputAction::Dash;
    if (str == "ground_return") return InputAction::GroundReturn;
    if (str == "down_dash") return InputAction::DownDash;
    if (str == "freeze") return InputAction::Freeze;
    return InputAction::Count;
}
