#pragma once

// Lightweight per-tick performance counters used by the authoritative server
// to attribute Vehicle Match tick cost without altering gameplay behavior.
// Counters are thread-local: the server gameplay thread accumulates them and
// the server-runtime module drains them once per tick into a sampled window.

#include <chrono>
#include <cstdint>

namespace MimitaPerf {

struct TickCounters {
    double vehicleUpdateUs = 0.0;
    double vehiclePrepareUs = 0.0;
    double vehicleStepAndSyncUs = 0.0;
    double vehiclePostSyncUs = 0.0;
    double nativeConfigQueryUs = 0.0;
    double wheelRaycastUs = 0.0;
    double traceJsonUs = 0.0;
    double presentationUs = 0.0;

    double rocketArenaStepUs = 0.0;
    double rocketInfiniteBoostUs = 0.0;
    double rocketGetStateUs = 0.0;
    double rocketSetControlsUs = 0.0;
    double rocketGetDiagnosticsUs = 0.0;

    double physicsAdvanceUs = 0.0;
    double physicsEntityLoopUs = 0.0;

    double luaExecutionUs = 0.0;
    double observationNativeUs = 0.0;
    double inferenceScheduleUs = 0.0;
    double hudCommitUs = 0.0;

    double loggingUs = 0.0;
    uint64_t loggingEvents = 0;
};

inline TickCounters& counters()
{
    static thread_local TickCounters c;
    return c;
}

inline void reset()
{
    counters() = TickCounters{};
}

inline double elapsedUs(std::chrono::steady_clock::time_point start)
{
    return std::chrono::duration<double, std::micro>(
        std::chrono::steady_clock::now() - start).count();
}

struct Scope {
    double* slot;
    std::chrono::steady_clock::time_point start;
    explicit Scope(double* target)
        : slot(target), start(std::chrono::steady_clock::now()) {}
    ~Scope()
    {
        if (slot)
            *slot += elapsedUs(start);
    }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;
};

} // namespace MimitaPerf
