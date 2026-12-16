// C08 shared audio core: pure WAV format metadata/PCM16 test decoding,
// waveform peaks, deterministic volume/fade/automation mixing, WAV PCM16
// encoding, rational BPM/beat/lyric annotations and A/V sample-frame sync.
// Runtime file decode/playback uses the existing miniaudio owner through
// creative-audio.cpp; this module has no audio device or playback thread.
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "creative/creative-property.h"
#include "creative/creative-time.h"

namespace MimitaCreative {

struct WavHeaderInfo {
    bool valid = false;
    std::string error;
    std::uint16_t formatTag = 0;
    std::uint16_t channels = 0;
    std::uint32_t sampleRate = 0;
    std::uint16_t bitsPerSample = 0;
    std::uint16_t blockAlign = 0;
    std::uint32_t byteRate = 0;
    std::uint32_t dataOffset = 0;
    std::uint32_t dataSize = 0;
    std::uint64_t frameCount = 0;
    std::uint64_t durationUs = 0;
};

WavHeaderInfo parseWavHeader(const std::uint8_t* bytes, std::size_t size);
bool readWavFileBytes(const std::string& path, std::vector<std::uint8_t>& outBytes,
                      std::string* error = nullptr);
bool decodeWavPcm16(const std::uint8_t* bytes, std::size_t size,
                    std::vector<std::int16_t>& outPcm,
                    WavHeaderInfo* outInfo = nullptr,
                    std::string* error = nullptr);
std::vector<float> pcm16ToFloatStereo(const std::vector<std::int16_t>& pcm,
                                      std::uint32_t sourceChannels);

struct WaveformData {
    bool ok = false;
    std::string error;
    std::uint32_t buckets = 0;
    std::uint64_t frames = 0;
    float peak = 0.0f;
    double rms = 0.0;
    std::string peaksHash;
    std::vector<float> peaks;
    std::vector<float> rmsBuckets;
};

WaveformData buildWaveform(const std::vector<float>& stereoPcm,
                           std::uint32_t sampleRate = 48000,
                           std::uint32_t requestedBuckets = 256);
nlohmann::json waveformToJson(const WaveformData& waveform,
                              bool includePeaks = false);

struct AudioClipSpec {
    std::string clipId;
    std::string assetId;
    std::int64_t timelineStartUs = 0;
    std::int64_t timelineEndUs = 0;
    std::int64_t sourceStartUs = 0;
    std::int64_t sourceEndUs = 0;
    double volume = 1.0;
    std::int64_t fadeInUs = 0;
    std::int64_t fadeOutUs = 0;
    bool hasVolumeAutomation = false;
    PropertyTrack volumeAutomation;
};

struct AudioMixStats {
    bool ok = false;
    std::string error;
    std::uint32_t sampleRate = 48000;
    std::uint32_t channels = 2;
    std::int64_t startUs = 0;
    std::int64_t endUs = 0;
    std::int64_t durationUs = 0;
    std::uint64_t outputFrames = 0;
    std::uint64_t clipCount = 0;
    std::uint64_t clippedSamples = 0;
    double peak = 0.0;
    double rms = 0.0;
    double automationMin = 1.0;
    double automationMax = 1.0;
    bool hasFade = false;
    bool hasAutomation = false;
    std::string mixHash;
    std::vector<float> samples;
};

bool mixAudioClips(const std::vector<AudioClipSpec>& clips,
                   const std::map<std::string, std::vector<float>>& decodedAssets,
                   std::int64_t startUs, std::int64_t endUs,
                   AudioMixStats& out, std::string* error = nullptr);

std::vector<std::int16_t> floatToPcm16(const std::vector<float>& samples);
std::string pcm16Sha256(const std::vector<std::int16_t>& pcm);
bool writeWavPcm16Bytes(const std::vector<std::int16_t>& pcm,
                        std::uint32_t sampleRate, std::uint16_t channels,
                        const std::string& path,
                        std::string* error = nullptr);

struct AudioVideoSync {
    bool ok = false;
    std::string error;
    Rational timelineSeconds;
    Rational audioSample;
    Rational videoFrame;
    std::int64_t audioSampleIndex = 0;
    std::int64_t videoFrameIndex = 0;
    std::int64_t clipStartFrame = 0;
    std::int64_t clipSourceStartFrame = 0;
    std::int64_t sourceSampleIndex = 0;
};

bool mapAudioVideoSync(std::int64_t timelineUs, const Rational& fps,
                       std::uint32_t sampleRate, const AudioClipSpec& clip,
                       AudioVideoSync& out, std::string* error = nullptr);

// BPM/beat/lyric reusable song annotations ----------------------------------

bool parseDecimalRational(const std::string& text, Rational& out);
bool parseBpmJson(const nlohmann::json& value, Rational& out,
                  std::string* error = nullptr);
bool validateBpm(const Rational& bpm, std::string* error = nullptr);
bool generateBeatMarkers(const Rational& bpm, std::int64_t offsetUs,
                         std::int64_t rangeEndUs, int beatsPerBar,
                         nlohmann::json& outBeats,
                         std::string* error = nullptr);
bool normalizeLyricMarkers(const nlohmann::json& lyrics,
                           nlohmann::json& outLyrics,
                           std::string* error = nullptr);
bool buildSongAnnotationJson(const std::string& annotationId,
                             const std::string& assetId,
                             const nlohmann::json& bpm,
                             std::int64_t offsetUs, int beatsPerBar,
                             std::int64_t rangeEndUs,
                             const nlohmann::json* explicitBeats,
                             const nlohmann::json& lyrics,
                             int version,
                             const nlohmann::json& reusedFrom,
                             nlohmann::json& outAnnotation,
                             std::string* error = nullptr);
std::string annotationContentHash(const nlohmann::json& annotation);
bool validateSongAnnotation(const nlohmann::json& annotation,
                            std::string* error = nullptr);

} // namespace MimitaCreative
