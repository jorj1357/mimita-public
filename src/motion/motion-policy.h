// 2026-12-21
/* purpose
 * One owner for a server-validated, replicated Luau motion policy:
 * movement tuning for players and NPCs, scoped camera FOV, and authored
 * animation state/layer composition.
 * The server Luau host validates and publishes revisions; the client applies
 * the replicated revision for prediction and presentation. C++ remains the
 * owner of collision, movement integration, camera rendering and pose eval.
 * Does NOT run scripts, simulate movement, or write poses itself.
 */
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include "physics/movement/movement-types.h"

struct MotionMovementPolicy
{
    bool enabled = false;
    std::string mode = "source";
    std::string groundDirectionMode = "source";
    float groundSpeed = 20.0f;
    float airSpeed = 20.0f;
    float groundAcceleration = 55.0f;
    float groundDeceleration = 0.0f;
    float friction = 1.0f;
    float stopspeed = 1.0f;
    float airAcceleration = 22.0f;
    float airMaxWishspeed = 0.0f;
    float airControl = 0.0f;
    float airSpeedGainMultiplier = 0.0f;
    float jumpVelocity = 18.0f;
    float gravity = -58.0f;
    float maxFallSpeed = 400.0f;
    float jumpBufferTime = 0.12f;
    float coyoteTime = 0.001f;
    int maxAirJumps = 1;
    float crouchSpeed = 0.0f; // 0 = no crouch speed override
    bool airStrafing = true;
    bool autoBhop = false;
    bool dashEnabled = false;
    bool downDashEnabled = false;
    bool freezeEnabled = false;
};

struct MotionCameraPolicy
{
    bool enabled = false;
    float baseFov = 90.0f;
    float aimFovScale = 0.75f;
    float aimTransitionSeconds = 0.25f;
    float transitionSeconds = 0.2f;
    std::string aimInput = "right_mouse";
    std::string easing = "ease_in_out";
};

struct MotionAnimationStatePolicy
{
    std::string clip;
    float speed = 1.0f;
    float blendSeconds = 0.15f;
    bool present = false;
};

struct MotionAnimationLayerPolicy
{
    std::string clip;
    std::vector<std::string> parts;
    float weight = 1.0f;
    float blendSeconds = 0.15f;
    float phaseOffsetTicks = 0.0f;
    float speed = 1.0f;
    std::string space = "actor";
};

struct MotionProceduralPartPose
{
    bool present = false;
    glm::vec3 rotation{0.0f};    // Euler XYZ degrees
    glm::vec3 translation{0.0f}; // metres
    glm::vec3 scale{1.0f};
};

struct MotionProceduralLookRule
{
    bool present = false;
    float pitchWeight = 0.0f;
    float yawWeight = 0.0f;
    float pitchLimitDeg = 60.0f;
    float yawLimitDeg = 60.0f;
    float smoothingSeconds = 0.10f;
};

struct MotionProceduralFootIkPolicy
{
    bool enabled = false;
    float stepDistanceM = 0.45f;
    float liftHeightM = 0.16f;
    float stepSeconds = 0.22f;
    float maxReachM = 0.75f;
    float groundOffsetM = 0.0f;
    float maxStepHeightM = 0.35f;
    float responseSeconds = 0.08f;
    float maxHipAngleDeg = 55.0f;
};

struct MotionProceduralRagdollPolicy
{
    bool enabled = false;
    std::string mode = "hybrid";
};

struct MotionProceduralPolicy
{
    bool enabled = false;
    // "replace" (legacy default) owns the whole pose. "layer" applies the
    // procedural neutral/look pose only to layerParts over the normal clip.
    std::string mode = "replace";
    std::array<bool, 6> layerParts{{false, false, false, false, false, false}};
    // Canonical order: head, torso, leftArm, rightArm, leftLeg, rightLeg.
    std::array<MotionProceduralPartPose, 6> neutral;
    std::array<MotionProceduralLookRule, 6> look;
    bool lookEnabled = true;
    MotionProceduralFootIkPolicy footIk;
    MotionProceduralRagdollPolicy ragdoll;
};

struct MotionAnimationPolicy
{
    bool enabled = false;
    float defaultBlendSeconds = 0.15f;
    std::unordered_map<std::string, MotionAnimationStatePolicy> states;
    std::vector<MotionAnimationLayerPolicy> layers;
    MotionProceduralPolicy procedural;
};

struct MotionPolicy
{
    bool active = false;
    std::uint64_t revision = 0;
    std::string scriptId;
    std::string sourceHash;
    std::uint64_t activationTick = 0;
    std::uint64_t acceptedTick = 0;
    MotionMovementPolicy movement;
    MotionCameraPolicy camera;
    MotionAnimationPolicy animation;
    std::string canonicalJson;
};

namespace LuauMotionPolicy {

// PACKET_LUAU_SNAPSHOT kind 4: validated motion/camera/animation policy
// revision (R-LUA-MOTION-01..03). Kept in this header so the shared packet
// schema header does not fan out a broad rebuild for one discriminator.
constexpr std::uint8_t kLuauMotionSnapshotKind = 4;

using PolicyPtr = std::shared_ptr<const MotionPolicy>;

// Thread/context binding for the in-process listen server + client pair.
// In separate processes each side binds its own thread.
void bindServerThread();
void bindClientThread();
bool currentThreadIsServer();

// Server-authoritative policy update from Luau. Returns false and leaves the
// active revision untouched when validation fails.
bool setFromJson(const std::string& scriptId, const std::string& sourceHash,
                 std::uint64_t tick, const nlohmann::json& spec,
                 std::uint64_t& outRevision, std::string& outError);
void reject(const std::string& scriptId, const std::string& sourceHash,
            std::uint64_t tick, const std::string& reason, std::uint64_t line = 0);
bool clear(const char* reason, std::uint64_t tick);

// Active policy for the calling thread's context (server vs client slot).
PolicyPtr active();
std::uint64_t activeRevision();
bool proceduralActive();
bool proceduralRagdollActive();

// Movement overlay: no-op when no movement section is active.
void applyMovementOverlay(MovementConfig& config);
float crouchSpeedOverride();

// Presentation/replication snapshot. The server marks dirty on accept/clear;
// the client applies the replicated JSON into its own slot.
bool snapshotJson(std::string& jsonOut, std::uint64_t& revisionOut);
bool takeChanged(std::string& jsonOut, std::uint64_t& revisionOut);
bool applyReplicatedJson(const nlohmann::json& payload, std::uint64_t transportRevision,
                         std::uint64_t clientTick);
void clearClient(const char* reason);

// Bounded movement evidence at sample points (rate-limited per actor).
void maybeEmitMovementSample(const std::string& actor, bool isNpc, bool clientSide,
                             std::uint64_t tick, bool grounded,
                             float inputX, float inputY,
                             const glm::vec3& velocity, const glm::vec3& position);

} // namespace LuauMotionPolicy
