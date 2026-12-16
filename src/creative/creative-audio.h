// C08 runtime audio integration: WAV import/decode via existing miniaudio
// owner (decodeAudioToPCM/playReplayMusicPreview), waveform/mix/export events
// and C01/C04 state access. Pure deterministic math lives in
// creative-audio-core.
#pragma once

#include <cstdint>
#include <string>

#include <nlohmann/json.hpp>

namespace MimitaCreative {

struct AudioImportResult {
    bool ok = false;
    std::string error;
    nlohmann::json metadata;
};

AudioImportResult importAudioFile(const std::string& path,
                                  const std::string& assetId);

struct AudioWaveformResult {
    bool ok = false;
    std::string error;
    nlohmann::json waveform;
    std::uint64_t generation_ms = 0;
};

AudioWaveformResult generateWaveformForAsset(const std::string& projectId,
                                             const std::string& assetId,
                                             std::uint32_t buckets = 256,
                                             const std::string& branchId = "main");

struct AudioMixRuntimeResult {
    bool ok = false;
    std::string error;
    nlohmann::json stats;
    std::uint64_t generation_ms = 0;
};

AudioMixRuntimeResult mixProjectAudio(const std::string& projectId,
                                      const std::string& timelineId = "",
                                      std::int64_t startUs = 0,
                                      std::int64_t endUs = 0,
                                      const std::string& branchId = "main");

struct AudioExportResult {
    bool ok = false;
    std::string error;
    std::string path;
    std::string sha256;
    std::string mix_hash;
    std::uint64_t frames = 0;
    std::uint64_t bytes = 0;
    std::uint32_t sample_rate = 48000;
    std::uint32_t channels = 2;
    std::int64_t duration_us = 0;
    std::int64_t duration_ms = 0;
    std::uint64_t clipped_samples = 0;
    double peak = 0.0;
    double rms = 0.0;
    std::uint64_t clip_count = 0;
    bool full_decode = false;
    std::uint64_t elapsed_ms = 0;
};

AudioExportResult exportAudioFromState(const nlohmann::json& state,
                                       const std::string& projectId,
                                       const std::string& timelineId,
                                       const std::string& wavPath,
                                       std::int64_t startUs = 0,
                                       std::int64_t endUs = 0);

struct AudioTransportResult {
    bool ok = false;
    std::string error;
    nlohmann::json fields;
};

AudioTransportResult audioTransportPlay(const std::string& projectId,
                                        const std::string& clipId,
                                        std::int64_t timelineUs,
                                        const std::string& branchId = "main");
AudioTransportResult audioTransportSeek(const std::string& projectId,
                                        const std::string& clipId,
                                        std::int64_t timelineUs,
                                        const std::string& branchId = "main");
AudioTransportResult audioTransportStop();
nlohmann::json audioTransportState();

struct AudioSyncResult {
    bool ok = false;
    std::string error;
    nlohmann::json fields;
};

AudioSyncResult audioProjectSync(const std::string& projectId,
                                 const std::string& clipId,
                                 std::int64_t timelineUs,
                                 const std::string& fpsText = "24",
                                 const std::string& branchId = "main");

// C09-friendly alias: deterministic 48 kHz stereo PCM16 WAV mixdown with
// full-decode validation; returns frames/duration/sha256/clipped_samples.
AudioExportResult mixPlaybackToWav(const std::string& projectId,
                                   const std::string& timelineId,
                                   const std::string& outWavPath,
                                   std::int64_t startUs = 0,
                                   std::int64_t endUs = 0,
                                   const std::string& branchId = "main");

AudioExportResult exportProjectAudio(const std::string& projectId,
                                     const std::string& timelineId,
                                     const std::string& wavPath,
                                     std::int64_t startUs = 0,
                                     std::int64_t endUs = 0,
                                     const std::string& branchId = "main");

} // namespace MimitaCreative
