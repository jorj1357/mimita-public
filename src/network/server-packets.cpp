// 07 21 2026, 17 10
/* purpose
* Owns server packet handlers for joins, input, lifecycle requests, and small gameplay commands.
* Converts client movement packets into validated server movement reports.
* Keeps packet parsing close to UDP and ICE transport dispatch code.
* Does NOT own the server tick loop, render clients, or define packet schemas.
* Does NOT simulate shared movement formulas or weapon projectile internals.
* Does NOT bypass lifecycle, ownership, or movement validation before mutating players.
*/

#include "network/movement-validation.h"
#include "network/server-player.h"
#include "network/server-player-aux.h"
#include "network/server-npc.h"
#include "network/server-headless-world.h"
#include "physics/collision-primitives.h"
#include "network/simulation-constants.h"
#include "physics/collision-constants.h"
#include "combat/weapon-definition.h"
#include "network/schema/packet-session.h"
#include "network/schema/packet-gamemode.h"
#include "network/schema/packet-luau.h"
#include "luau/luau-session-state.h"
#include "network/schema/packet-ids.h"
#include "network/server.h"
#if defined(MIMITA_GAME_DLL)
#include "game/session-identity-bridge-module.h"
#include "game/transport-bridge-module.h"
#else
#include "host/host-session-identity.h"
#endif
#include "network/server-gamemode.h"
#include "gamemode/map-config.h"
#include "network/server-gamemode.h"
#include "host/generated/packet-registry-v1.h"
#include "network/packet-route.h"
#include "network/schema/packet-rpg-profile.h"
#include "network/community-server-config.h"
#include "network/multiplayer-context.h"
#include "network/network-events.h"
#include "network/avatar-transfer.h"
#include "network/coordinator-client.h"
#include "network/snapshot-chunks.h"
#include "network/network-weapons.h"
#include "network/disagreement-visuals.h"
#include "rpg/rpg-profile-store.h"
#include "config/networking-config.h"
#include "physics/movement/movement-conversion.h"
#include "physics/movement/physics-collision.h"
#include "physics/movement/physics-collision-shared.h"
#include "physics/movement/collision-aabb-tree.h"
#include "physics/physical-entity.h"
#include "combat/weapon-registry.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "hot-reload/module-host.h"
#include "modules/api/network-policy-api.h"
#include "void-death/void-death.h"
#include "website/api-client.h"
#include "persistence/persistence-emit.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <map>
#include <filesystem>
#include <cstddef>
#include <random>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <nlohmann/json.hpp>

namespace MimitaNet {
bool serverHeadlessWorldCollisionReady(const HeadlessWorld& world);
bool serverValidateAuthoritativeSpawn(const HeadlessWorld& world,
                                      const glm::vec3& candidate,
                                      glm::vec3& outStanding,
                                      float* outYaw = nullptr);
namespace {
struct SessionReqAssembly
{
    bool active = false;
    std::string action;
    std::uint32_t totalBytes = 0;
    std::uint32_t bytesReceived = 0;
    std::uint32_t lastTick = 0;
    std::string bytes;
    std::vector<uint8_t> received;
};


// This is the bounded pre-fragmentation list for the chunked snapshot path.
// Keep MAX_SNAPSHOT_ENTITIES as the size of the legacy fixed packet instead.
constexpr uint32_t SERVER_CHUNKED_SNAPSHOT_ENTITY_CAPACITY = 600;

struct RpgProfilePacketAssembly {
    uint64_t touchedMs = 0;
    uint32_t totalBytes = 0;
    uint16_t chunkCount = 0;
    std::vector<std::vector<uint8_t>> chunks;
    uint32_t receivedBytes = 0;
};

std::map<std::pair<uint32_t, uint64_t>, RpgProfilePacketAssembly>
    gRpgProfileAssemblies;

struct PendingRpgProfileSend {
    RpgProfileChunkPacket packet{};
    uint64_t queuedMs = 0;
    size_t wireBytes = 0;
};
std::unordered_map<uint32_t, std::deque<PendingRpgProfileSend>>
    gRpgProfileOutbox;

bool enqueueRpgProfileForPlayer(uint32_t targetPlayerId, uint32_t ownerPlayerId,
                                const RpgProfileState& profile,
                                uint32_t tick, uint64_t now)
{
    nlohmann::json items = nlohmann::json::object();
    for (const auto& [id, quantity] : profile.items) items[id] = quantity;
    const std::string text = nlohmann::json{
        {"revision", profile.revision}, {"gold", profile.gold},
        {"xp", profile.xp}, {"playtime_ticks", profile.playtimeTicks},
        {"items", std::move(items)}}.dump();
    if (text.empty() || text.size() > RPG_PROFILE_MAX_SNAPSHOT_BYTES)
        return false;
    const uint16_t chunkCount = static_cast<uint16_t>(
        (text.size() + RPG_PROFILE_CHUNK_BYTES - 1) / RPG_PROFILE_CHUNK_BYTES);
    auto& outbox = gRpgProfileOutbox[targetPlayerId];
    outbox.erase(std::remove_if(outbox.begin(), outbox.end(),
        [&](const PendingRpgProfileSend& pending) {
            return pending.packet.ownerPlayerId == ownerPlayerId &&
                   pending.packet.profileRevision <= profile.revision;
        }), outbox.end());
    if (outbox.size() + chunkCount > 1024) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Errors,
            "rpg.profile.queue.pressure", "player:" +
                std::to_string(targetPlayerId),
            "profile outbox is full; complete revision was not queued", tick,
            {{"player_id", targetPlayerId}, {"owner_player_id", ownerPlayerId},
             {"revision", profile.revision}, {"chunks", chunkCount},
             {"queue_depth", outbox.size()}, {"queue_limit", 1024}},
            __FILE__, __LINE__, __FUNCTION__);
        return false;
    }
    for (uint16_t index = 0; index < chunkCount; ++index) {
        PendingRpgProfileSend pending;
        auto& packet = pending.packet;
        packet.header.type = PACKET_PROFILE;
        packet.header.tick = tick;
        packet.header.playerId = ownerPlayerId;
        packet.kind = RPG_PROFILE_BROADCAST;
        packet.ownerPlayerId = ownerPlayerId;
        packet.profileRevision = profile.revision;
        packet.totalBytes = static_cast<uint32_t>(text.size());
        packet.chunkCount = chunkCount;
        packet.chunkIndex = index;
        const size_t offset = static_cast<size_t>(index) * RPG_PROFILE_CHUNK_BYTES;
        packet.payloadBytes = static_cast<uint16_t>(std::min<size_t>(
            RPG_PROFILE_CHUNK_BYTES, text.size() - offset));
        std::memcpy(packet.payload, text.data() + offset, packet.payloadBytes);
        pending.queuedMs = now;
        pending.wireBytes = offsetof(RpgProfileChunkPacket, payload) +
                            packet.payloadBytes;
        outbox.push_back(std::move(pending));
    }
    return true;
}

bool parseRpgProfileJson(const std::string& text, RpgProfileState& profile)
{
    try {
        const auto root = nlohmann::json::parse(text);
        if (!root.is_object() || !root.contains("revision") ||
            !root["revision"].is_number_unsigned() ||
            !root.contains("gold") || !root["gold"].is_number_integer() ||
            !root.contains("xp") || !root["xp"].is_number_integer() ||
            !root.contains("playtime_ticks") ||
            !root["playtime_ticks"].is_number_integer() ||
            !root.contains("items") || !root["items"].is_object() ||
            root["items"].size() > 512)
            return false;
        profile.revision = root["revision"].get<uint64_t>();
        profile.gold = root["gold"].get<int64_t>();
        profile.xp = root["xp"].get<int64_t>();
        profile.playtimeTicks = root["playtime_ticks"].get<int64_t>();
        for (auto it = root["items"].begin(); it != root["items"].end(); ++it) {
            if (!it.value().is_number_integer()) return false;
            const auto quantity = it.value().get<int64_t>();
            if (quantity <= 0) return false;
            profile.items.emplace(it.key(), quantity);
        }
        return true;
    } catch (...) {
        return false;
    }
}

void handleRpgProfileChunk(
    SOCKET sock, const RpgProfileChunkPacket& packet, int bytes,
    const TransportReceiveEvent& event,
    const ServerPlayer* authenticatedPlayer,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    uint32_t tick, uint64_t& totalPacketsOut)
{
    const uint64_t now = nowMs();
    const ServerPlayer* sessionPlayer = authenticatedPlayer;
    const char* identitySource = authenticatedPlayer ? "authenticated_transport" : "unresolved";
    if (!sessionPlayer && event.transportKind == TransportKind::Udp) {
        const auto playerIt = players.find(packet.header.playerId);
        if (playerIt != players.end() && playerIt->second.hasConnectionId &&
            playerIt->second.connectionId == makeUdpConnectionId(event.remoteEndpoint)) {
            sessionPlayer = &playerIt->second;
            identitySource = "udp_bound_connection";
        }
    }
    const bool identityValid = sessionPlayer &&
        packet.ownerPlayerId == sessionPlayer->id &&
        packet.header.playerId == sessionPlayer->id;
    const bool chunkValid = packet.kind == RPG_PROFILE_UPLOAD &&
        packet.totalBytes > 0 && packet.totalBytes <= RPG_PROFILE_MAX_SNAPSHOT_BYTES &&
        packet.chunkCount > 0 && packet.chunkCount <= RPG_PROFILE_MAX_CHUNKS &&
        packet.chunkCount == (packet.totalBytes + RPG_PROFILE_CHUNK_BYTES - 1) /
                                 RPG_PROFILE_CHUNK_BYTES &&
        packet.chunkIndex < packet.chunkCount &&
        packet.payloadBytes <= RPG_PROFILE_CHUNK_BYTES &&
        bytes == static_cast<int>(offsetof(RpgProfileChunkPacket, payload) +
                                  packet.payloadBytes) &&
        packet.payloadBytes == std::min<uint32_t>(RPG_PROFILE_CHUNK_BYTES,
            packet.totalBytes - packet.chunkIndex * RPG_PROFILE_CHUNK_BYTES);
    const std::string world = getServerMapId().empty() ? "offline" : getServerMapId();
    const bool sharingEnabled =
        RpgProfileStore::instance().worldProfileSharingEnabled(world);
    if (!identityValid || !chunkValid || !sharingEnabled) {
        const char* reasonCode = !identityValid ? "session_identity_mismatch"
            : !chunkValid ? "invalid_profile_chunk"
                          : "world_sharing_disabled";
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "rpg.profile.sync.rejected", "player:" +
                std::to_string(packet.ownerPlayerId),
            "RPG profile upload rejected", tick,
            {{"reason_code", reasonCode},
             {"transport", static_cast<int>(event.transportKind)},
             {"identity_source", identitySource},
             {"player_id", sessionPlayer ? sessionPlayer->id : 0},
             {"owner_player_id", packet.ownerPlayerId},
             {"world", world}, {"revision", packet.profileRevision},
             {"bytes", bytes}}, __FILE__, __LINE__, __FUNCTION__);
        return;
    }

    for (auto it = gRpgProfileAssemblies.begin(); it != gRpgProfileAssemblies.end();) {
        if (now - it->second.touchedMs > 30000) it = gRpgProfileAssemblies.erase(it);
        else ++it;
    }
    const auto key = std::make_pair(packet.ownerPlayerId, packet.profileRevision);
    auto& assembly = gRpgProfileAssemblies[key];
    if (assembly.chunks.empty()) {
        if (gRpgProfileAssemblies.size() > 128) {
            gRpgProfileAssemblies.erase(key);
            return;
        }
        assembly.totalBytes = packet.totalBytes;
        assembly.chunkCount = packet.chunkCount;
        assembly.chunks.resize(packet.chunkCount);
    }
    if (assembly.totalBytes != packet.totalBytes ||
        assembly.chunkCount != packet.chunkCount) {
        gRpgProfileAssemblies.erase(key);
        return;
    }
    assembly.touchedMs = now;
    auto& chunk = assembly.chunks[packet.chunkIndex];
    if (chunk.empty()) {
        chunk.assign(packet.payload, packet.payload + packet.payloadBytes);
        assembly.receivedBytes += packet.payloadBytes;
    }
    if (assembly.receivedBytes != assembly.totalBytes) return;

    std::string text;
    text.reserve(assembly.totalBytes);
    for (const auto& part : assembly.chunks)
        text.append(reinterpret_cast<const char*>(part.data()), part.size());
    gRpgProfileAssemblies.erase(key);
    RpgProfileState profile;
    if (!parseRpgProfileJson(text, profile) ||
        profile.revision != packet.profileRevision)
        return;
    if (!RpgProfileStore::instance().storeSessionProfile(
            world, packet.ownerPlayerId, profile))
    {
        // R-PROFILE-SYNC-01: a client edit that collides with the server's
        // accepted revision used to vanish with no evidence. Report it so a
        // stale/conflicting snapshot is visible instead of silently ignored.
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "rpg.profile.sync.rejected", "player:" +
                std::to_string(packet.ownerPlayerId),
            "RPG profile upload not accepted (stale or conflicting revision)",
            tick,
            {{"reason_code", "stale_or_conflicting_revision"},
             {"player_id", packet.ownerPlayerId}, {"world", world},
             {"client_revision", packet.profileRevision},
             {"server_revision",
                 RpgProfileStore::instance().sessionProfileRevision(
                     world, packet.ownerPlayerId)}},
            __FILE__, __LINE__, __FUNCTION__);
        return;
    }

    const uint16_t chunkCount = static_cast<uint16_t>(
        (text.size() + RPG_PROFILE_CHUNK_BYTES - 1) / RPG_PROFILE_CHUNK_BYTES);
    for (auto& target : players) {
        enqueueRpgProfileForPlayer(target.first, packet.ownerPlayerId,
                                   profile, tick, now);
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network, StructuredLevel::Important,
        "rpg.profile.sync.sent", "player:" +
            std::to_string(packet.ownerPlayerId),
        "complete RPG profile revision accepted and queued for peers", tick,
        {{"player_id", packet.ownerPlayerId}, {"world", world},
         {"revision", profile.revision}, {"bytes", text.size()},
         {"chunks", chunkCount}, {"roster", players.size()}},
        __FILE__, __LINE__, __FUNCTION__);
}

std::string boundedPacketString(const char* value, size_t capacity)
{
    size_t len = 0;
    while (len < capacity && value[len] != '\0')
        ++len;
    return std::string(value, len);
}

void logJoinStage(const char* stage, const char* result, const char* reason,
                  const std::string& correlationId, uint32_t tick,
                  size_t players,
                  nlohmann::json extra = nlohmann::json::object())
{
    extra["stage"] = stage;
    extra["result"] = result;
    extra["players"] = players;
    extra["room_code"] = getServerCoordinatorCode();
    extra["map"] = getServerMapId();
    extra["mode"] = serverGamemodeState().communityMode;
    extra["server_pid"] = static_cast<unsigned long long>(GetCurrentProcessId());
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network,
        std::strcmp(result, "failed") == 0 || std::strcmp(result, "rejected") == 0
            ? StructuredLevel::Errors : StructuredLevel::Important,
        "network.join.stage", correlationId, reason, tick, extra,
        __FILE__, __LINE__, __func__);

    const bool joinStage = std::strncmp(stage, "join_", 5) == 0 ||
                           std::strcmp(stage, "token_validation") == 0 ||
                           std::strcmp(stage, "capacity_check") == 0 ||
                           std::strcmp(stage, "password_validation") == 0 ||
                           std::strcmp(stage, "player_record") == 0 ||
                           std::strcmp(stage, "join_accept_send") == 0;
    if (!joinStage)
        return;

    NetworkEvents::Context context;
    context.role = "server";
    context.transport = extra.value("transport", std::string("udp")) == "ice"
        ? "ice" : "udp";
    context.connectionId = extra.value("connection_id", 0u);
    context.playerId = extra.value("player_id", 0u);
    const char* eventName = nullptr;
    const char* next = nullptr;
    if (std::strcmp(stage, "join_request_received") == 0)
    {
        eventName = "network.server.join.received";
        next = "network.server.join.validated";
    }
    else if (std::strcmp(stage, "token_validation") == 0 &&
             std::strcmp(result, "success") == 0)
    {
        eventName = "network.server.join.validated";
        next = "network.server.join.accepted";
    }
    else if (std::strcmp(result, "rejected") == 0)
    {
        eventName = "network.server.join.rejected";
        next = "none";
    }
    if (!eventName)
        return;
    NetworkEvents::emit(
        context, eventName, stage,
        std::strcmp(result, "rejected") == 0 ? "rejected" : "ok",
        reason ? reason : "join_stage", next, tick, extra,
        __FILE__, __LINE__, __func__);
}

// Host authority belongs to the first accepted player session, not a display
// name. The same player ID is reused by reconnect, so host commands survive a
// temporary connection loss and launcher/auth name differences cannot revoke
// host access.
void assignHostFlag(ServerPlayer& player, bool existingId)
{
    const uint32_t previousHostId = serverHostPlayerId();
    if (existingId && player.isHost && serverHostPlayerId() == 0)
        setServerHostPlayerId(player.id);
    if (!existingId && serverHostPlayerId() == 0)
        setServerHostPlayerId(player.id);
    player.isHost = serverHostPlayerId() == player.id;
    if (player.isHost && !player.adminCommandsInitialized)
        player.adminCommandsEnabled = true;
    player.adminCommandsInitialized = true;
    if (previousHostId != serverHostPlayerId())
    {
        printf("%s [SERVER HOST OWNER] playerId=%u name=\"%s\" reason=first-accepted-session\n",
               serverTimestamp(), serverHostPlayerId(), player.name.c_str());
    }
}

uint16_t validClientVisualStateFlags(uint16_t flags)
{
    constexpr uint16_t kValid =
        NET_STATE_WALKING |
        NET_STATE_JUMPING |
        NET_STATE_DASHING |
        NET_STATE_DOWN_DASHING |
        NET_STATE_FREEZING |
        NET_STATE_ATTACKING |
        NET_STATE_SHIELDING |
        NET_STATE_GRABBING |
        NET_STATE_CROUCHING |
        NET_STATE_REVIVING;
    return flags & kValid;
}

const WeaponDefinition* weaponDefinitionForSlot(int slot)
{
    if (slot <= 0)
        return nullptr;
    for (const auto& kv : WeaponRegistry::instance().all())
    {
        if (kv.second.slot == slot)
            return &kv.second;
    }
    return nullptr;
}

int playerNativeSlotForEquip(const ServerPlayer& player, int slot,
                             std::string* outWeaponId = nullptr)
{
    if (slot == 0)
        return serverCommunityWeaponNativeSlot(player, slot);

    int nativeSlot = serverCommunityWeaponNativeSlot(player, slot);
    const WeaponDefinition* def = weaponDefinitionForSlot(nativeSlot);
    // Older clients may send the weapon definition's native slot instead of
    // its logical position in the role set. Accept that form only when the
    // assigned set owns the identified weapon.
    if (!def)
    {
        def = weaponDefinitionForSlot(slot);
        if (!def)
            return -1;
        nativeSlot = def->slot;
    }
    if (!serverCommunityWeaponAllowed(player, def->id))
        return -1;
    auto rt = player.weaponRuntimes.find(def->id);
    if (rt == player.weaponRuntimes.end() || !rt->second.initialized)
        return -1;
    if (outWeaponId)
        *outWeaponId = def->id;
    return nativeSlot;
}

bool applyEquipIntentFromInput(ServerPlayer& player,
                               const InputPacket& input,
                               const char* source)
{
    const bool serialChanged =
        input.equipSerial != 0 && input.equipSerial != player.lastEquipSerial;
    const bool initialUnsyncedSlot =
        input.equipSerial == 0 &&
        player.lastEquipSerial == 0 &&
        player.equippedSlot == 0 &&
        input.equippedSlot != 0;
    const bool slotChanged =
        input.equippedSlot != player.equippedSlot &&
        (serialChanged || initialUnsyncedSlot);
    if (!serialChanged && !slotChanged)
        return false;

    std::string resolvedWeaponId;
    const int resolvedNativeSlot =
        playerNativeSlotForEquip(player, input.equippedSlot, &resolvedWeaponId);
    if (resolvedNativeSlot < 0)
    {
        Debug::logThrottled(
            Debug::Category::Weapons,
            "server-equip-invalid-slot",
            0.5f,
            "[SERVER EQUIP REJECT] playerId=%u requestedSlot=%d "
            "equipSerial=%u source=%s reason=not-owned-or-unknown\n",
            player.id,
            input.equippedSlot,
            input.equipSerial,
            source);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Weapons, StructuredLevel::Important,
            "weapon.equip.rejected", std::to_string(player.id), "not-owned-or-unknown",
            0,
            nlohmann::json{{"requested_slot", input.equippedSlot},
                           {"resolved_native_slot", resolvedNativeSlot},
                           {"weapon_set", player.weaponSetId},
                           {"mode", serverGamemodeState().matchMode},
                           {"equip_serial", input.equipSerial}});
        return false;
    }

    const int oldSlot = player.equippedSlot;
    if (input.equipSerial != 0)
        player.lastEquipSerial = input.equipSerial;
    player.equippedSlot = resolvedNativeSlot;
    player.equippedWeaponId = resolvedWeaponId;
    player.weaponState = input.weaponState;
    Debug::log(
        Debug::Category::Weapons,
        "[SERVER EQUIP ACCEPT] playerId=%u oldSlot=%d newSlot=%d "
        "equipSerial=%u source=%s\n",
        player.id,
        oldSlot,
        player.equippedSlot,
        input.equipSerial,
        source);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Weapons, StructuredLevel::Important,
        "weapon.equip.accepted", std::to_string(player.id), "input",
        0,
        nlohmann::json{{"requested_slot", input.equippedSlot},
                       {"resolved_native_slot", player.equippedSlot},
                       {"weapon_id", player.equippedWeaponId},
                       {"weapon_set", player.weaponSetId},
                       {"mode", serverGamemodeState().matchMode},
                       {"equip_serial", input.equipSerial}});
    return true;
}

uint32_t movementReportFlagsFromInput(const InputPacket& input,
                                      const ServerPlayer& player)
{
    uint32_t flags = input.movementFlags;
    if (flags == 0)
    {
        if (player.onGround || player.movement.ground.onGround)
            flags |= MOVEMENT_REPORT_ON_GROUND |
                MOVEMENT_REPORT_STABLE_ON_GROUND |
                MOVEMENT_REPORT_HAS_WORLD_CONTACT;
        if (player.movement.ground.realWorldContactThisFrame)
            flags |= MOVEMENT_REPORT_REAL_WORLD_CONTACT;
        if (player.movement.jump.airJumpArmed)
            flags |= MOVEMENT_REPORT_AIR_JUMP_ARMED;
        if (player.movement.jump.airJumpLocked)
            flags |= MOVEMENT_REPORT_AIR_JUMP_LOCKED;
        if (player.movement.dash.dashAvailable || player.dashAvailable)
            flags |= MOVEMENT_REPORT_DASH_AVAILABLE;
        if (player.movement.dashMomentumProtection.active)
            flags |= MOVEMENT_REPORT_DASH_PROTECTED;
        if (player.movement.downDash.available)
            flags |= MOVEMENT_REPORT_DOWN_DASH_AVAILABLE;
        if (player.movement.freeze.active)
            flags |= MOVEMENT_REPORT_FREEZE_ACTIVE;
        if (player.movement.freeze.available)
            flags |= MOVEMENT_REPORT_FREEZE_AVAILABLE;
        if (player.movement.groundReturn.available)
            flags |= MOVEMENT_REPORT_GROUND_RETURN_AVAILABLE;
    }

    if ((input.stateFlags & NET_STATE_JUMPING) != 0)
        flags |= MOVEMENT_REPORT_JUMP_HELD;
    if ((input.stateFlags & NET_STATE_DASHING) != 0)
        flags |= MOVEMENT_REPORT_DASH_PRESSED;
    if ((input.stateFlags & NET_STATE_DOWN_DASHING) != 0)
        flags |= MOVEMENT_REPORT_DOWN_DASH_PRESSED;
    if ((input.stateFlags & NET_STATE_FREEZING) != 0)
        flags |= MOVEMENT_REPORT_FREEZE_HELD;
    if ((input.stateFlags & NET_STATE_SPRINTING) != 0)
        flags |= MOVEMENT_REPORT_SPRINT_HELD;
    return flags;
}

ClientMovementReport movementReportFromInputPacket(const InputPacket& input,
                                                   const ServerPlayer& player)
{
    ClientMovementReport report;
    report.playerId = input.header.playerId;
    report.movementSequence = input.movementSequence;
    report.clientSimulationTick = input.clientSimulationTick != 0
        ? input.clientSimulationTick
        : input.header.tick;
    report.lifecycle.spawnGeneration = input.spawnGeneration;
    report.lifecycle.transformEpoch = input.transformEpoch != 0
        ? input.transformEpoch
        : input.header.transformEpoch;
    report.moveAxes = {input.wishX, input.wishY};
    report.horizontalCameraForward = {
        input.camForwardX,
        input.camForwardY,
        input.camForwardZ};
    report.position = {input.clientPx, input.clientPy, input.clientPz};
    report.baseVelocity = {input.clientVx, input.clientVy, input.clientVz};
    report.externalImpulse = {
        input.externalImpulseX,
        input.externalImpulseY,
        input.externalImpulseZ};
    report.yaw = input.yaw;
    report.lookPitch = input.lookPitch;
    report.sizeScale = input.sizeScale;
    report.movementFlags = movementReportFlagsFromInput(input, player);
    report.clientPingMs = input.clientPingMs;
    report.dashSerial = input.dashSerial;
    report.groundJumpSerial = input.groundJumpSerial;
    report.airJumpSerial = input.airJumpSerial;
    report.downDashSerial = input.downDashSerial;
    report.freezeSerial = input.freezeSerial;
    return report;
}

void applyAcceptedInputPresentation(ServerPlayer& player,
                                    const InputPacket& input,
                                    const ClientMovementReport& report)
{
    player.input.wish = movementClampUnitOrZero(report.moveAxes);
    player.input.camForward = report.horizontalCameraForward;
    if (!movementIsFinite(player.input.camForward) ||
        glm::length(player.input.camForward) <= 0.0001f)
    {
        player.input.camForward = {1.0f, 0.0f, 0.0f};
    }
    player.input.yaw = report.yaw;
    player.input.lookPitch = report.lookPitch;
    player.input.tick = static_cast<uint32_t>(report.clientSimulationTick);
    player.input.jumpHeld =
        (report.movementFlags & MOVEMENT_REPORT_JUMP_HELD) != 0;
    player.input.dashPressed =
        (report.movementFlags & MOVEMENT_REPORT_DASH_PRESSED) != 0;
    player.input.downDashPressed =
        (report.movementFlags & MOVEMENT_REPORT_DOWN_DASH_PRESSED) != 0;
    player.input.freezeHeld =
        (report.movementFlags & MOVEMENT_REPORT_FREEZE_HELD) != 0;
    player.input.sprintHeld =
        (report.movementFlags & MOVEMENT_REPORT_SPRINT_HELD) != 0;
    player.input.flyUp =
        (report.movementFlags & MOVEMENT_REPORT_FLY_UP) != 0;
    player.input.flyDown =
        (report.movementFlags & MOVEMENT_REPORT_FLY_DOWN) != 0;
    player.input.flyFast =
        (report.movementFlags & MOVEMENT_REPORT_FLY_FAST) != 0;

    player.weaponState = input.weaponState;
    applyEquipIntentFromInput(player, input, "accepted-input");
    player.pingMs = std::clamp(input.clientPingMs, 0, 9999);
    player.sizeScale = std::max(input.sizeScale, 0.001f);
    player.input.interactHeld = (input.stateFlags & NET_STATE_INTERACTING) != 0;
    if (input.interactSerial != 0 && input.interactSerial != player.lastInteractSerial)
    {
        player.lastInteractSerial = input.interactSerial;
        // Bound one packet's contribution so a malicious burst cannot finish
        // a repeated-tap objective in a single server tick.
        player.pendingInteractTaps =
            (uint8_t)std::min<int>(4, (int)player.pendingInteractTaps + 1);
    }
    player.inputStateFlags = validClientVisualStateFlags(input.stateFlags);

    if (input.dashSerial != 0 && input.dashSerial != player.lastDashSerial)
    {
        player.lastDashSerial = input.dashSerial;
        player.input.dashPressed = true;
    }
    if (input.groundJumpSerial != 0 &&
        input.groundJumpSerial != player.lastPresentationGroundJumpSerial)
        player.lastPresentationGroundJumpSerial = input.groundJumpSerial;
    if (input.airJumpSerial != 0 &&
        input.airJumpSerial != player.lastPresentationAirJumpSerial)
        player.lastPresentationAirJumpSerial = input.airJumpSerial;
    if (input.downDashSerial != 0 &&
        input.downDashSerial != player.lastPresentationDownDashSerial)
        player.lastPresentationDownDashSerial = input.downDashSerial;
    if (input.freezeSerial != 0 &&
        input.freezeSerial != player.lastPresentationFreezeSerial)
        player.lastPresentationFreezeSerial = input.freezeSerial;
    if (input.directionChangeSerial != 0 &&
        input.directionChangeSerial != player.lastPresentationDirectionChangeSerial)
        player.lastPresentationDirectionChangeSerial = input.directionChangeSerial;
    if (input.dashSerial != 0 &&
        input.dashSerial != player.lastPresentationDashSerial)
        player.lastPresentationDashSerial = input.dashSerial;

    const bool attackPressed = input.attackPressed != 0;
    if (attackPressed && !player.input.attackPressed)
        player.attackQueued = true;
    player.input.attackPressed = attackPressed;
    const bool secondaryHeld =
        (report.movementFlags & INPUT_MOVEMENT_FLAG_SECONDARY_HELD) != 0;
    {
        ServerPlayerAux& aux = serverPlayerAux(player.id);
        aux.secondaryPressed = secondaryHeld && !aux.secondaryHeld;
        aux.secondaryHeld = secondaryHeld;
    }
}

void logMovementValidation(const ServerPlayer& player,
                           const ClientMovementReport& report,
                           const MovementValidationResult& result)
{
    if (result.decision == MovementValidationDecision::Accept)
        return;

    const MovementCorrectionClass correctionClass =
        classifyMovementCorrection(result.metrics.positionError,
                                   makeMovementValidationConfig(
                                       makeCurrentRuntimeMovementConfig()));
    if (result.decision == MovementValidationDecision::Correct) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "movement.server-position-corrected", std::to_string(player.id),
            "server corrected a client movement report",
            static_cast<uint32_t>(report.clientSimulationTick),
            nlohmann::json{
                {"actor_id", player.id},
                {"reason", movementValidationReasonName(result.reason)},
                {"reason_code", static_cast<int>(result.reason)},
                {"correction_class", movementCorrectionClassName(correctionClass)},
                {"reported_position", {report.position.x, report.position.y,
                                       report.position.z}},
                {"accepted_position", {result.acceptedState.position.x,
                                       result.acceptedState.position.y,
                                       result.acceptedState.position.z}},
                {"correction", {result.acceptedState.position.x - report.position.x,
                                result.acceptedState.position.y - report.position.y,
                                result.acceptedState.position.z - report.position.z}},
                {"position_error", result.metrics.positionError},
                {"move_axes", {report.moveAxes.x, report.moveAxes.y}},
                {"base_velocity", {report.baseVelocity.x, report.baseVelocity.y,
                                   report.baseVelocity.z}},
                {"external_impulse", {report.externalImpulse.x,
                                      report.externalImpulse.y,
                                      report.externalImpulse.z}},
                {"client_tick", report.clientSimulationTick},
                {"sequence", report.movementSequence},
                {"collision_reason", result.reason ==
                    MovementValidationReason::BlockingGeometry ? "blocking-geometry" : ""}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    Debug::logThrottled(
        Debug::Category::Networking,
        "server-movement-validation",
        0.5f,
        "[SERVER MOVEMENT VALIDATION] player=%u decision=%s reason=%s "
        "class=%s seq=%u clientTick=%llu serverEpoch=%u reportEpoch=%u "
        "serverSpawn=%u reportSpawn=%u posError=%.2f hDelta=%.2f vDelta=%.2f "
        "allowH=%.2f allowV=%.2f baseSpeed=%.2f extH=%.2f combined=%.2f\n",
        player.id,
        movementValidationDecisionName(result.decision),
        movementValidationReasonName(result.reason),
        movementCorrectionClassName(correctionClass),
        report.movementSequence,
        (unsigned long long)report.clientSimulationTick,
        (unsigned)player.transformEpoch,
        (unsigned)report.lifecycle.transformEpoch,
        player.spawnGeneration,
        report.lifecycle.spawnGeneration,
        result.metrics.positionError,
        result.metrics.horizontalDelta,
        result.metrics.verticalDelta,
        result.metrics.allowedHorizontalDelta,
        result.metrics.allowedVerticalDelta,
        result.metrics.horizontalBaseSpeed,
        result.metrics.horizontalExternalImpulse,
        result.metrics.combinedSpeed);
}

} // namespace

// Public owner for the bounded profile outbox. The queue itself is private to
// this translation unit, so callers (the shop transaction) go through here.
void queueRpgProfileRevisionToPlayer(uint32_t targetPlayerId,
                                     uint32_t ownerPlayerId,
                                     const RpgProfileState& profile,
                                     uint32_t tick, uint64_t now)
{
    enqueueRpgProfileForPlayer(targetPlayerId, ownerPlayerId, profile, tick, now);
}

void tickRpgProfileSyncOutbox(
    SOCKET sock, std::unordered_map<uint32_t, ServerPlayer>& players,
    uint64_t& totalPacketsOut, uint32_t tick)
{
    const uint64_t now = nowMs();
    for (auto outboxIt = gRpgProfileOutbox.begin();
         outboxIt != gRpgProfileOutbox.end();) {
        auto playerIt = players.find(outboxIt->first);
        if (playerIt == players.end()) {
            outboxIt = gRpgProfileOutbox.erase(outboxIt);
            continue;
        }
        auto& outbox = outboxIt->second;
        while (!outbox.empty() && now - outbox.front().queuedMs > 60000) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Errors,
                "rpg.profile.queue.pressure", "player:" +
                    std::to_string(outboxIt->first),
                "profile fragment expired before reliable delivery", tick,
                {{"player_id", outboxIt->first},
                 {"owner_player_id", outbox.front().packet.ownerPlayerId},
                 {"revision", outbox.front().packet.profileRevision},
                 {"chunk_index", outbox.front().packet.chunkIndex},
                 {"queue_depth", outbox.size()}, {"age_ms", now - outbox.front().queuedMs}},
                __FILE__, __LINE__, __FUNCTION__);
            outbox.pop_front();
        }
        if (outbox.empty()) {
            outboxIt = gRpgProfileOutbox.erase(outboxIt);
            continue;
        }
        ServerPlayer& player = playerIt->second;
        size_t sent = 0;
        while (!outbox.empty() && sent < 4 &&
               player.pendingReliableEvents.size() < 192) {
            auto& pending = outbox.front();
            pending.packet.header.tick = tick;
            pending.packet.eventId = nextReliableGameplayEventId();
            const auto queued = queueReliableGameplayEventToPlayer(
                sock, player, &pending.packet, pending.wireBytes,
                pending.packet.eventId,
                reliableGameplayEventSessionForPlayer(player), totalPacketsOut);
            if (queued != ReliableGameplayEventQueueResult::Queued)
                break;
            outbox.pop_front();
            ++sent;
        }
        if (outbox.empty()) outboxIt = gRpgProfileOutbox.erase(outboxIt);
        else ++outboxIt;
    }
}

void serverLogPlayerSessionRemoval(const ServerPlayer& player,
                                  const char* reason,
                                  uint64_t removalTimeMs,
                                  uint32_t tick,
                                  size_t playersBefore)
{
    LuauSession::serverOnPlayerDisconnected(player.id, tick);
    const uint64_t silentMs = removalTimeMs >= player.lastHeardMs
        ? removalTimeMs - player.lastHeardMs : 0;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network, StructuredLevel::Important,
        "network.server.player.removed", std::to_string(player.id),
        reason ? reason : "unspecified", tick,
        nlohmann::json{{"player_id", player.id},
                       {"removal_reason", reason ? reason : "unspecified"},
                       {"last_heard_ms", player.lastHeardMs},
                       {"silent_ms", silentMs},
                       {"connection_stale", player.connectionStale},
                       {"disconnect_notice_sent", player.connectionStateNotified},
                       {"reconnect_token_retained", !player.reconnectToken.empty()},
                       {"players_before", playersBefore},
                       {"players_after", playersBefore > 0 ? playersBefore - 1 : 0},
                       {"server_pid", GetCurrentProcessId()}},
        __FILE__, __LINE__, __FUNCTION__);
}

// ── Resident session identity ────────────────────────────────────────
// The live map id, coordinator code/token, and password state have one owner:
// the resident host. The EXE calls it directly; game.dll goes through
// CAP_SESSION_IDENTITY so both sides read the same values.

void setServerCoordinatorState(const std::string& code, const std::string& joinToken)
{
#if defined(MIMITA_GAME_DLL)
    mimita::game::setSessionText(
        mimita::host::SessionTextField::CoordinatorCode, code);
    mimita::game::setSessionText(
        mimita::host::SessionTextField::CoordinatorJoinToken, joinToken);
#else
    mimita::host::setSessionCoordinatorCode(code);
    mimita::host::setSessionCoordinatorJoinToken(joinToken);
#endif
}

const std::string& getServerCoordinatorCode()
{
    // TODO-DELETE(fallback): the #else host branches are removed with the
    // resident server fallback. The DLL always uses CAP_SESSION_IDENTITY.
#if defined(MIMITA_GAME_DLL)
    thread_local std::string cached;
    cached = mimita::game::getSessionText(
        mimita::host::SessionTextField::CoordinatorCode);
    return cached;
#else
    return mimita::host::sessionCoordinatorCode();
#endif
}

const std::string& getServerCoordinatorJoinToken()
{
#if defined(MIMITA_GAME_DLL)
    thread_local std::string cached;
    cached = mimita::game::getSessionText(
        mimita::host::SessionTextField::CoordinatorJoinToken);
    return cached;
#else
    return mimita::host::sessionCoordinatorJoinToken();
#endif
}

void setServerMapId(const std::string& mapId)
{
#if defined(MIMITA_GAME_DLL)
    mimita::game::setSessionText(mimita::host::SessionTextField::MapId, mapId);
#else
    mimita::host::setSessionMapId(mapId);
#endif
}

const std::string& getServerMapId()
{
#if defined(MIMITA_GAME_DLL)
    thread_local std::string cached;
    cached = mimita::game::getSessionText(
        mimita::host::SessionTextField::MapId);
    return cached;
#else
    return mimita::host::sessionMapId();
#endif
}

void setServerPasswordState(bool protectedFlag, const std::string& password)
{
#if defined(MIMITA_GAME_DLL)
    mimita::game::setSessionPassword(protectedFlag, password);
#else
    mimita::host::setSessionPasswordState(protectedFlag, password);
#endif
}

void setServerMatchMode(const std::string& mode)
{
#if defined(MIMITA_GAME_DLL)
    mimita::game::setSessionText(
        mimita::host::SessionTextField::MatchMode, mode);
#else
    mimita::host::setSessionMatchMode(mode);
#endif
}

const std::string& getServerMatchMode()
{
#if defined(MIMITA_GAME_DLL)
    thread_local std::string cached;
    cached = mimita::game::getSessionText(
        mimita::host::SessionTextField::MatchMode);
    return cached;
#else
    return mimita::host::sessionMatchMode();
#endif
}

void setServerCommunityMode(const std::string& mode)
{
#if defined(MIMITA_GAME_DLL)
    mimita::game::setSessionText(
        mimita::host::SessionTextField::CommunityMode, mode);
#else
    mimita::host::setSessionCommunityMode(mode);
#endif
}

const std::string& getServerCommunityMode()
{
#if defined(MIMITA_GAME_DLL)
    thread_local std::string cached;
    cached = mimita::game::getSessionText(
        mimita::host::SessionTextField::CommunityMode);
    return cached;
#else
    return mimita::host::sessionCommunityMode();
#endif
}

static bool serverPasswordProtected()
{
#if defined(MIMITA_GAME_DLL)
    return mimita::game::getSessionFlag(
               mimita::host::SessionFlagField::PasswordProtected) != 0;
#else
    return mimita::host::sessionPasswordProtected();
#endif
}

static bool serverPasswordMatches(const std::string& supplied)
{
#if defined(MIMITA_GAME_DLL)
    return mimita::game::sessionPasswordMatches(supplied.c_str());
#else
    return mimita::host::sessionPasswordMatches(supplied.c_str());
#endif
}

const char* transportKindName(TransportKind kind)
{
    switch (kind)
    {
    case TransportKind::Udp: return "udp";
    case TransportKind::Ice: return "ice";
    case TransportKind::Relay: return "relay";
    }
    return "unknown";
}

TransportConnectionId makeUdpConnectionId(const sockaddr_in& endpoint)
{
    const uint64_t ip = static_cast<uint64_t>(ntohl(endpoint.sin_addr.s_addr));
    const uint64_t port = static_cast<uint64_t>(ntohs(endpoint.sin_port));
    return {TransportKind::Udp, (ip << 16) | port};
}

TransportConnectionId allocateIceConnectionId()
{
    static std::atomic<uint64_t> sNextIceConnectionId{1};
    return {TransportKind::Ice, sNextIceConnectionId.fetch_add(1)};
}

sockaddr_in legacyEndpointForTransportConnection(TransportConnectionId id)
{
    sockaddr_in endpoint{};
    endpoint.sin_family = AF_INET;
    if (id.kind == TransportKind::Udp)
        return endpoint;

    const uint32_t low = static_cast<uint32_t>(id.value & 0x00ffffffu);
    endpoint.sin_addr.s_addr = htonl(0x0a000000u | low);
    endpoint.sin_port = htons(static_cast<uint16_t>(1 + (id.value & 0x7fffu)));
    return endpoint;
}

bool sameAddress(const sockaddr_in& a, const sockaddr_in& b)
{
    return a.sin_addr.s_addr == b.sin_addr.s_addr && a.sin_port == b.sin_port;
}

bool playerOwnsConnectionSource(const ServerPlayer& player,
                                const sockaddr_in* endpoint,
                                const TransportConnectionId* connectionId)
{
    if (connectionId && player.hasConnectionId)
        return player.connectionId == *connectionId;
    return endpoint == nullptr || sameAddress(player.addr, *endpoint);
}

static bool sendToSourceOrPlayer(SOCKET sock,
                                 const sockaddr_in& from,
                                 const ServerPlayer* player,
                                 ServerTransportHandle* transport,
                                 const void* data,
                                 size_t size)
{
    if (player)
        return serverSendToPlayer(sock, *player, data, size);
    if (transport && *transport != kNoServerTransport)
    {
        const std::uint32_t typeId =
            (data && size >= sizeof(PacketHeader))
                ? static_cast<std::uint32_t>(
                      reinterpret_cast<const PacketHeader*>(data)->type)
                : 0u;
        return mimita::game::sendToSession(*transport, typeId, data, size);
    }
    return serverSendToEndpoint(sock, from, data, size);
}

static void bindPlayerConnection(ServerPlayer& player,
                                 const sockaddr_in& from,
                                 const TransportConnectionId* connectionId,
                                 ServerTransportHandle* claimedTransport)
{
    player.addr = from;
    if (connectionId)
    {
        player.connectionId = *connectionId;
        player.hasConnectionId = true;
    }
    else
    {
        player.connectionId = makeUdpConnectionId(from);
        player.hasConnectionId = true;
    }

    if (claimedTransport && *claimedTransport != kNoServerTransport)
    {
        if (player.transportHandle != kNoServerTransport)
            mimita::game::closeSession(player.transportHandle);
        player.transportHandle = *claimedTransport;
        *claimedTransport = kNoServerTransport;
    }
}

static bool isKnownPacketType(uint8_t type)
{
    // R-PACKET-GATE-01: one owner. The generated registry is built from the
    // packet schema plus the actual server dispatch branches, so a routed
    // packet cannot be silently dropped by a second hand-maintained list.
    // Regression: PACKET_SHOP_REQUEST (87) was routed but omitted here.
    // Built once; the per-packet check stays O(1) in the inbound path.
    static const std::array<bool, 256> inbound = [] {
        std::array<bool, 256> bits{};
        for (const auto& entry : mimita::host::packet_registry::kEntries)
            if (entry.serverInbound && entry.id < bits.size())
                bits[entry.id] = true;
        return bits;
    }();
    return inbound[type];
}

static void countPacketType(ServerPacketStats& stats, uint8_t type)
{
    if (type == PACKET_HELLO)
        ++stats.helloPackets;
    else if (type == PACKET_JOIN_REQUEST)
        ++stats.joinPackets;
    else if (type == PACKET_RECONNECT_REQUEST)
        ++stats.reconnectPackets;
    else if (type == PACKET_INPUT)
        ++stats.inputPackets;
}

bool serverRayTriangle(const glm::vec3& origin, const glm::vec3& direction,
                       const glm::vec3& a, const glm::vec3& b, const glm::vec3& c,
                       float& outDist)
{
    glm::vec3 e1 = b - a;
    glm::vec3 e2 = c - a;
    glm::vec3 p = glm::cross(direction, e2);
    float det = glm::dot(e1, p);
    if (std::fabs(det) < 0.000001f) return false;
    float inv = 1.0f / det;
    glm::vec3 t = origin - a;
    float u = glm::dot(t, p) * inv;
    if (u < 0.0f || u > 1.0f) return false;
    glm::vec3 q = glm::cross(t, e1);
    float v = glm::dot(direction, q) * inv;
    if (v < 0.0f || u + v > 1.0f) return false;
    outDist = glm::dot(e2, q) * inv;
    return outDist > 0.0f;
}

bool serverRaycastWorld(const glm::vec3& origin, const glm::vec3& direction,
                         float maxDist, const HeadlessWorld& world,
                         glm::vec3& outHitPos, glm::vec3& outNormal,
                         uint32_t* outPhysicalEntityId,
                         uint32_t* outWorldSolidId)
{
    if (outPhysicalEntityId)
        *outPhysicalEntityId = 0;
    if (outWorldSolidId)
        *outWorldSolidId = 0;
    if (glm::dot(direction, direction) < 0.000001f)
    {
        outHitPos = origin;
        outNormal = glm::vec3(0.0f);
        return false;
    }

    const float cs = world.collisionChunkSize;
    if (world.collisionChunks.empty() || cs <= 0.001f || world.triangles.empty())
    {
        float closest = maxDist;
        bool hit = false;
        int bestWorldTriangle = -1;
        for (size_t i = 0; i < world.triangles.size(); ++i)
        {
            if (i < world.solidIds.size() && world.solidIds[i] == kRemovedCollisionSolidId)
                continue;
            const CollisionTriangle& tri = world.triangles[i];
            float d;
            if (serverRayTriangle(origin, direction, tri.a, tri.b, tri.c, d) && d < closest)
            {
                closest = d;
                outNormal = tri.normal;
                hit = true;
                bestWorldTriangle = (int)i;
                if (outPhysicalEntityId) *outPhysicalEntityId = 0;
            }
        }
        for (const auto& active : world.activeDestructibleNodes)
        {
            const PhysicalEntity* entity =
                PhysicalEntitySystem::instance().find(active.second);
            if (!entity) continue;
            const EntitySurfaceCacheView surface = cachedEntitySurface(*entity);
            if (!surface.meshCache || !surface.tree) continue;
            static thread_local std::vector<int> candidates;
            candidates.clear();
            surface.tree->query(AABB{glm::min(origin, origin + direction * closest),
                                     glm::max(origin, origin + direction * closest)},
                                candidates);
            for (int index : candidates)
            {
                const CollisionTriangle& tri = surface.meshCache->triangles[index];
                float d;
                if (serverRayTriangle(origin, direction, tri.a, tri.b, tri.c, d) &&
                    d < closest)
                {
                    closest = d;
                    outNormal = tri.normal;
                    hit = true;
                    bestWorldTriangle = -1;
                    if (outPhysicalEntityId) *outPhysicalEntityId = entity->id;
                }
            }
        }
        if (hit) outHitPos = origin + direction * closest;
        if (outWorldSolidId && bestWorldTriangle >= 0)
            *outWorldSolidId =
                serverWorldSolidIdAtTriangle(world, (size_t)bestWorldTriangle);
        return hit;
    }

    AABB rayAABB{
        glm::min(origin, origin + direction * maxDist),
        glm::max(origin, origin + direction * maxDist)
    };

    glm::ivec3 cStart = collisionChunkCoord(origin, cs);
    glm::ivec3 cEnd = collisionChunkCoord(origin + direction * maxDist, cs);
    auto clampC = [](int v) -> int { return glm::clamp(v, -10000, 10000); };
    cStart = glm::ivec3(clampC(cStart.x), clampC(cStart.y), clampC(cStart.z));
    cEnd = glm::ivec3(clampC(cEnd.x), clampC(cEnd.y), clampC(cEnd.z));

    glm::ivec3 step(
        direction.x > 0 ? 1 : (direction.x < 0 ? -1 : 0),
        direction.y > 0 ? 1 : (direction.y < 0 ? -1 : 0),
        direction.z > 0 ? 1 : (direction.z < 0 ? -1 : 0)
    );
    glm::vec3 tDelta(
        (direction.x != 0.0f) ? std::fabs(cs / direction.x) : 1e30f,
        (direction.y != 0.0f) ? std::fabs(cs / direction.y) : 1e30f,
        (direction.z != 0.0f) ? std::fabs(cs / direction.z) : 1e30f
    );
    glm::ivec3 cell = cStart;
    auto cellBoundary = [&](int axis) -> float {
        float boundary = (float)cell[axis] * cs;
        if (step[axis] > 0) boundary += cs;
        return (boundary - origin[axis]) / direction[axis];
    };
    glm::vec3 tMax(
        (step.x != 0) ? cellBoundary(0) : 1e30f,
        (step.y != 0) ? cellBoundary(1) : 1e30f,
        (step.z != 0) ? cellBoundary(2) : 1e30f
    );

    thread_local std::vector<uint32_t> s_triGen;
    thread_local uint32_t s_gen = 0;
    s_gen++;
    if (s_gen == 0) { s_triGen.assign(1, 0); s_gen = 1; }

    float closest = maxDist;
    glm::vec3 bestN(0.0f);
    bool hit = false;
    int bestWorldTriangle = -1;

    while (true)
    {
        auto it = world.collisionChunks.find(cell);
        if (it != world.collisionChunks.end())
        {
            const glm::vec3 chunkMin((float)cell.x * cs, (float)cell.y * cs, (float)cell.z * cs);
            AABB cellAABB{chunkMin, chunkMin + glm::vec3(cs)};
            AABB overlap{glm::max(rayAABB.min, cellAABB.min), glm::min(rayAABB.max, cellAABB.max)};

            auto subIt = world.collisionSubGrids.find(cell);
            if (subIt != world.collisionSubGrids.end() && subIt->second.subSize > 0.001f)
            {
                const HeadlessSubGrid& sub = subIt->second;
                const int subdiv = std::max(1, (int)std::floor(cs / sub.subSize + 0.5f));
                if (overlap.min.x <= overlap.max.x && overlap.min.y <= overlap.max.y && overlap.min.z <= overlap.max.z)
                {
                    glm::ivec3 s0((int)std::floor((overlap.min.x - chunkMin.x) / sub.subSize),
                                  (int)std::floor((overlap.min.y - chunkMin.y) / sub.subSize),
                                  (int)std::floor((overlap.min.z - chunkMin.z) / sub.subSize));
                    glm::ivec3 s1((int)std::floor((overlap.max.x - chunkMin.x) / sub.subSize),
                                  (int)std::floor((overlap.max.y - chunkMin.y) / sub.subSize),
                                  (int)std::floor((overlap.max.z - chunkMin.z) / sub.subSize));
                    s0 = glm::clamp(s0, glm::ivec3(0), glm::ivec3(subdiv - 1));
                    s1 = glm::clamp(s1, glm::ivec3(0), glm::ivec3(subdiv - 1));
                    for (int sx = s0.x; sx <= s1.x; ++sx)
                    for (int sy = s0.y; sy <= s1.y; ++sy)
                    for (int sz = s0.z; sz <= s1.z; ++sz)
                    {
                        auto scIt = sub.cells.find(glm::ivec3(sx, sy, sz));
                        if (scIt == sub.cells.end()) continue;
                        for (int triIdx : scIt->second)
                        {
                            if (triIdx < 0 || triIdx >= (int)world.triangles.size()) continue;
                            if ((size_t)triIdx < world.solidIds.size() && world.solidIds[(size_t)triIdx] == kRemovedCollisionSolidId) continue;
                            if (s_triGen.size() <= (size_t)triIdx)
                                s_triGen.resize((size_t)triIdx + 1, 0);
                            if (s_triGen[triIdx] == s_gen) continue;
                            s_triGen[triIdx] = s_gen;
                            float d;
                            if (serverRayTriangle(origin, direction,
                                world.triangles[triIdx].a, world.triangles[triIdx].b,
                                world.triangles[triIdx].c, d) && d < closest)
                            {
                                closest = d;
                                bestN = world.triangles[triIdx].normal;
                                hit = true;
                                bestWorldTriangle = triIdx;
                        if (outPhysicalEntityId) *outPhysicalEntityId = 0;
                            }
                        }
                    }
                }
            }
            else
            {
                for (int triIdx : it->second)
                {
                    if (triIdx < 0 || triIdx >= (int)world.triangles.size()) continue;
                    if ((size_t)triIdx < world.solidIds.size() && world.solidIds[(size_t)triIdx] == kRemovedCollisionSolidId) continue;
                    if (s_triGen.size() <= (size_t)triIdx)
                        s_triGen.resize((size_t)triIdx + 1, 0);
                    if (s_triGen[triIdx] == s_gen) continue;
                    s_triGen[triIdx] = s_gen;
                    float d;
                    if (serverRayTriangle(origin, direction,
                        world.triangles[triIdx].a, world.triangles[triIdx].b,
                        world.triangles[triIdx].c, d) && d < closest)
                    {
                        closest = d;
                        bestN = world.triangles[triIdx].normal;
                        hit = true;
                        bestWorldTriangle = triIdx;
                        if (outPhysicalEntityId) *outPhysicalEntityId = 0;
                    }
                }
            }
        }

        if (tMax.x < tMax.y) {
            if (tMax.x < tMax.z) {
                if (tMax.x > closest) break;
                cell.x += step.x; tMax.x += tDelta.x;
            } else {
                if (tMax.z > closest) break;
                cell.z += step.z; tMax.z += tDelta.z;
            }
        } else {
            if (tMax.y < tMax.z) {
                if (tMax.y > closest) break;
                cell.y += step.y; tMax.y += tDelta.y;
            } else {
                if (tMax.z > closest) break;
                cell.z += step.z; tMax.z += tDelta.z;
            }
        }
        if (std::abs(cell.x) > 10000 || std::abs(cell.y) > 10000 || std::abs(cell.z) > 10000)
            break;
    }

    for (int triIdx : world.collisionLargeTriangles)
    {
        if (triIdx < 0 || triIdx >= (int)world.triangles.size()) continue;
        if ((size_t)triIdx < world.solidIds.size() && world.solidIds[(size_t)triIdx] == kRemovedCollisionSolidId) continue;
        if (s_triGen.size() <= (size_t)triIdx)
            s_triGen.resize((size_t)triIdx + 1, 0);
        if (s_triGen[triIdx] == s_gen) continue;
        s_triGen[triIdx] = s_gen;
        float d;
        if (serverRayTriangle(origin, direction,
            world.triangles[triIdx].a, world.triangles[triIdx].b,
            world.triangles[triIdx].c, d) && d >= 0.0f && d < closest)
        {
            closest = d;
            bestN = world.triangles[triIdx].normal;
            hit = true;
            bestWorldTriangle = triIdx;
                        if (outPhysicalEntityId) *outPhysicalEntityId = 0;
        }
    }

    for (const auto& active : world.activeDestructibleNodes)
    {
        const PhysicalEntity* entity =
            PhysicalEntitySystem::instance().find(active.second);
        if (!entity) continue;
        const EntitySurfaceCacheView surface = cachedEntitySurface(*entity);
        if (!surface.meshCache || !surface.tree) continue;
        static thread_local std::vector<int> candidates;
        candidates.clear();
        surface.tree->query(AABB{glm::min(origin, origin + direction * closest),
                                 glm::max(origin, origin + direction * closest)},
                            candidates);
        for (int index : candidates)
        {
            const CollisionTriangle& tri = surface.meshCache->triangles[index];
            float d;
            if (serverRayTriangle(origin, direction, tri.a, tri.b, tri.c, d) &&
                d < closest)
            {
                closest = d;
                bestN = tri.normal;
                hit = true;
                bestWorldTriangle = -1;
                if (outPhysicalEntityId) *outPhysicalEntityId = entity->id;
            }
        }
    }
    if (hit) outHitPos = origin + direction * closest;
    if (outWorldSolidId && bestWorldTriangle >= 0)
        *outWorldSolidId =
            serverWorldSolidIdAtTriangle(world, (size_t)bestWorldTriangle);
    outNormal = bestN;
    return hit;
}

// Swept-sphere world trace (thick beam): same contract as serverRaycastWorld but
// the ray is a sphere of `radius`, so a thick beam is blocked by walls the same
// way the client's swept-sphere beam is. `hitDist`/`outNormal` are the first
// contact along the sphere centerline.
bool serverSweptSphereWorld(const glm::vec3& origin, const glm::vec3& direction,
                            float maxDist, float radius, const HeadlessWorld& world,
                            float& outHitDist, glm::vec3& outNormal)
{
    const float cs = world.collisionChunkSize;
    if (world.collisionChunks.empty() || cs <= 0.001f || world.triangles.empty())
    {
        float closest = maxDist;
        glm::vec3 bestN(0.0f);
        bool hit = false;
        for (const CollisionTriangle& tri : world.triangles)
        {
            float d = 0.0f;
            glm::vec3 n(0.0f);
            glm::vec3 p(0.0f);
            if (sweptSphereTriangle(origin, direction, radius, tri, maxDist, d, n, p) && d < closest)
            {
                closest = d;
                bestN = n;
                hit = true;
            }
        }
        if (hit) outNormal = bestN;
        outHitDist = closest;
        return hit;
    }

    AABB rayAABB{
        glm::min(origin, origin + direction * maxDist),
        glm::max(origin, origin + direction * maxDist)
    };
    rayAABB.min -= glm::vec3(radius);
    rayAABB.max += glm::vec3(radius);

    glm::ivec3 cStart = collisionChunkCoord(rayAABB.min, cs);
    glm::ivec3 cEnd = collisionChunkCoord(rayAABB.max, cs);
    auto clampC = [](int v) -> int { return glm::clamp(v, -10000, 10000); };
    cStart = glm::ivec3(clampC(cStart.x), clampC(cStart.y), clampC(cStart.z));
    cEnd = glm::ivec3(clampC(cEnd.x), clampC(cEnd.y), clampC(cEnd.z));

    thread_local std::vector<uint32_t> s_triGen;
    thread_local uint32_t s_gen = 0;
    s_gen++;
    if (s_gen == 0) { s_triGen.assign(1, 0); s_gen = 1; }

    float closest = maxDist;
    glm::vec3 bestN(0.0f);
    bool hit = false;

    for (int x = cStart.x; x <= cEnd.x; ++x)
    for (int y = cStart.y; y <= cEnd.y; ++y)
    for (int z = cStart.z; z <= cEnd.z; ++z)
    {
        glm::ivec3 cell(x, y, z);
        auto it = world.collisionChunks.find(cell);
        if (it == world.collisionChunks.end()) continue;

        const glm::vec3 chunkMin((float)x * cs, (float)y * cs, (float)z * cs);
        AABB cellAABB{chunkMin, chunkMin + glm::vec3(cs)};
        AABB overlap{glm::max(rayAABB.min, cellAABB.min), glm::min(rayAABB.max, cellAABB.max)};

        auto subIt = world.collisionSubGrids.find(cell);
        if (subIt != world.collisionSubGrids.end() && subIt->second.subSize > 0.001f)
        {
            const HeadlessSubGrid& sub = subIt->second;
            const int subdiv = std::max(1, (int)std::floor(cs / sub.subSize + 0.5f));
            if (overlap.min.x <= overlap.max.x && overlap.min.y <= overlap.max.y && overlap.min.z <= overlap.max.z)
            {
                glm::ivec3 s0((int)std::floor((overlap.min.x - chunkMin.x) / sub.subSize),
                              (int)std::floor((overlap.min.y - chunkMin.y) / sub.subSize),
                              (int)std::floor((overlap.min.z - chunkMin.z) / sub.subSize));
                glm::ivec3 s1((int)std::floor((overlap.max.x - chunkMin.x) / sub.subSize),
                              (int)std::floor((overlap.max.y - chunkMin.y) / sub.subSize),
                              (int)std::floor((overlap.max.z - chunkMin.z) / sub.subSize));
                s0 = glm::clamp(s0, glm::ivec3(0), glm::ivec3(subdiv - 1));
                s1 = glm::clamp(s1, glm::ivec3(0), glm::ivec3(subdiv - 1));
                for (int sx = s0.x; sx <= s1.x; ++sx)
                for (int sy = s0.y; sy <= s1.y; ++sy)
                for (int sz = s0.z; sz <= s1.z; ++sz)
                {
                    auto scIt = sub.cells.find(glm::ivec3(sx, sy, sz));
                    if (scIt == sub.cells.end()) continue;
                    for (int triIdx : scIt->second)
                    {
                        if (triIdx < 0 || triIdx >= (int)world.triangles.size()) continue;
                        if ((size_t)triIdx < world.solidIds.size() && world.solidIds[(size_t)triIdx] == kRemovedCollisionSolidId) continue;
                        if (s_triGen.size() <= (size_t)triIdx)
                            s_triGen.resize((size_t)triIdx + 1, 0);
                        if (s_triGen[triIdx] == s_gen) continue;
                        s_triGen[triIdx] = s_gen;
                        float d = 0.0f;
                        glm::vec3 n(0.0f);
                        glm::vec3 p(0.0f);
                        if (sweptSphereTriangle(origin, direction, radius,
                            world.triangles[triIdx], maxDist, d, n, p) && d < closest)
                        {
                            closest = d;
                            bestN = n;
                            hit = true;
                        }
                    }
                }
            }
        }
        else
        {
            for (int triIdx : it->second)
            {
                if (triIdx < 0 || triIdx >= (int)world.triangles.size()) continue;
                if ((size_t)triIdx < world.solidIds.size() && world.solidIds[(size_t)triIdx] == kRemovedCollisionSolidId) continue;
                if (s_triGen.size() <= (size_t)triIdx)
                    s_triGen.resize((size_t)triIdx + 1, 0);
                if (s_triGen[triIdx] == s_gen) continue;
                s_triGen[triIdx] = s_gen;
                float d = 0.0f;
                glm::vec3 n(0.0f);
                glm::vec3 p(0.0f);
                if (sweptSphereTriangle(origin, direction, radius,
                    world.triangles[triIdx], maxDist, d, n, p) && d < closest)
                {
                    closest = d;
                    bestN = n;
                    hit = true;
                }
            }
        }
    }

    for (int triIdx : world.collisionLargeTriangles)
    {
        if (triIdx < 0 || triIdx >= (int)world.triangles.size()) continue;
        if ((size_t)triIdx < world.solidIds.size() && world.solidIds[(size_t)triIdx] == kRemovedCollisionSolidId) continue;
        if (s_triGen.size() <= (size_t)triIdx)
            s_triGen.resize((size_t)triIdx + 1, 0);
        if (s_triGen[triIdx] == s_gen) continue;
        s_triGen[triIdx] = s_gen;
        float d = 0.0f;
        glm::vec3 n(0.0f);
        glm::vec3 p(0.0f);
        if (sweptSphereTriangle(origin, direction, radius,
            world.triangles[triIdx], maxDist, d, n, p) && d < closest)
        {
            closest = d;
            bestN = n;
            hit = true;
        }
    }

    if (hit) outNormal = bestN;
    outHitDist = closest;
    return hit;
}

void logSnapshotEntity(const SnapshotEntity& entity)
{
    printf("  entityId=%u type=%s ownerClientId=%u position=(%.2f,%.2f,%.2f) "
           "rotation=%.2f health=%d\n",
           entity.networkEntityId,
           entity.entityType == ENTITY_PLAYER ? "Player" : "NPC",
           entity.ownerClientId,
           entity.px, entity.py, entity.pz,
           entity.yaw, entity.health);
}

void handleHello(SOCKET sock, const sockaddr_in& from, const char* buffer, int bytes,
                 std::unordered_map<uint32_t, ServerPlayer>& players,
                 uint32_t& nextPlayerId, uint32_t tick, uint64_t& totalPacketsOut,
                 const HeadlessWorld* world,
                 const TransportConnectionId* connectionId,
                 ServerTransportHandle* claimedTransport)
{
    if (bytes < (int)sizeof(HelloPacket))
        return;
    uint32_t existingId = 0;
    for (const auto& kv : players)
        if (playerOwnsConnectionSource(kv.second, &from, connectionId))
            existingId = kv.first;

    uint32_t id = existingId ? existingId : nextPlayerId++;
    ServerPlayer& p = players[id];
    p.id = id;
    bindPlayerConnection(p, from, connectionId, claimedTransport);
    p.lastHeardMs = nowMs();
    p.lastShotSerial = 0;
    p.lastProjectileFireSerial = 0;
    p.projectileFireCooldown = 0.0f;
    const char* rawName = reinterpret_cast<const HelloPacket*>(buffer)->name;
    p.name = uniquePlayerName(players, rawName, id);
    p.avatarName = boundedPacketString(
        reinterpret_cast<const HelloPacket*>(buffer)->avatarName, 16);

    assignHostFlag(p, existingId != 0);
    LuauSession::serverOnPlayerJoined(p.id, p.name, p.isHost,
                                      serverPasswordProtected(), tick);

    if (!existingId)
    {
        const char* runtimeRunId = std::getenv("MIMITA_RUN_ID");
        const char* runtimeBuildId = std::getenv("MIMITA_BUILD_ID");
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "network.server.client-hello-accepted", std::to_string(id),
            "accepted a new client hello; preparing authoritative welcome", tick,
            {{"player_id", id}, {"player_name", p.name},
             {"map", getServerMapId()},
             {"run_id", runtimeRunId ? runtimeRunId : ""},
             {"build_id", runtimeBuildId ? runtimeBuildId : ""}},
            __FILE__, __LINE__, __func__);
        // One authoritative safe-spawn policy for every entry path; it derives
        // a validated position when the map has no authored spawn points.
        glm::vec3 spawnPos;
        float spawnYaw = 0.0f;
        size_t idx = 0;
        if (serverPickSafeSpawn(world, id, spawnPos, spawnYaw, &idx))
        {
            printf("%s [SERVER PLAYER SPAWN] reason=initial_join id=%u name=\"%s\" "
                   "spawnpoint=%zu position=(%.2f,%.2f,%.2f) yaw=%.1f\n",
                   serverTimestamp(), id, p.name.c_str(), idx,
                   spawnPos.x, spawnPos.y, spawnPos.z, glm::degrees(spawnYaw));
            beginAuthoritativeTransform(p, spawnPos, glm::vec3(0.0f), spawnYaw, "initial_join");
        }
        else
        {
            // Refuse visibly; do not place the actor at an unvalidated position.
            printf("%s [SERVER PLAYER SPAWN REFUSED] reason=initial_join id=%u "
                   "name=\"%s\" cause=no-safe-spawn\n",
                   serverTimestamp(), id, p.name.c_str());
        }
        // resetPlayerForSpawn and inventory setup happen in completeAuthoritativeSpawn
        // when the client sends ClientMapReady and spawned becomes true.
        // Wait for ClientMapReady before including in snapshots.
        // The client must load the required map first.
        p.spawned = false;
    }

    p.reconnectToken = generateReconnectToken();
    WelcomePacket welcome{};
    welcome.header.type = PACKET_WELCOME;
    welcome.header.tick = tick;
    welcome.header.playerId = id;
    welcome.header.transformEpoch = p.transformEpoch;
    welcome.assignedPlayerId = id;
    welcome.reliableEventSessionId = reliableGameplayEventSessionForPlayer(p);
    welcome.tickRate = SERVER_TICK_RATE;
    copyName(welcome.approvedName, p.name);
    std::memset(welcome.reconnectToken, 0, sizeof(welcome.reconnectToken));
    std::strncpy(welcome.reconnectToken, p.reconnectToken.c_str(), sizeof(welcome.reconnectToken) - 1);
    std::memset(welcome.mapId, 0, sizeof(welcome.mapId));
    std::strncpy(welcome.mapId, getServerMapId().c_str(), sizeof(welcome.mapId) - 1);
    const char* runtimeRunId = std::getenv("MIMITA_RUN_ID");
    const char* runtimeBuildId = std::getenv("MIMITA_BUILD_ID");
    if (runtimeRunId)
        std::strncpy(welcome.runtimeRunId, runtimeRunId, sizeof(welcome.runtimeRunId) - 1);
    if (runtimeBuildId)
        std::strncpy(welcome.runtimeBuildId, runtimeBuildId, sizeof(welcome.runtimeBuildId) - 1);
    const bool welcomeSent = sendToSourceOrPlayer(
        sock, from, &p, nullptr, &welcome, sizeof(welcome));
    if (welcomeSent)
        ++totalPacketsOut;
    if (!existingId)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network,
            welcomeSent ? StructuredLevel::Important : StructuredLevel::Errors,
            "network.server.client-hello-welcome-send", std::to_string(id),
            welcomeSent ? "authoritative welcome send succeeded"
                        : "authoritative welcome send failed",
            tick,
            {{"player_id", id}, {"bytes", sizeof(welcome)},
             {"send_succeeded", welcomeSent},
             // UDP players also receive a synthetic connection ID, so that
             // flag does not identify the transport used by this send.
             {"transport", p.transportHandle != kNoServerTransport
                 ? "ice_or_udp_fallback" : "udp"},
             {"remote_ipv4", ntohl(from.sin_addr.s_addr)},
             {"remote_port", ntohs(from.sin_port)},
             {"next_expected_event", welcomeSent
                 ? "network.client.first-packet.received"
                 : "retry or terminal"}},
            __FILE__, __LINE__, __func__);
    }
    // R-CREATION-HOST-01: the client needs the creation base identity before
    // it can acknowledge the map. The normal map-ready snapshot follows later.
    const std::filesystem::path configPath(MapConfigRegistry::instance().configPath());
    if (welcomeSent && configPath.filename() == "map.json" &&
        configPath.parent_path().filename() == "working")
        serverSendMapConfigSnapshotToPlayer(sock, p, totalPacketsOut);
    sendStoredAvatarManifestsToPlayer(sock, p, players, totalPacketsOut);

    // Broadcast join message for new players
    if (!existingId)
    {
        std::string joinMsg = std::string(p.name) + " joined the game";
        broadcastServerChatMessage(sock, players, tick, totalPacketsOut, joinMsg.c_str());
    }
}

void handleInputPacket(const char* buffer, int bytes,
                       std::unordered_map<uint32_t, ServerPlayer>& players,
                       const HeadlessWorld& world,
                       uint32_t& nextEntityId,
                       std::unordered_map<uint32_t, ServerNpc>& npcs,
                       const sockaddr_in* from,
                       uint32_t serverTick,
                       const TransportConnectionId* connectionId,
                       SOCKET sock,
                       uint64_t* totalPacketsOut,
                       DisagreementRetransmitState* retransmitState)
{
    if (bytes < (int)sizeof(InputPacket))
        return;

    const InputPacket* in = reinterpret_cast<const InputPacket*>(buffer);
    auto it = players.find(in->header.playerId);
    if (it == players.end())
        return;

    ServerPlayer& p = it->second;
    const bool ownsConnection =
        playerOwnsConnectionSource(p, from, connectionId);
    const uint64_t currentMs = nowMs();
    if (ownsConnection)
        p.lastHeardMs = currentMs;

    // Store input commands for server-side movement simulation (spec:
    // input-command authority). Duplicates are rejected by sequence, so the
    // client's redundant re-sends are free. Redundant slots are stored BEFORE
    // the current command so the buffer stays ascending by sequence and
    // simulatePlayer's newest-first scan finds the current command first.
    const auto storeCommand = [&](uint32_t seq, uint64_t tick,
                                  float wishX, float wishY,
                                  float camX, float camY, float camZ,
                                  float yaw, float lookPitch,
                                  uint16_t flags,
                                  uint32_t spawnGen, uint32_t epoch)
    {
        if (seq == 0 || seq <= p.lastInputCommandSequence)
            return;
        p.lastInputCommandSequence = seq;
        auto& slot = p.inputCommandBuffer[p.nextInputCommandSlot];
        slot.command.sequence = seq;
        slot.command.clientSimulationTick = tick;
        slot.command.lifecycle.spawnGeneration = spawnGen;
        slot.command.lifecycle.transformEpoch =
            epoch != 0 ? epoch : in->header.transformEpoch;
        slot.command.moveAxes = movementClampUnitOrZero({wishX, wishY});
        slot.command.horizontalCameraForward = {camX, camY, camZ};
        slot.command.lookYaw = yaw;
        slot.command.lookPitch = lookPitch;
        slot.command.jumpHeld = (flags & NET_STATE_JUMPING) != 0;
        slot.command.dashPressed = (flags & NET_STATE_DASHING) != 0;
        slot.command.downDashPressed = (flags & NET_STATE_DOWN_DASHING) != 0;
        slot.command.freezeHeld = (flags & NET_STATE_FREEZING) != 0;
        // Melee: held shield / grab intent carried in free stateFlags bits.
        p.input.shieldHeld = (flags & NET_STATE_SHIELDING) != 0;
        p.input.grabHeld = (flags & NET_STATE_GRABBING) != 0;
        p.input.crouchHeld = (flags & NET_STATE_CROUCHING) != 0;
        p.input.reviveHeld = (flags & NET_STATE_REVIVING) != 0;
        slot.command.crouchHeld = p.input.crouchHeld;
        slot.command.movementDirectionPressed =
            std::abs(wishX) > 0.001f || std::abs(wishY) > 0.001f;
        slot.valid = true;
        p.nextInputCommandSlot =
            (p.nextInputCommandSlot + 1) % ServerPlayer::INPUT_COMMAND_BUFFER_SIZE;
    };

    if (ownsConnection)
    {
        // Redundant command slots first (oldest -> newest).
        for (int ri = 1; ri >= 0; --ri)
        {
            const InputCommandRedundancySlot& r = in->redundancy[ri];
            storeCommand(r.inputCommandSequence, r.clientSimulationTick,
                         r.wishX, r.wishY,
                         r.camForwardX, r.camForwardY, r.camForwardZ,
                         r.yaw, r.lookPitch, r.stateFlags,
                         r.spawnGeneration, r.transformEpoch);
        }
        // Current command last (newest -> highest buffer index).
        storeCommand(in->inputCommandSequence, in->clientSimulationTick,
                     in->wishX, in->wishY,
                     in->camForwardX, in->camForwardY, in->camForwardZ,
                     in->yaw, in->lookPitch, in->stateFlags,
                     in->spawnGeneration, in->transformEpoch);
    }

    const ClientMovementReport report = movementReportFromInputPacket(*in, p);
    const MovementConfig movementConfig = makeCurrentRuntimeMovementConfig();
    const MovementValidationConfig validationConfig =
        makeMovementValidationConfig(movementConfig);
    MovementValidationContext validationContext;
    validationContext.playerExists = true;
    validationContext.connectionActive = true;
    validationContext.connectionOwnsPlayer = ownsConnection;
    validationContext.serverTick = serverTick;
    validationContext.nowMs = currentMs;
    validationContext.world = &world;

    // Process respawn serial before dead-state movement rejection. Ownership
    // still applies; spoofed packets must not request another player's respawn.
    if (ownsConnection &&
        in->respawnSerial != 0 &&
        in->respawnSerial != p.lastRespawnSerial)
    {
        p.lastRespawnSerial = in->respawnSerial;
        Debug::warn(Debug::Category::Networking,
            "[SERVER RESPAWN REQUEST] playerId=%u dead=%d respawnSerial=%u\n",
            p.id, (int)p.dead, (unsigned)in->respawnSerial);
        if (p.dead)
            p.instantRespawnRequested = true;
    }

    const bool equipLifecycleMatches =
        ownsConnection &&
        p.spawned &&
        p.spawnState == ServerPlayer::Active &&
        !p.dead &&
        in->spawnGeneration == p.spawnGeneration &&
        ((in->transformEpoch != 0 ? in->transformEpoch : in->header.transformEpoch) ==
            p.transformEpoch);
    if (equipLifecycleMatches)
        applyEquipIntentFromInput(p, *in, "owned-input");

    // A movement packet can already be in flight when the server assigns a
    // new authoritative transform.  Keep that handoff local to the player;
    // an old packet must never become a visible POSITION CORRECTION event.
    const bool transformHandoffPending =
        p.awaitingAuthoritativeTransformAck;

    MovementValidationResult result =
        validateClientMovementReport(p, report, validationContext, validationConfig);
    if (result.decision == MovementValidationDecision::Correct)
        p.positionCorrectionPending = true;
    else if (result.decision == MovementValidationDecision::Accept)
        p.positionCorrectionPending = false;
    applyMovementValidationCounters(p.movementValidation, result, report);
    logMovementValidation(p, report, result);
    if (result.decision == MovementValidationDecision::Correct &&
        glm::length(result.acceptedState.position - report.position) > 0.001f)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "movement.server-position-corrected", std::to_string(p.id),
            movementValidationReasonName(result.reason),
            (uint32_t)report.clientSimulationTick,
            {{"player_id", p.id},
             {"movement_sequence", report.movementSequence},
             {"reason", movementValidationReasonName(result.reason)},
             {"reported_position", {report.position.x, report.position.y,
                                    report.position.z}},
             {"accepted_position", {result.acceptedState.position.x,
                                    result.acceptedState.position.y,
                                    result.acceptedState.position.z}},
             {"correction_distance_m", glm::length(
                 result.acceptedState.position - report.position)},
             {"server_tick", serverTick}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    if (connectionId)
    {
        static uint64_t sLastMovementDecisionLogMs = 0;
        static int sLastDecision = -1;
        static int sLastReason = -1;
        static uint64_t sLastDecisionHash = 0;
        uint64_t decisionHash = (uint64_t)(uint8_t)result.decision * 1000u +
                                (uint64_t)(uint8_t)result.reason;

        bool logThis = false;
        if (decisionHash != sLastDecisionHash)
        {
            logThis = true;
            sLastDecisionHash = decisionHash;
        }
        else if (result.decision == MovementValidationDecision::Reject &&
                 currentMs - sLastMovementDecisionLogMs >= 500)
        {
            logThis = true;
        }
        if (result.decision == MovementValidationDecision::Accept &&
            sLastDecision == (int)MovementValidationDecision::Reject)
        {
            // First acceptance after a rejection — always log.
            logThis = true;
        }

        if (logThis)
        {
            sLastMovementDecisionLogMs = currentMs;
            sLastDecision = (int)result.decision;
            sLastReason = (int)result.reason;

            Debug::warn(Debug::Category::Networking,
                "[SERVER MOVEMENT DECISION] "
                "playerId=%u seq=%u clientTick=%llu lastAcceptedTick=%llu serverTick=%u "
                "decision=%s reason=%s recovered=%d "
                "spawnGen=%u epoch=%u "
                "reportPos=(%.2f,%.2f,%.2f) serverPos=(%.2f,%.2f,%.2f)\n",
                p.id,
                report.movementSequence,
                (unsigned long long)report.clientSimulationTick,
                (unsigned long long)p.movementValidation.lastAcceptedClientTick,
                serverTick,
                movementValidationDecisionName(result.decision),
                movementValidationReasonName(result.reason),
                (result.decision == MovementValidationDecision::Accept &&
                 sLastDecision == (int)MovementValidationDecision::Reject) ? 1 : 0,
                report.lifecycle.spawnGeneration,
                (unsigned)report.lifecycle.transformEpoch,
                report.position.x, report.position.y, report.position.z,
                p.pos.x, p.pos.y, p.pos.z);

            // Structured, bounded roll-actor evidence (spec 7.2/10): the
            // accepted/rejected report and the before/report/accepted values
            // needed to find the first divergence without per-frame spam.
            if (p.movementCap.mode == "roll")
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Network, StructuredLevel::Important,
                    result.decision == MovementValidationDecision::Reject
                        ? "griever.network.rejected"
                        : "griever.network.accepted",
                    p.avatarName, "roll movement report decision",
                    (uint32_t)report.clientSimulationTick,
                    {{"decision", movementValidationDecisionName(result.decision)},
                     {"reason", movementValidationReasonName(result.reason)},
                     {"seq", report.movementSequence},
                     {"report_pos", {report.position.x, report.position.y, report.position.z}},
                     {"accepted_pos", {result.acceptedState.position.x,
                                       result.acceptedState.position.y,
                                       result.acceptedState.position.z}},
                     {"server_pos", {p.pos.x, p.pos.y, p.pos.z}},
                     {"spawn_generation", report.lifecycle.spawnGeneration},
                     {"transform_epoch", report.lifecycle.transformEpoch}},
                    __FILE__, __LINE__, __FUNCTION__);
        }
    }

    if (result.decision == MovementValidationDecision::Reject)
    {
        if (p.dead)
            p.input.attackPressed = false;
        return;
    }

    if (result.clearsAuthoritativeTransformAck)
    {
        p.awaitingAuthoritativeTransformAck = false;
        Debug::warn(Debug::Category::Networking,
            "[SERVER TRANSFORM ACK] playerId=%u epoch=%u seq=%u "
            "distance=%.2f assignedMsAgo=%llu\n",
            p.id,
            (unsigned)p.transformEpoch,
            report.movementSequence,
            glm::length(report.position - p.authoritativeTransformPosition),
            (unsigned long long)(currentMs - p.authoritativeTransformAssignedMs));
    }

    // Server corrected the client's claimed movement (out of bounds, geometry
    // block). Every actual correction gets its own disagreement event; ordinary
    // movement drift keeps its separate configurable hard-snap threshold.
    if (result.decision == MovementValidationDecision::Correct &&
        !transformHandoffPending &&
        retransmitState && totalPacketsOut && sock != INVALID_SOCKET)
    {
        const glm::vec3 correction =
            result.acceptedState.position - report.position;
        if (glm::length(correction) > 0.001f)
        {
            const uint32_t eventId = retransmitState->nextEventId++;
            sendDisagreementToAll(sock, players, DISAGREEMENT_POSITION_CORRECTION,
                                  eventId, report.movementSequence, p.id, 0u,
                                  report.position, correction,
                                  "POSITION CORRECTION",
                                  serverTick, *totalPacketsOut, retransmitState);
        }
    }

    const bool hadSimBroadcastPosition = p.hasSimBroadcastPos;
    applyMovementStateToServerPlayer(result.acceptedState, p);
    // The first accepted current-life report after a duel teleport must become
    // visible to remote clients immediately. Otherwise server_sim broadcasting
    // can continue publishing the pre-duel spawn while local prediction moves.
    if (!hadSimBroadcastPosition || result.clearsAuthoritativeTransformAck)
    {
        p.simBroadcastPos = p.pos;
        p.hasSimBroadcastPos = true;
        Debug::log(Debug::Category::Duel,
            "[DuelMovementResume] player=%u epoch=%u accepted=(%.3f,%.3f,%.3f) broadcast-reset=1\n",
            p.id, p.transformEpoch, p.pos.x, p.pos.y, p.pos.z);
    }
    applyAcceptedInputPresentation(p, *in, report);

    if (!p.hasAcceptedClientTransform)
    {
        Debug::warn(Debug::Category::Networking,
            "[SERVER MOVEMENT BASELINE] playerId=%u seq=%u clientTick=%llu "
            "pos=(%.2f,%.2f,%.2f) vel=(%.2f,%.2f,%.2f) spawnGen=%u epoch=%u\n",
            p.id, report.movementSequence,
            (unsigned long long)report.clientSimulationTick,
            report.position.x, report.position.y, report.position.z,
            report.baseVelocity.x, report.baseVelocity.y, report.baseVelocity.z,
            report.lifecycle.spawnGeneration, (unsigned)report.lifecycle.transformEpoch);
    }

    p.clientStateUpdated = true;
    p.lastAcceptedClientPosition = result.acceptedState.position;
    p.lastAcceptedClientVelocity =
        result.acceptedState.baseVelocity + result.acceptedState.externalImpulse;
    p.lastAcceptedClientOnGround = result.acceptedState.ground.onGround;
    p.lastAcceptedClientTransformMs = currentMs;
    p.hasAcceptedClientTransform = true;
    p.lastMovementSequence = report.movementSequence;
    p.hasMovementSequence = true;
    p.lastAcceptedServerTick = serverTick;
    beginServerBroadcastInterp(p, serverTick);

    if (in->spawnNpcPressed)
    {
        ServerNpc npc;
        npc.entityId = nextEntityId++;
        npc.name = "NPC " + std::to_string(npc.entityId);
        npc.pos = p.pos + glm::vec3(2.0f, 0.0f, 0.0f);
        npcs[npc.entityId] = npc;
        printf("%s [SERVER ENTITY SPAWN] entityId=%u type=NPC ownerClientId=0 position=(%.2f,%.2f,%.2f)\n",
               serverTimestamp(), npc.entityId, npc.pos.x, npc.pos.y, npc.pos.z);
    }
}

void handleDisconnect(SOCKET sock, std::unordered_map<uint32_t, ServerPlayer>& players,
                      const char* buffer, uint32_t tick,
                      uint64_t& totalPacketsOut,
                      std::vector<uint32_t>* pendingRemovals)
{
    const PacketHeader* header = reinterpret_cast<const PacketHeader*>(buffer);
    auto it = players.find(header->playerId);
    if (it != players.end())
    {
        {
            NetworkEvents::Context context;
            context.role = "server";
            context.transport =
                it->second.transportHandle != kNoServerTransport ? "ice" : "udp";
            context.connectionId = it->second.id;
            context.playerId = it->second.id;
            NetworkEvents::emit(
                context, "network.server.disconnect.received", "received", "ok",
                "client_explicit_disconnect", "network.server.player.removed",
                tick, nlohmann::json{{"players", players.size()}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        printf("%s [SERVER LEAVE] id=%u name=\"%s\"\n",
               serverTimestamp(), it->second.id, it->second.name.c_str());
        LuauSession::serverOnPlayerDisconnected(it->second.id, tick);

        // Broadcast leave message to all remaining players
        {
            std::string leaveMsg = std::string(it->second.name) + " left the game";
            broadcastServerChatMessage(sock, players, tick, totalPacketsOut, leaveMsg.c_str());
        }

        if (it->second.transportHandle != kNoServerTransport)
        {
            mimita::game::closeSession(it->second.transportHandle);
            it->second.transportHandle = kNoServerTransport;
        }

        if (pendingRemovals)
        {
            pendingRemovals->push_back(header->playerId);
            printf("%s [SERVER POST-LEAVE] players=%zu — pending removal (deferred)\n",
                   serverTimestamp(), players.size());
        }
        else
        {
            serverLogPlayerSessionRemoval(it->second, "client_explicit_disconnect",
                                          nowMs(), tick, players.size());
            serverClearActorPreset(header->playerId);
            players.erase(it);
            printf("%s [SERVER POST-LEAVE] players=%zu — server continuing\n",
                   serverTimestamp(), players.size());
        }
        fflush(stdout);
    }
}

void handleSpawnNpcRequestResolved(
    const char* buffer, int bytes,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    uint32_t& nextEntityId,
    std::unordered_map<uint32_t, ServerNpc>& npcs,
    const HeadlessWorld* world)
{
    if (bytes < (int)sizeof(SpawnNpcRequestPacket))
        return;
    const SpawnNpcRequestPacket* request =
        reinterpret_cast<const SpawnNpcRequestPacket*>(buffer);
    if (players.find(request->header.playerId) == players.end())
        return;

    // Melee is a one-human-versus-one-NPC mode: cap the total to one live NPC.
    if (getServerMatchMode() == "ssbm") {
        int liveNpcs = 0;
        for (const auto& kv : npcs)
            if (kv.second.health > 0)
                ++liveNpcs;
        if (liveNpcs >= 1) {
            printf("%s [SERVER NPC SPAWN REJECT] reason=melee-one-npc live=%d\n",
                   serverTimestamp(), liveNpcs);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "npc.spawn.rejected", std::to_string(request->header.playerId),
                "server rejected NPC spawn request", 0,
                nlohmann::json{{"reason", "melee-one-npc"},
                               {"live_npcs", liveNpcs},
                               {"requester", request->header.playerId}},
                __FILE__, __LINE__, __FUNCTION__);
            return;
        }
    }

    const uint32_t npcId = nextEntityId++;
    const glm::vec3 requested{request->px, request->py, request->pz};
    glm::vec3 resolved = requested;
    float resolvedYaw = 0.0f;
    bool validated = false;
    std::string spawnSource = "client-request-unvalidated";
    if (world) {
        const bool finite = std::isfinite(requested.x) &&
                            std::isfinite(requested.y) &&
                            std::isfinite(requested.z);
        glm::vec3 standing;
        if (finite &&
            serverValidateAuthoritativeSpawn(*world, requested, standing,
                                            &resolvedYaw)) {
            resolved = standing;
            validated = true;
            spawnSource = "client-request-validated";
        } else {
            glm::vec3 policyPos;
            float policyYaw = 0.0f;
            if (serverPickSafeSpawn(world, npcId, policyPos, policyYaw)) {
                resolved = policyPos;
                resolvedYaw = policyYaw;
                validated = true;
                spawnSource = "server-spawn-policy-fallback";
            } else {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Network, StructuredLevel::Errors,
                    "spawn.server-no-safe-spawn", std::to_string(npcId),
                    "NPC spawn rejected: requested position invalid and no safe spawn exists",
                    0,
                    nlohmann::json{{"npc_id", npcId},
                                   {"requester", request->header.playerId},
                                   {"requested", {requested.x, requested.y, requested.z}},
                                   {"reason", "npc-spawn-no-safe-spawn"}},
                    __FILE__, __LINE__, __FUNCTION__);
                return;
            }
        }
    }

    ServerNpc npc;
    npc.entityId = npcId;
    npc.name = "NPC " + std::to_string(npc.entityId);
    npc.pos = resolved;
    npc.yaw = resolvedYaw;
    npc.difficulty = request->difficulty;
    npcs[npc.entityId] = npc;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network, StructuredLevel::Important,
        "npc.spawn.requested", std::to_string(npc.entityId),
        "server accepted NPC spawn request", 0,
        nlohmann::json{{"npc_id", npc.entityId},
                       {"requester", request->header.playerId},
                       {"requested", {requested.x, requested.y, requested.z}},
                       {"resolved", {resolved.x, resolved.y, resolved.z}},
                       {"validated", validated},
                       {"spawn_source", spawnSource},
                       {"policy", world ? "server-spawn-policy"
                                        : "client-request-legacy"},
                       {"reason", "npc_spawn_request"}},
        __FILE__, __LINE__, __FUNCTION__);
    printf("%s [SERVER ENTITY SPAWN] entityId=%u type=NPC ownerClientId=0 "
           "position=(%.2f,%.2f,%.2f) difficulty=%.1f source=%s validated=%d\n",
           serverTimestamp(), npc.entityId, npc.pos.x, npc.pos.y, npc.pos.z,
           npc.difficulty, spawnSource.c_str(), validated ? 1 : 0);
}

void handleSpawnNpcRequest(const char* buffer, int bytes,
                           std::unordered_map<uint32_t, ServerPlayer>& players,
                           uint32_t& nextEntityId,
                           std::unordered_map<uint32_t, ServerNpc>& npcs)
{
    handleSpawnNpcRequestResolved(buffer, bytes, players, nextEntityId, npcs,
                                  nullptr);
}

void handleTeleportRequest(const char* buffer, int bytes,
                           std::unordered_map<uint32_t, ServerPlayer>& players,
                           const HeadlessWorld& world)
{
    if (bytes < (int)sizeof(TeleportRequestPacket))
        return;
    const TeleportRequestPacket* request =
        reinterpret_cast<const TeleportRequestPacket*>(buffer);
    auto it = players.find(request->header.playerId);
    if (it == players.end() || it->second.dead)
        return;

    const glm::vec3 requestedPosition{
        request->px, request->py, request->pz};
    constexpr float kTeleportSanityLimit = 1.0e9f;
    const bool finite = std::isfinite(requestedPosition.x) &&
        std::isfinite(requestedPosition.y) &&
        std::isfinite(requestedPosition.z);
    const bool withinSanity = std::abs(requestedPosition.x) <= kTeleportSanityLimit &&
        std::abs(requestedPosition.y) <= kTeleportSanityLimit &&
        std::abs(requestedPosition.z) <= kTeleportSanityLimit;
    if (!finite || !withinSanity)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "movement.teleport.rejected", std::to_string(request->header.playerId),
            finite ? "requested coordinate exceeds sanity limit" : "requested coordinate is non-finite",
            0,
            {{"actor_id", request->header.playerId},
             {"requested_position", {requestedPosition.x, requestedPosition.y,
                                     requestedPosition.z}},
             {"sanity_limit", kTeleportSanityLimit},
             {"finite", finite}},
            __FILE__, __LINE__, __FUNCTION__);
        printf("%s [SERVER TELEPORT] playerId=%u rejected=%s\n",
               serverTimestamp(), request->header.playerId,
               finite ? "sanity-limit" : "non-finite");
        return;
    }

    ServerPlayer& p = it->second;
    (void)world;
    beginAuthoritativeTeleport(p, requestedPosition, p.yaw, "teleport");
    p.onGround = false;
    printf("%s [SERVER TELEPORT] playerId=%u position=(%.2f,%.2f,%.2f) epoch=%u\n",
           serverTimestamp(), p.id, requestedPosition.x, requestedPosition.y, requestedPosition.z, (unsigned)p.transformEpoch);
}

void handleExplodeRequest(const char* buffer, int bytes,
                          std::unordered_map<uint32_t, ServerPlayer>& players)
{
    (void)bytes;
    const PacketHeader* header = reinterpret_cast<const PacketHeader*>(buffer);
    auto it = players.find(header->playerId);
    if (it == players.end() || it->second.dead)
        return;

    ServerPlayer& p = it->second;
    p.health = 0;
    p.dead = true;
    serverConsumeNpcWaveLife(p.id);
    emitPvPKillPersistenceEvent(players, p.id, p.id, "self", header->tick, p.pos, p.pos);
    p.respawnSeconds = serverPlayerRespawnsEnabled(p.id)
        ? serverActorRespawnSeconds(p.id) : -1.0f;
    p.vel = glm::vec3(0.0f);
    printf("%s [SERVER DEATH] playerId=%u cause=explode respawn=instant\n",
           serverTimestamp(), p.id);
}

// Forward declaration: defined below (used by handleJoinRequest and others).
void broadcastVipStyleEvent(SOCKET sock,
                            const ServerPlayer& target,
                            const std::unordered_map<uint32_t, ServerPlayer>& players,
                            uint32_t tick,
                            uint64_t& totalPacketsOut);

void handleJoinRequest(SOCKET sock, const sockaddr_in& from, const char* buffer, int bytes,
                       std::unordered_map<uint32_t, ServerPlayer>& players,
                       uint32_t& nextPlayerId, uint32_t tick, uint64_t& totalPacketsOut,
                       const HeadlessWorld* world,
                       const TransportConnectionId* connectionId,
                       ServerTransportHandle* claimedTransport)
{
    if (bytes < (int)sizeof(JoinRequestPacket))
    {
        logJoinStage("join_request_received", "rejected", "packet_too_short",
                     "", tick, players.size(),
                     nlohmann::json{{"packet_bytes", bytes},
                                    {"expected_bytes", sizeof(JoinRequestPacket)}});
        return;
    }
    const JoinRequestPacket* join = reinterpret_cast<const JoinRequestPacket*>(buffer);
    const std::string joinTokenStr = boundedPacketString(join->joinToken, sizeof(join->joinToken));
    const std::string joinCorrelation = joinTokenStr.substr(0, 12);
    logJoinStage("join_request_received", "started", "join packet received",
                 joinCorrelation, tick, players.size(),
                 nlohmann::json{{"packet_bytes", bytes},
                                {"transport", claimedTransport && *claimedTransport != kNoServerTransport
                                     ? "ice" : "udp"},
                                {"remote_address", addressToString(from)}});

    // A client retries JoinRequest until it receives JoinAccept. The join token
    // identifies that join attempt, so a retry must reuse the same player and
    // skip coordinator validation instead of creating a duplicate session.
    uint32_t existingJoinId = 0;
    if (!joinTokenStr.empty())
    {
        for (const auto& kv : players)
        {
            if (!kv.second.dead && kv.second.joinToken == joinTokenStr)
            {
                existingJoinId = kv.first;
                break;
            }
        }
    }

    // Apply the selected community mode's human capacity before the server-wide
    // transport limit. NPC participants do not consume human connection slots.
    const CommunityMode* communityMode = CommunityServerConfig::instance().modeById(
        getServerCommunityMode());
    const size_t playerLimit = communityMode && communityMode->maxPlayers > 0
        ? std::min<size_t>(MAX_PLAYERS, (size_t)communityMode->maxPlayers)
        : MAX_PLAYERS;
    if (existingJoinId == 0 && players.size() >= playerLimit)
    {
        JoinRejectPacket reject{};
        reject.header.type = PACKET_JOIN_REJECT;
        reject.header.tick = tick;
        reject.reason = 1; // full
        if (sendToSourceOrPlayer(sock, from, nullptr, claimedTransport, &reject, sizeof(reject)))
            ++totalPacketsOut;
        if (claimedTransport && *claimedTransport != kNoServerTransport)
        {
            mimita::game::closeSession(*claimedTransport);
            *claimedTransport = kNoServerTransport;
        }
        printf("%s [SERVER JOIN REJECT] reason=server-full\n", serverTimestamp());
        logJoinStage("capacity_check", "rejected", "server_full",
                     joinCorrelation, tick, players.size(),
                     nlohmann::json{{"player_limit", playerLimit}});
        return;
    }

    // Validate join token — coordinator validation
    if (joinTokenStr.empty())
    {
        JoinRejectPacket reject{};
        reject.header.type = PACKET_JOIN_REJECT;
        reject.header.tick = tick;
        reject.reason = 2; // bad token
        if (sendToSourceOrPlayer(sock, from, nullptr, claimedTransport, &reject, sizeof(reject)))
            ++totalPacketsOut;
        if (claimedTransport && *claimedTransport != kNoServerTransport)
        {
            mimita::game::closeSession(*claimedTransport);
            *claimedTransport = kNoServerTransport;
        }
        printf("%s [SERVER JOIN REJECT] reason=empty-token\n", serverTimestamp());
        logJoinStage("token_validation", "rejected", "empty_join_token",
                     "", tick, players.size());
        return;
    }

    const uint64_t joinValidationStartMs = nowMs();
    if (existingJoinId != 0)
    {
        printf("%s [SERVER JOIN] duplicate join token for existing player=%u; skipping validation\n",
               serverTimestamp(), existingJoinId);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "network.connect.stage", joinTokenStr.substr(0, 12),
            "duplicate join request reuses the existing session", tick,
            {{"stage", "join_request"}, {"result", "duplicate"},
             {"attempt", 0}, {"max_attempts", 0},
             {"elapsed_ms", nowMs() - joinValidationStartMs},
             {"existing_player_id", existingJoinId},
             {"players", players.size()},
             {"room_code", getServerCoordinatorCode()},
             {"transport", "server"},
             {"build_id", std::getenv("MIMITA_BUILD_ID") ? std::getenv("MIMITA_BUILD_ID") : ""}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    else
    {
    // Validate ICE join token with coordinator
    // (skip validation for local-only servers)
    if (getServerCoordinatorCode() == "LOCAL")
    {
        printf("%s [SERVER JOIN] local server — accepting join for %s\n",
               serverTimestamp(), join->name);
    }
    else if (!getServerCoordinatorCode().empty())
    {
        printf("[ICE TOKEN VALIDATE] code=%s tokenPrefix=%s\n",
               getServerCoordinatorCode().c_str(), joinTokenStr.substr(0, 12).c_str());
        if (!coordinatorIceValidateJoin(getServerCoordinatorCode(), joinTokenStr))
        {
            printf("[ICE TOKEN VALIDATE] code=%s tokenPrefix=%s REJECTED\n",
                   getServerCoordinatorCode().c_str(), joinTokenStr.substr(0, 12).c_str());
            JoinRejectPacket reject{};
            reject.header.type = PACKET_JOIN_REJECT;
            reject.header.tick = tick;
            reject.reason = 2;
            if (sendToSourceOrPlayer(sock, from, nullptr, claimedTransport, &reject, sizeof(reject)))
                ++totalPacketsOut;
            if (claimedTransport && *claimedTransport != kNoServerTransport)
            {
                mimita::game::closeSession(*claimedTransport);
                *claimedTransport = kNoServerTransport;
            }
            printf("%s [SERVER JOIN REJECT] reason=coordinator-rejected-token\n", serverTimestamp());
            logJoinStage("token_validation", "rejected", "coordinator_rejected_token",
                         joinCorrelation, tick, players.size());
            return;
        }
        printf("[ICE TOKEN VALIDATE] code=%s tokenPrefix=%s valid\n",
               getServerCoordinatorCode().c_str(), joinTokenStr.substr(0, 12).c_str());
        printf("%s [SERVER JOIN] coordinator validated token for %s\n",
               serverTimestamp(), join->name);
    }
    else
    {
        printf("%s [SERVER JOIN] no coordinator code — rejecting\n", serverTimestamp());
        JoinRejectPacket reject{};
        reject.header.type = PACKET_JOIN_REJECT;
        reject.header.tick = tick;
        reject.reason = 2;
        if (sendToSourceOrPlayer(sock, from, nullptr, claimedTransport, &reject, sizeof(reject)))
            ++totalPacketsOut;
        if (claimedTransport && *claimedTransport != kNoServerTransport)
        {
            mimita::game::closeSession(*claimedTransport);
            *claimedTransport = kNoServerTransport;
        }
        printf("%s [SERVER JOIN REJECT] reason=no-coordinator-code\n", serverTimestamp());
        logJoinStage("token_validation", "rejected", "no_coordinator_code",
                     joinCorrelation, tick, players.size());
        return;
    }
    }
    logJoinStage("token_validation", existingJoinId ? "duplicate" : "success",
                 existingJoinId ? "existing join token reused" : "join token accepted",
                 joinCorrelation, tick, players.size(),
                 nlohmann::json{{"existing_player_id", existingJoinId},
                                {"validation_elapsed_ms", nowMs() - joinValidationStartMs}});
    if (existingJoinId == 0)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "network.connect.stage", joinTokenStr.substr(0, 12),
            "server accepted and validated the join request", tick,
            {{"stage", "join_request"}, {"result", "validated"},
             {"attempt", 0}, {"max_attempts", 0},
             {"elapsed_ms", nowMs() - joinValidationStartMs},
             {"players", players.size()},
             {"room_code", getServerCoordinatorCode()},
             {"transport", "server"},
             {"build_id", std::getenv("MIMITA_BUILD_ID") ? std::getenv("MIMITA_BUILD_ID") : ""}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    // ── Password check for private servers ──
    // A protected room is private even when its configured password is empty:
    // no client may enter without the exact host-selected password.
    if (serverPasswordProtected())
    {
        const std::string supplied = boundedPacketString(join->password, sizeof(join->password));
        if (supplied.empty() || !serverPasswordMatches(supplied))
        {
            JoinRejectPacket reject{};
            reject.header.type = PACKET_JOIN_REJECT;
            reject.header.tick = tick;
            reject.reason = 5; // wrong password
            if (sendToSourceOrPlayer(sock, from, nullptr, claimedTransport, &reject, sizeof(reject)))
                ++totalPacketsOut;
            if (claimedTransport && *claimedTransport != kNoServerTransport)
            {
                mimita::game::closeSession(*claimedTransport);
                *claimedTransport = kNoServerTransport;
            }
            printf("%s [SERVER JOIN REJECT] reason=wrong-password name=%s\n",
                   serverTimestamp(), join->name);
            logJoinStage("password_validation", "rejected", "wrong_password",
                         joinCorrelation, tick, players.size());
            return;
        }
    }

    const std::string vipTicket = boundedPacketString(
        join->vipJoinTicket, sizeof(join->vipJoinTicket));
    MimitaVip::VipAppearance verifiedVipAppearance = MimitaVip::freeAppearance();
    int verifiedVipAccountId = 0;
    std::string verifiedVipRole;
    bool hasVerifiedVipTicket = false;
    VipJoinTicketResult vipResult;
    if (!vipTicket.empty())
    {
        const uint64_t vipStartMs = nowMs();
        constexpr int kVipJoinVerifyTimeoutMs = 2000;
        vipResult = verifyVipJoinTicket(
            vipTicket, getServerCoordinatorCode(), "", kVipJoinVerifyTimeoutMs);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network,
            vipResult.ok && vipResult.verified ? StructuredLevel::Important
                                               : StructuredLevel::Errors,
            "network.connect.stage", joinTokenStr.substr(0, 12),
            "VIP join ticket verification completed", tick,
            {{"stage", "vip_ticket_verify"},
             {"result", vipResult.ok && vipResult.verified ? "ok" : "fallback"},
             {"elapsed_ms", nowMs() - vipStartMs},
             {"timeout_ms", kVipJoinVerifyTimeoutMs},
             {"reason", vipResult.reason},
             {"transport", "server"},
             {"build_id", std::getenv("MIMITA_BUILD_ID") ? std::getenv("MIMITA_BUILD_ID") : ""}},
            __FILE__, __LINE__, __FUNCTION__);
        if (vipResult.ok && vipResult.verified)
        {
            hasVerifiedVipTicket = true;
            verifiedVipAppearance = vipResult.vipAppearance;
            verifiedVipAccountId = vipResult.accountId;
            verifiedVipRole = vipResult.role;
            Debug::warn(Debug::Category::Vip,
                "[VIP JOIN] verified accountId=%d tier=%s staff=%d\n",
                verifiedVipAccountId,
                MimitaVip::tierToString(verifiedVipAppearance.tier),
                (int)verifiedVipAppearance.staffOverride());
        }
        else
        {
            Debug::warn(Debug::Category::Vip,
                "[VIP JOIN] fallback=free reason=%s websiteOk=%d\n",
                vipResult.reason.empty() ? "not_verified" : vipResult.reason.c_str(),
                (int)vipResult.ok);
        }
    }

    // Check for existing reconnection. A retried join with the same join token
    // has already been resolved above; do not scan or create another player.
    uint32_t existingId = existingJoinId;
    if (existingId == 0)
    {
        for (auto& kv : players)
        {
            if (kv.second.reconnectToken == joinTokenStr && !kv.second.dead)
            {
                existingId = kv.first;
                break;
            }
        }
    }

    uint32_t id = existingId ? existingId : nextPlayerId++;
    ServerPlayer& p = players[id];
    logJoinStage("player_record", existingId ? "reused" : "created",
                 existingId ? "existing player session restored" : "new player session created",
                 joinCorrelation, tick, players.size(),
                 nlohmann::json{{"player_id", id}, {"existing_player_id", existingId}});
    if (p.reconnectToken.empty())
        p.reconnectToken = generateReconnectToken();
    p.id = id;
    bindPlayerConnection(p, from, connectionId, claimedTransport);
    p.lastHeardMs = nowMs();
    p.lastShotSerial = 0;
    p.lastProjectileFireSerial = 0;
    p.projectileFireCooldown = 0.0f;
    p.joinToken = joinTokenStr;
    p.joinTokenValidated = true;
    p.accountId = hasVerifiedVipTicket ? static_cast<uint32_t>(verifiedVipAccountId) : 0;
    p.progressionTicket = hasVerifiedVipTicket ? vipTicket : std::string();
    p.name = uniquePlayerName(players, boundedPacketString(join->name, sizeof(join->name)), id);
    p.avatarName = boundedPacketString(join->avatarName, sizeof(join->avatarName));
    // Same stable-ID host rule as the legacy Hello path.
    assignHostFlag(p, existingId != 0);
    LuauSession::serverOnPlayerJoined(p.id, p.name, p.isHost,
                                      serverPasswordProtected(), tick);
    if (hasVerifiedVipTicket)
    {
        p.vipAccountId = verifiedVipAccountId;
        p.accountRole = verifiedVipRole;
        p.vipAppearance = verifiedVipAppearance;
        p.vipStyleDetail = vipResult.vipStyleDetail;
        p.vipStyleEpoch = vipResult.vipStyleDetail.styleEpoch > 0
            ? vipResult.vipStyleDetail.styleEpoch : 1;
    }
    else if (!existingId)
    {
        p.vipAccountId = 0;
        p.accountRole.clear();
        p.vipAppearance = MimitaVip::freeAppearance();
        p.vipStyleDetail = MimitaVip::VipStyleDetail{};
        p.vipStyleEpoch = 0;
    }

    printf("%s [SERVER ACCOUNT] playerId=%u name=\"%s\" accountId=%u guest=%d\n",
           serverTimestamp(), p.id, p.name.c_str(), p.accountId,
           p.accountId == 0 ? 1 : 0);

    if (!existingId)
    {
        // One authoritative safe-spawn policy for every entry path; it derives
        // a validated position when the map has no authored spawn points.
        glm::vec3 spawnPos;
        float spawnYaw = 0.0f;
        size_t idx = 0;
        if (serverPickSafeSpawn(world, id, spawnPos, spawnYaw, &idx))
        {
            printf("%s [SERVER PLAYER SPAWN] reason=join_request id=%u name=\"%s\" "
                   "spawnpoint=%zu position=(%.2f,%.2f,%.2f) yaw=%.1f tokenPrefix=%s\n",
                   serverTimestamp(), id, p.name.c_str(), idx,
                   spawnPos.x, spawnPos.y, spawnPos.z, glm::degrees(spawnYaw),
                   p.reconnectToken.substr(0, 12).c_str());
            beginAuthoritativeTransform(p, spawnPos, glm::vec3(0.0f), spawnYaw, "join_request");
        }
        else
        {
            printf("%s [SERVER PLAYER SPAWN REFUSED] reason=join_request id=%u "
                   "name=\"%s\" cause=no-safe-spawn tokenPrefix=%s\n",
                   serverTimestamp(), id, p.name.c_str(),
                   p.reconnectToken.substr(0, 12).c_str());
        }
        // Player registered but not yet spawned — waits for ClientMapReady.
        // Server will simulate and include in snapshots only after spawned=true.
        p.spawned = false;
    }
    else
    {
        printf("%s [SERVER REJOIN] id=%u name=\"%s\" addr=%s\n",
               serverTimestamp(), id, p.name.c_str(), addressToString(from).c_str());
        beginAuthoritativeTransform(p, p.pos, p.vel, p.yaw, "rejoin");
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "spawn.server-rejoin-preserved", std::to_string(p.id),
            "rejoin preserved authoritative position instead of reselecting spawn",
            tick,
            nlohmann::json{{"player_id", p.id},
                           {"position", {p.pos.x, p.pos.y, p.pos.z}},
                           {"yaw_deg", glm::degrees(p.yaw)},
                           {"spawn_generation", p.spawnGeneration},
                           {"source", "rejoin-preserved"},
                           {"spawn_source", "reconnect-preserved"},
                           {"policy", "preserve-authoritative-position"},
                           {"validation", "existing-life-preserved"},
                           {"reason", "rejoin"}},
            __FILE__, __LINE__, __FUNCTION__);
        // A repeated initial join can arrive before ClientMapReady. Preserve
        // the current spawn gate so that this new player still follows the
        // map-ready path (including profile roster seeding). A true reconnect
        // remains spawned because its existing state is already true.
    }

    JoinAcceptPacket accept{};
    accept.header.type = PACKET_JOIN_ACCEPT;
    accept.header.tick = tick;
    accept.header.playerId = id;
    accept.header.transformEpoch = p.transformEpoch;
    accept.assignedPlayerId = id;
    accept.reliableEventSessionId = reliableGameplayEventSessionForPlayer(p);
    accept.tickRate = SERVER_TICK_RATE;
    copyName(accept.approvedName, p.name);
    std::memset(accept.reconnectToken, 0, sizeof(accept.reconnectToken));
    std::strncpy(accept.reconnectToken, p.reconnectToken.c_str(), sizeof(accept.reconnectToken) - 1);
    std::memset(accept.mapId, 0, sizeof(accept.mapId));
    std::strncpy(accept.mapId, getServerMapId().c_str(), sizeof(accept.mapId) - 1);
    const char* joinRunId = std::getenv("MIMITA_RUN_ID");
    const char* joinBuildId = std::getenv("MIMITA_BUILD_ID");
    if (joinRunId)
        std::strncpy(accept.runtimeRunId, joinRunId, sizeof(accept.runtimeRunId) - 1);
    if (joinBuildId)
        std::strncpy(accept.runtimeBuildId, joinBuildId, sizeof(accept.runtimeBuildId) - 1);
    const bool acceptSent = sendToSourceOrPlayer(sock, from, &p, nullptr,
                                                  &accept, sizeof(accept));
    if (acceptSent)
        ++totalPacketsOut;
    logJoinStage("join_accept_send", acceptSent ? "success" : "failed",
                 acceptSent ? "join accept sent" : "join accept send failed",
                 joinCorrelation, tick, players.size(),
                 nlohmann::json{{"player_id", id}, {"packet_bytes", sizeof(accept)},
                                {"total_packets_out", totalPacketsOut},
                                {"spawned", p.spawned}});
    const std::string joinTokenFingerprint =
        avatarSha256Hex(reinterpret_cast<const uint8_t*>(joinTokenStr.data()),
                        joinTokenStr.size()).substr(0, 12);
    {
        NetworkEvents::Context context;
        context.role = "server";
        context.transport = claimedTransport && *claimedTransport != kNoServerTransport
            ? "ice" : "udp";
        context.connectionId = id;
        context.playerId = id;
        context.serverAddress = addressToString(from);
        NetworkEvents::emit(
            context, "network.server.join.accepted", "accepted",
            acceptSent ? "ok" : "degraded",
            acceptSent ? "join_accept_sent" : "join_accept_send_failed",
            "network.server.player.registered", tick,
            nlohmann::json{{"assigned_player_id", id},
                           {"map", getServerMapId()},
                           {"spawned", p.spawned},
                           {"packet_bytes", sizeof(accept)},
                           {"join_token_fingerprint", joinTokenFingerprint}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    const char* mutation = std::getenv("MIMITA_TEST_MUTATION");
    const bool omitPlayerRegistered = mutation &&
        std::strcmp(mutation, "omit_player_registered") == 0;
    if (!omitPlayerRegistered)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "network.server.player.registered", std::to_string(id),
            "server registered the accepted player before map readiness",
            tick,
            nlohmann::json{{"player_id", id},
                           {"name", p.name},
                           {"map", getServerMapId()},
                           {"room_code", getServerCoordinatorCode()},
                           {"spawned", p.spawned},
                           {"players", players.size()},
                           {"join_token_fingerprint", joinTokenFingerprint}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    sendStoredAvatarManifestsToPlayer(sock, p, players, totalPacketsOut);

    // Broadcast the joining player's full VIP style so every client renders
    // exact colors for both the newcomer and the existing roster.
    if (p.vipStyleEpoch != 0)
        broadcastVipStyleEvent(sock, p, players, tick, totalPacketsOut);
    for (auto& kv : players)
    {
        if (kv.first == id || kv.second.vipStyleEpoch == 0)
            continue;
        broadcastVipStyleEvent(sock, kv.second, players, tick, totalPacketsOut);
    }

    // Broadcast the join message once. A retried JoinRequest or reconnect must
    // not look like another player joining.
    if (!existingId)
    {
        std::string joinMsg = std::string(p.name) + " joined the game";
        broadcastServerChatMessage(sock, players, tick, totalPacketsOut, joinMsg.c_str());
    }
}

void handleReconnectRequest(SOCKET sock, const sockaddr_in& from, const char* buffer, int bytes,
                            std::unordered_map<uint32_t, ServerPlayer>& players,
                            uint32_t tick, uint64_t& totalPacketsOut,
                            const TransportConnectionId* connectionId,
                            ServerTransportHandle* claimedTransport)
{
    if (bytes < (int)sizeof(ReconnectRequestPacket))
    {
        logJoinStage("reconnect_request_received", "rejected", "packet_too_short",
                     "", tick, players.size(),
                     nlohmann::json{{"packet_bytes", bytes},
                                    {"expected_bytes", sizeof(ReconnectRequestPacket)}});
        return;
    }
    const ReconnectRequestPacket* req = reinterpret_cast<const ReconnectRequestPacket*>(buffer);
    const std::string requestedToken = req->reconnectToken;
    const std::string tokenDigest = avatarSha256Hex(
        reinterpret_cast<const uint8_t*>(requestedToken.data()),
        requestedToken.size());
    const size_t fingerprintChars = std::min<size_t>(
        tokenDigest.size(),
        (size_t)NetworkingConfig::instance().data().observability.tokenFingerprintChars);
    const std::string tokenFingerprint = tokenDigest.substr(0, fingerprintChars);
    const std::string reconnectCorrelation = "reconnect:" + tokenFingerprint;
    const uint64_t currentMs = nowMs();
    logJoinStage("reconnect_request_received", "started", "reconnect packet received",
                 reconnectCorrelation, tick, players.size(),
                 nlohmann::json{{"remote_address", addressToString(from)},
                                {"transport",
                                 claimedTransport &&
                                 *claimedTransport != kNoServerTransport
                                     ? "ice" : "udp"},
                                {"connection_id", req->header.playerId},
                                {"player_id", req->header.playerId}});
    {
        NetworkEvents::Context context;
        context.role = "server";
        context.transport = claimedTransport && *claimedTransport != kNoServerTransport
            ? "ice" : "udp";
        context.connectionId = req->header.playerId;
        context.playerId = req->header.playerId;
        context.serverAddress = addressToString(from);
        NetworkEvents::emit(
            context, "network.server.reconnect.received", "received", "ok",
            "reconnect_request", "network.server.reconnect.lookup", tick,
            nlohmann::json{{"players", players.size()}}, __FILE__, __LINE__,
            __FUNCTION__);
    }

    // Find player with matching reconnect token
    uint32_t foundId = 0;
    bool resendExistingAccept = false;
    for (auto& kv : players)
    {
        if (kv.second.reconnectToken == requestedToken)
        {
            foundId = kv.first;
            break;
        }
        if (!kv.second.previousReconnectToken.empty() &&
            kv.second.previousReconnectToken == requestedToken &&
            currentMs <= kv.second.previousReconnectTokenValidUntilMs)
        {
            foundId = kv.first;
            resendExistingAccept = true;
            break;
        }
    }

    {
        NetworkEvents::Context context;
        context.role = "server";
        context.transport = claimedTransport && *claimedTransport != kNoServerTransport
            ? "ice" : "udp";
        context.connectionId = req->header.playerId;
        context.playerId = foundId;
        context.serverAddress = addressToString(from);
        NetworkEvents::emit(
            context, "network.server.reconnect.lookup", "lookup",
            foundId != 0 ? "ok" : "failed",
            foundId != 0 ? "token_found" : "token_not_found",
            foundId != 0 ? "network.server.reconnect.accepted"
                         : "network.server.reconnect.rejected",
            tick,
            nlohmann::json{{"players", players.size()},
                           {"previous_token_match", resendExistingAccept},
                           {"slot_state", foundId != 0 ? "held" : "not_found"}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    if (foundId == 0)
    {
        NetworkEvents::Context context;
        context.role = "server";
        context.transport = claimedTransport && *claimedTransport != kNoServerTransport ? "ice" : "udp";
        context.connectionId = req->header.playerId;
        context.playerId = req->header.playerId;
        context.serverAddress = addressToString(from);
        NetworkEvents::emit(
            context, "network.server.reconnect.rejected", "lookup", "rejected",
            "token_not_found", "network.client.reconnect.attempt", tick,
            nlohmann::json{{"token_fingerprint", tokenFingerprint},
                           {"token_state", "not_found"},
                           {"slot_state", "token_not_found"},
                           {"players", players.size()},
                           {"silence_ms", 0},
                           {"grace_deadline_ms", 0},
                           {"build_id", std::getenv("MIMITA_BUILD_ID") ? std::getenv("MIMITA_BUILD_ID") : ""}},
            __FILE__, __LINE__, __FUNCTION__);
        printf("%s [SERVER RECONNECT] rejected token_fingerprint=%s not-found\n",
               serverTimestamp(), tokenFingerprint.c_str());
        logJoinStage("reconnect_lookup", "rejected", "token_not_found",
                     reconnectCorrelation, tick, players.size());
        if (claimedTransport && *claimedTransport != kNoServerTransport)
        {
            mimita::game::closeSession(*claimedTransport);
            *claimedTransport = kNoServerTransport;
        }
        return;
    }

    ServerPlayer& p = players[foundId];
    bindPlayerConnection(p, from, connectionId, claimedTransport);
    p.lastHeardMs = currentMs;
    if (!resendExistingAccept)
    {
        p.pendingReliableEvents.clear();
        p.reliableEventSessionId = 0;
        p.previousReconnectToken = requestedToken;
        // A lost ReconnectAccept must remain retryable for the full reconnect
        // grace window. The client retries at reconnect_interval_ms, which is
        // longer than the old fixed 5 s window.
        p.previousReconnectTokenValidUntilMs = currentMs +
            (uint64_t)NetworkingConfig::instance().data().retries.reconnectGraceMs;
        p.reconnectToken = generateReconnectToken(); // rotate token
        beginAuthoritativeTransform(p, p.pos, p.vel, p.yaw, "reconnect");
        p.awaitingAuthoritativeTransformAck = false;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "spawn.server-reconnect-preserved", std::to_string(p.id),
            "reconnect preserved authoritative position instead of reselecting spawn",
            tick,
            nlohmann::json{{"player_id", p.id},
                           {"position", {p.pos.x, p.pos.y, p.pos.z}},
                           {"yaw_deg", glm::degrees(p.yaw)},
                           {"spawn_generation", p.spawnGeneration},
                           {"source", "reconnect-preserved"},
                           {"spawn_source", "reconnect-preserved"},
                           {"policy", "preserve-authoritative-position"},
                           {"validation", "existing-life-preserved"},
                           {"reason", "reconnect"}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    ReconnectAcceptPacket accept{};
    accept.header.type = PACKET_RECONNECT_ACCEPT;
    accept.header.tick = tick;
    accept.header.playerId = foundId;
    accept.header.transformEpoch = p.transformEpoch;
    accept.assignedPlayerId = foundId;
    accept.reliableEventSessionId = reliableGameplayEventSessionForPlayer(p);
    accept.tickRate = SERVER_TICK_RATE;
    accept.spawnGeneration = p.spawnGeneration;
    copyName(accept.approvedName, p.name);
    std::memset(accept.reconnectToken, 0, sizeof(accept.reconnectToken));
    std::strncpy(accept.reconnectToken, p.reconnectToken.c_str(), sizeof(accept.reconnectToken) - 1);
    std::memset(accept.mapId, 0, sizeof(accept.mapId));
    std::strncpy(accept.mapId, getServerMapId().c_str(), sizeof(accept.mapId) - 1);
    accept.restoredHealth = p.health;
    accept.restoredKills = p.kills;
    accept.restoredDeaths = p.deaths;
    accept.restorePx = p.pos.x;
    accept.restorePy = p.pos.y;
    accept.restorePz = p.pos.z;
    const char* reconnectRunId = std::getenv("MIMITA_RUN_ID");
    const char* reconnectBuildId = std::getenv("MIMITA_BUILD_ID");
    if (reconnectRunId)
        std::strncpy(accept.runtimeRunId, reconnectRunId, sizeof(accept.runtimeRunId) - 1);
    if (reconnectBuildId)
        std::strncpy(accept.runtimeBuildId, reconnectBuildId, sizeof(accept.runtimeBuildId) - 1);
    const int acceptCopies = resendExistingAccept ? 1 : 4;
    int acceptSendsSucceeded = 0;
    for (int i = 0; i < acceptCopies; ++i)
    {
        if (sendToSourceOrPlayer(sock, from, &p, nullptr, &accept, sizeof(accept)))
        {
            ++totalPacketsOut;
            ++acceptSendsSucceeded;
        }
    }
    logJoinStage("reconnect_accept_send",
                 acceptSendsSucceeded > 0 ? "success" : "failed",
                 acceptSendsSucceeded > 0 ? "reconnect accept sent" : "reconnect accept send failed",
                 reconnectCorrelation, tick, players.size(),
                 nlohmann::json{{"player_id", foundId},
                                {"copies_requested", acceptCopies},
                                {"copies_sent", acceptSendsSucceeded},
                                {"token_state", resendExistingAccept ? "previous" : "current"}});
    sendStoredAvatarManifestsToPlayer(sock, p, players, totalPacketsOut);

    NetworkEvents::Context context;
    context.role = "server";
    context.transport = claimedTransport && *claimedTransport != kNoServerTransport ? "ice" : "udp";
    context.connectionId = req->header.playerId;
    context.attemptId = 0;
    context.playerId = foundId;
    context.serverAddress = addressToString(from);
    NetworkEvents::emit(
        context, "network.server.reconnect.accepted", "accepted", "ok",
        resendExistingAccept ? "previous_token" : "current_token",
        "network.client.join.accepted", tick,
        nlohmann::json{{"token_fingerprint", tokenFingerprint},
                       {"token_state", resendExistingAccept ? "previous" : "current"},
                       {"slot_state", "held"},
                       {"players", players.size()},
                       {"copies", acceptCopies},
                       {"copies_sent", acceptSendsSucceeded},
                       {"previous_token_valid_ms", p.previousReconnectTokenValidUntilMs > currentMs
                           ? p.previousReconnectTokenValidUntilMs - currentMs : 0},
                       {"health", p.health},
                       {"build_id", std::getenv("MIMITA_BUILD_ID") ? std::getenv("MIMITA_BUILD_ID") : ""}},
        __FILE__, __LINE__, __FUNCTION__);

    printf("%s [SERVER RECONNECT] %s id=%u name=\"%s\" health=%d copies=%d\n",
           serverTimestamp(), resendExistingAccept ? "resent" : "accepted",
           foundId, p.name.c_str(), p.health, acceptCopies);
}

ServerPacketProcessResult processServerPacket(
    SOCKET sock,
    const TransportReceiveEvent& event,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    std::unordered_map<uint32_t, ServerNpc>& npcs,
    std::unordered_map<uint32_t, ServerProjectile>& projectiles,
    uint32_t& nextPlayerId,
    uint32_t& nextEntityId,
    uint32_t& nextProjectileId,
    const HeadlessWorld& world,
    uint32_t tick,
    uint64_t& totalPacketsIn,
    uint64_t& totalPacketsOut,
    ServerPacketStats* stats,
    DisagreementRetransmitState* retransmitState,
    ServerPlayer* authenticatedPlayer,
    ServerTransportHandle* claimedTransport,
    std::vector<uint32_t>* pendingRemovals,
    NpcSystem* npcSystem)
{
    ServerPacketProcessResult result{};
    ++totalPacketsIn;

    char buffer[2048];
    const std::string source = addressToString(event.remoteEndpoint);

    if (!event.payload || event.payloadBytes <= 0)
    {
        if (stats)
            ++stats->malformedPackets;
        DBG(Network, "%s [SERVER PACKET] rejected reason=empty-payload transport=%s connection=%llu source=%s",
               serverTimestamp(), transportKindName(event.transportKind),
               (unsigned long long)event.connectionId.value, source.c_str());
        return result;
    }

    if (event.payloadBytes < (int)sizeof(PacketHeader))
    {
        if (stats)
            ++stats->malformedPackets;
        DBG(Network, "%s [SERVER PACKET] rejected reason=too-small bytes=%d transport=%s "
               "connection=%llu source=%s minBytes=%zu\n",
               serverTimestamp(), event.payloadBytes,
               transportKindName(event.transportKind),
               (unsigned long long)event.connectionId.value,
               source.c_str(), sizeof(PacketHeader));
        return result;
    }

    if (event.payloadBytes > (int)sizeof(buffer) ||
        event.payloadBytes > MAX_GAME_DATAGRAM_BYTES)
    {
        if (stats)
            ++stats->malformedPackets;
        DBG(Network, "%s [SERVER PACKET] rejected reason=too-large bytes=%d maxBytes=%d "
               "transport=%s connection=%llu source=%s\n",
               serverTimestamp(), event.payloadBytes, MAX_GAME_DATAGRAM_BYTES,
               transportKindName(event.transportKind),
               (unsigned long long)event.connectionId.value,
               source.c_str());
        return result;
    }

    std::memcpy(buffer, event.payload, event.payloadBytes);
    PacketHeader* header = reinterpret_cast<PacketHeader*>(buffer);
    result.decoded = true;

    if (header->magic != PROTOCOL_MAGIC || header->version != PROTOCOL_VERSION)
    {
        if (stats)
            ++stats->protocolMismatches;
        DBG(Network, "%s [SERVER PACKET] rejected reason=protocol-mismatch bytes=%d "
               "transport=%s connection=%llu source=%s magic=0x%08x "
               "expectedMagic=0x%08x version=%u expectedVersion=%u type=%u\n",
               serverTimestamp(), event.payloadBytes,
               transportKindName(event.transportKind),
               (unsigned long long)event.connectionId.value,
               source.c_str(), header->magic, PROTOCOL_MAGIC,
               header->version, PROTOCOL_VERSION, header->type);
        return result;
    }

    MimitaNet::PacketRoute::record(
        MimitaNet::PacketRoute::Direction::Server, header->type, "dll",
        __FILE__);

    if (!isKnownPacketType(header->type))
    {
        if (stats)
            ++stats->unknownPacketTypes;
        Debug::warn(Debug::Category::Networking,
            "[MELEE_NET] REJECT unknown_type=%u bytes=%d player=%u serverTick=%u "
            "expectedGeneric=%u expectedLegacyKnife=%u reason=packet_gate",
            (unsigned)header->type, event.payloadBytes, header->playerId, tick,
            (unsigned)PACKET_NPC_DAMAGE_REQUEST,
            (unsigned)PACKET_SPYKNIFE_HIT_CLAIM);
        DBG(Network, "%s [SERVER PACKET] rejected reason=unknown-type bytes=%d "
               "transport=%s connection=%llu source=%s type=%u\n",
               serverTimestamp(), event.payloadBytes,
               transportKindName(event.transportKind),
               (unsigned long long)event.connectionId.value,
               source.c_str(), header->type);
        return result;
    }

    if (header->type == PACKET_NPC_DAMAGE_REQUEST ||
        header->type == PACKET_SPYKNIFE_HIT_CLAIM)
    {
        Debug::warn(Debug::Category::Networking,
            "[MELEE_NET] RECEIVED type=%u bytes=%d player=%u serverTick=%u "
            "expectedGeneric=%u expectedLegacyKnife=%u genericBatchBytes=%zu",
            (unsigned)header->type, event.payloadBytes, header->playerId, tick,
            (unsigned)PACKET_NPC_DAMAGE_REQUEST,
            (unsigned)PACKET_SPYKNIFE_HIT_CLAIM,
            sizeof(SpyKnifeContactBatchPacket));
    }

    if (stats)
        countPacketType(*stats, header->type);

    if (header->type != PACKET_HELLO)
    {
        auto it = players.find(header->playerId);
        if (it != players.end() &&
            playerOwnsConnectionSource(
                it->second, &event.remoteEndpoint, &event.connectionId))
        {
            it->second.lastHeardMs = nowMs();
        }
    }

    const TransportConnectionId* sourceConnection = &event.connectionId;
    const sockaddr_in& from = event.remoteEndpoint;
    const int bytes = event.payloadBytes;
    result.playerId = header->playerId;

    if (header->type == PACKET_HELLO)
    {
        handleHello(sock, from, buffer, bytes, players, nextPlayerId, tick,
                    totalPacketsOut, &world, sourceConnection, claimedTransport);
        result.handled = true;
        result.transportConsumed = claimedTransport && *claimedTransport == kNoServerTransport;
    }
    else if (header->type == PACKET_JOIN_REQUEST)
    {
        handleJoinRequest(sock, from, buffer, bytes, players, nextPlayerId, tick,
                          totalPacketsOut, &world, sourceConnection,
                          claimedTransport);
        result.handled = true;
        result.transportConsumed = claimedTransport && *claimedTransport == kNoServerTransport;
    }
    else if (header->type == PACKET_RECONNECT_REQUEST)
    {
        handleReconnectRequest(sock, from, buffer, bytes, players, tick,
                               totalPacketsOut, sourceConnection,
                               claimedTransport);
        result.handled = true;
        result.transportConsumed = claimedTransport && *claimedTransport == kNoServerTransport;
    }
    else if (header->type == PACKET_AVATAR_MANIFEST)
    {
        handleAvatarManifestPacket(sock, from, buffer, bytes, players,
                                   totalPacketsOut, sourceConnection);
        result.handled = true;
    }
    else if (header->type == PACKET_AVATAR_ASSET_REQUEST)
    {
        handleAvatarAssetRequestPacket(sock, from, buffer, bytes, players,
                                       totalPacketsOut, sourceConnection);
        result.handled = true;
    }
    else if (header->type == PACKET_AVATAR_ASSET_CHUNK)
    {
        handleAvatarAssetChunkPacket(sock, from, buffer, bytes, players,
                                     totalPacketsOut, sourceConnection);
        result.handled = true;
    }
    else if (header->type == PACKET_INPUT)
    {
        handleInputPacket(buffer, bytes, players, world, nextEntityId, npcs,
                          &from, tick, sourceConnection, sock, &totalPacketsOut,
                          retransmitState);
        result.handled = true;
    }
    else if (header->type == PACKET_VEHICLE_INPUT)
    {
        handleVehicleInputPacket(sock, buffer, bytes, players, &from,
                                 sourceConnection, tick, totalPacketsOut);
        result.handled = true;
    }
    else if (header->type == PACKET_VEHICLE_POSE)
    {
        handleVehiclePosePacket(buffer, bytes, players, &from,
                                sourceConnection, tick);
        result.handled = true;
    }
    else if (header->type == PACKET_VEHICLE_SEAT_REQUEST)
    {
        handleVehicleSeatRequest(sock, buffer, bytes, players, &from,
                                 sourceConnection, tick, totalPacketsOut);
        result.handled = true;
    }
    else if (header->type == PACKET_DISCONNECT)
    {
        handleDisconnect(sock, players, buffer, tick, totalPacketsOut,
                         pendingRemovals);
        result.handled = true;
    }
    else if (header->type == PACKET_SPAWN_NPC_REQUEST)
    {
        handleSpawnNpcRequestResolved(buffer, bytes, players, nextEntityId,
                                      npcs, &world);
        result.handled = true;
    }
    else if (header->type == PACKET_TELEPORT_REQUEST)
    {
        handleTeleportRequest(buffer, bytes, players, world);
        result.handled = true;
    }
    else if (header->type == PACKET_EXPLODE_REQUEST)
    {
        handleExplodeRequest(buffer, bytes, players);
        result.handled = true;
    }
    else if (header->type == PACKET_SHOT_REQUEST)
    {
        handleShotRequest(sock, from, buffer, bytes, players, world, tick,
                          totalPacketsOut, retransmitState);
        result.handled = true;
    }
    else if (header->type == PACKET_PELLET_BLAST_REQUEST)
    {
        handlePelletBlastRequest(sock, from, buffer, bytes, players, world, tick,
                                 totalPacketsOut, retransmitState);
        result.handled = true;
    }
    else if (header->type == PACKET_ATTACK_REQUEST)
    {
        handleAttackRequest(sock, from, buffer, bytes, players, npcs, projectiles,
                            nextProjectileId, world, tick, totalPacketsOut,
                            retransmitState);
        result.handled = true;
    }
    else if (header->type == PACKET_CHAT_MESSAGE)
    {
        handleChatMessage(sock, buffer, bytes, players, tick, totalPacketsOut);
        result.handled = true;
    }
    else if (header->type == PACKET_CHAT_REQUEST)
    {
        handleChatRequestV2(sock, buffer, bytes, players, tick, totalPacketsOut);
        result.handled = true;
    }
    else if (header->type == PACKET_CHAT_TYPING_STATE_REQUEST)
    {
        handleChatTypingStateRequest(sock, buffer, bytes, players, tick, totalPacketsOut);
        result.handled = true;
    }
    else if (header->type == PACKET_PING)
    {
        handlePing(sock, from, buffer, bytes, tick, authenticatedPlayer);
        result.handled = true;
    }
    else if (header->type == PACKET_RELOAD_REQUEST)
    {
        handleReloadRequest(sock, from, buffer, bytes, players, tick,
                            totalPacketsOut);
        result.handled = true;
    }
    else if (header->type == PACKET_GODBALL_STATE)
    {
        handleGodballState(sock, players, buffer, bytes);
        result.handled = true;
    }
    else if (header->type == PACKET_RAGDOLL_STATE)
    {
        handleRagdollState(sock, players, buffer, bytes);
        result.handled = true;
    }
    else if (header->type == PACKET_GODBALL_HIT_CLAIM)
    {
        Debug::warn(Debug::Category::Weapons,
            "[GODBALL_DBG] SERVER_GODBALL_DISPATCH bytes=%d playerId=%u tick=%u",
            bytes, header->playerId, tick);
        handleGodballHitClaim(sock, players, npcs, world, buffer, bytes, tick, totalPacketsOut);
        result.handled = true;
    }
    else if (header->type == PACKET_SPYKNIFE_HIT_CLAIM)
    {
        handleSpyKnifeHitClaim(sock, players, npcs, world, buffer, bytes, tick, totalPacketsOut);
        result.handled = true;
    }
    else if (header->type == PACKET_NPC_DAMAGE_REQUEST)
    {
        // The generic damage-request transport also carries the authoritative
        // physical-melee batch.  Keep the old single-request format intact for
        // existing weapons, but route the fixed-size knife batch through its
        // historical validation and shared authoritative damage path.
        const bool meleeBatch = bytes >= (int)sizeof(SpyKnifeContactBatchPacket);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "melee.contact.batch.dispatch",
            std::to_string(header->playerId),
            meleeBatch ? "routed NPC damage request to melee batch"
                       : "routed NPC damage request to legacy handler",
            tick,
            nlohmann::json{{"player_id", header->playerId},
                           {"bytes", bytes},
                           {"expected_batch_bytes",
                            (int)sizeof(SpyKnifeContactBatchPacket)},
                           {"melee_batch", meleeBatch}});
        if (meleeBatch)
        {
            Debug::warn(Debug::Category::Weapons,
                "[SPYKNIFE_NET] DISPATCH batch=1 bytes=%d player=%u serverTick=%u",
                bytes, header->playerId, tick);
            handleSpyKnifeHitClaim(sock, players, npcs, world, buffer, bytes,
                                   tick, totalPacketsOut);
        }
        else
        {
            Debug::warn(Debug::Category::Weapons,
                "[SPYKNIFE_NET] DISPATCH batch=0 genericNpcDamage=1 bytes=%d player=%u",
                bytes, header->playerId);
            handleNpcDamageRequest(sock, buffer, bytes, from, players, npcs,
                                   tick, totalPacketsOut);
        }
        result.handled = true;
    }
    else if (header->type == PACKET_SHOP_REQUEST &&
             bytes >= static_cast<int>(sizeof(RpgShopRequestPacket)))
    {
        handleShopRequest(sock, buffer, bytes, players, tick, totalPacketsOut);
        result.handled = true;
    }
    else if (header->type == PACKET_SERVER_COMMAND)
    {
        handleServerCommand(sock, from, buffer, bytes, players, npcs,
                            projectiles, tick, totalPacketsOut, npcSystem);
        result.handled = true;
    }
    else if (header->type == PACKET_PROFILE &&
             bytes >= static_cast<int>(offsetof(RpgProfileChunkPacket, payload)))
    {
        handleRpgProfileChunk(sock,
            *reinterpret_cast<const RpgProfileChunkPacket*>(buffer), bytes,
            event, authenticatedPlayer, players, tick, totalPacketsOut);
        result.handled = true;
    }
    else if (header->type == PACKET_DUEL_REMATCH_REQUEST)
    {
        // Space on the win/lose screen: start the next duel immediately.
        serverGamemodeRematchNow();
        result.handled = true;
    }
    else if (header->type == PACKET_LUAU_CLIENT_REQUEST &&
             bytes >= static_cast<int>(sizeof(LuauClientRequestPacket)))
    {
        const LuauClientRequestPacket* req =
            reinterpret_cast<const LuauClientRequestPacket*>(buffer);
        auto it = players.find(req->header.playerId);
        if (it != players.end() &&
            playerOwnsConnectionSource(it->second, &from, sourceConnection) &&
            req->requestKind == LUAU_CLIENT_REQUEST_VOTE_MAP)
        {
            const std::string mapId(
                req->mapId,
                strnlen(req->mapId, sizeof(req->mapId)));
            serverGamemodeRecordMapVote(it->first, mapId);
        }
        else
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "luau.game.map_vote_rejected",
                std::to_string(req->header.playerId),
                "client map vote request denied", tick,
                nlohmann::json{{"player_id", req->header.playerId},
                               {"request_kind", req->requestKind},
                               {"reason", "unauthorized-or-unknown-kind"}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        result.handled = true;
    }
    else if (header->type == PACKET_LUAU_SESSION_REQUEST &&
             bytes >= (int)offsetof(LuauSessionRequestPacket, data))
    {
        const LuauSessionRequestPacket* req =
            reinterpret_cast<const LuauSessionRequestPacket*>(buffer);
        auto it = players.find(req->header.playerId);
        if (it != players.end() &&
            playerOwnsConnectionSource(it->second, &from, sourceConnection) &&
            req->requestId != 0 && req->totalBytes > 0 &&
            req->totalBytes <= LUAU_SESSION_MAX_PAYLOAD_BYTES &&
            req->offset <= req->totalBytes &&
            req->chunkBytes <= sizeof(req->data) &&
            req->chunkBytes <= req->totalBytes - req->offset)
        {
            const std::string action(req->action,
                strnlen(req->action, sizeof(req->action)));
            static std::unordered_map<uint64_t, SessionReqAssembly>
                assemblies;
            const uint64_t key = (static_cast<uint64_t>(it->first) << 32) |
                                 req->requestId;
            auto& entry = assemblies[key];
            if (!entry.active || entry.action != action ||
                entry.totalBytes != req->totalBytes)
            {
                entry = SessionReqAssembly{};
                entry.active = true;
                entry.action = action;
                entry.totalBytes = req->totalBytes;
                entry.bytes.assign(req->totalBytes, 0);
                entry.received.assign(req->totalBytes, 0);
            }
            entry.lastTick = tick;
            for (uint32_t i = 0; i < req->chunkBytes; ++i)
            {
                const uint32_t at = req->offset + i;
                if (!entry.received[at])
                {
                    entry.received[at] = 1;
                    entry.bytes[at] = static_cast<char>(req->data[i]);
                    ++entry.bytesReceived;
                }
            }
            if (entry.bytesReceived >= entry.totalBytes)
            {
                const std::string payload = entry.bytes;
                const std::string completedAction = entry.action;
                const uint32_t completedId = req->requestId;
                assemblies.erase(key);
                if (completedAction == "__vote__")
                {
                    const nlohmann::json vote =
                        nlohmann::json::parse(payload, nullptr, false);
                    const uint32_t proposalId =
                        vote.is_object() && vote.contains("proposal_id") &&
                        vote["proposal_id"].is_number()
                            ? static_cast<uint32_t>(
                                  vote["proposal_id"].get<double>())
                            : 0;
                    const std::string choice =
                        vote.is_object() && vote.contains("choice") &&
                        vote["choice"].is_string()
                            ? vote["choice"].get<std::string>() : "";
                    const bool ok = LuauSession::serverCastVote(
                        it->first, proposalId, choice, tick);
                    const bool exists = players.find(req->header.playerId) !=
                                        players.end();
                    if (exists)
                    {
                        serverSendLuauSessionResultToPlayer(
                            sock, players[req->header.playerId],
                            completedId, ok, ok ? "" : "vote_rejected",
                            "{}", LuauSession::serverStateRevision(), tick,
                            totalPacketsOut);
                    }
                }
                else
                {
                    LuauSession::serverReceiveRequest(
                        it->first, completedId, completedAction, payload, tick);
                }
            }
            else if (assemblies.size() > 256)
            {
                for (auto a = assemblies.begin(); a != assemblies.end();)
                {
                    if (tick > a->second.lastTick + 600 ||
                        assemblies.size() > 256)
                        a = assemblies.erase(a);
                    else
                        ++a;
                }
            }
        }
        else
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::World, StructuredLevel::Important,
                "luau.session.request.rejected", "server",
                "invalid session request packet", tick,
                nlohmann::json{{"player", req->header.playerId},
                               {"request", req->requestId},
                               {"reason", "invalid_request_packet"}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        result.handled = true;
    }
    else if (header->type == PACKET_SPAWN_ACK &&
             bytes >= (int)sizeof(SpawnAckPacket))
    {
        handleSpawnAck(sock, buffer, bytes, players, tick);
        result.handled = true;
    }
    else if (header->type == PACKET_RELIABLE_EVENT_ACK &&
             bytes >= (int)sizeof(ReliableEventAckPacket))
    {
        handleReliableEventAck(buffer, bytes, players, &from,
                               authenticatedPlayer);
        result.handled = true;
    }
    else if (header->type == PACKET_CLIENT_MAP_READY &&
             bytes >= (int)sizeof(ClientMapReadyPacket))
    {
        const ClientMapReadyPacket* ready =
            reinterpret_cast<const ClientMapReadyPacket*>(buffer);
        if (ready->header.playerId != ready->assignedPlayerId)
        {
            printf("%s [SERVER MAP READY REJECT] reason=assignedPlayerId-mismatch "
                   "headerPlayerId=%u assignedPlayerId=%u\n",
                   serverTimestamp(), ready->header.playerId,
                   ready->assignedPlayerId);
        }
        else
        {
            auto it = players.find(ready->assignedPlayerId);
            if (it == players.end())
            {
                printf("%s [SERVER MAP READY REJECT] reason=player-not-found id=%u\n",
                       serverTimestamp(), ready->assignedPlayerId);
            }
            else if (!playerOwnsConnectionSource(
                it->second, &from, sourceConnection))
            {
                printf("%s [SERVER MAP READY REJECT] reason=connection-mismatch "
                       "id=%u transport=%s connection=%llu\n",
                       serverTimestamp(), ready->assignedPlayerId,
                       transportKindName(event.transportKind),
                       (unsigned long long)event.connectionId.value);
            }
            else
            {
                std::string readyMap = normalizeMapId(ready->mapId);
                std::string serverMap = normalizeMapId(getServerMapId());
                if (readyMap != serverMap)
                {
                    printf("%s [SERVER MAP READY REJECT] reason=map-mismatch id=%u "
                           "readyMap=%s serverMap=%s\n",
                           serverTimestamp(), ready->assignedPlayerId,
                           readyMap.c_str(), serverMap.c_str());
                }
                else if (!serverHeadlessWorldCollisionReady(world))
                {
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Network, StructuredLevel::Errors,
                        "spawn.server-map-not-ready", std::to_string(it->second.id),
                        "client map ready rejected: server collision world is not ready",
                        tick,
                        nlohmann::json{{"player_id", it->second.id},
                                       {"map", readyMap},
                                       {"triangles", world.triangles.size()},
                                       {"connected_flat_ground",
                                        world.connectedFlatGround},
                                       {"raw_base_valid", world.rawBaseValid},
                                       {"spawn_points", world.spawnPoints.size()},
                                       {"reason", "server-collision-not-ready"}},
                        __FILE__, __LINE__, __FUNCTION__);
                    printf("%s [SERVER MAP READY REJECT] reason=server-collision-not-ready "
                           "id=%u map=%s triangles=%zu\n",
                           serverTimestamp(), it->second.id, readyMap.c_str(),
                           world.triangles.size());
                }
                else if (!it->second.spawned)
                {
                    {
                        NetworkEvents::Context context;
                        context.role = "server";
                        context.transport = "udp";
                        context.connectionId = it->second.id;
                        context.playerId = it->second.id;
                        NetworkEvents::emit(
                            context, "network.server.map.ready_received",
                            "received", "ok", "client_map_ready",
                            "network.server.spawn.assigned", tick,
                            nlohmann::json{{"map", readyMap},
                                           {"connection_id", event.connectionId.value}},
                            __FILE__, __LINE__, __FUNCTION__);
                    }
                    it->second.spawned = true;
                    it->second.vel = glm::vec3(0.0f);
                    it->second.clientStateUpdated = false;
                    completeAuthoritativeSpawn(sock, it->second, true);
                    const std::string profileWorld = getServerMapId().empty()
                        ? "offline" : getServerMapId();
                    for (const auto& [ownerId, profile] :
                         RpgProfileStore::instance().sessionProfiles(profileWorld))
                        enqueueRpgProfileForPlayer(ready->assignedPlayerId, ownerId,
                                                   profile, tick, nowMs());
                    {
                        NetworkEvents::Context context;
                        context.role = "server";
                        context.transport = "udp";
                        context.connectionId = it->second.id;
                        context.playerId = it->second.id;
                        NetworkEvents::emit(
                            context, "network.server.spawn.assigned", "assigned",
                            "ok", "authoritative_spawn",
                            "network.client.spawn.applied", tick,
                            nlohmann::json{{"spawn_generation", it->second.spawnGeneration},
                                           {"map", readyMap}},
                            __FILE__, __LINE__, __FUNCTION__);
                    }
                    printf("%s [SERVER MAP READY] transport=%s connection=%llu "
                           "id=%u name=\"%s\"\n",
                           serverTimestamp(), transportKindName(event.transportKind),
                           (unsigned long long)event.connectionId.value,
                           it->second.id, it->second.name.c_str());
                }
                else
                {
                    // A map change keeps the player object alive, so the
                    // initial-spawn branch above is not entered again.  Re-arm
                    // the existing transform-epoch acknowledgement gate at
                    // the server's current map position.  This makes the
                    // client's first movement report after loading the map
                    // acknowledge the same authoritative position instead of
                    // being compared with stale client state.
                    beginAuthoritativeTransform(
                        it->second, it->second.pos, glm::vec3(0.0f),
                        it->second.yaw, "map-ready");
                    printf("%s [SERVER MAP READY] transport=%s connection=%llu "
                           "id=%u name=\"%s\" rearmedTransformEpoch=%u "
                           "position=(%.2f,%.2f,%.2f)\n",
                           serverTimestamp(), transportKindName(event.transportKind),
                           (unsigned long long)event.connectionId.value,
                           it->second.id, it->second.name.c_str(),
                           (unsigned)it->second.transformEpoch,
                           it->second.pos.x, it->second.pos.y, it->second.pos.z);
                }
                // Non-host clients receive the authoritative authored config
                // on every map-ready so a late join sees the same live edit.
                serverSendMapConfigSnapshotToPlayer(sock, it->second,
                                                    totalPacketsOut);
                // R-LUAU-REMOTE-01 / R-LUAU-PROMPT-01: a joining client
                // receives the hosted project's client scripts and the
                // script interaction targets on the same map-ready edge.
                serverSendLuauClientProjectToPlayer(
                    sock, it->second, tick, totalPacketsOut);
                serverSendLuauInteractionsToPlayer(sock, it->second, tick,
                                                   totalPacketsOut);
                serverGamemodeSendLuauMapVoteToPlayer(sock, it->second, tick,
                                                      totalPacketsOut);
                serverGamemodeSendLuauWeaponDefinitionsToPlayer(
                    sock, it->second, tick, totalPacketsOut);
            }
        }
        result.handled = true;
    }
    else
    {
        if (stats)
            ++stats->unknownPacketTypes;
        DBG(Network, "%s [SERVER PACKET] rejected reason=unsupported-or-short type=%u "
               "bytes=%d transport=%s connection=%llu source=%s\n",
               serverTimestamp(), header->type, bytes,
               transportKindName(event.transportKind),
               (unsigned long long)event.connectionId.value,
               source.c_str());
    }

    return result;
}

void beginAuthoritativeTransform(ServerPlayer& player,
    const glm::vec3& position, const glm::vec3& velocity, float yaw,
    const char* reason)
{
    player.pos = position;
    player.vel = velocity;
    player.yaw = yaw;
    player.actorCollisionPreviousPos = position;
    player.hasActorCollisionPreviousPos = true;
    player.actorCollisionChanged = false;
    ++player.transformEpoch;
    player.awaitingAuthoritativeTransformAck = true;
    player.authoritativeTransformPosition = position;
    player.authoritativeTransformEpoch = player.transformEpoch;
    player.authoritativeTransformAssignedMs = nowMs();
    player.clientStateUpdated = false;

    // Reset accepted-client-state tracking for the new transform
    player.lastAcceptedClientPosition = position;
    player.lastAcceptedClientVelocity = velocity;
    player.lastAcceptedClientTransformMs = nowMs();
    player.hasAcceptedClientTransform = true;
    resetServerMovementForAuthoritativeLifecycle(
        player, makeCurrentRuntimeMovementConfig());

    // Hard-reset broadcast interpolation: spawn/respawn/teleport must snap to
    // the authoritative position, never lerp across the discontinuity.
    player.broadcastPosition = position;
    player.broadcastVelocity = velocity;
    player.hasBroadcastTransform = true;
    player.hasInterpSegment = false;
    player.interpFromPos = position;
    player.interpToPos = position;
    player.interpToTick = 0;
    player.interpDurationTicks = 2;
    player.interpSegmentStartTick = 0;

    printf("%s [SERVER AUTHORITATIVE TRANSFORM] playerId=%u reason=%s "
           "epoch=%u position=(%.2f,%.2f,%.2f) awaitingAck=1\n",
           serverTimestamp(), player.id, reason,
           (unsigned)player.transformEpoch,
           position.x, position.y, position.z);
}

void beginAuthoritativeTeleport(ServerPlayer& player,
    const glm::vec3& position, float yaw, const char* reason,
    uint16_t invulnerabilityTicks)
{
    beginAuthoritativeTransform(player, position, glm::vec3(0.0f), yaw, reason);
    player.onGround = false;
    player.teleportInvulnerabilityTicks = invulnerabilityTicks;
    if (invulnerabilityTicks > 0)
    {
        player.dead = false;
        player.health = player.maxHealth > 0 ? player.maxHealth : serverMaxHp();
        player.movement.movementEnabled = true;
    }
}

std::string generateReconnectToken()
{
    static const char chars[] = "abcdefghijklmnopqrstuvwxyz0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    static std::mt19937 rng((unsigned int)std::chrono::steady_clock::now().time_since_epoch().count());
    std::uniform_int_distribution<int> dist(0, 61);
    std::string token;
    for (int i = 0; i < 24; ++i)
        token += chars[dist(rng)];
    return token;
}

// ── VIP style sync: broadcast a player's full style to all clients ──
// Animation is never sent; clients render the shift locally from their own
// tick. Style data is static and only travels once per join/change.
void broadcastVipStyleEvent(SOCKET sock,
                            const ServerPlayer& target,
                            const std::unordered_map<uint32_t, ServerPlayer>& players,
                            uint32_t tick,
                            uint64_t& totalPacketsOut)
{
    VipStyleEventPacket packet{};
    packet.header.type = PACKET_VIP_STYLE_EVENT;
    packet.header.tick = tick;
    packet.header.playerId = target.id;
    packet.playerId = target.id;
    packet.styleEpoch = target.vipStyleEpoch;

    MimitaVip::VipStyleDetail detail = target.vipStyleDetail;
    if (!detail.valid())
    {
        // Free / no style: broadcast an empty style so clients clear any stale
        // style carried over from a previous appearance.
        packet.styleKind = MimitaVip::VIP_STYLE_NONE;
        packet.colorCount = 0;
    }
    else
    {
        packet.styleKind = detail.styleKind;
        packet.animation = detail.animation;
        packet.direction = detail.direction;
        packet.rainbowSpeed = detail.rainbowSpeed;
        uint8_t* colorBytes = reinterpret_cast<uint8_t*>(packet.colors);
        packet.colorCount = MimitaVip::copyStyleDetailToWire(
            detail, packet.styleKind, packet.animation, packet.direction,
            packet.rainbowSpeed, colorBytes);
    }

    for (const auto& kv : players)
    {
        const bool ok = serverSendToPlayer(sock, kv.second, &packet, sizeof(packet));
        if (!ok)
            printf("%s [NET TX ERROR] broadcastVipStyleEvent failed id=%u error=%d\n",
                   serverTimestamp(), kv.first, WSAGetLastError());
        ++totalPacketsOut;
    }
}

void buildAndSendSnapshot(SOCKET sock,
                          const std::unordered_map<uint32_t, ServerPlayer>& players,
                          const std::unordered_map<uint32_t, ServerNpc>& npcs,
                          uint32_t tick, uint64_t& totalPacketsOut)
{
    const auto snapshotStart = std::chrono::steady_clock::now();
    // Build compact entity list
    CompactEntityData entities[SERVER_CHUNKED_SNAPSHOT_ENTITY_CAPACITY];
    uint32_t entityCount = 0;
    std::unordered_set<uint32_t> snapshotEntityIds;
    uint32_t duplicateEntityIds = 0;
    uint32_t duplicateEntityIdSample = 0;
    uint8_t duplicateEntityTypeSample = ENTITY_NONE;

    auto claimSnapshotId = [&](uint32_t entityId, uint8_t entityType) {
        if (entityId == 0)
            return true;
        if (!snapshotEntityIds.insert(entityId).second) {
            if (duplicateEntityIds++ == 0) {
                duplicateEntityIdSample = entityId;
                duplicateEntityTypeSample = entityType;
            }
            return false;
        }
        return true;
    };

    for (const auto& kv : players)
    {
        if (entityCount >= SERVER_CHUNKED_SNAPSHOT_ENTITY_CAPACITY)
            break;
        if (!kv.second.spawned)
        {
            static std::unordered_map<uint32_t, uint64_t> lastSkipLogMs;
            uint64_t nowSkip = nowMs();
            uint64_t& lastLog = lastSkipLogMs[kv.first];
            if (nowSkip - lastLog >= 1000)
            {
                printf("%s [SERVER SNAPSHOT SKIP] playerId=%u reason=not-spawned "
                       "connected=1 lastHeardAgoMs=%llu mapReadyReceived=0 serverMap=%s\n",
                       serverTimestamp(), kv.first,
                       (unsigned long long)(nowSkip - kv.second.lastHeardMs),
                       getServerMapId().c_str());
                lastLog = nowSkip;
            }
            continue;
        }
        if (!claimSnapshotId(kv.first, ENTITY_PLAYER))
            continue;
        entities[entityCount++] = compactEntityFromSnapshot(makePlayerEntity(kv.second));
    }
    for (const auto& kv : npcs)
    {
        if (entityCount >= SERVER_CHUNKED_SNAPSHOT_ENTITY_CAPACITY)
            break;
        if (!claimSnapshotId(kv.first, ENTITY_NPC))
            continue;
        entities[entityCount++] = compactEntityFromSnapshot(makeNpcEntity(kv.second));
    }
    if (duplicateEntityIds > 0)
    {
        static uint64_t lastDuplicateReportMs = 0;
        const uint64_t nowDuplicateMs = nowMs();
        if (nowDuplicateMs - lastDuplicateReportMs >= 1000) {
            lastDuplicateReportMs = nowDuplicateMs;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Errors,
                "server.snapshot.duplicate-entity", "snapshot-build",
                "duplicate snapshot entity id dropped to keep the snapshot valid",
                tick,
                {{"duplicate_count", duplicateEntityIds},
                 {"entity_id", duplicateEntityIdSample},
                 {"entity_type", duplicateEntityTypeSample},
                 {"snapshot_entity_count", entityCount}},
                __FILE__, __LINE__, __FUNCTION__);
            Debug::error(Debug::Category::Networking,
                "[SNAPSHOT DUPLICATE] tick=%u dropped=%u first_id=%u type=%u\n",
                tick, duplicateEntityIds, duplicateEntityIdSample,
                (unsigned)duplicateEntityTypeSample);
        }
    }

    if (tick % 120 == 0)
    {
        printf("%s [SERVER SNAPSHOT BUILD] tick=%u entities=%u\n",
               serverTimestamp(), tick, entityCount);
    }

    // Build chunks from compact entities
    std::vector<std::vector<uint8_t>> chunks;
    if (!buildSnapshotChunks(entities, entityCount, tick, 0, chunks))
    {
        printf("%s [SERVER SNAPSHOT] chunk build failed for tick=%u\n",
               serverTimestamp(), tick);
        return;
    }

    if (tick % 120 == 0)
    {
        printf("%s [SERVER SNAPSHOT CHUNKS] tick=%u chunks=%zu maxChunkBytes=%zu\n",
               serverTimestamp(), tick, chunks.size(),
               chunks.empty() ? 0 : chunks[0].size());

        uint32_t npcEntities = 0;
        uint32_t npcEmptyAvatars = 0;
        uint32_t npcLongAvatars = 0;
        std::unordered_map<std::string, uint32_t> npcAvatarCounts;
        for (uint32_t i = 0; i < entityCount; ++i)
        {
            if (entities[i].entityType != ENTITY_NPC)
                continue;
            ++npcEntities;
            const size_t avatarBytes = strnlen_s(
                entities[i].avatarName, sizeof(entities[i].avatarName));
            if (avatarBytes == 0)
                ++npcEmptyAvatars;
            if (avatarBytes >= MAX_AVATAR_NAME_BYTES - 1)
                ++npcLongAvatars;
            ++npcAvatarCounts[std::string(entities[i].avatarName, avatarBytes)];
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "server.npc-avatar.snapshot-summary", "server-npc-avatar",
            "authoritative NPC avatar identities entering snapshot chunks", tick,
            { {"snapshot_tick", tick},
              {"entity_count", entityCount},
              {"npc_count", npcEntities},
              {"npc_empty_avatar_count", npcEmptyAvatars},
              {"npc_name_at_wire_limit_count", npcLongAvatars},
              {"npc_avatar_wire_limit", MAX_AVATAR_NAME_BYTES - 1},
              {"chunk_count", chunks.size()},
              {"max_chunk_bytes", chunks.empty() ? 0 : chunks[0].size()},
              {"snapshot_entity_capacity", SERVER_CHUNKED_SNAPSHOT_ENTITY_CAPACITY},
              {"snapshot_chunk_entity_capacity", SNAPSHOT_CHUNK_MAX_ENTITIES},
              {"avatar_field_capacity_bytes", MAX_AVATAR_NAME_BYTES} },
            __FILE__, __LINE__, __FUNCTION__);
    }

    // Previous complete snapshot redundancy. With several chunks, a single
    // lost datagram otherwise leaves the whole tick incomplete.
    static std::vector<std::vector<uint8_t>> gPreviousChunks;
    static uint32_t gPreviousTick = 0;
    mimita_network_policy::SnapshotPolicyV1 policy{};
    policy.version = mimita_network_policy::ABI_VERSION;
    policy.structSize = sizeof(policy);
    policy.tick = tick;
    policy.chunkCount = static_cast<uint32_t>(chunks.size());
    policy.entityCount = entityCount;
    policy.playerCount = static_cast<uint32_t>(players.size());
    std::uint64_t queueBytes = 0;
    for (const std::vector<uint8_t>& chunk : chunks)
        queueBytes += chunk.size();
    policy.queueBytes = queueBytes;
    policy.queueChunks = static_cast<std::uint32_t>(chunks.size());
    policy.redundancyCopies = chunks.size() > 1 ? 0 : 1;
    policy.resendPrevious = 1;
    policy.partialKeepalive = 1;
    policy.maxBufferedTicks = 8;
    policy.maxAvatarQueueChunks = 2048;
    ModuleHost::instance().networkSnapshotPolicy(&policy);
    const int redundancyCopies = std::clamp(policy.redundancyCopies, 0, 3);
    const bool resendPrevious = policy.resendPrevious != 0;
    const std::vector<std::vector<uint8_t>>* previous =
        (resendPrevious && gPreviousTick != 0) ? &gPreviousChunks : nullptr;

    static uint64_t lastSnapshotEventMs = 0;
    const uint64_t snapshotEventNow = nowMs();
    const uint64_t snapshotEventInterval = (uint64_t)std::max(
        100.0, NetworkingConfig::instance().data()
                   .observability.snapshotDiagnosticsIntervalMs);
    const bool capturePeerSends =
        snapshotEventNow - lastSnapshotEventMs >= snapshotEventInterval;
    nlohmann::json peerSends = capturePeerSends
        ? nlohmann::json::array() : nlohmann::json();

    uint64_t sentChunks = 0;
    uint64_t failedChunks = 0;
    uint64_t sentBytes = 0;
    const auto sendPayload = [&](const std::vector<uint8_t>& payload,
                                 const ServerPlayer& sp,
                                 uint64_t& peerSentChunks,
                                 uint64_t& peerFailedChunks,
                                 uint64_t& peerSentBytes) {
        const bool sent =
            serverSendToPlayer(sock, sp, payload.data(), payload.size());
        if (sent)
        {
            ++totalPacketsOut;
            ++sentChunks;
            sentBytes += payload.size();
            ++peerSentChunks;
            peerSentBytes += payload.size();
        }
        else
        {
            ++failedChunks;
            ++peerFailedChunks;
        }
    };

    const auto sendStart = std::chrono::steady_clock::now();
    for (const auto& kv : players)
    {
        uint64_t peerSentChunks = 0;
        uint64_t peerFailedChunks = 0;
        uint64_t peerSentBytes = 0;
        std::vector<std::vector<uint8_t>> peerChunks;
        const std::vector<std::vector<uint8_t>>* sendChunks = &chunks;
        if (LuauSession::serverHasVisibilityScopes())
        {
            CompactEntityData filtered[SERVER_CHUNKED_SNAPSHOT_ENTITY_CAPACITY];
            uint32_t filteredCount = 0;
            for (uint32_t i = 0; i < entityCount; ++i)
            {
                const CompactEntityData& entity = entities[i];
                const bool self = entity.entityType == ENTITY_PLAYER &&
                    entity.networkEntityId == kv.first;
                if (self ||
                    LuauSession::serverActorVisibleToPlayer(
                        kv.first, entity.networkEntityId))
                {
                    if (filteredCount < SERVER_CHUNKED_SNAPSHOT_ENTITY_CAPACITY)
                        filtered[filteredCount++] = entity;
                }
            }
            if (entityCount > 0 && filteredCount == 0)
                continue;
            if (!buildSnapshotChunks(filtered, filteredCount, tick, 0,
                                     peerChunks))
                continue;
            sendChunks = &peerChunks;
        }
        if (previous && sendChunks == &chunks)
            for (const auto& chunk : *previous)
                sendPayload(chunk, kv.second, peerSentChunks,
                            peerFailedChunks, peerSentBytes);
        for (int copy = 0; copy <= redundancyCopies; ++copy)
            for (const auto& chunk : *sendChunks)
                sendPayload(chunk, kv.second, peerSentChunks,
                            peerFailedChunks, peerSentBytes);
        if (capturePeerSends)
        {
            const ServerPlayer& player = kv.second;
            peerSends.push_back({
                {"player_id", kv.first},
                {"transport_kind", transportKindName(
                    player.hasConnectionId
                        ? player.connectionId.kind : TransportKind::Udp)},
                {"transport_handle_bound",
                 player.transportHandle != kNoServerTransport},
                {"spawned", player.spawned},
                {"connection_stale", player.connectionStale},
                {"sent_chunks", peerSentChunks},
                {"failed_chunks", peerFailedChunks},
                {"sent_bytes", peerSentBytes}});
        }
        if (tick % 120 == 0)
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "server.npc-avatar.snapshot-send", std::to_string(kv.first),
                "snapshot chunks queued for client", tick,
                { {"client_id", kv.first},
                  {"snapshot_tick", tick},
                  {"chunk_count", chunks.size()},
                  {"redundant_chunk_sent", previous != nullptr},
                  {"redundancy_copies", redundancyCopies},
                  {"entity_count", entityCount} },
                __FILE__, __LINE__, __FUNCTION__);
    }
    const uint64_t sendUs = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now() - sendStart).count());
    {
        if (capturePeerSends)
        {
            lastSnapshotEventMs = snapshotEventNow;
            NetworkEvents::Context context;
            context.role = "server";
            context.transport = players.empty() ? "none" : "mixed";
            context.connectionId = 0;
            NetworkEvents::emit(
                context, "network.server.snapshot.build", "built", "ok",
                "snapshot_window", "network.server.snapshot.send", tick,
                nlohmann::json{{"snapshot_tick", tick},
                               {"players", players.size()},
                               {"npcs", npcs.size()},
                               {"entity_count", entityCount},
                               {"chunk_count", chunks.size()},
                               {"snapshot_bytes", queueBytes},
                               {"sent_chunks", sentChunks},
                               {"failed_chunks", failedChunks},
                               {"sent_bytes", sentBytes},
                               {"peer_sends", peerSends}},
                __FILE__, __LINE__, __FUNCTION__);
            NetworkEvents::emit(
                context, "network.server.snapshot.send", "sent",
                failedChunks == 0 ? "ok" : "degraded",
                failedChunks == 0 ? "snapshot_sent" : "snapshot_send_failed",
                "network.client.snapshot.received", tick,
                nlohmann::json{{"snapshot_tick", tick},
                               {"chunk_count", chunks.size()},
                               {"sent_chunks", sentChunks},
                               {"failed_chunks", failedChunks},
                               {"sent_bytes", sentBytes},
                               {"peer_sends", peerSends}},
                __FILE__, __LINE__, __FUNCTION__);
            NetworkEvents::emit(
                context, "network.metrics.window", "window", "ok",
                "metrics_window", "network.metrics.window", tick,
                nlohmann::json{{"window_ms", snapshotEventInterval},
                               {"role", "server"},
                               {"transport", context.transport},
                               {"players", players.size()},
                               {"npcs", npcs.size()},
                               {"entity_count", entityCount},
                               {"chunk_count", chunks.size()},
                               {"packets_out_total", totalPacketsOut},
                               {"snapshot_bytes", queueBytes},
                               {"sent_chunks", sentChunks},
                               {"failed_chunks", failedChunks}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    if (!chunks.empty())
    {
        gPreviousChunks = chunks;
        gPreviousTick = tick;
    }

    const uint64_t totalUs = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now() - snapshotStart).count());
    const uint64_t prepareUs = totalUs > sendUs ? totalUs - sendUs : 0;
    static auto lastSlowSnapshotDiagnostic =
        std::chrono::steady_clock::time_point{};
    const auto diagnosticNow = std::chrono::steady_clock::now();
    if (totalUs >= 100000 &&
        (lastSlowSnapshotDiagnostic ==
             std::chrono::steady_clock::time_point{} ||
         diagnosticNow - lastSlowSnapshotDiagnostic >=
             std::chrono::seconds(1)))
    {
        lastSlowSnapshotDiagnostic = diagnosticNow;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Performance, StructuredLevel::Important,
            "performance.server-snapshot-breakdown", "server-snapshot",
            "slow snapshot phase split between build and peer send", tick,
            nlohmann::json{{"total_us", totalUs}, {"prepare_us", prepareUs},
                           {"send_us", sendUs}, {"players", players.size()},
                           {"npcs", npcs.size()}, {"entities", entityCount},
                           {"chunks", chunks.size()},
                           {"sent_chunks", sentChunks},
                           {"failed_chunks", failedChunks}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    // Best-effort reliability for VIP styles: re-broadcast every few seconds so
    // a lost style event is recovered without an explicit request/ack cycle.
    if (tick % 360 == 0)
    {
        for (const auto& kv : players)
        {
            if (kv.second.vipStyleEpoch != 0)
                broadcastVipStyleEvent(sock, kv.second, players, tick, totalPacketsOut);
        }
    }
}

// ── Send disagreement event to all connected players ─────────────────
void sendDisagreementToAll(SOCKET sock,
                           const std::unordered_map<uint32_t, ServerPlayer>& players,
                           DisagreementReason reason,
                           uint32_t eventId,
                           uint32_t relatedSerial,
                           uint32_t sourcePlayerId,
                           uint32_t targetPlayerId,
                           glm::vec3 position,
                           glm::vec3 correction,
                           const char* description,
                           uint32_t tick,
                           uint64_t& totalPacketsOut,
                           DisagreementRetransmitState* retransmitState)
{
    DisagreementPacket packet{};
    packet.header.type = PACKET_DISAGREEMENT;
    packet.header.tick = tick;
    packet.reason = (uint8_t)reason;
    packet.eventId = eventId;
    packet.relatedSerial = relatedSerial;
    packet.sourcePlayerId = sourcePlayerId;
    packet.targetPlayerId = targetPlayerId;
    packet.posX = position.x;
    packet.posY = position.y;
    packet.posZ = position.z;
    packet.correctionX = correction.x;
    packet.correctionY = correction.y;
    packet.correctionZ = correction.z;
    std::memset(packet.description, 0, sizeof(packet.description));
    if (description)
        std::strncpy(packet.description, description, sizeof(packet.description) - 1);

    printf("%s [SERVER DISAGREEMENT SEND] eventId=%u shotSerial=%u shooter=%u target=%u "
           "reason=%u pos=(%.1f,%.1f,%.1f) correction=(%.1f,%.1f,%.1f) desc=\"%s\" players=%zu\n",
           serverTimestamp(), eventId, relatedSerial, sourcePlayerId, targetPlayerId,
           (unsigned)reason,
           position.x, position.y, position.z,
           correction.x, correction.y, correction.z,
           description ? description : "",
           players.size());

    for (const auto& kv : players)
    {
        const bool ok = serverSendToPlayer(sock, kv.second, &packet, sizeof(packet));
        if (!ok)
            printf("%s [NET TX ERROR] sendDisagreementToAll failed id=%u error=%d\n",
                   serverTimestamp(), kv.first, WSAGetLastError());
        ++totalPacketsOut;
    }

    // Queue for best-effort retransmission over the next few ticks
    if (retransmitState)
    {
        for (int i = 0; i < DISAGREEMENT_RETRANSMIT_MAX; ++i)
        {
            if (!retransmitState->events[i].active)
            {
                retransmitState->events[i].packet = packet;
                retransmitState->events[i].retransmitsLeft = DISAGREEMENT_RETRANSMIT_TICKS;
                retransmitState->events[i].active = true;
                break;
            }
        }
    }
}

// ── Retransmit pending disagreements (best-effort reliability) ────────
void tickDisagreementRetransmit(SOCKET sock,
                                const std::unordered_map<uint32_t, ServerPlayer>& players,
                                DisagreementRetransmitState& state,
                                uint64_t& totalPacketsOut)
{
    for (int i = 0; i < DISAGREEMENT_RETRANSMIT_MAX; ++i)
    {
        PendingDisagreement& pd = state.events[i];
        if (!pd.active)
            continue;

        printf("%s [SERVER DISAGREEMENT SEND] eventId=%u attempt=%d recipients=%zu "
               "reason=%u\n",
               serverTimestamp(), pd.packet.eventId,
               DISAGREEMENT_RETRANSMIT_TICKS - pd.retransmitsLeft + 1,
               players.size(), (unsigned)pd.packet.reason);

        for (const auto& kv : players)
        {
            serverSendToPlayer(sock, kv.second, &pd.packet, sizeof(pd.packet));
            ++totalPacketsOut;
        }

        --pd.retransmitsLeft;
        if (pd.retransmitsLeft <= 0)
            pd.active = false;
    }
}

// ── Reload result cache (idempotent retries) ─────────────────────────
// The client retries reload requests like attacks; on a duplicate the server
// re-sends the original result instead of silently dropping it.
struct CachedReloadResult {
    uint32_t playerId = 0;
    uint32_t spawnGeneration = 0;
    uint32_t requestId = 0;
    uint8_t accepted = 0;
    uint8_t reason = 0;
    int32_t magazineAmmo = 0;
    int32_t reserveAmmo = 0;
    uint64_t reloadCompleteTick = 0;
    uint64_t nextAllowedFireTick = 0;
    uint8_t reloading = 0;
    uint32_t stateRevision = 0;
    uint16_t weaponDefNetworkId = 0;
    bool valid = false;
};
static CachedReloadResult s_reloadCache[64];
static uint8_t s_reloadCacheNext = 0;

static void cacheReloadResult(const ServerPlayer& player, const ReloadRequestPacket* req,
    uint8_t accepted, uint8_t reason, int32_t mag, int32_t reserve,
    uint64_t reloadCompleteTick, uint64_t nextAllowedFireTick,
    uint8_t reloading, uint32_t stateRevision)
{
    auto& slot = s_reloadCache[s_reloadCacheNext];
    slot.playerId = player.id;
    slot.spawnGeneration = req->spawnGeneration;
    slot.requestId = req->requestId;
    slot.accepted = accepted;
    slot.reason = reason;
    slot.magazineAmmo = mag;
    slot.reserveAmmo = reserve;
    slot.reloadCompleteTick = reloadCompleteTick;
    slot.nextAllowedFireTick = nextAllowedFireTick;
    slot.reloading = reloading;
    slot.stateRevision = stateRevision;
    slot.weaponDefNetworkId = req->weaponDefNetworkId;
    slot.valid = true;
    s_reloadCacheNext = (s_reloadCacheNext + 1) % 64;
}

static bool lookupCachedReloadResult(const ServerPlayer& player, const ReloadRequestPacket* req,
    ReloadResultPacket& out)
{
    for (int i = 0; i < 64; ++i)
    {
        const auto& c = s_reloadCache[i];
        if (!c.valid) continue;
        if (c.playerId == player.id && c.spawnGeneration == req->spawnGeneration &&
            c.requestId == req->requestId)
        {
            out.header.type = PACKET_RELOAD_RESULT;
            out.header.playerId = player.id;
            out.requestId = req->requestId;
            out.spawnGeneration = req->spawnGeneration;
            out.accepted = c.accepted;
            out.reason = c.reason;
            out.magazineAmmo = c.magazineAmmo;
            out.reserveAmmo = c.reserveAmmo;
            out.reloadCompleteTick = c.reloadCompleteTick;
            out.nextAllowedFireTick = c.nextAllowedFireTick;
            out.reloading = c.reloading;
            out.stateRevision = c.stateRevision;
            out.weaponDefNetworkId = c.weaponDefNetworkId;
            return true;
        }
    }
    return false;
}

// ── Reload request (client ammo adopted, idempotent retries) ─────────
void handleReloadRequest(SOCKET sock, const sockaddr_in& from, const char* buffer, int bytes,
                          std::unordered_map<uint32_t, ServerPlayer>& players,
                          uint32_t tick, uint64_t& totalPacketsOut)
{
    (void)totalPacketsOut;
    if (bytes < (int)sizeof(ReloadRequestPacket))
        return;

    const ReloadRequestPacket* req = reinterpret_cast<const ReloadRequestPacket*>(buffer);

    auto it = players.find(req->header.playerId);
    if (it == players.end() || !sameAddress(it->second.addr, from))
        return;

    ServerPlayer& p = it->second;
    const std::string* wepId = weaponIdForDefNetworkId(req->weaponDefNetworkId);
    if (!wepId)
        return;

    // ── Idempotent cache hit: retry re-sends the original result ──
    {
        ReloadResultPacket cached;
        if (lookupCachedReloadResult(p, req, cached))
        {
            Debug::log(Debug::Category::Weapons, "[RELOAD CACHE HIT] playerId=%u requestId=%u accepted=%d reason=%d\n",
                       p.id, req->requestId, (int)cached.accepted, (int)cached.reason);
            serverSendToPlayer(sock, p, &cached, sizeof(cached));
            return;
        }
    }

    Debug::log(Debug::Category::Weapons, "[RELOAD REQUEST RX] playerId=%u requestId=%u spawnGen=%u weapon=%s tick=%u mag=%d res=%d\n",
               p.id, req->requestId, req->spawnGeneration, wepId->c_str(), tick,
               req->magazineAmmo, req->reserveAmmo);

    // Validate spawn generation
    if (req->spawnGeneration != p.spawnGeneration)
    {
        Debug::log(Debug::Category::Weapons, "[RELOAD] playerId=%u stale spawnGeneration req=%u cur=%u\n",
                   p.id, req->spawnGeneration, p.spawnGeneration);
        return;
    }

    // Validate spawn state
    if (p.spawnState != ServerPlayer::Active)
    {
        Debug::log(Debug::Category::Weapons, "[RELOAD] playerId=%u spawnState not Active — rejected\n", p.id);
        return;
    }

    auto rtIt = p.weaponRuntimes.find(*wepId);
    if (rtIt == p.weaponRuntimes.end() || !rtIt->second.initialized)
        return;

    ServerPlayer::ServerWeaponRuntime& rt = rtIt->second;
    const WeaponDefinition* def = WeaponRegistry::instance().get(*wepId);

    // ── Adopt client-authoritative ammo ────────────────────────────
    // The client owns its clip; take its numbers so the "mag full"/"no
    // reserve" checks below can never fire on a drifted informational copy.
    if (req->magazineAmmo >= 0)
        rt.magazineAmmo = req->magazineAmmo;
    if (req->reserveAmmo >= 0)
        rt.reserveAmmo = req->reserveAmmo;

    ReloadResultPacket result{};
    result.header.type = PACKET_RELOAD_RESULT;
    result.header.tick = tick;
    result.header.playerId = p.id;
    result.requestId = req->requestId;
    result.spawnGeneration = req->spawnGeneration;
    result.weaponDefNetworkId = req->weaponDefNetworkId;

    if (p.dead)
    {
        result.accepted = 0;
        result.reason = 2;
        Debug::log(Debug::Category::Weapons, "[RELOAD] playerId=%u dead — rejected\n", p.id);
    }
    else if (rt.magazineAmmo >= (def ? def->magazineSize : 999))
    {
        result.accepted = 0;
        result.reason = 3;
        Debug::log(Debug::Category::Weapons, "[RELOAD] playerId=%u magazine already full (%d/%d)\n",
                   p.id, rt.magazineAmmo, def ? def->magazineSize : -1);
    }
    else if (rt.reserveAmmo <= 0)
    {
        result.accepted = 0;
        result.reason = 4;
        Debug::log(Debug::Category::Weapons, "[RELOAD] playerId=%u no reserve ammo\n", p.id);
    }
    else if (rt.reloading)
    {
        // Already reloading — accept but report current state
        result.accepted = 1;
        result.reason = 5; // already reloading
        Debug::log(Debug::Category::Weapons, "[RELOAD] playerId=%u already reloading — report current state\n", p.id);
    }
    else
    {
        rt.reloading = true;
        float reloadTime = def ? def->reloadTime : 0.55f;
        uint32_t reloadTicks = (uint32_t)std::ceil(reloadTime * 60.0f);
        rt.reloadCompleteTick = tick + reloadTicks;
        rt.stateRevision++;
        result.accepted = 1;
        result.reason = 0;
        Debug::log(Debug::Category::Weapons, "[RELOAD ACCEPT] playerId=%u weapon=%s reloadTicks=%u completeTick=%llu stateRev=%u ammo=%d/%d\n",
                   p.id, wepId->c_str(), reloadTicks, (unsigned long long)rt.reloadCompleteTick,
                   rt.stateRevision, rt.magazineAmmo, rt.reserveAmmo);
    }

    result.magazineAmmo = rt.magazineAmmo;
    result.reserveAmmo = rt.reserveAmmo;
    result.reloadCompleteTick = rt.reloadCompleteTick;
    result.nextAllowedFireTick = rt.nextAllowedFireTick;
    result.reloading = rt.reloading ? 1 : 0;
    result.stateRevision = rt.stateRevision;

    // Cache so a retry re-sends this exact result, then send to this player only
    cacheReloadResult(p, req, result.accepted, result.reason,
                      result.magazineAmmo, result.reserveAmmo,
                      result.reloadCompleteTick, result.nextAllowedFireTick,
                      result.reloading, result.stateRevision);
    serverSendToPlayer(sock, p, &result, sizeof(result));
}

// ── Spawn acknowledgement ────────────────────────────────────────────
void handleSpawnAck(SOCKET sock, const char* buffer, int bytes,
                     std::unordered_map<uint32_t, ServerPlayer>& players,
                     uint32_t tick)
{
    if (bytes < (int)sizeof(SpawnAckPacket))
        return;
    const SpawnAckPacket* ack = reinterpret_cast<const SpawnAckPacket*>(buffer);
    auto it = players.find(ack->header.playerId);
    if (it == players.end())
        return;

    ServerPlayer& p = it->second;

    // A matching ack (same generation + epoch) proves the client received the
    // spawn sync. Whether we are still AwaitingSpawnAck or already Active, the
    // server re-sends SpawnActivated so the client's reliable ack retry always
    // terminates — a dropped SpawnActivated can never leave the player wedged.
    const bool generationMatches = ack->spawnGeneration == p.spawnGeneration;
    const bool epochMatches = ack->transformEpoch == p.transformEpoch;
    const bool matchesLifecycle = generationMatches && epochMatches;

    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network, StructuredLevel::Important,
        "server.actor.spawn_ack.received", std::to_string(p.id),
        "client spawn acknowledgement received", tick,
        nlohmann::json{{"actor_id", p.id},
                       {"received_spawn_generation", ack->spawnGeneration},
                       {"received_transform_epoch", ack->transformEpoch},
                       {"server_spawn_generation", p.spawnGeneration},
                       {"server_transform_epoch", p.transformEpoch},
                       {"matches_lifecycle", matchesLifecycle},
                       {"spawn_state", static_cast<int>(p.spawnState)}},
        __FILE__, __LINE__, __FUNCTION__);

    // The generation identifies the life. The transform epoch can advance
    // between the spawn packet leaving the server and the ack arriving because
    // a respawn/teleport boundary ran in that window. In that case the ack still
    // proves the client received the correct life; accept it and let the
    // activation/snapshot path reconcile the newer transform epoch. Reject only
    // a different generation.
    if (!generationMatches)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Errors,
            "server.actor.spawn_ack.rejected", std::to_string(p.id),
            "spawn acknowledgement generation does not match the current life", tick,
            nlohmann::json{{"actor_id", p.id},
                           {"reason", "generation_mismatch"},
                           {"received_spawn_generation", ack->spawnGeneration},
                           {"received_transform_epoch", ack->transformEpoch},
                           {"server_spawn_generation", p.spawnGeneration},
                           {"server_transform_epoch", p.transformEpoch},
                           {"spawn_state", static_cast<int>(p.spawnState)}},
            __FILE__, __LINE__, __FUNCTION__);
        Debug::log(Debug::Category::Weapons, "[SPAWN ACK REJECT] playerId=%u recvGen=%u recvEpoch=%u expectGen=%u expectEpoch=%u state=%d\n",
                   p.id, ack->spawnGeneration, ack->transformEpoch, p.spawnGeneration, p.transformEpoch, (int)p.spawnState);
        return;
    }
    if (!epochMatches)
    {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "server.actor.spawn_ack.epoch_drift", std::to_string(p.id),
            "spawn ack matched the life but used an older transform epoch", tick,
            nlohmann::json{{"actor_id", p.id},
                           {"received_spawn_generation", ack->spawnGeneration},
                           {"received_transform_epoch", ack->transformEpoch},
                           {"server_spawn_generation", p.spawnGeneration},
                           {"server_transform_epoch", p.transformEpoch},
                           {"spawn_state", static_cast<int>(p.spawnState)}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    if (p.spawnState == ServerPlayer::AwaitingSpawnAck)
    {
        p.spawnState = ServerPlayer::Active;
        resetServerMovementForAuthoritativeLifecycle(
            p, makeCurrentRuntimeMovementConfig());
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "server.actor.spawn_activated", std::to_string(p.id),
            "player spawn acknowledged and activated", tick,
            nlohmann::json{{"actor_id", p.id},
                           {"spawn_generation", p.spawnGeneration},
                           {"transform_epoch", p.transformEpoch},
                           {"spawn_state", static_cast<int>(p.spawnState)}},
            __FILE__, __LINE__, __FUNCTION__);
        Debug::log(Debug::Category::Weapons, "[SPAWN ACK ACCEPT] playerId=%u spawnGen=%u epoch=%u — now Active\n",
                   p.id, ack->spawnGeneration, ack->transformEpoch);
    }
    else if (p.spawnState == ServerPlayer::Active)
    {
        // Duplicate matching ACK after already Active — re-send the
        // confirmation so the client's retry loop terminates.
        Debug::log(Debug::Category::Weapons, "[SPAWN ACK] playerId=%u spawnGen=%u epoch=%u — already Active, re-confirming\n",
                   p.id, ack->spawnGeneration, ack->transformEpoch);
    }
    else
    {
        // Not spawned yet (or in an unexpected state): nothing to confirm.
        return;
    }

    // Send SpawnActivated confirmation (also serves as the retry reply).
    SpawnActivatedPacket act{};
    act.header.type = PACKET_SPAWN_ACTIVATED;
    act.header.tick = tick;
    act.header.playerId = p.id;
    act.spawnGeneration = p.spawnGeneration;
    act.transformEpoch = p.transformEpoch;
    act.serverTick = tick;
    serverSendToPlayer(sock, p, &act, sizeof(act));
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Network, StructuredLevel::Important,
        "server.actor.spawn_activated.sent", std::to_string(p.id),
        "spawn activation confirmation sent", tick,
        nlohmann::json{{"actor_id", p.id},
                       {"spawn_generation", act.spawnGeneration},
                       {"transform_epoch", act.transformEpoch},
                       {"server_tick", act.serverTick}},
        __FILE__, __LINE__, __FUNCTION__);
    Debug::log(Debug::Category::Weapons, "[SPAWN ACTIVATED SEND] playerId=%u spawnGen=%u epoch=%u\n",
               p.id, act.spawnGeneration, act.transformEpoch);
}

} // namespace MimitaNet
