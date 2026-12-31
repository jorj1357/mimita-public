// 07 21 2026, 16 30
// Included in every link: a content edit here forces the object cache to
// rebuild this TU (mtime alone does not; see the build-friction issue).
/* purpose
* Converts current input command state into InputState and InputFrame data.
* Builds camera-relative movement axes and edge-triggered gameplay action fields.
* Applies terminal input overrides before the fixed-step simulation consumes them.
* Does NOT run movement physics, send packets, decide authority, or own bindings.
* Does NOT render UI, mutate Player state, or perform replay serialization.
* Does NOT implement gameplay ability formulas or prediction history.
*/

#include "entities/player.h"
#include "input/input-state.h"
#include "input/input-poll.h"
#include "input/input-commands.h"
#include "input/input-router.h"
#include "input/input-frame.h"
#include "input/scenario-input.h"
#include "combat/melee-client.h"
#include "debug/structured-log.h"
#include "gui/gui-window.h"
#include "actor/player-ai.h"
#include "terminal/terminal-state.h"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cstdio>
#include "camera.h"
#include "interaction/interaction-system.h"
#include "vehicles/vehicle-system.h"

static bool gInputInitialized = false;
InputFrame gTerminalInputOverride;
namespace {
struct ScheduledGameplayHold {
    int ticksRemaining = 0;
    int totalTicks = 0;
    bool appliedThisTick = false;
    std::string requestId;
};
ScheduledGameplayHold gTerminalPrimaryHold;
ScheduledGameplayHold gTerminalSecondaryHold;
int gScheduledMoveTicks = 0;
int gScheduledMoveTotal = 0;
bool gScheduledMoveNetworkReleasePending = false;
float gScheduledMoveX = 0.0f;
float gScheduledMoveY = 0.0f;
std::string gScheduledMoveRequestId;
std::string gTerminalInputOverrideRequestId;

enum class ScheduledInteractMode { None, Hold, Taps };
ScheduledInteractMode gScheduledInteractMode = ScheduledInteractMode::None;
int gScheduledInteractTicks = 0;
int gScheduledInteractPresses = 0;
int gScheduledInteractPhaseTicks = 0;
bool gScheduledInteractHeld = false;
}

void clearHeldGameplayInputs()
{
    gTerminalInputOverride = InputFrame{};
    gTerminalPrimaryHold = {};
    gTerminalSecondaryHold = {};
    gScheduledMoveTicks = 0;
    gScheduledMoveTotal = 0;
    gScheduledMoveNetworkReleasePending = false;
    gScheduledMoveX = 0.0f;
    gScheduledMoveY = 0.0f;
    gScheduledMoveRequestId.clear();
    gTerminalInputOverrideRequestId.clear();
    gScheduledInteractMode = ScheduledInteractMode::None;
    gScheduledInteractTicks = 0;
    gScheduledInteractPresses = 0;
    gScheduledInteractPhaseTicks = 0;
    gScheduledInteractHeld = false;
}

void scheduleTerminalMove(float moveX, float moveY, int durationTicks,
                          const std::string& requestId)
{
    gScheduledMoveX = moveX;
    gScheduledMoveY = moveY;
    gScheduledMoveTicks = durationTicks > 0 ? durationTicks : 0;
    gScheduledMoveTotal = gScheduledMoveTicks;
    gScheduledMoveNetworkReleasePending = false;
    gScheduledMoveRequestId = requestId;
}

const std::string& scheduledTerminalMoveRequestId()
{
    return gScheduledMoveRequestId;
}

void noteTerminalInputOverrideRequestId(const std::string& requestId)
{
    gTerminalInputOverrideRequestId = requestId;
}

bool consumeScheduledTerminalMove(float& moveX, float& moveY, bool* justStarted,
                                  bool* justEnded)
{
    if (gScheduledMoveTicks <= 0)
        return false;
    moveX = gScheduledMoveX;
    moveY = gScheduledMoveY;
    if (justStarted)
        *justStarted = (gScheduledMoveTicks == gScheduledMoveTotal);
    --gScheduledMoveTicks;
    if (justEnded)
        *justEnded = (gScheduledMoveTicks == 0);
    return true;
}

bool advanceScheduledTerminalMoveFixedTick(bool* justStarted, bool* justEnded)
{
    if (gScheduledMoveTicks <= 0)
        return false;
    if (justStarted)
        *justStarted = (gScheduledMoveTicks == gScheduledMoveTotal);
    --gScheduledMoveTicks;
    if (justEnded)
        *justEnded = (gScheduledMoveTicks == 0);
    if (gScheduledMoveTicks == 0)
        gScheduledMoveNetworkReleasePending = true;
    return true;
}

bool consumeScheduledTerminalMoveForNetwork(float& moveX, float& moveY)
{
    if (gScheduledMoveTicks <= 0 && !gScheduledMoveNetworkReleasePending)
        return false;
    moveX = gScheduledMoveX;
    moveY = gScheduledMoveY;
    gScheduledMoveNetworkReleasePending = false;
    return true;
}

int scheduledTerminalMoveTotalTicks()
{
    return gScheduledMoveTotal;
}

bool peekScheduledTerminalMove(float& moveX, float& moveY, bool* justStarted)
{
    if (gScheduledMoveTicks <= 0)
        return false;
    moveX = gScheduledMoveX;
    moveY = gScheduledMoveY;
    if (justStarted)
        *justStarted = (gScheduledMoveTicks == gScheduledMoveTotal);
    return true;
}

void scheduleTerminalPrimaryHold(int durationFrames)
{
    scheduleTerminalGameplayHold("primary", std::max(0, durationFrames), std::string());
}

bool scheduleTerminalGameplayHold(const std::string& action, int durationTicks,
                                  const std::string& requestId)
{
    ScheduledGameplayHold* hold = nullptr;
    if (action == "primary") hold = &gTerminalPrimaryHold;
    else if (action == "secondary") hold = &gTerminalSecondaryHold;
    else return false;
    hold->ticksRemaining = std::max(0, durationTicks);
    hold->totalTicks = hold->ticksRemaining;
    hold->requestId = requestId;
    return true;
}

bool scheduledGameplayMouseButton(GLFWwindow* window, int button)
{
    if (ScenarioInput::active())
        return ScenarioInput::mouseButton(window, button);
    const auto& sharedActions = InputCommandSystem::instance();
    if (button == GLFW_MOUSE_BUTTON_LEFT)
        return sharedActions.getState("primary").held ||
            gTerminalPrimaryHold.ticksRemaining > 0 ||
            gTerminalPrimaryHold.appliedThisTick;
    if (button == GLFW_MOUSE_BUTTON_RIGHT)
        return sharedActions.getState("secondary").held ||
            gTerminalSecondaryHold.ticksRemaining > 0 ||
            gTerminalSecondaryHold.appliedThisTick;
    return false;
}

bool effectiveGameplayMouseButton(GLFWwindow* window, int button)
{
    if (ScenarioInput::active())
        return ScenarioInput::mouseButton(window, button);
    const bool physical = InputRouter::mouseDown(button);
    return physical || scheduledGameplayMouseButton(window, button);
}

void scheduleTerminalInteractHold(int durationTicks)
{
    gScheduledInteractMode = durationTicks > 0 ? ScheduledInteractMode::Hold
                                               : ScheduledInteractMode::None;
    gScheduledInteractTicks = std::max(0, durationTicks);
    gScheduledInteractPresses = 0;
    gScheduledInteractPhaseTicks = 0;
    gScheduledInteractHeld = gScheduledInteractMode == ScheduledInteractMode::Hold;
}

void scheduleTerminalInteractTaps(int pressCount)
{
    gScheduledInteractMode = pressCount > 0 ? ScheduledInteractMode::Taps
                                            : ScheduledInteractMode::None;
    gScheduledInteractTicks = 0;
    gScheduledInteractPresses = std::max(0, pressCount);
    // Three pressed ticks and three released ticks per tap are long enough for
    // the 60 Hz network input path to observe every distinct press.
    gScheduledInteractPhaseTicks = 3;
    gScheduledInteractHeld = gScheduledInteractMode == ScheduledInteractMode::Taps;
}

bool peekTerminalInteract(bool& held)
{
    if (gScheduledInteractMode == ScheduledInteractMode::None)
        return false;
    held = gScheduledInteractHeld;
    return true;
}

void advanceTerminalInteractFixedTick()
{
    if (gScheduledInteractMode == ScheduledInteractMode::None)
        return;
    if (gScheduledInteractMode == ScheduledInteractMode::Hold)
    {
        if (--gScheduledInteractTicks <= 0)
        {
            gScheduledInteractMode = ScheduledInteractMode::None;
            gScheduledInteractHeld = false;
        }
        return;
    }
    if (--gScheduledInteractPhaseTicks > 0)
        return;
    if (gScheduledInteractHeld)
    {
        gScheduledInteractHeld = false;
        gScheduledInteractPhaseTicks = 3;
        return;
    }
    if (--gScheduledInteractPresses <= 0)
    {
        gScheduledInteractMode = ScheduledInteractMode::None;
        gScheduledInteractHeld = false;
        return;
    }
    gScheduledInteractHeld = true;
    gScheduledInteractPhaseTicks = 3;
}

void consumeTerminalInputOverride() {
    gTerminalInputOverride = InputFrame{};
}

static void ensureInputInit(GLFWwindow* win) {
    if (!gInputInitialized) {
        InputCommandSystem::instance().init(win);
        InputCommandSystem::instance().loadBinds("config/input/binds.json");
        gInputInitialized = true;
    }
}

InputState pollInput(GLFWwindow* win, const Camera& cam)
{
    ensureInputInit(win);
    InputCommandSystem::instance().update(0.016f);
    
    InputState in;
    in.camForward = cam.front;

    glm::vec3 f = cam.front;
    f.z = 0.0f;
    if (glm::length(f) > 0.0001f)
        f = glm::normalize(f);

    glm::vec3 r = glm::normalize(glm::cross(f, glm::vec3(0,0,1)));

    glm::vec2 wish(0.0f);

    const auto& cmd = InputCommandSystem::instance();

    float scheduledSide = 0.0f;
    float scheduledForward = 0.0f;
    bool scheduledJustStarted = false;
    // pollInput owns the single per-frame consume of a scheduled move: its
    // output feeds the InputPacket sent to the authoritative server, so the
    // wish must not be consumed by the local-prediction path first.
    const bool scheduledMove = consumeScheduledTerminalMove(
        scheduledSide, scheduledForward, &scheduledJustStarted, nullptr);

    const bool arrowsEnabled = cmd.isKeyboardEnabled() &&
                               InputRouter::gameWindowFocused();
    const bool arrowForward = arrowsEnabled &&
                              InputRouter::keyDown(GLFW_KEY_UP);
    const bool arrowBackward = arrowsEnabled &&
                               InputRouter::keyDown(GLFW_KEY_DOWN);
    static bool arrowForwardWasDown = false;
    static bool arrowBackwardWasDown = false;
    const bool arrowForwardPressed = arrowForward && !arrowForwardWasDown;
    const bool arrowBackwardPressed = arrowBackward && !arrowBackwardWasDown;
    arrowForwardWasDown = arrowForward;
    arrowBackwardWasDown = arrowBackward;
    if (cmd.getState("walkforward").held || arrowForward) {
        wish.x += f.x;
        wish.y += f.y;
    }
    if (cmd.getState("walkback").held || arrowBackward) {
        wish.x -= f.x;
        wish.y -= f.y;
    }
    if (cmd.getState("walkright").held) {
        wish.x += r.x;
        wish.y += r.y;
    }
    if (cmd.getState("walkleft").held) {
        wish.x -= r.x;
        wish.y -= r.y;
    }

    // 6 6 2026 also add this for normaliz 
    if (glm::length(wish) > 0.0001f)
        wish = glm::normalize(wish);

    // agent.move is scheduled at the same input boundary as keyboard input.
    // The previous code populated only gTerminalInputOverride, while the
    // network client serializes InputState::wishMoveXY, so the command was
    // acknowledged but sent a zero movement vector.
    if (scheduledMove) {
        wish = scheduledForward * glm::vec2(f.x, f.y) +
               scheduledSide * glm::vec2(r.x, r.y);
        if (glm::length(wish) > 0.0001f)
            wish = glm::normalize(wish);
    }

    in.wishMoveXY = wish;

    // Keyboard movement OR a scheduled agent.move keeps movementPressed true;
    // the previous code overwrote the scheduled flag with keyboard-only state,
    // so agent.move reported movementPressed=false.
    const bool keyboardMoving =
        cmd.getState("walkforward").held ||
        arrowForward ||
        cmd.getState("walkback").held ||
        arrowBackward ||
        cmd.getState("walkleft").held ||
        cmd.getState("walkright").held;
    const bool keyboardJustPressed =
        cmd.getState("walkforward").pressed || arrowForwardPressed ||
        cmd.getState("walkback").pressed || arrowBackwardPressed ||
        cmd.getState("walkleft").pressed ||
        cmd.getState("walkright").pressed;
    in.movementPressed = scheduledMove || keyboardMoving;
    in.movementJustPressed = scheduledJustStarted || keyboardJustPressed;
    
    in.movementHeldDuration = cmd.getMovementHoldDuration();
    in.jumpHeld = cmd.isJumpHeld();
    in.jumpPressed = cmd.getState("jump").pressed;
    in.dashPressed = cmd.isDashPressed();
    in.groundReturnPressed = cmd.isGroundReturnPressed();
    in.downDashPressed = cmd.isDownDashPressed();
    in.freezeHeld = cmd.isFreezeHeld();
    in.freezePressed = cmd.getState("freeze").pressed;
    in.sprintHeld = cmd.getState("sprint").held;
    in.crouchHeld = cmd.isCrouchHeld() || MimitaMelee::debugCrouchHeld();
    const bool vehicleInteraction =
        InteractionSystem::instance().handleKey(win, cam);
    in.interactHeld = InputRouter::keyDown(GLFW_KEY_F) ||
        cmd.getState("interact").held;
    {
        bool scheduledHeld = false;
        if (peekTerminalInteract(scheduledHeld))
        {
            in.interactHeld = scheduledHeld;
            advanceTerminalInteractFixedTick();
        }
    }
    in.reviveHeld = InputRouter::keyDown(GLFW_KEY_F) &&
                    !vehicleInteraction &&
                    !VehicleSystem::instance().hasLocalDriver();

    if (in.dashPressed)
        printf("[INPUT] Dash pressed\n");

    // Ragdoll mode inputs
    in.ragdollTogglePressed = InputRouter::keyDown(GLFW_KEY_G);
    in.grabLeftHeld = InputRouter::keyDown(GLFW_KEY_A);
    in.grabRightHeld = InputRouter::keyDown(GLFW_KEY_D);
    // R-GUI-WINDOW-01: a click on an open gameplay window belongs to the GUI,
    // never to the weapon/scene underneath it.
    const bool windowOwnsPointer =
        GuiWindowManager::instance().pointerInsideOpenWindow();
    in.extendLeftMouse = !windowOwnsPointer &&
        InputRouter::mouseDown(GLFW_MOUSE_BUTTON_LEFT);
    in.extendRightMouse = !windowOwnsPointer &&
        InputRouter::mouseDown(GLFW_MOUSE_BUTTON_RIGHT);

    static bool fisterFistPrev = false;
    const bool fisterFist = in.extendLeftMouse;
    in.fisterTogglePressed = InputRouter::keyDown(GLFW_KEY_F8);
    in.fisterFistHeld = fisterFist;
    in.fisterFistPressed = fisterFist && !fisterFistPrev;
    in.fisterParryHeld = in.extendRightMouse;
    in.fisterGrabHeld = InputRouter::keyDown(GLFW_KEY_E);
    fisterFistPrev = fisterFist;
    static bool secondaryPrev = false;
    in.secondaryHeld = in.extendRightMouse;
    in.secondaryPressed = in.secondaryHeld && !secondaryPrev;
    secondaryPrev = in.secondaryHeld;

    return in;
}

InputFrame buildInputFrame(GLFWwindow* win, Camera& cam)
{
    gTerminalPrimaryHold.appliedThisTick = false;
    gTerminalSecondaryHold.appliedThisTick = false;
    ensureInputInit(win);
    InputCommandSystem::instance().update(0.016f);

    const auto& cmd = InputCommandSystem::instance();

    glm::vec3 f = cam.front;
    f.z = 0.0f;
    if (glm::length(f) > 0.0001f)
        f = glm::normalize(f);
    glm::vec3 r = glm::normalize(glm::cross(f, glm::vec3(0,0,1)));

    InputFrame frame;

    // F enters/exits a target before movement is consumed. A valid target wins
    // over revive (revive is not part of the local InputFrame path).
    InteractionSystem::instance().handleKey(win, cam);

    // 6 6 2026 normalize again 
    glm::vec2 move(frame.moveX, frame.moveY);

    if (glm::length(move) > 0.0001f)
    {
        move = glm::normalize(move);

        frame.moveX = move.x;
        frame.moveY = move.y;
    }

    if (cmd.getState("walkforward").held) { frame.moveX += f.x; frame.moveY += f.y; }
    if (cmd.getState("walkback").held)    { frame.moveX -= f.x; frame.moveY -= f.y; }
    if (cmd.getState("walkright").held)   { frame.moveX += r.x; frame.moveY += r.y; }
    if (cmd.getState("walkleft").held)    { frame.moveX -= r.x; frame.moveY -= r.y; }

    // The fixed-step simulation reads this frame before the multiplayer
    // packet is assembled. Peek here so physics and animation see the
    // command; engineTickNet consumes one scheduled tick afterward.
    float scheduledSide = 0.0f;
    float scheduledForward = 0.0f;
    bool scheduledJustStarted = false;
    const bool scheduledMove =
        peekScheduledTerminalMove(scheduledSide, scheduledForward, &scheduledJustStarted);
    if (scheduledMove) {
        frame.moveX = scheduledForward * f.x + scheduledSide * r.x;
        frame.moveY = scheduledForward * f.y + scheduledSide * r.y;
    }

    const bool keyboardMoving =
        cmd.getState("walkforward").held ||
        cmd.getState("walkback").held ||
        cmd.getState("walkleft").held ||
        cmd.getState("walkright").held;
    const bool keyboardJustPressed =
        cmd.getState("walkforward").pressed ||
        cmd.getState("walkback").pressed ||
        cmd.getState("walkleft").pressed ||
        cmd.getState("walkright").pressed;
    frame.movementPressed = scheduledMove || keyboardMoving;
    frame.movementJustPressed = scheduledJustStarted || keyboardJustPressed;

    frame.jump = cmd.isJumpHeld() || gTerminalInputOverride.jump;
    frame.jumpPressed = cmd.getState("jump").pressed || gTerminalInputOverride.jumpPressed;
    frame.dashPressed = cmd.isDashPressed() || gTerminalInputOverride.dashPressed;
    frame.reloadPressed = cmd.getState("reload").pressed || gTerminalInputOverride.reloadPressed;
    frame.groundReturnPressed = cmd.isGroundReturnPressed() || gTerminalInputOverride.groundReturnPressed;
    frame.downDashPressed = cmd.isDownDashPressed() || gTerminalInputOverride.downDashPressed;
    frame.freezeHeld = cmd.isFreezeHeld() || gTerminalInputOverride.freezeHeld;
    frame.freezePressed = cmd.getState("freeze").pressed || gTerminalInputOverride.freezePressed;
    frame.sprintHeld = cmd.getState("sprint").held;
    frame.crouchHeld = cmd.isCrouchHeld() || MimitaMelee::debugCrouchHeld() ||
        gTerminalInputOverride.crouchHeld;
    frame.interactHeld = InputRouter::keyDown(GLFW_KEY_F) ||
        cmd.getState("interact").held ||
        gTerminalInputOverride.interactHeld;
    bool scheduledInteractHeld = false;
    if (peekTerminalInteract(scheduledInteractHeld))
        frame.interactHeld = scheduledInteractHeld;

    if (gTerminalInputOverride.moveX != 0.0f || gTerminalInputOverride.moveY != 0.0f) {
        frame.moveX = gTerminalInputOverride.moveX;
        frame.moveY = gTerminalInputOverride.moveY;
        frame.movementPressed = true;
        frame.movementJustPressed = true;
    }

    frame.lookYaw = (gTerminalInputOverride.lookYaw != 0.0f) ? gTerminalInputOverride.lookYaw : cam.yaw;
    frame.lookPitch = (gTerminalInputOverride.lookPitch != 0.0f) ? gTerminalInputOverride.lookPitch : cam.pitch;

    // Ragdoll mode inputs
    frame.ragdollTogglePressed = InputRouter::keyDown(GLFW_KEY_G);
    frame.grabLeftHeld = InputRouter::keyDown(GLFW_KEY_A);
    frame.grabRightHeld = InputRouter::keyDown(GLFW_KEY_D);
    frame.extendLeftMouse = effectiveGameplayMouseButton(win, GLFW_MOUSE_BUTTON_LEFT);
    frame.extendRightMouse = effectiveGameplayMouseButton(win, GLFW_MOUSE_BUTTON_RIGHT);

    frame.fisterTogglePressed = InputRouter::keyDown(GLFW_KEY_F8);
    frame.fisterFistHeld = frame.extendLeftMouse;
    frame.fisterParryHeld = frame.extendRightMouse;
    frame.fisterGrabHeld = InputRouter::keyDown(GLFW_KEY_E);

    // Camera-relative axes for the authoritative input packet. moveX/moveY
    // remain the world-space movement consumed by local simulation.
    frame.wishForward = frame.moveX * f.x + frame.moveY * f.y;
    frame.wishSide = frame.moveX * r.x + frame.moveY * r.y;
    frame.camForward = cam.front;

    frame.primaryHeld = effectiveGameplayMouseButton(win, GLFW_MOUSE_BUTTON_LEFT);
    frame.secondaryHeld = effectiveGameplayMouseButton(win, GLFW_MOUSE_BUTTON_RIGHT);
    auto advanceHold = [](ScheduledGameplayHold& hold, const char* action,
                          bool& held) {
        if (ScenarioInput::active())
            return;
        held = hold.ticksRemaining > 0;
        if (!held)
            return;
        hold.appliedThisTick = true;
        nlohmann::json fields = {
            {"command", "agent.hold"}, {"action", action},
            {"duration_ticks", hold.totalTicks}, {"ticks_remaining", hold.ticksRemaining},
            {"request_id", hold.requestId}, {"held", true},
            {"primary_held", std::string(action) == "primary"},
            {"secondary_held", std::string(action) == "secondary"}
        };
        if (hold.ticksRemaining == hold.totalTicks) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Avatar, StructuredLevel::Important,
                "agent.hold.applied", hold.requestId.empty() ? "agent-hold" : hold.requestId,
                "fixed-tick gameplay input applied", 0, fields,
                __FILE__, __LINE__, __FUNCTION__);
        }
        --hold.ticksRemaining;
        if (hold.ticksRemaining == 0) {
            fields["ticks_remaining"] = 0;
            fields["held"] = false;
            fields["primary_held"] = false;
            fields["secondary_held"] = false;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Avatar, StructuredLevel::Important,
                "agent.hold.released", hold.requestId.empty() ? "agent-hold" : hold.requestId,
                "fixed-tick gameplay input released", 0, fields,
                __FILE__, __LINE__, __FUNCTION__);
        }
    };
    bool scheduledPrimary = false;
    bool scheduledSecondary = false;
    advanceHold(gTerminalPrimaryHold, "primary", scheduledPrimary);
    advanceHold(gTerminalSecondaryHold, "secondary", scheduledSecondary);
    frame.primaryHeld = frame.primaryHeld || scheduledPrimary;
    frame.secondaryHeld = frame.secondaryHeld || scheduledSecondary;
    frame.extendLeftMouse = frame.extendLeftMouse || scheduledPrimary;
    frame.extendRightMouse = frame.extendRightMouse || scheduledSecondary;
    frame.fisterFistHeld = frame.extendLeftMouse;
    frame.fisterParryHeld = frame.extendRightMouse;
    frame.shieldHeld = InputRouter::keyDown(GLFW_KEY_Q);
    frame.grabHeld = InputRouter::keyDown(GLFW_KEY_E);
    frame.slotHeldMask = 0;
    for (int slot = 0; slot <= 9; ++slot)
    {
        const int key = slot == 0 ? GLFW_KEY_0 : GLFW_KEY_0 + slot;
        if (InputRouter::keyDown(key))
            frame.slotHeldMask |= static_cast<uint16_t>(1u << slot);
    }

    // agent.action evidence: prove the requested jump/dash edge reached the
    // fixed-tick input frame, not merely that the command handler accepted it.
    if (gTerminalInputOverride.jumpPressed || gTerminalInputOverride.dashPressed) {
        nlohmann::json fields = {
            {"request_id", gTerminalInputOverrideRequestId},
            {"command", "agent.action"},
            {"jump_pressed", gTerminalInputOverride.jumpPressed},
            {"dash_pressed", gTerminalInputOverride.dashPressed}};
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Avatar, StructuredLevel::Important,
            "agent.action.applied",
            gTerminalInputOverrideRequestId.empty()
                ? "agent-command" : gTerminalInputOverrideRequestId,
            "terminal input override merged into fixed-tick input frame", 0, fields,
            __FILE__, __LINE__, __FUNCTION__);
    }

    // AI control replaces only gameplay intent. The resulting frame still goes
    // through the same physics, collision, weapon, and network paths as a
    // human's frame.
    if (PlayerAiController::active()) {
        frame = PlayerAiController::buildFrame(THE_PLAYER, cam, THE_WORLD);
    }

    consumeTerminalInputOverride();
    return frame;
}
