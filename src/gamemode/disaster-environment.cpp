// 2026-12-03
// Client-side per-disaster fog override. See disaster-environment.h.

#include "network/schema/packet-gamemode.h"
#include "gamemode/disaster-environment.h"

#include <algorithm>


DisasterEnvironment& DisasterEnvironment::instance()
{
    static DisasterEnvironment environment;
    return environment;
}

void DisasterEnvironment::reset()
{
    mActive = false;
    mHasValue = false;
    mFromStart = mFromEnd = mToStart = mToEnd = 0.0f;
    mFromColor = mToColor = mCurrentColor = glm::vec3(0.0f);
    mFadeIn = mFadeOut = mFadeRemaining = mClearRemaining = 0.0f;
    mCurrentStart = mCurrentEnd = 0.0f;
}

void DisasterEnvironment::recompute()
{
    float alpha = 1.0f;
    if (mActive) {
        if (mFadeIn > 0.0f) {
            const float elapsed = std::max(0.0f, mFadeIn - mFadeRemaining);
            alpha = std::clamp(elapsed / mFadeIn, 0.0f, 1.0f);
        }
    } else if (mClearRemaining > 0.0f) {
        alpha = mFadeOut > 0.0f
            ? std::clamp(mClearRemaining / mFadeOut, 0.0f, 1.0f)
            : 0.0f;
    }
    mCurrentStart = mFromStart + (mToStart - mFromStart) * alpha;
    mCurrentEnd = mFromEnd + (mToEnd - mFromEnd) * alpha;
    mCurrentColor = mFromColor + (mToColor - mFromColor) * alpha;
}

void DisasterEnvironment::onPacket(const MimitaNet::DisasterEnvironmentPacket& packet)
{
    if (packet.active != 0) {
        const bool hadValue = mHasValue && mActive;
        mFromStart = hadValue ? mCurrentStart : packet.fogStartM;
        mFromEnd = hadValue ? mCurrentEnd : packet.fogEndM;
        mFromColor = hadValue ? mCurrentColor : glm::vec3(packet.fogColor[0],
                                                          packet.fogColor[1],
                                                          packet.fogColor[2]);
        mToStart = packet.fogStartM;
        mToEnd = packet.fogEndM;
        mToColor = glm::vec3(packet.fogColor[0], packet.fogColor[1],
                             packet.fogColor[2]);
        mActive = true;
        mHasValue = true;
        mClearRemaining = 0.0f;
        // Snap when there is nothing valid to fade from; otherwise honour the
        // authored fade. A wrong-colour 0.5s fade is worse than an instant one.
        mFadeIn = hadValue ? std::max(0.0f, packet.fadeInSeconds) : 0.0f;
        mFadeOut = std::max(0.0f, packet.fadeOutSeconds);
        mFadeRemaining = mFadeIn;
        recompute();
        return;
    }

    if (mActive) {
        mFromStart = mCurrentStart;
        mFromEnd = mCurrentEnd;
        mFromColor = mCurrentColor;
        mToStart = mCurrentStart;
        mToEnd = mCurrentEnd;
        mToColor = mCurrentColor;
    }
    mActive = false;
    mFadeOut = std::max(0.0f, packet.fadeOutSeconds);
    mClearRemaining = mFadeOut;
    recompute();
}

void DisasterEnvironment::update(float dt)
{
    if (dt <= 0.0f)
        return;
    if (mActive && mFadeRemaining > 0.0f) {
        mFadeRemaining = std::max(0.0f, mFadeRemaining - dt);
        recompute();
    } else if (!mActive && mClearRemaining > 0.0f) {
        mClearRemaining = std::max(0.0f, mClearRemaining - dt);
        recompute();
    }
}
