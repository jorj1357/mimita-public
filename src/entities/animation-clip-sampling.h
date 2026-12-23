// 2026-11-28
/* purpose
* Single owner for sampling an authored AnimClip at a tick: tick/time mapping,
* per-key easing, and one part's translation/rotation/scale value.
* Used by the runtime pose pipeline and by the animation editor when it
* captures a base pose for an override keyframe.
* Does NOT own clip parsing, pose layering, override files, or rendering.
*/
#pragma once

#include <string>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "animation-clip-types.h"

namespace AnimSampling {

struct Sample {
    glm::vec3 translation{0.0f};
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 scale{1.0f};
};

// Pose delta consumed by the runtime part loop. Rotation is Euler XYZ degrees
// because that is the canonical ProceduralPose channel downstream.
struct OverlayResult {
    glm::vec3 translation{0.0f};
    glm::vec3 rotation{0.0f};
    glm::vec3 scale{1.0f};
};

// Per-keyframe interpolation easing (see docs/specs/animations/animations.md).
// `interp` is an AnimInterp value; unknown values behave like linear.
float applyEase(float t, int interp);

// The authored clip tick for a runtime time, including loop wrap and the
// forced melee-phase sample. Equivalent to the runtime's previous inline math.
float sampleTick(const AnimClip& clip, float timeSeconds, float speedScale,
                 float forcedTick = -1.0f,
                 float forcedDurationTicks = -1.0f);

// One part at an authored tick. Missing parts read as identity (zero
// translation, identity rotation, unit scale), matching the runtime sampler.
// Returns false only when the clip has no keyframes.
bool samplePart(const AnimClip& clip, const std::string& part, float tick,
                Sample& out);

// The union of part names present in the two bracketing keyframes, in stable
// clip-owned storage. Used by the runtime overlay buffer. Returns the count.
int partNamesAtTick(const AnimClip& clip, float tick,
                    const std::string** out, int maxOut);

} // namespace AnimSampling
