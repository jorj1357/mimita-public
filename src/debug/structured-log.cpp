#include "structured-log.h"
#include "audio/audio-buffer-analysis.h"
#include "perf/vehicle-ai-tick-profiler.h"
// cache-break 2026-12-06: force this TU to recompile after the
// journal-telemetry namespace move; the previous cached object lacked the
// MimitaTelemetry definitions that server-npcs.cpp references at link time.
#include "journal-telemetry.h"
#include "log-manager.h"
#include "host/log-rotation-policy.h"
#include "host/abi/log-capability.h"
#include "../config.h"
#include "../utils/path_utils.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <thread>
#include <windows.h>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <io.h>
#include <mutex>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <nlohmann/json.hpp>

namespace {
std::atomic<bool> gVehiclePhysicsTraceEnabled{false};
std::atomic<uint64_t> gVehiclePhysicsEventSequence{0};
// Keep the client journal writer lock open for the process lifetime. A second
// client launched into an already-active run must never append to the first
// client's events.jsonl (human run 20261217_202652_01 had PID 7588 and PID
// 21704 interleaved in the same client-01 journal).
HANDLE gJournalWriterLock = INVALID_HANDLE_VALUE;

// NPC observation telemetry config (npc-behavior §19, R-NPC-TELEMETRY-01).
// Owned here because StructuredLogger::loadConfig parses debuglogger.json; read
// through MimitaTelemetry::npcTelemetryConfig() from the NPC window writer.
MimitaTelemetry::NpcTelemetryConfig gNpcTelemetryConfig;

double nowSeconds() {
    static const auto start = std::chrono::steady_clock::now();
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

std::string wallTimestampUtc() {
    const auto now = std::chrono::system_clock::now();
    const auto t = std::chrono::system_clock::to_time_t(now);
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()) % 1000;
    std::tm utc{};
#ifdef _WIN32
    gmtime_s(&utc, &t);
#else
    gmtime_r(&t, &utc);
#endif
    char buf[32]{};
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%S", &utc);
    char out[40]{};
    std::snprintf(out, sizeof(out), "%s.%03lldZ", buf,
                  static_cast<long long>(ms.count()));
    return out;
}

const char* instanceId() {
    const char* value = std::getenv("MIMITA_INSTANCE_ID");
    return value && *value ? value : "";
}

const char* launchId() {
    const char* value = std::getenv("MIMITA_LAUNCH_ID");
    return value && *value ? value : "";
}

const char* processRole() {
    // The command line is authoritative. A client that spawns a local host
    // server passes its environment to the child, so an inherited
    // MIMITA_PROCESS_ROLE=client must not relabel a real --server process.
    const char* commandLine = GetCommandLineA();
    if (commandLine && (std::strstr(commandLine, "--server") ||
                        std::strstr(commandLine, "-server")))
        return "server";
    const char* explicitRole = std::getenv("MIMITA_PROCESS_ROLE");
    if (explicitRole && *explicitRole)
        return explicitRole;
    return "client";
}

constexpr uint64_t kDefaultMaxLogFileBytes = 100000000ULL;
constexpr uint64_t kDefaultMaxLogTreeBytes = 1000000000ULL;
constexpr uint64_t kMinimumLogLimitBytes = 32768ULL;
constexpr const char* kBookmarkPinFile = ".scenario-bookmark-pin";

struct SharedLogQuotaState {
    volatile LONG initialized;
    unsigned long long totalBytes;
    // Rotation coordination: every writer observes the generation and the next
    // sealed segment index through the same named mapping.
    unsigned long long segmentGeneration;
    unsigned int nextSegmentIndex;
    struct FileEntry {
        char path[512];
        unsigned long long bytes;
    } files[256];
};

struct SharedLogQuota {
    HANDLE mapping = nullptr;
    SharedLogQuotaState* state = nullptr;
};

uint64_t logPathHash(const std::string& path) {
    uint64_t hash = 1469598103934665603ULL;
    for (unsigned char c : path) {
        const unsigned char folded = static_cast<unsigned char>(std::tolower(c));
        hash ^= folded;
        hash *= 1099511628211ULL;
    }
    return hash;
}

HANDLE logQuotaMutex(const std::filesystem::path& root) {
    // Process-lifetime. Worker threads (notably LogManager's stdout capture
    // thread) can log while other translation-unit statics are being
    // destroyed. A function-static mutex/map destructor here raced with those
    // threads and faulted in _Hashtable (run 20261217_004646, PID 1016/26524).
    static std::mutex* handlesMutex = new std::mutex();
    static std::unordered_map<std::string, HANDLE>* handles =
        new std::unordered_map<std::string, HANDLE>();
    std::error_code ec;
    auto normalized = std::filesystem::absolute(root, ec).lexically_normal().string();
    if (ec) normalized = root.lexically_normal().string();
    const uint64_t hash = logPathHash(normalized);
    std::lock_guard<std::mutex> lock(*handlesMutex);
    auto found = handles->find(normalized);
    if (found != handles->end()) return found->second;
    char name[96]{};
    std::snprintf(name, sizeof(name), "Local\\MiMITA_v9_events_quota_v3_%016llx",
                  static_cast<unsigned long long>(hash));
    HANDLE handle = CreateMutexA(nullptr, FALSE, name);
    handles->emplace(std::move(normalized), handle);
    return handle;
}

HANDLE eventsFileMutex(const std::string& eventsPath) {
    // Process-lifetime for the same reason as logQuotaMutex: LogManager's
    // capture thread records runtime.thread.stopped from ThreadNameGuard as
    // it exits during process teardown.
    static std::mutex* handlesMutex = new std::mutex();
    static std::unordered_map<std::string, HANDLE>* handles =
        new std::unordered_map<std::string, HANDLE>();
    std::error_code ec;
    auto normalized = std::filesystem::absolute(eventsPath, ec).lexically_normal().string();
    if (ec) normalized = std::filesystem::path(eventsPath).lexically_normal().string();
    const uint64_t hash = logPathHash(normalized);
    std::lock_guard<std::mutex> lock(*handlesMutex);
    auto found = handles->find(normalized);
    if (found != handles->end()) return found->second;
    char name[96]{};
    std::snprintf(name, sizeof(name), "Local\\MiMITA_v9_events_run_%016llx",
                  static_cast<unsigned long long>(hash));
    HANDLE handle = CreateMutexA(nullptr, FALSE, name);
    handles->emplace(std::move(normalized), handle);
    return handle;
}

class TimedNamedMutexLock {
public:
    TimedNamedMutexLock(HANDLE handle, std::atomic<uint64_t>& waitMicros,
                        std::atomic<uint64_t>& holdMicros)
        : mHandle(handle), mWaitMicros(waitMicros), mHoldMicros(holdMicros) {}
    ~TimedNamedMutexLock() { unlock(); }

    bool lock(DWORD timeoutMs) {
        if (!mHandle) return false;
        const auto waitStart = std::chrono::steady_clock::now();
        const DWORD result = WaitForSingleObject(mHandle, timeoutMs);
        const auto acquiredAt = std::chrono::steady_clock::now();
        mWaitMicros.fetch_add(static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::microseconds>(acquiredAt - waitStart).count()),
            std::memory_order_relaxed);
        if (result != WAIT_OBJECT_0 && result != WAIT_ABANDONED) return false;
        mAcquiredAt = acquiredAt;
        mAcquired = true;
        return true;
    }

    void unlock() {
        if (!mAcquired) return;
        const auto releasedAt = std::chrono::steady_clock::now();
        mHoldMicros.fetch_add(static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::microseconds>(releasedAt - mAcquiredAt).count()),
            std::memory_order_relaxed);
        ReleaseMutex(mHandle);
        mAcquired = false;
    }

private:
    HANDLE mHandle = nullptr;
    std::atomic<uint64_t>& mWaitMicros;
    std::atomic<uint64_t>& mHoldMicros;
    std::chrono::steady_clock::time_point mAcquiredAt{};
    bool mAcquired = false;
};

SharedLogQuota& sharedLogQuota(const std::filesystem::path& root) {
    static SharedLogQuota quota;
    if (quota.state) return quota;

    std::error_code ec;
    std::string normalized = std::filesystem::absolute(root, ec).lexically_normal().string();
    if (ec) normalized = root.lexically_normal().string();
    char name[96]{};
    std::snprintf(name, sizeof(name), "Local\\MiMITA_v9_log_quota_v3_%016llx",
                  static_cast<unsigned long long>(logPathHash(normalized)));
    quota.mapping = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE,
                                       0, sizeof(SharedLogQuotaState), name);
    if (quota.mapping)
        quota.state = static_cast<SharedLogQuotaState*>(MapViewOfFile(
            quota.mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(SharedLogQuotaState)));
    return quota;
}

uint64_t directoryFileBytes(const std::filesystem::path& root) {
    std::error_code ec;
    uint64_t total = 0;
    if (!std::filesystem::exists(root, ec) || ec) return 0;
    for (std::filesystem::recursive_directory_iterator it(
             root, std::filesystem::directory_options::skip_permission_denied, ec), end;
         it != end; it.increment(ec)) {
        if (ec) { ec.clear(); continue; }
        if (!it->is_regular_file(ec) || ec) { ec.clear(); continue; }
        const uint64_t size = it->file_size(ec);
        if (!ec) total = (UINT64_MAX - total < size) ? UINT64_MAX : total + size;
        ec.clear();
    }
    return total;
}

std::filesystem::path logRootForEventsPath(const std::string& eventsPath) {
    auto runDir = std::filesystem::path(eventsPath).parent_path();
    const char* activeInstance = instanceId();
    if (activeInstance && *activeInstance &&
        _stricmp(runDir.filename().string().c_str(), activeInstance) == 0)
        runDir = runDir.parent_path();
    return runDir.parent_path();
}

bool runHasJournalSegment(const std::filesystem::path& runDir);

bool runHasBookmarkPin(const std::filesystem::path& runDir) {
    std::error_code ec;
    return std::filesystem::exists(runDir / kBookmarkPinFile, ec) && !ec;
}

// Pinned scenario runs are retained until a human removes them, so they must
// not consume the rolling journal quota. Otherwise a few pinned recordings
// permanently suppress every new active journal, including gate evidence.
uint64_t quotaCountedFileBytes(const std::filesystem::path& root) {
    std::error_code ec;
    uint64_t total = 0;
    if (!std::filesystem::exists(root, ec) || ec) return 0;
    for (std::filesystem::directory_iterator dayIt(root, ec), dayEnd;
         dayIt != dayEnd; dayIt.increment(ec)) {
        if (ec) { ec.clear(); continue; }
        if (dayIt->is_regular_file(ec) && !ec) {
            const uint64_t size = dayIt->file_size(ec);
            if (!ec) total = (UINT64_MAX - total < size) ? UINT64_MAX : total + size;
            ec.clear();
            continue;
        }
        if (!dayIt->is_directory(ec) || ec) { ec.clear(); continue; }
        for (std::filesystem::directory_iterator runIt(dayIt->path(), ec), runEnd;
             runIt != runEnd; runIt.increment(ec)) {
            if (ec) { ec.clear(); continue; }
            const bool directory = runIt->is_directory(ec) && !ec;
            ec.clear();
            if (directory && runHasBookmarkPin(runIt->path()))
                continue;
            const uint64_t size = directory ? directoryFileBytes(runIt->path()) :
                runIt->file_size(ec);
            if (!ec) total = (UINT64_MAX - total < size) ? UINT64_MAX : total + size;
            ec.clear();
        }
        ec.clear();
    }
    return total;
}

std::string runLeaseName(const std::filesystem::path& root,
                         const std::string& runId) {
    std::error_code ec;
    std::string normalized = std::filesystem::absolute(root, ec).lexically_normal().string();
    if (ec) normalized = root.lexically_normal().string();
    std::string safeRunId;
    safeRunId.reserve(runId.size());
    for (unsigned char c : runId)
        safeRunId.push_back(std::isalnum(c) || c == '_' || c == '-'
            ? static_cast<char>(c) : '_');
    char prefix[64]{};
    std::snprintf(prefix, sizeof(prefix), "Local\\MiMITA_v9_log_run_%016llx_",
                  static_cast<unsigned long long>(logPathHash(normalized)));
    return std::string(prefix) + safeRunId;
}

bool samePath(const std::filesystem::path& a, const std::filesystem::path& b) {
    std::error_code ecA, ecB;
    const auto aa = std::filesystem::absolute(a, ecA).lexically_normal().string();
    const auto bb = std::filesystem::absolute(b, ecB).lexically_normal().string();
    if (ecA || ecB) return a.lexically_normal() == b.lexically_normal();
    return _stricmp(aa.c_str(), bb.c_str()) == 0;
}

bool quotaPruneAllowed() {
    static thread_local auto lastAttempt =
        std::chrono::steady_clock::time_point::min();
    const auto now = std::chrono::steady_clock::now();
    if (lastAttempt != std::chrono::steady_clock::time_point::min() &&
        now - lastAttempt < std::chrono::seconds(5))
        return false;
    lastAttempt = now;
    return true;
}

// The hot generation may override the configured per-segment cap. The host
// samples the value at generation activation and exposes it atomically, so the
// resident write path never calls generation code and the cap survives an
// unload. 0 (or an out-of-range value) keeps config/debuglogger.json.
uint64_t effectiveSegmentLimit(uint64_t configured, uint64_t totalTreeLimit) {
    const uint64_t policy = mimita::host::logRotationSegmentBytes();
    if (policy >= mimita::host::kMinLogSegmentBytes &&
        policy <= totalTreeLimit) {
        return policy;
    }
    return configured;
}

uint64_t pruneCompletedRuns(const std::filesystem::path& root,
                            const std::filesystem::path& activeRunDir,
                            uint64_t targetBytes,
                            uint64_t reservedTotal = 0) {
    // The caller holds the shared quota mutex and supplies its reconciled
    // total. Re-scanning the whole logs tree here made every process startup
    // walk a potentially multi-gigabyte directory before logger.started.
    uint64_t total = reservedTotal;
    if (total <= targetBytes) return 0;
    uint64_t reclaimed = 0;

    std::vector<std::filesystem::path> completedLogs;
    std::error_code ec;
    for (std::filesystem::directory_iterator dayIt(root, ec), dayEnd;
         dayIt != dayEnd; dayIt.increment(ec)) {
        if (ec) { ec.clear(); continue; }
        if (!dayIt->is_directory(ec) || ec) { ec.clear(); continue; }
        for (std::filesystem::directory_iterator runIt(dayIt->path(), ec), runEnd;
             runIt != runEnd; runIt.increment(ec)) {
            if (ec) { ec.clear(); continue; }
            if (runIt->is_directory(ec) && !ec && !samePath(runIt->path(), activeRunDir) &&
                runHasJournalSegment(runIt->path()) &&
                !runHasBookmarkPin(runIt->path()) && !ec)
                completedLogs.push_back(runIt->path());
            // Legacy LogManager files sit directly in date folders. They are
            // included in the tree quota, so completed ones must be eligible
            // for pruning or one oversized text log can silence every new
            // canonical journal (including logger.started).
            else if (runIt->is_regular_file(ec) && !ec &&
                     runIt->path().extension() == ".txt")
                completedLogs.push_back(runIt->path());
            ec.clear();
        }
        ec.clear();
    }
    std::sort(completedLogs.begin(), completedLogs.end(), [](const auto& a, const auto& b) {
        std::error_code ea, eb;
        const auto ta = std::filesystem::last_write_time(a, ea);
        const auto tb = std::filesystem::last_write_time(b, eb);
        if (!ea && !eb && ta != tb) return ta < tb;
        return a.string() < b.string();
    });

    for (const auto& run : completedLogs) {
        if (total <= targetBytes) break;
        const bool directory = std::filesystem::is_directory(run, ec) && !ec;
        ec.clear();
        const uint64_t runBytes = directory ? directoryFileBytes(run) :
            std::filesystem::file_size(run, ec);
        if (ec) { ec.clear(); continue; }
        if (!runBytes) continue;

        if (directory) {
            HANDLE lease = OpenEventA(SYNCHRONIZE, FALSE,
                runLeaseName(root, run.filename().string()).c_str());
            if (lease) {
                CloseHandle(lease);
                continue;
            }
        }

        // Renaming an open run directory or legacy text log fails on Windows
        // when its writer has not granted delete sharing. Never remove an
        // active writer's file based on stale PID metadata.
        const auto parked = run.parent_path() /
            (".prune-" + run.filename().string() + "-" +
             std::to_string(GetCurrentProcessId()));
        std::error_code renameError;
        std::filesystem::rename(run, parked, renameError);
        if (renameError) continue;

        std::error_code removeError;
        std::filesystem::remove_all(parked, removeError);
        if (!removeError) {
            total = (runBytes > total) ? 0 : total - runBytes;
            reclaimed += runBytes;
        }
    }
    return reclaimed;
}

void initializeQuotaState(SharedLogQuotaState& state,
                          const std::filesystem::path& root) {
    if (InterlockedCompareExchange(&state.initialized, 0, 0) == 0) {
        state.totalBytes = quotaCountedFileBytes(root);
        MemoryBarrier();
        InterlockedExchange(&state.initialized, 1);
    }
}

void reconcileQuotaState(SharedLogQuotaState& state,
                         const std::filesystem::path& root) {
    state.totalBytes = quotaCountedFileBytes(root);
    for (auto& entry : state.files) {
        if (!entry.path[0]) continue;
        std::error_code ec;
        if (!std::filesystem::exists(entry.path, ec) || ec) {
            entry.path[0] = '\0';
            entry.bytes = 0;
        }
    }
    MemoryBarrier();
    InterlockedExchange(&state.initialized, 1);
}

SharedLogQuotaState::FileEntry* quotaFileEntry(SharedLogQuotaState& state,
                                               const std::string& path) {
    SharedLogQuotaState::FileEntry* empty = nullptr;
    for (auto& entry : state.files) {
        if (entry.path[0] && _stricmp(entry.path, path.c_str()) == 0) return &entry;
        if (!entry.path[0] && !empty) empty = &entry;
    }
    if (!empty || path.size() >= sizeof(empty->path)) return nullptr;
    std::memcpy(empty->path, path.c_str(), path.size() + 1);
    std::error_code ec;
    empty->bytes = std::filesystem::exists(path, ec) && !ec
        ? std::filesystem::file_size(path, ec) : 0;
    if (ec) empty->bytes = 0;
    return empty;
}

bool directoryHasJournalSegment(const std::filesystem::path& dir) {
    std::error_code ec;
    for (std::filesystem::directory_iterator it(dir, ec), end; it != end;
         it.increment(ec)) {
        if (ec) { ec.clear(); continue; }
        if (!it->is_regular_file(ec) || ec) { ec.clear(); continue; }
        const std::string name = it->path().filename().string();
        if (name == "events.jsonl" ||
            (name.rfind("events-", 0) == 0 && name.size() > 12 &&
             name.substr(name.size() - 6) == ".jsonl"))
            return true;
    }
    return false;
}

bool runHasJournalSegment(const std::filesystem::path& runDir) {
    if (directoryHasJournalSegment(runDir))
        return true;
    // Current isolated runs keep journals under per-instance folders such as
    // <run>/server-01/events.jsonl and <run>/client-01/events.jsonl. Check one
    // instance level so completed multi-instance runs remain eligible for
    // quota pruning instead of leaking the log tree forever.
    std::error_code ec;
    for (std::filesystem::directory_iterator it(runDir, ec), end; it != end;
         it.increment(ec)) {
        if (ec) { ec.clear(); continue; }
        if (!it->is_directory(ec) || ec) { ec.clear(); continue; }
        if (directoryHasJournalSegment(it->path()))
            return true;
    }
    return false;
}

// Shared stdio buffer for the active journal. The journal is flushed by the
// bounded tick policy (flushEvents, at most once per 100 ms) and explicitly
// before rotation/shutdown, so accepted rows are not written one syscall per
// record on the fixed-tick/render thread.
constexpr std::size_t kActiveEventsBufferBytes = 64u * 1024u;
char gActiveEventsFileBuffer[kActiveEventsBufferBytes];

void configureActiveEventsBuffering(FILE* file) {
    if (!file) return;
    std::setvbuf(file, gActiveEventsFileBuffer, _IOFBF,
                 sizeof(gActiveEventsFileBuffer));
}

// Seal the current events.jsonl as events-NNNN.jsonl and truncate the active
// file in place. Writers for this journal hold its named mutex; buffered rows
// are flushed before the rotation point so records cannot leak into a sealed
// segment.
bool rotateActiveSegment(FILE*& file, const std::string& eventsPath,
                         SharedLogQuotaState& state,
                         SharedLogQuotaState::FileEntry*& entry) {
    if (!file || eventsPath.empty()) return false;
    // The active journal is buffered; flush rows before reading its size or
    // sealing it so a rotation decision sees the complete current segment.
    std::fflush(file);
    const std::filesystem::path active(eventsPath);
    const std::filesystem::path runDir = active.parent_path();
    std::error_code ec;
    if (!std::filesystem::exists(active, ec) || ec) return false;
    const uint64_t size = std::filesystem::file_size(active, ec);
    if (ec || size == 0) return false;

    unsigned int index = state.nextSegmentIndex ? state.nextSegmentIndex : 1u;
    std::filesystem::path sealed;
    for (; index < 1000000u; ++index) {
        char name[64]{};
        std::snprintf(name, sizeof(name), "events-%04u.jsonl", index);
        sealed = runDir / name;
        if (!std::filesystem::exists(sealed, ec) || ec) break;
        ec.clear();
    }
    if (index >= 1000000u) return false;

    std::fflush(file);
    if (std::fclose(file) != 0) {
        file = std::fopen(active.string().c_str(), "ab");
        if (file) configureActiveEventsBuffering(file);
        return false;
    }
    file = nullptr;
    std::filesystem::rename(active, sealed, ec);
    if (ec) {
        file = std::fopen(active.string().c_str(), "ab");
        configureActiveEventsBuffering(file);
        return false;
    }
    file = std::fopen(active.string().c_str(), "ab");
    if (!file) {
        // Restore the active path if reopening the new segment failed.
        std::error_code restoreError;
        std::filesystem::rename(sealed, active, restoreError);
        file = std::fopen(active.string().c_str(), "ab");
        configureActiveEventsBuffering(file);
        return false;
    }
    configureActiveEventsBuffering(file);
    state.nextSegmentIndex = index + 1u;
    ++state.segmentGeneration;
    if (entry) entry->bytes = 0;
    return true;
}

bool reserveEventLine(FILE*& file, const std::string& eventsPath,
                      const std::string& logDir, uint64_t& segmentGeneration,
                      uint64_t lineBytes, uint64_t perSegmentLimit,
                      uint64_t totalTreeLimit, uint64_t& oldFileBytes,
                      bool allowPrune, DWORD lockTimeout,
                      std::atomic<uint64_t>& waitMicros,
                      std::atomic<uint64_t>& holdMicros,
                      bool traceStartup = false) {
    const auto root = logRootForEventsPath(eventsPath);
    if (traceStartup)
        std::printf("[STRUCTURED_LOG] startup append stage=quota_mutex_wait_begin\n");
    TimedNamedMutexLock quotaLock(logQuotaMutex(root), waitMicros, holdMicros);
    if (!quotaLock.lock(lockTimeout)) {
        if (traceStartup)
            std::printf("[STRUCTURED_LOG] startup append stage=quota_mutex_failed\n");
        return false;
    }
    if (traceStartup)
        std::printf("[STRUCTURED_LOG] startup append stage=quota_mutex_acquired\n");

    SharedLogQuota& quota = sharedLogQuota(root);
    const uint64_t effectiveLimit =
        effectiveSegmentLimit(perSegmentLimit, totalTreeLimit);
    if (!quota.state || lineBytes > effectiveLimit || lineBytes > totalTreeLimit)
        return false;
    initializeQuotaState(*quota.state, root);
    if (traceStartup)
        std::printf("[STRUCTURED_LOG] startup append stage=quota_state_ready\n");

    auto* entry = quotaFileEntry(*quota.state, eventsPath);
    if (segmentGeneration != quota.state->segmentGeneration) {
        segmentGeneration = quota.state->segmentGeneration;
        entry = quotaFileEntry(*quota.state, eventsPath);
        std::error_code sizeError;
        if (entry) {
            entry->bytes = std::filesystem::exists(eventsPath, sizeError) &&
                !sizeError ? std::filesystem::file_size(eventsPath, sizeError) : 0;
        }
    }
    // A segment that cannot be renamed (for example because another process
    // still has the shared journal open) must not silently stop the journal.
    // Retry rotation at most once per second; if it still fails, let the
    // segment grow past its per-segment cap so evidence is not lost. The
    // whole-tree cap still applies.
    const bool needsRotation = entry &&
        (entry->bytes > effectiveLimit ||
         lineBytes > effectiveLimit - entry->bytes);
    bool rotationFailed = false;
    if (needsRotation) {
        static auto sLastRotationAttempt = std::chrono::steady_clock::time_point{};
        const auto rotationNow = std::chrono::steady_clock::now();
        if (sLastRotationAttempt.time_since_epoch().count() == 0 ||
            rotationNow - sLastRotationAttempt >= std::chrono::seconds(1)) {
            sLastRotationAttempt = rotationNow;
            if (!rotateActiveSegment(file, eventsPath, *quota.state, entry)) {
                rotationFailed = true;
                static bool sRotationFailureWarned = false;
                if (!sRotationFailureWarned) {
                    sRotationFailureWarned = true;
                    std::fprintf(stderr,
                        "[STRUCTURED_LOG] segment rotation failed for %s; "
                        "continuing past the segment cap to avoid losing evidence\n",
                        eventsPath.c_str());
                }
            } else {
                segmentGeneration = quota.state->segmentGeneration;
            }
        } else {
            // Rotation was attempted recently and failed; keep writing.
            rotationFailed = true;
        }
    }

    const auto fits = [&]() {
        const bool segmentOk = entry && (rotationFailed ||
            (entry->bytes <= effectiveLimit &&
             lineBytes <= effectiveLimit - entry->bytes));
        return segmentOk &&
            quota.state->totalBytes <= totalTreeLimit &&
            lineBytes <= totalTreeLimit - quota.state->totalBytes;
    };
    if (!fits() && allowPrune && quotaPruneAllowed()) {
        reconcileQuotaState(*quota.state, root);
        const uint64_t target = totalTreeLimit - lineBytes;
        const uint64_t reclaimed = pruneCompletedRuns(
            root, std::filesystem::path(logDir), target, quota.state->totalBytes);
        quota.state->totalBytes = reclaimed > quota.state->totalBytes
            ? 0 : quota.state->totalBytes - reclaimed;
        entry = quotaFileEntry(*quota.state, eventsPath);
    }
    if (!fits()) return false;

    // Reserve both limits under the quota lock. The per-journal mutex remains
    // held by the caller through append, preserving cross-process record order.
    oldFileBytes = entry->bytes;
    entry->bytes += lineBytes;
    quota.state->totalBytes += lineBytes;
    if (traceStartup)
        std::printf("[STRUCTURED_LOG] startup append stage=quota_reserved\n");
    return true;
}

void rollbackEventReservation(const std::string& eventsPath, uint64_t lineBytes,
                              std::atomic<uint64_t>& waitMicros,
                              std::atomic<uint64_t>& holdMicros) {
    const auto root = logRootForEventsPath(eventsPath);
    TimedNamedMutexLock quotaLock(logQuotaMutex(root), waitMicros, holdMicros);
    if (!quotaLock.lock(INFINITE)) return;
    SharedLogQuota& quota = sharedLogQuota(root);
    if (!quota.state) return;
    auto* entry = quotaFileEntry(*quota.state, eventsPath);
    if (entry) entry->bytes = lineBytes > entry->bytes ? 0 : entry->bytes - lineBytes;
    quota.state->totalBytes = lineBytes > quota.state->totalBytes
        ? 0 : quota.state->totalBytes - lineBytes;
}
}

// ── Singleton ───────────────────────────────────────────────

StructuredLogger& StructuredLogger::instance() {
    static StructuredLogger s;
    return s;
}

StructuredLogger::~StructuredLogger() {
    if (mInitialized) shutdown();
}

// ── Host log queue ──────────────────────────────────────────
// Game-DLL log calls arrive through hostLogEvent with pre-serialized fields
// JSON. The hot fixed-tick/render thread must only enqueue the job; parsing the
// fields, building the final envelope, quota reservation, and journal writes
// run on this resident worker. Explicit flushes drain the queue first, while
// the per-tick file flush (gInsideLoggerTick) stays nonblocking.
namespace {
constexpr std::size_t kHostLogQueueCapacity = 16384;
constexpr std::size_t kHostLogWorkerBatch = 128;

struct HostLogJob
{
    std::int32_t category = 0;
    std::int32_t level = 0;
    std::uint32_t tick = 0;
    std::int32_t sourceLine = 0;
    std::string eventName;
    std::string correlationId;
    std::string reason;
    std::string fieldsJson;
    std::string sourceFile;
    std::string functionName;
};

std::mutex gHostLogQueueMutex;
std::condition_variable gHostLogQueueCv;
std::deque<HostLogJob> gHostLogQueue;
std::thread gHostLogWorker;
bool gHostLogWorkerRunning = false;
bool gHostLogWorkerBusy = false;
bool gHostLogStopping = false;
std::atomic<std::uint64_t> gHostLogQueueDropped{0};
thread_local bool gInsideLoggerTick = false;

void hostLogWorkerMain()
{
    for (;;)
    {
        std::deque<HostLogJob> batch;
        {
            std::unique_lock<std::mutex> lock(gHostLogQueueMutex);
            gHostLogQueueCv.wait(lock, [] {
                return gHostLogStopping || !gHostLogQueue.empty();
            });
            if (gHostLogQueue.empty())
            {
                if (gHostLogStopping) break;
                continue;
            }
            gHostLogWorkerBusy = true;
            while (!gHostLogQueue.empty() && batch.size() < kHostLogWorkerBatch)
            {
                batch.push_back(std::move(gHostLogQueue.front()));
                gHostLogQueue.pop_front();
            }
        }
        for (HostLogJob& job : batch)
        {
            nlohmann::json fields = nlohmann::json::object();
            if (!job.fieldsJson.empty() && job.fieldsJson != "{}")
            {
                try
                {
                    fields = nlohmann::json::parse(job.fieldsJson);
                }
                catch (...)
                {
                    fields = nlohmann::json{{"raw", job.fieldsJson}};
                }
            }
            StructuredLogger::instance().writeEvent(
                static_cast<StructuredCategory>(job.category),
                static_cast<StructuredLevel>(job.level),
                job.eventName, job.correlationId, job.reason, job.tick, fields,
                job.sourceFile.empty() ? nullptr : job.sourceFile.c_str(),
                job.sourceLine,
                job.functionName.empty() ? nullptr : job.functionName.c_str());
        }
        {
            std::lock_guard<std::mutex> lock(gHostLogQueueMutex);
            gHostLogWorkerBusy = false;
        }
        gHostLogQueueCv.notify_all();
    }
    {
        std::lock_guard<std::mutex> lock(gHostLogQueueMutex);
        gHostLogWorkerBusy = false;
    }
    gHostLogQueueCv.notify_all();
}

bool ensureHostLogWorker()
{
    if (gHostLogWorkerRunning) return true;
    try
    {
        gHostLogStopping = false;
        gHostLogWorker = std::thread(hostLogWorkerMain);
        gHostLogWorkerRunning = true;
        return true;
    }
    catch (...)
    {
        gHostLogWorkerRunning = false;
        return false;
    }
}

void flushQueuedHostLogFiles()
{
    std::unique_lock<std::mutex> lock(gHostLogQueueMutex);
    if (!gHostLogWorkerRunning) return;
    gHostLogQueueCv.wait(lock, [] {
        return gHostLogQueue.empty() && !gHostLogWorkerBusy;
    });
}

void stopAndDrainHostLogWorker()
{
    {
        std::lock_guard<std::mutex> lock(gHostLogQueueMutex);
        if (!gHostLogWorkerRunning) return;
        gHostLogStopping = true;
    }
    gHostLogQueueCv.notify_all();
    if (gHostLogWorker.joinable()) gHostLogWorker.join();
    {
        std::lock_guard<std::mutex> lock(gHostLogQueueMutex);
        gHostLogWorkerRunning = false;
        gHostLogWorkerBusy = false;
        gHostLogStopping = false;
        gHostLogQueue.clear();
    }
}
} // namespace

void enqueueHostLogEventJson(std::int32_t category, std::int32_t level,
                             const char* eventName,
                             const char* correlationId,
                             const char* reason, std::uint32_t tick,
                             const char* fieldsJson,
                             const char* sourceFile,
                             std::int32_t sourceLine,
                             const char* functionName)
{
    auto& logger = StructuredLogger::instance();
    const auto cat = static_cast<StructuredCategory>(category);
    const auto lvl = static_cast<StructuredLevel>(level);
    if (!logger.shouldLog(cat, lvl)) return;

    HostLogJob job;
    job.category = category;
    job.level = level;
    job.tick = tick;
    job.sourceLine = sourceLine;
    job.eventName = eventName ? eventName : "";
    job.correlationId = correlationId ? correlationId : "";
    job.reason = reason ? reason : "";
    job.fieldsJson = (fieldsJson && *fieldsJson) ? fieldsJson : "{}";
    job.sourceFile = sourceFile ? sourceFile : "";
    job.functionName = functionName ? functionName : "";

    bool overflow = false;
    {
        std::lock_guard<std::mutex> lock(gHostLogQueueMutex);
        if (!ensureHostLogWorker() ||
            gHostLogQueue.size() >= kHostLogQueueCapacity)
        {
            overflow = true;
        }
        else
        {
            gHostLogQueue.push_back(std::move(job));
        }
    }
    if (overflow)
    {
        // Queue full or worker creation failed: keep the record rather than
        // dropping an authoritative diagnostic; this is the rare slow path.
        gHostLogQueueDropped.fetch_add(1, std::memory_order_relaxed);
        nlohmann::json fields = nlohmann::json::object();
        if (fieldsJson && *fieldsJson)
        {
            try { fields = nlohmann::json::parse(fieldsJson); }
            catch (...) { fields = nlohmann::json{{"raw", fieldsJson}}; }
        }
        logger.writeEvent(cat, lvl, eventName ? eventName : "",
                          correlationId ? correlationId : "",
                          reason ? reason : "", tick, fields,
                          sourceFile, sourceLine, functionName);
        return;
    }
    gHostLogQueueCv.notify_one();
}

// ── Helpers ─────────────────────────────────────────────────

std::string StructuredLogger::timestamp() const {
    auto now = std::chrono::system_clock::now();
    auto t = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()) % 1000;
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%H:%M:%S", &local);
    std::string result = buf;
    result += "." + std::to_string(ms.count());
    return result;
}

std::string StructuredLogger::runTimestamp() const {
    auto now = std::chrono::system_clock::now();
    auto t = std::chrono::system_clock::to_time_t(now);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif
    char buf[16];
    std::strftime(buf, sizeof(buf), "%H%M%S", &local);
    return buf;
}

std::string StructuredLogger::categoryName(StructuredCategory cat) const {
    switch (cat) {
        case StructuredCategory::General:         return "GENERAL";
        case StructuredCategory::Glb:             return "GLB";
        case StructuredCategory::Replay:          return "REPLAY";
        case StructuredCategory::Camera:          return "CAMERA";
        case StructuredCategory::Audio:           return "AUDIO";
        case StructuredCategory::Physics:         return "PHYSICS";
        case StructuredCategory::Performance:     return "PERFORMANCE";
        case StructuredCategory::Collision:       return "COLLISION";
        case StructuredCategory::NpcCombat:       return "NPC_COMBAT";
        case StructuredCategory::NpcMovement:     return "NPC_MOVEMENT";
        case StructuredCategory::Ragdoll:         return "RAGDOLL";
        case StructuredCategory::Weapons:         return "WEAPONS";
        case StructuredCategory::Animation:       return "ANIMATION";
        case StructuredCategory::Gui:             return "GUI";
        case StructuredCategory::Avatar:          return "AVATAR";
        case StructuredCategory::Network:         return "NETWORK";
        case StructuredCategory::World:           return "WORLD";
        case StructuredCategory::Duel:            return "DUEL";
        case StructuredCategory::Auth:            return "AUTH";
        case StructuredCategory::Chat:            return "CHAT";
        case StructuredCategory::Vip:             return "VIP";
        case StructuredCategory::Rendering:       return "RENDERING";
        case StructuredCategory::GlbModels:       return "GLB_MODELS";
        case StructuredCategory::Executable:      return "EXECUTABLE";
        case StructuredCategory::GrenadeLauncher: return "GRENADE_LAUNCHER";
        case StructuredCategory::Healthbar:        return "HEALTHBAR";
        case StructuredCategory::Skybox:           return "SKYBOX";
        case StructuredCategory::ChatLayout:      return "CHAT_LAYOUT";
        case StructuredCategory::Count:           return "COUNT";
    }
    return "UNKNOWN";
}

std::string StructuredLogger::categoryDirName(StructuredCategory cat) const {
    switch (cat) {
        case StructuredCategory::General:         return "General";
        case StructuredCategory::Glb:             return "GLB";
        case StructuredCategory::Replay:          return "Replay";
        case StructuredCategory::Camera:          return "Camera";
        case StructuredCategory::Audio:           return "Audio";
        case StructuredCategory::Physics:         return "Physics";
        case StructuredCategory::Performance:     return "Performance";
        case StructuredCategory::Collision:       return "Collisions";
        case StructuredCategory::NpcCombat:       return "NPCCombat";
        case StructuredCategory::NpcMovement:     return "NPCMovement";
        case StructuredCategory::Ragdoll:         return "Ragdoll";
        case StructuredCategory::Weapons:         return "Weapons";
        case StructuredCategory::Animation:       return "Animation";
        case StructuredCategory::Gui:             return "GUI";
        case StructuredCategory::Avatar:          return "Avatar";
        case StructuredCategory::Network:         return "Network";
        case StructuredCategory::World:           return "World";
        case StructuredCategory::Duel:            return "Duel";
        case StructuredCategory::Auth:            return "Auth";
        case StructuredCategory::Chat:            return "Chat";
        case StructuredCategory::Vip:             return "Vip";
        case StructuredCategory::Rendering:       return "Rendering";
        case StructuredCategory::GlbModels:       return "GLBModels";
        case StructuredCategory::Executable:      return "Executable";
        case StructuredCategory::GrenadeLauncher: return "GrenadeLauncher";
        case StructuredCategory::Healthbar:        return "Healthbar";
        case StructuredCategory::Skybox:           return "Skybox";
        case StructuredCategory::ChatLayout:       return "ChatLayout";
        case StructuredCategory::Count:            return "Count";
    }
    return "Unknown";
}

StructuredLevel StructuredLogger::levelFromString(const std::string& s) const {
    if (s == "off")       return StructuredLevel::Off;
    if (s == "errors")    return StructuredLevel::Errors;
    if (s == "important") return StructuredLevel::Important;
    if (s == "verbose")   return StructuredLevel::Verbose;
    if (s == "trace")     return StructuredLevel::Trace;
    return StructuredLevel::Off;
}

std::string StructuredLogger::levelToString(StructuredLevel lvl) const {
    switch (lvl) {
        case StructuredLevel::Off:       return "OFF";
        case StructuredLevel::Errors:    return "ERRORS";
        case StructuredLevel::Important: return "IMPORTANT";
        case StructuredLevel::Verbose:   return "VERBOSE";
        case StructuredLevel::Trace:     return "TRACE";
    }
    return "OFF";
}

// ── Config loading ──────────────────────────────────────────

static StructuredLogConfig::CategoryConfig parseCategoryConfig(
    const nlohmann::json& j, StructuredLevel defaultLevel)
{
    StructuredLogConfig::CategoryConfig cfg;
    cfg.level = defaultLevel;
    cfg.fileOutput = true;
    if (j.contains("level")) {
        std::string lvl = j["level"].get<std::string>();
        if (lvl == "off")       cfg.level = StructuredLevel::Off;
        else if (lvl == "errors")    cfg.level = StructuredLevel::Errors;
        else if (lvl == "important") cfg.level = StructuredLevel::Important;
        else if (lvl == "verbose")   cfg.level = StructuredLevel::Verbose;
        else if (lvl == "trace")     cfg.level = StructuredLevel::Trace;
    }
    if (j.contains("file_output"))
        cfg.fileOutput = j["file_output"].get<bool>();
    if (j.contains("throttle"))
        cfg.throttleSeconds = j["throttle"].get<float>();
    return cfg;
}

void StructuredLogger::loadConfig() {
    const std::string configPath = "config/debuglogger.json";
    std::ifstream f(configPath);
    if (!f.is_open()) {
        std::fprintf(stderr, "[STRUCTURED_LOG] Config not found: %s\n",
                     configPath.c_str());
        return;
    }

    try {
        nlohmann::json j;
        f >> j;

        StructuredLogConfig cfg;

        if (j.contains("enabled"))          cfg.enabled = j["enabled"].get<bool>();
        if (j.contains("hot_reload"))       cfg.hotReload = j["hot_reload"].get<bool>();
        if (j.contains("console_output"))   cfg.consoleOutput = j["console_output"].get<bool>();
        if (j.contains("summary_file"))     cfg.summaryFile = j["summary_file"].get<bool>();
        if (j.contains("default_level"))
            cfg.defaultLevel = levelFromString(j["default_level"].get<std::string>());

        if (j.contains("categories")) {
            auto& cats = j["categories"];
            if (cats.contains("general"))
                cfg.general = parseCategoryConfig(cats["general"], cfg.defaultLevel);
            if (cats.contains("glb"))
                cfg.glb = parseCategoryConfig(cats["glb"], cfg.defaultLevel);
            if (cats.contains("replay"))
                cfg.replay = parseCategoryConfig(cats["replay"], cfg.defaultLevel);
            if (cats.contains("camera"))
                cfg.camera = parseCategoryConfig(cats["camera"], cfg.defaultLevel);
            if (cats.contains("audio"))
                cfg.audio = parseCategoryConfig(cats["audio"], cfg.defaultLevel);
            if (cats.contains("physics"))
                cfg.physics = parseCategoryConfig(cats["physics"], cfg.defaultLevel);
            if (cats.contains("performance"))
                cfg.performance = parseCategoryConfig(cats["performance"], cfg.defaultLevel);
            if (cats.contains("collision"))
                cfg.collision = parseCategoryConfig(cats["collision"], cfg.defaultLevel);
            if (cats.contains("npc_combat"))
                cfg.npcCombat = parseCategoryConfig(cats["npc_combat"], cfg.defaultLevel);
            if (cats.contains("npc_movement"))
                cfg.npcMovement = parseCategoryConfig(cats["npc_movement"], cfg.defaultLevel);
            if (cats.contains("ragdoll"))
                cfg.ragdoll = parseCategoryConfig(cats["ragdoll"], cfg.defaultLevel);
            if (cats.contains("weapons"))
                cfg.weapons = parseCategoryConfig(cats["weapons"], cfg.defaultLevel);
            if (cats.contains("animation"))
                cfg.animation = parseCategoryConfig(cats["animation"], cfg.defaultLevel);
            if (cats.contains("gui"))
                cfg.gui = parseCategoryConfig(cats["gui"], cfg.defaultLevel);
            if (cats.contains("avatar"))
                cfg.avatar = parseCategoryConfig(cats["avatar"], cfg.defaultLevel);
            if (cats.contains("network"))
                cfg.network = parseCategoryConfig(cats["network"], cfg.defaultLevel);
            if (cats.contains("world"))
                cfg.world = parseCategoryConfig(cats["world"], cfg.defaultLevel);
            if (cats.contains("duel"))
                cfg.duel = parseCategoryConfig(cats["duel"], cfg.defaultLevel);
            if (cats.contains("auth"))
                cfg.auth = parseCategoryConfig(cats["auth"], cfg.defaultLevel);
            if (cats.contains("chat"))
                cfg.chat = parseCategoryConfig(cats["chat"], cfg.defaultLevel);
            if (cats.contains("vip"))
                cfg.vip = parseCategoryConfig(cats["vip"], cfg.defaultLevel);
            if (cats.contains("rendering"))
                cfg.rendering = parseCategoryConfig(cats["rendering"], cfg.defaultLevel);
            if (cats.contains("glb_models"))
                cfg.glbModels = parseCategoryConfig(cats["glb_models"], cfg.defaultLevel);
            if (cats.contains("executable"))
                cfg.executable = parseCategoryConfig(cats["executable"], cfg.defaultLevel);
            if (cats.contains("grenade_launcher"))
                cfg.grenadeLauncher = parseCategoryConfig(cats["grenade_launcher"], cfg.defaultLevel);
            if (cats.contains("healthbar"))
                cfg.healthbar = parseCategoryConfig(cats["healthbar"], cfg.defaultLevel);
            if (cats.contains("skybox"))
                cfg.skybox = parseCategoryConfig(cats["skybox"], cfg.defaultLevel);
            if (cats.contains("chat_layout"))
                cfg.chatLayout = parseCategoryConfig(cats["chat_layout"], cfg.defaultLevel);
            if (cats.contains("ragdoll"))
                cfg.ragdoll = parseCategoryConfig(cats["ragdoll"], cfg.defaultLevel);
        }

        if (j.contains("sampling")) {
            auto& s = j["sampling"];
            if (s.contains("default_every_n_frames"))
                cfg.sampling.defaultEveryNFrames = s["default_every_n_frames"].get<int>();
            if (s.contains("log_on_change"))
                cfg.sampling.logOnChange = s["log_on_change"].get<bool>();
            if (s.contains("minimum_numeric_change"))
                cfg.sampling.minimumNumericChange = s["minimum_numeric_change"].get<float>();
        }

        if (j.contains("throttling")) {
            auto& t = j["throttling"];
            if (t.contains("enabled"))
                cfg.throttling.enabled = t["enabled"].get<bool>();
            if (t.contains("default_max_messages_per_second"))
                cfg.throttling.defaultMaxMessagesPerSecond = t["default_max_messages_per_second"].get<int>();
            if (t.contains("duplicate_message_window_ms"))
                cfg.throttling.duplicateMessageWindowMs = t["duplicate_message_window_ms"].get<int>();
        }

        if (j.contains("replay_validation")) {
            auto& r = j["replay_validation"];
            if (r.contains("camera_position_tolerance"))
                cfg.replayValidation.cameraPositionTolerance = r["camera_position_tolerance"].get<float>();
            if (r.contains("camera_rotation_degrees_tolerance"))
                cfg.replayValidation.cameraRotationDegreesTolerance = r["camera_rotation_degrees_tolerance"].get<float>();
            if (r.contains("fov_degrees_tolerance"))
                cfg.replayValidation.fovDegreesTolerance = r["fov_degrees_tolerance"].get<float>();
            if (r.contains("quaternion_magnitude_tolerance"))
                cfg.replayValidation.quaternionMagnitudeTolerance = r["quaternion_magnitude_tolerance"].get<float>();
            if (r.contains("audio_video_sync_tolerance_ms"))
                cfg.replayValidation.audioVideoSyncToleranceMs = r["audio_video_sync_tolerance_ms"].get<float>();
        }

        if (j.contains("storage_limits")) {
            const auto& limits = j["storage_limits"];
            if (!limits.is_object())
                throw std::runtime_error("storage_limits must be an object");
            auto readLimit = [&](const char* key, uint64_t fallback) {
                if (!limits.contains(key))
                    return fallback;
                const auto& value = limits[key];
                if (!value.is_number_integer())
                    throw std::runtime_error(std::string("storage_limits.") + key +
                                             " must be an integer byte count");
                const long long parsed = value.get<long long>();
                if (parsed < static_cast<long long>(kMinimumLogLimitBytes))
                    throw std::runtime_error(std::string("storage_limits.") + key +
                                             " is below the minimum");
                return static_cast<uint64_t>(parsed);
            };
            cfg.storageLimits.perSegmentBytes =
                readLimit("per_segment_bytes", kDefaultMaxLogFileBytes);
            cfg.storageLimits.totalLogTreeBytes =
                readLimit("total_log_tree_bytes", kDefaultMaxLogTreeBytes);
            if (cfg.storageLimits.perSegmentBytes >
                cfg.storageLimits.totalLogTreeBytes)
                throw std::runtime_error(
                    "storage_limits.per_segment_bytes must not exceed total_log_tree_bytes");
        }

        if (j.contains("telemetry")) {
            const auto& tel = j["telemetry"];
            if (!tel.is_object())
                throw std::runtime_error("telemetry must be an object");
            auto readInt = [&](const char* key, int fallback, int lo, int hi) {
                if (!tel.contains(key))
                    return fallback;
                const auto& value = tel[key];
                if (!value.is_number_integer())
                    throw std::runtime_error(std::string("telemetry.") + key +
                                             " must be an integer");
                const int parsed = value.get<int>();
                if (parsed < lo || parsed > hi)
                    throw std::runtime_error(std::string("telemetry.") + key +
                                             " is out of range");
                return parsed;
            };
            auto readNumber = [&](const char* key, double fallback,
                                  double lo, double hi) {
                if (!tel.contains(key))
                    return fallback;
                const auto& value = tel[key];
                if (!value.is_number())
                    throw std::runtime_error(std::string("telemetry.") + key +
                                             " must be a number");
                const double parsed = value.get<double>();
                if (!(parsed >= lo) || parsed > hi)
                    throw std::runtime_error(std::string("telemetry.") + key +
                                             " is out of range");
                return parsed;
            };
            MimitaTelemetry::NpcTelemetryConfig parsed = gNpcTelemetryConfig;
            parsed.npcWindowHz =
                readInt("npc_window_hz", parsed.npcWindowHz, 1, 10);
            parsed.ringSeconds =
                readInt("npc_ring_seconds", parsed.ringSeconds, 5, 300);
            parsed.deepSliceSeconds = readInt(
                "npc_deep_slice_seconds", parsed.deepSliceSeconds, 1, 120);
            parsed.reversalWindowS = readInt(
                "npc_reversal_window_s", parsed.reversalWindowS, 2, 60);
            parsed.reversalNetM = readNumber(
                "npc_reversal_net_m", parsed.reversalNetM, 0.0, 100.0);
            parsed.stuckProgressM = readNumber(
                "npc_stuck_progress_m", parsed.stuckProgressM, 0.0, 100.0);
            // The journal budget is launch-time policy like the storage
            // limits; hot reload must not move the active budget.
            if (!mInitialized) {
                parsed.journalMbPerMinute = readNumber(
                    "npc_journal_mb_per_minute",
                    parsed.journalMbPerMinute, 0.0, 10000.0);
            }
            gNpcTelemetryConfig = parsed;
        }

        // Limits are launch-time policy. Hot reload may change categories but
        // must not silently change the active journal ceiling. The NPC journal
        // budget (R-NPC-TELEMETRY-01) is the same class of run policy; the
        // window/ring rates remain hot-reloadable.
        if (mInitialized) {
            cfg.storageLimits = mConfig.storageLimits;
        }
        bool vehicleTraceEnabled = false;
        if (j.contains("categories") && j["categories"].is_object() &&
            j["categories"].contains("vehicle_physics")) {
            const auto vehicleConfig = parseCategoryConfig(
                j["categories"]["vehicle_physics"], cfg.defaultLevel);
            vehicleTraceEnabled = cfg.enabled &&
                vehicleConfig.level == StructuredLevel::Trace;
            if (vehicleTraceEnabled)
                cfg.physics.level = StructuredLevel::Trace;
        }
        // Store the resolved category override too; the vehicle systems query
        // the physics level through shouldLog after this config is loaded.
        mConfig = cfg;
        gVehiclePhysicsTraceEnabled.store(vehicleTraceEnabled,
                                          std::memory_order_relaxed);
        mConfigReloadErrors = 0;
    }
    catch (const std::exception& e) {
        mConfigReloadErrors++;
        std::fprintf(stderr,
            "[STRUCTURED_LOG] Config parse error: %s (file: %s, errors=%d)\n",
            e.what(), configPath.c_str(), mConfigReloadErrors);
    }
}

// ── Log directory ───────────────────────────────────────────

void StructuredLogger::createLogDir() {
    auto now = std::chrono::system_clock::now();
    auto t = std::chrono::system_clock::to_time_t(now);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif
    char dateBuf[16]{};
    char runBuf[32]{};
    // Keep the v9 log root in the repository working directory. Timestamped
    // .dev/builds executables must not create a second log universe beside
    // themselves. The date folder matches the existing v9 logs layout.
    std::strftime(dateBuf, sizeof(dateBuf), "%m-%d-%Y", &local);
    std::strftime(runBuf, sizeof(runBuf), "%Y%m%d_%H%M%S", &local);

    const char* sharedPath = std::getenv("MIMITA_EVENTS_FILE");
    std::error_code ec;

    if (sharedPath && *sharedPath) {
        // One launcher-created path shared by the client and every server it
        // spawns. Derive the run id and log dir from the path itself so both
        // processes report the same run_id instead of generating their own
        // timestamps. The client created this path and exported it; the child
        // server inherited it and must not create a second one.
        const std::filesystem::path events(sharedPath);
        mEventsPath = events.string();
        mLogDir = events.parent_path().string();
        // Per-executable journals live in <run>/<instance>/. Prefer the
        // launcher's explicit run id so records carry the run, not the
        // instance folder name.
        const char* explicitRun = std::getenv("MIMITA_RUN_ID");
        mRunId = explicitRun && *explicitRun
            ? explicitRun : events.parent_path().filename().string();
        if (mRunId.empty()) mRunId = runBuf;
        // Client journals are single-writer. If another live client already
        // owns this path, use a PID-qualified sibling rather than interleaving
        // two processes' events (which corrupts crash and responsiveness proof).
        if (std::strcmp(processRole(), "client") == 0) {
            const std::string lockPath = mEventsPath + ".writer.lock";
            gJournalWriterLock = CreateFileA(
                lockPath.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (gJournalWriterLock == INVALID_HANDLE_VALUE) {
                const DWORD err = GetLastError();
                const std::filesystem::path alt =
                    events.parent_path() /
                    ("events-pid" + std::to_string((unsigned long)GetCurrentProcessId()) + ".jsonl");
                printf("[STRUCTURED LOG] WARNING: journal %s already has a live client writer (err=%lu); redirecting to %s\n",
                       mEventsPath.c_str(), (unsigned long)err, alt.string().c_str());
                mEventsPath = alt.string();
            }
        }
        std::filesystem::create_directories(mLogDir, ec);
        if (ec)
            printf("[STRUCTURED LOG] WARNING: could not create shared log dir at %s (error=%d)\n",
                   mLogDir.c_str(), ec.value());
    } else {
        // Single-player / standalone: this process creates the run directory.
        mRunId = runBuf;
        mLogDir = "logs/" + std::string(dateBuf) + "/" + mRunId;
        std::filesystem::create_directories(mLogDir, ec);
        if (ec)
            printf("[STRUCTURED LOG] WARNING: could not create log dir at %s (error=%d)\n",
                   mLogDir.c_str(), ec.value());
        mEventsPath = mLogDir + "/events.jsonl";

        // Export the exact path so any child process (the dedicated server the
        // GUI launches, which inherits the parent environment) appends to this
        // same file rather than generating its own timestamped path.
        const std::filesystem::path absolute =
            std::filesystem::absolute(mEventsPath, ec);
        if (!ec) {
            if (!SetEnvironmentVariableA("MIMITA_EVENTS_FILE", absolute.string().c_str()))
                printf("[STRUCTURED LOG] WARNING: could not export MIMITA_EVENTS_FILE (%lu)\n",
                       (unsigned long)GetLastError());
        }
    }
    printf("[STRUCTURED LOG] events path: %s (run_id=%s pid=%lu)\n",
           mEventsPath.c_str(), mRunId.c_str(), (unsigned long)GetCurrentProcessId());
}

StructuredLogger::IoStats StructuredLogger::ioStats(bool reset)
{
    IoStats out;
    if (reset) {
        out.eventsWritten = mEventsWritten.exchange(0, std::memory_order_relaxed);
        out.bytesWritten = mBytesWritten.exchange(0, std::memory_order_relaxed);
        out.flushCount = mFlushCount.exchange(0, std::memory_order_relaxed);
        out.flushMicroseconds = mFlushMicroseconds.exchange(0, std::memory_order_relaxed);
        out.mutexWaitMicroseconds = mMutexWaitMicroseconds.exchange(0, std::memory_order_relaxed);
        out.mutexHoldMicroseconds = mMutexHoldMicroseconds.exchange(0, std::memory_order_relaxed);
    } else {
        out.eventsWritten = mEventsWritten.load(std::memory_order_relaxed);
        out.bytesWritten = mBytesWritten.load(std::memory_order_relaxed);
        out.flushCount = mFlushCount.load(std::memory_order_relaxed);
        out.flushMicroseconds = mFlushMicroseconds.load(std::memory_order_relaxed);
        out.mutexWaitMicroseconds = mMutexWaitMicroseconds.load(std::memory_order_relaxed);
        out.mutexHoldMicroseconds = mMutexHoldMicroseconds.load(std::memory_order_relaxed);
    }
    return out;
}

// ── Category file ───────────────────────────────────────────

void StructuredLogger::openCategoryFile(StructuredCategory cat) {
    int idx = (int)cat;
    if (idx < 0 || idx >= (int)StructuredCategory::Count) return;
    if (mCategoryFiles[idx]) return;

    auto& catCfg = [&]() -> const StructuredLogConfig::CategoryConfig& {
        switch (cat) {
            case StructuredCategory::General:         return mConfig.general;
            case StructuredCategory::Glb:             return mConfig.glb;
            case StructuredCategory::Replay:      return mConfig.replay;
            case StructuredCategory::Camera:      return mConfig.camera;
            case StructuredCategory::Audio:       return mConfig.audio;
            case StructuredCategory::Physics:     return mConfig.physics;
            case StructuredCategory::Performance: return mConfig.performance;
            case StructuredCategory::Collision:   return mConfig.collision;
            case StructuredCategory::NpcCombat:   return mConfig.npcCombat;
            case StructuredCategory::NpcMovement: return mConfig.npcMovement;
            case StructuredCategory::Ragdoll:     return mConfig.ragdoll;
            case StructuredCategory::Weapons:     return mConfig.weapons;
            case StructuredCategory::Animation:   return mConfig.animation;
            case StructuredCategory::Gui:         return mConfig.gui;
            case StructuredCategory::Avatar:      return mConfig.avatar;
            case StructuredCategory::Network:     return mConfig.network;
            case StructuredCategory::World:       return mConfig.world;
            case StructuredCategory::Duel:        return mConfig.duel;
            case StructuredCategory::Auth:        return mConfig.auth;
            case StructuredCategory::Chat:        return mConfig.chat;
            case StructuredCategory::Vip:         return mConfig.vip;
            case StructuredCategory::Rendering:   return mConfig.rendering;
            case StructuredCategory::GlbModels:   return mConfig.glbModels;
        case StructuredCategory::Executable:      return mConfig.executable;
            case StructuredCategory::GrenadeLauncher: return mConfig.grenadeLauncher;
            case StructuredCategory::Healthbar: return mConfig.healthbar;
            case StructuredCategory::Skybox: return mConfig.skybox;
        case StructuredCategory::ChatLayout: return mConfig.chatLayout;
    }
        return mConfig.replay;
    }();

    if (!catCfg.fileOutput) return;

    std::string fileName;
    if (cat == StructuredCategory::GrenadeLauncher)
    {
        // Process-specific filename: grenade-{role}-{MMDDYYYY}-{HHMMSS}-{PID}.txt
        bool isServer = false;
        // Heuristic: if we are running a server (listen or dedicated), call it server
        // Otherwise it's a client.  Simple check: look for --server or listen-server state.
        {
            // Server detection is best-effort; fallback to "client"
            static int check = 0;
            if (check == 0) {
                const char* cmd = GetCommandLineA();
                isServer = (cmd && (strstr(cmd, "--server") || strstr(cmd, "-server")));
                check = 1;
            }
        }
        char fname[256];
        DWORD pid = GetCurrentProcessId();
        std::string datePart = mRunId; // reuse the seconds part; need date too
        // Build MMDDYYYY from our date dir name (MM-DD-YYYY)
        std::string dateDir = mLogDir;
        size_t lastSlash = dateDir.rfind('/');
        if (lastSlash != std::string::npos) dateDir = dateDir.substr(lastSlash + 1);
        std::string dateCompact;
        for (char c : dateDir) if (c != '-') dateCompact += c;
        snprintf(fname, sizeof(fname), "grenade-%s-%s-%s-%lu.txt",
                 isServer ? "server" : "client",
                 dateCompact.c_str(), mRunId.c_str(), (unsigned long)pid);
        fileName = fname;
    }
    else
    {
        fileName = categoryDirName(cat) + "_log_" + mRunId + ".txt";
    }
    std::string filePath = mLogDir + "/" + fileName;

    FILE* f = fopen(filePath.c_str(), "w");
    if (f) {
        mCategoryFiles[idx] = f;
        // Write file header
        fprintf(f, "==================================================\n");
        fprintf(f, " %s LOG\n", categoryName(cat).c_str());
        fprintf(f, " Start: %s\n", timestamp().c_str());
        fprintf(f, " Run ID: %s\n", mRunId.c_str());
        fprintf(f, "==================================================\n\n");
        fflush(f);
        if (cat == ::StructuredCategory::GrenadeLauncher) {
            // Detect role: heuristic based on command line
            bool isServer = false;
            const char* cmd = GetCommandLineA();
            isServer = (cmd && (strstr(cmd, "--server") || strstr(cmd, "-server")));
            printf("[GRENADE_LOG_PATH] role=%s path=\"%s\"\n",
                   isServer ? "server" : "client", filePath.c_str());
        }
    }
}

// ── Startup metadata ────────────────────────────────────────

void StructuredLogger::writeStartupMetadata() {
    // Write to executable log if enabled
    if (mCategoryFiles[(int)StructuredCategory::Executable]) {
        FILE* f = mCategoryFiles[(int)StructuredCategory::Executable];
        fprintf(f, "--- Startup Metadata ---\n");
        fprintf(f, " Timestamp: %s\n", timestamp().c_str());
        fprintf(f, " Run ID: %s\n", mRunId.c_str());
        fprintf(f, " Log directory: %s\n", mLogDir.c_str());
        fprintf(f, " Enabled categories:\n");
        for (int i = 0; i < (int)StructuredCategory::Count; i++) {
            if (mCategoryFiles[i]) {
                StructuredCategory cat = (StructuredCategory)i;
                auto& cfg = [&]() -> const StructuredLogConfig::CategoryConfig& {
                    switch (cat) {
                        case StructuredCategory::General:         return mConfig.general;
                        case StructuredCategory::Glb:             return mConfig.glb;
                        case StructuredCategory::Replay:      return mConfig.replay;
                        case StructuredCategory::Camera:      return mConfig.camera;
                        case StructuredCategory::Audio:       return mConfig.audio;
                        case StructuredCategory::Physics:     return mConfig.physics;
                        case StructuredCategory::Performance: return mConfig.performance;
                        case StructuredCategory::Collision:   return mConfig.collision;
                        case StructuredCategory::NpcCombat:   return mConfig.npcCombat;
                        case StructuredCategory::NpcMovement: return mConfig.npcMovement;
                        case StructuredCategory::Ragdoll:     return mConfig.ragdoll;
                        case StructuredCategory::Weapons:     return mConfig.weapons;
                        case StructuredCategory::Animation:   return mConfig.animation;
                        case StructuredCategory::Gui:         return mConfig.gui;
                        case StructuredCategory::Avatar:      return mConfig.avatar;
                        case StructuredCategory::Network:     return mConfig.network;
                        case StructuredCategory::World:       return mConfig.world;
                        case StructuredCategory::Duel:        return mConfig.duel;
                        case StructuredCategory::Auth:        return mConfig.auth;
                        case StructuredCategory::Chat:        return mConfig.chat;
                        case StructuredCategory::Vip:         return mConfig.vip;
                        case StructuredCategory::Rendering:   return mConfig.rendering;
                        case StructuredCategory::GlbModels:   return mConfig.glbModels;
                        case StructuredCategory::Executable:  return mConfig.executable;
                    }
                    return mConfig.replay;
                }();
                fprintf(f, "   %-12s level=%-10s file=%s\n",
                    categoryName(cat).c_str(),
                    levelToString(cfg.level).c_str(),
                    cfg.fileOutput ? "yes" : "no");
            }
        }
        fprintf(f, "--- End Startup Metadata ---\n\n");
        fflush(f);
    }
}

// ── Summary file ────────────────────────────────────────────

void StructuredLogger::writeSummary() {
    if (!mConfig.summaryFile) return;

    std::string summaryPath = mLogDir + "/Summary_" + mRunId + ".txt";
    FILE* sf = fopen(summaryPath.c_str(), "w");
    if (!sf) return;

    fprintf(sf, "==================================================\n");
    fprintf(sf, " STRUCTURED LOG SUMMARY\n");
    fprintf(sf, " Run ID: %s\n", mRunId.c_str());
    fprintf(sf, " Generated: %s\n", timestamp().c_str());
    fprintf(sf, "==================================================\n\n");

    // Collect content from all category files
    for (int i = 0; i < (int)StructuredCategory::Count; i++) {
        if (!mCategoryFiles[i]) continue;
        StructuredCategory cat = (StructuredCategory)i;

        // Flush category file first
        if (mCategoryFiles[i]) {
            fflush(mCategoryFiles[i]);
        }

        std::string fileName;
        if (cat == StructuredCategory::GrenadeLauncher) {
            bool isServer = false;
            const char* cmd = GetCommandLineA();
            isServer = (cmd && (strstr(cmd, "--server") || strstr(cmd, "-server")));
            DWORD pid = GetCurrentProcessId();
            std::string dateDir = mLogDir;
            size_t lastSlash = dateDir.rfind('/');
            if (lastSlash != std::string::npos) dateDir = dateDir.substr(lastSlash + 1);
            std::string dateCompact;
            for (char c : dateDir) if (c != '-') dateCompact += c;
            char fname[256];
            snprintf(fname, sizeof(fname), "grenade-%s-%s-%s-%lu.txt",
                     isServer ? "server" : "client",
                     dateCompact.c_str(), mRunId.c_str(), (unsigned long)pid);
            fileName = fname;
        } else {
            fileName = categoryDirName(cat) + "_log_" + mRunId + ".txt";
        }
        std::string filePath = mLogDir + "/" + fileName;

        fprintf(sf, "\n");
        fprintf(sf, "==================================================\n");
        fprintf(sf, " %s LOG\n", categoryName(cat).c_str());
        fprintf(sf, " Source: %s\n", filePath.c_str());
        fprintf(sf, "==================================================\n\n");

        // Copy file contents
        FILE* cf = fopen(filePath.c_str(), "r");
        if (cf) {
            char buf[4096];
            size_t n;
            while ((n = fread(buf, 1, sizeof(buf), cf)) > 0) {
                fwrite(buf, 1, n, sf);
            }
            fclose(cf);
        }
    }

    fclose(sf);
}

// ── Init / Shutdown ─────────────────────────────────────────

void StructuredLogger::init() {
    if (mInitialized) return;

    const auto startupTraceStart = std::chrono::steady_clock::now();
    const auto traceStartup = [&](const char* stage) {
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - startupTraceStart).count();
        std::printf("[STRUCTURED_LOG] startup stage=%s elapsed_ms=%lld\n",
                    stage, static_cast<long long>(elapsed));
    };

    loadConfig();
    traceStartup("config_loaded");
    if (!mConfig.enabled) return;

    createLogDir();
    traceStartup("log_dir_ready");
    const auto logRoot = logRootForEventsPath(mEventsPath);
    const std::string activeRunLease = runLeaseName(logRoot, mRunId);
    mRunLease = CreateEventA(nullptr, TRUE, FALSE,
        activeRunLease.c_str());
    std::printf("[STRUCTURED_LOG] startup identity instance=%s run=%s quota_root=%s lease=%s\n",
                instanceId(), mRunId.c_str(), logRoot.string().c_str(),
                activeRunLease.c_str());
    traceStartup("run_lease_created");
    TimedNamedMutexLock quotaMutex(logQuotaMutex(logRoot), mMutexWaitMicroseconds,
                                   mMutexHoldMicroseconds);
    traceStartup("quota_lock_wait_begin");
    if (quotaMutex.lock(INFINITE)) {
        traceStartup("quota_lock_acquired");
        SharedLogQuota& quota = sharedLogQuota(logRoot);
        traceStartup("quota_state_mapped");
        if (quota.state) {
            const bool hadLiveQuotaState =
                InterlockedCompareExchange(&quota.state->initialized, 0, 0) != 0;
            initializeQuotaState(*quota.state, logRoot);
            traceStartup("quota_initialized");
            if (hadLiveQuotaState) {
                // Another live process already maintains the shared total in
                // this mapping. Avoid a second full recursive scan of the log
                // tree during startup; reserveEventLine reconciles only if the
                // ceiling is actually exceeded.
                traceStartup("quota_reused_live_state");
            }
            const uint64_t startupTarget =
                mConfig.storageLimits.totalLogTreeBytes >
                    mConfig.storageLimits.perSegmentBytes
                    ? mConfig.storageLimits.totalLogTreeBytes -
                        mConfig.storageLimits.perSegmentBytes
                    : 0ULL;
            const uint64_t reclaimed = pruneCompletedRuns(
                logRoot, std::filesystem::path(mLogDir), startupTarget,
                quota.state->totalBytes);
            quota.state->totalBytes = reclaimed > quota.state->totalBytes
                ? 0 : quota.state->totalBytes - reclaimed;
            traceStartup("quota_pruned");
        }
    }
    // Journal writers acquire gEventsWriteMutex before the quota mutex. Do
    // not carry the quota lock into the first startup writes or another
    // logger thread can own the writer mutex while waiting for this lock.
    quotaMutex.unlock();

    mEventsFile = fopen(mEventsPath.c_str(), "ab");
    if (!mEventsFile) {
        printf("[STRUCTURED LOG] ERROR: could not open events path: %s\n",
               mEventsPath.c_str());
        if (mRunLease) {
            CloseHandle(static_cast<HANDLE>(mRunLease));
            mRunLease = nullptr;
        }
        return;
    }
    // Rotation truncates the live file under the shared mutex; flushEvents
    // flushes buffered rows under that mutex before any rotation point.
    configureActiveEventsBuffering(mEventsFile);
    mInitialized = true;
    traceStartup("journal_opened");

    char exePath[MAX_PATH]{};
    GetModuleFileNameA(nullptr, exePath, MAX_PATH);
    const char* role = processRole();
    nlohmann::json runFields = {
        {"path", mEventsPath},
        {"run_id", mRunId},
        {"process", role},
        {"process_role", role},
        {"instance_id", instanceId()},
        {"launch_id", launchId()},
        {"executable", exePath},
        {"pid", static_cast<unsigned long long>(GetCurrentProcessId())},
        {"build_id", std::getenv("MIMITA_BUILD_ID") ? std::getenv("MIMITA_BUILD_ID") : ""},
    };
    const char* runMetadata = std::getenv("MIMITA_RUN_METADATA");
    if (runMetadata && *runMetadata) {
        try {
            const auto parsed = nlohmann::json::parse(runMetadata);
            if (parsed.is_object())
                for (auto it = parsed.begin(); it != parsed.end(); ++it)
                    runFields[it.key()] = it.value();
        } catch (const std::exception& e) {
            std::fprintf(stderr,
                "[STRUCTURED_LOG] invalid MIMITA_RUN_METADATA: %s\n",
                e.what());
        }
    }
    writeEvent(StructuredCategory::General, StructuredLevel::Important,
               "run.started", "", "dev-loop runtime identity established", 0,
               runFields);
    writeEvent(StructuredCategory::General, StructuredLevel::Important,
               "logger.started", "", "canonical JSONL logger started", 0,
                {{"path", mEventsPath}, {"run_id", mRunId},
                 {"process", role},
                 {"process_role", role},
                 {"instance_id", instanceId()},
                 {"launch_id", launchId()},
                 {"executable", exePath},
                 {"pid", static_cast<unsigned long long>(GetCurrentProcessId())}});

    std::fprintf(stderr, "[STRUCTURED_LOG] Initialized: events=%s run=%s\n",
                 mEventsPath.c_str(), mRunId.c_str());
}

void StructuredLogger::shutdown() {
    if (!mInitialized) return;

    stopAndDrainHostLogWorker();

    writeEvent(StructuredCategory::General, StructuredLevel::Important,
               "logger.stopped", "", "canonical JSONL logger stopped", 0,
               {{"path", mEventsPath}, {"run_id", mRunId}});


    for (int i = 0; i < (int)StructuredCategory::Count; i++) {
        if (mCategoryFiles[i]) {
            fclose(mCategoryFiles[i]);
            mCategoryFiles[i] = nullptr;
        }
    }

    if (mEventsFile) {
        fflush(mEventsFile);
        fclose(mEventsFile);
        mEventsFile = nullptr;
    }

    if (mRunLease) {
        CloseHandle(static_cast<HANDLE>(mRunLease));
        mRunLease = nullptr;
    }

    mInitialized = false;
}

// ── Config polling (hot-reload) ─────────────────────────────

void StructuredLogger::pollConfig() {
    if (!mConfig.hotReload) return;

    // Hot reload does not need a filesystem stat every rendered frame. At high
    // render rates that stat becomes measurable frame-interval work, so poll at
    // most twice per second while keeping live tuning responsive.
    static double lastPollSeconds = -1.0;
    const double now = nowSeconds();
    if (lastPollSeconds >= 0.0 && now - lastPollSeconds < 0.5)
        return;
    // The poll can be driven from the render loop and from module log gating
    // (see hostShouldLog); only one caller may swap mConfig at a time.
    static std::atomic_flag polling = ATOMIC_FLAG_INIT;
    if (polling.test_and_set(std::memory_order_acquire)) return;
    struct PollGuard {
        std::atomic_flag& flag;
        ~PollGuard() { flag.clear(std::memory_order_release); }
    } pollGuard{polling};
    lastPollSeconds = now;

    const std::string configPath = "config/debuglogger.json";
    std::error_code ec;
    auto wt = std::filesystem::last_write_time(configPath, ec);
    if (ec) return;

    uint64_t wtCount = wt.time_since_epoch().count();
    if (wtCount != mConfigLastWrite) {
        // Save old config to compare level changes
        StructuredLogConfig oldCfg = mConfig;
        const int reloadErrorsBefore = mConfigReloadErrors;
        loadConfig();
        if (mConfigReloadErrors != reloadErrorsBefore) {
            // A poll that caught a half-written file must retry the same
            // revision instead of caching the mtime and keeping the old config
            // until the next edit.
            return;
        }
        mConfigLastWrite = wtCount;

        // Re-open category files if level/file_output changed
        if (mInitialized) {
            for (int i = 0; i < (int)StructuredCategory::Count; i++) {
                StructuredCategory cat = (StructuredCategory)i;
                auto& newCfg = [&]() -> const StructuredLogConfig::CategoryConfig& {
                    switch (cat) {
                        case StructuredCategory::General:         return mConfig.general;
                        case StructuredCategory::Glb:             return mConfig.glb;
                        case StructuredCategory::Replay:      return mConfig.replay;
                        case StructuredCategory::Camera:      return mConfig.camera;
                        case StructuredCategory::Audio:       return mConfig.audio;
                        case StructuredCategory::Physics:     return mConfig.physics;
                        case StructuredCategory::Performance: return mConfig.performance;
                        case StructuredCategory::Collision:   return mConfig.collision;
                        case StructuredCategory::NpcCombat:   return mConfig.npcCombat;
                        case StructuredCategory::NpcMovement: return mConfig.npcMovement;
                        case StructuredCategory::Ragdoll:     return mConfig.ragdoll;
                        case StructuredCategory::Weapons:     return mConfig.weapons;
                        case StructuredCategory::Animation:   return mConfig.animation;
                        case StructuredCategory::Gui:         return mConfig.gui;
                        case StructuredCategory::Avatar:      return mConfig.avatar;
                        case StructuredCategory::Network:     return mConfig.network;
                        case StructuredCategory::World:       return mConfig.world;
                        case StructuredCategory::Duel:        return mConfig.duel;
                        case StructuredCategory::Auth:        return mConfig.auth;
                        case StructuredCategory::Chat:        return mConfig.chat;
                        case StructuredCategory::Vip:         return mConfig.vip;
                        case StructuredCategory::Rendering:   return mConfig.rendering;
                        case StructuredCategory::GlbModels:   return mConfig.glbModels;
                        case StructuredCategory::Executable:  return mConfig.executable;
                    }
                    return mConfig.replay;
                }();

                // Category routing now affects the shared events.jsonl stream;
                // do not reopen the retired per-category .txt files.
                (void)newCfg;
            }
        }

        std::fprintf(stderr, "[STRUCTURED_LOG] Config hot-reloaded\n");
    }
}

// ── Should Log ──────────────────────────────────────────────

void StructuredLogger::beginScenarioCapture() {
    mScenarioCaptureActive.store(true, std::memory_order_relaxed);
}

void StructuredLogger::endScenarioCapture() {
    mScenarioCaptureActive.store(false, std::memory_order_relaxed);
}

bool StructuredLogger::scenarioCaptureActive() const {
    return mScenarioCaptureActive.load(std::memory_order_relaxed);
}

bool StructuredLogger::shouldLog(StructuredCategory cat, StructuredLevel level) const {
    if (mScenarioCaptureActive.load(std::memory_order_relaxed) &&
        static_cast<int>(level) <= static_cast<int>(StructuredLevel::Important) &&
        (cat == StructuredCategory::Collision ||
         cat == StructuredCategory::NpcMovement ||
         cat == StructuredCategory::Physics)) {
        return true;
    }
    if (!mConfig.enabled) return false;

    const auto& catCfg = [&]() -> const StructuredLogConfig::CategoryConfig& {
                    switch (cat) {
                        case StructuredCategory::General:         return mConfig.general;
                        case StructuredCategory::Glb:             return mConfig.glb;
                        case StructuredCategory::Replay:      return mConfig.replay;
            case StructuredCategory::Camera:      return mConfig.camera;
                        case StructuredCategory::Audio:       return mConfig.audio;
                        case StructuredCategory::Physics:     return mConfig.physics;
                        case StructuredCategory::Performance: return mConfig.performance;
                        case StructuredCategory::Collision:   return mConfig.collision;
                        case StructuredCategory::NpcCombat:   return mConfig.npcCombat;
                        case StructuredCategory::NpcMovement: return mConfig.npcMovement;
                        case StructuredCategory::Ragdoll:     return mConfig.ragdoll;
                        case StructuredCategory::Weapons:     return mConfig.weapons;
                        case StructuredCategory::Animation:   return mConfig.animation;
            case StructuredCategory::Gui:         return mConfig.gui;
            case StructuredCategory::Avatar:      return mConfig.avatar;
                        case StructuredCategory::Network:     return mConfig.network;
                        case StructuredCategory::World:       return mConfig.world;
                        case StructuredCategory::Duel:        return mConfig.duel;
                        case StructuredCategory::Auth:        return mConfig.auth;
                        case StructuredCategory::Chat:        return mConfig.chat;
                        case StructuredCategory::Vip:         return mConfig.vip;
            case StructuredCategory::Rendering:   return mConfig.rendering;
            case StructuredCategory::GlbModels:   return mConfig.glbModels;
        case StructuredCategory::Executable:      return mConfig.executable;
        case StructuredCategory::GrenadeLauncher: return mConfig.grenadeLauncher;
        case StructuredCategory::Healthbar: return mConfig.healthbar;
        case StructuredCategory::Skybox: return mConfig.skybox;
        case StructuredCategory::ChatLayout: return mConfig.chatLayout;
    }
        return mConfig.replay;
    }();

    return (int)level <= (int)catCfg.level;
}

void StructuredLogger::writeFormatted(StructuredCategory category, StructuredLevel level,
                                      const char* sourceFile, int sourceLine,
                                      const char* functionName, const char* format, ...)
{
    va_list args;
    va_start(args, format);
    writeVFormatted(category, level, sourceFile, sourceLine, functionName, format, args);
    va_end(args);
}

void StructuredLogger::writeVFormatted(StructuredCategory category, StructuredLevel level,
                                       const char* sourceFile, int sourceLine,
                                       const char* functionName, const char* format, va_list args)
{
    if (!mInitialized || !shouldLog(category, level)) return;

    char message[4096] = {};
    va_list copy;
    va_copy(copy, args);
    std::vsnprintf(message, sizeof(message), format ? format : "", copy);
    va_end(copy);

    Entry e;
    e.category = category;
    e.level = level;
    e.eventId = "DBG";
    e.sourceFile = sourceFile ? sourceFile : "?";
    e.sourceLine = sourceLine;
    e.functionName = functionName ? functionName : "?";
    e.message = message;
    write(e);
}

// ── Write entry ─────────────────────────────────────────────

void StructuredLogger::write(const Entry& e) {
    if (!mInitialized || !mConfig.enabled) return;
    if (!shouldLog(e.category, e.level)) return;

    int idx = (int)e.category;
    if (idx < 0 || idx >= (int)StructuredCategory::Count) return;

    mEventCounters[idx].fetch_add(1, std::memory_order_relaxed);

    nlohmann::json fields = nlohmann::json::object();
    for (size_t i = 0; i < e.numericKeys.size(); ++i) {
        const double expected = i < e.numericExpected.size() ? e.numericExpected[i] : 0.0;
        const double actual = i < e.numericActual.size() ? e.numericActual[i] : 0.0;
        fields[e.numericKeys[i]] = {{"expected", expected},
                                    {"actual", actual},
                                    {"difference", actual - expected}};
    }
    if (!e.message.empty()) fields["message"] = e.message;
    writeEvent(e.category, e.level,
               e.eventId.empty() ? "debug.log" : e.eventId,
               e.correlationId, e.reason, e.tick, fields,
               e.sourceFile.c_str(), e.sourceLine, e.functionName.c_str());
}

void StructuredLogger::writeEvent(StructuredCategory category,
                                  StructuredLevel level,
                                  const std::string& eventName,
                                  const std::string& correlationId,
                                  const std::string& reason,
                                  uint32_t tick,
                                  const nlohmann::json& fields,
                                  const char* sourceFile,
                                  int sourceLine,
                                  const char* functionName)
{
    if (!mInitialized || !shouldLog(category, level)) return;
    const int idx = static_cast<int>(category);
    if (idx < 0 || idx >= static_cast<int>(StructuredCategory::Count)) return;
    // Attribute structured event construction and file writes to the server
    // tick breakdown profiler without changing logging behavior.
    MimitaPerf::Scope logScope(&MimitaPerf::counters().loggingUs);
    ++MimitaPerf::counters().loggingEvents;

    const uint64_t sequence = mEventCounters[idx].fetch_add(
        1, std::memory_order_relaxed) + 1;
    nlohmann::json record = {
        {"wall_time", wallTimestampUtc()},
        {"t", nowSeconds()},
        {"seq", mSequence.fetch_add(1, std::memory_order_relaxed) + 1},
        {"run_id", mRunId},
        {"pid", static_cast<unsigned long long>(GetCurrentProcessId())},
        {"process", processRole()},
        {"instance_id", instanceId()},
        {"launch_id", launchId()},
        {"level", levelToString(level)},
        {"category", categoryName(category)},
        {"event", eventName},
        {"event_id", categoryName(category) + "_" + std::to_string(sequence)},
        {"tick", tick},
        {"source", sourceFile ? sourceFile : ""},
        {"line", sourceLine},
        {"func", functionName ? functionName : ""},
        {"fields", fields}
    };
    if (!correlationId.empty()) record["correlation_id"] = correlationId;
    if (!reason.empty()) record["reason"] = reason;
    // Durability is provided by the bounded flush in tick() (at most once per
    // 100 ms). Never fflush per row: Important diagnostics such as projectile
    // contacts occur in bursts and the synchronous flush under the journal
    // mutex turns them into fixed-tick and frame stalls.
    writeJsonLine(record, false);
}

bool StructuredLogger::tryWriteEvent(StructuredCategory category,
                                     StructuredLevel level,
                                     const std::string& eventName,
                                     const std::string& correlationId,
                                     const std::string& reason,
                                     uint32_t tick,
                                     const nlohmann::json& fields,
                                     const char* sourceFile,
                                     int sourceLine,
                                     const char* functionName)
{
    const bool vehicleEvent = eventName.rfind("vehicle.physics.", 0) == 0;
    if (!mInitialized || (vehicleEvent
            ? (!gVehiclePhysicsTraceEnabled.load(std::memory_order_relaxed) &&
               eventName != "vehicle.physics.trace.stopped")
            : !shouldLog(category, level))) return false;
    const int idx = static_cast<int>(category);
    if (idx < 0 || idx >= static_cast<int>(StructuredCategory::Count)) return false;
    MimitaPerf::Scope logScope(&MimitaPerf::counters().loggingUs);
    ++MimitaPerf::counters().loggingEvents;

    const uint64_t sequence = vehicleEvent
        ? gVehiclePhysicsEventSequence.fetch_add(1, std::memory_order_relaxed) + 1
        : mEventCounters[idx].fetch_add(1, std::memory_order_relaxed) + 1;
    const std::string recordCategory = vehicleEvent ? "VEHICLE_PHYSICS" : categoryName(category);
    nlohmann::json record = {
        {"wall_time", wallTimestampUtc()},
        {"t", nowSeconds()},
        {"seq", mSequence.fetch_add(1, std::memory_order_relaxed) + 1},
        {"run_id", mRunId},
        {"pid", static_cast<unsigned long long>(GetCurrentProcessId())},
        {"process", processRole()},
        {"instance_id", instanceId()},
        {"launch_id", launchId()},
        {"level", levelToString(level)},
        {"category", recordCategory},
        {"event", eventName},
        {"event_id", recordCategory + "_" + std::to_string(sequence)},
        {"tick", tick},
        {"source", sourceFile ? sourceFile : ""},
        {"line", sourceLine},
        {"func", functionName ? functionName : ""},
        {"fields", fields}
    };
    if (!correlationId.empty()) record["correlation_id"] = correlationId;
    if (!reason.empty()) record["reason"] = reason;
    // Durability is provided by the bounded per-tick flush. Do not flush every
    // Important record: per-record fflush under the cross-process journal
    // mutex turns ordinary diagnostics into fixed-tick stalls.
    return tryWriteJsonLine(record, false);
}

bool StructuredLogger::writeEventChecked(StructuredCategory category,
                                         StructuredLevel level,
                                         const std::string& eventName,
                                         const std::string& correlationId,
                                         const std::string& reason,
                                         uint32_t tick,
                                         const nlohmann::json& fields,
                                         const char* sourceFile,
                                         int sourceLine,
                                         const char* functionName)
{
    if (!mInitialized) return false;
    const int idx = static_cast<int>(category);
    if (idx < 0 || idx >= static_cast<int>(StructuredCategory::Count)) return false;

    const uint64_t sequence = mEventCounters[idx].fetch_add(
        1, std::memory_order_relaxed) + 1;
    nlohmann::json record = {
        {"wall_time", wallTimestampUtc()},
        {"t", nowSeconds()},
        {"seq", mSequence.fetch_add(1, std::memory_order_relaxed) + 1},
        {"run_id", mRunId},
        {"pid", static_cast<unsigned long long>(GetCurrentProcessId())},
        {"process", processRole()},
        {"instance_id", instanceId()},
        {"launch_id", launchId()},
        {"level", levelToString(level)},
        {"category", categoryName(category)},
        {"event", eventName},
        {"event_id", categoryName(category) + "_" + std::to_string(sequence)},
        {"tick", tick},
        {"source", sourceFile ? sourceFile : ""},
        {"line", sourceLine},
        {"func", functionName ? functionName : ""},
        {"fields", fields}
    };
    if (!correlationId.empty()) record["correlation_id"] = correlationId;
    if (!reason.empty()) record["reason"] = reason;
    // Required records ignore optional category-level filtering. Quota refusal
    // is still authoritative and is returned to the caller. The fixed-tick
    // flush makes the accepted row durable without an fflush per row.
    return writeJsonLine(record, false);
}

bool StructuredLogger::pinCurrentRun(const std::string& scenarioId,
                                     uint32_t bookmarkNumber)
{
    if (!mInitialized || mLogDir.empty()) return false;
    const std::filesystem::path pin =
        std::filesystem::path(mLogDir) / kBookmarkPinFile;
    std::ofstream out(pin, std::ios::out | std::ios::trunc);
    if (!out.is_open()) return false;
    out << nlohmann::json{
        {"run_id", mRunId},
        {"scenario_id", scenarioId},
        {"bookmark_number", bookmarkNumber},
        {"pinned_utc", wallTimestampUtc()},
        {"events_path", mEventsPath}
    }.dump() << '\n';
    out.flush();
    return out.good();
}

bool StructuredLogger::unpinCurrentRun()
{
    if (mLogDir.empty()) return false;
    std::error_code ec;
    return std::filesystem::remove(
        std::filesystem::path(mLogDir) / kBookmarkPinFile, ec) && !ec;
}

uint64_t StructuredLogger::eventsBytes() const
{
    if (mEventsPath.empty()) return 0;
    std::error_code ec;
    const auto size = std::filesystem::file_size(mEventsPath, ec);
    return ec ? 0 : static_cast<uint64_t>(size);
}

static std::mutex gEventsWriteMutex;

// Per-event-type accepted bytes/count for the telemetry budget window
// (npc-behavior §19, R-NPC-TELEMETRY-01/03). Guarded by gEventsWriteMutex and
// bounded so a dynamic event name cannot grow it without limit.
struct EventTypeCounter {
    uint64_t count = 0;
    uint64_t bytes = 0;
};
static std::unordered_map<std::string, EventTypeCounter> gEventTypeStats;
static constexpr size_t kMaxTrackedEventTypes = 512;

static void recordEventTypeBytes(const nlohmann::json& record,
                                 uint64_t lineBytes) {
    const auto it = record.find("event");
    if (it == record.end() || !it->is_string()) return;
    const std::string& name = it->get_ref<const std::string&>();
    auto found = gEventTypeStats.find(name);
    if (found == gEventTypeStats.end()) {
        if (gEventTypeStats.size() >= kMaxTrackedEventTypes) return;
        found = gEventTypeStats.emplace(name, EventTypeCounter{}).first;
    }
    ++found->second.count;
    found->second.bytes += lineBytes;
}

void StructuredLogger::flushEvents()
{
    if (!gInsideLoggerTick) flushQueuedHostLogFiles();
    if (!mInitialized || !mEventsFile) return;
    std::lock_guard<std::mutex> lock(gEventsWriteMutex);
    TimedNamedMutexLock journalLock(eventsFileMutex(mEventsPath),
                                    mMutexWaitMicroseconds,
                                    mMutexHoldMicroseconds);
    if (!journalLock.lock(INFINITE)) return;
    const auto flushStart = std::chrono::steady_clock::now();
    std::fflush(mEventsFile);
    const auto flushEnd = std::chrono::steady_clock::now();
    journalLock.unlock();
    mFlushCount.fetch_add(1, std::memory_order_relaxed);
    mFlushMicroseconds.fetch_add(static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::microseconds>(
            flushEnd - flushStart).count()),
        std::memory_order_relaxed);
}

bool StructuredLogger::writeJsonLine(const nlohmann::json& record, bool flush)
{
    if (!mEventsFile) return false;
    const auto event = record.find("event");
    const std::string startupEvent = event != record.end() && event->is_string()
        ? event->get<std::string>() : std::string();
    const bool traceStartup = startupEvent == "run.started" ||
                              startupEvent == "logger.started";
    const auto traceAppend = [&](const char* stage) {
        if (traceStartup)
            std::printf("[STRUCTURED_LOG] startup append event=%s stage=%s\n",
                        startupEvent.c_str(), stage);
    };
    traceAppend("begin");
    // Serialization stays out of the shared writer lock; sequence numbers are
    // assigned under that lock so their order matches the appended rows.
    nlohmann::json outputRecord = record;
    outputRecord.erase("seq");
    const uint64_t previouslyDropped =
        mQuotaDroppedRecords.load(std::memory_order_relaxed);
    if (previouslyDropped)
        outputRecord["quota_dropped_records_before_this"] = previouslyDropped;
    const std::string serialized = outputRecord.dump();
    traceAppend("serialized");
    if (serialized.size() + 32 > effectiveSegmentLimit(
            mConfig.storageLimits.perSegmentBytes,
            mConfig.storageLimits.totalLogTreeBytes) ||
        serialized.size() + 32 > mConfig.storageLimits.totalLogTreeBytes) {
        mQuotaDroppedRecords.fetch_add(1, std::memory_order_relaxed);
        traceAppend("record_exceeds_quota");
        return false;
    }
    traceAppend("writer_mutex_wait_begin");
    std::lock_guard<std::mutex> lock(gEventsWriteMutex);
    traceAppend("writer_mutex_acquired");
    const uint64_t sequence = mSequence.fetch_add(1, std::memory_order_relaxed) + 1;
    const std::string line = serialized.substr(0, serialized.size() - 1) +
        ",\"seq\":" + std::to_string(sequence) + "}\n";

    TimedNamedMutexLock journalLock(eventsFileMutex(mEventsPath),
                                   mMutexWaitMicroseconds, mMutexHoldMicroseconds);
    traceAppend("journal_mutex_wait_begin");
    if (!journalLock.lock(INFINITE)) {
        mQuotaDroppedRecords.fetch_add(1, std::memory_order_relaxed);
        traceAppend("journal_mutex_failed");
        return false;
    }
    traceAppend("journal_mutex_acquired");
    uint64_t oldFileBytes = 0;
    if (!reserveEventLine(mEventsFile, mEventsPath, mLogDir, mSegmentGeneration,
                          line.size(), mConfig.storageLimits.perSegmentBytes,
                          mConfig.storageLimits.totalLogTreeBytes, oldFileBytes,
                          true, INFINITE, mMutexWaitMicroseconds,
                          mMutexHoldMicroseconds, traceStartup)) {
        mQuotaDroppedRecords.fetch_add(1, std::memory_order_relaxed);
        traceAppend("quota_reservation_failed");
        return false;
    }
    traceAppend("quota_reservation_complete");
    traceAppend("file_append_begin");
    const size_t written = std::fwrite(line.data(), 1, line.size(), mEventsFile);
    traceAppend("file_append_complete");
    if (written != line.size()) {
        std::fflush(mEventsFile);
        _chsize_s(_fileno(mEventsFile), oldFileBytes);
        rollbackEventReservation(mEventsPath, line.size(), mMutexWaitMicroseconds,
                                 mMutexHoldMicroseconds);
        mQuotaDroppedRecords.fetch_add(1, std::memory_order_relaxed);
        return false;
    }
    if (previouslyDropped)
        mQuotaDroppedRecords.fetch_sub(previouslyDropped, std::memory_order_relaxed);
    mEventsWritten.fetch_add(1, std::memory_order_relaxed);
    mBytesWritten.fetch_add(static_cast<uint64_t>(line.size()), std::memory_order_relaxed);
    recordEventTypeBytes(record, static_cast<uint64_t>(line.size()));
    journalLock.unlock();
    if (flush) {
        traceAppend("flush_begin");
        const auto flushStart = std::chrono::steady_clock::now();
        std::fflush(mEventsFile);
        const auto flushEnd = std::chrono::steady_clock::now();
        mFlushCount.fetch_add(1, std::memory_order_relaxed);
        mFlushMicroseconds.fetch_add(static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::microseconds>(flushEnd - flushStart).count()),
            std::memory_order_relaxed);
    }
    traceAppend("complete");
    return true;
}

bool StructuredLogger::tryWriteJsonLine(const nlohmann::json& record, bool flush)
{
    if (!mEventsFile) return false;
    nlohmann::json outputRecord = record;
    outputRecord.erase("seq");
    const uint64_t previouslyDropped =
        mQuotaDroppedRecords.load(std::memory_order_relaxed);
    if (previouslyDropped)
        outputRecord["quota_dropped_records_before_this"] = previouslyDropped;
    const std::string serialized = outputRecord.dump();
    if (serialized.size() + 32 > effectiveSegmentLimit(
            mConfig.storageLimits.perSegmentBytes,
            mConfig.storageLimits.totalLogTreeBytes) ||
        serialized.size() + 32 > mConfig.storageLimits.totalLogTreeBytes) {
        mQuotaDroppedRecords.fetch_add(1, std::memory_order_relaxed);
        return false;
    }
    std::unique_lock<std::mutex> lock(gEventsWriteMutex, std::try_to_lock);
    if (!lock.owns_lock()) return false;
    const uint64_t sequence = mSequence.fetch_add(1, std::memory_order_relaxed) + 1;
    const std::string line = serialized.substr(0, serialized.size() - 1) +
        ",\"seq\":" + std::to_string(sequence) + "}\n";
    TimedNamedMutexLock journalLock(eventsFileMutex(mEventsPath),
                                   mMutexWaitMicroseconds, mMutexHoldMicroseconds);
    if (!journalLock.lock(0)) {
        mQuotaDroppedRecords.fetch_add(1, std::memory_order_relaxed);
        return false;
    }
    uint64_t oldFileBytes = 0;
    if (!reserveEventLine(mEventsFile, mEventsPath, mLogDir, mSegmentGeneration,
                          line.size(), mConfig.storageLimits.perSegmentBytes,
                          mConfig.storageLimits.totalLogTreeBytes, oldFileBytes,
                          false, 0, mMutexWaitMicroseconds, mMutexHoldMicroseconds)) {
        mQuotaDroppedRecords.fetch_add(1, std::memory_order_relaxed);
        return false;
    }
    const size_t written = std::fwrite(line.data(), 1, line.size(), mEventsFile);
    if (written != line.size()) {
        std::fflush(mEventsFile);
        _chsize_s(_fileno(mEventsFile), oldFileBytes);
        rollbackEventReservation(mEventsPath, line.size(), mMutexWaitMicroseconds,
                                 mMutexHoldMicroseconds);
        mQuotaDroppedRecords.fetch_add(1, std::memory_order_relaxed);
        return false;
    }
    if (previouslyDropped)
        mQuotaDroppedRecords.fetch_sub(previouslyDropped, std::memory_order_relaxed);
    mEventsWritten.fetch_add(1, std::memory_order_relaxed);
    mBytesWritten.fetch_add(static_cast<uint64_t>(line.size()), std::memory_order_relaxed);
    recordEventTypeBytes(record, static_cast<uint64_t>(line.size()));
    if (flush) {
        std::fflush(mEventsFile);
        mFlushCount.fetch_add(1, std::memory_order_relaxed);
    }
    return true;
}

namespace MimitaTelemetry {

std::vector<EventTypeStat> journalEventTypeStats()
{
    std::vector<EventTypeStat> out;
    {
        std::lock_guard<std::mutex> lock(gEventsWriteMutex);
        out.reserve(gEventTypeStats.size());
        for (const auto& kv : gEventTypeStats) {
            EventTypeStat stat;
            stat.name = kv.first;
            stat.count = kv.second.count;
            stat.bytes = kv.second.bytes;
            out.push_back(std::move(stat));
        }
    }
    return out;
}

const NpcTelemetryConfig& npcTelemetryConfig()
{
    return gNpcTelemetryConfig;
}

} // namespace MimitaTelemetry

void StructuredLogger::flushThrottled(int catIdx) {    auto it = mThrottledBuffers.find(catIdx);
    if (it == mThrottledBuffers.end() || it->second.lines.empty())
        return;

    ThrottledBuffer& tb = it->second;

    // Write all buffered file lines
    std::string allLines;
    for (const auto& line : tb.lines)
        allLines += line;
    LogManager::instance().write(allLines.c_str());

    FILE* f = mCategoryFiles[catIdx];
    if (f) {
        char header[128];
        std::snprintf(header, sizeof(header),
            "--- Throttled flush at %s (%zu lines) ---\n",
            timestamp().c_str(), tb.lines.size());
        fprintf(f, "%s", header);
        for (const auto& line : tb.lines)
            fprintf(f, "%s", line.c_str());
        fflush(f);
    }

    // Write all buffered console lines
    if (mConfig.consoleOutput && !tb.consoleLines.empty()) {
        std::string console;
        console += "--- Throttled flush (" + std::to_string(tb.consoleLines.size()) + " lines) ---\n";
        for (const auto& line : tb.consoleLines)
            console += line;
        LogManager::instance().writeConsole(console.c_str(), (int)console.size());
    }

    tb.lines.clear();
    tb.consoleLines.clear();
    tb.lastFlushTime = nowSeconds();
}

void StructuredLogger::tick() {
    if (!mInitialized || !mConfig.enabled) return;
    double now = nowSeconds();
    for (auto& kv : mThrottledBuffers) {
        int catIdx = kv.first;
        ThrottledBuffer& tb = kv.second;
        if (tb.lines.empty()) continue;

        // Get category throttle config
        StructuredCategory cat = (StructuredCategory)catIdx;
        float throttle = 0.0f;
        switch (cat) {
            case StructuredCategory::General:         throttle = mConfig.general.throttleSeconds; break;
            case StructuredCategory::Glb:             throttle = mConfig.glb.throttleSeconds; break;
            case StructuredCategory::Replay:      throttle = mConfig.replay.throttleSeconds; break;
            case StructuredCategory::Camera:      throttle = mConfig.camera.throttleSeconds; break;
            case StructuredCategory::Audio:       throttle = mConfig.audio.throttleSeconds; break;
            case StructuredCategory::Physics:     throttle = mConfig.physics.throttleSeconds; break;
            case StructuredCategory::Performance: throttle = mConfig.performance.throttleSeconds; break;
            case StructuredCategory::Collision:   throttle = mConfig.collision.throttleSeconds; break;
            case StructuredCategory::NpcCombat:   throttle = mConfig.npcCombat.throttleSeconds; break;
            case StructuredCategory::NpcMovement: throttle = mConfig.npcMovement.throttleSeconds; break;
            case StructuredCategory::Ragdoll:     throttle = mConfig.ragdoll.throttleSeconds; break;
            case StructuredCategory::Weapons:     throttle = mConfig.weapons.throttleSeconds; break;
            case StructuredCategory::Animation:   throttle = mConfig.animation.throttleSeconds; break;
            case StructuredCategory::Gui:         throttle = mConfig.gui.throttleSeconds; break;
            case StructuredCategory::Avatar:      throttle = mConfig.avatar.throttleSeconds; break;
            case StructuredCategory::Network:     throttle = mConfig.network.throttleSeconds; break;
            case StructuredCategory::World:       throttle = mConfig.world.throttleSeconds; break;
            case StructuredCategory::Duel:        throttle = mConfig.duel.throttleSeconds; break;
            case StructuredCategory::Auth:        throttle = mConfig.auth.throttleSeconds; break;
            case StructuredCategory::Chat:        throttle = mConfig.chat.throttleSeconds; break;
            case StructuredCategory::Vip:         throttle = mConfig.vip.throttleSeconds; break;
            case StructuredCategory::Rendering:   throttle = mConfig.rendering.throttleSeconds; break;
            case StructuredCategory::GlbModels:   throttle = mConfig.glbModels.throttleSeconds; break;
            case StructuredCategory::Executable:  throttle = mConfig.executable.throttleSeconds; break;
            default: break;
        }
        if (throttle > 0.0f && now - tb.lastFlushTime >= (double)throttle)
            flushThrottled(catIdx);
    }

    // Bounded durability: every accepted row is already appended to the
    // journal buffer. Flush at most ten times per second instead of once per
    // row so logging never becomes a fixed-tick hazard.
    static std::atomic<uint64_t> lastFlushMs{0};
    const uint64_t nowMs = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
    uint64_t previous = lastFlushMs.load(std::memory_order_relaxed);
    if (nowMs - previous >= 100 &&
        lastFlushMs.compare_exchange_strong(previous, nowMs,
                                            std::memory_order_relaxed))
    {
        gInsideLoggerTick = true;
        flushEvents();
        gInsideLoggerTick = false;
    }
}

// ── Audio buffer analysis ───────────────────────────────────

#include <cmath>
#include <limits>
#include <cfloat>

template<typename T>
static AudioBufferAnalysis analyzeAudioBufferImpl(
    const std::vector<T>& buffer, uint32_t frameCount,
    uint16_t channels, uint32_t sampleRate,
    double threshold)
{
    AudioBufferAnalysis a;
    a.sampleRate = sampleRate;
    a.channels = channels;
    a.frameCount = frameCount;
    a.sampleCount = buffer.size();
    a.durationSec = frameCount > 0 ? (double)frameCount / (double)sampleRate : 0.0;

    uint64_t totalSamples = buffer.size();
    if (totalSamples == 0 || frameCount == 0 || channels == 0) return a;

    a.minSample = std::numeric_limits<double>::max();
    a.maxSample = -std::numeric_limits<double>::max();
    double sum = 0.0;
    double sumSq = 0.0;

    // Analyze samples per channel
    std::vector<double> prevSample(channels, 0.0);
    std::vector<bool> firstSamplePerCh(channels, true);

    for (uint64_t i = 0; i < totalSamples; i++) {
        double s = (double)buffer[i];
        int ch = (int)(i % channels);

        // Convert int16 if needed (normalize to [-1, 1])
        if (std::numeric_limits<T>::is_integer) {
            double maxVal = (double)std::numeric_limits<T>::max();
            s = s / maxVal;
        }

        if (std::isnan(s)) { a.nanCount++; continue; }
        if (std::isinf(s)) { a.infCount++; continue; }

        if (s < a.minSample) a.minSample = s;
        if (s > a.maxSample) a.maxSample = s;
        sum += s;
        sumSq += s * s;

        if (std::fabs(s) <= 0.0001) a.zeroCount++;
        if (std::fabs(s) >= 1.0) a.clipCount++;

        // Discontinuity detection (per-channel, independent)
        if (!firstSamplePerCh[ch]) {
            double delta = std::fabs(s - prevSample[ch]);
            if (delta > threshold) {
                a.discontinuityCount++;
                if (delta > a.largestDiscontinuity)
                    a.largestDiscontinuity = delta;
            }
        }
        prevSample[ch] = s;
        firstSamplePerCh[ch] = false;

        // Record first/last 16 samples
        if (i < 16) a.firstSamples.push_back(s);
        if (i >= totalSamples - 16) a.lastSamples.push_back(s);
    }

    uint64_t validSamples = totalSamples - a.nanCount - a.infCount;
    if (validSamples > 0) {
        a.mean = sum / (double)validSamples;
        a.rms = std::sqrt(sumSq / (double)validSamples);
    }
    a.peak = std::max(std::fabs(a.minSample), std::fabs(a.maxSample));

    return a;
}

AudioBufferAnalysis analyzeAudioBuffer(
    const std::vector<float>& buffer, uint32_t frameCount,
    uint16_t channels, uint32_t sampleRate,
    uint32_t discontinuityThreshold)
{
    return analyzeAudioBufferImpl<float>(buffer, frameCount, channels, sampleRate, (double)discontinuityThreshold);
}

AudioBufferAnalysis analyzeAudioBuffer(
    const std::vector<int16_t>& buffer, uint32_t frameCount,
    uint16_t channels, uint32_t sampleRate,
    uint32_t discontinuityThreshold)
{
    return analyzeAudioBufferImpl<int16_t>(buffer, frameCount, channels, sampleRate, (double)discontinuityThreshold);
}

void logAudioAnalysis(StructuredCategory cat, StructuredLevel level,
    const std::string& eventId, const std::string& correlationId,
    const std::string& stage, const AudioBufferAnalysis& a)
{
    if (!StructuredLogger::instance().shouldLog(cat, level)) return;

    StructuredLogger::Entry e;
    e.category = cat;
    e.level = level;
    e.eventId = eventId;
    e.correlationId = correlationId;
    e.reason = "Audio buffer analysis: " + stage;
    e.sourceFile = __FILE__;
    e.sourceLine = __LINE__;
    e.functionName = __FUNCTION__;

    e.numericKeys = {
        "sampleRate", "channels", "frameCount", "durationSec",
        "minSample", "maxSample", "mean", "rms", "peak",
        "zeroCount", "nanCount", "infCount", "clipCount",
        "discontinuityCount", "largestDiscontinuity"
    };
    e.numericExpected = {
        (double)a.sampleRate, (double)a.channels, (double)a.frameCount, a.durationSec,
        a.minSample, a.maxSample, a.mean, a.rms, a.peak,
        (double)a.zeroCount, (double)a.nanCount, (double)a.infCount, (double)a.clipCount,
        (double)a.discontinuityCount, a.largestDiscontinuity
    };
    e.numericActual = e.numericExpected;
    e.tolerance = 0.0;

    StructuredLogger::instance().write(e);
}

// ── Numeric assertion ───────────────────────────────────────

void StructuredLogger::assertNear(
    const std::string& eventId, const std::string& correlationId,
    const std::string& reason, StructuredCategory cat,
    const std::string& sourceFile, int sourceLine,
    const std::string& functionName,
    const std::string& key, double expected, double actual,
    double tolerance, uint32_t tick, uint32_t frame)
{
    if (!mInitialized || !mConfig.enabled) return;
    if (!shouldLog(cat, StructuredLevel::Trace)) return;

    Entry e;
    e.category = cat;
    e.level = std::fabs(actual - expected) > tolerance
        ? StructuredLevel::Errors : StructuredLevel::Verbose;
    e.eventId = eventId;
    e.correlationId = correlationId;
    e.reason = reason;
    e.sourceFile = sourceFile;
    e.sourceLine = sourceLine;
    e.functionName = functionName;
    e.tick = tick;
    e.frame = frame;
    e.numericKeys.push_back(key);
    e.numericExpected.push_back(expected);
    e.numericActual.push_back(actual);
    e.tolerance = tolerance;

    write(e);
}

bool structuredLogRotationSelfTest(std::string* summary)
{
    bool ok = true;
    std::string report;
    const auto expect = [&](bool condition, const char* label) {
        report += std::string(condition ? "PASS " : "FAIL ") + label + "\n";
        ok = ok && condition;
    };

    std::error_code ec;
    const std::filesystem::path dir =
        std::filesystem::temp_directory_path(ec) /
        ("mimita-journal-rotation-" + std::to_string(GetCurrentProcessId()));
    if (ec) { if (summary) *summary = "FAIL temp directory\n"; return false; }
    std::filesystem::remove_all(dir, ec);
    std::filesystem::create_directories(dir, ec);
    const std::filesystem::path active = dir / "events.jsonl";
    {
        FILE* seed = fopen(active.string().c_str(), "wb");
        if (!seed) { if (summary) *summary = "FAIL seed file\n"; return false; }
        fputs("{\"event\":\"one\"}\n{\"event\":\"two\"}\n", seed);
        fclose(seed);
    }

    FILE* file = fopen(active.string().c_str(), "ab");
    expect(file != nullptr, "active journal opens");
    SharedLogQuotaState state{};
    auto* entry = quotaFileEntry(state, active.string());
    const bool rotated = file && rotateActiveSegment(file, active.string(), state, entry);
    expect(rotated, "rotation seals the active journal");
    const std::filesystem::path sealed = dir / "events-0001.jsonl";
    expect(std::filesystem::is_regular_file(sealed, ec), "sealed segment exists");
    expect(std::filesystem::file_size(active, ec) == 0, "active journal is truncated");
    expect(state.segmentGeneration == 1, "generation advanced after rotation");
    expect(state.nextSegmentIndex == 2, "next segment index advanced");
    if (file) {
        fputs("{\"event\":\"three\"}\n", file);
        fflush(file);
        fclose(file);
    }
    expect(std::filesystem::file_size(active, ec) > 0, "new records stay in active journal");
    expect(runHasJournalSegment(dir), "reader recognizes segmented runs");
    std::filesystem::remove_all(dir, ec);

    if (summary) *summary = report;
    return ok;
}
