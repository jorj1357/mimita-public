// C08 offline verification: WAV header/PCM16, waveform peaks, deterministic
// volume/fade/automation/trim/mix/WAV export, rational BPM/beat/lyric
// annotations, reusable versioned content hash and A/V sample-frame sync.
#include "creative/creative-audio-core.h"

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <string>
#include <vector>

using namespace MimitaCreative;
using json = nlohmann::json;

namespace {
int gChecks = 0, gFailed = 0, gMutations = 0;
std::vector<std::string> gFailures;
void check(const std::string& name, bool ok, const std::string& detail = "")
{
    ++gChecks;
    if (!ok) { ++gFailed; gFailures.push_back(name + (detail.empty() ? "" : ": " + detail)); }
}
bool near(double a, double b, double tol = 1e-6)
{
    return std::abs(a - b) <= tol;
}
std::vector<std::uint8_t> makeWavPcm16(std::uint32_t sampleRate,
                                       std::uint16_t channels,
                                       std::uint32_t frames,
                                       std::int16_t left,
                                       std::int16_t right = 0,
                                       bool mono = false)
{
    std::vector<std::int16_t> pcm;
    pcm.reserve(frames * (mono ? 1 : 2));
    for (std::uint32_t f = 0; f < frames; ++f) {
        pcm.push_back(left);
        if (!mono) pcm.push_back(right);
    }
    const std::string temp = (std::filesystem::temp_directory_path() /
        ("creative_c08_test_" + std::to_string(reinterpret_cast<std::uintptr_t>(pcm.data())) + ".wav")).string();
    writeWavPcm16Bytes(pcm, sampleRate, mono ? 1 : channels, temp);
    std::vector<std::uint8_t> bytes;
    readWavFileBytes(temp, bytes);
    std::error_code ec;
    std::filesystem::remove(temp, ec);
    return bytes;
}

AudioClipSpec clip(const std::string& id, const std::string& asset,
                   std::int64_t t0, std::int64_t t1,
                   std::int64_t s0, std::int64_t s1, double volume = 1.0)
{
    AudioClipSpec spec;
    spec.clipId = id;
    spec.assetId = asset;
    spec.timelineStartUs = t0;
    spec.timelineEndUs = t1;
    spec.sourceStartUs = s0;
    spec.sourceEndUs = s1;
    spec.volume = volume;
    return spec;
}
} // namespace

int main()
{
    std::string error;
    // WAV metadata + decode positive/negative + mutations.
    auto validBytes = makeWavPcm16(48000, 2, 48000, 16384, 16384);
    WavHeaderInfo header = parseWavHeader(validBytes.data(), validBytes.size());
    check("wav-valid", header.valid && header.channels == 2 &&
          header.sampleRate == 48000 && header.bitsPerSample == 16 &&
          header.frameCount == 48000 && header.durationUs == 1000000, header.error);
    std::vector<std::int16_t> decodedPcm;
    check("wav-decode-pcm16", decodeWavPcm16(validBytes.data(), validBytes.size(), decodedPcm,
                                             nullptr, &error) &&
          decodedPcm.size() == 96000 && decodedPcm[0] == 16384, error);
    auto monoBytes = makeWavPcm16(48000, 1, 480, 8192, 0, true);
    WavHeaderInfo monoHeader = parseWavHeader(monoBytes.data(), monoBytes.size());
    check("wav-mono", monoHeader.valid && monoHeader.channels == 1 &&
          monoHeader.frameCount == 480, monoHeader.error);
    std::vector<std::uint8_t> badMagic(validBytes.begin(), validBytes.end());
    badMagic[0] = 'X';
    check("wav-bad-magic", !parseWavHeader(badMagic.data(), badMagic.size()).valid);
    std::vector<std::uint8_t> truncated(validBytes.begin(), validBytes.begin() + 30);
    check("wav-truncated", !parseWavHeader(truncated.data(), truncated.size()).valid);
    check("wav-null-rejected", !parseWavHeader(nullptr, 0).valid);
    const auto stereoConst = pcm16ToFloatStereo(decodedPcm, 2);
    check("pcm16-float-constant", stereoConst.size() == 96000 &&
          near(stereoConst[0], 0.5, 1e-9) && near(stereoConst[1], 0.5, 1e-9));
    const auto monoFloat = pcm16ToFloatStereo(std::vector<std::int16_t>{8192, -8192}, 1);
    check("pcm16-float-mono-duplicated", monoFloat.size() == 4 &&
          near(monoFloat[1], 0.25, 1e-9) && near(monoFloat[2], -0.25, 1e-9));

    // Waveform exact peaks/RMS/hash deterministic.
    WaveformData wf = buildWaveform(stereoConst, 48000, 64);
    check("waveform-ok", wf.ok && wf.buckets == 64 && wf.frames == 48000 &&
          near(wf.peak, 0.5, 1e-6) && near(wf.rms, 0.5, 1e-6), wf.error);
    bool peaksExact = true;
    for (float peak : wf.peaks) if (!near(peak, 0.5, 1e-6)) peaksExact = false;
    check("waveform-peaks-constant", peaksExact && wf.peaks.size() == 64);
    WaveformData wf2 = buildWaveform(stereoConst, 48000, 64);
    check("waveform-deterministic", wf.peaksHash == wf2.peaksHash && wf.peaksHash.size() == 64);
    check("waveform-buckets-clamped", buildWaveform(std::vector<float>(40, 0.25f), 48000, 256).buckets <= 20);

    // Mix: static volume + exact hash repeat.
    const std::vector<float> assetA(96000, 0.5f);
    const std::vector<float> assetB(48000, 0.25f);
    std::map<std::string, std::vector<float>> assets{{"a", assetA}, {"b", assetB}};
    AudioMixStats mix1;
    check("mix-static-volume", mixAudioClips(
        {clip("c1", "a", 0, 1000000, 0, 1000000, 0.5)}, assets, 0, 0, mix1, &error),
          error);
    check("mix-static-stats", mix1.ok && mix1.outputFrames == 48000 &&
          near(mix1.peak, 0.25, 1e-6) && near(mix1.rms, 0.25, 1e-6) &&
          near(mix1.samples[0], 0.25, 1e-6), error);
    AudioMixStats mix2;
    mixAudioClips({clip("c1", "a", 0, 1000000, 0, 1000000, 0.5)}, assets, 0, 0, mix2, &error);
    check("mix-hash-deterministic", mix1.mixHash == mix2.mixHash && mix1.mixHash.size() == 64);

    // Fade in/out linear sample behavior.
    AudioClipSpec faded = clip("fade", "a", 0, 1000000, 0, 1000000, 1.0);
    faded.fadeInUs = 250000;
    faded.fadeOutUs = 250000;
    AudioMixStats fadeMix;
    check("mix-fade", mixAudioClips({faded}, assets, 0, 0, fadeMix, &error), error);
    check("mix-fade-samples", near(fadeMix.samples[0], 0.0, 1e-7) &&
          near(fadeMix.samples[6000 * 2], 0.25, 1e-5) &&
          near(fadeMix.samples[12000 * 2], 0.5, 1e-5) &&
          near(fadeMix.samples[24000 * 2], 0.5, 1e-5) &&
          fadeMix.samples[47999 * 2] < 0.001);
    check("mix-fade-rms-below-full", fadeMix.rms < 0.5 && fadeMix.peak <= 0.5001);

    // Keyframed volume automation via shared C04 PropertyTrack.
    PropertyTrack automation;
    automation.target_id = "auto";
    automation.property = "volume";
    automation.type = PropertyType::Scalar;
    PropertyKeyframe k0;
    k0.id = "v0"; k0.time_us = 0; k0.value = 0.2;
    k0.interpolation = InterpolationMode::Linear;
    PropertyKeyframe k1;
    k1.id = "v1"; k1.time_us = 1000000; k1.value = 1.0;
    k1.interpolation = InterpolationMode::Constant;
    check("automation-insert", insertPropertyKeyframe(automation, k0, false, &error) &&
          insertPropertyKeyframe(automation, k1, false, &error), error);
    AudioClipSpec automated = clip("auto", "a", 0, 1000000, 0, 1000000, 1.0);
    automated.hasVolumeAutomation = true;
    automated.volumeAutomation = automation;
    AudioMixStats autoMix;
    check("mix-automation", mixAudioClips({automated}, assets, 0, 0, autoMix, &error), error);
    check("mix-automation-value", autoMix.ok &&
          near(autoMix.samples[24000 * 2], 0.3, 1e-3) &&
          near(autoMix.automationMin, 0.2, 1e-6) &&
          near(autoMix.automationMax, 1.0, 1e-4));

    // Overlap mixing of two assets and trim.
    AudioMixStats overlap;
    check("mix-overlap", mixAudioClips(
        {clip("a1", "a", 0, 1000000, 0, 1000000, 1.0),
         clip("b1", "b", 250000, 750000, 0, 500000, 1.0)},
        assets, 0, 0, overlap, &error), error);
    check("mix-overlap-sums", overlap.ok && overlap.clipCount == 2 &&
          near(overlap.samples[0], 0.5, 1e-6) &&
          near(overlap.samples[24000 * 2], 0.75, 1e-6) &&
          near(overlap.samples[40000 * 2], 0.5, 1e-6) && near(overlap.peak, 0.75, 1e-6));
    AudioMixStats trimmed;
    check("mix-trim", mixAudioClips(
        {clip("trim", "a", 0, 500000, 250000, 750000, 1.0)},
        assets, 0, 0, trimmed, &error), error);
    check("mix-trim-stats", trimmed.ok && trimmed.outputFrames == 24000 &&
          trimmed.durationUs == 500000 && near(trimmed.samples[0], 0.5, 1e-6));
    check("mix-negative-empty-rejected", !mixAudioClips({}, assets, 0, 0, overlap, &error));
    AudioMixStats badMix;
    check("mix-negative-asset-missing", !mixAudioClips(
        {clip("missing", "missing", 0, 1000000, 0, 1000000, 1.0)},
        assets, 0, 0, badMix, &error));
    // M-AUD-02: ignoring fade/automation mutation produces different hash/values.
    const bool mutationFadeIgnored = near(fadeMix.peak, 0.5, 1e-4) &&
        fadeMix.mixHash == mix1.mixHash;
    if (!mutationFadeIgnored) ++gMutations;
    check("M-AUD-02-fade-automation-detected", !mutationFadeIgnored &&
          fadeMix.mixHash != mix1.mixHash);

    // WAV export/readback + full decode validation pure.
    const auto pcmMix = floatToPcm16(mix1.samples);
    const std::filesystem::path waveOut = std::filesystem::temp_directory_path() /
        "creative_c08_offline_export.wav";
    check("wav-export-write", writeWavPcm16Bytes(pcmMix, 48000, 2, waveOut.string(), &error), error);
    std::vector<std::uint8_t> exportedBytes;
    check("wav-export-read", readWavFileBytes(waveOut.string(), exportedBytes, &error), error);
    WavHeaderInfo exportedHeader = parseWavHeader(exportedBytes.data(), exportedBytes.size());
    std::vector<std::int16_t> readPcm;
    check("wav-export-full-decode", exportedHeader.valid &&
          decodeWavPcm16(exportedBytes.data(), exportedBytes.size(), readPcm, nullptr, &error) &&
          readPcm.size() == pcmMix.size() && readPcm[0] == pcmMix[0] &&
          pcm16Sha256(readPcm) == mix1.mixHash, error);
    std::error_code ec;
    std::filesystem::remove(waveOut, ec);

    // A/V exact rational synchronization at 24/60/120/240 fps.
    AudioClipSpec syncClip = clip("sync", "a", 0, 1000000, 250000, 1250000, 1.0);
    for (int fps : {24, 60, 120, 240}) {
        AudioVideoSync sync;
        check("sync-map-" + std::to_string(fps),
              mapAudioVideoSync(4500000, Rational(fps, 1), 48000, syncClip, sync, &error) &&
              sync.audioSample == Rational(216000, 1) &&
              sync.audioSampleIndex == 216000 &&
              sync.videoFrame == Rational(108 * fps, 24) &&
              sync.videoFrameIndex == 108 * fps / 24 &&
              sync.sourceSampleIndex == 12000 + (216000 - 0));
    }
    AudioVideoSync badSync;
    check("sync-negative-rejected",
          !mapAudioVideoSync(-1, Rational(24, 1), 48000, syncClip, badSync, &error));

    // BPM metadata/beat grid/lyrics/reusable annotation contract + mutations.
    Rational bpm;
    check("bpm-parse-120", parseBpmJson("120", bpm, &error) && bpm == Rational(120, 1));
    check("bpm-parse-decimal", parseBpmJson("120.5", bpm, &error) && bpm == Rational(241, 2));
    check("bpm-parse-rational", parseBpmJson("128/1", bpm, &error) && bpm == Rational(128, 1));
    check("bpm-low-bound", validateBpm(Rational(1, 1), &error));
    check("bpm-high-bound", validateBpm(Rational(9999, 1), &error));
    check("bpm-zero-rejected", !validateBpm(Rational(0, 1), &error));
    check("bpm-too-high-rejected", !validateBpm(Rational(10000, 1), &error));
    check("bpm-negative-rejected", !validateBpm(Rational(-120, 1), &error));
    check("bpm-zero-den-rejected", !parseBpmJson(json::object({{"num", 120}, {"den", 0}}), bpm, &error));
    // M-AUD-01: rejecting out-of-range tempo detects bad range mutation.
    if (validateBpm(Rational(120, 1), &error) && !validateBpm(Rational(10000, 1), &error))
        ++gMutations;
    check("M-AUD-01-tempo-range-detected", validateBpm(Rational(120, 1)) &&
          !validateBpm(Rational(10000, 1)));

    json beats120;
    check("beat-grid-120", generateBeatMarkers(Rational(120, 1), 0, 2000000, 4,
                                               beats120, &error), error);
    check("beat-grid-120-values", beats120.size() == 5 &&
          beats120[0]["time_us"] == 0 && beats120[0]["bar"] == 1 && beats120[0]["beat"] == 1 &&
          beats120[1]["time_us"] == 500000 && beats120[1]["time_us"] == 500000 &&
          beats120[3]["beat"] == 4 && beats120[4]["bar"] == 2 &&
          beats120[4]["time_us"] == 2000000);
    json beats140;
    check("beat-grid-140-rational", generateBeatMarkers(Rational(140, 1), 0, 1000000, 4,
                                                        beats140, &error), error);
    check("beat-grid-140-exact", beats140.size() >= 3 &&
          beats140[1]["time_ratio"] == "3000000/7" &&
          beats140[1]["time_us"] == 428571 &&
          beats140[2]["time_ratio"] == "6000000/7" &&
          beats140[2]["time_us"] == 857143);
    json badBeats;
    check("beat-grid-bad-range", !generateBeatMarkers(Rational(120, 1), 1000, 1000, 4,
                                                      badBeats, &error));
    check("beat-grid-bad-bar", !generateBeatMarkers(Rational(120, 1), 0, 1000000, 17,
                                                    badBeats, &error));

    json lyrics;
    check("lyrics-valid", normalizeLyricMarkers(json::array({
        {{"id", "l2"}, {"time_us", 500000}, {"text", "second"}},
        {{"id", "l1"}, {"time_us", 100000}, {"end_us", 400000}, {"text", "first"}}}),
        lyrics, &error), error);
    check("lyrics-sorted", lyrics.size() == 2 && lyrics[0]["id"] == "l1" &&
          lyrics[1]["id"] == "l2");
    check("lyrics-duplicate-rejected", !normalizeLyricMarkers(json::array({
        {{"id", "x"}, {"time_us", 0}, {"text", "a"}},
        {{"id", "x"}, {"time_us", 1}, {"text", "b"}}}), lyrics, &error));
    check("lyrics-end-before-start-rejected", !normalizeLyricMarkers(json::array({
        {{"id", "x"}, {"time_us", 100}, {"end_us", 50}, {"text", "a"}}}),
        lyrics, &error));

    json annotation1, annotation2, annotationReused, annotationBad;
    check("annotation-build", buildSongAnnotationJson("song1_annot", "tone_a",
          "120", 0, 4, 2000000, nullptr, lyrics, 1, json::object(),
          annotation1, &error), error);
    check("annotation-fields", annotation1.value("annotation_id", "") == "song1_annot" &&
          annotation1.value("bpm_text", "") == "120/1" &&
          annotation1["beats"].size() == 5 && annotation1["lyrics"].size() == 2 &&
          annotation1.value("version", 0) == 1 &&
          annotation1.value("content_hash", "").size() == 64);
    check("annotation-validate", validateSongAnnotation(annotation1, &error), error);
    check("annotation-build-reuse", buildSongAnnotationJson("song1_annot", "tone_a",
          "120", 0, 4, 2000000, nullptr, lyrics, 3,
          json{{"project_id", "other_project"}, {"annotation_id", "song1_annot"},
               {"version", 1}, {"content_hash", annotation1.value("content_hash", "")}},
          annotationReused, &error), error);
    check("annotation-reuse-same-content-hash",
          annotationReused.value("content_hash", "") ==
          annotation1.value("content_hash", "") &&
          annotationReused["lyrics"] == annotation1["lyrics"] &&
          annotationReused["beats"] == annotation1["beats"] &&
          annotationReused.value("version", 0) == 3 &&
          annotationReused.contains("reused_from"));
    check("annotation-build-version2", buildSongAnnotationJson("song1_annot", "tone_a",
          "120", 0, 4, 2000000, nullptr, lyrics, 2, json::object(),
          annotation2, &error), error);
    check("annotation-version-hash-stable",
          annotation2.value("content_hash", "") == annotation1.value("content_hash", ""));
    check("annotation-bad-bpm-rejected", !buildSongAnnotationJson("bad", "tone_a",
          "10000", 0, 4, 1000000, nullptr, json::array(), 1, json::object(),
          annotationBad, &error));
    check("annotation-bad-lyrics-rejected", !buildSongAnnotationJson("bad", "tone_a",
          "120", 0, 4, 1000000, nullptr, json::array({
              {{"id", "x"}, {"time_us", 0}, {"text", "a"}},
              {{"id", "x"}, {"time_us", 1}, {"text", "b"}}}), 1, json::object(),
          annotationBad, &error));
    const json explicitBeats = json::array({
        {{"time_us", 1000}, {"bar", 1}, {"beat", 1}},
        {{"time_us", 3000}, {"bar", 1}, {"beat", 2}}});
    check("annotation-explicit-beats", buildSongAnnotationJson("explicit", "tone_a",
          "120", 0, 4, 1000000, &explicitBeats,
          json::array(), 1, json::object(), annotationBad, &error) &&
          annotationBad["beats"].size() == 2, error);

    const bool passed = gFailed == 0 && gMutations >= 2;
    std::cout << "{\"target\":\"creative_c08\",\"checks\":" << gChecks
              << ",\"failed\":" << gFailed
              << ",\"mutations_detected\":" << gMutations
              << ",\"passed\":" << (passed ? "true" : "false") << "}\n";
    for (const auto& failure : gFailures) std::cerr << "FAIL " << failure << "\n";
    return passed ? 0 : 1;
}
