// 2026-11-15
// Hot normalized input owner. No allocations, locks, or filesystem work here.

#include "input/input-router.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <GLFW/glfw3.h>
#include <windows.h>
#include <nlohmann/json.hpp>

#include "camera.h"
#include "config/camera-config.h"
#include "input/host-input-fallback.h"
#include "debug/structured-log.h"
#include "tools/aim-tool-runtime.h"

namespace InputRouter {
namespace {

constexpr int kKeyCount = 512;
constexpr int kMouseCount = 3;

std::array<bool, kKeyCount> gKeyDown{};
std::array<bool, kMouseCount> gMouseDown{};
std::array<bool, kMouseCount> gMouseInjected{};
std::array<bool, kMouseCount> gAgentMouseControlled{};
std::array<int, kMouseCount> gAgentClickFramesRemaining{};
std::array<bool, kMouseCount> gAgentClickReleasePending{};
GLFWwindow* gWindow = nullptr;
bool gFocused = false;
bool gHasHostKeys = false;
double gCursorX = 0.0;
double gCursorY = 0.0;
double gLastCursorX = 0.0;
double gLastCursorY = 0.0;
bool gHasCursor = false;
bool gAgentCursorActive = false;
float gPendingLookX = 0.0f;
float gPendingLookY = 0.0f;
std::uint64_t gFrameId = 0;
std::uint64_t gClientTick = 0;
std::uint64_t gServerTick = 0;
double gLastMouseInputMs = -1.0;
Source gLookSource = Source::Unknown;
bool gPointerLocked = false;
bool gPointerLockWanted = false;
bool gHostCursorActive = false;
bool gVrCursorActive = false;

double nowMs() {
    return static_cast<double>(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}

// Apply the desktop cursor clip. gPointerLocked is the APPLIED state; the
// persistent request is gPointerLockWanted. A visible test window that is not
// focused must never clip the cursor.
void applyPointerClip(bool clip) {
    const bool changed = gPointerLocked != clip;
    gPointerLocked = clip;
    HWND window = static_cast<HWND>(HostInputFallback::gameWindowHandle());
    if (changed) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Gui, StructuredLevel::Important,
            "cursor.pointer_clip", "CURSOR_MOUSE_LOCK",
            "desktop cursor clip applied or released", 0,
            nlohmann::json{{"clip", clip},
                           {"focused", gFocused},
                           {"window_focused",
                            HostInputFallback::gameWindowFocused()}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    const bool focusedNow = gFocused || HostInputFallback::gameWindowFocused();
    static bool sSuppressedLogged = false;
    if (!clip && gPointerLockWanted && !focusedNow) {
        if (!sSuppressedLogged) {
            sSuppressedLogged = true;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Gui, StructuredLevel::Important,
                "cursor.clip_suppressed", "CURSOR_MOUSE_LOCK",
                "gameplay lock requested but window is unfocused; cursor not clipped", 0,
                nlohmann::json{{"clip", false},
                               {"wanted", true},
                               {"focused", false}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    } else if (clip) {
        sSuppressedLogged = false;
    }
    if (!window) {
        if (!clip) ClipCursor(nullptr);
        return;
    }
    if (clip) {
        RECT rect{};
        if (GetClientRect(window, &rect)) {
            POINT topLeft{rect.left, rect.top};
            POINT bottomRight{rect.right, rect.bottom};
            ClientToScreen(window, &topLeft);
            ClientToScreen(window, &bottomRight);
            RECT screenRect{topLeft.x, topLeft.y, bottomRight.x, bottomRight.y};
            ClipCursor(&screenRect);
        }
    } else {
        ClipCursor(nullptr);
        if (!gAgentCursorActive) gHasCursor = false;
    }
}

}  // namespace

void setWindow(GLFWwindow* window) {
    gWindow = window;
    HostInputFallback::setGameWindow(window);
}

GLFWwindow* window() { return gWindow; }

void advanceAgentMouseClick() {
    for (int button = 0; button < kMouseCount; ++button) {
        if (gAgentClickFramesRemaining[button] > 0) {
            gMouseDown[button] = true;
            gMouseInjected[button] = true;
            --gAgentClickFramesRemaining[button];
        } else if (gAgentClickReleasePending[button]) {
            gMouseDown[button] = false;
            gMouseInjected[button] = true;
            gAgentClickReleasePending[button] = false;
            gAgentMouseControlled[button] = false;
        }
    }
}

void beginFrame(std::uint64_t clientTick, std::uint64_t serverTick) {
    ++gFrameId;
    gClientTick = clientTick;
    gServerTick = serverTick;
    const bool focusedNow = HostInputFallback::gameWindowFocused();
    if (focusedNow != gFocused) {
        // Keyboard and mouse are ignored while the window is unfocused, so
        // record the transition: a dead keyboard must be diagnosable.
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Important,
            "input.focus.changed", "input-router",
            "game window focus changed", 0,
            {{"focused", focusedNow}});
    }
    if (focusedNow && !gFocused) {
        // Never clear an agent-injected absolute pointer or an active VR
        // pointer on focus changes; only discard stale relative deltas and
        // relative host cursor state.
        if (!gAgentCursorActive && !gVrCursorActive) {
            gHasCursor = false;
            gPendingLookX = 0.0f;
            gPendingLookY = 0.0f;
            gLookSource = Source::Unknown;
        }
    }
    gFocused = focusedNow;
    if (!focusedNow && gPointerLocked)
        applyPointerClip(false);
    else if (focusedNow && gPointerLockWanted && !gPointerLocked)
        applyPointerClip(true);
    advanceAgentMouseClick();
    for (int button = 0; button < kMouseCount; ++button) {
        if (gAgentMouseControlled[button]) {
            gMouseDown[button] = true;
        } else if (!gMouseInjected[button]) {
            gMouseDown[button] = HostInputFallback::mouseDown(button);
        }
        gMouseInjected[button] = false;
    }
    if (!gFocused) {
        if (!gAgentCursorActive && !gVrCursorActive)
            gHasCursor = false;
        return;
    }

    // Once the resident cursor callback is delivering events, it is the only
    // look source. Sampling Win32 absolute position here would overwrite the
    // callback baseline and cause the cursor-inside-window snap/jitter.
    if (gHostCursorActive || gAgentCursorActive || gVrCursorActive) return;

    double x = 0.0;
    double y = 0.0;
    if (!HostInputFallback::cursorPos(gWindow, &x, &y)) return;
    if (!gHasCursor) {
        gLastCursorX = x;
        gLastCursorY = y;
        gHasCursor = true;
    }
    const double dx = x - gLastCursorX;
    const double dy = y - gLastCursorY;
    gLastCursorX = x;
    gLastCursorY = y;
    gCursorX = x;
    gCursorY = y;

    // Host mouse movement is sampled through HostInputFallback when the
    // resident callback is not producing camera input.
    if (HostInputFallback::gameWindowFocused() &&
        (std::abs(dx) > 0.0 || std::abs(dy) > 0.0)) {
        const double sinceHostMouse = gLastMouseInputMs < 0.0
            ? 1.0e9 : nowMs() - gLastMouseInputMs;
        if (sinceHostMouse > 50.0) {
            gPendingLookX += static_cast<float>(dx);
            gPendingLookY += static_cast<float>(dy);
            gLookSource = Source::Win32;
        }
    }
}

void ingestKey(int key, int, int action, int, Source source) {
    if (key < 0 || key >= kKeyCount) return;
    if (source == Source::Host) gHasHostKeys = true;
    if (action == GLFW_PRESS || action == GLFW_REPEAT) {
        gKeyDown[key] = true;
    } else if (action == GLFW_RELEASE) {
        gKeyDown[key] = false;
    }
}

void ingestMouseButton(int button, int action, Source source) {
    if (button < 0 || button >= kMouseCount) return;
    gMouseDown[button] = action == GLFW_PRESS;
    if (source == Source::Host && action == GLFW_PRESS)
        gAgentCursorActive = false;  // a real host click reclaims pointer control
    if (source == Source::Vr) {
        // VR pointer clicks are refreshed every frame by the VR adapter; keep
        // them authoritative until the adapter releases the button.
        gMouseInjected[button] = true;
    } else if (source == Source::Agent) {
        gAgentMouseControlled[button] = action != GLFW_RELEASE;
        gAgentClickFramesRemaining[button] = 0;
        gAgentClickReleasePending[button] = false;
        gMouseInjected[button] = true;
    } else if (action == GLFW_PRESS) {
        gMouseInjected[button] = true;
    }
}

void queueAgentMouseClick(int button) {
    if (button < 0 || button >= kMouseCount) return;
    gMouseDown[button] = true;
    gMouseInjected[button] = true;
    gAgentMouseControlled[button] = true;
    gAgentClickFramesRemaining[button] = 2;
    gAgentClickReleasePending[button] = true;
}

void ingestCursor(double x, double y, Source source) {
    // Host cursor callbacks arrive from GLFW even when the test window is
    // unfocused and the real desktop pointer merely crosses it. Ignore those
    // while unfocused so they cannot overwrite an agent-injected pointer.
    if (source == Source::Host && (!focused() || gAgentCursorActive)) return;
    const double dx = gHasCursor ? x - gLastCursorX : 0.0;
    const double dy = gHasCursor ? y - gLastCursorY : 0.0;
    gLastCursorX = x;
    gLastCursorY = y;
    gCursorX = x;
    gCursorY = y;
    gHasCursor = true;
    if (source == Source::Vr) {
        gVrCursorActive = true;
        gHostCursorActive = false;
        return;
    }
    if (source == Source::Agent)
        gAgentCursorActive = true;
    else if (source == Source::Host) {
        gAgentCursorActive = false;
        gVrCursorActive = false;
    }
    if (source != Source::Host) return;

    gHostCursorActive = true;
    if (!gPointerLocked || (!gFocused &&
                            !HostInputFallback::gameWindowFocused())) {
        return;
    }
    if (dx == 0.0 && dy == 0.0) return;
    gPendingLookX += static_cast<float>(dx);
    gPendingLookY += static_cast<float>(dy);
    gLookSource = Source::Host;
}

void setVrPointerActive(bool active) {
    gVrCursorActive = active;
    if (!active && !gHostCursorActive) gHasCursor = false;
}

void ingestText(unsigned int, Source) {}

void ingestFocus(bool focused, Source source) {
    if (focused && !gFocused) {
        // Never carry a cursor delta across a focus transition.
        gHasCursor = false;
        gPendingLookX = 0.0f;
        gPendingLookY = 0.0f;
        gLookSource = Source::Unknown;
    }
    gFocused = focused;
    if (source == Source::Host) gHasHostKeys = true;
}

void ingestLookDelta(float dx, float dy, Source source) {
    if (source == Source::Host && !focused()) return;
    gPendingLookX += dx;
    gPendingLookY += dy;
    gLastMouseInputMs = nowMs();
    gLookSource = source;
}

bool keyDown(int key) {
    return key >= 0 && key < kKeyCount && gKeyDown[key];
}

bool mouseDown(int button) {
    return button >= 0 && button < kMouseCount && gMouseDown[button];
}

bool focused() { return gFocused || HostInputFallback::gameWindowFocused(); }
bool hasHostKeys() { return gHasHostKeys; }
glm::vec2 lookDelta() { return {gPendingLookX, gPendingLookY}; }
bool cursorPos(GLFWwindow*, double* x, double* y) {
    if (!x || !y) return false;
    *x = gCursorX;
    *y = gCursorY;
    return gHasCursor;
}
double cursorX() { return gCursorX; }
double cursorY() { return gCursorY; }
std::uint64_t frameId() { return gFrameId; }
std::uint64_t clientTick() { return gClientTick; }
std::uint64_t serverTick() { return gServerTick; }

void applyPendingLook(Camera& camera) {
    // Agent look input is explicitly focus-independent (agent.input contract);
    // host/desktop look still requires the gameplay window to be focused.
    if (!focused() && gLookSource != Source::Agent) {
        gPendingLookX = 0.0f;
        gPendingLookY = 0.0f;
        gLookSource = Source::Unknown;
        return;
    }
    if (gPendingLookX == 0.0f && gPendingLookY == 0.0f) return;
    const float sensitivity = CAMERA_SENS *
        AimTools::clientSensitivityScaleForLocalPlayer();
    camera.yaw -= gPendingLookX * sensitivity;
    // Normalized look uses mouse-down = positive dy. Pitch is positive upward.
    camera.pitch -= gPendingLookY * sensitivity;
    if (CamConfig::instance().effectiveData().orientationMode != "head_world") {
        camera.pitch = glm::clamp(camera.pitch, -89.9f, 89.9f);
    }
    camera.updateVectors();
    static double lastLookLogMs = -1.0;
    if (lastLookLogMs < 0.0 || nowMs() - lastLookLogMs >= 500.0) {
        lastLookLogMs = nowMs();
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Camera, StructuredLevel::Important,
            "camera.look-input", "input", "normalized look delta applied", 0,
            nlohmann::json{{"source", static_cast<int>(gLookSource)},
                           {"dx", gPendingLookX},
                           {"dy", gPendingLookY},
                           {"yaw", camera.yaw},
                           {"pitch", camera.pitch},
                           {"host_cursor", gHostCursorActive},
                           {"pointer_locked", gPointerLocked},
                           {"third_person", camera.thirdPerson}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    gPendingLookX = 0.0f;
    gPendingLookY = 0.0f;
    gLookSource = Source::Unknown;
}

bool gameWindowFocused() { return HostInputFallback::gameWindowFocused(); }
bool focusGameWindow() { return HostInputFallback::focusGameWindow(); }

void setPointerLock(bool locked) {
    if (gPointerLockWanted != locked) {
        gHasCursor = false;
        gPendingLookX = 0.0f;
        gPendingLookY = 0.0f;
        gLookSource = Source::Unknown;
    }
    gPointerLockWanted = locked;
    // Clipping the cursor is a desktop-global action. Only the focused window
    // may clip; a visible test window that is not focused must not trap the
    // cursor or read camera movement.
    const bool focusedNow = gFocused || HostInputFallback::gameWindowFocused();
    applyPointerClip(locked && focusedNow);
}

bool pointerLocked() { return gPointerLockWanted; }
bool hostCursorActive() { return gHostCursorActive; }
int lookSource() { return static_cast<int>(gLookSource); }

}  // namespace InputRouter
