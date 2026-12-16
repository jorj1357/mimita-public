// C08 runtime audio integration over existing miniaudio owner + C01/C04.
#include "creative/creative-audio.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "audio/audio.h"
#include "creative/creative-audio-core.h"
#include "creative/creative-kernel.h"
#include "creative/creative-property.h"
#include "creative/creative-time.h"
#include "debug/structured-log.h"
#include "worldproject/world-project-sha256.h"

namespace MimitaCreative {

namespace {

using json = nlohmann::json;

void emitAudio(const char* event, const std::string& correlation,
               const json& fields)
{
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Audio, StructuredLevel::Important, event,
        correlation, "C08 shared audio", 0, fields, __FILE__, __LINE__, __func__);
}

std::uint64_t nowMs()
{
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
}

std::mutex gDecodeMutex;
std::unordered_map<std::string, std::vector<float>> gDecodedCache;

bool decodeAssetFloat(const std::string& path, std::vector<float>& out,
                      std::string& error)
{
    if (path.empty()) {
        error = "audio-asset-path-empty";
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(gDecodeMutex);
        const auto found = gDecodedCache.find(path);
        if (found != gDecodedCache.end()) {
            out = found->second;
            return true;
        }
    }
    std::vector<std::int16_t> pcm;
    std::uint32_t rate = 0;
    std::uint32_t channels = 0;
    if (!decodeAudioToPCM(path, pcm, rate, channels, 48000, 2)) {
        error = "miniaudio-decode-failed: " + path;
        return false;
    }
    if (rate != 48000 || channels != 2 || pcm.empty()) {
        error = "miniaudio-decode-invalid-output";
        return false;
    }
    out = pcm16ToFloatStereo(pcm, 2);
    if (out.empty() || out.size() % 2 != 0) {
        error = "decoded-pcm-empty";
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(gDecodeMutex);
        if (gDecodedCache.size() >= 8) gDecodedCache.clear();
        gDecodedCache[path] = out;
    }
    return true;
}

bool loadClipSpec(const json& state, const json& clipJson,
                  AudioClipSpec& spec, std::vector<float>& decoded,
                  std::string& error)
{
    if (!clipJson.is_object()) {
        error = "audio-clip-not-object";
        return false;
    }
    spec.clipId = clipJson.value("clip_id", std::string());
    spec.assetId = clipJson.value("asset_id", std::string());
    spec.timelineStartUs = clipJson.value("timeline_start_us", std::int64_t(0));
    spec.timelineEndUs = clipJson.value("timeline_end_us", std::int64_t(0));
    spec.sourceStartUs = clipJson.value("source_start_us", std::int64_t(0));
    spec.sourceEndUs = clipJson.value("source_end_us", std::int64_t(0));
    spec.volume = clipJson.value("volume", 1.0);
    spec.fadeInUs = clipJson.value("fade_in_us", std::int64_t(0));
    spec.fadeOutUs = clipJson.value("fade_out_us", std::int64_t(0));
    if (state.contains("audio") && state["audio"].is_object() &&
        state["audio"].contains("assets") && state["audio"]["assets"].is_object() &&
        state["audio"]["assets"].contains(spec.assetId)) {
        const json& asset = state["audio"]["assets"][spec.assetId];
        if (!decodeAssetFloat(asset.value("path", std::string()), decoded, error))
            return false;
    } else {
        error = "audio-asset-missing: " + spec.assetId;
        return false;
    }
    if (state.contains("properties") && state["properties"].is_object()) {
        const std::string key = propertyTrackKey(spec.clipId, "volume");
        if (state["properties"].contains(key)) {
            std::string parseError;
            if (!PropertyTrack::fromJson(state["properties"][key],
                                         spec.volumeAutomation, &parseError)) {
                error = "stored-volume-automation-invalid: " + parseError;
                return false;
            }
            spec.hasVolumeAutomation = !spec.volumeAutomation.keyframes.empty();
        }
    }
    return true;
}

bool mixStateInternal(const json& state, const std::string& timelineId,
                      std::int64_t startUs, std::int64_t endUs,
                      AudioMixStats& stats, std::string& error)
{
    if (!state.is_object() || !state.contains("audio") ||
        !state["audio"].is_object() || !state["audio"].contains("clips") ||
        !state["audio"]["clips"].is_object()) {
        error = "audio-clips-missing";
        return false;
    }
    const json& clipsJson = state["audio"]["clips"];
    std::vector<AudioClipSpec> specs;
    std::map<std::string, std::vector<float>> decodedAssets;
    std::map<std::string, std::vector<float>> clipDecoded;
    for (auto it = clipsJson.begin(); it != clipsJson.end(); ++it) {
        if (!it.value().is_object()) continue;
        if (!timelineId.empty() &&
            it.value().value("timeline_id", std::string()) != timelineId)
            continue;
        AudioClipSpec spec;
        std::vector<float> decoded;
        if (!loadClipSpec(state, it.value(), spec, decoded, error))
            return false;
        decodedAssets[spec.assetId] = std::move(decoded);
        specs.push_back(std::move(spec));
    }
    if (specs.empty()) {
        error = "audio-clips-missing-for-timeline";
        return false;
    }
    if (!mixAudioClips(specs, decodedAssets, startUs, endUs, stats, &error))
        return false;
    return true;
}

json mixStatsJson(const AudioMixStats& stats)
{
    return json{
        {"ok", stats.ok},
        {"sample_rate", stats.sampleRate},
        {"channels", stats.channels},
        {"start_us", stats.startUs},
        {"end_us", stats.endUs},
        {"duration_us", stats.durationUs},
        {"output_frames", stats.outputFrames},
        {"clip_count", stats.clipCount},
        {"clipped_samples", stats.clippedSamples},
        {"peak", stats.peak},
        {"rms", stats.rms},
        {"automation_min", stats.automationMin},
        {"automation_max", stats.automationMax},
        {"has_fade", stats.hasFade},
        {"has_automation", stats.hasAutomation},
        {"mix_hash", stats.mixHash},
    };
}

bool resolveClipForTransport(const std::string& projectId,
                             const std::string& clipId,
                             const std::string& branchId, json& state,
                             json& clip, json& asset, std::string& error)
{
    const ProjectQuery query = CreativeKernel::instance().queryProject(
        projectId, branchId.empty() ? "main" : branchId);
    if (!query.found) {
        error = "project-not-found: " + projectId;
        return false;
    }
    try {
        state = json::parse(query.state_json);
    } catch (const std::exception& parseError) {
        error = std::string("invalid-project-state: ") + parseError.what();
        return false;
    }
    if (!state.contains("audio") || !state["audio"].is_object() ||
        !state["audio"].contains("clips") || !state["audio"]["clips"].is_object() ||
        !state["audio"]["clips"].contains(clipId)) {
        error = "audio-clip-missing: " + clipId;
        return false;
    }
    clip = state["audio"]["clips"][clipId];
    const std::string assetId = clip.value("asset_id", std::string());
    if (!state["audio"].contains("assets") || !state["audio"]["assets"].is_object() ||
        !state["audio"]["assets"].contains(assetId)) {
        error = "audio-asset-missing: " + assetId;
        return false;
    }
    asset = state["audio"]["assets"][assetId];
    return true;
}

bool clipGainAt(const json& state, const json& clip, std::int64_t timelineUs,
                double& outGain, bool& automationUsed, std::string& error)
{
    const std::int64_t startUs = clip.value("timeline_start_us", std::int64_t(0));
    const std::int64_t endUs = clip.value("timeline_end_us", std::int64_t(0));
    const std::int64_t fadeInUs = clip.value("fade_in_us", std::int64_t(0));
    const std::int64_t fadeOutUs = clip.value("fade_out_us", std::int64_t(0));
    double gain = clip.value("volume", 1.0);
    if (fadeInUs > 0 && timelineUs < startUs + fadeInUs) {
        const double factor = static_cast<double>(timelineUs - startUs) /
                              static_cast<double>(fadeInUs);
        gain *= std::clamp(factor, 0.0, 1.0);
    }
    if (fadeOutUs > 0 && endUs > 0 && timelineUs > endUs - fadeOutUs) {
        const double factor = static_cast<double>(endUs - timelineUs) /
                              static_cast<double>(fadeOutUs);
        gain *= std::clamp(factor, 0.0, 1.0);
    }
    automationUsed = false;
    const std::string clipId = clip.value("clip_id", std::string());
    if (state.contains("properties") && state["properties"].is_object()) {
        const std::string key = propertyTrackKey(clipId, "volume");
        if (state["properties"].contains(key)) {
            PropertyTrack track;
            std::string parseError;
            if (!PropertyTrack::fromJson(state["properties"][key], track, &parseError)) {
                error = "volume-automation-invalid: " + parseError;
                return false;
            }
            if (!track.keyframes.empty()) {
                json value;
                std::string evalError;
                if (!evaluatePropertyTrack(track, timelineUs, value, nullptr, &evalError)) {
                    error = "volume-automation-eval-failed: " + evalError;
                    return false;
                }
                if (!value.is_number()) {
                    error = "volume-automation-value-not-numeric";
                    return false;
                }
                gain *= std::max(0.0, value.get<double>());
                automationUsed = true;
            }
        }
    }
    outGain = gain;
    return true;
}

bool sourceUsAtTimeline(const json& clip, std::int64_t timelineUs,
                        std::int64_t& sourceUs, std::string& error)
{
    const std::int64_t startUs = clip.value("timeline_start_us", std::int64_t(0));
    const std::int64_t endUs = clip.value("timeline_end_us", std::int64_t(0));
    if (timelineUs < startUs || (endUs > 0 && timelineUs > endUs)) {
        error = "timeline-us-outside-audio-clip";
        return false;
    }
    sourceUs = clip.value("source_start_us", std::int64_t(0)) +
               (timelineUs - startUs);
    return true;
}

} // namespace

AudioImportResult importAudioFile(const std::string& path,
                                  const std::string& assetId)
{
    AudioImportResult result;
    if (assetId.empty()) {
        result.error = "audio-asset-id-required";
        return result;
    }
    std::vector<std::uint8_t> bytes;
    if (!readWavFileBytes(path, bytes, &result.error)) return result;
    const WavHeaderInfo header = parseWavHeader(bytes.data(), bytes.size());
    if (!header.valid) {
        result.error = header.error;
        return result;
    }
    std::vector<std::int16_t> pcm;
    std::uint32_t decodedRate = 0;
    std::uint32_t decodedChannels = 0;
    if (!decodeAudioToPCM(path, pcm, decodedRate, decodedChannels, 48000, 2)) {
        result.error = "miniaudio-decode-failed";
        return result;
    }
    if (decodedRate != 48000 || decodedChannels != 2 || pcm.empty()) {
        result.error = "miniaudio-decoded-output-invalid";
        return result;
    }
    const std::vector<float> stereo = pcm16ToFloatStereo(pcm, 2);
    const WaveformData waveform = buildWaveform(stereo, decodedRate, 256);
    if (!waveform.ok) {
        result.error = waveform.error;
        return result;
    }
    const std::string contentHash =
        MimitaWorldProject::sha256Hex(bytes.data(), bytes.size());
    const std::uint64_t frames = pcm.size() / 2;
    result.metadata = {
        {"asset_id", assetId},
        {"format", "wav"},
        {"filename", std::filesystem::path(path).filename().string()},
        {"path", path},
        {"original_sample_rate", header.sampleRate},
        {"original_channels", header.channels},
        {"bits_per_sample", header.bitsPerSample},
        {"decoded_sample_rate", decodedRate},
        {"decoded_channels", decodedChannels},
        {"byte_size", bytes.size()},
        {"content_hash", contentHash},
        {"frame_count", frames},
        {"duration_us", roundNearestInt(Rational(
            static_cast<std::int64_t>(frames) * 1000000, 48000))},
        {"waveform", waveformToJson(waveform, false)},
    };
    result.ok = true;
    return result;
}

AudioWaveformResult generateWaveformForAsset(const std::string& projectId,
                                             const std::string& assetId,
                                             std::uint32_t buckets,
                                             const std::string& branchId)
{
    AudioWaveformResult result;
    const std::uint64_t started = nowMs();
    const ProjectQuery query = CreativeKernel::instance().queryProject(
        projectId, branchId.empty() ? "main" : branchId);
    if (!query.found) {
        result.error = "project-not-found";
        return result;
    }
    json state;
    try {
        state = json::parse(query.state_json);
    } catch (...) {
        result.error = "invalid-project-state";
        return result;
    }
    if (!state.contains("audio") || !state["audio"].is_object() ||
        !state["audio"].contains("assets") || !state["audio"]["assets"].is_object() ||
        !state["audio"]["assets"].contains(assetId)) {
        result.error = "audio-asset-missing";
        return result;
    }
    const json& asset = state["audio"]["assets"][assetId];
    std::vector<float> decoded;
    if (!decodeAssetFloat(asset.value("path", std::string()), decoded, result.error))
        return result;
    const WaveformData waveform = buildWaveform(decoded, 48000,
        buckets == 0 ? 256 : buckets);
    if (!waveform.ok) {
        result.error = waveform.error;
        return result;
    }
    result.generation_ms = nowMs() - started;
    result.waveform = waveformToJson(waveform, true);
    result.waveform["asset_id"] = assetId;
    result.waveform["generation_ms"] = result.generation_ms;
    result.ok = true;
    emitAudio("audio_editor.waveform.generated", assetId, {
        {"project_id", projectId},
        {"asset_id", assetId},
        {"content_hash", asset.value("content_hash", std::string())},
        {"bucket_count", waveform.buckets},
        {"frames", waveform.frames},
        {"peak", waveform.peak},
        {"rms", waveform.rms},
        {"peaks_hash", waveform.peaksHash},
        {"generation_ms", result.generation_ms},
    });
    return result;
}

AudioMixRuntimeResult mixProjectAudio(const std::string& projectId,
                                      const std::string& timelineId,
                                      std::int64_t startUs, std::int64_t endUs,
                                      const std::string& branchId)
{
    AudioMixRuntimeResult result;
    const std::uint64_t started = nowMs();
    const ProjectQuery query = CreativeKernel::instance().queryProject(
        projectId, branchId.empty() ? "main" : branchId);
    if (!query.found) {
        result.error = "project-not-found";
        return result;
    }
    json state;
    try {
        state = json::parse(query.state_json);
    } catch (...) {
        result.error = "invalid-project-state";
        return result;
    }
    AudioMixStats stats;
    if (!mixStateInternal(state, timelineId, startUs, endUs, stats, result.error)) {
        emitAudio("audio_editor.mix.failed", projectId, {
            {"project_id", projectId},
            {"timeline_id", timelineId},
            {"reason", result.error},
        });
        return result;
    }
    result.generation_ms = nowMs() - started;
    result.stats = mixStatsJson(stats);
    result.stats["project_id"] = projectId;
    result.stats["timeline_id"] = timelineId;
    result.stats["generation_ms"] = result.generation_ms;
    result.ok = true;
    json fields = result.stats;
    emitAudio("audio_editor.mix.completed", projectId, fields);
    return result;
}

AudioExportResult exportAudioFromState(const json& state,
                                       const std::string& projectId,
                                       const std::string& timelineId,
                                       const std::string& wavPath,
                                       std::int64_t startUs, std::int64_t endUs)
{
    AudioExportResult result;
    result.path = wavPath;
    const std::uint64_t started = nowMs();
    emitAudio("audio_editor.export.started", projectId, {
        {"project_id", projectId},
        {"timeline_id", timelineId},
        {"path", wavPath},
        {"start_us", startUs},
        {"end_us", endUs},
    });
    AudioMixStats stats;
    std::string error;
    if (!mixStateInternal(state, timelineId, startUs, endUs, stats, error)) {
        result.error = error;
        emitAudio("audio_editor.export.failed", projectId, {
            {"project_id", projectId},
            {"timeline_id", timelineId},
            {"path", wavPath},
            {"reason", error},
        });
        return result;
    }
    const std::vector<std::int16_t> pcm = floatToPcm16(stats.samples);
    if (!writeWavPcm16Bytes(pcm, stats.sampleRate, stats.channels, wavPath, &error)) {
        result.error = error;
        emitAudio("audio_editor.export.failed", projectId, {
            {"project_id", projectId},
            {"timeline_id", timelineId},
            {"path", wavPath},
            {"reason", error},
        });
        return result;
    }
    std::vector<std::int16_t> decodeCheck;
    std::uint32_t decodedRate = 0;
    std::uint32_t decodedChannels = 0;
    const bool decoded = decodeAudioToPCM(wavPath, decodeCheck, decodedRate,
                                          decodedChannels, 48000, 2);
    const bool framesMatch = decoded && decodeCheck.size() == pcm.size();
    bool samplesMatch = false;
    if (framesMatch && !pcm.empty()) {
        samplesMatch = std::memcmp(decodeCheck.data(), pcm.data(),
                                   pcm.size() * sizeof(std::int16_t)) == 0;
    } else if (framesMatch) {
        samplesMatch = true;
    }
    const std::string readHash = framesMatch
        ? MimitaWorldProject::sha256Hex(decodeCheck.data(),
                                        decodeCheck.size() * sizeof(std::int16_t))
        : std::string();
    if (!decoded || decodedRate != 48000 || decodedChannels != 2 ||
        !framesMatch || !samplesMatch || readHash != stats.mixHash) {
        result.error = "audio-export-wav-full-decode-invalid";
        emitAudio("audio_editor.export.invalid", projectId, {
            {"project_id", projectId},
            {"timeline_id", timelineId},
            {"path", wavPath},
            {"reason", result.error},
            {"decoded", decoded},
            {"frames_match", framesMatch},
            {"samples_match", samplesMatch},
            {"read_hash", readHash},
            {"mix_hash", stats.mixHash},
        });
        return result;
    }
    std::error_code ec;
    result.bytes = std::filesystem::file_size(wavPath, ec);
    if (ec) result.bytes = 0;
    result.sha256 = MimitaWorldProject::sha256File(wavPath, &error);
    result.mix_hash = stats.mixHash;
    result.frames = stats.outputFrames;
    result.sample_rate = stats.sampleRate;
    result.channels = stats.channels;
    result.duration_us = stats.durationUs;
    result.duration_ms = stats.durationUs / 1000;
    result.clipped_samples = stats.clippedSamples;
    result.peak = stats.peak;
    result.rms = stats.rms;
    result.clip_count = stats.clipCount;
    result.full_decode = true;
    result.elapsed_ms = nowMs() - started;
    result.ok = true;
    emitAudio("audio_editor.export.validated", projectId, {
        {"project_id", projectId},
        {"timeline_id", timelineId},
        {"path", wavPath},
        {"sha256", result.sha256},
        {"mix_hash", result.mix_hash},
        {"sample_rate", result.sample_rate},
        {"channels", result.channels},
        {"output_frames", result.frames},
        {"duration_us", result.duration_us},
        {"duration_ms", result.duration_ms},
        {"clipped_samples", result.clipped_samples},
        {"bytes", result.bytes},
        {"peak", result.peak},
        {"rms", result.rms},
        {"clip_count", result.clip_count},
        {"full_decode", true},
        {"samples_match", true},
        {"elapsed_ms", result.elapsed_ms},
    });
    return result;
}

AudioExportResult mixPlaybackToWav(const std::string& projectId,
                                   const std::string& timelineId,
                                   const std::string& outWavPath,
                                   std::int64_t startUs, std::int64_t endUs,
                                   const std::string& branchId)
{
    return exportProjectAudio(projectId, timelineId, outWavPath, startUs, endUs,
                              branchId);
}

AudioExportResult exportProjectAudio(const std::string& projectId,
                                     const std::string& timelineId,
                                     const std::string& wavPath,
                                     std::int64_t startUs, std::int64_t endUs,
                                     const std::string& branchId)
{
    AudioExportResult result;
    const ProjectQuery query = CreativeKernel::instance().queryProject(
        projectId, branchId.empty() ? "main" : branchId);
    if (!query.found) {
        result.error = "project-not-found";
        return result;
    }
    json state;
    try {
        state = json::parse(query.state_json);
    } catch (...) {
        result.error = "invalid-project-state";
        return result;
    }
    return exportAudioFromState(state, projectId, timelineId, wavPath,
                                startUs, endUs);
}

AudioTransportResult audioTransportPlay(const std::string& projectId,
                                        const std::string& clipId,
                                        std::int64_t timelineUs,
                                        const std::string& branchId)
{
    AudioTransportResult result;
    json state, clip, asset;
    if (!resolveClipForTransport(projectId, clipId, branchId, state, clip, asset,
                                 result.error))
        return result;
    std::int64_t sourceUs = 0;
    if (!sourceUsAtTimeline(clip, timelineUs, sourceUs, result.error))
        return result;
    double gain = 1.0;
    bool automationUsed = false;
    if (!clipGainAt(state, clip, timelineUs, gain, automationUsed, result.error))
        return result;
    const std::string path = asset.value("path", std::string());
    const double sourceSeconds = static_cast<double>(sourceUs) / 1000000.0;
    const bool engineReady = playReplayMusicPreview(path, static_cast<float>(gain));
    bool seekOk = false;
    bool playing = false;
    double duration = 0.0;
    if (engineReady) {
        seekOk = seekReplayMusicPreview(static_cast<float>(sourceSeconds));
        setReplayMusicPreviewVolume(static_cast<float>(gain));
        resumeReplayMusicPreview();
        playing = isReplayMusicPreviewPlaying();
        duration = getReplayMusicPreviewDuration();
    }
    if (!engineReady || !seekOk) {
        result.error = !engineReady ? "audio-engine-not-ready" : "audio-preview-seek-failed";
        emitAudio("audio_editor.transport.failed", projectId, {
            {"project_id", projectId}, {"clip_id", clipId},
            {"asset_id", asset.value("asset_id", std::string())},
            {"engine_ready", engineReady}, {"seek_ok", seekOk},
            {"reason", result.error},
        });
        return result;
    }
    result.ok = true;
    result.fields = {
        {"ok", true},
        {"project_id", projectId},
        {"clip_id", clipId},
        {"asset_id", asset.value("asset_id", std::string())},
        {"timeline_us", timelineUs},
        {"source_us", sourceUs},
        {"source_seconds", sourceSeconds},
        {"volume", clip.value("volume", 1.0)},
        {"gain", gain},
        {"automation_used", automationUsed},
        {"fade_in_us", clip.value("fade_in_us", std::int64_t(0))},
        {"fade_out_us", clip.value("fade_out_us", std::int64_t(0))},
        {"engine_ready", engineReady},
        {"seek_ok", seekOk},
        {"playing", playing},
        {"duration_seconds", duration},
    };
    emitAudio("audio_editor.transport.started", projectId, result.fields);
    return result;
}

AudioTransportResult audioTransportSeek(const std::string& projectId,
                                        const std::string& clipId,
                                        std::int64_t timelineUs,
                                        const std::string& branchId)
{
    AudioTransportResult result;
    json state, clip, asset;
    if (!resolveClipForTransport(projectId, clipId, branchId, state, clip, asset,
                                 result.error))
        return result;
    std::int64_t sourceUs = 0;
    if (!sourceUsAtTimeline(clip, timelineUs, sourceUs, result.error))
        return result;
    double gain = 1.0;
    bool automationUsed = false;
    if (!clipGainAt(state, clip, timelineUs, gain, automationUsed, result.error))
        return result;
    const double sourceSeconds = static_cast<double>(sourceUs) / 1000000.0;
    const bool seekOk = seekReplayMusicPreview(static_cast<float>(sourceSeconds));
    setReplayMusicPreviewVolume(static_cast<float>(gain));
    const bool playing = isReplayMusicPreviewPlaying();
    const double duration = getReplayMusicPreviewDuration();
    if (!seekOk) {
        result.error = "audio-preview-seek-failed";
        emitAudio("audio_editor.transport.failed", projectId, {
            {"project_id", projectId}, {"clip_id", clipId},
            {"reason", result.error}, {"action", "seek"},
        });
        return result;
    }
    result.ok = true;
    result.fields = {
        {"ok", true},
        {"project_id", projectId},
        {"clip_id", clipId},
        {"asset_id", asset.value("asset_id", std::string())},
        {"timeline_us", timelineUs},
        {"source_us", sourceUs},
        {"source_seconds", sourceSeconds},
        {"gain", gain},
        {"automation_used", automationUsed},
        {"seek_ok", seekOk},
        {"playing", playing},
        {"duration_seconds", duration},
    };
    emitAudio("audio_editor.transport.seeked", projectId, result.fields);
    return result;
}

AudioTransportResult audioTransportStop()
{
    AudioTransportResult result;
    stopReplayMusicPreview();
    result.ok = true;
    result.fields = {
        {"ok", true},
        {"playing", isReplayMusicPreviewPlaying()},
        {"stopped", true},
    };
    emitAudio("audio_editor.transport.stopped", "audio-transport",
              result.fields);
    return result;
}

json audioTransportState()
{
    return json{
        {"playing", isReplayMusicPreviewPlaying()},
        {"duration_seconds", getReplayMusicPreviewDuration()},
    };
}

AudioSyncResult audioProjectSync(const std::string& projectId,
                                 const std::string& clipId,
                                 std::int64_t timelineUs,
                                 const std::string& fpsText,
                                 const std::string& branchId)
{
    AudioSyncResult result;
    json state, clip, asset;
    if (!resolveClipForTransport(projectId, clipId, branchId, state, clip, asset,
                                 result.error))
        return result;
    AudioClipSpec spec;
    spec.clipId = clipId;
    spec.assetId = clip.value("asset_id", std::string());
    spec.timelineStartUs = clip.value("timeline_start_us", std::int64_t(0));
    spec.timelineEndUs = clip.value("timeline_end_us", std::int64_t(0));
    spec.sourceStartUs = clip.value("source_start_us", std::int64_t(0));
    spec.sourceEndUs = clip.value("source_end_us", std::int64_t(0));
    Rational fps(24, 1);
    if (!parseRational(fpsText.empty() ? "24" : fpsText, fps) || fps.num <= 0) {
        result.error = "invalid-fps-rational";
        return result;
    }
    AudioVideoSync sync;
    if (!mapAudioVideoSync(timelineUs, fps, 48000, spec, sync, &result.error))
        return result;
    result.ok = true;
    result.fields = {
        {"ok", true},
        {"project_id", projectId},
        {"clip_id", clipId},
        {"asset_id", spec.assetId},
        {"timeline_us", timelineUs},
        {"timeline_time", sync.timelineSeconds.toString()},
        {"timeline_seconds", sync.timelineSeconds.toDouble()},
        {"fps", fps.toString()},
        {"audio_sample", sync.audioSample.toString()},
        {"audio_sample_index", sync.audioSampleIndex},
        {"video_frame", sync.videoFrame.toString()},
        {"video_frame_index", sync.videoFrameIndex},
        {"clip_start_frame", sync.clipStartFrame},
        {"clip_source_start_frame", sync.clipSourceStartFrame},
        {"source_sample_index", sync.sourceSampleIndex},
        {"sample_rate", 48000},
        {"sync_error", 0.0},
    };
    emitAudio("audio_editor.sync.verified", projectId, result.fields);
    return result;
}

} // namespace MimitaCreative
