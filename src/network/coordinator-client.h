#pragma once

#include <string>
#include <cstdint>
#include <vector>

namespace MimitaNet {

// ── Room lookup (non-mutating) ───────────────────────────────────────
struct CoordinatorLookupResult
{
    bool exists = false;
    bool reachable = false;
    std::string serverName;
    std::string map;
    std::string gamemode;
    int players = 0;
    int maxPlayers = 0;
    bool passwordProtected = false;
    int protocolVersion = 0;
    std::string contentSchema;
    bool ready = true;
    std::string status;
    bool isIce = false;
};

// ── Server browser: one visible server entry ─────────────────────────
struct ServerListEntry
{
    std::string code;
    std::string serverName;
    std::string hostPlayerName;
    std::string map;
    std::string gamemode;
    int players = 0;
    int maxPlayers = 0;
    bool passwordProtected = false;
    uint64_t uptimeSeconds = 0;
    std::string publicIp;
    int port = 0;
    bool isIce = false;
    int protocolVersion = 0;
    std::string contentSchema;
};

// ── ICE: host registration ───────────────────────────────────────────
struct IceHostMetadata
{
    std::string serverName = "MiMITA Server";
    std::string map = "funworldv3";
    std::string gamemode = "sandbox";
    int maxPlayers = 999;
    bool passwordProtected = false;
    bool discordNotification = true;
    std::string hostPlayerName;
    int port = 1357;
    int protocolVersion = 0;
    std::string contentSchema;
};

struct IceHostResult {
    bool ok = false;
    std::string roomCode;
    std::string hostSessionId;
    std::string joinToken;
};

// ── ICE: client begins join (sends real SDP, gets requestId) ─────────
struct IceBeginJoinResult {
    bool ok = false;
    std::string errorCode;    // "room-not-found", "invalid-sdp", etc.
    std::string requestId;
    std::string joinToken;
    std::string hostIceDescription; // empty initially; filled if host answered already
};

// ── ICE: host polls for pending requests ─────────────────────────────
struct IceHostPendingRequest {
    bool hasRequest = false;
    std::string requestId;
    std::string clientSessionId;
    std::string clientIceDescription;
};

// ── ICE: host posts answer for a request ─────────────────────────────
struct IceHostAnswerResult {
    bool ok = false;
};

// ── ICE: client polls for host answer ────────────────────────────────
struct IceClientPollResult {
    bool ok = false;
    std::string status;       // "pending", "answered", "failed", "expired"
    std::string hostIceDescription;
    std::string errorCode;
};

// ── ICE: request complete notification ───────────────────────────────
struct IceRequestCompleteResult {
    bool ok = false;
};

// ── TURN temporary credentials ───────────────────────────────────────
struct TurnCredentials {
    bool ok = false;
    bool disabled = false;
    std::string host;
    uint16_t port = 3478;
    std::string username;
    std::string credential;
    uint32_t expiresAt = 0;   // unix timestamp
};

// ── API functions ────────────────────────────────────────────────────

// Set coordinator base URL (default: http://107.191.48.226:3001)
void setCoordinatorUrl(const std::string& url);
const std::string& getCoordinatorUrl();

// ── ICE signaling (two-phase offer/answer) ───────────────────────────

// Host: register an ICE room
IceHostResult coordinatorIceHost(const std::string& hostSessionId, const std::string& iceDescription,
    const IceHostMetadata& metadata = IceHostMetadata{});
IceHostResult coordinatorIceHostPeer(const std::string& roomCode, const std::string& hostSessionId, const std::string& iceDescription);
bool coordinatorIceReady(const std::string& roomCode, const std::string& hostSessionId);

// Legacy ICE API (deprecated, kept for test compatibility)
struct IceJoinResult {
    bool ok = false;
    std::string hostIceDescription;
    std::string clientSessionId;
    std::string joinToken;
};
struct IcePollResult {
    bool ok = false;
    std::string status;
    std::string clientIceDescription;
    std::string clientSessionId;
};
IceJoinResult coordinatorIceJoin(const std::string& roomCode, const std::string& clientSessionId, const std::string& iceDescription);
IcePollResult coordinatorIcePoll(const std::string& roomCode, const std::string& hostSessionId);

// Client: non-mutating lookup — checks if room exists AND is ICE type
CoordinatorLookupResult coordinatorIceLookup(const std::string& roomCode);

// Client: fetch the public server browser list
std::vector<ServerListEntry> coordinatorServerList();

// Client: begin join — sends real SDP, gets requestId + one-time token
IceBeginJoinResult coordinatorIceBeginJoin(const std::string& roomCode,
    const std::string& clientSessionId, const std::string& iceDescription);

// Host: poll for pending connection requests
IceHostPendingRequest coordinatorIceHostPoll(const std::string& roomCode,
    const std::string& hostSessionId, int players = -1);

// Host: post answer SDP for a specific request
IceHostAnswerResult coordinatorIceHostAnswer(const std::string& roomCode,
    const std::string& hostSessionId, const std::string& requestId,
    const std::string& hostPeerSdp);

// Client: poll for host's answer
IceClientPollResult coordinatorIceClientPoll(const std::string& roomCode,
    const std::string& requestId);

// Host/client: mark request complete
IceRequestCompleteResult coordinatorIceRequestComplete(const std::string& roomCode,
    const std::string& requestId);

// Validate ICE join token (server-side)
bool coordinatorIceValidateJoin(const std::string& roomCode, const std::string& joinToken);

// Close room
void coordinatorIceDone(const std::string& roomCode);

// ── TURN credentials ─────────────────────────────────────────────────
TurnCredentials coordinatorRequestTurnCredentials();

// ── Duels queue / matchmaking ────────────────────────────────────────
struct QueueJoinResult {
    bool ok = false;
    std::string ticketId;
    std::string errorCode;
};

struct QueuePollResult {
    bool ok = false;
    // "waiting" | "matched_host" | "waiting_for_host" | "match_ready" |
    // "cancelled" | "error"
    std::string status;
    std::string matchId;
    std::string roomCode;
    std::string opponentName;
    std::string map;
    int position = 0;
    std::string errorCode;
};

// Join the duels queue. `maps` is the caller's duel map pool; `map` is the
// random map picked at queue time; `roomCode` is the player's own running duel
// server's code (the match uses the host ticket's code). `sessionId` is a
// unique id per game instance so two instances (even same account/guest name)
// become two separate queue tickets. Guest-friendly.
QueueJoinResult coordinatorQueueJoin(const std::string& profileId,
                                     const std::string& name,
                                     const std::string& preferOpponentId,
                                     const std::vector<std::string>& maps,
                                     const std::string& map,
                                     const std::string& roomCode,
                                     const std::string& sessionId);

// Leave the queue (also cancels any assigned-but-unstarted match).
bool coordinatorQueueLeave(const std::string& ticketId);

// Poll queue status for a ticket (rate-limited to ~1/sec by the caller).
QueuePollResult coordinatorQueuePoll(const std::string& ticketId);

// Host reports its server room code so the matched client can join.
bool coordinatorQueueHostReady(const std::string& matchId,
                               const std::string& roomCode);

} // namespace MimitaNet
