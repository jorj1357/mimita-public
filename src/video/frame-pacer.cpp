#include "frame-pacer.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <thread>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

namespace {

uint64_t steadyNowMicroseconds()
{
    using namespace std::chrono;
    return (uint64_t)duration_cast<microseconds>(
        steady_clock::now().time_since_epoch()).count();
}

// One process-wide 1 ms timer resolution. Without it, sleep() is quantized to
// the ~15.6 ms default tick and every cap below ~64 FPS is unreachable.
// Loaded dynamically so the game DLL does not add a winmm link dependency.
void ensureTimerResolution()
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

// High-resolution waitable timer. Falls back to the ordinary waitable timer,
// then to sleep(), when the OS or header does not provide the flag.
HANDLE highResolutionTimer()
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
// millisecond. A late wake returns immediately (the cap is a floor, never a
// brake).
void preciseWaitUntil(uint64_t deadlineUs)
{
    ensureTimerResolution();
    constexpr uint64_t kSpinUs = 250;
    HANDLE timer = highResolutionTimer();
    for (;;) {
        const uint64_t now = steadyNowMicroseconds();
        if (now >= deadlineUs)
            return;
        const uint64_t remainingUs = deadlineUs - now;
        if (remainingUs <= kSpinUs) {
            while (steadyNowMicroseconds() < deadlineUs)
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

} // namespace

FramePacer* ScopedFrameTimer::sPacer = nullptr;

uint64_t FramePacer::nowUs()
{
    using namespace std::chrono;
    return (uint64_t)duration_cast<microseconds>(
        steady_clock::now().time_since_epoch()).count();
}

float FramePacer::targetFrameTimeMs() const
{
    if (mMaxFrames <= 0) return 0.0f;
    return 1000.0f / (float)mMaxFrames;
}

float FramePacer::p99FrameTimeMs() const
{
    return mP99Ms;
}

void FramePacer::beginFrame()
{
    mSubsystemCount = 0;

    uint64_t now = nowUs();

    if (mFrameStartUs != 0)
        mLastFrameUs = now - mFrameStartUs;
    else
        mLastFrameUs = 0;

    mFrameStartUs = now;

    mDt = (float)((double)mLastFrameUs / 1000000.0);
    if (mDt < 0.0001f) mDt = 0.0001f;
    if (mDt > 0.1f)    mDt = 0.1f;

    mLastFrameMs = (float)((double)mLastFrameUs / 1000.0);
}

void FramePacer::endFrame()
{
    mFrameEndUs = nowUs();
    uint64_t elapsedUs = mFrameEndUs - mFrameStartUs;
    mLastWorkUs = elapsedUs;
    mLastSleepUs = 0;

    float targetMs = targetFrameTimeMs();
    if (targetMs > 0.0f && !mVSync)
    {
        const uint64_t targetUs = (uint64_t)(targetMs * 1000.0f);
        const uint64_t deadlineUs = mFrameStartUs + targetUs;
        const uint64_t waitStartUs = nowUs();
        if (waitStartUs < deadlineUs)
        {
            preciseWaitUntil(deadlineUs);
            mLastSleepUs = nowUs() - waitStartUs;
        }
    }

    updateStats();

    // Update 300-sample history copy for external access
    if (mHistoryCount < MAX_HISTORY)
        mHistoryCopy[mHistoryCount++] = mLastFrameMs;
    else
    {
        for (int i = 1; i < MAX_HISTORY; ++i)
            mHistoryCopy[i - 1] = mHistoryCopy[i];
        mHistoryCopy[MAX_HISTORY - 1] = mLastFrameMs;
    }

    // Hitch detection
    if (mHitchDebug && targetMs > 0.0f)
    {
        float hitchThreshold = targetMs * 1.5f;
        if (mLastFrameMs > hitchThreshold)
        {
            printf("[FRAME HITCH] frame=%d  total=%.2fms  (threshold=%.2fms, target=%.2fms)\n",
                   mFrameCount, mLastFrameMs, hitchThreshold, targetMs);
            for (int i = 0; i < mSubsystemCount; ++i)
            {
                if (mSubsystems[i].name)
                    printf("  %s=%.2f\n", mSubsystems[i].name, (double)mSubsystems[i].totalUs / 1000.0);
            }
        }
    }
}

void FramePacer::beginSubsystem(const char* name)
{
    if (mSubsystemCount >= MAX_SUBSYSTEMS) return;
    mSubsystems[mSubsystemCount].name = name;
    mSubsystems[mSubsystemCount].startUs = nowUs();
    mSubsystems[mSubsystemCount].totalUs = 0;
    mSubsystemCount++;
}

void FramePacer::endSubsystem()
{
    uint64_t now = nowUs();
    for (int i = mSubsystemCount - 1; i >= 0; --i)
    {
        if (mSubsystems[i].startUs != 0)
        {
            mSubsystems[i].totalUs += now - mSubsystems[i].startUs;
            mSubsystems[i].startUs = 0;
            return;
        }
    }
}

const char* FramePacer::subsystemName(int i) const
{
    return i < mSubsystemCount ? mSubsystems[i].name : nullptr;
}

double FramePacer::subsystemTimeMs(int i) const
{
    return i < mSubsystemCount ? (double)mSubsystems[i].totalUs / 1000.0 : 0.0;
}

void FramePacer::setMaxFrames(int fps)
{
    // 0 means uncapped. Finite values are exact engine caps.
    mMaxFrames = std::clamp(fps, 0, 999);
    printf("[FRAME PACER] maxFrames=%d (target=%.2f ms%s)\n",
           mMaxFrames, targetFrameTimeMs(),
           mMaxFrames == 0 ? ", uncapped" : "");
}

void FramePacer::setVSync(bool on)
{
    if (on) {
        printf("[VSYNC] BLOCKED attempt to enable VSync in FramePacer\n");
    }
    mVSync = false;
}

void FramePacer::updateStats()
{
    float ms = mLastFrameMs;

    if (mHistorySum == 0.0f)
    {
        for (int i = 0; i < HISTORY_SIZE; ++i)
            mHistory[i] = ms;
        mHistorySum = ms * HISTORY_SIZE;
    }
    else
    {
        mHistorySum -= mHistory[mHistoryIdx];
        mHistory[mHistoryIdx] = ms;
        mHistorySum += ms;
    }
    mHistoryIdx = (mHistoryIdx + 1) % HISTORY_SIZE;
    mAvgFrameMs = mHistorySum / HISTORY_SIZE;

    if (mFrameCount % HISTORY_SIZE == 0)
    {
        mMinFrameMs = ms;
        mMaxFrameMs = ms;
    }
    else
    {
        if (ms < mMinFrameMs) mMinFrameMs = ms;
        if (ms > mMaxFrameMs) mMaxFrameMs = ms;
    }

    mLastVarianceMs = std::fabs(ms - mAvgFrameMs);

    if (mFrameCount % 60 == 0 && mFrameCount > 0)
    {
        std::copy(mHistory, mHistory + HISTORY_SIZE, mSortedHistory);
        std::sort(mSortedHistory, mSortedHistory + HISTORY_SIZE);
        int idx99 = (int)(HISTORY_SIZE * 0.99f);
        if (idx99 >= HISTORY_SIZE) idx99 = HISTORY_SIZE - 1;
        mP99Ms = mSortedHistory[idx99];
    }

    ++mFrameCount;

    if (mShowFPS)
    {
        int fps = ms > 0.0f ? (int)(1000.0f / ms + 0.5f) : 0;
        int avgFps = mAvgFrameMs > 0.0f ? (int)(1000.0f / mAvgFrameMs + 0.5f) : 0;

        if (mFrameDebug)
        {
            snprintf(mFpsText, sizeof(mFpsText),
                     "FPS: %d  AVG: %d", fps, avgFps);
            snprintf(mDebugText, sizeof(mDebugText),
                     "FRAME: %.2fms  TARGET: %.2fms  VAR: %.2fms\n"
                     "MIN: %.2fms  MAX: %.2fms  P99: %.2fms",
                     ms, targetFrameTimeMs(), mLastVarianceMs,
                     mMinFrameMs, mMaxFrameMs, mP99Ms);
        }
        else
        {
            snprintf(mFpsText, sizeof(mFpsText),
                     "FPS: %d  AVG: %d\nFRAME: %.2fms",
                     fps, avgFps, ms);
            mDebugText[0] = '\0';
        }
    }
}
