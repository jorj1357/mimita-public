#include "perf/perf.h"
#include "perf/perf-accounting.h"
#include "perf/perf-report-state.h"
#include "perf/perf-spike.h"
#include "perf/perf-gpu.h"
#include "perf/perf-frame.h"
#include "debug/structured-log.h"
#include "game/hot-status-tips.h"
#include "game/resident-state-module.h"
#include "network/multiplayer-context.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <vector>
#include <fstream>
#include <filesystem>

// Rule R-PERF-SCOPE-THREAD-01: frame scope capture is owned by the thread
// that begins the frame, even when a listen-server thread shares the process.
void perfBindScopeThreadToCurrent();
#include <cstdlib>
#ifdef _WIN32
#include <windows.h>
#endif
#include <GLFW/glfw3.h>

#include "video/frame-pacer.h"
#include "world/streamed-world-layer.h"
#include "gui/ui-system.h"
#include "debug/debug-log.h"

extern FramePacer gFramePacer;

PerfState gState;
PerfFrameAccounting gPerfFrameAccounting;

namespace {
int gReportMode = 0;
int gLastReportMode = 2;
uint32_t gReportSampleMs = 1000;
}

int Perf::reportMode() { return gReportMode; }

void Perf::setReportMode(int mode)
{
    if (mode < 0) mode = 0;
    if (mode > 3) mode = 3;
    gReportMode = mode;
    if (mode > 0)
        gLastReportMode = mode;
    gState.showPerfReport = mode > 0;
    if (mode > 0) {
        gState.maxFrameTimeMs = 0.0;
        gState.maxPhysicsMs = 0.0;
        gState.maxEntityPhysicsMs = 0.0;
        gState.maxRenderingMs = 0.0;
    }
}

uint32_t Perf::reportSampleMs() { return gReportSampleMs; }

void Perf::setReportSampleMs(uint32_t ms)
{
    if (ms < 100) ms = 100;
    if (ms > 10000) ms = 10000;
    gReportSampleMs = ms;
}

static uint64_t nowUs()
{
    using namespace std::chrono;
    return (uint64_t)duration_cast<microseconds>(
        steady_clock::now().time_since_epoch()).count();
}

namespace {

void emitBenchmarkSummary()
{
    if (gState.benchmarkFrameTimes.empty())
        return;

    const double budget240Ms = 1000.0 / 240.0;
    const double budget999Ms = 1000.0 / 999.0;
    const double configuredTargetMs = gPerfBudget.targetFps > 0
        ? 1000.0 / static_cast<double>(gPerfBudget.targetFps) : 0.0;
    const double durationS = std::max(
        1.0e-6, (static_cast<double>(nowUs()) - gState.benchmarkStartWall) /
                    1.0e6);
    std::vector<double> sorted = gState.benchmarkFrameTimes;
    std::sort(sorted.begin(), sorted.end());

    auto percentile = [&](double p) -> double {
        if (sorted.empty())
            return 0.0;
        const size_t index = std::min(
            sorted.size() - 1,
            static_cast<size_t>(p * static_cast<double>(sorted.size() - 1)));
        return sorted[index];
    };

    uint64_t framesOver240 = 0;
    uint64_t framesOver999 = 0;
    uint64_t framesOverConfigured = 0;
    uint64_t framesAtOrAbove240 = 0;
    double sumMs = 0.0;
    for (double ms : gState.benchmarkFrameTimes) {
        sumMs += ms;
        if (ms > budget240Ms) ++framesOver240;
        else ++framesAtOrAbove240;
        if (ms > budget999Ms) ++framesOver999;
        if (configuredTargetMs > 0.0 && ms > configuredTargetMs)
            ++framesOverConfigured;
    }
    const uint64_t frames = static_cast<uint64_t>(
        gState.benchmarkFrameTimes.size());
    const double maxMs = sorted.back();
    const double minFps = maxMs > 0.0 ? 1000.0 / maxMs : 0.0;
    const double percentAtOrAbove240 =
        100.0 * static_cast<double>(framesAtOrAbove240) /
        static_cast<double>(std::max<uint64_t>(1, frames));

    StreamedWorldLayer& layer = StreamedWorldLayer::instance();
    const uint64_t installedNow = layer.chunksInstalledTotal();
    const uint64_t removedNow = layer.chunksRemovedTotal();
    const uint64_t installed = installedNow >= gState.benchmarkChunksInstalledStart
        ? installedNow - gState.benchmarkChunksInstalledStart : installedNow;
    const uint64_t removed = removedNow >= gState.benchmarkChunksRemovedStart
        ? removedNow - gState.benchmarkChunksRemovedStart : removedNow;

    nlohmann::json fields = {
        {"label", gState.benchmarkLabel},
        {"frames", frames},
        {"duration_s", durationS},
        {"target_fps", gPerfBudget.targetFps},
        {"frame_cap", gFramePacer.maxFrames()},
        {"budget_ms", budget240Ms},
        {"configured_budget_ms", configuredTargetMs},
        {"frame_min_ms", sorted.front()},
        {"frame_avg_ms", sumMs / static_cast<double>(std::max<uint64_t>(1, frames))},
        {"frame_max_ms", maxMs},
        {"frame_p50_ms", percentile(0.50)},
        {"frame_p95_ms", percentile(0.95)},
        {"frame_p99_ms", percentile(0.99)},
        {"min_fps", minFps},
        {"avg_fps", 1000.0 * static_cast<double>(frames) / (durationS * 1000.0)},
        {"frames_over_240_budget", framesOver240},
        {"frames_at_or_above_240", framesAtOrAbove240},
        {"percent_at_or_above_240", percentAtOrAbove240},
        {"frames_over_999_budget", framesOver999},
        {"frames_over_configured_budget", framesOverConfigured},
        {"start_frame", gState.benchmarkStartFrame},
        {"end_frame", static_cast<uint32_t>(gState.frameNumber)},
        {"loaded_chunks_start", gState.benchmarkLoadedChunksStart},
        {"loaded_chunks_end", layer.lastLoadedChunkCount()},
        {"max_loaded_chunks", gState.benchmarkMaxLoadedChunks},
        {"collided_chunks_end", layer.collidedChunkCount()},
        {"collision_revision", layer.collisionRevision()},
        {"collision_triangles", layer.collisionTriangleCount()},
        {"chunks_added", installed},
        {"chunks_removed", removed},
        {"collision_rebuild_last_ms", layer.lastCollisionRebuildMs()},
        {"collision_rebuild_max_ms", layer.maxCollisionRebuildMs()},
        {"loaded_collision_match_all",
         gState.benchmarkCollisionMismatchFrames == 0},
        {"collision_mismatch_frames", gState.benchmarkCollisionMismatchFrames},
        {"violation_count", gState.benchmarkViolationTimes.size()},
        {"first_violation_frame",
         gState.benchmarkViolationFrames.empty()
             ? 0u : gState.benchmarkViolationFrames.front()},
        {"first_violation_ms",
         gState.benchmarkViolationTimes.empty()
             ? 0.0 : gState.benchmarkViolationTimes.front()}};

    StructuredLogger::instance().writeEvent(
        StructuredCategory::Performance, StructuredLevel::Important,
        "performance.benchmark.summary", gState.benchmarkLabel,
        "labeled all-frame performance benchmark summary", 0, fields,
        __FILE__, __LINE__, __FUNCTION__);

    gState.benchmarkFrameTimes.clear();
    gState.benchmarkFrameNumbers.clear();
    gState.benchmarkViolationTimes.clear();
    gState.benchmarkViolationFrames.clear();
}

} // namespace

PerfState& Perf::state() { return gState; }

void Perf::setDeepProfiling(bool enabled)
{
    gState.deepProfiling = enabled;
    PerfGpu::setEnabled(enabled);
    Debug::log(Debug::Category::General,
        "[PERF] deep profiling %s; GPU timer queries %s\n",
        enabled ? "ON" : "OFF", enabled ? "ON" : "OFF");
}

bool Perf::deepProfiling()
{
    return gState.deepProfiling;
}

void Perf::logDetailedSubsystemStats()
{
    if (!gState.deepProfiling)
        return;

    const RenderPerfStats& r = gState.renderPerf;
    const ReplayPerfStats& p = gState.replayPerf;
    const AudioPerfStats& a = gState.audioPerf;

    Debug::logThrottled(Debug::Category::Render, "perf-render-detail", 1.0f,
        "[PERF][RENDER] world batches=%u submitted=%u skipped=%u drawCalls=%u textureBinds=%u "
        "vertices=%llu triangles=%llu actors(local=%u remotePlayers=%u remoteNpcs=%u npcs=%u) "
        "effects(parts=%u ghosts=%u persistent=%u bursts=%u) culling=%u\n",
        r.worldBatches, r.worldSubmittedBatches, r.worldSkippedBatches, r.worldDrawCalls,
        r.worldTextureBinds, (unsigned long long)r.worldVertices,
        (unsigned long long)r.worldTriangles, r.actorLocal,
        r.actorRemotePlayers, r.actorRemoteNpcs, r.actorNpcs,
        r.effectParts, r.deathGhosts, r.persistentPhysics, r.hitBursts,
        r.worldBackfaceCulling);

    Debug::logThrottled(Debug::Category::Replay, "perf-replay-detail", 1.0f,
        "[PERF][REPLAY] visited=%u stored=%u unchanged=%u identityLookups=%u "
        "identityChanges=%u bodyParts=%u effects=%u sounds=%u killfeeds=%u "
        "sceneFrames=%u vectorGrows=%u avatarCacheHits=%u avatarCacheMisses=%u deferred=%u\n",
        p.actorsVisited, p.actorsStored, p.actorsUnchanged,
        p.identityLookups, p.identityChanges, p.bodyPartsVisited,
        p.bodyPartsCaptured, p.effectsRecorded, p.soundsRecorded,
        p.killfeedsRecorded, p.sceneFramesCommitted, p.vectorCapacityGrowths,
        p.avatarCacheHits, p.avatarCacheMisses, p.actorsDeferred);

    Debug::logThrottled(Debug::Category::Audio, "perf-audio-detail", 1.0f,
        "[PERF][AUDIO] requested=%u started=%u rejected=%u cacheHits=%u "
        "cacheMisses=%u decoderFailures=%u soundInitFailures=%u active=%u cleaned=%u\n",
        a.soundsRequested, a.soundsStarted, a.soundsRejected,
        a.cacheHits, a.cacheMisses, a.decoderFailures, a.soundInitFailures,
        a.activeVoices, a.voicesCleaned);

    static uint64_t lastSummaryUs = 0;
    const uint64_t now = nowUs();
    if (now - lastSummaryUs < 1000000)
        return;
    lastSummaryUs = now;

    const PerfTimes& t = gState.current;
    const PerfTimes& c = gState.children;
    double accountedMs = (t.input - c.input) + (t.setup - c.setup) +
        (t.audio - c.audio) + (t.state - c.state) + (t.camera - c.camera) +
        (t.combat - c.combat) + (t.ui - c.ui) + (t.replay - c.replay) +
        (t.networking - c.networking) + (t.rendering - c.rendering) +
        (t.swapTime - c.swapTime) + (t.sleepTime - c.sleepTime);
    const double frameMs = gState.lastFrameTimeMs;
    uint64_t replayAllocations = 0;
    for (int i = 0; i < gPerfScopeCount; ++i) {
        const char* label = gPerfScopes[i].label;
        if (label && std::strncmp(label, "Replay", 6) == 0)
            replayAllocations += gPerfScopes[i].allocCount;
    }

    char message[4096];
    std::snprintf(message, sizeof(message),
        "frame=%d mode=deep cpuFrameMs=%.3f gpuFrameMs=%.3f "
        "worldBatches=%u worldSubmitted=%u worldCulled=%u "
        "worldVertices=%llu worldTriangles=%llu "
        "shadowBatches=%u shadowCpuMs=%.3f shadowGpuMs=%.3f "
        "actors=%u effects=%u replayActors=%u replayAllocations=%llu "
        "networkMs=%.3f swapMs=%.3f unaccountedMs=%.3f",
        gState.frameNumber, frameMs, PerfGpu::lastCompletedFrameMs(),
        r.worldBatches, r.worldSubmittedBatches, r.worldSkippedBatches,
        (unsigned long long)r.worldVertices, (unsigned long long)r.worldTriangles,
        r.shadowBatches, t.shadowRender - c.shadowRender,
        PerfGpu::lastCompletedRegionMs("GPU::Shadows"),
        r.actorLocal + r.actorRemotePlayers + r.actorRemoteNpcs + r.actorNpcs,
        r.effectParts + r.deathGhosts + r.persistentPhysics + r.hitBursts,
        p.actorsVisited, (unsigned long long)replayAllocations,
        t.networking - c.networking, t.swapTime - c.swapTime,
        std::max(0.0, frameMs - accountedMs));

    if (StructuredLogger::instance().shouldLog(StructuredCategory::Performance,
                                                StructuredLevel::Verbose)) {
        StructuredLogger::Entry entry;
        entry.category = StructuredCategory::Performance;
        entry.level = StructuredLevel::Verbose;
        entry.eventId = "PERFORMANCE_SUMMARY";
        entry.reason = "One-second performance summary";
        entry.sourceFile = __FILE__;
        entry.sourceLine = __LINE__;
        entry.functionName = "Perf::logDetailedSubsystemStats";
        entry.frame = static_cast<uint32_t>(gState.frameNumber);
        entry.message = message;
        StructuredLogger::instance().write(entry);
    }
}

static void finalizeFrameAccounting(PerfState& s)
{
    const double cycleMs = (double)gFramePacer.frameTimeMs();
    if (cycleMs <= 0.0 || s.lastFrameTimeMs <= 0.0)
        return;
    if (gPerfScopeCount <= 0)
        return;

    PerfFrameAccounting next;
    next.times = s.current;
    next.frameNumber = (std::uint32_t)s.frameNumber;
    next.frameMs = (double)s.lastFrameTimeMs;
    next.cycleMs = cycleMs;
    next.hostGapMs = std::max(0.0, cycleMs - next.frameMs);
    next.swapMs = s.current.swapTime;
    next.sleepMs = s.current.sleepTime;

    {
        static uint64_t lastServerSampleUs = 0;
        static uint32_t lastServerTick = 0;
        static double serverRxHz = 0.0;
        const uint64_t sampleNowUs = nowUs();
        const auto* ctx = mimita::game::mpContextPtr();
        const uint32_t serverTick = ctx ? ctx->latestServerTick : 0;
        if (lastServerSampleUs == 0) {
            lastServerSampleUs = sampleNowUs;
            lastServerTick = serverTick;
        }
        const uint64_t elapsedUs = sampleNowUs - lastServerSampleUs;
        if (elapsedUs >= 1000000ull) {
            if (ctx && ctx->active && lastServerTick > 0 &&
                serverTick >= lastServerTick) {
                serverRxHz = (double)(serverTick - lastServerTick) /
                    (double)elapsedUs * 1000000.0;
            } else {
                serverRxHz = 0.0;
            }
            lastServerTick = serverTick;
            lastServerSampleUs = sampleNowUs;
        }
        next.serverRxHz = serverRxHz;
        next.serverTick = serverTick;
        next.serverValid = ctx && ctx->active;
        next.serverStale = ctx && ctx->active &&
            ctx->lastHeardServerMs > 0 &&
            sampleNowUs / 1000ull > ctx->lastHeardServerMs + 2000ull;
        next.serverActualValid = false;

        const std::string generation =
            mimita::game::HotStatusTips::instance().currentGeneration();
        std::snprintf(next.publishedGeneration,
                      sizeof(next.publishedGeneration), "%s",
                      generation.c_str());
    }

    double childSum[MAX_SCOPES_PER_FRAME] = {};
    for (int i = 0; i < gPerfScopeCount; ++i) {
        const int parent = gPerfScopes[i].parentIndex;
        if (parent >= 0 && parent < gPerfScopeCount) {
            childSum[parent] +=
                (double)gPerfScopes[i].cyclesInclusive / 1000000.0;
        }
    }

    for (int i = 0; i < gPerfScopeCount; ++i) {
        const PerfScopeCapture& cap = gPerfScopes[i];
        if (cap.parentIndex < 0 && !cap.crossedBoundary && cap.label &&
            std::strncmp(cap.label, "EngineTick::", 12) == 0) {
            next.rootAccountedMs +=
                (double)cap.cyclesInclusive / 1000000.0;
        }
    }
    next.unaccountedMs = std::max(0.0, next.frameMs - next.rootAccountedMs);

    for (int i = 0; i < gPerfScopeCount; ++i) {
        const PerfScopeCapture& cap = gPerfScopes[i];
        if (!cap.label || cap.crossedBoundary ||
            std::strcmp(cap.label, "ProfilerOverhead") == 0)
            continue;
        const double inclMs = (double)cap.cyclesInclusive / 1000000.0;
        if (std::strcmp(cap.label, "Perf::Overlay") == 0)
            next.overlayMs = inclMs;
        double selfMs = inclMs - childSum[i];
        if (selfMs < 0.0)
            selfMs = 0.0;
        // Exact total over every scope, before any list cap, so the remainder
        // (otherMs) is always known even when the list is truncated.
        next.selfTotalMs += selfMs;
        if (selfMs <= 0.001)
            continue;
        if (next.scopeCount >= PerfFrameAccounting::kMaxScopes &&
            selfMs <= next.scopes[PerfFrameAccounting::kMaxScopes - 1].selfMs) {
            ++next.droppedScopes;
            next.droppedSelfMs += selfMs;
            continue;
        }

        int depth = 0;
        int parent = cap.parentIndex;
        while (parent >= 0 && depth < 32) {
            ++depth;
            parent = gPerfScopes[parent].parentIndex;
        }

        PerfAccountedScope entry;
        std::snprintf(entry.label, sizeof(entry.label), "%s", cap.label);
        entry.selfMs = selfMs;
        entry.inclMs = inclMs;
        entry.depth = depth;

        int pos = next.scopeCount < PerfFrameAccounting::kMaxScopes
            ? next.scopeCount : PerfFrameAccounting::kMaxScopes - 1;
        while (pos > 0 && next.scopes[pos - 1].selfMs < selfMs) {
            next.scopes[pos] = next.scopes[pos - 1];
            --pos;
        }
        next.scopes[pos] = entry;
        if (next.scopeCount < PerfFrameAccounting::kMaxScopes)
            ++next.scopeCount;
    }

    // selfTotalMs is complete only after the loop above.
    next.otherMs = std::max(0.0, next.frameMs - next.selfTotalMs);
    next.valid = true;
    gPerfFrameAccounting = next;

    static uint64_t lastLogUs = 0;
    const uint64_t now = nowUs();
    if ((gReportMode > 0 || s.showPerfReport || s.deepProfiling) &&
        now - lastLogUs >= 1000000ull) {
        lastLogUs = now;
        nlohmann::json top = nlohmann::json::array();
        for (int i = 0; i < next.scopeCount && i < 8; ++i) {
            top.push_back({{"name", next.scopes[i].label},
                           {"self_ms", next.scopes[i].selfMs},
                           {"incl_ms", next.scopes[i].inclMs}});
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Performance, StructuredLevel::Important,
            "performance.report", "performance",
            "1s completed-frame performance report", next.frameNumber,
            {{"mode", gReportMode},
             {"cycle_ms", next.cycleMs},
             {"host_gap_ms", next.hostGapMs},
             {"frame_ms", next.frameMs},
             {"root_accounted_ms", next.rootAccountedMs},
             {"unaccounted_ms", next.unaccountedMs},
             {"scope_self_total_ms", next.selfTotalMs},
             {"other_ms", next.otherMs},
             {"dropped_scopes", next.droppedScopes},
             {"dropped_self_ms", next.droppedSelfMs},
             {"swap_ms", next.swapMs},
             {"sleep_ms", next.sleepMs},
             {"overlay_ms", next.overlayMs},
             {"server_rx_hz", next.serverRxHz},
             {"server_actual_hz",
              next.serverActualValid ? next.serverActualHz : 0.0},
             {"server_actual_valid", next.serverActualValid},
             {"server_tick", next.serverTick},
             {"server_valid", next.serverValid},
             {"server_stale", next.serverStale},
             {"published_generation", next.publishedGeneration},
             {"focused", []() {
                 HWND h = GetForegroundWindow();
                 if (!h) return 0;
                 DWORD pid = 0;
                 GetWindowThreadProcessId(h, &pid);
                 return pid == GetCurrentProcessId() ? 1 : 0;
             }()},
             {"scopes", top}},
            __FILE__, __LINE__, "Perf::finalizeFrameAccounting");
    }
}

void Perf::beginFrame()
{
    perfBindScopeThreadToCurrent();
    static bool budgetConfigLoaded = false;
    if (!budgetConfigLoaded) {
        perfLoadBudgetConfig();
        budgetConfigLoaded = true;
    }

    PerfState& s = gState;
    finalizeFrameAccounting(s);
    s.allocationsThisFrame = 0;
    s.assetLoadsThisFrame = 0;
    s.renderPerf = RenderPerfStats{};
    s.replayPerf = ReplayPerfStats{};
    s.audioPerf = AudioPerfStats{};
    s.current = PerfTimes{};
    s.children = PerfTimes{};
    s.npcProfileCount = 0;
    s.timerStackDepth = 0;
    s.queryRecordCount = 0;
    s.dupTrackerCount = 0;
    s.largeAabbAlert = {};
    // Update frame ID for scope cross-frame detection
    gPerfCurrentFrameId = (uint32_t)(s.frameNumber + 1); // next frame
    // Reset scope array and mark frame boundary timestamp
    gPerfFrameStartCycles = std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    perfResetScopes();
    PerfGpu::beginFrame();

    // Assert: scope stack should be empty at frame start
    if (gPerfScopeStackDepth != 0) {
        Debug::warn(Debug::Category::General,
            "[PERF ASSERT] Scope stack not empty at beginFrame: depth=%d\n",
            gPerfScopeStackDepth);
        gPerfScopeStackDepth = 0;
    }
}

// ── String-based dispatch helpers ─────────────────────────────

static PerfTimes* sActiveTimes = nullptr;

void Perf::addTime(const char* name, double ms)
{
    PerfTimes& t = gState.current;
    if (std::strcmp(name, "Input") == 0)                        t.input += ms;
    else if (std::strcmp(name, "Setup") == 0)                   t.setup += ms;
    else if (std::strcmp(name, "Audio") == 0)                   t.audio += ms;
    else if (std::strcmp(name, "State") == 0)                   t.state += ms;
    else if (std::strcmp(name, "Replay") == 0)                  t.replay += ms;
    else if (std::strcmp(name, "ReplayTick") == 0)              t.replayTick += ms;
    else if (std::strcmp(name, "ReplaySeek") == 0)              t.replaySeek += ms;
    else if (std::strcmp(name, "ReplayInterp") == 0)            t.replayInterp += ms;
    else if (std::strcmp(name, "ReplayAudio") == 0)             t.replayAudio += ms;
    else if (std::strcmp(name, "ReplayCamera") == 0)            t.replayCamera += ms;
    else if (std::strcmp(name, "ReplayRender") == 0)            t.replayRender += ms;
    else if (std::strcmp(name, "ReplayGui") == 0)               t.replayGui += ms;
    else if (std::strcmp(name, "ReplayCollision") == 0)         t.replayCollision += ms;
    else if (std::strcmp(name, "ReplayEffects") == 0)           t.replayEffects += ms;
    else if (std::strcmp(name, "ReplayExport") == 0)            t.replayExport += ms;
    else if (std::strcmp(name, "Networking") == 0)              t.networking += ms;
    else if (std::strcmp(name, "Camera") == 0)                  t.camera += ms;
    else if (std::strcmp(name, "Combat") == 0)                  t.combat += ms;
    else if (std::strcmp(name, "UI") == 0)                      t.ui += ms;
    else if (std::strcmp(name, "ReplayHud") == 0)               t.replayHud += ms;
    else if (std::strcmp(name, "Menus") == 0)                   t.menus += ms;
    else if (std::strcmp(name, "DebugOverlay") == 0)            t.debugOverlay += ms;
    else if (std::strcmp(name, "Console") == 0)                 t.consoleTime += ms;
    else if (std::strcmp(name, "FontRender") == 0)              t.fontRender += ms;
    else if (std::strcmp(name, "TextLayout") == 0)              t.textLayout += ms;
    else if (std::strcmp(name, "Json") == 0)                    t.jsonTime += ms;
    else if (std::strcmp(name, "Physics") == 0)                 t.physics += ms;
    else if (std::strcmp(name, "Simulation") == 0)              t.simulation += ms;
    else if (std::strcmp(name, "PhysicsEntities") == 0)         t.entityPhysics += ms;
    else if (std::strcmp(name, "Destruction") == 0)             t.destruction += ms;
    else if (std::strcmp(name, "Collision") == 0)               t.collision += ms;
    else if (std::strcmp(name, "Movement") == 0)                t.movement += ms;
    else if (std::strcmp(name, "SweepSlide") == 0)              t.sweepSlide += ms;
    else if (std::strcmp(name, "Depenetration") == 0)           t.depenetration += ms;
    else if (std::strcmp(name, "GroundDetection") == 0)         t.groundDetection += ms;
    else if (std::strcmp(name, "ChunkQuery") == 0)              t.chunkQuery += ms;
    else if (std::strcmp(name, "Broadphase") == 0)              t.broadphase += ms;
    else if (std::strcmp(name, "Narrowphase") == 0)             t.narrowphase += ms;
    else if (std::strcmp(name, "TriangleTests") == 0)           t.triangleTests += ms;
    else if (std::strcmp(name, "CharVsWorld") == 0)             t.charVsWorld += ms;
    else if (std::strcmp(name, "CharVsChar") == 0)              t.charVsChar += ms;
    else if (std::strcmp(name, "WeaponCollisions") == 0)        t.weaponCollisions += ms;
    else if (std::strcmp(name, "NpcUpdate") == 0)               t.npcUpdate += ms;
    else if (std::strcmp(name, "NpcThink") == 0)                t.npcThink += ms;
    else if (std::strcmp(name, "NpcPathfinding") == 0)          t.npcPathfinding += ms;
    else if (std::strcmp(name, "NpcTargetAcq") == 0)            t.npcTargetAcq += ms;
    else if (std::strcmp(name, "NpcVision") == 0)               t.npcVision += ms;
    else if (std::strcmp(name, "NpcMovement") == 0)             t.npcMovement += ms;
    else if (std::strcmp(name, "NpcWeapon") == 0)               t.npcWeapon += ms;
    else if (std::strcmp(name, "NpcCombat") == 0)               t.npcCombat += ms;
    else if (std::strcmp(name, "NpcCollision") == 0)            t.npcCollision += ms;
    else if (std::strcmp(name, "NpcAnimation") == 0)            t.npcAnimation += ms;
    else if (std::strcmp(name, "NpcRender") == 0)               t.npcRender += ms;
    else if (std::strcmp(name, "NpcSpawn") == 0)                t.npcSpawn += ms;
    else if (std::strcmp(name, "AI") == 0)                      t.npcAi += ms;
    else if (std::strcmp(name, "Weapons") == 0)                 t.weapons += ms;
    else if (std::strcmp(name, "Projectiles") == 0)             t.projectiles += ms;
    else if (std::strcmp(name, "ProjectileCollision") == 0)     t.projectileCollision += ms;
    else if (std::strcmp(name, "ProjectileExplosion") == 0)     t.projectileExplosion += ms;
    else if (std::strcmp(name, "Shotgun") == 0)                 t.shotgun += ms;
    else if (std::strcmp(name, "HitFX") == 0)                   t.hitfxTotal += ms;
    else if (std::strcmp(name, "HitFXSpawn") == 0)              t.hitfxSpawn += ms;
    else if (std::strcmp(name, "HitFXUpdate") == 0)             t.hitfxUpdate += ms;
    else if (std::strcmp(name, "ParticleSpawn") == 0)           t.particleSpawn += ms;
    else if (std::strcmp(name, "Respawn") == 0)                 t.respawn += ms;
    else if (std::strcmp(name, "NpcSpawnTime") == 0)            t.npcSpawnTime += ms;
    else if (std::strcmp(name, "NpcDestroyTime") == 0)          t.npcDestroyTime += ms;
    else if (std::strcmp(name, "AudioTime") == 0)               t.audioTime += ms;
    else if (std::strcmp(name, "Particles") == 0)               t.particles += ms;
    else if (std::strcmp(name, "DamageNumbers") == 0)           t.damageNumbers += ms;
    else if (std::strcmp(name, "Blood") == 0)                   t.blood += ms;
    else if (std::strcmp(name, "Rendering") == 0)               t.rendering += ms;
    else if (std::strcmp(name, "ShadowRender") == 0)            t.shadowRender += ms;
    else if (std::strcmp(name, "PostFX") == 0)                  t.postFX += ms;
    else if (std::strcmp(name, "GpuSubmit") == 0)               t.gpuSubmit += ms;
    else if (std::strcmp(name, "BufferUploads") == 0)           t.bufferUploads += ms;
    else if (std::strcmp(name, "TextureUploads") == 0)          t.textureUploads += ms;
    else if (std::strcmp(name, "VboUpdates") == 0)              t.vboUpdates += ms;
    else if (std::strcmp(name, "DrawCalls") == 0)               t.drawCalls += ms;
    else if (std::strcmp(name, "WorldRender") == 0)             t.worldRender += ms;
    else if (std::strcmp(name, "PlayerRender") == 0)            t.playerRender += ms;
    else if (std::strcmp(name, "WeaponRender") == 0)            t.weaponRender += ms;
    else if (std::strcmp(name, "EffectRender") == 0)            t.effectRender += ms;
    else if (std::strcmp(name, "Healthbars") == 0)              t.healthbars += ms;
    else if (std::strcmp(name, "Crosshair") == 0)               t.crosshair += ms;
    else if (std::strcmp(name, "Killfeed") == 0)                t.killfeed += ms;
    else if (std::strcmp(name, "MapTraversal") == 0)            t.mapTraversal += ms;
    else if (std::strcmp(name, "WorldCulling") == 0)            t.worldCulling += ms;
    else if (std::strcmp(name, "MemoryAlloc") == 0)             t.memoryAlloc += ms;
    else if (std::strcmp(name, "StringFormat") == 0)            t.stringFormat += ms;
    else if (std::strcmp(name, "FileIO") == 0)                  t.fileIO += ms;
    else if (std::strcmp(name, "DebugLogging") == 0)            t.debugLogging += ms;
    else if (std::strcmp(name, "FrameOverhead") == 0)           t.frameOverhead += ms;
    else if (std::strcmp(name, "Sleep") == 0 ||
             std::strcmp(name, "FramePacing::PacerSleep") == 0) t.sleepTime += ms;
    else if (std::strcmp(name, "Swap") == 0 ||
             std::strcmp(name, "FramePacing::BeforeSwap") == 0) t.swapTime += ms;
    else if (std::strcmp(name, "Terminal") == 0)                t.terminalTime += ms;
    else if (std::strcmp(name, "Menus") == 0)                   t.menusTime += ms;
    else if (std::strcmp(name, "DevOverlay") == 0)              t.devOverlay += ms;
    else if (std::strcmp(name, "Diag") == 0)                    t.diagTime += ms;
    t.total += ms;
}

void Perf::addChildTime(const char* name, double ms)
{
    PerfTimes& c = gState.children;
    if (std::strcmp(name, "Input") == 0)                        c.input += ms;
    else if (std::strcmp(name, "Setup") == 0)                   c.setup += ms;
    else if (std::strcmp(name, "Audio") == 0)                   c.audio += ms;
    else if (std::strcmp(name, "State") == 0)                   c.state += ms;
    else if (std::strcmp(name, "Replay") == 0)                  c.replay += ms;
    else if (std::strcmp(name, "ReplayTick") == 0)              c.replayTick += ms;
    else if (std::strcmp(name, "ReplaySeek") == 0)              c.replaySeek += ms;
    else if (std::strcmp(name, "ReplayInterp") == 0)            c.replayInterp += ms;
    else if (std::strcmp(name, "ReplayAudio") == 0)             c.replayAudio += ms;
    else if (std::strcmp(name, "ReplayCamera") == 0)            c.replayCamera += ms;
    else if (std::strcmp(name, "ReplayRender") == 0)            c.replayRender += ms;
    else if (std::strcmp(name, "ReplayGui") == 0)               c.replayGui += ms;
    else if (std::strcmp(name, "ReplayCollision") == 0)         c.replayCollision += ms;
    else if (std::strcmp(name, "ReplayEffects") == 0)           c.replayEffects += ms;
    else if (std::strcmp(name, "ReplayExport") == 0)            c.replayExport += ms;
    else if (std::strcmp(name, "Networking") == 0)              c.networking += ms;
    else if (std::strcmp(name, "Camera") == 0)                  c.camera += ms;
    else if (std::strcmp(name, "Combat") == 0)                  c.combat += ms;
    else if (std::strcmp(name, "UI") == 0)                      c.ui += ms;
    else if (std::strcmp(name, "Physics") == 0 ||
             std::strcmp(name, "Simulation") == 0)              c.physics += ms;
    else if (std::strcmp(name, "Collision") == 0)               c.collision += ms;
    else if (std::strcmp(name, "Movement") == 0)                c.movement += ms;
    else if (std::strcmp(name, "SweepSlide") == 0)              c.sweepSlide += ms;
    else if (std::strcmp(name, "Depenetration") == 0)           c.depenetration += ms;
    else if (std::strcmp(name, "GroundDetection") == 0)         c.groundDetection += ms;
    else if (std::strcmp(name, "ChunkQuery") == 0)              c.chunkQuery += ms;
    else if (std::strcmp(name, "Broadphase") == 0)              c.broadphase += ms;
    else if (std::strcmp(name, "Narrowphase") == 0)             c.narrowphase += ms;
    else if (std::strcmp(name, "TriangleTests") == 0)           c.triangleTests += ms;
    else if (std::strcmp(name, "CharVsWorld") == 0)             c.charVsWorld += ms;
    else if (std::strcmp(name, "CharVsChar") == 0)              c.charVsChar += ms;
    else if (std::strcmp(name, "WeaponCollisions") == 0)        c.weaponCollisions += ms;
    else if (std::strcmp(name, "NpcUpdate") == 0)               c.npcUpdate += ms;
    else if (std::strcmp(name, "NpcThink") == 0)                c.npcThink += ms;
    else if (std::strcmp(name, "NpcPathfinding") == 0)          c.npcPathfinding += ms;
    else if (std::strcmp(name, "NpcTargetAcq") == 0)            c.npcTargetAcq += ms;
    else if (std::strcmp(name, "NpcVision") == 0)               c.npcVision += ms;
    else if (std::strcmp(name, "NpcMovement") == 0)             c.npcMovement += ms;
    else if (std::strcmp(name, "NpcWeapon") == 0)               c.npcWeapon += ms;
    else if (std::strcmp(name, "NpcCombat") == 0)               c.npcCombat += ms;
    else if (std::strcmp(name, "NpcCollision") == 0)            c.npcCollision += ms;
    else if (std::strcmp(name, "NpcAnimation") == 0)            c.npcAnimation += ms;
    else if (std::strcmp(name, "NpcRender") == 0)               c.npcRender += ms;
    else if (std::strcmp(name, "NpcSpawn") == 0)                c.npcSpawn += ms;
    else if (std::strcmp(name, "AI") == 0)                      c.npcAi += ms;
    else if (std::strcmp(name, "Weapons") == 0)                 c.weapons += ms;
    else if (std::strcmp(name, "Projectiles") == 0)             c.projectiles += ms;
    else if (std::strcmp(name, "ProjectileCollision") == 0)     c.projectileCollision += ms;
    else if (std::strcmp(name, "ProjectileExplosion") == 0)     c.projectileExplosion += ms;
    else if (std::strcmp(name, "Shotgun") == 0)                 c.shotgun += ms;
    else if (std::strcmp(name, "HitFX") == 0)                   c.hitfxTotal += ms;
    else if (std::strcmp(name, "HitFXSpawn") == 0)              c.hitfxSpawn += ms;
    else if (std::strcmp(name, "HitFXUpdate") == 0)             c.hitfxUpdate += ms;
    else if (std::strcmp(name, "ParticleSpawn") == 0)           c.particleSpawn += ms;
    else if (std::strcmp(name, "Respawn") == 0)                 c.respawn += ms;
    else if (std::strcmp(name, "NpcSpawnTime") == 0)            c.npcSpawnTime += ms;
    else if (std::strcmp(name, "NpcDestroyTime") == 0)          c.npcDestroyTime += ms;
    else if (std::strcmp(name, "AudioTime") == 0)               c.audioTime += ms;
    else if (std::strcmp(name, "Particles") == 0)               c.particles += ms;
    else if (std::strcmp(name, "DamageNumbers") == 0)           c.damageNumbers += ms;
    else if (std::strcmp(name, "Blood") == 0)                   c.blood += ms;
    else if (std::strcmp(name, "Rendering") == 0)               c.rendering += ms;
    else if (std::strcmp(name, "ShadowRender") == 0)            c.shadowRender += ms;
    else if (std::strcmp(name, "PostFX") == 0)                  c.postFX += ms;
    else if (std::strcmp(name, "GpuSubmit") == 0)               c.gpuSubmit += ms;
    else if (std::strcmp(name, "BufferUploads") == 0)           c.bufferUploads += ms;
    else if (std::strcmp(name, "TextureUploads") == 0)          c.textureUploads += ms;
    else if (std::strcmp(name, "VboUpdates") == 0)              c.vboUpdates += ms;
    else if (std::strcmp(name, "DrawCalls") == 0)               c.drawCalls += ms;
    else if (std::strcmp(name, "WorldRender") == 0)             c.worldRender += ms;
    else if (std::strcmp(name, "PlayerRender") == 0)            c.playerRender += ms;
    else if (std::strcmp(name, "WeaponRender") == 0)            c.weaponRender += ms;
    else if (std::strcmp(name, "EffectRender") == 0)            c.effectRender += ms;
    else if (std::strcmp(name, "Healthbars") == 0)              c.healthbars += ms;
    else if (std::strcmp(name, "Crosshair") == 0)               c.crosshair += ms;
    else if (std::strcmp(name, "Killfeed") == 0)                c.killfeed += ms;
    else if (std::strcmp(name, "MapTraversal") == 0)            c.mapTraversal += ms;
    else if (std::strcmp(name, "WorldCulling") == 0)            c.worldCulling += ms;
    else if (std::strcmp(name, "MemoryAlloc") == 0)             c.memoryAlloc += ms;
    else if (std::strcmp(name, "StringFormat") == 0)            c.stringFormat += ms;
    else if (std::strcmp(name, "FileIO") == 0)                  c.fileIO += ms;
    else if (std::strcmp(name, "DebugLogging") == 0)            c.debugLogging += ms;
    else if (std::strcmp(name, "FrameOverhead") == 0)           c.frameOverhead += ms;
    else if (std::strcmp(name, "Sleep") == 0 ||
             std::strcmp(name, "FramePacing::PacerSleep") == 0) c.sleepTime += ms;
    else if (std::strcmp(name, "Swap") == 0 ||
             std::strcmp(name, "FramePacing::BeforeSwap") == 0) c.swapTime += ms;
    else if (std::strcmp(name, "Terminal") == 0)                c.terminalTime += ms;
    else if (std::strcmp(name, "Menus") == 0)                   c.menusTime += ms;
    else if (std::strcmp(name, "DevOverlay") == 0)              c.devOverlay += ms;
    else if (std::strcmp(name, "Diag") == 0)                    c.diagTime += ms;
}

// ── ScopedTimer with nesting support ──────────────────────────

Perf::ScopedTimer::ScopedTimer(const char* n)
    : name(n), startUs(nowUs())
{
    PerfState& s = gState;
    if (s.timerStackDepth < PerfState::MAX_TIMER_STACK) {
        s.timerStack[s.timerStackDepth].name = n;
        s.timerStack[s.timerStackDepth].startUs = startUs;
        s.timerStackDepth++;
    }
}

Perf::ScopedTimer::~ScopedTimer()
{
    PerfState& s = gState;
    uint64_t endUs = nowUs();
    double elapsedMs = (double)(endUs - startUs) / 1000.0;

    // Add to this category's inclusive time
    addTime(name, elapsedMs);

    // Pop from timer stack
    if (s.timerStackDepth > 0) {
        s.timerStackDepth--;
        // If there's a parent timer, add this child's time to parent's childTime
        if (s.timerStackDepth > 0) {
            addChildTime(s.timerStack[s.timerStackDepth - 1].name, elapsedMs);
        }
    }
}

double Perf::exclusive(const PerfTimes& t, const PerfTimes& c, const char* name)
{
    if (std::strcmp(name, "Input") == 0)             return t.input - c.input;
    if (std::strcmp(name, "Setup") == 0)             return t.setup - c.setup;
    if (std::strcmp(name, "Audio") == 0)             return t.audio - c.audio;
    if (std::strcmp(name, "State") == 0)             return t.state - c.state;
    if (std::strcmp(name, "Replay") == 0)            return t.replay - c.replay;
    if (std::strcmp(name, "Networking") == 0)        return t.networking - c.networking;
    if (std::strcmp(name, "Camera") == 0)            return t.camera - c.camera;
    if (std::strcmp(name, "Combat") == 0)            return t.combat - c.combat;
    if (std::strcmp(name, "UI") == 0)                return t.ui - c.ui;
    if (std::strcmp(name, "Physics") == 0)           return t.physics - c.physics;
    if (std::strcmp(name, "Collision") == 0)         return t.collision - c.collision;
    if (std::strcmp(name, "SweepSlide") == 0)        return t.sweepSlide - c.sweepSlide;
    if (std::strcmp(name, "Depenetration") == 0)     return t.depenetration - c.depenetration;
    if (std::strcmp(name, "GroundDetection") == 0)   return t.groundDetection - c.groundDetection;
    if (std::strcmp(name, "ChunkQuery") == 0)        return t.chunkQuery - c.chunkQuery;
    if (std::strcmp(name, "WeaponCollisions") == 0)  return t.weaponCollisions - c.weaponCollisions;
    if (std::strcmp(name, "NPC Update") == 0 ||
        std::strcmp(name, "NpcUpdate") == 0)         return t.npcUpdate - c.npcUpdate;
    if (std::strcmp(name, "NPC Pathfinding") == 0 ||
        std::strcmp(name, "NpcPathfinding") == 0)    return t.npcPathfinding - c.npcPathfinding;
    if (std::strcmp(name, "NPC Combat") == 0 ||
        std::strcmp(name, "NpcCombat") == 0)         return t.npcCombat - c.npcCombat;
    if (std::strcmp(name, "NPC Collision") == 0 ||
        std::strcmp(name, "NpcCollision") == 0)      return t.npcCollision - c.npcCollision;
    if (std::strcmp(name, "NpcRender") == 0)         return t.npcRender - c.npcRender;
    if (std::strcmp(name, "Weapons") == 0)           return t.weapons - c.weapons;
    if (std::strcmp(name, "Shotgun") == 0)           return t.shotgun - c.shotgun;
    if (std::strcmp(name, "HitFX") == 0)             return t.hitfxTotal - c.hitfxTotal;
    if (std::strcmp(name, "HitFXSpawn") == 0)        return t.hitfxSpawn - c.hitfxSpawn;
    if (std::strcmp(name, "HitFXUpdate") == 0)       return t.hitfxUpdate - c.hitfxUpdate;
    if (std::strcmp(name, "ParticleSpawn") == 0)     return t.particleSpawn - c.particleSpawn;
    if (std::strcmp(name, "Respawn") == 0)           return t.respawn - c.respawn;
    if (std::strcmp(name, "NpcSpawnTime") == 0)      return t.npcSpawnTime - c.npcSpawnTime;
    if (std::strcmp(name, "NpcDestroyTime") == 0)    return t.npcDestroyTime - c.npcDestroyTime;
    if (std::strcmp(name, "AudioTime") == 0)         return t.audioTime - c.audioTime;
    if (std::strcmp(name, "Particles") == 0)         return t.particles - c.particles;
    if (std::strcmp(name, "Rendering") == 0)         return t.rendering - c.rendering;
    if (std::strcmp(name, "WorldRender") == 0)       return t.worldRender - c.worldRender;
    if (std::strcmp(name, "PlayerRender") == 0)      return t.playerRender - c.playerRender;
    if (std::strcmp(name, "EffectRender") == 0)      return t.effectRender - c.effectRender;
    if (std::strcmp(name, "ShadowRender") == 0)      return t.shadowRender - c.shadowRender;
    if (std::strcmp(name, "PostFX") == 0)            return t.postFX - c.postFX;
    if (std::strcmp(name, "FrameOverhead") == 0)     return t.frameOverhead - c.frameOverhead;
    if (std::strcmp(name, "Sleep") == 0)             return t.sleepTime - c.sleepTime;
    if (std::strcmp(name, "Swap") == 0)              return t.swapTime - c.swapTime;
    if (std::strcmp(name, "Terminal") == 0)          return t.terminalTime - c.terminalTime;
    if (std::strcmp(name, "Menus") == 0)             return t.menusTime - c.menusTime;
    if (std::strcmp(name, "DevOverlay") == 0)        return t.devOverlay - c.devOverlay;
    if (std::strcmp(name, "Diag") == 0)              return t.diagTime - c.diagTime;
    return t.total - 0.0;
}

// ── Collision query recording ────────────────────────────────

void Perf::recordCollisionQuery(const char* caller, const char* reason,
    const char* entity, const char* object,
    const float* aabbMin, const float* aabbMax,
    int chunkCells, int triangles, double ms)
{
    PerfState& s = gState;
    if (s.queryRecordCount < PerfState::MAX_QUERY_RECORDS) {
        auto& q = s.queryRecords[s.queryRecordCount++];
        q.queryId = ++s.queryIdCounter;
        q.frame = s.frameNumber;
        std::strncpy(q.caller, caller ? caller : "Unknown", sizeof(q.caller) - 1);
        q.caller[sizeof(q.caller) - 1] = '\0';
        std::strncpy(q.reason, reason ? reason : "Unknown", sizeof(q.reason) - 1);
        q.reason[sizeof(q.reason) - 1] = '\0';
        std::strncpy(q.entity, entity ? entity : "Unknown", sizeof(q.entity) - 1);
        q.entity[sizeof(q.entity) - 1] = '\0';
        std::strncpy(q.object, object ? object : "Unknown", sizeof(q.object) - 1);
        q.object[sizeof(q.object) - 1] = '\0';
        q.aabbMin[0] = aabbMin ? aabbMin[0] : 0;
        q.aabbMin[1] = aabbMin ? aabbMin[1] : 0;
        q.aabbMin[2] = aabbMin ? aabbMin[2] : 0;
        q.aabbMax[0] = aabbMax ? aabbMax[0] : 0;
        q.aabbMax[1] = aabbMax ? aabbMax[1] : 0;
        q.aabbMax[2] = aabbMax ? aabbMax[2] : 0;
        q.chunkCells = chunkCells;
        q.uniqueTriangles = triangles;
        q.elapsedMs = ms;
    }
}

void Perf::checkLargeAABB(const char* caller, const char* entity, const char* object,
    const char* reason, int chunkCells, int triangles,
    const float* aabbMin, const float* aabbMax)
{
    if (chunkCells <= 100 && triangles <= 500) return;
    PerfState& s = gState;
    auto& a = s.largeAabbAlert;
    a.frame = s.frameNumber;
    a.caller = caller;
    a.entity = entity;
    a.object = object;
    a.reason = reason;
    a.chunkCells = chunkCells;
    a.uniqueTriangles = triangles;
    if (aabbMin && aabbMax) {
        a.aabbSize[0] = aabbMax[0] - aabbMin[0];
        a.aabbSize[1] = aabbMax[1] - aabbMin[1];
        a.aabbSize[2] = aabbMax[2] - aabbMin[2];
    }
    if (chunkCells > 100 && triangles > 500)
        a.suspectedCause = "large AABB combined query";
    else if (chunkCells > 200)
        a.suspectedCause = "excessive chunk traversal";
    else
        a.suspectedCause = "triangle overload";
    Debug::warn(Debug::Category::Collision,
        "[LARGE AABB] frame=%d caller=%s entity=%s object=%s reason=%s "
        "cells=%d tris=%d aabb=(%.1f %.1f %.1f)-(%.1f %.1f %.1f) cause=%s\n",
        s.frameNumber, caller ? caller : "?",
        entity ? entity : "?", object ? object : "?",
        reason ? reason : "?",
        chunkCells, triangles,
        a.aabbSize[0], a.aabbSize[1], a.aabbSize[2],
        a.suspectedCause ? a.suspectedCause : "?");
}

void Perf::trackDuplicateQuery(const char* caller, double ms)
{
    PerfState& s = gState;
    for (int i = 0; i < s.dupTrackerCount; ++i) {
        if (std::strcmp(s.dupTrackers[i].caller, caller) == 0) {
            s.dupTrackers[i].count++;
            s.dupTrackers[i].totalMs += ms;
            return;
        }
    }
    if (s.dupTrackerCount < PerfState::MAX_DUP_TRACKERS) {
        std::strncpy(s.dupTrackers[s.dupTrackerCount].caller, caller ? caller : "?", 63);
        s.dupTrackers[s.dupTrackerCount].caller[63] = '\0';
        s.dupTrackers[s.dupTrackerCount].count = 1;
        s.dupTrackers[s.dupTrackerCount].totalMs = ms;
        s.dupTrackerCount++;
    }
}

// ── Profiler file output ─────────────────────────────────────

static void sortContributors(FrameSpikeReport& report)
{
    for (int i = 0; i < report.contributorCount - 1; ++i)
        for (int j = 0; j < report.contributorCount - 1 - i; ++j)
            if (report.contributors[j].exclMs < report.contributors[j + 1].exclMs) {
                auto tmp = report.contributors[j];
                report.contributors[j] = report.contributors[j + 1];
                report.contributors[j + 1] = tmp;
            }
}

void Perf::writeSpikeReport(const FrameSpikeReport& report)
{
    // DEPRECATED: Replaced by perfWriteSpikeReport in perf-spike.cpp
    // which routes through StructuredLogger. Keep function for ABI.
    return;
    std::ofstream f("logs/performance_profile.txt", std::ios::app);
    if (!f.is_open()) return;

    f << "\n=====================\n";
    f << "FRAME SPIKE\n";
    f << "=====================\n";
    f << "Frame: " << report.frameNumber << "\n";
    f << "Total: " << report.totalFrameMs << "ms\n";
    f << "Average: " << report.avgFrameMs << "ms\n";
    f << "Top Exclusive Timers:\n";
    for (int i = 0; i < report.contributorCount; ++i) {
        f << "  " << report.contributors[i].name << "  excl="
          << report.contributors[i].exclMs << "ms  incl="
          << report.contributors[i].inclMs << "ms\n";
    }
    f << "NPC count: " << report.npcCount << "\n";
    f << "Effects: " << report.effectsAlive << "  Damage Numbers: "
      << report.damageNumbersAlive << "  Particles: " << report.particleCount << "\n";
    f << "Draw calls: " << report.drawCalls << "  Visible Meshes: "
      << report.visibleMeshes << "  Visible Tris: " << report.visibleTriangles << "\n";
    f << "Chunk cells: " << report.chunkCellsVisited
      << "  Unique tris: " << report.uniqueTriangles << "\n";

    // Duplicate queries
    if (report.dupCount > 0) {
        f << "\nDuplicate Collision Queries:\n";
        for (int i = 0; i < report.dupCount; ++i) {
            f << "  " << report.dups[i].caller << " x" << report.dups[i].count
              << " wasted=" << report.dups[i].wastedMs << "ms"
              << " cache=" << (report.dups[i].couldCache ? "YES" : "NO")
              << " reason=" << report.dups[i].reason << "\n";
        }
        f << "Estimated cache savings: " << report.estimatedCacheSavingsMs << "ms\n";
    }

    // Largest query
    if (report.largestQuery.caller && report.largestQuery.chunkCells > 0) {
        char buf[512];
        std::snprintf(buf, sizeof(buf),
            "\nLargest Collision Query:\n"
            "  caller=%s entity=%s object=%s reason=%s\n"
            "  aabb=(%.1f %.1f %.1f)-(%.1f %.1f %.1f)"
            " cells=%d tris=%d ms=%.2f\n",
            report.largestQuery.caller,
            report.largestQuery.entity,
            report.largestQuery.object,
            report.largestQuery.reason,
            report.largestQuery.aabbMin[0], report.largestQuery.aabbMin[1], report.largestQuery.aabbMin[2],
            report.largestQuery.aabbMax[0], report.largestQuery.aabbMax[1], report.largestQuery.aabbMax[2],
            report.largestQuery.chunkCells,
            report.largestQuery.uniqueTriangles,
            report.largestQuery.elapsedMs);
        f << buf;
    }

    f.close();

    printf("\n=====================\n");
    printf("FRAME SPIKE\n");
    printf("=====================\n");
    printf("Frame: %d Total: %.1fms\n", report.frameNumber, report.totalFrameMs);
    for (int i = 0; i < report.contributorCount && i < 5; ++i) {
        printf("  %s: excl=%.1fms incl=%.1fms\n",
               report.contributors[i].name,
               report.contributors[i].exclMs,
               report.contributors[i].inclMs);
    }
    if (report.dupCount > 0)
        printf("  Duplicate queries: %d (est. cache savings %.1fms)\n",
               report.dupCount, report.estimatedCacheSavingsMs);
}

void Perf::writeProfileToFile()
{
    // DEPRECATED: Replaced by StructuredLogger-based output.
    // Keep function for ABI compatibility.
    return;
    PerfState& s = gState;
    const PerfTimes& t = s.current;
    const PerfTimes& c = s.children;

    static uint64_t lastWriteUs = 0;
    uint64_t now = nowUs();
    if (now - lastWriteUs < 1000000) return;
    lastWriteUs = now;

    std::filesystem::create_directories("logs");
    std::ofstream f("logs/performance_profile.txt", std::ios::trunc);
    if (!f.is_open()) return;

    float totalMs = gFramePacer.frameTimeMs();
    f << "Frame: " << s.frameNumber << "  Total: " << totalMs << "ms\n\n";

    // Self-validation: sum of exclusive times vs total
    f << "Exclusive Breakdown:\n";

    struct ExclEntry { const char* name; double excl; double incl; };
    ExclEntry entries[] = {
        {"Input",          t.input - c.input, t.input},
        {"Setup",          t.setup - c.setup, t.setup},
        {"Audio",          t.audio - c.audio, t.audio},
        {"State",          t.state - c.state, t.state},
        {"Replay",         t.replay - c.replay, t.replay},
        {"Networking",     t.networking - c.networking, t.networking},
        {"Camera",         t.camera - c.camera, t.camera},
        {"Combat",         t.combat - c.combat, t.combat},
        {"UI",             t.ui - c.ui, t.ui},
        {"Physics",        t.physics - c.physics, t.physics},
        {"SweepSlide",     t.sweepSlide - c.sweepSlide, t.sweepSlide},
        {"Depenetration",  t.depenetration - c.depenetration, t.depenetration},
        {"GroundDetection",t.groundDetection - c.groundDetection, t.groundDetection},
        {"ChunkQuery",     t.chunkQuery - c.chunkQuery, t.chunkQuery},
        {"WeaponCollisions",t.weaponCollisions - c.weaponCollisions, t.weaponCollisions},
        {"Movement",       t.movement - c.movement, t.movement},
        {"NPC Update",     t.npcUpdate - c.npcUpdate, t.npcUpdate},
        {"NPC Pathfinding",t.npcPathfinding - c.npcPathfinding, t.npcPathfinding},
        {"NPC Combat",     t.npcCombat - c.npcCombat, t.npcCombat},
        {"NPC Collision",  t.npcCollision - c.npcCollision, t.npcCollision},
        {"NPC Render",     t.npcRender - c.npcRender, t.npcRender},
        {"Weapons",        t.weapons - c.weapons, t.weapons},
        {"Projectiles",    t.projectiles - c.projectiles, t.projectiles},
        {"Particles",      t.particles - c.particles, t.particles},
        {"Blood",          t.blood - c.blood, t.blood},
        {"Rendering",      t.rendering - c.rendering, t.rendering},
        {"ShadowRender",   t.shadowRender - c.shadowRender, t.shadowRender},
        {"PostFX",         t.postFX - c.postFX, t.postFX},
        {"WorldRender",    t.worldRender - c.worldRender, t.worldRender},
        {"PlayerRender",   t.playerRender - c.playerRender, t.playerRender},
        {"WeaponRender",   t.weaponRender - c.weaponRender, t.weaponRender},
        {"EffectRender",   t.effectRender - c.effectRender, t.effectRender},
        {"FrameOverhead",  t.frameOverhead - c.frameOverhead, t.frameOverhead},
        {"Sleep",          t.sleepTime - c.sleepTime, t.sleepTime},
        {"Swap",           t.swapTime - c.swapTime, t.swapTime},
        {"Terminal",       t.terminalTime - c.terminalTime, t.terminalTime},
        {"Menus",          t.menusTime - c.menusTime, t.menusTime},
        {"DevOverlay",     t.devOverlay - c.devOverlay, t.devOverlay},
        {"Diag",           t.diagTime - c.diagTime, t.diagTime},
    };
    int entryCount = sizeof(entries) / sizeof(entries[0]);

    // Sort by exclusive descending
    for (int i = 0; i < entryCount - 1; ++i)
        for (int j = 0; j < entryCount - 1 - i; ++j)
            if (entries[j].excl < entries[j + 1].excl) {
                ExclEntry tmp = entries[j];
                entries[j] = entries[j + 1];
                entries[j + 1] = tmp;
            }

    double sumExcl = 0.0;
    for (int i = 0; i < entryCount; ++i) {
        if (entries[i].excl > 0.01 || entries[i].incl > 0.01) {
            f << "  " << entries[i].name
              << "  excl=" << entries[i].excl << "ms"
              << "  incl=" << entries[i].incl << "ms\n";
            sumExcl += entries[i].excl;
        }
    }

    double diff = totalMs - sumExcl;
    f << "\nSelf-Validation:\n";
    f << "  Frame Total: " << totalMs << "ms\n";
    f << "  Sum of Exclusive: " << sumExcl << "ms\n";
    f << "  Difference: " << diff << "ms";
    if (diff > 0.1) {
        f << "  *** UNACCOUNTED ***\n";
        f << "  Possible causes:\n";
        f << "    - FramePacer sleep (captured by Sleep timer if frame completed early)\n";
        f << "    - OpenGL driver overhead / GPU sync / glFlush/glFinish\n";
        f << "    - Thread synchronization waits (mutex, condition variable)\n";
        f << "    - OS scheduler preemption / context switches\n";
        f << "    - Memory allocation (malloc/free internals)\n";
        f << "    - Disk I/O (logging, file writes, map loading)\n";
        f << "    - std::vector reallocation / string copy overhead\n";
        f << "    - Profiler overhead (nowUs() calls, strcmp, file writes)\n";
        f << "    - Timer stack underflow (ScopedTimers out of order)\n";
    }
    f << "\n\n";

    // Counters
    f << "Counters:\n";
    f << "  NPCs=" << t.npcCount << " Effects=" << t.effectsAlive
      << " DamageNums=" << t.damageNumbersAlive << " Particles=" << t.particleCount << "\n";
    f << "  DrawCalls=" << t.totalDrawCalls << " VisMeshes=" << t.visibleMeshes
      << " VisTris=" << t.visibleTriangles << "\n";
    f << "  ChunkCells=" << t.chunkCellsVisited << " UniqueTris=" << t.uniqueTriangles
      << " RepeatedQueries=" << t.repeatedQueries << "\n";

    // Duplicate query tracking
    if (s.dupTrackerCount > 0) {
        f << "\nRepeated Collision Queries:\n";
        for (int i = 0; i < s.dupTrackerCount; ++i) {
            const auto& d = s.dupTrackers[i];
            f << "  " << d.caller << " x" << d.count << " total=" << d.totalMs << "ms\n";
        }
    }

    // Large AABB alert
    if (s.largeAabbAlert.caller) {
        const auto& a = s.largeAabbAlert;
        char buf[512];
        std::snprintf(buf, sizeof(buf),
            "\nLarge AABB Alert:\n"
            "  caller=%s entity=%s object=%s reason=%s\n"
            "  cells=%d tris=%d size=(%.1f %.1f %.1f) cause=%s\n",
            a.caller, a.entity, a.object, a.reason,
            a.chunkCells, a.uniqueTriangles,
            a.aabbSize[0], a.aabbSize[1], a.aabbSize[2],
            a.suspectedCause ? a.suspectedCause : "?");
        f << buf;
    }

    // Per-NPC profile
    if (s.npcProfileCount > 0) {
        f << "\nTop 20 slowest NPCs:\n";
        int maxShow = std::min(s.npcProfileCount, 20);
        for (int i = 0; i < maxShow; ++i) {
            const auto& np = s.npcProfiles[i];
            f << "  NPC id=" << np.id << " total=" << np.totalMs << "ms"
              << " think=" << np.thinkMs << " path=" << np.pathfindingMs
              << " combat=" << np.combatMs << " coll=" << np.collisionMs << "\n";
        }
    }

    f.close();
}

void Perf::endFrame(float currentFrameMs)
{
    PerfState& s = gState;
    s.frameNumber++;
    s.gameTime += gFramePacer.dt();

    // One launch baseline per process. This is the "what was running" record:
    // executable/build identity, frame cap, journal, and starting actor/effect
    // counts. Runtime behavior is still proven by the later performance frames.
    {
        static bool baselineEmitted = false;
        if (!baselineEmitted) {
            baselineEmitted = true;
            const auto io = StructuredLogger::instance().ioStats(false);
            const char* buildId = std::getenv("MIMITA_BUILD_ID");
#ifdef _WIN32
            const uint64_t processId = (uint64_t)GetCurrentProcessId();
#else
            const uint64_t processId = 0;
#endif
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Performance, StructuredLevel::Important,
                "performance.baseline", StructuredLogger::instance().runId(),
                "process launch performance baseline", 0,
                nlohmann::json{
                    {"build_id", buildId ? buildId : ""},
                    {"process_id", processId},
                    {"run_id", StructuredLogger::instance().runId()},
                    {"events_path", StructuredLogger::instance().eventsPath()},
                    {"target_fps_max", gFramePacer.maxFrames()},
                    {"target_frame_ms", gFramePacer.targetFrameTimeMs()},
                    {"vsync", gFramePacer.vsync()},
                    {"npc_count", s.npcCount},
                    {"blood_particles", s.bloodCount},
                    {"effects_alive", s.effectCount},
                    {"corpses_active", s.corpseCount},
                    {"logger_events", io.eventsWritten},
                    {"logger_bytes", io.bytesWritten},
                    {"logger_flushes", io.flushCount}},
                __FILE__, __LINE__, "Perf::endFrame");
        }
    }

    // Use the caller-provided wall-clock time for the current frame instead of
    // gFramePacer.frameTimeMs() which returns the PREVIOUS frame's total cycle
    // time (including the previous frame's sleep).  A zero or negative value
    // falls back to the pacer for backward compatibility.
    float currentMs = (currentFrameMs > 0.0f) ? currentFrameMs : gFramePacer.frameTimeMs();
    s.lastFrameTimeMs = currentMs;
    s.avgFrameCount += 1.0;
    s.avgFrameTimeMs += (currentMs - s.avgFrameTimeMs) / std::min(s.avgFrameCount, 100.0);
    s.maxFrameTimeMs = std::max(s.maxFrameTimeMs, (double)currentMs);
    s.maxPhysicsMs = std::max(s.maxPhysicsMs, s.current.physics);
    s.maxEntityPhysicsMs = std::max(s.maxEntityPhysicsMs, s.current.entityPhysics);
    s.maxRenderingMs = std::max(s.maxRenderingMs, s.current.rendering);

    if (s.showSpikes && currentMs > s.avgFrameTimeMs * 2.0 && s.avgFrameCount > 10.0)
        detectSpike(currentMs);

    s.frameHistoryCount = gFramePacer.historyCount();
    for (int i = 0; i < s.frameHistoryCount && i < 300; ++i)
        s.frameHistory[i] = gFramePacer.historyMs(i);

    // Build spike report for frames > 10ms, at most once per second. Building
    // and writing the multi-KB report every frame during a stall amplified the
    // stall and inflated the reported cpu/frame ms.
    static uint64_t sLastSpikeLogUs = 0;
    const uint64_t spikeNowUs = nowUs();
    const bool spikeLogDue = (spikeNowUs - sLastSpikeLogUs) >= 1000000ull;
    if (spikeLogDue && (s.showSpikes || s.perfFileLogging || s.deepProfiling) &&
        (currentMs > 10.0f || s.deepProfiling))
    {
        sLastSpikeLogUs = spikeNowUs;
        FrameSpikeReport& r = s.lastSpikeReport;
        r.frameNumber = s.frameNumber;
        r.totalFrameMs = currentMs;
        r.avgFrameMs = s.avgFrameTimeMs;
        r.npcCount = (int)s.npcCount;
        r.playerCount = (int)s.playerCount;
        r.effectsAlive = s.current.effectsAlive;
        r.damageNumbersAlive = s.current.damageNumbersAlive;
        r.particleCount = s.current.particleCount;
        r.drawCalls = s.current.totalDrawCalls;
        r.visibleMeshes = s.current.visibleMeshes;
        r.visibleTriangles = s.current.visibleTriangles;
        r.chunkCellsVisited = s.current.chunkCellsVisited;
        r.uniqueTriangles = s.current.uniqueTriangles;
        r.repeatedQueryCount = s.current.repeatedQueries;

        const PerfTimes& t = s.current;
        const PerfTimes& c = s.children;

        struct NamedMs { const char* name; double incl; double excl; };
        NamedMs all[] = {
            {"Input", t.input, t.input - c.input},
            {"Setup", t.setup, t.setup - c.setup},
            {"Audio", t.audio, t.audio - c.audio},
            {"State", t.state, t.state - c.state},
            {"Replay", t.replay, t.replay - c.replay},
            {"Networking", t.networking, t.networking - c.networking},
            {"Camera", t.camera, t.camera - c.camera},
            {"Combat", t.combat, t.combat - c.combat},
            {"UI", t.ui, t.ui - c.ui},
            {"Physics", t.physics, t.physics - c.physics},
            {"SweepSlide", t.sweepSlide, t.sweepSlide - c.sweepSlide},
            {"Depenetration", t.depenetration, t.depenetration - c.depenetration},
            {"ChunkQuery", t.chunkQuery, t.chunkQuery - c.chunkQuery},
            {"WeaponCollisions", t.weaponCollisions, t.weaponCollisions - c.weaponCollisions},
            {"NpcUpdate", t.npcUpdate, t.npcUpdate - c.npcUpdate},
            {"NpcPathfinding", t.npcPathfinding, t.npcPathfinding - c.npcPathfinding},
            {"NpcCombat", t.npcCombat, t.npcCombat - c.npcCombat},
            {"NpcCollision", t.npcCollision, t.npcCollision - c.npcCollision},
            {"Weapons", t.weapons, t.weapons - c.weapons},
            {"Projectiles", t.projectiles, t.projectiles - c.projectiles},
            {"Particles", t.particles, t.particles - c.particles},
            {"Blood", t.blood, t.blood - c.blood},
            {"Rendering", t.rendering, t.rendering - c.rendering},
            {"ShadowRender", t.shadowRender, t.shadowRender - c.shadowRender},
            {"PostFX", t.postFX, t.postFX - c.postFX},
            {"WorldRender", t.worldRender, t.worldRender - c.worldRender},
            {"PlayerRender", t.playerRender, t.playerRender - c.playerRender},
            {"WeaponRender", t.weaponRender, t.weaponRender - c.weaponRender},
            {"EffectRender", t.effectRender, t.effectRender - c.effectRender},
            {"Sleep", t.sleepTime, t.sleepTime - c.sleepTime},
            {"Swap", t.swapTime, t.swapTime - c.swapTime},
            {"Terminal", t.terminalTime, t.terminalTime - c.terminalTime},
            {"Menus", t.menusTime, t.menusTime - c.menusTime},
            {"DevOverlay", t.devOverlay, t.devOverlay - c.devOverlay},
            {"Diag", t.diagTime, t.diagTime - c.diagTime},
            {"FrameOverhead", t.frameOverhead, t.frameOverhead - c.frameOverhead},
        };
        int allCount = sizeof(all) / sizeof(all[0]);

        for (int i = 0; i < allCount - 1; ++i)
            for (int j = 0; j < allCount - 1 - i; ++j)
                if (all[j].excl < all[j + 1].excl) {
                    NamedMs tmp = all[j]; all[j] = all[j + 1]; all[j + 1] = tmp;
                }

        r.contributorCount = 0;
        for (int i = 0; i < allCount && r.contributorCount < FrameSpikeReport::MAX_CONTRIBUTORS; ++i) {
            if (all[i].excl > 0.3) {
                r.contributors[r.contributorCount].name = all[i].name;
                r.contributors[r.contributorCount].exclMs = all[i].excl;
                r.contributors[r.contributorCount].inclMs = all[i].incl;
                r.contributorCount++;
            }
        }

        // Duplicate queries for spike report
        r.dupCount = 0;
        r.estimatedCacheSavingsMs = 0.0;
        for (int i = 0; i < s.dupTrackerCount && r.dupCount < FrameSpikeReport::MAX_DUPS; ++i) {
            if (s.dupTrackers[i].count > 1) {
                auto& d = r.dups[r.dupCount];
                d.caller = s.dupTrackers[i].caller;
                d.count = s.dupTrackers[i].count;
                d.wastedMs = s.dupTrackers[i].totalMs * (1.0 - 1.0 / s.dupTrackers[i].count);
                d.couldCache = true;
                d.reason = "identical AABB query repeated within frame";
                r.estimatedCacheSavingsMs += d.wastedMs;
                r.dupCount++;
            }
        }

        // Largest query
        if (s.queryRecordCount > 0) {
            int bestIdx = 0;
            double bestMs = 0;
            for (int i = 0; i < s.queryRecordCount; ++i) {
                if (s.queryRecords[i].elapsedMs > bestMs) {
                    bestMs = s.queryRecords[i].elapsedMs;
                    bestIdx = i;
                }
            }
            r.largestQuery = s.queryRecords[bestIdx];
        }

        writeSpikeReport(r);
    }

    // Periodic output for enabled commands (every ~60 frames)
    if (s.frameNumber % 60 == 0) {
        if (s.showLargeAabb && s.largeAabbAlert.caller[0]) {
            const auto& a = s.largeAabbAlert;
            if (a.chunkCells > 100 || a.uniqueTriangles > 500) {
                Debug::log(Debug::Category::Collision,
                    "[LARGE AABB] entity=%s reason=%s cells=%d tris=%d "
                    "size=(%.1f %.1f %.1f) cause=%s\n",
                    a.entity, a.reason, a.chunkCells, a.uniqueTriangles,
                    a.aabbSize[0], a.aabbSize[1], a.aabbSize[2], a.suspectedCause);
            }
        }
        if (s.showCollQueries) {
            printCollQuerySummary();
        }
        if (s.showEntityCounts) {
            printEntityCounts();
        }
    }

    if (s.perfFileLogging)
        writeProfileToFile();

    if (s.benchmarkRunning &&
        s.benchmarkFrameTimes.size() < 200000)
    {
        const double frameMs = static_cast<double>(currentMs);
        s.benchmarkFrameTimes.push_back(frameMs);
        s.benchmarkFrameNumbers.push_back(
            static_cast<uint32_t>(s.frameNumber));

        const StreamedWorldLayer& layer = StreamedWorldLayer::instance();
        s.benchmarkMaxLoadedChunks = std::max(
            s.benchmarkMaxLoadedChunks, layer.lastLoadedChunkCount());
        if (layer.lastLoadedChunkCount() != layer.collidedChunkCount() ||
            !layer.lastCollisionRevisionMatched())
            ++s.benchmarkCollisionMismatchFrames;

        if (frameMs > 1000.0 / 240.0 &&
            s.benchmarkViolationTimes.size() < 8) {
            s.benchmarkViolationTimes.push_back(frameMs);
            s.benchmarkViolationFrames.push_back(
                static_cast<uint32_t>(s.frameNumber));
        }

        const double elapsed =
            (double)(nowUs() - (uint64_t)s.benchmarkStartWall) / 1000000.0;
        if (elapsed >= s.benchmarkDuration)
        {
            s.benchmarkRunning = false;
            emitBenchmarkSummary();
            char path[256];
            snprintf(path, sizeof(path), "benchmark_report.txt");
            exportReport(path);
            Debug::log(Debug::Category::General,
                       "[PERF] Benchmark '%s' completed after %.1f seconds, report: %s",
                       s.benchmarkLabel.c_str(), elapsed, path);
        }
    }

    if (s.stressRunning)
        s.stressTimer += gFramePacer.dt();

    // Capture current frame into ring buffer
    double targetMs = gPerfBudget.targetFps > 0 ? 1000.0 / gPerfBudget.targetFps : 16.667;
    {
        MIMITA_PERF_SCOPE("ProfilerOverhead");
        perfCaptureFrame((double)currentMs, targetMs, s.frameNumber);
        perfAggregateScopes((double)currentMs, targetMs, s.frameNumber);
    }

    PerfGpu::endFrame();
    Perf::logDetailedSubsystemStats();

    // ── One aggregated numeric frame record per second ──────────────────
    // Previously PERFORMANCE_FRAME was emitted EVERY frame whenever
    // perf_report (deepProfiling) or per-file logging was on, which built a
    // multi-KB JSON + wrote to events.jsonl hundreds of times a second. The
    // profiler cost more than it measured and the reported numbers were the
    // profiling overhead itself. Aggregate over ~1s and emit one record.
    {
        struct Window
        {
            uint64_t startUs = 0;
            uint32_t frames = 0;
            double sumFrame = 0.0, maxFrame = 0.0;
            double sumPhysics = 0.0, maxPhysics = 0.0;
            double sumEntity = 0.0, maxEntity = 0.0;
            double sumSim = 0.0, maxSim = 0.0;
            double sumRender = 0.0, maxRender = 0.0;
            double sumNet = 0.0, maxNet = 0.0;
            double sumDestroy = 0.0, maxDestroy = 0.0;
            int maxNpcs = 0, maxEffects = 0, maxDrawCalls = 0;
            std::array<float, 600> frameSamples{};
            uint32_t sampleCount = 0;
            uint32_t sampleOverflowCount = 0;
            uint32_t overBudget = 0;
            uint32_t over240Budget = 0;
            uint64_t firstFrameSequence = 0;
            uint64_t lastFrameSequence = 0;
        };
        static Window w;
        const uint64_t nowValueUs = nowUs();
        if (w.startUs == 0)
            w.startUs = nowValueUs;

        if (w.frames == 0)
            w.firstFrameSequence = s.frameNumber;
        w.lastFrameSequence = s.frameNumber;
        w.frames++;
        w.sumFrame += currentMs;
        w.maxFrame = std::max(w.maxFrame, (double)currentMs);
        if (w.sampleCount < w.frameSamples.size())
            w.frameSamples[w.sampleCount++] = currentMs;
        else
            ++w.sampleOverflowCount;
        const double targetMs = 1000.0 / (double)std::max(1, gPerfBudget.targetFps);
        if (currentMs > targetMs) ++w.overBudget;
        if (currentMs > 1000.0 / 240.0) ++w.over240Budget;
        w.sumPhysics += s.current.physics;
        w.maxPhysics = std::max(w.maxPhysics, s.current.physics);
        w.sumEntity += s.current.entityPhysics;
        w.maxEntity = std::max(w.maxEntity, s.current.entityPhysics);
        w.sumSim += s.current.simulation;
        w.maxSim = std::max(w.maxSim, s.current.simulation);
        w.sumRender += s.current.rendering;
        w.maxRender = std::max(w.maxRender, s.current.rendering);
        w.sumNet += s.current.networking;
        w.maxNet = std::max(w.maxNet, s.current.networking);
        w.sumDestroy += s.current.destruction;
        w.maxDestroy = std::max(w.maxDestroy, s.current.destruction);
        w.maxNpcs = std::max(w.maxNpcs, s.current.npcCount);
        w.maxEffects = std::max(w.maxEffects, s.current.effectsAlive);
        w.maxDrawCalls = std::max(w.maxDrawCalls, s.current.totalDrawCalls);

        if (nowValueUs - w.startUs >= 1000000ull &&
            StructuredLogger::instance().shouldLog(StructuredCategory::Performance,
                                                    StructuredLevel::Important))
        {
            const double secs = (double)(nowValueUs - w.startUs) / 1e6;
            const double frames = (double)std::max(1u, w.frames);
            nlohmann::json fields;
            fields["window_s"] = secs;
            fields["frames"] = w.frames;
            fields["avg_fps"] = frames / secs;
            fields["avg_frame_ms"] = w.sumFrame / frames;
            fields["max_frame_ms"] = w.maxFrame;
            if (w.sampleCount > 0) {
                std::array<float, 600> sorted = w.frameSamples;
                std::sort(sorted.begin(), sorted.begin() + w.sampleCount);
                auto pct = [&](double p) {
                    const size_t idx = std::min<size_t>(
                        w.sampleCount - 1,
                        (size_t)(p * (double)(w.sampleCount - 1)));
                    return sorted[idx];
                };
                fields["p50_frame_ms"] = pct(0.50);
                fields["p95_frame_ms"] = pct(0.95);
                fields["p99_frame_ms"] = pct(0.99);
            }
            fields["frames_over_budget"] = w.overBudget;
            fields["avg_physics_ms"] = w.sumPhysics / frames;
            fields["max_physics_ms"] = w.maxPhysics;
            fields["avg_entity_physics_ms"] = w.sumEntity / frames;
            fields["max_entity_physics_ms"] = w.maxEntity;
            fields["avg_simulation_ms"] = w.sumSim / frames;
            fields["max_simulation_ms"] = w.maxSim;
            auto currentScopeMaxMs = [](const char* label) {
                uint64_t maxCycles = 0;
                for (int i = 0; i < gPerfScopeCount; ++i)
                {
                    const PerfScopeCapture& scope = gPerfScopes[i];
                    if (scope.label && std::strcmp(scope.label, label) == 0)
                        maxCycles = std::max(maxCycles, scope.cyclesInclusive);
                }
                return static_cast<double>(maxCycles) / 1000000.0;
            };
            fields["physics_main_update_ms"] = currentScopeMaxMs("PhysicsMainUpdate");
            fields["aim_body_update_ms"] = currentScopeMaxMs("AimBodyUpdate");
            fields["ragdoll_mode_update_ms"] = currentScopeMaxMs("RagdollModeUpdate");
            fields["avg_rendering_ms"] = w.sumRender / frames;
            fields["max_rendering_ms"] = w.maxRender;
            fields["avg_networking_ms"] = w.sumNet / frames;
            fields["max_networking_ms"] = w.maxNet;
            fields["avg_destruction_ms"] = w.sumDestroy / frames;
            fields["max_destruction_ms"] = w.maxDestroy;
            fields["max_npcs"] = w.maxNpcs;
            fields["max_effects"] = w.maxEffects;
            fields["max_draw_calls"] = w.maxDrawCalls;
            fields["npcs_active"] = gState.npcCount;
            fields["effects_alive"] = gState.effectCount;
            fields["blood_particles"] = gState.bloodCount;
            fields["corpses_active"] = gState.corpseCount;
            const auto io = StructuredLogger::instance().ioStats(false);
            static uint64_t lastLoggerEvents = 0;
            static uint64_t lastLoggerBytes = 0;
            static uint64_t lastLoggerFlushes = 0;
            fields["logger_events_total"] = io.eventsWritten;
            fields["logger_bytes_total"] = io.bytesWritten;
            fields["logger_events_delta"] = io.eventsWritten >= lastLoggerEvents
                ? io.eventsWritten - lastLoggerEvents : io.eventsWritten;
            fields["logger_bytes_delta"] = io.bytesWritten >= lastLoggerBytes
                ? io.bytesWritten - lastLoggerBytes : io.bytesWritten;
            fields["logger_flushes_delta"] = io.flushCount >= lastLoggerFlushes
                ? io.flushCount - lastLoggerFlushes : io.flushCount;
            fields["logger_flush_us_total"] = io.flushMicroseconds;
            lastLoggerEvents = io.eventsWritten;
            lastLoggerBytes = io.bytesWritten;
            lastLoggerFlushes = io.flushCount;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Performance, StructuredLevel::Important,
                "PERFORMANCE_FRAME", "", "1s aggregated frame stats",
                (uint32_t)s.frameNumber, fields, __FILE__, __LINE__,
                "Perf::endFrame");

            int displayHz = 0;
            if (GLFWmonitor* monitor = glfwGetPrimaryMonitor()) {
                if (const GLFWvidmode* vm = glfwGetVideoMode(monitor))
                    displayHz = vm->refreshRate;
            }
            // The 240 FPS gate is a visible claim only on a display that can
            // present it; otherwise the same number is the render-rate
            // engineering result (docs/specs/performance/performance.md).
            const char* measurementClass = displayHz >= 240 ? "visual_240"
                : displayHz >= 144 ? "visual_144" : "engineering";
            nlohmann::json fpsFields{
                {"window_s", secs},
                {"frames", w.frames},
                {"fps", frames / secs},
                {"avg_frame_ms", w.sumFrame / frames},
                {"max_frame_ms", w.maxFrame},
                {"frame_budget_ms", targetMs},
                {"frames_over_budget", w.overBudget},
                {"goal_frame_budget_ms", 1000.0 / 240.0},
                {"frames_over_240_budget", w.over240Budget},
                {"max_frames", gFramePacer.maxFrames()},
                {"window_start_steady_us", w.startUs},
                {"window_end_steady_us", nowValueUs},
                {"first_frame_sequence", w.firstFrameSequence},
                {"last_frame_sequence", w.lastFrameSequence},
                {"sample_count", w.sampleCount},
                {"sample_overflow_count", w.sampleOverflowCount},
                {"display_hz", displayHz},
                {"measurement_class", measurementClass},
                {"npcs_active", gState.npcCount},
                {"focused", []() {
                    HWND h = GetForegroundWindow();
                    if (!h) return 0;
                    DWORD pid = 0;
                    GetWindowThreadProcessId(h, &pid);
                    return pid == GetCurrentProcessId() ? 1 : 0;
                }()},
                {"effects_alive", gState.effectCount}};
            if (w.sampleCount > 0) {
                fpsFields["frame_samples_ms"] = nlohmann::json::array();
                for (uint32_t i = 0; i < w.sampleCount; ++i)
                    fpsFields["frame_samples_ms"].push_back(w.frameSamples[i]);
                std::array<float, 600> sorted = w.frameSamples;
                std::sort(sorted.begin(), sorted.begin() + w.sampleCount);
                auto fpsPct = [&](double p) {
                    const size_t idx = std::min<size_t>(
                        w.sampleCount - 1,
                        (size_t)(p * (double)(w.sampleCount - 1)));
                    return sorted[idx];
                };
                fpsFields["p50_frame_ms"] = fpsPct(0.50);
                fpsFields["p95_frame_ms"] = fpsPct(0.95);
                fpsFields["p99_frame_ms"] = fpsPct(0.99);
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Performance, StructuredLevel::Important,
                "performance.fps", "performance", "1s always-on fps summary",
                (uint32_t)s.frameNumber, fpsFields, __FILE__, __LINE__,
                "Perf::endFrame");

            static uint32_t sFiveSecondWindow = 0;
            ++sFiveSecondWindow;
            if (sFiveSecondWindow % 5 == 0) {
                nlohmann::json growth = fields;
                growth["window_seconds"] = 5;
                growth["corpses_active"] = gState.corpseCount;
                growth["effects_alive"] = gState.effectCount;
                growth["blood_particles"] = gState.bloodCount;
                growth["npcs_active"] = gState.npcCount;
                growth["allocations_this_frame"] = gState.allocationsThisFrame;
                growth["total_allocations"] = gState.totalAllocations;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Performance, StructuredLevel::Important,
                    "performance.combat-growth", "", "5s combat/corpse/log growth snapshot",
                    (uint32_t)s.frameNumber, growth, __FILE__, __LINE__,
                    "Perf::endFrame");
            }

            w = Window{};
            w.startUs = nowValueUs;
        }
    }
}

// ── perfResetScopes ─────────────────────────────────────────

void perfResetScopes()
{
    gPerfScopeCount = 0;
    gPerfScopeStackDepth = 0;
    for (int i = 0; i < MAX_SCOPES_PER_FRAME; ++i) {
        gPerfScopes[i].active = false;
        gPerfScopes[i].cyclesInclusive = 0;
        gPerfScopes[i].cyclesSelf = 0;
        gPerfScopes[i].callCount = 0;
        gPerfScopes[i].minCycles = UINT64_MAX;
        gPerfScopes[i].maxCycles = 0;
        gPerfScopes[i].allocCount = 0;
        gPerfScopes[i].allocBytes = 0;
        gPerfScopes[i].assetLoadCount = 0;
        gPerfScopes[i].collisionQueryCount = 0;
        gPerfScopes[i].bloodParticlesSpawned = 0;
        gPerfScopes[i].debrisChunksSpawned = 0;
        gPerfScopes[i].bloodDecalsSpawned = 0;
        gPerfScopes[i].replayEventsCreated = 0;
        gPerfScopes[i].replayJsonBytes = 0;
        gPerfScopes[i].parentIndex = -1;
    }
}

// ── perfLoadBudgetConfig ────────────────────────────────────

void perfLoadBudgetConfig()
{
    gPerfBudget.targetFps = 60;
    gPerfBudget.spikeThresholdMs = 20.0;
    gPerfBudget.severeThresholdMs = 100.0;
    gPerfBudget.catastrophicThresholdMs = 1000.0;
    gPerfBudget.captureCallTreeOnSpike = true;
    gPerfBudget.topFunctionsPerFrame = 30;
    gPerfBudget.historyFramesBeforeSpike = 120;
    gPerfBudget.historyFramesAfterSpike = 180;
    gPerfBudget.aggregateWindowFrames = 600;
    gPerfBudget.logAllocations = true;
    gPerfBudget.logAssetIO = true;
    gPerfBudget.logCollisionQueries = true;
    gPerfBudget.logEntityCounts = true;
    gPerfBudget.logEffectCounts = true;
    gPerfBudget.logRenderCounts = true;
    gPerfBudget.enabled = true;

    std::ifstream f("config/debuglogger.json");
    if (!f.is_open()) return;

    try {
        std::string contents((std::istreambuf_iterator<char>(f)),
                              std::istreambuf_iterator<char>());

        // The same key also appears under "categories"; use the root-level
        // performance budget section rather than the logger category entry.
        auto perfPos = contents.rfind("\"performance\"");
        if (perfPos == std::string::npos) return;

        auto braceOpen = contents.find('{', perfPos);
        if (braceOpen == std::string::npos) return;

        int depth = 1;
        auto braceClose = braceOpen + 1;
        while (depth > 0 && braceClose < contents.size()) {
            if (contents[braceClose] == '{') depth++;
            else if (contents[braceClose] == '}') depth--;
            braceClose++;
        }
        std::string perfSection = contents.substr(braceOpen, braceClose - braceOpen);

        auto getVal = [&](const std::string& key) -> std::string {
            auto pos = perfSection.find("\"" + key + "\"");
            if (pos == std::string::npos) return "";
            auto colon = perfSection.find(':', pos);
            if (colon == std::string::npos) return "";
            auto start = perfSection.find_first_not_of(" \t\r\n", colon + 1);
            if (start == std::string::npos) return "";
            auto end = perfSection.find_first_of(",\n\r}", start);
            if (end == std::string::npos) end = perfSection.size();
            std::string val = perfSection.substr(start, end - start);
            if (val.size() >= 2 && val.front() == '"' && val.back() == '"')
                val = val.substr(1, val.size() - 2);
            return val;
        };

        std::string fps = getVal("target_fps");
        if (!fps.empty()) gPerfBudget.targetFps = std::stoi(fps);

        std::string spike = getVal("spike_threshold_ms");
        if (!spike.empty()) gPerfBudget.spikeThresholdMs = std::stod(spike);

        std::string severe = getVal("severe_spike_threshold_ms");
        if (!severe.empty()) gPerfBudget.severeThresholdMs = std::stod(severe);

        std::string capture = getVal("capture_call_tree_on_spike");
        if (!capture.empty()) gPerfBudget.captureCallTreeOnSpike = (capture == "true");

        std::string topN = getVal("top_functions_per_frame");
        if (!topN.empty()) gPerfBudget.topFunctionsPerFrame = std::stoi(topN);
    } catch (...) {}

    Debug::log(Debug::Category::General, "[PERF] Budget config: target=%dfps spike=%.1fms\n",
               gPerfBudget.targetFps, gPerfBudget.spikeThresholdMs);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Performance, StructuredLevel::Important,
        "performance.budget-config-loaded", "performance",
        "performance target and spike thresholds loaded from config/debuglogger.json",
        0, {{"target_fps", gPerfBudget.targetFps},
            {"spike_threshold_ms", gPerfBudget.spikeThresholdMs}},
        __FILE__, __LINE__, __FUNCTION__);
}

// ── Top exclusive printing ──────────────────────────────────

void Perf::printTopExclusive(int n)
{
    PerfState& s = gState;
    const PerfTimes& t = s.current;
    const PerfTimes& c = s.children;

    struct TopEntry { const char* name; double excl; };
    TopEntry entries[] = {
        {"NPCThink", t.npcThink - c.npcThink},
        {"NpcPathfinding", t.npcPathfinding - c.npcPathfinding},
        {"NpcCombat", t.npcCombat - c.npcCombat},
        {"NpcCollision", t.npcCollision - c.npcCollision},
        {"NpcRender", t.npcRender - c.npcRender},
        {"NpcUpdate", t.npcUpdate - c.npcUpdate},
        {"Collision", t.collision - c.collision},
        {"SweepSlide", t.sweepSlide - c.sweepSlide},
        {"Depenetration", t.depenetration - c.depenetration},
        {"ChunkQuery", t.chunkQuery - c.chunkQuery},
        {"WeaponCollisions", t.weaponCollisions - c.weaponCollisions},
        {"GroundDetection", t.groundDetection - c.groundDetection},
        {"Movement", t.movement - c.movement},
        {"Physics", t.physics - c.physics},
        {"Shotgun", t.shotgun - c.shotgun},
        {"HitFX", t.hitfxTotal - c.hitfxTotal},
        {"Respawn", t.respawn - c.respawn},
        {"Particles", t.particles - c.particles},
        {"Blood", t.blood - c.blood},
        {"Rendering", t.rendering - c.rendering},
        {"ShadowRender", t.shadowRender - c.shadowRender},
        {"PostFX", t.postFX - c.postFX},
        {"WorldRender", t.worldRender - c.worldRender},
        {"PlayerRender", t.playerRender - c.playerRender},
        {"EffectRender", t.effectRender - c.effectRender},
        {"Weapons", t.weapons - c.weapons},
        {"Projectiles", t.projectiles - c.projectiles},
        {"Replay", t.replay - c.replay},
        {"Networking", t.networking - c.networking},
        {"Camera", t.camera - c.camera},
        {"Combat", t.combat - c.combat},
        {"UI", t.ui - c.ui},
        {"Audio", t.audio - c.audio},
        {"Setup", t.setup - c.setup},
        {"State", t.state - c.state},
        {"Sleep", t.sleepTime - c.sleepTime},
        {"Swap", t.swapTime - c.swapTime},
        {"Terminal", t.terminalTime - c.terminalTime},
        {"Menus", t.menusTime - c.menusTime},
        {"Diag", t.diagTime - c.diagTime},
    };
    int entryCount = sizeof(entries) / sizeof(entries[0]);

    for (int i = 0; i < entryCount - 1; ++i)
        for (int j = 0; j < entryCount - 1 - i; ++j)
            if (entries[j].excl < entries[j + 1].excl) {
                TopEntry tmp = entries[j];
                entries[j] = entries[j + 1];
                entries[j + 1] = tmp;
            }

    printf("\n=== Top Exclusive Systems ===\n\n");
    int count = std::min(n, entryCount);
    for (int i = 0; i < count; ++i) {
        if (entries[i].excl > 0.01)
            printf("%2d. %-20s %.2fms\n", i + 1, entries[i].name, entries[i].excl);
    }
    printf("\n");
}

void Perf::printCollQuerySummary()
{
    PerfState& s = gState;
    if (s.queryRecordCount == 0) {
        printf("No collision queries this frame.\n");
        return;
    }

    int totalTris = 0;
    int totalQueries = s.queryRecordCount;
    int worstIdx = 0;
    double worstMs = 0;
    double totalMs = 0;
    for (int i = 0; i < totalQueries; ++i) {
        const auto& q = s.queryRecords[i];
        totalTris += q.uniqueTriangles;
        totalMs += q.elapsedMs;
        if (q.elapsedMs > worstMs) { worstMs = q.elapsedMs; worstIdx = i; }
    }

    const auto& w = s.queryRecords[worstIdx];
    double avgMs = totalMs / std::max(1, totalQueries);

    printf("\n=== Collision Queries ===\n");
    printf("  Total Queries:  %d\n", totalQueries);
    printf("  Total Triangles: %d\n", totalTris);
    printf("  Avg/Query:       %.1f tris, %.3f ms\n",
           (double)totalTris / std::max(1, totalQueries), avgMs);
    printf("  Worst Query:     %s (%d tris, %.2f ms)\n",
           w.caller, w.uniqueTriangles, w.elapsedMs);
    printf("  95th Percentile: %.2f ms\n", avgMs * 1.5); // rough estimate
    printf("\n");
}

void Perf::printEntityCounts()
{
    PerfState& s = gState;
    printf("\n=== Entity Counts ===\n");
    printf("  Players:    %d\n", s.playerCount);
    printf("  NPCs:       %d\n", s.npcCount);
    printf("  Projectiles: %d\n", s.projectileCount);
    printf("  Particles:  %d\n", s.particleCount);
    printf("  Blood:      %d\n", s.bloodCount);
    printf("  Effects:    %d\n", s.effectCount);
    printf("  Corpses:    %d\n", s.corpseCount);
    printf("  Audio:      %d\n", s.audioSourceCount);
    printf("  Replay:     %.1f MB\n", s.replayMemoryMb);
    printf("\n");
}

// ── Toggles, presets, benchmark ──────────────────────────────

void Perf::togglePerfReport()
{
    const int next = gReportMode > 0 ? 0 : gLastReportMode;
    setReportMode(next);
    setDeepProfiling(next > 0);
    Debug::log(Debug::Category::General, "[PERF] perf_report=%s mode=%d",
               next > 0 ? "ON" : "OFF", next);
}

void Perf::toggleGraph() { gState.showGraph = !gState.showGraph; }
void Perf::toggleNpcPerf() { gState.showNpcPerf = !gState.showNpcPerf; }
void Perf::toggleMemory() { gState.showMemory = !gState.showMemory; }

void Perf::toggleSpikes()
{
    gState.showSpikes = !gState.showSpikes;
    Debug::log(Debug::Category::General, "[PERF] perf_spikes=%s",
               gState.showSpikes ? "ON" : "OFF");
}

void Perf::toggleRenderStats() { gState.renderStats = !gState.renderStats; }
void Perf::toggleAllocAudit() { gState.allocAudit = !gState.allocAudit; gState.totalAllocations = 0; }
void Perf::toggleAudioAudit() { gState.audioAudit = !gState.audioAudit; }

void Perf::toggleLargeAabb() { gState.showLargeAabb = !gState.showLargeAabb; }

void Perf::toggleCollQueries() { gState.showCollQueries = !gState.showCollQueries; }

void Perf::toggleEntityCounts() { gState.showEntityCounts = !gState.showEntityCounts; }

void Perf::togglePerfFileLogging()
{
    gState.perfFileLogging = !gState.perfFileLogging;
    Debug::log(Debug::Category::General, "[PERF] perf_file_logging=%s",
               gState.perfFileLogging ? "ON" : "OFF");
    // DEPRECATED: file writer replaced by StructuredLogger
}

void Perf::setPreset(int p)
{
    if (p < 0 || p > 3) p = 0;
    gState.preset = p;
    applyPreset(p);
}

void Perf::applyPreset(int p) { (void)p; }

void Perf::startBenchmark(double seconds, const char* label)
{
    StreamedWorldLayer& layer = StreamedWorldLayer::instance();
    gState.benchmarkRunning = true;
    gState.benchmarkDuration = seconds;
    gState.benchmarkLabel = label && *label ? label : "benchmark";
    gState.benchmarkStartWall = (double)nowUs();
    gState.benchmarkStartFrame = static_cast<uint32_t>(gState.frameNumber);
    gState.benchmarkFrameTimes.clear();
    gState.benchmarkFrameNumbers.clear();
    gState.benchmarkViolationTimes.clear();
    gState.benchmarkViolationFrames.clear();
    const size_t estimatedFrames = static_cast<size_t>(
        std::max(1.0, seconds * 999.0));
    gState.benchmarkFrameTimes.reserve(estimatedFrames);
    gState.benchmarkFrameNumbers.reserve(estimatedFrames);
    gState.benchmarkChunksInstalledStart = layer.chunksInstalledTotal();
    gState.benchmarkChunksRemovedStart = layer.chunksRemovedTotal();
    gState.benchmarkLoadedChunksStart = layer.lastLoadedChunkCount();
    gState.benchmarkMaxLoadedChunks = layer.lastLoadedChunkCount();
    gState.benchmarkCollisionMismatchFrames = 0;
    gState.benchmarkMaxRebuildStart = layer.maxCollisionRebuildMs();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Performance, StructuredLevel::Important,
        "performance.benchmark.started", gState.benchmarkLabel,
        "labeled all-frame performance benchmark started", 0,
        {{"label", gState.benchmarkLabel},
         {"seconds", seconds},
         {"target_fps", gPerfBudget.targetFps},
         {"frame_cap", gFramePacer.maxFrames()},
         {"loaded_chunks", layer.lastLoadedChunkCount()},
         {"collided_chunks", layer.collidedChunkCount()},
         {"collision_revision", layer.collisionRevision()}},
        __FILE__, __LINE__, __FUNCTION__);
    Debug::log(Debug::Category::General,
               "[PERF] Benchmark '%s' started for %.1f seconds",
               gState.benchmarkLabel.c_str(), seconds);
}

void Perf::startStress(int npcTarget)
{
    gState.stressRunning = true;
    gState.stressTotalNpcs = npcTarget;
    gState.stressTimer = 0.0;
}

void Perf::startCombatTest()
{
    gState.combatTestRunning = true;
    gState.stressRunning = true;
    gState.stressTotalNpcs = 10;
    gState.stressTimer = 0.0;
}

void Perf::collectNpcProfile(unsigned int npcId, const char* category, double ms)
{
    PerfState& s = gState;
    int idx = -1;
    for (int i = 0; i < s.npcProfileCount; ++i)
        if (s.npcProfiles[i].id == npcId) { idx = i; break; }
    if (idx < 0 && s.npcProfileCount < PerfState::MAX_NPC_PROFILE) {
        idx = s.npcProfileCount++;
        s.npcProfiles[idx] = {};
        s.npcProfiles[idx].id = npcId;
    }
    if (idx >= 0) {
        auto& np = s.npcProfiles[idx];
        np.totalMs += ms;
        if (std::strcmp(category, "think") == 0)        np.thinkMs += ms;
        else if (std::strcmp(category, "path") == 0)    np.pathfindingMs += ms;
        else if (std::strcmp(category, "target") == 0)  np.targetAcqMs += ms;
        else if (std::strcmp(category, "vision") == 0)  np.visionMs += ms;
        else if (std::strcmp(category, "move") == 0)    np.movementMs += ms;
        else if (std::strcmp(category, "weapon") == 0)  np.weaponMs += ms;
        else if (std::strcmp(category, "combat") == 0)  np.combatMs += ms;
        else if (std::strcmp(category, "collision") == 0) np.collisionMs += ms;
        else if (std::strcmp(category, "anim") == 0)    np.animationMs += ms;
        else if (std::strcmp(category, "render") == 0)  np.renderMs += ms;
    }
}

void Perf::flushNpcProfiles()
{
    PerfState& s = gState;
    if (s.npcProfileCount < 2) return;
    for (int i = 0; i < s.npcProfileCount - 1; ++i)
        for (int j = 0; j < s.npcProfileCount - 1 - i; ++j)
            if (s.npcProfiles[j].totalMs < s.npcProfiles[j + 1].totalMs) {
                auto tmp = s.npcProfiles[j];
                s.npcProfiles[j] = s.npcProfiles[j + 1];
                s.npcProfiles[j + 1] = tmp;
            }
}
