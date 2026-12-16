// Model manifest loading and SHA-256 identity hashing.
#include "ai/model-manifest.h"

#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

namespace {

// Standard SHA-256 (FIPS 180-4).
struct Sha256 {
    std::array<uint32_t, 8> h{
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
    std::array<uint8_t, 64> buffer{};
    uint64_t bitLength = 0;
    std::size_t bufferLength = 0;

    static uint32_t rotr(uint32_t x, uint32_t n) { return (x >> n) | (x << (32 - n)); }

    void transform(const uint8_t* block)
    {
        static const uint32_t k[64] = {
            0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u,
            0x923f82a4u, 0xab1c5ed5u, 0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
            0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u, 0xe49b69c1u, 0xefbe4786u,
            0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
            0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u,
            0x06ca6351u, 0x14292967u, 0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
            0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u, 0xa2bfe8a1u, 0xa81a664bu,
            0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
            0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au,
            0x5b9cca4fu, 0x682e6ff3u, 0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
            0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) {
            w[i] = (uint32_t(block[i * 4]) << 24) | (uint32_t(block[i * 4 + 1]) << 16) |
                   (uint32_t(block[i * 4 + 2]) << 8) | uint32_t(block[i * 4 + 3]);
        }
        for (int i = 16; i < 64; ++i) {
            const uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3];
        uint32_t e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; ++i) {
            const uint32_t s1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            const uint32_t ch = (e & f) ^ (~e & g);
            const uint32_t t1 = hh + s1 + ch + k[i] + w[i];
            const uint32_t s0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            const uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            const uint32_t t2 = s0 + maj;
            hh = g; g = f; f = e; e = d + t1;
            d = c; c = b; b = a; a = t1 + t2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d;
        h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }

    void update(const uint8_t* data, std::size_t len)
    {
        bitLength += static_cast<uint64_t>(len) * 8u;
        while (len > 0) {
            const std::size_t take = std::min(len, buffer.size() - bufferLength);
            std::memcpy(buffer.data() + bufferLength, data, take);
            bufferLength += take;
            data += take;
            len -= take;
            if (bufferLength == buffer.size()) {
                transform(buffer.data());
                bufferLength = 0;
            }
        }
    }

    std::string finish()
    {
        buffer[bufferLength++] = 0x80u;
        if (bufferLength > 56) {
            while (bufferLength < 64)
                buffer[bufferLength++] = 0;
            transform(buffer.data());
            bufferLength = 0;
        }
        while (bufferLength < 56)
            buffer[bufferLength++] = 0;
        for (int i = 0; i < 8; ++i)
            buffer[63 - i] = static_cast<uint8_t>(bitLength >> (i * 8));
        transform(buffer.data());
        static const char* hex = "0123456789abcdef";
        std::string out;
        out.reserve(64);
        for (uint32_t v : h)
            for (int shift = 28; shift >= 0; shift -= 4)
                out.push_back(hex[(v >> shift) & 0xfu]);
        return out;
    }
};

bool parseShape(const nlohmann::json& j, std::vector<int64_t>& out, std::string* error,
                const char* field)
{
    if (!j.is_array() || j.empty()) {
        if (error) *error = std::string("manifest missing/invalid ") + field;
        return false;
    }
    out.clear();
    for (const auto& item : j) {
        if (item.is_string() && item.get<std::string>() == "batch") {
            out.push_back(-1);
        } else if (item.is_number_integer()) {
            const int64_t v = item.get<int64_t>();
            if (v <= 0) {
                if (error) *error = std::string("manifest non-positive ") + field;
                return false;
            }
            out.push_back(v);
        } else {
            if (error) *error = std::string("manifest invalid ") + field;
            return false;
        }
    }
    return true;
}

} // namespace

std::string sha256BytesHex(const std::vector<uint8_t>& bytes)
{
    Sha256 s;
    s.update(bytes.data(), bytes.size());
    return s.finish();
}

std::string sha256Hex(const void* data, std::size_t size)
{
    Sha256 s;
    s.update(static_cast<const uint8_t*>(data), size);
    return s.finish();
}

bool readFileBytes(const std::string& path, std::vector<uint8_t>& out, std::string* error)
{
    std::ifstream in(std::filesystem::u8path(path), std::ios::binary);
    if (!in) {
        if (error) *error = "failed to open file: " + path;
        return false;
    }
    in.seekg(0, std::ios::end);
    const std::streamoff size = in.tellg();
    in.seekg(0, std::ios::beg);
    if (size < 0) {
        if (error) *error = "failed to size file: " + path;
        return false;
    }
    out.resize(static_cast<std::size_t>(size));
    if (size > 0 && !in.read(reinterpret_cast<char*>(out.data()), size)) {
        if (error) *error = "failed to read file: " + path;
        return false;
    }
    return true;
}

std::string sha256FileHex(const std::string& path, std::string* error)
{
    std::vector<uint8_t> bytes;
    if (!readFileBytes(path, bytes, error))
        return {};
    return sha256BytesHex(bytes);
}

std::string resolveModelFile(const std::string& manifestPath, const std::string& modelFile)
{
    namespace fs = std::filesystem;
    fs::path mf(modelFile);
    if (mf.is_absolute() && fs::exists(mf))
        return mf.string();
    std::error_code ec;
    if (fs::exists(mf, ec))
        return fs::absolute(mf, ec).string();
    fs::path dir = fs::path(manifestPath).parent_path();
    for (int i = 0; i < 8 && !dir.empty(); ++i) {
        const fs::path candidate = dir / mf;
        if (fs::exists(candidate, ec))
            return fs::absolute(candidate, ec).string();
        const fs::path parent = dir.parent_path();
        if (parent == dir)
            break;
        dir = parent;
    }
    return {};
}

bool loadModelManifest(const std::string& path, ModelManifest& out, std::string* error)
{
    std::vector<uint8_t> bytes;
    if (!readFileBytes(path, bytes, error))
        return false;
    nlohmann::json j;
    try {
        j = nlohmann::json::parse(bytes.begin(), bytes.end());
    } catch (const std::exception& e) {
        if (error) *error = std::string("manifest JSON parse failed: ") + e.what();
        return false;
    }
    if (!j.is_object()) {
        if (error) *error = "manifest root must be an object";
        return false;
    }
    auto getString = [&](const nlohmann::json& obj, const char* key, std::string& dst,
                         const char* label) -> bool {
        if (!obj.contains(key) || !obj.at(key).is_string()) {
            if (error) *error = std::string("manifest missing/invalid ") + label;
            return false;
        }
        dst = obj.at(key).get<std::string>();
        if (dst.empty()) {
            if (error) *error = std::string("manifest empty ") + label;
            return false;
        }
        return true;
    };
    out = ModelManifest{};
    if (!getString(j, "id", out.id, "id") ||
        !getString(j, "version", out.version, "version"))
        return false;
    out.displayName = j.value("display_name", out.displayName);
    out.attribution = j.value("attribution", out.attribution);
    out.sourceRepository = j.value("source_repository", out.sourceRepository);
    out.sourceCommit = j.value("source_commit", out.sourceCommit);
    if (!j.contains("model") || !j.at("model").is_object()) {
        if (error) *error = "manifest missing model object";
        return false;
    }
    const auto& m = j.at("model");
    if (!getString(m, "file", out.modelFile, "model.file") ||
        !getString(m, "sha256", out.modelSha256, "model.sha256") ||
        !getString(m, "runtime", out.runtime, "model.runtime") ||
        !getString(m, "input_name", out.inputName, "model.input_name") ||
        !getString(m, "output_name", out.outputName, "model.output_name"))
        return false;
    out.runtimeVersion = m.value("runtime_version", out.runtimeVersion);
    out.inputDtype = m.value("input_dtype", out.inputDtype);
    out.outputDtype = m.value("output_dtype", out.outputDtype);
    if (out.inputDtype.empty()) out.inputDtype = "float32";
    if (out.outputDtype.empty()) out.outputDtype = "float32";
    if (!parseShape(m.value("input_shape", nlohmann::json()), out.inputShape, error,
                    "model.input_shape") ||
        !parseShape(m.value("output_shape", nlohmann::json()), out.outputShape, error,
                    "model.output_shape"))
        return false;
    if (!j.contains("license") || !j.at("license").is_object() ||
        !j.at("license").contains("spdx") || !j.at("license").at("spdx").is_string()) {
        if (error) *error = "manifest missing license.spdx";
        return false;
    }
    out.licenseSpdx = j.at("license").at("spdx").get<std::string>();
    if (j.at("license").contains("license_file") &&
        j.at("license").at("license_file").is_string())
        out.licenseFile = j.at("license").at("license_file").get<std::string>();
    if (j.contains("weights") && j.at("weights").is_object())
        out.weightsSha256 = j.at("weights").value("sha256", out.weightsSha256);
    if (j.contains("declared_team_sizes") && j.at("declared_team_sizes").is_array()) {
        for (const auto& v : j.at("declared_team_sizes"))
            if (v.is_number_integer() && v.get<int>() > 0)
                out.declaredTeamSizes.push_back(v.get<int>());
    }
    if (out.declaredTeamSizes.empty()) {
        if (error) *error = "manifest missing declared_team_sizes";
        return false;
    }
    if (j.contains("inference") && j.at("inference").is_object()) {
        out.decisionIntervalTicks = j.at("inference").value(
            "decision_interval_rlbot_ticks", out.decisionIntervalTicks);
        out.intraOpThreads = j.at("inference").value("intra_op_threads", out.intraOpThreads);
    }
    if (out.intraOpThreads <= 0) out.intraOpThreads = 1;
    if (out.decisionIntervalTicks < 0) out.decisionIntervalTicks = 0;
    return true;
}
