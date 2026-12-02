#pragma once
/* purpose
* one shared precise-wait implementation for the client frame pacer and the
* dedicated/listen server fixed-tick loops
* this file DOES NOT define frame or tick policy, only the wait mechanism
*
* Spec:
*   docs/specs/performance/performance.md "Frame pacing contract"
*   docs/specs/performance/server-tick-budget.md "Loop deadline and precise wait"
*
* Two independent pacing implementations are forbidden, so the client and the
* server both call mimita::precise_wait. Header-only and inline on purpose: it
* adds no translation unit and no shared-header fanout.
*/

#include <chrono>
#include <cstdint>
#include <thread>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif
#endif

namespace mimita::precise_wait {

using Clock = std::chrono::steady_clock;

inline uint64_t nowUs()
{
    return (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(
        Clock::now().time_since_epoch()).count();
}

#if defined(_WIN32)

// One process-wide 1 ms timer resolution. Without it every sleep below ~15.6 ms
// is quantized to the default Windows tick, so a 16.667 ms period overshoots and
// a 240 FPS frame can never be held.
inline void ensureTimerResolution()
{
    static const bool kSet = []() {
        using TimePeriodFn = UINT (WINAPI*)(UINT);
        static TimePeriodFn beginPeriod = []() -> TimePeriodFn {
            HMODULE winmm = LoadLibraryA("winmm.dll");
            if (!winmm)
                return nullptr;
            return reinterpret_cast<TimePeriodFn>(
                reinterpret_cast<void*>(GetProcAddress(winmm, "timeBeginPeriod")));
        }();
        if (beginPeriod)
            beginPeriod(1);
        return true;
    }();
    (void)kSet;
}

// High-resolution waitable timer, falling back to the ordinary waitable timer.
inline HANDLE highResolutionTimer()
{
    static HANDLE sTimer = []() -> HANDLE {
        HANDLE timer = CreateWaitableTimerExW(
            nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
            TIMER_ALL_ACCESS);
        if (!timer)
            timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
        return timer;
    }();
    return sTimer;
}

// Wait until an absolute steady-clock deadline. The bulk is a timer wait; the
// final kSpinUs is a bounded spin so an early wake does not cost a whole
// millisecond. A late wake returns immediately: a deadline is a floor, never a
// brake.
inline void waitUntilUs(uint64_t deadlineUs)
{
    ensureTimerResolution();
    constexpr uint64_t kSpinUs = 250;
    HANDLE timer = highResolutionTimer();
    for (;;) {
        const uint64_t now = nowUs();
        if (now >= deadlineUs)
            return;
        const uint64_t remainingUs = deadlineUs - now;
        if (remainingUs <= kSpinUs) {
            while (nowUs() < deadlineUs)
                YieldProcessor();
            return;
        }
        const uint64_t sleepUs = remainingUs - kSpinUs;
        if (timer) {
            LARGE_INTEGER due{};
            due.QuadPart = -static_cast<LONGLONG>(sleepUs * 10ULL);
            if (SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE)) {
                WaitForSingleObject(timer, INFINITE);
                continue;
            }
        }
        if (sleepUs > 1200) {
            std::this_thread::sleep_for(
                std::chrono::microseconds(sleepUs - 1000));
        } else {
            std::this_thread::yield();
        }
    }
}

#else

inline void ensureTimerResolution() {}

inline void waitUntilUs(uint64_t deadlineUs)
{
    constexpr uint64_t kSpinUs = 250;
    for (;;) {
        const uint64_t now = nowUs();
        if (now >= deadlineUs)
            return;
        if (deadlineUs - now <= kSpinUs) {
            while (nowUs() < deadlineUs)
                std::this_thread::yield();
            return;
        }
        std::this_thread::sleep_for(std::chrono::microseconds(kSpinUs));
    }
}

#endif

inline void waitUntil(Clock::time_point deadline)
{
    waitUntilUs((uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(
        deadline.time_since_epoch()).count());
}

inline Clock::time_point deadlineAfterUs(uint64_t baseUs, uint64_t deltaUs)
{
    return Clock::time_point(std::chrono::microseconds(baseUs + deltaUs));
}

} // namespace mimita::precise_wait
