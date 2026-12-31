// 2026-12-28 issue-61d8a9f0c427
/* purpose
 * Generic server-authorized session state for Luau creations: revisioned
 * shared state snapshots, bounded client requests/responses, host-role
 * observation, host-departure freeze, host-override votes and per-player
 * visibility scopes. Network transport lives in src/network/*; the Luau host
 * exposes these operations to scripts and dispatches callbacks.
 * Does NOT own passwords, admin auth, gameplay simulation or a second network
 * stack. Never logs secrets or raw payload contents.
 */
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace LuauSession {

constexpr std::size_t kMaxStateBytes = 16u * 1024u;
constexpr std::size_t kMaxPayloadBytes = 2u * 1024u;
constexpr std::size_t kMaxResultBytes = 960u;
constexpr std::size_t kMaxActionLen = 64u;
constexpr std::size_t kMaxReasonLen = 96u;
constexpr std::size_t kMaxRequestsPerSecond = 16u;
constexpr std::size_t kMaxPendingClientRequests = 32u;
constexpr uint32_t kDefaultVoteSeconds = 15u;

struct PlayerRecord
{
    uint32_t id = 0;
    std::string name;
    bool host = false;
    bool protectedRoom = false;
    uint64_t joinedTick = 0;
};

struct Request
{
    uint32_t requestId = 0;
    uint32_t playerId = 0;
    std::string action;
    nlohmann::json payload = nlohmann::json::object();
    uint64_t revision = 0;
    uint32_t tick = 0;
};

struct OutgoingResponse
{
    uint32_t playerId = 0;
    uint32_t requestId = 0;
    bool accepted = false;
    std::string reason;
    nlohmann::json result = nlohmann::json::object();
    uint64_t revision = 0;
    uint32_t tick = 0;
};

struct VoteResult
{
    uint32_t proposalId = 0;
    std::string proposal;
    bool passed = false;
    int yes = 0;
    int no = 0;
    int eligible = 0;
    std::string reason;
    uint64_t revision = 0;
    uint32_t tick = 0;
};

struct ClientRequest
{
    uint32_t requestId = 0;
    std::string action;
    nlohmann::json payload = nlohmann::json::object();
};

struct ClientResponse
{
    uint32_t requestId = 0;
    bool accepted = false;
    std::string reason;
    nlohmann::json result = nlohmann::json::object();
    uint64_t revision = 0;
    uint32_t tick = 0;
};

// ── Server-side authority ──────────────────────────────────────────────
void serverReset(const char* reason, uint32_t tick = 0);
uint32_t serverSessionId();
const std::vector<PlayerRecord>& serverPlayerRecords();
bool serverJoinedTickInfo(uint32_t playerId, uint64_t& joinedTick,
                          bool& protectedRoom);

void serverOnPlayerJoined(uint32_t playerId, const std::string& name,
                          bool isHost, bool protectedRoom, uint32_t tick);
void serverOnPlayerDisconnected(uint32_t playerId, uint32_t tick);

bool serverHostDeparted();
uint32_t serverDepartedHostId();

uint64_t serverStateRevision();
const nlohmann::json& serverState();
bool serverPublish(const nlohmann::json& state, uint32_t tick,
                   uint64_t& outRevision, std::string& error);
bool serverStateSnapshot(std::string& jsonOut, uint64_t& revisionOut);
bool serverTakeStateChanged(std::string& jsonOut, uint64_t& revisionOut);

void serverReceiveRequest(uint32_t playerId, uint32_t requestId,
                          const std::string& action,
                          const std::string& payloadJson,
                          uint32_t tick);
std::vector<Request> serverTakePendingRequests();
bool serverRespond(uint32_t requestId, bool accepted,
                   const std::string& reason, const nlohmann::json& result,
                   uint32_t tick, uint32_t playerIdHint = 0);
std::vector<OutgoingResponse> serverTakeOutgoingResponses();

uint32_t serverOpenVote(const std::string& proposal,
                        const nlohmann::json& payload, double seconds,
                        const std::vector<uint32_t>& eligiblePlayerIds,
                        uint32_t tick);
bool serverCastVote(uint32_t playerId, uint32_t proposalId,
                    const std::string& choice, uint32_t tick);
void serverTickVotes(uint32_t tick);
std::vector<VoteResult> serverTakeVoteResults();

void serverSetVisibility(const std::string& scopeId,
                         const std::vector<uint32_t>& viewerIds,
                         const std::vector<uint32_t>& partIds,
                         const std::vector<uint32_t>& actorIds);
void serverClearVisibility(const std::string& scopeId);
void serverRemovePartFromVisibility(uint32_t partId);
void serverRemoveActorFromVisibility(uint32_t actorId);
void serverRemovePlayerFromVisibility(uint32_t playerId);
bool serverPartVisibleToPlayer(uint32_t playerId, uint32_t partId);
bool serverActorVisibleToPlayer(uint32_t playerId, uint32_t actorId);
bool serverHasVisibilityScopes();

// ── Client-side replica/request owner ──────────────────────────────────
void clientReset(const char* reason, uint32_t tick = 0);
uint32_t clientSessionId();
uint64_t clientRevision();
nlohmann::json clientState();
bool clientHasState();
bool clientApplyState(const std::string& jsonText,
                      uint64_t transportRevision, uint32_t localPlayerId,
                      uint32_t tick);
uint32_t clientCreateRequest(const std::string& action,
                             const nlohmann::json& payload);
// Client vote helper: sends a bounded request through the same reliable request
// channel; the server intercepts action "__vote__" and casts for the sender.
uint32_t clientCastVote(uint32_t proposalId, const std::string& choice);
std::vector<ClientRequest> clientTakeRequestsToSend(uint64_t nowMs);
void clientReceiveResponse(uint32_t localPlayerId, uint32_t requestId,
                           bool accepted, const std::string& reason,
                           const std::string& resultJson, uint64_t revision,
                           uint32_t tick);
std::vector<ClientResponse> clientTakeResponses();

// Session state snapshot kind payloads (PACKET_LUAU_SNAPSHOT kind 5).
std::string buildStateSnapshotJson(uint32_t sessionId, uint64_t revision,
                                   const nlohmann::json& state);
bool parseStateSnapshotJson(const std::string& jsonText,
                            uint32_t& outSessionId, uint64_t& outRevision,
                            nlohmann::json& outState, std::string& error);

// Bounded JSON helpers shared with the host bindings.
bool canonicalJson(const nlohmann::json& value, std::size_t maxBytes,
                   std::string& out, std::string& error);

} // namespace LuauSession
