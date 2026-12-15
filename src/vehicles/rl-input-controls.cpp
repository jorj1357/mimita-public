#include "vehicles/rl-input-controls.h"

#include "vehicles/vehicle-types.h"

#include <algorithm>

rl_physics::Controls toSimulationControls(const VehicleInput& input)
{
    rl_physics::Controls controls;
    // MiMITA input semantics (from readLocalInput and vehicle_input):
    // +throttle drives forward, +steer turns right, +pitch points the nose
    // down (W), +yaw turns right and +roll rolls right (top toward screen
    // right). RocketGPU/RocketSim CarControls use the RLBot convention where
    // positive steer/yaw/roll go left and positive pitch points the nose up.
    // Convert once at the MiMITA -> canonical backend boundary.
    controls.throttle = std::clamp(input.throttle - input.brake, -1.0f, 1.0f);
    controls.steer = -std::clamp(input.steer, -1.0f, 1.0f);
    controls.pitch = -std::clamp(input.pitch, -1.0f, 1.0f);
    controls.yaw = -std::clamp(input.yaw, -1.0f, 1.0f);
    controls.roll = -std::clamp(input.roll, -1.0f, 1.0f);
    controls.jump = input.jumpHeld;
    controls.boost = input.boost > 0.5f;
    controls.handbrake = input.powerslide || input.handbrake > 0.5f;
    return controls;
}
