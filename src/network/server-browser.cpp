// 08 05 2026, 09 05
/* purpose
* Implements the public server browser data model for the online menu.
* Fetches the coordinator /list and runs short UDP ping probes per server.
* Uses one background refresh thread so the menu never blocks on HTTP/UDP.
* Does NOT render UI, own the coordinator API, or manage ICE transports.
* Does NOT register rooms, join games, or mutate server state.
* Does NOT own socket lifecycle beyond short-lived probe sockets.
*/

#include "network/schema/packet-session.h"
#include "network/schema/packet-ids.h"
#include "network/server-browser.h"
#include "game/job-bridge-module.h"
#include "game/socket-bridge-module.h"
#include "network/net_common.h"
#include "network/coordinator-client.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"

#include <atomic>
#include <mutex>
#include <thread>
#include <unordered_set>

namespace MimitaNet {

namespace {

constexpr uint64_t REFRESH_INTERVAL_MS = 3000;
constexpr uint64_t PING_TIMEOUT_MS = 800;

std::vector<ServerBrowserEntry> gEntries;
std::mutex gMutex;
std::atomic<bool> gRefreshRunning{false};
uint64_t gLastRefreshMs = 0;
bool gRefreshRequested = false;
bool gWsaStarted = false;
std::string gOwnRoomCode;
std::unordered_set<std::string> gKnownCodes;
std::vector<ServerAnnouncement> gAnnouncements;
bool gInitialSnapshotReceived = false;

// Probe one server with a raw PING packet; unreachable hosts time out.
ServerBrowserPing probeServerPing(const ServerListEntry& e)
{
    ServerBrowserPing out;
    std::string host = e.publicIp;
    if (host.empty() || e.port <= 0)
        return out;
    if (!gOwnRoomCode.empty() && gOwnRoomCode == e.code)
        host = "127.0.0.1";

    sockaddr_in addr{};
    if (!parseAddress(host + ":" + std::to_string(e.port), addr))
        return out;

    SOCKET s = static_cast<SOCKET>(mimita::game::openUdpSocket());
    if (s == INVALID_SOCKET)
        return out;


    mimita::game::setSocketRecvTimeout(s, PING_TIMEOUT_MS);

    PingPacket ping{};
    ping.header.magic = PROTOCOL_MAGIC;
    ping.header.version = PROTOCOL_VERSION;
    ping.header.type = PACKET_PING;
    ping.header.tick = 0;
    ping.header.playerId = 0;
    ping.clientTimeMs = nowMs();

    mimita::game::sendToSocket(s, &ping, sizeof(ping), &addr);

    char buf[256];
    sockaddr_in from{};
    std::uint32_t n = 0;
    bool wouldBlock = false;
    mimita::game::recvFromSocket(s, buf, sizeof(buf), &from, &n, &wouldBlock);
    mimita::game::closeSocket(s);

    if (n >= (int)sizeof(PingPacket))
    {
        const PingPacket* pong = reinterpret_cast<const PingPacket*>(buf);
        if (pong->header.magic == PROTOCOL_MAGIC &&
            pong->header.version == PROTOCOL_VERSION &&
            pong->header.type == PACKET_PING)
        {
            uint64_t rtt = nowMs() - pong->clientTimeMs;
            out.reachable = true;
            out.pingMs = (uint32_t)(rtt > 9999 ? 9999 : rtt);
        }
    }
    return out;
}

// Background worker: fetch the coordinator list and ping each server.
void refreshWorker()
{
    std::vector<ServerListEntry> raw = coordinatorServerList();
    std::vector<ServerBrowserEntry> fresh;
    fresh.reserve(raw.size());
    for (const ServerListEntry& e : raw)
    {
        ServerBrowserEntry be;
        be.code = e.code;
        be.serverName = e.serverName;
        be.hostPlayerName = e.hostPlayerName;
        be.map = e.map;
        be.gamemode = e.gamemode;
        be.players = e.players;
        be.maxPlayers = e.maxPlayers;
        be.passwordProtected = e.passwordProtected;
        be.uptimeSeconds = e.uptimeSeconds;
        be.publicIp = e.publicIp;
        be.port = e.port;
        fresh.push_back(std::move(be));
    }
    {
        std::lock_guard<std::mutex> lock(gMutex);
        std::unordered_set<std::string> currentCodes;
        currentCodes.reserve(fresh.size());
        for (const ServerBrowserEntry& entry : fresh) {
            currentCodes.insert(entry.code);
            if (gInitialSnapshotReceived &&
                gKnownCodes.find(entry.code) == gKnownCodes.end()) {
                ServerAnnouncement announcement;
                announcement.code = entry.code;
                announcement.serverName = entry.serverName;
                announcement.hostPlayerName = entry.hostPlayerName;
                announcement.map = entry.map;
                announcement.gamemode = entry.gamemode;
                announcement.players = entry.players;
                announcement.maxPlayers = entry.maxPlayers;
                announcement.passwordProtected = entry.passwordProtected;
                announcement.ping = entry.ping;
                gAnnouncements.push_back(std::move(announcement));
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Network, StructuredLevel::Important,
                    "network.server-announcement.queued", entry.code,
                    "coordinator server list reported one newly started public room",
                    0,
                    {{"room_code", entry.code},
                     {"server_name", entry.serverName},
                     {"host_player", entry.hostPlayerName},
                     {"map", entry.map}, {"mode", entry.gamemode},
                     {"source", "coordinator-server-list"}},
                    __FILE__, __LINE__, __func__);
                Debug::log(Debug::Category::Networking,
                    "[SERVER DISCOVERY] new room=%s host=%s name=%s mode=%s map=%s ping=%s\n",
                    entry.code.c_str(), entry.hostPlayerName.c_str(), entry.serverName.c_str(),
                    entry.gamemode.c_str(), entry.map.c_str(),
                    entry.ping.reachable ? std::to_string(entry.ping.pingMs).c_str() : "unknown");
            }
        }
        gKnownCodes.insert(currentCodes.begin(), currentCodes.end());
        gInitialSnapshotReceived = true;
    }

    // Queue API-discovered starts before the optional per-server ping probes;
    // an unreachable listing must not delay its one-time announcement.
    for (size_t i = 0; i < raw.size(); ++i)
        fresh[i].ping = probeServerPing(raw[i]);

    {
        std::lock_guard<std::mutex> lock(gMutex);
        gEntries = std::move(fresh);
    }
    gRefreshRunning = false;
}

} // anonymous namespace

void serverBrowserInit()
{
    if (!gWsaStarted)
    {
        netStartup();
        gWsaStarted = true;
    }
}

void serverBrowserTick()
{
    serverBrowserInit();
    if (gRefreshRunning)
        return;
    uint64_t now = nowMs();
    bool due = (now - gLastRefreshMs >= REFRESH_INTERVAL_MS);
    if (!due && !gRefreshRequested)
        return;
    gLastRefreshMs = now;
    gRefreshRequested = false;
    gRefreshRunning = true;
    mimita::game::runDetached([] { refreshWorker(); }, "server-browser-refresh");
}

void serverBrowserRequestRefresh()
{
    gRefreshRequested = true;
}

void serverBrowserSetOwnRoomCode(const std::string& code)
{
    std::lock_guard<std::mutex> lock(gMutex);
    gOwnRoomCode = code;
}

void serverBrowserEntries(std::vector<ServerBrowserEntry>& out)
{
    std::lock_guard<std::mutex> lock(gMutex);
    out = gEntries;
}

bool serverBrowserRefreshing()
{
    return gRefreshRunning.load();
}

void serverBrowserTakeAnnouncements(std::vector<ServerAnnouncement>& out)
{
    std::lock_guard<std::mutex> lock(gMutex);
    out = std::move(gAnnouncements);
    gAnnouncements.clear();
}

} // namespace MimitaNet
