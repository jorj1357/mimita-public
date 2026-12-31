// 2026-12-28 issue-61d8a9f0c427
/* purpose
 * Server-authoritative session state, bounded request/response bookkeeping,
 * host-departure freeze, host-override votes and per-player visibility scopes
 * for generic Luau creations. Client side keeps only the last accepted server
 * snapshot and pending request ids; it never authorizes a state change.
 */
#include "luau/luau-session-state.h"
#include "debug/structured-log.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace LuauSession {

namespace {

using json = nlohmann::json;

std::uint64_t steadyNowMs()
{
    using namespace std::chrono;
    return static_cast<std::uint64_t>(
        duration_cast<milliseconds>(steady_clock::now().time_since_epoch())
            .count());
}

void emitSession(const char* event, const char* reason, uint32_t tick,
                 const json& fields, StructuredLevel level =
                     StructuredLevel::Important)
{
    StructuredLogger::instance().writeEvent(
        StructuredCategory::World, level, event, "luau-session", reason, tick,
        fields, __FILE__, __LINE__, __func__);
}

std::string boundedText(std::string text, std::size_t maxLen)
{
    if (text.size() > maxLen)
        text.resize(maxLen);
    return text;
}

std::string jsonSizeClass(const json& value)
{
    std::string dumped;
    try { dumped = value.dump(); }
    catch (...) { return "invalid"; }
    if (dumped.size() <= kMaxPayloadBytes) return "payload_ok";
    return "payload_too_large";
}

struct ServerPlayerJoinInfo
{
    uint32_t id = 0;
    std::string name;
    bool host = false;
    bool protectedRoom = false;
    uint64_t joinedTick = 0;
};

struct ServerState
{
    uint32_t sessionId = 0;
    uint64_t revision = 0;
    json state = json::object();
    bool dirty = true;
    bool hostDeparted = false;
    uint32_t departedHostId = 0;
    std::vector<ServerPlayerJoinInfo> players;

    std::vector<Request> pendingRequests;
    std::unordered_map<uint64_t, Request> inFlight;
    std::vector<OutgoingResponse> outgoingResponses;
    // Replay cache for already-handled request ids, keyed by
    // (playerId << 32) | clientRequestId.
    std::deque<std::pair<uint64_t, OutgoingResponse>> responseCache;

    struct RateWindow
    {
        uint32_t startTick = 0;
        uint32_t count = 0;
    };
    std::unordered_map<uint32_t, RateWindow> requestRate;

    struct Vote
    {
        uint32_t id = 0;
        std::string proposal;
        json payload = json::object();
        uint64_t revision = 0;
        uint32_t openedTick = 0;
        uint32_t deadlineTick = 0;
        std::vector<uint32_t> eligible;
        std::map<uint32_t, std::string> votes;
        bool open = true;
    };
    std::map<uint32_t, Vote> votes;
    uint32_t nextVoteId = 1;
    std::vector<VoteResult> resolvedVotes;

    struct Scope
    {
        // Empty viewerIds at creation means everyone, including future joiners.
        // It must stay distinct from a private scope whose viewers all left.
        bool everyone = false;
        std::unordered_set<uint32_t> viewers;
        std::unordered_set<uint32_t> parts;
        std::unordered_set<uint32_t> actors;
    };
    std::map<std::string, Scope> scopes;

    void reset(const char* reason, uint32_t tick)
    {
        const bool wasActive = !players.empty() || revision != 0 || !scopes.empty() ||
            !votes.empty() || hostDeparted;
        state = json::object();
        revision = 0;
        dirty = true;
        hostDeparted = false;
        departedHostId = 0;
        players.clear();
        pendingRequests.clear();
        inFlight.clear();
        outgoingResponses.clear();
        responseCache.clear();
        requestRate.clear();
        votes.clear();
        resolvedVotes.clear();
        nextVoteId = 1;
        scopes.clear();
        sessionId = nextSessionId();
        if (wasActive)
        {
            emitSession("luau.session.cleaned", reason ? reason : "reset", tick,
                        json{{"reason", reason ? reason : "reset"},
                             {"tick", tick},
                             {"session_id", sessionId}});
        }
    }

    static uint32_t nextSessionId()
    {
        static uint32_t counter = 0;
        const uint64_t now = steadyNowMs();
        uint32_t id = static_cast<uint32_t>((now & 0xffffffffu) ^
                                           (++counter * 2654435761u));
        if (id == 0) id = 1;
        return id;
    }
};

struct ClientPendingRequest
{
    uint32_t id = 0;
    std::string action;
    json payload = json::object();
    uint64_t lastSentMs = 0;
    uint32_t attempts = 0;
};

struct ClientState
{
    uint32_t serverSessionId = 0;
    uint64_t revision = 0;
    json state = json::object();
    bool hasState = false;
    std::vector<ClientPendingRequest> pending;
    std::vector<ClientResponse> responses;
    uint32_t nextRequestId = 1;
    std::deque<uint64_t> requestTimes;

    void reset()
    {
        serverSessionId = 0;
        revision = 0;
        state = json::object();
        hasState = false;
        pending.clear();
        responses.clear();
        requestTimes.clear();
        // Start from a process-random-ish base so two clients on one machine
        // do not collide on the same client request id.
        const uint64_t now = steadyNowMs();
        const uint64_t pid = static_cast<uint64_t>(
            std::hash<std::string>{}(std::to_string(now)) ^ (now >> 13));
        nextRequestId = static_cast<uint32_t>(((now ^ pid) % 0x3fffffffu) + 1u);
        if (nextRequestId == 0) nextRequestId = 1;
    }
};

ServerState& authorityState()
{
    static ServerState state;
    return state;
}

ClientState& replicaState()
{
    static ClientState state;
    return state;
}

bool jsonBoolField(const json& object, const char* key, bool fallback)
{
    if (!object.is_object() || !object.contains(key)) return fallback;
    const json& value = object[key];
    if (value.is_boolean()) return value.get<bool>();
    return fallback;
}

uint64_t requestKey(uint32_t playerId, uint32_t requestId)
{
    return (static_cast<uint64_t>(playerId) << 32) |
           static_cast<uint64_t>(requestId);
}

void resolveVoteLocked(uint32_t voteId, const char* reason, uint32_t tick)
{
    ServerState& s = authorityState();
    auto it = s.votes.find(voteId);
    if (it == s.votes.end() || !it->second.open)
        return;
    ServerState::Vote& vote = it->second;
    vote.open = false;
    int yes = 0;
    int no = 0;
    for (const auto& entry : vote.votes)
    {
        if (entry.second == "yes") ++yes;
        else if (entry.second == "no") ++no;
    }
    const int eligible = static_cast<int>(vote.eligible.size());
    const bool passed = yes > no;
    VoteResult result;
    result.proposalId = vote.id;
    result.proposal = vote.proposal;
    result.passed = passed;
    result.yes = yes;
    result.no = no;
    result.eligible = eligible;
    result.reason = reason ? reason : "deadline";
    result.revision = s.revision;
    result.tick = tick;
    s.resolvedVotes.push_back(result);
    emitSession("luau.session.vote.resolved", result.reason.c_str(), tick,
                json{{"proposal_id", vote.id},
                     {"proposal", vote.proposal},
                     {"passed", passed},
                     {"yes", yes},
                     {"no", no},
                     {"eligible", eligible},
                     {"reason", result.reason},
                     {"revision", s.revision},
                     {"tick", tick},
                     {"session_id", s.sessionId}});
    s.votes.erase(it);
}

} // namespace

bool canonicalJson(const json& value, std::size_t maxBytes, std::string& out,
                   std::string& error)
{
    out.clear();
    error.clear();
    try
    {
        out = value.dump();
    }
    catch (const std::exception&)
    {
        error = "invalid_json";
        return false;
    }
    if (out.size() > maxBytes)
    {
        error = "too_large";
        out.clear();
        return false;
    }
    return true;
}

std::string buildStateSnapshotJson(uint32_t sessionId, uint64_t revision,
                                   const json& state)
{
    json payload{{"kind", "session_state"},
                 {"session_id", sessionId},
                 {"revision", revision},
                 {"state", state}};
    try
    {
        return payload.dump();
    }
    catch (const std::exception&)
    {
        return std::string();
    }
}

bool parseStateSnapshotJson(const std::string& jsonText,
                            uint32_t& outSessionId, uint64_t& outRevision,
                            json& outState, std::string& error)
{
    error.clear();
    json payload = json::parse(jsonText, nullptr, false);
    if (payload.is_discarded() || !payload.is_object())
    {
        error = "invalid_json";
        return false;
    }
    if (!payload.contains("kind") || !payload["kind"].is_string() ||
        payload["kind"].get<std::string>() != "session_state")
    {
        error = "invalid_kind";
        return false;
    }
    if (!payload.contains("revision") ||
        (!payload["revision"].is_number_unsigned() &&
         !(payload["revision"].is_number_integer() &&
           payload["revision"].get<long long>() >= 0)))
    {
        error = "invalid_revision";
        return false;
    }
    if (payload.contains("session_id") &&
        !payload["session_id"].is_number_unsigned() &&
        !(payload["session_id"].is_number_integer() &&
          payload["session_id"].get<long long>() >= 0 &&
          payload["session_id"].get<long long>() <= 0xffffffffLL))
    {
        error = "invalid_session_id";
        return false;
    }
    outRevision = payload["revision"].get<uint64_t>();
    outSessionId = payload.contains("session_id")
        ? static_cast<uint32_t>(payload["session_id"].get<uint64_t>()) : 0;
    outState = payload.contains("state") ? payload["state"] : json::object();
    return true;
}

// ── Server authority ───────────────────────────────────────────────────

void serverReset(const char* reason, uint32_t tick)
{
    authorityState().reset(reason, tick);
}

uint32_t serverSessionId()
{
    ServerState& s = authorityState();
    if (s.sessionId == 0)
        s.sessionId = ServerState::nextSessionId();
    return s.sessionId;
}

const std::vector<PlayerRecord>& serverPlayerRecords()
{
    // Only used for debugging/introspection; bindings derive live roster from
    // the authoritative ServerPlayer map and join metadata below.
    thread_local std::vector<PlayerRecord> records;
    records.clear();
    for (const auto& p : authorityState().players)
    {
        PlayerRecord r;
        r.id = p.id;
        r.name = p.name;
        r.host = p.host;
        r.protectedRoom = p.protectedRoom;
        r.joinedTick = p.joinedTick;
        records.push_back(std::move(r));
    }
    return records;
}

bool serverJoinedTickInfo(uint32_t playerId, uint64_t& joinedTick,
                          bool& protectedRoom)
{
    for (const auto& p : authorityState().players)
    {
        if (p.id == playerId)
        {
            joinedTick = p.joinedTick;
            protectedRoom = p.protectedRoom;
            return true;
        }
    }
    return false;
}

void serverOnPlayerJoined(uint32_t playerId, const std::string& name,
                          bool isHost, bool protectedRoom, uint32_t tick)
{
    ServerState& s = authorityState();
    serverSessionId();
    auto it = std::find_if(s.players.begin(), s.players.end(),
                           [&](const ServerPlayerJoinInfo& p) {
                               return p.id == playerId;
                           });
    if (it != s.players.end())
    {
        it->name = name;
        it->host = isHost;
        it->protectedRoom = protectedRoom;
        it->joinedTick = tick;
    }
    else
    {
        s.players.push_back(ServerPlayerJoinInfo{playerId, name, isHost,
                                                 protectedRoom, tick});
    }
    if (isHost && s.hostDeparted)
    {
        s.hostDeparted = false;
        emitSession("luau.session.role_changed", "host_rejoined_verified", tick,
                    json{{"player", playerId},
                         {"player_id", playerId},
                         {"old_role", "none"},
                         {"new_role", "host"},
                         {"reason", "host_rejoined_verified"},
                         {"revision", s.revision},
                         {"tick", tick},
                         {"session_id", s.sessionId}});
    }
    emitSession("luau.session.joined", "joined", tick,
                json{{"player", playerId},
                     {"player_id", playerId},
                     {"name", name},
                     {"role", isHost ? "host" : "player"},
                     {"protected", protectedRoom},
                     {"revision", s.revision},
                     {"tick", tick},
                     {"session_id", s.sessionId}});
}

void serverOnPlayerDisconnected(uint32_t playerId, uint32_t tick)
{
    ServerState& s = authorityState();
    if (playerId == 0) return;
    bool wasHost = false;
    auto it = std::find_if(s.players.begin(), s.players.end(),
                           [&](const ServerPlayerJoinInfo& p) {
                               return p.id == playerId;
                           });
    if (it != s.players.end())
    {
        wasHost = it->host;
        s.players.erase(it);
    }
    if (s.departedHostId == playerId)
        wasHost = true;
    for (auto& entry : s.votes)
    {
        ServerState::Vote& vote = entry.second;
        if (!vote.open) continue;
        vote.votes.erase(playerId);
        vote.eligible.erase(
            std::remove(vote.eligible.begin(), vote.eligible.end(), playerId),
            vote.eligible.end());
        if (vote.eligible.empty())
            resolveVoteLocked(vote.id, "no_eligible_voters", tick);
        else if (vote.votes.size() >= vote.eligible.size())
            resolveVoteLocked(vote.id, "all_eligible_voted", tick);
    }
    s.requestRate.erase(playerId);
    s.pendingRequests.erase(
        std::remove_if(s.pendingRequests.begin(), s.pendingRequests.end(),
                       [&](const Request& r) { return r.playerId == playerId; }),
        s.pendingRequests.end());
    for (auto itFlight = s.inFlight.begin(); itFlight != s.inFlight.end();)
    {
        if (itFlight->second.playerId == playerId)
            itFlight = s.inFlight.erase(itFlight);
        else
            ++itFlight;
    }
    serverRemovePlayerFromVisibility(playerId);
    if (wasHost && !s.hostDeparted)
    {
        s.hostDeparted = true;
        s.departedHostId = playerId;
        emitSession("luau.session.role_changed", "host_departed", tick,
                    json{{"player", playerId},
                         {"player_id", playerId},
                         {"old_host_id", playerId},
                         {"old_role", "host"},
                         {"new_role", "none"},
                         {"new_host_id", 0},
                         {"reason", "host_departed"},
                         {"settings_frozen", true},
                         {"revision", s.revision},
                         {"tick", tick},
                         {"session_id", s.sessionId}});
    }
}

bool serverHostDeparted()
{
    return authorityState().hostDeparted;
}

uint32_t serverDepartedHostId()
{
    return authorityState().departedHostId;
}

uint64_t serverStateRevision()
{
    return authorityState().revision;
}

const json& serverState()
{
    return authorityState().state;
}

bool serverPublish(const json& state, uint32_t tick, uint64_t& outRevision,
                   std::string& error)
{
    ServerState& s = authorityState();
    outRevision = s.revision;
    error.clear();
    std::string dumped;
    if (!canonicalJson(state, kMaxStateBytes, dumped, error))
        return false;
    s.state = state;
    ++s.revision;
    s.dirty = true;
    outRevision = s.revision;
    emitSession("luau.session.state.published", "published", tick,
                json{{"revision", s.revision},
                     {"bytes", dumped.size()},
                     {"tick", tick},
                     {"session_id", serverSessionId()}});
    return true;
}

bool serverStateSnapshot(std::string& jsonOut, uint64_t& revisionOut)
{
    ServerState& s = authorityState();
    const uint32_t sid = serverSessionId();
    jsonOut = buildStateSnapshotJson(sid, s.revision, s.state);
    revisionOut = s.revision;
    return !jsonOut.empty();
}

bool serverTakeStateChanged(std::string& jsonOut, uint64_t& revisionOut)
{
    ServerState& s = authorityState();
    if (!s.dirty)
        return false;
    s.dirty = false;
    const uint32_t sid = serverSessionId();
    jsonOut = buildStateSnapshotJson(sid, s.revision, s.state);
    revisionOut = s.revision;
    return !jsonOut.empty();
}

void serverReceiveRequest(uint32_t playerId, uint32_t requestId,
                          const std::string& action,
                          const std::string& payloadJson, uint32_t tick)
{
    ServerState& s = authorityState();
    if (s.sessionId == 0) s.sessionId = ServerState::nextSessionId();
    const auto rejectNow = [&](const char* reason, uint32_t reqId,
                               const json& payloadFields = json::object()) {
        json fields = payloadFields;
        fields["request"] = reqId;
        fields["request_id"] = reqId;
        fields["player"] = playerId;
        fields["player_id"] = playerId;
        fields["action"] = boundedText(action, kMaxActionLen);
        fields["reason"] = reason;
        fields["revision"] = s.revision;
        fields["tick"] = tick;
        fields["session_id"] = s.sessionId;
        emitSession("luau.session.request.rejected", reason, tick, fields);
        if (reqId != 0)
        {
            OutgoingResponse response;
            response.playerId = playerId;
            response.requestId = reqId;
            response.accepted = false;
            response.reason = reason;
            response.result = json::object();
            response.revision = s.revision;
            response.tick = tick;
            s.outgoingResponses.push_back(response);
        }
    };

    if (requestId == 0)
    {
        rejectNow("invalid_request_id", 0);
        return;
    }
    if (action.empty() || action.size() > kMaxActionLen)
    {
        rejectNow("invalid_action", requestId);
        return;
    }
    if (payloadJson.size() > kMaxPayloadBytes)
    {
        rejectNow("payload_too_large", requestId);
        return;
    }
    json payload = json::parse(payloadJson, nullptr, false);
    if (payload.is_discarded())
    {
        rejectNow("invalid_payload", requestId);
        return;
    }
    if (payload.is_object() && jsonBoolField(payload, "host_only", false) &&
        s.hostDeparted)
    {
        rejectNow("host_departed", requestId);
        return;
    }

    // Duplicate request id from same player: replay the stored response or
    // ignore while the original is still pending. Never apply twice.
    const uint64_t key = requestKey(playerId, requestId);
    for (const auto& cached : s.responseCache)
    {
        if (cached.first == key)
        {
            emitSession("luau.session.request.duplicate", "replayed", tick,
                        json{{"request", requestId},
                             {"request_id", requestId},
                             {"player", playerId},
                             {"action", action},
                             {"replayed", true},
                             {"revision", s.revision},
                             {"tick", tick},
                             {"session_id", s.sessionId}});
            OutgoingResponse replay = cached.second;
            replay.revision = s.revision;
            replay.tick = tick;
            s.outgoingResponses.push_back(replay);
            return;
        }
    }
    for (const Request& existing : s.pendingRequests)
    {
        if (existing.playerId == playerId && existing.requestId == requestId)
        {
            emitSession("luau.session.request.duplicate", "ignored_in_flight",
                        tick,
                        json{{"request", requestId},
                             {"request_id", requestId},
                             {"player", playerId},
                             {"action", action},
                             {"replayed", false},
                             {"revision", s.revision},
                             {"tick", tick},
                             {"session_id", s.sessionId}});
            return;
        }
    }
    if (s.inFlight.count(key) != 0)
    {
        emitSession("luau.session.request.duplicate", "ignored_in_flight", tick,
                    json{{"request", requestId},
                         {"request_id", requestId},
                         {"player", playerId},
                         {"action", action},
                         {"replayed", false},
                         {"revision", s.revision},
                         {"tick", tick},
                         {"session_id", s.sessionId}});
        return;
    }

    auto& window = s.requestRate[playerId];
    if (window.startTick == 0 || tick < window.startTick ||
        tick - window.startTick >= 60)
    {
        window.startTick = tick == 0 ? 1 : tick;
        window.count = 0;
    }
    if (window.count >= kMaxRequestsPerSecond)
    {
        rejectNow("rate_limited", requestId);
        return;
    }
    ++window.count;

    Request request;
    request.requestId = requestId;
    request.playerId = playerId;
    request.action = action;
    request.payload = std::move(payload);
    request.revision = s.revision;
    request.tick = tick;
    s.pendingRequests.push_back(request);
    emitSession("luau.session.request.received", "received", tick,
                json{{"request", requestId},
                     {"request_id", requestId},
                     {"player", playerId},
                     {"player_id", playerId},
                     {"action", action},
                     {"revision", s.revision},
                     {"tick", tick},
                     {"session_id", s.sessionId}});
}

std::vector<Request> serverTakePendingRequests()
{
    ServerState& s = authorityState();
    std::vector<Request> out;
    out.swap(s.pendingRequests);
    for (const Request& r : out)
        s.inFlight[requestKey(r.playerId, r.requestId)] = r;
    return out;
}

bool serverRespond(uint32_t requestId, bool accepted,
                   const std::string& reason, const json& result, uint32_t tick,
                   uint32_t playerIdHint)
{
    ServerState& s = authorityState();
    Request request;
    bool found = false;
    if (playerIdHint != 0)
    {
        const uint64_t key = requestKey(playerIdHint, requestId);
        auto it = s.inFlight.find(key);
        if (it != s.inFlight.end())
        {
            request = it->second;
            s.inFlight.erase(it);
            found = true;
        }
    }
    else
    {
        for (auto it = s.inFlight.begin(); it != s.inFlight.end(); ++it)
        {
            if (it->second.requestId == requestId)
            {
                request = it->second;
                s.inFlight.erase(it);
                found = true;
                break;
            }
        }
    }
    if (!found)
        return false;

    std::string effectiveReason = boundedText(reason, kMaxReasonLen);
    if (s.hostDeparted && request.payload.is_object() &&
        jsonBoolField(request.payload, "host_only", false) && accepted)
    {
        accepted = false;
        effectiveReason = "host_departed";
    }
    json effectiveResult = result;
    if (!effectiveResult.is_object() && !effectiveResult.is_array() &&
        !effectiveResult.is_null())
    {
        effectiveResult = json::object();
    }
    std::string resultDump;
    std::string jsonError;
    if (!canonicalJson(effectiveResult, kMaxResultBytes, resultDump, jsonError))
    {
        accepted = false;
        effectiveReason = "result_too_large";
        effectiveResult = json::object();
        resultDump = "{}";
    }
    if (!accepted && effectiveReason.empty())
        effectiveReason = "rejected";

    OutgoingResponse response;
    response.playerId = request.playerId;
    response.requestId = request.requestId;
    response.accepted = accepted;
    response.reason = effectiveReason;
    response.result = effectiveResult;
    response.revision = s.revision;
    response.tick = tick;
    s.outgoingResponses.push_back(response);
    const uint64_t key = requestKey(request.playerId, request.requestId);
    s.responseCache.emplace_back(key, response);
    while (s.responseCache.size() > 256)
        s.responseCache.pop_front();

    json fields{{"request", request.requestId},
                {"request_id", request.requestId},
                {"player", request.playerId},
                {"player_id", request.playerId},
                {"action", request.action},
                {"revision", s.revision},
                {"tick", tick},
                {"result_bytes", resultDump.size()},
                {"session_id", s.sessionId}};
    if (!accepted)
        fields["reason"] = effectiveReason;
    emitSession(accepted ? "luau.session.request.applied"
                         : "luau.session.request.rejected",
                accepted ? "applied" : effectiveReason.c_str(), tick, fields,
                accepted ? StructuredLevel::Important
                         : StructuredLevel::Important);
    return true;
}

std::vector<OutgoingResponse> serverTakeOutgoingResponses()
{
    ServerState& s = authorityState();
    std::vector<OutgoingResponse> out;
    out.swap(s.outgoingResponses);
    return out;
}

uint32_t serverOpenVote(const std::string& proposal, const json& payload,
                        double seconds,
                        const std::vector<uint32_t>& eligiblePlayerIds,
                        uint32_t tick)
{
    ServerState& s = authorityState();
    if (s.sessionId == 0) s.sessionId = ServerState::nextSessionId();
    if (s.hostDeparted)
    {
        emitSession("luau.session.vote.rejected", "host_departed", tick,
                    json{{"proposal", proposal},
                         {"reason", "host_departed"},
                         {"revision", s.revision},
                         {"tick", tick},
                         {"session_id", s.sessionId}},
                    StructuredLevel::Important);
        return 0;
    }
    std::string trimmed = boundedText(proposal, 128);
    if (trimmed.empty())
        return 0;
    if (seconds <= 0.0)
        seconds = static_cast<double>(kDefaultVoteSeconds);
    if (seconds > 300.0) seconds = 300.0;
    const uint32_t deadline =
        tick + static_cast<uint32_t>(std::lround(seconds * 60.0));
    ServerState::Vote vote;
    vote.id = s.nextVoteId++;
    vote.proposal = trimmed;
    try { vote.payload = payload; } catch (...) { vote.payload = json::object(); }
    vote.revision = s.revision;
    vote.openedTick = tick;
    vote.deadlineTick = deadline;
    std::vector<uint32_t> eligible;
    for (uint32_t id : eligiblePlayerIds)
    {
        if (id == 0) continue;
        if (std::find(eligible.begin(), eligible.end(), id) != eligible.end())
            continue;
        // Host departure/role validity is derived from the authoritative
        // records passed by the host; duplicate ids are ignored.
        eligible.push_back(id);
    }
    vote.eligible = std::move(eligible);
    const uint32_t voteId = vote.id;
    const int eligibleCount = static_cast<int>(vote.eligible.size());
    s.votes[voteId] = std::move(vote);
    emitSession("luau.session.vote.opened", "opened", tick,
                json{{"proposal_id", voteId},
                     {"proposal", trimmed},
                     {"eligible", eligibleCount},
                     {"deadline_tick", deadline},
                     {"revision", s.revision},
                     {"tick", tick},
                     {"session_id", s.sessionId}});
    if (eligibleCount == 0)
        resolveVoteLocked(voteId, "no_eligible_voters", tick);
    return voteId;
}

bool serverCastVote(uint32_t playerId, uint32_t proposalId,
                    const std::string& choice, uint32_t tick)
{
    ServerState& s = authorityState();
    const auto reject = [&](const char* reason, uint32_t pid) {
        emitSession("luau.session.vote.rejected", reason, tick,
                    json{{"proposal_id", proposalId},
                         {"player", playerId},
                         {"player_id", playerId},
                         {"choice", boundedText(choice, 16)},
                         {"reason", reason},
                         {"revision", s.revision},
                         {"tick", tick},
                         {"session_id", s.sessionId}});
        (void)pid;
    };
    auto it = s.votes.find(proposalId);
    if (it == s.votes.end() || !it->second.open)
    {
        reject("unknown_proposal", playerId);
        return false;
    }
    ServerState::Vote& vote = it->second;
    if (std::find(vote.eligible.begin(), vote.eligible.end(), playerId) ==
        vote.eligible.end())
    {
        reject("ineligible", playerId);
        return false;
    }
    auto existingVote = vote.votes.find(playerId);
    if (existingVote != vote.votes.end())
    {
        // Reliable retransmission of the same choice is idempotent; a changed
        // choice from the same eligible voter is a duplicate vote rejection.
        if (existingVote->second == choice)
            return true;
        reject("duplicate_vote", playerId);
        return false;
    }
    if (choice != "yes" && choice != "no")
    {
        reject("invalid_choice", playerId);
        return false;
    }
    vote.votes[playerId] = choice;
    int yes = 0;
    int no = 0;
    for (const auto& entry : vote.votes)
    {
        if (entry.second == "yes") ++yes;
        else ++no;
    }
    const int eligible = static_cast<int>(vote.eligible.size());
    emitSession("luau.session.vote.cast", choice.c_str(), tick,
                json{{"proposal_id", proposalId},
                     {"player", playerId},
                     {"player_id", playerId},
                     {"choice", choice},
                     {"yes", yes},
                     {"no", no},
                     {"eligible", eligible},
                     {"cast", static_cast<int>(vote.votes.size())},
                     {"revision", s.revision},
                     {"tick", tick},
                     {"session_id", s.sessionId}});
    if (static_cast<int>(vote.votes.size()) >= eligible)
        resolveVoteLocked(proposalId, "all_eligible_voted", tick);
    return true;
}

void serverTickVotes(uint32_t tick)
{
    ServerState& s = authorityState();
    std::vector<uint32_t> due;
    for (const auto& entry : s.votes)
    {
        if (!entry.second.open) continue;
        if (tick >= entry.second.deadlineTick)
            due.push_back(entry.first);
    }
    for (uint32_t id : due)
        resolveVoteLocked(id, "deadline", tick);
}

std::vector<VoteResult> serverTakeVoteResults()
{
    ServerState& s = authorityState();
    std::vector<VoteResult> out;
    out.swap(s.resolvedVotes);
    return out;
}

void serverSetVisibility(const std::string& scopeId,
                         const std::vector<uint32_t>& viewerIds,
                         const std::vector<uint32_t>& partIds,
                         const std::vector<uint32_t>& actorIds)
{
    if (scopeId.empty() || scopeId.size() > 64)
        return;
    ServerState& s = authorityState();
    ServerState::Scope scope;
    scope.everyone = viewerIds.empty();
    for (uint32_t id : viewerIds)
        if (id != 0) scope.viewers.insert(id);
    for (uint32_t id : partIds)
        if (id != 0) scope.parts.insert(id);
    for (uint32_t id : actorIds)
        if (id != 0) scope.actors.insert(id);
    if (scope.parts.empty() && scope.actors.empty())
    {
        s.scopes.erase(scopeId);
        return;
    }
    s.scopes[scopeId] = std::move(scope);
}

void serverClearVisibility(const std::string& scopeId)
{
    if (!scopeId.empty())
        authorityState().scopes.erase(scopeId);
}

void serverRemovePartFromVisibility(uint32_t partId)
{
    for (auto it = authorityState().scopes.begin();
         it != authorityState().scopes.end();)
    {
        it->second.parts.erase(partId);
        if (it->second.parts.empty() && it->second.actors.empty())
            it = authorityState().scopes.erase(it);
        else
            ++it;
    }
}

void serverRemoveActorFromVisibility(uint32_t actorId)
{
    for (auto it = authorityState().scopes.begin();
         it != authorityState().scopes.end();)
    {
        it->second.actors.erase(actorId);
        if (it->second.parts.empty() && it->second.actors.empty())
            it = authorityState().scopes.erase(it);
        else
            ++it;
    }
}

void serverRemovePlayerFromVisibility(uint32_t playerId)
{
    for (auto it = authorityState().scopes.begin();
         it != authorityState().scopes.end();)
    {
        it->second.viewers.erase(playerId);
        if (it->second.parts.empty() && it->second.actors.empty())
            it = authorityState().scopes.erase(it);
        else
            ++it;
    }
}

bool serverHasVisibilityScopes()
{
    return !authorityState().scopes.empty();
}

namespace {

bool entityVisible(uint32_t playerId, uint32_t id, bool part)
{
    const ServerState& s = authorityState();
    bool foundScope = false;
    for (const auto& entry : s.scopes)
    {
        const ServerState::Scope& scope = entry.second;
        const bool member = part ? scope.parts.count(id) != 0
                                 : scope.actors.count(id) != 0;
        if (!member) continue;
        foundScope = true;
        if (scope.everyone || scope.viewers.count(playerId) != 0)
            return true;
    }
    return !foundScope;
}

} // namespace

bool serverPartVisibleToPlayer(uint32_t playerId, uint32_t partId)
{
    return entityVisible(playerId, partId, true);
}

bool serverActorVisibleToPlayer(uint32_t playerId, uint32_t actorId)
{
    return entityVisible(playerId, actorId, false);
}

// ── Client replica ─────────────────────────────────────────────────────

void clientReset(const char* reason, uint32_t tick)
{
    (void)reason;
    (void)tick;
    replicaState().reset();
}

uint32_t clientSessionId()
{
    return replicaState().serverSessionId;
}

uint64_t clientRevision()
{
    return replicaState().revision;
}

json clientState()
{
    const ClientState& c = replicaState();
    return json{{"revision", c.revision}, {"state", c.state}};
}

bool clientHasState()
{
    return replicaState().hasState;
}

bool clientApplyState(const std::string& jsonText, uint64_t transportRevision,
                      uint32_t localPlayerId, uint32_t tick)
{
    ClientState& c = replicaState();
    uint32_t sid = 0;
    uint64_t revision = 0;
    json state;
    std::string error;
    if (!parseStateSnapshotJson(jsonText, sid, revision, state, error))
    {
        emitSession("luau.session.state.rejected", error.c_str(), tick,
                    json{{"client", localPlayerId},
                         {"player", localPlayerId},
                         {"revision", revision},
                         {"transport_revision", transportRevision},
                         {"reason", error},
                         {"tick", tick}},
                    StructuredLevel::Errors);
        return false;
    }
    if (revision != transportRevision)
    {
        emitSession("luau.session.state.rejected", "revision_mismatch", tick,
                    json{{"client", localPlayerId},
                         {"player", localPlayerId},
                         {"revision", revision},
                         {"transport_revision", transportRevision},
                         {"reason", "revision_mismatch"},
                         {"tick", tick}},
                    StructuredLevel::Errors);
        return false;
    }
    if (c.serverSessionId != 0 && c.serverSessionId != sid)
    {
        // A different authoritative session replaced the replica; drop stale
        // pending requests/responses from the old server session.
        c.pending.clear();
        c.responses.clear();
        c.hasState = false;
    }
    if (c.hasState && c.serverSessionId == sid && revision == c.revision)
    {
        // Idempotent replay of the already-accepted revision (join snapshot
        // and broadcast can arrive on the same edge); no state change.
        return true;
    }
    if (c.hasState && c.serverSessionId == sid && revision < c.revision)
    {
        emitSession("luau.session.state.rejected", "stale_revision", tick,
                    json{{"client", localPlayerId},
                         {"player", localPlayerId},
                         {"revision", revision},
                         {"current_revision", c.revision},
                         {"reason", "stale_revision"},
                         {"tick", tick}},
                    StructuredLevel::Errors);
        return false;
    }
    std::string dumped;
    try { dumped = state.dump(); }
    catch (...) { dumped.clear(); }
    if (dumped.size() > kMaxStateBytes)
    {
        emitSession("luau.session.state.rejected", "state_too_large", tick,
                    json{{"client", localPlayerId},
                         {"player", localPlayerId},
                         {"revision", revision},
                         {"bytes", dumped.size()},
                         {"reason", "state_too_large"},
                         {"tick", tick}},
                    StructuredLevel::Errors);
        return false;
    }
    c.serverSessionId = sid;
    c.revision = revision;
    c.state = std::move(state);
    c.hasState = true;
    emitSession("luau.session.state.received", "received", tick,
                json{{"client", localPlayerId},
                     {"player", localPlayerId},
                     {"revision", revision},
                     {"session_id", sid},
                     {"bytes", dumped.size()},
                     {"tick", tick}});
    return true;
}

uint32_t clientCreateRequest(const std::string& action, const json& payload)
{
    ClientState& c = replicaState();
    auto deny = [&](const char* reason) -> uint32_t {
        emitSession("luau.session.request.denied", reason, 0,
                    json{{"action", boundedText(action, kMaxActionLen)},
                         {"reason", reason},
                         {"session_id", c.serverSessionId}},
                    StructuredLevel::Important);
        return 0;
    };
    if (action == "__vote__")
        return deny("reserved_action");
    if (action.empty() || action.size() > kMaxActionLen)
        return deny("invalid_action");
    std::string dumped;
    std::string error;
    if (!canonicalJson(payload, kMaxPayloadBytes, dumped, error))
        return deny(error.empty() ? "invalid_payload" : error.c_str());
    if (c.pending.size() >= kMaxPendingClientRequests)
        return deny("queue_full");
    const uint64_t now = steadyNowMs();
    while (!c.requestTimes.empty() && now - c.requestTimes.front() >= 1000)
        c.requestTimes.pop_front();
    if (c.requestTimes.size() >= kMaxRequestsPerSecond)
        return deny("rate_limited");
    c.requestTimes.push_back(now);
    ClientPendingRequest pending;
    pending.id = c.nextRequestId++;
    if (pending.id == 0) pending.id = c.nextRequestId++;
    pending.action = action;
    pending.payload = payload;
    pending.lastSentMs = 0;
    pending.attempts = 0;
    const uint32_t id = pending.id;
    c.pending.push_back(std::move(pending));
    return id;
}

uint32_t clientCastVote(uint32_t proposalId, const std::string& choice)
{
    ClientState& c = replicaState();
    if (proposalId == 0 || (choice != "yes" && choice != "no"))
        return 0;
    if (c.pending.size() >= kMaxPendingClientRequests)
        return 0;
    const uint64_t now = steadyNowMs();
    while (!c.requestTimes.empty() && now - c.requestTimes.front() >= 1000)
        c.requestTimes.pop_front();
    if (c.requestTimes.size() >= kMaxRequestsPerSecond)
        return 0;
    c.requestTimes.push_back(now);
    ClientPendingRequest pending;
    pending.id = c.nextRequestId++;
    if (pending.id == 0) pending.id = c.nextRequestId++;
    pending.action = "__vote__";
    pending.payload = json{{"proposal_id", proposalId}, {"choice", choice}};
    pending.lastSentMs = 0;
    pending.attempts = 0;
    const uint32_t id = pending.id;
    c.pending.push_back(std::move(pending));
    return id;
}

std::vector<ClientRequest> clientTakeRequestsToSend(uint64_t nowMs)
{
    ClientState& c = replicaState();
    std::vector<ClientRequest> out;
    for (ClientPendingRequest& pending : c.pending)
    {
        if (pending.lastSentMs != 0 && nowMs >= pending.lastSentMs &&
            nowMs - pending.lastSentMs < 250)
            continue;
        pending.lastSentMs = nowMs;
        ++pending.attempts;
        // Bound retry attempts so a disconnected server does not grow work;
        // pending entries remain visible to the script until reset/response.
        if (pending.attempts > 120)
            continue;
        out.push_back(ClientRequest{pending.id, pending.action,
                                    pending.payload});
    }
    return out;
}

void clientReceiveResponse(uint32_t localPlayerId, uint32_t requestId,
                           bool accepted, const std::string& reason,
                           const std::string& resultJson, uint64_t revision,
                           uint32_t tick)
{
    ClientState& c = replicaState();
    auto it = std::find_if(c.pending.begin(), c.pending.end(),
                           [&](const ClientPendingRequest& p) {
                               return p.id == requestId;
                           });
    if (it == c.pending.end())
    {
        emitSession("luau.session.response.rejected", "unknown_request", tick,
                    json{{"client", localPlayerId},
                         {"player", localPlayerId},
                         {"request", requestId},
                         {"request_id", requestId},
                         {"revision", revision},
                         {"reason", "unknown_request"},
                         {"tick", tick}},
                    StructuredLevel::Errors);
        return;
    }
    const std::string action = it->action;
    c.pending.erase(it);
    std::string effectiveReason = boundedText(reason, kMaxReasonLen);
    bool effectiveAccepted = accepted;
    json result = json::object();
    if (!resultJson.empty())
    {
        if (resultJson.size() > kMaxResultBytes)
        {
            effectiveAccepted = false;
            effectiveReason = "result_too_large";
        }
        else
        {
            json parsed = json::parse(resultJson, nullptr, false);
            if (parsed.is_discarded())
            {
                effectiveAccepted = false;
                effectiveReason = "invalid_result";
            }
            else
            {
                result = std::move(parsed);
            }
        }
    }
    if (!effectiveAccepted && effectiveReason.empty())
        effectiveReason = "rejected";
    std::string dumped;
    try { dumped = result.dump(); } catch (...) { dumped.clear(); }
    ClientResponse response;
    response.requestId = requestId;
    response.accepted = effectiveAccepted;
    response.reason = effectiveReason;
    response.result = result;
    response.revision = revision;
    response.tick = tick;
    c.responses.push_back(response);
    json fields{{"client", localPlayerId},
                {"player", localPlayerId},
                {"request", requestId},
                {"request_id", requestId},
                {"action", action},
                {"accepted", effectiveAccepted},
                {"revision", revision},
                {"result_bytes", dumped.size()},
                {"tick", tick},
                {"session_id", c.serverSessionId}};
    if (!effectiveAccepted)
        fields["reason"] = effectiveReason;
    emitSession("luau.session.response.received",
                effectiveAccepted ? "accepted" : effectiveReason.c_str(), tick,
                fields);
}

std::vector<ClientResponse> clientTakeResponses()
{
    ClientState& c = replicaState();
    std::vector<ClientResponse> out;
    out.swap(c.responses);
    return out;
}

} // namespace LuauSession
