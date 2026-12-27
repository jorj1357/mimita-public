#include "combat/player-weapon-collision-state.h"
#include "physics/config.h"
#include "config.h"
#include "world/world.h"
#include "camera.h"
#include "combat/melee-client.h"
#include "npc/npc.h"
// 07 21 2026, 21 30
/* purpose
* Registers terminal commands for weapon firing, reload, equip, debug, and inspection controls.
* Routes online weapon attacks through shared network helpers while preserving local prediction.
* Keeps command-line gameplay actions aligned with hotkeys and automated test entry points.
* Does NOT implement server weapon authority, packet receive handling, or damage validation.
* Does NOT own weapon JSON loading, rendering, physics, or audio backend internals.
* Does NOT create separate online-only weapon gameplay implementations.
*/

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>
#include <fstream>
#include <nlohmann/json.hpp>
using json = nlohmann::json;
#include "devtools/terminal.h"
#include "terminal/terminal-state.h"
#include "combat/weapon-system.h"
#include "combat/weapon-fire.h"
#include "entities/animation-procedural.h"
#include "entities/animation-procedural-solver.h"
#include "combat/weapon-pose.h"
#include "config/gameplay-config.h"

bool gRocketPreview = false;

namespace {
WeaponPoseDef gWeaponPoseDraft;
bool gWeaponPoseDraftActive = false;
// 0=base, 1=windup, 2=active, 3=recovery, 4=return
int gWeaponPosePhase = 0;

WeaponPoseTrack* gWeaponPosePhaseTrack(WeaponPoseDef& pose, int phase)
{
    switch (phase) {
    case 1: return &pose.windup;
    case 2: return &pose.active;
    case 3: return &pose.recovery;
    case 4: return &pose.returnPose;
    default: return nullptr;
    }
}
const char* gWeaponPosePhaseName(int phase)
{
    switch (phase) {
    case 1: return "windup";
    case 2: return "active";
    case 3: return "recovery";
    case 4: return "return";
    default: return "base";
    }
}
} // namespace
#include "combat/weapon-data.h"
#include "combat/weapon-config.h"
#include "combat/weapon-registry.h"
#include "combat/weapon-collision-config.h"
#include "crosshair/crosshair-render.h"
#include "gui/hud/chat-window.h"
#include "network/net_mode.h"
#include "network/community-server-config.h"
#include "network/network-weapons.h"
#include "network/weapon-runtime-reconciliation.h"
#include "network/disagreement-visuals.h"
#include "config/player-settings.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "gui/gui-window.h"
#include "gui/gui-text-focus.h"
#include "rpg/rpg-profile-store.h"
#include "entities/player-animation-config.h"

namespace {

bool isClientOnlyWeapon(const std::string& weaponId)
{
    const WeaponDefinition* def = WeaponRegistry::instance().get(weaponId);
    return def && def->networkMode == WeaponNetworkMode::ClientOnly;
}

void spawnClientOnlyDisagreement(const RevolverShotResult& shot,
                                 const WeaponDefinition& def,
                                 uint32_t tick)
{
    if (!(shot.targetIsRemotePlayer || shot.targetIsRemoteNpc))
        return;
    static uint32_t lastEffectTick = 0;
    if (lastEffectTick == tick)
        return;
    lastEffectTick = tick;

    MimitaNet::DisagreementEvent event;
    event.timeMs = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
    event.reason = MimitaNet::DISAGREEMENT_INVALID_STATE;
    event.sourcePlayerId = MP_CONTEXT.localPlayerId;
    event.targetPlayerId = shot.targetId;
    event.position = shot.end;
    event.description = "weapon too OP";
    event.descriptionIsFinalLabel = true;
    event.lifetime = 0.35f;
    MimitaNet::spawnDisagreementEffect(event);
    Debug::logThrottled(Debug::Category::Weapons, "client-only-op-disagreement", 1.0,
        "[CLIENT ONLY WEAPON] weapon=%s target=%u effect=weapon-too-OP tick=%u\n",
        def.id.c_str(), shot.targetId, tick);
}

// Equip a weapon; if switching away started a background reload on the
// holstered weapon, tell the server too (fire-and-forget, same packet as R).
void equipSlotAndSync(Player& player, WeaponSystem& weapons, int slot)
{
    const std::string holsteredReloaded = weapons.equip(player, slot);
    if (!holsteredReloaded.empty() && !isClientOnlyWeapon(holsteredReloaded))
        MimitaNet::sendReloadRequestForWeapon(MP_CONTEXT, player, holsteredReloaded);
}

static int communityRequestSlot(const MimitaNet::MultiplayerContext& ctx,
                                 const std::string& weaponId,
                                 int nativeSlot)
{
    auto& config = MimitaNet::CommunityServerConfig::instance();
    if (config.weaponSets().empty()) config.load();
    const int weaponSetId = ctx.communityWeaponSetId > 0
        ? ctx.communityWeaponSetId : 1;
    const int logical = config.slotForWeapon(weaponSetId, weaponId);
    return logical > 0 ? logical : nativeSlot;
}

static int nativeSlotForCommunitySlot(int slot)
{
    auto& cfg = MimitaNet::CommunityServerConfig::instance();
    if (cfg.weaponSets().empty()) cfg.load();
    const int weaponSetId = MP_CONTEXT.communityWeaponSetId > 0
        ? MP_CONTEXT.communityWeaponSetId : 1;
    const auto* id = cfg.weaponForSlot(weaponSetId, slot);
    const auto* def = id ? WeaponRegistry::instance().get(*id) : nullptr;
    const int nativeSlot = def ? def->slot
        : (MP_CONTEXT.communityWeaponSetId > 0 ? -1 : slot);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Weapons,
        StructuredLevel::Important,
        "weapon.equip.slot_resolve",
        "terminal-slot-" + std::to_string(MP_CONTEXT.tick),
        nativeSlot > 0 ? "logical_slot_resolved" : "logical_slot_unavailable",
        MP_CONTEXT.tick,
        {
            {"command", "equipslot"},
            {"requested_logical_slot", slot},
            {"weapon_set_id", weaponSetId},
            {"mapped_weapon_id", id ? *id : ""},
            {"resolved_native_slot", nativeSlot},
            {"community_set_known", MP_CONTEXT.communityWeaponSetId > 0},
            {"local_player_id", MP_CONTEXT.localPlayerId}
        },
        __FILE__,
        __LINE__,
        __func__);
    return nativeSlot;
}

void unequipAndSync(Player& player, WeaponSystem& weapons)
{
    const std::string holsteredReloaded = weapons.unequip(player);
    if (!holsteredReloaded.empty() && !isClientOnlyWeapon(holsteredReloaded))
        MimitaNet::sendReloadRequestForWeapon(MP_CONTEXT, player, holsteredReloaded);
}

void equipSlotToggleAndSync(Player& player, WeaponSystem& weapons, int nativeSlot)
{
    const WeaponDefinition* current = weapons.getCurrentDef(player);
    if (current && current->id != "nothing" && current->slot == nativeSlot) {
        unequipAndSync(player, weapons);
        GetPlayerSettings().equippedSlot = player.equippedSlot;
        SavePlayerSettings();
        Terminal::instance().addLog("[INVENTORY] unequipped slot " + std::to_string(nativeSlot));
        return;
    }
    equipSlotAndSync(player, weapons, nativeSlot);
    GetPlayerSettings().equippedSlot = nativeSlot;
    SavePlayerSettings();
    Terminal::instance().addLog("[INVENTORY] equipped slot " + std::to_string(nativeSlot));
}

void logWeaponEquipCommand(const char* eventName,
                           StructuredLevel level,
                           const std::string& reason,
                           const std::string& weaponId,
                           int logicalSlot,
                           int nativeSlot)
{
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Weapons,
        level,
        eventName,
        "terminal-equip-" + std::to_string(MP_CONTEXT.tick),
        reason,
        MP_CONTEXT.tick,
        {
            {"command", "equipweapon"},
            {"weapon_id", weaponId},
            {"logical_slot", logicalSlot},
            {"native_slot", nativeSlot},
            {"weapon_set_id", MP_CONTEXT.communityWeaponSetId},
            {"local_player_id", MP_CONTEXT.localPlayerId},
            {"multiplayer_active", MP_CONTEXT.active}
        },
        __FILE__,
        __LINE__,
        __func__);
}

} // namespace

void registerWeaponCommands()
{
    Terminal::instance().registerCommand({
        "shoot", "Fire weapon", "shoot",
        [](const std::vector<std::string>&) {
            Camera& camera = THE_CAMERA;
            Player& player = THE_PLAYER;
            NpcSystem& npcSystem = THE_NPC_SYSTEM;
            World& world = THE_WORLD;
            WeaponSystem& weapons = THE_WEAPONS;
            MimitaNet::MultiplayerContext& mpContext = MP_CONTEXT;

            const auto* remotePlayers = mpContext.active
                ? &mpContext.remotePlayers
                : nullptr;
            std::unordered_map<uint32_t, Player>* remoteNpcs = mpContext.active
                ? &mpContext.remoteNpcs
                : nullptr;
            const std::string terminalRequestId =
                Terminal::instance().currentRequestId();
            auto emitLocalAttack = [&](const char* reason, nlohmann::json extra) {
                extra["request_id"] = terminalRequestId;
                extra["command"] = "shoot";
                extra["player"] = player.username;
                extra["client_tick"] = mpContext.tick;
                extra["gameplay_active"] = mpContext.gameplayActive;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Weapons, StructuredLevel::Important,
                    "weapon.attack.command",
                    terminalRequestId.empty() ? "weapon-fire" : terminalRequestId,
                    reason, mpContext.tick, extra,
                    __FILE__, __LINE__, __FUNCTION__);
            };
            if (MimitaMelee::hasEquippedMoveSet(player, weapons)) {
                MimitaMelee::requestButton(false, true);
                MimitaMelee::requestButton(false, false);
                emitLocalAttack("weapon_action_queued", {{"weapon", player.equippedWeaponId}});
                return;
            }
            // M3 weapon clearance: a muzzle inside the ground or world geometry
            // must not spawn a projectile or hitscan. The pose owner reports the
            // clearance distance; this command is the single fire choke point.
            const AnimationProceduralProfile& proceduralProfile =
                AnimationProceduralConfig::instance().forAvatar(
                    player.avatarName());
            const bool cameraOriginHitscan =
                GameplayConfig::instance().aimOrigin() == GameplayAimOrigin::Camera;
            if (proceduralProfile.clearance.enabled && !cameraOriginHitscan) {
                const AnimationProc::WeaponClearanceResult clearance =
                    AnimationProc::checkWeaponClearance(
                        player, world, proceduralProfile, camera.front);
                if (clearance.blocked) {
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Animation, StructuredLevel::Errors,
                        "anim.pose.weapon_blocked", player.username,
                        "weapon muzzle blocked by world geometry; shot suppressed",
                        0,
                        {{"actor", player.username},
                         {"weapon", player.equippedWeaponId},
                         {"clearance_m", clearance.clearanceM},
                         {"min_m", proceduralProfile.clearance.minMuzzleClearanceM},
                         {"muzzle", {clearance.muzzle.x, clearance.muzzle.y,
                                     clearance.muzzle.z}},
                         {"command", "shoot"}});
                    Terminal::instance().addLog(
                        "[ANIM] weapon blocked: muzzle clearance " +
                        std::to_string(clearance.clearanceM) + " m");
                    return;
                }
            }
            RevolverShotResult shot = weapons.fire(
                camera, player, npcSystem, world, remotePlayers, remoteNpcs);

            // Auto-reload on empty trigger: send ReloadRequest (with the
            // client's ammo) so the server adopts it and starts reloading too.
            const WeaponDefinition* firedDef = weapons.getCurrentDef(player);
            if (shot.autoReloadTriggered && mpContext.active && mpContext.localPlayerId &&
                firedDef && firedDef->networkMode != WeaponNetworkMode::ClientOnly)
            {
                const WeaponDefinition* wdef = weapons.getCurrentDef(player);
                if (wdef)
                    MimitaNet::sendReloadRequestForWeapon(mpContext, player, wdef->id);
            }

            if (!shot.fired) {
                const WeaponDefinition* dryDef = weapons.getCurrentDef(player);
                const char* blockedReason = "none";
                switch (shot.blockedReason) {
                case WeaponFireBlockReason::EmptyClip: blockedReason = "empty_clip"; break;
                case WeaponFireBlockReason::Reloading: blockedReason = "reloading"; break;
                case WeaponFireBlockReason::Cooldown: blockedReason = "cooldown"; break;
                case WeaponFireBlockReason::None: break;
                }
                if (shot.blockedReason != WeaponFireBlockReason::None && dryDef &&
                    (!mpContext.active || mpContext.gameplayActive))
                    triggerDryFireFeedback(gChatUiTickClock.getTick(), blockedReason,
                                           dryDef->id.c_str());
                emitLocalAttack("dry_fire_or_no_active_weapon",
                                {{"weapon", dryDef ? dryDef->id : std::string()},
                                 {"auto_reload_triggered", shot.autoReloadTriggered},
                                 {"blocked_reason", blockedReason}});
                if (!shot.autoReloadTriggered && shot.blockedReason == WeaponFireBlockReason::None)
                    Terminal::instance().addLog("[WEAPON] dry fire or no active weapon");
                return;
            }

            {
                float pitchKick = GetPlayerSettings().weaponRecoilCameraPitch;
                camera.addPunch(pitchKick, 0.0f);
                if (DebugConfig::DEBUG_RECOIL)
                    Debug::log(Debug::Category::General, "[RECOIL] camera punch=%.2f pitch=%.2f\n",
                               pitchKick, camera.punchPitch);
            }

            if (mpContext.active) {
                // Block attacks until SpawnActivated confirms server has accepted our spawn ACK
                if (!mpContext.gameplayActive)
                {
                    const WeaponDefinition* blockedDef = weapons.getCurrentDef(player);
                    emitLocalAttack("blocked_not_active",
                                    {{"weapon", blockedDef ? blockedDef->id : std::string()},
                                     {"slot", blockedDef ? blockedDef->slot : 0}});
                    Debug::log(Debug::Category::Weapons, "[ATTACK BLOCKED] playerId=%u — not yet Active (awaiting SpawnActivated)\n",
                               mpContext.localPlayerId);
                    Terminal::instance().addLog("[WEAPON] not yet ready");
                    return;
                }
                // Prefer the actual fired direction (aim.direction / camera
                // forward in camforward mode) over one derived from the hit
                // geometry, so the server always traces the real aim direction.
                const bool hasShotDirection = glm::length(shot.direction) > 0.001f;
                const glm::vec3 direction =
                    hasShotDirection
                        ? glm::normalize(shot.direction)
                        : (glm::length(shot.end - shot.start) > 0.001f
                               ? glm::normalize(shot.end - shot.start)
                               : camera.front);
                uint16_t effectFlags =
                    MimitaNet::SHOT_EFFECT_MUZZLE |
                    MimitaNet::SHOT_EFFECT_TRACER |
                    MimitaNet::SHOT_EFFECT_SHOOT_SOUND |
                    MimitaNet::SHOT_EFFECT_WEAPON_TRIGGER;
                uint8_t impactType = MimitaNet::SHOT_IMPACT_NONE;
                uint32_t targetId = 0;
                int damage = 0;
                if (shot.targetIsRemotePlayer) {
                    impactType = MimitaNet::SHOT_IMPACT_ENTITY;
                    targetId = shot.targetId;
                    damage = (int)shot.damage;
                    effectFlags |=
                        MimitaNet::SHOT_EFFECT_ENTITY_IMPACT |
                        MimitaNet::SHOT_EFFECT_BLOOD |
                        MimitaNet::SHOT_EFFECT_HIT_SOUND;
                } else if (shot.hitWorld) {
                    impactType = MimitaNet::SHOT_IMPACT_WORLD;
                    effectFlags |=
                        MimitaNet::SHOT_EFFECT_WORLD_IMPACT |
                        MimitaNet::SHOT_EFFECT_DEBRIS |
                        MimitaNet::SHOT_EFFECT_HIT_SOUND;
                }
                const WeaponDefinition* wdef = weapons.getCurrentDef(player);
                if (wdef && wdef->networkMode == WeaponNetworkMode::ClientOnly) {
                    spawnClientOnlyDisagreement(shot, *wdef, mpContext.tick);
                    Debug::logThrottled(Debug::Category::Weapons,
                        "client-only-op-route", 1.0,
                        "[WEAPON FIRE ROUTE] playerId=%u weaponId=%s networkAction=client-only-no-packet\n",
                        mpContext.localPlayerId, wdef->id.c_str());
                    Terminal::instance().addLog("[WEAPON] fired");
                    return;
                }

                uint8_t netWeapon = wdef
                    ? MimitaNet::networkWeaponTypeForDefinition(*wdef)
                    : MimitaNet::NETWORK_WEAPON_NONE;
                const bool usesProjectilePath =
                    MimitaNet::networkWeaponTypeIsProjectile(netWeapon);
                const bool usesHitscanPath =
                    MimitaNet::networkWeaponTypeIsHitscan(netWeapon);
                const bool usesPhysicalContactPath =
                    wdef && wdef->executionType == WeaponExecutionType::PhysicalContact;
                Debug::log(Debug::Category::Weapons,
                       "[WEAPON FIRE ROUTE] playerId=%u weaponId=%s behaviorType=%d "
                       "usesHitscanPath=%d usesProjectilePath=%d shotResultFired=%d "
                       "shotResultTargetRemote=%d shotResultTargetId=%u shotResultDamage=%.0f "
                       "networkAction=%s\n",
                       mpContext.localPlayerId,
                       wdef ? wdef->id.c_str() : "none",
                       wdef ? (int)wdef->behaviorType : -1,
                       (int)usesHitscanPath, (int)usesProjectilePath,
                       (int)shot.fired, (int)shot.targetIsRemotePlayer,
                       shot.targetId, shot.damage,
                       netWeapon == MimitaNet::NETWORK_WEAPON_NONE ? "reject-unknown-weapon" :
                       (usesProjectilePath || usesHitscanPath || usesPhysicalContactPath) ?
                           "send-generic-attack-request" :
                       "no-network-route");

                if (netWeapon == MimitaNet::NETWORK_WEAPON_NONE) {
                    Terminal::instance().addLog("[WEAPON] network weapon mapping missing; shot not sent");
                    return;
                }

                if (usesProjectilePath || usesHitscanPath || usesPhysicalContactPath) {
                    const WeaponDefinition* wdef2 = weapons.getCurrentDef(player);
                    // Send generic AttackRequest for all migrated weapon execution families.
                    if (wdef2)
                    {
                        uint16_t netId = MimitaNet::weaponDefNetworkIdFor(wdef2->id);
                        if (netId != 0)
                        {
                            const uint8_t attackVariant =
                                wdef2->behaviorType == WeaponBehaviorType::Swordsword ? 1 : 0;
                            const uint32_t claimedTargetId =
                                (shot.targetIsRemotePlayer || shot.targetIsRemoteNpc) &&
                                        shot.damage > 0.0f
                                    ? shot.targetId : 0;
                            // Map the body part the client's local trace hit so the
                            // server can accept the claim at the rewound pose and
                            // apply the matching damage multiplier.
                            uint8_t claimedBodyPart = 0;
                            if (shot.bodyPart == "head")
                                claimedBodyPart = 1;
                            else if (shot.bodyPart == "leg")
                                claimedBodyPart = 3;
                            else if (!shot.bodyPart.empty())
                                claimedBodyPart = 2;

                            MimitaNet::ClaimedHitPacket claims[
                                MimitaNet::MAX_CLAIMED_HIT_TARGETS]{};
                            uint8_t claimCount = std::min<uint8_t>(
                                shot.claimedHitCount,
                                MimitaNet::MAX_CLAIMED_HIT_TARGETS);
                            if (claimCount == 0 && claimedTargetId != 0) {
                                claims[0].targetId = claimedTargetId;
                                claims[0].damage = (uint16_t)std::clamp(
                                    (int)std::round(shot.damage), 1, 65535);
                                claims[0].pelletHits = (uint8_t)std::clamp(
                                    wdef2->pelletCount, 1, 255);
                                claims[0].bodyPart = claimedBodyPart;
                                claims[0].hitX = shot.end.x;
                                claims[0].hitY = shot.end.y;
                                claims[0].hitZ = shot.end.z;
                                claimCount = 1;
                            } else {
                                for (int i = 0; i < claimCount; ++i) {
                                    const ShotClaim& src = shot.claimedHits[i];
                                    claims[i].targetId = src.targetId;
                                    claims[i].damage = (uint16_t)std::clamp(
                                        src.damage, 1, 65535);
                                    claims[i].pelletHits = src.pelletHits;
                                    claims[i].bodyPart = src.bodyPart;
                                    claims[i].hitX = src.hitPosition.x;
                                    claims[i].hitY = src.hitPosition.y;
                                    claims[i].hitZ = src.hitPosition.z;
                                }
                            }

                            int primaryDamage = static_cast<int>(shot.damage);
                            uint8_t primaryPelletHits = (uint8_t)std::clamp(
                                wdef2->pelletCount, 1, 255);
                            uint8_t primaryBodyPart = claimedBodyPart;
                            for (int i = 0; i < claimCount; ++i) {
                                if (claims[i].targetId != claimedTargetId)
                                    continue;
                                primaryDamage = claims[i].damage;
                                primaryPelletHits = claims[i].pelletHits;
                                primaryBodyPart = claims[i].bodyPart;
                                break;
                            }

                            const int requestSlot = communityRequestSlot(
                                mpContext, wdef2->id, wdef2->slot);
                            uint32_t requestId = MimitaNet::mpSendAttackRequest(
                                mpContext, netId, requestSlot,
                                shot.start, direction, shot.start, attackVariant,
                                claimedTargetId, shot.end, primaryBodyPart,
                                0, 0, claims, claimCount);
                            if (requestId != 0 && claimedTargetId != 0) {
                                auto& claim = mpContext.pendingHitClaims[requestId];
                                claim.predictedDamage = primaryDamage;
                                claim.predictedPelletHits = primaryPelletHits;
                            }
                            nlohmann::json allowedBodyPartsJson = nlohmann::json::array();
                            for (const auto& part : wdef2->allowedBodyParts)
                                allowedBodyPartsJson.push_back(part);
                            emitLocalAttack("attack_request_sent",
                                            {{"weapon", wdef2->id},
                                             {"weapon_def_network_id", netId},
                                             {"native_slot", wdef2->slot},
                                             {"logical_slot", requestSlot},
                                             {"attack_request_id", requestId},
                                             {"fire_start", {shot.start.x, shot.start.y, shot.start.z}},
                                             {"fired_direction", {direction.x, direction.y, direction.z}},
                                             {"fire_end", {shot.end.x, shot.end.y, shot.end.z}},
                                             {"camera_forward", {camera.front.x, camera.front.y, camera.front.z}},
                                             {"fired_camera_forward_dot", glm::dot(direction, camera.front)},
                                             {"direction_source", hasShotDirection ? "shot_result" : "fallback"},
                                             {"claimed_target_id", claimedTargetId},
                                             {"claimed_hit_count", claimCount},
                                             {"primary_body_part", primaryBodyPart},
                                             {"primary_damage", primaryDamage},
                                             {"weapon_allowed_body_parts", allowedBodyPartsJson},
                                             {"hit_world", shot.hitWorld},
                                             {"hit_remote", shot.targetIsRemotePlayer}});
                            Debug::log(Debug::Category::Weapons,
                                       "[ATTACK] INPUT_FIRE playerId=%u weapon=%s slot=%d "
                                       "requestId=%u claimedTarget=%u gameplay=%d\n",
                                       mpContext.localPlayerId, wdef2->id.c_str(), requestSlot,
                                       requestId, claimedTargetId,
                                       (int)mpContext.gameplayActive);
                            if (requestId != 0 && usesProjectilePath)
                                MimitaNet::mpPredictProjectileAttack(
                                    mpContext, requestId, netId,
                                    shot.start, direction);
                            Debug::log(Debug::Category::Weapons,
                                       "[ATTACK] sent for weapon=%s netId=%u\n",
                                       wdef2->id.c_str(), netId);
                        }
                    }
                    Terminal::instance().addLog("[WEAPON] fired");
                    return;
                }
                (void)targetId;
                (void)damage;
                (void)effectFlags;
                (void)impactType;
            }
            Terminal::instance().addLog("[WEAPON] fired");
        }
    });

    Terminal::instance().registerCommand({
        "reload", "Reload weapon", "reload",
        [](const std::vector<std::string>&) {
            Player& player = THE_PLAYER;
            WeaponSystem& weapons = THE_WEAPONS;
            MimitaNet::MultiplayerContext& mpContext = MP_CONTEXT;

            // Always do local predicted reload
            bool loaded = weapons.reload(player);
            if (DebugConfig::DEBUG_INPUT)
                Debug::log(Debug::Category::General, "[INPUT] action=reload command=reload weapon=%s\n",
                           loaded ? "executed" : "ignored");

            // In multiplayer, send the reload request with the client's ammo
            // so the server adopts it (never rejects on its own drifted copy).
            if (mpContext.active && mpContext.localPlayerId)
            {
                const WeaponDefinition* def = weapons.getCurrentDef(player);
                if (def && def->networkMode != WeaponNetworkMode::ClientOnly)
                    MimitaNet::sendReloadRequestForWeapon(mpContext, player, def->id);
            }

            Terminal::instance().addLog(loaded ? "[WEAPON] reload complete" : "[WEAPON] reload unavailable");
        }
    });

    Terminal::instance().registerCommand({
        "openinventory", "Toggle the inventory window", "openinventory",
        [](const std::vector<std::string>&) {
            Player& player = THE_PLAYER;
            GuiWindowManager& windows = GuiWindowManager::instance();
            const bool wasOpen = windows.isOpen("inventory");
            windows.toggleWindow("inventory", "command");
            if (!wasOpen) {
                const auto profile = RpgProfileStore::instance().snapshot();
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::General, StructuredLevel::Important,
                    "inventory.ui.opened", "rpg-inventory-window",
                    "inventory window opened", 0,
                    {{"player", player.username},
                     {"profile_revision", profile.revision},
                     {"item_count", profile.items.size()},
                     {"source", "command"}},
                    __FILE__, __LINE__, __func__);
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::General, StructuredLevel::Important,
                    "inventory.ui.list", "rpg-inventory-window",
                    "inventory list bound to the profile revision", 0,
                    {{"player", player.username},
                     {"profile_revision", profile.revision},
                     {"item_count", profile.items.size()},
                     {"sort", "name"}, {"filter", "all"}},
                    __FILE__, __LINE__, __func__);
            }
            Terminal::instance().addLog(windows.isOpen("inventory")
                ? "[INVENTORY] opened" : "[INVENTORY] closed");
        }
    });

    Terminal::instance().registerCommand({
        "inventory", "Toggle the inventory window", "inventory",
        [](const std::vector<std::string>&) {
            Terminal::instance().execute("openinventory");
        }
    });

    // R-UI-TEXT-FOCUS-01 deterministic test path: set the inventory search
    // text through the same focus owner the typed-character path uses.
    Terminal::instance().registerCommand({
        "inventory_search", "Set the inventory search text and focus its field",
        "inventory_search [text]",
        [](const std::vector<std::string>& args) {
            std::string query;
            for (std::size_t i = 0; i < args.size(); ++i) {
                if (i) query += ' ';
                query += args[i];
            }
            GuiTextFocus& focus = GuiTextFocus::instance();
            focus.setText("inventory", "search", query);
            focus.field("inventory", "search").focused = true;
            focus.bind("inventory", "search");
            if (!GuiWindowManager::instance().isOpen("inventory"))
                Terminal::instance().execute("openinventory");
            Terminal::instance().addLog("[INVENTORY] search=\"" + query + "\"");
        }
    });

    Terminal::instance().registerCommand({
        "rpg_window", "Open, close, move or resize a gameplay window",
        "rpg_window <open|close|move|resize> <shop|inventory> [a b]",
        [](const std::vector<std::string>& args) {
            auto& windows = GuiWindowManager::instance();
            if (args.size() < 2) {
                Terminal::instance().addLog(
                    "[WINDOW] usage: rpg_window <open|close|move|resize> <id> [a b]");
                return;
            }
            const std::string& op = args[0];
            const std::string& id = args[1];
            if (op == "open") {
                windows.openWindow(id, "command");
            } else if (op == "close") {
                windows.closeWindow(id, "command");
            } else if ((op == "move" || op == "resize") && args.size() >= 4) {
                try {
                    const float a = std::stof(args[2]);
                    const float b = std::stof(args[3]);
                    if (op == "move") windows.moveWindow(id, a, b, "command");
                    else windows.resizeWindow(id, a, b, "command");
                } catch (...) {
                    Terminal::instance().addLog("[WINDOW] invalid number");
                    return;
                }
            } else {
                Terminal::instance().addLog(
                    "[WINDOW] usage: rpg_window <open|close|move|resize> <id> [a b]");
                return;
            }
            Terminal::instance().addLog("[WINDOW] " + op + " " + id +
                (windows.isOpen(id) ? " (open)" : " (closed)"));
        }
    });

    // Register equipslot0-9 (maps to slots 10, 1-9)
    for (int keySlot = 0; keySlot <= 9; ++keySlot) {
        int slot = keySlot == 0 ? 10 : keySlot;
        std::string name = "equipslot" + std::to_string(keySlot);
        Terminal::instance().registerCommand({
            name, "Equip inventory slot " + std::to_string(slot), name,
            [slot](const std::vector<std::string>&) {
                Player& player = THE_PLAYER;
                WeaponSystem& weapons = THE_WEAPONS;
                const int nativeSlot = nativeSlotForCommunitySlot(slot);
                if (nativeSlot <= 0) {
                    Terminal::instance().addLog("[INVENTORY] weapon not available in the active weapon set");
                    return;
                }
                equipSlotToggleAndSync(player, weapons, nativeSlot);
            }
    });

    // Register equipslot with arbitrary slot number. Re-selecting the current
    // weapon is intentionally idempotent; slot 0 selects the Nothing item.
    Terminal::instance().registerCommand({
        "equipslot", "Equip inventory slot by number (slot 0 selects Nothing)", "equipslot <slot>",
        [](const std::vector<std::string>& args) {
            // The terminal dispatcher passes only the arguments (the command
            // name is stripped), so the slot is args[0].
            if (args.empty()) {
                Terminal::instance().addLog("[INVENTORY] usage: equipslot <slot>");
                return;
            }
            int slot;
            try {
                size_t pos = 0;
                slot = std::stoi(args[0], &pos);
                if (pos != args[0].size()) {
                    Terminal::instance().addLog("[INVENTORY] invalid slot: " + args[0]);
                    return;
                }
            } catch (const std::exception&) {
                Terminal::instance().addLog("[INVENTORY] invalid slot: " + args[0]);
                return;
            }
            if (slot < 0) {
                Terminal::instance().addLog("[INVENTORY] invalid slot: " + args[0]);
                return;
            }
            Player& player = THE_PLAYER;
            WeaponSystem& weapons = THE_WEAPONS;
            if (slot == 0) {
                unequipAndSync(player, weapons);
                GetPlayerSettings().equippedSlot = player.equippedSlot;
                SavePlayerSettings();
                Terminal::instance().addLog("[INVENTORY] equipped Nothing");
                return;
            }
            const int nativeSlot = nativeSlotForCommunitySlot(slot);
            if (nativeSlot <= 0) {
                Terminal::instance().addLog("[INVENTORY] weapon not available in the active weapon set");
                return;
            }
                equipSlotToggleAndSync(player, weapons, nativeSlot);
        }
    });

    // Register equip command with arbitrary slot number
    Terminal::instance().registerCommand({
        "equip", "Equip weapon at slot number", "equip <slot>",
        [](const std::vector<std::string>& args) {
            // Arguments exclude the command name; the slot is args[0].
            if (args.empty()) {
                Terminal::instance().addLog("[INVENTORY] usage: equip <slot>");
                return;
            }
            int slot = std::atoi(args[0].c_str());
            if (slot < 0) {
                Terminal::instance().addLog("[INVENTORY] invalid slot: " + args[0]);
                return;
            }
            Player& player = THE_PLAYER;
            WeaponSystem& weapons = THE_WEAPONS;
            if (slot == 0) {
                unequipAndSync(player, weapons);
                GetPlayerSettings().equippedSlot = player.equippedSlot;
                SavePlayerSettings();
                Terminal::instance().addLog("[INVENTORY] equipped Nothing");
                return;
            }
            equipSlotAndSync(player, weapons, slot);
            GetPlayerSettings().equippedSlot = slot;
            SavePlayerSettings();
            Terminal::instance().addLog("[INVENTORY] equipped slot " + std::to_string(slot));
        }
    });

    // Equip by stable weapon identity. This deliberately does not require a
    // new hotbar slot; the normal network tick translates the equipped
    // definition back to the active community set's logical slot.
    Terminal::instance().registerCommand({
        "equipweapon", "Equip a weapon by ID without changing hotbar slots", "equipweapon <weapon_id>",
        [](const std::vector<std::string>& args) {
            // Arguments exclude the command name; the weapon id is args[0].
            if (args.empty()) {
                Terminal::instance().addLog("[INVENTORY] usage: equipweapon <weapon_id>");
                logWeaponEquipCommand("weapon.equip.command_rejected",
                                      StructuredLevel::Errors,
                                      "missing_weapon_id", "", -1, -1);
                return;
            }

            const std::string& weaponId = args[0];
            const WeaponDefinition* def = WeaponRegistry::instance().get(weaponId);
            if (!def) {
                Terminal::instance().addLog("[INVENTORY] unknown weapon: " + weaponId);
                logWeaponEquipCommand("weapon.equip.command_rejected",
                                      StructuredLevel::Errors,
                                      "unknown_weapon_id", weaponId, -1, -1);
                return;
            }

            int logicalSlot = -1;
            if (MP_CONTEXT.communityWeaponSetId > 0) {
                auto& config = MimitaNet::CommunityServerConfig::instance();
                if (config.weaponSets().empty()) config.load();
                logicalSlot = config.slotForWeapon(
                    MP_CONTEXT.communityWeaponSetId, def->id);
                if (logicalSlot <= 0) {
                    Terminal::instance().addLog(
                        "[INVENTORY] weapon not available in the active weapon set: " + def->id);
                    logWeaponEquipCommand("weapon.equip.command_rejected",
                                          StructuredLevel::Errors,
                                          "weapon_not_in_active_set", def->id, -1, def->slot);
                    return;
                }
            }

            Player& player = THE_PLAYER;
            WeaponSystem& weapons = THE_WEAPONS;
            equipSlotAndSync(player, weapons, def->slot);
            GetPlayerSettings().equippedSlot = def->slot;
            SavePlayerSettings();
            Terminal::instance().addLog(
                "[INVENTORY] equipped " + def->id +
                " (logical slot " + std::to_string(logicalSlot) +
                ", native slot " + std::to_string(def->slot) + ")");
            logWeaponEquipCommand("weapon.equip.command_accepted",
                                  StructuredLevel::Important,
                                  "weapon_id_resolved_and_equipped",
                                  def->id, logicalSlot, def->slot);
        }
    });

    // Register equipslot10 through equipslot31 for higher slots
    for (int keySlot = 10; keySlot <= 31; ++keySlot) {
        std::string name = "equipslot" + std::to_string(keySlot);
        Terminal::instance().registerCommand({
            name, "Equip inventory slot " + std::to_string(keySlot), name,
            [keySlot](const std::vector<std::string>&) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Weapons,
                    StructuredLevel::Important,
                    "weapon.equip.slot_handler",
                    "terminal-slot-handler-" + std::to_string(MP_CONTEXT.tick),
                    "fixed_logical_slot_handler_entered",
                    MP_CONTEXT.tick,
                    {
                        {"requested_logical_slot", keySlot},
                        {"weapon_set_id", MP_CONTEXT.communityWeaponSetId},
                        {"local_player_id", MP_CONTEXT.localPlayerId}
                    },
                    __FILE__,
                    __LINE__,
                    __func__);
                Player& player = THE_PLAYER;
                WeaponSystem& weapons = THE_WEAPONS;
                const int nativeSlot = nativeSlotForCommunitySlot(keySlot);
                if (nativeSlot <= 0) {
                    Terminal::instance().addLog("[INVENTORY] weapon not available in the active weapon set");
                    return;
                }
                equipSlotToggleAndSync(player, weapons, nativeSlot);
            }
        });
    }

    Terminal::instance().registerCommand({
        "hafsdebug", "Toggle HAFS debug logging", "hafsdebug [0|1]",
        [](const std::vector<std::string>& args) {
            extern bool gHafsDebug;
            bool val = args.empty() ? !gHafsDebug : (args[0] != "0");
            gHafsDebug = val;
            Terminal::instance().addLog(std::string("[HAFS] debug = ") + (val ? "1" : "0"));
        }
    });
}

    Terminal::instance().registerCommand({
        "weapon_inspect", "Print active weapon module state", "weapon_inspect",
        [](const std::vector<std::string>&) {
            Player& player = THE_PLAYER;
            WeaponSystem& weapons = THE_WEAPONS;
            weapons.inspect();
        }
    });

    Terminal::instance().registerCommand({
        "rocket_preview",
        "Toggle the live rocket projectile appearance preview",
        "rocket_preview [0|1]",
        [](const std::vector<std::string>& args) {
            extern bool gRocketPreview;
            bool val = args.empty() ? !gRocketPreview : (args[0] != "0");
            gRocketPreview = val;
            Terminal::instance().addLog(std::string("[ROCKET PREVIEW] ") + (val ? "on" : "off"));
        },
        std::string(),
        CommandCategory::Weapon
    });

    Terminal::instance().registerCommand({
        "weapon_config_reload",
        "Reload weapon definitions from config/weapons/",
        "weapon_config_reload",
        [](const std::vector<std::string>&) {
            WeaponConfig::instance().reloadNow();
            WeaponData::registerBuiltinWeapons();
            Terminal::instance().addLog("[WEAPON CONFIG] Reloaded weapon definitions");
        },
        std::string(),
        CommandCategory::Weapon
    });

    Terminal::instance().registerCommand({
        "weapon_pose_select",
        "Select a weapon pose for authoring and live preview",
        "weapon_pose_select <weapon_id>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog(
                    "[WEAPON POSE] usage: weapon_pose_select <weapon_id>");
                return;
            }
            const auto* pose =
                WeaponPoseCatalog::instance().forWeapon(args[0]);
            gWeaponPoseDraft = pose != nullptr ? *pose : WeaponPoseDef{};
            gWeaponPoseDraft.present = true;
            gWeaponPoseDraft.weapon = args[0];
            gWeaponPoseDraftActive = true;
            WeaponPoseCatalog::instance().setPreview(&gWeaponPoseDraft);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Important,
                "editor.weapon.select", args[0], "weapon pose authoring target",
                0, {{"weapon", args[0]}, {"had_file", pose != nullptr},
                    {"offset", {gWeaponPoseDraft.offset.x,
                                gWeaponPoseDraft.offset.y,
                                gWeaponPoseDraft.offset.z}},
                    {"socket", gWeaponPoseDraft.socket},
                    {"hand", gWeaponPoseDraft.hand}});
        },
        std::string(),
        CommandCategory::Weapon
    });

    Terminal::instance().registerCommand({
        "weapon_pose_set",
        "Set the selected weapon pose offset, rotation, or scale",
        "weapon_pose_set <offset|rot|scale> <x> <y> <z>",
        [](const std::vector<std::string>& args) {
            if (!gWeaponPoseDraftActive || args.size() < 4) {
                Terminal::instance().addLog(
                    "[WEAPON POSE] select a weapon, then: weapon_pose_set <offset|rot|scale> x y z");
                return;
            }
            glm::vec3 value(0.0f);
            try {
                value = glm::vec3(std::stof(args[1]), std::stof(args[2]),
                                  std::stof(args[3]));
            } catch (...) {
                return;
            }
            if (args[0] == "offset" || args[0] == "rot" ||
                args[0] == "scale") {
                if (WeaponPoseTrack* track =
                        gWeaponPosePhaseTrack(gWeaponPoseDraft,
                                              gWeaponPosePhase)) {
                    track->enabled = true;
                    if (args[0] == "offset") track->offset = value;
                    else if (args[0] == "rot") track->rotationDegrees = value;
                    else track->scale = glm::vec3(
                        std::max(0.05f, value.x), std::max(0.05f, value.y),
                        std::max(0.05f, value.z));
                } else if (args[0] == "offset") {
                    gWeaponPoseDraft.offset = value;
                } else if (args[0] == "rot") {
                    gWeaponPoseDraft.rotationDegrees = value;
                } else {
                    gWeaponPoseDraft.scale = glm::vec3(
                        std::max(0.05f, value.x), std::max(0.05f, value.y),
                        std::max(0.05f, value.z));
                }
            } else {
                return;
            }
            WeaponPoseCatalog::instance().setPreview(&gWeaponPoseDraft);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Important,
                "editor.weapon.pose", gWeaponPoseDraft.weapon,
                "weapon pose draft edited", 0,
                {{"weapon", gWeaponPoseDraft.weapon}, {"field", args[0]},
                 {"phase", gWeaponPosePhaseName(gWeaponPosePhase)},
                 {"offset", {gWeaponPoseDraft.offset.x,
                             gWeaponPoseDraft.offset.y,
                             gWeaponPoseDraft.offset.z}},
                 {"rotationDegrees", {gWeaponPoseDraft.rotationDegrees.x,
                                      gWeaponPoseDraft.rotationDegrees.y,
                                      gWeaponPoseDraft.rotationDegrees.z}},
                 {"scale", {gWeaponPoseDraft.scale.x,
                            gWeaponPoseDraft.scale.y,
                            gWeaponPoseDraft.scale.z}}});
        },
        std::string(),
        CommandCategory::Weapon
    });

    Terminal::instance().registerCommand({
        "weapon_pose_phase",
        "Select the attachment phase to author: base|windup|active|recovery|return",
        "weapon_pose_phase <phase>",
        [](const std::vector<std::string>& args) {
            if (!gWeaponPoseDraftActive) {
                Terminal::instance().addLog(
                    "[WEAPON POSE] select a weapon first");
                return;
            }
            const std::string phase = args.empty() ? "base" : args[0];
            if (phase == "windup") gWeaponPosePhase = 1;
            else if (phase == "active") gWeaponPosePhase = 2;
            else if (phase == "recovery") gWeaponPosePhase = 3;
            else if (phase == "return") gWeaponPosePhase = 4;
            else gWeaponPosePhase = 0;
            Terminal::instance().addLog(
                std::string("[WEAPON POSE] phase ") +
                gWeaponPosePhaseName(gWeaponPosePhase));
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Important,
                "editor.weapon.phase", gWeaponPoseDraft.weapon,
                "weapon pose phase selected", 0,
                {{"weapon", gWeaponPoseDraft.weapon},
                 {"phase", gWeaponPosePhaseName(gWeaponPosePhase)}});
        },
        std::string(),
        CommandCategory::Weapon
    });

    Terminal::instance().registerCommand({
        "weapon_pose_save",
        "Save the selected weapon pose to config/weapons/pose/<weapon>.json",
        "weapon_pose_save",
        [](const std::vector<std::string>&) {
            if (!gWeaponPoseDraftActive) {
                Terminal::instance().addLog(
                    "[WEAPON POSE] select a weapon first");
                return;
            }
            std::string error;
            const bool saved =
                WeaponPoseCatalog::instance().save(gWeaponPoseDraft, &error);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Important,
                saved ? "editor.weapon.save" : "editor.weapon.save_failed",
                gWeaponPoseDraft.weapon,
                saved ? "weapon pose saved" : "weapon pose save failed", 0,
                {{"weapon", gWeaponPoseDraft.weapon},
                 {"path", WeaponPoseCatalog::pathFor(gWeaponPoseDraft.weapon)},
                 {"error", error}});
            if (saved) {
                const WeaponPoseTrack* phases[4] = {
                    &gWeaponPoseDraft.windup, &gWeaponPoseDraft.active,
                    &gWeaponPoseDraft.recovery, &gWeaponPoseDraft.returnPose};
                const char* phaseNames[4] = {
                    "windup", "active", "recovery", "return"};
                for (int i = 0; i < 4; ++i) {
                    if (!phases[i]->enabled) continue;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Weapons, StructuredLevel::Important,
                        "anim.editor.phase.saved", gWeaponPoseDraft.weapon,
                        "weapon phase attachment saved", 0,
                        {{"weapon", gWeaponPoseDraft.weapon},
                         {"phase", phaseNames[i]},
                         {"path", WeaponPoseCatalog::pathFor(
                                      gWeaponPoseDraft.weapon)},
                         {"offset", {phases[i]->offset.x,
                                     phases[i]->offset.y,
                                     phases[i]->offset.z}},
                         {"rotationDegrees", {phases[i]->rotationDegrees.x,
                                              phases[i]->rotationDegrees.y,
                                              phases[i]->rotationDegrees.z}},
                         {"scale", {phases[i]->scale.x,
                                    phases[i]->scale.y,
                                    phases[i]->scale.z}}});
                }
            }
            Terminal::instance().addLog(
                saved ? "[WEAPON POSE] saved" : "[WEAPON POSE] save failed");
        },
        std::string(),
        CommandCategory::Weapon
    });

    Terminal::instance().registerCommand({
        "weapon_pose_reload",
        "Hot reload the selected weapon pose from disk",
        "weapon_pose_reload",
        [](const std::vector<std::string>&) {
            if (!gWeaponPoseDraftActive) {
                Terminal::instance().addLog(
                    "[WEAPON POSE] select a weapon first");
                return;
            }
            WeaponPoseCatalog::instance().invalidate(gWeaponPoseDraft.weapon);
            const auto* pose =
                WeaponPoseCatalog::instance().forWeapon(gWeaponPoseDraft.weapon);
            if (pose != nullptr)
                gWeaponPoseDraft = *pose;
            WeaponPoseCatalog::instance().setPreview(&gWeaponPoseDraft);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Important,
                "editor.weapon.reload", gWeaponPoseDraft.weapon,
                "weapon pose hot reloaded", 0,
                {{"weapon", gWeaponPoseDraft.weapon},
                 {"present", pose != nullptr}});
        },
        std::string(),
        CommandCategory::Weapon
    });

    Terminal::instance().registerCommand({
        "weapon_pose_inspect",
        "Report the selected pose and the live muzzle/projectile origin",
        "weapon_pose_inspect",
        [](const std::vector<std::string>&) {
            Player& player = THE_PLAYER;
            const glm::vec3 muzzle = glm::vec3(
                player.weaponCollisionState().weaponModelTransform *
                glm::vec4(player.weaponCollisionState().weaponMuzzleLocal, 1.0f));
            const glm::vec3 grip = glm::vec3(
                player.weaponCollisionState().weaponModelTransform *
                glm::vec4(player.weaponCollisionState().weaponGripLocal, 1.0f));
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Important,
                "weapon.pose.preview", player.username,
                "weapon pose preview: muzzle, projectile and hit origin",
                0,
                {{"actor", player.username},
                 {"weapon", gWeaponPoseDraft.weapon},
                 {"weapon_id", player.equippedWeaponId},
                 {"selected", gWeaponPoseDraftActive},
                 {"offset", {gWeaponPoseDraft.offset.x,
                             gWeaponPoseDraft.offset.y,
                             gWeaponPoseDraft.offset.z}},
                 {"rotationDegrees", {gWeaponPoseDraft.rotationDegrees.x,
                                      gWeaponPoseDraft.rotationDegrees.y,
                                      gWeaponPoseDraft.rotationDegrees.z}},
                 {"scale", {gWeaponPoseDraft.scale.x,
                            gWeaponPoseDraft.scale.y,
                            gWeaponPoseDraft.scale.z}},
                 {"muzzle", {muzzle.x, muzzle.y, muzzle.z}},
                 {"grip", {grip.x, grip.y, grip.z}},
                 {"owner_distance_m", glm::length(muzzle - player.pos)}});
        },
        std::string(),
        CommandCategory::Weapon
    });

    Terminal::instance().registerCommand({
        "weapon_config_inspect",
        "List registered weapon config data",
        "weapon_config_inspect",
        [](const std::vector<std::string>&) {
            const auto& all = WeaponRegistry::instance().all();
            Terminal::instance().addLog("[WEAPON CONFIG] Registered weapons: " + std::to_string(all.size()));
            for (const auto& pair : all) {
                const WeaponDefinition& def = pair.second;
                Terminal::instance().addLog(
                    "  " + def.id + " slot=" + std::to_string(def.slot) +
                    " model=" + def.modelPath +
                    " damage=" + std::to_string((int)def.damage));
            }
        },
        std::string(),
        CommandCategory::Weapon
    });

    Terminal::instance().registerCommand({
        "animation_config_reload",
        "Reload config/animations.json",
        "animation_config_reload",
        [](const std::vector<std::string>&) {
            if (reloadPlayerProceduralConfig()) {
                Terminal::instance().addLog("[ANIMATION CONFIG] Reloaded config/animations.json");
            } else {
                Terminal::instance().addLog("[ANIMATION CONFIG] Reload failed");
            }
        },
        std::string(),
        CommandCategory::Player
    });

    Terminal::instance().registerCommand({
        "animation_config_inspect",
        "List loaded animation config counts",
        "animation_config_inspect",
        [](const std::vector<std::string>&) {
            Terminal::instance().addLog(
                "[ANIMATION CONFIG] clips=" + std::to_string(gPlayerProcedural.layers.animations.size()) +
                " weaponPoses=" + std::to_string(gPlayerProcedural.weaponPoses.size()));
            for (const auto& pair : gPlayerProcedural.layers.animations)
                Terminal::instance().addLog("  clip " + pair.first);
        },
        std::string(),
        CommandCategory::Player
    });

}

// Helper: split a comma-separated string into floats.
static bool parseFloats(const std::string& s, std::vector<float>& out, int expected)
{
    out.clear();
    size_t start = 0;
    while (out.size() < (size_t)expected) {
        size_t end = s.find(',', start);
        if (end == std::string::npos) end = s.size();
        try { out.push_back(std::stof(s.substr(start, end - start))); }
        catch (...) { return false; }
        if (end == s.size()) break;
        start = end + 1;
    }
    return out.size() == (size_t)expected;
}

static float clamp01(float v)
{
    return std::max(0.0f, std::min(1.0f, v));
}

static void setWorldXhAlpha(float v) { DebugConfig::WORLD_XH_ALPHA = clamp01(v); }
static void setWorldXhLength(float v) { DebugConfig::WORLD_XH_LENGTH = std::max(0.0f, v); }
static void setWorldXhGap(float v) { DebugConfig::WORLD_XH_GAP = v; }
static void setWorldXhThickness(float v) { DebugConfig::WORLD_XH_THICKNESS = std::max(0.0f, v); }
static void setWorldXhOutlineAlpha(float v) { DebugConfig::WORLD_XH_OUTLINE_ALPHA = clamp01(v); }
static void setWorldXhMinSize(float v) { DebugConfig::WORLD_XH_MINSIZE = std::max(0.0f, v); }
static void setWorldXhMaxSize(float v) { DebugConfig::WORLD_XH_MAXSIZE = std::max(0.0f, v); }
static void setWorldXhColor(float r, float g, float b)
{
    DebugConfig::WORLD_XH_R = clamp01(r);
    DebugConfig::WORLD_XH_G = clamp01(g);
    DebugConfig::WORLD_XH_B = clamp01(b);
}

static void registerWorldXhCommands()
{
    auto& term = Terminal::instance();

    term.registerCommand({
        "world_xh_alpha",
        "Set world-space crosshair alpha. 0=opaque, 1=invisible. Range [0,1].",
        "world_xh_alpha <0-1>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog(
                    "[WORLD_XH] alpha=" + std::to_string(DebugConfig::WORLD_XH_ALPHA));
                return;
            }
            setWorldXhAlpha(std::stof(args[0]));
            Terminal::instance().addLog(
                "[OK] world_xh_alpha=" + std::to_string(DebugConfig::WORLD_XH_ALPHA));
        },
        "2026-07-02", CommandCategory::Weapon
    });

    term.registerCommand({
        "world_xh_length",
        "Set world-space crosshair arm length multiplier. 1=default. Clamped >= 0.",
        "world_xh_length <value>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog(
                    "[WORLD_XH] length=" + std::to_string(DebugConfig::WORLD_XH_LENGTH));
                return;
            }
            setWorldXhLength(std::stof(args[0]));
            Terminal::instance().addLog(
                "[OK] world_xh_length=" + std::to_string(DebugConfig::WORLD_XH_LENGTH));
        },
        "2026-07-02", CommandCategory::Weapon
    });

    term.registerCommand({
        "world_xh_gap",
        "Set world-space crosshair center gap multiplier. 1=default. Negative allowed.",
        "world_xh_gap <value>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog(
                    "[WORLD_XH] gap=" + std::to_string(DebugConfig::WORLD_XH_GAP));
                return;
            }
            setWorldXhGap(std::stof(args[0]));
            Terminal::instance().addLog(
                "[OK] world_xh_gap=" + std::to_string(DebugConfig::WORLD_XH_GAP));
        },
        "2026-07-02", CommandCategory::Weapon
    });

    term.registerCommand({
        "world_xh_thickness",
        "Set world-space crosshair arm thickness multiplier. 1=default. Clamped >= 0.",
        "world_xh_thickness <value>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog(
                    "[WORLD_XH] thickness=" + std::to_string(DebugConfig::WORLD_XH_THICKNESS));
                return;
            }
            setWorldXhThickness(std::stof(args[0]));
            Terminal::instance().addLog(
                "[OK] world_xh_thickness=" + std::to_string(DebugConfig::WORLD_XH_THICKNESS));
        },
        "2026-07-02", CommandCategory::Weapon
    });

    term.registerCommand({
        "world_xh_color",
        "Set world-space crosshair RGB. Format: R,G,B (each 0-1).",
        "world_xh_color <R,G,B>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog("[WORLD_XH] color=" +
                    std::to_string(DebugConfig::WORLD_XH_R) + "," +
                    std::to_string(DebugConfig::WORLD_XH_G) + "," +
                    std::to_string(DebugConfig::WORLD_XH_B));
                return;
            }
            std::vector<float> vals;
            if (!parseFloats(args[0], vals, 3)) {
                Terminal::instance().addLog("[ERROR] usage: world_xh_color R,G,B");
                return;
            }
            setWorldXhColor(vals[0], vals[1], vals[2]);
            Terminal::instance().addLog("[OK] world_xh_color set");
        },
        "2026-07-02", CommandCategory::Weapon
    });

    term.registerCommand({
        "world_xh_outline",
        "Enable/disable world-space crosshair outline. 0=off, 1=on.",
        "world_xh_outline <0|1>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog(
                    "[WORLD_XH] outline=" + std::to_string((int)DebugConfig::WORLD_XH_OUTLINE));
                return;
            }
            DebugConfig::WORLD_XH_OUTLINE = args[0] != "0";
            Terminal::instance().addLog(
                DebugConfig::WORLD_XH_OUTLINE
                ? "[OK] world_xh_outline enabled"
                : "[OK] world_xh_outline disabled");
        },
        "2026-07-02", CommandCategory::Weapon
    });

    term.registerCommand({
        "world_xh_outline_alpha",
        "Set world-space crosshair outline alpha. 0=opaque, 1=invisible. Range [0,1].",
        "world_xh_outline_alpha <0-1>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog(
                    "[WORLD_XH] outline_alpha=" + std::to_string(DebugConfig::WORLD_XH_OUTLINE_ALPHA));
                return;
            }
            setWorldXhOutlineAlpha(std::stof(args[0]));
            Terminal::instance().addLog(
                "[OK] world_xh_outline_alpha=" + std::to_string(DebugConfig::WORLD_XH_OUTLINE_ALPHA));
        },
        "2026-07-02", CommandCategory::Weapon
    });

    term.registerCommand({
        "world_xh_centerdot",
        "Show/hide world-space crosshair center dot. 0=hidden, 1=visible.",
        "world_xh_centerdot <0|1>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog(
                    "[WORLD_XH] centerdot=" + std::to_string((int)DebugConfig::WORLD_XH_CENTERDOT));
                return;
            }
            DebugConfig::WORLD_XH_CENTERDOT = args[0] != "0";
            Terminal::instance().addLog(
                DebugConfig::WORLD_XH_CENTERDOT
                ? "[OK] world_xh_centerdot enabled"
                : "[OK] world_xh_centerdot disabled");
        },
        "2026-07-02", CommandCategory::Weapon
    });

    term.registerCommand({
        "world_xh_dynamic",
        "Enable/disable distance-based crosshair scaling. 0=fixed size, 1=dynamic.",
        "world_xh_dynamic <0|1>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog(
                    "[WORLD_XH] dynamic=" + std::to_string((int)DebugConfig::WORLD_XH_DYNAMIC));
                return;
            }
            DebugConfig::WORLD_XH_DYNAMIC = args[0] != "0";
            Terminal::instance().addLog(
                DebugConfig::WORLD_XH_DYNAMIC
                ? "[OK] world_xh_dynamic enabled (distance-based scaling)"
                : "[OK] world_xh_dynamic disabled (fixed size)");
        },
        "2026-07-02", CommandCategory::Weapon
    });

    term.registerCommand({
        "world_xh_maxsize",
        "Set maximum crosshair scale multiplier. Default 2.0. Clamped >= 0.",
        "world_xh_maxsize <value>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog(
                    "[WORLD_XH] maxsize=" + std::to_string(DebugConfig::WORLD_XH_MAXSIZE));
                return;
            }
            setWorldXhMaxSize(std::stof(args[0]));
            Terminal::instance().addLog(
                "[OK] world_xh_maxsize=" + std::to_string(DebugConfig::WORLD_XH_MAXSIZE));
        },
        "2026-07-02", CommandCategory::Weapon
    });

    term.registerCommand({
        "world_xh_minsize",
        "Set minimum crosshair scale multiplier. Default 0.5. Clamped >= 0.",
        "world_xh_minsize <value>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog(
                    "[WORLD_XH] minsize=" + std::to_string(DebugConfig::WORLD_XH_MINSIZE));
                return;
            }
            setWorldXhMinSize(std::stof(args[0]));
            Terminal::instance().addLog(
                "[OK] world_xh_minsize=" + std::to_string(DebugConfig::WORLD_XH_MINSIZE));
        },
        "2026-07-02", CommandCategory::Weapon
    });
}

void registerWeaponDebugCommand()
{
    registerWorldXhCommands();
    Terminal::instance().registerCommand({
        "wpn_shot_line",
        "Toggle weapon shot debug line (0=off, 1=on). "
        "Shows red beam and sphere. World-space crosshair is independent.",
        "wpn_shot_line <0|1>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                DebugConfig::DEBUG_WPN_SHOT_LINE = !DebugConfig::DEBUG_WPN_SHOT_LINE;
            } else {
                DebugConfig::DEBUG_WPN_SHOT_LINE = args[0] != "0";
            }
            Terminal::instance().addLog(
                DebugConfig::DEBUG_WPN_SHOT_LINE
                ? "[OK] wpn_shot_line enabled (red beam + sphere visible)"
                : "[OK] wpn_shot_line disabled (world-space crosshair still visible)");
        },
        "2026-07-02",
        CommandCategory::Weapon
    });

    Terminal::instance().registerCommand({
        "weapon_debug",
        "Toggle weapon debug logging (0=off, 1=on). Prints shotgun stats and pellet directions on each shot.",
        "weapon_debug <0|1>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                WeaponFire::setWeaponDebug(!WeaponFire::weaponDebugEnabled());
            } else {
                WeaponFire::setWeaponDebug(args[0] != "0");
            }
            Terminal::instance().addLog(
                WeaponFire::weaponDebugEnabled()
                ? "[OK] weapon debug enabled"
                : "[OK] weapon debug disabled");
        },
        "2026-06-30",
        CommandCategory::Weapon
    });
}

static const char* WORLD_XH_CONFIG_PATH = "config/crosshair-world.json";
static int64_t gWorldXhLastModified = 0;
static bool gWorldXhWatchLogged = false;

struct WorldXhState {
    float alpha = 0.0f;
    float length = 1.0f;
    float gap = 1.0f;
    float thickness = 1.0f;
    float outlineAlpha = 0.0f;
    float minSize = 0.5f;
    float maxSize = 2.0f;
    float r = 1.0f;
    float g = 0.5f;
    float b = 0.0f;
    bool outline = false;
    bool dynamic = true;
    bool centerDot = false;
    // Aim trail
    bool trailEnabled = false;
    float trailLifetimeTicks = 90.0f;
    float trailR = 0.2f;
    float trailG = 1.0f;
    float trailB = 1.0f;
    float trailAlpha = 0.5f;
    float trailSize = 0.1f;
    float trailMaxPoints = 128.0f;
    float trailSpawnInterval = 1.0f;
    bool trailFade = true;
    float trailShape = 0.0f;
    float trailMode = 0.0f;
};

static int64_t worldXhModifiedTime()
{
    std::error_code ec;
    const auto time = std::filesystem::last_write_time(WORLD_XH_CONFIG_PATH, ec);
    if (ec) return 0;
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        time.time_since_epoch()).count();
}

static WorldXhState currentWorldXhState()
{
    WorldXhState s;
    s.alpha = DebugConfig::WORLD_XH_ALPHA;
    s.length = DebugConfig::WORLD_XH_LENGTH;
    s.gap = DebugConfig::WORLD_XH_GAP;
    s.thickness = DebugConfig::WORLD_XH_THICKNESS;
    s.outlineAlpha = DebugConfig::WORLD_XH_OUTLINE_ALPHA;
    s.minSize = DebugConfig::WORLD_XH_MINSIZE;
    s.maxSize = DebugConfig::WORLD_XH_MAXSIZE;
    s.r = DebugConfig::WORLD_XH_R;
    s.g = DebugConfig::WORLD_XH_G;
    s.b = DebugConfig::WORLD_XH_B;
    s.outline = DebugConfig::WORLD_XH_OUTLINE;
    s.dynamic = DebugConfig::WORLD_XH_DYNAMIC;
    s.centerDot = DebugConfig::WORLD_XH_CENTERDOT;
    s.trailEnabled = DebugConfig::WORLD_XH_TRAIL_ENABLED;
    s.trailLifetimeTicks = (float)DebugConfig::WORLD_XH_TRAIL_LIFETIME_TICKS;
    s.trailR = DebugConfig::WORLD_XH_TRAIL_R;
    s.trailG = DebugConfig::WORLD_XH_TRAIL_G;
    s.trailB = DebugConfig::WORLD_XH_TRAIL_B;
    s.trailAlpha = DebugConfig::WORLD_XH_TRAIL_ALPHA;
    s.trailSize = DebugConfig::WORLD_XH_TRAIL_SIZE;
    s.trailMaxPoints = (float)DebugConfig::WORLD_XH_TRAIL_MAX_POINTS;
    s.trailSpawnInterval = (float)DebugConfig::WORLD_XH_TRAIL_SPAWN_INTERVAL;
    s.trailFade = DebugConfig::WORLD_XH_TRAIL_FADE;
    s.trailShape = (float)DebugConfig::WORLD_XH_TRAIL_SHAPE;
    s.trailMode = (float)DebugConfig::WORLD_XH_TRAIL_MODE;
    return s;
}

static void logWorldXh(const std::string& message)
{
    Debug::warn(Debug::Category::Weapons, "%s\n", message.c_str());
    Terminal::instance().addLog(message);
}

static void logWorldXhWatchOnce()
{
    if (gWorldXhWatchLogged) return;
    gWorldXhWatchLogged = true;
    logWorldXh("[WorldCrosshair] Watching: crosshair-world.json");
}

static void applyWorldXhState(const WorldXhState& s)
{
    setWorldXhAlpha(s.alpha);
    setWorldXhLength(s.length);
    setWorldXhGap(s.gap);
    setWorldXhThickness(s.thickness);
    setWorldXhOutlineAlpha(s.outlineAlpha);
    setWorldXhMinSize(s.minSize);
    setWorldXhMaxSize(s.maxSize);
    setWorldXhColor(s.r, s.g, s.b);
    DebugConfig::WORLD_XH_OUTLINE = s.outline;
    DebugConfig::WORLD_XH_DYNAMIC = s.dynamic;
    DebugConfig::WORLD_XH_CENTERDOT = s.centerDot;
    DebugConfig::WORLD_XH_TRAIL_ENABLED = s.trailEnabled;
    DebugConfig::WORLD_XH_TRAIL_LIFETIME_TICKS = (int)s.trailLifetimeTicks;
    DebugConfig::WORLD_XH_TRAIL_R = s.trailR;
    DebugConfig::WORLD_XH_TRAIL_G = s.trailG;
    DebugConfig::WORLD_XH_TRAIL_B = s.trailB;
    DebugConfig::WORLD_XH_TRAIL_ALPHA = s.trailAlpha;
    DebugConfig::WORLD_XH_TRAIL_SIZE = s.trailSize;
    DebugConfig::WORLD_XH_TRAIL_MAX_POINTS = (int)s.trailMaxPoints;
    DebugConfig::WORLD_XH_TRAIL_SPAWN_INTERVAL = (int)s.trailSpawnInterval;
    DebugConfig::WORLD_XH_TRAIL_FADE = s.trailFade;
    DebugConfig::WORLD_XH_TRAIL_SHAPE = (int)s.trailShape;
    DebugConfig::WORLD_XH_TRAIL_MODE = (int)s.trailMode;
}

static bool loadWorldCrosshairFromJSON()
{
    using json = nlohmann::json;

    std::ifstream file(WORLD_XH_CONFIG_PATH);
    if (!file.is_open()) {
        logWorldXh(std::string("[WorldCrosshair] ERROR: could not open ") + WORLD_XH_CONFIG_PATH);
        return false;
    }

    json j;
    try {
        j = nlohmann::json::parse(file, nullptr, true, true);
    } catch (const std::exception& e) {
        logWorldXh(std::string("[WorldCrosshair] Parse error in ") +
                   WORLD_XH_CONFIG_PATH + ": " + e.what());
        return false;
    }

    WorldXhState next = currentWorldXhState();
    std::vector<const char*> applied;

    auto readFloat = [&](const char* key, float& field, auto normalize) -> bool {
        if (!j.contains(key)) return true;
        try {
            field = normalize(j.at(key).get<float>());
            applied.push_back(key);
            return true;
        } catch (const std::exception& e) {
            logWorldXh(std::string("[WorldCrosshair] Parse error for ") +
                       key + ": " + e.what());
            return false;
        }
    };

    auto identity = [](float v) { return v; };
    auto nonNegative = [](float v) { return std::max(0.0f, v); };
    if (!readFloat("world_xh_alpha", next.alpha, clamp01)) return false;
    if (!readFloat("world_xh_length", next.length, nonNegative)) return false;
    if (!readFloat("world_xh_gap", next.gap, identity)) return false;
    if (!readFloat("world_xh_thickness", next.thickness, nonNegative)) return false;
    if (!readFloat("world_xh_outline_alpha", next.outlineAlpha, clamp01)) return false;
    if (!readFloat("world_xh_minsize", next.minSize, nonNegative)) return false;
    if (!readFloat("world_xh_maxsize", next.maxSize, nonNegative)) return false;

    auto readBool = [&](const char* key, bool& field) -> bool {
        if (!j.contains(key)) return true;
        const json& value = j.at(key);
        if (value.is_boolean()) {
            field = value.get<bool>();
        } else if (value.is_number()) {
            field = value.get<float>() != 0.0f;
        } else {
            logWorldXh(std::string("[WorldCrosshair] Parse error for ") +
                       key + ": expected boolean or number");
            return false;
        }
        applied.push_back(key);
        return true;
    };

    if (!readBool("world_xh_outline", next.outline)) return false;
    if (!readBool("world_xh_dynamic", next.dynamic)) return false;
    if (!readBool("world_xh_centerdot", next.centerDot)) return false;

    // Trail fields
    if (!readBool("world_xh_trail_enabled", next.trailEnabled)) return false;
    if (!readFloat("world_xh_trail_lifetime_ticks", next.trailLifetimeTicks, nonNegative)) return false;
    if (!readFloat("world_xh_trail_alpha", next.trailAlpha, clamp01)) return false;
    if (!readFloat("world_xh_trail_size", next.trailSize, nonNegative)) return false;
    if (!readFloat("world_xh_trail_max_points", next.trailMaxPoints, nonNegative)) return false;
    if (!readFloat("world_xh_trail_spawn_interval", next.trailSpawnInterval, nonNegative)) return false;
    if (!readBool("world_xh_trail_fade", next.trailFade)) return false;
    if (!readFloat("world_xh_trail_shape", next.trailShape, nonNegative)) return false;
    if (!readFloat("world_xh_trail_mode", next.trailMode, nonNegative)) return false;

    if (j.contains("world_xh_trail_color")) {
        const json& arr = j.at("world_xh_trail_color");
        if (!arr.is_array() || arr.size() < 3) {
            logWorldXh("[WorldCrosshair] Parse error for world_xh_trail_color: expected [r,g,b]");
            return false;
        }
        try {
            next.trailR = clamp01(arr.at(0).get<float>());
            next.trailG = clamp01(arr.at(1).get<float>());
            next.trailB = clamp01(arr.at(2).get<float>());
            applied.push_back("world_xh_trail_color");
        } catch (const std::exception& e) {
            logWorldXh(std::string("[WorldCrosshair] Parse error for world_xh_trail_color: ") + e.what());
            return false;
        }
    }

    if (j.contains("world_xh_color")) {
        const json& arr = j.at("world_xh_color");
        if (!arr.is_array() || arr.size() < 3) {
            logWorldXh("[WorldCrosshair] Parse error for world_xh_color: expected [r,g,b]");
            return false;
        }
        try {
            next.r = clamp01(arr.at(0).get<float>());
            next.g = clamp01(arr.at(1).get<float>());
            next.b = clamp01(arr.at(2).get<float>());
            applied.push_back("world_xh_color");
        } catch (const std::exception& e) {
            logWorldXh(std::string("[WorldCrosshair] Parse error for world_xh_color: ") + e.what());
            return false;
        }
    }

    applyWorldXhState(next);
    logWorldXh("[WorldCrosshair] Loaded successfully.");
    for (const char* key : applied)
        logWorldXh(std::string("[WorldCrosshair] Applied: ") + key);
    return true;
}

void loadWorldCrosshairConfig()
{
    logWorldXhWatchOnce();
    logWorldXh(std::string("[WorldCrosshair] Loading config from: ") + WORLD_XH_CONFIG_PATH);
    loadWorldCrosshairFromJSON();
    gWorldXhLastModified = worldXhModifiedTime();
}

bool pollWorldCrosshairConfig()
{
    logWorldXhWatchOnce();

    using Clock = std::chrono::steady_clock;
    static Clock::time_point nextCheck;
    const auto now = Clock::now();
    if (now < nextCheck) return false;
    nextCheck = now + std::chrono::milliseconds(100);

    const int64_t current = worldXhModifiedTime();
    if (current == 0) return false;
    if (gWorldXhLastModified == 0) {
        gWorldXhLastModified = current;
        return false;
    }
    if (current == gWorldXhLastModified) return false;

    gWorldXhLastModified = current;
    logWorldXh("[WorldCrosshair] Detected change. Reloading...");
    if (!loadWorldCrosshairFromJSON()) {
        logWorldXh("[WorldCrosshair] Reload failed; keeping previous valid settings.");
        return false;
    }
    return true;
}

void applyStartupDefaults()
{
    DebugConfig::DEBUG_WPN_SHOT_LINE = false;
    Debug::warn(Debug::Category::Weapons,
        "[WorldCrosshair] DEBUG_WPN_SHOT_LINE = false (wpn_shot_line disabled)\n");
}

// Hot-reload command: re-reads the JSON and applies values immediately.
// Register this after Terminal is initialized.
void registerWorldXhReloadCommand()
{
    Terminal::instance().registerCommand({
        "world_xh_reload",
        "Reload config/crosshair-world.json and apply changes immediately.",
        "world_xh_reload",
        [](const std::vector<std::string>&) {
            logWorldXh("[WorldCrosshair] Detected change. Reloading...");
            if (loadWorldCrosshairFromJSON()) {
                gWorldXhLastModified = worldXhModifiedTime();
            } else {
                logWorldXh("[WorldCrosshair] Reload failed; keeping previous valid settings.");
            }
        }
    });

    Terminal::instance().registerCommand({
        "weapon_collision_visuals_json", "Show JSON-defined weapon collision hitbox spheres",
        "weapon_collision_visuals_json [0|1]",
        [](const std::vector<std::string>& args) {
            extern bool gWeaponCollisionVisualsJson;
            bool val = args.empty() ? !gWeaponCollisionVisualsJson : (args[0] != "0");
            gWeaponCollisionVisualsJson = val;
            char buf[80];
            snprintf(buf, sizeof(buf), "[WEAPON COLLISION VISUALS] json_hitboxes=%d", (int)val);
            Terminal::instance().addLog(std::string(buf));
        }
    });

    Terminal::instance().registerCommand({
        "weapon_collision_visuals_probes", "Show runtime weapon collision probe spheres",
        "weapon_collision_visuals_probes [0|1]",
        [](const std::vector<std::string>& args) {
            extern bool gWeaponCollisionVisualsProbes;
            bool val = args.empty() ? !gWeaponCollisionVisualsProbes : (args[0] != "0");
            gWeaponCollisionVisualsProbes = val;
            char buf[80];
            snprintf(buf, sizeof(buf), "[WEAPON COLLISION VISUALS] probes=%d", (int)val);
            Terminal::instance().addLog(std::string(buf));
        }
    });

    // Backward-compat alias: toggles JSON hitboxes only
    Terminal::instance().registerCommand({
        "weapon_collision_visuals", "Alias for weapon_collision_visuals_json",
        "weapon_collision_visuals [0|1]",
        [](const std::vector<std::string>& args) {
            extern bool gWeaponCollisionVisualsJson;
            bool val = args.empty() ? !gWeaponCollisionVisualsJson : (args[0] != "0");
            gWeaponCollisionVisualsJson = val;
            char buf[80];
            snprintf(buf, sizeof(buf), "[WEAPON COLLISION VISUALS] json_hitboxes=%d", (int)val);
            Terminal::instance().addLog(std::string(buf));
        }
    });

    Terminal::instance().registerCommand({
        "weaponcollisions_check", "Report weapon IDs missing a weaponcollisions.json entry",
        "weaponcollisions_check",
        [](const std::vector<std::string>&) {
            std::vector<std::string> missing;
            for (const auto& kv : WeaponRegistry::instance().all()) {
                if (!WeaponCollisionJsonConfig::instance().get(kv.first))
                    missing.push_back(kv.first);
            }
            std::string message = missing.empty()
                ? "[WEAPON COLLISIONS] all registered weapons have entries"
                : "[WEAPON COLLISIONS] missing entries:";
            for (const std::string& id : missing)
                message += " " + id;
            Terminal::instance().addLog(message);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Weapons, StructuredLevel::Important,
                "weapon.collisions.check", "weaponcollisions_check",
                missing.empty() ? "all registered weapons covered"
                                : "registered weapons missing collision entries",
                0,
                nlohmann::json{{"missing_count", missing.size()},
                               {"missing", missing}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    });
}

// ── Cool shot line (camforward aiming beam) ──────────────────────────

static const char* COOL_SHOT_LINE_CONFIG_PATH = "config/weapon-cool-shot-line.json";
static int64_t gCoolShotLineLastModified = 0;
static bool gCoolShotLineWatchLogged = false;

struct CoolShotLineState {
    // alpha values in JSON use 0-255 range (Source Engine style).
    // They are divided by 255.0f internally for rendering.
    bool enabled = true;
    float length = 50.0f;
    float startAlpha = 255.0f;
    float endAlpha = 0.0f;
    float r = 1.0f;
    float g = 0.0f;
    float b = 0.0f;
    float startSize = 10.0f;
    float endSize = 2.0f;
};

static int64_t coolShotLineModifiedTime()
{
    std::error_code ec;
    const auto time = std::filesystem::last_write_time(COOL_SHOT_LINE_CONFIG_PATH, ec);
    if (ec) return 0;
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        time.time_since_epoch()).count();
}

static CoolShotLineState currentCoolShotLineState()
{
    CoolShotLineState s;
    s.enabled = DebugConfig::COOL_SHOT_LINE_ENABLED;
    s.length = DebugConfig::COOL_SHOT_LINE_LENGTH;
    // Read back as 0-255 for display (internally stored as 0.0-1.0)
    s.startAlpha = DebugConfig::COOL_SHOT_LINE_START_ALPHA * 255.0f;
    s.endAlpha = DebugConfig::COOL_SHOT_LINE_END_ALPHA * 255.0f;
    s.r = DebugConfig::COOL_SHOT_LINE_COLOR_R;
    s.g = DebugConfig::COOL_SHOT_LINE_COLOR_G;
    s.b = DebugConfig::COOL_SHOT_LINE_COLOR_B;
    s.startSize = DebugConfig::COOL_SHOT_LINE_START_SIZE;
    s.endSize = DebugConfig::COOL_SHOT_LINE_END_SIZE;
    return s;
}

static void logCoolShotLine(const char* msg)
{
    printf("[COOL SHOT LINE] %s\n", msg);
}

static bool applyCoolShotLineState(const CoolShotLineState& s)
{
    DebugConfig::COOL_SHOT_LINE_ENABLED = s.enabled;
    DebugConfig::COOL_SHOT_LINE_LENGTH = std::max(0.1f, s.length);
    // Convert from 0-255 (JSON) to 0.0-1.0 (internal rendering)
    DebugConfig::COOL_SHOT_LINE_START_ALPHA = glm::clamp(s.startAlpha, 0.0f, 255.0f) / 255.0f;
    DebugConfig::COOL_SHOT_LINE_END_ALPHA = glm::clamp(s.endAlpha, 0.0f, 255.0f) / 255.0f;
    DebugConfig::COOL_SHOT_LINE_COLOR_R = glm::clamp(s.r, 0.0f, 1.0f);
    DebugConfig::COOL_SHOT_LINE_COLOR_G = glm::clamp(s.g, 0.0f, 1.0f);
    DebugConfig::COOL_SHOT_LINE_COLOR_B = glm::clamp(s.b, 0.0f, 1.0f);
    DebugConfig::COOL_SHOT_LINE_START_SIZE = std::max(0.0f, s.startSize);
    DebugConfig::COOL_SHOT_LINE_END_SIZE = std::max(0.0f, s.endSize);
    char buf[256];
    snprintf(buf, sizeof(buf), "Applied: enabled=%d length=%.1f start_alpha=%.2f end_alpha=%.2f "
             "color=(%.2f,%.2f,%.2f) start_size=%.2f end_size=%.2f",
             (int)s.enabled, s.length, s.startAlpha, s.endAlpha,
             s.r, s.g, s.b, s.startSize, s.endSize);
    logCoolShotLine(buf);
    return true;
}

void loadCoolShotLineConfig()
{
    const int64_t mtime = coolShotLineModifiedTime();
    if (!gCoolShotLineWatchLogged) {
        char buf[128];
        snprintf(buf, sizeof(buf), "Watching: %s", COOL_SHOT_LINE_CONFIG_PATH);
        logCoolShotLine(buf);
        gCoolShotLineWatchLogged = true;
    }

    std::ifstream file(COOL_SHOT_LINE_CONFIG_PATH);
    if (!file.is_open()) {
        logCoolShotLine("Config file not found; using default settings.");
        return;
    }

    try {
        json root;
        root = nlohmann::json::parse(file, nullptr, true, true);

        CoolShotLineState next;
        if (root.contains("enabled") && root["enabled"].is_boolean())
            next.enabled = root["enabled"].get<bool>();
        if (root.contains("length") && root["length"].is_number())
            next.length = root["length"].get<float>();
        if (root.contains("start_alpha") && root["start_alpha"].is_number())
            next.startAlpha = root["start_alpha"].get<float>();
        if (root.contains("end_alpha") && root["end_alpha"].is_number())
            next.endAlpha = root["end_alpha"].get<float>();
        if (root.contains("color") && root["color"].is_array() && root["color"].size() >= 3) {
            next.r = root["color"][0].get<float>();
            next.g = root["color"][1].get<float>();
            next.b = root["color"][2].get<float>();
        }
        if (root.contains("start_size") && root["start_size"].is_number())
            next.startSize = root["start_size"].get<float>();
        if (root.contains("end_size") && root["end_size"].is_number())
            next.endSize = root["end_size"].get<float>();

        applyCoolShotLineState(next);
        gCoolShotLineLastModified = mtime;

        char buf[128];
        snprintf(buf, sizeof(buf), "Loaded %s", COOL_SHOT_LINE_CONFIG_PATH);
        logCoolShotLine(buf);
    } catch (const std::exception& e) {
        char buf[256];
        snprintf(buf, sizeof(buf), "Parse error in %s: %s. Keeping previous valid settings.",
                 COOL_SHOT_LINE_CONFIG_PATH, e.what());
        logCoolShotLine(buf);
    }
}

void pollCoolShotLineConfig()
{
    // Rate limit: check at most every 250ms
    static auto gCoolShotLineLastCheck = std::chrono::steady_clock::time_point{};
    const auto checkNow = std::chrono::steady_clock::now();
    if (gCoolShotLineLastCheck.time_since_epoch().count() != 0 &&
        checkNow - gCoolShotLineLastCheck < std::chrono::milliseconds(250))
        return;
    gCoolShotLineLastCheck = checkNow;

    const int64_t now = coolShotLineModifiedTime();
    if (now == 0 || now == gCoolShotLineLastModified)
        return;

    char buf[128];
    snprintf(buf, sizeof(buf), "Detected change: %s", COOL_SHOT_LINE_CONFIG_PATH);
    logCoolShotLine(buf);
    logCoolShotLine("Reloading...");

    std::ifstream file(COOL_SHOT_LINE_CONFIG_PATH);
    if (!file.is_open()) {
        logCoolShotLine("Reload failed; file not openable. Keeping previous valid settings.");
        gCoolShotLineLastModified = now;
        return;
    }

    try {
        json root;
        root = nlohmann::json::parse(file, nullptr, true, true);

        CoolShotLineState next;
        if (root.contains("enabled") && root["enabled"].is_boolean())
            next.enabled = root["enabled"].get<bool>();
        if (root.contains("length") && root["length"].is_number())
            next.length = root["length"].get<float>();
        if (root.contains("start_alpha") && root["start_alpha"].is_number())
            next.startAlpha = root["start_alpha"].get<float>();
        if (root.contains("end_alpha") && root["end_alpha"].is_number())
            next.endAlpha = root["end_alpha"].get<float>();
        if (root.contains("color") && root["color"].is_array() && root["color"].size() >= 3) {
            next.r = root["color"][0].get<float>();
            next.g = root["color"][1].get<float>();
            next.b = root["color"][2].get<float>();
        }
        if (root.contains("start_size") && root["start_size"].is_number())
            next.startSize = root["start_size"].get<float>();
        if (root.contains("end_size") && root["end_size"].is_number())
            next.endSize = root["end_size"].get<float>();

        applyCoolShotLineState(next);
        gCoolShotLineLastModified = now;
        logCoolShotLine("Reloaded successfully.");
    } catch (const std::exception& e) {
        char buf[256];
        snprintf(buf, sizeof(buf), "Reload failed: %s. Keeping previous valid settings.", e.what());
        logCoolShotLine(buf);
        gCoolShotLineLastModified = now;
    }
}

void registerCoolShotLineCommands()
{
    Terminal::instance().registerCommand({
        "wpn_cool_shot_line",
        "Toggle the camforward aiming beam (0=off, 1=on). Separate from wpn_shot_line.",
        "wpn_cool_shot_line <0|1>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                DebugConfig::COOL_SHOT_LINE_ENABLED = !DebugConfig::COOL_SHOT_LINE_ENABLED;
            } else {
                DebugConfig::COOL_SHOT_LINE_ENABLED = args[0] != "0";
            }
            Terminal::instance().addLog(
                DebugConfig::COOL_SHOT_LINE_ENABLED
                ? "[OK] wpn_cool_shot_line enabled (camforward aiming beam visible)"
                : "[OK] wpn_cool_shot_line disabled");
        },
        "2026-07-17",
        CommandCategory::Weapon
    });

    Terminal::instance().registerCommand({
        "wpn_cool_shot_line_reload",
        "Reload config/weapon-cool-shot-line.json and apply changes immediately.",
        "wpn_cool_shot_line_reload",
        [](const std::vector<std::string>&) {
            pollCoolShotLineConfig();
        }
    });

    Terminal::instance().registerCommand({
        "wpn_cool_shot_line_inspect",
        "Print current cool shot line state.",
        "wpn_cool_shot_line_inspect",
        [](const std::vector<std::string>&) {
            CoolShotLineState s = currentCoolShotLineState();
            printf("[COOL SHOT LINE]\n"
                   "enabled=%d\n"
                   "length=%.3f\n"
                   "start_alpha=%.3f\n"
                   "end_alpha=%.3f\n"
                   "color=%.3f,%.3f,%.3f\n"
                   "start_size=%.3f\n"
                   "end_size=%.3f\n",
                   (int)s.enabled, s.length, s.startAlpha, s.endAlpha,
                   s.r, s.g, s.b, s.startSize, s.endSize);
        }
    });
}
