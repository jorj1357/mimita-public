#include "perf/perf-frame.h"
#include "perf/npc-cpu-probe.h"
#include "perf/perf-spike.h"
#include "perf/perf.h"
#include "perf/perf-gpu.h"
#include "video/frame-pacer.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "debug/crash-handler.h"
#include "config.h"
#include "game/job-bridge-module.h"
#include "utils/thread-name.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <thread>
#include <atomic>
#include <windows.h>
#include <psapi.h>
#include <nlohmann/json.hpp>

extern FramePacer gFramePacer;

namespace {

struct WindowScopeStats {
    char name[64] = {};
    uint64_t calls = 0;
    double totalMs = 0.0;
    double maxMs = 0.0;
    double selfMs = 0.0;
    uint64_t allocCount = 0;
    uint64_t allocBytes = 0;
};

struct ResourceWindow {
    int frames = 0;
    int firstFrame = 0;
    int lastFrame = 0;
    double totalFrameMs = 0.0;
    double maxFrameMs = 0.0;
    int maxFrame = 0;
    uint64_t allocCount = 0;
    uint64_t allocBytes = 0;
    int maxNpcCount = 0;
    int maxEffectCount = 0;
    int maxProjectileCount = 0;
    uint64_t broadphaseQueries = 0;
    uint64_t repeatedQueries = 0;
    uint64_t chunkCellsVisited = 0;
    uint64_t uniqueTriangles = 0;
    uint64_t triangleTests = 0;
    uint64_t visibleMeshes = 0;
    uint64_t visibleTriangles = 0;
    uint64_t totalDrawCalls = 0;
    int maxBroadphaseQueries = 0;
    int maxUniqueTriangles = 0;
    int maxVisibleMeshes = 0;
    int maxVisibleTriangles = 0;
    std::array<double, 60> frameTimesMs{};
    int framesOverBudget = 0;
    double frameBudgetMs = 0.0;
    double gpuFrameMsTotal = 0.0;
    double gpuFrameMsMax = 0.0;
    uint64_t gpuFrameSamples = 0;
    uint64_t scopeEntriesDropped = 0;
    uint64_t scopeCaptureCount = 0;
    int maxScopeCaptures = 0;
    int framesScopeCaptureSaturated = 0;
    // Exact totals over every scope, before any report cap.
    double scopedSelfMs = 0.0;
    uint64_t mainThreadCpuStart100ns = 0;
    bool mainThreadCpuAvailable = false;
    WindowScopeStats scopes[256];
    int scopeCount = 0;
};

ResourceWindow gResourceWindow;

std::atomic<bool> gResourceWatchdogStop{false};
std::atomic<uint32_t> gResourceWatchdogMainThreadId{0};
std::atomic<uint32_t> gLastCompletedFrameNumber{0};
std::atomic<uint64_t> gLastCompletedFrameNanoseconds{0};
mimita::game::HostWorker gResourceWatchdogThread;

constexpr uint64_t kNpcCpuProbeSampleRate = 64;
constexpr size_t kNpcCpuProbeSiteCount =
    static_cast<size_t>(PerfCpuProbeSite::Count);
struct CpuProbeBucket {
    std::atomic<uint64_t> sequence{0};
    std::atomic<uint64_t> calls{0};
    std::atomic<uint64_t> samples{0};
    std::atomic<uint64_t> sampledCycles{0};
    std::atomic<const char*> sourceFile{nullptr};
    std::atomic<const char*> function{nullptr};
    std::atomic<int> sourceLine{0};
};
std::atomic<bool> gNpcCpuProbeEnabled{false};
std::array<CpuProbeBucket, kNpcCpuProbeSiteCount> gNpcCpuProbeBuckets{};
std::atomic<uint64_t> gNpcCpuProbeStartNs{0};
std::atomic<uint64_t> gNpcCpuProbeDeadlineNs{0};
std::atomic<uint64_t> gNpcCpuProbeNextReportNs{0};
std::atomic<uint64_t> gNpcCpuProbeLastProcessCycles{0};
std::atomic<uint64_t> gNpcCpuProbeLastProcessCpu100ns{0};
std::atomic<bool> gNpcCpuProbeProcessBaselineAvailable{false};
std::atomic_flag gNpcCpuProbeReportLock = ATOMIC_FLAG_INIT;

uint64_t steadyNowNanoseconds()
{
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}

double threadCpuMilliseconds(uint32_t threadId)
{
    HANDLE thread = OpenThread(THREAD_QUERY_LIMITED_INFORMATION, FALSE, threadId);
    if (!thread)
        return -1.0;
    FILETIME creation{}, exit{}, kernel{}, user{};
    const bool ok = GetThreadTimes(thread, &creation, &exit, &kernel, &user) != 0;
    CloseHandle(thread);
    if (!ok)
        return -1.0;
    ULARGE_INTEGER k{}, u{};
    k.LowPart = kernel.dwLowDateTime; k.HighPart = kernel.dwHighDateTime;
    u.LowPart = user.dwLowDateTime; u.HighPart = user.dwHighDateTime;
    return static_cast<double>(k.QuadPart + u.QuadPart) / 10000.0;
}

void resourceWatchdogMain()
{
    mimita::threads::ThreadNameGuard threadName("perf-watchdog");
    bool stallReported = false;
    uint64_t nextReportNs = 0;
    uint64_t nextStackNs = 0;
    uint32_t stackSequence = 0;
    while (!gResourceWatchdogStop.load(std::memory_order_relaxed)) {
        Sleep(250);
        const uint32_t threadId = gResourceWatchdogMainThreadId.load(
            std::memory_order_relaxed);
        const uint64_t lastFrameNs = gLastCompletedFrameNanoseconds.load(
            std::memory_order_relaxed);
        if (threadId == 0 || lastFrameNs == 0)
            continue;
        const uint64_t nowNs = steadyNowNanoseconds();
        const uint64_t ageMs = nowNs >= lastFrameNs ? (nowNs - lastFrameNs) / 1000000 : 0;
        if (ageMs < 1500) {
            stallReported = false;
            nextStackNs = 0;
            continue;
        }
        if (nowNs < nextReportNs)
            continue;
        nextReportNs = nowNs + 1000000000ULL;
        PerfProgressSnapshot progress;
        const bool hasProgress = perfReadProgressSnapshot(progress) &&
            progress.threadId == threadId;
        const double cpuMs = threadCpuMilliseconds(threadId);
        const uint32_t frame = gLastCompletedFrameNumber.load(std::memory_order_relaxed);
        StructuredLogger::instance().tryWriteEvent(
            StructuredCategory::Performance, StructuredLevel::Important,
            "performance.stall-watchdog", "performance",
            stallReported ? "main thread still has not completed a frame" :
                            "main thread frame completion stalled",
            frame,
            nlohmann::json{
                {"main_thread_id", threadId}, {"last_completed_frame", frame},
                {"frame_heartbeat_age_ms", ageMs}, {"main_thread_cpu_ms", cpuMs},
                {"progress_available", hasProgress},
                {"progress_label", hasProgress && progress.label ? progress.label : ""},
                {"progress_file", hasProgress && progress.file ? progress.file : ""},
                {"progress_line", hasProgress ? progress.line : 0},
                {"progress_function", hasProgress && progress.function ? progress.function : ""},
                {"progress_frame_id", hasProgress ? progress.frameId : 0},
                {"progress_depth", hasProgress ? progress.depth : 0},
                {"progress_age_ms", hasProgress && nowNs >= progress.startNanoseconds
                    ? (nowNs - progress.startNanoseconds) / 1000000 : 0}},
            __FILE__, __LINE__, __FUNCTION__);
        stallReported = true;
        if (nowNs >= nextStackNs) {
            nextStackNs = nowNs + 5000000000ULL;
            ++stackSequence;
            char stackTrace[4096] = {};
            StructuredLogger::instance().tryWriteEvent(
                StructuredCategory::Performance, StructuredLevel::Important,
                "performance.stall-stack-capture", "performance",
                "begin periodic main-thread stack capture", frame,
                nlohmann::json{{"phase", "begin"}, {"sequence", stackSequence},
                               {"main_thread_id", threadId},
                               {"frame_heartbeat_age_ms", ageMs},
                               {"last_completed_frame", frame},
                               {"main_thread_cpu_ms", cpuMs}},
                __FILE__, __LINE__, __FUNCTION__);
            const bool captured = captureThreadStackTrace(threadId, stackTrace,
                                                           sizeof(stackTrace));
            StructuredLogger::instance().tryWriteEvent(
                StructuredCategory::Performance, StructuredLevel::Important,
                "performance.stall-stack-capture", "performance",
                "finished periodic main-thread stack capture", frame,
                nlohmann::json{{"phase", "end"}, {"sequence", stackSequence},
                               {"main_thread_id", threadId},
                               {"captured", captured}, {"stack", stackTrace}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }
}

void startResourceWatchdog(uint32_t mainThreadId)
{
    if (gResourceWatchdogThread.active())
        return;
    gResourceWatchdogMainThreadId.store(mainThreadId, std::memory_order_relaxed);
    gLastCompletedFrameNanoseconds.store(steadyNowNanoseconds(),
                                         std::memory_order_relaxed);
    gResourceWatchdogStop.store(false, std::memory_order_relaxed);
    gResourceWatchdogThread.start([] { resourceWatchdogMain(); }, "perf-watchdog");
}

uint64_t currentThreadCpu100ns(bool& available)
{
    FILETIME creation{}, exit{}, kernel{}, user{};
    available = GetThreadTimes(GetCurrentThread(), &creation, &exit, &kernel, &user) != 0;
    if (!available)
        return 0;
    ULARGE_INTEGER kernelTime{};
    ULARGE_INTEGER userTime{};
    kernelTime.LowPart = kernel.dwLowDateTime;
    kernelTime.HighPart = kernel.dwHighDateTime;
    userTime.LowPart = user.dwLowDateTime;
    userTime.HighPart = user.dwHighDateTime;
    return kernelTime.QuadPart + userTime.QuadPart;
}

void emitNpcCpuProbeWindow(bool finalWindow)
{
    if (gNpcCpuProbeReportLock.test_and_set(std::memory_order_acquire))
        return;

    const uint64_t nowNs = steadyNowNanoseconds();
    const uint64_t startNs = gNpcCpuProbeStartNs.exchange(
        nowNs, std::memory_order_relaxed);
    ULONGLONG processCyclesNow = 0;
    const bool processCyclesAvailable = QueryProcessCycleTime(
        GetCurrentProcess(), &processCyclesNow) != 0;
    FILETIME creation{}, exit{}, kernel{}, user{};
    const bool processTimesAvailable = GetProcessTimes(
        GetCurrentProcess(), &creation, &exit, &kernel, &user) != 0;
    ULARGE_INTEGER processCpu100nsNow{};
    if (processTimesAvailable) {
        ULARGE_INTEGER kernelTime{}, userTime{};
        kernelTime.LowPart = kernel.dwLowDateTime;
        kernelTime.HighPart = kernel.dwHighDateTime;
        userTime.LowPart = user.dwLowDateTime;
        userTime.HighPart = user.dwHighDateTime;
        processCpu100nsNow.QuadPart = kernelTime.QuadPart + userTime.QuadPart;
    }
    const bool processBaselineAvailable = gNpcCpuProbeProcessBaselineAvailable.exchange(
        processCyclesAvailable && processTimesAvailable,
        std::memory_order_relaxed);
    const uint64_t processCyclesBefore = gNpcCpuProbeLastProcessCycles.exchange(
        processCyclesAvailable ? processCyclesNow : 0, std::memory_order_relaxed);
    const uint64_t processCycleDelta = processCyclesAvailable &&
        processBaselineAvailable &&
        processCyclesNow >= processCyclesBefore
        ? processCyclesNow - processCyclesBefore : 0;
    const uint64_t processCpuBefore = gNpcCpuProbeLastProcessCpu100ns.exchange(
        processTimesAvailable ? processCpu100nsNow.QuadPart : 0,
        std::memory_order_relaxed);
    const uint64_t processCpuDelta100ns =
        processTimesAvailable && processBaselineAvailable &&
        processCpu100nsNow.QuadPart >= processCpuBefore
        ? processCpu100nsNow.QuadPart - processCpuBefore : 0;
    const double processCpuMs = static_cast<double>(processCpuDelta100ns) / 10000.0;
    const uint64_t windowMs = nowNs >= startNs
        ? (nowNs - startNs) / 1000000ULL : 0;
    SYSTEM_INFO systemInfo{};
    GetSystemInfo(&systemInfo);
    const uint32_t logicalCpuCount = std::max<uint32_t>(
        1, static_cast<uint32_t>(systemInfo.dwNumberOfProcessors));
    nlohmann::json sites = nlohmann::json::array();
    uint64_t allCalls = 0;
    uint64_t allSamples = 0;
    for (size_t i = 0; i < kNpcCpuProbeSiteCount; ++i) {
        CpuProbeBucket& bucket = gNpcCpuProbeBuckets[i];
        const uint64_t calls = bucket.calls.exchange(0, std::memory_order_relaxed);
        const uint64_t samples = bucket.samples.exchange(0, std::memory_order_relaxed);
        const uint64_t sampledCycles = bucket.sampledCycles.exchange(
            0, std::memory_order_relaxed);
        allCalls += calls;
        allSamples += samples;
        if (calls == 0 && samples == 0)
            continue;
        const uint64_t estimatedCycles = sampledCycles * kNpcCpuProbeSampleRate;
        const double cycleShare = processCycleDelta > 0
            ? 100.0 * static_cast<double>(estimatedCycles) /
                static_cast<double>(processCycleDelta)
            : 0.0;
        const double estimatedCpuMs = processCpuMs * cycleShare / 100.0;
        sites.push_back({
            {"source_file", bucket.sourceFile.load(std::memory_order_relaxed)
                ? bucket.sourceFile.load(std::memory_order_relaxed) : ""},
            {"source_line", bucket.sourceLine.load(std::memory_order_relaxed)},
            {"function", bucket.function.load(std::memory_order_relaxed)
                ? bucket.function.load(std::memory_order_relaxed) : ""},
            {"call_count", calls}, {"sample_count", samples},
            {"sample_rate", kNpcCpuProbeSampleRate},
            {"sampled_cycle_count", sampledCycles},
            {"estimated_process_cpu_cycle_share_percent", cycleShare},
            {"estimated_process_cpu_ms", estimatedCpuMs},
            {"estimated_one_logical_cpu_percent", windowMs > 0
                ? estimatedCpuMs * 100.0 / static_cast<double>(windowMs) : 0.0},
            {"estimated_whole_host_cpu_percent", windowMs > 0
                ? estimatedCpuMs * 100.0 /
                    (static_cast<double>(windowMs) * logicalCpuCount) : 0.0}
        });
    }

    if (allCalls > 0 || allSamples > 0) {
        try {
            StructuredLogger::instance().tryWriteEvent(
                StructuredCategory::Performance, StructuredLevel::Important,
                "performance.cpu-callsite-window", "performance.cpu-probe",
                finalWindow ? "bounded sampled CPU attribution window ended" :
                              "bounded sampled CPU attribution window",
                0,
                nlohmann::json{
                    {"window_ms", windowMs}, {"call_count", allCalls},
                    {"sample_count", allSamples},
                    {"sample_rate", kNpcCpuProbeSampleRate},
                    {"process_cycle_delta", processCycleDelta},
                    {"process_cpu_ms", processCpuMs},
                    {"process_cpu_ms_available", processTimesAvailable &&
                        processBaselineAvailable},
                    {"logical_cpu_count", logicalCpuCount},
                    {"process_cpu_percent_of_one_logical_cpu", windowMs > 0
                        ? processCpuMs * 100.0 / static_cast<double>(windowMs) : 0.0},
                    {"process_cpu_percent_of_whole_host", windowMs > 0
                        ? processCpuMs * 100.0 /
                            (static_cast<double>(windowMs) * logicalCpuCount) : 0.0},
                    {"sites", sites},
                    {"process_cycle_counter_available",
                        processCyclesAvailable && processBaselineAvailable},
                    {"estimation_method",
                        "per-site sampled thread cycles scaled by 64 for share of process cycles; share multiplied by same-window GetProcessTimes CPU milliseconds"},
                    {"site_percentages_are_estimates", true},
                    {"site_scopes_may_overlap", true},
                    {"final_window", finalWindow},
                    {"cycle_counts_are_not_elapsed_time", true},
                    {"callsites_may_run_on_multiple_threads", true}},
                __FILE__, __LINE__, __FUNCTION__);
        } catch (...) {
            // Diagnostics must never interrupt the NPC update path.
        }
    }
    gNpcCpuProbeReportLock.clear(std::memory_order_release);
}

void maybeReportNpcCpuProbeWindow()
{
    const uint64_t nowNs = steadyNowNanoseconds();
    if (nowNs >= gNpcCpuProbeDeadlineNs.load(std::memory_order_relaxed)) {
        if (gNpcCpuProbeEnabled.exchange(false, std::memory_order_relaxed))
            emitNpcCpuProbeWindow(true);
        return;
    }

    uint64_t nextReportNs = gNpcCpuProbeNextReportNs.load(std::memory_order_relaxed);
    if (nowNs >= nextReportNs && gNpcCpuProbeNextReportNs.compare_exchange_strong(
            nextReportNs, nowNs + 1000000000ULL, std::memory_order_relaxed))
        emitNpcCpuProbeWindow(false);
}

void resetResourceWindow()
{
    gResourceWindow = ResourceWindow{};
}

WindowScopeStats* scopeStatsFor(const char* name)
{
    for (int i = 0; i < gResourceWindow.scopeCount; ++i)
        if (std::strncmp(gResourceWindow.scopes[i].name, name, sizeof(gResourceWindow.scopes[i].name)) == 0)
            return &gResourceWindow.scopes[i];
    if (gResourceWindow.scopeCount >=
        static_cast<int>(sizeof(gResourceWindow.scopes) / sizeof(gResourceWindow.scopes[0])))
        return nullptr;
    WindowScopeStats& out = gResourceWindow.scopes[gResourceWindow.scopeCount++];
    std::snprintf(out.name, sizeof(out.name), "%s", name ? name : "?");
    return &out;
}

void accumulateResourceFrame(const PerfFrame& frame)
{
    if (gResourceWindow.frames == 0) {
        gResourceWindow.firstFrame = frame.frameNumber;
        gResourceWindow.mainThreadCpuStart100ns = currentThreadCpu100ns(
            gResourceWindow.mainThreadCpuAvailable);
    }
    gResourceWindow.lastFrame = frame.frameNumber;
    gResourceWindow.scopeCaptureCount += static_cast<uint64_t>(gPerfScopeCount);
    gResourceWindow.maxScopeCaptures = std::max(
        gResourceWindow.maxScopeCaptures, gPerfScopeCount);
    if (gPerfScopeCount >= MAX_SCOPES_PER_FRAME) {
        ++gResourceWindow.framesScopeCaptureSaturated;
        // Silent saturation made heavy frames look cheap: rendering scopes are
        // recorded late and were dropped at the cap. Emit bounded evidence so a
        // missing scope is never mistaken for a fast one.
        static auto sLastSaturationLog = std::chrono::steady_clock::time_point{};
        const auto saturationNow = std::chrono::steady_clock::now();
        if (sLastSaturationLog == std::chrono::steady_clock::time_point{} ||
            saturationNow - sLastSaturationLog >= std::chrono::seconds(1)) {
            sLastSaturationLog = saturationNow;
            try {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Performance,
                    StructuredLevel::Important,
                    "perf.scope.saturation", "performance",
                    "scope capture reached the per-frame cap; later scopes were not recorded",
                    static_cast<uint32_t>(frame.frameNumber),
                    nlohmann::json{
                        {"frame", frame.frameNumber},
                        {"scopes", gPerfScopeCount},
                        {"cap", MAX_SCOPES_PER_FRAME},
                        {"frames_saturated", gResourceWindow.framesScopeCaptureSaturated}},
                    __FILE__, __LINE__, __FUNCTION__);
            } catch (...) {
                // Instrumentation must never interrupt the frame.
            }
        }
    }
    if (gResourceWindow.frames < static_cast<int>(gResourceWindow.frameTimesMs.size()))
        gResourceWindow.frameTimesMs[gResourceWindow.frames] = frame.totalMs;
    if (frame.totalMs > frame.budgetMs)
        ++gResourceWindow.framesOverBudget;
    gResourceWindow.frameBudgetMs += frame.budgetMs;
    ++gResourceWindow.frames;
    gResourceWindow.totalFrameMs += frame.totalMs;
    if (frame.totalMs > gResourceWindow.maxFrameMs) {
        gResourceWindow.maxFrameMs = frame.totalMs;
        gResourceWindow.maxFrame = frame.frameNumber;
    }
    gResourceWindow.allocCount += frame.allocCount;
    gResourceWindow.allocBytes += frame.allocBytes;
    gResourceWindow.maxNpcCount = std::max(gResourceWindow.maxNpcCount, frame.npcCount);
    gResourceWindow.maxEffectCount = std::max(gResourceWindow.maxEffectCount, frame.effectCount);
    gResourceWindow.maxProjectileCount = std::max(gResourceWindow.maxProjectileCount, frame.projectileCount);
    gResourceWindow.broadphaseQueries += frame.broadphaseQueries;
    gResourceWindow.repeatedQueries += frame.repeatedQueries;
    gResourceWindow.chunkCellsVisited += frame.chunkCellsVisited;
    gResourceWindow.uniqueTriangles += frame.uniqueTriangles;
    gResourceWindow.triangleTests += frame.triangleTests;
    gResourceWindow.visibleMeshes += frame.visibleMeshes;
    gResourceWindow.visibleTriangles += frame.visibleTriangles;
    gResourceWindow.totalDrawCalls += frame.totalDrawCalls;
    gResourceWindow.maxBroadphaseQueries = std::max(gResourceWindow.maxBroadphaseQueries, frame.broadphaseQueries);
    gResourceWindow.maxUniqueTriangles = std::max(gResourceWindow.maxUniqueTriangles, frame.uniqueTriangles);
    gResourceWindow.maxVisibleMeshes = std::max(gResourceWindow.maxVisibleMeshes, frame.visibleMeshes);
    gResourceWindow.maxVisibleTriangles = std::max(gResourceWindow.maxVisibleTriangles, frame.visibleTriangles);
    if (PerfGpu::enabled()) {
        const double gpuFrameMs = PerfGpu::lastCompletedFrameMs();
        if (gpuFrameMs > 0.0) {
            gResourceWindow.gpuFrameMsTotal += gpuFrameMs;
            gResourceWindow.gpuFrameMsMax = std::max(
                gResourceWindow.gpuFrameMsMax, gpuFrameMs);
            ++gResourceWindow.gpuFrameSamples;
        }
    }
    double childMs[MAX_SCOPES_PER_FRAME] = {};
    for (int i = 0; i < gPerfScopeCount; ++i) {
        const PerfScopeCapture& scope = gPerfScopes[i];
        if (scope.parentIndex >= 0 && scope.parentIndex < gPerfScopeCount)
            childMs[scope.parentIndex] +=
                static_cast<double>(scope.cyclesInclusive) / 1000000.0;
    }
    for (int i = 0; i < gPerfScopeCount; ++i) {
        const PerfScopeCapture& in = gPerfScopes[i];
        const double inclusiveMs = static_cast<double>(in.cyclesInclusive) / 1000000.0;
        const double selfMs = std::max(0.0, inclusiveMs - childMs[i]);
        // Exact total over every scope, whether or not the name table or the
        // report row cap can hold it.
        gResourceWindow.scopedSelfMs += selfMs;
        WindowScopeStats* out = scopeStatsFor(in.label);
        if (!out) {
            ++gResourceWindow.scopeEntriesDropped;
            continue;
        }
        out->calls += in.callCount;
        out->totalMs += inclusiveMs;
        out->maxMs = std::max(out->maxMs, inclusiveMs);
        out->selfMs += selfMs;
        out->allocCount += in.allocCount;
        out->allocBytes += in.allocBytes;
    }
}

// Compact time-based slice for periodic hitch evidence. The full 60-frame
// resource window is too coarse on a slow frame and can cover more than a
// second; this slice is bounded by wall-clock time so a sustained session can
// be compared at roughly 200 ms resolution without dumping every frame.
struct FastSliceScope {
    char name[64] = {};
    uint32_t calls = 0;
    double totalMs = 0.0;
    double maxMs = 0.0;
    uint64_t allocCount = 0;
    uint64_t allocBytes = 0;
};

struct FastSlice {
    uint64_t startNs = 0;
    uint32_t frames = 0;
    double sumMs = 0.0;
    double maxMs = 0.0;
    uint32_t overBudget = 0;
    std::array<double, 240> samples{};
    uint32_t sampleCount = 0;
    uint64_t allocCount = 0;
    uint64_t allocBytes = 0;
    int maxNpcs = 0;
    int maxEffects = 0;
    int maxBlood = 0;
    int maxCorpses = 0;
    int maxAudio = 0;
    int maxProjectiles = 0;
    FastSliceScope scopes[48];
    int scopeCount = 0;
};

FastSlice gFastSlice;

FastSliceScope* fastScopeFor(const char* name)
{
    for (int i = 0; i < gFastSlice.scopeCount; ++i)
        if (std::strncmp(gFastSlice.scopes[i].name, name,
                         sizeof(gFastSlice.scopes[i].name)) == 0)
            return &gFastSlice.scopes[i];
    if (gFastSlice.scopeCount >=
        static_cast<int>(sizeof(gFastSlice.scopes) / sizeof(gFastSlice.scopes[0])))
        return nullptr;
    FastSliceScope& out = gFastSlice.scopes[gFastSlice.scopeCount++];
    std::snprintf(out.name, sizeof(out.name), "%s", name ? name : "?");
    return &out;
}

void accumulateFastSlice(const PerfFrame& frame, const PerfState& state)
{
    const uint64_t nowNs = steadyNowNanoseconds();
    if (gFastSlice.startNs == 0)
        gFastSlice.startNs = nowNs;
    ++gFastSlice.frames;
    gFastSlice.sumMs += frame.totalMs;
    gFastSlice.maxMs = std::max(gFastSlice.maxMs, frame.totalMs);
    if (frame.totalMs > frame.budgetMs)
        ++gFastSlice.overBudget;
    if (gFastSlice.sampleCount < gFastSlice.samples.size())
        gFastSlice.samples[gFastSlice.sampleCount++] = frame.totalMs;
    gFastSlice.allocCount += frame.allocCount;
    gFastSlice.allocBytes += frame.allocBytes;
    gFastSlice.maxNpcs = std::max(gFastSlice.maxNpcs, frame.npcCount);
    gFastSlice.maxEffects = std::max(gFastSlice.maxEffects, frame.effectCount);
    gFastSlice.maxBlood = std::max(gFastSlice.maxBlood, state.bloodCount);
    gFastSlice.maxCorpses = std::max(gFastSlice.maxCorpses, frame.corpseCount);
    gFastSlice.maxAudio = std::max(gFastSlice.maxAudio, frame.audioCount);
    gFastSlice.maxProjectiles = std::max(gFastSlice.maxProjectiles, frame.projectileCount);

    for (int i = 0; i < frame.entryCount; ++i) {
        const PerfBreakdownEntry& entry = frame.entries[i];
        FastSliceScope* scope = fastScopeFor(entry.label);
        if (!scope) continue;
        scope->calls += entry.callCount;
        scope->totalMs += entry.inclMs;
        scope->maxMs = std::max(scope->maxMs, entry.inclMs);
        scope->allocCount += entry.allocCount;
        scope->allocBytes += entry.allocBytes;
    }
}

void emitFastSliceIfDue(const PerfFrame& lastFrame, const PerfState& state)
{
    if (gFastSlice.startNs == 0)
        return;
    const uint64_t nowNs = steadyNowNanoseconds();
    const double elapsedMs = static_cast<double>(nowNs - gFastSlice.startNs) / 1e6;
    if (elapsedMs < 200.0)
        return;

    PROCESS_MEMORY_COUNTERS_EX memory{};
    const bool memoryOk = GetProcessMemoryInfo(
        GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory),
        sizeof(memory)) != 0;
    const StructuredLogger::IoStats io = StructuredLogger::instance().ioStats(false);

    std::array<double, 240> sorted = gFastSlice.samples;
    const int count = std::min(gFastSlice.sampleCount,
        static_cast<uint32_t>(sorted.size()));
    std::sort(sorted.begin(), sorted.begin() + count);
    auto pct = [&](double p) {
        if (count <= 0) return 0.0;
        return sorted[std::min(count - 1,
            static_cast<int>(std::ceil(count * p)) - 1)];
    };

    std::vector<const FastSliceScope*> slowScopes;
    std::vector<const FastSliceScope*> allocatingScopes;
    slowScopes.reserve(gFastSlice.scopeCount);
    allocatingScopes.reserve(gFastSlice.scopeCount);
    for (int i = 0; i < gFastSlice.scopeCount; ++i) {
        slowScopes.push_back(&gFastSlice.scopes[i]);
        if (gFastSlice.scopes[i].allocBytes > 0)
            allocatingScopes.push_back(&gFastSlice.scopes[i]);
    }
    std::sort(slowScopes.begin(), slowScopes.end(),
        [](const FastSliceScope* a, const FastSliceScope* b) {
            return a->maxMs > b->maxMs;
        });
    std::sort(allocatingScopes.begin(), allocatingScopes.end(),
        [](const FastSliceScope* a, const FastSliceScope* b) {
            return a->allocBytes > b->allocBytes;
        });
    auto scopeJson = [](const FastSliceScope& scope) {
        return nlohmann::json{{"name", scope.name}, {"calls", scope.calls},
                              {"total_ms", scope.totalMs}, {"max_ms", scope.maxMs},
                              {"alloc_count", scope.allocCount},
                              {"alloc_bytes", scope.allocBytes}};
    };
    nlohmann::json scopes = nlohmann::json::array();
    for (size_t i = 0; i < slowScopes.size() && i < 10; ++i)
        scopes.push_back(scopeJson(*slowScopes[i]));
    nlohmann::json allocScopes = nlohmann::json::array();
    for (size_t i = 0; i < allocatingScopes.size() && i < 10; ++i)
        allocScopes.push_back(scopeJson(*allocatingScopes[i]));

    static uint64_t sSessionStartNs = 0;
    static uint64_t sSessionFirstWorkingSet = 0;
    static uint64_t sSessionFirstPrivate = 0;
    static uint64_t sSessionFirstAlloc = 0;
    static uint64_t sLastSessionGrowthNs = 0;
    if (sSessionStartNs == 0) {
        sSessionStartNs = nowNs;
        sLastSessionGrowthNs = nowNs;
    }
    if (memoryOk && sSessionFirstWorkingSet == 0) {
        sSessionFirstWorkingSet = memory.WorkingSetSize;
        sSessionFirstPrivate = memory.PrivateUsage;
        sSessionFirstAlloc = state.totalAllocations;
    }

    StructuredLogger::instance().writeEvent(
        StructuredCategory::Performance, StructuredLevel::Important,
        "performance.frame-slice", "performance", "200ms hitch evidence slice",
        static_cast<uint32_t>(lastFrame.frameNumber),
        nlohmann::json{
            {"window_ms", elapsedMs},
            {"frames", gFastSlice.frames},
            {"frame_avg_ms", gFastSlice.sumMs / std::max(1u, gFastSlice.frames)},
            {"frame_max_ms", gFastSlice.maxMs},
            {"frame_p50_ms", pct(0.50)},
            {"frame_p95_ms", pct(0.95)},
            {"frame_p99_ms", pct(0.99)},
            {"frames_over_budget", gFastSlice.overBudget},
            {"alloc_count", gFastSlice.allocCount},
            {"alloc_bytes", gFastSlice.allocBytes},
            {"memory_available", memoryOk},
            {"working_set_bytes", memoryOk ? memory.WorkingSetSize : 0},
            {"private_bytes", memoryOk ? memory.PrivateUsage : 0},
            {"pagefile_usage_bytes", memoryOk ? memory.PagefileUsage : 0},
            {"logger_events_total", io.eventsWritten},
            {"logger_bytes_total", io.bytesWritten},
            {"logger_flushes_total", io.flushCount},
            {"npcs", gFastSlice.maxNpcs},
            {"players", state.playerCount},
            {"effects", gFastSlice.maxEffects},
            {"blood_particles", gFastSlice.maxBlood},
            {"corpses", gFastSlice.maxCorpses},
            {"audio", gFastSlice.maxAudio},
            {"projectiles", gFastSlice.maxProjectiles},
            {"animation_set_cache", state.animationSetCacheCount},
            {"animation_clip_cache", state.animationClipCacheCount},
            {"avatar_pending_loads", state.avatarPendingLoads},
            {"avatar_cache_entries", state.avatarCacheEntries},
            {"model_upload_cache_entries", state.modelUploadCacheEntries},
            {"replay_memory_mb", state.replayMemoryMb},
            {"scopes", std::move(scopes)},
            {"alloc_scopes", std::move(allocScopes)}},
        __FILE__, __LINE__, __FUNCTION__);

    if (nowNs - sLastSessionGrowthNs >= 30000000000ull) {
        sLastSessionGrowthNs = nowNs;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Performance, StructuredLevel::Important,
            "performance.session-growth", "performance",
            "30s retained-resource growth snapshot",
            static_cast<uint32_t>(lastFrame.frameNumber),
            nlohmann::json{
                {"session_elapsed_s",
                 static_cast<double>(nowNs - sSessionStartNs) / 1e9},
                {"working_set_bytes", memoryOk ? memory.WorkingSetSize : 0},
                {"working_set_delta_bytes", memoryOk && sSessionFirstWorkingSet != 0
                    ? (int64_t)memory.WorkingSetSize -
                      (int64_t)sSessionFirstWorkingSet : 0},
                {"private_bytes", memoryOk ? memory.PrivateUsage : 0},
                {"private_delta_bytes", memoryOk && sSessionFirstPrivate != 0
                    ? (int64_t)memory.PrivateUsage -
                      (int64_t)sSessionFirstPrivate : 0},
                {"total_allocations", state.totalAllocations},
                {"allocation_delta", state.totalAllocations >= sSessionFirstAlloc
                    ? state.totalAllocations - sSessionFirstAlloc : 0},
                {"npcs", state.npcCount},
                {"effects", state.effectCount},
                {"blood_particles", state.bloodCount},
                {"corpses", state.corpseCount},
                {"animation_set_cache", state.animationSetCacheCount},
                {"animation_clip_cache", state.animationClipCacheCount},
                {"avatar_pending_loads", state.avatarPendingLoads},
                {"avatar_cache_entries", state.avatarCacheEntries},
                {"model_upload_cache_entries", state.modelUploadCacheEntries},
                {"replay_memory_mb", state.replayMemoryMb},
                {"logger_events_total", io.eventsWritten},
                {"logger_bytes_total", io.bytesWritten}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    gFastSlice = FastSlice{};
    gFastSlice.startNs = nowNs;
}

void emitResourceWindowSummary()
{
    if (gResourceWindow.frames == 0) return;

    PROCESS_MEMORY_COUNTERS_EX memory{};
    const bool memoryOk = GetProcessMemoryInfo(
        GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory),
        sizeof(memory)) != 0;
    const StructuredLogger::IoStats io = StructuredLogger::instance().ioStats(true);
    std::array<double, 60> sortedFrameTimes = gResourceWindow.frameTimesMs;
    const int measuredFrames = std::min(
        gResourceWindow.frames, static_cast<int>(sortedFrameTimes.size()));
    std::sort(sortedFrameTimes.begin(), sortedFrameTimes.begin() + measuredFrames);
    const int p95Index = measuredFrames > 0
        ? std::max(0, static_cast<int>(std::ceil(measuredFrames * 0.95)) - 1) : 0;
    const int p99Index = measuredFrames > 0
        ? std::max(0, static_cast<int>(std::ceil(measuredFrames * 0.99)) - 1) : 0;
    bool mainThreadCpuEndAvailable = false;
    const uint64_t mainThreadCpuEnd100ns = currentThreadCpu100ns(mainThreadCpuEndAvailable);
    const bool mainThreadCpuMeasured = gResourceWindow.mainThreadCpuAvailable &&
        mainThreadCpuEndAvailable &&
        mainThreadCpuEnd100ns >= gResourceWindow.mainThreadCpuStart100ns;
    const double mainThreadCpuMs = mainThreadCpuMeasured
        ? static_cast<double>(mainThreadCpuEnd100ns -
                              gResourceWindow.mainThreadCpuStart100ns) / 10000.0
        : 0.0;

    // Bounded payloads: the whole scope table exceeded the 16 KB host log
    // payload limit and arrived as an unparsable {"raw": ...} field. Emit the
    // core window without scopes, then the largest scopes in a second,
    // size-bounded record.
    constexpr int kResourceWindowTopScopes = 48;
    std::vector<int> scopeOrder;
    scopeOrder.reserve(static_cast<size_t>(gResourceWindow.scopeCount));
    for (int i = 0; i < gResourceWindow.scopeCount; ++i)
        scopeOrder.push_back(i);
    std::sort(scopeOrder.begin(), scopeOrder.end(), [](int a, int b) {
        return gResourceWindow.scopes[a].selfMs >
               gResourceWindow.scopes[b].selfMs;
    });
    nlohmann::json scopes = nlohmann::json::array();
    const int topScopeCount = std::min<int>(
        kResourceWindowTopScopes, static_cast<int>(scopeOrder.size()));
    for (int i = 0; i < topScopeCount; ++i) {
        const WindowScopeStats& s = gResourceWindow.scopes[scopeOrder[i]];
        scopes.push_back({
            {"name", s.name}, {"calls", s.calls},
            {"total_ms", s.totalMs}, {"max_ms", s.maxMs},
            {"self_ms", s.selfMs},
            {"alloc_count", s.allocCount}, {"alloc_bytes", s.allocBytes}});
    }
    // What the row cap hid, so a short list cannot look like missing time.
    double omittedSelfMs = 0.0;
    for (int i = topScopeCount; i < gResourceWindow.scopeCount; ++i)
        omittedSelfMs += gResourceWindow.scopes[scopeOrder[i]].selfMs;
    const double scopedSelfPerFrame = gResourceWindow.frames > 0
        ? gResourceWindow.scopedSelfMs / gResourceWindow.frames : 0.0;
    const double frameAverageMs = gResourceWindow.totalFrameMs /
        std::max(1, gResourceWindow.frames);

    nlohmann::json fields = {
        {"window_frames", gResourceWindow.frames},
        {"frame_start", gResourceWindow.firstFrame},
        {"frame_end", gResourceWindow.lastFrame},
        {"frame_total_ms", gResourceWindow.totalFrameMs},
        {"frame_average_ms", gResourceWindow.totalFrameMs / std::max(1, gResourceWindow.frames)},
        {"frame_max_ms", gResourceWindow.maxFrameMs},
        {"frame_max_number", gResourceWindow.maxFrame},
        {"target_fps", gResourceWindow.frames > 0 && gResourceWindow.frameBudgetMs > 0.0
            ? 1000.0 * gResourceWindow.frames / gResourceWindow.frameBudgetMs : 0.0},
        {"frames_over_target_budget", gResourceWindow.framesOverBudget},
        {"frames_over_target_budget_percent", 100.0 * gResourceWindow.framesOverBudget /
            std::max(1, gResourceWindow.frames)},
        {"frame_p95_ms", measuredFrames > 0 ? sortedFrameTimes[p95Index] : 0.0},
        {"frame_p99_ms", measuredFrames > 0 ? sortedFrameTimes[p99Index] : 0.0},
        {"gpu_timer_queries_enabled", PerfGpu::enabled()},
        {"gpu_frame_samples", gResourceWindow.gpuFrameSamples},
        {"gpu_captured_regions_ms_average", gResourceWindow.gpuFrameSamples > 0
            ? gResourceWindow.gpuFrameMsTotal / gResourceWindow.gpuFrameSamples : 0.0},
        {"gpu_captured_regions_ms_max", gResourceWindow.gpuFrameMsMax},
        {"scope_entries_dropped", gResourceWindow.scopeEntriesDropped},
        {"scope_capture_entries", gResourceWindow.scopeCaptureCount},
        {"scope_capture_max_per_frame", gResourceWindow.maxScopeCaptures},
        {"frames_scope_capture_saturated", gResourceWindow.framesScopeCaptureSaturated},
        {"scope_names_used", gResourceWindow.scopeCount},
        {"scopes_omitted", std::max(0, gResourceWindow.scopeCount - topScopeCount)},
        {"omitted_self_ms", omittedSelfMs / std::max(1, gResourceWindow.frames)},
        {"scoped_self_ms", scopedSelfPerFrame},
        {"other_ms", std::max(0.0, frameAverageMs - scopedSelfPerFrame)},
        {"main_thread_cpu_measured", mainThreadCpuMeasured},
        {"main_thread_cpu_ms_total", mainThreadCpuMs},
        {"main_thread_cpu_ms_average", mainThreadCpuMs /
            std::max(1, gResourceWindow.frames)},
        {"alloc_count", gResourceWindow.allocCount},
        {"alloc_bytes", gResourceWindow.allocBytes},
        {"max_npc_count", gResourceWindow.maxNpcCount},
        {"max_effect_count", gResourceWindow.maxEffectCount},
        {"max_projectile_count", gResourceWindow.maxProjectileCount},
        {"broadphase_queries", gResourceWindow.broadphaseQueries},
        {"repeated_queries", gResourceWindow.repeatedQueries},
        {"chunk_cells_visited", gResourceWindow.chunkCellsVisited},
        {"unique_triangles", gResourceWindow.uniqueTriangles},
        {"triangle_tests", gResourceWindow.triangleTests},
        {"visible_meshes", gResourceWindow.visibleMeshes},
        {"visible_triangles", gResourceWindow.visibleTriangles},
        {"total_draw_calls", gResourceWindow.totalDrawCalls},
        {"max_broadphase_queries_frame", gResourceWindow.maxBroadphaseQueries},
        {"max_unique_triangles_frame", gResourceWindow.maxUniqueTriangles},
        {"max_visible_meshes_frame", gResourceWindow.maxVisibleMeshes},
        {"max_visible_triangles_frame", gResourceWindow.maxVisibleTriangles},
        {"logger_events_written", io.eventsWritten},
        {"logger_bytes_written", io.bytesWritten},
        {"logger_flush_count", io.flushCount},
        {"logger_flush_ms", static_cast<double>(io.flushMicroseconds) / 1000.0},
        {"logger_mutex_wait_ms", static_cast<double>(io.mutexWaitMicroseconds) / 1000.0},
        {"logger_mutex_hold_ms", static_cast<double>(io.mutexHoldMicroseconds) / 1000.0},
        {"memory_available", memoryOk},
        {"working_set_bytes", memoryOk ? memory.WorkingSetSize : 0},
        {"private_bytes", memoryOk ? memory.PrivateUsage : 0},
        {"pagefile_usage_bytes", memoryOk ? memory.PagefileUsage : 0}
    };
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Performance, StructuredLevel::Important,
        "performance.resource-window", "performance", "60-frame-summary",
        static_cast<uint32_t>(gResourceWindow.lastFrame), fields,
        __FILE__, __LINE__, __FUNCTION__);
    if (!scopes.empty()) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Performance, StructuredLevel::Important,
            "performance.resource-window.scopes", "performance",
            "largest self-time scopes in the 60-frame window",
            static_cast<uint32_t>(gResourceWindow.lastFrame),
            nlohmann::json{
                {"frame_end", gResourceWindow.lastFrame},
                {"scope_count", gResourceWindow.scopeCount},
                {"top_scopes", topScopeCount},
                {"scopes", scopes}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    resetResourceWindow();
}

}

// ── Global state ────────────────────────────────────────────

PerfFrame gFrameHistory[FRAME_HISTORY_CAPACITY];
int gFrameHistoryIndex = 0;
int gFrameHistoryCount = 0;

void perfStartResourceWatchdog(uint32_t mainThreadId)
{
    startResourceWatchdog(mainThreadId);
}

void perfStartNpcCpuProbe(uint32_t durationSeconds)
{
    // A listen host starts both its local process probe and the server command.
    // Treat the second request in that same process as idempotent.
    if (gNpcCpuProbeEnabled.load(std::memory_order_acquire))
        return;
    durationSeconds = std::clamp(durationSeconds, 1U, 30U);
    const uint64_t nowNs = steadyNowNanoseconds();
    ULONGLONG processCycles = 0;
    const bool hasProcessCycles = QueryProcessCycleTime(
        GetCurrentProcess(), &processCycles) != 0;
    for (CpuProbeBucket& bucket : gNpcCpuProbeBuckets) {
        bucket.sequence.store(0, std::memory_order_relaxed);
        bucket.calls.store(0, std::memory_order_relaxed);
        bucket.samples.store(0, std::memory_order_relaxed);
        bucket.sampledCycles.store(0, std::memory_order_relaxed);
    }
    gNpcCpuProbeStartNs.store(nowNs, std::memory_order_relaxed);
    gNpcCpuProbeDeadlineNs.store(nowNs +
        static_cast<uint64_t>(durationSeconds) * 1000000000ULL,
        std::memory_order_relaxed);
    gNpcCpuProbeNextReportNs.store(nowNs + 1000000000ULL,
                                   std::memory_order_relaxed);
    gNpcCpuProbeLastProcessCycles.store(hasProcessCycles ? processCycles : 0,
                                        std::memory_order_relaxed);
    FILETIME creation{}, exit{}, kernel{}, user{};
    const bool hasProcessTimes = GetProcessTimes(
        GetCurrentProcess(), &creation, &exit, &kernel, &user) != 0;
    ULARGE_INTEGER processCpu100ns{};
    if (hasProcessTimes) {
        ULARGE_INTEGER kernelTime{}, userTime{};
        kernelTime.LowPart = kernel.dwLowDateTime;
        kernelTime.HighPart = kernel.dwHighDateTime;
        userTime.LowPart = user.dwLowDateTime;
        userTime.HighPart = user.dwHighDateTime;
        processCpu100ns.QuadPart = kernelTime.QuadPart + userTime.QuadPart;
    }
    gNpcCpuProbeLastProcessCpu100ns.store(
        hasProcessTimes ? processCpu100ns.QuadPart : 0,
        std::memory_order_relaxed);
    gNpcCpuProbeProcessBaselineAvailable.store(hasProcessCycles,
                                                std::memory_order_relaxed);
    if (!hasProcessTimes)
        gNpcCpuProbeProcessBaselineAvailable.store(false,
                                                   std::memory_order_relaxed);
    gNpcCpuProbeEnabled.store(true, std::memory_order_release);
}

void perfStopNpcCpuProbe()
{
    if (gNpcCpuProbeEnabled.exchange(false, std::memory_order_acq_rel))
        emitNpcCpuProbeWindow(true);
}

PerfNpcCpuProbe::PerfNpcCpuProbe(PerfCpuProbeSite site, const char* sourceFile,
                                 int sourceLine, const char* functionName) noexcept
    : site_(site), sourceFile_(sourceFile), functionName_(functionName),
      sourceLine_(sourceLine)
{
    if (!gNpcCpuProbeEnabled.load(std::memory_order_relaxed))
        return;
    const size_t index = static_cast<size_t>(site_);
    if (index >= kNpcCpuProbeSiteCount)
        return;
    const uint64_t nowNs = steadyNowNanoseconds();
    if (nowNs >= gNpcCpuProbeDeadlineNs.load(std::memory_order_relaxed)) {
        maybeReportNpcCpuProbeWindow();
        return;
    }

    CpuProbeBucket& bucket = gNpcCpuProbeBuckets[index];
    const char* emptySource = nullptr;
    if (bucket.sourceFile.compare_exchange_strong(
            emptySource, sourceFile_, std::memory_order_relaxed)) {
        bucket.function.store(functionName_, std::memory_order_relaxed);
        bucket.sourceLine.store(sourceLine_, std::memory_order_relaxed);
    }
    bucket.calls.fetch_add(1, std::memory_order_relaxed);
    const uint64_t sequence = bucket.sequence.fetch_add(
        1, std::memory_order_relaxed) + 1;
    if (sequence % kNpcCpuProbeSampleRate != 0)
        return;

    ULONGLONG cycles = 0;
    if (!QueryThreadCycleTime(GetCurrentThread(), &cycles))
        return;
    startCycles_ = cycles;
    sampled_ = true;
}

PerfNpcCpuProbe::~PerfNpcCpuProbe() noexcept
{
    if (!sampled_)
        return;
    ULONGLONG endCycles = 0;
    if (QueryThreadCycleTime(GetCurrentThread(), &endCycles) &&
        endCycles >= startCycles_) {
        const size_t index = static_cast<size_t>(site_);
        if (index < kNpcCpuProbeSiteCount) {
            CpuProbeBucket& bucket = gNpcCpuProbeBuckets[index];
            bucket.sampledCycles.fetch_add(endCycles - startCycles_,
                                           std::memory_order_relaxed);
            bucket.samples.fetch_add(1, std::memory_order_relaxed);
        }
    }
    maybeReportNpcCpuProbeWindow();
}

void perfStopResourceWatchdog()
{
    gResourceWatchdogStop.store(true, std::memory_order_relaxed);
    gResourceWatchdogThread.release();
}

// ── Capture current frame ───────────────────────────────────

// Self-time of a named scope in the frame currently being captured. The
// resource window already computes this from gPerfScopes; the frame gate needs
// the same source because the Swap scope does not populate PerfTimes.swapTime.
static double currentScopeSelfMs(const char* label) {
    double childMs[MAX_SCOPES_PER_FRAME] = {};
    const int scopeCount = gPerfScopeCount;
    for (int i = 0; i < scopeCount; ++i) {
        const PerfScopeCapture& scope = gPerfScopes[i];
        if (scope.parentIndex >= 0 && scope.parentIndex < scopeCount)
            childMs[scope.parentIndex] +=
                static_cast<double>(scope.cyclesInclusive) / 1000000.0;
    }
    double sum = 0.0;
    for (int i = 0; i < scopeCount; ++i) {
        if (std::strcmp(gPerfScopes[i].label, label) != 0) continue;
        const double inclusive =
            static_cast<double>(gPerfScopes[i].cyclesInclusive) / 1000000.0;
        sum += std::max(0.0, inclusive - childMs[i]);
    }
    return sum;
}

void perfCaptureFrame(double totalMs, double budgetMs, int frameNumber)
{
    // Rule R-PERF-SCOPE-THREAD-01: aggregate one stable scope count.
    const int scopeCount = gPerfScopeCount;
    gResourceWatchdogMainThreadId.store(GetCurrentThreadId(),
                                        std::memory_order_relaxed);
    gLastCompletedFrameNumber.store(static_cast<uint32_t>(frameNumber),
                                    std::memory_order_relaxed);
    gLastCompletedFrameNanoseconds.store(steadyNowNanoseconds(),
                                         std::memory_order_relaxed);
    PerfFrame& frame = gFrameHistory[gFrameHistoryIndex % FRAME_HISTORY_CAPACITY];
    frame.frameNumber = frameNumber;
    frame.totalMs = totalMs;
    frame.budgetMs = budgetMs;
    frame.entryCount = 0;

    // Aggregate scopes into a flat tree
    // First compute child sums to get self time
    double childSum[MAX_SCOPES_PER_FRAME] = {0.0};
    for (int i = 0; i < scopeCount; ++i) {
        if (gPerfScopes[i].parentIndex >= 0 && gPerfScopes[i].parentIndex < scopeCount) {
            childSum[gPerfScopes[i].parentIndex] += (double)gPerfScopes[i].cyclesInclusive / 1000000.0;
        }
    }

    for (int i = 0; i < scopeCount && frame.entryCount < MAX_BREAKDOWN_ENTRIES; ++i) {
        const PerfScopeCapture& cap = gPerfScopes[i];
        double inclMs = (double)cap.cyclesInclusive / 1000000.0;
        double selfMs = inclMs - childSum[i];
        if (selfMs < 0.0) selfMs = 0.0;

        PerfBreakdownEntry& e = frame.entries[frame.entryCount++];
        std::snprintf(e.label, sizeof(e.label), "%s", cap.label ? cap.label : "?");
        e.selfMs = selfMs;
        e.inclMs = inclMs;
        e.callCount = cap.callCount;
        e.allocCount = cap.allocCount;
        e.allocBytes = cap.allocBytes;
        e.depth = 0;

        // Compute depth from parent chain
        int depth = 0;
        int p = cap.parentIndex;
        while (p >= 0) { depth++; p = gPerfScopes[p].parentIndex; }
        e.depth = depth;
    }

    // Any frame over the 4 ms / 240 FPS budget is a defect. Emit the top
    // scopes at most once per second so repeated over-budget frames do not
    // turn the profiler into a per-frame journal writer.
    static auto lastBudgetLog = std::chrono::steady_clock::time_point{};
    const auto budgetNow = std::chrono::steady_clock::now();
    if (totalMs > 4.0 &&
        (lastBudgetLog == std::chrono::steady_clock::time_point{} ||
         budgetNow - lastBudgetLog >= std::chrono::seconds(1))) {
        lastBudgetLog = budgetNow;
        std::vector<int> order;
        order.reserve(static_cast<size_t>(frame.entryCount));
        for (int i = 0; i < frame.entryCount; ++i) order.push_back(i);
        std::sort(order.begin(), order.end(), [&](int a, int b) {
            return frame.entries[a].selfMs > frame.entries[b].selfMs;
        });
        nlohmann::json top = nlohmann::json::array();
        for (size_t i = 0; i < order.size() && i < 5; ++i) {
            const PerfBreakdownEntry& e = frame.entries[order[i]];
            top.push_back(nlohmann::json{{"name", e.label},
                                         {"self_ms", e.selfMs},
                                         {"incl_ms", e.inclMs}});
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Performance, StructuredLevel::Important,
            "performance.frame-budget", "performance",
            "frame exceeded the 4ms / 240fps budget", frameNumber,
            nlohmann::json{{"total_ms", totalMs},
                           {"budget_ms", 4.0},
                           {"over_ms", totalMs - 4.0},
                           {"top_scopes", top}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    // Fill entity snapshot from PerfState (already populated by engine systems)
    PerfState& ps = Perf::state();
    frame.npcCount = ps.npcCount;
    frame.playerCount = ps.playerCount > 0 ? ps.playerCount : 1;
    frame.particleCount = ps.current.particleCount;
    frame.effectCount = ps.current.effectsAlive;
    frame.audioCount = ps.audioSourceCount;
    frame.corpseCount = ps.corpseCount;
    frame.ragdollCount = 0;
    frame.bloodDecalCount = ps.current.damageNumbersAlive;
    frame.projectileCount = ps.projectileCount;
    frame.collisionQueryCount = ps.queryRecordCount;
    frame.broadphaseQueries = ps.current.broadphaseQueries;
    frame.repeatedQueries = ps.current.repeatedQueries;
    frame.chunkCellsVisited = ps.current.chunkCellsVisited;
    frame.uniqueTriangles = ps.current.uniqueTriangles;
    frame.triangleTests = ps.current.triangleTestsCount;
    frame.visibleMeshes = ps.current.visibleMeshes;
    frame.visibleTriangles = ps.current.visibleTriangles;
    frame.totalDrawCalls = ps.current.totalDrawCalls;

    // Allocation frame deltas from monotonically increasing global counters.
    // These globals (std::atomic<uint64_t>) are incremented by operator new
    // and never reset. Frame deltas are current minus previous snapshot.
    static bool sAllocSnapshotsInit = false;
    static uint64_t sPrevAllocCount = 0;
    static uint64_t sPrevAllocBytes = 0;

    const uint64_t curAllocCount = gPerfAllocCount.load(std::memory_order_relaxed);
    const uint64_t curAllocBytes = gPerfAllocBytes.load(std::memory_order_relaxed);

    uint64_t frameAllocCount = 0;
    uint64_t frameAllocBytes = 0;
    if (sAllocSnapshotsInit) {
        frameAllocCount = curAllocCount - sPrevAllocCount;
        frameAllocBytes = curAllocBytes - sPrevAllocBytes;
    } else {
        sAllocSnapshotsInit = true;
    }
    sPrevAllocCount = curAllocCount;
    sPrevAllocBytes = curAllocBytes;

    frame.allocCount = frameAllocCount;
    frame.allocBytes = frameAllocBytes;

    // Derived display values — allocationsThisFrame is NOT the source of truth.
    ps.allocationsThisFrame = frameAllocCount > static_cast<uint64_t>(INT_MAX)
        ? INT_MAX : static_cast<int>(frameAllocCount);
    ps.totalAllocations = curAllocCount;

    if (frameAllocBytes > 0 && frameAllocCount == 0) {
        Debug::warn(Debug::Category::General,
            "[PERF][ALLOC][WARN] frame bytes increased without frame count increase; "
            "investigate allocation hook mismatch");
    }

    accumulateResourceFrame(frame);
    accumulateFastSlice(frame, ps);
    emitFastSliceIfDue(frame, ps);
    if (gResourceWindow.frames >= 60)
        emitResourceWindowSummary();

    // 60-second heartbeat: log lifetime allocation totals
    {
        static auto sLastHeartbeat = std::chrono::steady_clock::now();
        auto now = std::chrono::steady_clock::now();
        double elapsed = std::chrono::duration<double>(now - sLastHeartbeat).count();
        if (elapsed >= 60.0) {
            Debug::log(Debug::Category::General,
                "[PERF][ALLOC] totals count=%llu bytes=%llu\n",
                (unsigned long long)curAllocCount, (unsigned long long)curAllocBytes);
            sLastHeartbeat = now;
        }
    }

    // ── Client frame gate (1 Hz) ─────────────────────────────
    // Contract: docs/specs/performance/performance.md. One bounded record per
    // second with the distribution, the configured cap, and the pacer's
    // work/sleep split, so a cap miss can be told apart from a workload miss.
    {
        static std::vector<float> sGateSamples;
        static float sGateMaxMs = 0.0f;
        static int sGateOverBudget = 0;
        static int sGateHitches = 0;
        static double sGateSwapSumMs = 0.0;
        static uint64_t sGateWindowStartNs = 0;
        static uint64_t sGateLastCapLogNs = 0;
        sGateSamples.push_back(static_cast<float>(totalMs));
        sGateMaxMs = std::max(sGateMaxMs, static_cast<float>(totalMs));

        const int maxFrames = gFramePacer.maxFrames();
        const double pacerTargetMs = maxFrames > 0 ? 1000.0 / maxFrames : 0.0;
        // Uncapped runs still need a reference line so over-budget stays
        // meaningful; use the Normal 240 FPS gate.
        const double gateMs = pacerTargetMs > 0.0
            ? pacerTargetMs : (1000.0 / 240.0);
        if (totalMs > gateMs) ++sGateOverBudget;

        {
            const PerfState& frameState = Perf::state();
            sGateSwapSumMs += currentScopeSelfMs("Swap");
            if (totalMs > 2.0 * gateMs) {
                ++sGateHitches;
                static uint64_t sLastHitchLogNs = 0;
                const uint64_t hitchNowNs = steadyNowNanoseconds();
                if (sLastHitchLogNs == 0 ||
                    hitchNowNs - sLastHitchLogNs >= 100000000ULL) {
                    sLastHitchLogNs = hitchNowNs;
                    try {
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Performance,
                            StructuredLevel::Important,
                            "client.frame.hitch", "performance",
                            "frame exceeded twice the frame gate",
                            frameNumber,
                            nlohmann::json{
                                {"total_ms", totalMs},
                                {"gate_ms", gateMs},
                                {"over_ms", totalMs - gateMs},
                                {"work_ms", gFramePacer.lastWorkMs()},
                                {"sleep_ms", gFramePacer.lastSleepMs()},
                                {"swap_ms", currentScopeSelfMs("Swap")},
                                {"draw_calls", frameState.current.totalDrawCalls},
                                {"visible_triangles", frameState.current.visibleTriangles},
                                {"npc_count", frameState.npcCount},
                                {"focused", []() {
                                    HWND h = GetForegroundWindow();
                                    if (!h) return 0;
                                    DWORD pid = 0;
                                    GetWindowThreadProcessId(h, &pid);
                                    return pid == GetCurrentProcessId() ? 1 : 0;
                                }()}},
                            __FILE__, __LINE__, __FUNCTION__);
                    } catch (...) {
                        // Instrumentation must never interrupt the frame.
                    }
                }
            }
        }

        const uint64_t gateNowNs = steadyNowNanoseconds();
        if (sGateWindowStartNs == 0) sGateWindowStartNs = gateNowNs;
        if (gateNowNs - sGateWindowStartNs >= 1000000000ULL) {
            std::vector<float> sorted = sGateSamples;
            std::sort(sorted.begin(), sorted.end());
            auto pct = [&](double p) -> double {
                if (sorted.empty()) return 0.0;
                const size_t idx = std::min(sorted.size() - 1,
                    static_cast<size_t>(std::ceil(sorted.size() * p)) - 1);
                return static_cast<double>(sorted[idx]);
            };
            const int frames = static_cast<int>(sorted.size());
            const double p50 = pct(0.50);
            const double p9999 = pct(0.9999);
            const double actualMs = frame.totalMs;
            // Split the window's wall time into process CPU and page faults so
            // an over-budget frame can be told apart from I/O or scheduling.
            double cpuMs = 0.0;
            {
                FILETIME ftCreate{}, ftExit{}, ftKernel{}, ftUser{};
                static uint64_t sPrevProcessCpu100ns = 0;
                if (GetProcessTimes(GetCurrentProcess(), &ftCreate, &ftExit,
                                    &ftKernel, &ftUser)) {
                    const uint64_t kernel =
                        (static_cast<uint64_t>(ftKernel.dwHighDateTime) << 32) |
                        ftKernel.dwLowDateTime;
                    const uint64_t user =
                        (static_cast<uint64_t>(ftUser.dwHighDateTime) << 32) |
                        ftUser.dwLowDateTime;
                    const uint64_t total = kernel + user;
                    if (sPrevProcessCpu100ns != 0 && total >= sPrevProcessCpu100ns)
                        cpuMs = static_cast<double>(total - sPrevProcessCpu100ns) / 10000.0;
                    sPrevProcessCpu100ns = total;
                }
            }
            uint64_t pageFaults = 0;
            {
                PROCESS_MEMORY_COUNTERS_EX gateMemory{};
                static uint64_t sPrevPageFaults = 0;
                if (GetProcessMemoryInfo(GetCurrentProcess(),
                        reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&gateMemory),
                        sizeof(gateMemory))) {
                    if (sPrevPageFaults != 0 &&
                        gateMemory.PageFaultCount >= sPrevPageFaults)
                        pageFaults = gateMemory.PageFaultCount - sPrevPageFaults;
                    sPrevPageFaults = gateMemory.PageFaultCount;
                }
            }
            const double swapAvgMs = frames > 0 ? sGateSwapSumMs / frames : 0.0;
            const double cpuPerFrameMs = frames > 0 ? cpuMs / frames : 0.0;
            try {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Performance, StructuredLevel::Important,
                    "client.frame.gate", "performance",
                    "1s client frame acceptance window", frame.frameNumber,
                    nlohmann::json{
                        {"frames", frames},
                        {"p50_ms", p50},
                        {"p95_ms", pct(0.95)},
                        {"p99_ms", pct(0.99)},
                        {"p99_99_ms", p9999},
                        {"max_ms", static_cast<double>(sGateMaxMs)},
                        {"over_budget", sGateOverBudget},
                        {"over_budget_percent", frames > 0
                            ? 100.0 * sGateOverBudget / frames : 0.0},
                        {"jitter_ms", std::max(0.0, p9999 - p50)},
                        {"gate_ms", gateMs},
                        {"pacer_target_ms", pacerTargetMs},
                        {"work_ms", gFramePacer.lastWorkMs()},
                        {"sleep_ms", gFramePacer.lastSleepMs()},
                        {"actual_ms", actualMs},
                        {"max_frames", maxFrames},
                        {"profile", maxFrames <= 0 ? "uncapped" : "capped"},
                        {"focused", []() {
                            HWND h = GetForegroundWindow();
                            if (!h) return 0;
                            DWORD pid = 0;
                            GetWindowThreadProcessId(h, &pid);
                            return pid == GetCurrentProcessId() ? 1 : 0;
                        }()},
                        {"cpu_ms", cpuMs},
                        {"cpu_ms_per_frame", cpuPerFrameMs},
                        {"page_faults", pageFaults},
                        {"swap_ms", swapAvgMs},
                        {"hitch_count", sGateHitches},
                        {"gpu_timer", PerfGpu::enabled()}},
                    __FILE__, __LINE__, __FUNCTION__);
            } catch (...) {
                // Instrumentation must never interrupt the frame.
            }
            if (pacerTargetMs > 0.0 && actualMs > pacerTargetMs + 0.5 &&
                (sGateLastCapLogNs == 0 ||
                 gateNowNs - sGateLastCapLogNs >= 1000000000ULL)) {
                sGateLastCapLogNs = gateNowNs;
                try {
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Performance,
                        StructuredLevel::Important,
                        "client.frame.cap.missed", "performance",
                        "actual frame exceeded the configured cap",
                        frame.frameNumber,
                        nlohmann::json{
                            {"actual_ms", actualMs},
                            {"target_ms", pacerTargetMs},
                            {"over_ms", actualMs - pacerTargetMs},
                            {"max_frames", maxFrames},
                            {"work_ms", gFramePacer.lastWorkMs()}},
                        __FILE__, __LINE__, __FUNCTION__);
                } catch (...) {
                }
            }
            sGateSamples.clear();
            sGateMaxMs = 0.0f;
            sGateOverBudget = 0;
            sGateHitches = 0;
            sGateSwapSumMs = 0.0;
            sGateWindowStartNs = gateNowNs;
        }
    }

    gFrameHistoryIndex++;
    if (gFrameHistoryCount < FRAME_HISTORY_CAPACITY)
        gFrameHistoryCount++;
}

// ── Write frame breakdown ───────────────────────────────────

void perfWriteFrameBreakdown(FILE* f, const PerfFrame& frame, bool showChildren)
{
    if (!f) return;

    fprintf(f, "FRAME_%06d\n", frame.frameNumber);

    // Sort entries by depth then self time descending
    struct SortEntry { int idx; double selfMs; };
    SortEntry sorted[MAX_BREAKDOWN_ENTRIES];
    int sortCount = 0;
    for (int i = 0; i < frame.entryCount; ++i) {
        if (frame.entries[i].selfMs > 0.005 || showChildren) {
            sorted[sortCount++] = {i, frame.entries[i].selfMs};
        }
    }
    std::sort(sorted, sorted + sortCount,
        [](const SortEntry& a, const SortEntry& b) { return a.selfMs > b.selfMs; });

    double budgetMs = frame.budgetMs > 0.0 ? frame.budgetMs : 16.667;

    for (int si = 0; si < sortCount; ++si) {
        const PerfBreakdownEntry& e = frame.entries[sorted[si].idx];
        double ratio = budgetMs > 0.0 ? e.selfMs / budgetMs : 0.0;
        const char* flag = ratio > 1.0 ? "  ← OVER BUDGET" : "";

        // Indent by depth
        for (int d = 0; d < e.depth; ++d) fprintf(f, "  ");
        fprintf(f, "  %s: %.2fms  (%u calls)%s\n",
                e.label, e.selfMs, e.callCount, flag);
    }

    // Summary
    double overBy = frame.totalMs - budgetMs;
    double slowdown = budgetMs > 0.0 ? frame.totalMs / budgetMs : 0.0;
    fprintf(f, "  total:         %.2fms\n", frame.totalMs);
    fprintf(f, "  budget:        %.2fms\n", budgetMs);
    fprintf(f, "  over_by:       %.2fms\n", overBy);
    fprintf(f, "  slowdown:      %.2fx\n", slowdown);
    fprintf(f, "  fps_eq:        %.1f\n", frame.totalMs > 0.0 ? 1000.0 / frame.totalMs : 0.0);
    fprintf(f, "  status:        %s\n", frame.totalMs <= budgetMs ? "PASS" : "FAIL");
    fprintf(f, "\n");

    // Entity counts
    fprintf(f, "  entities:\n");
    fprintf(f, "    npcs:       %d\n", frame.npcCount);
    fprintf(f, "    players:    %d\n", frame.playerCount);
    fprintf(f, "    particles:  %d\n", frame.particleCount);
    fprintf(f, "    effects:    %d\n", frame.effectCount);
    fprintf(f, "    audio:      %d\n", frame.audioCount);
    fprintf(f, "    corpses:    %d\n", frame.corpseCount);
    fprintf(f, "    ragdolls:   %d\n", frame.ragdollCount);
    fprintf(f, "    decals:     %d\n", frame.bloodDecalCount);
    fprintf(f, "    projectiles: %d\n", frame.projectileCount);
    fprintf(f, "    allocs:     %llu\n", (unsigned long long)frame.allocCount);
    fprintf(f, "    alloc_bytes: %llu\n", (unsigned long long)frame.allocBytes);
    fprintf(f, "    coll_queries: %d\n", frame.collisionQueryCount);
}

void perfWriteFrameSummary(FILE* f, const PerfFrame& frame)
{
    if (!f) return;
    double budgetMs = frame.budgetMs > 0.0 ? frame.budgetMs : 16.667;
    double overBy = frame.totalMs - budgetMs;
    double slowdown = budgetMs > 0.0 ? frame.totalMs / budgetMs : 0.0;

    fprintf(f, "%06d | %.2fms | %.2fms | %+.2fms | %.2fx | %s",
            frame.frameNumber, frame.totalMs, budgetMs, overBy, slowdown,
            frame.totalMs <= budgetMs ? "PASS\n" : "FAIL\n");
}

// ── Spike context (routed through StructuredLogger) ────────

void perfDumpSpikeContext(int spikeFrameIndex, int framesBefore, int framesAfter)
{
    if (gFrameHistoryCount == 0) return;

    int historyLen = std::min(gFrameHistoryCount, FRAME_HISTORY_CAPACITY);

    int spikeIdx = -1;
    for (int i = 0; i < historyLen; ++i) {
        int idx = (gFrameHistoryIndex - historyLen + i) % FRAME_HISTORY_CAPACITY;
        if (gFrameHistory[idx].frameNumber == spikeFrameIndex) {
            spikeIdx = idx;
            break;
        }
        if (spikeIdx < 0)
            spikeIdx = (gFrameHistoryIndex - 1 + FRAME_HISTORY_CAPACITY) % FRAME_HISTORY_CAPACITY;
    }
    if (spikeIdx < 0)
        spikeIdx = (gFrameHistoryIndex - 1 + FRAME_HISTORY_CAPACITY) % FRAME_HISTORY_CAPACITY;

    int spikePos = -1;
    for (int i = 0; i < historyLen; ++i) {
        int idx = (gFrameHistoryIndex - historyLen + i) % FRAME_HISTORY_CAPACITY;
        if (idx == spikeIdx) { spikePos = i; break; }
    }
    if (spikePos < 0) spikePos = historyLen - 1;

    char msg[16384];
    int pos = 0;
    pos += std::snprintf(msg + pos, sizeof(msg) - pos,
        "=== SPIKE CONTEXT BEGIN ===\n");
    pos += std::snprintf(msg + pos, sizeof(msg) - pos,
        "Spike frame: %d\n", spikeFrameIndex);
    pos += std::snprintf(msg + pos, sizeof(msg) - pos,
        "Frames before: %d  Frames after: %d\n\n", framesBefore, framesAfter);

    int startPos = std::max(0, spikePos - framesBefore);
    int endPos = std::min(historyLen - 1, spikePos + framesAfter);

    for (int i = startPos; i <= endPos; ++i) {
        int idx = (gFrameHistoryIndex - historyLen + i) % FRAME_HISTORY_CAPACITY;
        const PerfFrame& frame = gFrameHistory[idx];

        if (i == spikePos)
            pos += std::snprintf(msg + pos, sizeof(msg) - pos, "<<< SPIKE >>> ");
        else
            pos += std::snprintf(msg + pos, sizeof(msg) - pos, "           ");

        pos += std::snprintf(msg + pos, sizeof(msg) - pos,
            "FRAME_%06d total=%.2fms budget=%.2fms npcs=%d effects=%d allocs=%llu\n",
            frame.frameNumber, frame.totalMs, frame.budgetMs,
            frame.npcCount, frame.effectCount, (unsigned long long)frame.allocCount);
    }

    // Entity delta
    if (spikePos > startPos) {
        int beforeIdx = (gFrameHistoryIndex - historyLen + spikePos - 1) % FRAME_HISTORY_CAPACITY;
        const PerfFrame& before = gFrameHistory[beforeIdx];
        const PerfFrame& spike = gFrameHistory[spikeIdx];

        pos += std::snprintf(msg + pos, sizeof(msg) - pos,
            "\n=== ENTITY DELTA (frame %d → %d) ===\n",
            before.frameNumber, spike.frameNumber);

        auto delta = [&](const char* name, int b, int a) {
            int diff = a - b;
            if (diff != 0)
                pos += std::snprintf(msg + pos, sizeof(msg) - pos,
                    "  %s: %d → %d (%+d)\n", name, b, a, diff);
        };

        auto deltaU64 = [&](const char* name, uint64_t b, uint64_t a) {
            if (a != b) {
                if (a > b) {
                    pos += std::snprintf(msg + pos, sizeof(msg) - pos,
                        "  %s: %llu → %llu (+%llu)\n", name,
                        (unsigned long long)b, (unsigned long long)a,
                        (unsigned long long)(a - b));
                } else {
                    pos += std::snprintf(msg + pos, sizeof(msg) - pos,
                        "  %s: %llu → %llu (-%llu)\n", name,
                        (unsigned long long)b, (unsigned long long)a,
                        (unsigned long long)(b - a));
                }
            }
        };

        delta("npcs",       before.npcCount, spike.npcCount);
        delta("particles",  before.particleCount, spike.particleCount);
        delta("effects",    before.effectCount, spike.effectCount);
        delta("audio",      before.audioCount, spike.audioCount);
        delta("corpses",    before.corpseCount, spike.corpseCount);
        delta("ragdolls",   before.ragdollCount, spike.ragdollCount);
        delta("decals",     before.bloodDecalCount, spike.bloodDecalCount);
        delta("projectiles", before.projectileCount, spike.projectileCount);
        deltaU64("allocs",  before.allocCount, spike.allocCount);
    }

    pos += std::snprintf(msg + pos, sizeof(msg) - pos,
        "\n=== SPIKE CONTEXT END ===\n");

    // Route through StructuredLogger
    StructuredLogger::Entry e;
    e.category = StructuredCategory::Performance;
    e.level = StructuredLevel::Important;
    e.eventId = "PERFORMANCE_CONTEXT";
    e.reason = "Spike context for frame " + std::to_string(spikeFrameIndex);
    e.sourceFile = __FILE__;
    e.sourceLine = __LINE__;
    e.functionName = "perfDumpSpikeContext";
    e.frame = (uint32_t)spikeFrameIndex;
    e.message = msg;
    StructuredLogger::instance().write(e);

    Debug::log(Debug::Category::General,
        "[PERF] Spike context written for frame %d\n", spikeFrameIndex);
}
