// 2026-12-28
/* purpose
 * Implements deterministic NPC practice strafe policies, aim error and attack
 * cadence validation for the multiplayer Luau Aim Trainer. See header.
 */
#include "npc/npc-aim-policy.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace MimitaNpc {

namespace {

bool finite(float value) { return std::isfinite(value); }

std::uint64_t mixHash(std::uint64_t x)
{
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

float signedUnitHash(std::uint32_t actorId, std::uint32_t tick,
                     std::uint64_t decisionSerial, std::uint64_t salt)
{
    const std::uint64_t h =
        mixHash((static_cast<std::uint64_t>(actorId) << 32) ^ tick ^
                mixHash(decisionSerial + salt * 0x100000001b3ULL));
    const double unit = (h >> 11) * (1.0 / 9007199254740992.0);
    return static_cast<float>(unit * 2.0 - 1.0);
}

int signOf(float value, int fallback)
{
    if (value > 0.001f) return 1;
    if (value < -0.001f) return -1;
    return fallback;
}

} // namespace

bool parseStrafeKind(const std::string& name, StrafeKind* out)
{
    if (!out) return false;
    if (name == "left_right" || name == "leftright" || name == "left/right")
    {
        *out = StrafeKind::LeftRight;
        return true;
    }
    if (name == "mirror")
    {
        *out = StrafeKind::Mirror;
        return true;
    }
    if (name == "anti_mirror" || name == "antimirror" ||
        name == "anti-mirror" || name == "anti")
    {
        *out = StrafeKind::AntiMirror;
        return true;
    }
    return false;
}

const char* strafeKindName(StrafeKind kind)
{
    switch (kind)
    {
    case StrafeKind::LeftRight: return "left_right";
    case StrafeKind::Mirror: return "mirror";
    case StrafeKind::AntiMirror: return "anti_mirror";
    }
    return "left_right";
}

static bool validateStrings(const std::vector<std::string>& values,
                            const char* label, std::string* error)
{
    if (values.size() > 16)
    {
        if (error) *error = std::string(label) + " allows at most 16 entries";
        return false;
    }
    for (const std::string& value : values)
    {
        if (value.empty() || value.size() > 64)
        {
            if (error) *error = std::string(label) + " entries must be 1..64 chars";
            return false;
        }
    }
    return true;
}

bool validateTuning(const AimTuning& tuning, std::string* error)
{
    if (!finite(tuning.aimErrorDeg) || tuning.aimErrorDeg < 0.0f ||
        tuning.aimErrorDeg > 45.0f)
    {
        if (error) *error = "aim_error_deg must be in [0, 45]";
        return false;
    }
    if (!finite(tuning.attackRateHz) || tuning.attackRateHz < 0.0f ||
        tuning.attackRateHz > 30.0f)
    {
        if (error) *error = "attack_rate_hz must be in [0, 30]";
        return false;
    }
    if (!finite(tuning.health) || tuning.health < 1.0f ||
        tuning.health > 10000.0f)
    {
        if (error) *error = "health must be in [1, 10000]";
        return false;
    }
    if (tuning.movementProfile.empty() || tuning.movementProfile.size() > 64)
    {
        if (error) *error = "movement_profile must be 1..64 chars";
        return false;
    }
    if (!validateStrings(tuning.allowedLoadout, "allowed_loadout", error))
        return false;
    if (!validateStrings(tuning.allowedTools, "allowed_tools", error))
        return false;
    return true;
}

bool validatePolicy(const StrafePolicyConfig& config, std::string* error)
{
    switch (config.kind)
    {
    case StrafeKind::LeftRight:
    case StrafeKind::Mirror:
    case StrafeKind::AntiMirror:
        break;
    default:
        if (error) *error = "unknown strafe policy kind";
        return false;
    }
    if (config.intervalTicks < 1 || config.intervalTicks > 3600)
    {
        if (error) *error = "interval_ticks must be in [1, 3600]";
        return false;
    }
    if (config.reactionTicks < 0 || config.reactionTicks > 240)
    {
        if (error) *error = "reaction_ticks must be in [0, 240]";
        return false;
    }
    if (!finite(config.speedScale) || config.speedScale < 0.0f ||
        config.speedScale > 2.0f)
    {
        if (error) *error = "speed_scale must be in [0, 2]";
        return false;
    }
    return true;
}

bool AimPolicySystem::configureTuning(std::uint32_t actorId,
                                       const AimTuning& tuning,
                                       std::string* error)
{
    if (actorId == 0)
    {
        if (error) *error = "actor id required";
        return false;
    }
    if (!validateTuning(tuning, error))
        return false;
    m_actors[actorId].tuning = tuning;
    return true;
}

bool AimPolicySystem::configurePolicy(std::uint32_t actorId,
                                      const StrafePolicyConfig& config,
                                      std::string* error)
{
    if (actorId == 0)
    {
        if (error) *error = "actor id required";
        return false;
    }
    if (!validatePolicy(config, error))
        return false;
    ActorState& state = m_actors[actorId];
    state.policy = config;
    state.lateralHistory.clear();
    state.lastStrafeSign = 1;
    state.lastMirrorSign = 0;
    return true;
}

bool AimPolicySystem::removeActor(std::uint32_t actorId)
{
    return m_actors.erase(actorId) > 0;
}

void AimPolicySystem::clear() { m_actors.clear(); }

bool AimPolicySystem::tuning(std::uint32_t actorId, AimTuning* out) const
{
    auto it = m_actors.find(actorId);
    if (it == m_actors.end()) return false;
    if (out) *out = it->second.tuning;
    return true;
}

bool AimPolicySystem::policy(std::uint32_t actorId,
                             StrafePolicyConfig* out) const
{
    auto it = m_actors.find(actorId);
    if (it == m_actors.end()) return false;
    if (out) *out = it->second.policy;
    return true;
}

bool AimPolicySystem::hasActor(std::uint32_t actorId) const
{
    return m_actors.find(actorId) != m_actors.end();
}

PolicyOutput AimPolicySystem::tick(const PolicyObservation& obs)
{
    PolicyOutput out;
    if (obs.actorId == 0)
        return out;
    ActorState& state = m_actors[obs.actorId];
    const StrafePolicyConfig& policy = state.policy;
    const AimTuning& tuning = state.tuning;
    out.tick = obs.tick;
    out.intervalTicks = std::max(1, policy.intervalTicks);
    out.reactionTicks = std::max(0, policy.reactionTicks);
    out.kind = strafeKindName(policy.kind);
    out.attacksEnabled = tuning.attacksEnabled && tuning.attackRateHz > 0.0f;
    out.decisionId = ++state.decisionSerial;

    const float dx = obs.playerX - obs.npcX;
    const float dy = obs.playerY - obs.npcY;
    const float planar = std::sqrt(dx * dx + dy * dy);
    float dirX = 1.0f;
    float dirY = 0.0f;
    if (planar > 0.0005f)
    {
        dirX = dx / planar;
        dirY = dy / planar;
    }
    // Lateral axis perpendicular to the NPC->player line in the XY plane.
    const float lateralX = -dirY;
    const float lateralY = dirX;
    if (obs.npcAlive && obs.playerAlive)
    {
        out.desiredYawDeg =
            std::atan2(dirY, dirX) * 57.29577951308232f;
        const float projectedVelocity =
            obs.playerVx * lateralX + obs.playerVy * lateralY;
        if (state.lateralHistory.empty() ||
            state.lateralHistory.back().first < obs.tick)
        {
            state.lateralHistory.emplace_back(obs.tick, projectedVelocity);
        }
        const std::uint32_t oldestKeep =
            obs.tick > 240 ? obs.tick - 240 : 0;
        while (!state.lateralHistory.empty() &&
               state.lateralHistory.front().first < oldestKeep)
            state.lateralHistory.pop_front();

        int strafeSign = 0;
        if (policy.kind == StrafeKind::LeftRight)
        {
            const std::uint32_t interval =
                static_cast<std::uint32_t>(out.intervalTicks);
            strafeSign = ((obs.tick / interval) % 2u == 0u) ? 1 : -1;
            state.lastStrafeSign = strafeSign;
        }
        else
        {
            const std::uint32_t delayedTick =
                obs.tick > static_cast<std::uint32_t>(policy.reactionTicks)
                    ? obs.tick - static_cast<std::uint32_t>(policy.reactionTicks)
                    : 0;
            float delayedVelocity = 0.0f;
            for (auto it = state.lateralHistory.rbegin();
                 it != state.lateralHistory.rend(); ++it)
            {
                if (it->first <= delayedTick)
                {
                    delayedVelocity = it->second;
                    break;
                }
            }
            const int mirrorSign = signOf(delayedVelocity, 0);
            if (mirrorSign != 0) state.lastMirrorSign = mirrorSign;
            strafeSign = policy.kind == StrafeKind::Mirror
                             ? mirrorSign
                             : -mirrorSign;
        }
        out.strafeSign = strafeSign;
        out.moveX = lateralX * static_cast<float>(strafeSign) * policy.speedScale;
        out.moveY = lateralY * static_cast<float>(strafeSign) * policy.speedScale;
        // Normalize bound to [-1, 1] for shared movement input.
        const float len = std::sqrt(out.moveX * out.moveX + out.moveY * out.moveY);
        if (len > 1.0f && len > 0.0001f)
        {
            out.moveX /= len;
            out.moveY /= len;
        }
    }

    if (out.attacksEnabled)
    {
        const int attackInterval = std::max(
            1, static_cast<int>(std::lround(60.0 / tuning.attackRateHz)));
        out.intervalTicks = attackInterval;
        out.attackWindow = obs.tick > 0 &&
                           (obs.tick % static_cast<std::uint32_t>(attackInterval)) == 0;
    }
    else
    {
        out.attackWindow = false;
    }
    if (tuning.aimErrorDeg > 0.0f)
    {
        out.aimErrorYawDeg =
            signedUnitHash(obs.actorId, obs.tick, state.decisionSerial, 1) *
            tuning.aimErrorDeg;
        out.aimErrorPitchDeg =
            signedUnitHash(obs.actorId, obs.tick, state.decisionSerial, 2) *
            tuning.aimErrorDeg * 0.5f;
    }
    return out;
}

} // namespace MimitaNpc
