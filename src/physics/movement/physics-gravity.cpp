// 07 21 2026, 10 54
/* purpose
* Adapts current Player gravity to the shared Stage 2A gravity helper.
* Preserves local vertical acceleration, dt clamp, fall clamp, and diagnostics.
* Keeps Player-specific logging outside the neutral shared movement kernel.
* Does NOT handle collision, grounding, jump, dash, freeze, walking, or friction.
* Does NOT decide network authority or mutate packet/server state.
* Does NOT launch or own any runtime test harness.
*/

#include "entities/avatar-rig.h"
#include "physics/movement/movement-legacy-tuning.h"
#include "physics/physics-config.h"
#include "../../config.h"
#include <cstdio>
#include <algorithm>

#include "physics/movement/movement-step.h"
#include "entities/player.h"
#include "debug/debug-log.h"

// =====================================================
// DEBUG
// =====================================================

#define GRAV_LOG(...) Debug::logThrottled(Debug::Category::Physics, "gravity", DebugConfig::PRINT_INTERVAL, __VA_ARGS__)

// =====================================================
// GRAVITY
// =====================================================

void doGravity(
    Player& p,
    float dt
) {
    // Safety clamp dt so gravity never explodes
    float safeDt = std::min(dt, 0.033f);

    float beforeVelZ = p.vel.z;

    // Per-avatar movement capability (see docs/specs/animations/animations.md).
    // First slice: a flyer/hover actor is weightless with a damped vertical
    // command; gravity_scale 0 removes gravity. Default actors are unchanged.
    if (p.avatarRig().movement.hover) {
        const float damp = std::min(1.0f, 6.0f * safeDt);
        p.vel.z *= (1.0f - damp);
        p.vel.z = std::clamp(p.vel.z,
                             -p.avatarRig().movement.altitudeChange,
                              p.avatarRig().movement.altitudeChange);
        return;
    }

    const float gravity = PHYS.gravity * p.avatarRig().movement.gravityScale;
    p.vel.z = movementApplyGravityZ(p.vel.z, gravity, MAX_FALL_SPEED, safeDt);

    if (p.vel.z <= -MAX_FALL_SPEED && beforeVelZ + PHYS.gravity * safeDt < -MAX_FALL_SPEED) {
        GRAV_LOG(
            "[GRAVITY] Clamp fall speed -> %.3f\n",
            p.vel.z
        );
    }

    // Debug output (only when meaningful)
    if (beforeVelZ != p.vel.z) {
        GRAV_LOG(
            "[GRAVITY] vel.z %.3f -> %.3f | g=%.2f dt=%.4f\n",
            beforeVelZ,
            p.vel.z,
            PHYS.gravity,
            safeDt
        );
    }
}
