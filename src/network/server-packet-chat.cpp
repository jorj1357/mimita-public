// 08 03 2026, 17 20
// Build-fix note: keep this translation unit explicitly rebuildable because it
// owns the server chat/command symbols consumed by server-packets.cpp.
/* purpose
* Handles server-side chat packet validation, rate limiting, and broadcast events.
* Copies verified server player identity metadata into accepted chat messages.
* Keeps chat moderation and gameplay command handling close to packet dispatch.
* DOES NOT render chat UI, verify website entitlements, or mutate account records.
* DOES NOT trust client-provided account ids or VIP appearance data.
* DOES NOT own NPC combat, projectile, or movement packet handling.
*/
#include "network/schema/packet-session.h"
#include "network/server-player.h"
#include "network/server-npc.h"
#include "network/schema/packet-ids.h"
#include "config.h"
#include "network/server.h"
#include "devtools/terminal.h"
#include "network/vehicle-seat-policy.h"
#include "rpg/rpg-profile-store.h"
#if defined(MIMITA_GAME_DLL)
#include "game/transport-bridge-module.h"
#endif
#include "persistence/persistence-emit.h"
#include "network/server-gamemode.h"
#include "procedural/procedural-world.h"
#include "network/multiplayer-context.h"
#include "network/network-events.h"
#include "network/chat-rate-limiter.h"
#include "vehicles/rocketsim-backend.h"
#include "vehicles/vehicle-script-capabilities.h"
#include "vehicles/vehicle-system.h"
#include "void-death/void-death.h"
#include "config/networking-config.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "luau/luau-script-host.h"
#include "worldproject/world-project-store.h"
#include "map/map-catalog.h"
#include "network/community-server-config.h"
#include "gamemode/gamemode.h"
#include "gamemode/arena-ball.h"
#include "npc/npc-difficulty-config.h"
#include "npc/npc.h"
#include "perf/npc-cpu-probe.h"
#include "combat/weapon-registry.h"
#include "network/network-weapons.h"
#include "physics/movement/movement-step.h"
#include "physics/physical-entity.h"
#include "vehicles/vehicle-system.h"
#include "vehicles/vehicle-test-driver.h"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include "devtools/scenario-server-playback.h"
#include "devtools/scenario-server-recorder.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <random>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <sstream>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

namespace {
bool devLoopbackSuperadminEnabled(SOCKET sock)
{
    const char* processRole = std::getenv("MIMITA_PROCESS_ROLE");
    const char* runMetadata = std::getenv("MIMITA_RUN_METADATA");
    if (!processRole || std::string(processRole) != "server" ||
        !runMetadata || !*runMetadata)
        return false;
    sockaddr_in localAddress{};
    int addressLength = sizeof(localAddress);
    if (getsockname(sock, reinterpret_cast<sockaddr*>(&localAddress),
                    &addressLength) == SOCKET_ERROR ||
        localAddress.sin_family != AF_INET ||
        ntohl(localAddress.sin_addr.s_addr) != INADDR_LOOPBACK)
        return false;
    try
    {
        std::ifstream input("config/dev-superadmin.local.json");
        if (!input) return false;
        const auto config = nlohmann::json::parse(input);
        return config.is_object() && config.value("enabled", false) &&
            config.value("scope", std::string()) == "dev_loop_localhost" &&
            !config.value("password", std::string()).empty();
    }
    catch (...) { return false; }
}

bool devLoopbackSuperadminPasswordMatches(SOCKET sock,
                                         const std::string& supplied)
{
    if (!devLoopbackSuperadminEnabled(sock)) return false;
    try
    {
        std::ifstream input("config/dev-superadmin.local.json");
        const auto config = nlohmann::json::parse(input);
        const std::string expected = config.value("password", std::string());
        return !expected.empty() && supplied == expected;
    }
    catch (...) { return false; }
}

bool isDevSuperadminCommand(const std::string& command)
{
    return command == "adminadmin" || command.rfind("adminadmin ", 0) == 0;
}

// R-ADMIN-AUTH-01: server-owned admin password authority. The launch env
// override wins over the committed (disabled-by-default) config file. The
// loopback dev gate is evaluated by devLoopbackSuperadminPasswordMatches.
struct ServerAdminPasswordAuthority
{
    bool enabled = false;
    std::string password;
    std::string source;
};

ServerAdminPasswordAuthority readServerAdminPasswordAuthority()
{
    ServerAdminPasswordAuthority authority;
    const char* envPassword = std::getenv("MIMITA_ADMIN_PASSWORD");
    if (envPassword && *envPassword)
    {
        authority.enabled = true;
        authority.password = envPassword;
        authority.source = "env";
        return authority;
    }
    try
    {
        std::ifstream input("config/network/admin.json");
        if (!input) return authority;
        const auto config = nlohmann::json::parse(input);
        if (!config.is_object() || !config.value("enabled", false))
            return authority;
        const std::string password = config.value("password", std::string());
        if (password.empty()) return authority;
        authority.enabled = true;
        authority.password = password;
        authority.source = "config";
    }
    catch (...) {}
    return authority;
}

bool serverAdminPasswordMatches(SOCKET sock, const std::string& supplied,
                                std::string& source)
{
    if (supplied.empty()) return false;
    if (devLoopbackSuperadminPasswordMatches(sock, supplied))
    {
        source = "loopback";
        return true;
    }
    const ServerAdminPasswordAuthority authority =
        readServerAdminPasswordAuthority();
    if (!authority.enabled) return false;
    source = authority.source;
    return supplied == authority.password;
}

const char* serverAdminPasswordRejectReason(SOCKET sock)
{
    if (devLoopbackSuperadminEnabled(sock)) return "wrong_password";
    return readServerAdminPasswordAuthority().enabled ? "wrong_password"
                                                      : "disabled";
}

constexpr int kAdminAttemptLimit = 5;
constexpr uint64_t kAdminAttemptWindowMs = 60000;

bool adminAttemptAllowed(uint32_t playerId)
{
    static std::unordered_map<uint32_t, std::deque<uint64_t>> attemptsByPlayer;
    const uint64_t nowMs = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
    auto& attempts = attemptsByPlayer[playerId];
    while (!attempts.empty() &&
           nowMs - attempts.front() > kAdminAttemptWindowMs)
        attempts.pop_front();
    if (static_cast<int>(attempts.size()) >= kAdminAttemptLimit)
        return false;
    attempts.push_back(nowMs);
    return true;
}
}

// Global chat rate limiter instance
static ChatRateLimiter gChatRateLimiter;

namespace MimitaNet {

void broadcastServerChatMessage(
    SOCKET sock,
    std::unordered_map<uint32_t, ServerPlayer>& players,
    uint32_t tick,
    uint64_t& totalPacketsOut,
    const char* message)
{
    static uint64_t nextServerMessageId = 1000000;

    ChatMessageEventPacket event{};
    event.header.type = PACKET_CHAT_MESSAGE_EVENT;
    event.header.tick = tick;
    event.header.playerId = 0;
    event.requestId = 0;
    event.messageId = nextServerMessageId++;
    event.serverTick = tick;
    event.utcUnixMilliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    event.senderEntityId = 0;
    event.senderAccountId = 0;
    event.senderType = 1; // Server
    event.channel = 0;
    std::strncpy(event.senderName, "server", sizeof(event.senderName) - 1);
    std::strncpy(event.utf8Message, message, sizeof(event.utf8Message) - 1);

    uint32_t eventId = nextReliableGameplayEventId();
    event.eventId = eventId;
    for (auto& kv : players)
    {
        uint32_t session = reliableGameplayEventSessionForPlayer(kv.second);
        queueReliableGameplayEventToPlayer(sock, kv.second, &event, sizeof(event),
                                           eventId, session, totalPacketsOut);
    }
}

void handleChatMessage(SOCKET sock, const char* buffer, int bytes,
                       std::unordered_map<uint32_t, ServerPlayer>& players,
                       uint32_t tick, uint64_t& totalPacketsOut)
{
    if (bytes < (int)sizeof(ChatPacket))
        return;
    ChatPacket* chat = const_cast<ChatPacket*>(reinterpret_cast<const ChatPacket*>(buffer));
    auto it = players.find(chat->header.playerId);
    if (it == players.end())
        return;

    chat->header.tick = tick;
    printf("%s [CHAT] %s: %s\n", serverTimestamp(),
           it->second.name.c_str(), chat->text);

    for (const auto& playerEntry : players)
    {
        if (playerEntry.first == chat->header.playerId)
            continue;
        serverSendToPlayer(sock, playerEntry.second, chat, sizeof(ChatPacket));
        ++totalPacketsOut;
    }
}

void handleChatRequestV2(SOCKET sock, const char* buffer, int bytes,
                          std::unordered_map<uint32_t, ServerPlayer>& players,
                          uint32_t tick, uint64_t& totalPacketsOut)
{
    if (bytes < (int)sizeof(ChatRequestPacket))
        return;
    const ChatRequestPacket* req = reinterpret_cast<const ChatRequestPacket*>(buffer);
    auto it = players.find(req->header.playerId);
    if (it == players.end())
        return;

    // Retries of a request already accepted must not create a second message.
    // Re-send the cached event to the requesting player so its retry loop can
    // terminate even if the first reliable event copy was lost.
    if (req->requestId != 0 && it->second.hasCachedChatEvent &&
        it->second.lastChatRequestId == req->requestId)
    {
        ChatMessageEventPacket retry = it->second.cachedChatEvent;
        uint32_t session = reliableGameplayEventSessionForPlayer(it->second);
        queueReliableGameplayEventToPlayer(sock, it->second, &retry, sizeof(retry),
                                           retry.eventId, session, totalPacketsOut);
        return;
    }

    // Validate message is not empty
    const char* msg = req->utf8Message;
    // Skip leading whitespace
    while (*msg && (*msg == ' ' || *msg == '\t' || *msg == '\n' || *msg == '\r'))
        ++msg;
    if (!*msg)
    {
        // Send rejection to sender only
        ChatMessageEventPacket reject{};
        reject.header.type = PACKET_CHAT_MESSAGE_EVENT;
        reject.header.tick = tick;
        reject.header.playerId = req->header.playerId;
        reject.requestId = req->requestId;
        reject.messageId = 0;
        reject.serverTick = tick;
        reject.senderType = 1; // Server
        reject.senderEntityId = 0;
        reject.senderAccountId = 0;
        std::strncpy(reject.utf8Message, "u cant send nothing, silly!", sizeof(reject.utf8Message) - 1);
        std::strncpy(reject.senderName, "server", sizeof(reject.senderName) - 1);
        serverSendToPlayer(sock, it->second, &reject, sizeof(reject));
        ++totalPacketsOut;
        return;
    }

    // Rate limit check
    uint64_t remainingTicks = 0;
    if (!gChatRateLimiter.canSend(req->header.playerId, tick, &remainingTicks))
    {
        ChatMessageEventPacket reject{};
        reject.header.type = PACKET_CHAT_MESSAGE_EVENT;
        reject.header.tick = tick;
        reject.header.playerId = req->header.playerId;
        reject.requestId = req->requestId;
        reject.messageId = 0;
        reject.serverTick = tick;
        reject.senderType = 1; // Server
        reject.senderEntityId = 0;
        reject.senderAccountId = 0;
        std::snprintf(reject.utf8Message, sizeof(reject.utf8Message),
                      "too fast! u have %llu ticks left before u can chat again",
                      (unsigned long long)remainingTicks);
        std::strncpy(reject.senderName, "server", sizeof(reject.senderName) - 1);
        serverSendToPlayer(sock, it->second, &reject, sizeof(reject));
        ++totalPacketsOut;
        return;
    }

    gChatRateLimiter.recordSend(req->header.playerId, tick);

    Debug::log(Debug::Category::Chat,
               "[CHAT SERVER RECEIVED] player=%u len=%zu tick=%u\n",
               req->header.playerId, std::strlen(msg), tick);

    // Build accepted message event
    static uint64_t nextMessageId = 1;
    ChatMessageEventPacket event{};
    event.header.type = PACKET_CHAT_MESSAGE_EVENT;
    event.header.tick = tick;
    event.header.playerId = req->header.playerId;
    event.requestId = req->requestId;
    event.messageId = nextMessageId++;
    event.serverTick = tick;
    event.utcUnixMilliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    event.senderEntityId = req->header.playerId;
    event.senderAccountId = it->second.accountId;
    event.senderType = 0; // Player
    event.channel = 0; // Global
    std::strncpy(event.senderName, it->second.name.c_str(), sizeof(event.senderName) - 1);
    std::strncpy(event.utf8Message, msg, sizeof(event.utf8Message) - 1);
    Debug::log(Debug::Category::Chat, "[CHAT V2 ACCEPT] messageId=%llu player=%s tick=%u\n",
               (unsigned long long)event.messageId, it->second.name.c_str(), tick);

    // Broadcast to all players (including sender for confirmation) via reliable queue
    uint32_t eventId = nextReliableGameplayEventId();
    event.eventId = eventId;
    it->second.lastChatRequestId = req->requestId;
    it->second.cachedChatEvent = event;
    it->second.hasCachedChatEvent = true;
    for (auto& playerEntry : players)
    {
        uint32_t session = reliableGameplayEventSessionForPlayer(playerEntry.second);
        queueReliableGameplayEventToPlayer(sock, playerEntry.second, &event, sizeof(event),
                                           eventId, session, totalPacketsOut);
    }
    Debug::log(Debug::Category::Chat,
               "[CHAT SERVER BROADCAST] messageId=%llu recipients=%zu\n",
               (unsigned long long)event.messageId, players.size());
}

void handleChatTypingStateRequest(SOCKET sock, const char* buffer, int bytes,
                                   std::unordered_map<uint32_t, ServerPlayer>& players,
                                   uint32_t tick, uint64_t& totalPacketsOut)
{
    if (bytes < (int)sizeof(ChatTypingStateRequestPacket))
        return;
    const ChatTypingStateRequestPacket* req =
        reinterpret_cast<const ChatTypingStateRequestPacket*>(buffer);
    auto it = players.find(req->header.playerId);
    if (it == players.end())
        return;

    ChatTypingStateEventPacket event{};
    event.header.type = PACKET_CHAT_TYPING_STATE_EVENT;
    event.header.tick = tick;
    event.header.playerId = req->header.playerId;
    event.playerId = req->header.playerId;
    event.isTyping = req->isTyping;
    event.serverTick = tick;

    for (auto& kv : players)
    {
        if (kv.first == req->header.playerId)
            continue;
        serverSendToPlayer(sock, kv.second, &event, sizeof(event));
        ++totalPacketsOut;
    }
}

void handleNpcDamageRequest(SOCKET sock, const char* buffer, int bytes,
                            const sockaddr_in& from,
                            std::unordered_map<uint32_t, ServerPlayer>& players,
                            std::unordered_map<uint32_t, ServerNpc>& npcs,
                            uint32_t tick, uint64_t& totalPacketsOut)
{
    if (bytes < (int)sizeof(NpcDamageRequestPacket))
        return;
    const NpcDamageRequestPacket* req =
        reinterpret_cast<const NpcDamageRequestPacket*>(buffer);
    auto shooterIt = players.find(req->header.playerId);
    if (shooterIt == players.end() ||
        !sameAddress(shooterIt->second.addr, from))
        return;

    auto npcIt = npcs.find(req->npcEntityId);
    if (npcIt == npcs.end())
    {
        printf("%s [NET NPC DAMAGE] shooter=%u npcId=%u accepted=0 reason=npc-not-found\n",
               serverTimestamp(), req->header.playerId, req->npcEntityId);
        return;
    }

    ServerNpc& target = npcIt->second;
    const int clamped = std::clamp((int)req->damage, 1, 200);
    // R-REWARD-SHARE-01: this legacy request path is the multiplayer owner for
    // client-confirmed NPC damage (melee / pellet batches), so it records the
    // same contribution the shared contact sink does.
    serverRecordNpcDamageContribution(target.entityId, target.transformEpoch,
        req->header.playerId, clamped);
    target.health -= clamped;
    // R-UPGRADE-EXPLOSIVE-01: an owned explosive shotgun applies its authored
    // radial blast at the pellet's claimed hit point.
    if (std::string(networkWeaponTypeName(req->weapon)) == "shotgun")
        serverApplyExplosiveShotgunBlast(req->header.playerId,
            glm::vec3(req->hitX, req->hitY, req->hitZ), target.entityId,
            ENTITY_NPC, players, npcs, tick, sock, totalPacketsOut);
    const bool killed = target.health <= 0;
    if (killed)
    {
        target.health = 0;
        const char* weaponId = networkWeaponTypeName(req->weapon);
        std::string weaponDisplayName = weaponId;
        if (const WeaponDefinition* definition = WeaponRegistry::instance().get(weaponId))
            weaponDisplayName = definition->displayName.empty()
                ? definition->id : definition->displayName;
        glm::vec3 killerPos = shooterIt != players.end()
            ? shooterIt->second.pos : glm::vec3(req->originX, req->originY, req->originZ);
        serverGamemodeRecordKill(sock, players, &npcs,
            req->header.playerId, ENTITY_PLAYER, target.entityId, ENTITY_NPC,
            weaponId, weaponDisplayName, req->header.tick,
            killerPos, target.pos, tick, totalPacketsOut);
        printf("%s [NET NPC KILL] shooter=%u npcId=%u name=\"%s\"\n",
               serverTimestamp(), req->header.playerId,
               target.entityId, target.name.c_str());
        {
            const ServerGamemodeState& gms = serverGamemodeState();
            const auto shooterIt = players.find(req->header.playerId);
            DBG(Network,
                "KILL_EVENT_ENQUEUE type=PLAYER_KILLS_NPC killerPlayerId=%u killerName=\"%s\" "
                "victimNpcId=%u victimNpcName=\"%s\" weaponId=\"%s\" weaponDisplay=\"%s\" "
                "clientTick=%u serverCode=\"%s\" gamemode=\"%s\" matchMode=\"%s\" "
                "phase=%d mapOnly=%d enabled=%d",
                req->header.playerId,
                shooterIt != players.end() ? shooterIt->second.name.c_str() : "unknown",
                target.entityId, target.name.c_str(),
                weaponId, weaponDisplayName.c_str(),
                req->header.tick, getServerCoordinatorCode().c_str(),
                gms.communityMode.c_str(), gms.matchMode.c_str(),
                (int)gms.phase, (int)gms.mapOnly, (int)gms.enabled);
        }
        // Heal the shooter to their role-resolved life maximum.
        auto shooterIt = players.find(req->header.playerId);
        if (shooterIt != players.end())
            shooterIt->second.health = shooterIt->second.maxHealth > 0
                ? shooterIt->second.maxHealth : serverMaxHp();
    }

    const glm::vec3 origin(req->originX, req->originY, req->originZ);
    const glm::vec3 hit(req->hitX, req->hitY, req->hitZ);
    const glm::vec3 dir(req->dirX, req->dirY, req->dirZ);
    const glm::vec3 normal(req->normalX, req->normalY, req->normalZ);
    broadcastNpcDamageEvent(
        sock, players, tick, totalPacketsOut, req->header.playerId,
        target, clamped, killed, origin, hit, dir, normal, req->weapon);
}

static bool serverAdminAccessEnabled(const ServerPlayer& player)
{
    return player.adminCommandsEnabled;
}

static void serverStopOngoingAdminModes(ServerPlayer& player)
{
    player.flyEnabled = false;
    player.flySpeedMultiplier = 1.0f;
}

static std::vector<ServerPlayer*> liveAdminPlayerList(
    std::unordered_map<uint32_t, ServerPlayer>& players)
{
    std::vector<ServerPlayer*> list;
    list.reserve(players.size());
    for (auto& entry : players)
        if (!entry.second.connectionStale)
            list.push_back(&entry.second);
    std::sort(list.begin(), list.end(), [](const ServerPlayer* a, const ServerPlayer* b) {
        if (a->isHost != b->isHost) return a->isHost;
        return a->id < b->id;
    });
    return list;
}

static std::string formatAdminPlayerList(const std::vector<ServerPlayer*>& list)
{
    std::string out;
    for (std::size_t i = 0; i < list.size(); ++i)
    {
        const ServerPlayer& p = *list[i];
        std::string entry = std::to_string(i + 1) + "=" + p.name;
        if (p.isHost) entry += "(host)";
        else if (p.adminCommandsGranted) entry += "(granted)";
        if (p.adminCommandsEnabled) entry += "[admin]";
        const std::string separator = i == 0 ? "" : " ";
        if (out.size() + separator.size() + entry.size() > 225)
        {
            out += " ...";
            break;
        }
        out += separator + entry;
    }
    return out.empty() ? "no connected players" : out;
}

static bool parseAdminPlayerNumber(const std::string& text, std::size_t& outIndex)
{
    if (text.empty() || text.find_first_not_of("0123456789") != std::string::npos)
        return false;
    try
    {
        const unsigned long long value = std::stoull(text);
        if (value == 0 || value > 100000) return false;
        outIndex = static_cast<std::size_t>(value - 1);
        return true;
    }
    catch (...)
    {
        return false;
    }
}

namespace {

struct TrainingRequest
{
    uint64_t id = 0;
    uint32_t playerId = 0;
    std::string command;
    uint32_t tick = 0;
};

struct TrainingPermissionState
{
    bool initialized = false;
    bool enabled = true;
    uint64_t nextRequestId = 1;
    std::unordered_map<uint32_t, bool> sessionAllowed;
    std::unordered_set<uint32_t> sessionDenied;
    std::unordered_map<uint32_t, TrainingRequest> pendingByPlayer;
    std::unordered_map<uint64_t, TrainingRequest> pendingById;
};

TrainingPermissionState& trainingPermissions()
{
    static TrainingPermissionState state;
    if (!state.initialized) {
        state.initialized = true;
        std::ifstream input("config/rl/training.json");
        if (input) {
            try {
                const auto json = nlohmann::json::parse(input);
                if (json.contains("permissions") &&
                    json["permissions"].contains("enabled"))
                    state.enabled =
                        json["permissions"]["enabled"].get<bool>();
            } catch (...) {
            }
        }
        state.enabled =
            std::getenv("MIMITA_TRAINING_DISABLED") == nullptr &&
            state.enabled;
    }
    return state;
}

nlohmann::json loadTrainingParameters()
{
    std::ifstream input("config/rl/training.json");
    if (input) {
        try {
            return nlohmann::json::parse(input);
        } catch (...) {
        }
    }
    return nlohmann::json::object();
}

bool hasTrainingPrefix(const std::string& command, const char* prefix)
{
    const std::size_t length = std::strlen(prefix);
    return command.size() >= length &&
           command.compare(0, length, prefix) == 0 &&
           (command.size() == length || command[length] == ' ');
}

bool isTrainingAction(const std::string& command)
{
    static const char* kPrefixes[] = {
        "va_ball_pass", "va_ball_reset", "va_ball_set", "va_air_dribble",
        "va_take_possession", "va_defend_shot"};
    for (const char* prefix : kPrefixes) {
        const std::size_t length = std::strlen(prefix);
        if (command.compare(0, length, prefix) == 0 &&
            (command.size() == length || command[length] == ' '))
            return true;
    }
    return false;
}

std::string applyTrainingAction(ServerPlayer& player,
                                const std::string& command, uint32_t tick)
{
    PhysicalEntity* ball = ArenaBall::find();
    VehicleState* vehicle =
        VehicleSystem::instance().find(player.seatedVehicleId);
    PhysicalEntity* car = vehicle
        ? PhysicalEntitySystem::instance().find(vehicle->entityId) : nullptr;
    if (!ball || !vehicle || !car)
        return "rejected: no seated car or arena ball";

    const auto params = loadTrainingParameters();
    RocketSimBackend& backend = RocketSimBackend::instance();
    std::string error;

    if (hasTrainingPrefix(command, "va_ball_reset")) {
        const auto& map = MapConfigRegistry::instance().current();
        if (!backend.setBallTrainingState(
                *ball, map.arena.ball.spawn, glm::quat(1, 0, 0, 0),
                glm::vec3(0.0f), glm::vec3(0.0f), error))
            return "rejected: " + error;
        return "applied: va_ball_reset";
    }

    if (hasTrainingPrefix(command, "va_ball_set")) {
        float values[9] = {};
        if (std::sscanf(command.c_str(),
                        "va_ball_set %f %f %f %f %f %f %f %f %f",
                        &values[0], &values[1], &values[2], &values[3],
                        &values[4], &values[5], &values[6], &values[7],
                        &values[8]) != 9)
            return "rejected: malformed va_ball_set";
        if (!backend.setBallTrainingState(
                *ball, {values[0], values[1], values[2]},
                ball->orientation, {values[3], values[4], values[5]},
                {values[6], values[7], values[8]}, error))
            return "rejected: " + error;
        return "applied: va_ball_set";
    }

    if (hasTrainingPrefix(command, "va_ball_pass")) {
        uint32_t requestTick = 0;
        float px = 0, py = 0, pz = 0, vx = 0, vy = 0, vz = 0;
        const int parsed = std::sscanf(
            command.c_str(), "va_ball_pass %u %f %f %f %f %f %f",
            &requestTick, &px, &py, &pz, &vx, &vy, &vz);
        const glm::vec3 carPosition = parsed == 7
            ? glm::vec3(px, py, pz) : glm::vec3(car->transform[3]);
        const glm::vec3 carVelocity = parsed == 7
            ? glm::vec3(vx, vy, vz) : glm::vec3(car->velocity);
        const ArenaBall::BallPassPlan plan = ArenaBall::planPass(
            glm::vec3(ball->transform[3]), carPosition, carVelocity);
        if (!backend.setBallTrainingState(*ball, glm::vec3(ball->transform[3]),
                                          ball->orientation, plan.velocity,
                                          plan.spin, error))
            return "rejected: " + error;
        return "applied: va_ball_pass";
    }

    if (hasTrainingPrefix(command, "va_air_dribble")) {
        const auto& wall = params.contains("wallSetup")
            ? params["wallSetup"] : nlohmann::json::object();
        const int mode = wall.value("wallMode", 3);
        const float wallY = 40.54f;
        bool positiveWall = true;
        if (mode == 2)
            positiveWall = ball->transform[3].y >= 0.0f;
        else if (mode == 3) {
            const uint32_t seed = wall.value(
                "seed", static_cast<uint32_t>(tick));
            positiveWall = (seed & 1u) == 0;
        }
        const float y = positiveWall ? wallY : -wallY;
        const float sign = positiveWall ? 1.0f : -1.0f;
        const float ballRadius = std::max(ball->halfExtents.x, 0.01f);
        const float ballZ = wall.value("ballHeight", 3.0f);
        const float ballClimb = wall.value("ballClimbSpeed", 5.5f);
        const float carZ = wall.value("carHeight", 1.2f);
        const float carClimb = wall.value("carClimbSpeed", 5.0f);
        const float carDepth = std::max(car->halfExtents.z, 0.02f);
        const glm::vec3 ballPosition(
            wall.value("ballX", 0.0f), y - sign * ballRadius, ballZ);
        const glm::vec3 ballVelocity(0.0f, 0.0f, ballClimb);
        const glm::vec3 ballSpin(-6.0f, 0.0f, 0.0f);
        // +X forward is world +Z, local up is toward the field from the wall.
        const glm::quat wallRotation = glm::normalize(glm::quat_cast(
            glm::mat3(glm::vec3(0, 0, 1),
                      glm::vec3(-sign, 0, 0),
                      glm::vec3(0, -sign, 0))));
        const glm::vec3 carPosition(
            wall.value("carX", 0.0f), y - sign * (carDepth + 0.02f), carZ);
        if (!backend.setBallTrainingState(*ball, ballPosition,
                                          ball->orientation, ballVelocity,
                                          ballSpin, error))
            return "rejected: " + error;
        if (!backend.setCarTrainingState(*vehicle, *car, carPosition,
                                         wallRotation,
                                         glm::vec3(0.0f, 0.0f, carClimb),
                                         glm::vec3(0.0f), true, error))
            return "rejected: " + error;
        if (auto profile = VehicleSystem::instance().profileFor(*vehicle))
            vehicle->boostCharge = profile->boost.max;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "arena.air_dribble.setup", std::to_string(vehicle->id),
            "host-approved authoritative wall air-dribble setup applied",
            tick,
            {{"vehicle_id", vehicle->id}, {"wall_y", y},
             {"wall_mode", mode}, {"positive_wall", positiveWall},
             {"seed", wall.value("seed", static_cast<uint32_t>(tick))},
             {"ball_position", {ballPosition.x, ballPosition.y, ballPosition.z}},
             {"car_position", {carPosition.x, carPosition.y, carPosition.z}}},
            __FILE__, __LINE__, __FUNCTION__);
        return "applied: va_air_dribble";
    }

    if (hasTrainingPrefix(command, "va_take_possession")) {
        const auto& p = params.contains("possession")
            ? params["possession"] : nlohmann::json::object();
        const float forward = p.value("forwardOffset", 1.0f);
        const float lateral = p.value("lateralOffset", 0.0f);
        const float vertical = p.value("verticalOffset", 0.0f);
        const glm::vec3 carPosition(car->transform[3]);
        const glm::vec3 forwardDir = glm::normalize(
            glm::vec3(car->orientation * glm::vec3(0.0f, 1.0f, 0.0f)));
        const glm::vec3 rightDir = glm::normalize(
            glm::vec3(car->orientation * glm::vec3(1.0f, 0.0f, 0.0f)));
        const glm::vec3 position = carPosition + forwardDir * forward +
                                   rightDir * lateral +
                                   glm::vec3(0.0f, 0.0f, vertical);
        glm::vec3 angVel(0.0f);
        if (p.contains("angularVelocity") && p["angularVelocity"].is_array() &&
            p["angularVelocity"].size() >= 3)
            angVel = glm::vec3(p["angularVelocity"][0].get<float>(),
                               p["angularVelocity"][1].get<float>(),
                               p["angularVelocity"][2].get<float>());
        const float clearance = glm::length(position - carPosition) -
                                (std::max(ball->halfExtents.x, 0.01f) + 0.8f);
        if (!backend.setBallTrainingState(*ball, position, ball->orientation,
                                          glm::vec3(car->velocity), angVel,
                                          error))
            return "rejected: " + error;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "arena.training.possession", std::to_string(vehicle->id),
            "authoritative possession placement applied", tick,
            {{"vehicle_id", vehicle->id},
             {"ball_position", {position.x, position.y, position.z}},
             {"clearance_estimate_m", clearance}},
            __FILE__, __LINE__, __FUNCTION__);
        return "applied: va_take_possession";
    }

    if (hasTrainingPrefix(command, "va_defend_shot")) {
        const auto& p = params.contains("defendShot")
            ? params["defendShot"] : nlohmann::json::object();
        const float speed = p.value("shotSpeed", 24.0f);
        const float height = p.value("targetHeight", 1.5f);
        const auto& map = MapConfigRegistry::instance().current();
        const glm::vec3 playerPos = glm::vec3(car->transform[3]);
        const ArenaGoalConfig* nearest = nullptr;
        float best = std::numeric_limits<float>::max();
        for (const ArenaGoalConfig& goal : map.arena.goals) {
            if (!goal.enabled) continue;
            const float d = glm::length(goal.center - playerPos);
            if (d < best) { best = d; nearest = &goal; }
        }
        if (!nearest) return "rejected: no enabled goal region";
        glm::vec3 target = nearest->center;
        target.z = height;
        const glm::vec3 ballPos(ball->transform[3]);
        glm::vec3 dir = target - ballPos;
        const float distance = std::max(glm::length(dir), 0.01f);
        const glm::vec3 velocity = dir / distance * speed;
        glm::vec3 spin(0.0f);
        if (p.contains("spin") && p["spin"].is_array() &&
            p["spin"].size() >= 3)
            spin = glm::vec3(p["spin"][0].get<float>(),
                             p["spin"][1].get<float>(),
                             p["spin"][2].get<float>());
        if (!backend.setBallTrainingState(*ball, ballPos, ball->orientation,
                                          velocity, spin, error))
            return "rejected: " + error;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "arena.training.defend_shot", nearest->id,
            "authoritative defend shot applied toward nearest goal",
            tick, {{"goal_id", nearest->id},
                   {"velocity", {velocity.x, velocity.y, velocity.z}},
                   {"speed_mps", speed}},
            __FILE__, __LINE__, __FUNCTION__);
        return "applied: va_defend_shot";
    }
    return "rejected: unknown training action";
}

} // namespace

void handleServerCommand(SOCKET sock, const sockaddr_in& from,
                         const char* buffer, int bytes,
                         std::unordered_map<uint32_t, ServerPlayer>& players,
                         std::unordered_map<uint32_t, ServerNpc>& npcs,
                         std::unordered_map<uint32_t, ServerProjectile>& projectiles,
                         uint32_t tick, uint64_t& totalPacketsOut,
                         NpcSystem* npcSystem)
{
    if (bytes < (int)sizeof(ServerCommandPacket))
        return;
    ServerCommandPacket* cmd =
        const_cast<ServerCommandPacket*>(reinterpret_cast<const ServerCommandPacket*>(buffer));
    auto it = players.find(cmd->header.playerId);
    if (it == players.end())
        return;

    cmd->commandText[239] = '\0';
    // Chat/voice uses the same alias table as the terminal (one owner in
    // config/command-aliases.json). Before this, spoken 'vb' never expanded to
    // 'va_infboost 1' because this dispatcher matched raw text only.
    const std::string commandStr =
        Terminal::instance().resolveCommandAlias(std::string(cmd->commandText));
    const bool isSuperadminCommand = isDevSuperadminCommand(commandStr);

    // Acknowledge the sender so the host gets terminal feedback.
    const auto ack = [&](bool accepted, const char* status) {
        ServerCommandResultPacket res{};
        res.header.type = PACKET_SERVER_COMMAND_RESULT;
        res.header.tick = tick;
        res.header.playerId = it->second.id;
        res.accepted = accepted ? 1 : 0;
        std::memset(res.statusText, 0, sizeof(res.statusText));
        std::strncpy(res.statusText, status, sizeof(res.statusText) - 1);
        serverSendToPlayer(sock, it->second, &res, sizeof(res));
        ++totalPacketsOut;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network,
            StructuredLevel::Important,
            "network.server-command.result-sent",
            "player:" + std::to_string(it->second.id),
            "server accepted or rejected a host command",
            tick,
            {{"command", isSuperadminCommand ? "adminadmin <redacted>" : commandStr},
             {"accepted", accepted},
             {"status", status},
             {"player_id", it->second.id},
             {"is_host", it->second.isHost},
             {"admin_enabled", it->second.adminCommandsEnabled},
             {"admin_granted", it->second.adminCommandsGranted},
             {"active_mode", serverGamemodeState().matchMode}},
            __FILE__, __LINE__, __func__);
    };

    if (isSuperadminCommand)
    {
        // R-ADMIN-AUTH-01: env/config password authority plus the loopback dev
        // gate. Attempts are rate-limited per player; the password is never
        // logged, echoed, or sent back in the result.
        std::istringstream input(commandStr);
        std::string commandName, suppliedPassword, extra;
        input >> commandName >> suppliedPassword;
        const bool noExtraArgument = !(input >> extra);
        if (commandName != "adminadmin" || !noExtraArgument ||
            suppliedPassword.empty())
        {
            ack(false, "rejected: usage adminadmin <password>");
            return;
        }
        std::string source;
        bool granted = false;
        const char* reason = nullptr;
        if (!adminAttemptAllowed(it->second.id))
        {
            reason = "rate_limited";
        }
        else if (serverAdminPasswordMatches(sock, suppliedPassword, source))
        {
            granted = true;
        }
        else
        {
            reason = serverAdminPasswordRejectReason(sock);
        }
        if (granted)
        {
            it->second.adminCommandsGranted = true;
            it->second.adminCommandsEnabled = true;
            it->second.adminCommandsInitialized = true;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "admin.access.granted", "player:" + std::to_string(it->second.id),
                "server password authority granted admin access for this session",
                tick,
                {{"player_id", it->second.id}, {"name", it->second.name},
                 {"is_host", it->second.isHost}, {"source", source}},
                __FILE__, __LINE__, __FUNCTION__);
            ack(true, "admin access granted for this session");
        }
        else
        {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "admin.access.rejected", "player:" + std::to_string(it->second.id),
                "admin password attempt rejected",
                tick,
                {{"player_id", it->second.id}, {"name", it->second.name},
                 {"is_host", it->second.isHost}, {"reason", reason}},
                __FILE__, __LINE__, __FUNCTION__);
            const std::string status = std::string("rejected: ") + reason;
            ack(false, status.c_str());
        }
        return;
    }

    // Session admin access. Self-toggle is available to the host or to a
    // player holding a live host grant; grant/revoke themselves are host-only.
    if (commandStr == "admincmds" || commandStr.rfind("admincmds ", 0) == 0)
    {
        if (!it->second.isHost && !it->second.adminCommandsGranted)
        {
            ack(false, "rejected: no admin grant for this session");
            return;
        }
        if (commandStr == "admincmds")
        {
            const std::string status = std::string("admincmds=") +
                (it->second.adminCommandsEnabled ? "1" : "0") +
                (it->second.isHost ? " (host)" : " (granted)");
            ack(true, status.c_str());
            return;
        }
        const std::string arg = commandStr.substr(10);
        if (arg.empty() || (arg != "0" && arg != "1" && arg != "on" && arg != "off"))
        {
            ack(false, "rejected: usage admincmds <0|1>");
            return;
        }
        const bool enabled = arg == "1" || arg == "on";
        it->second.adminCommandsEnabled = enabled;
        if (!enabled)
            serverStopOngoingAdminModes(it->second);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "admin.access.changed", "player:" + std::to_string(it->second.id),
            enabled ? "admin command access enabled" : "admin command access disabled",
            tick,
            {{"player_id", it->second.id}, {"name", it->second.name},
             {"is_host", it->second.isHost},
             {"granted", it->second.adminCommandsGranted},
             {"enabled", enabled}},
            __FILE__, __LINE__, __FUNCTION__);
        ack(true, enabled ? "applied: admincmds 1" : "applied: admincmds 0");
        return;
    }

    if (commandStr == "item_drop" || commandStr.rfind("item_drop ", 0) == 0)
    {
        const std::string itemId = commandStr.size() > 10
            ? commandStr.substr(10) : std::string();
        if (itemId.empty() || itemId.find(' ') != std::string::npos)
        {
            ack(false, "rejected: usage item_drop <item_id>");
            return;
        }
        const bool dropped = serverRpgDropItem(
            it->second.id, itemId, it->second.pos, tick, sock, players,
            totalPacketsOut);
        ack(dropped, dropped ? "applied: item_drop"
                             : "rejected: item not owned");
        return;
    }

    if (commandStr == "player_list")
    {
        if (!serverAdminAccessEnabled(it->second))
        {
            ack(false, "rejected: no admin access");
            return;
        }
        const auto list = liveAdminPlayerList(players);
        const std::string text = formatAdminPlayerList(list);
        ack(true, text.c_str());
        return;
    }

    if (commandStr == "vehicle_bots" || commandStr.rfind("vehicle_bots ", 0) == 0)
    {
        if (!serverAdminAccessEnabled(it->second))
        {
            ack(false, "rejected: no admin access");
            return;
        }
        const std::string args = commandStr.size() > 12 ? commandStr.substr(13)
                                                         : std::string();
        std::string message;
        const bool accepted =
            VehicleScriptCapabilities::applyVehicleBotsCommand(args, tick, &message);
        ack(accepted, message.c_str());
        return;
    }

    if (commandStr.rfind("vehicle_team ", 0) == 0)
    {
        std::string team = commandStr.substr(13);
        for (char& c : team)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        int teamIndex = -2;
        if (team == "blue") teamIndex = 0;
        else if (team == "orange") teamIndex = 1;
        else if (team == "spectator" || team == "spec") teamIndex = -1;
        if (teamIndex == -2)
        {
            ack(false, "rejected: usage vehicle_team blue|orange|spectator");
            return;
        }
        std::string message;
        const bool accepted = VehicleScriptCapabilities::setPlayerTeam(
            it->second.id, team == "spec" ? std::string("spectator") : team, tick, &message);
        if (accepted)
            it->second.matchTeam = teamIndex;
        ack(accepted, message.c_str());
        return;
    }

    if (commandStr == "vehicle_roster" || commandStr.rfind("vehicle_roster ", 0) == 0)
    {
        const std::string report = VehicleScriptCapabilities::vehicleRosterReport();
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.match.roster_report", "roster", "roster inspected",
            tick, nlohmann::json{{"report", report},
                                 {"requester_id", it->second.id}});
        ack(true, report.c_str());
        return;
    }

    if (commandStr == "vehicle_match_timescale" ||
        commandStr.rfind("vehicle_match_timescale ", 0) == 0)
    {
        const size_t space = commandStr.find(' ');
        std::string value = space == std::string::npos
            ? std::string() : commandStr.substr(space + 1);
        int scale = 0;
        try {
            size_t used = 0;
            scale = std::stoi(value, &used);
            if (used != value.size()) scale = 0;
        } catch (...) { scale = 0; }
        if (scale < 1 || scale > 1000)
        {
            ack(false, "rejected: usage vehicle_match_timescale <1-1000>");
            return;
        }
        VehicleScriptCapabilities::setMatchTimeScale(scale);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.match.timescale_changed", "timescale",
            "authoritative Vehicle Match timer scale changed", tick,
            nlohmann::json{{"scale", scale}, {"requester_id", it->second.id}});
        ack(true, ("applied: vehicle_match_timescale " + std::to_string(scale)).c_str());
        return;
    }

    if (commandStr == "vehicle_match_lab" ||
        commandStr.rfind("vehicle_match_lab ", 0) == 0)
    {
        std::string name = commandStr.size() > 17 && commandStr[17] == ' '
            ? commandStr.substr(18) : "";
        while (!name.empty() && (name.back() == ' ' || name.back() == '\r'))
            name.pop_back();
        std::string error;
        if (!VehicleScriptCapabilities::setLabSetup(name, &error))
        {
            ack(false, ("rejected: " + error).c_str());
            return;
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.match.lab_setup_selected", "lab",
            "initial condition preset selected for next kickoff release", tick,
            nlohmann::json{{"preset", name}, {"requester_id", it->second.id}});
        ack(true, ("applied: vehicle_match_lab " + name).c_str());
        return;
    }

    if (commandStr == "vehicle_match_soak" ||
        commandStr.rfind("vehicle_match_soak ", 0) == 0)
    {
        const size_t space = commandStr.find(' ');
        std::string value = space == std::string::npos
            ? std::string() : commandStr.substr(space + 1);
        int rounds = 0;
        try {
            size_t used = 0;
            rounds = std::stoi(value, &used);
            if (used != value.size()) rounds = 0;
        } catch (...) { rounds = 0; }
        if (rounds < 1 || rounds > 10000)
        {
            ack(false, "rejected: usage vehicle_match_soak <1-10000>");
            return;
        }
        VehicleScriptCapabilities::setSoakRounds(rounds);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.match.soak_started", "soak",
            "accelerated continuous-round soak configured", tick,
            nlohmann::json{{"rounds", rounds}, {"requester_id", it->second.id}});
        ack(true, ("applied: vehicle_match_soak " + std::to_string(rounds)).c_str());
        return;
    }

    if (commandStr == "luau_project" || commandStr.rfind("luau_project ", 0) == 0)
    {
        if (!serverAdminAccessEnabled(it->second))
        {
            ack(false, "rejected: no admin access");
            return;
        }
        const std::string id = commandStr.size() > 13
            ? commandStr.substr(13) : std::string();
        if (!MimitaWorldProject::WorldProjectStore::validProjectId(id))
        {
            ack(false, "rejected: usage luau_project <project-id>");
            return;
        }
        LuauScriptHost::setProject(id);
        ack(true, ("applied: luau_project " + id).c_str());
        return;
    }

    if (commandStr == "luau_fire" || commandStr.rfind("luau_fire ", 0) == 0)
    {
        if (!serverAdminAccessEnabled(it->second))
        {
            ack(false, "rejected: no admin access");
            return;
        }
        const std::string event = commandStr.size() > 10
            ? commandStr.substr(10) : std::string("interact");
        if (event != "interact" && event != "attack")
        {
            ack(false, "rejected: usage luau_fire <interact|attack>");
            return;
        }
        const bool fired = LuauScriptHost::fireForPlayer(event, it->second.id);
        ack(fired, fired ? "applied: luau_fire" : "rejected: no script callback");
        return;
    }

    if (commandStr == "luau_scroll" || commandStr.rfind("luau_scroll ", 0) == 0)
    {
        const std::string value = commandStr.size() > 12
            ? commandStr.substr(12) : std::string();
        float delta = 0.0f;
        try
        {
            delta = std::stof(value);
        }
        catch (...)
        {
            ack(false, "rejected: usage luau_scroll <delta>");
            return;
        }
        LuauScriptHost::pushScroll(it->second.id, delta);
        ack(true, "applied: luau_scroll");
        return;
    }

    if (commandStr == "luau_input" || commandStr.rfind("luau_input ", 0) == 0)
    {
        // Agent input applies to the sender's own player only, in any game.
        const std::string rest = commandStr.size() > 11
            ? commandStr.substr(11) : std::string();
        std::string action;
        int value = 0;
        try
        {
            const std::size_t split = rest.find(' ');
            if (split == std::string::npos)
            {
                ack(false, "rejected: usage luau_input <attack|grab|interact> <0|1>");
                return;
            }
            action = rest.substr(0, split);
            value = std::stoi(rest.substr(split + 1));
        }
        catch (...)
        {
            ack(false, "rejected: usage luau_input <attack|grab|interact> <0|1>");
            return;
        }
        if (action != "attack" && action != "grab" && action != "interact")
        {
            ack(false, "rejected: usage luau_input <attack|grab|interact> <0|1>");
            return;
        }
        LuauScriptHost::pushInput(it->second.id, action, value != 0 ? 1 : 0);
        ack(true, "applied: luau_input");
        return;
    }

    if (commandStr == "rpg_profile_sharing" ||
        commandStr.rfind("rpg_profile_sharing ", 0) == 0)
    {
        if (!it->second.isHost) {
            ack(false, "rejected: host only");
            return;
        }
        const std::string value = commandStr == "rpg_profile_sharing"
            ? std::string() : commandStr.substr(20);
        if (value != "0" && value != "1") {
            ack(false, "rejected: usage rpg_profile_sharing <0|1>");
            return;
        }
        const std::string world = getServerMapId().empty()
            ? "offline" : getServerMapId();
        const bool enabled = value == "1";
        RpgProfileStore::instance().setWorldProfileSharingEnabled(world, enabled);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "rpg.profile.sharing.changed", "world:" + world,
            enabled ? "host enabled test profile sharing for this world"
                    : "host disabled test profile sharing for this world",
            tick, {{"world", world}, {"enabled", enabled},
                   {"host_player_id", it->second.id}},
            __FILE__, __LINE__, __FUNCTION__);
        ack(true, enabled ? "applied: rpg_profile_sharing 1"
                          : "applied: rpg_profile_sharing 0");
        return;
    }

    if (commandStr.rfind("admincmds_grant ", 0) == 0 ||
        commandStr.rfind("admincmds_revoke ", 0) == 0)
    {
        if (!it->second.isHost)
        {
            ack(false, "rejected: host only");
            return;
        }
        if (!serverAdminAccessEnabled(it->second))
        {
            ack(false, "rejected: no admin access");
            return;
        }
        const bool grant = commandStr.rfind("admincmds_grant ", 0) == 0;
        const std::size_t prefix = grant ? 16 : 17;
        std::size_t index = 0;
        if (!parseAdminPlayerNumber(commandStr.substr(prefix), index))
        {
            ack(false, grant ? "rejected: usage admincmds_grant <player-number>"
                             : "rejected: usage admincmds_revoke <player-number>");
            return;
        }
        const auto list = liveAdminPlayerList(players);
        if (index >= list.size())
        {
            ack(false, "rejected: player number is no longer connected");
            return;
        }
        ServerPlayer& target = *list[index];
        if (target.isHost)
        {
            ack(false, "rejected: host does not need a grant");
            return;
        }
        if (grant)
        {
            target.adminCommandsGranted = true;
            target.adminCommandsEnabled = true;
            target.adminCommandsInitialized = true;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "admin.access.granted", "player:" + std::to_string(target.id),
                "host granted admin command access for this session", tick,
                {{"host_id", it->second.id}, {"target_id", target.id},
                 {"target_name", target.name}},
                __FILE__, __LINE__, __FUNCTION__);
            ack(true, ("applied: admincmds_grant " + std::to_string(index + 1)).c_str());
        }
        else
        {
            target.adminCommandsGranted = false;
            target.adminCommandsEnabled = false;
            serverStopOngoingAdminModes(target);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "admin.access.revoked", "player:" + std::to_string(target.id),
                "host revoked admin command access for this session", tick,
                {{"host_id", it->second.id}, {"target_id", target.id},
                 {"target_name", target.name}},
                __FILE__, __LINE__, __FUNCTION__);
            ack(true, ("applied: admincmds_revoke " + std::to_string(index + 1)).c_str());
        }
        return;
    }

    // Host-owned training permissions. These are deliberately separate from
    // admin commands: a player granted training access receives no admin
    // command authority. Session grants live only in this process.
    if (commandStr == "training" || commandStr.rfind("training ", 0) == 0) {
        if (!it->second.isHost) {
            ack(false, "rejected: host only");
            return;
        }
        TrainingPermissionState& training = trainingPermissions();
        std::istringstream input(commandStr);
        std::string head, action, targetArg, extent;
        input >> head >> action;
        if (action.empty() || action == "status") {
            const std::string status = std::string("training=") +
                (training.enabled ? "enabled" : "disabled") +
                " pending=" + std::to_string(training.pendingById.size());
            ack(true, status.c_str());
            return;
        }
        if (action == "on" || action == "off") {
            training.enabled = action == "on";
            ack(true, training.enabled ? "applied: training on"
                                       : "applied: training off");
            return;
        }
        input >> targetArg >> extent;
        uint32_t targetId = 0;
        try {
            targetId = static_cast<uint32_t>(std::stoul(targetArg));
        } catch (...) {
            ack(false, "rejected: usage training allow|deny|revoke <playerId> [once|session]");
            return;
        }
        auto targetIt = players.find(targetId);
        if (targetIt == players.end()) {
            ack(false, "rejected: player is not connected");
            return;
        }
        ServerPlayer& target = targetIt->second;
        if (action == "revoke") {
            training.sessionAllowed.erase(targetId);
            training.sessionDenied.erase(targetId);
            ack(true, "applied: training revoke");
            return;
        }
        if (action != "allow" && action != "deny") {
            ack(false, "rejected: unknown training action");
            return;
        }
        if (extent.empty()) extent = "once";
        if (extent != "once" && extent != "session") {
            ack(false, "rejected: extent must be once or session");
            return;
        }
        const bool allow = action == "allow";
        if (extent == "session") {
            if (allow) {
                training.sessionAllowed[targetId] = true;
                training.sessionDenied.erase(targetId);
            } else {
                training.sessionDenied.insert(targetId);
                training.sessionAllowed.erase(targetId);
            }
        }
        auto pendingIt = training.pendingByPlayer.find(targetId);
        if (pendingIt != training.pendingByPlayer.end()) {
            const TrainingRequest request = pendingIt->second;
            training.pendingByPlayer.erase(pendingIt);
            training.pendingById.erase(request.id);
            const std::string status = allow
                ? applyTrainingAction(target, request.command, tick)
                : std::string("denied: training request ") +
                      std::to_string(request.id);
            ack(allow && status.rfind("applied:", 0) == 0, status.c_str());
        } else if (allow && extent == "once") {
            ack(true, "note: no pending request; grant session or wait for a request");
        } else {
            ack(true, allow ? "applied: training allow"
                            : "applied: training deny");
        }
        return;
    }

    // Every authoritative training mutation passes through this gate. Hosts
    // execute immediately; other players need a live session grant or a
    // specific queued approval. No training player receives admin authority.
    if (isTrainingAction(commandStr)) {
        TrainingPermissionState& training = trainingPermissions();
        if (!training.enabled && !it->second.isHost) {
            ack(false, "rejected: training commands are disabled by the host");
            return;
        }
        const bool host = it->second.isHost;
        const bool allowed = host ||
            training.sessionAllowed.find(it->second.id) !=
                training.sessionAllowed.end();
        if (!allowed && training.sessionDenied.count(it->second.id)) {
            ack(false, "rejected: training denied for this session");
            return;
        }
        if (!allowed) {
            TrainingRequest request;
            request.id = training.nextRequestId++;
            request.playerId = it->second.id;
            request.command = commandStr;
            request.tick = tick;
            auto existing = training.pendingByPlayer.find(it->second.id);
            if (existing != training.pendingByPlayer.end())
                training.pendingById.erase(existing->second.id);
            training.pendingByPlayer[it->second.id] = request;
            training.pendingById[request.id] = request;
            const std::string notice = "[training] request " +
                std::to_string(request.id) + " from " + it->second.name +
                " (id " + std::to_string(it->second.id) + "): " + commandStr +
                " — host: training allow|deny " +
                std::to_string(it->second.id) + " once|session";
            broadcastServerChatMessage(sock, players, tick, totalPacketsOut,
                                       notice.c_str());
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "training.request.queued", "player:" +
                    std::to_string(it->second.id),
                "non-host training action queued for host approval", tick,
                {{"request_id", request.id}, {"player_id", it->second.id},
                 {"command", commandStr}},
                __FILE__, __LINE__, __FUNCTION__);
            const std::string status = "queued: training request " +
                std::to_string(request.id);
            ack(true, status.c_str());
            return;
        }
        const std::string status = applyTrainingAction(it->second, commandStr,
                                                        tick);
        ack(status.rfind("applied:", 0) == 0, status.c_str());
        return;
    }

    // Player-owned car reset. Not an admin action: any seated player may put
    // their own car back on their kickoff.
    if (commandStr == "va_car_reset" ||
        commandStr.rfind("va_car_reset ", 0) == 0)
    {
        serverResetPlayerVehicleToKickoff(it->second, tick);
        ack(true, "applied: va_car_reset");
        return;
    }

    // Server-authoritative test pose. The client va_pose command also sends
    // this so a test drop is executed by the body that owns the physics.
    if (commandStr.rfind("va_pose ", 0) == 0)
    {
        float x = 0.0f, y = 0.0f, z = 0.0f, yaw = 0.0f, pitch = 0.0f, roll = 0.0f;
        if (std::sscanf(commandStr.c_str(), "va_pose %f %f %f %f %f %f",
                        &x, &y, &z, &yaw, &pitch, &roll) != 6)
        {
            ack(false, "rejected: malformed va_pose");
            return;
        }
        VehicleState* vehicle = VehicleSystem::instance().find(
            it->second.seatedVehicleId);
        PhysicalEntity* entity = vehicle
            ? PhysicalEntitySystem::instance().find(vehicle->entityId)
            : nullptr;
        if (!vehicle || !entity)
        {
            ack(false, "rejected: no seated server vehicle");
            return;
        }
        const glm::quat rotation =
            glm::angleAxis(glm::radians(yaw), glm::vec3(0, 0, 1)) *
            glm::angleAxis(glm::radians(pitch), glm::vec3(0, 1, 0)) *
            glm::angleAxis(glm::radians(roll), glm::vec3(1, 0, 0));
        const glm::mat4 transform =
            glm::translate(glm::mat4(1.0f), glm::vec3(x, y, z)) *
            glm::mat4_cast(rotation);
        entity->transform = transform;
        entity->previousTransform = transform;
        entity->orientation = glm::normalize(rotation);
        entity->velocity = glm::vec3(0.0f);
        entity->angularVelocity = glm::vec3(0.0f);
        entity->sleeping = false;
        entity->sleepTicks = 0;
        vehicle->origin = glm::vec3(x, y, z);
        vehicle->originVelocity = glm::vec3(0.0f);
        vehicle->originAngularVelocity = glm::vec3(0.0f);
        vehicle->testPoseLockUntilTick = tick + 240u;
        // The probe starts from a previously slept car; clear the rest counter
        // so the car falls and its real post-pose rest is measured.
        VehicleSystem::instance().resetRestState(vehicle->id);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.server.pose.test", std::to_string(vehicle->id),
            "server-authoritative test pose applied", tick,
            {{"vehicle_id", vehicle->id},
             {"position", {x, y, z}},
             {"yaw_deg", yaw},
             {"pitch_deg", pitch},
             {"roll_deg", roll}});
        ack(true, "applied: va_pose");
        return;
    }

    // Player-owned car spawn fallback: create a driverless arena car at the
    // nearest free kickoff. The pilot enters it with F, so a stranded player
    // with no car is never stuck.
    if (commandStr == "va_car_spawn")
    {
        if (it->second.seatedVehicleId != 0)
        {
            ack(false, "rejected: already in a car; press F to exit first");
            return;
        }
        serverRequestPlayerCarSpawn(it->second.id);
        ack(true, "applied: va_car_spawn");
        return;
    }

    // Player-owned unstick. A seated player's car returns to its kickoff; a
    // stranded player with no car is moved back to the closest authored
    // kickoff so the normal arena auto-seat can pick them up again.
    if (commandStr == "va_unstick" || commandStr == "va_spawn")
    {
        if (it->second.seatedVehicleId != 0)
        {
            serverResetPlayerVehicleToKickoff(it->second, tick);
        }
        else
        {
            const MapObjectiveConfig& map =
                MapConfigRegistry::instance().current();
            const ArenaKickoffConfig* best = nullptr;
            float bestDistance = std::numeric_limits<float>::max();
            for (const ArenaKickoffConfig& kickoff : map.arena.kickoffs)
            {
                if (!kickoff.enabled)
                    continue;
                const float distance =
                    glm::length(kickoff.position - it->second.pos);
                if (distance < bestDistance)
                {
                    bestDistance = distance;
                    best = &kickoff;
                }
            }
            if (best)
            {
                it->second.pos = best->position + glm::vec3(0.0f, 0.0f, 1.0f);
                it->second.vel = glm::vec3(0.0f);
            }
        }
        ack(true, "applied: va_unstick");
        return;
    }

    // Player-owned infinite boost toggle for arena validation.
    if (commandStr == "va_infboost" ||
        commandStr.rfind("va_infboost ", 0) == 0)
    {
        const bool enabled = commandStr.find(" 1") != std::string::npos ||
                             commandStr == "va_infboost 1";
        if (VehicleState* vehicle =
                VehicleSystem::instance().find(it->second.seatedVehicleId))
        {
            vehicle->infiniteBoost = enabled;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.infboost", std::to_string(vehicle->id),
                enabled ? "server infinite boost enabled"
                        : "server infinite boost disabled",
                tick,
                {{"vehicle_id", vehicle->id},
                 {"enabled", enabled},
                 {"source", "server_command"},
                 {"boost", vehicle->boostCharge}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        ack(true, enabled ? "applied: va_infboost 1"
                          : "applied: va_infboost 0");
        return;
    }

    // Server-authoritative scripted wall/ceiling drive. The client command
    // forwards here so the evidence comes from the server's own simulation, not
    // only from client prediction.
    if (commandStr.rfind("va_wall_drive", 0) == 0)
    {
        VehicleState* vehicle =
            VehicleSystem::instance().find(it->second.seatedVehicleId);
        if (!vehicle)
        {
            ack(false, "rejected: no seated vehicle");
            return;
        }
        const std::string args = commandStr.substr(13);
        const bool enabled = args.find("off") == std::string::npos;
        uint32_t seed = 1;
        const size_t digit = args.find_first_of("0123456789");
        if (digit != std::string::npos)
            seed = static_cast<uint32_t>(
                std::strtoul(args.c_str() + digit, nullptr, 10));
        setVehicleWallRun(vehicle->id, enabled, seed);
        if (enabled)
        {
            vehicle->infiniteBoost = true;
            if (auto profile = VehicleSystem::instance().profileFor(*vehicle))
                vehicle->boostCharge = profile->boost.max;
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.wall_drive.server", std::to_string(vehicle->id),
            enabled ? "server scripted wall drive on"
                    : "server scripted wall drive off",
            tick,
            {{"vehicle_id", vehicle->id},
             {"player_id", it->second.id},
             {"enabled", enabled},
             {"seed", seed}},
            __FILE__, __LINE__, __FUNCTION__);
        ack(true, enabled ? "applied: va_wall_drive"
                          : "applied: va_wall_drive off");
        return;
    }

    // Server-authoritative test placement. The client console `ball_set`
    // forwards this so a scenario can place the ball after the car settles.
    if (commandStr.rfind("va_ball_set ", 0) == 0)
    {
        float values[9] = {};
        const int parsed = std::sscanf(
            commandStr.c_str(),
            "va_ball_set %f %f %f %f %f %f %f %f %f",
            &values[0], &values[1], &values[2], &values[3], &values[4],
            &values[5], &values[6], &values[7], &values[8]);
        PhysicalEntity* ball = ArenaBall::find();
        if (!ball || parsed != 9)
        {
            ack(false, "rejected: malformed va_ball_set");
            return;
        }
        const glm::vec3 position(values[0], values[1], values[2]);
        const glm::vec3 velocity(values[3], values[4], values[5]);
        const glm::vec3 spin(values[6], values[7], values[8]);
        if (!std::isfinite(position.x) || !std::isfinite(position.y) ||
            !std::isfinite(position.z) || !std::isfinite(velocity.x) ||
            !std::isfinite(velocity.y) || !std::isfinite(velocity.z) ||
            !std::isfinite(spin.x) || !std::isfinite(spin.y) ||
            !std::isfinite(spin.z))
        {
            ack(false, "rejected: non-finite va_ball_set");
            return;
        }
        ArenaBall::setState(*ball, position, velocity, spin);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "arena.ball.set", std::to_string(ball->networkId),
            "server-authoritative ball placement command", tick,
            {{"network_id", ball->networkId},
             {"position", {position.x, position.y, position.z}},
             {"velocity", {velocity.x, velocity.y, velocity.z}},
             {"angular_velocity", {spin.x, spin.y, spin.z}}},
            __FILE__, __LINE__, __FUNCTION__);
        ack(true, "applied: va_ball_set");
        return;
    }

    // Player-owned ball pass: throw the authored arena ball at the caller's
    // car. Distance owns the speed (far = harder, close = weaker) and the
    // throw carries side spin so the ball is not a straight line.
    // Deterministic wall air-dribble reset. The client D-pad down forwards
    // here; the constants are fixed so every press produces the same ball and
    // car state at the same tick. Practice action, not a physics special case:
    // the ball still owns its own contact solve after placement.
    if (commandStr.rfind("va_air_dribble", 0) == 0)
    {
        VehicleState* vehicle =
            VehicleSystem::instance().find(it->second.seatedVehicleId);
        PhysicalEntity* ball = ArenaBall::find();
        if (!vehicle)
        {
            ack(false, "rejected: no seated vehicle");
            return;
        }
        if (!ball)
        {
            ack(false, "rejected: no arena ball");
            return;
        }
        PhysicalEntity* car =
            PhysicalEntitySystem::instance().find(vehicle->entityId);
        if (!car)
        {
            ack(false, "rejected: car entity missing");
            return;
        }
        // +Y side wall. Field bound 40.54 m; the ball touches the wall and
        // climbs at 5.5 m/s with the matching roll spin, so it stays a rolling
        // contact instead of a bounce.
        constexpr float kWallY = 40.54f;
        const float ballRadius = std::max(ball->halfExtents.x, 0.01f);
        const glm::vec3 ballPosition(0.0f, kWallY - ballRadius, 3.0f);
        const glm::vec3 ballVelocity(0.0f, 0.0f, 5.5f);
        const glm::vec3 ballSpin(-6.0f, 0.0f, 0.0f);
        ArenaBall::setState(*ball, ballPosition, ballVelocity, ballSpin);
        ball->lastContactedWorld = true;

        // Car on the same wall: local +X (forward) is world +Z, local +Z (up)
        // is world -Y. Placed below the ball with boost at maximum.
        const float carHalfDepth = std::max(car->halfExtents.z, 0.02f);
        const glm::vec3 carPosition(0.0f, kWallY - carHalfDepth - 0.02f, 1.2f);
        const glm::mat3 wallBasis(
            glm::vec3(0.0f, 0.0f, 1.0f),
            glm::vec3(-1.0f, 0.0f, 0.0f),
            glm::vec3(0.0f, -1.0f, 0.0f));
        car->transform = glm::mat4(wallBasis);
        car->transform[3] = glm::vec4(carPosition, 1.0f);
        car->previousTransform = car->transform;
        car->velocity = glm::vec3(0.0f, 0.0f, 5.0f);
        car->angularVelocity = glm::vec3(0.0f);
        car->sleeping = false;
        car->sleepTicks = 0;
        car->sleepAnchorValid = false;
        vehicle->origin = carPosition;
        vehicle->orientation = glm::quat_cast(wallBasis);
        vehicle->originVelocity = car->velocity;
        vehicle->originAngularVelocity = glm::vec3(0.0f);
        if (auto profile = VehicleSystem::instance().profileFor(*vehicle))
            vehicle->boostCharge = profile->boost.max;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "arena.air_dribble.setup", std::to_string(vehicle->id),
            "deterministic wall air-dribble setup applied", tick,
            {{"vehicle_id", vehicle->id},
             {"ball_network_id", ball->networkId},
             {"ball_radius_m", ballRadius},
             {"ball_position_y", ballPosition.y},
             {"ball_position_z", ballPosition.z},
             {"ball_velocity_z", ballVelocity.z},
             {"car_position_y", carPosition.y},
             {"car_velocity_z", car->velocity.z},
             {"deterministic", true},
             {"ball_position",
              {ballPosition.x, ballPosition.y, ballPosition.z}},
             {"ball_velocity",
              {ballVelocity.x, ballVelocity.y, ballVelocity.z}},
             {"ball_angular_velocity",
              {ballSpin.x, ballSpin.y, ballSpin.z}},
             {"car_position", {carPosition.x, carPosition.y, carPosition.z}},
             {"car_velocity",
              {car->velocity.x, car->velocity.y, car->velocity.z}},
             {"boost_charge", vehicle->boostCharge},
             {"wall_y", kWallY}},
            __FILE__, __LINE__, __FUNCTION__);
        ack(true, "applied: va_air_dribble");
        return;
    }

    // Reset the arena ball to its authored spawn with zero velocity and spin.
    if (commandStr == "va_ball_reset")
    {
        PhysicalEntity* ball = ArenaBall::find();
        if (!ball)
        {
            ack(false, "rejected: no arena ball");
            return;
        }
        const auto& config = MapConfigRegistry::instance().current();
        if (!ArenaBall::reset(*ball, config))
        {
            ack(false, "rejected: map has no arena ball spawn");
            return;
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "arena.ball.reset", std::to_string(ball->networkId),
            "arena ball reset to its authored spawn", tick,
            {{"network_id", ball->networkId},
             {"position", {ball->transform[3].x, ball->transform[3].y,
                           ball->transform[3].z}}},
            __FILE__, __LINE__, __FUNCTION__);
        ack(true, "applied: va_ball_reset");
        return;
    }

    if (commandStr.rfind("va_ball_pass", 0) == 0)
    {
        VehicleState* vehicle =
            VehicleSystem::instance().find(it->second.seatedVehicleId);
        PhysicalEntity* car =
            vehicle ? PhysicalEntitySystem::instance().find(vehicle->entityId)
                    : nullptr;
        PhysicalEntity* ball = ArenaBall::find();
        if (!car || !ball)
        {
            ack(false, "rejected: no car or arena ball");
            return;
        }
        // The client sends the pose/velocity it held when the pass was
        // requested. The server computes from that request-time state, not the
        // later state after the packet arrives, so client and server can plan
        // the same pass. No pose is ever moved.
        uint32_t requestTick = 0;
        float px = 0.0f, py = 0.0f, pz = 0.0f;
        float vx = 0.0f, vy = 0.0f, vz = 0.0f;
        const int parsed = std::sscanf(
            commandStr.c_str(), "va_ball_pass %u %f %f %f %f %f %f",
            &requestTick, &px, &py, &pz, &vx, &vy, &vz);
        const bool hasRequestPose = parsed == 7;
        const glm::vec3 serverCarPosition(car->transform[3]);
        const glm::vec3 serverCarVelocity(car->velocity);
        const glm::vec3 requestCarPosition =
            hasRequestPose ? glm::vec3(px, py, pz) : serverCarPosition;
        const glm::vec3 requestCarVelocity =
            hasRequestPose ? glm::vec3(vx, vy, vz) : serverCarVelocity;
        const glm::vec3 ballPosition(ball->transform[3]);
        const glm::vec3 velocityBefore(ball->velocity);
        const ArenaBall::BallPassPlan plan = ArenaBall::planPass(
            ballPosition, requestCarPosition, requestCarVelocity);
        ball->velocity = plan.velocity;
        ball->angularVelocity = plan.spin;
        ball->sleeping = false;
        ball->sleepTicks = 0;
        ball->sleepAnchorValid = false;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "arena.ball.pass", "arena-ball",
            "server applied the request-time pass plan", tick,
            {{"vehicle_id", vehicle->id},
             {"player_id", it->second.id},
             {"request_tick", requestTick},
             {"server_tick", tick},
             {"has_request_pose", hasRequestPose},
             {"request_car_position",
              {requestCarPosition.x, requestCarPosition.y,
               requestCarPosition.z}},
             {"request_car_velocity",
              {requestCarVelocity.x, requestCarVelocity.y,
               requestCarVelocity.z}},
             {"server_car_position",
              {serverCarPosition.x, serverCarPosition.y,
               serverCarPosition.z}},
             {"server_car_velocity",
              {serverCarVelocity.x, serverCarVelocity.y,
               serverCarVelocity.z}},
             {"distance_m", plan.distance},
             {"speed_mps", plan.speed},
             {"lift_mps", plan.lift},
             {"spin_rad_s", glm::length(plan.spin)},
             {"velocity_before", {velocityBefore.x, velocityBefore.y,
                                  velocityBefore.z}},
             {"velocity_after", {ball->velocity.x, ball->velocity.y,
                                 ball->velocity.z}},
             {"target", {plan.target.x, plan.target.y, plan.target.z}},
             {"ball_position",
              {ballPosition.x, ballPosition.y, ballPosition.z}}},
            __FILE__, __LINE__, __FUNCTION__);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "arena.ball.pass.ack", "arena-ball",
            "server acknowledged the request-time pass", tick,
            {{"vehicle_id", vehicle->id},
             {"request_tick", requestTick},
             {"applied_tick", tick},
             {"speed_mps", plan.speed},
             {"accepted", true}},
            __FILE__, __LINE__, __FUNCTION__);
        const std::string passAck =
            "applied: va_ball_pass request_tick=" +
            std::to_string(requestTick);
        ack(true, passAck.c_str());
        return;
    }

    if (commandStr.rfind("va_ball_contact", 0) == 0)
    {
        unsigned long long requestTick = 0;
        float values[21] = {};
        const int parsed = std::sscanf(
            commandStr.c_str(),
            "va_ball_contact %llu %f %f %f %f %f %f %f %f %f %f %f %f %f %f "
            "%f %f %f %f %f %f %f",
            &requestTick, &values[0], &values[1], &values[2], &values[3],
            &values[4], &values[5], &values[6], &values[7], &values[8],
            &values[9], &values[10], &values[11], &values[12], &values[13],
            &values[14], &values[15], &values[16], &values[17], &values[18],
            &values[19], &values[20]);
        PhysicalEntity* ball = ArenaBall::find();
        if (!ball || parsed != 22)
        {
            ack(false, "rejected: malformed va_ball_contact");
            return;
        }
        const glm::vec3 clientBallPosition(values[0], values[1], values[2]);
        const glm::vec3 clientBallBefore(values[3], values[4], values[5]);
        const glm::vec3 clientBallAfter(values[6], values[7], values[8]);
        const glm::vec3 clientCarPosition(values[9], values[10], values[11]);
        const glm::vec3 clientCarVelocity(values[12], values[13], values[14]);
        const glm::vec3 contactPoint(values[15], values[16], values[17]);
        const glm::vec3 normal(values[18], values[19], values[20]);
        const uint64_t serverTick =
            PhysicalEntitySystem::instance().simulationTick();
        const float ballPositionError = glm::length(
            clientBallPosition - glm::vec3(ball->transform[3]));
        const glm::vec3 clientDelta = clientBallAfter - clientBallBefore;
        const float deltaSpeed = glm::length(clientDelta);
        // The client is a prediction ahead of the server, so its absolute
        // after-velocity belongs to a different tick. Apply the contact's
        // velocity change (a delta/impulse) to the server ball instead of
        // overwriting the server trajectory with the client's future state.
        const float serverBeforeError =
            glm::length(ball->velocity - clientBallBefore);
        const float serverAfterError =
            glm::length(ball->velocity - clientBallAfter);
        // Client and server tick origins differ (the live run was thousands of
        // ticks apart), so a raw tick-age window rejected valid requests as
        // stale. Ball position, delta size, and same-contact dedupe are the
        // real validation; the tick delta is recorded.
        const int64_t tickDelta = static_cast<int64_t>(serverTick) -
                                  static_cast<int64_t>(requestTick);
        // Client and server tick counters have different origins. Map the
        // client tick into server time once, then dedupe against the server's
        // own contact tick; comparing the raw ticks made alreadyResolved
        // permanently false in the 2026-12-09 fresh run (~1330 tick offset).
        static int64_t sClientServerTickOffset = 0;
        static bool sHasTickOffset = false;
        if (!sHasTickOffset)
        {
            sClientServerTickOffset = tickDelta;
            sHasTickOffset = true;
        }
        const int64_t mappedRequestTick =
            static_cast<int64_t>(requestTick) + sClientServerTickOffset;
        const uint64_t contactDelta =
            ball->lastInteractionTick >
                    static_cast<uint64_t>(std::max<int64_t>(0, mappedRequestTick))
                ? ball->lastInteractionTick -
                      static_cast<uint64_t>(std::max<int64_t>(0, mappedRequestTick))
                : static_cast<uint64_t>(std::max<int64_t>(0, mappedRequestTick)) -
                      ball->lastInteractionTick;
        const bool recent = true;
        // A 40 m/s ball moves ~2 m in one RTT; 5 m accepts prediction lag
        // without accepting a request for a different ball position.
        const bool nearBall = ballPositionError <= 5.0f;
        const bool sane = std::isfinite(deltaSpeed) && deltaSpeed <= 46.0f;
        // A delta computed at the client's future state is only meaningful if
        // the server ball was at roughly the same before-state. The 2026-12-09
        // fresh run showed 26/39 requests above 1 m/s, so this is a recorded
        // diagnostic wide enough not to reject a valid hit while the profile
        // and accumulation fixes are measured.
        const bool stateMatches = serverBeforeError <= 5.0f;
        // The client sends at most one accumulated request every two ticks.
        // A one-tick window dedupes a retry/same server contact without
        // rejecting the next legitimate accumulated contact.
        const bool alreadyResolved =
            ball->lastInteractionTick != 0 && contactDelta <= 1u;
        // The server may already have resolved the same contact with its own
        // car. If its velocity is closer to the client's after-state than its
        // before-state, do not add the delta again.
        const bool alreadyApplied =
            serverAfterError + 0.05f < serverBeforeError &&
            serverAfterError < 1.0f;
        const bool applied = recent && nearBall && sane && stateMatches &&
                             !alreadyResolved && !alreadyApplied;
        const char* reason = !recent       ? "stale_request"
                             : !nearBall   ? "ball_position_error"
                             : !sane       ? "implausible_delta"
                             : !stateMatches ? "server_state_mismatch"
                             : alreadyResolved ? "server_already_resolved"
                             : alreadyApplied ? "server_already_applied"
                                               : "applied";
        const glm::vec3 velocityBefore(ball->velocity);
        bool adoptedClientVelocity = false;
        if (applied)
        {
            // R-RL-BALL-CORRECTION-01: a recent, position-validated freeplay
            // contact may adopt the client's after-velocity instead of adding
            // a delta to a server state that has already diverged. The pose
            // remains server-authoritative; the delta path stays the fallback.
            const bool adoptClientVelocity =
                ballPositionError <= 0.75f && serverBeforeError <= 5.0f &&
                clientDelta.length() <= 46.0f;
            if (adoptClientVelocity)
            {
                ball->velocity = clientBallAfter;
                adoptedClientVelocity = true;
            }
            else
            {
                glm::vec3 delta = clientDelta;
                if (deltaSpeed > 46.0f && deltaSpeed > 1e-6f)
                    delta *= 46.0f / deltaSpeed;
                ball->velocity += delta;
            }
            ball->sleeping = false;
            ball->sleepTicks = 0;
            ball->sleepAnchorValid = false;
            ball->lastInteractionTick = serverTick;
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "arena.ball.contact", std::to_string(ball->networkId),
            "server applied a client request-time car-ball contact", serverTick,
            {{"source", "client_request"},
             {"applied", applied},
             {"reason", reason},
             {"request_tick", requestTick},
             {"server_tick", serverTick},
             {"tick_delta", tickDelta},
             {"tick_offset", sClientServerTickOffset},
             {"mapped_request_tick", mappedRequestTick},
             {"state_matches", stateMatches},
             {"client_ball_position",
              {clientBallPosition.x, clientBallPosition.y,
               clientBallPosition.z}},
             {"server_ball_position",
              {ball->transform[3].x, ball->transform[3].y,
               ball->transform[3].z}},
             {"ball_position_error_m", ballPositionError},
             {"client_ball_velocity_before",
              {clientBallBefore.x, clientBallBefore.y, clientBallBefore.z}},
             {"client_ball_velocity_after",
              {clientBallAfter.x, clientBallAfter.y, clientBallAfter.z}},
             {"client_delta_velocity",
              {clientDelta.x, clientDelta.y, clientDelta.z}},
             {"client_delta_speed_mps", deltaSpeed},
             {"server_before_error_mps", serverBeforeError},
             {"server_after_error_mps", serverAfterError},
             {"already_applied", alreadyApplied},
             {"server_ball_velocity_before",
              {velocityBefore.x, velocityBefore.y, velocityBefore.z}},
             {"server_ball_velocity_after",
              {ball->velocity.x, ball->velocity.y, ball->velocity.z}},
             {"adopted_client_velocity", adoptedClientVelocity},
             {"client_car_position",
              {clientCarPosition.x, clientCarPosition.y,
               clientCarPosition.z}},
             {"client_car_velocity",
              {clientCarVelocity.x, clientCarVelocity.y,
               clientCarVelocity.z}},
             {"contact_point",
              {contactPoint.x, contactPoint.y, contactPoint.z}},
             {"normal", {normal.x, normal.y, normal.z}}},
            __FILE__, __LINE__, __FUNCTION__);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "arena.ball.contact.ack", std::to_string(ball->networkId),
            "server acknowledged the client contact request", serverTick,
            {{"request_tick", requestTick},
             {"applied", applied},
             {"reason", reason},
             {"ball_position_error_m", ballPositionError}},
            __FILE__, __LINE__, __FUNCTION__);
        const std::string contactAck =
            std::string("applied: va_ball_contact ") +
            (applied ? "true" : "false") + " reason=" + reason;
        ack(applied, contactAck.c_str());
        return;
    }

    // Team commands are player actions, not host administration.  They must
    // be processed before the host gate so the server can validate and apply
    // them authoritatively for any connected player.
    // Host-only team assignment for dev-loop multi-client launches. The dev
    // loop uses this to put client A on T and client B on CT before/while a
    // round is active. The target is temporarily treated as host so the normal
    // team/capacity/spawn path applies without the pre-round lock.
    if (commandStr.rfind("team_assign ", 0) == 0)
    {
        if (!it->second.isHost)
        {
            ack(false, "rejected: host only");
            return;
        }
        int actorId = 0;
        int teamNumber = 0;
        if (std::sscanf(commandStr.c_str(), "team_assign %d %d",
                        &actorId, &teamNumber) != 2 ||
            actorId <= 0 || teamNumber < 1 || teamNumber > 2)
        {
            ack(false, "rejected: usage team_assign <actor_id> <1|2>");
            return;
        }
        auto target = players.find((uint32_t)actorId);
        if (target == players.end())
        {
            ack(false, "rejected: player not found");
            return;
        }
        std::string message;
        const bool wasHost = target->second.isHost;
        target->second.isHost = true;
        const bool accepted = serverRequestTeamChange(
            (uint32_t)actorId, teamNumber - 1, sock, players, npcs, tick,
            totalPacketsOut, message);
        target->second.isHost = wasHost;
        ack(accepted, message.c_str());
        return;
    }

    if (commandStr == "team_list" || commandStr == "teamlist")
    {
        ack(true, serverActiveTeamList().c_str());
        return;
    }
    if (commandStr.rfind("team_pick ", 0) == 0 ||
        commandStr.rfind("teampick ", 0) == 0 ||
        commandStr.rfind("team_change ", 0) == 0 ||
        commandStr.rfind("teamchange ", 0) == 0 ||
        commandStr.rfind("change_team ", 0) == 0)
    {
        const size_t space = commandStr.find(' ');
        try {
            const int team = std::stoi(commandStr.substr(space + 1)) - 1;
            std::string message;
            const bool accepted = serverRequestTeamChange(
                it->second.id, team, sock, players, npcs, tick, totalPacketsOut, message);
            ack(accepted, message.c_str());
        } catch (...) {
            ack(false, "rejected: usage team_pick <number>");
        }
        return;
    }

    // Zombie Tower provisional team choice. Names map to the ordered teams in
    // the mode JSON; the server remains authoritative for capacity and spawn.
    if (commandStr.rfind("zt_team ", 0) == 0)
    {
        const ServerGamemodeState& mode = serverGamemodeState();
        if (!mode.zombieTower) {
            ack(false, "rejected: not a Zombie Tower run");
            return;
        }
        std::string name = commandStr.substr(8);
        for (char& c : name)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        int team = -1;
        if (name == "humans" || name == "human") team = 0;
        else if (name == "zombie" || name == "zombies") team = 1;
        else if (name == "spectator" || name == "spec") team = 2;
        if (team < 0) {
            ack(false, "rejected: usage zt_team <humans|zombie|spectator>");
            return;
        }
        std::string message;
        const bool accepted = serverRequestTeamChange(
            it->second.id, team, sock, players, npcs, tick, totalPacketsOut, message);
        ack(accepted, message.c_str());
        return;
    }

    // Client reports that its current shared track ended. The server owns the
    // next selection so every client in the run stays on the same song.
    if (commandStr.rfind("zt_music_ended ", 0) == 0)
    {
        ServerGamemodeState& mode = serverGamemodeState();
        if (!mode.zombieTower || !mode.ztMusicPlaying) {
            ack(false, "rejected: no Zombie Tower music");
            return;
        }
        try {
            const uint32_t serial = (uint32_t)std::stoul(commandStr.substr(15));
            if (serial != mode.ztMusicSerial) {
                ack(false, "rejected: stale music serial");
                return;
            }
            if (tick < mode.ztMusicStartedTick + 300) {
                ack(false, "rejected: track ended too early");
                return;
            }
            const Gamemode& gm = GamemodeRegistry::instance().get(mode.matchMode);
            if (gm.musicRandomPool.empty()) {
                mode.ztMusicPlaying = false;
                ++mode.ztMusicSerial;
                mode.stateBroadcastPending = true;
                ack(true, "music pool exhausted");
                return;
            }
            static std::mt19937 rng(std::random_device{}());
            std::uniform_int_distribution<size_t> pick(0, gm.musicRandomPool.size() - 1);
            std::string next = gm.musicRandomPool[pick(rng)];
            if (gm.musicRandomPool.size() > 1 && next == mode.ztMusicTrack)
                next = gm.musicRandomPool[(pick(rng) + 1) % gm.musicRandomPool.size()];
            mode.ztMusicTrack = next;
            mode.ztMusicStartedTick = tick;
            ++mode.ztMusicSerial;
            mode.stateBroadcastPending = true;
            ack(true, "next track selected");
        } catch (...) {
            ack(false, "rejected: usage zt_music_ended <serial>");
        }
        return;
    }

    // Flight is a self-only developer movement mode. The server accepts the
    // request for the sender and still owns the actual movement/position.
    if (commandStr.rfind("fly ", 0) == 0)
    {
        try
        {
            if (!serverAdminAccessEnabled(it->second))
            {
                ack(false, "rejected: no admin access");
                return;
            }
            const float multiplier = std::stof(commandStr.substr(4));
            if (!std::isfinite(multiplier) || multiplier <= 0.0f)
                throw std::invalid_argument("non-positive");
            it->second.flyEnabled = true;
            it->second.flySpeedMultiplier = std::clamp(
                multiplier, 0.01f, movementMaxDeveloperFlightMultiplier());
            ack(true, "applied: fly");
        }
        catch (...)
        {
            ack(false, "rejected: usage fly <positive speed multiplier>");
        }
        return;
    }
    if (commandStr == "unfly")
    {
        it->second.flyEnabled = false;
        it->second.flySpeedMultiplier = 1.0f;
        it->second.vel = glm::vec3(0.0f);
        ack(true, "applied: unfly");
        return;
    }

    // Procedural teleport uses the existing teleport request/authority path, so
    // any player (not only the host) may request it. The server resolves the
    // highest accessible room and moves the requester to that entrance.
    if (commandStr == "procedural_world_teleport_highest")
    {
        ServerGamemodeState& state = serverGamemodeState();
        if (!state.procedural.enabled)
        {
            ack(false, "rejected: procedural world is not active");
            return;
        }
        state.pendingProcedural.teleportHighest = true;
        state.pendingProcedural.teleportRequesterId = it->second.id;
        ack(true, "applied: procedural_world_teleport_highest");
        return;
    }

    // Self-only health is a player action, not a host-wide server override.
    // Keep it before the host gate so every player can change only their own
    // authoritative spawn health.
    if (commandStr.rfind("healthme ", 0) == 0)
    {
        const std::string arg = commandStr.substr(9);
        if (arg == "default" || arg == "reset")
        {
            it->second.healthOverrideEnabled = false;
            it->second.healthOverrideValue = 100;
            ack(true, "applied: healthme default (normal health on next respawn)");
            return;
        }

        try
        {
            const int value = std::stoi(arg);
            if (value <= 0)
                throw std::invalid_argument("non-positive");
            it->second.healthOverrideEnabled = true;
            it->second.healthOverrideValue = value;
            it->second.maxHealth = value;
            if (!it->second.dead)
                it->second.health = value;
            Debug::warn(Debug::Category::Networking,
                "%s [SERVER COMMAND] healthme playerId=%u hp=%d (self-only, persists through respawn)\n",
                serverTimestamp(), it->second.id, value);
            ack(true, ("applied: healthme " + std::to_string(value) +
                       " (self-only, persists through respawn)").c_str());
        }
        catch (...)
        {
            ack(false, "rejected: usage healthme <positive hp>|default");
        }
        return;
    }

    // Admin-gate: the host starts enabled; a non-host needs a live host grant.
    if (!serverAdminAccessEnabled(it->second))
    {
        Debug::warn(Debug::Category::Networking,
            "%s [SERVER COMMAND REJECT] playerId=%u name=\"%s\" cmd=\"%s\" reason=no-admin-access hostPlayerId=%u isHost=%d granted=%d\n",
            serverTimestamp(), it->second.id, it->second.name.c_str(),
            commandStr.c_str(), serverHostPlayerId(),
            (int)it->second.isHost, (int)it->second.adminCommandsGranted);
        ack(false, "rejected: no admin access");
        return;
    }

    printf("%s [SERVER COMMAND] playerId=%u name=\"%s\" cmd=\"%s\"\n",
           serverTimestamp(), it->second.id, it->second.name.c_str(),
           isSuperadminCommand ? "adminadmin <redacted>" : commandStr.c_str());

    // R-UPGRADE-EXPLOSIVE-01 / R-UPGRADE-HOMING-01 proof enabler. Admin-only
    // deterministic target placement: move up to four living authored NPCs in
    // front of the requesting player. Reuses the existing NPC bodies; no new
    // spawn owner.
    if (commandStr == "rpg_test_target" ||
        commandStr.rfind("rpg_test_target ", 0) == 0)
    {
        if (getServerMatchMode() != "rpg")
        {
            ack(false, "rejected: rpg mode only");
            return;
        }
        if (!npcSystem)
        {
            ack(false, "rejected: server npc system unavailable");
            return;
        }
        std::istringstream input(commandStr);
        std::vector<std::string> tokens;
        std::string token;
        while (input >> token) tokens.push_back(token);
        if (tokens.size() != 3 && tokens.size() != 6)
        {
            ack(false, "rejected: usage rpg_test_target <1..4> <1..20> "
                       "[x y z]");
            return;
        }
        int count = 0;
        float distance = 0.0f;
        glm::vec3 explicitAnchor(0.0f);
        try
        {
            count = std::stoi(tokens[1]);
            distance = std::stof(tokens[2]);
            if (tokens.size() == 6)
            {
                explicitAnchor.x = std::stof(tokens[3]);
                explicitAnchor.y = std::stof(tokens[4]);
                explicitAnchor.z = std::stof(tokens[5]);
            }
        }
        catch (...)
        {
            ack(false, "rejected: usage rpg_test_target <1..4> <1..20> "
                       "[x y z]");
            return;
        }
        count = std::max(1, std::min(4, count));
        distance = std::max(1.0f, std::min(20.0f, distance));

        const glm::vec3 origin = it->second.pos;
        // The client sends the horizontal camera forward with its input; use
        // it as the authoritative front and derive right with cross(f, up=z).
        glm::vec3 forward = it->second.input.camForward;
        forward.z = 0.0f;
        if (glm::dot(forward, forward) < 0.0001f)
        {
            const float yawRadians = glm::radians(it->second.yaw);
            forward = glm::vec3(std::cos(yawRadians),
                                std::sin(yawRadians), 0.0f);
        }
        forward = glm::normalize(forward);
        const glm::vec3 right = glm::vec3(forward.y, -forward.x, 0.0f);
        constexpr float kSpacingM = 1.6f;

        // Optional explicit world anchor makes a weapon proof independent of
        // player movement and camera direction; spread stays perpendicular to
        // the line from the player to the anchor.
        glm::vec3 anchor = origin + forward * distance;
        glm::vec3 spreadAxis = right;
        if (tokens.size() == 6)
        {
            anchor = explicitAnchor;
            glm::vec3 toAnchor = anchor - origin;
            toAnchor.z = 0.0f;
            if (glm::dot(toAnchor, toAnchor) > 0.0001f)
            {
                toAnchor = glm::normalize(toAnchor);
                spreadAxis = glm::vec3(toAnchor.y, -toAnchor.x, 0.0f);
            }
        }

        std::vector<Npc*> targets;
        for (Npc& npc : npcSystem->all())
        {
            if (static_cast<int>(targets.size()) >= count) break;
            if (npc.body.dead || npc.body.currentHp <= 0) continue;
            targets.push_back(&npc);
        }

        nlohmann::json movedTargets = nlohmann::json::array();
        for (std::size_t i = 0; i < targets.size(); ++i)
        {
            Npc& npc = *targets[i];
            const float offset =
                (static_cast<float>(i) -
                 (static_cast<float>(targets.size()) - 1.0f) * 0.5f) *
                kSpacingM;
            const glm::vec3 spawn = anchor + spreadAxis * offset;
            npc.body.pos = spawn;
            npc.body.respawnPosition = spawn;
            npc.body.vel = glm::vec3(0.0f);
            npc.body.externalImpulse = glm::vec3(0.0f);
            npc.body.ground.onGround = false;
            npc.body.ground.stableOnGround = false;
            npc.body.ground.hasWorldContact = false;
            npc.body.ground.realWorldContactThisFrame = false;
            npc.body.collision.supportActorKey = 0;
            npc.body.collision.supportActorVelocity = glm::vec3(0.0f);
            npc.finalPose = ActorFinalPoseState{};
            npc.spawnPosePending = true;
            npc.serverTargetId = 0;
            npc.prevHadTarget = false;
            npc.reactionTimer = 0.0f;
            npc.wasStuck = false;
            npc.movementStuckEpisodeActive = false;
            npc.navigator.reset();
            npc.body.syncLegacyStateToLayers();
            npc.body.updateModelWorldTransforms();
            auto mirrorIt = npcs.find(npc.id);
            if (mirrorIt != npcs.end())
            {
                mirrorIt->second.pos = spawn;
                mirrorIt->second.vel = glm::vec3(0.0f);
                ++mirrorIt->second.transformEpoch;
            }
            movedTargets.push_back({{"npc", npc.id},
                                    {"pos", {spawn.x, spawn.y, spawn.z}}});
        }

        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "rpg.test_target.moved", "player:" + std::to_string(it->second.id),
            "admin moved living authored NPCs in front of the requesting player",
            tick,
            {{"player_id", it->second.id}, {"count", count},
             {"distance_m", distance}, {"moved", movedTargets.size()},
             {"targets", movedTargets},
             {"anchor", {anchor.x, anchor.y, anchor.z}},
             {"origin", {origin.x, origin.y, origin.z}}},
            __FILE__, __LINE__, __FUNCTION__);
        char ackMessage[96];
        std::snprintf(ackMessage, sizeof(ackMessage),
                      "applied: rpg_test_target moved=%zu",
                      movedTargets.size());
        ack(!movedTargets.empty(), ackMessage);
        return;
    }

    if (commandStr == "npc_cpu_probe" ||
        commandStr.rfind("npc_cpu_probe ", 0) == 0)
    {
        std::istringstream input(commandStr);
        std::string commandName, action, durationText, extra;
        input >> commandName >> action;
        bool valid = commandName == "npc_cpu_probe" &&
            (action == "on" || action == "off");
        uint32_t durationSeconds = 15;
        if (action == "on" && input >> durationText)
        {
            try
            {
                size_t parsedCharacters = 0;
                if (durationText.empty() || durationText[0] == '-')
                    throw std::invalid_argument("negative duration");
                const unsigned long parsed = std::stoul(durationText,
                                                        &parsedCharacters);
                if (parsedCharacters != durationText.size() || parsed == 0)
                    throw std::invalid_argument("invalid duration");
                durationSeconds = static_cast<uint32_t>(std::min(parsed, 30UL));
            }
            catch (...)
            {
                valid = false;
            }
        }
        if (input >> extra || (action == "off" && !durationText.empty()))
            valid = false;
        if (!valid)
        {
            ack(false, "rejected: usage npc_cpu_probe <on [1..30]|off>");
            return;
        }
        if (action == "on")
        {
            perfStartNpcCpuProbe(durationSeconds);
            ack(true, ("applied: npc_cpu_probe on " +
                       std::to_string(durationSeconds) + "s (auto-stop)").c_str());
        }
        else
        {
            perfStopNpcCpuProbe();
            ack(true, "applied: npc_cpu_probe off");
        }
        return;
    }

    constexpr const char* scenarioRecordStart = "scenario_server_record_start ";
    constexpr const char* scenarioRecordStop = "scenario_server_record_stop";
    constexpr const char* scenarioPlay = "scenario_server_play ";
    constexpr const char* scenarioPlayBegin = "scenario_server_play_begin ";
    if (commandStr.rfind(scenarioRecordStart, 0) == 0)
    {
        const std::string rest =
            commandStr.substr(std::strlen(scenarioRecordStart));
        const size_t split = rest.find_last_of(' ');
        const std::string path =
            split == std::string::npos ? rest : rest.substr(0, split);
        const std::string scenarioId =
            split == std::string::npos ? std::string() : rest.substr(split + 1);
        std::string error;
        if (!scenarioId.empty())
        {
            if (!ScenarioServerRecorder::instance().startCanonical(
                    scenarioId, path, &error))
            {
                ack(false, ("scenario record rejected: " + error).c_str());
                return;
            }
            ack(true, ("scenario canonical record started: " +
                       scenarioId).c_str());
            return;
        }
        if (!ScenarioServerRecorder::instance().start(path, &error))
        {
            ack(false, ("scenario record rejected: " + error).c_str());
            return;
        }
        ack(true, ("scenario record started: " +
                   ScenarioServerRecorder::instance().sidecarPath()).c_str());
        return;
    }
    constexpr const char* scenarioBookmark = "scenario_server_bookmark ";
    if (commandStr.rfind(scenarioBookmark, 0) == 0)
    {
        const std::string rest = commandStr.substr(std::strlen(scenarioBookmark));
        std::istringstream in(rest);
        uint32_t bookmarkNumber = 0;
        uint32_t clientTick = 0;
        in >> bookmarkNumber >> clientTick;
        if (!in || !npcSystem ||
            !ScenarioServerRecorder::instance().active() ||
            !ScenarioServerRecorder::instance().canonical())
        {
            ack(false, "scenario bookmark rejected: no canonical recording");
            return;
        }
        ScenarioServerRecorder::instance().captureCheckpoint(
            bookmarkNumber, clientTick, players, npcs, *npcSystem,
            projectiles, tick);
        ack(true, "scenario checkpoint captured");
        return;
    }
    if (commandStr == scenarioRecordStop ||
        commandStr.rfind(std::string(scenarioRecordStop) + " ", 0) == 0)
    {
        if (!ScenarioServerRecorder::instance().active())
        {
            ack(false, "scenario record rejected: not recording");
            return;
        }
        ScenarioServerRecorder::instance().stop("command");
        ack(true, "scenario record stopped");
        return;
    }
    if (commandStr.rfind(scenarioPlay, 0) == 0)
    {
        if (!npcSystem)
        {
            ack(false, "scenario playback rejected: server npc system unavailable");
            return;
        }
        const std::string path = commandStr.substr(std::strlen(scenarioPlay));
        std::string error;
        std::string status;
        if (!ScenarioServerPlayback::instance().prepare(
                path, players, *npcSystem, &error, &status))
        {
            ack(false, ("scenario playback rejected: " + error).c_str());
            return;
        }
        ack(true, status.c_str());
        return;
    }
    if (commandStr.rfind(scenarioPlayBegin, 0) == 0)
    {
        if (!npcSystem)
        {
            ack(false, "scenario playback rejected: server npc system unavailable");
            return;
        }
        uint32_t startTick = tick;
        try
        {
            startTick = static_cast<uint32_t>(
                std::stoul(commandStr.substr(std::strlen(scenarioPlayBegin))));
        }
        catch (...)
        {
            ack(false, "scenario playback rejected: invalid start tick");
            return;
        }
        std::string error;
        std::string status;
        if (!ScenarioServerPlayback::instance().begin(
                startTick, players, &error, &status))
        {
            ack(false, ("scenario playback rejected: " + error).c_str());
            return;
        }
        ack(true, status.c_str());
        return;
    }
    if (commandStr == "scenario_server_stop")
    {
        if (npcSystem)
            ScenarioServerPlayback::instance().stop("command", *npcSystem);
        ack(true, "scenario playback stopped");
        return;
    }

    constexpr const char* actorPresetCommand = "actor_preset_actor ";
    if (commandStr.rfind(actorPresetCommand, 0) == 0) {
        const std::string arguments = commandStr.substr(std::strlen(actorPresetCommand));
        const size_t separator = arguments.find(' ');
        if (separator == std::string::npos || separator == 0 || separator + 1 >= arguments.size() ||
            arguments.find(' ', separator + 1) != std::string::npos) {
            ack(false, "rejected: usage actor_preset_actor <actor-id> <preset-id>");
            return;
        }
        try {
            const std::string actorToken = arguments.substr(0, separator);
            if (actorToken.find_first_not_of("0123456789") != std::string::npos)
                throw std::invalid_argument("actor id");
            const unsigned long long parsedId = std::stoull(actorToken);
            if (parsedId > std::numeric_limits<uint32_t>::max())
                throw std::out_of_range("actor id");
            const uint32_t actorId = (uint32_t)parsedId;
            const std::string presetId = arguments.substr(separator + 1);
            if (!serverSetActorPreset(actorId, presetId)) {
                ack(false, "rejected: actor not in active match or preset unavailable");
                return;
            }
            const std::string status = "assigned: " + presetId + " to actor " +
                std::to_string(actorId) + " (next spawn; persists until actor removal)";
            ack(true, status.c_str());
        } catch (...) {
            ack(false, "rejected: invalid actor id");
        }
        return;
    }

    ServerGameOverrides& ov = serverGameOverrides();

    if (commandStr == "modelist")
    {
        auto& cfg = CommunityServerConfig::instance();
        if (cfg.modes().empty()) cfg.load();
        std::string list;
        for (size_t i = 0; i < cfg.modes().size(); ++i) {
            if (i) list += " | ";
            list += std::to_string(i + 1) + "=" + cfg.modes()[i].id;
        }
        ack(true, list.c_str());
    }
    else if (commandStr.rfind("modestartnow ", 0) == 0)
    {
        auto& cfg = CommunityServerConfig::instance();
        if (cfg.modes().empty()) cfg.load();
        const int index = std::atoi(commandStr.c_str() + 13) - 1;
        if (index < 0 || index >= (int)cfg.modes().size()) ack(false, "rejected: invalid mode number");
        else {
            const auto& mode = cfg.modes()[(size_t)index];
            serverCommunityStartMatch(true, mode.id);
            ack(true, ("started now: " + mode.id + " (3-2-1)").c_str());
        }
    }
    else if (commandStr.rfind("modestart ", 0) == 0)
    {
        auto& cfg = CommunityServerConfig::instance();
        if (cfg.modes().empty()) cfg.load();
        const int index = std::atoi(commandStr.c_str() + 10) - 1;
        if (index < 0 || index >= (int)cfg.modes().size()) ack(false, "rejected: invalid mode number");
        else {
            const auto& mode = cfg.modes()[(size_t)index];
            serverCommunityStartMatch(false, mode.id);
            ack(true, ("started at intermission: " + mode.id + " (" + mode.name + ")").c_str());
        }
    }
    else if (commandStr == "startmelee" || commandStr == "startssbm")
    {
        // Keep the old command as an alias while the stable mode ID is SSBM.
        serverCommunityStartMatch(false, "ssbm");
        ack(true, "started at intermission: ssbm");
    }
    else if (commandStr.rfind("startnow ", 0) == 0 ||
             commandStr.rfind("start ", 0) == 0)
    {
        // By-id launch/named transition, e.g. `start payload`.
        const bool now = commandStr.rfind("startnow ", 0) == 0;
        const std::string modeId = commandStr.substr(now ? 9 : 6);
        auto& cfg = CommunityServerConfig::instance();
        if (cfg.modes().empty()) cfg.load();
        const CommunityMode* mode = cfg.modeById(modeId);
        if (!mode || mode->id.empty()) {
            ack(false, "rejected: unknown mode id");
        } else {
            serverCommunityStartMatch(now, mode->id);
            ack(true, (std::string(now ? "started now: " : "started at intermission: ") +
                       mode->id).c_str());
        }
    }
    else if (commandStr.rfind("meleeattack", 0) == 0)
    {
        // Host/dev hook to start a named Captain Falcon action. The move set,
        // phases, hitbox, percent, knockback, and impulse all come from
        // config/weapons.json via serverMeleeStartAction.
        const size_t sp = commandStr.find(' ');
        const std::string actionId =
            sp == std::string::npos ? std::string("a_ground_punch")
                                    : commandStr.substr(sp + 1);
        const bool started = serverMeleeStartAction(
            it->second, actionId, serverGamemodeState().currentServerTick);
        ack(started, started ? ("melee action: " + actionId).c_str()
                             : "rejected: no melee move set or unknown action");
    }
    else if (commandStr == "juggernaut_skip")
    {
        ServerGamemodeState& match = serverGamemodeState();
        if (match.matchMode != "juggernaut" || !match.objectiveRounds)
            ack(false, "rejected: Juggernaut mode is not active");
        else {
            serverGamemodeRequestJuggernautSkip();
            ack(true, "applied: Juggernaut round skipped as a draw");
        }
    }
    else if (commandStr == "maplist")
    {
        const auto catalog = scanMapCatalog();
        std::string list;
        for (size_t i = 0; i < catalog.maps.size(); ++i) {
            if (i) list += " | ";
            list += std::to_string(i + 1) + "=" + catalog.maps[i].displayName;
        }
        ack(true, list.empty() ? "no maps found" : list.c_str());
    }
    else if (commandStr.rfind("mapchange ", 0) == 0)
    {
        const auto catalog = scanMapCatalog();
        const int index = std::atoi(commandStr.c_str() + 10) - 1;
        if (index < 0 || index >= (int)catalog.maps.size()) ack(false, "rejected: invalid map number");
        else {
            const std::string mapId = std::filesystem::path(catalog.maps[(size_t)index].assetPath).stem().string();
            serverGamemodeRequestMapChange(mapId);
            ack(true, ("applied: mapchange " + mapId).c_str());
        }
    }
    else if (commandStr == "npcdifflist")
    {
        std::vector<std::filesystem::path> presets;
        std::string list;
        std::error_code ec;
        for (const auto& entry : std::filesystem::directory_iterator("config/npcpresets", ec)) {
            if (entry.is_regular_file(ec) && entry.path().extension() == ".json") presets.push_back(entry.path());
        }
        std::sort(presets.begin(), presets.end());
        for (size_t i = 0; i < presets.size(); ++i) {
            if (i) list += " | ";
            list += std::to_string(i + 1) + "=" + presets[i].filename().string();
        }
        ack(true, list.empty() ? "no NPC presets found" : list.c_str());
    }
    else if (commandStr.rfind("npcdiffload ", 0) == 0)
    {
        std::vector<std::filesystem::path> presets;
        std::error_code ec;
        for (const auto& entry : std::filesystem::directory_iterator("config/npcpresets", ec))
            if (entry.is_regular_file(ec) && entry.path().extension() == ".json") presets.push_back(entry.path());
        std::sort(presets.begin(), presets.end());
        const int index = std::atoi(commandStr.c_str() + 12) - 1;
        if (index < 0 || index >= (int)presets.size()) ack(false, "rejected: invalid NPC preset number");
        else if (NpcDifficultyConfig::instance().load(presets[(size_t)index].string()))
            ack(true, ("applied: npcdiffload " + presets[(size_t)index].filename().string()).c_str());
        else ack(false, "rejected: NPC preset could not be loaded");
    }
    else if (commandStr == "npc_delete_all")
    {
        printf("%s [SERVER COMMAND] npc_delete_all by playerId=%u count=%zu\n",
               serverTimestamp(), it->second.id, npcs.size());
        std::vector<uint32_t> removedNpcIds;
        removedNpcIds.reserve(npcs.size());
        for (const auto& npc : npcs) removedNpcIds.push_back(npc.first);
        npcs.clear();
        // Keep the authoritative match snapshot in lockstep with the actor
        // store. Otherwise deleted NPC rows survive until a later timeout.
        ServerGamemodeState& match = serverGamemodeState();
        for (uint32_t npcId : removedNpcIds)
        {
            serverClearActorPreset(npcId);
            match.participants.erase(std::remove(match.participants.begin(), match.participants.end(), npcId),
                                     match.participants.end());
            match.participantNames.erase(npcId);
            match.ffaKills.erase(npcId);
            match.ffaDeaths.erase(npcId);
            match.matchTeams.erase(npcId);
        }
        match.ffaKills.clear();
        match.ffaDeaths.clear();
        match.stateBroadcastPending = true;
        ++match.stateVersion;
        ack(true, "applied: npc_delete_all");
    }
    else if (commandStr == "npc_void")
    {
        // Runtime test hook: drop every NPC below the existing world void
        // threshold. The normal void-death, stock, death, and respawn owners
        // still perform the actual death.
        const float voidZ = getVoidDeathConfig().killZ - 5.0f;
        size_t moved = 0;
        for (auto& npcEntry : npcs)
        {
            npcEntry.second.pos.z = voidZ;
            npcEntry.second.vel = glm::vec3(0.0f);
            npcEntry.second.health = 0;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Duel, StructuredLevel::Important,
                "npc_void.applied", std::to_string(npcEntry.first),
                "runtime test forced lethal NPC void state", tick,
                nlohmann::json{{"npc", npcEntry.first},
                               {"kill_z", getVoidDeathConfig().killZ},
                               {"health_after", npcEntry.second.health}});
            ++moved;
        }
        printf("%s [SERVER COMMAND] npc_void by playerId=%u count=%zu z=%.1f\n",
               serverTimestamp(), it->second.id, moved, voidZ);
        char ackMessage[96];
        std::snprintf(ackMessage, sizeof(ackMessage),
                      "applied: npc_void count=%zu", moved);
        ack(true, ackMessage);
    }
    else if (commandStr == "npc_unstuck")
    {
        if (!npcSystem)
        {
            ack(false, "rejected: server npc system unavailable");
            return;
        }
        ServerGamemodeState& match = serverGamemodeState();
        const glm::vec3 teamSpawn[2] = {
            match.spawnsAssigned ? match.spawnA : glm::vec3(0.0f),
            match.spawnsAssigned ? match.spawnB : glm::vec3(0.0f)};
        int teamIndex[2] = {0, 0};
        size_t moved = 0;
        for (Npc& npc : npcSystem->all())
        {
            if (npc.body.dead || npc.body.currentHp <= 0) continue;
            const int team = (npc.body.matchTeam == 1) ? 1 : 0;
            glm::vec3 spawn = teamSpawn[team];
            if (glm::length(spawn) < 0.001f)
                spawn = npc.body.respawnPosition;
            const int index = teamIndex[team]++;
            const float angle = (float)index * 2.39996323f;
            const float radius = 0.9f * std::sqrt((float)index);
            spawn += glm::vec3(std::cos(angle) * radius,
                               std::sin(angle) * radius, 0.0f);
            npc.body.pos = spawn;
            npc.body.respawnPosition = spawn;
            npc.body.vel = glm::vec3(0.0f);
            npc.body.externalImpulse = glm::vec3(0.0f);
            npc.body.ground.onGround = false;
            npc.body.ground.stableOnGround = false;
            npc.body.ground.hasWorldContact = false;
            npc.body.ground.realWorldContactThisFrame = false;
            npc.body.collision.supportActorKey = 0;
            npc.body.collision.supportActorVelocity = glm::vec3(0.0f);
            npc.finalPose = ActorFinalPoseState{};
            npc.spawnPosePending = true;
            npc.serverTargetId = 0;
            npc.prevHadTarget = false;
            npc.reactionTimer = 0.0f;
            npc.wasStuck = false;
            npc.movementStuckEpisodeActive = false;
            npc.navigator.reset();
            npc.body.syncLegacyStateToLayers();
            npc.body.updateModelWorldTransforms();
            auto mirrorIt = npcs.find(npc.id);
            if (mirrorIt != npcs.end())
            {
                mirrorIt->second.pos = spawn;
                mirrorIt->second.vel = glm::vec3(0.0f);
                ++mirrorIt->second.transformEpoch;
            }
            ++moved;
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Duel, StructuredLevel::Important,
            "npc_unstuck.applied", "all",
            "teleported living NPCs to team spawn", tick,
            nlohmann::json{{"count", moved},
                           {"spawn_team_0", {teamSpawn[0].x, teamSpawn[0].y, teamSpawn[0].z}},
                           {"spawn_team_1", {teamSpawn[1].x, teamSpawn[1].y, teamSpawn[1].z}}});
        printf("%s [SERVER COMMAND] npc_unstuck by playerId=%u count=%zu\n",
               serverTimestamp(), it->second.id, moved);
        char ackMessage[96];
        std::snprintf(ackMessage, sizeof(ackMessage),
                      "applied: npc_unstuck count=%zu", moved);
        ack(true, ackMessage);
    }
    else if (commandStr == "respawn_all")
    {
        serverRespawnAllActors(sock, players, npcs, tick, totalPacketsOut);
        ack(true, "applied: respawn_all");
    }
    else if (commandStr == "objective_give" ||
             commandStr.rfind("objective_give ", 0) == 0)
    {
        const std::string arg = commandStr.size() > 15
            ? commandStr.substr(15) : std::string("self");
        uint32_t target = it->second.id;
        bool valid = true;
        if (!arg.empty() && arg != "self")
        {
            try
            {
                target = (uint32_t)std::stoul(arg);
            }
            catch (...)
            {
                valid = false;
            }
        }
        if (!valid)
        {
            ack(false, "rejected: objective_give <self|actor_id>");
        }
        else
        {
            serverGamemodeRequestObjectiveGive(it->second.id, target);
            ack(true, "queued: objective_give");
        }
    }
    else if (commandStr.rfind("healthall ", 0) == 0)
    {
        const std::string arg = commandStr.substr(10);
        bool applied = false;
        if (arg == "default" || arg == "reset")
        {
            ov.maxHpOverride = 0;
            Debug::warn(Debug::Category::Networking,
                "%s [SERVER COMMAND] healthall default (max HP 100)\n", serverTimestamp());
            ack(true, "applied: healthall default (max HP 100)");
            applied = true;
        }
        else
        {
            try
            {
                int value = std::stoi(arg);
                ov.maxHpOverride = value > 0 ? value : 0;
                Debug::warn(Debug::Category::Networking,
                    "%s [SERVER COMMAND] healthall=%d (all future spawns + kill-heals)\n",
                    serverTimestamp(), ov.maxHpOverride);
                ack(true, ("applied: healthall " + std::to_string(ov.maxHpOverride)).c_str());
                applied = true;
            }
            catch (...)
            {
                Debug::warn(Debug::Category::Networking,
                    "%s [SERVER COMMAND] healthall invalid value=\"%s\"\n",
                    serverTimestamp(), arg.c_str());
                ack(false, "rejected: invalid healthall value");
            }
        }
        if (applied)
        {
            // Retroactively heal every alive entity to the new max so
            // "healthall 999" immediately shows 999/999, not just future spawns.
            const int overrideHp = ov.maxHpOverride;
            size_t healedPlayers = 0;
            size_t healedNpcs = 0;
            for (auto& kv : players)
                if (!kv.second.dead)
                {
                    const ActorSpawnProfile profile = serverResolveActorSpawnProfile(kv.first);
                    const int effectiveMax = overrideHp > 0 ? overrideHp
                        : (kv.second.healthOverrideEnabled ? kv.second.healthOverrideValue
                        : (profile.health > 0 ? profile.health : 100));
                    kv.second.maxHealth = effectiveMax;
                    kv.second.health = effectiveMax;
                    ++healedPlayers;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Network, StructuredLevel::Important,
                        "server.healthall.actor.applied", std::to_string(kv.first),
                        "healthall set live player current and maximum HP",
                        tick,
                        nlohmann::json{{"command", commandStr},
                                       {"actor_id", kv.first},
                                       {"actor_type", "player"},
                                       {"current_hp", kv.second.health},
                                       {"max_health", kv.second.maxHealth},
                                       {"dead", kv.second.dead},
                                       {"spawn_generation", kv.second.spawnGeneration}});
                }
            for (auto& kv : npcs)
            {
                if (kv.second.health <= 0) continue;
                const ActorSpawnProfile profile = serverResolveActorSpawnProfile(kv.first);
                int effectiveMax = overrideHp > 0 ? overrideHp
                    : (profile.health > 0 ? profile.health : 100);
                bool updatedBody = false;
                if (npcSystem)
                {
                    for (Npc& npc : npcSystem->all())
                    {
                        if (npc.id != kv.first || npc.body.dead || npc.body.currentHp <= 0)
                            continue;
                        if (overrideHp <= 0 && profile.health <= 0 && npc.body.maxHp > 0)
                            effectiveMax = npc.body.maxHp;
                        // The real NPC body owns combat and AI health state. Keep
                        // its maximum in sync with the server snapshot mirror.
                        npc.body.maxHp = effectiveMax;
                        npc.body.currentHp = effectiveMax;
                        updatedBody = true;
                        break;
                    }
                }
                kv.second.health = effectiveMax;
                if (updatedBody)
                {
                    ++healedNpcs;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Network, StructuredLevel::Important,
                        "server.healthall.actor.applied", std::to_string(kv.first),
                        "healthall set live NPC body and snapshot current and maximum HP",
                        tick,
                        nlohmann::json{{"command", commandStr},
                                       {"actor_id", kv.first},
                                       {"actor_type", "npc"},
                                       {"current_hp", effectiveMax},
                                       {"max_health", effectiveMax},
                                       {"mirror_health", kv.second.health},
                                       {"dead", false}});
                }
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "server.healthall.applied", std::to_string(it->second.id),
                "healthall updated live authoritative player and NPC health",
                tick,
                nlohmann::json{{"command", commandStr},
                               {"accepted", true},
                               {"override_hp", overrideHp},
                               {"players_healed", healedPlayers},
                               {"npcs_healed", healedNpcs},
                               {"npc_system_available", npcSystem != nullptr}});
        }
    }
    else if (commandStr.rfind("damageall ", 0) == 0)
    {
        // Host-only diagnostic stimulus: apply authoritative environmental
        // damage to every live actor through the shared damage owner. Used to
        // exercise the survival zero-actor early end without adding a mode
        // branch or a second damage path.
        int value = 0;
        bool valid = true;
        try { value = std::stoi(commandStr.substr(10)); }
        catch (...) { valid = false; }
        if (!valid || value <= 0) {
            ack(false, "rejected: damageall <positive_hp>");
        } else {
            size_t hitPlayers = 0;
            size_t killedPlayers = 0;
            for (auto& kv : players) {
                if (kv.second.dead) continue;
                const ServerDamageResult result = applyServerDamage(
                    players, kv.second, it->second.id, value, glm::vec3(0.0f),
                    ServerDamageSource::Environment);
                if (result.applied) ++hitPlayers;
                if (result.killed) ++killedPlayers;
            }
            size_t hitNpcs = 0;
            for (auto& kv : npcs) {
                if (kv.second.health <= 0) continue;
                kv.second.health = 0;
                ++hitNpcs;
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "server.damageall.applied", std::to_string(it->second.id),
                "host applied environmental damage to every live actor", tick,
                nlohmann::json{{"command", commandStr},
                               {"damage", value},
                               {"players_hit", hitPlayers},
                               {"players_killed", killedPlayers},
                               {"npcs_killed", hitNpcs}});
            ack(true, ("applied: damageall " + std::to_string(value)).c_str());
        }
    }
    else if (commandStr == "setspawn_set")
    {
        // The host's current position becomes the spawn for every entity.
        ov.spawnOverridePosition = it->second.pos;
        ov.spawnOverrideEnabled = true;
        Debug::warn(Debug::Category::Networking,
            "%s [SERVER COMMAND] setspawn_set pos=(%.2f,%.2f,%.2f) enabled=1\n",
            serverTimestamp(), ov.spawnOverridePosition.x,
            ov.spawnOverridePosition.y, ov.spawnOverridePosition.z);
        ack(true, "applied: setspawn_set");
    }
    else if (commandStr.rfind("setspawn ", 0) == 0)
    {
        ov.spawnOverrideEnabled = commandStr.substr(9) == "1";
        Debug::warn(Debug::Category::Networking,
            "%s [SERVER COMMAND] setspawn=%d\n",
            serverTimestamp(), (int)ov.spawnOverrideEnabled);
        ack(true, ov.spawnOverrideEnabled ? "applied: setspawn 1" : "applied: setspawn 0");
    }
    else if (commandStr.rfind("changemap ", 0) == 0)
    {
        // Live map change without restarting (duel mode). Applied next tick by
        // serverGamemodeTick, which owns the world + player teleports.
        const std::string mapId = commandStr.substr(10);
        serverGamemodeRequestMapChange(mapId);
        Debug::warn(Debug::Category::Duel,
            "%s [SERVER COMMAND] changemap -> %s by playerId=%u\n",
            serverTimestamp(), mapId.c_str(), it->second.id);
        ack(true, ("applied: changemap " + mapId).c_str());
    }
    else if (commandStr.rfind("procedural_world_start ", 0) == 0)
    {
        if (MimitaProcedural::proceduralWorldConfig().modes.empty())
            MimitaProcedural::loadProceduralWorldConfig();
        const std::string rest = commandStr.substr(23);
        std::string modeId = rest;
        uint32_t seed = MimitaProcedural::proceduralWorldConfig().defaultSeed;
        const size_t space = rest.find(' ');
        if (space != std::string::npos)
        {
            modeId = rest.substr(0, space);
            try { seed = (uint32_t)std::stoul(rest.substr(space + 1)); }
            catch (...) { /* keep default seed */ }
        }
        if (!MimitaProcedural::proceduralModeById(modeId))
        {
            ack(false, "rejected: unknown procedural mode");
        }
        else
        {
            ServerGamemodeState& state = serverGamemodeState();
            state.pendingProcedural.start = true;
            state.pendingProcedural.modeId = modeId;
            state.pendingProcedural.seed = seed;
            state.pendingProcedural.requesterId = it->second.id;
            Debug::warn(Debug::Category::General,
                "%s [SERVER COMMAND] procedural_world_start mode=%s seed=%u by playerId=%u\n",
                serverTimestamp(), modeId.c_str(), seed, it->second.id);
            ack(true, ("applied: procedural_world_start " + modeId).c_str());
        }
    }
    else if (commandStr == "procedural_world_stop")
    {
        ServerGamemodeState& state = serverGamemodeState();
        state.pendingProcedural.stop = true;
        ack(true, "applied: procedural_world_stop");
    }
    else if (commandStr == "procedural_world_generate_next")
    {
        ServerGamemodeState& state = serverGamemodeState();
        const auto& p = state.procedural;
        if (p.enabled && p.roomState == MimitaProcedural::ProceduralRoomState::Active &&
            p.aliveEncounterActors > 0)
        {
            ack(false, "rejected: current encounter still alive");
        }
        else
        {
            state.pendingProcedural.generateNext = true;
            ack(true, "applied: procedural_world_generate_next");
        }
    }
    else
    {
        printf("%s [SERVER COMMAND] unknown cmd=\"%s\" from playerId=%u\n",
               serverTimestamp(), commandStr.c_str(), it->second.id);
        ack(false, "rejected: unknown command");
    }
}

// Broadcast a peer's connection-state change (disconnected / reconnected) to
// every other client so observers can show the red reconnect effect on the
// frozen body and the green effect on recovery. The target player is skipped
// (they cannot receive it while disconnected anyway).
static void broadcastPlayerConnectionState(
    SOCKET sock,
    const std::unordered_map<uint32_t, ServerPlayer>& players,
    uint32_t targetPlayerId,
    bool connected,
    uint64_t disconnectedAtMs,
    uint64_t& totalPacketsOut)
{
    PlayerConnectionStatePacket packet{};
    packet.header.type = PACKET_PLAYER_CONNECTION_STATE;
    packet.header.playerId = targetPlayerId;
    packet.connected = connected ? 1 : 0;
    packet.disconnectedAtMs = disconnectedAtMs;
    for (const auto& kv : players)
    {
        if (kv.first == targetPlayerId)
            continue;
        if (serverSendToPlayer(sock, kv.second, &packet, sizeof(packet)))
            ++totalPacketsOut;
    }
}

void handleClientTimeout(std::unordered_map<uint32_t, ServerPlayer>& players,
                         SOCKET sock, uint32_t tick, uint64_t& totalPacketsOut)
{
    const auto& cfg = NetworkingConfig::instance().data();
    const uint64_t staleThreshold = (uint64_t)cfg.timeouts.stalePacketThresholdMs;
    const uint64_t hardTimeout = (uint64_t)cfg.timeouts.clientTimeoutMs;
    const uint64_t graceMs = (uint64_t)cfg.retries.reconnectGraceMs;
    const uint64_t now = nowMs();

    const auto emitPeerHealth = [&](const ServerPlayer& player,
                                    const char* eventName, const char* stage,
                                    const char* result, const char* reason,
                                    const char* nextExpected,
                                    nlohmann::json fields) {
        NetworkEvents::Context context;
        context.role = "server";
        context.transport = player.transportHandle != kNoServerTransport
            ? "ice" : "udp";
        context.connectionId = player.id;
        context.playerId = player.id;
        NetworkEvents::emit(context, eventName, stage, result, reason,
                            nextExpected, tick, std::move(fields),
                            __FILE__, __LINE__, __func__);
    };

    std::vector<uint32_t> toRemove;
    for (auto& kv : players)
    {
        ServerPlayer& p = kv.second;
        const uint64_t silentMs = now - p.lastHeardMs;

        if (silentMs <= staleThreshold)
        {
            // Healthy. If this player had been marked stale, they recovered:
            // unfreeze, clear grace, and broadcast "reconnected" exactly once.
            if (p.connectionStale)
            {
                p.connectionStale = false;
                p.disconnectedSinceMs = 0;
                if (p.connectionStateNotified)
                {
                    p.connectionStateNotified = false;
                    emitPeerHealth(p, "network.server.peer.health", "recovered",
                                   "ok", "peer_recovered",
                                   "network.session.health",
                                   {{"silence_ms", silentMs},
                                    {"slot_state", "healthy"},
                                    {"stale_threshold_ms", staleThreshold},
                                    {"hard_timeout_ms", hardTimeout}});
                    printf("%s [SERVER RECONNECTED] id=%u name=\"%s\" after %llums silent\n",
                           serverTimestamp(), p.id, p.name.c_str(),
                           (unsigned long long)(now - p.lastHeardMs));
                    broadcastPlayerConnectionState(sock, players, p.id, true,
                                                   0, totalPacketsOut);
                }
            }
            continue;
        }

        // First crossing the stale threshold: freeze the body and start grace.
        if (!p.connectionStale)
        {
            p.connectionStale = true;
            p.disconnectedSinceMs = now;
            emitPeerHealth(p, "network.server.peer.health", "stale",
                           "degraded", "silence_exceeded_stale_threshold",
                           "network.server.reconnect.received",
                           {{"silence_ms", silentMs},
                            {"slot_state", "held"},
                            {"stale_threshold_ms", staleThreshold},
                            {"hard_timeout_ms", hardTimeout},
                            {"grace_deadline_ms",
                             p.lastHeardMs + hardTimeout + graceMs}});
            emitPeerHealth(p, "network.server.timeout.stale", "stale",
                           "degraded", "silence_exceeded_stale_threshold",
                           "network.server.reconnect.received",
                           {{"silence_ms", silentMs},
                            {"slot_state", "held"},
                            {"stale_threshold_ms", staleThreshold},
                            {"hard_timeout_ms", hardTimeout},
                            {"grace_deadline_ms",
                             p.lastHeardMs + hardTimeout + graceMs}});
            printf("%s [SERVER STALE] id=%u name=\"%s\" lastHeard=%llums ago — body frozen, "
                   "slot kept for reconnect\n",
                   serverTimestamp(), p.id, p.name.c_str(),
                   (unsigned long long)silentMs);
        }

        // Full give-up: slot dies clientTimeoutMs + graceMs after the last
        // heard packet, matching the client's own 60s reconnect window so a
        // client still trying inside its grace never finds its token revoked.
        const uint64_t deadline = p.lastHeardMs + hardTimeout + graceMs;
        if (now >= deadline)
        {
            emitPeerHealth(p, "network.server.timeout.expired", "expired",
                           "terminal", "reconnect_grace_expired", "none",
                           {{"silence_ms", silentMs},
                            {"slot_state", "released"},
                            {"stale_threshold_ms", staleThreshold},
                            {"hard_timeout_ms", hardTimeout},
                            {"grace_deadline_ms", deadline},
                            {"grace_remaining_ms", 0}});
            emitPeerHealth(p, "network.server.reconnect.expired", "expired",
                           "terminal", "reconnect_grace_expired",
                           "network.server.player.removed",
                           {{"silence_ms", silentMs},
                            {"slot_state", "released"},
                            {"grace_deadline_ms", deadline},
                            {"grace_remaining_ms", 0}});
            printf("%s [NET DISCONNECT] reason=grace_expired id=%u name=\"%s\" "
                   "silent=%llums slotReleased=1\n",
                   serverTimestamp(), p.id, p.name.c_str(),
                   (unsigned long long)silentMs);
            // Broadcast leave message to all remaining players
            {
                std::string leaveMsg = std::string(p.name) + " left the game";
                broadcastServerChatMessage(sock, players, 0, totalPacketsOut, leaveMsg.c_str());
            }
            if (p.transportHandle != kNoServerTransport)
            {
                mimita::game::closeSession(p.transportHandle);
                p.transportHandle = kNoServerTransport;
            }
            toRemove.push_back(p.id);
            continue;
        }

        // Once the connection is judged truly lost (past the hard timeout),
        // notify every other client exactly once so they show the red effect.
        if (!p.connectionStateNotified && silentMs > hardTimeout)
        {
            p.connectionStateNotified = true;
            emitPeerHealth(p, "network.server.peer.health", "lost",
                           "degraded", "silence_exceeded_hard_timeout",
                           "network.server.reconnect.received",
                           {{"silence_ms", silentMs},
                            {"slot_state", "held"},
                            {"stale_threshold_ms", staleThreshold},
                            {"hard_timeout_ms", hardTimeout},
                            {"grace_deadline_ms", deadline}});
            printf("%s [SERVER PEER LOST] id=%u name=\"%s\" silent=%llums — notifying peers\n",
                   serverTimestamp(), p.id, p.name.c_str(),
                   (unsigned long long)silentMs);
            broadcastPlayerConnectionState(sock, players, p.id, false,
                                           p.disconnectedSinceMs, totalPacketsOut);
        }
    }

    for (uint32_t id : toRemove) {
        const auto it = players.find(id);
        if (it != players.end())
            serverLogPlayerSessionRemoval(it->second, "reconnect_grace_expired",
                                          now, tick, players.size());
        serverClearActorPreset(id);
        players.erase(id);
    }
}

void checkVoidDeath(std::unordered_map<uint32_t, ServerPlayer>& players,
                    std::unordered_map<uint32_t, ServerNpc>& npcs)
{
    const VoidDeathConfig& vdc = getVoidDeathConfig();
    if (!vdc.enabled)
        return;

    for (auto& kv : players)
    {
        if (!kv.second.dead && kv.second.pos.z < vdc.killZ &&
            !kv.second.connectionStale)   // never kill a body while it is reconnecting
        {
            kv.second.health = 0;
            kv.second.dead = true;
            serverConsumeNpcWaveLife(kv.second.id);
            emitPvPKillPersistenceEvent(players, 0, kv.second.id, "environment", 0,
                                       kv.second.pos, kv.second.pos);
            kv.second.respawnSeconds = serverPlayerRespawnsEnabled(kv.second.id)
                ? serverActorRespawnSeconds(kv.second.id) : -1.0f;
            kv.second.vel = glm::vec3(0.0f);
            printf("%s [SERVER VOID DEATH] playerId=%u name=%s z=%.1f killZ=%.1f\n",
                   serverTimestamp(), kv.second.id, kv.second.name.c_str(),
                   kv.second.pos.z, vdc.killZ);
        }
    }
    for (auto& kv : npcs)
    {
        if (kv.second.pos.z < vdc.killZ)
        {
            printf("%s [SERVER VOID DEATH] npcId=%u z=%.1f killZ=%.1f\n",
                   serverTimestamp(), kv.second.entityId,
                   kv.second.pos.z, vdc.killZ);
            kv.second.health = 0;
            kv.second.vel = glm::vec3(0.0f);
            // No position overwrite here: simulateSharedNpcs respawns the real
            // body at its actual map spawn point (respawnServerNpc). The old
            // hardcoded (1+(id-1)*1.5, 5, 30) sent NPCs to a placeholder pos
            // that had nothing to do with the map.
        }
    }
}

} // namespace MimitaNet
