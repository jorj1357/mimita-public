// 2026-12-28
/* purpose
 * Implements the reusable Aim Trainer tool simulation owner.
 * Owns per-actor normalized actions, scope charge/modifiers, zero-radius beam
 * accounting, camera-accurate body-region queries, attributed damage routing,
 * charged physical projectiles, and first-contact grapple pull/cleanup.
 * All state advances on authoritative fixed server ticks; render frames never
 * create actions. Damage crosses MimitaNet::applyActorDamage and projectile
 * motion crosses the shared simulateProjectileTick kernel.
 * Rule: R-AIM-MP-03/04/05/06. Issue issue-61d8a9f0c427.
 */

#include "tools/aim-tool-runtime.h"

#include "network/server.h"
#include "network/server-player.h"
#include "network/server-npc.h"
#include "network/server-headless-world.h"
#include "network/server-contact.h"
#include "network/server-gamemode.h"
#include "network/simulation-constants.h"
#include "combat/projectile-simulation.h"
#include "entities/actor-body.h"
#include "entities/actor-part-transforms.h"
#include "entities/player-avatar-animations.h"
#include "debug/structured-log.h"
#include "physics/collision-primitives.h"
#include "physics/physical-entity.h"
#include "devtools/terminal.h"
#include "worldproject/world-project-store.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace AimTools {
namespace {

using Players = std::unordered_map<uint32_t, MimitaNet::ServerPlayer>;
using Npcs = std::unordered_map<uint32_t, MimitaNet::ServerNpc>;
using Json = nlohmann::json;

constexpr uint32_t kPlayerKeyBit = 0x80000000u;
constexpr float kTickDt = 1.0f / 60.0f;
constexpr uint32_t kPullAuthoritySettleTicks = 48;

uint64_t authoritativeNowMs()
{
    using namespace std::chrono;
    return static_cast<uint64_t>(
        duration_cast<milliseconds>(steady_clock::now().time_since_epoch())
            .count());
}

uint64_t actorKey(uint32_t id, bool isNpc)
{
    return static_cast<uint64_t>(id) | (isNpc ? (uint64_t)kPlayerKeyBit : 0ull);
}
bool keyIsNpc(uint64_t key) { return (key & kPlayerKeyBit) != 0; }
uint32_t keyId(uint64_t key) { return static_cast<uint32_t>(key & ~kPlayerKeyBit); }

Json v3(const glm::vec3& v) { return Json::array({v.x, v.y, v.z}); }

bool asVec3(const Json& j, glm::vec3& out)
{
    if (j.is_array() && j.size() >= 3 && j[0].is_number() &&
        j[1].is_number() && j[2].is_number()) {
        out = glm::vec3(j[0].get<float>(), j[1].get<float>(),
                        j[2].get<float>());
        return std::isfinite(out.x) && std::isfinite(out.y) &&
               std::isfinite(out.z);
    }
    if (j.is_object()) {
        out = glm::vec3(j.value("x", 0.0f), j.value("y", 0.0f),
                        j.value("z", 0.0f));
        return std::isfinite(out.x) && std::isfinite(out.y) &&
               std::isfinite(out.z);
    }
    return false;
}

struct ToolConfig
{
    std::string id;
    uint64_t revision = 0;
    Json raw = Json::object();
    // beam
    float beamRange = 200.0f;
    float beamWidth = 0.05f;
    int beamDamage = 1;
    int clip = 999;
    int reserve = 9999;
    glm::vec3 beamColor{0.45f, 0.80f, 1.0f};
    // scoped
    int chargeTicks = 60;
    float fovScale = 0.5f;
    float sensitivityScale = 0.5f;
    float speedScale = 0.5f;
    float bodyMin = 15.0f;
    float bodyMax = 75.0f;
    float headMin = 45.0f;
    float headMax = 225.0f;
    // bow
    float minSpeed = 10.0f;
    float maxSpeed = 50.0f;
    float bowBodyMin = 20.0f;
    float bowBodyMax = 80.0f;
    float bowHeadMin = 50.0f;
    float bowHeadMax = 200.0f;
    float radius = 0.15f;
    float gravity = 9.81f;
    int stuckVisualTicks = 60;
    // grapple
    float maxPullSpeed = 50.0f;
    float hookSpeed = 35.0f;
    float hookRadius = 0.15f;
    float hookGravity = 9.81f;
    float maxDistance = 120.0f;
    float detachDistance = 1.25f;
    glm::vec3 bowColor{1.0f, 0.85f, 0.2f};
    glm::vec3 grappleColor{0.8f, 0.8f, 0.9f};
};

std::string canonicalTool(const std::string& raw)
{
    if (raw == "beam" || raw == "railgun" || raw == "hitscan") return "beam";
    if (raw == "scoped" || raw == "scope" || raw == "sniper" ||
        raw == "widowmaker" || raw == "aim_scoped") return "scoped";
    if (raw == "bow" || raw == "hanzo" || raw == "arrow") return "bow";
    if (raw == "grapple" || raw == "grapple_hook" || raw == "hook") return "grapple";
    return {};
}

ToolConfig defaultConfig(const std::string& id)
{
    ToolConfig c;
    c.id = id;
    if (id == "beam") {
        c.clip = 999999;
        c.reserve = 999999;
        c.beamDamage = 1;
    }
    return c;
}

bool readFloat(const Json& spec, const char* key, float& out, float lo,
               float hi, std::string& error)
{
    if (!spec.contains(key)) return true;
    if (!spec[key].is_number()) {
        error = std::string(key) + " must be a number";
        return false;
    }
    const float value = spec[key].get<float>();
    if (!std::isfinite(value) || value < lo || value > hi) {
        error = std::string(key) + " out of range";
        return false;
    }
    out = value;
    return true;
}

bool readInt(const Json& spec, const char* key, int& out, int lo, int hi,
             std::string& error)
{
    if (!spec.contains(key)) return true;
    if (!spec[key].is_number()) {
        error = std::string(key) + " must be a number";
        return false;
    }
    const double value = spec[key].get<double>();
    if (!std::isfinite(value) || value < (double)lo || value > (double)hi) {
        error = std::string(key) + " out of range";
        return false;
    }
    out = static_cast<int>(std::lround(value));
    return true;
}

bool readColor(const Json& spec, const char* key, glm::vec3& out,
               std::string& error)
{
    if (!spec.contains(key)) return true;
    glm::vec3 c;
    if (!asVec3(spec[key], c)) {
        error = std::string(key) + " must be [r,g,b]";
        return false;
    }
    out = glm::clamp(c, glm::vec3(0.0f), glm::vec3(1.0f));
    return true;
}

bool parseConfig(const std::string& canonical, const Json& spec,
                 ToolConfig& out, std::string& error)
{
    if (!spec.is_object()) {
        error = "spec must be a table";
        return false;
    }
    ToolConfig c = defaultConfig(canonical);
    c.raw = spec;
    if (canonical == "beam") {
        if (!readFloat(spec, "range", c.beamRange, 1.0f, 1000.0f, error) ||
            !readFloat(spec, "width", c.beamWidth, 0.001f, 2.0f, error) ||
            !readInt(spec, "damage_per_tick", c.beamDamage, 1, 100, error) ||
            !readInt(spec, "clip", c.clip, 1, 1000000, error) ||
            !readInt(spec, "reserve", c.reserve, 0, 1000000, error) ||
            !readColor(spec, "color", c.beamColor, error))
            return false;
    } else if (canonical == "scoped") {
        if (!readInt(spec, "charge_ticks", c.chargeTicks, 1, 600, error) ||
            !readFloat(spec, "fov_scale", c.fovScale, 0.05f, 1.0f, error) ||
            !readFloat(spec, "sensitivity_scale", c.sensitivityScale, 0.05f, 1.0f, error) ||
            !readFloat(spec, "speed_scale", c.speedScale, 0.05f, 1.0f, error) ||
            !readFloat(spec, "body_min", c.bodyMin, 1.0f, 2000.0f, error) ||
            !readFloat(spec, "body_max", c.bodyMax, 1.0f, 2000.0f, error) ||
            !readFloat(spec, "head_min", c.headMin, 1.0f, 4000.0f, error) ||
            !readFloat(spec, "head_max", c.headMax, 1.0f, 4000.0f, error) ||
            !readInt(spec, "clip", c.clip, 1, 1000000, error) ||
            !readInt(spec, "reserve", c.reserve, 0, 1000000, error))
            return false;
        if (c.bodyMax < c.bodyMin || c.headMax < c.headMin) {
            error = "max damage must be >= min damage";
            return false;
        }
    } else if (canonical == "bow") {
        if (!readInt(spec, "charge_ticks", c.chargeTicks, 1, 600, error) ||
            !readFloat(spec, "min_speed", c.minSpeed, 1.0f, 200.0f, error) ||
            !readFloat(spec, "max_speed", c.maxSpeed, 1.0f, 400.0f, error) ||
            !readFloat(spec, "body_min", c.bowBodyMin, 1.0f, 2000.0f, error) ||
            !readFloat(spec, "body_max", c.bowBodyMax, 1.0f, 2000.0f, error) ||
            !readFloat(spec, "head_min", c.bowHeadMin, 1.0f, 4000.0f, error) ||
            !readFloat(spec, "head_max", c.bowHeadMax, 1.0f, 4000.0f, error) ||
            !readFloat(spec, "radius", c.radius, 0.01f, 2.0f, error) ||
            !readFloat(spec, "gravity", c.gravity, 0.0f, 200.0f, error) ||
            !readInt(spec, "stuck_visual_ticks", c.stuckVisualTicks, 1, 600, error) ||
            !readInt(spec, "clip", c.clip, 1, 1000000, error) ||
            !readInt(spec, "reserve", c.reserve, 0, 1000000, error) ||
            !readColor(spec, "color", c.bowColor, error))
            return false;
        if (c.maxSpeed < c.minSpeed) {
            error = "max_speed must be >= min_speed";
            return false;
        }
        if (c.bowBodyMax < c.bowBodyMin || c.bowHeadMax < c.bowHeadMin) {
            error = "max damage must be >= min damage";
            return false;
        }
    } else if (canonical == "grapple") {
        if (!readFloat(spec, "max_speed", c.maxPullSpeed, 1.0f, 300.0f, error) ||
            !readFloat(spec, "hook_speed", c.hookSpeed, 1.0f, 300.0f, error) ||
            !readFloat(spec, "hook_radius", c.hookRadius, 0.01f, 1.0f, error) ||
            !readFloat(spec, "gravity", c.hookGravity, 0.0f, 200.0f, error) ||
            !readFloat(spec, "max_distance", c.maxDistance, 1.0f, 500.0f, error) ||
            !readFloat(spec, "detach_distance", c.detachDistance, 0.1f, 10.0f, error) ||
            !readColor(spec, "color", c.grappleColor, error))
            return false;
    }
    out = c;
    return true;
}

struct GrappleState
{
    enum class Phase : uint8_t { Idle, Flying, Attached };
    Phase phase = Phase::Idle;
    uint32_t hookId = 0;
    glm::vec3 pos{0.0f};
    glm::vec3 prevPos{0.0f};
    glm::vec3 vel{0.0f};
    float radius = 0.15f;
    float gravity = 9.81f;
    float travelled = 0.0f;
    uint32_t launchTick = 0;
    bool anchorIsActor = false;
    bool anchorIsNpc = false;
    uint32_t anchorActorId = 0;
    uint32_t anchorGeneration = 0;
    glm::vec3 anchorOffset{0.0f};
    glm::vec3 anchorPoint{0.0f};
    uint32_t contactId = 0;
    uint32_t attachedTick = 0;
    bool pullActive = false;
    float lastSpeed = 0.0f;
};

struct ActorState
{
    uint32_t actorId = 0;
    bool isNpc = false;
    std::string tool;
    int clip = 0;
    int reserve = 0;
    bool scripted = false;
    bool debugOverride = false;
    ToolActionInput action;
    uint32_t actionRemainingTicks = 0;
    bool autoFireHeld = false;
    bool alive = true;
    uint32_t spawnMarker = 0;
    glm::vec3 lastOwnerPos{0.0f};
    bool hasLastOwnerPos = false;
    // scope
    bool scoped = false;
    int charge = 0;
    uint32_t scopeStartTick = 0;
    // bow
    bool bowCharging = false;
    int bowCharge = 0;
    uint32_t bowStartTick = 0;
    // beam visual
    bool beamActive = false;
    std::string beamRayId;
    glm::vec3 beamOrigin{0.0f};
    glm::vec3 beamEnd{0.0f};
    uint64_t beamSerial = 0;
    // grapple
    GrappleState grapple;
    // modifiers
    ActorModifiers toolMods;
    bool hasToolMods = false;
    std::string toolModReason;
    ActorModifiers explicitMods;
    bool hasExplicitMods = false;
    std::string explicitModReason;
    ActorModifiers appliedMods;
    bool hasAppliedMods = false;
    uint64_t actionSerial = 0;
};

struct ToolProjectile
{
    uint32_t id = 0;
    uint64_t ownerKey = 0;
    uint32_t ownerId = 0;
    bool ownerIsNpc = false;
    std::string tool = "bow";
    glm::vec3 position{0.0f};
    glm::vec3 previousPosition{0.0f};
    glm::vec3 velocity{0.0f};
    float radius = 0.15f;
    float gravity = 9.81f;
    float lifetime = 12.0f;
    float age = 0.0f;
    uint32_t spawnTick = 0;
    int chargeTicks = 0;
    int damageBody = 0;
    int damageHead = 0;
    bool stuck = false;
    bool resolved = false;
    bool expired = false;
    uint32_t stuckTick = 0;
    int stuckVisualTicks = 60;
    bool anchorIsActor = false;
    bool anchorIsNpc = false;
    uint32_t anchorActorId = 0;
    uint32_t anchorGeneration = 0;
    glm::vec3 anchorOffset{0.0f};
    std::string damageId;
    std::string hitKind;
    uint32_t hitActorId = 0;
    bool hitActorIsNpc = false;
    glm::vec3 contactPoint{0.0f};
    bool duplicateEmitted = false;
    bool tunnelEmitted = false;
    glm::vec3 color{1.0f, 0.85f, 0.2f};
};

struct PullAuthorityHold
{
    bool attached = false;
    glm::vec3 position{0.0f};
    uint32_t settleTicks = 0;
};

struct RuntimeState
{
    std::unordered_map<std::string, ToolConfig> configs;
    uint64_t configRevision = 0;
    std::unordered_map<uint64_t, ActorState> actors;
    // Authoritative player positions while grapple pull and its post-release
    // settle window are active. Keyed independently of ActorState so unequip
    // or tool change cannot release the client back to a stale position.
    std::unordered_map<uint64_t, PullAuthorityHold> pullHolds;
    std::unordered_map<uint32_t, ToolProjectile> projectiles;
    uint32_t nextProjectileId = 1;
    uint32_t nextGrappleId = 1;
    uint32_t nextDamageSerial = 1;
    Players* players = nullptr;
    Npcs* npcs = nullptr;
    const MimitaNet::HeadlessWorld* world = nullptr;
    uint32_t tick = 0;
    uint64_t visualRevision = 0;
    bool visualsDirty = true;
    std::deque<Json> pendingEvents;
    std::function<void(const std::string&, const Json&)> eventSink;
    std::unordered_set<std::string> damageIds;
    std::deque<std::string> damageIdOrder;
    float clientFovScale = 1.0f;
    float clientSensitivityScale = 1.0f;
    uint32_t clientModifierActorId = 0;
};

RuntimeState& rt()
{
    static RuntimeState state;
    if (state.configs.empty()) {
        for (const char* id : {"beam", "scoped", "bow", "grapple"})
            state.configs[id] = defaultConfig(id);
    }
    return state;
}

void updateVisualRevision()
{
    RuntimeState& s = rt();
    ++s.visualRevision;
    s.visualsDirty = true;
}

void emitEvent(const std::string& name, const Json& fieldsIn,
               const std::string& correlation = {})
{
    RuntimeState& s = rt();
    Json fields = fieldsIn.is_object() ? fieldsIn : Json::object();
    if (!fields.contains("tick")) fields["tick"] = s.tick;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important, name,
        correlation, "", s.tick, fields, __FILE__, __LINE__, __FUNCTION__);
    if (s.pendingEvents.size() < 8192)
        s.pendingEvents.push_back(Json{{"event", name}, {"fields", fields}});
    if (s.eventSink) {
        try { s.eventSink(name, fields); } catch (...) {}
    }
}

const char* actorKindName(bool isNpc) { return isNpc ? "npc" : "player"; }

Json actorFields(uint32_t id, bool isNpc)
{
    return Json{{"actor_id", id}, {"actor_kind", actorKindName(isNpc)},
                {"owner_id", id}, {"owner_kind", actorKindName(isNpc)}};
}

MimitaNet::ServerPlayer* findPlayer(uint32_t id)
{
    RuntimeState& s = rt();
    if (!s.players) return nullptr;
    auto it = s.players->find(id);
    return it == s.players->end() ? nullptr : &it->second;
}

MimitaNet::ServerNpc* findNpc(uint32_t id)
{
    RuntimeState& s = rt();
    if (!s.npcs) return nullptr;
    auto it = s.npcs->find(id);
    return it == s.npcs->end() ? nullptr : &it->second;
}

bool actorAlive(uint32_t id, bool isNpc)
{
    if (isNpc) {
        auto* npc = findNpc(id);
        return npc && npc->health > 0;
    }
    auto* p = findPlayer(id);
    return p && !p->dead;
}

glm::vec3 actorPos(uint32_t id, bool isNpc)
{
    if (isNpc) {
        auto* npc = findNpc(id);
        return npc ? npc->pos : glm::vec3(0.0f);
    }
    auto* p = findPlayer(id);
    return p ? p->pos : glm::vec3(0.0f);
}

float crouchScaleForPlayer(const MimitaNet::ServerPlayer& p)
{
    const bool crouching = p.input.crouchHeld ||
        (p.inputStateFlags & MimitaNet::NET_STATE_CROUCHING) != 0;
    if (!crouching) return 1.0f;
    return std::clamp(animationRuntimeSettings().crouchHeightScale, 0.1f, 1.0f);
}

glm::vec3 actorEye(uint32_t id, bool isNpc)
{
    const float eyeStanding = MimitaNet::PLAYER_HEIGHT * 0.52f;
    if (isNpc) {
        auto* npc = findNpc(id);
        return npc ? npc->pos + glm::vec3(0.0f, 0.0f, eyeStanding)
                   : glm::vec3(0.0f);
    }
    auto* p = findPlayer(id);
    if (!p) return glm::vec3(0.0f);
    return p->pos + glm::vec3(0.0f, 0.0f,
                              eyeStanding * crouchScaleForPlayer(*p));
}

glm::vec3 actorForward(uint32_t id, bool isNpc)
{
    if (isNpc) {
        auto* npc = findNpc(id);
        if (!npc) return glm::vec3(1.0f, 0.0f, 0.0f);
        glm::vec3 f = npc->aim;
        if (glm::length(f) < 1e-5f)
            f = glm::vec3(std::cos(npc->yaw), std::sin(npc->yaw), 0.0f);
        if (glm::length(f) < 1e-5f) f = glm::vec3(1.0f, 0.0f, 0.0f);
        return glm::normalize(f);
    }
    auto* p = findPlayer(id);
    if (!p) return glm::vec3(1.0f, 0.0f, 0.0f);
    glm::vec3 f = p->input.camForward;
    if (glm::dot(f, f) < 1e-6f) {
        const float yaw = glm::radians(p->yaw);
        f = glm::vec3(std::cos(yaw), std::sin(yaw), 0.0f);
    }
    if (glm::dot(f, f) < 1e-6f) f = glm::vec3(1.0f, 0.0f, 0.0f);
    return glm::normalize(f);
}

std::string actorPartName(ActorBodyPart part)
{
    const char* name = actorBodyPartName(part);
    return name ? std::string(name) : std::string("torso");
}

std::string regionName(ActorBodyPart part)
{
    return part == ActorBodyPart::Head ? "head" : "body";
}

ActorBodyPart parseBodyPart(const std::string& name)
{
    if (name.empty()) return ActorBodyPart::Unknown;
    if (name == "head") return ActorBodyPart::Head;
    if (name == "body") return ActorBodyPart::Torso;
    ActorBodyPart part = actorBodyPartFromName(name);
    return part;
}

bool actorBodyBoxes(uint32_t id, bool isNpc,
                    std::vector<std::array<glm::vec3, 3>>& out)
{
    out.clear();
    if (!isNpc) {
        if (auto* player = findPlayer(id)) {
            std::vector<ActorParts::PrimitivePoseBox> poseBoxes;
            if (ActorParts::buildPlayerCharacterPoseBoxes(
                    id, player->pos, player->yaw, rt().tick, poseBoxes)) {
                for (const ActorParts::PrimitivePoseBox& box : poseBoxes) {
                    const ActorBodyPart part =
                        actorBodyPartFromName(box.name);
                    out.push_back({box.center, box.half,
                                   glm::vec3((float)part, 0.0f, 0.0f)});
                }
                return !out.empty();
            }
        }
    }
    if (isNpc) {
        auto* npc = findNpc(id);
        if (!npc) return false;
        for (uint8_t i = 0; i < npc->bodyPartCount && i < npc->bodyParts.size(); ++i) {
            const auto& part = npc->bodyParts[i];
            const ActorBodyPart actorPart = part.actorPart != 0xFF
                ? static_cast<ActorBodyPart>(part.actorPart)
                : ActorBodyPart::Torso;
            if (part.actorPart != 0xFF && npc->body.destroyed(actorPart))
                continue;
            out.push_back({glm::vec3(part.cx, part.cy, part.cz),
                           glm::vec3(part.hx, part.hy, part.hz),
                           glm::vec3((float)part.actorPart, 0.0f, 0.0f)});
        }
    }
    if (out.empty()) {
        const auto* tpl = MimitaNet::standardPlayerBodyTemplate();
        if (!tpl) return false;
        const float scale = isNpc ? (findNpc(id) ? std::max(findNpc(id)->sizeScale, 0.001f) : 1.0f)
                                  : 1.0f;
        // ServerNpc.yaw is radians; ServerPlayer.yaw is degrees (camera yaw).
        const float yaw = isNpc ? (findNpc(id) ? findNpc(id)->yaw : 0.0f)
                                : glm::radians(findPlayer(id) ? findPlayer(id)->yaw : 0.0f);
        const glm::vec3 pos = actorPos(id, isNpc);
        const float c = std::cos(yaw);
        const float s = std::sin(yaw);
        for (const auto& part : *tpl) {
            const ActorBodyPart actorPart = part.actorPart != 0xFF
                ? static_cast<ActorBodyPart>(part.actorPart)
                : ActorBodyPart::Torso;
            if (!isNpc && findPlayer(id) &&
                findPlayer(id)->body.destroyed(actorPart))
                continue;
            if (isNpc && findNpc(id) && findNpc(id)->body.destroyed(actorPart))
                continue;
            const glm::vec3 offset(part.offset.x * c - part.offset.y * s,
                                   part.offset.x * s + part.offset.y * c,
                                   part.offset.z);
            out.push_back({pos + offset * scale, part.half * scale,
                           glm::vec3((float)part.actorPart, 0.0f, 0.0f)});
        }
    }
    return !out.empty();
}

bool rayAabb(const glm::vec3& origin, const glm::vec3& dir,
             const glm::vec3& center, const glm::vec3& half,
             float maxDist, float& outT, glm::vec3& outNormal)
{
    float tmin = 0.0f;
    float tmax = maxDist;
    int hitAxis = -1;
    float hitSign = 1.0f;
    for (int axis = 0; axis < 3; ++axis) {
        const float o = (&origin.x)[axis];
        const float d = (&dir.x)[axis];
        const float c = (&center.x)[axis];
        const float h = (&half.x)[axis];
        if (std::fabs(d) < 1e-7f) {
            if (o < c - h || o > c + h) return false;
            continue;
        }
        float t1 = (c - h - o) / d;
        float t2 = (c + h - o) / d;
        float sign = -1.0f;
        if (t1 > t2) { std::swap(t1, t2); sign = 1.0f; }
        if (t1 > tmin) {
            tmin = t1;
            hitAxis = axis;
            hitSign = sign;
        }
        tmax = std::min(tmax, t2);
        if (tmin > tmax) return false;
    }
    if (tmin < 0.0f || tmin > maxDist) return false;
    outT = tmin;
    outNormal = glm::vec3(0.0f);
    if (hitAxis >= 0) {
        if (hitAxis == 0) outNormal.x = hitSign;
        else if (hitAxis == 1) outNormal.y = hitSign;
        else outNormal.z = hitSign;
    } else {
        outNormal = -dir;
    }
    return true;
}

void emitDuplicateDamage(const DamageSpec& spec, uint32_t tick)
{
    std::string name = "luau.tool.duplicate_damage";
    if (spec.toolId == "beam") name = "luau.tool.beam.duplicate_damage";
    else if (spec.toolId == "bow" || spec.toolId == "projectile")
        name = "luau.tool.projectile.duplicate_damage";
    else if (spec.toolId == "scoped")
        name = "luau.tool.scope.damage_mismatch";
    Json fields = actorFields(spec.attackerId, spec.attackerIsNpc);
    fields["tool"] = spec.toolId;
    fields["damage_id"] = spec.damageId;
    fields["victim_id"] = spec.victimId;
    fields["victim_kind"] = actorKindName(spec.victimIsNpc);
    fields["tick"] = tick;
    fields["reason"] = "duplicate_damage_id";
    emitEvent(name, fields, spec.damageId);
}

void emitModifiersIfChanged(ActorState& st, uint32_t tick, const std::string& reason)
{
    ActorModifiers m;
    m.speedScale = 1.0f;
    m.fovScale = 1.0f;
    m.sensitivityScale = 1.0f;
    if (st.hasToolMods) {
        m.speedScale *= st.toolMods.speedScale;
        m.fovScale *= st.toolMods.fovScale;
        m.sensitivityScale *= st.toolMods.sensitivityScale;
    }
    if (st.hasExplicitMods) {
        m.speedScale *= st.explicitMods.speedScale;
        m.fovScale *= st.explicitMods.fovScale;
        m.sensitivityScale *= st.explicitMods.sensitivityScale;
    }
    const bool changed = !st.hasAppliedMods ||
        std::fabs(st.appliedMods.speedScale - m.speedScale) > 1e-4f ||
        std::fabs(st.appliedMods.fovScale - m.fovScale) > 1e-4f ||
        std::fabs(st.appliedMods.sensitivityScale - m.sensitivityScale) > 1e-4f;
    if (!changed) return;
    st.appliedMods = m;
    st.hasAppliedMods = true;
    Json fields = actorFields(st.actorId, st.isNpc);
    fields["tool"] = st.tool;
    fields["speed_scale"] = m.speedScale;
    fields["movement_speed_scale"] = m.speedScale;
    fields["fov_scale"] = m.fovScale;
    fields["sensitivity_scale"] = m.sensitivityScale;
    fields["reason"] = reason;
    fields["tick"] = tick;
    emitEvent("luau.tool.modifiers", fields,
              std::to_string(st.actorId) + ":" + reason);
    updateVisualRevision();
    if (!st.isNpc && st.actorId == rt().clientModifierActorId) {
        // Server-side local player presentation reconcile (listen server).
        rt().clientFovScale = m.fovScale;
        rt().clientSensitivityScale = m.sensitivityScale;
    }
}

void clearToolModifiers(ActorState& st)
{
    st.hasToolMods = false;
    st.toolMods = ActorModifiers{};
    st.toolModReason.clear();
}

void clearBeamVisual(ActorState& st)
{
    if (st.beamActive) {
        st.beamActive = false;
        updateVisualRevision();
    }
}

void setPullAuthorityHold(uint64_t key, const glm::vec3& pos, bool attached)
{
    PullAuthorityHold& hold = rt().pullHolds[key];
    hold.attached = attached;
    hold.position = pos;
    hold.settleTicks = 0;
}

void clearPullAuthorityHold(uint64_t key, bool clearPlayerAck)
{
    RuntimeState& s = rt();
    auto found = s.pullHolds.find(key);
    if (found == s.pullHolds.end()) return;
    s.pullHolds.erase(found);
    if (!clearPlayerAck || keyIsNpc(key) || !s.players) return;
    auto it = s.players->find(keyId(key));
    if (it == s.players->end()) return;
    it->second.awaitingAuthoritativeTransformAck = false;
    it->second.positionCorrectionPending = false;
}

void applyPullAuthorityHolds()
{
    RuntimeState& s = rt();
    if (!s.players) return;
    for (auto it = s.pullHolds.begin(); it != s.pullHolds.end();) {
        PullAuthorityHold& hold = it->second;
        MimitaNet::ServerPlayer* p = findPlayer(keyId(it->first));
        if (!p || p->dead || (!hold.attached && hold.settleTicks == 0)) {
            if (p && p->dead) {
                p->awaitingAuthoritativeTransformAck = false;
                p->positionCorrectionPending = false;
            }
            it = s.pullHolds.erase(it);
            continue;
        }
        if (hold.attached) {
            // tickGrapple already moved the owner this tick; keep the exact
            // post-collision authoritative position.
            hold.position = p->pos;
        } else {
            // Hold the release position while the client eases its predicted
            // body to the authoritative final point, preventing a snap back.
            p->pos = hold.position;
            p->vel = glm::vec3(0.0f);
            p->movement.position = p->pos;
            p->movement.baseVelocity = glm::vec3(0.0f);
            p->movement.externalImpulse = glm::vec3(0.0f);
            p->onGround = true;
        }
        // Reuse the existing authoritative-transform acknowledgement gate so
        // the next client movement report cannot overwrite the pulled pose.
        p->awaitingAuthoritativeTransformAck = true;
        p->authoritativeTransformPosition = hold.position;
        p->authoritativeTransformEpoch = p->transformEpoch;
        p->authoritativeTransformAssignedMs = authoritativeNowMs();
        p->positionCorrectionPending = true;
        if (!hold.attached) {
            --hold.settleTicks;
            if (hold.settleTicks == 0) {
                // Leave the final ack flag in place for the next report; the
                // hold itself no longer needs to pin the player.
                it = s.pullHolds.erase(it);
                continue;
            }
        }
        ++it;
    }
}

void releaseGrapple(ActorState& st, uint32_t tick, const std::string& reason)
{
    if (st.grapple.phase == GrappleState::Phase::Idle) return;
    const uint32_t contact = st.grapple.contactId;
    const uint32_t hookId = st.grapple.hookId;
    const bool wasAttached = st.grapple.phase == GrappleState::Phase::Attached;
    const uint64_t key = actorKey(st.actorId, st.isNpc);
    auto holdIt = rt().pullHolds.find(key);
    if (holdIt != rt().pullHolds.end()) {
        const bool keepSettle =
            !st.isNpc && actorAlive(st.actorId, false) &&
            reason != "respawn" && reason != "cleanup" && reason != "shutdown" &&
            reason != "disconnect" && reason != "death";
        MimitaNet::ServerPlayer* player = st.isNpc ? nullptr : findPlayer(st.actorId);
        if (keepSettle && player) {
            holdIt->second.attached = false;
            holdIt->second.position = player->pos;
            holdIt->second.settleTicks = kPullAuthoritySettleTicks;
        } else {
            clearPullAuthorityHold(key, true);
        }
    }
    st.grapple = GrappleState{};
    Json fields = actorFields(st.actorId, st.isNpc);
    fields["tool"] = "grapple";
    fields["reason"] = reason;
    fields["contact_id"] = contact;
    fields["hook_id"] = hookId;
    fields["was_attached"] = wasAttached;
    fields["tick"] = tick;
    fields["visual_cleaned"] = true;
    emitEvent("luau.tool.grapple.released", fields, std::to_string(hookId));
    updateVisualRevision();
}

void cancelActiveEffects(ActorState& st, uint32_t tick, const std::string& reason)
{
    if (st.tool == "bow" && (st.bowCharging || st.bowCharge > 0)) {
        Json fields = actorFields(st.actorId, st.isNpc);
        fields["tool"] = "bow";
        fields["reason"] = reason;
        fields["charge_ticks"] = st.bowCharge;
        fields["fired"] = false;
        fields["tick"] = tick;
        emitEvent("luau.tool.bow.cancelled", fields);
    }
    st.bowCharging = false;
    st.bowCharge = 0;
    if (st.scoped || st.charge != 0) {
        st.scoped = false;
        st.charge = 0;
        Json fields = actorFields(st.actorId, st.isNpc);
        fields["tool"] = st.tool;
        fields["active"] = false;
        fields["reason"] = reason;
        fields["charge_ticks"] = 0;
        fields["speed_scale"] = 1.0f;
        fields["fov_scale"] = 1.0f;
        fields["sensitivity_scale"] = 1.0f;
        fields["tick"] = tick;
        emitEvent("luau.tool.scope.changed", fields);
    }
    clearBeamVisual(st);
    releaseGrapple(st, tick, reason);
    clearToolModifiers(st);
    emitModifiersIfChanged(st, tick, reason);
    // Cancel projectiles owned by this actor.
    RuntimeState& s = rt();
    for (auto& kv : s.projectiles) {
        ToolProjectile& p = kv.second;
        if (p.ownerKey != actorKey(st.actorId, st.isNpc) || p.expired) continue;
        p.expired = true;
        Json fields = actorFields(st.actorId, st.isNpc);
        fields["tool"] = p.tool;
        fields["projectile_id"] = p.id;
        fields["id"] = p.id;
        fields["reason"] = reason;
        fields["tick"] = tick;
        emitEvent("luau.tool.projectile.expired", fields,
                  std::to_string(p.id));
    }
    updateVisualRevision();
}

void removeDamageId(const std::string& id)
{
    RuntimeState& s = rt();
    s.damageIds.erase(id);
}

void clearActorDamageIds(uint64_t key)
{
    RuntimeState& s = rt();
    const std::string prefix = "beam:" + std::to_string(key) + ":";
    const std::string scopePrefix = "scoped:" + std::to_string(key) + ":";
    for (auto it = s.damageIds.begin(); it != s.damageIds.end(); ) {
        if (it->rfind(prefix, 0) == 0 || it->rfind(scopePrefix, 0) == 0)
            it = s.damageIds.erase(it);
        else
            ++it;
    }
}

// ── Shared swept collision view for tool projectiles ────────────────────
class ToolProjectileWorldView final : public CollisionWorldView
{
public:
    ToolProjectileWorldView(const MimitaNet::HeadlessWorld& world,
                            Players& players, Npcs& npcs,
                            uint64_t ownerKey)
        : mWorld(world), mPlayers(players), mNpcs(npcs), mOwnerKey(ownerKey) {}

    void queryTrianglesSwept(const glm::vec3& from, const glm::vec3& to,
                             float radius, std::vector<int>& outIndices) const override
    {
        AABB bounds;
        bounds.min = glm::min(from, to) - glm::vec3(radius);
        bounds.max = glm::max(from, to) + glm::vec3(radius);
        MimitaNet::gatherHeadlessTrianglesForAABB(mWorld, bounds, radius * 0.1f,
                                                  outIndices);
        std::sort(outIndices.begin(), outIndices.end());
        outIndices.erase(std::unique(outIndices.begin(), outIndices.end()),
                         outIndices.end());
    }
    const CollisionTriangle& triangleAt(int index) const override
    {
        return mWorld.triangles[(size_t)index];
    }
    int triangleCount() const override { return (int)mWorld.triangles.size(); }

    void queryPlayerCapsulesSwept(const glm::vec3& from, const glm::vec3& to,
                                  float radius,
                                  std::vector<SweptPlayerCapsule>& out) const override
    {
        const uint64_t ownerKey = mOwnerKey;
        const bool ownerNpc = keyIsNpc(ownerKey);
        const uint32_t ownerId = keyId(ownerKey);
        const float actorRadius = std::max(0.25f, radius + 0.2f);
        for (const auto& kv : mPlayers) {
            const auto& p = kv.second;
            if (p.dead) continue;
            if (!ownerNpc && p.id == ownerId) continue;
            SweptPlayerCapsule c;
            c.playerId = p.id;
            c.spawnGeneration = p.spawnGeneration;
            c.a = p.pos + glm::vec3(0.0f, 0.0f, -MimitaNet::PLAYER_HEIGHT * 0.5f + actorRadius);
            c.b = p.pos + glm::vec3(0.0f, 0.0f, MimitaNet::PLAYER_HEIGHT * 0.5f - actorRadius);
            c.radius = actorRadius * 0.5f + MimitaNet::PLAYER_RADIUS * 0.5f;
            out.push_back(c);
        }
        for (const auto& kv : mNpcs) {
            const auto& n = kv.second;
            if (n.health <= 0) continue;
            if (ownerNpc && n.entityId == ownerId) continue;
            SweptPlayerCapsule c;
            c.playerId = n.entityId | kPlayerKeyBit;
            c.spawnGeneration = n.transformEpoch;
            c.a = n.pos + glm::vec3(0.0f, 0.0f, -MimitaNet::PLAYER_HEIGHT * 0.5f + actorRadius);
            c.b = n.pos + glm::vec3(0.0f, 0.0f, MimitaNet::PLAYER_HEIGHT * 0.5f - actorRadius);
            c.radius = actorRadius * 0.5f + MimitaNet::PLAYER_RADIUS * 0.5f;
            out.push_back(c);
        }
    }

private:
    const MimitaNet::HeadlessWorld& mWorld;
    Players& mPlayers;
    Npcs& mNpcs;
    uint64_t mOwnerKey;
};

struct ToolContact
{
    enum class Kind : uint8_t { None, World, Actor, Lifetime };
    Kind kind = Kind::None;
    glm::vec3 point{0.0f};
    glm::vec3 normal{0.0f, 0.0f, 1.0f};
    uint32_t actorId = 0;
    bool actorIsNpc = false;
    float travel = 0.0f;
};

ToolContact advanceToolProjectile(glm::vec3& position, glm::vec3& velocity,
                                  float radius, float gravity, float age,
                                  float lifetime, uint64_t ownerKey,
                                  const RuntimeState& s)
{
    ToolContact out;
    if (!s.world) return out;
    ProjectilePhysicsState state;
    state.position = position;
    state.velocity = velocity;
    state.age = age;
    ProjectilePhysicsConfig cfg;
    cfg.radius = radius;
    cfg.gravity = gravity;
    cfg.lifetime = lifetime;
    cfg.bounceEnabled = false;
    cfg.maxBounceCount = 0;
    cfg.passThroughWorld = false;
    ToolProjectileWorldView view(*s.world, *s.players, *s.npcs, ownerKey);
    ProjectileStepResult step = simulateProjectileTick(state, cfg, view, kTickDt);
    glm::vec3 oldPos = position;
    position = state.position;
    velocity = state.velocity;
    out.travel = glm::length(position - oldPos);
    out.point = step.hitPosition;
    out.normal = step.hitNormal;
    switch (step.type) {
    case ProjectileCollisionType::PlayerImpact: {
        out.kind = ToolContact::Kind::Actor;
        out.actorId = step.hitPlayerId & ~kPlayerKeyBit;
        out.actorIsNpc = (step.hitPlayerId & kPlayerKeyBit) != 0;
        break;
    }
    case ProjectileCollisionType::WorldImpact:
    case ProjectileCollisionType::WorldBounce:
    case ProjectileCollisionType::EntityImpact:
        out.kind = ToolContact::Kind::World;
        break;
    case ProjectileCollisionType::LifetimeExpired:
        out.kind = ToolContact::Kind::Lifetime;
        break;
    default:
        break;
    }
    return out;
}

// ── Attributed damage through the shared owner ──────────────────────────
bool applyDamageInternal(const DamageSpec& spec, DamageResult& out)
{
    RuntimeState& s = rt();
    out = DamageResult{};
    if (!s.players || !s.npcs) {
        out.reason = "server-context-missing";
        return false;
    }
    if (spec.damage <= 0) {
        out.reason = "non-positive-damage";
        return false;
    }
    if (spec.damageId.empty()) {
        out.reason = "missing-damage-id";
        return false;
    }
    if (spec.dedupe && s.damageIds.find(spec.damageId) != s.damageIds.end()) {
        out.duplicate = true;
        out.reason = "duplicate-damage-id";
        emitDuplicateDamage(spec, s.tick);
        return false;
    }
    MimitaNet::ServerActorDamageRequest req;
    req.attacker = MimitaNet::findServerActor(
        spec.attackerId,
        spec.attackerIsNpc ? MimitaNet::ServerActorKind::Npc
                           : MimitaNet::ServerActorKind::Player,
        *s.players, *s.npcs);
    req.victim = MimitaNet::findServerActor(
        spec.victimId,
        spec.victimIsNpc ? MimitaNet::ServerActorKind::Npc
                         : MimitaNet::ServerActorKind::Player,
        *s.players, *s.npcs);
    req.damage = spec.damage;
    req.knockback = spec.knockback;
    req.source = MimitaNet::ServerDamageSource::Hitscan;
    req.bodyPart = parseBodyPart(spec.bodyPart);
    req.hitPoint = spec.hitPoint;
    req.weaponId = spec.toolId;
    req.weaponDisplayName = spec.toolId;
    req.damageId = spec.damageId;
    req.toolId = spec.toolId;
    req.actionId = spec.actionId;
    req.serverTick = s.tick;
    req.correlationId = static_cast<uint64_t>(s.nextDamageSerial++);
    if (req.victim.kind == MimitaNet::ServerActorKind::Player && !req.victim.player) {
        out.reason = "victim-not-found";
        return false;
    }
    if (req.victim.kind == MimitaNet::ServerActorKind::Npc && !req.victim.npc) {
        out.reason = "victim-not-found";
        return false;
    }
    if (spec.attackerId != 0) {
        if ((req.attacker.kind == MimitaNet::ServerActorKind::Player && !req.attacker.player) ||
            (req.attacker.kind == MimitaNet::ServerActorKind::Npc && !req.attacker.npc)) {
            out.reason = "attacker-not-found";
            return false;
        }
    }
    const auto result = MimitaNet::applyActorDamage(*s.players, *s.npcs, req);
    out.applied = result.applied;
    out.reason = result.rejectionReason;
    out.healthBefore = result.healthBefore;
    out.healthAfter = result.healthAfter;
    out.killed = result.killed;
    out.bodyPart = actorPartName(result.bodyPart);
    out.damageApplied = result.applied
        ? (result.damageApplied > 0 ? result.damageApplied
                                    : std::max(0, result.healthBefore - result.healthAfter))
        : 0;
    if (result.applied) {
        if (spec.dedupe) {
            s.damageIds.insert(spec.damageId);
            s.damageIdOrder.push_back(spec.damageId);
            while (s.damageIdOrder.size() > 8192) {
                s.damageIds.erase(s.damageIdOrder.front());
                s.damageIdOrder.pop_front();
            }
        }
        Json fields = actorFields(spec.attackerId, spec.attackerIsNpc);
        fields["tool"] = spec.toolId;
        fields["damage_id"] = spec.damageId;
        fields["action_id"] = spec.actionId;
        fields["victim_id"] = spec.victimId;
        fields["victim_kind"] = actorKindName(spec.victimIsNpc);
        fields["body_part"] = out.bodyPart;
        fields["region"] = (out.bodyPart == "head") ? "head" : "body";
        fields["damage_requested"] = spec.damage;
        fields["damage_applied"] = out.damageApplied;
        fields["health_before"] = out.healthBefore;
        fields["health_after"] = out.healthAfter;
        fields["killed"] = out.killed;
        fields["tick"] = s.tick;
        emitEvent("luau.tool.damage.applied", fields, spec.damageId);
    } else if (result.rejectionReason != "friendly-fire") {
        Json fields = actorFields(spec.attackerId, spec.attackerIsNpc);
        fields["tool"] = spec.toolId;
        fields["damage_id"] = spec.damageId;
        fields["victim_id"] = spec.victimId;
        fields["victim_kind"] = actorKindName(spec.victimIsNpc);
        fields["damage_requested"] = spec.damage;
        fields["reason"] = result.rejectionReason.empty() ? "rejected" : result.rejectionReason;
        fields["tick"] = s.tick;
        emitEvent("luau.tool.damage.rejected", fields, spec.damageId);
    }
    return result.applied;
}

// ── Camera-accurate region query ────────────────────────────────────────
void raycastInternal(uint32_t selfId, bool selfIsNpc,
                     const glm::vec3& originIn, const glm::vec3& forwardIn,
                     float maxDistance, RaycastResult& out)
{
    RuntimeState& s = rt();
    out = RaycastResult{};
    glm::vec3 dir = forwardIn;
    if (glm::length(dir) < 1e-6f || !std::isfinite(dir.x) ||
        !std::isfinite(dir.y) || !std::isfinite(dir.z)) {
        dir = glm::vec3(0.0f, 1.0f, 0.0f);
    }
    dir = glm::normalize(dir);
    maxDistance = std::clamp(maxDistance, 0.01f, 2000.0f);
    if (s.world) {
        glm::vec3 hitPos(0.0f);
        glm::vec3 hitNormal(0.0f, 0.0f, 1.0f);
        if (MimitaNet::serverRaycastWorld(originIn, dir, maxDistance, *s.world,
                                          hitPos, hitNormal)) {
            out.worldHit = true;
            out.worldPoint = hitPos;
            out.worldNormal = hitNormal;
            out.worldDistance = glm::length(hitPos - originIn);
        }
    }
    std::vector<std::array<glm::vec3, 3>> boxes;
    auto considerActor = [&](uint32_t id, bool isNpc) {
        if (id == selfId && isNpc == selfIsNpc) return;
        if (!actorAlive(id, isNpc)) return;
        if (!actorBodyBoxes(id, isNpc, boxes)) return;
        float bestT = std::numeric_limits<float>::max();
        ActorBodyPart bestPart = ActorBodyPart::Torso;
        glm::vec3 bestPoint(0.0f);
        glm::vec3 bestNormal(0.0f);
        for (const auto& box : boxes) {
            float t = 0.0f;
            glm::vec3 n(0.0f);
            if (!rayAabb(originIn, dir, box[0], box[1], maxDistance, t, n))
                continue;
            if (t < bestT) {
                bestT = t;
                bestPart = box[2].x >= 0.0f && box[2].x < (float)ActorBodyPart::Count
                    ? static_cast<ActorBodyPart>((int)box[2].x)
                    : ActorBodyPart::Torso;
                bestPoint = originIn + dir * t;
                bestNormal = n;
            }
        }
        if (bestT == std::numeric_limits<float>::max()) return;
        RaycastActorHit hit;
        hit.actorId = id;
        hit.isNpc = isNpc;
        hit.bodyPart = actorPartName(bestPart);
        hit.head = bestPart == ActorBodyPart::Head;
        hit.point = bestPoint;
        hit.distance = bestT;
        out.allActors.push_back(hit);
        if (!out.worldHit || bestT <= out.worldDistance + 1e-3f) {
            out.actors.push_back(hit);
        }
    };
    if (s.players) {
        for (const auto& kv : *s.players) considerActor(kv.first, false);
    }
    if (s.npcs) {
        for (const auto& kv : *s.npcs) considerActor(kv.first, true);
    }
    auto cmp = [](const RaycastActorHit& a, const RaycastActorHit& b) {
        if (std::fabs(a.distance - b.distance) > 1e-5f)
            return a.distance < b.distance;
        if (a.isNpc != b.isNpc) return a.isNpc < b.isNpc;
        return a.actorId < b.actorId;
    };
    std::sort(out.allActors.begin(), out.allActors.end(), cmp);
    std::sort(out.actors.begin(), out.actors.end(), cmp);

    // Dynamic physical parts (mode-2 moving wall targets, props). Uses the
    // same transformed box/sphere pose that the server simulates and renders.
    for (const PhysicalEntity& entity : PhysicalEntitySystem::instance().entities()) {
        if (entity.serverDriven || entity.motion != PhysicalEntityMotion::Dynamic)
            continue;
        if (entity.halfExtents.x <= 0.0f || entity.halfExtents.y <= 0.0f ||
            entity.halfExtents.z <= 0.0f)
            continue;
        const glm::mat4 inverse = glm::inverse(entity.transform);
        const glm::vec3 localO = glm::vec3(inverse * glm::vec4(originIn, 1.0f));
        const glm::vec3 localD = glm::vec3(inverse * glm::vec4(dir, 0.0f));
        float tHit = -1.0f;
        glm::vec3 localNormal(0.0f);
        if (entity.shape == PhysicalEntityShape::Sphere) {
            const float radius = std::max({entity.halfExtents.x,
                                           entity.halfExtents.y,
                                           entity.halfExtents.z});
            const float b = glm::dot(localO, localD);
            const float c = glm::dot(localO, localO) - radius * radius;
            const float disc = b * b - c;
            if (disc < 0.0f) continue;
            const float s = std::sqrt(disc);
            float t = -b - s;
            if (t < 0.0f) t = -b + s;
            if (t < 0.0f || t > maxDistance) continue;
            const glm::vec3 hitLocal = localO + localD * t;
            localNormal = glm::length(hitLocal) > 1e-5f
                ? glm::normalize(hitLocal) : -glm::normalize(localD);
            tHit = glm::length((glm::vec3(entity.transform * glm::vec4(hitLocal, 1.0f))) - originIn);
            if (tHit > maxDistance) continue;
        } else {
            float tmin = 0.0f;
            float tmax = maxDistance;
            int axisHit = -1;
            float signHit = 1.0f;
            bool miss = false;
            for (int axis = 0; axis < 3 && !miss; ++axis) {
                const float o = (&localO.x)[axis];
                const float d = (&localD.x)[axis];
                const float half = (&entity.halfExtents.x)[axis];
                if (std::fabs(d) < 1e-7f) {
                    if (o < -half || o > half) miss = true;
                    continue;
                }
                float t1 = (-half - o) / d;
                float t2 = (half - o) / d;
                float sgn = -1.0f;
                if (t1 > t2) { std::swap(t1, t2); sgn = 1.0f; }
                if (t1 > tmin) { tmin = t1; axisHit = axis; signHit = sgn; }
                tmax = std::min(tmax, t2);
                if (tmin > tmax) miss = true;
            }
            if (miss || tmin <= 0.0f) continue;
            const glm::vec3 hitLocal = localO + localD * tmin;
            localNormal = glm::vec3(0.0f);
            if (axisHit == 0) localNormal.x = signHit;
            else if (axisHit == 1) localNormal.y = signHit;
            else if (axisHit == 2) localNormal.z = signHit;
            else localNormal = -glm::normalize(localD);
            const glm::vec3 worldPoint = glm::vec3(entity.transform * glm::vec4(hitLocal, 1.0f));
            tHit = glm::length(worldPoint - originIn);
            if (tHit > maxDistance) continue;
        }
        const glm::vec3 exactPoint = originIn + dir * tHit;
        const glm::vec3 worldNormal = glm::length(glm::vec3(
            glm::mat3(entity.transform) * localNormal)) > 1e-5f
            ? glm::normalize(glm::mat3(entity.transform) * localNormal)
            : -dir;
        RaycastPartHit hit;
        hit.partId = entity.id;
        hit.shape = entity.shape == PhysicalEntityShape::Sphere ? "sphere" :
                    entity.shape == PhysicalEntityShape::Box ? "box" : "other";
        hit.point = exactPoint;
        hit.normal = worldNormal;
        hit.distance = tHit;
        out.parts.push_back(hit);
    }
    std::sort(out.parts.begin(), out.parts.end(),
              [](const RaycastPartHit& a, const RaycastPartHit& b) {
                  if (std::fabs(a.distance - b.distance) > 1e-5f)
                      return a.distance < b.distance;
                  return a.partId < b.partId;
              });
}

// ── Tool fire helpers ───────────────────────────────────────────────────
int scopeDamageFor(const ToolConfig& cfg, bool head, int charge, bool scoped)
{
    if (!scoped) {
        return (int)std::lround(head ? cfg.headMin : cfg.bodyMin);
    }
    const float frac = cfg.chargeTicks > 1
        ? std::clamp((float)charge / (float)cfg.chargeTicks, 0.0f, 1.0f)
        : (charge > 0 ? 1.0f : 0.0f);
    const float lo = head ? cfg.headMin : cfg.bodyMin;
    const float hi = head ? cfg.headMax : cfg.bodyMax;
    return (int)std::lround(lo + (hi - lo) * frac);
}

int bowDamageFor(const ToolConfig& cfg, bool head, int charge)
{
    const float frac = cfg.chargeTicks > 1
        ? std::clamp((float)(charge - 1) / (float)(cfg.chargeTicks - 1), 0.0f, 1.0f)
        : 1.0f;
    const float lo = head ? cfg.bowHeadMin : cfg.bowBodyMin;
    const float hi = head ? cfg.bowHeadMax : cfg.bowBodyMax;
    return (int)std::lround(lo + (hi - lo) * frac);
}

float bowSpeedFor(const ToolConfig& cfg, int charge)
{
    const float frac = cfg.chargeTicks > 1
        ? std::clamp((float)(charge - 1) / (float)(cfg.chargeTicks - 1), 0.0f, 1.0f)
        : 1.0f;
    return cfg.minSpeed + (cfg.maxSpeed - cfg.minSpeed) * frac;
}

void fireScopedShot(ActorState& st, uint32_t tick)
{
    RuntimeState& s = rt();
    const ToolConfig& cfg = s.configs["scoped"];
    const bool scoped = st.scoped;
    const int chargeBefore = scoped ? st.charge : 0;
    const int chargeTicks = cfg.chargeTicks;
    auto reject = [&](const std::string& reason) {
        Json f = actorFields(st.actorId, st.isNpc);
        f["tool"] = "scoped";
        f["action"] = "fire";
        f["accepted"] = false;
        f["reason"] = reason;
        f["charge_ticks"] = chargeBefore;
        f["tick"] = tick;
        emitEvent("luau.tool.action", f);
        Json f2 = actorFields(st.actorId, st.isNpc);
        f2["tool"] = "scoped";
        f2["reason"] = reason;
        f2["charge_before"] = chargeBefore;
        f2["charge_after"] = 0;
        f2["tick"] = tick;
        emitEvent("luau.tool.scope.charge_invalid", f2);
    };
    if (st.clip <= 0) {
        reject("empty_clip");
        st.charge = 0;
        if (scoped) st.charge = 0;
        return;
    }
    if (scoped && (chargeBefore < 0 || chargeBefore > chargeTicks)) {
        Json f = actorFields(st.actorId, st.isNpc);
        f["tool"] = "scoped";
        f["reason"] = "charge_out_of_range";
        f["charge_before"] = chargeBefore;
        f["charge_ticks"] = chargeTicks;
        f["tick"] = tick;
        emitEvent("luau.tool.scope.charge_invalid", f);
        st.charge = 0;
        return;
    }
    --st.clip;
    st.charge = 0; // reset on the firing tick
    glm::vec3 origin(0.0f), forward(0.0f);
    std::string err;
    if (!cameraPoseForActor(st.actorId, st.isNpc, origin, forward, err)) {
        origin = actorEye(st.actorId, st.isNpc);
        forward = actorForward(st.actorId, st.isNpc);
    }
    RaycastResult ray;
    raycastInternal(st.actorId, st.isNpc, origin, forward, 500.0f, ray);
    bool hit = false;
    RaycastActorHit target;
    if (!ray.actors.empty()) {
        target = ray.actors.front();
        hit = true;
        if (!ray.parts.empty() &&
            ray.parts.front().distance < target.distance) {
            hit = false;
        }
    }
    const bool head = hit && target.head;
    const int damage = scopeDamageFor(cfg, head, chargeBefore, scoped);
    const std::string damageId = "scoped:" + std::to_string(actorKey(st.actorId, st.isNpc)) +
                                 ":" + std::to_string(tick);
    bool applied = false;
    DamageResult dmg;
    if (hit) {
        DamageSpec spec;
        spec.attackerId = st.actorId;
        spec.attackerIsNpc = st.isNpc;
        spec.victimId = target.actorId;
        spec.victimIsNpc = target.isNpc;
        spec.damage = damage;
        spec.bodyPart = target.bodyPart;
        spec.hitPoint = target.point;
        spec.damageId = damageId;
        spec.toolId = "scoped";
        spec.actionId = "scoped:" + std::to_string(st.actionSerial);
        spec.dedupe = true;
        applied = applyDamageInternal(spec, dmg);
        if (applied && dmg.damageApplied != damage) {
            Json f = actorFields(st.actorId, st.isNpc);
            f["tool"] = "scoped";
            f["damage_id"] = damageId;
            f["expected_damage"] = damage;
            f["actual_damage"] = dmg.damageApplied;
            f["charge_ticks"] = chargeBefore;
            f["region"] = head ? "head" : "body";
            f["tick"] = tick;
            emitEvent("luau.tool.scope.damage_mismatch", f, damageId);
        }
    }
    Json fired = actorFields(st.actorId, st.isNpc);
    fired["tool"] = "scoped";
    fired["charge_before"] = chargeBefore;
    fired["charge_after"] = 0;
    fired["charge_ticks"] = chargeTicks;
    fired["fraction"] = chargeTicks > 0 ? (float)chargeBefore / (float)chargeTicks : 0.0f;
    fired["scoped"] = scoped;
    fired["hit"] = hit;
    fired["region"] = head ? "head" : "body";
    fired["body_part"] = hit ? target.bodyPart : std::string();
    fired["target_id"] = hit ? target.actorId : 0u;
    fired["target_kind"] = hit ? actorKindName(target.isNpc) : "none";
    fired["distance_m"] = hit ? target.distance : 0.0f;
    fired["damage_id"] = damageId;
    fired["damage_requested"] = damage;
    fired["damage_applied"] = dmg.damageApplied;
    fired["applied"] = applied;
    fired["clip_after"] = st.clip;
    fired["reserve"] = st.reserve;
    fired["origin"] = v3(origin);
    fired["direction"] = v3(forward);
    fired["tick"] = tick;
    emitEvent("luau.tool.scope.fired", fired, damageId);
    Json punch = actorFields(st.actorId, st.isNpc);
    punch["cause"] = "fire";
    punch["client_id"] = st.isNpc ? 0u : st.actorId;
    punch["local_client"] = !st.isNpc;
    punch["amount"] = scoped ? (0.02f + 0.06f * (chargeTicks > 0
        ? (float)chargeBefore / (float)chargeTicks : 0.0f)) : 0.015f;
    punch["tick"] = tick;
    emitEvent("luau.tool.view_punch", punch, "fire:" + std::to_string(st.actorId));
}

void spawnBowProjectile(ActorState& st, uint32_t tick, int chargeTicks)
{
    RuntimeState& s = rt();
    const ToolConfig& cfg = s.configs["bow"];
    if (st.clip <= 0) {
        Json f = actorFields(st.actorId, st.isNpc);
        f["tool"] = "bow";
        f["reason"] = "empty_clip";
        f["charge_ticks"] = chargeTicks;
        f["fired"] = false;
        f["tick"] = tick;
        emitEvent("luau.tool.bow.cancelled", f);
        return;
    }
    glm::vec3 origin(0.0f), forward(0.0f);
    std::string err;
    if (!cameraPoseForActor(st.actorId, st.isNpc, origin, forward, err)) {
        origin = actorEye(st.actorId, st.isNpc);
        forward = actorForward(st.actorId, st.isNpc);
    }
    const float speed = bowSpeedFor(cfg, chargeTicks);
    ToolProjectile p;
    p.id = s.nextProjectileId++;
    p.ownerKey = actorKey(st.actorId, st.isNpc);
    p.ownerId = st.actorId;
    p.ownerIsNpc = st.isNpc;
    p.tool = "bow";
    p.position = origin + forward * 0.35f;
    p.previousPosition = p.position;
    p.velocity = forward * speed;
    p.radius = cfg.radius;
    p.gravity = cfg.gravity;
    p.lifetime = 12.0f;
    p.spawnTick = tick;
    p.chargeTicks = chargeTicks;
    p.damageBody = bowDamageFor(cfg, false, chargeTicks);
    p.damageHead = bowDamageFor(cfg, true, chargeTicks);
    p.stuckVisualTicks = cfg.stuckVisualTicks;
    p.color = cfg.bowColor;
    s.projectiles[p.id] = p;
    --st.clip;
    Json fired = actorFields(st.actorId, st.isNpc);
    fired["tool"] = "bow";
    fired["ticks"] = chargeTicks;
    fired["charge_ticks"] = chargeTicks;
    fired["charge_max_ticks"] = cfg.chargeTicks;
    fired["fraction"] = cfg.chargeTicks > 1
        ? (float)(chargeTicks - 1) / (float)(cfg.chargeTicks - 1) : 1.0f;
    fired["speed_mps"] = speed;
    fired["projectile_id"] = p.id;
    fired["damage_body"] = p.damageBody;
    fired["damage_head"] = p.damageHead;
    fired["clip_after"] = st.clip;
    fired["reserve"] = st.reserve;
    fired["tick"] = tick;
    emitEvent("luau.tool.bow.fired", fired, std::to_string(p.id));

    Json created = actorFields(st.actorId, st.isNpc);
    created["tool"] = "bow";
    created["id"] = p.id;
    created["projectile_id"] = p.id;
    created["radius"] = p.radius;
    created["visible_radius"] = p.radius;
    created["collision_radius"] = p.radius;
    created["speed_mps"] = speed;
    created["gravity"] = p.gravity;
    created["charge_ticks"] = chargeTicks;
    created["damage_body"] = p.damageBody;
    created["damage_head"] = p.damageHead;
    created["position"] = v3(p.position);
    created["direction"] = v3(forward);
    created["tick"] = tick;
    emitEvent("luau.tool.projectile.created", created, std::to_string(p.id));
    updateVisualRevision();
}

void launchGrapple(ActorState& st, uint32_t tick)
{
    RuntimeState& s = rt();
    const ToolConfig& cfg = s.configs["grapple"];
    if (st.grapple.phase != GrappleState::Phase::Idle) return;
    glm::vec3 origin(0.0f), forward(0.0f);
    std::string err;
    if (!cameraPoseForActor(st.actorId, st.isNpc, origin, forward, err)) {
        origin = actorEye(st.actorId, st.isNpc);
        forward = actorForward(st.actorId, st.isNpc);
    }
    GrappleState& g = st.grapple;
    g = GrappleState{};
    g.phase = GrappleState::Phase::Flying;
    g.hookId = s.nextGrappleId++;
    g.pos = origin + forward * 0.4f;
    g.prevPos = g.pos;
    g.vel = forward * cfg.hookSpeed;
    g.radius = cfg.hookRadius;
    g.gravity = cfg.hookGravity;
    g.travelled = 0.0f;
    g.launchTick = tick;
    Json f = actorFields(st.actorId, st.isNpc);
    f["tool"] = "grapple";
    f["action"] = "grapple_fire";
    f["hook_id"] = g.hookId;
    f["speed_mps"] = cfg.hookSpeed;
    f["tick"] = tick;
    emitEvent("luau.tool.action", f, std::to_string(g.hookId));
    updateVisualRevision();
}

void tickGrapple(ActorState& st, uint32_t tick)
{
    RuntimeState& s = rt();
    const ToolConfig& cfg = s.configs["grapple"];
    GrappleState& g = st.grapple;
    if (g.phase == GrappleState::Phase::Idle) return;
    if (!actorAlive(st.actorId, st.isNpc)) {
        releaseGrapple(st, tick, "death");
        return;
    }
    if (g.phase == GrappleState::Phase::Flying) {
        g.prevPos = g.pos;
        ToolContact contact = advanceToolProjectile(
            g.pos, g.vel, g.radius, g.gravity, 0.0f, 8.0f,
            actorKey(st.actorId, st.isNpc), s);
        // Hook uses the shared projectile kernel convention where positive
        // gravity accelerates toward -Z (downward).
        g.travelled += contact.travel;
        if (g.travelled > cfg.maxDistance) {
            releaseGrapple(st, tick, "max_distance");
            return;
        }
        if (contact.kind == ToolContact::Kind::Actor ||
            contact.kind == ToolContact::Kind::World) {
            g.phase = GrappleState::Phase::Attached;
            g.attachedTick = tick;
            g.contactId = g.hookId;
            g.pos = contact.point;
            g.vel = glm::vec3(0.0f);
            if (contact.kind == ToolContact::Kind::Actor) {
                g.anchorIsActor = true;
                g.anchorIsNpc = contact.actorIsNpc;
                g.anchorActorId = contact.actorId;
                if (contact.actorIsNpc) {
                    auto* npc = findNpc(contact.actorId);
                    g.anchorGeneration = npc ? npc->transformEpoch : 0;
                    g.anchorPoint = contact.point;
                    g.anchorOffset = contact.point - (npc ? npc->pos : contact.point);
                } else {
                    auto* p = findPlayer(contact.actorId);
                    g.anchorGeneration = p ? p->spawnGeneration : 0;
                    g.anchorPoint = contact.point;
                    g.anchorOffset = contact.point - (p ? p->pos : contact.point);
                }
            } else {
                g.anchorIsActor = false;
                g.anchorPoint = contact.point;
                g.anchorOffset = glm::vec3(0.0f);
            }
            Json f = actorFields(st.actorId, st.isNpc);
            f["tool"] = "grapple";
            f["contact_id"] = g.contactId;
            f["hook_id"] = g.hookId;
            f["anchor"] = v3(g.anchorPoint);
            f["anchor_kind"] = g.anchorIsActor ? "actor" : "world";
            f["anchor_actor_id"] = g.anchorActorId;
            f["anchor_actor_kind"] = g.anchorIsActor
                ? actorKindName(g.anchorIsNpc) : "world";
            f["owner_id"] = st.actorId;
            f["owner_kind"] = actorKindName(st.isNpc);
            f["attach_mode"] = "first_contact";
            f["attached_tick"] = tick;
            f["tick"] = tick;
            emitEvent("luau.tool.grapple.attached", f,
                      std::to_string(g.contactId));
            updateVisualRevision();
        } else if (contact.kind == ToolContact::Kind::Lifetime) {
            releaseGrapple(st, tick, "hook_lifetime");
        }
        return;
    }
    // Attached: validate anchor and pull owner toward it.
    if (g.anchorIsActor) {
        if (!actorAlive(g.anchorActorId, g.anchorIsNpc)) {
            releaseGrapple(st, tick, "invalid_anchor");
            return;
        }
        if (g.anchorIsNpc) {
            auto* npc = findNpc(g.anchorActorId);
            if (!npc || npc->transformEpoch != g.anchorGeneration) {
                releaseGrapple(st, tick, "invalid_anchor");
                return;
            }
            g.anchorPoint = npc->pos + g.anchorOffset;
        } else {
            auto* p = findPlayer(g.anchorActorId);
            if (!p || p->spawnGeneration != g.anchorGeneration) {
                releaseGrapple(st, tick, "invalid_anchor");
                return;
            }
            g.anchorPoint = p->pos + g.anchorOffset;
        }
    }
    const glm::vec3 ownerBefore = actorPos(st.actorId, st.isNpc);
    const glm::vec3 toAnchor = g.anchorPoint - ownerBefore;
    const float distance = glm::length(toAnchor);
    if (distance <= cfg.detachDistance) {
        releaseGrapple(st, tick, "arrived");
        return;
    }
    const float maxSpeed = cfg.maxPullSpeed;
    const float desiredStep = std::min(distance, maxSpeed * kTickDt);
    const glm::vec3 dir = toAnchor / std::max(distance, 1e-5f);
    glm::vec3 ownerAfter = ownerBefore;
    if (!st.isNpc) {
        auto* p = findPlayer(st.actorId);
        if (p) {
            p->pos += dir * desiredStep;
            if (s.world) {
                MimitaNet::resolveWorldCollision(*p, *s.world);
            }
            ownerAfter = p->pos;
            const glm::vec3 actualVel = (ownerAfter - ownerBefore) / kTickDt;
            p->vel = actualVel;
            p->movement.baseVelocity = actualVel;
            p->movement.externalImpulse = glm::vec3(0.0f);
            p->movement.position = p->pos;
            p->onGround = false;
            setPullAuthorityHold(actorKey(st.actorId, false), p->pos, true);
        }
    } else {
        auto* npc = findNpc(st.actorId);
        if (npc) {
            npc->pos += dir * desiredStep;
            ownerAfter = npc->pos;
            npc->vel = (ownerAfter - ownerBefore) / kTickDt;
        }
    }
    const float actualSpeed = glm::length(ownerAfter - ownerBefore) / kTickDt;
    g.lastSpeed = actualSpeed;
    if (actualSpeed > maxSpeed + 0.05f) {
        Json bad = actorFields(st.actorId, st.isNpc);
        bad["tool"] = "grapple";
        bad["speed_mps"] = actualSpeed;
        bad["cap_mps"] = maxSpeed;
        bad["contact_id"] = g.contactId;
        bad["tick"] = tick;
        emitEvent("luau.tool.grapple.speed_exceeded", bad,
                  std::to_string(g.contactId));
    }
    Json pull = actorFields(st.actorId, st.isNpc);
    pull["tool"] = "grapple";
    pull["contact_id"] = g.contactId;
    pull["hook_id"] = g.hookId;
    pull["anchor"] = v3(g.anchorPoint);
    pull["anchor_kind"] = g.anchorIsActor ? "actor" : "world";
    pull["anchor_actor_id"] = g.anchorActorId;
    pull["anchor_actor_kind"] = g.anchorIsActor
        ? actorKindName(g.anchorIsNpc) : "world";
    pull["owner_before"] = v3(ownerBefore);
    pull["owner_after"] = v3(ownerAfter);
    pull["speed_mps"] = actualSpeed;
    pull["cap_mps"] = maxSpeed;
    pull["distance_m"] = glm::length(g.anchorPoint - ownerAfter);
    pull["step_m"] = glm::length(ownerAfter - ownerBefore);
    pull["tick"] = tick;
    emitEvent("luau.tool.grapple.pull", pull, std::to_string(g.hookId));
    updateVisualRevision();
}

void tickBowProjectiles(uint32_t tick)
{
    RuntimeState& s = rt();
    for (auto it = s.projectiles.begin(); it != s.projectiles.end(); ) {
        ToolProjectile& p = it->second;
        if (p.expired) {
            ++it;
            continue;
        }
        if (p.stuck) {
            // Follow actor anchor while the visual sticks to a moving actor.
            if (p.anchorIsActor) {
                if (actorAlive(p.anchorActorId, p.anchorIsNpc)) {
                    const glm::vec3 anchorPos = actorPos(p.anchorActorId, p.anchorIsNpc);
                    p.position = anchorPos + p.anchorOffset;
                } else {
                    p.anchorIsActor = false;
                }
            }
            ++p.age;
            const float elapsedTicks = p.age;
            if (elapsedTicks >= (float)p.stuckVisualTicks) {
                p.expired = true;
                Json f = actorFields(p.ownerId, p.ownerIsNpc);
                f["tool"] = p.tool;
                f["id"] = p.id;
                f["projectile_id"] = p.id;
                f["reason"] = "stuck_visual_expired";
                f["stuck_ticks"] = (int)elapsedTicks;
                f["tick"] = tick;
                emitEvent("luau.tool.projectile.expired", f, std::to_string(p.id));
                updateVisualRevision();
            }
            ++it;
            continue;
        }
        p.previousPosition = p.position;
        const glm::vec3 startPos = p.position;
        ToolContact contact = advanceToolProjectile(
            p.position, p.velocity, p.radius, p.gravity, p.age, p.lifetime,
            p.ownerKey, s);
        p.age += kTickDt;
        const float moved = glm::length(p.position - startPos);
        // Fast travel sanity: a single tick step larger than a few radii must
        // still have been swept by the shared kernel; if it lands without a
        // contact, emit a tunnel diagnostic for oversized configurations.
        if (!p.tunnelEmitted && moved > 4.0f && contact.kind == ToolContact::Kind::None &&
            contact.travel <= moved + 0.01f && moved > 4.0f && p.radius < 0.5f) {
            p.tunnelEmitted = true;
            Json f = actorFields(p.ownerId, p.ownerIsNpc);
            f["tool"] = p.tool;
            f["id"] = p.id;
            f["projectile_id"] = p.id;
            f["step_m"] = moved;
            f["radius"] = p.radius;
            f["reason"] = "step_requires_sweep";
            f["tick"] = tick;
            emitEvent("luau.tool.projectile.tunnel", f, std::to_string(p.id));
        }
        if (contact.kind == ToolContact::Kind::Actor ||
            contact.kind == ToolContact::Kind::World) {
            p.position = contact.point;
            p.velocity = glm::vec3(0.0f);
            p.stuck = true;
            p.stuckTick = tick;
            p.age = 0.0f;
            p.contactPoint = contact.point;
            p.hitKind = contact.kind == ToolContact::Kind::Actor ? "actor" : "world";
            if (contact.kind == ToolContact::Kind::Actor) {
                p.hitActorId = contact.actorId;
                p.hitActorIsNpc = contact.actorIsNpc;
                p.anchorIsActor = true;
                p.anchorIsNpc = contact.actorIsNpc;
                p.anchorActorId = contact.actorId;
                p.anchorOffset = contact.point - actorPos(contact.actorId, contact.actorIsNpc);
                p.anchorGeneration = contact.actorIsNpc
                    ? (findNpc(contact.actorId) ? findNpc(contact.actorId)->transformEpoch : 0)
                    : (findPlayer(contact.actorId) ? findPlayer(contact.actorId)->spawnGeneration : 0);
            } else {
                p.hitActorId = 0;
                p.hitActorIsNpc = false;
            }
            Json contactEvent = actorFields(p.ownerId, p.ownerIsNpc);
            contactEvent["tool"] = p.tool;
            contactEvent["id"] = p.id;
            contactEvent["projectile_id"] = p.id;
            contactEvent["point"] = v3(contact.point);
            contactEvent["target"] = p.hitActorId;
            contactEvent["target_id"] = p.hitActorId;
            contactEvent["target_kind"] = p.hitActorId != 0
                ? actorKindName(p.hitActorIsNpc) : std::string("world");
            contactEvent["radius"] = p.radius;
            contactEvent["visible_radius"] = p.radius;
            contactEvent["collision_radius"] = p.radius;
            contactEvent["normal"] = v3(contact.normal);
            contactEvent["charge_ticks"] = p.chargeTicks;
            contactEvent["tick"] = tick;
            emitEvent("luau.tool.projectile.contact", contactEvent,
                      std::to_string(p.id));

            bool applied = false;
            bool head = false;
            DamageResult dmg;
            std::string damageId = "bow:" + std::to_string(p.id);
            if (p.hitActorId != 0) {
                // Head vs body from the actor's body boxes at the contact point.
                std::vector<std::array<glm::vec3, 3>> boxes;
                ActorBodyPart part = ActorBodyPart::Torso;
                if (actorBodyBoxes(p.hitActorId, p.hitActorIsNpc, boxes)) {
                    float best = std::numeric_limits<float>::max();
                    for (const auto& box : boxes) {
                        const glm::vec3 closest = glm::clamp(contact.point,
                            box[0] - box[1], box[0] + box[1]);
                        const float d = glm::length(closest - contact.point);
                        if (d < best) {
                            best = d;
                            part = box[2].x >= 0.0f && box[2].x < (float)ActorBodyPart::Count
                                ? static_cast<ActorBodyPart>((int)box[2].x)
                                : ActorBodyPart::Torso;
                        }
                    }
                }
                head = part == ActorBodyPart::Head;
                DamageSpec spec;
                spec.attackerId = p.ownerId;
                spec.attackerIsNpc = p.ownerIsNpc;
                spec.victimId = p.hitActorId;
                spec.victimIsNpc = p.hitActorIsNpc;
                spec.damage = head ? p.damageHead : p.damageBody;
                spec.bodyPart = actorPartName(part);
                spec.hitPoint = contact.point;
                spec.damageId = damageId;
                spec.toolId = "bow";
                spec.actionId = "bow:" + std::to_string(p.id);
                spec.dedupe = true;
                applied = applyDamageInternal(spec, dmg);
            }
            p.resolved = true;
            p.damageId = (p.hitActorId != 0) ? damageId : std::string();
            Json resolved = actorFields(p.ownerId, p.ownerIsNpc);
            resolved["tool"] = p.tool;
            resolved["id"] = p.id;
            resolved["projectile_id"] = p.id;
            resolved["hit_kind"] = p.hitKind;
            resolved["target_id"] = p.hitActorId;
            resolved["target_kind"] = p.hitActorId != 0
                ? actorKindName(p.hitActorIsNpc) : std::string("world");
            resolved["damage_id"] = p.damageId;
            resolved["region"] = head ? "head" : "body";
            resolved["damage_requested"] = p.hitActorId != 0
                ? (head ? p.damageHead : p.damageBody) : 0;
            resolved["damage_applied"] = dmg.damageApplied;
            resolved["applied"] = applied;
            resolved["health_before"] = dmg.healthBefore;
            resolved["health_after"] = dmg.healthAfter;
            resolved["stuck_visual_ticks"] = p.stuckVisualTicks;
            resolved["resolved_tick"] = tick;
            resolved["tick"] = tick;
            emitEvent("luau.tool.projectile.resolved", resolved,
                      std::to_string(p.id));
            updateVisualRevision();
        } else if (contact.kind == ToolContact::Kind::Lifetime || p.age >= p.lifetime) {
            p.expired = true;
            Json f = actorFields(p.ownerId, p.ownerIsNpc);
            f["tool"] = p.tool;
            f["id"] = p.id;
            f["projectile_id"] = p.id;
            f["reason"] = "lifetime";
            f["tick"] = tick;
            emitEvent("luau.tool.projectile.expired", f, std::to_string(p.id));
            updateVisualRevision();
        }
        ++it;
    }
    // Keep expired entries for one tick for diagnostics? Erase immediately.
    for (auto it = s.projectiles.begin(); it != s.projectiles.end(); ) {
        if (it->second.expired) it = s.projectiles.erase(it);
        else ++it;
    }
}

void applySpeedScaleClamp(ActorState& st, uint32_t tick)
{
    if (!st.isNpc) return; // players use shared movement config scale hook
    if (!st.hasAppliedMods) return;
    const float scale = st.appliedMods.speedScale;
    if (scale >= 0.999f && scale <= 1.001f) {
        st.hasLastOwnerPos = false;
        return;
    }
    constexpr float kBaseNpcMaxSpeed = 45.0f;
    const glm::vec3 pos = actorPos(st.actorId, st.isNpc);
    if (st.hasLastOwnerPos) {
        const glm::vec3 delta = pos - st.lastOwnerPos;
        const float dist = glm::length(delta);
        const float maxDist = std::max(0.001f, kBaseNpcMaxSpeed * scale * kTickDt);
        if (dist > maxDist) {
            const glm::vec3 clamped = st.lastOwnerPos + delta * (maxDist / dist);
            if (auto* npc = findNpc(st.actorId)) {
                npc->pos = clamped;
                npc->vel = (clamped - st.lastOwnerPos) / kTickDt;
            }
        }
    }
    st.lastOwnerPos = actorPos(st.actorId, st.isNpc);
    st.hasLastOwnerPos = true;
    (void)tick;
}

void processToolTick(ActorState& st, uint32_t tick)
{
    RuntimeState& s = rt();
    const ToolConfig& cfg = s.configs[st.tool];
    ToolActionInput action = st.action;
    // Auto-sample player primary fire if no scripted/host action was supplied.
    if (!st.isNpc && !st.scripted) {
        auto* p = findPlayer(st.actorId);
        const bool held = p && p->input.attackPressed;
        const bool pressed = p && (p->attackPktsThisTick > 0 ||
            (held && !st.autoFireHeld));
        const bool released = !held && st.autoFireHeld;
        action = ToolActionInput{};
        action.fireHeld = held;
        action.firePressed = pressed;
        action.fireReleased = released;
        st.autoFireHeld = held;
    }
    // Emit action evidence for edges held this tick.
    auto emitAction = [&](const char* name) {
        ++st.actionSerial;
        Json f = actorFields(st.actorId, st.isNpc);
        f["tool"] = st.tool;
        f["action"] = name;
        f["action_id"] = st.actionSerial;
        f["caller_action_id"] = action.actionId;
        f["tick"] = tick;
        emitEvent("luau.tool.action", f,
                  std::to_string(st.actorId) + ":" + name);
    };
    if (action.firePressed) emitAction("fire_pressed");
    if (action.fireReleased) emitAction("fire_released");
    if (action.scopePressed) emitAction("scope_pressed");
    if (action.scopeReleased) emitAction("scope_released");
    if (action.grapplePressed) emitAction("grapple_pressed");
    if (action.grappleReleased) emitAction("grapple_released");

    if (st.tool == "scoped") {
        const bool wantScoped = (action.scopeHeld || action.scopePressed) &&
                                !action.scopeReleased;
        if (wantScoped != st.scoped) {
            st.scoped = wantScoped;
            if (!wantScoped) st.charge = 0;
            else {
                st.charge = 0;
                st.scopeStartTick = tick;
            }
            if (st.scoped) {
                st.toolMods = ActorModifiers{cfg.speedScale, cfg.fovScale,
                                             cfg.sensitivityScale};
                st.hasToolMods = true;
                st.toolModReason = "scope_enabled";
            } else {
                clearToolModifiers(st);
            }
            Json f = actorFields(st.actorId, st.isNpc);
            f["tool"] = "scoped";
            f["active"] = st.scoped;
            f["charge_ticks"] = st.charge;
            f["fov_scale"] = st.scoped ? cfg.fovScale : 1.0f;
            f["speed_scale"] = st.scoped ? cfg.speedScale : 1.0f;
            f["sensitivity_scale"] = st.scoped ? cfg.sensitivityScale : 1.0f;
            f["tick"] = tick;
            emitEvent("luau.tool.scope.changed", f,
                      std::to_string(st.actorId) + ":scope");
            if (st.scoped) {
                Json c = actorFields(st.actorId, st.isNpc);
                c["tool"] = "scoped";
                c["elapsed"] = 0;
                c["charge_ticks"] = 0;
                c["charge_max_ticks"] = cfg.chargeTicks;
                c["fraction"] = 0.0f;
                c["full"] = false;
                c["tick"] = tick;
                emitEvent("luau.tool.scope.charged", c,
                          std::to_string(st.actorId) + ":charge");
            }
            emitModifiersIfChanged(st, tick, st.scoped ? "scope_enabled"
                                                       : "scope_disabled");
        }
        if (st.scoped) {
            if (action.firePressed) {
                fireScopedShot(st, tick);
            } else if (tick != st.scopeStartTick) {
                const int before = st.charge;
                st.charge = std::min(cfg.chargeTicks, st.charge + 1);
                if (st.charge > cfg.chargeTicks || st.charge < 0) {
                    Json bad = actorFields(st.actorId, st.isNpc);
                    bad["tool"] = "scoped";
                    bad["reason"] = "charge_bounds";
                    bad["charge_ticks"] = st.charge;
                    bad["tick"] = tick;
                    emitEvent("luau.tool.scope.charge_invalid", bad);
                    st.charge = std::clamp(st.charge, 0, cfg.chargeTicks);
                }
                if (st.charge != before) {
                    Json c = actorFields(st.actorId, st.isNpc);
                    c["tool"] = "scoped";
                    c["elapsed"] = st.charge;
                    c["charge_ticks"] = st.charge;
                    c["charge_max_ticks"] = cfg.chargeTicks;
                    c["fraction"] = (float)st.charge / (float)cfg.chargeTicks;
                    c["full"] = st.charge >= cfg.chargeTicks;
                    c["tick"] = tick;
                    emitEvent("luau.tool.scope.charged", c,
                              std::to_string(st.actorId) + ":charge");
                }
            }
        } else if (action.firePressed) {
            fireScopedShot(st, tick);
        }
    } else if (st.tool == "beam") {
        const bool held = (action.fireHeld || action.firePressed) &&
                          !action.fireReleased;
        if (!held) {
            clearBeamVisual(st);
        } else {
            if (st.clip <= 0) {
                if (st.beamActive) clearBeamVisual(st);
                Json f = actorFields(st.actorId, st.isNpc);
                f["tool"] = "beam";
                f["action"] = "beam_hold";
                f["accepted"] = false;
                f["reason"] = "empty_clip";
                f["clip"] = st.clip;
                f["reserve"] = st.reserve;
                f["tick"] = tick;
                emitEvent("luau.tool.action", f);
            } else {
                if (!st.beamActive) {
                    st.beamActive = true;
                    st.beamRayId = "beam:" + std::to_string(actorKey(st.actorId, st.isNpc)) +
                        ":" + std::to_string(++st.beamSerial);
                }
                const int ammoBefore = st.clip;
                st.clip = std::max(0, st.clip - 1);
                const int ammoAfter = st.clip;
                if (st.clip < 0) {
                    Json bad = actorFields(st.actorId, st.isNpc);
                    bad["tool"] = "beam";
                    bad["reason"] = "negative_ammo_prevented";
                    bad["ammo_before"] = ammoBefore;
                    bad["ammo_after"] = ammoAfter;
                    bad["tick"] = tick;
                    emitEvent("luau.tool.beam.mismatch", bad);
                }
                glm::vec3 origin(0.0f), forward(0.0f);
                std::string err;
                if (!cameraPoseForActor(st.actorId, st.isNpc, origin, forward, err)) {
                    origin = actorEye(st.actorId, st.isNpc);
                    forward = actorForward(st.actorId, st.isNpc);
                }
                RaycastResult ray;
                raycastInternal(st.actorId, st.isNpc, origin, forward,
                                cfg.beamRange, ray);
                // Beam affects at most the first eligible actor (player or
                // NPC through the same path); world and physical parts
                // obstruct/consume the first contact.
                const RaycastActorHit* hit =
                    ray.actors.empty() ? nullptr : &ray.actors.front();
                const RaycastPartHit* partHit =
                    ray.parts.empty() ? nullptr : &ray.parts.front();
                float bestDist = cfg.beamRange;
                glm::vec3 endPoint = origin + forward * cfg.beamRange;
                std::string hitKind = "none";
                uint32_t targetId = 0;
                if (ray.worldHit && ray.worldDistance <= bestDist) {
                    bestDist = ray.worldDistance;
                    endPoint = ray.worldPoint;
                    hitKind = "world";
                    targetId = 0;
                }
                if (partHit && partHit->distance < bestDist) {
                    bestDist = partHit->distance;
                    endPoint = partHit->point;
                    hitKind = "part";
                    targetId = partHit->partId;
                }
                const RaycastActorHit* contactNpc = nullptr;
                if (hit && hit->distance < bestDist) {
                    bestDist = hit->distance;
                    endPoint = hit->point;
                    hitKind = "npc";
                    targetId = hit->actorId;
                    contactNpc = hit;
                }
                const std::string damageId =
                    "beam:" + std::to_string(actorKey(st.actorId, st.isNpc)) +
                    ":" + std::to_string(tick);
                int damageApplied = 0;
                bool damaged = false;
                int healthBefore = 0;
                int healthAfter = 0;
                bool duplicate = false;
                if (contactNpc) {
                    DamageSpec spec;
                    spec.attackerId = st.actorId;
                    spec.attackerIsNpc = st.isNpc;
                    spec.victimId = contactNpc->actorId;
                    spec.victimIsNpc = contactNpc->isNpc;
                    spec.damage = cfg.beamDamage;
                    spec.bodyPart = contactNpc->bodyPart;
                    spec.hitPoint = contactNpc->point;
                    spec.damageId = damageId;
                    spec.toolId = "beam";
                    spec.actionId = "beam:" + std::to_string(st.actionSerial);
                    spec.dedupe = true;
                    DamageResult dmg;
                    damaged = applyDamageInternal(spec, dmg);
                    duplicate = dmg.duplicate;
                    damageApplied = dmg.damageApplied;
                    healthBefore = dmg.healthBefore;
                    healthAfter = dmg.healthAfter;
                }
                st.beamOrigin = origin;
                st.beamEnd = endPoint;
                Json sample = actorFields(st.actorId, st.isNpc);
                sample["tool"] = "beam";
                sample["ray_id"] = st.beamRayId;
                sample["origin"] = v3(origin);
                sample["direction"] = v3(forward);
                sample["max_distance"] = cfg.beamRange;
                sample["hit"] = hitKind != "none";
                sample["hit_kind"] = hitKind;
                sample["target_id"] = targetId;
                sample["part_id"] = hitKind == "part" ? targetId : 0u;
                sample["target_kind"] = hitKind == "npc" ? "npc" :
                    (hitKind == "part" ? "part" :
                     (hitKind == "world" ? "world" : "none"));
                sample["point"] = v3(endPoint);
                sample["end"] = v3(endPoint);
                sample["distance"] = bestDist;
                sample["body_part"] = contactNpc ? contactNpc->bodyPart
                                                 : std::string();
                sample["ammo_before"] = ammoBefore;
                sample["ammo_after"] = ammoAfter;
                sample["clip"] = ammoAfter;
                sample["reserve"] = st.reserve;
                sample["damage_id"] = contactNpc ? damageId : std::string();
                sample["damaged"] = damaged;
                sample["damage_applied"] = damageApplied;
                sample["health_before"] = healthBefore;
                sample["health_after"] = healthAfter;
                sample["duplicate"] = duplicate;
                sample["tick"] = tick;
                emitEvent("luau.tool.beam.sample", sample,
                          st.beamRayId + ":" + std::to_string(tick));
                updateVisualRevision();
            }
        }
    } else if (st.tool == "bow") {
        const bool holding = action.fireHeld || action.firePressed;
        const bool releasing = action.fireReleased ||
            (!action.fireHeld && st.bowCharging && !action.firePressed);
        if (holding && !releasing) {
            if (!st.bowCharging) {
                st.bowCharging = true;
                st.bowCharge = 0;
                st.bowStartTick = tick;
            }
            st.bowCharge = std::min(cfg.chargeTicks, st.bowCharge + 1);
            st.toolMods = ActorModifiers{0.5f, 1.0f, 1.0f};
            st.hasToolMods = true;
            st.toolModReason = "bow_charging";
            emitModifiersIfChanged(st, tick, "bow_charging");
            Json c = actorFields(st.actorId, st.isNpc);
            c["tool"] = "bow";
            c["ticks"] = st.bowCharge;
            c["charge_ticks"] = st.bowCharge;
            c["charge_max_ticks"] = cfg.chargeTicks;
            c["fraction"] = cfg.chargeTicks > 0
                ? (float)st.bowCharge / (float)cfg.chargeTicks : 1.0f;
            c["speed_mps"] = bowSpeedFor(cfg, std::max(1, st.bowCharge));
            c["tick"] = tick;
            emitEvent("luau.tool.bow.charged", c,
                      std::to_string(st.actorId) + ":bow");
        } else if (releasing || (action.firePressed && action.fireReleased)) {
            int charge = st.bowCharge;
            if (st.bowCharging || action.firePressed)
                charge = std::max(1, charge);
            if (charge > 0 && (st.bowCharging || action.firePressed)) {
                spawnBowProjectile(st, tick, std::min(cfg.chargeTicks, charge));
            }
            st.bowCharging = false;
            st.bowCharge = 0;
            clearToolModifiers(st);
            emitModifiersIfChanged(st, tick, "bow_released");
        } else if (!holding && !st.bowCharging) {
            if (st.hasToolMods) {
                clearToolModifiers(st);
                emitModifiersIfChanged(st, tick, "bow_idle");
            }
        }
    } else if (st.tool == "grapple") {
        const bool trigger = action.grapplePressed || action.firePressed;
        const bool release = action.grappleReleased || action.fireReleased;
        if (release && st.grapple.phase != GrappleState::Phase::Idle) {
            releaseGrapple(st, tick, "released");
        } else if (trigger && st.grapple.phase == GrappleState::Phase::Idle) {
            launchGrapple(st, tick);
        }
        if (st.grapple.phase != GrappleState::Phase::Idle)
            tickGrapple(st, tick);
    }
    // Duration timers advance after the tick is processed; the synthesized
    // release is consumed on the following tick.
    if (st.actionRemainingTicks > 0) {
        --st.actionRemainingTicks;
        if (st.actionRemainingTicks == 0) {
            if (st.action.fireHeld) {
                st.action.fireHeld = false;
                st.action.fireReleased = true;
            }
            if (st.action.scopeHeld) {
                st.action.scopeHeld = false;
                st.action.scopeReleased = true;
            }
            if (st.action.grappleHeld) {
                st.action.grappleHeld = false;
                st.action.grappleReleased = true;
            }
        }
    }
    // Clear one-shot edges after processing; held flags persist.
    st.action.firePressed = false;
    st.action.fireReleased = false;
    st.action.scopePressed = false;
    st.action.scopeReleased = false;
    st.action.grapplePressed = false;
    st.action.grappleReleased = false;
    // Explicit modifiers apply to movement scale as well.
    applySpeedScaleClamp(st, tick);
}

void pollPlayerActionsFromInput()
{
    // For players never touched by setAction, scope/grapple stay false and
    // fire is auto-sampled in processToolTick. Host bindings may call setAction
    // with normalized edges; when they do, scripted=true keeps explicit edges.
}

std::string buildVisualSnapshot()
{
    RuntimeState& s = rt();
    Json root;
    root["revision"] = s.visualRevision;
    root["tick"] = s.tick;
    Json beams = Json::array();
    Json projectiles = Json::array();
    Json grapples = Json::array();
    Json modifiers = Json::array();
    for (const auto& kv : s.actors) {
        const ActorState& st = kv.second;
        if (st.hasAppliedMods &&
            (std::fabs(st.appliedMods.speedScale - 1.0f) > 1e-4f ||
             std::fabs(st.appliedMods.fovScale - 1.0f) > 1e-4f ||
             std::fabs(st.appliedMods.sensitivityScale - 1.0f) > 1e-4f)) {
            modifiers.push_back(Json{
                {"actor_id", st.actorId},
                {"actor_kind", actorKindName(st.isNpc)},
                {"speed_scale", st.appliedMods.speedScale},
                {"fov_scale", st.appliedMods.fovScale},
                {"sensitivity_scale", st.appliedMods.sensitivityScale},
                {"reason", st.toolModReason.empty() ? st.explicitModReason
                                                     : st.toolModReason},
                {"tick", s.tick}});
        }
        if (st.beamActive) {
            const ToolConfig& cfg = s.configs.count("beam") ? s.configs.at("beam")
                                                            : defaultConfig("beam");
            Json entry;
            entry["kind"] = "beam";
            entry["id"] = st.beamRayId;
            entry["ray_id"] = st.beamRayId;
            entry["owner_id"] = st.actorId;
            entry["owner_kind"] = actorKindName(st.isNpc);
            entry["origin"] = v3(st.beamOrigin);
            entry["end"] = v3(st.beamEnd);
            entry["start"] = v3(st.beamOrigin);
            entry["color"] = v3(cfg.beamColor);
            entry["width"] = cfg.beamWidth;
            entry["tick"] = s.tick;
            entry["event"] = "luau.tool.beam.rendered";
            entry["fields"] = Json{{"ray_id", st.beamRayId},
                                   {"actor_id", st.actorId},
                                   {"actor_kind", actorKindName(st.isNpc)},
                                   {"tool", "beam"},
                                   {"origin", v3(st.beamOrigin)},
                                   {"end", v3(st.beamEnd)},
                                   {"start", v3(st.beamOrigin)},
                                   {"color", v3(cfg.beamColor)},
                                   {"width", cfg.beamWidth},
                                   {"tick", s.tick}};
            beams.push_back(entry);
        }
        if (st.grapple.phase != GrappleState::Phase::Idle) {
            const ToolConfig& cfg = s.configs.count("grapple")
                ? s.configs.at("grapple") : defaultConfig("grapple");
            const glm::vec3 ownerPos = actorEye(st.actorId, st.isNpc);
            const glm::vec3 hookPos = st.grapple.phase == GrappleState::Phase::Attached
                ? st.grapple.anchorPoint : st.grapple.pos;
            Json entry;
            entry["kind"] = "grapple";
            entry["id"] = st.grapple.hookId;
            entry["hook_id"] = st.grapple.hookId;
            entry["owner_id"] = st.actorId;
            entry["owner_kind"] = actorKindName(st.isNpc);
            entry["hook"] = v3(hookPos);
            entry["anchor"] = v3(hookPos);
            entry["owner_pos"] = v3(ownerPos);
            entry["rod_start"] = v3(ownerPos);
            entry["rod_end"] = v3(hookPos);
            entry["hook_radius"] = st.grapple.radius;
            entry["anchor_kind"] = st.grapple.phase == GrappleState::Phase::Attached
                ? (st.grapple.anchorIsActor ? "actor" : "world") : "hook";
            entry["anchor_actor_id"] = st.grapple.anchorActorId;
            entry["attached"] = st.grapple.phase == GrappleState::Phase::Attached;
            entry["color"] = v3(cfg.grappleColor);
            entry["tick"] = s.tick;
            entry["event"] = "luau.tool.grapple.rendered";
            entry["fields"] = Json{{"hook_id", st.grapple.hookId},
                                   {"contact_id", st.grapple.contactId},
                                   {"actor_id", st.actorId},
                                   {"actor_kind", actorKindName(st.isNpc)},
                                   {"tool", "grapple"},
                                   {"hook", v3(hookPos)},
                                   {"anchor", v3(hookPos)},
                                   {"owner_pos", v3(ownerPos)},
                                   {"rod_start", v3(ownerPos)},
                                   {"rod_end", v3(hookPos)},
                                   {"hook_radius", st.grapple.radius},
                                   {"attached", st.grapple.phase == GrappleState::Phase::Attached},
                                   {"tick", s.tick}};
            grapples.push_back(entry);
        }
    }
    for (const auto& kv : s.projectiles) {
        const ToolProjectile& p = kv.second;
        if (p.expired) continue;
        Json entry;
        entry["kind"] = "projectile";
        entry["id"] = p.id;
        entry["projectile_id"] = p.id;
        entry["tool"] = p.tool;
        entry["owner_id"] = p.ownerId;
        entry["owner_kind"] = actorKindName(p.ownerIsNpc);
        entry["position"] = v3(p.position);
        entry["previous_position"] = v3(p.previousPosition);
        entry["velocity"] = v3(p.velocity);
        entry["radius"] = p.radius;
        entry["visible_radius"] = p.radius;
        entry["collision_radius"] = p.radius;
        entry["color"] = v3(p.color);
        entry["stuck"] = p.stuck;
        entry["resolved"] = p.resolved;
        entry["tick"] = s.tick;
        entry["event"] = "luau.tool.projectile.rendered";
        entry["fields"] = Json{{"id", p.id},
                               {"projectile_id", p.id},
                               {"tool", p.tool},
                               {"owner_id", p.ownerId},
                               {"owner_kind", actorKindName(p.ownerIsNpc)},
                               {"position", v3(p.position)},
                               {"radius", p.radius},
                               {"visible_radius", p.radius},
                               {"collision_radius", p.radius},
                               {"color", v3(p.color)},
                               {"stuck", p.stuck},
                               {"tick", s.tick}};
        projectiles.push_back(entry);
    }
    root["beams"] = beams;
    root["projectiles"] = projectiles;
    root["grapples"] = grapples;
    root["modifiers"] = modifiers;
    return root.dump();
}

} // anonymous namespace

// ── Public API ──────────────────────────────────────────────────────────
bool configureTool(const std::string& toolId, const nlohmann::json& spec,
                   std::string& error)
{
    RuntimeState& s = rt();
    const std::string canonical = canonicalTool(toolId);
    if (canonical.empty()) {
        error = "unknown tool_id";
        emitEvent("luau.tool.rejected", Json{{"tool", toolId},
            {"action", "configure"}, {"reason", error}, {"tick", s.tick}});
        return false;
    }
    ToolConfig parsed;
    if (!parseConfig(canonical, spec, parsed, error)) {
        emitEvent("luau.tool.rejected", Json{{"tool", canonical},
            {"action", "configure"}, {"reason", error}, {"tick", s.tick}});
        return false;
    }
    ++s.configRevision;
    parsed.revision = s.configRevision;
    s.configs[canonical] = parsed;
    Json fields;
    fields["tool"] = canonical;
    fields["revision"] = parsed.revision;
    fields["action"] = "configure";
    fields["tick"] = s.tick;
    emitEvent("luau.tool.configured", fields,
              std::to_string(parsed.revision));
    return true;
}

bool equip(uint32_t actorId, bool isNpc, const std::string& toolId,
           std::string& error)
{
    RuntimeState& s = rt();
    const std::string canonical = canonicalTool(toolId);
    if (canonical.empty()) {
        error = "unknown tool_id";
        return false;
    }
    if (actorId == 0) {
        error = "invalid_actor";
        return false;
    }
    const uint64_t key = actorKey(actorId, isNpc);
    auto it = s.actors.find(key);
    if (it != s.actors.end()) {
        cancelActiveEffects(it->second, s.tick, "tool_change");
        if (it->second.tool == canonical) {
            // Re-equip same tool resets ammo/state but keeps explicit mods.
            it->second.scoped = false;
            it->second.charge = 0;
            it->second.bowCharging = false;
            it->second.bowCharge = 0;
            it->second.scripted = false;
            it->second.action = ToolActionInput{};
            it->second.autoFireHeld = false;
        }
    }
    ActorState& st = s.actors[key];
    st.actorId = actorId;
    st.isNpc = isNpc;
    st.tool = canonical;
    st.action = ToolActionInput{};
    st.scoped = false;
    st.charge = 0;
    st.bowCharging = false;
    st.bowCharge = 0;
    st.beamActive = false;
    st.scripted = false;
    st.debugOverride = false;
    st.autoFireHeld = false;
    if (it == s.actors.end()) {
        st.hasExplicitMods = false;
        st.explicitMods = ActorModifiers{};
        st.hasAppliedMods = false;
        st.hasLastOwnerPos = false;
    }
    const ToolConfig& cfg = s.configs[canonical];
    if (canonical == "beam") {
        st.clip = cfg.clip;
        st.reserve = cfg.reserve;
    } else if (canonical == "bow" || canonical == "scoped") {
        st.clip = cfg.clip;
        st.reserve = cfg.reserve;
    } else {
        st.clip = 0;
        st.reserve = 0;
    }
    st.grapple = GrappleState{};
    if (!isNpc) {
        if (s.clientModifierActorId == 0) s.clientModifierActorId = actorId;
    }
    Json f = actorFields(actorId, isNpc);
    f["tool"] = canonical;
    f["clip"] = st.clip;
    f["reserve"] = st.reserve;
    f["tick"] = s.tick;
    emitEvent("luau.tool.equipped", f);
    return true;
}

bool unequip(uint32_t actorId, bool isNpc, const std::string& reason,
             std::string& error)
{
    RuntimeState& s = rt();
    auto it = s.actors.find(actorKey(actorId, isNpc));
    if (it == s.actors.end()) {
        error = "actor_not_equipped";
        return false;
    }
    cancelActiveEffects(it->second, s.tick, reason.empty() ? "unequip" : reason);
    const std::string oldTool = it->second.tool;
    s.actors.erase(it);
    Json f = actorFields(actorId, isNpc);
    f["tool"] = oldTool;
    f["reason"] = reason.empty() ? "unequip" : reason;
    f["tick"] = s.tick;
    emitEvent("luau.tool.unequipped", f);
    return true;
}

bool setAction(uint32_t actorId, bool isNpc, const ToolActionInput& input,
               std::string& error)
{
    RuntimeState& s = rt();
    auto it = s.actors.find(actorKey(actorId, isNpc));
    if (it == s.actors.end()) {
        error = "actor_not_equipped";
        return false;
    }
    ActorState& st = it->second;
    if (st.debugOverride) return true;
    st.action = input;
    st.scripted = true;
    st.actionRemainingTicks = input.durationTicks;
    return true;
}

bool setActorModifiers(uint32_t actorId, bool isNpc,
                       const ActorModifiers& modifiers,
                       const std::string& reason, std::string& error)
{
    RuntimeState& s = rt();
    if (!std::isfinite(modifiers.speedScale) || modifiers.speedScale <= 0.0f ||
        modifiers.speedScale > 10.0f ||
        !std::isfinite(modifiers.fovScale) || modifiers.fovScale <= 0.0f ||
        modifiers.fovScale > 10.0f ||
        !std::isfinite(modifiers.sensitivityScale) ||
        modifiers.sensitivityScale <= 0.0f ||
        modifiers.sensitivityScale > 10.0f) {
        error = "invalid_scale";
        return false;
    }
    auto it = s.actors.find(actorKey(actorId, isNpc));
    if (it == s.actors.end()) {
        ActorState st;
        st.actorId = actorId;
        st.isNpc = isNpc;
        it = s.actors.emplace(actorKey(actorId, isNpc), st).first;
    }
    ActorState& st = it->second;
    st.explicitMods = modifiers;
    st.hasExplicitMods = true;
    st.explicitModReason = reason;
    emitModifiersIfChanged(st, s.tick, reason);
    applySpeedScaleClamp(st, s.tick);
    return true;
}

void clearActorModifiers(uint32_t actorId, bool isNpc,
                         const std::string& reason)
{
    RuntimeState& s = rt();
    auto it = s.actors.find(actorKey(actorId, isNpc));
    if (it == s.actors.end()) return;
    ActorState& st = it->second;
    st.hasExplicitMods = false;
    st.explicitMods = ActorModifiers{};
    st.explicitModReason.clear();
    emitModifiersIfChanged(st, s.tick, reason.empty() ? "clear_actor_modifiers"
                                                      : reason);
    st.hasLastOwnerPos = false;
}

bool cameraPoseForActor(uint32_t actorId, bool isNpc, glm::vec3& origin,
                        glm::vec3& forward, std::string& error)
{
    if (!actorAlive(actorId, isNpc)) {
        error = "actor_unavailable";
        return false;
    }
    origin = actorEye(actorId, isNpc);
    forward = actorForward(actorId, isNpc);
    return true;
}

bool raycastCamera(uint32_t actorId, bool isNpc, const glm::vec3& origin,
                   const glm::vec3& forward, float maxDistance,
                   RaycastResult& out, std::string& error)
{
    RuntimeState& s = rt();
    if (!s.players || !s.npcs) {
        error = "server_context_missing";
        return false;
    }
    raycastInternal(actorId, isNpc, origin, forward, maxDistance, out);
    return true;
}

bool applyDamage(const DamageSpec& spec, DamageResult& out,
                 std::string& error)
{
    RuntimeState& s = rt();
    if (!s.players || !s.npcs) {
        error = "server_context_missing";
        out = DamageResult{};
        out.reason = error;
        return false;
    }
    const bool ok = applyDamageInternal(spec, out);
    if (!ok && out.reason == "duplicate-damage-id") {
        // Duplicate is an expected negative-path diagnostic, not a hard error.
        error = out.reason;
        return false;
    }
    if (!ok) error = out.reason.empty() ? "rejected" : out.reason;
    return ok;
}

std::string stateJson(uint32_t actorId, bool isNpc)
{
    RuntimeState& s = rt();
    Json out;
    auto it = s.actors.find(actorKey(actorId, isNpc));
    if (it == s.actors.end()) {
        out["equipped"] = false;
        out["actor_id"] = actorId;
        out["actor_kind"] = actorKindName(isNpc);
        return out.dump();
    }
    const ActorState& st = it->second;
    const ToolConfig& cfg = s.configs.count(st.tool) ? s.configs.at(st.tool)
                                                      : defaultConfig(st.tool);
    out["equipped"] = true;
    out["actor_id"] = actorId;
    out["actor_kind"] = actorKindName(isNpc);
    out["tool"] = st.tool;
    out["clip"] = st.clip;
    out["reserve"] = st.reserve;
    out["scoped"] = st.scoped;
    out["charge_ticks"] = st.charge;
    out["charge_max_ticks"] = cfg.chargeTicks;
    out["charge_fraction"] = cfg.chargeTicks > 0
        ? (float)st.charge / (float)cfg.chargeTicks : 0.0f;
    out["bow_charging"] = st.bowCharging;
    out["bow_charge_ticks"] = st.bowCharge;
    out["speed_scale"] = st.hasAppliedMods ? st.appliedMods.speedScale : 1.0f;
    out["fov_scale"] = st.hasAppliedMods ? st.appliedMods.fovScale : 1.0f;
    out["sensitivity_scale"] = st.hasAppliedMods ? st.appliedMods.sensitivityScale : 1.0f;
    out["modifier_reason"] = st.toolModReason.empty() ? st.explicitModReason
                                                      : st.toolModReason;
    out["grapple_phase"] = st.grapple.phase == GrappleState::Phase::Idle ? "idle"
        : (st.grapple.phase == GrappleState::Phase::Flying ? "flying" : "attached");
    out["grapple_hook_id"] = st.grapple.hookId;
    out["grapple_contact_id"] = st.grapple.contactId;
    out["grapple_anchor_kind"] = st.grapple.anchorIsActor ? "actor" : "world";
    out["grapple_anchor_actor_id"] = st.grapple.anchorActorId;
    out["grapple_anchor"] = v3(st.grapple.anchorPoint);
    out["grapple_speed_mps"] = st.grapple.lastSpeed;
    out["grapple_max_speed_mps"] = s.configs.count("grapple")
        ? s.configs.at("grapple").maxPullSpeed : 50.0f;
    out["damage_ids_tracked"] = s.damageIds.size();
    out["tick"] = s.tick;
    return out.dump();
}

std::string visualSnapshotJson()
{
    return buildVisualSnapshot();
}

uint64_t visualRevision()
{
    return rt().visualRevision;
}

bool takeVisualChanged(std::string& jsonOut, uint64_t& revisionOut)
{
    RuntimeState& s = rt();
    bool active = !s.projectiles.empty();
    if (!active) {
        for (const auto& kv : s.actors) {
            const ActorState& st = kv.second;
            if (st.beamActive ||
                st.grapple.phase != GrappleState::Phase::Idle) {
                active = true;
                break;
            }
        }
    }
    if (!s.visualsDirty && !active) return false;
    jsonOut = buildVisualSnapshot();
    revisionOut = s.visualRevision;
    s.visualsDirty = false;
    return true;
}

std::string takeEventsJson()
{
    RuntimeState& s = rt();
    Json out = Json::array();
    for (const Json& e : s.pendingEvents) out.push_back(e);
    s.pendingEvents.clear();
    return out.dump();
}

void setEventSink(std::function<void(const std::string&, const nlohmann::json&)> sink)
{
    rt().eventSink = std::move(sink);
}

void cleanupActor(uint32_t actorId, bool isNpc, const std::string& reason)
{
    RuntimeState& s = rt();
    auto it = s.actors.find(actorKey(actorId, isNpc));
    if (it == s.actors.end()) return;
    cancelActiveEffects(it->second, s.tick,
                        reason.empty() ? "cleanup" : reason);
    clearActorDamageIds(actorKey(actorId, isNpc));
    s.actors.erase(it);
    Json f = actorFields(actorId, isNpc);
    f["reason"] = reason.empty() ? "cleanup" : reason;
    f["tick"] = s.tick;
    emitEvent("luau.tool.cleaned", f);
}

void cleanup(const std::string& reason)
{
    RuntimeState& s = rt();
    std::vector<uint64_t> keys;
    keys.reserve(s.actors.size());
    for (const auto& kv : s.actors) keys.push_back(kv.first);
    for (uint64_t key : keys) {
        auto it = s.actors.find(key);
        if (it == s.actors.end()) continue;
        cancelActiveEffects(it->second, s.tick,
                            reason.empty() ? "cleanup" : reason);
        clearActorDamageIds(key);
    }
    s.actors.clear();
    s.pullHolds.clear();
    s.projectiles.clear();
    s.damageIds.clear();
    s.damageIdOrder.clear();
    s.pendingEvents.clear();
    s.players = nullptr;
    s.npcs = nullptr;
    s.world = nullptr;
    s.visualsDirty = true;
    ++s.visualRevision;
    Json f;
    f["reason"] = reason.empty() ? "cleanup" : reason;
    f["tick"] = s.tick;
    emitEvent("luau.tool.cleaned", f);
}

void shutdown()
{
    RuntimeState& s = rt();
    cleanup("shutdown");
    s.configs.clear();
    s.configRevision = 0;
    for (const char* id : {"beam", "scoped", "bow", "grapple"})
        s.configs[id] = defaultConfig(id);
    s.tick = 0;
    s.nextProjectileId = 1;
    s.nextGrappleId = 1;
    s.clientFovScale = 1.0f;
    s.clientSensitivityScale = 1.0f;
    s.clientModifierActorId = 0;
}

void tickServer(const ServerTickContext& context)
{
    RuntimeState& s = rt();
    s.players = static_cast<Players*>(context.players);
    s.npcs = static_cast<Npcs*>(context.npcs);
    s.world = static_cast<const MimitaNet::HeadlessWorld*>(context.headlessWorld);
    s.tick = context.tick;
    if (!s.players || !s.npcs) return;

    // Collect keys: actor states can be cleaned while iterating.
    std::vector<uint64_t> keys;
    keys.reserve(s.actors.size());
    for (const auto& kv : s.actors) keys.push_back(kv.first);
    for (uint64_t key : keys) {
        auto it = s.actors.find(key);
        if (it == s.actors.end()) continue;
        ActorState& st = it->second;
        if (!st.tool.empty()) {
            const ToolConfig& cfg = s.configs.count(st.tool) ? s.configs.at(st.tool)
                                                              : defaultConfig(st.tool);
            (void)cfg;
        }
        if (!actorAlive(st.actorId, st.isNpc)) {
            if (st.alive || st.hasAppliedMods || st.scoped || st.bowCharging ||
                st.grapple.phase != GrappleState::Phase::Idle || st.beamActive) {
                cancelActiveEffects(st, s.tick, "death");
                clearActorDamageIds(key);
                st.alive = false;
                st.hasLastOwnerPos = false;
            }
            continue;
        }
        st.alive = true;
        // If a player respawned, cancel stale effects from the previous life.
        if (!st.isNpc) {
            auto* p = findPlayer(st.actorId);
            if (p) {
                if (st.spawnMarker != 0 && p->spawnGeneration != st.spawnMarker) {
                    cancelActiveEffects(st, s.tick, "respawn");
                    clearActorDamageIds(key);
                    st.hasLastOwnerPos = false;
                }
                st.spawnMarker = p->spawnGeneration;
            }
        } else {
            auto* npc = findNpc(st.actorId);
            if (npc) {
                if (st.spawnMarker != 0 && npc->transformEpoch != st.spawnMarker) {
                    cancelActiveEffects(st, s.tick, "respawn");
                    clearActorDamageIds(key);
                    st.hasLastOwnerPos = false;
                }
                st.spawnMarker = npc->transformEpoch;
            }
        }
        if (st.tool.empty()) continue;
        processToolTick(st, s.tick);
    }
    // Player auto-sampling state is handled per actor in processToolTick.
    pollPlayerActionsFromInput();
    tickBowProjectiles(s.tick);

    // Grapple orphan audit: attached visuals must have an owning actor state
    // with matching driver; stray active visuals are cleaned with an event.
    for (auto& kv : s.actors) {
        ActorState& st = kv.second;
        if (st.grapple.phase == GrappleState::Phase::Attached &&
            !actorAlive(st.actorId, st.isNpc)) {
            releaseGrapple(st, s.tick, "owner_missing");
        }
    }
    applyPullAuthorityHolds();
}

float movementSpeedScale(uint32_t actorId, bool isNpc)
{
    RuntimeState& s = rt();
    auto it = s.actors.find(actorKey(actorId, isNpc));
    if (it == s.actors.end()) return 1.0f;
    const ActorState& st = it->second;
    float scale = 1.0f;
    if (st.hasToolMods) scale *= st.toolMods.speedScale;
    if (st.hasExplicitMods) scale *= st.explicitMods.speedScale;
    return std::clamp(scale, 0.05f, 10.0f);
}

float clientFovScaleForLocalPlayer()
{
    return rt().clientFovScale;
}

float clientSensitivityScaleForLocalPlayer()
{
    return rt().clientSensitivityScale;
}

void applyClientLocalModifiers(const ActorModifiers& modifiers,
                               uint32_t actorId)
{
    RuntimeState& s = rt();
    s.clientModifierActorId = actorId;
    s.clientFovScale = std::clamp(modifiers.fovScale, 0.05f, 10.0f);
    s.clientSensitivityScale = std::clamp(modifiers.sensitivityScale, 0.05f, 10.0f);
}

bool debugSetAction(uint32_t actorId, bool isNpc, const ToolActionInput& input)
{
    RuntimeState& s = rt();
    auto it = s.actors.find(actorKey(actorId, isNpc));
    if (it == s.actors.end()) return false;
    ActorState& st = it->second;
    st.action = input;
    st.actionRemainingTicks = input.durationTicks;
    st.scripted = true;
    st.debugOverride = true;
    return true;
}

void debugClearInput(uint32_t actorId, bool isNpc)
{
    RuntimeState& s = rt();
    auto it = s.actors.find(actorKey(actorId, isNpc));
    if (it == s.actors.end()) return;
    it->second.debugOverride = false;
}

void clearClientLocalModifiers()
{
    RuntimeState& s = rt();
    s.clientModifierActorId = 0;
    s.clientFovScale = 1.0f;
    s.clientSensitivityScale = 1.0f;
}

void debugSetAmmo(uint32_t actorId, bool isNpc, int clip, int reserve)
{
    RuntimeState& s = rt();
    auto it = s.actors.find(actorKey(actorId, isNpc));
    if (it == s.actors.end()) return;
    it->second.clip = clip;
    it->second.reserve = reserve;
}

void debugKillActor(uint32_t actorId, bool isNpc)
{
    RuntimeState& s = rt();
    auto cancelDeath = [&]() {
        auto it = s.actors.find(actorKey(actorId, isNpc));
        if (it != s.actors.end()) {
            cancelActiveEffects(it->second, s.tick, "death");
        }
    };
    if (isNpc) {
        if (auto* npc = findNpc(actorId)) {
            npc->health = 0;
            cancelDeath();
        }
    } else {
        if (auto* player = findPlayer(actorId)) {
            player->dead = true;
            player->health = 0;
            cancelDeath();
        }
    }
}

bool debugMoveAnchorOffset(uint32_t actorId, bool isNpc,
                           const glm::vec3& delta)
{
    RuntimeState& s = rt();
    auto it = s.actors.find(actorKey(actorId, isNpc));
    if (it == s.actors.end() ||
        it->second.grapple.phase != GrappleState::Phase::Attached ||
        !it->second.grapple.anchorIsActor) {
        return false;
    }
    it->second.grapple.anchorOffset += delta;
    updateVisualRevision();
    return true;
}

bool debugKillFirstNpc()
{
    RuntimeState& s = rt();
    if (!s.npcs) return false;
    for (auto& kv : *s.npcs) {
        if (kv.second.health > 0) {
            const uint32_t id = kv.first;
            kv.second.health = 0;
            auto it = s.actors.find(actorKey(id, true));
            if (it != s.actors.end()) {
                cancelActiveEffects(it->second, s.tick, "death");
            }
            return true;
        }
    }
    return false;
}

// Debug-only negative-case hook: applies the same beam damage id twice through
// the shared damage owner so scenarios can observe duplicate rejection.
int debugDuplicateBeamDamage()
{
    RuntimeState& s = rt();
    if (!s.players || !s.npcs) return 0;
    uint32_t attackerId = MimitaNet::serverHostPlayerId();
    if (attackerId == 0 && !s.players->empty()) attackerId = s.players->begin()->first;
    uint32_t victimId = 0;
    for (const auto& kv : *s.npcs) {
        if (kv.second.health > 0) { victimId = kv.first; break; }
    }
    if (attackerId == 0 || victimId == 0) return 0;
    DamageSpec spec;
    spec.attackerId = attackerId;
    spec.attackerIsNpc = false;
    spec.victimId = victimId;
    spec.victimIsNpc = true;
    spec.damage = 1;
    spec.bodyPart = "torso";
    const auto* npc = findNpc(victimId);
    spec.hitPoint = npc ? npc->pos : glm::vec3(0.0f);
    spec.damageId = "beam:negtest:" + std::to_string(s.tick);
    spec.toolId = "beam";
    spec.actionId = "negtest";
    spec.dedupe = true;
    DamageResult first;
    DamageResult second;
    applyDamageInternal(spec, first);
    applyDamageInternal(spec, second);
    return (first.applied ? 1 : 0) + (second.duplicate ? 2 : 0);
}

} // namespace AimTools

namespace AimTools {
int debugDuplicateBeamDamage();
void debugSetAmmo(uint32_t actorId, bool isNpc, int clip, int reserve);
void debugKillActor(uint32_t actorId, bool isNpc);
bool debugMoveAnchorOffset(uint32_t actorId, bool isNpc,
                           const glm::vec3& delta);
bool debugKillFirstNpc();
bool debugSetAction(uint32_t actorId, bool isNpc,
                    const ToolActionInput& input);
void debugClearInput(uint32_t actorId, bool isNpc);
}

namespace {

std::unordered_map<uint64_t, AimTools::ToolActionInput> gDebugActions;

uint64_t debugActorKey(uint32_t id, bool isNpc)
{
    return static_cast<uint64_t>(id) |
        (isNpc ? static_cast<uint64_t>(0x80000000u) : 0ull);
}

bool parseDebugActor(const std::string& text, uint32_t& id, bool& isNpc)
{
    if (text == "host" || text == "me" || text.empty()) {
        id = MimitaNet::serverHostPlayerId();
        if (id == 0) id = 1;
        isNpc = false;
        return true;
    }
    if (text.rfind("npc:", 0) == 0) {
        id = static_cast<uint32_t>(std::strtoul(text.c_str() + 4, nullptr, 10));
        isNpc = true;
        return id != 0;
    }
    id = static_cast<uint32_t>(std::strtoul(text.c_str(), nullptr, 10));
    isNpc = false;
    if (id == 0) {
        id = MimitaNet::serverHostPlayerId();
        if (id == 0) id = 1;
    }
    return true;
}

std::string joinArgs(const std::vector<std::string>& args, size_t from)
{
    std::string out;
    for (size_t i = from; i < args.size(); ++i) {
        if (!out.empty()) out.push_back(' ');
        out += args[i];
    }
    return out;
}

void registerAimToolCommands()
{
    auto& terminal = Terminal::instance();
    terminal.registerCommand({
        "aimtool",
        "Aim Trainer tool simulation controls and scenario config writer",
        "aimtool writeconfig <project> <json> | configure <tool> <json> | "
        "equip <actor|host> <tool> | act <actor|host> <field> <0|1> | "
        "press|release|hold <actor> <fire|scope|grapple> [ticks] | cleanup [actor] | state [actor]",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog("[AIMTOOL] usage: aimtool <cmd> ...");
                return;
            }
            const std::string cmd = args[0];
            if (cmd == "writeconfig") {
                if (args.size() < 3) {
                    Terminal::instance().addLog("[AIMTOOL] writeconfig <project> <json>");
                    return;
                }
                const std::string projectId = args[1];
                const std::string jsonText = joinArgs(args, 2);
                namespace fs = std::filesystem;
                const fs::path dir = fs::path(
                    MimitaWorldProject::WorldProjectStore::instance().root()) /
                    projectId / "working" / "aim_trainer";
                std::error_code ec;
                fs::create_directories(dir, ec);
                std::ofstream out(dir / "mp_config.json",
                                  std::ios::binary | std::ios::trunc);
                if (!out) {
                    Terminal::instance().addLog(
                        "[AIMTOOL] writeconfig failed: " + dir.string());
                    return;
                }
                out << jsonText;
                out.close();
                Terminal::instance().addLog(
                    "[AIMTOOL] wrote scenario config: " + jsonText);
                return;
            }
            if (cmd == "scenario") {
                if (args.size() < 3) {
                    Terminal::instance().addLog("[AIMTOOL] scenario <project> <preset>");
                    return;
                }
                const std::string projectId = args[1];
                const std::string preset = args[2];
                nlohmann::json cfg;
                cfg["isolation"] = "shared";
                cfg["friendly_fire"] = false;
                cfg["default_mode"] = 1;
                cfg["allowed_tools"] = nlohmann::json::array({"beam"});
                cfg["spawn"] = nlohmann::json{{"separation", 0.0},
                                              {"player_y", -12.0},
                                              {"npc_y", 2.0}};
                cfg["npc"] = nlohmann::json{
                    {"attacks_enabled", false},
                    {"aim_error_deg", 0.0},
                    {"attack_rate_hz", 0.0},
                    {"health", 1000},
                    {"count", 1},
                    {"loadout", nlohmann::json::array({"beam"})},
                    {"movement_profile", "left_right"},
                    {"policy", "left_right"},
                    {"interval_ticks", 60},
                    {"reaction_ticks", 0},
                    {"speed_scale", 0.0}};
                cfg["metrics"] = nlohmann::json{{"sample_ticks", 2},
                                                {"window_ticks", 120},
                                                {"gap_ticks", 12},
                                                {"punch_exclusion_ticks", 8},
                                                {"target_switch_exclusion_ticks", 6},
                                                {"include_raw_samples", false}};
                if (preset == "beam1") {
                    // defaults above
                } else if (preset == "beam2") {
                    cfg["npc"]["count"] = 2;
                } else if (preset == "scope") {
                    cfg["default_mode"] = 3;
                    cfg["allowed_tools"] = nlohmann::json::array({"scoped"});
                } else if (preset == "bow") {
                    cfg["default_mode"] = 4;
                    cfg["allowed_tools"] = nlohmann::json::array({"bow"});
                } else if (preset == "grapple" || preset == "grapple_moving") {
                    cfg["default_mode"] = 4;
                    cfg["allowed_tools"] = nlohmann::json::array({"grapple"});
                    if (preset == "grapple_moving") {
                        // Keep the actor parked at its authored aim point; the
                        // scenario's moveanchor debug step drives the attached
                        // anchor offset deterministically after first contact.
                        cfg["npc"]["speed_scale"] = 0.0;
                        cfg["npc"]["interval_ticks"] = 30;
                    }
                } else if (preset == "npc_beam") {
                    cfg["npc"]["attacks_enabled"] = true;
                    cfg["npc"]["attack_rate_hz"] = 1.0;
                    cfg["npc"]["interval_ticks"] = 60;
                } else if (preset == "scope_npc") {
                    cfg["default_mode"] = 3;
                    cfg["allowed_tools"] = nlohmann::json::array({"scoped"});
                    cfg["npc"]["attacks_enabled"] = true;
                    cfg["npc"]["attack_rate_hz"] = 1.0;
                    cfg["npc"]["loadout"] = nlohmann::json::array({"scoped"});
                } else {
                    Terminal::instance().addLog("[AIMTOOL] unknown preset " + preset);
                    return;
                }
                namespace fs = std::filesystem;
                const fs::path dir = fs::path(
                    MimitaWorldProject::WorldProjectStore::instance().root()) /
                    projectId / "working" / "aim_trainer";
                std::error_code ec;
                fs::create_directories(dir, ec);
                std::ofstream out(dir / "mp_config.json",
                                  std::ios::binary | std::ios::trunc);
                if (!out) {
                    Terminal::instance().addLog(
                        "[AIMTOOL] scenario write failed: " + dir.string());
                    return;
                }
                out << cfg.dump();
                out.close();
                Terminal::instance().addLog(
                    "[AIMTOOL] scenario config " + preset + " written for " + projectId);
                return;
            }
            if (cmd == "setammo") {
                if (args.size() < 4) return;
                uint32_t actorId = 0;
                bool isNpc = false;
                parseDebugActor(args[1], actorId, isNpc);
                AimTools::debugSetAmmo(actorId, isNpc,
                    std::atoi(args[2].c_str()), std::atoi(args[3].c_str()));
                return;
            }
            if (cmd == "moveanchor") {
                if (args.size() < 5) {
                    Terminal::instance().addLog(
                        "[AIMTOOL] moveanchor <actor> <dx> <dy> <dz>");
                    return;
                }
                uint32_t actorId = 0;
                bool isNpc = false;
                parseDebugActor(args[1], actorId, isNpc);
                const glm::vec3 delta(
                    std::strtof(args[2].c_str(), nullptr),
                    std::strtof(args[3].c_str(), nullptr),
                    std::strtof(args[4].c_str(), nullptr));
                if (!AimTools::debugMoveAnchorOffset(actorId, isNpc, delta)) {
                    Terminal::instance().addLog(
                        "[AIMTOOL] moveanchor: actor has no attached actor anchor");
                    return;
                }
                Terminal::instance().addLog(
                    "[AIMTOOL] moveanchor applied to actor " +
                    std::to_string(actorId));
                return;
            }
            if (cmd == "kill" || cmd == "killnpc") {
                if (cmd == "killnpc" || args.size() < 2) {
                    AimTools::debugKillFirstNpc();
                    return;
                }
                uint32_t actorId = 0;
                bool isNpc = false;
                parseDebugActor(args[1], actorId, isNpc);
                AimTools::debugKillActor(actorId, isNpc);
                return;
            }
            if (cmd == "dupe") {
                const int result = AimTools::debugDuplicateBeamDamage();
                Terminal::instance().addLog(
                    "[AIMTOOL] duplicate probe result=" + std::to_string(result));
                return;
            }
            if (cmd == "configure") {
                if (args.size() < 3) {
                    Terminal::instance().addLog("[AIMTOOL] configure <tool> <json>");
                    return;
                }
                const std::string tool = args[1];
                const std::string jsonText = joinArgs(args, 2);
                const nlohmann::json spec =
                    nlohmann::json::parse(jsonText, nullptr, false);
                std::string err;
                const bool ok = AimTools::configureTool(
                    tool, spec.is_discarded() ? nlohmann::json::object() : spec, err);
                Terminal::instance().addLog(
                    std::string("[AIMTOOL] configure ") + tool +
                    (ok ? " ok" : " rejected: " + err));
                return;
            }
            if (cmd == "equip") {
                if (args.size() < 3) {
                    Terminal::instance().addLog("[AIMTOOL] equip <actor|host> <tool>");
                    return;
                }
                uint32_t actorId = 0;
                bool isNpc = false;
                parseDebugActor(args[1], actorId, isNpc);
                std::string err;
                const bool ok = AimTools::equip(actorId, isNpc, args[2], err);
                Terminal::instance().addLog(
                    std::string("[AIMTOOL] equip ") + args[2] +
                    (ok ? " ok" : " failed: " + err));
                return;
            }
            if (cmd == "unequip") {
                if (args.size() < 2) return;
                uint32_t actorId = 0;
                bool isNpc = false;
                parseDebugActor(args[1], actorId, isNpc);
                std::string err;
                AimTools::unequip(actorId, isNpc,
                                  args.size() > 2 ? args[2] : "debug", err);
                return;
            }
            if (cmd == "act") {
                if (args.size() < 4) {
                    Terminal::instance().addLog("[AIMTOOL] act <actor|host> <field> <0|1>");
                    return;
                }
                uint32_t actorId = 0;
                bool isNpc = false;
                parseDebugActor(args[1], actorId, isNpc);
                const uint64_t key = debugActorKey(actorId, isNpc);
                AimTools::ToolActionInput& in = gDebugActions[key];
                const bool value = args[3] != "0" && args[3] != "false";
                const std::string& field = args[2];
                if (field == "fire_held") in.fireHeld = value;
                else if (field == "fire_pressed") in.firePressed = value;
                else if (field == "fire_released") in.fireReleased = value;
                else if (field == "scope_held") in.scopeHeld = value;
                else if (field == "scope_pressed") in.scopePressed = value;
                else if (field == "scope_released") in.scopeReleased = value;
                else if (field == "grapple_held") in.grappleHeld = value;
                else if (field == "grapple_pressed") in.grapplePressed = value;
                else if (field == "grapple_released") in.grappleReleased = value;
                else if (field == "duration_ticks") {
                    in.durationTicks = static_cast<uint32_t>(
                        std::max(0, std::atoi(args[3].c_str())));
                } else {
                    Terminal::instance().addLog("[AIMTOOL] unknown action field " + field);
                    return;
                }
                AimTools::debugSetAction(actorId, isNpc, in);
                in.firePressed = false;
                in.fireReleased = false;
                in.scopePressed = false;
                in.scopeReleased = false;
                in.grapplePressed = false;
                in.grappleReleased = false;
                return;
            }
            if (cmd == "press" || cmd == "release" || cmd == "hold") {
                if (args.size() < 3) {
                    Terminal::instance().addLog(
                        "[AIMTOOL] press|release|hold <actor> <fire|scope|grapple> [ticks]");
                    return;
                }
                uint32_t actorId = 0;
                bool isNpc = false;
                parseDebugActor(args[1], actorId, isNpc);
                const uint64_t key = debugActorKey(actorId, isNpc);
                AimTools::ToolActionInput& in = gDebugActions[key];
                const std::string& which = args[2];
                const bool press = cmd != "release";
                if (which == "fire") {
                    in.fireHeld = press;
                    in.firePressed = press;
                    in.fireReleased = !press;
                } else if (which == "scope") {
                    in.scopeHeld = press;
                    in.scopePressed = press;
                    in.scopeReleased = !press;
                } else if (which == "grapple") {
                    in.grappleHeld = press;
                    in.grapplePressed = press;
                    in.grappleReleased = !press;
                }
                if (cmd == "hold" && args.size() >= 4) {
                    in.durationTicks = static_cast<uint32_t>(
                        std::max(1, std::atoi(args[3].c_str())));
                } else if (cmd != "hold") {
                    in.durationTicks = 0;
                }
                AimTools::debugSetAction(actorId, isNpc, in);
                in.firePressed = false;
                in.fireReleased = false;
                in.scopePressed = false;
                in.scopeReleased = false;
                in.grapplePressed = false;
                in.grappleReleased = false;
                return;
            }
            if (cmd == "input") {
                uint32_t actorId = 0;
                bool isNpc = false;
                parseDebugActor(args.size() > 1 ? args[1] : "host", actorId, isNpc);
                AimTools::debugClearInput(actorId, isNpc);
                return;
            }
            if (cmd == "cleanup") {
                if (args.size() >= 2) {
                    uint32_t actorId = 0;
                    bool isNpc = false;
                    parseDebugActor(args[1], actorId, isNpc);
                    AimTools::cleanupActor(actorId, isNpc,
                                           args.size() > 2 ? args[2] : "debug");
                } else {
                    AimTools::cleanup("debug");
                }
                return;
            }
            if (cmd == "state") {
                uint32_t actorId = 0;
                bool isNpc = false;
                parseDebugActor(args.size() > 1 ? args[1] : "host", actorId, isNpc);
                Terminal::instance().addLog(
                    "[AIMTOOL] state " + AimTools::stateJson(actorId, isNpc));
                return;
            }
            Terminal::instance().addLog("[AIMTOOL] unknown command " + cmd);
        },
        "2026-12-28", CommandCategory::Debug
    });
}

struct AimToolCommandRegistrar
{
    AimToolCommandRegistrar() { registerAimToolCommands(); }
};

AimToolCommandRegistrar gAimToolCommandRegistrar;

} // namespace
