#include "audio/audio-map.h"

#include "audio/audio.h"
#include "utils/json-comments.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <unordered_map>

#include <nlohmann/json.hpp>

namespace {

double monotonicSeconds()
{
    return std::chrono::duration<double>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

PresentationCurve parseCurve(const nlohmann::json& node,
                             const PresentationCurve& fallback)
{
    if (!node.is_object() || !node.contains("curve") ||
        !node["curve"].is_array())
        return fallback;
    std::vector<std::pair<float, float>> points;
    for (const auto& item : node["curve"]) {
        if (!item.is_array() || item.size() < 2)
            continue;
        points.emplace_back(item[0].get<float>(), item[1].get<float>());
    }
    if (points.empty())
        return fallback;
    std::sort(points.begin(), points.end(),
              [](const auto& a, const auto& b) { return a.first < b.first; });
    PresentationCurve curve;
    curve.points = std::move(points);
    return curve;
}

} // namespace

float evaluatePresentationCurve(
    const std::vector<std::pair<float, float>>& points, float t)
{
    if (points.empty())
        return 0.0f;
    t = std::clamp(t, 0.0f, 1.0f);
    if (t <= points.front().first)
        return points.front().second;
    if (t >= points.back().first)
        return points.back().second;
    for (size_t i = 1; i < points.size(); ++i) {
        if (t > points[i].first)
            continue;
        const auto& a = points[i - 1];
        const auto& b = points[i];
        const float span = b.first - a.first;
        if (span <= 1e-6f)
            return b.second;
        const float alpha = (t - a.first) / span;
        return a.second + (b.second - a.second) * alpha;
    }
    return points.back().second;
}

float PresentationCurve::evaluate(float t) const
{
    return evaluatePresentationCurve(points, t);
}

struct AudioCueMap::State {
    std::unordered_map<std::string, AudioCueRecipe> recipes;
    std::unordered_map<std::string, double> lastPlayed;
};

AudioCueMap::State& AudioCueMap::state()
{
    static State value;
    return value;
}

AudioCueMap& AudioCueMap::instance()
{
    static AudioCueMap map;
    return map;
}

void AudioCueMap::pollReload()
{
    constexpr const char* kPath =
        "config/presentation/rocket-league-presentation.json";
    static std::filesystem::file_time_type lastWrite{};
    static bool loaded = false;
    std::error_code ec;
    const auto writeTime = std::filesystem::last_write_time(kPath, ec);
    if (loaded && (ec || writeTime == lastWrite))
        return;
    loaded = true;
    lastWrite = writeTime;

    std::ifstream file(kPath);
    if (!file.is_open())
        return;
    try {
        const nlohmann::json root = parseJsonConfig(file);
        if (!root.is_object() || !root.contains("cues") ||
            !root["cues"].is_object())
            return;
        std::unordered_map<std::string, AudioCueRecipe> next;
        for (auto it = root["cues"].begin(); it != root["cues"].end(); ++it) {
            if (!it.value().is_object())
                continue;
            const auto& node = it.value();
            AudioCueRecipe recipe;
            recipe.asset = node.value("asset", std::string{});
            if (recipe.asset.empty())
                continue;
            if (node.contains("input") && node["input"].is_array() &&
                node["input"].size() >= 2) {
                recipe.inputMin = node["input"][0].get<float>();
                recipe.inputMax = node["input"][1].get<float>();
                if (recipe.inputMax <= recipe.inputMin)
                    recipe.inputMax = recipe.inputMin + 1.0f;
            }
            recipe.volumeScale = std::max(
                0.0f, node.value("volumeScale", recipe.volumeScale));
            recipe.pitchScale = std::clamp(
                node.value("pitchScale", recipe.pitchScale), 0.05f, 4.0f);
            recipe.maxDistance = std::max(
                1.0f, node.value("maxDistance", recipe.maxDistance));
            recipe.cooldownSeconds = std::max(
                0.0f, node.value("cooldownSeconds",
                                 recipe.cooldownSeconds));
            recipe.loopSeconds = std::max(
                0.0f, node.value("loopSeconds", recipe.loopSeconds));
            recipe.spatial = node.value("spatial", recipe.spatial);
            if (node.contains("volume"))
                recipe.volume = parseCurve(node["volume"], recipe.volume);
            if (node.contains("pitch"))
                recipe.pitch = parseCurve(node["pitch"], recipe.pitch);
            next[it.key()] = std::move(recipe);
        }
        // Swap only after a complete parse so invalid edits preserve last-good.
        state().recipes = std::move(next);
    } catch (...) {
        // Keep previous recipes.
    }
}

const AudioCueRecipe* AudioCueMap::find(const std::string& cue) const
{
    const auto it = state().recipes.find(cue);
    return it == state().recipes.end() ? nullptr : &it->second;
}

bool AudioCueMap::playDirect(const std::string& cue,
                             const glm::vec3& position, float metric,
                             float volumeScale, float pitchScale)
{
    pollReload();
    const AudioCueRecipe* recipe = find(cue);
    if (!recipe)
        return false;
    const float t = std::clamp(
        (metric - recipe->inputMin) /
            std::max(0.001f, recipe->inputMax - recipe->inputMin),
        0.0f, 1.0f);
    const float volume = std::max(
        0.0f, recipe->volume.evaluate(t) * recipe->volumeScale * volumeScale);
    const float pitch = std::clamp(
        recipe->pitch.evaluate(t) * recipe->pitchScale * pitchScale,
        0.05f, 4.0f);
    if (recipe->spatial)
        playWorldSound(recipe->asset, position, volume, pitch,
                       recipe->maxDistance);
    else
        playSoundPitched(recipe->asset, volume, pitch);
    return true;
}

bool AudioCueMap::play(const std::string& cue, const glm::vec3& position,
                       float metric)
{
    pollReload();
    const AudioCueRecipe* recipe = find(cue);
    if (!recipe)
        return false;
    const double now = monotonicSeconds();
    auto& last = state().lastPlayed[cue];
    if (recipe->cooldownSeconds > 0.001f &&
        now - last < recipe->cooldownSeconds)
        return false;
    last = now;
    return playDirect(cue, position, metric, 1.0f, 1.0f);
}

bool playPresentationCue(const std::string& cue, const glm::vec3& position,
                         float metric)
{
    return AudioCueMap::instance().play(cue, position, metric);
}
