// 2026-12-28
/* purpose
 * Public native contract for the reusable Aim Trainer tool simulation owner.
 * Owns per-actor tool state (beam, scoped precision, bow, grapple), normalized
 * action edges, per-actor movement/FOV/sensitivity modifiers, camera-accurate
 * region queries, attributed region damage, physical projectile simulation and
 * grapple pull state. All authority runs on fixed server ticks.
 * Does NOT render, own network transport, run Luau, or edit scripts.
 * Does NOT create a second damage or projectile physics owner: damage goes
 * through applyActorDamage and projectile motion through simulateProjectileTick.
 *
 * Rule: R-AIM-MP-03/04/05/06. Issue issue-61d8a9f0c427.
 * Worker B owns this file; A wires Luau bindings and snapshot transport.
 *
 * Server tick order (fixed 60 Hz, authoritative):
 *   input sampling -> movement/collision owners -> AimTools::tickServer
 *   -> damage resolution (inside tickServer via applyActorDamage)
 *   -> replication / script callbacks.
 * Clients present AimTools::visualSnapshotJson() and reconcile by ids/tick.
 * Events are written through StructuredLogger under names `luau.tool.*` and
 * queued for A's mimita.tool.on_event callbacks.
 */
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

namespace AimTools {

// Normalized action input for one actor. Held fields persist; pressed/released
// edges are consumed once by the next server tick. A host polls player input
// and calls setAction; C may call setAction for NPC scripted actions.
struct ToolActionInput
{
    bool fireHeld = false;
    bool firePressed = false;
    bool fireReleased = false;
    bool scopeHeld = false;       // normalized secondary/aim action
    bool scopePressed = false;
    bool scopeReleased = false;
    bool grappleHeld = false;
    bool grapplePressed = false;
    bool grappleReleased = false;
    // 0 = persistent until replaced/false. >0 auto-releases after N server ticks.
    uint32_t durationTicks = 0;
    std::string actionId;         // optional caller correlation id
};

// Per-actor modifier scales. 1.0 = unchanged. Scope applies 0.5/0.5/0.5;
// bow charging applies speed 0.5, fov 1.0, sensitivity 1.0.
struct ActorModifiers
{
    float speedScale = 1.0f;
    float fovScale = 1.0f;
    float sensitivityScale = 1.0f;
};

// Server context passed by A at the start of the server tool phase.
// Pointers are the live authoritative server maps/world for this tick only.
struct ServerTickContext
{
    void* players = nullptr;          // std::unordered_map<uint32_t, MimitaNet::ServerPlayer>*
    void* npcs = nullptr;             // std::unordered_map<uint32_t, MimitaNet::ServerNpc>*
    const void* headlessWorld = nullptr; // const MimitaNet::HeadlessWorld*
    const void* world = nullptr;      // const World* (optional)
    uint32_t tick = 0;
};

struct RaycastActorHit
{
    uint32_t actorId = 0;
    bool isNpc = false;
    std::string bodyPart;             // "head"|"torso"|"leftArm"|"rightArm"|"leftLeg"|"rightLeg"
    bool head = false;
    glm::vec3 point{0.0f};
    float distance = 0.0f;
};

struct RaycastPartHit
{
    uint32_t partId = 0;
    std::string shape;
    glm::vec3 point{0.0f};
    glm::vec3 normal{0.0f, 0.0f, 1.0f};
    float distance = 0.0f;
};

struct RaycastResult
{
    bool worldHit = false;
    glm::vec3 worldPoint{0.0f};
    glm::vec3 worldNormal{0.0f, 0.0f, 1.0f};
    float worldDistance = 0.0f;
    // Ordered near-to-far actor hits not occluded by an earlier world hit.
    std::vector<RaycastActorHit> actors;
    std::vector<RaycastActorHit> allActors; // includes hits behind world for diagnostics
    // Dynamic Luau-authored physical parts (mode-2 target spheres etc.).
    std::vector<RaycastPartHit> parts;
};

struct DamageSpec
{
    uint32_t attackerId = 0;
    bool attackerIsNpc = false;
    uint32_t victimId = 0;
    bool victimIsNpc = true;
    int damage = 0;
    std::string bodyPart;             // "head"|"torso"|...; empty => classify from point
    glm::vec3 hitPoint{0.0f};
    glm::vec3 knockback{0.0f};
    std::string damageId;             // unique per accepted tick/shot/projectile
    std::string toolId;               // beam|scoped|bow|grapple|...
    std::string actionId;
    bool dedupe = true;
};

struct DamageResult
{
    bool applied = false;
    bool duplicate = false;
    std::string reason;
    int damageApplied = 0;
    int healthBefore = 0;
    int healthAfter = 0;
    bool killed = false;
    std::string bodyPart;
};

// ── Tool configuration / lifecycle (server) ─────────────────────────────
// toolId: "beam" | "scoped" | "bow" | "grapple" (aliases: sniper/widowmaker,
// hanzo/arrow accepted). Invalid spec keeps the last valid revision and emits
// luau.tool.rejected; success emits luau.tool.configured with revision.
bool configureTool(const std::string& toolId, const nlohmann::json& spec,
                   std::string& error);

// Equip for one actor (player or NPC). Initializes ammo (beam 999999/999999,
// bow 999/9999, scoped 999/9999 unless configured, grapple none). Switching
// cancels charges/projectiles/grapple for that actor with cleanup events.
bool equip(uint32_t actorId, bool isNpc, const std::string& toolId,
           std::string& error);
bool unequip(uint32_t actorId, bool isNpc, const std::string& reason,
             std::string& error);

// Scripted/NPC action request. Host also calls this for player input; edges
// are consumed on the next tickServer call for that actor.
bool setAction(uint32_t actorId, bool isNpc, const ToolActionInput& input,
               std::string& error);

// Per-actor modifiers. Aim tool state recomputes its own modifiers each tick
// (scope/bow charge); this explicit call is for creators/other tools and is
// restored/cleared on unscope/death/tool change/cleanup.
bool setActorModifiers(uint32_t actorId, bool isNpc,
                       const ActorModifiers& modifiers,
                       const std::string& reason, std::string& error);
void clearActorModifiers(uint32_t actorId, bool isNpc,
                         const std::string& reason);

// Authoritative fixed-tick simulation. Call once per server tick after
// movement/collision owners and before script callbacks/replication.
void tickServer(const ServerTickContext& context);

// ── Camera-accurate query / attributed damage ───────────────────────────
// Accepted camera pose for actor: standing eye 3.5*0.52 m above pos, crouched
// scaled by crouchHeightScale; forward from player.input.camForward (or
// yaw for NPC).
bool cameraPoseForActor(uint32_t actorId, bool isNpc, glm::vec3& origin,
                        glm::vec3& forward, std::string& error);

// Ray query from explicit origin/forward. World obstruction comes from the
// shared server world owner; actor hits use ordered body-part boxes with
// head/torso/limb classification. Beam gameplay uses radius 0 and only the
// first eligible NPC.
bool raycastCamera(uint32_t actorId, bool isNpc, const glm::vec3& origin,
                   const glm::vec3& forward, float maxDistance,
                   RaycastResult& out, std::string& error);

// Attributed damage through MimitaNet::applyActorDamage. Applies once per
// unique damageId; duplicate attempts emit luau.tool.*.duplicate_damage.
bool applyDamage(const DamageSpec& spec, DamageResult& out,
                 std::string& error);

// Effective server movement speed scale for one actor (1.0 when no tool or
// explicit per-actor modifier is active). Used by server movement config.
float movementSpeedScale(uint32_t actorId, bool isNpc);

// ── Read-only state / presentation / event callback ─────────────────────
// Actor tool state JSON: equipped tool, ammo clip/reserve, scoped, charge
// ticks/fraction, bow charging, grapple attached/pull state, modifiers.
std::string stateJson(uint32_t actorId, bool isNpc);

// Bounded JSON snapshot of all active beam/projectile/grapple visuals plus
// revision. A transports it to clients (snapshot kind 6) and exposes
// tool.visuals(); entries include event names for rendered evidence.
std::string visualSnapshotJson();
uint64_t visualRevision();
bool takeVisualChanged(std::string& jsonOut, uint64_t& revisionOut);

// Script callback queue: array of {event, fields} records emitted since last
// call. A drains this and invokes mimita.tool.on_event callbacks.
std::string takeEventsJson();

// Optional host observer invoked synchronously for every tool event.
void setEventSink(std::function<void(const std::string&, const nlohmann::json&)> sink);

// Cleanup one actor or all actors (unequip/death/disconnect/mode change).
// Emits bow.cancelled / grapple.released(reason) / scope.changed(false) /
// modifiers restore and removes all visuals, projectiles and damage dedupe.
void cleanupActor(uint32_t actorId, bool isNpc, const std::string& reason);
void cleanup(const std::string& reason);

// Called when the server world/mode unloads completely. Clears configs too.
void shutdown();

// ── Client presentation helpers (display only, never authoritative) ─────
// A applies the latest visual snapshot on the client and can query effective
// per-actor presentation scales. These never alter server simulation.
float clientFovScaleForLocalPlayer();
float clientSensitivityScaleForLocalPlayer();
void applyClientLocalModifiers(const ActorModifiers& modifiers,
                               uint32_t actorId);
void clearClientLocalModifiers();

} // namespace AimTools
