// End-to-end Whiskers policy pipeline:
// MiMITA state -> observation encoder -> native inference -> action decoder.
#pragma once

#include "ai/model-runtime.h"
#include "ai/whiskers-actions.h"
#include "ai/whiskers-observation.h"

#include <string>
#include <vector>

// Plain MiMITA VehicleInput-shaped command produced by a decoded action.
struct WhiskersVehicleCommand {
    float throttle = 0.0f; // 0..1
    float brake = 0.0f;    // 0..1
    float steer = 0.0f;
    float pitch = 0.0f;
    float yaw = 0.0f;
    float roll = 0.0f;
    float boost = 0.0f;    // 0..1
    float handbrake = 0.0f;
    bool jumpHeld = false;
    bool jumpPressed = false; // edge: true only on the tick jump becomes held
    bool powerslide = false;
};

struct WhiskersPolicyResult {
    bool ok = false;
    int actionIndex = -1;
    WhiskersControls controls;
    WhiskersVehicleCommand command;
    std::vector<float> logits;
    std::string error;
};

// Runs one decision using the already-loaded shared model handle.
// previousJumpHeld tracks the prior output's jump level so jumpPressed is an edge.
WhiskersPolicyResult runWhiskersPolicy(ModelRuntime& runtime, uint64_t modelHandle,
                                       const MiMitaWhiskersState& state,
                                       bool previousJumpHeld = false);

// Converts a decoded action row into MiMITA control channels. Action throttle
// -1 maps to brake, +1 to throttle; jump is an edge vs previousJumpHeld.
WhiskersVehicleCommand whiskersActionToCommand(const WhiskersControls& controls,
                                               bool previousJumpHeld);
