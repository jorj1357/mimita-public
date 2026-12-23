// 2026-11-29
/* purpose
* Distance-phased gait, plant/swing foot targets, the rigid-leg reach clamp,
* the two-axis hip solve, and the per-avatar render-root ground offset.
* Does NOT query the world (callers pass ground samples) and never writes the
* movement capsule or collision shapes.
*/
#include "animation-gait.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>

#include "animation-procedural.h"
#include "player.h"

namespace AnimGait {

namespace {

constexpr float kPi = 3.14159265358979323846f;

struct LegState {
    glm::vec3 plant{0.0f};
    bool hasPlant = false;
    bool wasPlanted = false;
    glm::vec3 idleAnchorHip{0.0f};
    bool idleAnchorValid = false;
    float pitchDeg = 0.0f;
    float rollDeg = 0.0f;
};

struct State {
    bool initialized = false;
    float distanceM = 0.0f;
    float phase = 0.0f;
    float rigGapM = 0.0f;
    float reachM = 0.0f;
    float rootOffsetZ = 0.0f;
    glm::vec3 lastHip{0.0f};
    bool hasLastHip = false;
    char avatar[64] = {0};
    LegState legs[2];
};

std::unordered_map<const Player*, State>& states()
{
    static std::unordered_map<const Player*, State> map;
    return map;
}

State& stateFor(const Player* player)
{
    auto& map = states();
    if (map.size() > 256)
        map.clear();
    return map[player];
}

float fraction(float value)
{
    return value - std::floor(value);
}

float smoothTo(float current, float target, float dt, float seconds)
{
    if (seconds <= 1e-4f)
        return target;
    const float alpha =
        1.0f - std::exp(-std::max(0.0f, dt) / seconds);
    return current + (target - current) * alpha;
}

glm::vec3 horizontalForward(const glm::vec3& forward)
{
    glm::vec3 flat(forward.x, forward.y, 0.0f);
    const float length = glm::length(flat);
    if (length < 1e-4f)
        return glm::vec3(0.0f);
    return flat / length;
}

glm::vec3 rightOf(const glm::vec3& forward)
{
    return glm::vec3(forward.y, -forward.x, 0.0f);
}

} // namespace

void observeGrounding(const Player& player, const char* avatar, float rigGapM,
                      float reachM)
{
    State& state = stateFor(&player);
    const char* name = avatar != nullptr ? avatar : "";
    if (std::strncmp(state.avatar, name, sizeof(state.avatar) - 1) != 0) {
        // New avatar on this slot: recalibrate the rest gap and leg length.
        const float distance = state.distanceM;
        const float phase = state.phase;
        state = State{};
        state.distanceM = distance;
        state.phase = phase;
        std::strncpy(state.avatar, name, sizeof(state.avatar) - 1);
    }
    if (!state.initialized) {
        if (!std::isfinite(rigGapM) || !std::isfinite(reachM))
            return;
        if (reachM < 0.2f)
            return;
        state.rigGapM = std::clamp(rigGapM, -0.35f, 0.6f);
        // The leg is rigid, so its length is fixed. Measure it once in the
        // neutral pose; a rotated AABB corner would over-report it later.
        state.reachM = reachM;
        state.initialized = true;
        state.rootOffsetZ = -state.rigGapM;
    }
}

Output update(const Player& player, const glm::vec3& forward,
              const glm::vec3& hip, const glm::vec3& leftFoot,
              const glm::vec3& rightFoot, float speedMps, float reachM,
              float groundZ, const ProceduralGaitConfig& config, float dt,
              float maxBehindM)
{
    State& state = stateFor(&player);
    Output out;

    // Use the rest-calibrated rigid length; a live AABB corner inflates it.
    const float reach = std::max(0.1f, state.reachM > 0.1f
                                          ? state.reachM : reachM);
    out.rigidReachM = reach;
    const float reachFraction =
        std::clamp(config.maxReachFraction, 0.35f, 0.80f);
    out.maxHorizontalReachM = reach * reachFraction;

    // A teleport, respawn, or scene jump must not keep a world-space plant from
    // the old location: it would report a hundred-metre lead and pull the leg
    // across the map. Reset the gait when the hip jumps farther than any real
    // single-tick movement.
    if (state.hasLastHip) {
        const float hipJump = glm::length(hip - state.lastHip);
        const float resetDistance = std::max(2.0f, reach * 2.0f);
        if (hipJump > resetDistance) {
            state.distanceM = 0.0f;
            state.phase = 0.0f;
            state.legs[0] = LegState{};
            state.legs[1] = LegState{};
        }
    }
    state.lastHip = hip;
    state.hasLastHip = true;

    // Exactly one foot in stance at a time while moving: a rigid 1-bone leg
    // can only hold one foot on the floor for a given hip height.
    out.plantFraction =
        std::clamp(1.0f - config.swingFraction, 0.35f, 0.5f);

    const float weight = std::clamp(config.weight, 0.0f, 1.0f);
    const bool gaitActive = config.enabled && weight > 0.0f;
    const bool moving = gaitActive &&
        speedMps > std::max(0.01f, config.minSpeedMps);
    out.moving = moving;

    const glm::vec3 flatForward = horizontalForward(forward);
    const glm::vec3 right = rightOf(flatForward);
    const glm::vec3 moveDirection = flatForward;

    // Grounded lead invariant. `leadM` is an absolute floor; the fraction
    // follows the measured leg length, and the reach clamp keeps the target
    // inside the rigid leg sphere. Crouch lowers the hip, so shrink the lead
    // rather than break the leg.
    const float crouchScale = player.crouching ? 0.70f : 1.0f;
    const float usefulReach = out.maxHorizontalReachM * 0.98f;
    const float minSweep = std::max(0.03f, reach * 0.04f);
    const float leadCeiling = std::max(0.0f, usefulReach - minSweep);
    float leadWanted = gaitActive
        ? std::clamp(std::max(config.leadM,
                              config.leadFraction * reach) * crouchScale,
                     0.0f, leadCeiling)
        : 0.0f;
    const float idleWanted = gaitActive
        ? std::clamp(std::max(config.leadM,
                              config.idleLeadFraction * reach) * crouchScale,
                     0.0f, leadCeiling)
        : 0.0f;

    // Moving stance band: start at lead + sweep, end at lead. The body never
    // passes the planted foot, so the forward-most foot stays ahead.
    const float requestedSweep =
        std::max(0.05f, config.strideLengthM * out.plantFraction);
    float maxSweep = std::max(0.0f, usefulReach - leadWanted);
    if (maxSweep < minSweep) {
        leadWanted = std::max(0.0f, usefulReach - minSweep);
        maxSweep = std::max(0.0f, usefulReach - leadWanted);
        out.leadClamped = true;
    }
    float sweep = std::min(requestedSweep, maxSweep);
    // Keep stride exactly equal to the stance sweep: the body advances one
    // sweep during contact, so the planted foot ends on the lead line.
    out.strideM = std::max(0.001f, sweep / out.plantFraction);
    sweep = out.strideM * out.plantFraction;
    out.requiredLeadM = moving ? leadWanted : idleWanted;

    if (moving) {
        state.distanceM += speedMps * std::max(0.0f, dt);
        state.phase = fraction(state.distanceM / out.strideM);
    } else {
        state.distanceM = 0.0f;
        state.phase = 0.0f;
    }
    out.phase = state.phase;

    const float liftHeight = std::max(0.0f, config.liftM);

    const glm::vec3 feet[2] = {leftFoot, rightFoot};
    float lateralOffsets[2] = {0.0f, 0.0f};
    for (int index = 0; index < 2; ++index)
        lateralOffsets[index] = glm::dot(feet[index] - hip, right);

    for (int index = 0; index < 2; ++index) {
        LegState& leg = state.legs[index];
        const glm::vec3 foot = feet[index];
        const bool footValid = glm::length(foot) > 1e-4f;
        FootTarget target;
        target.valid = true;
        const float offset = index == 1 ? 0.5f : 0.0f;
        const float legPhase = fraction(state.phase + offset);
        const bool planted = !moving || legPhase < out.plantFraction;
        target.planted = planted;

        const glm::vec3 footOffset = foot - hip;
        const float lateral = lateralOffsets[index];

        if (planted && moving) {
            leg.idleAnchorValid = false;
            if (!leg.wasPlanted || !leg.hasPlant) {
                // New plant: place it a full stance sweep ahead so it ends the
                // contact still on the lead line, never behind the hip.
                leg.plant = hip + moveDirection * (leadWanted + sweep) +
                    right * lateral;
                leg.hasPlant = true;
            }
            target.plant = leg.plant;
            target.target = leg.plant;
            target.slipM = glm::length(
                glm::vec2(foot.x - leg.plant.x, foot.y - leg.plant.y));
            target.behindM = -glm::dot(footOffset, flatForward);
        } else if (planted) {
            // Idle split stance: the lead foot is forward and the trail foot
            // is behind. A rigid leg can only ground two feet at the same
            // distance from the hip, so equalize the total horizontal distance
            // (forward + lateral) instead of only the forward offset.
            float idleSide = 0.0f;
            if (gaitActive) {
                const float d0 = std::sqrt(idleWanted * idleWanted +
                                           lateralOffsets[0] * lateralOffsets[0]);
                const float d1 = std::sqrt(idleWanted * idleWanted +
                                           lateralOffsets[1] * lateralOffsets[1]);
                const float commonD = std::max(d0, d1);
                const float forward = std::sqrt(std::max(
                    0.0f, commonD * commonD -
                              lateral * lateral));
                idleSide = index == 0 ? forward : -forward;
            }
            glm::vec3 desired = hip + right * lateral +
                flatForward * idleSide;
            if (gaitActive) {
                // Idle animation changes the sampled foot position slightly
                // every tick. Do not feed that motion back into the target:
                // keep the first reachable ground plant until the actor has
                // materially moved, then acquire a fresh stance.
                constexpr float kIdleReacquireDistanceM = 0.20f;
                const glm::vec2 hipDrift(hip.x - leg.idleAnchorHip.x,
                                         hip.y - leg.idleAnchorHip.y);
                if (!leg.idleAnchorValid ||
                    glm::length(hipDrift) > kIdleReacquireDistanceM) {
                    leg.plant = desired;
                    leg.idleAnchorHip = hip;
                    leg.idleAnchorValid = true;
                }
                desired = leg.plant;
                leg.hasPlant = true;
            } else {
                leg.hasPlant = false;
                leg.idleAnchorValid = false;
            }
            target.target = desired;
            target.plant = desired;
            target.behindM = -glm::dot(desired - hip, flatForward);
        } else {
            // Swing: interpolate from the previous plant to the next one.
            const float swingTime = std::clamp(
                (legPhase - out.plantFraction) /
                    std::max(0.01f, 1.0f - out.plantFraction),
                0.0f, 1.0f);
            const float ease = swingTime * swingTime *
                (3.0f - 2.0f * swingTime);
            const glm::vec3 from = leg.hasPlant
                ? leg.plant
                : (footValid ? foot : hip + right * lateral);
            const glm::vec3 to = hip +
                moveDirection * (leadWanted + sweep) + right * lateral;
            target.target = glm::mix(from, to, ease);
            target.plant = to;
            target.liftM = liftHeight * std::sin(kPi * swingTime);
            target.behindM = -glm::dot(target.target - hip, flatForward);
            if (swingTime >= 0.999f)
                leg.hasPlant = false;
        }

        target.plantAheadM = glm::dot(target.plant - hip, flatForward);
        // Config weight blends the gait policy against the neutral stance
        // (foot under its lateral offset, no lead, no lift).
        if (weight < 0.999f) {
            const glm::vec3 neutral = hip + right * lateral;
            target.target = glm::mix(neutral, target.target, weight);
            target.liftM *= weight;
        }
        leg.wasPlanted = planted;
        if (index == 0)
            out.left = target;
        else
            out.right = target;
    }

    // Moving only: a foot may not pass more than maxBehindM behind the hip.
    // The idle split stance is exempt because its trail foot is deliberately
    // behind by the same magnitude as the lead foot.
    if (moving && maxBehindM >= 0.0f) {
        FootTarget* legs[2] = {&out.left, &out.right};
        for (FootTarget* leg : legs) {
            if (!leg->valid)
                continue;
            const float behind = -glm::dot(leg->target - hip, flatForward);
            if (behind > maxBehindM) {
                leg->target += flatForward * (behind - maxBehindM);
                leg->behindM = -glm::dot(leg->target - hip, flatForward);
            }
        }
    }

    // Safety clamp: never leave the forward-most foot short of the lead line.
    // Prefer moving the unplanted foot; at idle both are planted, so move the
    // lead foot (there is no world-fixed plant while standing still).
    float leftLead = glm::dot(out.left.target - hip, flatForward);
    float rightLead = glm::dot(out.right.target - hip, flatForward);
    if (gaitActive &&
        std::max(leftLead, rightLead) + 1e-3f < out.requiredLeadM) {
        const bool pushLeft = (out.left.planted && !out.right.planted)
            ? false
            : (out.right.planted && !out.left.planted
                   ? true : leftLead >= rightLead);
        if (pushLeft) {
            out.left.target += flatForward * (out.requiredLeadM - leftLead);
            leftLead = out.requiredLeadM;
        } else {
            out.right.target += flatForward * (out.requiredLeadM - rightLead);
            rightLead = out.requiredLeadM;
        }
        out.leadClamped = true;
    }
    out.leftLeadM = leftLead;
    out.rightLeadM = rightLead;
    out.leadSatisfied = !gaitActive ||
        std::max(leftLead, rightLead) + 1e-3f >= out.requiredLeadM;

    // Body height: with a rigid leg the hip must sit at
    //   ground + sqrt(reach^2 - d^2)
    // for the planted foot's horizontal distance d, otherwise that foot is
    // either floating or pushed through the floor. With two planted feet at
    // different distances, the larger distance needs the lower hip, so take
    // the minimum reachable height.
    if (state.initialized) {
        float needed = reach * 0.995f;
        bool anyPlanted = false;
        for (int index = 0; index < 2; ++index) {
            const FootTarget& target = index == 0 ? out.left : out.right;
            if (!target.valid || !target.planted)
                continue;
            const float dx = target.target.x - hip.x;
            const float dy = target.target.y - hip.y;
            const float distance = std::sqrt(dx * dx + dy * dy);
            const float height = std::sqrt(std::max(
                0.0f, reach * reach - distance * distance));
            if (!anyPlanted) {
                needed = height;
            } else if (gaitActive) {
                // Equal-distance idle stance: keep the lead foot grounded.
                needed = std::min(needed, height);
            } else {
                // Gait disabled: preserve the old neutral-stance behavior.
                needed = std::max(needed, height);
            }
            anyPlanted = true;
        }
        const float desiredHipZ = groundZ + needed;
        const float baseHipZ = hip.z - state.rootOffsetZ;
        const float wanted = std::clamp(
            desiredHipZ - baseHipZ, -0.6f, 0.6f);
        state.rootOffsetZ = smoothTo(state.rootOffsetZ, wanted, dt, 0.10f);
    }
    out.rootOffsetM = state.rootOffsetZ;
    return out;
}

glm::quat solveHipCorrection(const Player& player, int legIndex,
                             const glm::vec3& hip, const glm::vec3& foot,
                             const glm::vec3& target, const glm::vec3& forward,
                             float rigidReachM, float maxHipAngleDeg,
                             float responseSeconds, float dt, float& appliedDeg,
                             float& residualM)
{
    appliedDeg = 0.0f;
    residualM = glm::length(target - foot);
    glm::vec3 v = foot - hip;
    glm::vec3 desired = target - hip;
    const float measured = glm::length(v);
    const float reach = rigidReachM > 0.1f ? rigidReachM : measured;
    if (!std::isfinite(reach) || reach < 0.05f)
        return glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    if (!std::isfinite(glm::length(desired)) || glm::length(desired) < 1e-4f)
        return glm::quat(1.0f, 0.0f, 0.0f, 0.0f);

    const glm::vec3 flatForward = horizontalForward(forward);
    if (glm::length(flatForward) < 0.5f)
        return glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    const glm::vec3 right = rightOf(flatForward);
    const glm::vec3 up(0.0f, 0.0f, 1.0f);

    // The leg is rigid: the foot can only live on the sphere of radius reach.
    const glm::vec3 clamped =
        glm::normalize(desired) * std::min(glm::length(desired), reach * 0.999f);
    residualM = glm::max(0.0f, glm::length(desired) - reach);

    // Two-axis analytic Jacobian: pitch about the lateral axis, roll about the
    // body forward axis. Two Newton steps land within a millimetre.
    float pitch = 0.0f;
    float roll = 0.0f;
    for (int iteration = 0; iteration < 2; ++iteration) {
        const glm::quat q = glm::normalize(
            glm::angleAxis(pitch, right) * glm::angleAxis(roll, flatForward));
        const glm::vec3 current = q * v;
        const glm::vec3 delta = clamped - current;
        const glm::vec3 dpitch = glm::cross(right, current);
        const glm::vec3 droll = glm::cross(flatForward, current);
        const float j00 = glm::dot(dpitch, flatForward);
        const float j01 = glm::dot(droll, flatForward);
        const float j10 = glm::dot(dpitch, up);
        const float j11 = glm::dot(droll, up);
        const float det = j00 * j11 - j01 * j10;
        if (std::fabs(det) < 1e-6f)
            break;
        const float b0 = glm::dot(delta, flatForward);
        const float b1 = glm::dot(delta, up);
        pitch += (j11 * b0 - j01 * b1) / det;
        roll += (-j10 * b0 + j00 * b1) / det;
    }

    State& state = stateFor(&player);
    LegState& leg = state.legs[std::clamp(legIndex, 0, 1)];
    const float maxRad = std::max(0.0f, maxHipAngleDeg) * kPi / 180.0f;
    pitch = std::clamp(pitch, -maxRad, maxRad);
    roll = std::clamp(roll, -maxRad, maxRad);

    leg.pitchDeg = smoothTo(leg.pitchDeg, pitch * 180.0f / kPi, dt,
                            std::max(0.0f, responseSeconds));
    leg.rollDeg = smoothTo(leg.rollDeg, roll * 180.0f / kPi, dt,
                           std::max(0.0f, responseSeconds));
    leg.pitchDeg = std::clamp(leg.pitchDeg, -maxHipAngleDeg, maxHipAngleDeg);
    leg.rollDeg = std::clamp(leg.rollDeg, -maxHipAngleDeg, maxHipAngleDeg);

    const glm::quat correction = glm::normalize(
        glm::angleAxis(glm::radians(leg.pitchDeg), right) *
        glm::angleAxis(glm::radians(leg.rollDeg), flatForward));
    if (!std::isfinite(correction.w) || !std::isfinite(correction.x) ||
        !std::isfinite(correction.y) || !std::isfinite(correction.z))
        return glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    appliedDeg = std::fabs(leg.pitchDeg) + std::fabs(leg.rollDeg);
    return correction;
}

float renderRootOffsetZ(const Player& player)
{
    auto it = states().find(&player);
    if (it == states().end() || !it->second.initialized)
        return 0.0f;
    return it->second.rootOffsetZ;
}

bool groundingReady(const Player& player)
{
    auto it = states().find(&player);
    return it != states().end() && it->second.initialized;
}

float rigRestGapM(const Player& player)
{
    auto it = states().find(&player);
    if (it == states().end() || !it->second.initialized)
        return 0.0f;
    return it->second.rigGapM;
}

void setScriptRenderRootOffset(Player& player, float offsetZ)
{
    State& state = stateFor(&player);
    state.initialized = true;
    state.rootOffsetZ = std::clamp(offsetZ, -1.2f, 0.5f);
}

void forget(const Player* player)
{
    if (player != nullptr)
        states().erase(player);
}

void clear()
{
    states().clear();
}

} // namespace AnimGait
