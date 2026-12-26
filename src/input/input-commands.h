#pragma once

#include <glm/glm.hpp>
#include <string>
#include <unordered_map>
#include <vector>
#include <functional>
#include <chrono>
#include <cstdint>

struct GLFWwindow;

enum class InputAction {
    MoveForward,
    MoveBack,
    MoveLeft,
    MoveRight,
    Jump,
    Dash,
    GroundReturn,
    Freeze,
    DownDash,
    Count
};

struct InputCommandState {
    bool pressed = false;
    bool held = false;
    bool released = false;
    float value = 0.0f;
};

// A buffered action event persists briefly so quick presses aren't lost
// between frames or during frame drops.
struct BufferedAction {
    bool active = false;
    double pressTime = 0.0;
    double bufferSeconds = 0.15; // 150ms buffer
};

class InputCommandSystem {
public:
    static InputCommandSystem& instance();

    void init(GLFWwindow* window);
    void beginFrame();
    void update(float dt);
    bool updatedThisFrame() const { return mUpdatedThisFrame; }
    void pulseAction(const std::string& actionName);
    // Schedule an action to be presented once per fixed simulation tick.
    // This is for bounded runtime scenarios, not a second gameplay path.
    void scheduleActionTicks(const std::string& actionName, uint32_t ticks);
    bool consumeScheduledActionTick(const std::string& actionName);
    void setKeyboardEnabled(bool enabled);
    bool isKeyboardEnabled() const { return mKeyboardEnabled; }
    bool focused() const { return mFocused; }
    std::uint64_t keyCallbackCount() const { return mKeyCallbackCount; }

    // GLFW key callback — captures every key event, not just polling snapshots
    static void keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods);
    // Host-dispatched key event path. The game DLL's static GLFW copy cannot
    // observe the resident window, so resident input must feed this owner.
    void ingestHostKey(int key, int scancode, int action, int mods);

    // Query command state
    const InputCommandState& getState(InputAction action) const;
    const InputCommandState& getState(const std::string& actionName) const;

    // Raw held-key query for context-specific controls (vehicle clutch,
    // handbrake, engine/gear toggles) that share physical keys with other
    // actions but must not steal their bindings.
    bool isKeyHeld(int key) const;

    // Get combined movement vector from commands
    glm::vec2 getMoveVector() const;
    float getMovementHoldDuration() const;
    bool isJumpHeld() const;
    bool isDashPressed() const;
    bool isGroundReturnPressed() const;
    bool isDownDashPressed() const;
    bool isFreezeHeld() const;
    bool isCrouchHeld() const;

    // Buffered action queries — return true if action was pressed within buffer window
    bool consumeBufferedJump();
    bool consumeBufferedDash();
    bool consumeBufferedDownDash();

    // Debug
    bool inputDebug() const { return mInputDebug; }
    void setInputDebug(bool enabled) { mInputDebug = enabled; }
    void drawInputDebug();

    // Bind action to key (runtime)
    void bindAction(const std::string& actionName, int key);
    void bindAction(InputAction action, int key);

    // Get key for action
    int getKeyForAction(InputAction action) const;
    int getKeyForAction(const std::string& actionName) const;

    // Load/save binds from JSON (v1 compatible; v2 adds token arrays + vr section)
    void loadBinds(const std::string& path);
    void saveBinds(const std::string& path) const;

    // Virtual controller controls sampled by the VR adapter after OpenXR sync.
    // The shared binding owner maps vr:<hand>:<control>[:axis] tokens to named
    // actions; no VR-specific action table exists outside this owner.
    void setVrControl(const std::string& token, float value);
    void clearVrControls();
    bool tokenTriggersAction(const std::string& token, const std::string& action) const;
    float vrTriggerPress() const { return mVrTriggerPress; }
    float vrTriggerRelease() const { return mVrTriggerRelease; }
    float vrStickDeadzone() const { return mVrStickDeadzone; }
    float vrStickSaturation() const { return mVrStickSaturation; }

    // Default binds
    void setupDefaultBinds();

private:
    InputCommandSystem() = default;

    GLFWwindow* mWindow = nullptr;
    std::unordered_map<std::string, InputCommandState> mActionStates;
    std::unordered_map<std::string, int> mActionToKey;
    std::unordered_map<int, std::string> mKeyToAction;
    bool mPrevKeyStates[512] = {false};
    std::unordered_map<std::string, bool> mPendingPulses;
    std::unordered_map<std::string, uint32_t> mScheduledActionTicks;
    bool mKeyboardEnabled = true;
    bool mFocused = true;
    std::uint64_t mKeyCallbackCount = 0;
    bool mUpdatedThisFrame = false;
    bool mHostKeySeen = false;
    bool mHostKeyDown[512] = {false};

    // Per-key callback timestamps (for accurate edge detection)
    double mKeyPressTime[512] = {0.0};
    double mKeyReleaseTime[512] = {0.0};
    double mCurrentTime = 0.0;

    // Buffered actions — survive frame drops, focus loss, etc.
    BufferedAction mJumpBuffer;
    BufferedAction mDashBuffer;
    BufferedAction mDownDashBuffer;

    // Debug
    bool mInputDebug = false;

    // Shared VR token bindings and hysteresis state. Values are updated by
    // the VR adapter; only this owner turns tokens into action edges.
    std::unordered_map<std::string, std::vector<std::string>> mVrActionTokens;
    std::unordered_map<std::string, float> mVrControlValues;
    std::unordered_map<std::string, bool> mVrActionHeld;
    std::unordered_map<std::string, bool> mVrActionPressed;
    std::unordered_map<std::string, bool> mVrActionReleased;
    std::unordered_map<std::string, float> mVrActionValue;
    float mVrTriggerPress = 0.55f;
    float mVrTriggerRelease = 0.45f;
    float mVrStickDeadzone = 0.15f;
    float mVrStickSaturation = 0.95f;
    void updateVirtualActions();
};

const char* inputActionToString(InputAction action);
InputAction stringToInputAction(const std::string& str);
