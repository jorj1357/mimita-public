#pragma once

#include <cstdint>
#include <cstddef>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

struct RpgProfileState
{
    uint64_t revision = 0;
    int64_t gold = 0;
    int64_t xp = 0;
    int64_t playtimeTicks = 0;
    std::unordered_map<std::string, int64_t> items;
};

struct RpgProfileOperationResult
{
    uint64_t operationId = 0;
    uint64_t revision = 0;
    bool success = false;
    bool applied = false;
    std::string action;
    std::string message;
    std::string path;
    // Session-targeted operations only: the bound session/world they served.
    uint32_t playerId = 0;
    std::string worldId;
};

class RpgProfileStore
{
public:
    static RpgProfileStore& instance();

    RpgProfileStore(const RpgProfileStore&) = delete;
    RpgProfileStore& operator=(const RpgProfileStore&) = delete;

    void setScope(const std::string& worldId, const std::string& playerId);
    std::string scopePath() const;
    RpgProfileState snapshot() const;
    // R-UPGRADE-*: true when the active world profile owns this item id.
    bool ownsItem(const std::string& itemId) const;
    bool setGold(int64_t value);
    bool setXp(int64_t value);
    // Apply a server-confirmed reward delta. Negative deltas are rejected.
    bool addGold(int64_t delta);
    bool addXp(int64_t delta);
    bool setPlaytime(int64_t value);
    bool setItem(const std::string& itemId, int64_t quantity);
    bool applyCurrentProfileSnapshot(const RpgProfileState& profile);
    bool storeSessionProfile(const std::string& worldId, uint32_t playerId,
                             const RpgProfileState& profile);
    std::vector<std::pair<uint32_t, RpgProfileState>> sessionProfiles(
        const std::string& worldId) const;
    // Current accepted revision for evidence when a client upload is refused.
    uint32_t sessionProfileRevision(const std::string& worldId,
                                    uint32_t playerId) const;
    // R-UPGRADE-*: true when the server-accepted session profile for this
    // player in this world owns the item. Used by server-owned weapon behavior.
    bool sessionProfileOwnsItem(const std::string& worldId, uint32_t playerId,
                                const std::string& itemId) const;

    // Server-accepted RPG shop transaction. One purchase per player+request id;
    // a replay returns the stored decision without charging again.
    struct RpgShopDecision
    {
        bool applied = false;
        // True when this answer came from the request-id cache, not a new
        // transaction. The state is unchanged and nothing is charged.
        bool replayed = false;
        std::string reason;
        std::string offerId;
        std::string itemId;
        int64_t cost = 0;
        RpgProfileState profile;
    };
    bool purchaseSessionProfile(const std::string& worldId, uint32_t playerId,
                                const std::string& offerId, int64_t cost,
                                const std::string& itemId, uint32_t requestId,
                                RpgShopDecision& out);

    // Authoritative drop/pickup transaction on the server session profile.
    // One copy moves between the profile and the world entity per call.
    bool removeSessionItem(const std::string& worldId, uint32_t playerId,
                           const std::string& itemId,
                           RpgProfileState& out, std::string& reason);
    bool addSessionItem(const std::string& worldId, uint32_t playerId,
                        const std::string& itemId,
                        RpgProfileState& out, std::string& reason);

    // Client mirror of an accepted server purchase. Applies only a newer
    // server revision; a stale or replayed revision changes nothing.
    bool applyServerPurchase(int64_t goldAfter, int64_t xpAfter,
                             uint32_t revision, const std::string& itemId);
    void removeSessionProfile(const std::string& worldId, uint32_t playerId);
    void clearSessionProfiles(const std::string& worldId);
    bool worldProfileSharingEnabled(const std::string& worldId) const;
    void setWorldProfileSharingEnabled(const std::string& worldId, bool enabled);
    // Server-accepted profile identity for the profiles-server namespace.
    // Never derived from a temporary session player id: an authenticated
    // account id wins, otherwise the sanitized persistent player name.
    // Returns empty when neither yields a usable key.
    static std::string acceptedAccountKey(uint32_t accountId,
                                          const std::string& playerName);
    std::string acceptedProfilePath(const std::string& worldId,
                                    const std::string& accountKey) const;
    // Queue a durable save/load of one server-accepted session profile on
    // the existing worker. Returns the operation id, or 0 when rejected
    // (invalid identity/player or a full queue). Session save additionally
    // requires a loaded session profile; the caller checks that first so
    // 0 unambiguously means queue-full at the capability boundary.
    uint64_t enqueueSessionSave(const std::string& worldId, uint32_t playerId,
                                const std::string& accountKey);
    uint64_t enqueueSessionLoad(const std::string& worldId, uint32_t playerId,
                                const std::string& accountKey);
    std::deque<RpgProfileOperationResult> takeSessionResults();

    uint64_t enqueueSave();
    uint64_t enqueueLoad();
    // Load the active scope, or atomically create it from `starter` when no
    // profile file exists yet. Queues a save for the new starter profile.
    uint64_t enqueueLoadOrSeed(const RpgProfileState& starter);
    std::deque<RpgProfileOperationResult> takeResults();
    std::size_t pendingCount() const;

private:
    RpgProfileStore();
    ~RpgProfileStore();

    enum class OperationKind { Save, Load };
    struct Operation
    {
        OperationKind kind;
        uint64_t id;
        uint64_t revision;
        std::string path;
        RpgProfileState snapshot;
        // Session-targeted operations carry their bound session/world so a
        // load applies to the accepted roster instead of the local scope.
        bool sessionTarget = false;
        uint32_t sessionPlayerId = 0;
        std::string worldId;
    };
    struct CompletedOperation
    {
        RpgProfileOperationResult result;
        RpgProfileState loaded;
    };

    void workerLoop();
    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::deque<Operation> queue_;
    std::deque<CompletedOperation> completed_;
    std::deque<CompletedOperation> sessionCompleted_;
    RpgProfileState state_;
    std::unordered_map<std::string,
        std::unordered_map<uint32_t, RpgProfileState>> sessionProfiles_;
    std::unordered_map<std::string, bool> worldProfileSharing_;
    // Bounded idempotency cache for server shop transactions.
    std::unordered_map<std::string, RpgShopDecision> shopDecisions_;
    std::deque<std::string> shopDecisionOrder_;
    std::string worldId_ = "offline";
    std::string playerId_ = "local-player";
    uint64_t nextOperationId_ = 1;
    bool stopping_ = false;
    bool active_ = false;
    std::thread worker_;
};
