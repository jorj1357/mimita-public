// 07 21 2026, 16 30
/* purpose
* Defines the current local input state consumed by physics and simulation.
* Carries camera-relative movement, held controls, and edge-triggered gameplay actions.
* Keeps hardware polling output separate from movement formulas and Player state.
* Does NOT poll GLFW, send network packets, run physics, or own key bindings.
* Does NOT store UI focus, replay history, presentation flags, or authority decisions.
* Does NOT duplicate movement command serialization or shared movement state.
*/

#pragma once
#include <glm/glm.hpp>

struct InputState {
    glm::vec2 wishMoveXY{0};
    bool jumpHeld = false;
    bool jumpPressed = false;
    bool dashPressed = false;
    bool movementPressed = false;
    bool movementJustPressed = false;
    bool groundReturnPressed = false;
    bool downDashPressed = false;
    bool freezeHeld = false;
    bool freezePressed = false;
    // Mode-owned sprint input (LeftAlt by default; dash remains LeftShift).
    bool sprintHeld = false;
    // Melee: Left Ctrl held — crouch on the ground, faster descent in the air.
    bool crouchHeld = false;
    bool reviveHeld = false;
    bool interactHeld = false;
    float movementHeldDuration = 0.0f;
    glm::vec3 camForward{0,0,1};

    // Ragdoll mode inputs
    bool ragdollTogglePressed = false;
    bool grabLeftHeld = false;
    bool grabRightHeld = false;
    bool extendLeftMouse = false;
    bool extendRightMouse = false;
    // Normalized secondary/aim action (held + press edge), independent of the
    // physical mouse binding. Published to the authoritative input packet.
    bool secondaryHeld = false;
    bool secondaryPressed = false;

    bool fisterTogglePressed = false;
    bool fisterFistHeld = false;
    bool fisterFistPressed = false;
    bool fisterParryHeld = false;
    bool fisterGrabHeld = false;
};
