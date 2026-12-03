#include "gamemode/survive-counter.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>

#if defined(_WIN32)
#include <process.h>
#endif

#include <nlohmann/json.hpp>

#include "gamemode/deterministic-rng.h"
#include "utils/json-comments.h"

namespace MimitaGamemode {

namespace {

namespace fs = std::filesystem;
using json = nlohmann::json;

std::string stateRoot()
{
    if (const char* overrideRoot = std::getenv("MIMITA_MODE_STATE_ROOT"))
        if (overrideRoot && *overrideRoot)
            return overrideRoot;
    if (const char* local = std::getenv("LOCALAPPDATA"))
        if (local && *local)
            return (fs::path(local) / "Mimita" / "ServerState").string();
    if (const char* roaming = std::getenv("APPDATA"))
        if (roaming && *roaming)
            return (fs::path(roaming) / "Mimita" / "ServerState").string();
    if (const char* home = std::getenv("HOME"))
        if (home && *home)
            return (fs::path(home) / ".local" / "share" / "Mimita" /
                    "ServerState").string();
    return (fs::current_path() / "userdata" / "ServerState").string();
}

std::string utcNow()
{
    const auto now = std::chrono::system_clock::now();
    const std::time_t value = std::chrono::system_clock::to_time_t(now);
    std::tm utc{};
#if defined(_WIN32)
    gmtime_s(&utc, &value);
#else
    gmtime_r(&value, &utc);
#endif
    char buffer[32] = {};
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", &utc);
    return buffer;
}

} // namespace

SurviveCounterStore& SurviveCounterStore::instance()
{
    static SurviveCounterStore store;
    return store;
}

void SurviveCounterStore::resetForReload()
{
    mLoaded = false;
    mCorrupt = false;
    mServerId.clear();
    mPath.clear();
    mLastDisasterId.clear();
    mDisasterNumber = 0;
}

std::string SurviveCounterStore::resolvePath() const
{
    return (fs::path(stateRoot()) / (mModeId + ".json")).string();
}

std::string SurviveCounterStore::generateServerId()
{
    // Stable identity for this installation/server. Not used for selection
    // randomness; only as a deterministic seed/identity salt.
    const uint32_t now = (uint32_t)std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    const uint32_t pid = (uint32_t)(
#if defined(_WIN32)
        _getpid()
#else
        getpid()
#endif
    );
    char buffer[40] = {};
    std::snprintf(buffer, sizeof(buffer), "server-%08x%08x",
                  mixSeed(now, (uint64_t)pid), mixSeed(pid, (uint64_t)now));
    return buffer;
}

SurviveCounterLoad SurviveCounterStore::configure(const std::string& modeId)
{
    SurviveCounterLoad out;
    if (modeId.empty())
        return out;

    if (mLoaded && mModeId == modeId) {
        out.loaded = true;
        out.corrupt = mCorrupt;
        out.path = mPath;
        return out;
    }

    mModeId = modeId;
    mPath = resolvePath();
    mLoaded = false;
    mCorrupt = false;
    mServerId.clear();
    mLastDisasterId.clear();
    mDisasterNumber = 0;

    std::error_code ec;
    fs::create_directories(fs::path(mPath).parent_path(), ec);

    bool existed = fs::exists(mPath, ec);
    if (existed) {
        std::ifstream in(mPath);
        if (!in.is_open()) {
            mCorrupt = true;
            out.error = "cannot open counter file";
        } else {
            try {
                const json root = parseJsonConfig(in);
                mServerId = root.value("server_id", std::string{});
                mDisasterNumber = root.value("disaster_number", 0u);
                mLastDisasterId = root.value("last_disaster_id", std::string{});
                const std::string storedMode = root.value("mode_id", std::string{});
                if (mServerId.empty() || (!storedMode.empty() && storedMode != mModeId)) {
                    mCorrupt = true;
                    out.error = "counter file is missing a server id or names another mode";
                }
            } catch (const std::exception& e) {
                mCorrupt = true;
                out.error = std::string("malformed counter file: ") + e.what();
            }
        }
    } else {
        out.created = true;
    }

    if (mCorrupt || mServerId.empty()) {
        // Safe reset: keep the file (renamed) for inspection, then seed fresh.
        if (existed) {
            const std::string quarantine = mPath + ".corrupt-" +
                std::to_string((uint64_t)std::chrono::duration_cast<std::chrono::seconds>(
                    std::chrono::system_clock::now().time_since_epoch()).count());
            std::error_code renameEc;
            fs::rename(mPath, quarantine, renameEc);
        }
        mServerId = generateServerId();
        mDisasterNumber = 0;
        mLastDisasterId.clear();
        std::string writeError;
        writeFile(writeError);
        if (!writeError.empty())
            out.error = writeError;
    }

    mLoaded = true;
    out.loaded = true;
    out.corrupt = mCorrupt;
    out.path = mPath;
    return out;
}

bool SurviveCounterStore::advance(uint32_t number,
                                  const std::string& lastDisasterId,
                                  std::string& error)
{
    error.clear();
    if (number > mDisasterNumber)
        mDisasterNumber = number;
    if (!lastDisasterId.empty())
        mLastDisasterId = lastDisasterId;
    if (!mLoaded) {
        error = "counter store is not loaded";
        return false;
    }
    return writeFile(error);
}

bool SurviveCounterStore::writeFile(std::string& error)
{
    error.clear();
    if (mPath.empty()) {
        error = "counter path is empty";
        return false;
    }

    json root;
    root["schema_version"] = 1;
    root["mode_id"] = mModeId;
    root["server_id"] = mServerId;
    root["disaster_number"] = mDisasterNumber;
    root["last_disaster_id"] = mLastDisasterId;
    root["updated_utc"] = utcNow();

    const std::string tmp = mPath + ".tmp";
    {
        std::ofstream out(tmp, std::ios::trunc);
        if (!out.is_open()) {
            error = "cannot open counter temp file: " + tmp;
            return false;
        }
        out << root.dump(2) << "\n";
        if (!out.good()) {
            error = "counter temp write failed: " + tmp;
            return false;
        }
    }

    std::error_code ec;
    fs::copy_file(tmp, mPath, fs::copy_options::overwrite_existing, ec);
    fs::remove(tmp, ec);
    if (ec) {
        error = "counter publish failed: " + mPath + ": " + ec.message();
        return false;
    }
    return true;
}

} // namespace MimitaGamemode
