// 08 31 2026, 17 14
/* purpose
* Handles authoritative generic AttackRequest validation and execution dispatch.
* Routes hitscan, physical-contact, and projectile weapon definitions through one request path.
* Owns attack idempotency, ammo/cooldown mutation, and server damage decisions for migrated weapons.
* Validates client-first hitscan claims, caps impossible damage, and adopts plausible aggregates.
* Does NOT implement packet polling, client prediction, rendering, or audio presentation.
* Does NOT own projectile simulation internals, render correction, or legacy direct fire packets.
*/

#include "combat/weapon-definition.h"
#include "network/server-player.h"
#include "network/server-npc.h"
#include "network/server-headless-world.h"
#include <nlohmann/json.hpp>
#include "network/schema/packet-ids.h"
#include "network/schema/packet-common.h"
#include "network/schema/packet-combat.h"
#include "network/simulation-constants.h"
#include "network/server-attack-clock.h"
#include "network/server.h"
#include "network/server-contact.h"
#include "network/network-weapons.h"
#include "network/server-gamemode.h"
#include "network/disagreement-visuals.h"
#include "combat/weapon-execution.h"
#include "combat/weapon-registry.h"
#include "combat/weapon-melee-config.h"
#include "combat/weapon-fire.h"
#include "combat/weapon-runtime.h"
#include "config/networking-config.h"
#include "entities/actor-body.h"
#include "entities/actor-part-transforms.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "hot-reload/module-host.h"
#include "modules/api/network-policy-api.h"
#include "impact/impact-system.h"
#include "persistence/persistence-emit.h"

#include <cmath>
#include <algorithm>
#include <unordered_map>
#include <vector>

namespace MimitaNet {
namespace {

static bool finiteVec3(const glm::vec3& v)
{
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

// Hard ceiling for a client-claimed hitscan aggregate. The server trusts a
// plausible claim exactly, but never accepts more than one maximum-damage
// pellet per configured pellet.
static int maxClaimedHitscanDamage(const WeaponDefinition& def, int pelletCount)
{
    int best = 0;
    for (const char* part : {"head", "torso", "leg"})
    {
        best = std::max(best, WeaponExecution::computeHitscanDamage(
            def, part, 0.0f, 1.0f));
    }
    if (best <= 0)
        best = std::max(1, (int)std::round(
            def.damage * std::max(0.0f, def.damageScale)));
    return best * std::max(1, pelletCount);
}

static glm::vec3 normalizedOrZero(const glm::vec3& v)
{
    if (!finiteVec3(v) || glm::length(v) <= 0.0001f)
        return glm::vec3(0.0f);
    return glm::normalize(v);
}

// Cadence is owned by wall-clock milliseconds, not ticks. The old tick-based
// deadline helper was removed with the queued-fire change.

// Wire reason codes already used by AttackResultPacket. 9 and 10 are the queue
// outcomes; both fit the existing uint8_t reason field, so no protocol change.
static constexpr uint8_t ATTACK_REASON_QUEUE_FULL = 9;
static constexpr uint8_t ATTACK_REASON_EXPIRED = 10;

static const char* attackReasonName(uint8_t reason)
{
    switch (reason)
    {
        case 0:  return "accepted";
        case 1:  return "cooldown";
        case 2:  return "dead";
        case 3:  return "ammo";
        case 4:  return "weapon_not_equipped";
        case 5:  return "aim_invalid";
        case 6:  return "suppressed";
        case 7:  return "mode_gate";
        case 8:  return "spawn_invalid";
        case ATTACK_REASON_QUEUE_FULL: return "queue_full";
        case ATTACK_REASON_EXPIRED:    return "expired";
        default: return "unknown_reason";
    }
}

// Wall-clock cadence from the definition. The server reports the same cadence
// to the client as a tick deadline so existing prediction stays coherent.
static uint32_t cadenceMsFor(const WeaponDefinition& def)
{
    if (def.fireDelay <= 0.0f)
        return 0;
    return (uint32_t)std::max(1.0, std::round(def.fireDelay * 1000.0));
}

static uint64_t cadenceDeadlineTick(const WeaponDefinition& def, uint32_t tick)
{
    const uint32_t cadenceMs = cadenceMsFor(def);
    if (cadenceMs == 0)
        return tick;
    return (uint64_t)tick +
        (uint64_t)std::ceil((double)cadenceMs * (double)SERVER_TICK_RATE / 1000.0);
}

// Build a target's body-part AABBs for hit validation. When the target has an
// active replicated limb pose (ragdoll / physical / hybrid), use its
// owner-computed hitboxes — the exact shapes the shooter rendered. Otherwise
// fall back to the static default-pose template at the rewound pose + yaw.
static void buildTargetBodyPartBoxes(
    std::vector<WeaponExecution::PlayerTarget::BodyPartBox>& out,
    const glm::vec3& pos, float yaw, const RagdollReplicationPose* pose,
    const ActorBodyState* body = nullptr)
{
    out.clear();

    if (pose && pose->active && pose->count > 0)
    {
        out.reserve(pose->count);
        for (int i = 0; i < pose->count && i < kRagdollLimbCount; ++i)
        {
            const RagdollLimbState& limb = pose->limbs[i];
            if (glm::length(limb.hitHalf) <= 1e-5f)
                continue;
            const ActorBodyPart actorPart = actorBodyPartFromRagdollIndex(i);
            if (body && body->destroyed(actorPart))
                continue;
            WeaponExecution::PlayerTarget::BodyPartBox box;
            box.center = limb.hitCenter;
            box.half = limb.hitHalf;
            box.bodyPart =
                (WeaponExecution::HitBodyPart)ragdollReplicatedBodyPart(i);
            box.actorPart = (uint8_t)actorPart;
            out.push_back(box);
        }
        if (!out.empty())
            return;
    }

    if (const auto* tpl = standardPlayerBodyTemplate())
    {
        const float c = std::cos(yaw);
        const float s = std::sin(yaw);
        out.reserve(tpl->size());
        for (const auto& t : *tpl)
        {
            if (body && t.actorPart != 0xFF &&
                body->destroyed((ActorBodyPart)t.actorPart))
                continue;
            const glm::vec3 off(t.offset.x * c - t.offset.y * s,
                                t.offset.x * s + t.offset.y * c,
                                t.offset.z);
            WeaponExecution::PlayerTarget::BodyPartBox box;
            box.center = pos + off;
            box.half = t.half;
            box.bodyPart = (WeaponExecution::HitBodyPart)t.bodyPart;
            box.actorPart = t.actorPart;
            out.push_back(box);
        }
    }
}

// Server-authoritative boxes for the authored playable primitive character:
// same authored part definitions, current Luau pose and rewound root the
// clients render, with collision=false parts excluded.
static bool fillPrimitivePlayerBodyBoxes(
    std::vector<WeaponExecution::PlayerTarget::BodyPartBox>& out,
    uint32_t playerId, const glm::vec3& pos, float yawRadians, uint32_t tick)
{
    std::vector<ActorParts::PrimitivePoseBox> boxes;
    if (!ActorParts::buildPlayerCharacterPoseBoxes(
            playerId, pos, yawRadians, tick, boxes))
        return false;
    out.clear();
    out.reserve(boxes.size());
    static std::unordered_map<uint32_t, uint32_t> lastLogTick;
    uint32_t& logged = lastLogTick[playerId];
    const bool shouldLog = logged == 0 || tick == 0 || tick >= logged + 30u;
    nlohmann::json boxList = nlohmann::json::array();
    if (shouldLog) logged = tick == 0 ? 1u : tick;
    for (const ActorParts::PrimitivePoseBox& source : boxes)
    {
        WeaponExecution::PlayerTarget::BodyPartBox box;
        box.center = source.center;
        box.half = source.half;
        box.bodyPart = source.name == "head"
            ? WeaponExecution::HitBodyPart::Head
            : (source.name == "leftLeg" || source.name == "rightLeg")
                ? WeaponExecution::HitBodyPart::Leg
                : WeaponExecution::HitBodyPart::Torso;
        box.actorPart =
            static_cast<uint8_t>(actorBodyPartFromName(source.name));
        out.push_back(box);
        if (shouldLog)
            boxList.push_back({
                {"name", source.name},
                {"center", {source.center.x, source.center.y, source.center.z}},
                {"half", {source.half.x, source.half.y, source.half.z}}});
    }
    if (shouldLog)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::World, StructuredLevel::Important,
            "map-editor.actor.primitive.server_boxes", "player:" + std::to_string(playerId),
            "server validated player hits against authored primitive part boxes",
            tick,
            nlohmann::json{{"player_id", playerId},
                           {"tick", tick},
                           {"box_count", boxes.size()},
                           {"boxes", std::move(boxList)},
                           {"source", "server_attack_validation"}});
    }
    return true;
}

static void fillTargetBodyParts(WeaponExecution::PlayerTarget& targetDesc,
                                const glm::vec3& pos, float yaw,
                                const RagdollReplicationPose* pose = nullptr,
                                const ActorBodyState* body = nullptr,
                                const std::vector<
                                    WeaponExecution::PlayerTarget::BodyPartBox>*
                                    overrideBoxes = nullptr)
{
    if (overrideBoxes)
    {
        targetDesc.bodyParts = *overrideBoxes;
        return;
    }
    buildTargetBodyPartBoxes(targetDesc.bodyParts, pos, yaw, pose, body);
}

// Does the claimed hit point land inside any reconstructed body-part box
// (expanded by tolerance)? Fills claimPart from the actual part if the client
// didn't specify one.
static bool claimedHitInBodyParts(const glm::vec3& claimedHit,
                                  const glm::vec3& pos, float yaw,
                                  float tolerance, uint8_t& claimPart,
                                  const RagdollReplicationPose* pose = nullptr,
                                  const ActorBodyState* body = nullptr,
                                  const std::vector<
                                      WeaponExecution::PlayerTarget::BodyPartBox>*
                                      overrideBoxes = nullptr)
{
    std::vector<WeaponExecution::PlayerTarget::BodyPartBox> boxes;
    if (overrideBoxes)
        boxes = *overrideBoxes;
    else
        buildTargetBodyPartBoxes(boxes, pos, yaw, pose, body);
    for (const auto& box : boxes)
    {
        const glm::vec3 half = box.half + glm::vec3(tolerance);
        if (claimedHit.x >= box.center.x - half.x && claimedHit.x <= box.center.x + half.x &&
            claimedHit.y >= box.center.y - half.y && claimedHit.y <= box.center.y + half.y &&
            claimedHit.z >= box.center.z - half.z && claimedHit.z <= box.center.z + half.z)
        {
            claimPart = box.bodyPart == WeaponExecution::HitBodyPart::Head ? 1
                : (box.bodyPart == WeaponExecution::HitBodyPart::Leg ? 3 : 2);
            return true;
        }
    }
    return false;
}

// NPC hit validation must use the NPC's replicated body-part boxes, not the
// standard humanoid template. Random avatars and monsters keep their real
// parts in physicalBody.extraParts, and their server samples are recorded from
// both lists. Returns false when no body samples exist so callers can fall back
// to the template for legacy actors.
static bool buildNpcTargetBodyPartBoxes(
    std::vector<WeaponExecution::PlayerTarget::BodyPartBox>& out,
    const ServerNpc& npc, uint32_t tick)
{
    out.clear();
    const ServerNpcBodyPartSample* parts = nullptr;
    uint8_t count = 0;
    if (tick != 0 && getNpcBodyPartsAtTick(npc, tick, &parts, &count) &&
        parts && count > 0)
    {
        out.reserve(count);
        for (uint8_t i = 0; i < count; ++i)
        {
            if (parts[i].actorPart != 0xFF &&
                npc.body.destroyed((ActorBodyPart)parts[i].actorPart))
                continue;
            WeaponExecution::PlayerTarget::BodyPartBox box;
            box.center = {parts[i].cx, parts[i].cy, parts[i].cz};
            box.half = {parts[i].hx, parts[i].hy, parts[i].hz};
            box.bodyPart = (WeaponExecution::HitBodyPart)parts[i].bodyPart;
            box.actorPart = parts[i].actorPart;
            out.push_back(box);
        }
        return true;
    }
    if (npc.bodyPartCount > 0)
    {
        out.reserve(npc.bodyPartCount);
        for (uint8_t i = 0; i < npc.bodyPartCount &&
                           i < npc.bodyParts.size(); ++i)
        {
            const ServerNpcBodyPartSample& part = npc.bodyParts[i];
            if (part.actorPart != 0xFF &&
                npc.body.destroyed((ActorBodyPart)part.actorPart))
                continue;
            WeaponExecution::PlayerTarget::BodyPartBox box;
            box.center = {part.cx, part.cy, part.cz};
            box.half = {part.hx, part.hy, part.hz};
            box.bodyPart = (WeaponExecution::HitBodyPart)part.bodyPart;
            box.actorPart = part.actorPart;
            out.push_back(box);
        }
        return !out.empty();
    }
    return false;
}

static WeaponExecution::PlayerTarget::BodyPartBox npcCapsuleBox(
    const ServerNpc& npc, const glm::vec3& pos)
{
    const float scale = npc.sizeScale > 0.0f ? npc.sizeScale : 1.0f;
    WeaponExecution::PlayerTarget::BodyPartBox box;
    box.center = pos;
    box.half = {PLAYER_RADIUS * scale, PLAYER_RADIUS * scale,
                PLAYER_HEIGHT * scale * 0.5f};
    box.bodyPart = WeaponExecution::HitBodyPart::Torso;
    box.actorPart = (uint8_t)ActorBodyPart::Torso;
    return box;
}

static void fillNpcTargetBodyParts(WeaponExecution::PlayerTarget& target,
                                   const ServerNpc& npc, uint32_t tick)
{
    if (!buildNpcTargetBodyPartBoxes(target.bodyParts, npc, tick))
    {
        glm::vec3 pos = npc.pos;
        float yaw = npc.yaw;
        if (tick != 0)
            getNpcPoseAtTick(npc, tick, pos, yaw);
        // No replicated collision body (headless random avatar/monster yet):
        // use the authoritative actor capsule as a wide plausible-volume
        // fallback. The client still shows its own precise trace.
        target.bodyParts.clear();
        target.bodyParts.push_back(npcCapsuleBox(npc, pos));
    }
}

static bool claimedHitInNpcBodyParts(const glm::vec3& claimedHit,
                                     const ServerNpc& npc, uint32_t tick,
                                     float tolerance, uint8_t& claimPart)
{
    std::vector<WeaponExecution::PlayerTarget::BodyPartBox> boxes;
    if (!buildNpcTargetBodyPartBoxes(boxes, npc, tick))
    {
        glm::vec3 pos = npc.pos;
        if (tick != 0)
        {
            float yaw = npc.yaw;
            getNpcPoseAtTick(npc, tick, pos, yaw);
        }
        boxes.push_back(npcCapsuleBox(npc, pos));
    }
    for (const auto& box : boxes)
    {
        const glm::vec3 half = box.half + glm::vec3(tolerance);
        if (claimedHit.x >= box.center.x - half.x &&
            claimedHit.x <= box.center.x + half.x &&
            claimedHit.y >= box.center.y - half.y &&
            claimedHit.y <= box.center.y + half.y &&
            claimedHit.z >= box.center.z - half.z &&
            claimedHit.z <= box.center.z + half.z)
        {
            claimPart = box.bodyPart == WeaponExecution::HitBodyPart::Head ? 1
                : (box.bodyPart == WeaponExecution::HitBodyPart::Leg ? 3 : 2);
            return true;
        }
    }
    return false;
}

} // namespace

// ── Idempotent attack result cache ────────────────────────────────────
// Keyed by (playerId, spawnGeneration, requestId).
// A retry returns the exact same result without mutating gameplay state.
struct CachedAttackResult {
    uint32_t playerId = 0;
    uint32_t spawnGeneration = 0;
    uint32_t requestId = 0;
    bool accepted = false;
    uint8_t reason = 0;
    uint32_t projectileId = 0;
    int32_t magazineAmmo = 0;
    int32_t reserveAmmo = 0;
    uint64_t nextAllowedFireTick = 0;
    uint32_t stateRevision = 0;
    uint16_t weaponDefNetworkId = 0;
    uint8_t hitVerdict = 0;
    bool valid = false;
};
static CachedAttackResult s_attackCache[64];
static uint8_t s_attackCacheNext = 0;

static void cacheAttackResult(const ServerPlayer& player, const AttackRequestPacket* req,
    bool accepted, uint8_t reason, uint32_t projectileId,
    int32_t magazineAmmo, int32_t reserveAmmo,
    uint64_t nextAllowedFireTick, uint32_t stateRevision,
    uint8_t hitVerdict)
{
    auto& slot = s_attackCache[s_attackCacheNext];
    slot.playerId = player.id;
    slot.spawnGeneration = req->spawnGeneration;
    slot.requestId = req->requestId;
    slot.accepted = accepted;
    slot.reason = reason;
    slot.projectileId = projectileId;
    slot.magazineAmmo = magazineAmmo;
    slot.reserveAmmo = reserveAmmo;
    slot.nextAllowedFireTick = nextAllowedFireTick;
    slot.stateRevision = stateRevision;
    slot.weaponDefNetworkId = req->weaponDefNetworkId;
    slot.hitVerdict = hitVerdict;
    slot.valid = true;
    s_attackCacheNext = (s_attackCacheNext + 1) % 64;
}

static bool lookupCachedAttackResult(const ServerPlayer& player, const AttackRequestPacket* req,
    AttackResultPacket& out)
{
    for (int i = 0; i < 64; ++i)
    {
        const auto& c = s_attackCache[i];
        if (!c.valid) continue;
        if (c.playerId == player.id && c.spawnGeneration == req->spawnGeneration && c.requestId == req->requestId)
        {
            out.header.type = PACKET_ATTACK_RESULT;
            out.header.playerId = player.id;
            out.requestId = req->requestId;
            out.spawnGeneration = req->spawnGeneration;
            out.accepted = c.accepted ? 1 : 0;
            out.reason = c.reason;
            out.projectileId = c.projectileId;
            out.magazineAmmo = c.magazineAmmo;
            out.reserveAmmo = c.reserveAmmo;
            out.nextAllowedFireTick = c.nextAllowedFireTick;
            out.stateRevision = c.stateRevision;
            out.weaponDefNetworkId = c.weaponDefNetworkId;
            out.hitVerdict = c.hitVerdict;
            return true;
        }
    }
    return false;
}

// ── Helper: send generic AttackResult to the requesting player ───────
static void sendAttackResult(SOCKET sock, ServerPlayer& player,
    const AttackRequestPacket* req, uint32_t tick,
    bool accepted, uint8_t reason, uint32_t projectileId,
    int32_t magazineAmmo, int32_t reserveAmmo,
    uint64_t nextAllowedFireTick, uint32_t stateRevision,
    uint8_t hitVerdict = 0)
{
    AttackResultPacket result{};
    result.header.type = PACKET_ATTACK_RESULT;
    result.header.tick = tick;
    result.header.playerId = player.id;
    result.requestId = req->requestId;
    result.spawnGeneration = req->spawnGeneration;
    result.accepted = accepted ? 1 : 0;
    result.reason = reason;
    result.projectileId = projectileId;
    result.magazineAmmo = magazineAmmo;
    result.reserveAmmo = reserveAmmo;
    result.nextAllowedFireTick = nextAllowedFireTick;
    result.stateRevision = stateRevision;
    result.serverTick = tick;
    result.weaponDefNetworkId = req->weaponDefNetworkId;
    result.hitVerdict = hitVerdict;

    // One authoritative result record per attack request. This is the server
    // accept/reject boundary the AI scenarios correlate against; it is bounded
    // (one per request) and never logged per tick.
    // R-AIM-DIRECTION-01: include the request aim origin/direction that the
    // authoritative trace consumed so requested, client and server directions
    // join by request_id.
    const glm::vec3 resultAimOrigin(req->aimOriginX, req->aimOriginY, req->aimOriginZ);
    const glm::vec3 resultAimDir = normalizedOrZero(
        glm::vec3(req->aimDirX, req->aimDirY, req->aimDirZ));
    const glm::vec3 resultMuzzlePos(req->muzzlePosX, req->muzzlePosY, req->muzzlePosZ);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Weapons, StructuredLevel::Important,
        "weapon.attack.result", std::to_string(player.id), "attack-authoritative-result",
        tick,
        nlohmann::json{{"request_id", req->requestId},
                       {"spawn_generation", req->spawnGeneration},
                       {"server_spawn_generation", player.spawnGeneration},
                       {"weapon_def_network_id", req->weaponDefNetworkId},
                       {"client_slot", req->equippedSlot},
                       {"server_equipped_native_slot", player.equippedSlot},
                       {"accepted", accepted},
                       {"reason", reason},
                       {"projectile_id", projectileId},
                       {"magazine_ammo", magazineAmmo},
                       {"reserve_ammo", reserveAmmo},
                       {"next_allowed_fire_tick", nextAllowedFireTick},
                       {"state_revision", stateRevision},
                       {"hit_verdict", hitVerdict},
                       {"aim_origin", {resultAimOrigin.x, resultAimOrigin.y, resultAimOrigin.z}},
                       {"aim_dir", {resultAimDir.x, resultAimDir.y, resultAimDir.z}},
                       {"muzzle_pos", {resultMuzzlePos.x, resultMuzzlePos.y, resultMuzzlePos.z}}});

    // Joinnable terminal records for the shot funnel. Exactly one of these is
    // written per unique request_id because the idempotency cache short-circuits
    // retransmits above this function.
    {
        ServerPlayer::CombatWindow& window = player.combatWindow;
        const bool scheduled = player.scheduledReleaseRequestId != 0 &&
            player.scheduledReleaseRequestId == req->requestId;
        const uint32_t waitedTicks =
            scheduled && tick >= player.scheduledReleaseEnqueueTick
                ? tick - (uint32_t)player.scheduledReleaseEnqueueTick : 0u;
        if (accepted)
        {
            window.fired++;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Important,
                "weapon.attack.fired", std::to_string(player.id),
                "attack-committed", tick,
                nlohmann::json{{"request_id", req->requestId},
                               {"requested_tick", req->clientSimulationTick},
                               {"fired_tick", tick},
                               {"waited_ticks", waitedTicks},
                               {"spawn_generation", req->spawnGeneration},
                               {"weapon_def_network_id", req->weaponDefNetworkId},
                               {"projectile_id", projectileId},
                               {"hit_verdict", hitVerdict}});
        }
        else
        {
            window.rejected++;
            if (reason < window.rejectedByReason.size())
                window.rejectedByReason[reason]++;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Important,
                "weapon.attack.rejected", std::to_string(player.id),
                attackReasonName(reason), tick,
                nlohmann::json{{"request_id", req->requestId},
                               {"reason", attackReasonName(reason)},
                               {"reason_code", reason},
                               {"requested_tick", req->clientSimulationTick},
                               {"rejected_tick", tick},
                               {"waited_ticks", waitedTicks},
                               {"spawn_generation", req->spawnGeneration},
                               {"server_spawn_generation", player.spawnGeneration},
                               {"weapon_def_network_id", req->weaponDefNetworkId}});
        }
    }

    // Cache the result so retries are idempotent
    cacheAttackResult(player, req, accepted, reason, projectileId,
        magazineAmmo, reserveAmmo, nextAllowedFireTick, stateRevision, hitVerdict);

    serverSendToPlayer(sock, player, &result, sizeof(result));
}

// ── Broadcast a disagreement when an attack is rejected ──────────────
static void emitAttackRejection(
    SOCKET sock,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    uint32_t tick,
    uint64_t& totalPacketsOut,
    DisagreementRetransmitState* retransmitState,
    const ServerPlayer& shooter,
    uint32_t requestId,
    const char* description)
{
    if (!retransmitState)
        return;
    if (!shouldEmitDisagreement(retransmitState->rateLimit, tick,
                                disagreementMinTicks()))
        return;
    const glm::vec3 at = shooter.pos + glm::vec3(0.0f, 0.0f, 1.2f);
    sendDisagreementToAll(sock, players, DISAGREEMENT_INVALID_STATE,
                          retransmitState->nextEventId++, requestId,
                          shooter.id, 0u, at, glm::vec3(0.0f), description,
                          tick, totalPacketsOut, retransmitState);
}

// ── Generic attack validation + dispatch ─────────────────────────────
void handleAttackRequest(
    SOCKET sock,
    const sockaddr_in& from,
    const char* buffer,
    int bytes,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    std::unordered_map<uint32_t, ServerNpc>& npcs,
    std::unordered_map<uint32_t, ServerProjectile>& projectiles,
    uint32_t& nextProjectileId,
    const HeadlessWorld& world,
    uint32_t tick,
    uint64_t& totalPacketsOut,
    DisagreementRetransmitState* retransmitState)
{
    if (bytes < (int)sizeof(AttackRequestPacket))
        return;

    const AttackRequestPacket* req = reinterpret_cast<const AttackRequestPacket*>(buffer);

    auto shooterIt = players.find(req->header.playerId);
    if (shooterIt == players.end() || !sameAddress(shooterIt->second.addr, from))
        return;

    ServerPlayer& shooter = shooterIt->second;
    const bool scheduledRelease = shooter.scheduledReleaseRequestId != 0 &&
        shooter.scheduledReleaseRequestId == req->requestId;

    // ── Idempotency check — cache lookup first, before any validation ──
    // Retransmits must not count as new requests or consume the flood budget.
    {
        AttackResultPacket cached;
        if (lookupCachedAttackResult(shooter, req, cached))
        {
            Debug::log(Debug::Category::Weapons, "[ATTACK CACHE HIT] playerId=%u requestId=%u spawnGen=%u accepted=%d reason=%d\n",
                       shooter.id, req->requestId, req->spawnGeneration, (int)cached.accepted, (int)cached.reason);
            serverSendToPlayer(sock, shooter, &cached, sizeof(cached));
            return;
        }
    }

    if (!scheduledRelease)
    {
        shooter.combatWindow.received++;
        // ── Per-tick incoming packet flood guard ───────────────────────
        if (++shooter.attackPktsThisTick > ServerPlayer::MAX_ATTACK_PKTS_PER_TICK)
        {
            emitAttackRejection(sock, players, tick, totalPacketsOut, retransmitState,
                                shooter, req->requestId, "FLOOD SUPPRESSED");
            sendAttackResult(sock, shooter, req, tick, false, 6, 0, -1, -1, 0, 0);
            return;
        }
        Debug::log(Debug::Category::Weapons, "[ATTACK REQUEST RX] playerId=%u requestId=%u spawnGen=%u weaponDefNetId=%u slot=%d\n",
                   shooter.id, req->requestId, req->spawnGeneration, req->weaponDefNetworkId, req->equippedSlot);
        const glm::vec3 receivedAimOrigin(req->aimOriginX, req->aimOriginY, req->aimOriginZ);
        const glm::vec3 receivedAimDir = normalizedOrZero(
            glm::vec3(req->aimDirX, req->aimDirY, req->aimDirZ));
        const glm::vec3 receivedMuzzle(req->muzzlePosX, req->muzzlePosY, req->muzzlePosZ);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Weapons, StructuredLevel::Important,
            "weapon.attack.received", std::to_string(shooter.id),
            "attack-request-received", tick,
            nlohmann::json{{"request_id", req->requestId},
                           {"client_tick", req->header.tick},
                           {"client_simulation_tick", req->clientSimulationTick},
                           {"spawn_generation", req->spawnGeneration},
                           {"server_spawn_generation", shooter.spawnGeneration},
                           {"weapon_def_network_id", req->weaponDefNetworkId},
                           {"slot", req->equippedSlot},
                           {"spawn_state", (int)shooter.spawnState},
                           {"aim_origin", {receivedAimOrigin.x, receivedAimOrigin.y, receivedAimOrigin.z}},
                           {"aim_dir", {receivedAimDir.x, receivedAimDir.y, receivedAimDir.z}},
                           {"muzzle_pos", {receivedMuzzle.x, receivedMuzzle.y, receivedMuzzle.z}}});
    }

    // ── Spawn state check — not Active yet ────────────────────────────
    if (shooter.spawnState != ServerPlayer::Active)
    {
        Debug::log(Debug::Category::Weapons, "[ATTACK REJECT] playerId=%u requestId=%u spawnState not Active — awaiting spawn ack\n",
                   shooter.id, req->requestId);
        emitAttackRejection(sock, players, tick, totalPacketsOut, retransmitState,
                            shooter, req->requestId, "NOT SPAWNED");
        sendAttackResult(sock, shooter, req, tick, false, 8, 0, -1, -1, 0, 0);
        return;
    }

    // ── Resolve weapon definition ──────────────────────────────────────
    const std::string* wepId = weaponIdForDefNetworkId(req->weaponDefNetworkId);
    if (!wepId)
    {
        Debug::log(Debug::Category::Weapons, "[ATTACK] playerId=%u requestId=%u unknown weaponDefNetworkId=%u\n",
                   shooter.id, req->requestId, req->weaponDefNetworkId);
        emitAttackRejection(sock, players, tick, totalPacketsOut, retransmitState,
                            shooter, req->requestId, "UNKNOWN WEAPON");
        sendAttackResult(sock, shooter, req, tick, false, 7, 0, -1, -1, 0, 0);
        return;
    }

    const WeaponDefinition* def = WeaponRegistry::instance().get(*wepId);
    if (!def)
    {
        Debug::log(Debug::Category::Weapons, "[ATTACK] playerId=%u requestId=%u weaponId=%s not in registry\n",
                   shooter.id, req->requestId, wepId->c_str());
        emitAttackRejection(sock, players, tick, totalPacketsOut, retransmitState,
                            shooter, req->requestId, "UNKNOWN WEAPON");
        sendAttackResult(sock, shooter, req, tick, false, 7, 0, -1, -1, 0, 0);
        return;
    }

    if (!serverCommunityWeaponAllowed(shooter, def->id))
    {
        Debug::log(Debug::Category::Weapons,
            "[COMMUNITY WEAPON REJECT] playerId=%u requestId=%u weapon=%s reason=weapon-set\n",
            shooter.id, req->requestId, def->id.c_str());
        emitAttackRejection(sock, players, tick, totalPacketsOut, retransmitState,
                            shooter, req->requestId, "WEAPON SET DISABLED");
        sendAttackResult(sock, shooter, req, tick, false, 7, 0, -1, -1, 0, 0);
        return;
    }

    // ── Validate spawn generation ──────────────────────────────────────
    if (req->spawnGeneration == 0 || req->spawnGeneration != shooter.spawnGeneration)
    {
        Debug::log(Debug::Category::Weapons, "[ATTACK REJECT] playerId=%u requestId=%u stale spawnGeneration req=%u cur=%u\n",
                   shooter.id, req->requestId, req->spawnGeneration, shooter.spawnGeneration);
        emitAttackRejection(sock, players, tick, totalPacketsOut, retransmitState,
                            shooter, req->requestId, "STALE SPAWN GENERATION");
        sendAttackResult(sock, shooter, req, tick, false, 8, 0, -1, -1, 0, 0);
        return;
    }

    // Attack identity comes from weaponDefNetworkId. Authorize against the
    // authoritative stable equipped id when it is known; fall back to the
    // derived native slot only for pre-identity state. A legal request for an
    // owned weapon is adopted rather than rejected: the client may fire while
    // the equip round-trip from the previous life or a hotbar switch is still
    // in flight. The packet's slot is only a client logical position.
    bool identityMatches = !shooter.equippedWeaponId.empty()
        ? shooter.equippedWeaponId == def->id
        : shooter.equippedSlot == def->slot;
    if (!identityMatches)
    {
        const bool owned = std::find(shooter.ownedWeaponIds.begin(),
                                     shooter.ownedWeaponIds.end(),
                                     def->id) != shooter.ownedWeaponIds.end();
        if (owned)
        {
            const std::string previousId = shooter.equippedWeaponId;
            const int16_t previousSlot = shooter.equippedSlot;
            shooter.equippedWeaponId = def->id;
            shooter.equippedSlot = (int16_t)def->slot;
            identityMatches = true;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Important,
                "weapon.attack.equip_adopted", std::to_string(shooter.id),
                "attack adopted the requested owned weapon", tick,
                nlohmann::json{{"request_id", req->requestId},
                               {"weapon", def->id},
                               {"previous_weapon_id", previousId},
                               {"previous_native_slot", previousSlot},
                               {"adopted_native_slot", def->slot},
                               {"spawn_generation", shooter.spawnGeneration},
                               {"mode", serverGamemodeState().matchMode}});
        }
    }
    if (!identityMatches)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Weapons, StructuredLevel::Important,
            "weapon.attack.weapon_not_equipped", std::to_string(shooter.id),
            "attack-validation", tick,
            nlohmann::json{{"request_id", req->requestId},
                           {"weapon", def->id},
                           {"requested_weapon_id", def->id},
                           {"server_equipped_weapon_id", shooter.equippedWeaponId},
                           {"client_slot_ignored", req->equippedSlot},
                           {"weapon_native_slot", def->slot},
                           {"server_equipped_native_slot", shooter.equippedSlot},
                           {"actor_weapon_set", shooter.weaponSetId},
                           {"spawn_generation", shooter.spawnGeneration},
                           {"mode", serverGamemodeState().matchMode}});
        emitAttackRejection(sock, players, tick, totalPacketsOut, retransmitState,
                            shooter, req->requestId, "WEAPON NOT EQUIPPED");
        sendAttackResult(sock, shooter, req, tick, false, 4, 0, -1, -1, 0, 0);
        return;
    }

    // ── Dead check ────────────────────────────────────────────────────
    if (shooter.dead)
    {
        Debug::log(Debug::Category::Weapons, "[ATTACK REJECT] playerId=%u requestId=%u dead\n",
                   shooter.id, req->requestId);
        emitAttackRejection(sock, players, tick, totalPacketsOut, retransmitState,
                            shooter, req->requestId, "PLAYER DEAD");
        sendAttackResult(sock, shooter, req, tick, false, 2, 0, -1, -1, 0, 0);
        return;
    }

    // ── Resolve authoritative weapon runtime ──────────────────────────
    // If the client is using a weapon the server hasn't granted yet (e.g. a
    // restricted weapon from a custom loadout), initialize its runtime on
    // demand instead of rejecting. Damage, ammo, and cooldown stay
    // server-authoritative; this only stops refusing a weapon the player has.
    auto rtIt = shooter.weaponRuntimes.find(*wepId);
    if (rtIt == shooter.weaponRuntimes.end() || !rtIt->second.initialized)
    {
        ServerPlayer::ServerWeaponRuntime fresh;
        fresh.magazineAmmo = def->magazineSize;
        fresh.reserveAmmo = initialReserveAmmoForDefinition(*def);
        fresh.nextAllowedFireTick = 0;
        fresh.reloading = false;
        fresh.reloadCompleteTick = 0;
        fresh.stateRevision = 0;
        fresh.initialized = true;
        shooter.weaponRuntimes[*wepId] = fresh;

        bool alreadyOwned = false;
        for (const std::string& owned : shooter.ownedWeaponIds)
        {
            if (owned == *wepId)
            {
                alreadyOwned = true;
                break;
            }
        }
        if (!alreadyOwned)
            shooter.ownedWeaponIds.push_back(*wepId);

        rtIt = shooter.weaponRuntimes.find(*wepId);
        Debug::log(Debug::Category::Weapons,
                   "[ATTACK RUNTIME LAZY-GRANT] playerId=%u weapon=%s granted on first use\n",
                   shooter.id, wepId->c_str());
    }

    ServerPlayer::ServerWeaponRuntime& rt = rtIt->second;

    // ── Ammo is client-authoritative ──────────────────────────────────
    // The client owns its clip (decrement + local reload). The server no
    // longer rejects shots for ammo — it only rate-limits via cooldown.
    // The server-side magazine counter stays informational (never below 0).
    const bool consumesAmmo = def->executionType != WeaponExecutionType::PhysicalContact &&
        def->magazineSize > 0;

    mimita_network_policy::CombatValidationPolicyV1 combatPolicy{};
    combatPolicy.version = mimita_network_policy::ABI_VERSION;
    combatPolicy.structSize = sizeof(combatPolicy);
    combatPolicy.cooldownGraceTicks = 2;
    combatPolicy.equipGraceTicks = 0;
    combatPolicy.originTolerance = 12.0f;
    combatPolicy.muzzleTolerance = 0.0f;
    const bool combatPolicyLoaded =
        ModuleHost::instance().networkCombatValidationPolicy(&combatPolicy);

    // ── Wall-clock cadence + queued fire ──────────────────────────────
    // A request that arrives early because the server tick is slower than the
    // client's cadence is queued, not eaten. The queue is bounded and only
    // absorbs normal network jitter; a request more than one queue-age early
    // is still a real cadence violation.
    const uint32_t cadenceMs = cadenceMsFor(*def);
    if (cadenceMs > 0)
    {
        if (rt.cadenceMs != cadenceMs)
            rt.cadenceMs = cadenceMs;
        const uint64_t now = attackSimNow();
        if (!scheduledRelease && rt.lastFireMs != 0)
        {
            const uint64_t readyAt = rt.lastFireMs + cadenceMs;
            if (now < readyAt)
            {
                const uint64_t waitMs = readyAt - now;
                if (waitMs > 250)
                {
                    Debug::log(Debug::Category::Weapons,
                        "[ATTACK REJECT] playerId=%u requestId=%u early by %llums > queue age\n",
                        shooter.id, req->requestId,
                        (unsigned long long)waitMs);
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Weapons, StructuredLevel::Important,
                        "network.combat.cooldown_reject", std::to_string(shooter.id),
                        "authoritative-cooldown", tick,
                        nlohmann::json{{"actor", shooter.id},
                                       {"request_id", req->requestId},
                                       {"tick", tick},
                                       {"wait_ms", waitMs},
                                       {"cadence_ms", cadenceMs},
                                       {"weapon", def->id},
                                       {"mode", serverGamemodeState().matchMode}});
                    emitAttackRejection(sock, players, tick, totalPacketsOut,
                                        retransmitState, shooter, req->requestId,
                                        "COOLDOWN");
                    sendAttackResult(sock, shooter, req, tick, false, 1, 0,
                                     rt.magazineAmmo, rt.reserveAmmo,
                                     rt.nextAllowedFireTick, rt.stateRevision);
                    return;
                }
                // A retransmitted request that is already pending is not a
                // second shot. The client retries every 50 ms until the
                // terminal result arrives.
                for (uint8_t i = 0; i < rt.queuedAttackCount; ++i)
                {
                    if (rt.queuedAttacks[i].request.requestId == req->requestId)
                    {
                        Debug::log(Debug::Category::Weapons,
                            "[ATTACK QUEUE DUP] playerId=%u requestId=%u already pending\n",
                            shooter.id, req->requestId);
                        return;
                    }
                }
                if (rt.queuedAttackCount >= ServerPlayer::MAX_QUEUED_ATTACKS)
                {
                    emitAttackRejection(sock, players, tick, totalPacketsOut,
                                        retransmitState, shooter, req->requestId,
                                        "QUEUE FULL");
                    sendAttackResult(sock, shooter, req, tick, false,
                                     ATTACK_REASON_QUEUE_FULL, 0,
                                     rt.magazineAmmo, rt.reserveAmmo,
                                     rt.nextAllowedFireTick, rt.stateRevision);
                    return;
                }

                ServerPlayer::QueuedAttack& queued =
                    rt.queuedAttacks[rt.queuedAttackCount++];
                queued.request = *req;
                queued.enqueueServerTick = tick;
                queued.enqueueMs = now;
                queued.reservedAmmo = false;
                if (consumesAmmo && rt.magazineAmmo > 0)
                {
                    rt.magazineAmmo--;
                    queued.reservedAmmo = true;
                }
                shooter.combatWindow.queued++;
                if (rt.queuedAttackCount > shooter.combatWindow.queueDepthMax)
                    shooter.combatWindow.queueDepthMax = rt.queuedAttackCount;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Weapons, StructuredLevel::Important,
                    "weapon.attack.queued", std::to_string(shooter.id),
                    "attack-queued-not-rejected", tick,
                    nlohmann::json{{"request_id", req->requestId},
                                   {"requested_tick", req->clientSimulationTick},
                                   {"enqueue_tick", tick},
                                   {"wait_ms", waitMs},
                                   {"queue_depth", rt.queuedAttackCount},
                                   {"weapon", def->id},
                                   {"weapon_def_network_id", req->weaponDefNetworkId},
                                   {"ammo_reserved", queued.reservedAmmo}});
                return;
            }
        }
    }

    // ── Per-tick shot rate limit ───────────────────────────────────
    if (def->executionType == WeaponExecutionType::Hitscan &&
        shooter.shotsThisTick >= ServerPlayer::MAX_SHOTS_PER_TICK)
    {
        sendAttackResult(sock, shooter, req, tick, false, 1, 0,
                         rt.magazineAmmo, rt.reserveAmmo,
                         rt.nextAllowedFireTick, rt.stateRevision);
        return;
    }

    // ── Idempotency check using (playerId, spawnGeneration, requestId) ─
    // For now, delegate to existing projectile handler which has its own cache.
    // The weapon runtime state is read AFTER the cache check to avoid
    // mutating state for duplicate requests.

    // ── Dispatch by execution family ──────────────────────────────────
    if (def->executionType == WeaponExecutionType::Hitscan)
    {
        const glm::vec3 reqOrigin(req->muzzlePosX, req->muzzlePosY, req->muzzlePosZ);
        const glm::vec3 fallbackOrigin(req->aimOriginX, req->aimOriginY, req->aimOriginZ);
        glm::vec3 origin = finiteVec3(reqOrigin) ? reqOrigin : fallbackOrigin;
        glm::vec3 direction = normalizedOrZero(
            glm::vec3(req->aimDirX, req->aimDirY, req->aimDirZ));
        // Allow the muzzle position to be ahead of the server's record of the
        // shooter by the distance the player could have traveled during their
        // round-trip latency.  Without this, shots are falsely rejected on
        // high-latency connections (e.g. badconn 8) because the client fires
        // from a position the server has not accepted yet.
        const float pingAllowance = (float)shooter.pingMs / 1000.0f * 200.0f;
        mimita_network_policy::HitClaimPolicyV1 claimPolicy{};
        claimPolicy.version = mimita_network_policy::ABI_VERSION;
        claimPolicy.structSize = sizeof(claimPolicy);
        claimPolicy.baseOriginTolerance =
            combatPolicyLoaded ? combatPolicy.outOriginTolerance : 12.0f;
        claimPolicy.pingAllowance = pingAllowance;
        float originTolerance = claimPolicy.baseOriginTolerance + pingAllowance;
        if (ModuleHost::instance().networkHitClaimPolicy(&claimPolicy))
            originTolerance = claimPolicy.outOriginTolerance;

        // Lag compensation: validate the trace at the tick the attacker was
        // actually looking at (their fire-time snapshot minus the remote
        // interpolation buffer), so shots land where the attacker saw them.
        const uint32_t rewindTick =
            estimateServerRewindTick(shooter, req->clientSimulationTick, tick);
        // A queued shot is released later than it was requested. Validate its
        // captured muzzle against the shooter's position at the request-time
        // rewind tick, not against wherever the player moved during the wait.
        glm::vec3 referencePos = shooter.pos;
        if (scheduledRelease)
        {
            glm::vec3 queuedPos;
            float queuedYaw = shooter.yaw;
            if (getPlayerPoseAtTick(shooter, rewindTick, queuedPos, queuedYaw))
                referencePos = queuedPos;
        }
        if (!finiteVec3(origin) || glm::length(direction) <= 0.0001f ||
            glm::length(origin - referencePos) > originTolerance)
        {
            Debug::log(Debug::Category::Weapons,
                "[ATTACK REJECT] playerId=%u requestId=%u invalid hitscan geometry\n",
                shooter.id, req->requestId);
            emitAttackRejection(sock, players, tick, totalPacketsOut, retransmitState,
                                shooter, req->requestId, "INVALID GEOMETRY");
            sendAttackResult(sock, shooter, req, tick, false, 5, 0,
                             rt.magazineAmmo, rt.reserveAmmo,
                             rt.nextAllowedFireTick, rt.stateRevision);
            return;
        }

        const float maxRange = WeaponExecution::paramOr(*def, "range",
            WeaponExecution::paramOr(*def, "maxRange", WeaponExecution::DEFAULT_HITSCAN_RANGE));
        const float beamThickness = std::max(0.0f, def->beamThickness);
        const float beamWorldThickness = std::max(0.0f, def->beamWorldThickness);
        glm::vec3 worldHit;
        glm::vec3 worldNormal;
        uint32_t worldEntityId = 0;
        float worldBlockDistance = maxRange;
        if (beamWorldThickness > 0.0f)
        {
            // Thick world beam: swept-sphere world trace so the beam is blocked
            // by a wall at the same distance the client's swept beam would be.
            float sweptDist = 0.0f;
            if (serverSweptSphereWorld(origin, direction, maxRange, beamWorldThickness,
                                       world, sweptDist, worldNormal))
            {
                worldBlockDistance = sweptDist;
                worldHit = origin + direction * sweptDist;
            }
        }
        else
        {
            // Thin world rays (default): precise aim, so a shotgun pellet
            // pattern at the aim direction is never clipped by wall edges.
            if (serverRaycastWorld(origin, direction, maxRange, world,
                                   worldHit, worldNormal, &worldEntityId))
                worldBlockDistance = glm::length(worldHit - origin);
        }

        // rewindTick was selected above from the request-time client tick.

        std::vector<WeaponExecution::PlayerTarget> targets;
        targets.reserve(players.size() + npcs.size());
        for (const auto& targetEntry : players)
        {
            const ServerPlayer& target = targetEntry.second;
            if (target.id == shooter.id || target.dead ||
                target.spawnState != ServerPlayer::Active)
                continue;
            WeaponExecution::PlayerTarget targetDesc;
            targetDesc.playerId = target.id;
            targetDesc.spawnGeneration = target.spawnGeneration;
            glm::vec3 rewoundPos;
            float rewoundYaw = target.yaw;
            if (getPlayerPoseAtTick(target, rewindTick, rewoundPos, rewoundYaw))
                targetDesc.position = rewoundPos;
            else
                targetDesc.position = target.pos;
            targetDesc.radius = PLAYER_RADIUS;
            targetDesc.height = PLAYER_HEIGHT;
            targetDesc.dead = target.dead;
            // Prefer the victim's own replicated limb hitboxes (ragdoll /
            // physical / hybrid) at the rewind tick; else the static body
            // template at the rewound pose + yaw. Never an invisible capsule.
            RagdollReplicationPose ragdollPose;
            const RagdollReplicationPose* ragdollPosePtr = nullptr;
            if (target.hasRagdollPose &&
                getPlayerRagdollPoseAtTick(target, rewindTick, ragdollPose))
                ragdollPosePtr = &ragdollPose;
            std::vector<WeaponExecution::PlayerTarget::BodyPartBox>
                primitiveBoxes;
            const std::vector<WeaponExecution::PlayerTarget::BodyPartBox>*
                primitiveOverride = nullptr;
            if (fillPrimitivePlayerBodyBoxes(primitiveBoxes, target.id,
                                             targetDesc.position, rewoundYaw,
                                             rewindTick))
                primitiveOverride = &primitiveBoxes;
            fillTargetBodyParts(targetDesc, targetDesc.position, rewoundYaw,
                                ragdollPosePtr, &target.body,
                                primitiveOverride);
            targets.push_back(targetDesc);
        }
        // Also include NPCs as trace targets, validated at the pose the
        // attacker actually saw. The client fires at the NPC it renders
        // (rewound to their fire-time snapshot tick), not at the NPC's
        // current authoritative position, so rewind the NPC like players.
        for (const auto& npcEntry : npcs)
        {
            const ServerNpc& npc = npcEntry.second;
            if (npc.health <= 0)
                continue;
            glm::vec3 tracePos = npc.pos;
            glm::vec3 rewoundPos;
            float rewoundYaw = npc.yaw;
            if (getNpcPoseAtTick(npc, rewindTick, rewoundPos, rewoundYaw))
                tracePos = rewoundPos;
            WeaponExecution::PlayerTarget targetDesc;
            targetDesc.playerId = npc.entityId; // use entityId as pseudo-playerId
            targetDesc.spawnGeneration = 0;
            targetDesc.position = tracePos;
            targetDesc.radius = PLAYER_RADIUS;
            targetDesc.height = PLAYER_HEIGHT;
            targetDesc.dead = false;
            // Use the NPC's own replicated body-part boxes at the rewound tick.
            // The standard humanoid template cannot represent random avatars or
            // monsters and caused direct hits to miss on the server.
            fillNpcTargetBodyParts(targetDesc, npc, rewindTick);
            targets.push_back(targetDesc);

            // Debug: surface the visible-pose vs current-pose transform
            // mismatch that caused moving-target misses. One aggregate line
            // per second, never per-frame or per-shot spam.
            static uint64_t lastNpcRewindLog = 0;
            const uint64_t nowRewind = nowMs();
            if (nowRewind - lastNpcRewindLog >= 1000)
            {
                lastNpcRewindLog = nowRewind;
                const float drift = glm::length(tracePos - npc.pos);
                const float yawDrift = glm::degrees(std::fabs(
                    std::fmod(std::fabs(rewoundYaw - npc.yaw), 6.2831853f)));
                if (drift > 0.05f || yawDrift > 5.0f)
                    Debug::warn(Debug::Category::NpcCombat,
                        "[NPC REWIND] npc=%u rewindTick=%u currentTick=%u "
                        "rewound=(%.2f,%.2f,%.2f) current=(%.2f,%.2f,%.2f) drift=%.2f "
                        "rewoundYaw=%.1f currentYaw=%.1f yawDrift=%.1fdeg\n",
                        npc.entityId, rewindTick, tick,
                        tracePos.x, tracePos.y, tracePos.z,
                        npc.pos.x, npc.pos.y, npc.pos.z, drift,
                        glm::degrees(rewoundYaw), glm::degrees(npc.yaw), yawDrift);
            }
        }

        WeaponExecution::HitscanTraceConfig traceConfig;
        traceConfig.maxRange = maxRange;
        traceConfig.damage = std::max(1.0f, def->damage);
        traceConfig.headshotMultiplier = std::max(1.0f, def->headshotMultiplier);
        traceConfig.pelletCount = std::max(1, def->pelletCount);
        traceConfig.spreadDegrees = def->spread;
        traceConfig.deterministicSeed = req->deterministicSeed;
        traceConfig.worldBlockDistance = worldBlockDistance;
        traceConfig.knockbackPerDamage = def->victimKnockbackPerDamage;
        traceConfig.distanceFalloffStart = WeaponExecution::paramOr(*def, "distanceFalloffStart", 0.0f);
        traceConfig.minDamageFraction = WeaponExecution::paramOr(*def, "minDamageFraction", 0.05f);
        traceConfig.falloffExponent = WeaponExecution::paramOr(*def, "falloffExponent", 1.0f);
        traceConfig.limbDamageMultiplier = WeaponExecution::paramOr(*def, "limbDamageMultiplier", 0.75f);
        traceConfig.beamThickness = beamThickness;
        traceConfig.beamWorldThickness = beamWorldThickness;
        WeaponExecution::HitscanTraceResult trace =
            WeaponExecution::traceHitscan(*def, origin, direction, traceConfig, targets);

        // ── Client hit-claim acceptance ("shoot what I saw") ─────────────
        // The re-trace above is authoritative, but under jitter / rewind-pose
        // mismatch a shot that visually connected on the shooter's rendered
        // body can miss the rewound pose. When the client claimed a hit on a
        // specific target, accept it if the claimed hit point lies inside that
        // target's rewound collision volume (body parts for NPCs, capsule +
        // tolerance for players) and is not wall-occluded — so what the shooter
        // saw is what takes damage.
        // ── Client-first hit claims ─────────────────────────────────────
        // The shooter's local trace owns what they saw. The server validates
        // target identity, life, range, occlusion, and hit volume, then adopts
        // the claimed per-target aggregate (clamped to the weapon maximum).
        // This is intentionally client-trusting: reject only impossible
        // outcomes, not normal jitter or pellet-pattern differences.
        ClaimedHitPacket legacyClaim{};
        const ClaimedHitPacket* claims = req->claimedHits;
        int claimCount = std::min<int>(req->claimedHitCount,
                                       MAX_CLAIMED_HIT_TARGETS);
        if (claimCount == 0 && req->claimedTargetId != 0)
        {
            legacyClaim.targetId = req->claimedTargetId;
            legacyClaim.bodyPart = req->claimedBodyPart;
            legacyClaim.hitX = req->claimedHitX;
            legacyClaim.hitY = req->claimedHitY;
            legacyClaim.hitZ = req->claimedHitZ;
            claims = &legacyClaim;
            claimCount = 1;
        }

        const int maxClaimDamage = maxClaimedHitscanDamage(
            *def, std::max(1, def->pelletCount));

        for (int ci = 0; ci < claimCount; ++ci)
        {
            const ClaimedHitPacket& claim = claims[ci];
            if (claim.targetId == 0)
                continue;

            const glm::vec3 claimedHit(claim.hitX, claim.hitY, claim.hitZ);
            const glm::vec3 claimedDir = claimedHit - origin;
            const float claimedDist = glm::length(claimedDir);
            if (claimedDist <= 0.001f || claimedDist > maxRange)
                continue;

            bool alreadyConfirmed = false;
            for (const auto& agg : trace.aggregates)
            {
                if (agg.targetPlayerId == claim.targetId)
                {
                    alreadyConfirmed = true;
                    break;
                }
            }

            bool claimAccepted = alreadyConfirmed;
            uint8_t claimPart = claim.bodyPart;
            uint32_t claimedSpawnGen = claim.targetSpawnGeneration;
            glm::vec3 rewoundTargetPos{0.0f};

            if (!alreadyConfirmed)
            {
                // World occlusion: reuse the main trace's world block distance.
                if (worldBlockDistance < claimedDist - 0.1f)
                {
                    Debug::log(Debug::Category::Weapons,
                        "[ATTACK CLAIM REJECT] playerId=%u requestId=%u "
                        "claimedTarget=%u reason=world-occluded\n",
                        shooter.id, req->requestId, claim.targetId);
                    continue;
                }

                const NetworkingConfigData& netCfg =
                    NetworkingConfig::instance().data();
                float tolerance =
                    std::max(0.0f, netCfg.remotePlayers.rewindHitTolerance) +
                    std::max(0.0f, netCfg.remotePlayers.claimLagAllowance);
                mimita_network_policy::HitClaimPolicyV1 hitClaim{};
                hitClaim.version = mimita_network_policy::ABI_VERSION;
                hitClaim.structSize = sizeof(hitClaim);
                hitClaim.rewindHitTolerance =
                    netCfg.remotePlayers.rewindHitTolerance;
                hitClaim.claimLagAllowance =
                    netCfg.remotePlayers.claimLagAllowance;
                if (ModuleHost::instance().networkHitClaimPolicy(&hitClaim))
                    tolerance = hitClaim.outHitTolerance;
                auto npcClaimIt = npcs.find(claim.targetId);
                if (npcClaimIt != npcs.end())
                {
                    const ServerNpc& npc = npcClaimIt->second;
                    if (npc.health > 0)
                    {
                        glm::vec3 rewoundPos = npc.pos;
                        float rewoundYaw = npc.yaw;
                        getNpcPoseAtTick(npc, rewindTick, rewoundPos, rewoundYaw);
                        rewoundTargetPos = rewoundPos;
                        if (claimedHitInNpcBodyParts(claimedHit, npc,
                                                     rewindTick, tolerance,
                                                     claimPart))
                            claimAccepted = true;
                    }
                }
                else
                {
                    auto playerClaimIt = players.find(claim.targetId);
                    if (playerClaimIt != players.end() &&
                        !playerClaimIt->second.dead &&
                        playerClaimIt->second.spawnState == ServerPlayer::Active)
                    {
                        claimedSpawnGen = playerClaimIt->second.spawnGeneration;
                        glm::vec3 rewoundPos = playerClaimIt->second.pos;
                        float rewoundYaw = playerClaimIt->second.yaw;
                        getPlayerPoseAtTick(playerClaimIt->second, rewindTick,
                                            rewoundPos, rewoundYaw);
                        rewoundTargetPos = rewoundPos;
                        RagdollReplicationPose claimPose;
                        const RagdollReplicationPose* claimPosePtr = nullptr;
                        if (playerClaimIt->second.hasRagdollPose &&
                            getPlayerRagdollPoseAtTick(playerClaimIt->second,
                                                       rewindTick, claimPose))
                            claimPosePtr = &claimPose;
                        std::vector<WeaponExecution::PlayerTarget::BodyPartBox>
                            claimPrimitiveBoxes;
                        const std::vector<
                            WeaponExecution::PlayerTarget::BodyPartBox>*
                            claimPrimitiveOverride = nullptr;
                        if (fillPrimitivePlayerBodyBoxes(
                                claimPrimitiveBoxes, claim.targetId, rewoundPos,
                                rewoundYaw, rewindTick))
                            claimPrimitiveOverride = &claimPrimitiveBoxes;
                        if (claimedHitInBodyParts(claimedHit, rewoundPos, rewoundYaw,
                                                  tolerance, claimPart, claimPosePtr,
                                                  &playerClaimIt->second.body,
                                                  claimPrimitiveOverride))
                            claimAccepted = true;
                    }
                }

                if (!claimAccepted)
                {
                    const float offsetFromRewound = glm::length(
                        claimedHit - rewoundTargetPos);
                    Debug::log(Debug::Category::Weapons,
                        "[ATTACK CLAIM REJECT] playerId=%u requestId=%u "
                        "claimedTarget=%u claimedHit=(%.2f,%.2f,%.2f) "
                        "rewoundTarget=(%.2f,%.2f,%.2f) offset=%.2f tolerance=%.2f "
                        "rewindTick=%u dist=%.2f reason=not-in-volume\n",
                        shooter.id, req->requestId, claim.targetId,
                        claimedHit.x, claimedHit.y, claimedHit.z,
                        rewoundTargetPos.x, rewoundTargetPos.y, rewoundTargetPos.z,
                        offsetFromRewound, tolerance,
                        rewindTick, claimedDist);
                    continue;
                }
            }

            if (claimPart == 0 || claimPart == 2)
                claimPart = 2;
            const std::string claimBodyPart =
                claimPart == 1 ? "head" : (claimPart == 3 ? "leg" : "torso");
            if (!def->allowedBodyParts.empty() &&
                def->allowedBodyParts.find(claimBodyPart) ==
                    def->allowedBodyParts.end())
            {
                Debug::log(Debug::Category::Weapons,
                    "[ATTACK CLAIM REJECT] playerId=%u requestId=%u "
                    "claimedTarget=%u reason=disallowed-body-part part=%s\n",
                    shooter.id, req->requestId, claim.targetId,
                    claimBodyPart.c_str());
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Weapons, StructuredLevel::Important,
                    "weapon.attack.claim", std::to_string(shooter.id),
                    "hitscan claim rejected: disallowed body part",
                    tick,
                    nlohmann::json{{"request_id", req->requestId},
                                   {"target_id", claim.targetId},
                                   {"part", claimBodyPart},
                                   {"claimed_damage", claim.damage},
                                   {"accepted", false},
                                   {"reason", "disallowed-body-part"},
                                   {"already_confirmed", alreadyConfirmed}});
                continue;
            }

            int claimedDamage = (int)claim.damage;
            if (claimedDamage <= 0)
            {
                claimedDamage = WeaponExecution::computeHitscanDamage(
                    *def, claimBodyPart, claimedDist, 1.0f);
            }
            claimedDamage = std::clamp(claimedDamage, 0, maxClaimDamage);
            if (claimedDamage <= 0)
                continue;

            const int claimedPellets = std::clamp<int>(
                claim.pelletHits > 0 ? claim.pelletHits : 1,
                1, std::max(1, def->pelletCount));

            auto aggregateIt = std::find_if(
                trace.aggregates.begin(), trace.aggregates.end(),
                [&](const WeaponExecution::HitscanDamageAggregate& aggregate) {
                    return aggregate.targetPlayerId == claim.targetId;
                });
            if (aggregateIt == trace.aggregates.end())
            {
                WeaponExecution::HitscanDamageAggregate agg;
                agg.targetPlayerId = claim.targetId;
                agg.targetSpawnGeneration = claimedSpawnGen;
                agg.hitPosition = claimedHit;
                agg.hitNormal = glm::length(claimedDir) > 0.001f
                    ? -glm::normalize(claimedDir) : glm::vec3(0.0f, 0.0f, 1.0f);
                agg.damage = claimedDamage;
                agg.pelletHits = claimedPellets;
                agg.knockback = claimedDir / claimedDist *
                    (claimedDamage * traceConfig.knockbackPerDamage);
                agg.headshot = claimPart == 1;
                agg.actorPart = (uint8_t)actorBodyPartFromWireClaim(claimPart);
                trace.aggregates.push_back(agg);
            }
            else
            {
                aggregateIt->damage = claimedDamage;
                aggregateIt->pelletHits = claimedPellets;
                aggregateIt->hitPosition = claimedHit;
                aggregateIt->knockback = claimedDir / claimedDist *
                    (claimedDamage * traceConfig.knockbackPerDamage);
                aggregateIt->headshot = claimPart == 1;
                aggregateIt->actorPart = (uint8_t)actorBodyPartFromWireClaim(claimPart);
            }

            Debug::log(Debug::Category::Weapons,
                "[ATTACK CLAIM ACCEPT] playerId=%u requestId=%u "
                "claimedTarget=%u part=%u dist=%.2f damage=%d pellets=%d "
                "alreadyConfirmed=%d\n",
                shooter.id, req->requestId, claim.targetId, claimPart,
                claimedDist, claimedDamage, claimedPellets,
                (int)alreadyConfirmed);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Important,
                "weapon.attack.claim", std::to_string(shooter.id),
                "hitscan claim accepted",
                tick,
                nlohmann::json{{"request_id", req->requestId},
                               {"target_id", claim.targetId},
                               {"part", claimBodyPart},
                               {"claimed_damage", claimedDamage},
                               {"accepted", true},
                               {"already_confirmed", alreadyConfirmed}});
        }

        if (!scheduledRelease && rt.magazineAmmo > 0)
            rt.magazineAmmo--;
        rt.nextAllowedFireTick = cadenceDeadlineTick(*def, tick);
        rt.lastFireMs = scheduledRelease ? shooter.scheduledReleaseMs : attackSimNow();
        rt.reloading = false;
        rt.stateRevision++;
        shooter.shotsThisTick++;

        const uint8_t netWeapon = networkWeaponTypeForDefinition(*def);
        bool shotHitEntity = false;
        for (const WeaponExecution::HitscanDamageAggregate& aggregate : trace.aggregates)
        {
            // A body part excluded by damage_policy (for example head-only)
            // produces a zero-damage trace result; it is not a confirmed hit.
            if (aggregate.damage <= 0)
                continue;
            // Check if target is an NPC (NPC entityIds start at 1000+)
            const auto npcIt = npcs.find(aggregate.targetPlayerId);
            const bool targetIsNpc = npcIt != npcs.end();
            if (targetIsNpc && npcIt->second.health <= 0)
                continue;
            if (!targetIsNpc)
            {
                const auto playerIt = players.find(aggregate.targetPlayerId);
                if (playerIt == players.end() || playerIt->second.dead)
                    continue;
            }
            shotHitEntity = true;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Important,
                "weapon.shot.hit", std::to_string(shooter.id),
                targetIsNpc ? "hitscan-hit-npc" : "hitscan-hit-player",
                tick,
                nlohmann::json{
                    {"request_id", req->requestId},
                    {"target_id", aggregate.targetPlayerId},
                    {"target_type", targetIsNpc ? "npc" : "player"},
                    {"body_part", actorBodyPartName((ActorBodyPart)aggregate.actorPart)},
                    {"distance", glm::length(aggregate.hitPosition - origin)},
                    {"damage", aggregate.damage},
                    {"headshot", aggregate.headshot},
                    {"weapon", def->id}});

            if (npcIt != npcs.end())
            {
                ServerNpc& npcTarget = npcIt->second;
                ServerContactRequest contact;
                contact.attacker = {shooter.id, ServerActorKind::Player, &shooter, nullptr};
                contact.victimId = npcTarget.entityId;
                contact.victimKind = ServerActorKind::Npc;
                contact.victimGeneration = aggregate.targetSpawnGeneration;
                contact.kind = ServerContactKind::Hitscan;
                contact.origin = origin;
                contact.point = aggregate.hitPosition;
                contact.normal = aggregate.hitNormal;
                contact.damage = aggregate.damage;
                contact.knockback = aggregate.knockback;
                contact.source = ServerDamageSource::Hitscan;
                contact.bodyPart = (ActorBodyPart)aggregate.actorPart;
                contact.weaponId = def->id;
                contact.weaponDisplayName = def->displayName;
                contact.serverTick = tick;
                contact.contactTick = rewindTick;
                contact.contactId = req->requestId;
                contact.maxDistance = maxRange;
                contact.hitTolerance = std::max(
                    0.35f,
                    NetworkingConfig::instance().data().remotePlayers.claimLagAllowance);
                contact.validateHitVolume = true;
                contact.dedupe = true;
                const ServerContactResult contactResult =
                    resolveServerContact(players, npcs, contact);
                if (!contactResult.accepted)
                    continue;
                const bool killed = contactResult.damage.killed;
                if (killed)
                {
                    printf("%s [SERVER NPC KILL] shooter=%u npcId=%u name=\"%s\"\n",
                           serverTimestamp(), shooter.id,
                           npcTarget.entityId, npcTarget.name.c_str());
                    const std::string& killWeaponId = def->id;
                    const std::string killWeaponDisplay =
                        def->displayName.empty() ? def->id : def->displayName;
                    serverGamemodeRecordKill(sock, players, &npcs,
                        shooter.id, ENTITY_PLAYER,
                        npcTarget.entityId, ENTITY_NPC,
                        killWeaponId, killWeaponDisplay, req->requestId,
                        shooter.pos, npcTarget.pos, tick, totalPacketsOut);
                }
                broadcastNpcDamageEvent(
                    sock, players, tick, totalPacketsOut, shooter.id, npcTarget,
                    aggregate.damage, killed,
                    origin, aggregate.hitPosition, direction, aggregate.hitNormal,
                    netWeapon);
                if (def->id == "shotgun")
                    serverApplyExplosiveShotgunBlast(shooter.id,
                        aggregate.hitPosition, npcTarget.entityId, ENTITY_NPC,
                        players, npcs, tick, sock, totalPacketsOut);
                continue;
            }
            auto targetIt = players.find(aggregate.targetPlayerId);
            if (targetIt == players.end())
                continue;
            ServerPlayer& target = targetIt->second;
            ServerContactRequest contact;
            contact.attacker = {shooter.id, ServerActorKind::Player, &shooter, nullptr};
            contact.victimId = target.id;
            contact.victimKind = ServerActorKind::Player;
            contact.victimGeneration = aggregate.targetSpawnGeneration;
            contact.kind = ServerContactKind::Hitscan;
            contact.origin = origin;
            contact.point = aggregate.hitPosition;
            contact.normal = aggregate.hitNormal;
            contact.damage = aggregate.damage;
            contact.knockback = aggregate.knockback;
            contact.source = ServerDamageSource::Hitscan;
            contact.bodyPart = (ActorBodyPart)aggregate.actorPart;
            contact.weaponId = def->id;
            contact.weaponDisplayName = def->displayName;
            contact.serverTick = tick;
            contact.contactTick = rewindTick;
            contact.contactId = req->requestId;
            contact.maxDistance = maxRange;
            contact.hitTolerance = std::max(
                    0.35f,
                    NetworkingConfig::instance().data().remotePlayers.claimLagAllowance);
            contact.validateHitVolume = true;
            contact.dedupe = true;
            const ServerContactResult contactResult =
                resolveServerContact(players, npcs, contact);
            if (!contactResult.accepted)
                continue;
            queueServerDamageConfirmedEvent(
                sock, players, tick, totalPacketsOut, shooter.id, target,
                aggregate.damage, contactResult.damage,
                aggregate.hitPosition, aggregate.hitNormal, aggregate.knockback,
                ServerDamageSource::Hitscan, netWeapon, req->requestId,
                0, 0, def->id);
            if (def->id == "shotgun")
                serverApplyExplosiveShotgunBlast(shooter.id,
                    aggregate.hitPosition, target.id, ENTITY_PLAYER,
                    players, npcs, tick, sock, totalPacketsOut);
        }
        if (shotHitEntity)
            shooter.combatWindow.hitShots++;

        Debug::log(Debug::Category::Weapons,
            "[ATTACK HITSCAN ACCEPT] playerId=%u requestId=%u weapon=%s pellets=%d targets=%zu ammo=%d/%d stateRev=%u\n",
            shooter.id, req->requestId, def->id.c_str(), trace.pelletCount,
            trace.aggregates.size(), rt.magazineAmmo, rt.reserveAmmo,
            rt.stateRevision);

        for (int pellet = 0; pellet < trace.pelletCount; ++pellet)
        {
            if (trace.pellets[pellet].hit)
                continue;
            glm::vec3 pelletHit;
            glm::vec3 pelletNormal;
            uint32_t pelletEntityId = 0;
            uint32_t pelletSolidId = 0;
            if (!serverRaycastWorld(origin, trace.pellets[pellet].direction,
                                    maxRange, world, pelletHit, pelletNormal,
                                    &pelletEntityId, &pelletSolidId))
                continue;
            MimitaImpact::ImpactEvent impact;
            impact.simulationTick = tick;
            impact.source = MimitaImpact::ImpactSource::Hitscan;
            impact.target = pelletEntityId != 0
                ? MimitaImpact::ImpactTarget::PhysicalEntity
                : MimitaImpact::ImpactTarget::WorldGeometry;
            impact.sourceEntityId = shooter.id;
            impact.eventId = ((uint64_t)shooter.id << 32) |
                ((uint64_t)req->requestId << 5) | (uint64_t)pellet;
            impact.targetEntityId = pelletEntityId;
            impact.worldSolidId = pelletSolidId;
            impact.worldPoint = pelletHit;
            impact.worldNormal = pelletNormal;
            impact.worldDirection = trace.pellets[pellet].direction;
            impact.speed = def->resolvedWorldImpactSpeedMps() > 0.0f
                ? def->resolvedWorldImpactSpeedMps() : 350.0f;
            impact.mass = def->resolvedWorldImpactMassKg();
            impact.density = def->resolvedWorldImpactDensityKgM3();
            impact.radius = def->resolvedWorldImpactRadiusM();
            impact.boreLength = def->resolvedWorldImpactPenetrationM();
            impact.damage = def->damage;
            MimitaImpact::ImpactSystem::instance().submit(impact);
        }

        Debug::logThrottled(Debug::Category::Weapons, "attack-rewind", 1.0,
            "[ATTACK REWIND] playerId=%u requestId=%u fireSnapshotTick=%u "
            "serverTick=%u rewindTick=%u delayTicks=%u\n",
            shooter.id, req->requestId, req->clientSimulationTick,
            tick, rewindTick, REWIND_INTERP_DELAY_TICKS);

        // ── Broadcast shot visuals to all players ──────────────────────
        if (trace.pelletCount <= 1)
        {
            // Single-pellet (revolver): broadcast ShotEventPacket
            glm::vec3 hitPos = origin + direction * traceConfig.maxRange;
            glm::vec3 hitNml = -direction;
            uint32_t hitTarget = 0;
            if (!trace.aggregates.empty())
            {
                hitPos = trace.aggregates[0].hitPosition;
                hitNml = trace.aggregates[0].hitNormal;
                hitTarget = trace.aggregates[0].targetPlayerId;
            }
            else if (glm::length(worldHit - origin) < traceConfig.maxRange)
            {
                hitPos = worldHit;
                hitNml = worldNormal;
            }

            uint16_t effectFlags = SHOT_EFFECT_MUZZLE | SHOT_EFFECT_TRACER |
                SHOT_EFFECT_SHOOT_SOUND | SHOT_EFFECT_WEAPON_TRIGGER;
            uint8_t impactType = SHOT_IMPACT_NONE;
            if (hitTarget != 0)
            {
                impactType = SHOT_IMPACT_ENTITY;
                effectFlags |= SHOT_EFFECT_ENTITY_IMPACT | SHOT_EFFECT_BLOOD | SHOT_EFFECT_HIT_SOUND;
            }
            else if (glm::length(hitPos - origin) < traceConfig.maxRange - 0.1f)
            {
                impactType = SHOT_IMPACT_WORLD;
                effectFlags |= SHOT_EFFECT_WORLD_IMPACT | SHOT_EFFECT_DEBRIS | SHOT_EFFECT_HIT_SOUND;
            }

            ShotEventPacket shotEvent{};
            shotEvent.header.type = PACKET_SHOT_EVENT;
            shotEvent.header.tick = tick;
            shotEvent.header.playerId = shooter.id;
            shotEvent.eventId = nextReliableGameplayEventId();
            shotEvent.shotSerial = req->requestId;
            shotEvent.clientTimeMs = req->clientSimulationTick;
            shotEvent.shooterPlayerId = shooter.id;
            shotEvent.targetPlayerId = hitTarget;
            shotEvent.lastServerTick = tick;
            shotEvent.weapon = netWeapon;
            shotEvent.impactType = impactType;
            shotEvent.effectFlags = effectFlags;
            shotEvent.originX = origin.x;
            shotEvent.originY = origin.y;
            shotEvent.originZ = origin.z;
            shotEvent.hitX = hitPos.x;
            shotEvent.hitY = hitPos.y;
            shotEvent.hitZ = hitPos.z;
            shotEvent.dirX = direction.x;
            shotEvent.dirY = direction.y;
            shotEvent.dirZ = direction.z;
            shotEvent.normalX = hitNml.x;
            shotEvent.normalY = hitNml.y;
            shotEvent.normalZ = hitNml.z;
            // Full-beam endpoint so the tracer can continue past the first hit.
            const glm::vec3 beamEnd = origin + direction * traceConfig.maxRange;
            shotEvent.beamEndX = beamEnd.x;
            shotEvent.beamEndY = beamEnd.y;
            shotEvent.beamEndZ = beamEnd.z;
            // Carry the real damage/health so the victim's damage number shows
            // the actual amount (the reliable DamageConfirmed event is the
            // source of truth for HP; this is presentation).
            if (hitTarget != 0 && !trace.aggregates.empty())
            {
                const auto& agg = trace.aggregates[0];
                shotEvent.damage = agg.damage;
                shotEvent.damageConfirmed = 1;
                auto targetIt = players.find(agg.targetPlayerId);
                if (targetIt != players.end())
                {
                    shotEvent.targetHealth = targetIt->second.health;
                    shotEvent.killed = targetIt->second.health <= 0 ? 1 : 0;
                }
            }

            // Unreliable broadcast: shot visuals are fire-and-forget. The
            // reliable DamageConfirmed event below is the source of truth for
            // HP; a dropped visual just means one fewer tracer, not lost damage.
            for (const auto& pe : players)
            {
                serverSendToPlayer(sock, pe.second, &shotEvent, sizeof(shotEvent));
                ++totalPacketsOut;
            }

            Debug::log(Debug::Category::Weapons,
                       "[WEAPON_EVENT_BROADCAST] shooter=%u requestId=%u weapon=%s "
                       "impact=%u target=%u recipients=%zu\n",
                       shooter.id, req->requestId, def->id.c_str(),
                       (unsigned)impactType, hitTarget, players.size());
        }
        else
        {
            // Multi-pellet (shotgun/AA12): broadcast PelletBlastEventPacket
            glm::vec3 pelletDirs[MAX_PELLETS_PER_BLAST]{};
            int pelletCount = WeaponExecution::buildPelletDirections(
                *def, direction, req->deterministicSeed,
                pelletDirs, MAX_PELLETS_PER_BLAST);

            PelletBlastEventPacket blastEvent{};
            blastEvent.header.type = PACKET_PELLET_BLAST_EVENT;
            blastEvent.header.tick = tick;
            blastEvent.eventId = nextReliableGameplayEventId();
            blastEvent.shooterPlayerId = shooter.id;
            blastEvent.shotSerial = req->requestId;
            blastEvent.clientTimeMs = req->clientSimulationTick;
            blastEvent.lastServerTick = tick;
            blastEvent.spreadSeed = req->deterministicSeed;
            blastEvent.originX = origin.x;
            blastEvent.originY = origin.y;
            blastEvent.originZ = origin.z;
            blastEvent.baseDirX = direction.x;
            blastEvent.baseDirY = direction.y;
            blastEvent.baseDirZ = direction.z;
            blastEvent.weapon = netWeapon;
            blastEvent.pelletCount = (uint8_t)std::min(pelletCount, (int)MAX_NETWORK_PELLETS);
            blastEvent.maxRange = traceConfig.maxRange;
            {
                const glm::vec3 beamEnd = origin + direction * traceConfig.maxRange;
                blastEvent.beamEndX = beamEnd.x;
                blastEvent.beamEndY = beamEnd.y;
                blastEvent.beamEndZ = beamEnd.z;
            }

            for (int i = 0; i < pelletCount && i < MAX_NETWORK_PELLETS; ++i)
            {
                NetworkPelletResult& r = blastEvent.pellets[i];
                r.pelletIndex = (uint8_t)i;

                if (trace.pellets[i].hit && trace.pellets[i].targetPlayerId != 0)
                {
                    r.hitX = trace.pellets[i].hitPosition.x;
                    r.hitY = trace.pellets[i].hitPosition.y;
                    r.hitZ = trace.pellets[i].hitPosition.z;
                    r.normalX = trace.pellets[i].hitNormal.x;
                    r.normalY = trace.pellets[i].hitNormal.y;
                    r.normalZ = trace.pellets[i].hitNormal.z;
                    r.targetPlayerId = trace.pellets[i].targetPlayerId;
                    r.impactType = PELLET_IMPACT_PLAYER;
                    r.bodyPart = trace.pellets[i].headshot ? 0 : 1;
                }
                else
                {
                    glm::vec3 pelletEnd = origin + pelletDirs[i] * traceConfig.worldBlockDistance;
                    r.hitX = pelletEnd.x;
                    r.hitY = pelletEnd.y;
                    r.hitZ = pelletEnd.z;
                    r.normalX = -pelletDirs[i].x;
                    r.normalY = -pelletDirs[i].y;
                    r.normalZ = -pelletDirs[i].z;
                    r.targetPlayerId = 0;
                    r.impactType = PELLET_IMPACT_WORLD;
                }
            }

            blastEvent.targetCount = 0;
            for (const auto& agg : trace.aggregates)
            {
                if (blastEvent.targetCount >= MAX_PELLET_BLAST_TARGETS)
                    break;
                PelletBlastTargetResult& t = blastEvent.targets[blastEvent.targetCount++];
                t.targetPlayerId = agg.targetPlayerId;
                t.totalDamage = (int16_t)agg.damage;
                t.knockX = 0;
                t.knockY = 0;
                t.knockZ = 0;
                t.pelletsHit = (uint8_t)agg.pelletHits;
                auto vit = players.find(agg.targetPlayerId);
                t.healthAfter = vit != players.end() ? (int16_t)vit->second.health : 0;
                t.killed = 0;
                t.targetSpawnGeneration = vit != players.end() ? vit->second.spawnGeneration : 0;
            }

            // Unreliable broadcast: pellet visuals are fire-and-forget. The
            // reliable DamageConfirmed events below are the source of truth for
            // HP; a dropped visual just means fewer tracers, not lost damage.
            for (const auto& pe : players)
            {
                serverSendToPlayer(sock, pe.second, &blastEvent, sizeof(blastEvent));
                ++totalPacketsOut;
            }
        }

        uint8_t hitVerdict = HIT_VERDICT_MISS;
        if (!trace.aggregates.empty())
        {
            bool hitClaimed = false;
            for (const auto& agg : trace.aggregates)
            {
                bool claimed = req->claimedTargetId != 0 &&
                    agg.targetPlayerId == req->claimedTargetId;
                for (int i = 0; !claimed && i < req->claimedHitCount &&
                     i < MAX_CLAIMED_HIT_TARGETS; ++i)
                    claimed = req->claimedHits[i].targetId == agg.targetPlayerId;
                if (claimed)
                {
                    hitClaimed = true;
                    break;
                }
            }
            hitVerdict = hitClaimed ? HIT_VERDICT_HIT_CLAIMED_TARGET
                                    : HIT_VERDICT_HIT_OTHER_TARGET;
        }
        {
            int totalDmg = 0;
            for (const auto& agg : trace.aggregates)
                totalDmg += agg.damage;
            char msg[512];
            std::snprintf(msg, sizeof(msg),
                          "player=%u weapon=%s claimed=%u pellets=%d damage=%d verdict=%u origin=(%.2f,%.2f,%.2f) dir=(%.3f,%.3f,%.3f)",
                          shooter.id, def->id.c_str(), req->claimedTargetId,
                          trace.pelletCount, totalDmg, (unsigned)hitVerdict,
                          origin.x, origin.y, origin.z,
                          direction.x, direction.y, direction.z);
            ::logStructured(::StructuredCategory::Network, ::StructuredLevel::Important,
                            "ATTACK_HITSCAN_ACCEPT",
                            "ATTACK_" + std::to_string(req->requestId),
                            "authoritative hitscan trace result", msg);
        }
        sendAttackResult(sock, shooter, req, tick, true, 0, 0,
                         rt.magazineAmmo, rt.reserveAmmo,
                         rt.nextAllowedFireTick, rt.stateRevision,
                         hitVerdict);
        return;
    }

    if (def->executionType == WeaponExecutionType::PhysicalContact)
    {
        if (def->behaviorType == WeaponBehaviorType::Swordsword &&
            !WeaponData::MeleeMoveSetRegistry::instance().get(def->id))
        {
            emitAttackRejection(sock, players, tick, totalPacketsOut, retransmitState,
                                shooter, req->requestId,
                                "melee move set missing");
            sendAttackResult(sock, shooter, req, tick, false, 7, 0,
                             -1, -1, 0, 0);
            return;
        }
        if (def->behaviorType == WeaponBehaviorType::QuickHit)
        {
            // Start server-side quick hit attack
            shooter.physicalAttackIsLunge = false;
            const uint32_t startupTicks = static_cast<uint32_t>(std::max(
                0.0f, WeaponExecution::paramOr(*def, "attackStartupTicks", 15.0f)));
            const uint32_t activeTicks = static_cast<uint32_t>(std::max(
                0.0f, WeaponExecution::paramOr(*def, "attackActiveTicks",
                    WeaponExecution::paramOr(*def, "activeHitboxTicks", 30.0f))));
            const uint32_t recoveryTicks = static_cast<uint32_t>(std::max(
                0.0f, WeaponExecution::paramOr(*def, "attackRecoveryTicks", 15.0f)));
            shooter.physicalAttackTimeline.start(
                startupTicks, activeTicks, recoveryTicks);
            shooter.quickHitState.active = true;
            shooter.quickHitState.startupTicksRemaining = startupTicks;
            shooter.quickHitState.activeTicksRemaining = activeTicks;
            shooter.quickHitState.attackSequenceId++;
            if (shooter.quickHitState.attackSequenceId == 0)
                shooter.quickHitState.attackSequenceId = 1;
            shooter.quickHitState.hasPreviousCapsule = false;
            shooter.quickHitState.hitCooldowns.clear();
            shooter.hasLastPhysicalWeaponShape = false;

            Debug::log(Debug::Category::Weapons,
                "[QUICK HIT SERVER] playerId=%u requestId=%u ticks=%u seq=%u\n",
                shooter.id, req->requestId,
                shooter.quickHitState.activeTicksRemaining,
                shooter.quickHitState.attackSequenceId);
        }
        else if (const WeaponData::MeleeMoveSet* meleeSet =
                     WeaponData::MeleeMoveSetRegistry::instance().get(def->id))
        {
            // Referee: compare content identity, not a process-local counter.
            // Revision remains diagnostic because each process loads move sets
            // independently and its counter is not stable across processes.
            const uint16_t clientRevision =
                (uint16_t)(req->reservedAttack[0] | (req->reservedAttack[1] << 8));
            const uint16_t serverRevision = (uint16_t)(meleeSet->revision & 0xffff);
            const uint32_t clientHash = req->movesetHash;
            if (clientHash != 0 && clientHash != meleeSet->hash) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Weapons, StructuredLevel::Important,
                    "melee.attack.hash_mismatch", std::to_string(shooter.id),
                    "client and server melee move-set content differ", tick,
                    nlohmann::json{{"request_id", req->requestId},
                                   {"weapon", def->id},
                                   {"client_hash", clientHash},
                                   {"server_hash", meleeSet->hash},
                                   {"client_revision", clientRevision},
                                   {"server_revision", serverRevision}});
                emitAttackRejection(sock, players, tick, totalPacketsOut, retransmitState,
                                    shooter, req->requestId,
                                    "melee move-set hash mismatch");
                return;
            }
            if (req->attackVariant == 255) {
                serverMeleeCancelAction(shooter, tick, "client_animation_interrupt");
                rt.stateRevision++;
                sendAttackResult(sock, shooter, req, tick, true, 0, 0,
                    rt.magazineAmmo, rt.reserveAmmo, rt.nextAllowedFireTick, rt.stateRevision);
                return;
            }
            if (req->attackVariant >= meleeSet->actions.size()) {
                emitAttackRejection(sock, players, tick, totalPacketsOut, retransmitState,
                                    shooter, req->requestId,
                                    "illegal melee action index");
                return;
            }
            const std::string actionId =
                meleeSet->actions[(size_t)req->attackVariant].id;
            if (!serverMeleeStartAction(shooter, actionId, tick)) {
                emitAttackRejection(sock, players, tick, totalPacketsOut, retransmitState,
                                    shooter, req->requestId,
                                    "melee action could not start");
                sendAttackResult(sock, shooter, req, tick, false, 7, 0,
                                 rt.magazineAmmo, rt.reserveAmmo,
                                 rt.nextAllowedFireTick, rt.stateRevision);
                return;
            }
        }
        rt.stateRevision++;
        Debug::log(Debug::Category::Weapons,
            "[ATTACK PHYSICAL ACCEPT] playerId=%u requestId=%u weapon=%s variant=%u stateRev=%u\n",
            shooter.id, req->requestId, def->id.c_str(),
            (unsigned)req->attackVariant, rt.stateRevision);
        sendAttackResult(sock, shooter, req, tick, true, 0, 0,
                         rt.magazineAmmo, rt.reserveAmmo,
                         rt.nextAllowedFireTick, rt.stateRevision);
        return;
    }

    // ── All server-authoritative projectile weapons ──────────────────
    if (def->executionType == WeaponExecutionType::Projectile)
    {
        glm::vec3 origin(req->muzzlePosX, req->muzzlePosY, req->muzzlePosZ);
        if (!finiteVec3(origin))
            origin = glm::vec3(req->aimOriginX, req->aimOriginY, req->aimOriginZ);
        glm::vec3 direction(req->aimDirX, req->aimDirY, req->aimDirZ);
        direction = normalizedOrZero(direction);
        if (glm::length(direction) <= 0.0001f)
        {
            sendAttackResult(sock, shooter, req, tick, false, 5, 0,
                             rt.magazineAmmo, rt.reserveAmmo,
                             rt.nextAllowedFireTick, rt.stateRevision);
            return;
        }

        ServerProjectileAttackResult projectileResult =
            handleGenericProjectileAttack(
                sock, players, npcs, projectiles, nextProjectileId,
                shooter, *def, req->requestId, origin, direction,
                req->clientSimulationTick,
                tick, totalPacketsOut);
        sendAttackResult(sock, shooter, req, tick,
                         projectileResult.accepted,
                         projectileResult.reason,
                         projectileResult.projectileId,
                         projectileResult.magazineAmmo,
                         projectileResult.reserveAmmo,
                         projectileResult.nextAllowedFireTick,
                         projectileResult.stateRevision);
        Debug::log(Debug::Category::Weapons,
            "[ATTACK PROJECTILE %s] playerId=%u requestId=%u weapon=%s projectileId=%u ammo=%d/%d stateRev=%u\n",
            projectileResult.accepted ? "ACCEPT" : "REJECT",
            shooter.id, req->requestId, def->id.c_str(),
            projectileResult.projectileId,
            projectileResult.magazineAmmo,
            projectileResult.reserveAmmo,
            projectileResult.stateRevision);
        return;
    }

    // ── Unknown behavior type ─────────────────────────────────────────
    Debug::log(Debug::Category::Weapons, "[ATTACK REJECT] playerId=%u requestId=%u unknown behaviorType=%d\n",
               shooter.id, req->requestId, (int)def->behaviorType);
    sendAttackResult(sock, shooter, req, tick, false, 7, 0,
                     rt.magazineAmmo, rt.reserveAmmo,
                     rt.nextAllowedFireTick, rt.stateRevision);
}

// ── Queued fire drain ─────────────────────────────────────────────────
// Runs once per server world tick. A queued request is released with the same
// shared attack handler as a fresh packet so hit claims, projectile ownership,
// and damage stay on one path; only the origin reference and cooldown gate
// change for a scheduled release.
void drainAttackQueues(SOCKET sock,
                       std::unordered_map<uint32_t, ServerPlayer>& players,
                       std::unordered_map<uint32_t, ServerNpc>& npcs,
                       std::unordered_map<uint32_t, ServerProjectile>& projectiles,
                       uint32_t& nextProjectileId,
                       const HeadlessWorld& world,
                       uint32_t tick, uint64_t& totalPacketsOut,
                       DisagreementRetransmitState* retransmitState)
{
    advanceAttackSimClock();
    const uint64_t now = attackSimNow();
    for (auto& playerEntry : players)
    {
        ServerPlayer& player = playerEntry.second;
        if (player.connectionStale)
        {
            // No socket to answer on; keep no shot debt across the outage.
            for (auto& runtimeEntry : player.weaponRuntimes)
                runtimeEntry.second.queuedAttackCount = 0;
            continue;
        }

        for (auto& runtimeEntry : player.weaponRuntimes)
        {
            const std::string weaponId = runtimeEntry.first;
            ServerPlayer::ServerWeaponRuntime& rt = runtimeEntry.second;
            if (rt.queuedAttackCount == 0)
                continue;

            const WeaponDefinition* def =
                WeaponRegistry::instance().get(weaponId);
            const uint32_t cadence = def ? cadenceMsFor(*def) : 0;
            const uint64_t cadenceMs = cadence > 0
                ? (uint64_t)cadence : (uint64_t)rt.cadenceMs;

            while (rt.queuedAttackCount > 0)
            {
                ServerPlayer::QueuedAttack& head = rt.queuedAttacks[0];
                const bool expired = cadenceMs == 0 ||
                    now - head.enqueueMs > 250;
                const uint64_t due = rt.lastFireMs + cadenceMs;
                if (!expired && rt.lastFireMs != 0 && now < due)
                    break;

                const AttackRequestPacket req = head.request;
                const uint64_t enqueueTick = head.enqueueServerTick;
                const bool reservedAmmo = head.reservedAmmo;
                for (uint8_t i = 1; i < rt.queuedAttackCount; ++i)
                    rt.queuedAttacks[i - 1] = rt.queuedAttacks[i];
                rt.queuedAttackCount--;

                if (expired)
                {
                    if (reservedAmmo && def &&
                        rt.magazineAmmo < def->magazineSize)
                        rt.magazineAmmo++;
                    player.combatWindow.expired++;
                    emitAttackRejection(sock, players, tick, totalPacketsOut,
                                        retransmitState, player, req.requestId,
                                        "QUEUE EXPIRED");
                    sendAttackResult(sock, player, &req, tick, false,
                                     ATTACK_REASON_EXPIRED, 0,
                                     rt.magazineAmmo, rt.reserveAmmo,
                                     rt.nextAllowedFireTick, rt.stateRevision);
                    continue;
                }

                player.scheduledReleaseRequestId = req.requestId;
                player.scheduledReleaseMs = due;
                player.scheduledReleaseEnqueueTick = enqueueTick;
                handleAttackRequest(sock, player.addr,
                                    reinterpret_cast<const char*>(&req),
                                    (int)sizeof(req), players, npcs,
                                    projectiles, nextProjectileId, world,
                                    tick, totalPacketsOut, retransmitState);
                player.scheduledReleaseRequestId = 0;

                AttackResultPacket cached{};
                const bool accepted = lookupCachedAttackResult(player, &req, cached) &&
                    cached.accepted;
                if (reservedAmmo && !accepted && def &&
                    rt.magazineAmmo < def->magazineSize)
                    rt.magazineAmmo++;
                rt.lastFireMs = due;
                if (due + cadenceMs > now)
                    break;
            }
        }
    }
}

// ── 1 Hz shot-funnel window ───────────────────────────────────────────
void emitCombatWindows(std::unordered_map<uint32_t, ServerPlayer>& players,
                       uint32_t tick)
{
    const uint64_t now = nowMs();
    for (auto& playerEntry : players)
    {
        ServerPlayer& player = playerEntry.second;
        ServerPlayer::CombatWindow& window = player.combatWindow;
        if (window.windowStartMs == 0)
        {
            window.windowStartMs = now;
            continue;
        }
        const uint64_t elapsedMs = now - window.windowStartMs;
        if (elapsedMs < 1000)
            continue;

        uint32_t queueDepth = 0;
        uint32_t oldestWaitMs = 0;
        for (const auto& runtimeEntry : player.weaponRuntimes)
        {
            const ServerPlayer::ServerWeaponRuntime& rt = runtimeEntry.second;
            queueDepth += rt.queuedAttackCount;
            for (uint8_t i = 0; i < rt.queuedAttackCount; ++i)
            {
                const uint64_t wait = now - rt.queuedAttacks[i].enqueueMs;
                if (wait > oldestWaitMs)
                    oldestWaitMs = (uint32_t)std::min<uint64_t>(
                        wait, 0xffffffffull);
            }
        }
        if (queueDepth > window.queueDepthMax)
            window.queueDepthMax = queueDepth;
        if (oldestWaitMs > window.oldestWaitMsMax)
            window.oldestWaitMsMax = oldestWaitMs;

        // Idle players cost nothing: no window record when nothing happened.
        const bool hadActivity = window.received != 0 || window.queued != 0 ||
            window.fired != 0 || window.rejected != 0 || window.expired != 0 ||
            window.hitShots != 0 || window.damageDealt > 0.0 ||
            window.damageTaken > 0.0 || queueDepth != 0;
        if (!hadActivity)
        {
            window = ServerPlayer::CombatWindow{};
            window.windowStartMs = now;
            continue;
        }

        nlohmann::json rejectedByReason = nlohmann::json::object();
        for (size_t i = 0; i < window.rejectedByReason.size(); ++i)
        {
            if (window.rejectedByReason[i] != 0)
                rejectedByReason[attackReasonName((uint8_t)i)] =
                    window.rejectedByReason[i];
        }

        const double hitRatio = window.fired > 0
            ? (double)window.hitShots / (double)window.fired : 0.0;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Weapons, StructuredLevel::Important,
            "player.combat.window", std::to_string(player.id),
            "1s attack funnel summary", tick,
            nlohmann::json{
                {"actor", player.id},
                {"window_ms", elapsedMs},
                {"requested", window.received},
                {"queued", window.queued},
                {"fired", window.fired},
                {"rejected", window.rejected},
                {"expired", window.expired},
                {"rejected_by_reason", rejectedByReason},
                {"queue_depth", queueDepth},
                {"queue_depth_max", window.queueDepthMax},
                {"oldest_wait_ms", oldestWaitMs},
                {"oldest_wait_ms_max", window.oldestWaitMsMax},
                {"hit_shots", window.hitShots},
                {"hit_ratio", hitRatio},
                {"damage_dealt", window.damageDealt},
                {"damage_taken", window.damageTaken},
                {"weapon_runtime_count", player.weaponRuntimes.size()}});

        window = ServerPlayer::CombatWindow{};
        window.windowStartMs = now;
    }
}

} // namespace MimitaNet
