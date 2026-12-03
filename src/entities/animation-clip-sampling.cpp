#include "animation-clip-sampling.h"

#include <algorithm>
#include <cmath>

#include "animation-rotation.h"
#include "animation-tick-rate.h"

namespace AnimSampling {

namespace {

// Select the bracketing keyframes and eased blend factor for a tick.
// Mirrors the runtime's original inline sampler exactly, including the loop
// wrap when the tick falls outside the authored key range.
void selectKeys(const AnimClip& clip, float tick, const AnimKeyframe*& prev,
                const AnimKeyframe*& next, float& t)
{
    prev = &clip.keyframes[0];
    next = &clip.keyframes[0];

    for (std::size_t i = 0; i < clip.keyframes.size(); ++i) {
        if ((float)clip.keyframes[i].tick <= tick) prev = &clip.keyframes[i];
        if ((float)clip.keyframes[i].tick >= tick) { next = &clip.keyframes[i]; break; }
    }

    const float duration = (float)std::max(1, clip.durationTicks);
    float range = 0.0f;
    t = 0.0f;

    if (prev == next && clip.loop && clip.keyframes.size() > 1) {
        const AnimKeyframe* last = &clip.keyframes.back();
        prev = last;
        float wrappedDist = (duration - (float)last->tick) + (float)next->tick;
        float currentDist = tick - (float)last->tick;
        if (currentDist < 0.0f) currentDist += duration;
        range = wrappedDist;
        t = (range > 0.001f) ? currentDist / range : 0.0f;
    } else {
        range = (float)(next->tick - prev->tick);
        t = (range > 0.001f) ? (tick - (float)prev->tick) / range : 0.0f;
    }
    t = applyEase(t, static_cast<int>(prev->interp));
}

} // namespace

float applyEase(float t, int interp)
{
    t = std::clamp(t, 0.0f, 1.0f);
    switch (static_cast<AnimInterp>(interp)) {
        case AnimInterp::Smooth:    return t * t * (3.0f - 2.0f * t);
        case AnimInterp::EaseIn:    return t * t;
        case AnimInterp::EaseOut:   return 1.0f - (1.0f - t) * (1.0f - t);
        case AnimInterp::EaseInOut: return t < 0.5f ? 2.0f * t * t
                                                    : 1.0f - 2.0f * (1.0f - t) * (1.0f - t);
        case AnimInterp::Step:      return 0.0f;
        case AnimInterp::Linear:
        default:                    return t;
    }
}

float sampleTick(const AnimClip& clip, float timeSeconds, float speedScale,
                 float forcedTick, float forcedDurationTicks)
{
    float tickTime = AnimTick::secondsToAuthoredTicks(timeSeconds) * speedScale;
    float duration = forcedTick >= 0.0f && forcedDurationTicks > 0.0f
        ? forcedDurationTicks : (float)clip.durationTicks;
    if (duration <= 0.0f) duration = 1.0f;

    float loopedTick;
    if (forcedTick >= 0.0f) {
        // Melee phase sampling: the action owner maps a phase tick to a
        // normalized clip sample; do not advance by time or wrap.
        loopedTick = std::clamp(forcedTick, 0.0f, duration - 1.0f);
    } else {
        loopedTick = clip.loop ? std::fmod(tickTime, duration)
                               : std::min(tickTime, duration - 1.0f);
        if (loopedTick < 0.0f) loopedTick += duration;
    }
    return loopedTick;
}

int partNamesAtTick(const AnimClip& clip, float tick,
                    const std::string** out, int maxOut)
{
    if (clip.keyframes.empty() || out == nullptr || maxOut <= 0)
        return 0;

    const AnimKeyframe* prev = nullptr;
    const AnimKeyframe* next = nullptr;
    float t = 0.0f;
    selectKeys(clip, tick, prev, next, t);

    int count = 0;
    auto add = [&](const std::string& name) {
        for (int i = 0; i < count; ++i)
            if (*out[i] == name) return;
        if (count < maxOut)
            out[count++] = &name;
    };
    for (const auto& part : prev->parts)
        add(part.first);
    for (const auto& part : next->parts)
        add(part.first);
    return count;
}

bool samplePart(const AnimClip& clip, const std::string& part, float tick,
                Sample& out)
{
    if (clip.keyframes.empty())
        return false;

    const AnimKeyframe* prev = nullptr;
    const AnimKeyframe* next = nullptr;
    float t = 0.0f;
    selectKeys(clip, tick, prev, next, t);

    const auto prevIt = prev->parts.find(part);
    const auto nextIt = next->parts.find(part);

    const glm::vec3 prevTrans = (prevIt != prev->parts.end())
        ? prevIt->second.translation : glm::vec3(0.0f);
    const glm::vec3 nextTrans = (nextIt != next->parts.end())
        ? nextIt->second.translation : glm::vec3(0.0f);
    const glm::quat prevRot = (prevIt != prev->parts.end())
        ? prevIt->second.rotationQuat : glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    const glm::quat nextRot = (nextIt != next->parts.end())
        ? nextIt->second.rotationQuat : glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    const glm::vec3 prevScale = (prevIt != prev->parts.end())
        ? prevIt->second.scale : glm::vec3(1.0f);
    const glm::vec3 nextScale = (nextIt != next->parts.end())
        ? nextIt->second.scale : glm::vec3(1.0f);

    out.translation = glm::mix(prevTrans, nextTrans, t);
    out.rotation = AnimRotation::safeNormalize(
        AnimRotation::slerpShortest(prevRot, nextRot, t));
    out.scale = glm::mix(prevScale, nextScale, t);
    return true;
}

} // namespace AnimSampling
