// Shared presentation curve evaluator and live-editable audio cue recipes.
// JSON owns parameters; gameplay/Lua selects cue names. This evaluator is
// reusable by any subsystem that maps a scalar to pitch/volume/effect values.
#pragma once

#include <string>
#include <utility>
#include <vector>

#include <glm/glm.hpp>

struct PresentationCurve {
    std::vector<std::pair<float, float>> points{{0.0f, 1.0f}};
    float evaluate(float t) const;
};

struct AudioCueRecipe {
    std::string asset;
    float inputMin = 0.0f;
    float inputMax = 1.0f;
    float volumeScale = 1.0f;
    float pitchScale = 1.0f;
    float maxDistance = 45.0f;
    float cooldownSeconds = 0.0f;
    float loopSeconds = 0.0f;
    bool spatial = true;
    PresentationCurve volume;
    PresentationCurve pitch{
        std::vector<std::pair<float, float>>{{0.0f, 1.0f}, {1.0f, 1.0f}}};
};

// Shared pure helper: piecewise-linear curve evaluation with clamping.
float evaluatePresentationCurve(
    const std::vector<std::pair<float, float>>& points, float t);

class AudioCueMap {
public:
    static AudioCueMap& instance();

    // Reloads config/presentation/rocket-league-presentation.json on mtime
    // change. Invalid edits preserve the last known-good map.
    void pollReload();
    const AudioCueRecipe* find(const std::string& cue) const;

    // Applies the recipe curve and cooldown, then plays the cue. `metric` is
    // the impact strength (impulse when available, otherwise normal speed).
    bool play(const std::string& cue, const glm::vec3& position, float metric);
    // Plays without a cooldown/curve using direct values (loops/stop cues).
    bool playDirect(const std::string& cue, const glm::vec3& position,
                    float metric, float volumeScale, float pitchScale);

private:
    struct State;
    static State& state();
};

// Convenience used by the vehicle presentation bridge.
bool playPresentationCue(const std::string& cue, const glm::vec3& position,
                         float metric);
