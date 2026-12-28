// R-DISCORD-PRESENCE-01 / docs/specs/social/discord-integration.md
// Owns the client social presence lease, friend presence cache, Discord link
// token bridge and join-reference resolution. Never owns gameplay transport:
// accepted joins enter the shared queueServerJoin/coordinator/ICE path.
#include "social/social-client.h"

#include "auth/auth-system.h"
#include "social/discord-presence.h"
#include "debug/structured-log.h"
#include "game/job-bridge-module.h"
#include "game/resident-state-module.h"
#include "gui/gui-main.h"
#include "network/multiplayer-context.h"
#include "network/server-listen-state.h"
#include "notifications/notifications.h"

#include <nlohmann/json.hpp>
#include <windows.h>
#include <winhttp.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <vector>

using json = nlohmann::json;

namespace {

using Clock = std::chrono::steady_clock;

std::string makeId(const char* prefix)
{
    std::random_device rd;
    char buf[64]{};
    snprintf(buf, sizeof(buf), "%s%08x%08x%08x", prefix,
             (unsigned)rd(), (unsigned)rd(), (unsigned)rd());
    return buf;
}

uint64_t nowMs()
{
    return (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
        Clock::now().time_since_epoch()).count();
}

std::string socialBaseUrl()
{
    const char* env = std::getenv("MIMITA_SOCIAL_URL");
    std::string base = env && *env ? env : "https://mimita.fun";
    while (!base.empty() && base.back() == '/') base.pop_back();
    return base;
}

std::wstring widen(const std::string& s)
{
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring out((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), out.data(), n);
    return out;
}

struct ParsedUrl {
    std::wstring host;
    std::wstring path;
    INTERNET_PORT port = 0;
    bool secure = false;
};

bool parseUrl(const std::string& url, ParsedUrl& out)
{
    std::wstring w = widen(url);
    URL_COMPONENTSW c{};
    wchar_t host[256]{}, path[2048]{}, extra[2048]{};
    c.dwStructSize = sizeof(c);
    c.lpszHostName = host; c.dwHostNameLength = 256;
    c.lpszUrlPath = path; c.dwUrlPathLength = 2048;
    c.lpszExtraInfo = extra; c.dwExtraInfoLength = 2048;
    if (!WinHttpCrackUrl(w.c_str(), 0, 0, &c)) return false;
    out.secure = c.nScheme == INTERNET_SCHEME_HTTPS;
    out.host.assign(c.lpszHostName, c.dwHostNameLength);
    out.path.assign(c.lpszUrlPath, c.dwUrlPathLength);
    out.path.append(c.lpszExtraInfo, c.dwExtraInfoLength);
    if (out.path.empty()) out.path = L"/";
    out.port = c.nPort;
    return true;
}

bool httpRequest(const std::string& method, const std::string& url,
                 const std::string& body, const std::string& bearer,
                 std::string& responseBody, int& statusCode, int timeoutMs = 5000)
{
    responseBody.clear();
    statusCode = 0;
    ParsedUrl u;
    if (!parseUrl(url, u)) return false;
    HINTERNET session = WinHttpOpen(L"MimitaSocial/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return false;
    HINTERNET connect = WinHttpConnect(session, u.host.c_str(), u.port, 0);
    if (!connect) { WinHttpCloseHandle(session); return false; }
    std::wstring wm = widen(method);
    HINTERNET request = WinHttpOpenRequest(connect, wm.c_str(), u.path.c_str(), nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, u.secure ? WINHTTP_FLAG_SECURE : 0);
    if (!request) { WinHttpCloseHandle(connect); WinHttpCloseHandle(session); return false; }
    WinHttpSetTimeouts(request, timeoutMs, timeoutMs, timeoutMs, timeoutMs);
    std::string headers = "Content-Type: application/json\r\n";
    if (!bearer.empty()) headers += "Authorization: Bearer " + bearer + "\r\n";
    std::wstring wh = widen(headers);
    BOOL ok = WinHttpSendRequest(request, wh.c_str(), (DWORD)-1L,
        body.empty() ? nullptr : (LPVOID)body.data(), (DWORD)body.size(), (DWORD)body.size(), 0);
    if (ok) ok = WinHttpReceiveResponse(request, nullptr);
    DWORD st = 0, stsz = sizeof(st);
    if (ok) WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX, &st, &stsz, WINHTTP_NO_HEADER_INDEX);
    statusCode = (int)st;
    if (ok) {
        std::vector<char> buf;
        DWORD read = 0;
        do {
            char tmp[4096];
            if (!WinHttpReadData(request, tmp, sizeof(tmp), &read)) break;
            buf.insert(buf.end(), tmp, tmp + read);
        } while (read > 0);
        responseBody.assign(buf.data(), buf.size());
    }
    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connect);
    WinHttpCloseHandle(session);
    return ok;
}

bool httpJson(const std::string& method, const std::string& path, const json& body,
              const std::string& bearer, json& out, int& code, int timeoutMs = 5000)
{
    std::string response;
    bool ok = httpRequest(method, socialBaseUrl() + path,
        body.is_null() ? std::string() : body.dump(), bearer, response, code, timeoutMs);
    if (!ok) return false;
    try {
        out = response.empty() ? json::object() : json::parse(response);
    } catch (...) {
        out = json::object();
        return code >= 200 && code < 300;
    }
    return code >= 200 && code < 300;
}

void logEvent(const char* name, const char* reason, const json& fields)
{
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        name, "", reason, 0, fields, __FILE__, __LINE__, __func__);
}

struct SocialState {
    std::mutex mutex;
    SocialConfig config;
    std::string sessionId = makeId("soc_");
    std::string guestToken;
    std::string discordAccessToken;
    std::string discordUserId;
    std::string discordUsername;
    bool discordLinked = false;
    bool discordLinkChecked = false;
    SocialSnapshot snapshot;
    SocialActivityView activity;
    std::string joinRef;
    std::string joinRefId;
    uint64_t joinRefExpiresMs = 0;
    bool refRevokePending = false;
    std::string pendingResolveRef;
    std::string pendingResolveSource;
    bool pendingResolveCold = false;

    std::atomic<bool> presenceInFlight{false};
    std::atomic<bool> fetchInFlight{false};
    std::atomic<bool> guestInFlight{false};
    std::atomic<bool> linkInFlight{false};
    std::atomic<bool> refInFlight{false};
    std::atomic<bool> actionInFlight{false};
    int lastLoggedOnline = -1;
    int lastLoggedMimita = -1;
    int lastLoggedPlaying = -1;
    int lastLoggedDiscord = -1;

    Clock::time_point nextConfig{};
    Clock::time_point nextHeartbeat{};
    Clock::time_point nextFetch{};
    Clock::time_point nextGuest{};
    Clock::time_point nextLinkCheck{};
    Clock::time_point nextRef{};
    Clock::time_point nextRevoke{};

    uint64_t lastHeartbeatAt = 0;
    std::string lastHeartbeatKey;
    bool startedEventLogged = false;
};

SocialState& state()
{
    static SocialState s;
    return s;
}

struct JoinResult {
    bool accepted = false;
    bool isDiscord = false;
    bool isFriend = false;
    std::string source;
    std::string correlationId;
    std::string roomCode;
    std::string serverName;
    std::string mapName;
    bool passwordProtected = false;
    std::string reason;
    bool coldLaunch = false;
    std::string refId;
};

std::mutex gQueueMutex;
std::deque<JoinResult> gJoinResults;
std::deque<std::string> gPendingDiscordRefs;
std::deque<int> gPendingFriendTargets;
std::atomic<bool> gLinkBeginRequested{false};
bool gShutdown = false;

std::string authTokenLocked(bool& account)
{
    const char* testToken = std::getenv("MIMITA_SOCIAL_TEST_TOKEN");
    if (testToken && *testToken) { account = true; return testToken; }
    auto& u = AuthSystem::instance().user();
    if (!u.sessionToken.empty()) { account = true; return u.sessionToken; }
    auto& s = state();
    account = false;
    return s.guestToken;
}

SocialSnapshot snapshotCopy()
{
    auto& s = state();
    std::lock_guard<std::mutex> lk(s.mutex);
    return s.snapshot;
}

void loadConfigLocked(SocialState& s)
{
    SocialConfig cfg;
    try {
        std::ifstream file("config/social.json");
        json j;
        if (file >> j) {
            cfg.enabled = j.value("enabled", true);
            cfg.share_activity = j.value("share_activity", true);
            cfg.share_details = j.value("share_details", true);
            cfg.allow_friends_join = j.value("allow_friends_join", true);
            cfg.allow_discord_join = j.value("allow_discord_join", true);
            cfg.invisible = j.value("invisible", false);
        } else {
            std::ifstream legacy("config/discord-presence.json");
            if (legacy >> j) cfg.enabled = j.value("enabled", true);
        }
    } catch (...) {
        // Invalid/missing config keeps safe defaults.
    }
    s.config = cfg;
}

void saveConfig(const SocialConfig& cfg)
{
    try {
        std::filesystem::create_directories("config");
        json j{
            {"enabled", cfg.enabled},
            {"share_activity", cfg.share_activity},
            {"share_details", cfg.share_details},
            {"allow_friends_join", cfg.allow_friends_join},
            {"allow_discord_join", cfg.allow_discord_join},
            {"invisible", cfg.invisible}
        };
        std::ofstream file("config/social.json", std::ios::trunc);
        file << j.dump(2) << "\n";
    } catch (...) {}
}

void applyFriendsResponse(const json& j)
{
    auto& s = state();
    std::lock_guard<std::mutex> lk(s.mutex);
    s.snapshot.backendAvailable = true;
    s.snapshot.lastError.clear();
    s.snapshot.authenticated = j.value("authenticated", true);
    s.snapshot.onlinePlayers = j.value("online_players", s.snapshot.onlinePlayers);
    s.snapshot.mimitaFriendsOnline = j.value("mimita_friends_online", 0);
    s.snapshot.friendsPlayingMimita = j.value("friends_playing_mimita", 0);
    s.snapshot.asOfUtc = j.value("as_of_utc", "");
    s.snapshot.freshnessTtlMs = j.value("freshness_ttl_ms", 45000);
    s.snapshot.friends.clear();
    if (j.contains("friends") && j["friends"].is_array()) {
        for (const auto& row : j["friends"]) {
            SocialFriendInfo f;
            f.id = row.value("id", 0);
            f.username = row.value("username", "");
            f.displayName = row.value("display_name", f.username);
            f.discordLinked = row.value("discord_linked", false);
            f.discordUserId = row.value("discord_user_id", "");
            f.online = row.value("online", false);
            f.playing = row.value("playing", false);
            f.joinAvailable = row.value("join_available", false);
            f.state = row.value("state", "offline");
            f.map = row.value("map", "");
            f.gamemode = row.value("gamemode", "");
            f.serverName = row.value("server_name", "");
            f.players = row.value("players", 0);
            f.maxPlayers = row.value("max_players", 0);
            s.snapshot.friends.push_back(std::move(f));
        }
    }
}

void handleActionResponse(const json& j, int code, const std::string& source, bool cold,
                          const std::string& correlation)
{
    JoinResult result;
    result.isDiscord = source == "discord_join";
    result.isFriend = source == "friend_join";
    result.source = source;
    result.coldLaunch = cold;
    result.correlationId = correlation.empty() ? makeId("sj_") : correlation;
    bool accepted = (code >= 200 && code < 300) && j.value("success", false) &&
        j.value("outcome", "") == "accepted";
    if (accepted) {
        result.accepted = true;
        result.roomCode = j.value("room_code", "");
        result.serverName = j.value("server_name", "");
        result.mapName = j.value("map", "");
        result.passwordProtected = j.value("password_protected", false);
        result.reason = "ok";
    } else {
        result.reason = j.value("reason_code", j.value("error_code", "join_failed"));
        if (result.reason.empty()) result.reason = "join_failed";
    }
    {
        std::lock_guard<std::mutex> lk(gQueueMutex);
        gJoinResults.push_back(std::move(result));
    }
}

void workerPresence(const std::string& token, const json& body, bool account)
{
    auto& s = state();
    json out;
    int code = 0;
    bool ok = httpJson("POST", "/api/social/presence/heartbeat", body, token, out, code);
    bool firstSuccess = false;
    bool newlyFailed = false;
    {
        std::lock_guard<std::mutex> lk(s.mutex);
        s.snapshot.backendAvailable = ok;
        if (ok) {
            firstSuccess = !s.startedEventLogged;
            s.startedEventLogged = true;
            s.snapshot.onlinePlayers = out.value("online_players", s.snapshot.onlinePlayers);
            s.snapshot.lastError.clear();
        } else {
            newlyFailed = s.snapshot.lastError != (code == 401 ? "presence_unauthorized" : "presence_offline");
            s.snapshot.lastError = code == 401 ? "presence_unauthorized" : "presence_offline";
        }
    }
    if (ok && firstSuccess) {
        logEvent("social.presence.session.started", "client presence lease accepted",
            {{"identity_kind", account ? "account" : "guest"},
             {"state", body.value("state", "menu")},
             {"visibility", body.value("visibility", "visible")},
             {"session_id", body.value("session_id", "")}});
    } else if (!ok && newlyFailed) {
        logEvent("social.presence.heartbeat.failed", "client presence heartbeat failed",
            {{"reason_code", code == 401 ? "unauthorized" : "backend_offline"}, {"http_status", code}});
    }
    s.presenceInFlight = false;
}

void workerGuest()
{
    auto& s = state();
    json out;
    int code = 0;
    if (httpJson("POST", "/api/social/guest", json::object(), "", out, code, 3000) &&
        out.value("success", false)) {
        std::lock_guard<std::mutex> lk(s.mutex);
        s.guestToken = out.value("guest_token", "");
        s.nextFetch = Clock::now();
    }
    s.guestInFlight = false;
}

void workerFetch(const std::string& token, bool account)
{
    auto& s = state();
    json out;
    int code = 0;
    const char* path = account ? "/api/social/friends/presence" : "/api/social/counts";
    if (httpJson("GET", path, json(), token, out, code)) {
        if (account) applyFriendsResponse(out);
        else {
            std::lock_guard<std::mutex> lk(s.mutex);
            s.snapshot.backendAvailable = true;
            s.snapshot.onlinePlayers = out.value("online_players", 0);
            s.snapshot.asOfUtc = out.value("as_of_utc", "");
            s.snapshot.freshnessTtlMs = out.value("freshness_ttl_ms", 45000);
            s.snapshot.authenticated = out.value("authenticated", false);
        }
    } else {
        auto& st = state();
        std::lock_guard<std::mutex> lk(st.mutex);
        st.snapshot.backendAvailable = false;
        st.snapshot.lastError = code == 401 ? "auth_expired" : "backend_offline";
    }
    int online = 0, mimita = 0, playing = 0, discord = 0, discordPlaying = 0;
    std::string asOf;
    int ttl = 45000;
    bool changed = false;
    {
        std::lock_guard<std::mutex> lk(s.mutex);
        online = s.snapshot.onlinePlayers;
        mimita = s.snapshot.mimitaFriendsOnline;
        playing = s.snapshot.friendsPlayingMimita;
        discord = s.snapshot.discordFriendsOnline;
        discordPlaying = s.snapshot.discordFriendsPlaying;
        asOf = s.snapshot.asOfUtc;
        ttl = s.snapshot.freshnessTtlMs;
        changed = online != s.lastLoggedOnline || mimita != s.lastLoggedMimita ||
            playing != s.lastLoggedPlaying || discord != s.lastLoggedDiscord;
        if (changed) {
            s.lastLoggedOnline = online;
            s.lastLoggedMimita = mimita;
            s.lastLoggedPlaying = playing;
            s.lastLoggedDiscord = discord;
        }
    }
    if (changed) {
        logEvent("social.presence.counts", "social counts refreshed",
            {{"online_players", online}, {"mimita_friends_online", mimita},
             {"discord_friends_online", discord}, {"friends_playing_mimita", playing},
             {"as_of_utc", asOf}, {"freshness_ttl_ms", ttl},
             {"source", "server"}, {"changed", true}});
    }
    s.fetchInFlight = false;
}

void workerIssueJoinRef(const std::string& token, const json& body)
{
    auto& s = state();
    json out;
    int code = 0;
    bool ok = httpJson("POST", "/api/social/join-references", body, token, out, code);
    std::lock_guard<std::mutex> lk(s.mutex);
    if (ok && out.value("success", false)) {
        s.joinRef = out.value("join_ref", "");
        s.joinRefId = out.value("ref_id", "");
        uint64_t ttl = (uint64_t)out.value("expires_in_ms", 120000);
        s.joinRefExpiresMs = nowMs() + ttl;
        s.activity.joinRef = s.joinRef;
        s.snapshot.lastError.clear();
    } else if (ok) {
        s.joinRef.clear();
        s.activity.joinRef.clear();
        s.snapshot.lastError = out.value("error_code", "join_ref_unavailable");
    }
    s.refInFlight = false;
}

void workerRevokeJoinRef(const std::string& token)
{
    auto& s = state();
    json out;
    int code = 0;
    httpJson("POST", "/api/social/join-references/revoke", json::object(), token, out, code, 3000);
    s.refInFlight = false;
}

void workerResolveJoin(const std::string& token, const json& body, const std::string& source,
                       bool cold, const std::string& correlation)
{
    auto& s = state();
    json out;
    int code = 0;
    httpJson("POST", "/api/social/join/resolve", body, token, out, code, 4000);
    handleActionResponse(out, code, source, cold, correlation);
    s.actionInFlight = false;
}

void workerFriendJoin(const std::string& token, int targetId, const std::string& correlation)
{
    auto& s = state();
    json out;
    int code = 0;
    httpJson("POST", "/api/social/join/request",
        json{{"target_user_id", targetId}, {"correlation_id", correlation}}, token, out, code, 4000);
    handleActionResponse(out, code, "friend_join", false, correlation);
    s.actionInFlight = false;
}

void workerLinkStatus(const std::string& token)
{
    auto& s = state();
    json link;
    int code = 0;
    bool ok = httpJson("GET", "/api/social/discord/link", json(), token, link, code, 4000);
    {
        std::lock_guard<std::mutex> lk(s.mutex);
        s.discordLinkChecked = true;
        if (ok && link.value("linked", false)) {
            s.discordLinked = true;
            s.discordUserId = link.value("discord_user_id", "");
            s.discordUsername = link.value("discord_username", "");
        } else {
            s.discordLinked = false;
            s.discordAccessToken.clear();
        }
    }
    if (ok && link.value("linked", false)) {
        json tok;
        int tcode = 0;
        if (httpJson("POST", "/api/social/discord/token", json::object(), token, tok, tcode, 5000) &&
            tok.value("success", false)) {
            std::lock_guard<std::mutex> lk(s.mutex);
            s.discordAccessToken = tok.value("access_token", "");
            s.discordLinked = !s.discordAccessToken.empty();
            s.discordUsername = tok.value("discord_username", s.discordUsername);
            s.discordUserId = tok.value("discord_user_id", s.discordUserId);
        } else {
            std::lock_guard<std::mutex> lk(s.mutex);
            s.discordAccessToken.clear();
            s.discordLinked = false;
        }
    }
    s.nextLinkCheck = Clock::now() + std::chrono::seconds(30);
    s.linkInFlight = false;
}

void workerLinkComplete(const std::string& token, const std::string& code, const std::string& verifier,
                        const std::string& redirectUri)
{
    auto& s = state();
    json out;
    int status = 0;
    bool ok = httpJson("POST", "/api/social/discord/link",
        json{{"code", code}, {"code_verifier", verifier}, {"redirect_uri", redirectUri}},
        token, out, status, 8000);
    {
        std::lock_guard<std::mutex> lk(s.mutex);
        s.discordLinkChecked = true;
        if (ok && out.value("success", false)) {
            s.discordAccessToken = out.value("access_token", "");
            s.discordLinked = !s.discordAccessToken.empty();
            s.discordUserId = out.value("discord_user_id", "");
            s.discordUsername = out.value("discord_username", "");
            s.snapshot.lastError.clear();
        } else {
            s.discordLinked = false;
            s.discordAccessToken.clear();
            s.snapshot.lastError = out.value("error_code", "discord_link_failed");
        }
    }
    logEvent(ok ? "social.discord.link.succeeded" : "social.discord.link.failed",
        ok ? "Discord account link stored by backend" : "Discord account link exchange failed",
        {{"result", ok ? "success" : "failed"},
         {"reason_code", ok ? "ok" : out.value("error_code", "discord_link_failed")}});
    s.linkInFlight = false;
}

void workerUnlink(const std::string& token)
{
    auto& s = state();
    json out;
    int code = 0;
    httpJson("DELETE", "/api/social/discord/link", json(), token, out, code, 5000);
    {
        std::lock_guard<std::mutex> lk(s.mutex);
        s.discordLinked = false;
        s.discordAccessToken.clear();
        s.discordUsername.clear();
        s.discordUserId.clear();
    }
    logEvent("social.discord.unlink.completed", "Discord account unlinked",
        {{"result", code >= 200 && code < 300 ? "success" : "local_cleared"}});
    s.linkInFlight = false;
}

void processJoinResults()
{
    std::deque<JoinResult> local;
    {
        std::lock_guard<std::mutex> lk(gQueueMutex);
        local.swap(gJoinResults);
    }
    for (auto& r : local) {
        json fields{{"correlation_id", r.correlationId}, {"source", r.source},
            {"outcome", r.accepted ? "accepted" : "rejected"}, {"reason_code", r.reason},
            {"cold_launch", r.coldLaunch}};
        if (r.accepted) fields["room_code"] = r.roomCode;
        logEvent("social.discord.join.result",
            r.accepted ? "social join resolved and queued through shared connect path"
                       : "social join rejected before queueing", fields);
        if (!r.accepted) {
            std::string msg = "Could not join: " + r.reason;
            if (r.reason == "expired") msg = "Discord invite expired";
            else if (r.reason == "full") msg = "Server is full";
            else if (r.reason == "incompatible_version") msg = "Incompatible game version";
            else if (r.reason == "password_required") msg = "Server requires a password";
            else if (r.reason == "blocked") msg = "Cannot join this player";
            else if (r.reason == "private") msg = "Session is private";
            else if (r.reason == "room_gone") msg = "Session is no longer running";
            else if (r.reason == "not_friend") msg = "Player is not a MiMITA friend";
            else if (r.reason == "not_playing") msg = "Friend is not playing right now";
            NotificationSystem::instance().pushImportant("Social join", msg, 300);
            continue;
        }
        const char* mutationEnv = std::getenv("MIMITA_TEST_SOCIAL_MUTATION");
        const std::string mutation = mutationEnv ? mutationEnv : "";
        if (mutation == "drop_accepted_join") {
            logEvent("social.discord.join.stranded", "test mutation dropped accepted join before queue",
                {{"correlation_id", r.correlationId}, {"reason_code", "mutation_drop_accepted_join"}});
            continue;
        }
        ServerJoinRequest request;
        request.roomCode = mutation == "wrong_room" ? "WRONGROOM" : r.roomCode;
        request.serverName = r.serverName;
        request.mapName = r.mapName;
        request.passwordProtected = r.passwordProtected;
        request.source = r.isFriend ? "friend_join" : "discord_join";
        request.joinRequestId = r.correlationId;
        if (!r.roomCode.empty() && queueServerJoin(request)) {
            NotificationSystem::instance().pushImportant("Social join",
                "Connecting to " + (r.serverName.empty() ? r.roomCode : r.serverName) + "...", 300);
        } else {
            logEvent("social.discord.join.stranded", "accepted join did not enter queue",
                {{"correlation_id", r.correlationId}, {"reason_code", "queue_rejected"}});
        }
    }
}

} // namespace

void tickSocialClient(bool playing, bool multiplayer)
{
    auto& s = state();
    if (gShutdown) return;
    const auto now = Clock::now();

    SocialConfig cfg;
    {
        std::lock_guard<std::mutex> lk(s.mutex);
        if (now >= s.nextConfig) {
            s.nextConfig = now + std::chrono::seconds(2);
            loadConfigLocked(s);
        }
        cfg = s.config;
    }
    // Join results are always consumed on the game thread.
    processJoinResults();

    // Pull pending Discord join secrets into resolution requests.
    {
        auto refs = socialDiscordTakePendingJoinSecrets();
        for (const auto& ref : refs) {
            logEvent("social.discord.join.requested", "Discord join callback received",
                {{"source", "discord_join"}, {"has_ref", true}, {"cold_launch", false}});
            socialRequestJoinResolve(ref, "discord_join", false);
        }
    }

    // Determine current session/room context.
    SocialActivityView view;
    view.playing = playing;
    view.multiplayer = multiplayer;
    view.shareDetails = cfg.share_details && !cfg.invisible;
    view.shareJoin = cfg.allow_discord_join && cfg.allow_friends_join && !cfg.invisible;
    bool isHost = false;
    std::string roomCode, hostSessionId, mapName, gamemode, serverName;
    int players = 0, maxPlayers = 0;
    bool passwordProtected = false;
    if (playing) {
        const std::string& activeMap = mimita::game::activeMapPathRef();
        mapName = std::filesystem::path(activeMap).stem().string();
        gamemode = mimita::game::activeGameModeRef();
        auto* ls = getListenServerState();
        if (ls && ls->active && !ls->serverCode.empty()) {
            isHost = true;
            roomCode = ls->serverCode;
            hostSessionId = ls->iceSessionId;
            mapName = ls->mapName.empty() ? mapName : ls->mapName;
            gamemode = ls->gameMode.empty() ? gamemode : ls->gameMode;
            serverName = ls->serverName;
            players = (int)ls->players.size();
            maxPlayers = (int)ls->maxPlayers;
            passwordProtected = ls->passwordProtected;
        } else if (auto* mp = mimita::game::mpContextPtr()) {
            if (mp->active) {
                roomCode = !mp->currentRoomCode.empty() ? mp->currentRoomCode : mp->roomCode;
                serverName = mp->serverName;
            }
        }
    }
    view.map = mapName;
    view.gamemode = gamemode;
    view.serverName = serverName;
    view.players = players;
    view.maxPlayers = maxPlayers;
    view.partyId = roomCode.empty() ? s.sessionId : ("party_" + roomCode);

    {
        std::lock_guard<std::mutex> lk(s.mutex);
        s.activity.playing = view.playing;
        s.activity.multiplayer = view.multiplayer;
        s.activity.shareDetails = view.shareDetails;
        s.activity.shareJoin = view.shareJoin;
        s.activity.map = view.map;
        s.activity.gamemode = view.gamemode;
        s.activity.serverName = view.serverName;
        s.activity.players = view.players;
        s.activity.maxPlayers = view.maxPlayers;
        s.activity.partyId = view.partyId;
    }

    if (!cfg.enabled) {
        std::lock_guard<std::mutex> lk(s.mutex);
        s.joinRef.clear();
        s.activity.joinRef.clear();
        return;
    }

    bool account = false;
    std::string token = authTokenLocked(account);
    if (token.empty()) {
        if (!s.guestInFlight && now >= s.nextGuest) {
            s.nextGuest = now + std::chrono::seconds(15);
            s.guestInFlight = true;
            mimita::game::runDetached([] { workerGuest(); }, "social-guest");
        }
        return;
    }

    // Heartbeat lease every 15 s or immediately on state/room change.
    std::string stateKey = std::string(playing ? "playing:" : "menu:") + (playing ? roomCode : "") +
        (cfg.invisible ? ":invisible" : ":visible") + (account ? ":account" : ":guest");
    bool sendBeat = now >= s.nextHeartbeat || stateKey != s.lastHeartbeatKey;
    if (sendBeat && !s.presenceInFlight) {
        s.nextHeartbeat = now + std::chrono::seconds(15);
        s.lastHeartbeatKey = stateKey;
        s.presenceInFlight = true;
        json body{
            {"session_id", s.sessionId},
            {"state", playing ? "playing" : "menu"},
            {"visibility", cfg.invisible ? "invisible" : "visible"},
            {"share_details", cfg.share_details},
            {"allow_friends_join", cfg.allow_friends_join},
            {"allow_discord_join", cfg.allow_discord_join},
            {"room_code", playing ? roomCode : ""},
            {"map", cfg.share_details ? mapName : ""},
            {"gamemode", cfg.share_details ? gamemode : ""},
            {"server_name", cfg.share_details ? serverName : ""},
            {"players", players},
            {"max_players", maxPlayers},
            {"protocol_version", 0}
        };
        if (!hostSessionId.empty()) body["host_session_id"] = hostSessionId;
        std::string useToken = token;
        bool isAccount = account;
        mimita::game::runDetached([useToken, body, isAccount] { workerPresence(useToken, body, isAccount); }, "social-presence");
    }

    // Counts and friend presence refresh.
    if (now >= s.nextFetch && !s.fetchInFlight) {
        s.nextFetch = now + std::chrono::seconds(10);
        s.fetchInFlight = true;
        std::string useToken = token;
        bool isAccount = account;
        mimita::game::runDetached([useToken, isAccount] { workerFetch(useToken, isAccount); }, "social-friends");
    }

    // Issue/rotate the host join reference while hosting a shareable public room.
    bool wantRef = isHost && playing && !passwordProtected && cfg.share_activity &&
        cfg.share_details && cfg.allow_discord_join && !cfg.invisible && account;
    if (wantRef) {
        bool expired = false;
        {
            std::lock_guard<std::mutex> lk(s.mutex);
            expired = s.joinRef.empty() || nowMs() >= s.joinRefExpiresMs;
        }
        if ((expired || now >= s.nextRef) && !s.refInFlight) {
            s.nextRef = now + std::chrono::seconds(60);
            s.refInFlight = true;
            json body{{"room_code", roomCode}, {"host_session_id", hostSessionId},
                {"allow_friends_join", cfg.allow_friends_join},
                {"allow_discord_join", cfg.allow_discord_join}};
            std::string useToken = token;
            mimita::game::runDetached([useToken, body] { workerIssueJoinRef(useToken, body); }, "social-join-ref");
        }
    } else if (!wantRef) {
        bool hadRef = false;
        {
            std::lock_guard<std::mutex> lk(s.mutex);
            hadRef = !s.joinRef.empty();
            s.joinRef.clear();
            s.joinRefId.clear();
            s.joinRefExpiresMs = 0;
            s.activity.joinRef.clear();
        }
        if (hadRef && !s.refInFlight && account) {
            s.refInFlight = true;
            std::string useToken = token;
            mimita::game::runDetached([useToken] { workerRevokeJoinRef(useToken); }, "social-join-ref");
        }
    }

    // Discord link status/token refresh (account only).
    if (account && !s.linkInFlight && (!s.discordLinkChecked || now >= s.nextLinkCheck)) {
        s.linkInFlight = true;
        std::string useToken = token;
        mimita::game::runDetached([useToken] { workerLinkStatus(useToken); }, "social-discord-link");
    }

    // Process a queued pending join request once a token exists.
    std::string pendingRef;
    std::string pendingSource;
    bool pendingCold = false;
    {
        std::lock_guard<std::mutex> lk(s.mutex);
        if (!s.actionInFlight && !s.pendingResolveRef.empty()) {
            pendingRef = s.pendingResolveRef;
            pendingSource = s.pendingResolveSource;
            pendingCold = s.pendingResolveCold;
            s.pendingResolveRef.clear();
            s.pendingResolveSource.clear();
            s.pendingResolveCold = false;
            s.actionInFlight = true;
        }
    }
    if (!pendingRef.empty()) {
        std::string correlation = makeId("sj_");
        json body{{"join_ref", pendingRef}, {"correlation_id", correlation}};
        logEvent("social.discord.join.requested", "queued social join reference resolved",
            {{"correlation_id", correlation}, {"source", pendingSource}, {"has_ref", true},
             {"cold_launch", pendingCold}});
        std::string useToken = token;
        mimita::game::runDetached([useToken, body, pendingSource, pendingCold, correlation] {
            workerResolveJoin(useToken, body, pendingSource, pendingCold, correlation);
        }, "social-join-resolve");
    }
}

void shutdownSocialClient()
{
    gShutdown = true;
    {
        auto& s = state();
        std::lock_guard<std::mutex> lk(s.mutex);
        s.joinRef.clear();
        s.activity.joinRef.clear();
    }
    std::lock_guard<std::mutex> lk(gQueueMutex);
    gJoinResults.clear();
    gPendingDiscordRefs.clear();
    gPendingFriendTargets.clear();
}

SocialConfig socialConfigGet()
{
    auto& s = state();
    std::lock_guard<std::mutex> lk(s.mutex);
    return s.config;
}

void socialConfigSet(const SocialConfig& cfg)
{
    auto& s = state();
    {
        std::lock_guard<std::mutex> lk(s.mutex);
        s.config = cfg;
    }
    saveConfig(cfg);
    logEvent("social.presence.visibility.changed", "social sharing settings changed",
        {{"share_activity", cfg.share_activity}, {"share_details", cfg.share_details},
         {"allow_friends_join", cfg.allow_friends_join}, {"allow_discord_join", cfg.allow_discord_join},
         {"invisible", cfg.invisible}});
    s.nextHeartbeat = Clock::now();
}

SocialSnapshot socialClientSnapshot()
{
    return snapshotCopy();
}

SocialActivityView socialActivityView()
{
    auto& s = state();
    std::lock_guard<std::mutex> lk(s.mutex);
    SocialActivityView v = s.activity;
    v.shareJoin = v.shareJoin && !s.joinRef.empty();
    v.joinRef = s.joinRef;
    return v;
}

const std::string& socialSessionId()
{
    return state().sessionId;
}

std::string socialAuthToken()
{
    bool account = false;
    return authTokenLocked(account);
}

bool socialIsAccountAuth()
{
    const char* testToken = std::getenv("MIMITA_SOCIAL_TEST_TOKEN");
    return (testToken && *testToken) || !AuthSystem::instance().user().sessionToken.empty();
}

std::string socialDiscordAccessToken()
{
    auto& s = state();
    std::lock_guard<std::mutex> lk(s.mutex);
    return s.discordAccessToken;
}

bool socialDiscordTokenAvailable()
{
    auto& s = state();
    std::lock_guard<std::mutex> lk(s.mutex);
    return s.discordLinked && !s.discordAccessToken.empty();
}

void socialDiscordLinkBegin()
{
    gLinkBeginRequested = true;
}

bool socialDiscordTakeLinkBegin()
{
    return gLinkBeginRequested.exchange(false);
}

void socialDiscordLinkComplete(const std::string& code, const std::string& verifier, const std::string& redirectUri)
{
    bool account = false;
    std::string token = authTokenLocked(account);
    if (!account || token.empty()) {
        socialDiscordLinkFailed("not_signed_in");
        return;
    }
    auto& s = state();
    if (s.linkInFlight) {
        socialDiscordLinkFailed("link_busy");
        return;
    }
    s.linkInFlight = true;
    mimita::game::runDetached([token, code, verifier, redirectUri] {
        workerLinkComplete(token, code, verifier, redirectUri);
    }, "social-discord-link-complete");
}

void socialDiscordLinkFailed(const std::string& reason)
{
    auto& s = state();
    {
        std::lock_guard<std::mutex> lk(s.mutex);
        s.snapshot.lastError = reason;
    }
    logEvent("social.discord.link.failed", "Discord account link failed",
        {{"result", "failed"}, {"reason_code", reason}});
}

void socialDiscordUnlink()
{
    bool account = false;
    std::string token = authTokenLocked(account);
    auto& s = state();
    {
        std::lock_guard<std::mutex> lk(s.mutex);
        s.discordAccessToken.clear();
        s.discordLinked = false;
        s.discordUsername.clear();
        s.discordUserId.clear();
    }
    if (!account || token.empty()) return;
    if (s.linkInFlight) return;
    s.linkInFlight = true;
    mimita::game::runDetached([token] { workerUnlink(token); }, "social-discord-unlink");
}

void socialDiscordSetReady(bool ready)
{
    auto& s = state();
    std::lock_guard<std::mutex> lk(s.mutex);
    s.snapshot.discordSdkReady = ready;
}

void socialDiscordSetFriends(const std::vector<DiscordFriendInfo>& friends)
{
    auto& s = state();
    std::lock_guard<std::mutex> lk(s.mutex);
    s.snapshot.discordFriends = friends;
    int online = 0, playing = 0;
    for (const auto& f : friends) {
        if (f.online) ++online;
        if (f.playingThisGame) ++playing;
    }
    s.snapshot.discordFriendsOnline = online;
    s.snapshot.discordFriendsPlaying = playing;
}

void socialDiscordNotifyJoinSecret(const std::string& joinSecret)
{
    if (joinSecret.empty()) return;
    std::lock_guard<std::mutex> lk(gQueueMutex);
    gPendingDiscordRefs.push_back(joinSecret);
}

std::vector<std::string> socialDiscordTakePendingJoinSecrets()
{
    std::vector<std::string> out;
    std::lock_guard<std::mutex> lk(gQueueMutex);
    while (!gPendingDiscordRefs.empty()) {
        out.push_back(gPendingDiscordRefs.front());
        gPendingDiscordRefs.pop_front();
    }
    return out;
}

void socialRequestJoinResolve(const std::string& joinRef, const std::string& source, bool coldLaunch)
{
    if (joinRef.empty()) return;
    auto& s = state();
    bool account = false;
    std::string token = authTokenLocked(account);
    if (token.empty() || s.actionInFlight) {
        // Cold-launch recipient without a token/account needs a guest token
        // first; queue only in memory and resolve on the next tick.
        std::lock_guard<std::mutex> lk(s.mutex);
        if (s.pendingResolveRef.empty()) {
            s.pendingResolveRef = joinRef;
            s.pendingResolveSource = source;
            s.pendingResolveCold = coldLaunch;
        }
        return;
    }
    s.actionInFlight = true;
    std::string correlation = makeId("sj_");
    json body{{"join_ref", joinRef}, {"correlation_id", correlation}};
    logEvent("social.discord.join.requested", "social join reference received",
        {{"correlation_id", correlation}, {"source", source}, {"has_ref", true},
         {"cold_launch", coldLaunch}});
    std::string useToken = token;
    mimita::game::runDetached([useToken, body, source, coldLaunch, correlation] {
        workerResolveJoin(useToken, body, source, coldLaunch, correlation);
    }, "social-join-resolve");
}

void socialRequestFriendJoin(int targetUserId)
{
    auto& s = state();
    bool account = false;
    std::string token = authTokenLocked(account);
    if (!account || token.empty() || targetUserId <= 0) {
        NotificationSystem::instance().pushImportant("Social join", "Sign in to join friends", 240);
        return;
    }
    if (s.actionInFlight) return;
    s.actionInFlight = true;
    std::string correlation = makeId("sj_");
    logEvent("social.discord.join.requested", "friend panel JOIN selected",
        {{"correlation_id", correlation}, {"source", "friend_panel"},
         {"has_ref", false}, {"cold_launch", false}, {"target_user_id", targetUserId}});
    std::string useToken = token;
    mimita::game::runDetached([useToken, targetUserId, correlation] {
        workerFriendJoin(useToken, targetUserId, correlation);
    }, "social-friend-join");
}

void socialRequestDiscordFriendJoin(const std::string& discordUserId)
{
    if (!discordSendJoinRequest(discordUserId)) {
        NotificationSystem::instance().pushImportant("Social join",
            "Discord friend join unavailable - ask them to invite you", 300);
    }
}

void socialRefreshNow()
{
    auto& s = state();
    s.nextFetch = Clock::now();
    s.nextHeartbeat = Clock::now();
    s.nextLinkCheck = Clock::now();
}

void socialSetDiscordAccessTokenForTest(const std::string& token)
{
    auto& s = state();
    std::lock_guard<std::mutex> lk(s.mutex);
    s.discordAccessToken = token;
    s.discordLinked = !token.empty();
}

