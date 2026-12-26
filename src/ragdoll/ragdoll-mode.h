#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "physics/physical-body.h"
#include "entities/player.h"
#include "combat/weapon-definition.h"
#include "ragdoll/ragdoll-replication.h"

struct World;
struct Npc;
class Camera;
struct InputState;

struct RagdollModePart {
    std::string name;
    int configIndex = -1;
    RigidBody body;

    int parentIndex = -1;
    glm::vec3 parentLocalAnchor{0.0f};
    glm::vec3 childLocalAnchor{0.0f};
    float restLength = 0.0f;
    // Max separation of the anchors (arm stretch). 0 = rigid joint.
    float maxStretch = 0.0f;

    // Skeleton mapping: body-part node and its nearest skeleton ancestor that
    // is also a body part (-1 = the model root).
    int nodeIndex = -1;
    int skeletonParentPart = -1;
    // Transform from the canonical physics body frame to the mesh node frame
    // (carries the model's baked Z-up rotation so the body frame stays clean).
    glm::mat4 meshLocal{1.0f};

    // Per-axis angular limits relative to the bind orientation.
    glm::quat bindRelativeRotation{1.0f, 0.0f, 0.0f, 0.0f};
    bool hasRotationLimits = false;
    glm::vec3 rotMinDeg{-180.0f, -180.0f, -180.0f};
    glm::vec3 rotMaxDeg{ 180.0f,  180.0f,  180.0f};

    // Offset from the configured aim axes to lookRotation's local (+Y forward,
    // +Z up) convention, so the chosen axis points along the camera forward.
    glm::quat aimOffset{1.0f, 0.0f, 0.0f, 0.0f};

    // Render-only smoothed transform (body_smoothing).
    glm::vec3 renderPosition{0.0f};
    glm::quat renderOrientation{1.0f, 0.0f, 0.0f, 0.0f};
    bool renderSmoothed = false;

    // Hybrid mode: the procedural animation pose for this part, captured before
    // physics overwrites the skeleton. Springs pull the body toward it.
    glm::vec3 aimTargetPosition{0.0f};
    glm::quat aimTargetOrientation{1.0f, 0.0f, 0.0f, 0.0f};
    // Shared camera-forward target for an arm during normal-movement RMB aim.
    glm::quat normalArmAimTarget{1.0f, 0.0f, 0.0f, 0.0f};
    bool hasNormalArmAimTarget = false;
    // R-ARM-AIM-02: upper-body part driven by the independent camera-follow
    // presentation layer rather than the locomotion clip pose.
    bool presentationIndependent = false;
    float presentationWeight = 0.0f;
};

// Mode-owned bodycam presentation filters. One filter per quantity so the
// physical aim body never blends the same target twice.
struct RagdollPresentationFilter {
    glm::vec3 headForward{0.0f, 1.0f, 0.0f};
    glm::vec3 headUp{0.0f, 0.0f, 1.0f};
    glm::vec3 torsoForward{0.0f, 1.0f, 0.0f};
    glm::vec3 armForward{0.0f, 1.0f, 0.0f};
    glm::vec3 weaponForward{0.0f, 1.0f, 0.0f};
    bool initialized = false;
};

struct RagdollGrabState {
    bool active = false;
    bool wasActive = false;
    glm::vec3 grabPoint{0.0f};
    glm::vec3 grabNormal{0.0f};
    glm::vec3 handPosition{0.0f};
    glm::vec3 handLocalAnchor{0.0f};
    int partIndex = -1;
};

// Per-body ragdoll state. Shared by the local player's alive ragdoll mode and
// by every simulated corpse, so the two use one owner and one solver.
struct RagdollBody {
    std::vector<RagdollModePart> parts;
    std::vector<int> rootAncestorNodes;
    glm::vec3 rootOffsetLocal{0.0f};
    glm::vec3 rootWorldPosition{0.0f};
    glm::vec3 torsoPosition{0.0f};
    int torsoIndex = -1;
    int headIndex = -1;
    int leftArmIndex = -1;
    int rightArmIndex = -1;
    int leftLegIndex = -1;
    int rightLegIndex = -1;
    RagdollPresentationFilter presentation;
    RagdollGrabState leftGrab;
    RagdollGrabState rightGrab;
    bool leftArmExtending = false;
    bool rightArmExtending = false;
    // Normal-play only: held RMB gives the right arm a camera-forward motor.
    bool rightArmPointing = false;
    float rightArmPointingBlend = 0.0f;
    // Per-weapon arm-ragdoll mode: only rightArm is dynamic; every other part
    // is pinned to the current animation pose.
    bool armRagdollActive = false;
    bool armRagdollPrimaryHeld = false;
    bool armRagdollInitialized = false;
    std::string armRagdollWeaponId;
    uint64_t armRagdollLastLogTick = 0;
    ArmRagdollConfig armRagdollConfig;
    uint64_t armRagdollConfigGeneration = 0;
    float activationTime = 0.0f;
};

class RagdollModeSystem {
public:
    static RagdollModeSystem& instance();

    void activate(Player& player);
    // movePlayerToBody true (default): the authoritative root is returned to the
    // body's last pose, the normal toggle-off behavior. false: the body is torn
    // down without writing player.pos/vel, for lifecycle resets (death/respawn/
    // teleport) that must keep the freshly applied authoritative transform.
    void deactivate(Player& player, bool movePlayerToBody = true);
    bool isActive() const { return mActive; }

    void update(float dt, const World& world, Player& player,
                const InputState& input, const Camera& camera);

    // ── Normal-play physical aim body ───────────────────────────────
    // An always-on active ragdoll used during normal movement (aimbody.json
    // mode == "physical"). The movement controller stays authoritative: the
    // torso is tethered to the player root, head+torso receive the look torque,
    // and limbs inherit motion through the existing joint constraints. The
    // result is written to the player's skeleton (render + client hitboxes);
    // player.pos/player.vel are never overwritten.
    void activateAim(Player& player);
    void deactivateAim(Player& player);
    // Rebuild the active aim body from the current authoritative player pose and
    // velocity. Called on every authoritative lifecycle discontinuity (spawn,
    // respawn, teleport, map change, reconnect, transform-epoch change) so the
    // body can never keep simulating from a stale pre-teleport position.
    void rebindAimToAuthoritativePlayer(Player& player);
    void updateAim(float dt, const World& world, Player& player,
                   const glm::vec3& camForward, const glm::vec3& camPosition,
                   bool rightMouseHeld,
                   const glm::vec3& camUp = glm::vec3(0.0f, 0.0f, 1.0f));
    // Per-weapon right-arm-only physical mode. The caller supplies the equipped
    // weapon config and whether primary fire is held.
    void updateArmRagdoll(float dt, const World& world, Player& player,
                          const glm::vec3& camForward, bool primaryHeld,
                          const std::string& weaponId,
                          const ArmRagdollConfig& config);
    void deactivateArmRagdoll(Player& player);
    bool armRagdollActive() const { return mAimActive && mAim.armRagdollActive; }
    // Luau procedural ragdoll policy (R-ANIM-LUA-02): makes the active aim body
    // hybrid while the policy is active without mutating aimbody.json.
    void setProceduralRagdoll(bool enabled) { mProceduralRagdoll = enabled; }
    bool proceduralRagdoll() const { return mProceduralRagdoll; }
    // Client-side presentation ragdoll for remote NPC replicas under an active
    // Luau procedural policy. Keyed by the replica Player; never writes pos/vel.
    void updateRemoteAim(float dt, const World& world, Player& player,
                         const glm::vec3& aimForward,
                         const glm::vec3& aimPoint);
    void clearRemoteAim(const Player* player);
    // NPCs use the same AimBody hybrid solver as players.  The caller supplies
    // an authoritative aim direction/point; no camera or input state is used.
    void updateNpcAim(float dt, const World& world, Npc& npc,
                      const glm::vec3& aimForward,
                      const glm::vec3& aimPoint,
                      bool primaryHeld = false,
                      const ArmRagdollConfig* armRagdoll = nullptr);
    void clearNpcAim(uint32_t npcId);
    bool aimActive() const { return mAimActive; }
    // Avatar model reloads replace the skeleton and physical body without
    // changing the network lifecycle id. Rebuild the normal-play aim body
    // before hybrid physics uses bind transforms from the previous avatar.
    bool aimBindingNeedsRebind(const Player& player) const;

    // ── Limb replication ────────────────────────────────────────────
    // Latest local pose to send (by the client send loop). active is false when
    // neither ragdoll nor a physical body is running.
    const RagdollReplicationPose& replicatedPose() const { return mReplicated; }
    void clearReplicatedPose();

    // Remote presentation: build/cache a bind body for the owner, then write the
    // received limb pose into the replica skeleton (render + client hitboxes).
    void applyReplicatedPose(Player& player, uint32_t ownerId,
                             const RagdollReplicationPose& pose);
    void clearReplicatedBody(uint32_t ownerId);
    void clearAllReplicatedBodies() { mReplicatedBodies.clear(); }

    void render(const Camera& camera) const;

    glm::vec3 getHeadPosition() const;
    glm::mat4 getHeadTransform() const;
    glm::vec3 getTorsoPosition() const { return mAlive.torsoPosition; }

    // Camera position with configurable smoothing. Call once per render frame.
    // smooth_factor 0 = glued to head (instant), 1 = smooth, 10 = very slow.
    glm::vec3 computeCameraPosition(float dt);

    const std::vector<RagdollModePart>& parts() const { return mAlive.parts; }
    const RagdollGrabState& leftGrab() const { return mAlive.leftGrab; }
    const RagdollGrabState& rightGrab() const { return mAlive.rightGrab; }

    // ── Corpse ragdolls ─────────────────────────────────────────────
    // Spawn a physically simulated corpse for a dead actor (player or NPC).
    // The corpse owns a cloned Player body and is driven by the same solver as
    // the alive ragdoll. Client-side now; the event is shaped for the server.
    void spawnCorpse(const Player& victim, const glm::vec3& deathImpulse,
                     const std::string& actorId, uint32_t ownerId = 0);
    void updateCorpses(float dt, const World& world, bool spectatorMode = false);
    void renderCorpses(const Camera& camera);
    void removeCorpsesForOwner(uint32_t ownerId);
    void clearCorpses();
    std::size_t corpseCount() const { return mCorpses.size(); }
    // Client-only corpse hit query for visual bullet feedback against a dead
    // ragdoll body. Returns the matching corpse actor id.
    bool queryCorpseHit(const glm::vec3& point, float radius,
                        std::string& outActorId) const;
    // Corpse presentation damage: returns the ragdoll part index and exact
    // closest surface point so bullets can advance skin -> meat -> bone.
    bool queryCorpseHitPart(const glm::vec3& point, float radius,
                            std::string& outActorId, int& outPartIndex,
                            glm::vec3& outPoint) const;
    void applyCorpseHit(const std::string& corpseId, int partIndex, int damage,
                        const glm::vec3& point, const glm::vec3& direction,
                        float force, const std::string& attacker);

private:
    RagdollModeSystem() = default;

    struct RagdollCorpse {
        RagdollBody body;
        Player actor;
        uint32_t ownerId = 0;
        std::string actorId;
        float age = 0.0f;
        float lifetime = 20.0f;
        float fade = 0.0f;
        float bloodTimer = 0.0f;
        bool bloodInit = false;
        bool firstUpdateLogged = false;
        bool firstRenderLogged = false;
        bool poseStepTraceLogged = false;
        bool poseRenderTraceLogged = false;
        bool worldCollisionEscapeLogged = false;
        uint32_t lifeTicks = 0;
        uint32_t updateCount = 0;
        uint32_t renderSubmissionCount = 0;
        uint32_t bloodEffectCount = 0;
        uint32_t restTicks = 0;
        bool sleeping = false;
        bool sleepLogged = false;
        glm::vec3 lastBloodPos{0.0f};
    };

    // Shared body construction / writeback, used by alive mode and corpses.
    void initParts(const Player& player, RagdollBody& b,
                   bool deriveAttachmentAnchorsFromBind = false);
    // Build the aim body from the player's rest pose and current movement state.
    // Shared by first activation and lifecycle rebind.
    void buildAimBody(Player& player);
    void buildAimBody(Player& player, RagdollBody& body);
    void reinitPreservingState(Player& player, RagdollBody& b);
    void applyControls(float dt, const InputState& input, const Camera& camera, RagdollBody& b);
    void solveJoints(int iterations, bool positionPass, RagdollBody& b);
    void solveRotationLimits(float betaOverride, RagdollBody& b);
    void solveGrabs(int iterations, RagdollBody& b);
    void processGrab(const InputState& input, const Camera& camera, const World& world, RagdollBody& b);
    void processExtend(const InputState& input, const Camera& camera, float dt, RagdollBody& b);
    struct ArmExtendTuning {
        float strength = 0.0f;
        float maxSpeed = 0.0f;
        float stretchForce = 0.0f;
        float bodyPull = 0.0f;
        float blendRate = 12.0f;
        // >0 preserves momentum by fading the motor as the arm spins.
        float speedFalloffRef = 0.0f;
        bool allowStretch = true;
    };
    void extendArm(RagdollBody& b, int armIndex, const glm::vec3& targetDir,
                   const ArmExtendTuning& tuning, float dt);
    void selfCollision(RagdollBody& b);
    void syncToPlayer(Player& player, RagdollBody& b);
    void syncAimToPlayer(Player& player, RagdollBody& b);
    void applyAimMotor(RagdollBody& b, const glm::vec3& camForward,
                       const glm::vec3& camUp, float dt);
    void applyRightArmPointMotor(RagdollBody& b, const Player& player,
                                 const glm::vec3& camForward,
                                 const glm::vec3& camPosition, float dt);
    void applyLeftArmPointMotor(RagdollBody& b, const glm::vec3& camForward,
                                float dt);
    void tetherAimRoot(const Player& player, RagdollBody& b, float dt);
    void captureAimTargets(const Player& player, RagdollBody& b);
    void applyHybridSprings(RagdollBody& b, float dt);
    void stabilizeHybridArms(RagdollBody& b, const Player& player, float dt);
    void stabilizeIndependentPresentation(RagdollBody& b, const Player& player,
                                          float dt);
    void stepAimBody(float dt, const World& world, Player& player,
                     RagdollBody& body, const glm::vec3& aimForward,
                     const glm::vec3& aimPosition, bool pointingWanted,
                     const glm::vec3& aimUp = glm::vec3(0.0f, 0.0f, 1.0f),
                     bool applyPresentationResponse = false);
    void activateArmRagdoll(Player& player, const std::string& weaponId,
                            const ArmRagdollConfig& config);
    void activateArmRagdollBody(Player& player, RagdollBody& body,
                                const std::string& weaponId,
                                const ArmRagdollConfig& config);
    void stepArmRagdoll(float dt, const World& world, Player& player,
                        RagdollBody& body, const glm::vec3& camForward,
                        bool primaryHeld);
    void syncArmToPlayer(Player& player, RagdollBody& body);
    void clampAimRanges(const Player& player, RagdollBody& b, float beta);
    void cacheReplicatedPose(const Player& player, const RagdollBody& b,
                             uint8_t mode, uint32_t sourceTick);
    void emitProceduralRagdollSample(const Player& player, const RagdollBody& b,
                                     bool isNpc, const char* actorLabel);

    // Physics-only step shared by corpses (no input, no motors).
    void stepBody(RagdollBody& b, const World& world, float dt);
    void sprayCorpseBlood(RagdollCorpse& corpse, float dt);

    bool mActive = false;
    bool mProceduralRagdoll = false;
    RagdollBody mAlive;
    RagdollBody mAim;
    bool mAimActive = false;
    std::string mAimAvatarName;
    bool mAimTransformTracePending = false;
    uint64_t mAimLiveTraceLastTick = 0;
    bool mAimLiveTraceHasSample = false;
    std::unordered_map<uint32_t, RagdollBody> mNpcAimBodies;
    std::unordered_map<uint32_t, std::string> mNpcAimAvatarNames;
    std::unordered_map<uint32_t, uint64_t> mNpcAimLogTicks;
    std::unordered_map<const Player*, RagdollBody> mRemoteAimBodies;
    std::unordered_map<const Player*, std::string> mRemoteAimAvatars;
    RagdollReplicationPose mReplicated;
    std::unordered_map<uint32_t, RagdollBody> mReplicatedBodies;
    std::vector<RagdollCorpse> mCorpses;
    glm::vec3 mCameraSmoothPos{0.0f};
    bool mCameraSmoothInit = false;
    uint64_t mAppliedConfigGeneration = 0;
    uint32_t mNextCorpseSerial = 0;
};
