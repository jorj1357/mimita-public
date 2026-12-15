// 2026-10-27
// Speed-curve engine audio recipe. JSON owns asset selection, speed range,
// segment start/end, pitch/volume, retrigger cadence, loop/crossfade and voice
// cap. The vehicle tick only evaluates the curves and schedules the voice.
// Rule: R-RL-AUDIO-ENGINE-RECIPE-01.

#include "vehicles/vehicle-audio.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>

#include <nlohmann/json.hpp>

#include "audio/audio-map.h"
#include "audio/audio.h"
#include "debug/structured-log.h"
#include "utils/json-comments.h"

namespace {

constexpr float kSimulationTickHz = 120.0f;

PresentationCurve parseCurveNode(const nlohmann::json& node,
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

struct EngineAudioRecipe {
    bool loaded = false;
    uint64_t revision = 0;
    std::string asset;
    float speedMin = 0.0f;
    float speedMax = 45.0f;
    PresentationCurve startSeconds{
        {{0.0f, 0.01f}, {1.0f, 0.01f}}};
    PresentationCurve endSeconds{
        {{0.0f, 0.03f}, {1.0f, 0.011f}}};
    PresentationCurve pitch{
        {{0.0f, 0.85f}, {1.0f, 1.2f}}};
    PresentationCurve volume{
        {{0.0f, 0.8f}, {1.0f, 1.1f}}};
    bool retriggerEnabled = true;
    PresentationCurve retriggerIntervalSeconds{
        {{0.0f, 0.03f}, {1.0f, 0.011f}}};
    bool loopEnabled = true;
    float loopCrossfadeSeconds = 0.002f;
    int maxConcurrentVoices = 1;
    float loadedDurationSeconds = 0.0f;
};

const EngineAudioRecipe& engineAudioRecipe()
{
    static EngineAudioRecipe recipe;
    static std::filesystem::file_time_type lastWrite{};
    static bool polled = false;
    constexpr const char* kPath =
        "config/presentation/rocket-league-presentation.json";
    std::error_code ec;
    const auto writeTime = std::filesystem::last_write_time(kPath, ec);
    if (polled && (ec || writeTime == lastWrite))
        return recipe;
    polled = true;
    lastWrite = writeTime;
    std::ifstream file(kPath);
    if (!file.is_open())
        return recipe;
    try {
        const nlohmann::json root = parseJsonConfig(file);
        if (!root.is_object() || !root.contains("engine") ||
            !root["engine"].is_object())
            return recipe;
        const auto& node = root["engine"];
        EngineAudioRecipe next = recipe;
        next.asset = node.value("asset", next.asset);
        if (next.asset.empty() && recipe.asset.empty())
            next.asset = "assets/sound/weapon/chainsaw/chainsawidle.wav";
        if (node.contains("speedInput") && node["speedInput"].is_array() &&
            node["speedInput"].size() >= 2) {
            next.speedMin = node["speedInput"][0].get<float>();
            next.speedMax = node["speedInput"][1].get<float>();
            if (next.speedMax <= next.speedMin)
                next.speedMax = next.speedMin + 1.0f;
        }
        next.startSeconds = parseCurveNode(
            node.value("startSeconds", nlohmann::json::object()),
            next.startSeconds);
        next.endSeconds = parseCurveNode(
            node.value("endSeconds", nlohmann::json::object()),
            next.endSeconds);
        next.pitch = parseCurveNode(
            node.value("pitch", nlohmann::json::object()), next.pitch);
        next.volume = parseCurveNode(
            node.value("volume", nlohmann::json::object()), next.volume);
        next.retriggerEnabled =
            node.value("retriggerEnabled", next.retriggerEnabled);
        next.retriggerIntervalSeconds = parseCurveNode(
            node.value("retriggerIntervalSeconds",
                       nlohmann::json::object()),
            next.retriggerIntervalSeconds);
        next.loopEnabled = node.value("loopEnabled", next.loopEnabled);
        next.loopCrossfadeSeconds = std::clamp(
            node.value("loopCrossfadeSeconds",
                       next.loopCrossfadeSeconds),
            0.0f, 0.25f);
        next.maxConcurrentVoices = std::clamp(
            node.value("maxConcurrentVoices", next.maxConcurrentVoices),
            1, 16);
        next.loaded = true;
        ++next.revision;
        recipe = next;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.audio.engine.recipe", "config",
            "engine audio recipe reloaded", 0,
            {{"revision", recipe.revision},
             {"asset", recipe.asset},
             {"speed_min", recipe.speedMin},
             {"speed_max", recipe.speedMax},
             {"retrigger_enabled", recipe.retriggerEnabled},
             {"loop_enabled", recipe.loopEnabled},
             {"loop_crossfade_seconds", recipe.loopCrossfadeSeconds},
             {"max_concurrent_voices", recipe.maxConcurrentVoices}},
            __FILE__, __LINE__, __func__);
    } catch (...) {
        // Keep last known-good recipe.
    }
    return recipe;
}

std::string audioNameFromAsset(const std::string& asset)
{
    const std::string prefix = "assets/sound/";
    if (asset.compare(0, prefix.size(), prefix) == 0)
        return asset.substr(prefix.size());
    return asset;
}

} // namespace

void stopVehicleEngineAudio(uint32_t vehicleId)
{
    AudioManager::instance().stopOwner(
        audioOwnerKey(vehicleId, "engine"));
}

void updateVehicleEngineAudio(VehicleState& state, const VehicleSpec& spec,
                              const glm::vec3& position, uint64_t tick)
{
    if (!state.engineOn)
    {
        if (state.audioEngineWasOn)
        {
            stopVehicleEngineAudio(state.id);
            state.audioEngineWasOn = false;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Physics, StructuredLevel::Important,
                "vehicle.audio.engine", std::to_string(state.id),
                "engine audio stopped", tick,
                {{"vehicleId", state.id}, {"engineOn", false}},
                __FILE__, __LINE__, __func__);
        }
        state.nextEnginePulseTick = 0;
        return;
    }

    const EngineAudioRecipe& recipe = engineAudioRecipe();
    const std::string selectedAsset =
        recipe.loaded && !recipe.asset.empty() ? recipe.asset : spec.engineSound;
    if (!state.audioEngineWasOn)
    {
        state.audioEngineWasOn = true;
        state.nextEnginePulseTick = tick;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.audio.engine", std::to_string(state.id),
            "engine audio started", tick,
            {{"vehicleId", state.id},
             {"engineOn", true},
             {"sound", selectedAsset},
             {"recipe_revision", recipe.revision}},
            __FILE__, __LINE__, __func__);
    }

    const float speed = glm::length(state.originVelocity);
    const float t = std::clamp(
        (speed - recipe.speedMin) /
            std::max(0.001f, recipe.speedMax - recipe.speedMin),
        0.0f, 1.0f);
    const float requestedStart = std::max(0.0f, recipe.startSeconds.evaluate(t));
    const float requestedEnd = std::max(0.0f, recipe.endSeconds.evaluate(t));
    const float requestedPitch =
        std::clamp(recipe.pitch.evaluate(t), 0.05f, 4.0f);
    const float requestedVolume =
        std::clamp(recipe.volume.evaluate(t), 0.0f, 4.0f);
    const float requestedInterval =
        std::max(1.0f / kSimulationTickHz,
                 recipe.retriggerIntervalSeconds.evaluate(t));

    // Validate the source asset duration whenever the selected asset changes.
    const std::string voiceName = audioNameFromAsset(selectedAsset);
    static std::string sLastValidatedName;
    static float sLastValidatedDuration = 0.0f;
    if (voiceName != sLastValidatedName) {
        sLastValidatedName = voiceName;
        sLastValidatedDuration = getAudioFileDuration(
            resolveSoundPath(voiceName));
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.audio.engine.asset", voiceName,
            "engine audio asset validated", 0,
            {{"resolved_path", resolveSoundPath(voiceName)},
             {"duration_seconds", sLastValidatedDuration},
             {"valid", sLastValidatedDuration > 0.0f}},
            __FILE__, __LINE__, __func__);
    }
    float startSeconds = requestedStart;
    float endSeconds = requestedEnd;
    if (sLastValidatedDuration > 0.0f) {
        startSeconds = std::clamp(
            startSeconds, 0.0f,
            std::max(0.0f, sLastValidatedDuration - 0.001f));
        endSeconds = std::clamp(
            endSeconds, 0.0f, sLastValidatedDuration);
        if (endSeconds <= startSeconds)
            endSeconds = std::min(sLastValidatedDuration,
                                  startSeconds + 0.001f);
    }
    if (endSeconds <= startSeconds)
        endSeconds = startSeconds + 0.001f;

    const uint64_t periodTicks = recipe.retriggerEnabled
        ? std::max<uint64_t>(
              1, static_cast<uint64_t>(std::llround(
                     requestedInterval * kSimulationTickHz)))
        : 0;
    if (tick < state.nextEnginePulseTick)
        return;

    const unsigned int owner = audioOwnerKey(state.id, "engine");
    const bool shouldPlay = recipe.retriggerEnabled ||
        queryActiveAudioVoices(owner).empty();
    if (shouldPlay) {
        AudioEvent event;
        event.name = voiceName;
        event.category = AudioCategory::Ambient;
        event.world = true;
        event.position = position;
        event.volume = requestedVolume;
        event.pitch = requestedPitch;
        event.maxDistance = 45.0f;
        event.ownerId = owner;
        event.startSeconds = startSeconds;
        event.endSeconds = endSeconds;
        event.retrigger = recipe.retriggerEnabled;
        event.loop = recipe.loopEnabled && !recipe.retriggerEnabled;
        event.loopCrossfadeSeconds = recipe.loopCrossfadeSeconds;
        event.maxVoices = recipe.maxConcurrentVoices;
        AudioManager::instance().play(event);
    }
    state.nextEnginePulseTick = periodTicks > 0
        ? tick + periodTicks
        : tick + 1;

    ++state.enginePulsesSinceLog;
    if (tick - state.lastAudioLogTick >= 60)
    {
        state.lastAudioLogTick = tick;
        const auto voices = queryActiveAudioVoices(owner);
        const ActiveAudioVoiceInfo* actual =
            voices.empty() ? nullptr : &voices.front();
        const double sampleRate = actual && actual->sampleRate > 0
            ? static_cast<double>(actual->sampleRate) : 48000.0;
        state.enginePulsesSinceLog = 0;
        nlohmann::json voiceJson = nullptr;
        if (actual) {
            voiceJson = {
                {"name", actual->name},
                {"resolved_path", actual->resolvedPath},
                {"sample_rate", actual->sampleRate},
                {"start_sample", actual->startSample},
                {"end_sample", actual->endSample},
                {"cursor_sample", actual->cursorSample},
                {"pitch", actual->pitch},
                {"volume", actual->volume},
                {"loop", actual->loop}};
        }
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Physics, StructuredLevel::Important,
            "vehicle.audio.engine.effective", std::to_string(state.id),
            "engine audio effective values and active voice", tick,
            {{"vehicleId", state.id},
             {"rule", "R-RL-AUDIO-ENGINE-RECIPE-01"},
             {"speed_mps", speed},
             {"speed_normalized", t},
             {"resolved_asset", voiceName},
             {"resolved_path", resolveSoundPath(voiceName)},
             {"duration_seconds", sLastValidatedDuration},
             {"requested_start_seconds", requestedStart},
             {"requested_end_seconds", requestedEnd},
             {"start_seconds", startSeconds},
             {"end_seconds", endSeconds},
             {"start_sample_48k",
              static_cast<uint64_t>(std::llround(startSeconds * sampleRate))},
             {"end_sample_48k",
              static_cast<uint64_t>(std::llround(endSeconds * sampleRate))},
             {"pitch", requestedPitch},
             {"volume", requestedVolume},
             {"retrigger_enabled", recipe.retriggerEnabled},
             {"retrigger_interval_seconds", requestedInterval},
             {"loop_enabled", recipe.loopEnabled},
             {"loop_crossfade_seconds", recipe.loopCrossfadeSeconds},
             {"max_concurrent_voices", recipe.maxConcurrentVoices},
             {"active_voice_count", voices.size()},
             {"actual_voice", voiceJson},
             {"recipe_revision", recipe.revision}},
            __FILE__, __LINE__, __func__);
    }
}
