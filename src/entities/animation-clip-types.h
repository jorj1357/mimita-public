// R-HEADER-USAGE-01: shared animation clip data.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

// Per-keyframe interpolation to the next keyframe.
enum class AnimInterp : uint8_t {
    Linear = 0, Smooth, EaseIn, EaseOut, EaseInOut, Step
};

struct AnimKeyframePart {
    glm::vec3 translation{0.0f};
    glm::vec3 rotation{0.0f};        // Euler degrees about the part pivot (derived)
    // Canonical runtime orientation (normalized). The loader converts version-2
    // Euler/quaternion fields and the legacy version-1 Euler array into this.
    glm::quat rotationQuat{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 scale{1.0f};           // multiplier on the part's mesh
};

struct AnimKeyframe {
    int tick = 0;
    AnimInterp interp = AnimInterp::Linear;
    std::unordered_map<std::string, AnimKeyframePart> parts;
};

struct AnimClip {
    int durationTicks = 60;
    bool loop = true;
    // AimBody offsets are layered over the authored pose unless a clip opts out.
    bool aimLayer = true;
    // -1 inherits config/animations/settings.json; 1 keeps authored translation;
    // 2 zeroes it while preserving rotation and scale.
    int rootTranslationMode = -1;
    float rootTranslationScale = 1.0f;
    float speedMultiplier = 1.0f;
    // -1 means use durationTicks. A positive value is the minimum number of
    // fixed ticks this clip owns the state before a lower/equal state may win.
    int lockTicks = -1;
    // "priority" (default), "must_finish", "lock_ticks", or "instant".
    std::string overrideMode = "priority";
    // Optional part whitelist. Empty means every part is owned by the clip.
    std::vector<std::string> partMask;
    bool speedScaleFromVelocity = true;
    bool speedBased = true;         // false = fixed tick rate, not velocity-scaled
    bool inputTriggered = false;    // true = state change on input, not velocity
    bool tickBasedReturnToIdle = false; // true = play return_to_idle clip before idle
    int priority = 0;               // higher interrupts lower
    int blendInTicks = 0;           // blend from previous pose over N ticks
    int blendOutTicks = 0;          // reserved: blend toward next pose over N ticks
    // Melee phase timeline. `phaseTicks` are engine/playback boundaries;
    // `phaseSourceTicks` are the corresponding authored keyframe boundaries.
    // Clips without these markers keep their existing direct-tick behavior.
    std::array<int, 4> phaseTicks{{0, 0, 0, 0}};
    std::array<int, 4> phaseSourceTicks{{0, 0, 0, 0}};
    bool hasMeleePhaseTimeline = false;
    std::vector<AnimKeyframe> keyframes;
};

