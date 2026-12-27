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
#include <unordered_map>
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
std::unordered_map<std::string, std::string> gNoticeIdByCode;
std::vector<ServerAnnouncement> gAnnouncements;
std::vector<ServerAnnouncementWithdrawal> gWithdrawals;
bool gInitialSnapshotReceived = false;
uint64_t gNoticeCounter = 0;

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
    const uint64_t refreshStartedMs = nowMs();
    const uint64_t refreshCycleMs = gLastRefreshMs && refreshStartedMs >= gLastRefreshMs
        ? refreshStartedMs - gLastRefreshMs : 0;
    std::vector<ServerListEntry> raw = coordinatorServerList();
    const uint64_t coordinatorRequestMs = nowMs() - refreshStartedMs;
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
        be.protocolVersion = e.protocolVersion;
        be.contentSchema = e.contentSchema;
        fresh.push_back(std::move(be));
    }
    {
        std::lock_guard<std::mutex> lock(gMutex);
        std::unordered_set<std::string> currentCodes;
        currentCodes.reserve(fresh.size());
        for (const ServerBrowserEntry& entry : fresh)
            currentCodes.insert(entry.code);

        for (auto it = gNoticeIdByCode.begin(); it != gNoticeIdByCode.end(); ) {
            if (currentCodes.find(it->first) == currentCodes.end()) {
                ServerAnnouncementWithdrawal withdrawal;
                withdrawal.noticeId = it->second;
                withdrawal.code = it->first;
                withdrawal.reason = "room-left-list";
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Network, StructuredLevel::Important,
                    "network.server-announcement.withdrawn", withdrawal.noticeId,
                    "the listed room disappeared or expired", 0,
                    {{"notice_id", withdrawal.noticeId},
                     {"room_code", withdrawal.code},
                     {"reason_code", withdrawal.reason}},
                    __FILE__, __LINE__, __func__);
                gWithdrawals.push_back(std::move(withdrawal));
                it = gNoticeIdByCode.erase(it);
            } else {
                ++it;
            }
        }

        for (const ServerBrowserEntry& entry : fresh) {
            if (gInitialSnapshotReceived &&
                gKnownCodes.find(entry.code) == gKnownCodes.end() &&
                entry.code != gOwnRoomCode) {
                ServerAnnouncement announcement;
                announcement.noticeId = "sn:" + std::to_string(++gNoticeCounter) +
                    ":" + std::to_string(nowMs());
                announcement.code = entry.code;
                announcement.serverName = entry.serverName;
                announcement.hostPlayerName = entry.hostPlayerName;
                announcement.map = entry.map;
                announcement.gamemode = entry.gamemode;
                announcement.players = entry.players;
                announcement.maxPlayers = entry.maxPlayers;
                announcement.passwordProtected = entry.passwordProtected;
                announcement.protocolVersion = entry.protocolVersion;
                announcement.contentSchema = entry.contentSchema;
                announcement.ping = entry.ping;
                gNoticeIdByCode[entry.code] = announcement.noticeId;
                const std::string noticeId = announcement.noticeId;
                gAnnouncements.push_back(std::move(announcement));
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Network, StructuredLevel::Important,
                    "network.server-announcement.queued", noticeId,
                    "coordinator server list reported one newly started public room",
                    0,
                    {{"notice_id", noticeId},
                     {"room_code", entry.code},
                     {"server_name", entry.serverName},
                     {"host_player", entry.hostPlayerName},
                     {"map", entry.map}, {"mode", entry.gamemode},
                     {"players", entry.players}, {"max_players", entry.maxPlayers},
                     {"password_protected", entry.passwordProtected},
                     {"protocol_version", entry.protocolVersion},
                     {"content_schema", entry.contentSchema},
                     {"refresh_cycle_ms", refreshCycleMs},
                     {"coordinator_request_ms", coordinatorRequestMs},
                     {"source", "coordinator-server-list"}},
                    __FILE__, __LINE__, __func__);
                Debug::log(Debug::Category::Networking,
                    "[SERVER DISCOVERY] new room=%s notice=%s host=%s name=%s mode=%s map=%s\n",
                    entry.code.c_str(), noticeId.c_str(), entry.hostPlayerName.c_str(),
                    entry.serverName.c_str(), entry.gamemode.c_str(), entry.map.c_str());
            }
        }
        gKnownCodes = std::move(currentCodes);
        const bool wasInitial = gInitialSnapshotReceived;
        gInitialSnapshotReceived = true;
        if (!wasInitial) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Network, StructuredLevel::Important,
                "network.server-browser.snapshot", "",
                "initial coordinator server list baseline established", 0,
                {{"initial", true}, {"room_count", fresh.size()},
                 {"revision", gNoticeCounter}},
                __FILE__, __LINE__, __func__);
        }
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

void serverBrowserTakeWithdrawals(std::vector<ServerAnnouncementWithdrawal>& out)
{
    std::lock_guard<std::mutex> lock(gMutex);
    out = std::move(gWithdrawals);
    gWithdrawals.clear();
}

void serverBrowserDismissNotice(const std::string& noticeId)
{
    if (noticeId.empty()) return;
    std::lock_guard<std::mutex> lock(gMutex);
    for (auto it = gNoticeIdByCode.begin(); it != gNoticeIdByCode.end(); ) {
        if (it->second == noticeId)
            it = gNoticeIdByCode.erase(it);
        else
            ++it;
    }
}

} // namespace MimitaNet
