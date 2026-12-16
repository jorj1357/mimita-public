// C08 shared audio core implementation (pure, deterministic, no device I/O).
#include "creative/creative-audio-core.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <set>
#include <stdexcept>

#include "worldproject/world-project-sha256.h"

namespace MimitaCreative {

namespace {

using json = nlohmann::json;

std::uint16_t readU16(const std::uint8_t* p)
{
    return static_cast<std::uint16_t>(p[0] | (static_cast<std::uint16_t>(p[1]) << 8));
}

std::uint32_t readU32(const std::uint8_t* p)
{
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) |
           (static_cast<std::uint32_t>(p[3]) << 24);
}

void writeU16(std::vector<std::uint8_t>& out, std::uint16_t value)
{
    out.push_back(static_cast<std::uint8_t>(value & 0xff));
    out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xff));
}

void writeU32(std::vector<std::uint8_t>& out, std::uint32_t value)
{
    out.push_back(static_cast<std::uint8_t>(value & 0xff));
    out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xff));
    out.push_back(static_cast<std::uint8_t>((value >> 16) & 0xff));
    out.push_back(static_cast<std::uint8_t>((value >> 24) & 0xff));
}

std::int64_t frameAtUs(std::int64_t us, std::uint32_t sampleRate, bool ceilMode)
{
    const Rational samples = Rational(us, 1000000) * Rational(sampleRate, 1);
    return ceilMode ? ceilInt(samples) : floorInt(samples);
}

void setErr(std::string* error, const std::string& message)
{
    if (error) *error = message;
}

std::string hashInt16(const std::vector<std::int16_t>& pcm)
{
    if (pcm.empty()) return MimitaWorldProject::sha256Hex("", 0);
    return MimitaWorldProject::sha256Hex(pcm.data(), pcm.size() * sizeof(std::int16_t));
}

std::string hashFloatJson(const std::vector<float>& values, int decimals)
{
    json array = json::array();
    const double scale = std::pow(10.0, decimals);
    for (float value : values) {
        const double rounded = std::round(static_cast<double>(value) * scale) / scale;
        if (rounded == 0.0) array.push_back(0.0);
        else array.push_back(rounded);
    }
    return MimitaWorldProject::sha256Hex(array.dump());
}

} // namespace

WavHeaderInfo parseWavHeader(const std::uint8_t* bytes, std::size_t size)
{
    WavHeaderInfo info;
    if (!bytes || size < 12) {
        info.error = "wav-too-small";
        return info;
    }
    if (std::memcmp(bytes, "RIFF", 4) != 0 || std::memcmp(bytes + 8, "WAVE", 4) != 0) {
        info.error = "wav-missing-riff-wave";
        return info;
    }
    const std::uint32_t riffSize = readU32(bytes + 4);
    if (riffSize < 4 || static_cast<std::uint64_t>(riffSize) + 8 > size) {
        info.error = "wav-riff-size-invalid";
        return info;
    }
    std::size_t offset = 12;
    bool haveFmt = false;
    bool haveData = false;
    std::uint32_t dataSize = 0;
    while (offset + 8 <= size) {
        const std::uint8_t* chunk = bytes + offset;
        const std::uint32_t chunkSize = readU32(chunk + 4);
        const std::size_t payload = offset + 8;
        if (payload + chunkSize > size) {
            // Allow a final data chunk whose declared size exceeds the bytes
            // only if it is clearly truncated; reject as corrupt.
            info.error = "wav-chunk-truncated";
            return info;
        }
        if (std::memcmp(chunk, "fmt ", 4) == 0) {
            if (chunkSize < 16) {
                info.error = "wav-fmt-too-small";
                return info;
            }
            info.formatTag = readU16(bytes + payload);
            info.channels = readU16(bytes + payload + 2);
            info.sampleRate = readU32(bytes + payload + 4);
            info.byteRate = readU32(bytes + payload + 8);
            info.blockAlign = readU16(bytes + payload + 12);
            info.bitsPerSample = readU16(bytes + payload + 14);
            haveFmt = true;
        } else if (std::memcmp(chunk, "data", 4) == 0) {
            info.dataOffset = static_cast<std::uint32_t>(payload);
            info.dataSize = chunkSize;
            dataSize = chunkSize;
            haveData = true;
        }
        offset = payload + chunkSize + (chunkSize & 1u);
    }
    if (!haveFmt || !haveData) {
        info.error = !haveFmt ? "wav-missing-fmt" : "wav-missing-data";
        return info;
    }
    if (info.channels == 0 || info.channels > 8) {
        info.error = "wav-invalid-channels";
        return info;
    }
    if (info.sampleRate < 8000 || info.sampleRate > 384000) {
        info.error = "wav-invalid-sample-rate";
        return info;
    }
    const bool pcm = info.formatTag == 1 && (info.bitsPerSample == 8 ||
        info.bitsPerSample == 16 || info.bitsPerSample == 24 ||
        info.bitsPerSample == 32);
    const bool floatPcm = info.formatTag == 3 && info.bitsPerSample == 32;
    if (!pcm && !floatPcm) {
        info.error = "wav-unsupported-format";
        return info;
    }
    const std::uint16_t expectedAlign =
        static_cast<std::uint16_t>(info.channels * (info.bitsPerSample / 8));
    if (info.blockAlign != expectedAlign || info.blockAlign == 0) {
        info.error = "wav-invalid-block-align";
        return info;
    }
    if (dataSize % info.blockAlign != 0) {
        info.error = "wav-partial-frame";
        return info;
    }
    info.frameCount = dataSize / info.blockAlign;
    if (info.frameCount == 0) {
        info.error = "wav-empty-data";
        return info;
    }
    info.durationUs = roundNearestInt(
        Rational(static_cast<std::int64_t>(info.frameCount) * 1000000,
                 static_cast<std::int64_t>(info.sampleRate)));
    info.valid = true;
    return info;
}

bool readWavFileBytes(const std::string& path, std::vector<std::uint8_t>& outBytes,
                      std::string* error)
{
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec) || ec) {
        setErr(error, "audio-file-not-found: " + path);
        return false;
    }
    const std::uintmax_t size = std::filesystem::file_size(path, ec);
    if (ec || size == 0) {
        setErr(error, "audio-file-empty");
        return false;
    }
    constexpr std::uintmax_t kMaxBytes = 256ull * 1024ull * 1024ull;
    if (size > kMaxBytes) {
        setErr(error, "audio-file-too-large");
        return false;
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        setErr(error, "audio-file-open-failed");
        return false;
    }
    outBytes.resize(static_cast<std::size_t>(size));
    in.read(reinterpret_cast<char*>(outBytes.data()), static_cast<std::streamsize>(size));
    if (!in) {
        setErr(error, "audio-file-read-failed");
        return false;
    }
    return true;
}

bool decodeWavPcm16(const std::uint8_t* bytes, std::size_t size,
                    std::vector<std::int16_t>& outPcm,
                    WavHeaderInfo* outInfo, std::string* error)
{
    const WavHeaderInfo info = parseWavHeader(bytes, size);
    if (outInfo) *outInfo = info;
    if (!info.valid) {
        setErr(error, info.error);
        return false;
    }
    if (info.formatTag != 1 || info.bitsPerSample != 16) {
        setErr(error, "wav-decode-requires-pcm16");
        return false;
    }
    const std::size_t sampleCount = info.dataSize / sizeof(std::int16_t);
    outPcm.resize(sampleCount);
    std::memcpy(outPcm.data(), bytes + info.dataOffset, info.dataSize);
    return true;
}

std::vector<float> pcm16ToFloatStereo(const std::vector<std::int16_t>& pcm,
                                      std::uint32_t sourceChannels)
{
    std::vector<float> out;
    if (pcm.empty() || sourceChannels == 0) return out;
    if (sourceChannels == 1) {
        out.reserve(pcm.size() * 2);
        for (std::int16_t sample : pcm) {
            const float value = static_cast<float>(sample) / 32768.0f;
            out.push_back(value);
            out.push_back(value);
        }
        return out;
    }
    if (sourceChannels == 2) {
        out.resize(pcm.size());
        for (std::size_t i = 0; i < pcm.size(); ++i)
            out[i] = static_cast<float>(pcm[i]) / 32768.0f;
        return out;
    }
    const std::size_t frames = pcm.size() / sourceChannels;
    out.reserve(frames * 2);
    for (std::size_t f = 0; f < frames; ++f) {
        const float left = static_cast<float>(pcm[f * sourceChannels]) / 32768.0f;
        const float right = static_cast<float>(
            pcm[f * sourceChannels + 1]) / 32768.0f;
        out.push_back(left);
        out.push_back(right);
    }
    return out;
}

WaveformData buildWaveform(const std::vector<float>& stereoPcm,
                           std::uint32_t sampleRate,
                           std::uint32_t requestedBuckets)
{
    WaveformData out;
    if (sampleRate == 0 || stereoPcm.empty() || stereoPcm.size() % 2 != 0) {
        out.error = "waveform-invalid-pcm";
        return out;
    }
    const std::uint64_t frames = stereoPcm.size() / 2;
    const std::uint32_t buckets = static_cast<std::uint32_t>(
        std::max<std::uint64_t>(1, std::min<std::uint64_t>(
            requestedBuckets == 0 ? 256 : requestedBuckets, frames)));
    out.buckets = buckets;
    out.frames = frames;
    out.peaks.assign(buckets, 0.0f);
    out.rmsBuckets.assign(buckets, 0.0f);
    double energyTotal = 0.0;
    std::vector<std::uint64_t> counts(buckets, 0);
    for (std::uint64_t f = 0; f < frames; ++f) {
        const float left = stereoPcm[f * 2];
        const float right = stereoPcm[f * 2 + 1];
        const std::uint64_t bucket = std::min<std::uint64_t>(
            buckets - 1, (f * buckets) / frames);
        const float framePeak = std::max(std::abs(left), std::abs(right));
        const double frameEnergy =
            (static_cast<double>(left) * left + static_cast<double>(right) * right) * 0.5;
        out.peaks[bucket] = std::max(out.peaks[bucket], framePeak);
        out.rmsBuckets[bucket] += static_cast<float>(frameEnergy);
        counts[bucket]++;
        energyTotal += frameEnergy;
        out.peak = std::max(out.peak, framePeak);
    }
    for (std::uint32_t i = 0; i < buckets; ++i) {
        out.rmsBuckets[i] = counts[i] == 0
            ? 0.0f : std::sqrt(out.rmsBuckets[i] / static_cast<float>(counts[i]));
    }
    out.rms = std::sqrt(energyTotal / static_cast<double>(frames));
    out.peaksHash = hashFloatJson(out.peaks, 6);
    out.ok = true;
    return out;
}

json waveformToJson(const WaveformData& waveform, bool includePeaks)
{
    json out = {
        {"ok", waveform.ok},
        {"buckets", waveform.buckets},
        {"frames", waveform.frames},
        {"peak", waveform.peak},
        {"rms", waveform.rms},
        {"peaks_hash", waveform.peaksHash},
    };
    if (includePeaks) {
        json peaks = json::array();
        for (float value : waveform.peaks) peaks.push_back(value);
        out["peaks"] = peaks;
    }
    if (!waveform.error.empty()) out["error"] = waveform.error;
    return out;
}

bool mixAudioClips(const std::vector<AudioClipSpec>& clips,
                   const std::map<std::string, std::vector<float>>& decodedAssets,
                   std::int64_t startUs, std::int64_t endUs,
                   AudioMixStats& out, std::string* error)
{
    out = AudioMixStats{};
    if (startUs < 0) {
        setErr(error, "mix-start-negative");
        return false;
    }
    if (clips.empty()) {
        setErr(error, "mix-no-clips");
        return false;
    }
    std::int64_t maxEndUs = 0;
    for (const auto& clip : clips) {
        if (clip.sourceEndUs <= clip.sourceStartUs || clip.sourceStartUs < 0) {
            setErr(error, "mix-clip-invalid-source-range:" + clip.clipId);
            return false;
        }
        if (clip.timelineStartUs < 0) {
            setErr(error, "mix-clip-negative-timeline-start:" + clip.clipId);
            return false;
        }
        const std::int64_t durationUs = clip.sourceEndUs - clip.sourceStartUs;
        const std::int64_t timelineEnd = clip.timelineEndUs > 0
            ? clip.timelineEndUs : clip.timelineStartUs + durationUs;
        if (timelineEnd <= clip.timelineStartUs) {
            setErr(error, "mix-clip-invalid-timeline-range:" + clip.clipId);
            return false;
        }
        maxEndUs = std::max(maxEndUs, timelineEnd);
        if (!decodedAssets.count(clip.assetId)) {
            setErr(error, "mix-missing-decoded-asset:" + clip.assetId);
            return false;
        }
        const auto& pcm = decodedAssets.at(clip.assetId);
        if (pcm.empty() || pcm.size() % 2 != 0) {
            setErr(error, "mix-invalid-decoded-asset:" + clip.assetId);
            return false;
        }
        if (clip.volume < 0.0 || !std::isfinite(clip.volume)) {
            setErr(error, "mix-invalid-volume:" + clip.clipId);
            return false;
        }
        if (clip.fadeInUs < 0 || clip.fadeOutUs < 0) {
            setErr(error, "mix-invalid-fade:" + clip.clipId);
            return false;
        }
        if (clip.hasVolumeAutomation && !clip.volumeAutomation.keyframes.empty()) {
            std::string trackError;
            if (!clip.volumeAutomation.validate(&trackError)) {
                setErr(error, "mix-invalid-volume-automation:" + trackError);
                return false;
            }
            if (clip.volumeAutomation.type != PropertyType::Scalar) {
                setErr(error, "mix-volume-automation-must-be-scalar");
                return false;
            }
        }
    }
    if (endUs <= startUs) endUs = maxEndUs;
    if (endUs <= startUs) {
        setErr(error, "mix-empty-timeline-range");
        return false;
    }
    const std::int64_t outputFrames = ceilInt(
        Rational((endUs - startUs), 1000000) * Rational(48000, 1));
    if (outputFrames <= 0 || outputFrames > 48000ll * 60ll * 30ll) {
        setErr(error, "mix-output-range-invalid-or-too-long");
        return false;
    }
    out.startUs = startUs;
    out.endUs = endUs;
    out.durationUs = endUs - startUs;
    out.outputFrames = static_cast<std::uint64_t>(outputFrames);
    out.samples.assign(static_cast<std::size_t>(outputFrames) * 2, 0.0f);
    out.clipCount = clips.size();
    const std::int64_t mixStartFrame = frameAtUs(startUs, 48000, false);
    out.automationMin = std::numeric_limits<double>::infinity();
    out.automationMax = -std::numeric_limits<double>::infinity();
    bool anyAutomation = false;
    for (const auto& clip : clips) {
        const auto& asset = decodedAssets.at(clip.assetId);
        const std::int64_t assetFrames = static_cast<std::int64_t>(asset.size() / 2);
        const std::int64_t clipStartFrame = frameAtUs(clip.timelineStartUs, 48000, false);
        const std::int64_t sourceStartFrame = frameAtUs(clip.sourceStartUs, 48000, false);
        const std::int64_t durationUs = clip.sourceEndUs - clip.sourceStartUs;
        const std::int64_t clipFrames = std::max<std::int64_t>(
            1, roundNearestInt(Rational(durationUs, 1000000) * Rational(48000, 1)));
        const std::int64_t fadeInFrames = roundNearestInt(
            Rational(clip.fadeInUs, 1000000) * Rational(48000, 1));
        const std::int64_t fadeOutFrames = roundNearestInt(
            Rational(clip.fadeOutUs, 1000000) * Rational(48000, 1));
        if (clip.fadeInUs > 0 || clip.fadeOutUs > 0) out.hasFade = true;
        const bool automation = clip.hasVolumeAutomation &&
            !clip.volumeAutomation.keyframes.empty();
        for (std::int64_t f = 0; f < outputFrames; ++f) {
            const std::int64_t mixFrame = mixStartFrame + f;
            if (mixFrame < clipStartFrame ||
                mixFrame >= clipStartFrame + clipFrames)
                continue;
            const std::int64_t local = mixFrame - clipStartFrame;
            const std::int64_t srcFrame = sourceStartFrame + local;
            if (srcFrame < 0 || srcFrame >= assetFrames) continue;
            double gain = clip.volume;
            if (fadeInFrames > 0)
                gain *= std::min(1.0, static_cast<double>(local) /
                                      static_cast<double>(fadeInFrames));
            if (fadeOutFrames > 0)
                gain *= std::min(1.0, static_cast<double>(clipFrames - local) /
                                      static_cast<double>(fadeOutFrames));
            if (automation) {
                const std::int64_t timelineUs = floorInt(
                    Rational(mixFrame * 1000000, 48000));
                json value;
                std::string evalError;
                if (!evaluatePropertyTrack(clip.volumeAutomation, timelineUs,
                                           value, nullptr, &evalError)) {
                    setErr(error, "mix-automation-eval-failed:" + evalError);
                    return false;
                }
                if (!value.is_number()) {
                    setErr(error, "mix-automation-value-not-numeric");
                    return false;
                }
                const double autoGain = std::max(0.0, value.get<double>());
                anyAutomation = true;
                out.hasAutomation = true;
                out.automationMin = std::min(out.automationMin, autoGain);
                out.automationMax = std::max(out.automationMax, autoGain);
                gain *= autoGain;
            }
            const float left = asset[static_cast<std::size_t>(srcFrame) * 2];
            const float right = asset[static_cast<std::size_t>(srcFrame) * 2 + 1];
            out.samples[static_cast<std::size_t>(f) * 2] +=
                static_cast<float>(left * gain);
            out.samples[static_cast<std::size_t>(f) * 2 + 1] +=
                static_cast<float>(right * gain);
        }
    }
    if (!anyAutomation) {
        out.automationMin = 1.0;
        out.automationMax = 1.0;
    }
    double sumSquares = 0.0;
    for (std::size_t i = 0; i < out.samples.size(); ++i) {
        const double value = static_cast<double>(out.samples[i]);
        out.peak = std::max(out.peak, std::abs(value));
        if (std::abs(value) > 1.0) ++out.clippedSamples;
        sumSquares += value * value;
    }
    out.rms = out.samples.empty()
        ? 0.0 : std::sqrt(sumSquares / static_cast<double>(out.samples.size()));
    out.mixHash = pcm16Sha256(floatToPcm16(out.samples));
    out.ok = true;
    return true;
}

std::vector<std::int16_t> floatToPcm16(const std::vector<float>& samples)
{
    std::vector<std::int16_t> out;
    out.reserve(samples.size());
    for (float sample : samples) {
        const double clamped = std::clamp(static_cast<double>(sample), -1.0, 1.0);
        const long value = std::lround(clamped * 32767.0);
        out.push_back(static_cast<std::int16_t>(std::clamp<long>(value, -32768, 32767)));
    }
    return out;
}

std::string pcm16Sha256(const std::vector<std::int16_t>& pcm)
{
    return hashInt16(pcm);
}

bool writeWavPcm16Bytes(const std::vector<std::int16_t>& pcm,
                        std::uint32_t sampleRate, std::uint16_t channels,
                        const std::string& path, std::string* error)
{
    if (sampleRate == 0 || channels == 0 || pcm.size() % channels != 0) {
        setErr(error, "wav-write-invalid-params");
        return false;
    }
    const std::uint64_t dataBytes64 = pcm.size() * sizeof(std::int16_t);
    if (dataBytes64 > std::numeric_limits<std::uint32_t>::max() - 64) {
        setErr(error, "wav-write-too-large");
        return false;
    }
    const std::uint32_t dataBytes = static_cast<std::uint32_t>(dataBytes64);
    std::vector<std::uint8_t> bytes;
    bytes.reserve(44 + dataBytes);
    bytes.insert(bytes.end(), {'R', 'I', 'F', 'F'});
    writeU32(bytes, 36 + dataBytes);
    bytes.insert(bytes.end(), {'W', 'A', 'V', 'E'});
    bytes.insert(bytes.end(), {'f', 'm', 't', ' '});
    writeU32(bytes, 16);
    writeU16(bytes, 1);
    writeU16(bytes, channels);
    writeU32(bytes, sampleRate);
    writeU32(bytes, sampleRate * channels * 2);
    writeU16(bytes, static_cast<std::uint16_t>(channels * 2));
    writeU16(bytes, 16);
    bytes.insert(bytes.end(), {'d', 'a', 't', 'a'});
    writeU32(bytes, dataBytes);
    const std::size_t header = bytes.size();
    bytes.resize(header + dataBytes);
    if (!pcm.empty())
        std::memcpy(bytes.data() + header, pcm.data(), dataBytes);
    std::error_code ec;
    const std::filesystem::path target(path);
    if (!target.parent_path().empty())
        std::filesystem::create_directories(target.parent_path(), ec);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        setErr(error, "wav-write-open-failed");
        return false;
    }
    out.write(reinterpret_cast<const char*>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
    if (!out) {
        setErr(error, "wav-write-failed");
        return false;
    }
    return true;
}

bool mapAudioVideoSync(std::int64_t timelineUs, const Rational& fps,
                       std::uint32_t sampleRate, const AudioClipSpec& clip,
                       AudioVideoSync& out, std::string* error)
{
    out = AudioVideoSync{};
    if (timelineUs < 0 || sampleRate == 0 || fps.num <= 0) {
        setErr(error, "sync-invalid-input");
        return false;
    }
    const Rational timelineSeconds(timelineUs, 1000000);
    const Rational audioSample = timelineSeconds * Rational(sampleRate, 1);
    const Rational videoFrame = timelineSeconds * fps;
    const std::int64_t audioIndex = floorInt(audioSample);
    const std::int64_t clipStartFrame = frameAtUs(clip.timelineStartUs, sampleRate, false);
    const std::int64_t sourceStartFrame = frameAtUs(clip.sourceStartUs, sampleRate, false);
    out.timelineSeconds = timelineSeconds;
    out.audioSample = audioSample;
    out.videoFrame = videoFrame;
    out.audioSampleIndex = audioIndex;
    out.videoFrameIndex = floorInt(videoFrame);
    out.clipStartFrame = clipStartFrame;
    out.clipSourceStartFrame = sourceStartFrame;
    out.sourceSampleIndex = sourceStartFrame + (audioIndex - clipStartFrame);
    out.ok = true;
    return true;
}

bool parseDecimalRational(const std::string& text, Rational& out)
{
    if (text.empty()) return false;
    try {
        std::string value = text;
        bool negative = false;
        if (value.front() == '+' || value.front() == '-') {
            negative = value.front() == '-';
            value.erase(value.begin());
        }
        if (value.empty()) return false;
        const std::size_t dot = value.find('.');
        if (dot == std::string::npos) {
            const long long integer = std::stoll(value);
            out = Rational(negative ? -integer : integer, 1);
            return true;
        }
        if (value.find('.', dot + 1) != std::string::npos) return false;
        const std::string whole = value.substr(0, dot);
        const std::string frac = value.substr(dot + 1);
        if (frac.empty() || frac.size() > 9) return false;
        const long long wholePart = whole.empty() ? 0 : std::stoll(whole);
        long long fracPart = std::stoll(frac);
        long long denominator = 1;
        for (std::size_t i = 0; i < frac.size(); ++i) denominator *= 10;
        long long numerator = wholePart * denominator + fracPart;
        if (negative) numerator = -numerator;
        out = Rational(numerator, denominator);
        return true;
    } catch (...) {
        return false;
    }
}

bool parseBpmJson(const json& value, Rational& out, std::string* error)
{
    if (value.is_string()) {
        if (parseRational(value.get<std::string>(), out) ||
            parseDecimalRational(value.get<std::string>(), out))
            return true;
    } else if (value.is_object() && value.contains("num") && value.contains("den") &&
               value["num"].is_number_integer() && value["den"].is_number_integer()) {
        try {
            out = Rational(value["num"].get<std::int64_t>(),
                           value["den"].get<std::int64_t>());
            return true;
        } catch (...) {
        }
    } else if (value.is_number_integer() || value.is_number_unsigned()) {
        out = Rational(value.get<std::int64_t>(), 1);
        return true;
    } else if (value.is_number_float()) {
        char buffer[64];
        std::snprintf(buffer, sizeof(buffer), "%.6f", value.get<double>());
        if (parseDecimalRational(buffer, out)) return true;
    }
    setErr(error, "invalid-bpm-format");
    return false;
}

bool validateBpm(const Rational& bpm, std::string* error)
{
    if (bpm.den <= 0 || bpm.num <= 0) {
        setErr(error, "bpm-must-be-positive-rational");
        return false;
    }
    if (bpm < Rational(1, 1) || bpm > Rational(9999, 1)) {
        setErr(error, "bpm-out-of-range-1-9999");
        return false;
    }
    return true;
}

bool generateBeatMarkers(const Rational& bpm, std::int64_t offsetUs,
                         std::int64_t rangeEndUs, int beatsPerBar,
                         json& outBeats, std::string* error)
{
    if (!validateBpm(bpm, error)) return false;
    if (offsetUs < 0 || rangeEndUs <= offsetUs) {
        setErr(error, "beat-range-invalid");
        return false;
    }
    if (beatsPerBar < 1 || beatsPerBar > 16) {
        setErr(error, "beats-per-bar-out-of-range-1-16");
        return false;
    }
    const Rational periodUs = Rational(60000000, 1) / bpm;
    outBeats = json::array();
    constexpr int kMaxBeats = 100000;
    int index = 0;
    while (index < kMaxBeats) {
        const Rational exact = Rational(offsetUs, 1) + periodUs * Rational(index, 1);
        if (exact > Rational(rangeEndUs, 1)) break;
        const std::int64_t timeUs = roundNearestInt(exact);
        outBeats.push_back({
            {"index", index},
            {"time_us", timeUs},
            {"time_ratio", exact.toString()},
            {"bar", index / beatsPerBar + 1},
            {"beat", index % beatsPerBar + 1},
        });
        ++index;
    }
    if (outBeats.empty()) {
        setErr(error, "beat-range-produces-no-beats");
        return false;
    }
    return true;
}

bool normalizeLyricMarkers(const json& lyrics, json& outLyrics, std::string* error)
{
    if (!lyrics.is_array() || lyrics.size() > 1024) {
        setErr(error, "lyrics-must-be-array-up-to-1024");
        return false;
    }
    struct Lyric { std::string id; std::int64_t timeUs; std::int64_t endUs; std::string text; };
    std::vector<Lyric> parsed;
    std::set<std::string> ids;
    for (const auto& item : lyrics) {
        if (!item.is_object() || !item.contains("id") || !item["id"].is_string() ||
            !item.contains("time_us") || !item["time_us"].is_number_integer() ||
            !item.contains("text") || !item["text"].is_string()) {
            setErr(error, "lyric-requires-id-time_us-text");
            return false;
        }
        Lyric lyric;
        lyric.id = item["id"].get<std::string>();
        lyric.timeUs = item["time_us"].get<std::int64_t>();
        lyric.endUs = item.contains("end_us") && item["end_us"].is_number_integer()
            ? item["end_us"].get<std::int64_t>() : lyric.timeUs;
        lyric.text = item["text"].get<std::string>();
        if (lyric.id.empty() || lyric.id.size() > 64 || !ids.insert(lyric.id).second) {
            setErr(error, "lyric-id-empty-duplicate-or-too-long");
            return false;
        }
        if (lyric.timeUs < 0 || lyric.endUs < lyric.timeUs) {
            setErr(error, "lyric-time-invalid");
            return false;
        }
        if (lyric.text.size() > 2048) {
            setErr(error, "lyric-text-too-long");
            return false;
        }
        parsed.push_back(std::move(lyric));
    }
    std::sort(parsed.begin(), parsed.end(), [](const Lyric& a, const Lyric& b) {
        if (a.timeUs != b.timeUs) return a.timeUs < b.timeUs;
        return a.id < b.id;
    });
    outLyrics = json::array();
    for (const auto& lyric : parsed) {
        outLyrics.push_back({
            {"id", lyric.id},
            {"time_us", lyric.timeUs},
            {"end_us", lyric.endUs},
            {"text", lyric.text},
        });
    }
    return true;
}

std::string annotationContentHash(const json& annotation)
{
    json content = {
        {"schema_version", 1},
        {"asset_id", annotation.value("asset_id", std::string())},
        {"bpm", annotation.value("bpm", json::object())},
        {"offset_us", annotation.value("offset_us", std::int64_t(0))},
        {"beats_per_bar", annotation.value("beats_per_bar", 4)},
        {"beats", annotation.value("beats", json::array())},
        {"lyrics", annotation.value("lyrics", json::array())},
    };
    return MimitaWorldProject::sha256Hex(content.dump());
}

bool buildSongAnnotationJson(const std::string& annotationId,
                             const std::string& assetId,
                             const json& bpmJson,
                             std::int64_t offsetUs, int beatsPerBar,
                             std::int64_t rangeEndUs,
                             const json* explicitBeats,
                             const json& lyrics,
                             int version,
                             const json& reusedFrom,
                             json& outAnnotation,
                             std::string* error)
{
    if (annotationId.empty() || assetId.empty()) {
        setErr(error, "annotation-id-and-asset-id-required");
        return false;
    }
    if (offsetUs < 0 || rangeEndUs < 0) {
        setErr(error, "annotation-offset-or-range-negative");
        return false;
    }
    Rational bpm;
    if (!parseBpmJson(bpmJson, bpm, error)) return false;
    if (!validateBpm(bpm, error)) return false;
    if (beatsPerBar < 1 || beatsPerBar > 16) {
        setErr(error, "beats-per-bar-out-of-range-1-16");
        return false;
    }
    json beats = json::array();
    if (explicitBeats && !explicitBeats->is_null()) {
        if (!explicitBeats->is_array() || explicitBeats->size() > 100000) {
            setErr(error, "explicit-beats-must-be-array-up-to-100000");
            return false;
        }
        struct BeatEntry { std::int64_t timeUs; int bar; int beat; };
        std::vector<BeatEntry> entries;
        for (const auto& item : *explicitBeats) {
            if (!item.is_object() || !item.contains("time_us") ||
                !item["time_us"].is_number_integer()) {
                setErr(error, "beat-marker-requires-time_us");
                return false;
            }
            BeatEntry entry{item["time_us"].get<std::int64_t>(),
                            item.value("bar", 1), item.value("beat", 1)};
            if (entry.timeUs < 0 || entry.bar < 1 || entry.beat < 1) {
                setErr(error, "beat-marker-values-invalid");
                return false;
            }
            entries.push_back(entry);
        }
        std::sort(entries.begin(), entries.end(), [](const BeatEntry& a, const BeatEntry& b) {
            return a.timeUs < b.timeUs;
        });
        for (const auto& entry : entries) {
            beats.push_back({{"time_us", entry.timeUs}, {"bar", entry.bar},
                             {"beat", entry.beat}});
        }
    } else if (rangeEndUs > offsetUs) {
        if (!generateBeatMarkers(bpm, offsetUs, rangeEndUs, beatsPerBar,
                                 beats, error))
            return false;
    }
    json normalizedLyrics;
    if (!normalizeLyricMarkers(lyrics, normalizedLyrics, error)) return false;
    json annotation = {
        {"schema_version", 1},
        {"annotation_id", annotationId},
        {"asset_id", assetId},
        {"bpm", {{"num", bpm.num}, {"den", bpm.den}}},
        {"bpm_text", bpm.toString()},
        {"offset_us", offsetUs},
        {"beats_per_bar", beatsPerBar},
        {"beats", beats},
        {"lyrics", normalizedLyrics},
        {"version", version},
    };
    if (reusedFrom.is_object() && !reusedFrom.empty())
        annotation["reused_from"] = reusedFrom;
    annotation["content_hash"] = annotationContentHash(annotation);
    outAnnotation = std::move(annotation);
    return true;
}

bool validateSongAnnotation(const json& annotation, std::string* error)
{
    if (!annotation.is_object()) {
        setErr(error, "annotation-not-object");
        return false;
    }
    if (annotation.value("annotation_id", std::string()).empty() ||
        annotation.value("asset_id", std::string()).empty()) {
        setErr(error, "annotation-ids-required");
        return false;
    }
    Rational bpm;
    if (!annotation.contains("bpm") || !parseBpmJson(annotation["bpm"], bpm, error) ||
        !validateBpm(bpm, error))
        return false;
    if (annotation.value("offset_us", std::int64_t(0)) < 0) {
        setErr(error, "annotation-offset-negative");
        return false;
    }
    const int beatsPerBar = annotation.value("beats_per_bar", 4);
    if (beatsPerBar < 1 || beatsPerBar > 16) {
        setErr(error, "annotation-beats-per-bar-invalid");
        return false;
    }
    json normalizedLyrics;
    if (!normalizeLyricMarkers(annotation.value("lyrics", json::array()),
                               normalizedLyrics, error))
        return false;
    return true;
}

} // namespace MimitaCreative
