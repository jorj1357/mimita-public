// End-to-end Whiskers policy pipeline implementation.
#include "ai/whiskers-policy.h"

#include <algorithm>

WhiskersVehicleCommand whiskersActionToCommand(const WhiskersControls& controls,
                                               bool previousJumpHeld)
{
    WhiskersVehicleCommand cmd;
    const float throttle = std::clamp(controls.throttle, -1.0f, 1.0f);
    cmd.throttle = std::max(0.0f, throttle);
    cmd.brake = std::max(0.0f, -throttle);
    // RLBot/RocketSim action signs for steering/attitude are opposite MiMITA
    // VehicleInput (RocketSim steer -1 maps to MiMITA right/steer +1).
    cmd.steer = -std::clamp(controls.steer, -1.0f, 1.0f);
    cmd.pitch = -std::clamp(controls.pitch, -1.0f, 1.0f);
    cmd.yaw = -std::clamp(controls.yaw, -1.0f, 1.0f);
    cmd.roll = -std::clamp(controls.roll, -1.0f, 1.0f);
    cmd.boost = controls.boost ? 1.0f : 0.0f;
    cmd.handbrake = controls.handbrake ? 1.0f : 0.0f;
    cmd.jumpHeld = controls.jump;
    cmd.jumpPressed = controls.jump && !previousJumpHeld;
    cmd.powerslide = controls.handbrake;
    return cmd;
}

WhiskersPolicyResult runWhiskersPolicy(ModelRuntime& runtime, uint64_t modelHandle,
                                       const MiMitaWhiskersState& state,
                                       bool previousJumpHeld)
{
    WhiskersPolicyResult result;
    const WhiskersCanonicalState canonical = whiskersCanonicalFromMimita(state);
    float observation[kWhiskersObservationDim];
    if (!encodeWhiskersObservation(canonical, observation)) {
        result.error = "invalid agent slot for Whiskers observation";
        return result;
    }
    std::string error;
    if (!runtime.infer(modelHandle, observation, 1, &result.logits, &error)) {
        result.error = "inference failed: " + error;
        result.logits.clear();
        return result;
    }
    const int count = static_cast<int>(result.logits.size());
    if (count <= 0) {
        result.error = "inference returned no logits";
        return result;
    }
    result.actionIndex = argmaxWhiskersLogits(result.logits.data(), count);
    result.controls = decodeWhiskersAction(result.actionIndex);
    result.command = whiskersActionToCommand(result.controls, previousJumpHeld);
    result.ok = true;
    return result;
}
