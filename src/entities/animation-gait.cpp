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

namespace AnimGait {

namespace {

constexpr float kPi = 3.14159265358979323846f;

struct LegState {
    glm::vec3 plant{0.0f};
    bool hasPlant = false;
    bool wasPlanted = false;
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
              float groundZ, const ProceduralGaitConfig& config, float dt)
{
    State& state = stateFor(&player);
    Output out;
    out.strideM = std::max(0.2f, config.strideLengthM);
    // Exactly one foot in stance at a time: a rigid 1-bone leg can only hold
    // one foot on the floor for a given hip height.
    out.plantFraction =
        std::clamp(1.0f - config.swingFraction, 0.35f, 0.5f);
    // Use the rest-calibrated rigid length; a live AABB corner inflates it.
    const float reach = std::max(0.1f, state.reachM > 0.1f
                                          ? state.reachM : reachM);
    out.rigidReachM = reach;

    // A rigid leg can place the foot anywhere on its sphere; half the reach is
    // the useful forward stride before the body has to crawl.
    out.maxHorizontalReachM = reach * 0.5f;

    // Shorten the cycle distance so one plant never carries a foot behind the
    // hip. Distance phasing is what makes stride follow speed.
    if (out.maxHorizontalReachM > 0.01f && out.plantFraction > 0.05f) {
        const float strideLimit =
            out.maxHorizontalReachM * 0.98f / out.plantFraction;
        out.strideM = std::min(out.strideM, std::max(0.2f, strideLimit));
    }

    const bool moving = config.enabled &&
        speedMps > std::max(0.01f, config.minSpeedMps);
    out.moving = moving;

    const glm::vec3 flatForward = horizontalForward(forward);
    const glm::vec3 right = rightOf(flatForward);
    const glm::vec3 moveDirection = flatForward;

    if (moving) {
        state.distanceM += speedMps * std::max(0.0f, dt);
        state.phase = fraction(state.distanceM / out.strideM);
    } else {
        state.distanceM = 0.0f;
        state.phase = 0.0f;
    }
    out.phase = state.phase;

    // Move direction is the body forward for normal locomotion; the target is
    // still measured against the body forward for the no-behind report.
    const float plantAhead = std::max(
        std::max(0.0f, config.leadM), out.strideM * out.plantFraction) + 0.04f;
    const float liftHeight = std::max(0.0f, config.liftM);

    const glm::vec3 feet[2] = {leftFoot, rightFoot};
    for (int index = 0; index < 2; ++index) {
        LegState& leg = state.legs[index];
        const glm::vec3 foot = feet[index];
        FootTarget target;
        target.valid = true;
        const float offset = index == 1 ? 0.5f : 0.0f;
        const float legPhase = fraction(state.phase + offset);
        const bool planted = !moving || legPhase < out.plantFraction;
        target.planted = planted;

        const glm::vec3 footOffset = foot - hip;
        const float lateral = glm::dot(footOffset, right);

        if (planted && moving) {
            if (!leg.wasPlanted || !leg.hasPlant) {
                // New plant: place it a full plant-sweep ahead so it ends the
                // contact even with the hip instead of behind it.
                leg.plant = hip + moveDirection * plantAhead + right * lateral;
                leg.hasPlant = true;
            }
            target.plant = leg.plant;
            target.target = leg.plant;
            target.slipM = glm::length(
                glm::vec2(foot.x - leg.plant.x, foot.y - leg.plant.y));
            target.behindM = -glm::dot(footOffset, flatForward);
        } else if (planted) {
            // Standing: keep the foot under its current lateral offset and let
            // the solve drop it to the ground.
            target.target = hip + right * lateral;
            target.plant = foot;
            target.behindM = -glm::dot(footOffset, flatForward);
            leg.hasPlant = false;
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
                : hip + right * lateral;
            const glm::vec3 to =
                hip + moveDirection * plantAhead + right * lateral;
            target.target = glm::mix(from, to, ease);
            target.plant = to;
            target.liftM =
                liftHeight * std::sin(kPi * swingTime);
            target.behindM = -glm::dot(target.target - hip, flatForward);
            if (swingTime >= 0.999f)
                leg.hasPlant = false;
        }

        target.plantAheadM = glm::dot(target.plant - hip, flatForward);
        // Config weight blends the gait policy against the neutral stance
        // (foot under its lateral offset, no lead, no lift).
        const float weight = std::clamp(config.weight, 0.0f, 1.0f);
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

    // Body height: with a rigid leg the hip must sit at
    //   ground + sqrt(reach^2 - d^2)
    // for the planted foot's horizontal distance d, otherwise that foot is
    // either floating or pushed through the floor. Moving that height is the
    // gait bob; it replaces any per-part leg translation (the tether stays
    // untouched).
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
            needed = anyPlanted ? std::max(needed, height) : height;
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
