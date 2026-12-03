// Mode points ledger - server-authoritative, duplicate-safe, non-spendable.
//
// One owner for mode-scoped points (starting with Survive the Disasters
// survival points) and for the lifetime tool unlocks those points gate. The
// ledger is monotonic and keyed by (server_id, mode_id, round_id, player); a
// replayed result packet or reconnect can never add the same award twice.
//
// This file does NOT own the client display/mirror packet, the account gold/XP
// statistics, or the RPG world currency. It also does not spend points: an
// unlock only records eligibility.

#pragma once

#include <cstdint>
#include <set>
#include <string>
#include <unordered_map>

namespace MimitaGamemode {

enum class ModePointAwardStatus
{
    Accepted,
    Duplicate,
    Failed,
};

struct ModePointAward
{
    ModePointAwardStatus status = ModePointAwardStatus::Failed;
    uint32_t total = 0;
    std::string awardId;
    std::string error;
};

enum class ToolUnlockStatus
{
    Accepted,
    AlreadyOwned,
    InsufficientPoints,
    InvalidTool,
    Failed,
};

struct ToolUnlock
{
    ToolUnlockStatus status = ToolUnlockStatus::Failed;
    uint32_t total = 0;
    std::string toolId;
    std::string error;
};

// Stable player identity for the ledger. Registered players use their account
// id; guests fall back to a normalized name plus a short hash so two different
// guests called "player" cannot share a balance by accident.
std::string modePointPlayerIdentity(uint32_t accountId, const std::string& name);

class ModePointsLedger
{
public:
    static ModePointsLedger& instance();

    // Bind to one mode/server and load once. `serverId` comes from the survive
    // counter store so the ledger and the round seeds share one identity.
    bool configure(const std::string& modeId, const std::string& serverId,
                   std::string& error);
    bool loaded() const { return mLoaded; }
    const std::string& modeId() const { return mModeId; }
    const std::string& path() const { return mPath; }

    uint32_t total(const std::string& player) const;
    bool hasAward(const std::string& awardId) const;
    bool ownsTool(const std::string& player, const std::string& toolId) const;

    // Award survival points once per (server, mode, round, player). A repeated
    // call returns Duplicate and never changes the total.
    ModePointAward award(const std::string& roundId, const std::string& player,
                         int amount, const std::string& reason);

    // Record a lifetime unlock. Never subtracts points and is idempotent.
    ToolUnlock unlockTool(const std::string& player, const std::string& toolId,
                          int requiredPoints);

    // Test/isolated-run helper: forget the cached load so the next configure
    // re-reads the file.
    void resetForReload();

private:
    ModePointsLedger() = default;

    std::string resolvePath() const;
    bool save(std::string& error);

    bool mLoaded = false;
    std::string mModeId;
    std::string mServerId;
    std::string mPath;
    std::unordered_map<std::string, uint32_t> mTotals;
    std::set<std::string> mAwardIds;
    std::unordered_map<std::string, std::set<std::string>> mUnlocks;
};

} // namespace MimitaGamemode
