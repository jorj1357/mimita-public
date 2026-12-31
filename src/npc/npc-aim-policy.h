// 2026-12-28
/* purpose
 * Pure, validated server-side NPC practice tuning and strafe-policy helper
 * for the multiplayer Luau Aim Trainer (left/right, mirror, anti-mirror).
 * Owns policy state, reaction-delayed movement direction and deterministic
 * bounded aim-error/cadence decisions. Does NOT own physics, collision, tool
 * or damage execution; callers apply the returned movement/action through the
 * shared NPC and tool owners.
 */
#pragma once

#include <cstdint>
#include <deque>
#include <string>
#include <unordered_map>
#include <vector>

namespace MimitaNpc {

enum class StrafeKind
{
    LeftRight,
    Mirror,
    AntiMirror,
};

struct AimTuning
{
    float aimErrorDeg = 2.0f;
    float attackRateHz = 1.0f;
    bool attacksEnabled = true;
    float health = 100.0f;
    std::string movementProfile = "strafe";
    std::vector<std::string> allowedLoadout;
    std::vector<std::string> allowedTools;
};

struct StrafePolicyConfig
{
    StrafeKind kind = StrafeKind::LeftRight;
    int intervalTicks = 60;
    int reactionTicks = 6;
    float speedScale = 1.0f;
};

struct PolicyObservation
{
    std::uint32_t actorId = 0;
    std::uint32_t tick = 0;
    float npcX = 0.0f;
    float npcY = 0.0f;
    float npcZ = 0.0f;
    float playerX = 0.0f;
    float playerY = 0.0f;
    float playerZ = 0.0f;
    float playerVx = 0.0f;
    float playerVy = 0.0f;
    float playerVz = 0.0f;
    float npcYawDeg = 0.0f;
    bool npcAlive = true;
    bool playerAlive = true;
};

struct PolicyOutput
{
    float moveX = 0.0f;
    float moveY = 0.0f;
    int strafeSign = 0;
    float desiredYawDeg = 0.0f;
    float aimErrorYawDeg = 0.0f;
    float aimErrorPitchDeg = 0.0f;
    bool attackWindow = false;
    bool attacksEnabled = false;
    int intervalTicks = 60;
    int reactionTicks = 6;
    const char* kind = "left_right";
    std::uint64_t decisionId = 0;
    std::uint32_t tick = 0;
};

bool parseStrafeKind(const std::string& name, StrafeKind* out);
const char* strafeKindName(StrafeKind kind);
bool validateTuning(const AimTuning& tuning, std::string* error = nullptr);
bool validatePolicy(const StrafePolicyConfig& config,
                    std::string* error = nullptr);

class AimPolicySystem
{
public:
    bool configureTuning(std::uint32_t actorId, const AimTuning& tuning,
                         std::string* error = nullptr);
    bool configurePolicy(std::uint32_t actorId,
                         const StrafePolicyConfig& config,
                         std::string* error = nullptr);
    bool removeActor(std::uint32_t actorId);
    void clear();
    bool tuning(std::uint32_t actorId, AimTuning* out) const;
    bool policy(std::uint32_t actorId, StrafePolicyConfig* out) const;
    bool hasActor(std::uint32_t actorId) const;

    // Called once per server tick (or on the creation's fixed policy step).
    // Returns the normalized movement/aim/cadence decision for this tick.
    PolicyOutput tick(const PolicyObservation& observation);

private:
    struct ActorState
    {
        AimTuning tuning;
        StrafePolicyConfig policy;
        std::deque<std::pair<std::uint32_t, float>> lateralHistory;
        int lastStrafeSign = 1;
        int lastMirrorSign = 0;
        std::uint64_t decisionSerial = 0;
    };
    mutable std::unordered_map<std::uint32_t, ActorState> m_actors;
};

} // namespace MimitaNpc
