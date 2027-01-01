// 2026-09-27
/* purpose
* Define one generic moving physical entity: stable identity, previous/current
* transform, velocity, entity-local collision triangles, motion state, and
* material id. No MovingPlatform class and no per-feature subclass; a crate, a
* door, or a vehicle is just an entity with a motion state and a collider.
* Provide a small owner (PhysicalEntitySystem) that updates kinematic transforms
* and exposes entities to the collision query.
* Does NOT render, play effects, send packets, or own gameplay rules.
* Does NOT delete or replace any existing collision owner.
*/
#pragma once

#include "physics/collision-primitives.h"
#include "physics/collision-mesh-types.h"
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "physics/movement/actor-collision-mesh.h"
#include "physics/movement/physics-collision.h"
#include "impact/destructible-geometry.h"

// Static never moves; Kinematic is moved by its owner (transform is set, velocity
// derived) and is infinite-mass; Dynamic is integrated by the fixed-step rigid
// body owner with gravity, inertia, contact response, and sleep.
enum class PhysicalEntityMotion : uint8_t {
    Static,
    Kinematic,
    Dynamic
};

enum class PhysicalEntityShape : uint8_t {
    TriangleMesh,
    Box,
    Sphere,
    Capsule,
    Cylinder,
    Cone
};

// One authored runtime part. Scripts and terminal tools pass this to
// spawnPart(); the physical owner derives mass, collision triangles, and the
// optional destructible record. Values are not clamped by the caller.
struct PartSpawnSpec
{
    PhysicalEntityShape shape = PhysicalEntityShape::Box;
    PhysicalEntityMotion motion = PhysicalEntityMotion::Dynamic;
    glm::mat4 transform{1.0f};
    glm::vec3 halfExtents{0.5f};
    // Optional exact entity-local collision surface for TriangleMesh parts
    // (authored cone/cylinder/wedge/boolean/non-uniform sphere). When supplied
    // the shared physical owner uses these triangles instead of a box fallback.
    std::vector<CollisionTriangle> localTriangles;
    float density = 1.0f;
    float friction = 0.6f;
    float restitution = 0.0f;
    float linearDamping = 0.15f;
    float angularDamping = 2.0f;
    float gravityScale = 1.0f;
    uint32_t materialId = 0;
    bool serverSimulated = true;
    bool replicate = true;
    bool collidesWithActors = true;
    std::string modelPath = "generated:crate-box";
    std::string texturePath = "assets/textureshq/clouds11.png";
    std::string persistenceId;
};

struct PhysicalEntity {
    uint32_t id = 0;
    std::string persistenceId;
    uint32_t ownerId = 0;
    uint32_t networkOwnerId = 0;

    // Server-assigned identity used by destruction replication. Local entities
    // use their runtime id; client mirrors keep the server's value and are
    // marked serverDriven so they are never simulated locally.
    uint32_t networkId = 0;
    bool serverDriven = false;
    // Dedicated-server fixed-tick simulation opt-in. The server's shared
    // physical tick advances only flagged bodies (vehicles, arena ball), so
    // enabling authoritative physics does not activate unrelated props.
    bool serverSimulated = false;
    // Moved by a rule owner through moveKinematic each tick. Such a body is
    // never velocity-integrated by advanceKinematics; that would double-advance
    // it on a listen host and overwrite the pre-move pose used for rendering.
    bool ruleDriven = false;
    // A backend with an independent island owns pose, velocity and contacts for
    // this entity. The shared MiMITA integration/contact path must skip it.
    bool externalPhysicsOwned = false;
    // Pose written by the last rule move. A different current pose means another
    // integrator moved the body between rule calls (double-advance evidence).
    glm::vec3 lastRuleMovePosition{0.0f};
    bool hasRuleMove = false;
    // Non-destructible gameplay bodies (the Payload cart) opt into replication
    // explicitly. Destruction replication remains gated by destructible.enabled.
    bool replicate = false;
    // Render the authored modelPath as a static prop instead of the collision
    // box or destructible geometry. Used by the Payload cart.
    bool renderModel = false;
    // R-RL-COLLISION-VISUAL-01: presentation-only model transform. Vehicle
    // shell tuning must never alter the simulation transform or collision data.
    glm::vec3 modelRenderOffset{0.0f};
    glm::vec3 modelRenderRotationEuler{0.0f};
    glm::vec3 modelRenderScale{1.0f};
    // Replicated model visuals may intentionally use the gameplay box for
    // collision instead of the GLB's authored mesh.
    bool collisionBox = false;
    PhysicalEntityMotion motion = PhysicalEntityMotion::Static;
    PhysicalEntityShape shape = PhysicalEntityShape::TriangleMesh;
    glm::mat4 previousTransform{1.0f};
    glm::mat4 transform{1.0f};
    glm::quat orientation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 velocity{0.0f};
    glm::vec3 angularVelocity{0.0f};
    // Presentation-only catch-up offset. A small authoritative correction is
    // applied to the physics pose and subtracted from this offset, which then
    // decays to zero. The rendered pose therefore eases into the correction
    // instead of jumping; physics, contact, and scoring keep the exact pose.
    glm::vec3 renderOffset{0.0f};
    // Replicated bodies interpolate between the last two network poses over
    // wall clock so a 20-30 Hz stream renders smoothly at any frame rate.
    // Locally simulated bodies leave this false and use renderAlpha().
    bool renderPoseTimed = false;
    double renderPoseStartMs = 0.0;
    double renderPoseEndMs = 0.0;
    // Last time an authoritative network pose arrived. Used to surface a stale
    // ghost ball/car without changing its local simulation.
    double lastNetworkPoseMs = 0.0;
    // Last authoritative server tick applied to this replicated body. Used by
    // presentation telemetry and future tick-keyed pose sampling.
    uint32_t lastStateTick = 0;
    // Remote car whose pose is relayed directly by its owner. The physical
    // entity state packet must not overwrite this pose.
    bool poseRelay = false;
    glm::vec3 centerOfMass{0.0f};
    glm::vec3 halfExtents{0.5f};
    glm::vec3 inertia{1.0f};
    glm::vec3 inverseInertia{1.0f};
    float mass = 1.0f;
    float density = 1.0f;
    float friction = 0.6f;
    float restitution = 0.0f;
    // Optional lower friction for near-vertical wall contacts. <0 uses friction.
    float wallFriction = -1.0f;
    // Last wall contact telemetry (set by resolveWorldContactVelocity).
    float lastWallContactTick = -1.0f;
    glm::vec3 lastWallContactNormal{0.0f};
    float lastWallImpactSpeed = 0.0f;
    float gravityScale = 1.0f;
    float linearDamping = 0.15f;
    float angularDamping = 2.0f;
    // The owning client simulates this body locally; the server transform is a
    // correction, not authority. Set only on a client for its own chassis.
    bool clientPredicted = false;
    // True for a vehicle chassis. The vehicle spec owns mass, centre of mass,
    // and damping; the shared contact loop keeps the spec COM and only lets a
    // chassis sleep on its wheels or roof.
    bool vehicleChassis = false;
    // Vehicle owner: grounded wheel count and the average contact normal for the
    // current fixed tick. The shared chassis contact skips a chassis contact on
    // the same surface so the suspension owns wheel-supported surfaces and a
    // wheel landing cannot bounce.
    int vehicleWheelContacts = 0;
    glm::vec3 vehicleWheelContactNormal{0.0f, 0.0f, 1.0f};
    // True only on the local predicted chassis. The client ball may resolve
    // against this body; the server mirror is not a ball collider.
    bool vehicleBallCollisionOwner = false;
    // Rolling resistance coefficient applied at world contacts. It opposes the
    // tangential angular velocity, which is what lets a body resting on round
    // wheel colliders stop rolling and settle. 0 disables it.
    float rollingResistance = 0.0f;
    float maxAngularSpeed = 8.0f;
    float rightingStrength = 18.0f;
    float restingUprightDot = 0.985f;
    float sleepLinearThreshold = 0.25f;
    float sleepAngularThreshold = 0.25f;
    uint16_t sleepTicks = 0;
    uint16_t sleepRequiredTicks = 45;
    // Deepest world-contact penetration measured on the last fixed step, in
    // metres. 0 means no part of the body is inside world geometry. Published
    // so a body owner (for example a vehicle) can prove "never below the
    // surface" without re-deriving contacts.
    float lastContactPenetration = 0.0f;
    // Linear damping that replaces the global object damping instead of adding
    // to it. Negative means "compose with the global value". The arena ball
    // needs this: Rocket League's only ball decay is drag 0.03/s, and the
    // global object damping would otherwise triple it.
    float linearDampingOverride = -1.0f;
    // Linear-speed cap override. Negative uses the global object cap, zero
    // disables the cap, and a positive value is the entity's own cap. The
    // arena ball uses zero for the creator's no-cap behavior.
    float maxLinearSpeedOverride = -1.0f;
    // Angular equivalent. The global object angular damping is far too strong
    // for a flipping chassis, so a vehicle replaces it.
    float angularDampingOverride = -1.0f;
    uint8_t supportGraceTicks = 0;
    // True when this body generated at least one world contact in its last
    // fixed step. Lets an owner distinguish "resting on the ground" from
    // "falling" without re-running contact detection.
    bool lastContactedWorld = false;
    // Normal of the deepest world contact on the last fixed step, so a caller
    // can tell a floor overlap from being wedged into a wall.
    glm::vec3 lastContactNormal{0.0f, 0.0f, 1.0f};
    float strength = 100.0f;
    float health = 100.0f;
    // Authoritative destruction state (box minus spherical cuts). `enabled`
    // replaces the old boolean flag; generated triangles live in
    // localTriangles. See impact/destructible-geometry.h.
    MimitaImpact::DestructibleGeometry destructible;
    bool sleeping = false;
    // Settling anchor: if the body stays within sleepMoveThresholdMeters of this
    // point for sleepRequiredTicks fixed ticks it freezes there until disturbed.
    glm::vec3 sleepAnchorPos{0.0f};
    bool sleepAnchorValid = false;
    // Fragment lifecycle: set on pieces spawned by a fracture so the owner can
    // age them out / remove tiny or old debris (config-driven).
    bool isFragment = false;
    float fragmentAge = 0.0f;
    // Simulation tick of the last impulse (hit/push/contact) applied to this
    // entity, used to delete small fragments that have been undisturbed.
    uint64_t lastInteractionTick = 0;
    uint64_t lastPlayerPushTick = 0;
    // Network id of the last vehicle chassis that touched this entity. The
    // arena scorer names the car that last played the ball; after a shot the
    // ball travels several metres before it crosses the line, so proximity at
    // the crossing names nobody.
    uint32_t lastTouchedVehicleNetworkId = 0;
    // Height of this entity when that touch happened. A ball played above
    // kAerialBallHeightM was an aerial, which the goal event reports.
    float lastTouchedHeightM = 0.0f;
    // Authoritative simulation tick of the last car-ball contact. Lua match
    // rules use the physics-owned touch tick to attribute goals and saves.
    uint64_t lastTouchedTick = 0;
    std::vector<CollisionTriangle> localTriangles;   // entity-local
    uint32_t materialId = 0;
    std::string modelPath;
    std::string texturePath;
    unsigned int renderTextureHandle = 0; // client-owned GLB material texture
    bool collidesWithActors = true;
    // Chunk collision proxies use their own streamed renderer; skip the generic
    // physical-entity box/model draw for them.
    bool renderEnabled = true;
};

class Camera;
class Player;
struct World;
struct AabbTree;

class PhysicalEntitySystem {
public:
    static PhysicalEntitySystem& instance();

    void clear();

    // Adds an entity and returns its stable id. For Kinematic/Dynamic entities
    // previousTransform starts equal to transform.
    uint32_t add(const std::vector<CollisionTriangle>& localTriangles,
                 const glm::mat4& transform,
                 PhysicalEntityMotion motion,
                 uint32_t materialId = 0);

    // One authored part path: builds the shape's collision triangles, assigns
    // density-derived mass and raw physics values, and initializes the
    // destructible record for a box with a material. Returns the stable id.
    uint32_t spawnPart(const PartSpawnSpec& spec);

    // Snapshot the last committed transform before the entity is moved this
    // tick, so relative motion (and swept actor tests) stay correct.
    void beginTick();

    // Moves a kinematic entity to `transform` and derives its velocity from the
    // transform delta over `dt`. A non-positive dt leaves velocity unchanged.
    PhysicalEntity* moveKinematic(uint32_t id, const glm::mat4& transform, float dt);

    // Advances every kinematic entity that has a nonzero velocity by velocity*dt,
    // and snaps previousTransform to the pre-move pose. Called once per tick.
    // `authoritativeOnly` is used by the dedicated server: only bodies with
    // serverSimulated set are integrated. Client calls keep the default false.
    void advanceKinematics(float dt, const World& world,
                           bool authoritativeOnly = false);

    // One fixed-step hook for systems that apply forces to entities before the
    // entity integration pass (vehicles, future controllers). The hook is called
    // once per fixed step, never per render frame.
    using FixedTickCallback = void (*)(float dt, const World& world);
    void addFixedTickCallback(FixedTickCallback callback);

    // Applies the local player's horizontal contact impulse to Dynamic
    // entities. The actor solver calls this after its authoritative movement
    // step so a push is visible on the next fixed physics tick.
    void applyPlayerPush(const Player& player, float dt);

    // Applies one contact-owned player impulse immediately, before the actor
    // response projects the player's velocity away from the object.
    void applyPlayerContactPush(uint32_t entityId, const Player& player,
                                const glm::vec3& point,
                                const glm::vec3& contactNormal);

    PhysicalEntity* find(uint32_t id);

    // Finds a replicated mirror by its server network id. Local (authoritative)
    // entities are not returned; mirrors are the only serverDriven entities.
    PhysicalEntity* findByNetworkId(uint32_t networkId);

    // Creates a client mirror of a server entity: same network id, marked
    // serverDriven so the fixed tick never simulates or pushes it. Returns the
    // local id, or 0 when a mirror for `networkId` already exists.
    uint32_t addReplicated(uint32_t networkId,
                           const std::vector<CollisionTriangle>& localTriangles,
                           const glm::mat4& transform,
                           PhysicalEntityMotion motion,
                           uint32_t materialId);

    // Removes one entity by id. Returns true when an entity was removed.
    bool remove(uint32_t id);

    // Removes a replicated mirror by network id. Local entities are untouched.
    bool removeByNetworkId(uint32_t networkId);

    const std::vector<PhysicalEntity>& entities() const { return mEntities; }
    std::vector<PhysicalEntity>& entities() { return mEntities; }

    uint64_t simulationTick() const { return mSimulationTick; }
    float renderAlpha() const;

private:
    PhysicalEntitySystem() = default;

    std::vector<PhysicalEntity> mEntities;
    std::unordered_map<uint32_t, size_t> mEntityIndex;
    std::vector<FixedTickCallback> mFixedTickCallbacks;
    uint32_t mNextId = 1;
    double mFixedAccumulator = 0.0;
    uint64_t mSimulationTick = 0;
};

// Re-derives mass, center of mass, and inertia: from the cached cut surface
// when the entity is destructible and has been cut, otherwise from the box.
// Same owner as the per-tick refresh; callers use it right after a cut so the
// change is visible immediately instead of one fixed tick later.
void refreshEntityMassProperties(PhysicalEntity& entity);

// Wheel support is owned by the vehicle fixed tick. Kept outside the entity
// struct so the cross-module PhysicalEntity layout does not change.
void setPhysicalEntityWheelSupported(uint32_t entityId, bool supported);
bool physicalEntityWheelSupported(uint32_t entityId);
// Average world normal of the grounded wheel contacts. The chassis contact
// filter may only yield upward support to the suspension when this is a
// floor-like surface; on a wall/corner seam the box keeps its contacts.
void setPhysicalEntityWheelSupportNormal(uint32_t entityId,
                                         const glm::vec3& normal);
glm::vec3 physicalEntityWheelSupportNormal(uint32_t entityId);

// Applies one authoritative impulse to a Dynamic entity at a world-space point.
// The offset from the center of mass produces torque, so a projectile hit spins
// and pushes the object instead of teleporting it. No-op for non-Dynamic or
// zero-mass entities. Shared by the server impact path and client prediction.
void applyPhysicalEntityImpulse(PhysicalEntity& entity, const glm::vec3& impulse,
                                const glm::vec3& worldPoint);

// Shared rigid-body queries used by the generalized constraint solver. They
// read the same mass, center of mass, orientation, and inverse inertia as the
// entity integration path; no second inertia source exists.
glm::vec3 physicalEntityCenterOfMassWorld(const PhysicalEntity& entity);
glm::vec3 physicalEntityPointVelocity(const PhysicalEntity& entity,
                                      const glm::vec3& worldPoint);
glm::vec3 physicalEntityInverseInertiaWorld(const PhysicalEntity& entity,
                                            const glm::vec3& vector);
void applyPhysicalEntityAngularImpulse(PhysicalEntity& entity,
                                       const glm::vec3& angularImpulse);

// Rocket League's deliberate non-conserving car->ball impulse. The vehicle
// profile owns these values; the physics contact owner consumes them. Pure
// physical simulation is available by setting `enabled = false`.
struct PhysicalEntityBallHitParams {
    bool enabled = true;
    float scale = 1.0f;
    float zScale = 0.35f;
    float forwardScale = 0.65f;
    float maxDeltaVelMps = 46.0f;
    // A resting/dribbling roof contact must not receive the hit intent impulse.
    // The impulse curve starts at 0.65 even at zero speed, so without a floor a
    // slow roof roll feeds itself. Real hits are well above this floor.
    float minRelativeSpeedMps = 3.0f;
    // Piecewise-linear (relative speed m/s, factor), sorted by speed.
    glm::vec2 curve[4] = {{0.0f, 0.65f}, {5.0f, 0.65f},
                          {23.0f, 0.55f}, {46.0f, 0.30f}};
    int curvePoints = 4;
};
void setPhysicalEntityBallHitParams(const PhysicalEntityBallHitParams& params);

// Optional client-only hook: a locally predicted car-ball contact sends one
// bounded request to the server so the authoritative ball applies the same
// hit. The physics owner does not know about sockets or commands.
using CarBallContactRequestFn = void (*)(
    uint64_t tick, const glm::vec3& ballPosition,
    const glm::vec3& ballVelocityBefore, const glm::vec3& ballVelocityAfter,
    const glm::vec3& carPosition, const glm::vec3& carVelocity,
    const glm::vec3& contactPoint, const glm::vec3& normal);
void setCarBallContactRequestFn(CarBallContactRequestFn fn);

// Bullet-style internal-edge normal for a world contact point. Used by the
// three-ray wheel envelope so a wheel does not catch on a shared triangle edge.
bool physicalEntityInternalEdgeNormal(const CollisionMeshCache& mesh,
                                      int triangleIndex,
                                      const glm::vec3& point,
                                      glm::vec3& outNormal);

// Appends the 12 triangles of an axis-aligned box centered at `center` with half
// extents `half`, in entity-local space, with outward normals.
void buildBoxCollisionTriangles(std::vector<CollisionTriangle>& out,
                                const glm::vec3& center,
                                const glm::vec3& half);

// Appends a tessellated sphere centered at `center` with radius `radius`, in
// entity-local space, with outward normals. This keeps spheres on the shared
// triangle collision path instead of adding a second collision world.
void buildSphereCollisionTriangles(std::vector<CollisionTriangle>& out,
                                   const glm::vec3& center,
                                   float radius,
                                   int stacks = 16,
                                   int slices = 32);

// Cached world-space expansion of one entity's local collision surface.
struct EntitySurfaceCacheView
{
    CollisionMeshCache* meshCache = nullptr; // world triangles + per-tri AABBs
    const AabbTree* tree = nullptr;          // index over meshCache->triangles
};

// Returns `entity`'s cached world-space collision surface, rebuilding it only
// when the entity id, destructible geometry revision, transform, or triangle
// count changed. Shared by the actor contact pass and the projectile entity
// sweep so the transform work and spatial index are built once per revision
// instead of once per query. Thread-local and transient: the returned pointers
// are invalidated by the next call for a different revision or pose.
EntitySurfaceCacheView cachedEntitySurface(const PhysicalEntity& entity);

// One actor-vs-entity contact. `contact.label` is the actor part, `contact.entityId`
// is the support entity, and `contact.surfaceVelocity` is that entity's velocity.
struct EntityActorContact {
    RecoveryContact contact;
    uint32_t entityId = 0;
};

// TODO-DELETE 2026-09-28 [Phase 2]: remove the temporary World allocation in
// collectActorEntityContacts and route entity-local triangles through the
// shared cached candidate/narrowphase path once Phase 3 owns object shapes.
// Tests every actor collision mesh against nearby moving physical entities,
// reusing the one actor-triangle contact routine. Dynamic entities thus
// participate alongside static world triangles in the same contact vocabulary.
std::vector<EntityActorContact> collectActorEntityContacts(
    const std::vector<ActorCollisionMesh>& meshes,
    const std::vector<PhysicalEntity>& entities,
    const glm::vec3& actorPos,
    uint32_t ignoreEntityId = 0);

// Draws every entity as a filled box (and wireframe outline) so a spawned crate
// is visible while testing. Goes through the always-rendered production triangle
// flush, not the debug-visuals master gate.
void drawPhysicalEntities(const Camera& camera);

// Presentation pose for one entity: fixed-tick alpha for locally simulated
// bodies, wall-clock interpolation/extrapolation for replicated ones.
glm::mat4 physicalEntityRenderTransform(const PhysicalEntity& e);
glm::vec3 physicalEntityRenderPosition(const PhysicalEntity& e);
// Hide a small reconciliation step: add the visual catch-up offset here and
// decay it once per rendered frame. Large corrections/respawns should clear the
// offset instead so the visible reset is not smeared across the arena.
void addPhysicalEntityRenderOffset(PhysicalEntity& e, const glm::vec3& delta);
void clearPhysicalEntityRenderOffset(PhysicalEntity& e);
void updatePhysicalEntityRenderOffsets(float dt);

// Deterministic moving-crate proof: the actor is carried by the crate, walking
// adds to the supported motion, jumping preserves the inherited velocity, and
// leaving the crate removes support without zeroing the inherited velocity.
bool physicalEntitySelfTest(std::string* outSummary = nullptr);

// Headless performance probe for the entity/destruction physics path: several
// holey crates on a floor, measuring the fixed-tick cost (no window needed).
bool physicalEntityPerfSelfTest(std::string* outSummary = nullptr);
