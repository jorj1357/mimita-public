// 10 02 2026
/* purpose
* Load per-map objective data from config/maps/<mapId>.json.
* Owns bomb-site definitions (id, position, radius, debug visibility) and the
* mode objective timers (plant/defuse/explosion seconds) for a loaded map.
* Editable at runtime via the site debug commands; JSON is the source of truth.
* Does NOT path, render, or own gameplay state (the server objective owns that).
*/
#pragma once

#include <filesystem>
#include <cstdint>
#include <istream>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

struct BombSite
{
    std::string id;              // "A", "B", ...
    glm::vec3 position{0.0f};
    float radius = 4.0f;
    bool visibleDebug = false;
    bool hasPosition = false;    // false = not yet authored/verified
    std::string name;            // display name; id stays stable
};

struct AuthoredChunkConnector
{
    std::string id;
    std::string side;        // east, west, north, south, up, down
    std::string orientation; // doorway, tunnel, open, ...
    std::string role = "bidirectional"; // entry, exit, bidirectional, none
    std::vector<std::string> tags;
    // Explicit links override auto-compatible generation. Entries are
    // "<chunkId>/<connectorId>" and are stored on both endpoints.
    std::vector<std::string> links;
    glm::vec3 position{0.0f};
    // Contact tolerance used when matching a neighbor connector.
    float radius = 0.5f;
    std::string name;
};

struct ChunkPart
{
    std::string id;
    std::string kind = "box"; // box, wall, floor, ceiling, tunnel, doorway, prop
    glm::vec3 position{0.0f};
    glm::vec3 size{1.0f};
    glm::vec3 rotationEuler{0.0f};
    // Per-part default material and optional per-face overrides.
    // Face order: +X, -X, +Y, -Y, +Z, -Z.
    std::string material;
    std::string faceMaterials[6];
    // Default primitive UVs repeat once per world unit. These multipliers
    // scale that density; per-face entries override individual axes when > 0.
    glm::vec2 uvScale{1.0f, 1.0f};
    glm::vec2 faceUvScale[6]{{0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f},
                            {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}};
    glm::vec4 color{1.0f, 1.0f, 1.0f, 1.0f};
    float opacity = 1.0f;
    std::string materialPreset;
    bool collision = true;
    bool anchored = true;
    bool visible = true;
    std::string name;
};

struct ChunkSpawnPoint
{
    std::string id;
    std::string name;
    glm::vec3 position{0.0f};
    float radius = 0.5f;
    // "human", "npc", or "any".
    std::string allowedActors = "any";
    bool enabled = true;
};

struct AuthoredChunk
{
    std::string id;
    std::string geometryPath;
    std::string blobSha256;
    glm::vec3 boundsMin{0.0f};
    glm::vec3 boundsMax{0.0f};
    // Static/mixed world placement in meters. Procedural generation ignores it.
    glm::vec3 origin{0.0f};
    float yaw = 0.0f;
    std::vector<ChunkPart> parts;
    std::vector<AuthoredChunkConnector> connectors;
    std::vector<ChunkSpawnPoint> spawnPoints;
    std::vector<std::string> tags;
    bool enabled = true;
    bool visible = true;
    std::string name;
};

struct GenerationZone
{
    std::string id;
    std::string name;
    glm::vec3 boundsMin{0.0f};
    glm::vec3 boundsMax{0.0f};
    uint32_t seed = 0;
    std::string generatorVersion = "1";
    std::string ruleSet = "default";
    std::vector<std::string> chunkDependencies;
    std::string modeId;
    // Grid model. XY is the default horizontal plane; Z is up.
    std::string plane = "xy";
    glm::ivec3 repeatAxes{1, 1, 0};
    glm::vec3 origin{0.0f};
    glm::vec3 cellSize{104.0f, 104.0f, 104.0f};
    glm::vec3 chunkSizeVec{104.0f, 104.0f, 104.0f};
    glm::ivec3 streamRadius{1, 1, 0};
    std::string spacingMode = "center"; // center, connector
    float connectorGap = 0.0f;
    int maxBranchDepth = 8;
    bool allowCycles = true;
    bool allowCrossings = true;
    // Legacy scalar kept for older map files and the existing room streamer.
    float chunkSize = 104.0f;
    int streamRadiusChunks = 1;
    bool enabled = true;
};

struct NpcPreset
{
    std::string id;
    std::string roleId;
    std::string movementProfile;
    std::string weaponSet;
    std::string appearance;
    std::string animation;
    int rewardGold = 0;
    int rewardXp = 0;
    std::vector<std::string> tags;
    bool enabled = true;
    // R-NPC-TEMPLATE-UPDATE-01: authored template revision and whether an edit
    // applies to existing instances live ("existing") or only new spawns
    // ("future"). Default pins existing instances.
    int revision = 1;
    std::string updateMode = "future";
};

// Slice 8 authored actor placement. This is project data: it stores only the
// stable placement/preset reference and never runtime health, pose, inventory
// or live actor IDs. Runtime actors bind separately at Play Test / map load.
struct AuthoredActor
{
    std::string id;
    std::string name;
    std::string presetId;
    std::string behaviorProfile;
    std::string avatar;
    glm::vec3 position{0.0f};
    float yaw = 0.0f;
    bool enabled = true;
    // R-MAP-EDITOR-AUTHORED-ACTOR-01: at most one primitive authored actor may
    // be bound as the playable character rig in Play Test / hosted modes.
    bool playerCharacter = false;
};

struct MapAttachment;

struct AuthoredActorHealthConfig
{
    bool hasMaxHp = false;
    int maxHp = 0;
    bool hasStartingHp = false;
    int startingHp = 0;
    int healDelayTicks = 0;
    int healAmount = 0;
    int healIntervalTicks = 0;
};

struct AuthoredActorInventoryEntry
{
    std::string objectId;
    std::string weaponId;
    int count = 1;
    int slot = 0;
};

const MapAttachment* findAuthoredActorObject(
    const std::vector<MapAttachment>& attachments,
    const std::string& actorId);
bool parseAuthoredActorHealthConfig(const MapAttachment& object,
                                    AuthoredActorHealthConfig& out,
                                    std::string& error);
int resolveAuthoredActorInheritedHealth(const std::string& roleId);
bool resolveAuthoredActorSpawnHealth(
    const AuthoredActor& actor, const std::string& roleId,
    const std::vector<MapAttachment>& attachments,
    int& outMaxHp, int& outStartingHp, std::string& error);
bool parseAuthoredActorInventoryEntry(const MapAttachment& object,
                                      AuthoredActorInventoryEntry& out,
                                      std::string& error);

struct WorldWeaponOverride
{
    std::string id;
    std::string weaponId;
    std::string field;
    std::string value;
    bool enabled = true;
};

struct AuthoredInteraction
{
    std::string id;
    std::string actionId;
    std::string prompt;
    std::string targetKind;
    std::string targetId;
    float range = 3.0f;
    // "press" activates once on the F key-down edge. "hold" accumulates fixed
    // simulation ticks and only activates on completion. "touch" is evaluated
    // by the server every fixed tick while an actor overlaps the pad volume.
    std::string inputMode = "press";
    int holdTicks = 0;
    // Touch-pad data. The server checks lifetime points and records the unlock;
    // it never subtracts points. `toolId` defaults to `targetId` when empty.
    std::string toolId;
    int requiredSurvivalPoints = 0;
    int touchCooldownTicks = 120;
    bool enabled = true;
};

struct MapEntity
{
    std::string id;
    std::string type;
    glm::vec3 position{0.0f};
    glm::vec3 size{1.0f};
    // Optional spawn yaw for authored spawnpoint entities (degrees).
    float yaw = 0.0f;
    float radius = 1.0f;
    bool enabled = true;
    bool visible = true;
    bool oneShot = false;
    std::string tag;
    std::string monsterPool = "default";
    std::string pickupId;
    std::string bossId;
    std::string damageType = "generic";
    int spawnCount = 1;
    int maxAlive = 1;
    int damage = 0;
    int damageIntervalTicks = 60;
    int spawnCooldownTicks = 60;
    int checkpointRequirement = 0;
    // Zombie Tower run data. `order` is the checkpoint progression index;
    // `required` marks an encounter that must be cleared before the run can win.
    int order = 0;
    bool required = false;
    // 0 = use `radius` for monster-zone activation.
    float activationRadius = 0.0f;
    // Boss placeholder health multiplier (1 = role base health).
    float healthMultiplier = 1.0f;
    // Reusable authoring references and world-defined rewards.
    std::string presetId;
    std::string interactionId;
    int rewardGold = 0;
    int rewardXp = 0;
    std::string name;            // display name; id stays stable
    // Runtime-only activation state, never serialized.
    int runtimeSpawned = 0;
    bool runtimeCleared = false;
    bool runtimeActivated = false;
    bool runtimePlayerActivated = false;
    uint32_t lastActivationTick = 0;
};

struct AuthoredBlock
{
    std::string id;
    std::string shape = "box";
    glm::vec3 position{0.0f};
    glm::vec3 size{1.0f};
    glm::vec3 rotationEuler{0.0f};
    std::string material;
    // Optional per-face material overrides. Face order: +X, -X, +Y, -Y, +Z, -Z.
    // Empty entries fall back to `material`.
    std::string faceMaterials[6];
    // UV repeat multiplier per world unit (1 = one repeat per metre). The box
    // primitive is world-space UV'd, so a 90 m wall at 1.0 repeats 90 times;
    // map authors can dial the texture density here. Per-face entries override
    // individual faces when > 0. Face order: +X, -X, +Y, -Y, +Z, -Z.
    glm::vec2 uvScale{1.0f, 1.0f};
    glm::vec2 faceUvScale[6]{{0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f},
                            {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}};
    glm::vec4 color{1.0f, 1.0f, 1.0f, 1.0f};
    float opacity = 1.0f;
    std::string materialPreset;
    bool collision = true;
    bool anchored = true;
    // Physical density in kg/m^3 for an unanchored runtime block. Authored
    // static blocks ignore it; dynamic runtime parts derive mass from it.
    float density = 1000.0f;
    // R-MAP-EDITOR-MATERIAL-01: per-object physical material overrides.
    // friction/restitution are raw solver coefficients; massOverride < 0
    // derives mass from density * volume.
    float friction = 0.6f;
    float restitution = 0.0f;
    float massOverride = -1.0f;
    bool enabled = true;
    bool visible = true;
    std::vector<std::string> tags;
    std::string name;

    // ── Extruded polyline ("profile") ───────────────────────────────────
    // A measured or authored cross-section extruded along one local axis, so a
    // curved wall ramp is 8 points instead of an invented radius. Points are in
    // the plane perpendicular to profileAxis, relative to position, in metres.
    // profileAxis: 0 = x, points are (y,z); 1 = y, points are (x,z);
    // 2 = z, points are (x,y). size[profileAxis] is the extrusion length.
    std::vector<glm::vec2> profile;
    int profileAxis = 2;
    // Reverse the winding when the profile is authored on the other side.
    bool profileFlip = false;

    // ── Parametric curve primitives ─────────────────────────────────────
    // cylinder: radius = size.x, length = size[profileAxis], arcDegrees and
    // convex select the segment. cone: radii from size.x and size.y.
    float arcDegrees = 360.0f;
    bool convex = true;
    int segments = 16;
    float radiusTop = -1.0f;

    // ── Boolean custom part (shape == "boolean") ─────────────────────────
    // Opaque versioned JSON source tree + validated baked mesh cache. The
    // evaluator owns its schema (src/map/map-boolean-geometry.*).
    std::string booleanData;
};

// R-MAP-EDITOR-CONSTRAINT-01: one authored physical constraint between two
// stable endpoint ids (authored blocks or attachment nodes). The shared
// ConstraintSystem is the only solver; MapConfigRegistry only stores data.
// `kind` is rope|point|rod|spring|hinge|motor|weld.
struct AuthoredConstraint
{
    std::string id;
    std::string kind = "rope";
    std::string from;
    std::string to;
    bool enabled = true;
    std::string name;
    // Rope maximum length in metres (legacy field name kept in map JSON).
    float length = 1.0f;
    // Rod/Spring target distance in metres. 0 means use authored separation.
    float restLength = 0.0f;
    float stiffness = 0.0f;
    float damping = 0.0f;
    float maxForce = 0.0f;
    // Hinge/Motor world-space axis at authoring time; resolved to each body's
    // local axis at runtime.
    glm::vec3 axis{0.0f, 1.0f, 0.0f};
    float motorSpeed = 0.0f;
    float motorMaxForce = 0.0f;
    float breakForce = 0.0f;
};

// Resolved authored endpoint frame. Position/orientation are relative to the
// owning authored block; world fields include the block's authored rotation.
struct AuthoredEndpointFrame
{
    std::string blockId;
    glm::vec3 blockPosition{0.0f};
    glm::vec3 localPosition{0.0f};
    glm::vec3 worldPosition{0.0f};
    glm::quat blockRotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::quat localRotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::quat worldRotation{1.0f, 0.0f, 0.0f, 0.0f};
    bool valid = false;
};

// One authored vehicle placement. The template owns chassis/wheel/tuning data;
// this record owns only where an instance starts in the map.
struct MapVehicleSpawn
{
    std::string id;
    std::string templateId = "car_sedan";
    glm::vec3 position{0.0f};
    float yaw = 0.0f;
    // Authored spawn tilt, in radians. Used by the map editor and by settling
    // tests; 0 means upright.
    float pitch = 0.0f;
    float roll = 0.0f;
    bool enabled = true;
    std::string name;
};

struct PayloadRoutePoint
{
    std::string id;
    glm::vec3 position{0.0f};
    float radius = 2.0f;
    int order = 0;
    int waitTicks = 0;
    bool enabled = true;
    // A route point is a checkpoint unless explicitly authored otherwise.
    bool checkpoint = true;
    // The final route point wins the round for the attacking team.
    bool final = false;
    // Extra clock time awarded once when this checkpoint is reached.
    float timeBonusSeconds = 0.0f;
    std::string name;
};

// One authored-data problem found by validatePayloadAuthoring. Warnings keep the
// map playable but describe data the author should fix; errors mean the runtime
// cannot build a usable cart route.
struct PayloadAuthoringIssue
{
    std::string severity;   // "error" | "warning" | "info"
    std::string code;
    std::string message;
};

struct PayloadConfig;

// Validate cart origin, route ordering, checkpoint/final flags, segment length,
// radius, wait ticks, and time bonuses. Returns false when any error exists.
bool validatePayloadAuthoring(const PayloadConfig& payload,
                              std::vector<PayloadAuthoringIssue>& issues);

// Load the configured Payload maps and report authoring issues. Checks data and
// ownership only; it is not gameplay or visual acceptance.
bool payloadAuthoringSelfTest(std::string& report);

struct PayloadConfig
{
    bool present = false;
    bool hasCartOrigin = false;
    glm::vec3 cartOrigin{0.0f};
    float cartYaw = 0.0f;
    // "route" follows the route tangent; "fixed" keeps cart_yaw for the whole
    // round and is hot-reloadable.
    bool cartFixedFacing = false;
    // Physical/visual cart box dimensions (meters), separate from the
    // gameplay interaction box so the GLB model size never changes the area.
    glm::vec3 cartSize{2.0f, 1.5f, 1.0f};
    glm::vec3 interactionSize{3.0f, 2.25f, 1.5f};
    glm::vec3 interactionOffset{0.0f};
    glm::vec3 interactionRotationEuler{0.0f};
    std::vector<PayloadRoutePoint> route;
};

struct MapGLBObjectOverride
{
    std::string id;
    std::string name;
    glm::vec3 position{0.0f};
    glm::vec3 rotation{0.0f};
    glm::vec3 scale{1.0f};
    std::string material;
    std::string source;
    std::string instanceId;
    bool visible = true;
    bool collision = true;
    bool deleted = false;
    bool clone = false;
};

struct ArenaBallConfig
{
    bool present = false;
    glm::vec3 spawn{0.0f, 0.0f, 2.0f};
    float radius = 0.9125f;
    float visualRadius = 0.95f;
    // Optional live presentation overrides; empty texture keeps default.
    std::string visualTexture;
    std::string visualMaterial;
    float visualOpacity = 1.0f;
    bool groundIndicator = true;
    float massKg = 30.0f;
    float restitution = 0.6f;
    float friction = 0.35f;
    float linearDamping = 0.03f;
    // Local gravity for the ball. Rocket League uses 6.5 m/s^2; the rest of
    // MiMITA's object gravity may differ, so the spawn converts this to a
    // per-entity gravity scale instead of changing global physics.
    float gravityMps2 = 6.5f;
    // 0 disables the linear cap (creator no-cap behavior); >0 is the cap.
    float maxSpeed = 0.0f;
    // RocketSim BALL_MAX_ANG_SPEED is 6 rad/s. A larger value was a MiMITA
    // rolling workaround; keep it configurable so the reference is the default.
    float maxAngularSpeed = 6.0f;
    float angularDamping = 0.0f;
};

struct ArenaGoalConfig
{
    std::string id;
    std::string team;
    glm::vec3 center{0.0f};
    glm::vec3 halfExtents{1.0f, 1.0f, 1.0f};
    glm::vec3 facing{0.0f, 0.0f, 1.0f};
    bool enabled = true;
};

struct ArenaKickoffConfig
{
    std::string id;
    std::string team;
    glm::vec3 position{0.0f};
    float yaw = 0.0f;
    bool enabled = true;
};

struct ArenaConfig
{
    bool present = false;
    ArenaBallConfig ball;
    std::vector<ArenaGoalConfig> goals;
    std::vector<ArenaKickoffConfig> kickoffs;
};

struct BoostPadConfig
{
    std::string id;
    std::string kind = "small";
    glm::vec3 position{0.0f};
    float radius = 1.0f;
    int rechargeTicks = 240;
    bool enabled = true;
    // Presentation only. 0 = fully transparent, 1 = fully opaque. The creator
    // selected 0.3 for RL arena pads (R-RL-ARENA-BOOSTPAD-ALPHA-01).
    float alpha = 0.3f;
};

struct MapAttachment
{
    std::string id;
    std::string name;
    // R-MAP-EDITOR-OBJECT-01: generic authored child node. New records use
    // type Attachment/ScreenGui/Frame/Label/Button/Script/Tag/BoolValue/
    // IntValue/StringValue. Legacy records with childKind=="block" keep their
    // old child-block ownership semantics.
    std::string type = "Attachment";
    std::string parentKind;
    std::string parentId;
    std::string childKind;
    std::string childId;
    // Transform in parent space: metres, degrees, unitless scale.
    glm::vec3 localPosition{0.0f, 0.0f, 0.0f};
    glm::vec3 localRotation{0.0f};
    glm::vec3 localScale{1.0f};
    std::string value;
    bool anchored = true;
    float mass = 1.0f;
    float density = 700.0f;
    float materialStrength = 100.0f;
};

// Durable Model/Folder organization over editor object references. Membership
// is stored by stable kind + id so grouping never rewrites or duplicates the
// member objects themselves. Kind strings match MapEditor::kindName().
struct MapGroupMember
{
    std::string kind;
    std::string id;
};

struct MapObjectGroup
{
    std::string id;
    std::string type = "model"; // model | folder
    std::string name;
    std::string primaryKind;
    std::string primaryId;
    // Organizational folder nesting only. Physical parenting stays in
    // MapAttachment.parentKind/parentId and never lives here.
    std::string parentFolderId;
    std::vector<MapGroupMember> members;
};

// Per-map environment authoring. Values live in the map document so they save,
// version, and replicate with the rest of the authored map. `present` is false
// until the author edits a field; the runtime then keeps the shipped defaults.
struct MapEnvironmentConfig
{
    bool present = false;
    // Skybox: folder under assets/skybox. Empty keeps config/skybox.json.
    bool skyboxEnabled = true;
    std::string skyboxFolder;
    // Defaults retain the existing authored-map animation and unit stretch
    // when older environment blocks omit these fields.
    float skyboxRotationSpeed = 1.0f;
    float skyboxRainbowSpeed = 0.1f;
    float skyboxScaleX = 1.0f, skyboxScaleY = 1.0f;
    float skyboxOffsetX = 0.0f, skyboxOffsetY = 0.0f;
    // Fog. The world shader uses distance fog when end > start, otherwise the
    // exponential density path; `fogDensityMode` forces the density path.
    bool fogEnabled = false;
    glm::vec3 fogColor{0.7f, 0.8f, 1.0f};
    float fogStartM = 80.0f;
    float fogEndM = 600.0f;
    float fogDensity = 0.002f;
    bool fogDensityMode = false;
    // Weather (presentation only).
    bool rainEnabled = false;
    float rainIntensity = 1.0f, rainSpeed = 1.0f;
    float rainWindX = 0.0f, rainWindY = 0.0f, rainStreakLength = 0.9f;
    // Ambient light.
    glm::vec3 ambientColor{1.0f, 1.0f, 1.0f};
    float ambientIntensity = 1.0f;
    // Day/night cycle driven from the shared world tick.
    bool dayNightEnabled = false;
    float startHour = 12.0f;
    float cycleSeconds = 240.0f;
    float dayIntensity = 1.0f;
    float nightIntensity = 0.25f;
};

// Clamp every environment field to its supported range. Invalid values keep the
// section usable instead of failing the map load.
void clampMapEnvironment(MapEnvironmentConfig& env);
// Stable content hash of the environment block, used to detect env-only edits
// without resending geometry.
uint64_t mapEnvironmentHash(const MapEnvironmentConfig& env);
// Deterministic time of day (0..24) for one world tick. Same values and tick
// produce the same result on every client.
float mapEnvironmentTimeOfDay(const MapEnvironmentConfig& env, uint64_t tick);

// Per-world inherited GLB spawn override entry. The shared GLB remains the
// source geometry; map JSON owns enable state and editable transform/tag.
struct MapSpawnManifestEntry
{
    std::string id;
    std::string sourceNodeId;
    int sourceNodeIndex = -1;
    std::string source = "map_glb";
    bool enabled = true;
    bool orphaned = false;
    glm::vec3 position{0.0f};
    float yaw = 0.0f;
    std::string tag;
};

struct MapObjectiveConfig
{
    std::string mapId;
    std::vector<BombSite> bombSites;
    std::vector<MapEntity> entities;
    bool spawnManifestComplete = false;
    std::vector<MapSpawnManifestEntry> spawnManifest;
    std::vector<AuthoredBlock> blocks;
    std::vector<AuthoredConstraint> constraints;
    std::vector<MapVehicleSpawn> vehicles;
    std::vector<MapGLBObjectOverride> glbObjects;
    std::vector<AuthoredChunk> chunks;
    std::vector<MapAttachment> attachments;
    std::vector<MapObjectGroup> objectGroups;
    std::vector<GenerationZone> generationZones;
    std::vector<NpcPreset> npcPresets;
    std::vector<AuthoredActor> authoredActors;
    std::vector<WorldWeaponOverride> weaponOverrides;
    // static | procedural | mixed. Empty derives from generateWholeWorld.
    std::string worldMode;
    std::vector<AuthoredInteraction> interactions;
    bool generateWholeWorld = false;
    MapEnvironmentConfig environment;
    PayloadConfig payload;
    ArenaConfig arena;
    std::vector<BoostPadConfig> boostPads;
    float plantSeconds = 3.0f;
    float defuseSeconds = 5.0f;
    float explosionSeconds = 40.0f;
    bool loaded = false;
};

// Validate the authored arena block fail-closed: a ball spawn and at least one
// enabled goal are required before the mode runtime may score anything.
bool validateArenaAuthoring(const MapObjectiveConfig& config,
                            std::vector<PayloadAuthoringIssue>& issues);

// True when a world point lies inside an authored entity's trigger volume: its
// sphere of `radius`, or its box of `size` when the size exceeds the 1x1x1
// default. Shared by the server run runtime and the debug/editor visuals so the
// authored volume has exactly one owner.
bool mapEntityContainsPoint(const MapEntity& entity, const glm::vec3& point);

class MapConfigRegistry
{
public:
    static MapConfigRegistry& instance();
    // True when a resident registry object was rejected for an incompatible
    // layout; callers must discard snapshots/references tied to old data.
    static bool residentRejected();

    // Load (or reload) the config for a map id. Missing file -> defaults with
    // no sites (planting is disabled until sites are authored). Keeps the last
    // valid data on parse error.
    bool load(const std::string& mapId);
    // Load a project/version document from an explicit path without moving it
    // into config/maps. Used by the project browser and live edit session.
    bool loadFromFile(const std::string& mapId, const std::string& path);
    // Apply an authoritative server snapshot from memory. The local map file is
    // not written or polled while this remote snapshot is active; a normal
    // load()/loadFromFile() returns ownership to the local file.
    bool loadFromJsonString(const std::string& mapId, const std::string& json,
                            const std::string& sourceLabel);
    // Serialize the current authored document. The base preserves unknown
    // top-level keys during a normal file save.
    std::string toJsonString(bool pretty = true) const;
    // Re-read the current map file if it changed on disk.
    bool pollReload();

    const MapObjectiveConfig& current() const { return mCurrent; }
    // Editor-owned runtime mutation of the authored document. Callers must
    // update rev/render state through markChanged/rebuild paths.
    MapObjectiveConfig& currentMutable() { return mCurrent; }
    const std::string& mapId() const { return mCurrent.mapId; }

    // Find a site by id; nullptr when absent.
    const BombSite* findSite(const std::string& id) const;
    // Index of the site containing a world position (within its radius), or -1.
    int siteIndexAt(const glm::vec3& position) const;

    // Runtime editing (writes back to the JSON file so positions persist).
    std::vector<BombSite>& bombSitesMutable() { return mCurrent.bombSites; }
    const std::vector<BombSite>& bombSites() const { return mCurrent.bombSites; }
    std::string createBombSite(const glm::vec3& position, float radius = 4.0f,
                               const std::string& requestedId = "");
    bool deleteBombSite(const std::string& id);
    bool setSitePosition(const std::string& id, const glm::vec3& position);
    bool setSiteVisibility(const std::string& id, bool visible);
    bool setSiteRadius(const std::string& id, float radius);
    bool save(bool withBackup = true);

    const MapEntity* findEntity(const std::string& id) const;
    MapEntity* findEntityMutable(const std::string& id);
    std::vector<MapEntity>& entitiesMutable() { return mCurrent.entities; }
    std::string createEntity(const std::string& type, const glm::vec3& position,
                             const std::string& requestedId = "");
    bool deleteEntity(const std::string& id);

    const AuthoredBlock* findBlock(const std::string& id) const;
    AuthoredBlock* findBlockMutable(const std::string& id);
    const std::vector<AuthoredBlock>& blocks() const { return mCurrent.blocks; }
    std::vector<AuthoredBlock>& blocksMutable() { return mCurrent.blocks; }
    std::string createBlock(const glm::vec3& position, const glm::vec3& size,
                            const std::string& requestedId = "",
                            const std::string& shape = "box");
    bool deleteBlock(const std::string& id);
    const AuthoredConstraint* findConstraint(const std::string& id) const;
    AuthoredConstraint* findConstraintMutable(const std::string& id);
    const AuthoredConstraint* findRope(const std::string& id) const;
    AuthoredConstraint* findRopeMutable(const std::string& id);
    const std::vector<AuthoredConstraint>& constraints() const { return mCurrent.constraints; }
    std::vector<AuthoredConstraint>& constraintsMutable() { return mCurrent.constraints; }
    std::string createConstraint(const AuthoredConstraint& constraint);
    bool deleteConstraint(const std::string& id);
    bool resolveAuthoredEndpoint(const std::string& endpointId,
                                 AuthoredEndpointFrame& out) const;
    bool constraintEndpointCycle(const std::string& from,
                                 const std::string& to,
                                 const std::string& excludeId = {}) const;
    std::string uniqueConstraintId(const std::string& kind) const;
    bool deleteChunk(const std::string& id);

    const MapVehicleSpawn* findVehicle(const std::string& id) const;
    MapVehicleSpawn* findVehicleMutable(const std::string& id);
    const std::vector<MapVehicleSpawn>& vehicles() const { return mCurrent.vehicles; }
    std::vector<MapVehicleSpawn>& vehiclesMutable() { return mCurrent.vehicles; }
    std::string createVehicle(const std::string& templateId,
                              const glm::vec3& position, float yaw,
                              const std::string& requestedId = "");
    bool deleteVehicle(const std::string& id);

    const std::vector<MapGLBObjectOverride>& glbObjects() const { return mCurrent.glbObjects; }
    std::vector<MapGLBObjectOverride>& glbObjectsMutable() { return mCurrent.glbObjects; }
    const MapGLBObjectOverride* findGLBObjectOverride(const std::string& id) const;
    MapGLBObjectOverride* findGLBObjectOverrideMutable(const std::string& id);
    void setGLBObjectOverride(const std::string& id, const std::string& name,
                              const glm::vec3& position);
    void removeGLBObjectOverride(const std::string& id);

    bool hasCompleteSpawnManifest() const { return mCurrent.spawnManifestComplete; }
    const std::vector<MapSpawnManifestEntry>& spawnManifestEntries() const
    {
        return mCurrent.spawnManifest;
    }
    std::vector<MapSpawnManifestEntry>& spawnManifestMutable()
    {
        return mCurrent.spawnManifest;
    }
    const MapSpawnManifestEntry* findSpawnManifestEntry(
        const std::string& sourceNodeId, const std::string& id) const;
    MapSpawnManifestEntry* findSpawnManifestEntryMutable(
        const std::string& sourceNodeId, const std::string& id);

    std::vector<AuthoredChunk>& chunksMutable() { return mCurrent.chunks; }
    const std::vector<AuthoredChunk>& chunks() const { return mCurrent.chunks; }
    std::vector<MapAttachment>& attachmentsMutable() { return mCurrent.attachments; }
    const std::vector<MapAttachment>& attachments() const { return mCurrent.attachments; }
    std::vector<MapObjectGroup>& objectGroupsMutable() { return mCurrent.objectGroups; }
    const std::vector<MapObjectGroup>& objectGroups() const { return mCurrent.objectGroups; }
    const MapObjectGroup* findObjectGroup(const std::string& id) const;
    MapObjectGroup* findObjectGroupMutable(const std::string& id);
    std::string createObjectGroup(const std::string& type,
                                  const std::vector<MapGroupMember>& members,
                                  const std::string& primaryKind,
                                  const std::string& primaryId,
                                  const std::string& name = "",
                                  const std::string& parentFolderId = "");
    bool deleteObjectGroup(const std::string& id);
    void pruneObjectGroupMembers(const std::string& kind, const std::string& id);
    std::vector<GenerationZone>& generationZonesMutable() { return mCurrent.generationZones; }
    const std::vector<GenerationZone>& generationZones() const { return mCurrent.generationZones; }
    std::vector<NpcPreset>& npcPresetsMutable() { return mCurrent.npcPresets; }
    const std::vector<NpcPreset>& npcPresets() const { return mCurrent.npcPresets; }
    const AuthoredActor* findAuthoredActor(const std::string& id) const;
    AuthoredActor* findAuthoredActorMutable(const std::string& id);
    std::vector<AuthoredActor>& authoredActorsMutable() { return mCurrent.authoredActors; }
    const std::vector<AuthoredActor>& authoredActors() const { return mCurrent.authoredActors; }
    std::string createAuthoredActor(const std::string& presetId,
                                    const glm::vec3& position, float yaw = 0.0f,
                                    const std::string& requestedId = "");
    bool deleteAuthoredActor(const std::string& id);
    std::vector<WorldWeaponOverride>& weaponOverridesMutable() { return mCurrent.weaponOverrides; }
    const std::vector<WorldWeaponOverride>& weaponOverrides() const { return mCurrent.weaponOverrides; }
    std::vector<AuthoredInteraction>& interactionsMutable() { return mCurrent.interactions; }
    const std::vector<AuthoredInteraction>& interactions() const { return mCurrent.interactions; }

    // Per-map environment authoring.
    const MapEnvironmentConfig& environment() const { return mCurrent.environment; }
    MapEnvironmentConfig& environmentMutable() { return mCurrent.environment; }
    // True when the current document came from an authoritative server
    // snapshot; local saves and local environment edits are not authoritative.
    bool remoteSnapshot() const { return mRemoteSnapshot; }

    const PayloadConfig& payload() const { return mCurrent.payload; }
    PayloadConfig& payloadMutable() { return mCurrent.payload; }
    const PayloadRoutePoint* findPayloadRoutePoint(const std::string& id) const;
    PayloadRoutePoint* findPayloadRoutePointMutable(const std::string& id);
    std::string createPayloadRoutePoint(const glm::vec3& position,
                                        const std::string& requestedId = "");
    bool deletePayloadRoutePoint(const std::string& id);
    void renumberPayloadRoute();

    // Monotonic authored-data revision. Editor history and dirty state compare
    // this instead of polling pointers or timestamps.
    uint64_t revision() const { return mRevision; }
    uint64_t savedRevision() const { return mSavedRevision; }
    bool dirty() const { return mRevision != mSavedRevision; }
    void markChanged();
    MapObjectiveConfig snapshotAuthored() const;
    void restoreAuthored(const MapObjectiveConfig& snapshot);

    // Clear runtime activation state for a new run without reloading the file.
    void resetRuntimeState();
    const std::string& configPath() const { return mPath; }

    // Resolve the config path for a map id under config/maps/.
    static std::string pathForMap(const std::string& mapId);
    // Allocate a collision-free stable authored id across every map/editor
    // owner (blocks, entities, vehicles, sites, routes, ropes, attachments,
    // groups, chunks, zones, presets, interactions).
    std::string uniqueId(const std::string& prefix) const;

private:
    MapConfigRegistry() = default;
    std::string resolveConfigPath() const;
    bool writeBackup();
    void pruneBackups();
    bool loadFromStream(const std::string& mapId, const std::string& nextPath,
                        std::istream& input, bool trackFile);

    // Resident-session layout marker (R-MAP-EDITOR-SESSION-01). Bump whenever
    // MapConfigRegistry's layout or MapObjectiveConfig layout changes.
    std::uint64_t mResidentSchema = 4;
    MapObjectiveConfig mCurrent;
    std::filesystem::file_time_type mLastWrite{};
    std::string mPath;
    uint64_t mRevision = 0;
    uint64_t mSavedRevision = 0;
    bool mRemoteSnapshot = false;
};

// Stable content identity used to assemble a chunked server map snapshot.
uint64_t mapConfigContentHash(const std::string& json);

// World-independent selftest for map objective config parsing + site lookup.
bool mapConfigSelfTest(std::string& report);

// Focused selftest for authored entity trigger geometry and save round-trip
// (unknown top-level keys are preserved across save).
bool mapEntityConfigSelfTest(std::string& report);
