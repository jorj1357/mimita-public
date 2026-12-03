// Survive the Disasters - durable per-server disaster counter.
//
// One owner for the per-server round index and the stable server id used by
// deterministic round seeds and the mode-points ledger. The file lives outside
// the source checkout (per-user data root) and is written atomically after each
// round. A missing or corrupt file must never block play: it resets to 1 and
// reports the reason so the server can journal it.
//
// This file does NOT own match state, selection, or points. It only persists
// the counter and identity.

#pragma once

#include <cstdint>
#include <string>

namespace MimitaGamemode {

struct SurviveCounterLoad
{
    bool loaded = false;      // a usable counter is in memory
    bool created = false;     // the file did not exist and was seeded
    bool corrupt = false;     // an existing file was unreadable/invalid
    std::string path;         // absolute file path
    std::string error;        // diagnostic when !loaded || corrupt
};

class SurviveCounterStore
{
public:
    static SurviveCounterStore& instance();

    // Configure the mode id and load once. Subsequent calls are cheap and keep
    // the in-memory value. `out` is filled on the first effective load.
    SurviveCounterLoad configure(const std::string& modeId);
    bool loaded() const { return mLoaded; }
    const std::string& modeId() const { return mModeId; }
    const std::string& serverId() const { return mServerId; }
    uint32_t disasterNumber() const { return mDisasterNumber; }
    const std::string& lastDisasterId() const { return mLastDisasterId; }
    const std::string& path() const { return mPath; }

    // Advance the persisted counter and remember the last disaster id so the
    // no-immediate-repeat rule survives a restart. `number` must be > the
    // current value. Returns false and fills `error` when the write fails; the
    // in-memory value still advances so play continues.
    bool advance(uint32_t number, const std::string& lastDisasterId,
                 std::string& error);

    // Test/isolated-run helper: forget the cached load so the next configure
    // re-reads the file (for example after a test run switches data roots).
    void resetForReload();

private:
    SurviveCounterStore() = default;

    std::string resolvePath() const;
    std::string generateServerId();
    bool writeFile(std::string& error);

    bool mLoaded = false;
    bool mCorrupt = false;
    std::string mModeId;
    std::string mServerId;
    std::string mPath;
    std::string mLastDisasterId;
    uint32_t mDisasterNumber = 0;
};

} // namespace MimitaGamemode
