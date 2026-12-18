// C09 creative video compositor, effects, media inventory, validated background
// export and portable project packages. See
// docs/specs/creator-tools/creative-video-compositor-export.md.
#include "creative/creative-video.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <ctime>
#include <deque>
#include <stdexcept>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <nlohmann/json.hpp>
#include <glm/glm.hpp>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

#include "audio/audio.h"
#include "creative/creative-audio.h"
#include "creative/creative-kernel.h"
#include "creative/creative-property.h"
#include "creative/creative-time.h"
#include "creative/creative-timeline.h"
#include "debug/structured-log.h"
#include "devtools/terminal.h"
#include "game/job-bridge-module.h"
#include "luau/capability-registry.h"
#include "notifications/notifications.h"
#include "replay/replay.h"
#include "replay/replay-capture.h"
#include "replay/replay-export.h"
#include "replay/replay-frame-provider.h"
#include "replay/replay-world.h"
#include "stb_image.h"
#include "stb_image_write.h"
#include "worldproject/world-project-sha256.h"

#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#include <shellapi.h>
#include <objbase.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfobjects.h>
#include <mfreadwrite.h>
#include <mferror.h>
#endif

namespace MimitaCreative {
namespace {

using json = nlohmann::json;
namespace fs = std::filesystem;

constexpr int kMinDimension = 16;
constexpr int kMaxDimension = 3840;
constexpr std::int64_t kMaxDurationUs = 3600LL * 1000000LL;
constexpr int kMaxLayers = 64;
constexpr int kMaxEffectsPerLayer = 32;
constexpr int kMaxAudioLayers = 32;
constexpr int kMaxFrames = 36000;
constexpr std::uint64_t kAudioRate = 48000;
constexpr std::uint64_t kAudioChannels = 2;

std::string utcStamp()
{
    using namespace std::chrono;
    const auto now = system_clock::now();
    const auto ms = duration_cast<milliseconds>(now.time_since_epoch()) % 1000;
    const std::time_t time = system_clock::to_time_t(now);
    std::tm tm{};
#ifdef _WIN32
    gmtime_s(&tm, &time);
#else
    gmtime_r(&time, &tm);
#endif
    std::ostringstream out;
    out << std::put_time(&tm, "%Y-%m-%dT%H:%M:%S") << '.'
        << std::setw(3) << std::setfill('0') << ms.count() << 'Z';
    return out.str();
}

double nowMs()
{
    return std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

std::uint64_t nowUs()
{
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
}

std::string lowerString(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return value;
}

std::string extensionOf(const std::string& path)
{
    return lowerString(fs::path(path).extension().string());
}

std::string fileSha256(const std::string& path, std::string* error = nullptr)
{
    std::string hashError;
    const std::string value = MimitaWorldProject::sha256File(path, &hashError);
    if (value.size() == 64) return value;
    if (error) *error = hashError.empty() ? "sha256 failed" : hashError;
    return {};
}

std::string bytesSha256(const void* data, std::size_t bytes)
{
    return MimitaWorldProject::sha256Hex(data, bytes);
}

std::string bytesSha256(const std::string& bytes)
{
    return MimitaWorldProject::sha256Hex(bytes);
}

void emitC09(const char* event, const char* reason, const json& fields,
             const std::string& correlation = "")
{
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important, event,
        correlation, reason, 0, fields, __FILE__, __LINE__, __func__);
}

bool readTextFile(const std::string& path, std::string& out, std::string& error)
{
    std::ifstream input(path, std::ios::binary);
    if (!input.is_open()) {
        error = "cannot open file: " + path;
        return false;
    }
    out.assign(std::istreambuf_iterator<char>(input),
               std::istreambuf_iterator<char>());
    if (!input.good() && !input.eof()) {
        error = "cannot read complete file: " + path;
        return false;
    }
    return true;
}

bool writeTextFileAtomic(const std::string& path, const std::string& bytes,
                         std::string& error)
{
    std::error_code ec;
    fs::path target(path);
    if (target.has_parent_path()) fs::create_directories(target.parent_path(), ec);
    if (ec) {
        error = "cannot create output directory: " + ec.message();
        return false;
    }
    fs::path temp = target;
    temp += ".tmp-" + std::to_string(nowUs());
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out.is_open()) {
            error = "cannot create output file: " + path;
            return false;
        }
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        out.flush();
        if (!out.good()) {
            error = "cannot write complete output file: " + path;
            out.close();
            fs::remove(temp, ec);
            return false;
        }
    }
    fs::rename(temp, target, ec);
    if (ec) {
        error = "cannot publish output file: " + ec.message();
        fs::remove(temp, ec);
        return false;
    }
    return true;
}

std::string base64Encode(const std::string& bytes)
{
    static const char* table =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((bytes.size() + 2) / 3) * 4);
    int value = 0;
    int bits = -6;
    for (unsigned char ch : bytes) {
        value = (value << 8) + ch;
        bits += 8;
        while (bits >= 0) {
            out.push_back(table[(value >> bits) & 0x3F]);
            bits -= 6;
        }
    }
    if (bits > -6) out.push_back(table[((value << 8) >> (bits + 8)) & 0x3F]);
    while (out.size() % 4 != 0) out.push_back('=');
    return out;
}

bool base64Decode(const std::string& text, std::string& out)
{
    static const std::array<int, 256>& table = [] {
        static std::array<int, 256> t;
        t.fill(-1);
        const char* chars =
            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        for (int i = 0; i < 64; ++i) t[(unsigned char)chars[i]] = i;
        return t;
    }();
    out.clear();
    int value = 0;
    int bits = -8;
    for (unsigned char ch : text) {
        if (ch == '=' || ch == '\r' || ch == '\n' || ch == ' ') continue;
        if (table[ch] < 0) return false;
        value = (value << 6) + table[ch];
        bits += 6;
        if (bits >= 0) {
            out.push_back(static_cast<char>((value >> bits) & 0xFF));
            bits -= 8;
        }
    }
    return true;
}

// ── Basic shapes, colors, framebuffer ────────────────────────────────

struct Color {
    float r = 0.0f, g = 0.0f, b = 0.0f, a = 1.0f;
};

Color colorFromJson(const json& value, Color fallback)
{
    if (value.is_object()) {
        Color out = fallback;
        if (value.contains("r") && value["r"].is_number()) out.r = value["r"].get<float>();
        if (value.contains("g") && value["g"].is_number()) out.g = value["g"].get<float>();
        if (value.contains("b") && value["b"].is_number()) out.b = value["b"].get<float>();
        if (value.contains("a") && value["a"].is_number()) out.a = value["a"].get<float>();
        return out;
    }
    if (value.is_array() && value.size() >= 3) {
        Color out{value[0].get<float>(), value[1].get<float>(), value[2].get<float>(),
                  value.size() >= 4 ? value[3].get<float>() : 1.0f};
        return out;
    }
    return fallback;
}

float clamp01(float value)
{
    return std::clamp(value, 0.0f, 1.0f);
}

struct FrameBuffer {
    int w = 0;
    int h = 0;
    std::vector<float> rgba; // top-down RGBA floats [0,1]

    FrameBuffer() = default;
    FrameBuffer(int width, int height, bool transparent)
        : w(width), h(height), rgba(static_cast<std::size_t>(width) * height * 4,
              transparent ? 0.0f : 1.0f)
    {
        if (!transparent) {
            for (std::size_t i = 0; i < rgba.size(); i += 4)
                rgba[i + 3] = 1.0f;
        }
    }

    void clear(Color color)
    {
        for (std::size_t i = 0; i + 3 < rgba.size(); i += 4) {
            rgba[i] = color.r;
            rgba[i + 1] = color.g;
            rgba[i + 2] = color.b;
            rgba[i + 3] = color.a;
        }
    }

    float* pixel(int x, int y)
    {
        return &rgba[(static_cast<std::size_t>(y) * w + x) * 4];
    }
    const float* pixel(int x, int y) const
    {
        return &rgba[(static_cast<std::size_t>(y) * w + x) * 4];
    }
};

void blendPixel(FrameBuffer& buffer, int x, int y, float r, float g, float b, float a)
{
    if (x < 0 || y < 0 || x >= buffer.w || y >= buffer.h || a <= 0.0f) return;
    float* p = buffer.pixel(x, y);
    const float sa = std::clamp(a, 0.0f, 1.0f);
    const float da = p[3];
    const float outA = sa + da * (1.0f - sa);
    if (outA <= 1e-6f) {
        p[0] = p[1] = p[2] = p[3] = 0.0f;
        return;
    }
    p[0] = (r * sa + p[0] * da * (1.0f - sa)) / outA;
    p[1] = (g * sa + p[1] * da * (1.0f - sa)) / outA;
    p[2] = (b * sa + p[2] * da * (1.0f - sa)) / outA;
    p[3] = outA;
}

void compositeLayer(FrameBuffer& target, const FrameBuffer& layer, float opacity)
{
    const std::size_t count = std::min(target.rgba.size(), layer.rgba.size());
    for (std::size_t i = 0; i + 3 < count; i += 4) {
        const float sa = std::clamp(layer.rgba[i + 3] * opacity, 0.0f, 1.0f);
        if (sa <= 0.0f) continue;
        const float da = target.rgba[i + 3];
        const float outA = sa + da * (1.0f - sa);
        if (outA <= 1e-6f) continue;
        target.rgba[i] = (layer.rgba[i] * sa + target.rgba[i] * da * (1.0f - sa)) / outA;
        target.rgba[i + 1] = (layer.rgba[i + 1] * sa + target.rgba[i + 1] * da * (1.0f - sa)) / outA;
        target.rgba[i + 2] = (layer.rgba[i + 2] * sa + target.rgba[i + 2] * da * (1.0f - sa)) / outA;
        target.rgba[i + 3] = outA;
    }
}

std::vector<std::uint8_t> frameBufferToRgb(const FrameBuffer& buffer)
{
    std::vector<std::uint8_t> rgb(static_cast<std::size_t>(buffer.w) * buffer.h * 3, 0);
    for (std::size_t i = 0, p = 0; i + 3 < buffer.rgba.size(); i += 4, p += 3) {
        rgb[p] = static_cast<std::uint8_t>(std::lround(clamp01(buffer.rgba[i]) * 255.0f));
        rgb[p + 1] = static_cast<std::uint8_t>(std::lround(clamp01(buffer.rgba[i + 1]) * 255.0f));
        rgb[p + 2] = static_cast<std::uint8_t>(std::lround(clamp01(buffer.rgba[i + 2]) * 255.0f));
    }
    return rgb;
}

struct ImageRGBA {
    int w = 0;
    int h = 0;
    std::vector<std::uint8_t> rgba;
};

bool loadImageFile(const std::string& path, ImageRGBA& out, std::string& error)
{
    std::string bytes;
    if (!readTextFile(path, bytes, error)) return false;
    int w = 0, h = 0, channels = 0;
    unsigned char* pixels = stbi_load_from_memory(
        reinterpret_cast<const unsigned char*>(bytes.data()),
        static_cast<int>(bytes.size()), &w, &h, &channels, 4);
    if (!pixels || w <= 0 || h <= 0) {
        error = "image decode failed: " + path;
        if (pixels) stbi_image_free(pixels);
        return false;
    }
    out.w = w;
    out.h = h;
    out.rgba.assign(pixels, pixels + static_cast<std::size_t>(w) * h * 4);
    stbi_image_free(pixels);
    return true;
}

// Compact 5x7 bitmap font (ASCII subset, uppercase-only mapping). Visual text
// overlays are intentionally simple and deterministic in the software path.
const char* glyphFor(char ch)
{
    switch (std::toupper(static_cast<unsigned char>(ch))) {
    case 'A': return "\x0E\x11\x11\x1F\x11\x11\x11";
    case 'B': return "\x1E\x11\x11\x1E\x11\x11\x1E";
    case 'C': return "\x0E\x11\x10\x10\x10\x11\x0E";
    case 'D': return "\x1C\x12\x11\x11\x11\x12\x1C";
    case 'E': return "\x1F\x10\x10\x1E\x10\x10\x1F";
    case 'F': return "\x1F\x10\x10\x1E\x10\x10\x10";
    case 'G': return "\x0E\x11\x10\x17\x11\x11\x0F";
    case 'H': return "\x11\x11\x11\x1F\x11\x11\x11";
    case 'I': return "\x0E\x04\x04\x04\x04\x04\x0E";
    case 'J': return "\x07\x02\x02\x02\x02\x12\x0C";
    case 'K': return "\x11\x12\x14\x18\x14\x12\x11";
    case 'L': return "\x10\x10\x10\x10\x10\x10\x1F";
    case 'M': return "\x11\x1B\x15\x15\x11\x11\x11";
    case 'N': return "\x11\x19\x15\x13\x11\x11\x11";
    case 'O': return "\x0E\x11\x11\x11\x11\x11\x0E";
    case 'P': return "\x1E\x11\x11\x1E\x10\x10\x10";
    case 'Q': return "\x0E\x11\x11\x11\x15\x12\x0D";
    case 'R': return "\x1E\x11\x11\x1E\x14\x12\x11";
    case 'S': return "\x0F\x10\x10\x0E\x01\x01\x1E";
    case 'T': return "\x1F\x04\x04\x04\x04\x04\x04";
    case 'U': return "\x11\x11\x11\x11\x11\x11\x0E";
    case 'V': return "\x11\x11\x11\x11\x11\x0A\x04";
    case 'W': return "\x11\x11\x11\x15\x15\x15\x0A";
    case 'X': return "\x11\x11\x0A\x04\x0A\x11\x11";
    case 'Y': return "\x11\x11\x0A\x04\x04\x04\x04";
    case 'Z': return "\x1F\x01\x02\x04\x08\x10\x1F";
    case '0': return "\x0E\x11\x13\x15\x19\x11\x0E";
    case '1': return "\x04\x0C\x04\x04\x04\x04\x0E";
    case '2': return "\x0E\x11\x01\x02\x04\x08\x1F";
    case '3': return "\x1E\x01\x01\x0E\x01\x01\x1E";
    case '4': return "\x02\x06\x0A\x12\x1F\x02\x02";
    case '5': return "\x1F\x10\x1E\x01\x01\x11\x0E";
    case '6': return "\x06\x08\x10\x1E\x11\x11\x0E";
    case '7': return "\x1F\x01\x02\x04\x08\x08\x08";
    case '8': return "\x0E\x11\x11\x0E\x11\x11\x0E";
    case '9': return "\x0E\x11\x11\x0F\x01\x02\x0C";
    case '.': return "\x00\x00\x00\x00\x00\x0C\x0C";
    case ':': return "\x00\x0C\x0C\x00\x0C\x0C\x00";
    case '-': return "\x00\x00\x00\x1F\x00\x00\x00";
    case '_': return "\x00\x00\x00\x00\x00\x00\x1F";
    case '/': return "\x01\x01\x02\x04\x08\x10\x10";
    case '!': return "\x04\x04\x04\x04\x04\x00\x04";
    case '+': return "\x00\x04\x04\x1F\x04\x04\x00";
    default: return nullptr;
    }
}

void drawTextLayer(FrameBuffer& buffer, const std::string& text, int x, int y,
                   float scale, Color color)
{
    int cursorX = x;
    int cursorY = y;
    const int glyphW = 5;
    const int glyphH = 7;
    const int advance = static_cast<int>(std::max(1.0f, scale)) * (glyphW + 1);
    const int lineHeight = static_cast<int>(std::max(1.0f, scale)) * (glyphH + 2);
    const int pixelSize = static_cast<int>(std::max(1.0f, scale));
    for (char ch : text) {
        if (ch == '\n') {
            cursorX = x;
            cursorY += lineHeight;
            continue;
        }
        if (ch == ' ') {
            cursorX += advance;
            continue;
        }
        const char* glyph = glyphFor(ch);
        if (!glyph) {
            cursorX += advance;
            continue;
        }
        for (int row = 0; row < glyphH; ++row) {
            const unsigned char bits = static_cast<unsigned char>(glyph[row]);
            for (int col = 0; col < glyphW; ++col) {
                if ((bits & (1 << (4 - col))) == 0) continue;
                for (int py = 0; py < pixelSize; ++py) {
                    for (int px = 0; px < pixelSize; ++px) {
                        blendPixel(buffer, cursorX + col * pixelSize + px,
                                   cursorY + row * pixelSize + py,
                                   color.r, color.g, color.b, color.a);
                    }
                }
            }
        }
        cursorX += advance;
    }
    (void)lineHeight;
}

// ── Effect definitions and bounded parameter evaluation ──────────────

struct EffectDefinition {
    std::string effectId;
    std::string name;
    std::string description;
    std::string kind = "builtin"; // builtin | color_matrix | pipeline
    std::string source = "builtin";
    std::vector<double> matrix;
    json steps = json::array();
    std::vector<std::string> inputs;
    double costBudgetMs = 2.0;
};

std::mutex gEffectMutex;
std::unordered_map<std::string, EffectDefinition> gEffectRegistry;
bool gEffectBuiltinsReady = false;

std::string canonicalEffectOp(std::string id)
{
    id = lowerString(id);
    if (id == "color_inversion") return "invert";
    if (id == "grayscale" || id == "greyscale") return "monochrome";
    if (id == "fisheye") return "lens_distortion";
    if (id == "gaussian_blur") return "blur";
    return id;
}

void registerBuiltinEffect(const std::string& id, const std::string& name,
                           const std::string& description,
                           std::vector<std::string> inputs = {},
                           double cost = 2.0)
{
    EffectDefinition def;
    def.effectId = id;
    def.name = name;
    def.description = description;
    def.kind = "builtin";
    def.source = "builtin";
    def.inputs = std::move(inputs);
    def.costBudgetMs = cost;
    gEffectRegistry[id] = std::move(def);
}

void ensureBuiltinEffects()
{
    std::lock_guard<std::mutex> lock(gEffectMutex);
    if (gEffectBuiltinsReady) return;
    gEffectBuiltinsReady = true;
    registerBuiltinEffect("brightness", "Brightness", "Multiply RGB by level", {"frame"}, 1.0);
    registerBuiltinEffect("contrast", "Contrast", "Scale RGB around 0.5 by level", {"frame"}, 1.0);
    registerBuiltinEffect("saturation", "Saturation", "Blend away from luminance", {"frame"}, 1.0);
    registerBuiltinEffect("gamma", "Gamma", "Gamma curve", {"frame"}, 1.0);
    registerBuiltinEffect("hue", "Hue", "Rotate hue in degrees", {"frame"}, 1.0);
    registerBuiltinEffect("monochrome", "Monochrome", "Grayscale blend strength", {"frame"}, 1.0);
    registerBuiltinEffect("invert", "Color inversion", "Invert RGB blend strength", {"frame"}, 1.0);
    registerBuiltinEffect("vignette", "Vignette", "Darken frame edges", {"frame"}, 2.0);
    registerBuiltinEffect("chromatic_aberration", "Chromatic aberration",
                          "Radial red/blue channel offset", {"frame"}, 3.0);
    registerBuiltinEffect("lens_distortion", "Lens distortion / fisheye",
                          "Radial remap lens distortion", {"frame"}, 4.0);
    registerBuiltinEffect("pixelate", "Pixelate", "Block mosaic", {"frame"}, 2.0);
    registerBuiltinEffect("posterize", "Posterize", "Quantize RGB levels", {"frame"}, 1.0);
    registerBuiltinEffect("motion_blur", "Motion blur",
                          "Directional multi-sample blur (bounded spatial/temporal hint)",
                          {"frame", "velocity", "previous_frame"}, 6.0);
    registerBuiltinEffect("blur", "Blur", "Separable box blur", {"frame"}, 4.0);
    registerBuiltinEffect("grain", "Film grain", "Deterministic seeded grain",
                          {"frame", "time", "seed"}, 1.0);
}

double jsonNumber(const json& value, double fallback)
{
    if (value.is_number()) return value.get<double>();
    if (value.is_boolean()) return value.get<bool>() ? 1.0 : 0.0;
    return fallback;
}

bool parseEffectDefinitionProperties(const json& props, EffectDefinition& out,
                                     std::string& error);

bool parseEmbeddedObjectJson(const json& props, json& out)
{
    if (!props.is_object()) return false;
    for (const char* key : {"text", "json", "payload"}) {
        auto it = props.find(key);
        if (it == props.end() || !it->is_string()) continue;
        json parsed = json::parse(it->get<std::string>(), nullptr, false);
        if (parsed.is_object()) {
            out = std::move(parsed);
            return true;
        }
    }
    return false;
}

bool parseEffectDefinitionObject(const json& object, EffectDefinition& out,
                                 std::string& error)
{
    if (!object.is_object() || object.value("deleted", false)) return false;
    const json& props = object.value("properties", json::object());
    if (!props.is_object()) return false;
    if (object.value("type", std::string()) == "effect_definition") {
        return parseEffectDefinitionProperties(props, out, error);
    }
    json embedded;
    if (!parseEmbeddedObjectJson(props, embedded)) return false;
    if (!embedded.contains("effect_id") && !embedded.contains("id")) return false;
    return parseEffectDefinitionProperties(embedded, out, error);
}

bool extractCompositionJsonFromState(const json& state, json& compJson, bool& found)
{
    found = false;
    if (!state.contains("objects") || !state["objects"].is_object()) return false;
    auto consider = [&](const json& object) -> bool {
        if (!object.is_object() || object.value("deleted", false)) return false;
        const json& props = object.value("properties", json::object());
        if (!props.is_object()) return false;
        if (props.contains("layers") && props["layers"].is_array()) {
            compJson = props;
            return true;
        }
        json embedded;
        if (parseEmbeddedObjectJson(props, embedded) &&
            embedded.contains("layers") && embedded["layers"].is_array()) {
            compJson = std::move(embedded);
            return true;
        }
        return false;
    };
    const auto direct = state["objects"].find("c09_composition");
    if (direct != state["objects"].end() && consider(direct.value())) {
        found = true;
        return true;
    }
    for (auto it = state["objects"].begin(); it != state["objects"].end(); ++it) {
        if (!it.value().is_object()) continue;
        const std::string type = it.value().value("type", std::string());
        if (type != "c09_composition" && type != "composition") continue;
        if (consider(it.value())) {
            found = true;
            return true;
        }
    }
    return false;
}

bool finiteNumberValue(const json& value)
{
    return value.is_number() && std::isfinite(value.get<double>());
}

bool parseEffectDefinitionProperties(const json& props, EffectDefinition& out,
                                     std::string& error)
{
    if (!props.is_object()) {
        error = "effect definition properties must be an object";
        return false;
    }
    const std::string id = props.value("effect_id", props.value("id", std::string()));
    if (id.empty() || id.size() > 64 ||
        !std::all_of(id.begin(), id.end(), [](unsigned char ch) {
            return (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') ||
                   ch == '_' || ch == '-';
        })) {
        error = "effect_id must use 1-64 lowercase letters, digits, '_' or '-'";
        return false;
    }
    out = EffectDefinition{};
    out.effectId = id;
    out.name = props.value("name", id);
    out.description = props.value("description", std::string());
    out.kind = lowerString(props.value("kind", std::string("color_matrix")));
    out.source = "registry";
    if (out.kind == "color_matrix") {
        if (!props.contains("matrix") || !props["matrix"].is_array() ||
            props["matrix"].size() != 12) {
            error = "color_matrix effect requires 12 finite matrix coefficients";
            return false;
        }
        out.matrix.resize(12);
        for (std::size_t i = 0; i < 12; ++i) {
            if (!finiteNumberValue(props["matrix"][i])) {
                error = "color_matrix coefficients must be finite numbers";
                return false;
            }
            const double value = props["matrix"][i].get<double>();
            if (std::fabs(value) > 8.0) {
                error = "color_matrix coefficient exceeds bounded range [-8, 8]";
                return false;
            }
            out.matrix[i] = value;
        }
        if (props.contains("inputs") && props["inputs"].is_array())
            for (const auto& item : props["inputs"])
                if (item.is_string()) out.inputs.push_back(item.get<std::string>());
        if (props.contains("cost_budget_ms") && finiteNumberValue(props["cost_budget_ms"]))
            out.costBudgetMs = std::clamp(props["cost_budget_ms"].get<double>(), 0.1, 100.0);
        return true;
    }
    if (out.kind == "pipeline") {
        if (!props.contains("steps") || !props["steps"].is_array() ||
            props["steps"].empty() || props["steps"].size() > 16) {
            error = "pipeline effect requires 1-16 steps";
            return false;
        }
        for (const auto& step : props["steps"]) {
            if (!step.is_object() || !step.contains("op") || !step["op"].is_string()) {
                error = "pipeline step requires op string";
                return false;
            }
            const std::string op = canonicalEffectOp(step["op"].get<std::string>());
            if (op == "pipeline" || op == "color_matrix" ||
                gEffectRegistry.find(op) == gEffectRegistry.end()) {
                error = "pipeline step references unknown builtin op: " + op;
                return false;
            }
            if (step.contains("params") && !step["params"].is_object()) {
                error = "pipeline step params must be an object";
                return false;
            }
        }
        out.steps = props["steps"];
        out.costBudgetMs = std::clamp(props.value("cost_budget_ms", 4.0), 0.1, 100.0);
        return true;
    }
    error = "effect kind must be color_matrix or pipeline";
    return false;
}

void registerEffectDefinitionLocked(const EffectDefinition& def)
{
    gEffectRegistry[def.effectId] = def;
}

bool loadRegistryEffectsLocked()
{
    const fs::path path = fs::path("replays") / "creative-effects" / "registry.json";
    std::error_code ec;
    if (!fs::is_regular_file(path, ec)) return true;
    std::string text;
    std::string error;
    if (!readTextFile(path.string(), text, error)) return false;
    json parsed = json::parse(text, nullptr, false);
    if (parsed.is_discarded()) return false;
    if (!parsed.contains("effects") || !parsed["effects"].is_array()) return true;
    for (const auto& item : parsed["effects"]) {
        if (!item.is_object()) continue;
        EffectDefinition def;
        if (!parseEffectDefinitionProperties(item, def, error)) continue;
        def.source = item.value("source", std::string("registry"));
        registerEffectDefinitionLocked(def);
    }
    return true;
}

std::vector<EffectDefinition> listAllEffectDefinitions()
{
    ensureBuiltinEffects();
    std::lock_guard<std::mutex> lock(gEffectMutex);
    std::vector<EffectDefinition> out;
    out.reserve(gEffectRegistry.size());
    for (const auto& entry : gEffectRegistry) out.push_back(entry.second);
    std::sort(out.begin(), out.end(), [](const EffectDefinition& a, const EffectDefinition& b) {
        return a.effectId < b.effectId;
    });
    return out;
}

bool registerPersistentEffectDefinition(const EffectDefinition& def, std::string& error)
{
    ensureBuiltinEffects();
    std::lock_guard<std::mutex> lock(gEffectMutex);
    if (gEffectRegistry.count(def.effectId) &&
        gEffectRegistry[def.effectId].kind == "builtin") {
        error = "effect ID conflicts with a builtin effect: " + def.effectId;
        return false;
    }
    EffectDefinition copy = def;
    copy.source = "registry";
    registerEffectDefinitionLocked(copy);
    json document = {{"schema_version", 1}, {"effects", json::array()}};
    for (const auto& entry : gEffectRegistry) {
        if (entry.second.kind == "builtin") continue;
        json item = {
            {"effect_id", entry.second.effectId},
            {"name", entry.second.name},
            {"description", entry.second.description},
            {"kind", entry.second.kind},
            {"source", entry.second.source},
            {"cost_budget_ms", entry.second.costBudgetMs}};
        if (entry.second.kind == "color_matrix") item["matrix"] = entry.second.matrix;
        if (entry.second.kind == "pipeline") item["steps"] = entry.second.steps;
        document["effects"].push_back(std::move(item));
    }
    return writeTextFileAtomic(
        (fs::path("replays") / "creative-effects" / "registry.json").string(),
        document.dump(2) + "\n", error);
}

bool findEffectDefinition(const std::string& id, EffectDefinition& out)
{
    ensureBuiltinEffects();
    std::lock_guard<std::mutex> lock(gEffectMutex);
    const auto found = gEffectRegistry.find(id);
    if (found == gEffectRegistry.end()) return false;
    out = found->second;
    return true;
}

bool loadProjectEffectDefinitions(const json& state,
                                  std::unordered_map<std::string, EffectDefinition>& local,
                                  std::string& error)
{
    ensureBuiltinEffects();
    {
        std::lock_guard<std::mutex> lock(gEffectMutex);
        loadRegistryEffectsLocked();
    }
    if (!state.contains("objects") || !state["objects"].is_object()) return true;
    for (auto it = state["objects"].begin(); it != state["objects"].end(); ++it) {
        if (!it.value().is_object() || it.value().value("deleted", false)) continue;
        const std::string type = it.value().value("type", std::string());
        const json& props = it.value().value("properties", json::object());
        bool candidate = type == "effect_definition";
        json embedded;
        if (!candidate && parseEmbeddedObjectJson(props, embedded) &&
            (embedded.contains("effect_id") || embedded.contains("id")) &&
            (embedded.contains("kind") || embedded.contains("matrix") || embedded.contains("steps")))
            candidate = true;
        if (!candidate) continue;
        EffectDefinition def;
        if (!parseEffectDefinitionObject(it.value(), def, error)) {
            if (type == "effect_definition") return false;
            continue;
        }
        def.source = "lua_project_object";
        local[def.effectId] = def;
    }
    return true;
}

bool lookupEffectDefinition(const std::string& id,
                            const std::unordered_map<std::string, EffectDefinition>& local,
                            const std::unordered_map<std::string, EffectDefinition>& registry,
                            EffectDefinition& out)
{
    const std::string canonical = canonicalEffectOp(id);
    const auto localIt = local.find(id);
    if (localIt != local.end()) {
        out = localIt->second;
        return true;
    }
    const auto localCanonical = local.find(canonical);
    if (localCanonical != local.end()) {
        out = localCanonical->second;
        return true;
    }
    const auto registryIt = registry.find(id);
    if (registryIt != registry.end()) {
        out = registryIt->second;
        return true;
    }
    if (findEffectDefinition(canonical, out)) {
        out.effectId = canonical;
        return true;
    }
    return false;
}

// ── Composition model ─────────────────────────────────────────────────

struct Rect {
    double x = 0.0, y = 0.0, w = 1.0, h = 1.0;
};

Rect rectFromJson(const json& value)
{
    Rect rect;
    if (value.is_object()) {
        rect.x = value.value("x", 0.0);
        rect.y = value.value("y", 0.0);
        rect.w = value.value("w", 1.0);
        rect.h = value.value("h", 1.0);
    } else if (value.is_array() && value.size() >= 4) {
        rect.x = value[0].get<double>();
        rect.y = value[1].get<double>();
        rect.w = value[2].get<double>();
        rect.h = value[3].get<double>();
    }
    return rect;
}

struct RandomizeSpec {
    std::string param;
    double minValue = 0.0;
    double maxValue = 1.0;
    int intervalFrames = 1;
    std::uint64_t seed = 0;
};

struct EffectInstance {
    std::string instanceId;
    std::string effectId;
    json params = json::object();
    json randomizeJson = json::array();
    std::vector<RandomizeSpec> randomize;
    std::unordered_map<std::string, PropertyTrack> inlineTracks;
};

struct AudioLayerSpec {
    std::string id;
    std::string path;
    std::string assetId;
    int64_t startUs = 0;
    int64_t sourceStartUs = 0;
    int64_t durationUs = 0;
    double volume = 1.0;
    int64_t fadeInUs = 0;
    int64_t fadeOutUs = 0;
    Rational speed{1, 1};
};

struct LayerSpec {
    std::string id;
    std::string cameraId;
    std::string kind;
    int order = 0;
    int64_t startUs = 0;
    int64_t endUs = 0;
    Rect rect;
    Color color{0.0f, 0.0f, 0.0f, 1.0f};
    Color color2{0.0f, 0.0f, 0.0f, 1.0f};
    bool hasGradient = false;
    float opacity = 1.0f;
    std::string text;
    float fontSize = 16.0f;
    std::string sourcePath;
    std::string assetId;
    float fov = 70.0f;
    int64_t sourceStartUs = 0;
    Rational speed{1, 1};
    TimeRemap remap;
    bool hasRemap = false;
    std::vector<EffectInstance> effects;
};

struct Composition {
    int width = 1920;
    int height = 1080;
    Rational fps{60, 1};
    int64_t durationUs = 0;
    Color background{0.02f, 0.03f, 0.05f, 1.0f};
    std::vector<LayerSpec> layers;
    std::vector<AudioLayerSpec> audio;
};

bool parseRationalValue(const json& value, Rational& out)
{
    if (value.is_string()) return parseRational(value.get<std::string>(), out);
    if (value.is_number_integer()) {
        out = Rational(value.get<std::int64_t>(), 1);
        return true;
    }
    if (value.is_number_unsigned()) {
        const auto n = value.get<std::uint64_t>();
        if (n > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))
            return false;
        out = Rational(static_cast<std::int64_t>(n), 1);
        return true;
    }
    if (value.is_number_float()) {
        const double d = value.get<double>();
        if (!std::isfinite(d) || d <= 0.0) return false;
        out = Rational(static_cast<std::int64_t>(std::llround(d * 1000.0)), 1000);
        return true;
    }
    if (value.is_object() && value.contains("num") && value.contains("den") &&
        value["num"].is_number_integer() && value["den"].is_number_integer()) {
        try {
            out = Rational(value["num"].get<std::int64_t>(),
                           value["den"].get<std::int64_t>());
        } catch (...) {
            return false;
        }
        return true;
    }
    return false;
}

bool parseInlineKeyframes(const json& keyframes, const std::string& instanceId,
                          const std::string& param, PropertyTrack& out,
                          std::string& error)
{
    if (!keyframes.is_array()) {
        error = "inline keyframes must be an array";
        return false;
    }
    out = PropertyTrack{};
    out.target_id = instanceId;
    out.property = param;
    out.type = PropertyType::Scalar;
    for (std::size_t i = 0; i < keyframes.size(); ++i) {
        const json& item = keyframes[i];
        if (!item.is_object()) {
            error = "inline keyframe must be an object";
            return false;
        }
        PropertyKeyframe kf;
        kf.id = item.value("id", "kf_" + std::to_string(i));
        if (item.contains("time_us") && item["time_us"].is_number_integer())
            kf.time_us = item["time_us"].get<std::int64_t>();
        else if (item.contains("time") && item["time"].is_number())
            kf.time_us = static_cast<std::int64_t>(
                std::llround(item["time"].get<double>() * 1000000.0));
        else {
            error = "inline keyframe requires time_us";
            return false;
        }
        if (!item.contains("value") || !finiteNumberValue(item["value"])) {
            error = "inline keyframe requires finite numeric value";
            return false;
        }
        kf.value = item["value"];
        std::string interp = lowerString(item.value("interpolation", std::string("linear")));
        if (!parseInterpolationMode(interp, kf.interpolation)) {
            error = "unknown inline interpolation: " + interp;
            return false;
        }
        if (item.contains("custom_interpolator") && item["custom_interpolator"].is_string())
            kf.custom_interpolator = item["custom_interpolator"].get<std::string>();
        if (item.contains("bezier") && item["bezier"].is_object()) {
            const json& b = item["bezier"];
            kf.bezier.x1 = b.value("x1", 0.0);
            kf.bezier.y1 = b.value("y1", 0.0);
            kf.bezier.x2 = b.value("x2", 1.0);
            kf.bezier.y2 = b.value("y2", 1.0);
        }
        std::string validateError;
        if (!validatePropertyKeyframe(out.type, kf, &validateError)) {
            error = "invalid inline keyframe: " + validateError;
            return false;
        }
        if (!insertPropertyKeyframe(out, kf, false, &validateError)) {
            error = "inline keyframes conflict: " + validateError;
            return false;
        }
    }
    if (out.keyframes.empty()) {
        error = "inline keyframes cannot be empty";
        return false;
    }
    return true;
}

bool parseEffectInstanceJson(const json& item, const std::string& layerId,
                             int index, EffectInstance& out, std::string& error)
{
    if (!item.is_object()) {
        error = "effect instance must be an object";
        return false;
    }
    out = EffectInstance{};
    out.instanceId = item.value("instance_id", item.value("id",
        layerId + "_fx_" + std::to_string(index)));
    out.effectId = item.value("effect_id", item.value("effect", std::string()));
    if (out.effectId.empty()) {
        error = "effect instance requires effect_id";
        return false;
    }
    if (item.contains("params")) {
        if (!item["params"].is_object()) {
            error = "effect params must be an object";
            return false;
        }
        out.params = item["params"];
    }
    if (item.contains("randomize")) {
        const json& r = item["randomize"];
        if (r.is_object()) out.randomizeJson = json::array({r});
        else if (r.is_array()) out.randomizeJson = r;
        else {
            error = "effect randomize must be object or array";
            return false;
        }
        for (const auto& spec : out.randomizeJson) {
            if (!spec.is_object() || !spec.contains("param") || !spec["param"].is_string()) {
                error = "randomize entry requires param";
                return false;
            }
            RandomizeSpec rs;
            rs.param = spec["param"].get<std::string>();
            if (!finiteNumberValue(spec.value("min", json(0.0))) ||
                !finiteNumberValue(spec.value("max", json(1.0))) ||
                spec.value("max", 1.0) < spec.value("min", 0.0)) {
                error = "randomize min/max invalid";
                return false;
            }
            rs.minValue = spec.value("min", 0.0);
            rs.maxValue = spec.value("max", 1.0);
            rs.intervalFrames = std::clamp(spec.value("interval_frames", 1), 1, 3600);
            rs.seed = static_cast<std::uint64_t>(
                std::max<std::int64_t>(0, spec.value("seed", json(0)).get<std::int64_t>()));
            out.randomize.push_back(rs);
        }
    }
    if (item.contains("keyframes")) {
        if (!item["keyframes"].is_object()) {
            error = "effect keyframes must be an object";
            return false;
        }
        for (auto it = item["keyframes"].begin(); it != item["keyframes"].end(); ++it) {
            PropertyTrack track;
            if (!parseInlineKeyframes(it.value(), out.instanceId, it.key(), track, error))
                return false;
            out.inlineTracks[it.key()] = std::move(track);
        }
    }
    return true;
}

bool parseCompositionJson(const json& compJson, Composition& out, std::string& error)
{
    if (!compJson.is_object()) {
        error = "composition must be an object";
        return false;
    }
    out = Composition{};
    out.width = compJson.value("width", 1920);
    out.height = compJson.value("height", 1080);
    if (out.width < kMinDimension || out.width > kMaxDimension ||
        out.height < kMinDimension || out.height > kMaxDimension) {
        error = "composition dimensions out of supported range";
        return false;
    }
    if (compJson.contains("fps")) {
        if (!parseRationalValue(compJson["fps"], out.fps) ||
            out.fps.num <= 0 || out.fps.den <= 0) {
            error = "composition fps must be a positive rational";
            return false;
        }
    }
    if (out.fps.toDouble() > 1000.0) {
        error = "composition fps exceeds supported maximum 1000";
        return false;
    }
    if (!compJson.contains("duration_us") || !compJson["duration_us"].is_number_integer()) {
        error = "composition requires integer duration_us";
        return false;
    }
    out.durationUs = compJson["duration_us"].get<std::int64_t>();
    if (out.durationUs <= 0 || out.durationUs > kMaxDurationUs) {
        error = "composition duration_us out of supported range";
        return false;
    }
    if (compJson.contains("background"))
        out.background = colorFromJson(compJson["background"], out.background);

    if (!compJson.contains("layers") || !compJson["layers"].is_array()) {
        error = "composition requires layers array";
        return false;
    }
    if (compJson["layers"].size() > kMaxLayers) {
        error = "composition exceeds layer limit";
        return false;
    }
    int index = 0;
    for (const auto& item : compJson["layers"]) {
        if (!item.is_object()) {
            error = "composition layer must be an object";
            return false;
        }
        LayerSpec layer;
        layer.id = item.value("id", item.value("layer_id", std::string()));
        if (layer.id.empty()) {
            error = "composition layer requires id";
            return false;
        }
        layer.kind = lowerString(item.value("kind", std::string("solid")));
        if (item.contains("camera_id") && item["camera_id"].is_string())
            layer.cameraId = item["camera_id"].get<std::string>();
        if (layer.kind != "solid" && layer.kind != "image" &&
            layer.kind != "text" && layer.kind != "replay" &&
            layer.kind != "adjustment") {
            error = "unsupported layer kind: " + layer.kind;
            return false;
        }
        layer.order = item.value("z_order", item.value("order", index));
        layer.startUs = item.value("start_us", static_cast<int64_t>(0));
        layer.endUs = item.value("end_us", out.durationUs);
        if (layer.startUs < 0 || layer.endUs <= layer.startUs) {
            error = "layer " + layer.id + " has invalid time range";
            return false;
        }
        if (item.contains("rect")) layer.rect = rectFromJson(item["rect"]);
        if (!std::isfinite(layer.rect.x) || !std::isfinite(layer.rect.y) ||
            !std::isfinite(layer.rect.w) || !std::isfinite(layer.rect.h) ||
            layer.rect.w <= 0.0 || layer.rect.h <= 0.0) {
            error = "layer " + layer.id + " has invalid rect";
            return false;
        }
        if (item.contains("color")) layer.color = colorFromJson(item["color"], layer.color);
        if (item.contains("color2") || item.contains("gradient")) {
            const json& g = item.contains("gradient") ? item["gradient"] : item["color2"];
            layer.color2 = colorFromJson(g, layer.color);
            layer.hasGradient = true;
        }
        if (item.contains("opacity") && finiteNumberValue(item["opacity"]))
            layer.opacity = std::clamp(item["opacity"].get<float>(), 0.0f, 1.0f);
        if (item.contains("text") && item["text"].is_string())
            layer.text = item["text"].get<std::string>();
        if (item.contains("font_size") && finiteNumberValue(item["font_size"]))
            layer.fontSize = std::clamp(item["font_size"].get<float>(), 4.0f, 256.0f);
        if (item.contains("source_path") && item["source_path"].is_string())
            layer.sourcePath = item["source_path"].get<std::string>();
        else if (item.contains("path") && item["path"].is_string())
            layer.sourcePath = item["path"].get<std::string>();
        if (item.contains("asset_id") && item["asset_id"].is_string())
            layer.assetId = item["asset_id"].get<std::string>();
        if (item.contains("fov") && finiteNumberValue(item["fov"]))
            layer.fov = std::clamp(item["fov"].get<float>(), 10.0f, 170.0f);
        if (item.contains("source_start_us") && item["source_start_us"].is_number_integer())
            layer.sourceStartUs = item["source_start_us"].get<int64_t>();
        if (item.contains("speed")) {
            Rational speed;
            if (!parseRationalValue(item["speed"], speed) || speed.num <= 0 ||
                speed.den <= 0) {
                error = "layer " + layer.id + " has invalid speed rational";
                return false;
            }
            layer.speed = speed;
        }
        if (item.contains("remap") && item["remap"].is_array()) {
            for (const auto& seg : item["remap"]) {
                if (!seg.is_object()) {
                    error = "layer " + layer.id + " remap segment must be object";
                    return false;
                }
                Rational ts, te, ss, s0{1, 1}, s1{1, 1};
                if (!seg.contains("timeline_start") ||
                    !parseRationalValue(seg["timeline_start"], ts) ||
                    !seg.contains("timeline_end") ||
                    !parseRationalValue(seg["timeline_end"], te) ||
                    !seg.contains("source_start") ||
                    !parseRationalValue(seg["source_start"], ss)) {
                    error = "layer " + layer.id + " remap requires rational boundaries";
                    return false;
                }
                if (seg.contains("speed_start") && !parseRationalValue(seg["speed_start"], s0)) {
                    error = "layer " + layer.id + " invalid remap speed_start";
                    return false;
                }
                if (seg.contains("speed_end") && !parseRationalValue(seg["speed_end"], s1)) {
                    error = "layer " + layer.id + " invalid remap speed_end";
                    return false;
                }
                std::string remapError;
                if (!layer.remap.addSegment(ts, te, ss, s0, s1,
                        seg.value("freeze", false), &remapError)) {
                    error = remapError;
                    return false;
                }
            }
            if (!layer.remap.validate(&error)) return false;
            layer.hasRemap = true;
        }
        if (item.contains("effects")) {
            if (!item["effects"].is_array() ||
                item["effects"].size() > kMaxEffectsPerLayer) {
                error = "layer " + layer.id + " effects must be a bounded array";
                return false;
            }
            int fxIndex = 0;
            for (const auto& fxJson : item["effects"]) {
                EffectInstance fx;
                if (!parseEffectInstanceJson(fxJson, layer.id, fxIndex++, fx, error))
                    return false;
                layer.effects.push_back(std::move(fx));
            }
        }
        out.layers.push_back(std::move(layer));
        ++index;
    }
    std::stable_sort(out.layers.begin(), out.layers.end(),
        [](const LayerSpec& a, const LayerSpec& b) {
            if (a.order != b.order) return a.order < b.order;
            return a.id < b.id;
        });

    if (compJson.contains("audio")) {
        if (!compJson["audio"].is_array() ||
            compJson["audio"].size() > kMaxAudioLayers) {
            error = "composition audio must be a bounded array";
            return false;
        }
        int audioIndex = 0;
        for (const auto& item : compJson["audio"]) {
            if (!item.is_object()) {
                error = "audio layer must be an object";
                return false;
            }
            AudioLayerSpec layer;
            layer.id = item.value("id", "audio_" + std::to_string(audioIndex++));
            layer.path = item.value("path", item.value("source_path", std::string()));
            layer.assetId = item.value("asset_id", std::string());
            if (layer.path.empty() && layer.assetId.empty()) {
                error = "audio layer requires path or asset_id";
                return false;
            }
            layer.startUs = item.value("start_us", static_cast<int64_t>(0));
            layer.sourceStartUs = item.value("source_start_us", static_cast<int64_t>(0));
            layer.durationUs = item.value("duration_us", out.durationUs);
            if (layer.startUs < 0 || layer.durationUs <= 0) {
                error = "audio layer has invalid time range";
                return false;
            }
            layer.volume = item.value("volume", 1.0);
            if (!std::isfinite(layer.volume) || layer.volume < 0.0f || layer.volume > 4.0f) {
                error = "audio layer volume out of range";
                return false;
            }
            layer.fadeInUs = std::max<int64_t>(0, item.value("fade_in_us", 0));
            layer.fadeOutUs = std::max<int64_t>(0, item.value("fade_out_us", 0));
            if (item.contains("speed")) {
                Rational speed;
                if (!parseRationalValue(item["speed"], speed) || speed.num <= 0 ||
                    speed.den <= 0) {
                    error = "audio layer speed must be positive rational";
                    return false;
                }
                layer.speed = speed;
            }
            out.audio.push_back(std::move(layer));
        }
    }
    return true;
}

std::string resolveAssetPath(const json& state, const std::string& directPath,
                             const std::string& assetId)
{
    if (!directPath.empty()) return directPath;
    if (assetId.empty()) return {};
    if (state.contains("assets") && state["assets"].is_object() &&
        state["assets"].contains(assetId) &&
        state["assets"][assetId].is_object()) {
        const json& asset = state["assets"][assetId];
        const std::string path = asset.value("path", std::string());
        if (!path.empty()) return path;
    }
    if (state.contains("audio") && state["audio"].is_object() &&
        state["audio"].contains("assets") && state["audio"]["assets"].is_object() &&
        state["audio"]["assets"].contains(assetId) &&
        state["audio"]["assets"][assetId].is_object()) {
        const std::string path = state["audio"]["assets"][assetId].value("path", std::string());
        if (!path.empty()) return path;
    }
    if (state.contains("objects") && state["objects"].is_object()) {
        for (auto it = state["objects"].begin(); it != state["objects"].end(); ++it) {
            if (!it.value().is_object() || it.value().value("deleted", false)) continue;
            const std::string type = it.value().value("type", std::string());
            if (type != "media_asset" && type != "asset") continue;
            const json& props = it.value().value("properties", json::object());
            if (props.value("asset_id", it.key()) == assetId) {
                const std::string path = props.value("path", std::string());
                if (!path.empty()) return path;
            }
        }
    }
    return {};
}

void appendC08AudioClips(const json& state, Composition& comp)
{
    if (!comp.audio.empty()) return;
    if (!state.contains("audio") || !state["audio"].is_object() ||
        !state["audio"].contains("clips") || !state["audio"]["clips"].is_object())
        return;
    for (auto it = state["audio"]["clips"].begin(); it != state["audio"]["clips"].end(); ++it) {
        if (!it.value().is_object()) continue;
        const json& clip = it.value();
        const std::string assetId = clip.value("asset_id", std::string());
        const std::string path = resolveAssetPath(state, clip.value("path", std::string()), assetId);
        if (path.empty()) continue;
        AudioLayerSpec layer;
        layer.id = clip.value("clip_id", it.key());
        layer.assetId = assetId;
        layer.path = path;
        layer.startUs = clip.value("timeline_start_us", static_cast<int64_t>(0));
        const int64_t endUs = clip.value("timeline_end_us", layer.startUs + comp.durationUs);
        layer.sourceStartUs = clip.value("source_start_us", static_cast<int64_t>(0));
        layer.durationUs = std::max<int64_t>(1, endUs - layer.startUs);
        layer.volume = clip.value("volume", 1.0);
        layer.fadeInUs = std::max<int64_t>(0, clip.value("fade_in_us", static_cast<int64_t>(0)));
        layer.fadeOutUs = std::max<int64_t>(0, clip.value("fade_out_us", static_cast<int64_t>(0)));
        comp.audio.push_back(std::move(layer));
        if (comp.audio.size() >= kMaxAudioLayers) break;
    }
}

bool buildFallbackComposition(const json& state, json& compOut, std::string& error)
{
    // Derive a simple composition when a C07 project has only C01 timeline /
    // clip objects. Explicit c09_composition objects always take precedence.
    json settings = json::object();
    if (state.contains("objects") && state["objects"].is_object()) {
        for (auto it = state["objects"].begin(); it != state["objects"].end(); ++it) {
            if (!it.value().is_object() || it.value().value("deleted", false)) continue;
            const std::string type = it.value().value("type", std::string());
            const json& props = it.value().value("properties", json::object());
            if (type == "c09_export_settings" || it.key() == "c09_export_settings") {
                settings = props;
                json embedded;
                if (parseEmbeddedObjectJson(props, embedded)) settings = embedded;
                if (!settings.is_object()) settings = json::object();
                break;
            }
        }
    }
    int width = settings.value("width", 1920);
    int height = settings.value("height", 1080);
    std::string fps = settings.value("fps", std::string("60"));
    json layers = json::array();
    int64_t durationUs = 0;
    if (state.contains("timelines") && state["timelines"].is_object() &&
        !state["timelines"].empty()) {
        const json& tl = state["timelines"].begin().value();
        std::unordered_map<std::string, json> clipObjects;
        if (state.contains("objects") && state["objects"].is_object()) {
            for (auto it = state["objects"].begin(); it != state["objects"].end(); ++it) {
                if (!it.value().is_object() || it.value().value("deleted", false)) continue;
                if (it.value().value("type", std::string()) == "clip")
                    clipObjects[it.key()] = it.value().value("properties", json::object());
            }
        }
        if (tl.contains("tracks") && tl["tracks"].is_array()) {
            int order = 0;
            for (const auto& track : tl["tracks"]) {
                if (!track.is_object()) continue;
                const std::string kind = lowerString(track.value("kind", std::string("video")));
                if (kind == "audio") continue;
                if (!track.contains("clips") || !track["clips"].is_array()) continue;
                for (const auto& clip : track["clips"]) {
                    if (!clip.is_object()) continue;
                    const std::string clipId = clip.value("id", std::string());
                    int64_t start = clip.value("timeline_start_us", static_cast<int64_t>(0));
                    int64_t end = clip.value("timeline_end_us", static_cast<int64_t>(0));
                    if (end <= start) continue;
                    durationUs = std::max(durationUs, end);
                    json layer = {
                        {"id", clipId.empty() ? "clip_" + std::to_string(order) : clipId},
                        {"kind", kind == "adjustment" ? "adjustment" : "replay"},
                        {"z_order", order++},
                        {"start_us", start},
                        {"end_us", end},
                        {"rect", {{"x", 0.0}, {"y", 0.0}, {"w", 1.0}, {"h", 1.0}}}};
                    const auto found = clipObjects.find(clipId);
                    if (found != clipObjects.end()) {
                        const json& props = found->second;
                        std::string path = props.value("source_path", props.value("path", std::string()));
                        if (path.empty())
                            path = resolveAssetPath(state, "", props.value("source_id", std::string()));
                        const std::string titleText = props.value("title", props.value("text", std::string()));
                        if (!titleText.empty() &&
                            (kind == "text" || kind == "title" || props.contains("title") || props.contains("text"))) {
                            layer["kind"] = "text";
                            layer["text"] = titleText;
                            layer["font_size"] = props.value("font_size", props.value("fontSize", 24.0));
                            layer["color"] = props.value("color", json{{"r", 1.0}, {"g", 0.94}, {"b", 0.5}, {"a", 1.0}});
                        } else if (!path.empty()) {
                            const std::string ext = extensionOf(path);
                            if (ext == ".png" || ext == ".jpg" || ext == ".jpeg") layer["kind"] = "image";
                            else if (ext == ".wav" || ext == ".mp3" || ext == ".flac" || ext == ".ogg")
                                layer["kind"] = "audio";
                            if (layer["kind"] == "audio") continue;
                            layer["source_path"] = path;
                        }
                    }
                    layers.push_back(std::move(layer));
                }
            }
        }
    }
    if (durationUs <= 0) {
        error = "composition-missing: project has no c09_composition or timeline content";
        return false;
    }
    compOut = {
        {"width", width}, {"height", height}, {"fps", fps},
        {"duration_us", durationUs},
        {"background", {{"r", 0.02}, {"g", 0.03}, {"b", 0.05}, {"a", 1.0}}},
        {"layers", layers}, {"audio", json::array()}};
    return true;
}

bool loadProjectComposition(const std::string& projectId, ProjectQuery& queryOut,
                            Composition& composition, json& stateOut,
                            json& compositionJsonOut, std::string& error)
{
    queryOut = CreativeKernel::instance().queryProject(projectId, "main");
    if (!queryOut.found) {
        error = queryOut.error.empty() ? "project-not-found" : queryOut.error;
        return false;
    }
    stateOut = json::parse(queryOut.state_json, nullptr, false);
    if (stateOut.is_discarded() || !stateOut.is_object()) {
        error = "project state is invalid JSON";
        return false;
    }
    json compJson;
    bool found = false;
    extractCompositionJsonFromState(stateOut, compJson, found);
    if (!found) {
        if (!buildFallbackComposition(stateOut, compJson, error)) return false;
    }
    compositionJsonOut = compJson;
    if (!parseCompositionJson(compJson, composition, error)) return false;
    appendC08AudioClips(stateOut, composition);
    return true;
}

// ── WAV/audio helpers ─────────────────────────────────────────────────

struct WavData {
    int sampleRate = 0;
    int channels = 0;
    int bits = 16;
    std::vector<int16_t> pcm;
};

std::uint16_t readLe16(const unsigned char* p)
{
    return static_cast<std::uint16_t>(p[0] | (p[1] << 8));
}
std::uint32_t readLe32(const unsigned char* p)
{
    return static_cast<std::uint32_t>(p[0] | (p[1] << 8) | (p[2] << 16) | (p[3] << 24));
}

bool parseWavBytes(const std::string& bytes, WavData& out, std::string& error)
{
    if (bytes.size() < 44 || std::memcmp(bytes.data(), "RIFF", 4) != 0 ||
        std::memcmp(bytes.data() + 8, "WAVE", 4) != 0) {
        error = "invalid WAV header";
        return false;
    }
    const unsigned char* p = reinterpret_cast<const unsigned char*>(bytes.data());
    std::size_t offset = 12;
    std::uint16_t format = 0, channels = 0, bits = 0, blockAlign = 0;
    std::uint32_t rate = 0, dataSize = 0;
    bool haveFmt = false, haveData = false;
    const std::size_t dataStartLimit = bytes.size();
    while (offset + 8 <= bytes.size()) {
        const unsigned char* chunk = p + offset;
        const std::uint32_t size = readLe32(chunk + 4);
        const std::size_t payload = offset + 8;
        if (payload + size > bytes.size()) {
            error = "truncated WAV chunk";
            return false;
        }
        if (std::memcmp(chunk, "fmt ", 4) == 0) {
            if (size < 16) {
                error = "WAV fmt chunk too short";
                return false;
            }
            format = readLe16(p + payload);
            channels = readLe16(p + payload + 2);
            rate = readLe32(p + payload + 4);
            blockAlign = readLe16(p + payload + 12);
            bits = readLe16(p + payload + 14);
            haveFmt = true;
        } else if (std::memcmp(chunk, "data", 4) == 0) {
            dataSize = size;
            haveData = true;
            const std::size_t dataOffset = payload;
            if (format != 1 || bits != 16 || channels == 0 || channels > 2 ||
                rate == 0 || rate > 192000) {
                error = "unsupported WAV format (requires PCM s16le mono/stereo)";
                return false;
            }
            if (blockAlign == 0) blockAlign = static_cast<std::uint16_t>(channels * 2);
            if (dataSize % blockAlign != 0) {
                error = "truncated WAV data";
                return false;
            }
            const std::size_t sampleCount = dataSize / sizeof(int16_t);
            out.sampleRate = static_cast<int>(rate);
            out.channels = channels;
            out.bits = bits;
            out.pcm.resize(sampleCount);
            std::memcpy(out.pcm.data(), p + dataOffset, dataSize);
            break;
        }
        offset = payload + size + (size & 1u);
    }
    if (!haveFmt || !haveData) {
        error = "WAV missing fmt or data chunk";
        return false;
    }
    (void)dataStartLimit;
    return true;
}

bool writeWavFile(const std::string& path, const std::vector<int16_t>& samples,
                  std::uint32_t sampleRate, std::uint16_t channels,
                  std::string& error)
{
    const std::uint32_t dataBytes = static_cast<std::uint32_t>(
        samples.size() * sizeof(int16_t));
    const std::uint32_t riffSize = 36 + dataBytes;
    std::string bytes;
    bytes.reserve(44 + dataBytes);
    auto append32 = [&](std::uint32_t v) {
        bytes.push_back(static_cast<char>(v & 0xFF));
        bytes.push_back(static_cast<char>((v >> 8) & 0xFF));
        bytes.push_back(static_cast<char>((v >> 16) & 0xFF));
        bytes.push_back(static_cast<char>((v >> 24) & 0xFF));
    };
    auto append16 = [&](std::uint16_t v) {
        bytes.push_back(static_cast<char>(v & 0xFF));
        bytes.push_back(static_cast<char>((v >> 8) & 0xFF));
    };
    bytes.append("RIFF", 4);
    append32(riffSize);
    bytes.append("WAVE", 4);
    bytes.append("fmt ", 4);
    append32(16);
    append16(1);
    append16(channels);
    append32(sampleRate);
    append32(sampleRate * channels * 2);
    append16(static_cast<std::uint16_t>(channels * 2));
    append16(16);
    bytes.append("data", 4);
    append32(dataBytes);
    if (dataBytes > 0)
        bytes.append(reinterpret_cast<const char*>(samples.data()), dataBytes);
    return writeTextFileAtomic(path, bytes, error);
}

struct AudioPCM {
    int sampleRate = 0;
    int channels = 0;
    std::vector<int16_t> pcm;
};

bool loadAudioForMix(const std::string& path, AudioPCM& out, std::string& error)
{
    if (extensionOf(path) == ".wav") {
        std::string bytes;
        if (!readTextFile(path, bytes, error)) return false;
        WavData wav;
        if (!parseWavBytes(bytes, wav, error)) return false;
        out.sampleRate = wav.sampleRate;
        out.channels = wav.channels;
        out.pcm = std::move(wav.pcm);
        return true;
    }
    std::vector<int16_t> pcm;
    std::uint32_t rate = 0, channels = 0;
    if (!decodeAudioToPCM(path, pcm, rate, channels, static_cast<uint32_t>(kAudioRate),
                          static_cast<uint32_t>(kAudioChannels)) || pcm.empty()) {
        error = "audio decode failed: " + path;
        return false;
    }
    out.sampleRate = static_cast<int>(rate);
    out.channels = static_cast<int>(channels);
    out.pcm = std::move(pcm);
    return true;
}

// ── Real 3D replay provider frame storage (R-C09-REAL3D-01) ─────────────
// Frames come only from ReplayFrameProvider/real engine rendering. No legacy
// replay JSON or diagnostic placeholder painter exists in production paths.

struct ReplayProviderImage {
    int w = 0;
    int h = 0;
    std::vector<std::uint8_t> rgb; // RGB24 top-down
    nlohmann::json meta = nlohmann::json::object();
    bool ready() const { return w > 0 && h > 0 && rgb.size() >= static_cast<std::size_t>(w) * h * 3; }
};

// ── Prepared media, rendering and effects ─────────────────────────────

struct PreparedMedia {
    std::unordered_map<std::string, ImageRGBA> images;
    std::unordered_map<std::string, nlohmann::json> replayDescribe;
    std::unordered_map<std::string, std::string> replayHashes;
    std::unordered_map<std::string, ReplayProviderImage> replayFrames;
    std::unordered_map<std::string, nlohmann::json> replayFrameMeta;
    std::unordered_map<std::string, AudioPCM> audio;
    std::unordered_map<std::string, EffectDefinition> projectEffects;
    std::unordered_map<std::string, EffectDefinition> registryEffects;
    std::vector<std::string> replayIds;
    FrameBuffer layerScratch;
};

bool prepareProjectEffects(const json& state, PreparedMedia& media, std::string& error)
{
    ensureBuiltinEffects();
    {
        std::lock_guard<std::mutex> lock(gEffectMutex);
        loadRegistryEffectsLocked();
        for (const auto& entry : gEffectRegistry) {
            if (entry.second.kind != "builtin") media.registryEffects[entry.first] = entry.second;
        }
    }
    if (!loadProjectEffectDefinitions(state, media.projectEffects, error))
        return false;
    for (const auto& entry : media.projectEffects) {
        emitC09("creative.effect.registered", "registered",
                {{"effect_id", entry.second.effectId},
                 {"name", entry.second.name},
                 {"kind", entry.second.kind},
                 {"source", entry.second.source},
                 {"description", entry.second.description}}, entry.second.effectId);
    }
    return true;
}

void emitMissingMedia(const std::string& projectId, const std::string& layerId,
                      const std::string& sourceHash, const std::string& reason)
{
    emitC09("video_editor.media.missing", reason.c_str(),
            {{"project_id", projectId}, {"clip_id", layerId}, {"layer_id", layerId},
             {"source_hash", sourceHash}, {"reason", reason}}, projectId);
}

bool prepareCompositionMedia(const std::string& projectId, const Composition& comp,
                             const json& state, PreparedMedia& media,
                             std::string& reasonCode, std::string& error,
                             std::string* missingLayer = nullptr)
{
    media = PreparedMedia{};
    if (!prepareProjectEffects(state, media, error)) {
        reasonCode = "effect-invalid";
        return false;
    }
    for (const auto& layer : comp.layers) {
        if (layer.kind == "adjustment" || layer.kind == "solid" || layer.kind == "text")
            continue;
        const std::string path = resolveAssetPath(state, layer.sourcePath, layer.assetId);
        if (path.empty() || !fs::is_regular_file(path)) {
            reasonCode = "media-missing";
            error = "missing media for layer " + layer.id + ": " +
                    (path.empty() ? "(no path)" : path);
            if (missingLayer) *missingLayer = layer.id;
            emitMissingMedia(projectId, layer.id, "", "source_missing");
            return false;
        }
        const std::string hash = fileSha256(path);
        if (layer.kind == "image") {
            if (!media.images.count(path)) {
                ImageRGBA image;
                std::string decodeError;
                if (!loadImageFile(path, image, decodeError)) {
                    reasonCode = "media-decode-failed";
                    error = decodeError;
                    if (missingLayer) *missingLayer = layer.id;
                    emitMissingMedia(projectId, layer.id, hash, "image_decode_failed");
                    return false;
                }
                media.images[path] = std::move(image);
            }
        } else if (layer.kind == "replay") {
            if (!media.replayDescribe.count(path)) {
                // Production replay layers require a verified C05 schema-v2
                // recording and C06 worker-safe reconstruction. Legacy replay
                // JSON is rejected explicitly; there is no placeholder fallback.
                json describe;
                std::string describeError;
                if (!ReplayWorld::describeRecording(path, describe, describeError)) {
                    reasonCode = "source-invalid";
                    error = "verified C05 schema-v2 recording required for replay layer " +
                            layer.id + " (" + path + "): " +
                            (describeError.empty() ? "source rejected" : describeError);
                    if (missingLayer) *missingLayer = layer.id;
                    emitMissingMedia(projectId, layer.id, hash, "source_invalid");
                    return false;
                }
                media.replayDescribe[path] = std::move(describe);
                media.replayHashes[path] = hash;
                media.replayIds.push_back(layer.id + ":" + hash.substr(0, 16));
            }
        }
    }
    for (const auto& audio : comp.audio) {
        const std::string path = resolveAssetPath(state, audio.path, audio.assetId);
        if (path.empty() || !fs::is_regular_file(path)) {
            reasonCode = "media-missing";
            error = "missing audio media for " + audio.id + ": " +
                    (path.empty() ? "(no path)" : path);
            if (missingLayer) *missingLayer = audio.id;
            emitMissingMedia(projectId, audio.id, "", "source_missing");
            return false;
        }
        if (!media.audio.count(path)) {
            AudioPCM pcm;
            std::string decodeError;
            if (!loadAudioForMix(path, pcm, decodeError)) {
                reasonCode = "media-decode-failed";
                error = decodeError;
                if (missingLayer) *missingLayer = audio.id;
                emitMissingMedia(projectId, audio.id, fileSha256(path), "audio_decode_failed");
                return false;
            }
            media.audio[path] = std::move(pcm);
        }
    }
    for (const auto& layer : comp.layers) {
        for (const auto& fx : layer.effects) {
            EffectDefinition def;
            if (!lookupEffectDefinition(fx.effectId, media.projectEffects,
                                        media.registryEffects, def)) {
                reasonCode = "effect-unknown";
                error = "unknown effect definition: " + fx.effectId;
                return false;
            }
        }
    }
    return true;
}

double defaultParamForEffect(const std::string& effectId, const std::string& param)
{
    const std::string op = canonicalEffectOp(effectId);
    if (op == "brightness" || op == "contrast" || op == "saturation" ||
        op == "gamma" || op == "hue")
        return (op == "brightness" || op == "contrast" || op == "saturation" ||
                op == "gamma") ? 1.0 : 0.0;
    if (op == "monochrome" || op == "invert")
        return (param == "strength" || param == "amount" || param == "level") ? 1.0 : 0.0;
    if (op == "vignette")
        return param == "strength" ? 0.35 : (param == "radius" ? 0.75 : (param == "softness" ? 0.35 : 0.0));
    if (op == "chromatic_aberration") return param == "amount" ? 0.1 : 0.0;
    if (op == "lens_distortion")
        return param == "amount" ? 0.2 : (param == "zoom" ? 1.0 : 0.0);
    if (op == "pixelate") return param == "size" ? 8.0 : (param == "amount" ? 0.0 : 0.0);
    if (op == "posterize") return param == "levels" ? 8.0 : 0.0;
    if (op == "motion_blur")
        return param == "length" ? 0.02 : (param == "samples" ? 5.0 : (param == "angle" ? 0.0 : 0.0));
    if (op == "blur") return param == "radius" ? 2.0 : 0.0;
    if (op == "grain") return param == "strength" ? 0.04 : 0.0;
    if (param == "strength" || param == "level" || param == "amount") return 1.0;
    return 0.0;
}

std::uint64_t splitmix64(std::uint64_t x)
{
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

double randomUniform(std::uint64_t seed, const std::string& key, int bucket,
                     double minValue, double maxValue)
{
    std::uint64_t h = seed;
    for (unsigned char ch : key) h = splitmix64(h ^ ch);
    h = splitmix64(h ^ static_cast<std::uint64_t>(bucket));
    const double u = static_cast<double>(h >> 11) * (1.0 / 9007199254740992.0);
    return minValue + (maxValue - minValue) * u;
}

struct RenderEventContext {
    std::string jobId;
    std::string previewId;
    std::string projectId;
    bool emitEffectApplied = false;
    bool emitParameterEvents = false;
    int frameIndex = 0;
    int totalFrames = 1;
};

struct EvalParam {
    double value = 0.0;
    bool keyframed = false;
    bool randomized = false;
    std::string interpolation = "constant";
};

std::string interpolationAtKey(const PropertyTrack& track, int64_t timeUs)
{
    if (track.keyframes.empty()) return "constant";
    const PropertyKeyframe* chosen = &track.keyframes.front();
    for (const auto& kf : track.keyframes) {
        if (kf.time_us <= timeUs) chosen = &kf;
        if (kf.time_us == timeUs) break;
    }
    return interpolationModeName(chosen->interpolation);
}

EvalParam evaluateEffectParam(const EffectInstance& fx, const std::string& param,
                              const json& state, int64_t timeUs, int frameIndex)
{
    EvalParam out;
    const json& baseParams = fx.params;
    if (baseParams.is_object() && baseParams.contains(param))
        out.value = jsonNumber(baseParams[param], defaultParamForEffect(fx.effectId, param));
    else
        out.value = defaultParamForEffect(fx.effectId, param);

    const PropertyTrack* track = nullptr;
    const auto inlineIt = fx.inlineTracks.find(param);
    if (inlineIt != fx.inlineTracks.end()) track = &inlineIt->second;
    if (!track && state.contains("properties") && state["properties"].is_object()) {
        const json& props = state["properties"];
        const std::string key = propertyTrackKey(fx.instanceId, param);
        auto it = props.find(key);
        if (it == props.end()) it = props.find(propertyTrackKey(fx.instanceId, "param." + param));
        if (it != props.end()) {
            static thread_local std::unordered_map<std::string, PropertyTrack> cache;
            const std::string cacheKey = fx.instanceId + "/" + param + "/" +
                std::to_string(it->dump().size()) + "/" + bytesSha256(it->dump());
            auto cached = cache.find(cacheKey);
            if (cached == cache.end()) {
                PropertyTrack parsedTrack;
                std::string err;
                if (PropertyTrack::fromJson(*it, parsedTrack, &err) && parsedTrack.validate(&err)) {
                    cached = cache.emplace(cacheKey, std::move(parsedTrack)).first;
                }
            }
            if (cached != cache.end()) track = &cached->second;
        }
    }
    if (track) {
        CustomInterpolationFn custom = [](const json& from, const json& to, double t,
                                          const std::string& id) {
            json value;
            std::string error;
            if (!applyValidatedCustomInterpolator(id, from, to, t, value, &error))
                throw std::runtime_error(error);
            return value;
        };
        json evaluated;
        std::string evalError;
        try {
            if (evaluatePropertyTrack(*track, timeUs, evaluated, &custom, &evalError) &&
                evaluated.is_number()) {
                out.value = evaluated.get<double>();
                out.keyframed = true;
                out.interpolation = interpolationAtKey(*track, timeUs);
            }
        } catch (...) {
            // Bounded failure keeps base parameter; validation occurred at import.
        }
    }
    if (!out.keyframed) {
        for (const auto& spec : fx.randomize) {
            if (spec.param != param) continue;
            const int bucket = spec.intervalFrames > 0
                ? (frameIndex / spec.intervalFrames) : frameIndex;
            out.value = randomUniform(spec.seed, spec.param, bucket,
                                      spec.minValue, spec.maxValue);
            out.randomized = true;
            out.interpolation = "randomized";
            break;
        }
    }
    return out;
}

bool isSampleFrame(const RenderEventContext& ev, int frameIndex, int totalFrames)
{
    if (!ev.emitParameterEvents && !ev.emitEffectApplied) return false;
    if (ev.previewId.size()) return true;
    if (frameIndex == 0) return true;
    const int mid = std::max(0, totalFrames / 2);
    return frameIndex == mid || frameIndex == totalFrames - 1;
}

void sampleSourcePixel(const FrameBuffer& buf, float fx, float fy, float* out)
{
    const int x = std::clamp(static_cast<int>(std::llround(fx)), 0, buf.w - 1);
    const int y = std::clamp(static_cast<int>(std::llround(fy)), 0, buf.h - 1);
    const float* p = buf.pixel(x, y);
    out[0] = p[0]; out[1] = p[1]; out[2] = p[2]; out[3] = p[3];
}

bool applyBuiltinEffect(FrameBuffer& buf, const std::string& rawId,
                        const std::unordered_map<std::string, double>& params,
                        int frameIndex, float timeSeconds)
{
    const std::string id = canonicalEffectOp(rawId);
    auto value = [&](const char* key, double fallback) {
        auto it = params.find(key);
        return it == params.end() ? fallback : it->second;
    };
    if (id == "brightness") {
        const float level = static_cast<float>(value("level", 1.0));
        for (std::size_t i = 0; i < buf.rgba.size(); i += 4) {
            buf.rgba[i] = clamp01(buf.rgba[i] * level);
            buf.rgba[i + 1] = clamp01(buf.rgba[i + 1] * level);
            buf.rgba[i + 2] = clamp01(buf.rgba[i + 2] * level);
        }
        return true;
    }
    if (id == "contrast") {
        const float level = static_cast<float>(value("level", 1.0));
        for (std::size_t i = 0; i < buf.rgba.size(); i += 4) {
            for (int c = 0; c < 3; ++c)
                buf.rgba[i + c] = clamp01((buf.rgba[i + c] - 0.5f) * level + 0.5f);
        }
        return true;
    }
    if (id == "saturation") {
        const float level = static_cast<float>(value("level", 1.0));
        for (std::size_t i = 0; i < buf.rgba.size(); i += 4) {
            const float lum = 0.2126f * buf.rgba[i] + 0.7152f * buf.rgba[i + 1] +
                              0.0722f * buf.rgba[i + 2];
            buf.rgba[i] = clamp01(lum + (buf.rgba[i] - lum) * level);
            buf.rgba[i + 1] = clamp01(lum + (buf.rgba[i + 1] - lum) * level);
            buf.rgba[i + 2] = clamp01(lum + (buf.rgba[i + 2] - lum) * level);
        }
        return true;
    }
    if (id == "monochrome") {
        const float strength = clamp01(static_cast<float>(
            value("strength", value("amount", value("level", 1.0)))));
        for (std::size_t i = 0; i < buf.rgba.size(); i += 4) {
            const float lum = 0.2126f * buf.rgba[i] + 0.7152f * buf.rgba[i + 1] +
                              0.0722f * buf.rgba[i + 2];
            for (int c = 0; c < 3; ++c)
                buf.rgba[i + c] = clamp01(buf.rgba[i + c] + (lum - buf.rgba[i + c]) * strength);
        }
        return true;
    }
    if (id == "invert") {
        const float strength = clamp01(static_cast<float>(
            value("strength", value("amount", value("level", 1.0)))));
        for (std::size_t i = 0; i < buf.rgba.size(); i += 4) {
            for (int c = 0; c < 3; ++c)
                buf.rgba[i + c] = clamp01(buf.rgba[i + c] + (1.0f - buf.rgba[i + c]) * strength);
        }
        return true;
    }
    if (id == "gamma") {
        const float inv = 1.0f / std::max(0.05f, static_cast<float>(value("level", 1.0)));
        for (std::size_t i = 0; i < buf.rgba.size(); i += 4)
            for (int c = 0; c < 3; ++c)
                buf.rgba[i + c] = std::pow(clamp01(buf.rgba[i + c]), inv);
        return true;
    }
    if (id == "hue") {
        const float angle = static_cast<float>(value("angle", value("degrees", 0.0)) *
                                              3.14159265358979323846 / 180.0);
        const float cs = std::cos(angle), sn = std::sin(angle);
        const float m[9] = {
            0.213f + cs * 0.787f - sn * 0.213f, 0.715f - cs * 0.715f - sn * 0.715f, 0.072f - cs * 0.072f + sn * 0.928f,
            0.213f - cs * 0.213f + sn * 0.143f, 0.715f + cs * 0.285f + sn * 0.140f, 0.072f - cs * 0.072f - sn * 0.283f,
            0.213f - cs * 0.213f - sn * 0.787f, 0.715f - cs * 0.715f + sn * 0.715f, 0.072f + cs * 0.928f + sn * 0.072f};
        for (std::size_t i = 0; i < buf.rgba.size(); i += 4) {
            const float r = buf.rgba[i], g = buf.rgba[i + 1], b = buf.rgba[i + 2];
            buf.rgba[i] = clamp01(m[0] * r + m[1] * g + m[2] * b);
            buf.rgba[i + 1] = clamp01(m[3] * r + m[4] * g + m[5] * b);
            buf.rgba[i + 2] = clamp01(m[6] * r + m[7] * g + m[8] * b);
        }
        return true;
    }
    if (id == "vignette") {
        const float strength = clamp01(static_cast<float>(value("strength", 0.35)));
        const float radius = static_cast<float>(value("radius", 0.75));
        const float softness = std::max(0.01f, static_cast<float>(value("softness", 0.35)));
        const float cx = (buf.w - 1) * 0.5f, cy = (buf.h - 1) * 0.5f;
        const float norm = std::sqrt(cx * cx + cy * cy);
        for (int y = 0; y < buf.h; ++y) {
            for (int x = 0; x < buf.w; ++x) {
                const float dx = (x - cx) / norm, dy = (y - cy) / norm;
                const float d = std::sqrt(dx * dx + dy * dy);
                float t = std::clamp((d - radius) / softness, 0.0f, 1.0f);
                t = t * t * (3.0f - 2.0f * t);
                const float factor = 1.0f - strength * t;
                float* p = buf.pixel(x, y);
                p[0] *= factor; p[1] *= factor; p[2] *= factor;
            }
        }
        return true;
    }
    if (id == "chromatic_aberration") {
        const float amount = std::max(0.0f, static_cast<float>(value("amount", 0.1)));
        const float shift = amount * std::min(buf.w, buf.h) * 0.08f;
        const FrameBuffer source = buf;
        const float cx = (buf.w - 1) * 0.5f, cy = (buf.h - 1) * 0.5f;
        for (int y = 0; y < buf.h; ++y) {
            for (int x = 0; x < buf.w; ++x) {
                const float dx = (x - cx) / std::max(1.0f, cx);
                const float dy = (y - cy) / std::max(1.0f, cy);
                const float len = std::sqrt(dx * dx + dy * dy);
                if (len < 1e-6f) continue;
                const float ox = dx / len * shift, oy = dy / len * shift;
                float rp[4], bp[4];
                sampleSourcePixel(source, x + ox, y + oy, rp);
                sampleSourcePixel(source, x - ox, y - oy, bp);
                float* p = buf.pixel(x, y);
                p[0] = clamp01(rp[0]);
                p[2] = clamp01(bp[2]);
            }
        }
        return true;
    }
    if (id == "lens_distortion") {
        const float amount = std::max(0.0f, static_cast<float>(value("amount", 0.2)));
        const float zoom = std::max(0.1f, static_cast<float>(value("zoom", 1.0)));
        const FrameBuffer source = buf;
        const float cx = (buf.w - 1) * 0.5f, cy = (buf.h - 1) * 0.5f;
        for (int y = 0; y < buf.h; ++y) {
            for (int x = 0; x < buf.w; ++x) {
                const float nx = (x - cx) / std::max(1.0f, cx);
                const float ny = (y - cy) / std::max(1.0f, cy);
                const float r2 = nx * nx + ny * ny;
                const float factor = (1.0f + amount * r2) / zoom;
                float sp[4];
                sampleSourcePixel(source, cx + (x - cx) * factor,
                                  cy + (y - cy) * factor, sp);
                float* p = buf.pixel(x, y);
                p[0] = sp[0]; p[1] = sp[1]; p[2] = sp[2]; p[3] = sp[3];
            }
        }
        return true;
    }
    if (id == "pixelate") {
        double blockValue = value("size", 8.0);
        if (blockValue <= 0.0 && params.find("amount") != params.end())
            blockValue = std::max(1.0, value("amount", 0.0) * std::min(buf.w, buf.h));
        const int block = std::clamp(static_cast<int>(std::llround(blockValue)), 1, 256);
        for (int by = 0; by < buf.h; by += block) {
            for (int bx = 0; bx < buf.w; bx += block) {
                const int sx = std::min(buf.w - 1, bx + block / 2);
                const int sy = std::min(buf.h - 1, by + block / 2);
                const float* src = buf.pixel(sx, sy);
                const float r = src[0], g = src[1], b = src[2], a = src[3];
                for (int y = by; y < std::min(buf.h, by + block); ++y)
                    for (int x = bx; x < std::min(buf.w, bx + block); ++x) {
                        float* p = buf.pixel(x, y);
                        p[0] = r; p[1] = g; p[2] = b; p[3] = a;
                    }
            }
        }
        return true;
    }
    if (id == "posterize") {
        const int levels = std::clamp(static_cast<int>(std::llround(value("levels", 8.0))), 2, 64);
        for (std::size_t i = 0; i < buf.rgba.size(); i += 4)
            for (int c = 0; c < 3; ++c)
                buf.rgba[i + c] = std::round(clamp01(buf.rgba[i + c]) * (levels - 1)) / (levels - 1);
        return true;
    }
    if (id == "motion_blur") {
        const float lengthValue = static_cast<float>(value("length", 0.02));
        const float lengthPx = lengthValue < 1.0f
            ? lengthValue * buf.w : lengthValue;
        const int samples = std::clamp(static_cast<int>(std::llround(value("samples", 5.0))), 1, 32);
        const float angle = static_cast<float>(value("angle", 0.0) * 3.14159265358979323846 / 180.0);
        const float dx = std::cos(angle), dy = std::sin(angle);
        const FrameBuffer source = buf;
        for (int y = 0; y < buf.h; ++y) {
            for (int x = 0; x < buf.w; ++x) {
                float acc[4] = {0, 0, 0, 0};
                for (int s = 0; s < samples; ++s) {
                    const float t = samples <= 1 ? 0.0f
                        : (static_cast<float>(s) / (samples - 1) - 0.5f);
                    float sp[4];
                    sampleSourcePixel(source, x + dx * lengthPx * t,
                                      y + dy * lengthPx * t, sp);
                    for (int c = 0; c < 4; ++c) acc[c] += sp[c];
                }
                float* p = buf.pixel(x, y);
                for (int c = 0; c < 4; ++c) p[c] = acc[c] / samples;
            }
        }
        return true;
    }
    if (id == "blur") {
        const int radius = std::clamp(static_cast<int>(std::llround(value("radius", 2.0))), 1, 12);
        FrameBuffer temp = buf;
        for (int y = 0; y < buf.h; ++y) {
            for (int x = 0; x < buf.w; ++x) {
                float acc[4] = {0, 0, 0, 0};
                int count = 0;
                for (int ox = -radius; ox <= radius; ++ox) {
                    const int sx = std::clamp(x + ox, 0, buf.w - 1);
                    const float* p = buf.pixel(sx, y);
                    for (int c = 0; c < 4; ++c) acc[c] += p[c];
                    ++count;
                }
                float* p = temp.pixel(x, y);
                for (int c = 0; c < 4; ++c) p[c] = acc[c] / count;
            }
        }
        for (int y = 0; y < buf.h; ++y) {
            for (int x = 0; x < buf.w; ++x) {
                float acc[4] = {0, 0, 0, 0};
                int count = 0;
                for (int oy = -radius; oy <= radius; ++oy) {
                    const int sy = std::clamp(y + oy, 0, buf.h - 1);
                    const float* p = temp.pixel(x, sy);
                    for (int c = 0; c < 4; ++c) acc[c] += p[c];
                    ++count;
                }
                float* p = buf.pixel(x, y);
                for (int c = 0; c < 4; ++c) p[c] = acc[c] / count;
            }
        }
        return true;
    }
    if (id == "grain") {
        const float strength = static_cast<float>(value("strength", 0.04));
        const std::uint64_t seed = static_cast<std::uint64_t>(
            std::max(0.0, value("seed", 1.0)));
        const int frameBucket = static_cast<int>(timeSeconds * 60.0f);
        for (int y = 0; y < buf.h; ++y) {
            for (int x = 0; x < buf.w; ++x) {
                const float n = static_cast<float>(randomUniform(
                    seed, "grain:" + std::to_string(x) + ":" + std::to_string(y),
                    frameBucket, -1.0, 1.0));
                float* p = buf.pixel(x, y);
                p[0] = clamp01(p[0] + n * strength);
                p[1] = clamp01(p[1] + n * strength);
                p[2] = clamp01(p[2] + n * strength);
            }
        }
        return true;
    }
    (void)frameIndex;
    return false;
}

void applyColorMatrixEffect(FrameBuffer& buf, const EffectDefinition& def,
                            const std::unordered_map<std::string, double>& params)
{
    const float strength = clamp01(static_cast<float>(
        params.count("strength") ? params.at("strength") : 1.0));
    const auto& m = def.matrix;
    if (m.size() != 12) return;
    for (std::size_t i = 0; i < buf.rgba.size(); i += 4) {
        const float r = buf.rgba[i], g = buf.rgba[i + 1], b = buf.rgba[i + 2];
        const float nr = static_cast<float>(m[0] * r + m[1] * g + m[2] * b + m[3]);
        const float ng = static_cast<float>(m[4] * r + m[5] * g + m[6] * b + m[7]);
        const float nb = static_cast<float>(m[8] * r + m[9] * g + m[10] * b + m[11]);
        buf.rgba[i] = clamp01(r + (nr - r) * strength);
        buf.rgba[i + 1] = clamp01(g + (ng - g) * strength);
        buf.rgba[i + 2] = clamp01(b + (nb - b) * strength);
    }
}

void applyPipelineEffect(FrameBuffer& buf, const EffectDefinition& def,
                         const std::unordered_map<std::string, double>& baseParams,
                         int frameIndex, float timeSeconds)
{
    for (const auto& step : def.steps) {
        if (!step.is_object()) continue;
        const std::string op = canonicalEffectOp(step.value("op", std::string()));
        std::unordered_map<std::string, double> params = baseParams;
        if (step.contains("params") && step["params"].is_object()) {
            for (auto it = step["params"].begin(); it != step["params"].end(); ++it) {
                if (it.value().is_number()) params[it.key()] = it.value().get<double>();
            }
        }
        applyBuiltinEffect(buf, op, params, frameIndex, timeSeconds);
    }
}

bool applyEffectStack(FrameBuffer& buf, const LayerSpec& layer,
                      const json& state, PreparedMedia& media,
                      int64_t timelineUs, int frameIndex, int totalFrames,
                      const RenderEventContext& ev, std::string& error,
                      int& appliedCount, int& keyframedCount,
                      json& luaEffectsUsed)
{
    const float timeSeconds = static_cast<float>(timelineUs) / 1000000.0f;
    for (const auto& fx : layer.effects) {
        EffectDefinition def;
        if (!lookupEffectDefinition(fx.effectId, media.projectEffects,
                                    media.registryEffects, def)) {
            error = "unknown effect definition: " + fx.effectId;
            return false;
        }
        // Collect parameter names from base params + keyframed/randomized specs.
        std::set<std::string> paramNames;
        if (fx.params.is_object())
            for (auto it = fx.params.begin(); it != fx.params.end(); ++it)
                paramNames.insert(it.key());
        for (const auto& entry : fx.inlineTracks) paramNames.insert(entry.first);
        for (const auto& spec : fx.randomize) paramNames.insert(spec.param);
        if (state.contains("properties") && state["properties"].is_object()) {
            const std::string prefix = fx.instanceId + "/";
            for (auto it = state["properties"].begin(); it != state["properties"].end(); ++it) {
                if (it.key().rfind(prefix, 0) == 0)
                    paramNames.insert(it.key().substr(prefix.size()));
            }
        }
        if (paramNames.empty()) paramNames.insert("strength");
        std::unordered_map<std::string, double> evaluatedParams;
        json evaluatedJson = json::object();
        for (const std::string& param : paramNames) {
            const EvalParam eval = evaluateEffectParam(fx, param, state, timelineUs, frameIndex);
            evaluatedParams[param] = eval.value;
            evaluatedJson[param] = eval.value;
            if (eval.keyframed) ++keyframedCount;
            if (isSampleFrame(ev, frameIndex, totalFrames) && (eval.keyframed || eval.randomized)) {
                emitC09("creative.render.parameter_evaluated", "C04.evaluatePropertyTrack",
                        {{"job_id", ev.jobId}, {"preview_id", ev.previewId},
                         {"project_id", ev.projectId}, {"layer_id", layer.id},
                         {"instance_id", fx.instanceId}, {"effect_id", def.effectId},
                         {"target_id", fx.instanceId}, {"property", param},
                         {"time_us", timelineUs}, {"value", eval.value},
                         {"interpolator", eval.interpolation},
                         {"keyframed", eval.keyframed}, {"randomized", eval.randomized}},
                        ev.projectId);
            }
        }
        if (ev.emitEffectApplied) {
            const bool isLua = def.source == "lua_project_object";
            emitC09("creative.render.effect_applied", def.source.c_str(),
                    {{"job_id", ev.jobId}, {"preview_id", ev.previewId},
                     {"project_id", ev.projectId}, {"layer_id", layer.id},
                     {"instance_id", fx.instanceId}, {"effect_id", def.effectId},
                     {"definition_source", def.source}, {"definition_kind", def.kind},
                     {"params", evaluatedJson}, {"frame_index", frameIndex},
                     {"time_us", timelineUs}}, ev.projectId);
            if (isLua && !luaEffectsUsed.is_array()) luaEffectsUsed = json::array();
            if (isLua) luaEffectsUsed.push_back(def.effectId);
        }
        if (def.kind == "color_matrix") {
            applyColorMatrixEffect(buf, def, evaluatedParams);
        } else if (def.kind == "pipeline") {
            applyPipelineEffect(buf, def, evaluatedParams, frameIndex, timeSeconds);
        } else if (!applyBuiltinEffect(buf, def.effectId, evaluatedParams,
                                       frameIndex, timeSeconds)) {
            error = "unsupported builtin effect: " + def.effectId;
            return false;
        }
        ++appliedCount;
    }
    return true;
}

void drawSolidLayer(FrameBuffer& buf, const LayerSpec& layer)
{
    const int x0 = std::clamp(static_cast<int>(std::floor(layer.rect.x * buf.w)), 0, buf.w);
    const int y0 = std::clamp(static_cast<int>(std::floor(layer.rect.y * buf.h)), 0, buf.h);
    const int x1 = std::clamp(static_cast<int>(std::ceil((layer.rect.x + layer.rect.w) * buf.w)), 0, buf.w);
    const int y1 = std::clamp(static_cast<int>(std::ceil((layer.rect.y + layer.rect.h) * buf.h)), 0, buf.h);
    for (int y = y0; y < y1; ++y) {
        const float t = (y1 > y0 + 1) ? static_cast<float>(y - y0) / (y1 - y0 - 1) : 0.0f;
        const float r = layer.hasGradient ? layer.color.r + (layer.color2.r - layer.color.r) * t : layer.color.r;
        const float g = layer.hasGradient ? layer.color.g + (layer.color2.g - layer.color.g) * t : layer.color.g;
        const float b = layer.hasGradient ? layer.color.b + (layer.color2.b - layer.color.b) * t : layer.color.b;
        const float a = layer.hasGradient ? layer.color.a + (layer.color2.a - layer.color.a) * t : layer.color.a;
        for (int x = x0; x < x1; ++x) blendPixel(buf, x, y, r, g, b, a);
    }
}

void drawImageLayer(FrameBuffer& buf, const LayerSpec& layer, const ImageRGBA& image)
{
    const int x0 = std::clamp(static_cast<int>(std::floor(layer.rect.x * buf.w)), 0, buf.w);
    const int y0 = std::clamp(static_cast<int>(std::floor(layer.rect.y * buf.h)), 0, buf.h);
    const int x1 = std::clamp(static_cast<int>(std::ceil((layer.rect.x + layer.rect.w) * buf.w)), 0, buf.w);
    const int y1 = std::clamp(static_cast<int>(std::ceil((layer.rect.y + layer.rect.h) * buf.h)), 0, buf.h);
    if (x1 <= x0 || y1 <= y0) return;
    for (int y = y0; y < y1; ++y) {
        const float v = (static_cast<float>(y - y0) + 0.5f) / (y1 - y0);
        const int sy = std::clamp(static_cast<int>(v * image.h), 0, image.h - 1);
        for (int x = x0; x < x1; ++x) {
            const float u = (static_cast<float>(x - x0) + 0.5f) / (x1 - x0);
            const int sx = std::clamp(static_cast<int>(u * image.w), 0, image.w - 1);
            const std::uint8_t* p = &image.rgba[(static_cast<std::size_t>(sy) * image.w + sx) * 4];
            blendPixel(buf, x, y, p[0] / 255.0f, p[1] / 255.0f, p[2] / 255.0f,
                       (p[3] / 255.0f) * layer.opacity);
        }
    }
}

void drawTextOverlay(FrameBuffer& buf, const LayerSpec& layer)
{
    const int x = static_cast<int>(std::round(layer.rect.x * buf.w));
    const int y = static_cast<int>(std::round(layer.rect.y * buf.h));
    const float scale = std::max(1.0f, std::round(layer.fontSize / 7.0f));
    Color color = layer.color;
    color.a *= layer.opacity;
    drawTextLayer(buf, layer.text, x, y, scale, color);
}

bool evaluateReplaySourceTime(const LayerSpec& layer, int64_t timelineUs,
                              int64_t& sourceTimeUs, std::string& error)
{
    const Rational timeline(timelineUs, 1000000);
    Rational source(layer.sourceStartUs, 1000000);
    if (layer.hasRemap) {
        Rational mapped;
        bool gap = false;
        if (!layer.remap.sourceAtTimeline(timeline, mapped, &gap) || gap) {
            error = "source-time-invalid: C04 TimeRemap has no active segment at timeline_us=" +
                    std::to_string(timelineUs) + " for layer " + layer.id;
            return false;
        }
        source = mapped;
    } else {
        const Rational start(layer.startUs, 1000000);
        source = Rational(layer.sourceStartUs, 1000000) + (timeline - start) * layer.speed;
    }
    if (source < Rational(0, 1)) {
        error = "source-time-invalid: remapped source time is negative for layer " + layer.id;
        return false;
    }
    sourceTimeUs = static_cast<int64_t>(std::llround(source.toDouble() * 1000000.0));
    return true;
}

bool isProjectCameraObject(const json& state, const std::string& id)
{
    if (id.empty() || !state.contains("objects") || !state["objects"].is_object())
        return false;
    const auto& objects = state["objects"];
    const auto it = objects.find(id);
    if (it == objects.end() || !it.value().is_object()) return false;
    return it.value().value("type", std::string()) == "camera" &&
           !it.value().value("deleted", false);
}

std::string resolveReplayCameraId(const LayerSpec& layer, const json& state)
{
    if (!layer.cameraId.empty()) return layer.cameraId;
    if (isProjectCameraObject(state, layer.id)) return layer.id;
    if (isProjectCameraObject(state, "camera-main")) return "camera-main";
    // If C04 camera tracks target this layer id but no C01 camera object
    // exists, keep the id so C06 returns an explicit camera-invalid error
    // instead of silently ignoring requested camera movement.
    if (state.contains("properties") && state["properties"].is_object()) {
        const std::string prefix = layer.id + "/";
        for (auto it = state["properties"].begin(); it != state["properties"].end(); ++it) {
            if (it.key().rfind(prefix, 0) == 0 &&
                (it.key().find("transform.") != std::string::npos ||
                 it.key().substr(prefix.size()) == "fov" ||
                 it.key().substr(prefix.size()) == "roll"))
                return layer.id;
        }
    }
    return std::string();
}

bool runReplayProviderLayer(const std::string& projectId, const json& state,
                            const Composition& comp, const LayerSpec& layer,
                            const std::vector<ReplayFrameProvider::FrameRequest>& frames,
                            const std::string& rawPath, json& outMeta,
                            std::string& errorCode, std::string& error,
                            const std::function<bool()>& cancelled = {})
{
    ReplayFrameProvider::LayerRenderRequest request;
    request.layer_id = layer.id;
    request.replay_path = resolveAssetPath(state, layer.sourcePath, layer.assetId);
    request.camera_id = resolveReplayCameraId(layer, state);
    request.frames = frames;
    return ReplayFrameProvider::renderLayerFrames(
        request, state, projectId, comp.width, comp.height, rawPath,
        outMeta, errorCode, error, cancelled);
}

bool loadProviderFrameFromStream(const json& meta, int ordinal, std::istream& raw,
                                 int expectedW, int expectedH,
                                 ReplayProviderImage& out, std::string& error)
{
    out = ReplayProviderImage{};
    if (!meta.is_object() || !meta.contains("frames") || !meta["frames"].is_array()) {
        error = "frame-provider-meta-invalid: provider metadata has no frames array";
        return false;
    }
    const json& frames = meta["frames"];
    if (ordinal < 0 || ordinal >= static_cast<int>(frames.size())) {
        error = "frame-provider-meta-invalid: frame ordinal out of range";
        return false;
    }
    const int width = meta.value("width", 0);
    const int height = meta.value("height", 0);
    if (width != expectedW || height != expectedH || width <= 0 || height <= 0) {
        error = "frame-provider-size-mismatch: provider=" + std::to_string(width) + "x" +
                std::to_string(height) + " expected=" + std::to_string(expectedW) + "x" +
                std::to_string(expectedH);
        return false;
    }
    const std::size_t frameBytes = static_cast<std::size_t>(width) * height * 3;
    raw.clear();
    raw.seekg(static_cast<std::streamoff>(static_cast<std::uint64_t>(ordinal) * frameBytes));
    out.w = width;
    out.h = height;
    out.rgb.resize(frameBytes);
    raw.read(reinterpret_cast<char*>(out.rgb.data()),
             static_cast<std::streamsize>(frameBytes));
    if (raw.gcount() != static_cast<std::streamsize>(frameBytes)) {
        error = "frame-provider-read-failed: truncated provider raw frame " +
                std::to_string(ordinal);
        return false;
    }
    out.meta = frames[static_cast<std::size_t>(ordinal)];
    return true;
}

bool loadProviderFrameOrdinal(const json& meta, const std::string& rawPath,
                              int ordinal, int expectedW, int expectedH,
                              ReplayProviderImage& out, std::string& error)
{
    std::ifstream raw(rawPath, std::ios::binary);
    if (!raw.is_open()) {
        error = "frame-provider-read-failed: cannot open provider raw output: " + rawPath;
        return false;
    }
    return loadProviderFrameFromStream(meta, ordinal, raw, expectedW, expectedH, out, error);
}

void computeImageMetrics(const std::vector<std::uint8_t>& rgb, int w, int h,
                         std::uint64_t& nonBlack, std::uint64_t& distinctColors,
                         double& meanLuma)
{
    nonBlack = 0;
    distinctColors = 0;
    meanLuma = 0.0;
    if (w <= 0 || h <= 0 || rgb.size() < static_cast<std::size_t>(w) * h * 3) return;
    const std::size_t pixels = static_cast<std::size_t>(w) * h;
    std::unordered_set<std::uint32_t> colors;
    colors.reserve(std::min<std::size_t>(pixels, 65536));
    double lumaSum = 0.0;
    for (std::size_t i = 0; i < pixels; ++i) {
        const std::uint8_t r = rgb[i * 3];
        const std::uint8_t g = rgb[i * 3 + 1];
        const std::uint8_t b = rgb[i * 3 + 2];
        if (r || g || b) ++nonBlack;
        lumaSum += 0.2126 * r + 0.7152 * g + 0.0722 * b;
        colors.insert((static_cast<std::uint32_t>(r) << 16) |
                      (static_cast<std::uint32_t>(g) << 8) |
                      static_cast<std::uint32_t>(b));
    }
    distinctColors = colors.size();
    meanLuma = lumaSum / static_cast<double>(pixels);
}

json providerFrameEventFields(const std::string& projectId, const std::string& jobId,
                              const std::string& previewId, const LayerSpec& layer,
                              const json& frameMeta, const json* providerMeta = nullptr)
{
    json fields = frameMeta.is_object() ? frameMeta : json::object();
    fields["project_id"] = projectId;
    fields["layer_id"] = layer.id;
    fields["provider"] = "replay-3d-offscreen";
    if (!fields.contains("source_path") && fields.contains("replay_path"))
        fields["source_path"] = fields["replay_path"];
    fields["job_id"] = jobId;
    fields["preview_id"] = previewId;
    if (providerMeta && providerMeta->is_object()) {
        for (const char* key : {"init_ms", "render_ms", "readback_ms",
                                "raw_write_ms", "frame_loop_ms"}) {
            if (providerMeta->contains(key) && !fields.contains(key))
                fields[key] = (*providerMeta)[key];
        }
    }
    for (const char* key : {"init_ms", "render_ms", "readback_ms",
                            "raw_write_ms", "frame_loop_ms"}) {
        if (!fields.contains(key)) fields[key] = 0.0;
    }
    return fields;
}

bool drawReplayLayerReal(FrameBuffer& buf, const LayerSpec& layer,
                         const ReplayProviderImage& image, std::string& error)
{
    if (!image.ready()) {
        error = "frame-provider-unavailable: no real 3D frame for replay layer " + layer.id;
        return false;
    }
    if (image.w != buf.w || image.h != buf.h) {
        error = "frame-provider-size-mismatch: replay layer " + layer.id +
                " frame is " + std::to_string(image.w) + "x" + std::to_string(image.h) +
                " but composition is " + std::to_string(buf.w) + "x" + std::to_string(buf.h);
        return false;
    }
    const int x0 = std::clamp(static_cast<int>(std::floor(layer.rect.x * buf.w)), 0, buf.w);
    const int y0 = std::clamp(static_cast<int>(std::floor(layer.rect.y * buf.h)), 0, buf.h);
    const int x1 = std::clamp(static_cast<int>(std::ceil((layer.rect.x + layer.rect.w) * buf.w)), 0, buf.w);
    const int y1 = std::clamp(static_cast<int>(std::ceil((layer.rect.y + layer.rect.h) * buf.h)), 0, buf.h);
    if (x1 <= x0 || y1 <= y0) return true;
    const bool fullFrame = x0 == 0 && y0 == 0 && x1 == buf.w && y1 == buf.h;
    constexpr float scale = 1.0f / 255.0f;
    if (fullFrame) {
        for (std::size_t p = 0, i = 0; i < image.rgb.size() && p + 3 < buf.rgba.size();
             i += 3, p += 4) {
            buf.rgba[p] = image.rgb[i] * scale;
            buf.rgba[p + 1] = image.rgb[i + 1] * scale;
            buf.rgba[p + 2] = image.rgb[i + 2] * scale;
            buf.rgba[p + 3] = 1.0f;
        }
        return true;
    }
    for (int y = y0; y < y1; ++y) {
        const float v = (static_cast<float>(y - y0) + 0.5f) / (y1 - y0);
        const int sy = std::clamp(static_cast<int>(v * image.h), 0, image.h - 1);
        for (int x = x0; x < x1; ++x) {
            const float u = (static_cast<float>(x - x0) + 0.5f) / (x1 - x0);
            const int sx = std::clamp(static_cast<int>(u * image.w), 0, image.w - 1);
            const std::uint8_t* p = &image.rgb[(static_cast<std::size_t>(sy) * image.w + sx) * 3];
            float* dst = buf.pixel(x, y);
            dst[0] = p[0] * scale;
            dst[1] = p[1] * scale;
            dst[2] = p[2] * scale;
            dst[3] = 1.0f;
        }
    }
    return true;
}

bool renderCompositionFrame(const std::string& projectId, const Composition& comp,
                            const json& state, PreparedMedia& media,
                            int frameIndex, int totalFrames, int64_t timelineUs,
                            FrameBuffer& out, std::string& error,
                            RenderEventContext eventContext,
                            RenderEventContext* eventContextOut = nullptr)
{
    (void)totalFrames;
    out = FrameBuffer(comp.width, comp.height, false);
    out.clear(comp.background);
    int appliedCount = 0;
    int keyframedCount = 0;
    json luaEffectsUsed = json::array();
    eventContext.projectId = projectId;

    auto isFullRectOpaque = [&](const LayerSpec& layer) {
        return layer.opacity >= 0.999f && layer.rect.x <= 0.0001 && layer.rect.y <= 0.0001 &&
               layer.rect.x + layer.rect.w >= 0.9999 &&
               layer.rect.y + layer.rect.h >= 0.9999;
    };
    // A full-frame opaque replay layer completely replaces all accumulated
    // pixels below it at this timeline time; skip occluded lower layers to
    // avoid wasted full-frame CPU passes in 1080p exports.
    int opaqueReplayIndex = -1;
    for (std::size_t i = 0; i < comp.layers.size(); ++i) {
        const LayerSpec& layer = comp.layers[i];
        if (timelineUs < layer.startUs || timelineUs >= layer.endUs) continue;
        if (layer.kind == "replay" && isFullRectOpaque(layer))
            opaqueReplayIndex = static_cast<int>(i);
    }
    for (std::size_t layerIndex = 0; layerIndex < comp.layers.size(); ++layerIndex) {
        const LayerSpec& layer = comp.layers[layerIndex];
        if (timelineUs < layer.startUs || timelineUs >= layer.endUs) continue;
        if (static_cast<int>(layerIndex) < opaqueReplayIndex) continue;
        if (layer.kind == "adjustment") {
            for (const auto& fx : layer.effects) {
                EffectDefinition def;
                if (!lookupEffectDefinition(fx.effectId, media.projectEffects,
                                            media.registryEffects, def)) {
                    error = "unknown effect definition: " + fx.effectId;
                    return false;
                }
                std::set<std::string> paramNames;
                if (fx.params.is_object())
                    for (auto it = fx.params.begin(); it != fx.params.end(); ++it)
                        paramNames.insert(it.key());
                for (const auto& entry : fx.inlineTracks) paramNames.insert(entry.first);
                for (const auto& spec : fx.randomize) paramNames.insert(spec.param);
                if (state.contains("properties") && state["properties"].is_object()) {
                    const std::string prefix = fx.instanceId + "/";
                    for (auto it = state["properties"].begin(); it != state["properties"].end(); ++it)
                        if (it.key().rfind(prefix, 0) == 0)
                            paramNames.insert(it.key().substr(prefix.size()));
                }
                if (paramNames.empty()) paramNames.insert("strength");
                std::unordered_map<std::string, double> evaluatedParams;
                json evaluatedJson = json::object();
                for (const std::string& param : paramNames) {
                    const EvalParam eval = evaluateEffectParam(fx, param, state, timelineUs, frameIndex);
                    evaluatedParams[param] = eval.value;
                    evaluatedJson[param] = eval.value;
                    if (eval.keyframed) ++keyframedCount;
                    if (isSampleFrame(eventContext, frameIndex, totalFrames) &&
                        (eval.keyframed || eval.randomized)) {
                        emitC09("creative.render.parameter_evaluated", "C04.evaluatePropertyTrack",
                                {{"job_id", eventContext.jobId},
                                 {"preview_id", eventContext.previewId},
                                 {"project_id", projectId}, {"layer_id", layer.id},
                                 {"instance_id", fx.instanceId}, {"effect_id", def.effectId},
                                 {"target_id", fx.instanceId}, {"property", param},
                                 {"time_us", timelineUs}, {"value", eval.value},
                                 {"interpolator", eval.interpolation},
                                 {"keyframed", eval.keyframed}, {"randomized", eval.randomized}},
                                projectId);
                    }
                }
                if (eventContext.emitEffectApplied) {
                    const bool isLua = def.source == "lua_project_object";
                    emitC09("creative.render.effect_applied", def.source.c_str(),
                            {{"job_id", eventContext.jobId},
                             {"preview_id", eventContext.previewId},
                             {"project_id", projectId}, {"layer_id", layer.id},
                             {"instance_id", fx.instanceId}, {"effect_id", def.effectId},
                             {"definition_source", def.source}, {"definition_kind", def.kind},
                             {"params", evaluatedJson}, {"adjustment_layer", true},
                             {"frame_index", frameIndex}, {"time_us", timelineUs}}, projectId);
                    if (isLua) luaEffectsUsed.push_back(def.effectId);
                }
                if (def.kind == "color_matrix") applyColorMatrixEffect(out, def, evaluatedParams);
                else if (def.kind == "pipeline")
                    applyPipelineEffect(out, def, evaluatedParams, frameIndex,
                                        static_cast<float>(timelineUs) / 1000000.0f);
                else if (!applyBuiltinEffect(out, def.effectId, evaluatedParams, frameIndex,
                                             static_cast<float>(timelineUs) / 1000000.0f)) {
                    error = "unsupported builtin effect: " + def.effectId;
                    return false;
                }
                ++appliedCount;
            }
            continue;
        }
        const bool directOpaqueReplay = layer.kind == "replay" && isFullRectOpaque(layer);
        FrameBuffer* layerBuf = nullptr;
        if (directOpaqueReplay) {
            layerBuf = &out;
        } else {
            if (media.layerScratch.w != comp.width || media.layerScratch.h != comp.height)
                media.layerScratch = FrameBuffer(comp.width, comp.height, true);
            else
                std::fill(media.layerScratch.rgba.begin(), media.layerScratch.rgba.end(), 0.0f);
            layerBuf = &media.layerScratch;
        }
        if (layer.kind == "solid") {
            drawSolidLayer(*layerBuf, layer);
        } else if (layer.kind == "image") {
            const std::string path = resolveAssetPath(state, layer.sourcePath, layer.assetId);
            auto it = media.images.find(path);
            if (it == media.images.end()) {
                error = "image not prepared: " + path;
                return false;
            }
            drawImageLayer(*layerBuf, layer, it->second);
        } else if (layer.kind == "text") {
            drawTextOverlay(*layerBuf, layer);
        } else if (layer.kind == "replay") {
            // Real 3D provider frame only; never draw diagnostic placeholders.
            auto it = media.replayFrames.find(layer.id);
            if (it == media.replayFrames.end() || !it->second.ready()) {
                error = "frame-provider-unavailable: no rendered 3D frame supplied for replay layer " +
                        layer.id;
                return false;
            }
            if (!drawReplayLayerReal(*layerBuf, layer, it->second, error))
                return false;
        } else {
            error = "unsupported layer kind: " + layer.kind;
            return false;
        }
        if (!applyEffectStack(*layerBuf, layer, state, media, timelineUs, frameIndex,
                              totalFrames, eventContext, error, appliedCount,
                              keyframedCount, luaEffectsUsed))
            return false;
        if (!directOpaqueReplay)
            compositeLayer(out, *layerBuf, layer.opacity);
    }
    if (eventContextOut) {
        eventContextOut->projectId = projectId;
        eventContextOut->emitEffectApplied = false;
        eventContextOut->emitParameterEvents = false;
        nlohmann::json summary = {
            {"effects_applied", appliedCount},
            {"keyframed_parameters_evaluated", keyframedCount},
            {"lua_effects_used", luaEffectsUsed}};
        (void)summary;
    }
    return true;
}

// ── Preview cache and MF decoded frame helper ─────────────────────────

struct PreviewSnapshot {
    std::string projectId;
    std::int64_t timelineUs = 0;
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> rgb;
    std::string pixelSha256;
};

std::mutex gPreviewMutex;
std::map<std::string, PreviewSnapshot> gPreviewSnapshots; // key projectId + time
std::atomic<int> gPreviewSnapshotCount{0};
constexpr std::size_t kMaxPreviewSnapshots = 8;
std::string previewKey(const std::string& projectId, std::int64_t timelineUs)
{
    return projectId + ":" + std::to_string(timelineUs);
}

double meanAbsDiffRgb(const std::vector<std::uint8_t>& a,
                      const std::vector<std::uint8_t>& b)
{
    if (a.size() != b.size() || a.empty()) return 255.0;
    std::uint64_t sum = 0;
    for (std::size_t i = 0; i < a.size(); ++i)
        sum += static_cast<std::uint64_t>(std::abs(static_cast<int>(a[i]) - static_cast<int>(b[i])));
    return static_cast<double>(sum) / static_cast<double>(a.size());
}

#ifdef _WIN32
template <typename T>
void releaseCom(T*& value)
{
    if (value) {
        value->Release();
        value = nullptr;
    }
}

std::wstring widenPath(const std::string& path)
{
    if (path.empty()) return {};
    int count = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
    std::wstring result(static_cast<std::size_t>(std::max(0, count)), L'\0');
    if (count > 1) {
        MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, result.data(), count);
        result.pop_back();
    }
    return result;
}

bool decodeMfFrameRgb(const std::string& path, int targetFrame,
                      int width, int height, std::vector<std::uint8_t>& rgbOut,
                      std::string& error)
{
    rgbOut.clear();
    const HRESULT coInit = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool needCoUninit = SUCCEEDED(coInit);
    if (FAILED(coInit) && coInit != RPC_E_CHANGED_MODE) {
        error = "CoInitializeEx failed";
        return false;
    }
    const HRESULT mfStart = MFStartup(MF_VERSION);
    if (FAILED(mfStart)) {
        error = "MFStartup failed";
        if (needCoUninit) CoUninitialize();
        return false;
    }
    IMFSourceReader* reader = nullptr;
    IMFAttributes* attrs = nullptr;
    IMFMediaType* requested = nullptr;
    bool ok = false;
    INT32 strideFix = 0;
    do {
        if (FAILED(MFCreateAttributes(&attrs, 2))) break;
        attrs->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE);
        attrs->SetUINT32(MF_SOURCE_READER_ENABLE_ADVANCED_VIDEO_PROCESSING, TRUE);
        if (FAILED(MFCreateSourceReaderFromURL(widenPath(fs::absolute(path).make_preferred().string()).c_str(),
                                               attrs, &reader))) {
            error = "MFCreateSourceReaderFromURL failed";
            break;
        }
        reader->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_ALL_STREAMS), FALSE);
        reader->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM), TRUE);
        if (FAILED(MFCreateMediaType(&requested))) break;
        requested->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
        requested->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32);
        HRESULT setHr = reader->SetCurrentMediaType(
            static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM), nullptr, requested);
        if (FAILED(setHr)) {
            requested->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12);
            setHr = reader->SetCurrentMediaType(
                static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM), nullptr, requested);
            if (FAILED(setHr)) {
                error = "MF decoder rejected RGB32/NV12 output type";
                break;
            }
        }
        IMFMediaType* actual = nullptr;
        GUID subtype{};
        UINT32 vw = static_cast<UINT32>(width), vh = static_cast<UINT32>(height);
        if (SUCCEEDED(reader->GetCurrentMediaType(
                static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM), &actual))) {
            actual->GetGUID(MF_MT_SUBTYPE, &subtype);
            MFGetAttributeSize(actual, MF_MT_FRAME_SIZE, &vw, &vh);
            releaseCom(actual);
        }
        const bool isRgb32 = subtype == MFVideoFormat_RGB32;
        const int vwI = static_cast<int>(vw), vhI = static_cast<int>(vh);
        rgbOut.assign(static_cast<std::size_t>(width) * height * 3, 0);
        int frameIndex = 0;
        for (;;) {
            DWORD streamIndex = 0, flags = 0;
            LONGLONG timestamp = 0;
            IMFSample* sample = nullptr;
            HRESULT hr = reader->ReadSample(
                static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM), 0,
                &streamIndex, &flags, &timestamp, &sample);
            if (FAILED(hr) || (flags & MF_SOURCE_READERF_ENDOFSTREAM)) {
                releaseCom(sample);
                if (frameIndex <= targetFrame)
                    error = "MF decoder reached end before target frame";
                break;
            }
            if (!sample) continue;
            if (frameIndex == targetFrame) {
                IMFMediaBuffer* buffer = nullptr;
                if (SUCCEEDED(sample->GetBufferByIndex(0, &buffer))) {
                    IMF2DBuffer* two = nullptr;
                    if (SUCCEEDED(buffer->QueryInterface(IID_PPV_ARGS(&two)))) {
                        BYTE* data = nullptr;
                        LONG pitch = 0;
                        if (SUCCEEDED(two->Lock2D(&data, &pitch))) {
                            if (pitch < 0) {
                                data += static_cast<LONG>(vhI - 1) * pitch;
                                pitch = -pitch;
                            }
                            if (isRgb32) {
                                for (int y = 0; y < height; ++y) {
                                    const int sy = std::min(vhI - 1, y * vhI / height);
                                    const BYTE* row = data + static_cast<std::size_t>(sy) * pitch;
                                    for (int x = 0; x < width; ++x) {
                                        const int sx = std::min(vwI - 1, x * vwI / width);
                                        const BYTE* p = row + sx * 4;
                                        const std::size_t dst = (static_cast<std::size_t>(y) * width + x) * 3;
                                        rgbOut[dst] = p[2];
                                        rgbOut[dst + 1] = p[1];
                                        rgbOut[dst + 2] = p[0];
                                    }
                                }
                                ok = true;
                            } else {
                                // NV12 fallback conversion.
                                const int yStride = pitch;
                                const BYTE* uvPlane = data + static_cast<std::size_t>(yStride) * vhI;
                                for (int y = 0; y < height; ++y) {
                                    const int sy = std::min(vhI - 1, y * vhI / height);
                                    const BYTE* yRow = data + static_cast<std::size_t>(sy) * yStride;
                                    const BYTE* uvRow = uvPlane + static_cast<std::size_t>(sy / 2) * yStride;
                                    for (int x = 0; x < width; ++x) {
                                        const int sx = std::min(vwI - 1, x * vwI / width);
                                        const int Y = std::max(0, static_cast<int>(yRow[sx]) - 16);
                                        const int U = std::max(0, static_cast<int>(uvRow[(sx / 2) * 2]) - 128);
                                        const int V = std::max(0, static_cast<int>(uvRow[(sx / 2) * 2 + 1]) - 128);
                                        const int r = std::clamp((298 * Y + 459 * V + 128) >> 8, 0, 255);
                                        const int g = std::clamp((298 * Y - 55 * U - 136 * V + 128) >> 8, 0, 255);
                                        const int b = std::clamp((298 * Y + 541 * U + 128) >> 8, 0, 255);
                                        const std::size_t dst = (static_cast<std::size_t>(y) * width + x) * 3;
                                        rgbOut[dst] = static_cast<std::uint8_t>(r);
                                        rgbOut[dst + 1] = static_cast<std::uint8_t>(g);
                                        rgbOut[dst + 2] = static_cast<std::uint8_t>(b);
                                    }
                                }
                                ok = true;
                            }
                            two->Unlock2D();
                        }
                        releaseCom(two);
                    }
                    releaseCom(buffer);
                }
                releaseCom(sample);
                break;
            }
            releaseCom(sample);
            ++frameIndex;
        }
        (void)strideFix;
    } while (false);
    releaseCom(requested);
    releaseCom(attrs);
    releaseCom(reader);
    MFShutdown();
    if (needCoUninit) CoUninitialize();
    return ok;
}
#else
bool decodeMfFrameRgb(const std::string&, int, int, int,
                      std::vector<std::uint8_t>&, std::string& error)
{
    error = "Media Foundation decode unavailable";
    return false;
}
#endif

// ── Process invocation and validation ─────────────────────────────────

#ifdef _WIN32
std::string quoteProcessArg(const std::string& arg)
{
    if (arg.empty()) return "\"\"";
    if (arg.find_first_of(" \t\"") == std::string::npos) return arg;
    std::string out = "\"";
    for (char ch : arg) {
        if (ch == '"') out.push_back('\\');
        out.push_back(ch);
    }
    out.push_back('"');
    return out;
}

bool runProcessCapture(const std::string& executable,
                       const std::vector<std::string>& args,
                       const std::string& logPath, int& exitCode,
                       std::string& error, double timeoutMs = 180000.0)
{
    exitCode = -1;
    std::error_code ec;
    if (fs::path(logPath).has_parent_path())
        fs::create_directories(fs::path(logPath).parent_path(), ec);
    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    HANDLE logHandle = CreateFileA(logPath.c_str(), GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL, nullptr);
    if (logHandle == INVALID_HANDLE_VALUE) {
        error = "cannot create process log: " + logPath;
        return false;
    }
    std::string commandLine = quoteProcessArg(executable);
    for (const auto& arg : args) {
        commandLine.push_back(' ');
        commandLine += quoteProcessArg(arg);
    }
    STARTUPINFOA startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_HIDE;
    startup.hStdOutput = logHandle;
    startup.hStdError = logHandle;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    PROCESS_INFORMATION process{};
    std::vector<char> mutableCmd(commandLine.begin(), commandLine.end());
    mutableCmd.push_back('\0');
    const BOOL started = CreateProcessA(executable.c_str(), mutableCmd.data(),
        nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr,
        &startup, &process);
    if (!started) {
        error = "cannot start process: " + executable + " (winerr " +
                std::to_string(GetLastError()) + ")";
        CloseHandle(logHandle);
        return false;
    }
    CloseHandle(process.hThread);
    const DWORD wait = WaitForSingleObject(process.hProcess,
        static_cast<DWORD>(std::clamp(timeoutMs, 1000.0, 600000.0)));
    if (wait == WAIT_TIMEOUT) {
        TerminateProcess(process.hProcess, 124);
        WaitForSingleObject(process.hProcess, 5000);
        error = "process timed out: " + executable;
        exitCode = 124;
    } else {
        DWORD code = 0;
        if (GetExitCodeProcess(process.hProcess, &code)) exitCode = static_cast<int>(code);
    }
    CloseHandle(process.hProcess);
    CloseHandle(logHandle);
    return exitCode != 124 && error.empty();
}
#else
bool runProcessCapture(const std::string& executable,
                       const std::vector<std::string>& args,
                       const std::string& logPath, int& exitCode,
                       std::string& error, double timeoutMs = 180000.0)
{
    (void)executable; (void)args; (void)logPath; (void)timeoutMs;
    exitCode = -1;
    error = "process capture unavailable on this platform";
    return false;
}
#endif

std::string ffmpegExecutable()
{
    std::error_code ec;
    const fs::path bundled = fs::path("tools") / "ffmpeg.exe";
    if (fs::is_regular_file(bundled, ec))
        return fs::absolute(bundled).make_preferred().string();
    return "ffmpeg";
}

std::string rationalFpsArgument(const Rational& fps)
{
    if (fps.den == 1) return std::to_string(fps.num);
    return std::to_string(fps.num) + "/" + std::to_string(fps.den);
}

struct OutputValidation {
    bool ok = false;
    std::string errorCode;
    std::string error;
    std::string container;
    std::string codec;
    std::string audioCodec;
    int width = 0;
    int height = 0;
    double fps = 0.0;
    int videoFrames = 0;
    bool audioPresent = false;
    std::uint64_t audioSamples = 0;
    double audioDurationMs = 0.0;
    double audioSyncErrorMs = 0.0;
    bool audioSyncWithinTolerance = false;
    bool fullDecode = false;
    bool containerInspected = false;
    double durationMs = 0.0;
    std::string probeLogPath;
    std::string audioDecodeLogPath;
};

bool fuzzyFindInt(const std::string& text, const std::string& marker,
                  int& outValue, std::size_t searchFrom = 0)
{
    const std::size_t pos = text.find(marker, searchFrom);
    if (pos == std::string::npos) return false;
    std::size_t start = pos + marker.size();
    while (start < text.size() && !std::isdigit(static_cast<unsigned char>(text[start]))) ++start;
    if (start >= text.size()) return false;
    std::size_t end = start;
    while (end < text.size() && std::isdigit(static_cast<unsigned char>(text[end]))) ++end;
    try { outValue = std::stoi(text.substr(start, end - start)); }
    catch (...) { return false; }
    return true;
}

bool validateEncodedOutput(const std::string& outputPath, const std::string& container,
                           int expectedWidth, int expectedHeight, const Rational& fps,
                           int expectedFrames, int64_t expectedDurationUs,
                           bool requireAudio, const std::string& workDir,
                           OutputValidation& out)
{
    out = OutputValidation{};
    out.container = container;
    out.probeLogPath = (fs::path(workDir) / "validate_probe.log").string();
    std::error_code ec;
    if (!fs::is_regular_file(outputPath, ec) || fs::file_size(outputPath, ec) == 0) {
        out.errorCode = "invalid-output";
        out.error = "encoded output is missing or empty";
        return false;
    }
    const std::string ffmpeg = ffmpegExecutable();
    // The bundled FFmpeg enables only the file protocol and libx264/aac/pcm
    // encoders, so -progress pipe:1 and a plain null-muxer decode (which needs
    // wrapped_avframe) fail. Decode every frame through libx264 into the null
    // muxer and write progress to a file path.
    const std::string progressPath =
        (fs::path(workDir) / "validate_progress.log").string();
    std::vector<std::string> probeArgs = {
        "-y", "-hide_banner", "-nostats", "-progress", progressPath,
        "-i", outputPath, "-an", "-c:v", "libx264", "-preset", "ultrafast",
        "-f", "null", "-"};
    int exitCode = -1;
    std::string processError;
    runProcessCapture(ffmpeg, probeArgs, out.probeLogPath, exitCode, processError, 120000.0);
    std::string logText;
    std::string readError;
    readTextFile(out.probeLogPath, logText, readError);
    if (!processError.empty() || exitCode != 0) {
        out.errorCode = "invalid-output";
        out.error = "full decode failed (exit=" + std::to_string(exitCode) + "): " +
                    (processError.empty() ? logText.substr(logText.size() > 400 ? logText.size() - 400 : 0) : processError);
        return false;
    }
    if (logText.find("Error") != std::string::npos ||
        logText.find("Invalid data") != std::string::npos ||
        logText.find("could not find codec") != std::string::npos ||
        logText.find("Output file does not contain any stream") != std::string::npos) {
        out.errorCode = "invalid-output";
        out.error = "decoder reported errors in full decode";
        return false;
    }
    std::string progressText;
    std::string progressReadError;
    readTextFile(progressPath, progressText, progressReadError);
    if (!progressReadError.empty()) progressText.clear();
    logText += "\n" + progressText;
    // Stream inspection lines.
    const std::size_t videoLinePos = logText.find("Video:");
    if (videoLinePos == std::string::npos) {
        out.errorCode = "invalid-output";
        out.error = "no video stream found in output";
        return false;
    }
    const std::size_t videoLineEnd = logText.find('\n', videoLinePos);
    const std::string videoLine = logText.substr(videoLinePos,
        videoLineEnd == std::string::npos ? std::string::npos : videoLineEnd - videoLinePos);
    std::size_t codecStart = videoLine.find("Video:") + 6;
    while (codecStart < videoLine.size() && videoLine[codecStart] == ' ') ++codecStart;
    std::size_t codecEnd = codecStart;
    while (codecEnd < videoLine.size() &&
           (std::isalnum(static_cast<unsigned char>(videoLine[codecEnd])) ||
            videoLine[codecEnd] == '_' || videoLine[codecEnd] == '-'))
        ++codecEnd;
    out.codec = videoLine.substr(codecStart, codecEnd - codecStart);
    std::size_t xPos = 0;
    out.width = 0;
    out.height = 0;
    while (true) {
        xPos = videoLine.find('x', xPos);
        if (xPos == std::string::npos) break;
        std::size_t a = xPos, b = xPos + 1;
        while (a > 0 && std::isdigit(static_cast<unsigned char>(videoLine[a - 1]))) --a;
        while (b < videoLine.size() && std::isdigit(static_cast<unsigned char>(videoLine[b]))) ++b;
        if (a < xPos && b > xPos + 1) {
            try {
                const int candidateW = std::stoi(videoLine.substr(a, xPos - a));
                const int candidateH = std::stoi(videoLine.substr(xPos + 1, b - xPos - 1));
                if (candidateW >= 16 && candidateW <= 10000 &&
                    candidateH >= 16 && candidateH <= 10000) {
                    out.width = candidateW;
                    out.height = candidateH;
                    break;
                }
            } catch (...) {}
        }
        ++xPos;
    }
    if (out.codec.empty() || out.width != expectedWidth || out.height != expectedHeight) {
        out.errorCode = "invalid-output";
        out.error = "video stream metadata mismatch: codec=" + out.codec +
                    " size=" + std::to_string(out.width) + "x" + std::to_string(out.height);
        return false;
    }
    const std::size_t fpsPos = videoLine.find(" fps");
    if (fpsPos != std::string::npos) {
        std::size_t start = fpsPos;
        while (start > 0 && (std::isdigit(static_cast<unsigned char>(videoLine[start - 1])) ||
                             videoLine[start - 1] == '.')) --start;
        try { out.fps = std::stod(videoLine.substr(start, fpsPos - start)); }
        catch (...) { out.fps = 0.0; }
    }
    if (out.fps > 0.0 && std::fabs(out.fps - fps.toDouble()) > 0.1) {
        out.errorCode = "invalid-output";
        out.error = "video frame rate mismatch: reported=" + std::to_string(out.fps) +
                    " expected=" + rationalFpsArgument(fps);
        return false;
    }
    out.audioPresent = logText.find("Audio:") != std::string::npos;
    if (requireAudio) {
        if (!out.audioPresent) {
            out.errorCode = "invalid-output";
            out.error = "audio stream missing from output";
            return false;
        }
        const std::size_t audioPos = logText.find("Audio:");
        const std::size_t audioEnd = logText.find('\n', audioPos);
        const std::string audioLine = logText.substr(audioPos,
            audioEnd == std::string::npos ? std::string::npos : audioEnd - audioPos);
        const std::size_t acStart = audioLine.find("Audio:") + 6;
        std::size_t ac = acStart;
        while (ac < audioLine.size() && audioLine[ac] == ' ') ++ac;
        std::size_t ace = ac;
        while (ace < audioLine.size() &&
               (std::isalnum(static_cast<unsigned char>(audioLine[ace])) ||
                audioLine[ace] == '_' || audioLine[ace] == '-'))
            ++ace;
        out.audioCodec = audioLine.substr(ac, ace - ac);
        if (audioLine.find("48000 Hz") == std::string::npos) {
            out.errorCode = "invalid-output";
            out.error = "audio sample rate is not 48000 Hz";
            return false;
        }
        const std::string decodedWav = (fs::path(workDir) / "decoded_audio.wav").string();
        out.audioDecodeLogPath = (fs::path(workDir) / "validate_audio.log").string();
        std::vector<std::string> audioArgs = {
            "-y", "-v", "error", "-i", outputPath, "-vn", "-ac", "2",
            "-ar", "48000", "-c:a", "pcm_s16le", decodedWav};
        int audioExit = -1;
        std::string audioError;
        runProcessCapture(ffmpeg, audioArgs, out.audioDecodeLogPath, audioExit,
                          audioError, 120000.0);
        if (audioExit != 0 || !audioError.empty()) {
            out.errorCode = "invalid-output";
            out.error = "audio full decode failed: " + audioError;
            return false;
        }
        std::string wavBytes;
        std::string wavError;
        WavData wav;
        if (!readTextFile(decodedWav, wavBytes, wavError) ||
            !parseWavBytes(wavBytes, wav, wavError)) {
            out.errorCode = "invalid-output";
            out.error = "decoded audio WAV invalid: " + wavError;
            return false;
        }
        const std::uint64_t frames = static_cast<std::uint64_t>(wav.pcm.size()) /
                                     static_cast<std::uint64_t>(std::max(1, wav.channels));
        out.audioSamples = frames * kAudioChannels;
        out.audioDurationMs = static_cast<double>(frames) * 1000.0 / static_cast<double>(wav.sampleRate);
        const double expectedFrames = static_cast<double>(expectedDurationUs) * 48000.0 / 1000000.0;
        const double syncSamples = std::fabs(static_cast<double>(frames) - expectedFrames);
        out.audioSyncErrorMs = syncSamples * 1000.0 / 48000.0;
        const double toleranceSamples = std::ceil(48000.0 / fps.toDouble()) + 1024.0;
        out.audioSyncWithinTolerance = syncSamples <= toleranceSamples;
    }
    int parsedFrames = 0;
    std::size_t frameSearch = 0;
    bool gotFrame = false;
    while (true) {
        const std::size_t pos = logText.find("frame=", frameSearch);
        if (pos == std::string::npos) break;
        int value = 0;
        if (fuzzyFindInt(logText, "frame=", value, frameSearch)) {
            parsedFrames = value;
            gotFrame = true;
        }
        frameSearch = pos + 6;
    }
    if (!gotFrame) {
        out.errorCode = "invalid-output";
        out.error = "decoded frame count missing from full decode";
        return false;
    }
    out.videoFrames = parsedFrames;
    if (out.videoFrames != expectedFrames) {
        out.errorCode = "invalid-output";
        out.error = "video frame count mismatch: actual=" + std::to_string(out.videoFrames) +
                    " expected=" + std::to_string(expectedFrames);
        return false;
    }
    const std::size_t durPos = logText.find("Duration:");
    if (durPos != std::string::npos) {
        int h = 0, m = 0;
        double s = 0.0;
        if (std::sscanf(logText.c_str() + durPos + 9, "%d:%d:%lf", &h, &m, &s) == 3)
            out.durationMs = ((h * 60 + m) * 60 + s) * 1000.0;
    }
    const double expectedDurationMs = static_cast<double>(expectedDurationUs) / 1000.0;
    if (out.durationMs <= 0.0)
        out.durationMs = expectedFrames * 1000.0 / fps.toDouble();
    if (std::fabs(out.durationMs - expectedDurationMs) > 1000.0 / fps.toDouble() + 5.0) {
        out.errorCode = "invalid-output";
        out.error = "container duration mismatch: actual_ms=" + std::to_string(out.durationMs) +
                    " expected_ms=" + std::to_string(expectedDurationMs);
        return false;
    }
    if (requireAudio && !out.audioSyncWithinTolerance) {
        out.errorCode = "invalid-output";
        out.error = "audio/video duration mismatch exceeds tolerance: audio_frames=" +
                    std::to_string(out.audioSamples) + " sync_error_ms=" +
                    std::to_string(out.audioSyncErrorMs);
        return false;
    }
    out.fullDecode = true;
    out.containerInspected = true;
    out.ok = true;
    return true;
}

// ── Audio mixdown ─────────────────────────────────────────────────────

bool mixCompositionAudio(const Composition& comp, const json& state,
                         PreparedMedia& media, int64_t durationUs,
                         const std::string& wavPath, std::string& error)
{
    const std::uint64_t totalFrames = static_cast<std::uint64_t>(
        std::llround(static_cast<double>(durationUs) * 48000.0 / 1000000.0));
    if (totalFrames == 0) {
        error = "audio mix duration is zero";
        return false;
    }
    if (totalFrames > 48000ULL * 3600ULL) {
        error = "audio mix exceeds one hour bound";
        return false;
    }
    std::vector<float> mix(static_cast<std::size_t>(totalFrames) * 2, 0.0f);
    const Rational rate(48000, 1);
    for (const auto& layer : comp.audio) {
        const std::string path = resolveAssetPath(state, layer.path, layer.assetId);
        auto found = media.audio.find(path);
        if (found == media.audio.end()) {
            error = "audio media not prepared: " + path;
            return false;
        }
        const AudioPCM& pcm = found->second;
        if (pcm.sampleRate <= 0 || pcm.channels <= 0 || pcm.pcm.empty()) {
            error = "audio media is empty: " + path;
            return false;
        }
        const Rational layerStart(layer.startUs, 1000000);
        const Rational layerEnd(layer.startUs + layer.durationUs, 1000000);
        const Rational sourceStart(layer.sourceStartUs, 1000000);
        const std::uint64_t srcFrames = static_cast<std::uint64_t>(pcm.pcm.size()) /
                                        static_cast<std::uint64_t>(pcm.channels);
        for (std::uint64_t i = 0; i < totalFrames; ++i) {
            const Rational timeline = sampleTimeAtIndex(static_cast<int64_t>(i), rate);
            if (timeline < layerStart || timeline >= layerEnd) continue;
            const Rational source = sourceStart + (timeline - layerStart) * layer.speed;
            const std::int64_t srcIndex = floorInt(source * Rational(pcm.sampleRate, 1));
            if (srcIndex < 0 || static_cast<std::uint64_t>(srcIndex) >= srcFrames) continue;
            float gain = static_cast<float>(layer.volume);
            const int64_t offsetUs = floorInt((timeline - layerStart) * Rational(1000000, 1));
            if (layer.fadeInUs > 0 && offsetUs < layer.fadeInUs)
                gain *= static_cast<float>(offsetUs) / static_cast<float>(layer.fadeInUs);
            const int64_t remainingUs = layer.durationUs - offsetUs;
            if (layer.fadeOutUs > 0 && remainingUs < layer.fadeOutUs)
                gain *= static_cast<float>(std::max<int64_t>(0, remainingUs)) /
                        static_cast<float>(layer.fadeOutUs);
            if (gain <= 0.0f) continue;
            const std::size_t srcBase = static_cast<std::size_t>(srcIndex) *
                                        static_cast<std::size_t>(pcm.channels);
            const float left = pcm.pcm[srcBase] / 32768.0f;
            const float right = pcm.channels > 1 ? pcm.pcm[srcBase + 1] / 32768.0f : left;
            mix[static_cast<std::size_t>(i) * 2] += left * gain;
            mix[static_cast<std::size_t>(i) * 2 + 1] += right * gain;
        }
    }
    std::vector<int16_t> interleaved(static_cast<std::size_t>(totalFrames) * 2);
    for (std::size_t i = 0; i < interleaved.size(); ++i) {
        const float clamped = std::clamp(mix[i], -1.0f, 1.0f);
        interleaved[i] = static_cast<int16_t>(std::lround(clamped * 32767.0f));
    }
    return writeWavFile(wavPath, interleaved, 48000, 2, error);
}

// ── Background export job ─────────────────────────────────────────────

struct ExportJobShared {
    std::mutex mutex;
    bool active = false;
    bool finished = false;
    bool success = false;
    bool cancelled = false;
    std::string jobId;
    std::string projectId;
    std::string outputPath;
    std::string container;
    std::string stage = "queued";
    std::string errorCode;
    std::string error;
    std::string resultJson;
    int width = 0;
    int height = 0;
    int totalFrames = 0;
    int framesDone = 0;
    double fps = 0.0;
    int64_t durationUs = 0;
    double startedMs = 0.0;
    double lastProgressEmitMs = 0.0;
    double lastProgressPercent = -100.0;
    std::string lastProgressStage;
    double pollMaxMs = 0.0;
};

ExportJobShared gExportJob;
std::mutex gLastExportMutex;
struct LastExportInfo {
    std::string jobId;
    std::string projectId;
    std::string path;
};
std::map<std::string, LastExportInfo> gLastExports;
std::mutex gOperationSequenceMutex;
std::uint64_t gOperationSequence = 0;

struct ExportJobInput {
    std::string jobId;
    std::string projectId;
    std::string outputPath;
    VideoExportOptions options;
    std::string stateJson;
    std::uint64_t revision = 0;
    std::string contentHash;
};

void setJobStage(const std::string& stage)
{
    std::lock_guard<std::mutex> lock(gExportJob.mutex);
    gExportJob.stage = stage;
}

void setJobProgress(int framesDone, int framesTotal, const std::string& stage)
{
    std::lock_guard<std::mutex> lock(gExportJob.mutex);
    gExportJob.framesDone = framesDone;
    gExportJob.totalFrames = framesTotal;
    gExportJob.stage = stage;
}

bool jobCancelled()
{
    std::lock_guard<std::mutex> lock(gExportJob.mutex);
    return gExportJob.cancelled;
}

std::uint64_t availableDiskBytesNear(const std::filesystem::path& nearPath)
{
#ifdef _WIN32
    std::error_code ec;
    std::filesystem::path probe = std::filesystem::absolute(nearPath, ec);
    while (!probe.empty() && !std::filesystem::exists(probe, ec)) {
        const auto parent = probe.parent_path();
        if (parent == probe) break;
        probe = parent;
    }
    ULARGE_INTEGER freeBytes{};
    if (!probe.empty() &&
        GetDiskFreeSpaceExW(probe.wstring().c_str(), &freeBytes, nullptr, nullptr)) {
        return static_cast<std::uint64_t>(freeBytes.QuadPart);
    }
#else
    (void)nearPath;
#endif
    return std::numeric_limits<std::uint64_t>::max();
}

std::string formatBytes(std::uint64_t bytes)
{
    char buf[64]{};
    std::snprintf(buf, sizeof(buf), "%.2f GiB",
                  static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0));
    return buf;
}

// Failed/cancelled exports can leave large raw RGB work dirs behind. Keep
// recent dirs for post-mortem diagnostics, but automatically retain only 24h.
void pruneStaleExportWorkDirs(const std::filesystem::path& c09Root)
{
    std::error_code ec;
    if (!std::filesystem::is_directory(c09Root, ec)) return;
    const auto cutoff = std::filesystem::file_time_type::clock::now() -
                        std::chrono::hours(24);
    for (std::filesystem::directory_iterator it(c09Root, ec), end;
         !ec && it != end; it.increment(ec)) {
        std::error_code entryEc;
        const std::string name = it->path().filename().string();
        if (!it->is_directory(entryEc)) continue;
        if (name.rfind("video-export-", 0) != 0) continue;
        const auto mtime = std::filesystem::last_write_time(it->path(), entryEc);
        if (!entryEc && mtime < cutoff)
            std::filesystem::remove_all(it->path(), entryEc);
    }
}

struct ExportWorkDirGuard {
    std::filesystem::path path;
    ~ExportWorkDirGuard() {
        if (path.empty()) return;
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
    }
};

void finishJobFailure(const char* errorCode, const std::string& error,
                      const std::string& stage, const std::string& partialPath)
{
    std::lock_guard<std::mutex> lock(gExportJob.mutex);
    gExportJob.finished = true;
    gExportJob.success = false;
    gExportJob.stage = stage;
    gExportJob.errorCode = errorCode ? errorCode : "export-failed";
    gExportJob.error = error;
    gExportJob.outputPath = partialPath;
    nlohmann::json result = {
        {"job_id", gExportJob.jobId}, {"project_id", gExportJob.projectId},
        {"reason_code", gExportJob.errorCode}, {"reason", error},
        {"stage", stage}, {"partial_path", partialPath}};
    gExportJob.resultJson = result.dump();
}

struct RenderSummary {
    int effectsApplied = 0;
    int keyframedParameters = 0;
    std::vector<std::string> effectsUsed;
    std::vector<std::string> luaEffectsUsed;
};

RenderSummary collectRenderSummary(const Composition& comp, const json& state,
                                   const PreparedMedia& media)
{
    RenderSummary summary;
    std::set<std::string> effectIds;
    std::set<std::string> luaIds;
    for (const auto& layer : comp.layers) {
        for (const auto& fx : layer.effects) {
            ++summary.effectsApplied;
            EffectDefinition def;
            if (lookupEffectDefinition(fx.effectId, media.projectEffects,
                                       media.registryEffects, def)) {
                effectIds.insert(def.effectId);
                if (def.source == "lua_project_object") luaIds.insert(def.effectId);
            }
            for (const auto& entry : fx.inlineTracks) {
                (void)entry;
                ++summary.keyframedParameters;
            }
            if (state.contains("properties") && state["properties"].is_object()) {
                const std::string prefix = fx.instanceId + "/";
                for (auto it = state["properties"].begin(); it != state["properties"].end(); ++it)
                    if (it.key().rfind(prefix, 0) == 0) ++summary.keyframedParameters;
            }
        }
    }
    // Replay FOV and other layer-targeted C04 tracks count as keyframed params.
    if (state.contains("properties") && state["properties"].is_object()) {
        for (const auto& layer : comp.layers) {
            if (layer.kind != "replay") continue;
            const std::string key = propertyTrackKey(layer.id, "fov");
            if (state["properties"].contains(key)) ++summary.keyframedParameters;
        }
    }
    summary.effectsUsed.assign(effectIds.begin(), effectIds.end());
    summary.luaEffectsUsed.assign(luaIds.begin(), luaIds.end());
    return summary;
}

struct ProviderExportLayer {
    std::string layerId;
    std::string rawPath;
    nlohmann::json meta;
    std::vector<int> ordinalByOutput;
};

void runExportWorker(ExportJobInput input)
{
    const double workerStart = nowMs();
    try {
        ensureBuiltinEffects();
        json state = json::parse(input.stateJson, nullptr, false);
        if (state.is_discarded() || !state.is_object()) {
            finishJobFailure("invalid-state", "project state is invalid JSON", "validate", "");
            return;
        }
        // Resolve composition from the captured state directly.
        json compJson;
        bool found = false;
        extractCompositionJsonFromState(state, compJson, found);
        std::string error;
        if (!found && !buildFallbackComposition(state, compJson, error)) {
            finishJobFailure("composition-missing", error, "validate", input.outputPath);
            return;
        }
        Composition comp;
        if (!parseCompositionJson(compJson, comp, error)) {
            finishJobFailure("invalid-composition", error, "validate", input.outputPath);
            return;
        }
        const bool hadCompositionAudio = !comp.audio.empty();
        appendC08AudioClips(state, comp);
        const bool useC08AudioState = !hadCompositionAudio && !comp.audio.empty();
        int width = input.options.width > 0 ? input.options.width : comp.width;
        int height = input.options.height > 0 ? input.options.height : comp.height;
        if (width < kMinDimension || width > kMaxDimension ||
            height < kMinDimension || height > kMaxDimension) {
            finishJobFailure("invalid-settings", "output dimensions out of supported range",
                             "validate", input.outputPath);
            return;
        }
        Rational fps = comp.fps;
        if (!input.options.fps.empty()) {
            if (!parseRational(input.options.fps, fps) || fps.num <= 0 || fps.den <= 0 ||
                fps.toDouble() > 1000.0) {
                finishJobFailure("invalid-settings", "output fps rational invalid",
                                 "validate", input.outputPath);
                return;
            }
        }
        std::string container = lowerString(input.options.container);
        if (container.empty()) {
            const std::string ext = extensionOf(input.outputPath);
            if (ext == ".mp4") container = "mp4";
            else if (ext == ".mov") container = "mov";
            else if (ext == ".mkv") container = "mkv";
            else if (ext == ".avi") container = "avi";
        }
        if (container != "mp4" && container != "mov") {
            finishJobFailure("container-unsupported",
                             "container '" + container +
                             "' is unsupported by the bundled FFmpeg build; supported containers: mp4, mov",
                             "validate", input.outputPath);
            return;
        }
        if (input.outputPath.empty()) {
            finishJobFailure("invalid-settings", "output path is required",
                             "validate", "");
            return;
        }
        const std::string outputPath = fs::absolute(input.outputPath).make_preferred().string();
        comp.width = width;
        comp.height = height;
        comp.fps = fps;
        const int64_t expectedFrames = frameCountForDuration(
            Rational(comp.durationUs, 1000000), fps);
        if (expectedFrames <= 0 || expectedFrames > kMaxFrames) {
            finishJobFailure("invalid-composition", "output frame count out of supported range",
                             "validate", outputPath);
            return;
        }
        const int totalFrames = static_cast<int>(expectedFrames);
        {
            std::lock_guard<std::mutex> lock(gExportJob.mutex);
            gExportJob.width = width;
            gExportJob.height = height;
            gExportJob.fps = fps.toDouble();
            gExportJob.durationUs = comp.durationUs;
            gExportJob.totalFrames = totalFrames;
            gExportJob.container = container;
        }
        PreparedMedia media;
        std::string reasonCode;
        std::string missingLayer;
        if (!prepareCompositionMedia(input.projectId, comp, state, media,
                                     reasonCode, error, &missingLayer)) {
            finishJobFailure(reasonCode.c_str(), error, "validate", outputPath);
            return;
        }
        const RenderSummary summary = collectRenderSummary(comp, state, media);
        const fs::path c09Root = fs::path("replays") / "exports" / "_c09";
        pruneStaleExportWorkDirs(c09Root);
        const fs::path workDir = c09Root / input.jobId;
        std::error_code ec;
        fs::remove_all(workDir, ec);
        fs::create_directories(workDir, ec);
        if (ec) {
            finishJobFailure("temp-dir-failed", "cannot create export work directory",
                             "validate", outputPath);
            return;
        }
        // Own and clean the temp directory on every exit path (success,
        // failure, cancellation, exception) so raw-frame temp data cannot leak.
        ExportWorkDirGuard workDirGuard{workDir};
        if (fs::path(outputPath).has_parent_path())
            fs::create_directories(fs::path(outputPath).parent_path(), ec);

        // Bounded disk-space preflight. Provider passes retain one RGB file per
        // replay layer until composition; non-in-place compositions add one
        // composed RGB file. Fail with an explicit, actionable error before
        // writing instead of exhausting the volume at an arbitrary frame.
        {
            const std::uint64_t frameBytes =
                static_cast<std::uint64_t>(width) * static_cast<std::uint64_t>(height) * 3ULL;
            int replayLayerCount = 0;
            for (const LayerSpec& layer : comp.layers)
                if (layer.kind == "replay") ++replayLayerCount;
            const std::uint64_t providerBytes =
                frameBytes * static_cast<std::uint64_t>(totalFrames) *
                static_cast<std::uint64_t>(replayLayerCount);
            const std::uint64_t composedBytes =
                replayLayerCount == 1 ? 0ULL
                                      : frameBytes * static_cast<std::uint64_t>(totalFrames);
            const std::uint64_t audioBytes =
                input.options.includeAudio && !comp.audio.empty()
                    ? static_cast<std::uint64_t>(std::max<int64_t>(comp.durationUs, 0)) *
                          96000ULL / 1000000ULL + 16ULL * 1024ULL * 1024ULL
                    : 0ULL;
            const std::uint64_t safetyBytes = 128ULL * 1024ULL * 1024ULL;
            const std::uint64_t requiredBytes =
                providerBytes + composedBytes + audioBytes + safetyBytes;
            const std::uint64_t freeBytes = availableDiskBytesNear(workDir);
            emitC09("creative.render.disk_preflight", "disk-preflight",
                    {{"job_id", input.jobId}, {"project_id", input.projectId},
                     {"temp_root", c09Root.string()},
                     {"frame_bytes", frameBytes}, {"total_frames", totalFrames},
                     {"replay_layers", replayLayerCount},
                     {"estimated_provider_bytes", providerBytes},
                     {"estimated_composed_bytes", composedBytes},
                     {"estimated_required_bytes", requiredBytes},
                     {"available_bytes", freeBytes},
                     {"sufficient", freeBytes >= requiredBytes}},
                    input.projectId);
            if (freeBytes < requiredBytes) {
                const std::string reason =
                    "insufficient disk space for export temp frames: need " +
                    formatBytes(requiredBytes) + ", free " + formatBytes(freeBytes) +
                    " near " + c09Root.string() +
                    " (raw RGB frames are required by the offline provider pass)";
                finishJobFailure("insufficient-disk-space", reason, "validate", outputPath);
                return;
            }
        }

        // ── Real 3D replay provider pass ────────────────────────────────
        // Every replay layer is rendered offscreen by the dedicated engine
        // child process from verified C05/C06 state before CPU composition.
        setJobStage("provider");
        std::vector<ProviderExportLayer> providerLayers;
        providerLayers.reserve(comp.layers.size());
        double providerWallMs = 0.0;
        double providerReconstructMs = 0.0;
        double providerRenderMs = 0.0;
        double providerReadbackMs = 0.0;
        double providerRawWriteMs = 0.0;
        json providerSummary = json::array();
        auto safeId = [](const std::string& id) {
            std::string out;
            for (char ch : id) out.push_back(std::isalnum(static_cast<unsigned char>(ch)) ? ch : '_');
            return out.empty() ? std::string("layer") : out;
        };
        for (const LayerSpec& layer : comp.layers) {
            if (layer.kind != "replay") continue;
            if (jobCancelled()) {
                finishJobFailure("cancelled", "export cancelled", "provider", outputPath);
                return;
            }
            std::vector<ReplayFrameProvider::FrameRequest> requests;
            std::vector<int> outputIndices;
            for (int i = 0; i < totalFrames; ++i) {
                const Rational timeline = frameToTimeline(i, fps);
                const int64_t timelineUs = floorInt(timeline * Rational(1000000, 1));
                if (timelineUs < layer.startUs || timelineUs >= layer.endUs) continue;
                int64_t sourceTimeUs = 0;
                std::string sourceError;
                if (!evaluateReplaySourceTime(layer, timelineUs, sourceTimeUs, sourceError)) {
                    finishJobFailure("source-time-invalid", sourceError, "provider", outputPath);
                    return;
                }
                ReplayFrameProvider::FrameRequest fr;
                fr.output_index = i;
                fr.timeline_us = timelineUs;
                fr.source_time_us = sourceTimeUs;
                fr.track_time_us = timelineUs;
                requests.push_back(fr);
                outputIndices.push_back(i);
            }
            if (requests.empty()) continue;
            const std::string rawFile = (workDir / ("replay_" + safeId(layer.id) + ".rgb")).string();
            json meta;
            std::string providerCode, providerError;
            const double pStart = nowMs();
            const bool providerOk = runReplayProviderLayer(
                input.projectId, state, comp, layer, requests, rawFile,
                meta, providerCode, providerError);
            const double pWall = nowMs() - pStart;
            if (!providerOk) {
                fs::remove(rawFile, ec);
                finishJobFailure(providerCode.empty() ? "frame-provider-unavailable"
                                                      : providerCode.c_str(),
                                 providerError.empty() ? "real 3D replay provider failed" : providerError,
                                 "provider", outputPath);
                return;
            }
            providerWallMs += pWall;
            providerReconstructMs += meta.value("reconstruct_ms", 0.0);
            providerRenderMs += meta.value("render_ms", 0.0);
            providerReadbackMs += meta.value("readback_ms", 0.0);
            providerRawWriteMs += meta.value("raw_write_ms", 0.0);
            ProviderExportLayer entry;
            entry.layerId = layer.id;
            entry.rawPath = rawFile;
            entry.meta = meta;
            entry.ordinalByOutput.assign(totalFrames, -1);
            for (std::size_t ord = 0; ord < outputIndices.size(); ++ord)
                entry.ordinalByOutput[static_cast<std::size_t>(outputIndices[ord])] =
                    static_cast<int>(ord);
            providerLayers.push_back(std::move(entry));
            const json& metaFrames = meta.value("frames", json::array());
            if (metaFrames.is_array() && !metaFrames.empty()) {
                const std::size_t sampleOrds[3] = {
                    0, metaFrames.size() / 2, metaFrames.size() - 1};
                for (std::size_t si = 0; si < 3; ++si) {
                    const std::size_t ord = sampleOrds[si];
                    if (si == 2 && ord == sampleOrds[1]) continue;
                    json fields = providerFrameEventFields(input.projectId, input.jobId, "",
                                                           layer, metaFrames[ord], &meta);
                    emitC09("creative.render.replay_frame", "replay-3d-offscreen", fields,
                            input.projectId);
                }
            }
            providerSummary.push_back({
                {"layer_id", layer.id}, {"replay_path", meta.value("replay_path", std::string())},
                {"camera_id", meta.value("camera_id", std::string())},
                {"source_hash", meta.value("source_hash", std::string())},
                {"map_path", meta.value("map_path", std::string())},
                {"map_name", meta.value("map_name", std::string())},
                {"record_id", meta.value("record_id", std::string())},
                {"tick_rate", meta.value("tick_rate", 0u)},
                {"total_ticks", meta.value("total_ticks", 0u)},
                {"width", meta.value("width", 0)}, {"height", meta.value("height", 0)},
                {"frame_count", meta.value("frame_count", 0)},
                {"frames_rendered", meta.value("frames_rendered", 0)},
                {"init_ms", meta.value("init_ms", 0.0)},
                {"reconstruct_ms", meta.value("reconstruct_ms", 0.0)},
                {"render_ms", meta.value("render_ms", 0.0)},
                {"readback_ms", meta.value("readback_ms", 0.0)},
                {"raw_write_ms", meta.value("raw_write_ms", 0.0)},
                {"frame_loop_ms", meta.value("frame_loop_ms", 0.0)},
                {"provider_wall_ms", pWall},
                {"outcome", "rendered"}});
            setJobProgress(0, totalFrames, "provider");
        }

        // When exactly one provider layer covers every output frame in order,
        // composite each frame in place over its provider RGB file. This avoids
        // a second 1080p raw file (1.49 GiB for 4s@60fps) and halves disk I/O.
        bool inPlaceRaw = false;
        if (providerLayers.size() == 1 &&
            providerLayers.front().ordinalByOutput.size() == static_cast<std::size_t>(totalFrames)) {
            inPlaceRaw = true;
            for (int i = 0; i < totalFrames; ++i) {
                if (providerLayers.front().ordinalByOutput[static_cast<std::size_t>(i)] != i) {
                    inPlaceRaw = false;
                    break;
                }
            }
        }
        const std::string rawPath = inPlaceRaw
            ? providerLayers.front().rawPath
            : (workDir / "frames.rgb").string();
        const std::string audioPath = (workDir / "audio.wav").string();
        {
            const std::uint64_t frameBytes =
                static_cast<std::uint64_t>(width) * static_cast<std::uint64_t>(height) * 3ULL;
            const std::uint64_t necessary =
                (inPlaceRaw ? 0ULL : frameBytes * static_cast<std::uint64_t>(totalFrames)) +
                64ULL * 1024ULL * 1024ULL;
            const std::uint64_t freeBytes = availableDiskBytesNear(workDir);
            if (freeBytes < necessary) {
                const std::string reason =
                    "insufficient disk space for composed raw frames: need " +
                    formatBytes(necessary) + ", free " + formatBytes(freeBytes) +
                    " near " + workDir.string();
                finishJobFailure("insufficient-disk-space", reason, "render", outputPath);
                return;
            }
        }
        const int midFrame = totalFrames / 2;
        std::vector<std::uint8_t> expectedMidRgb;
        std::string renderError;
        const double renderStart = nowMs();
        setJobStage("render");
        {
            std::ofstream raw;
            std::fstream inPlace;
            if (inPlaceRaw) {
                inPlace.open(rawPath, std::ios::in | std::ios::out | std::ios::binary);
                if (!inPlace.is_open()) {
                    finishJobFailure("temp-file-failed", "cannot open in-place raw frame output",
                                     "render", outputPath);
                    return;
                }
            } else {
                raw.open(rawPath, std::ios::binary | std::ios::trunc);
                if (!raw.is_open()) {
                    finishJobFailure("temp-file-failed", "cannot open raw frame output", "render", outputPath);
                    return;
                }
            }
            FrameBuffer frame;
            for (int i = 0; i < totalFrames; ++i) {
                if (jobCancelled()) {
                    if (inPlaceRaw) inPlace.close(); else raw.close();
                    finishJobFailure("cancelled", "export cancelled", "render", outputPath);
                    return;
                }
                const Rational timeline = frameToTimeline(i, fps);
                const int64_t timelineUs = floorInt(timeline * Rational(1000000, 1));
                RenderEventContext ev;
                ev.jobId = input.jobId;
                ev.projectId = input.projectId;
                ev.emitEffectApplied = (i == 0);
                ev.emitParameterEvents = true;
                ev.frameIndex = i;
                ev.totalFrames = totalFrames;
                for (const ProviderExportLayer& pl : providerLayers) {
                    const int ordinal = pl.ordinalByOutput[static_cast<std::size_t>(i)];
                    if (ordinal < 0) {
                        media.replayFrames.erase(pl.layerId);
                        continue;
                    }
                    ReplayProviderImage image;
                    std::string frameError;
                    const bool frameLoaded = inPlaceRaw
                        ? loadProviderFrameFromStream(pl.meta, ordinal, inPlace, width, height,
                                                      image, frameError)
                        : loadProviderFrameOrdinal(pl.meta, pl.rawPath, ordinal, width, height,
                                                   image, frameError);
                    if (!frameLoaded) {
                        if (inPlaceRaw) inPlace.close(); else raw.close();
                        finishJobFailure("frame-provider-read-failed", frameError,
                                         "provider", outputPath);
                        return;
                    }
                    media.replayFrames[pl.layerId] = std::move(image);
                }
                if (!renderCompositionFrame(input.projectId, comp, state, media,
                                            i, totalFrames, timelineUs, frame,
                                            renderError, ev)) {
                    if (inPlaceRaw) inPlace.close(); else raw.close();
                    finishJobFailure("render-failed", renderError, "render", outputPath);
                    return;
                }
                const std::vector<std::uint8_t> rgb = frameBufferToRgb(frame);
                if (inPlaceRaw) {
                    inPlace.seekp(static_cast<std::streamoff>(
                        static_cast<std::size_t>(i) * rgb.size()));
                    inPlace.write(reinterpret_cast<const char*>(rgb.data()),
                                  static_cast<std::streamsize>(rgb.size()));
                    inPlace.flush();
                    if (!inPlace.good()) {
                        const std::uint64_t freeAfter = availableDiskBytesNear(workDir);
                        inPlace.close();
                        finishJobFailure("temp-write-failed",
                                         "failed writing composed raw frames at frame " +
                                         std::to_string(i + 1) + "/" + std::to_string(totalFrames) +
                                         "; disk free " + formatBytes(freeAfter) +
                                         "; temp dir " + workDir.string(),
                                         "render", outputPath);
                        return;
                    }
                } else {
                    raw.write(reinterpret_cast<const char*>(rgb.data()),
                              static_cast<std::streamsize>(rgb.size()));
                    if (!raw.good()) {
                        const std::uint64_t freeAfter = availableDiskBytesNear(workDir);
                        raw.close();
                        finishJobFailure("temp-write-failed",
                                         "failed writing raw frames at frame " +
                                         std::to_string(i + 1) + "/" + std::to_string(totalFrames) +
                                         "; disk free " + formatBytes(freeAfter) +
                                         "; temp dir " + workDir.string(),
                                         "render", outputPath);
                        return;
                    }
                }
                if (i == midFrame) expectedMidRgb = rgb;
                setJobProgress(i + 1, totalFrames, "render");
            }
            if (inPlaceRaw) inPlace.close(); else raw.close();
        }
        const double renderMs = nowMs() - renderStart;
        // Provider raw frames are no longer needed after composition; free the
        // large temp RGB files before audio/encode/validation peak disk use.
        for (const ProviderExportLayer& pl : providerLayers) {
            if (inPlaceRaw && pl.rawPath == rawPath) continue; // final composed raw
            fs::remove(pl.rawPath, ec);
        }

        bool requireAudio = input.options.includeAudio && !comp.audio.empty();
        std::string audioMixError;
        std::string audioMixOwner = "C09.mixCompositionAudio";
        std::string audioMixHash;
        const double audioStart = nowMs();
        if (requireAudio) {
            setJobStage("audio");
            if (useC08AudioState) {
                AudioExportResult c08 = exportAudioFromState(
                    state, input.projectId, "main", audioPath, 0, comp.durationUs);
                if (!c08.ok) {
                    finishJobFailure("audio-mix-failed",
                                     c08.error.empty() ? "C08 audio mixdown failed" : c08.error,
                                     "audio", outputPath);
                    return;
                }
                audioMixOwner = "C08.exportAudioFromState";
                audioMixHash = c08.mix_hash;
            } else if (!mixCompositionAudio(comp, state, media, comp.durationUs,
                                            audioPath, audioMixError)) {
                finishJobFailure("audio-mix-failed", audioMixError, "audio", outputPath);
                return;
            }
        }
        const double audioMs = nowMs() - audioStart;

        // Encode via the existing external FFmpeg process convention.
        setJobStage("encode");
        const double encodeStart = nowMs();
        const int crf = std::clamp(input.options.crf, 0, 51);
        const int audioBitrate = std::clamp(input.options.audioBitrateKbps, 32, 512);
        std::vector<std::string> encodeArgs = {
            "-y", "-hide_banner", "-loglevel", "error",
            "-f", "rawvideo", "-pixel_format", "rgb24",
            "-video_size", std::to_string(width) + "x" + std::to_string(height),
            "-framerate", rationalFpsArgument(fps),
            "-i", rawPath};
        if (requireAudio)
            encodeArgs.insert(encodeArgs.end(), {"-i", audioPath});
        encodeArgs.insert(encodeArgs.end(), {
            "-c:v", "libx264", "-preset", "medium", "-crf", std::to_string(crf),
            "-pix_fmt", "yuv420p", "-frames:v", std::to_string(totalFrames)});
        if (requireAudio) {
            encodeArgs.insert(encodeArgs.end(), {"-c:a", "aac", "-b:a",
                std::to_string(audioBitrate) + "k", "-shortest"});
        } else {
            encodeArgs.insert(encodeArgs.end(), {"-an"});
        }
        encodeArgs.push_back(outputPath);
        const std::string encodeLog = (workDir / "encode.log").string();
        int encodeExit = -1;
        std::string encodeError;
        runProcessCapture(ffmpegExecutable(), encodeArgs, encodeLog, encodeExit,
                          encodeError, 300000.0);
        std::string encodeLogText;
        std::string logReadError;
        readTextFile(encodeLog, encodeLogText, logReadError);
        const double encodeMs = nowMs() - encodeStart;
        if (encodeExit != 0 || !encodeError.empty() ||
            !fs::is_regular_file(outputPath, ec) || fs::file_size(outputPath, ec) == 0) {
            fs::remove(outputPath, ec);
            std::string tail = encodeLogText.size() > 800
                ? encodeLogText.substr(encodeLogText.size() - 800) : encodeLogText;
            finishJobFailure("encode-failed",
                             "FFmpeg encode failed (exit=" + std::to_string(encodeExit) +
                             "): " + (encodeError.empty() ? tail : encodeError),
                             "encode", outputPath);
            return;
        }

        // Full-decode and container validation before success.
        setJobStage("validate");
        const double validateStart = nowMs();
        OutputValidation validation;
        if (!validateEncodedOutput(outputPath, container, width, height, fps,
                                   totalFrames, comp.durationUs, requireAudio,
                                   workDir.string(), validation)) {
            fs::remove(outputPath, ec);
            finishJobFailure("validation-failed", validation.error, "validate", outputPath);
            return;
        }

        // Preview / encoder-input / decoded-output frame alignment checks.
        const Rational midTimeline = frameToTimeline(midFrame, fps);
        const int64_t midTimelineUs = floorInt(midTimeline * Rational(1000000, 1));
        double previewMeanDiff = 255.0;
        bool previewCompared = false;
        {
            std::lock_guard<std::mutex> lock(gPreviewMutex);
            const auto foundPreview = gPreviewSnapshots.find(previewKey(input.projectId, midTimelineUs));
            if (foundPreview != gPreviewSnapshots.end() &&
                foundPreview->second.width == width && foundPreview->second.height == height) {
                previewCompared = true;
                previewMeanDiff = meanAbsDiffRgb(expectedMidRgb, foundPreview->second.rgb);
            }
        }
        double encoderMeanDiff = 255.0;
        if (!expectedMidRgb.empty()) {
            std::ifstream rawInput(rawPath, std::ios::binary);
            const std::size_t frameBytes = static_cast<std::size_t>(width) * height * 3;
            std::vector<std::uint8_t> rawMid(frameBytes, 0);
            rawInput.seekg(static_cast<std::streamoff>(static_cast<std::size_t>(midFrame) * frameBytes));
            rawInput.read(reinterpret_cast<char*>(rawMid.data()),
                          static_cast<std::streamsize>(frameBytes));
            encoderMeanDiff = meanAbsDiffRgb(expectedMidRgb, rawMid);
        }
        double decodedMeanDiff = 255.0;
        bool decodedCompared = false;
        std::string decodedError;
        {
            std::vector<std::uint8_t> decodedRgb;
            if (decodeMfFrameRgb(outputPath, midFrame, width, height, decodedRgb, decodedError) &&
                !decodedRgb.empty()) {
                decodedCompared = true;
                decodedMeanDiff = meanAbsDiffRgb(expectedMidRgb, decodedRgb);
            }
        }
        const bool previewAligned = encoderMeanDiff <= 0.01 &&
            (!previewCompared || previewMeanDiff <= 4.0) &&
            (!decodedCompared || decodedMeanDiff <= 40.0);
        const std::string outputHash = fileSha256(outputPath, &error);
        if (outputHash.size() != 64) {
            finishJobFailure("validation-failed", "cannot hash validated output",
                             "validate", outputPath);
            return;
        }
        const double validateMs = nowMs() - validateStart;
        const double totalMs = nowMs() - workerStart;
        const std::uint64_t fileBytes = fs::file_size(outputPath, ec);
        const double audioDurationMs = validation.audioPresent
            ? validation.audioDurationMs : 0.0;
        const double audioExpectedMs = static_cast<double>(comp.durationUs) / 1000.0;
        const double outputDurationMs = static_cast<double>(totalFrames) * 1000.0 / fps.toDouble();
        nlohmann::json validationJson = {
            {"full_decode", true},
            {"container_inspected", true},
            {"decoded_video_frames", validation.videoFrames},
            {"expected_video_frames", totalFrames},
            {"decoded_audio_present", validation.audioPresent},
            {"decoded_audio_samples", validation.audioSamples},
            {"audio_duration_ms", audioDurationMs},
            {"audio_expected_ms", audioExpectedMs},
            {"audio_sync_error_ms", validation.audioSyncErrorMs},
            {"audio_sync_within_tolerance", validation.audioPresent ?
                validation.audioSyncWithinTolerance : true},
            {"audio_codec", validation.audioCodec},
            {"video_codec", validation.codec},
            {"preview_compared", previewCompared},
            {"preview_mean_diff", previewMeanDiff},
            {"encoder_input_mean_diff", encoderMeanDiff},
            {"decoded_frame_compared", decodedCompared},
            {"decoded_mean_diff", decodedMeanDiff},
            {"decoded_decode_note", decodedError},
            {"preview_export_aligned", previewAligned},
            {"effect_instances", summary.effectsApplied},
            {"keyframed_parameters", summary.keyframedParameters},
            {"lua_effects_used", summary.luaEffectsUsed}};
        nlohmann::json result = {
            {"job_id", input.jobId},
            {"project_id", input.projectId},
            {"path", outputPath},
            {"sha256", outputHash},
            {"byte_size", fileBytes},
            {"container", container},
            {"codec", validation.codec},
            {"width", width},
            {"height", height},
            {"fps", rationalFpsArgument(fps)},
            {"duration_ms", outputDurationMs},
            {"video_frames", validation.videoFrames},
            {"expected_video_frames", totalFrames},
            {"audio_present", validation.audioPresent},
            {"audio_samples", validation.audioSamples},
            {"audio_duration_ms", audioDurationMs},
            {"audio_sync_error_ms", validation.audioSyncErrorMs},
            {"audio_sync_within_tolerance", validation.audioSyncWithinTolerance},
            {"full_decode", true},
            {"container_inspected", true},
            {"preview_export_aligned", previewAligned},
            {"preview_mean_diff", previewMeanDiff},
            {"encoder_input_mean_diff", encoderMeanDiff},
            {"decoded_frame_compared", decodedCompared},
            {"decoded_mean_diff", decodedMeanDiff},
            {"replay_ids", media.replayIds},
            {"effects_used", summary.effectsUsed},
            {"lua_effects_used", summary.luaEffectsUsed},
            {"effect_instances_applied", summary.effectsApplied},
            {"keyframed_parameters", summary.keyframedParameters},
            {"validation", validationJson},
            {"render_ms", renderMs},
            {"composite_ms", renderMs},
            {"provider_ms", providerWallMs},
            {"provider_reconstruct_ms", providerReconstructMs},
            {"provider_render_ms", providerRenderMs},
            {"provider_readback_ms", providerReadbackMs},
            {"provider_raw_write_ms", providerRawWriteMs},
            {"replay_provider_layers", providerSummary},
            {"audio_mix_ms", audioMs},
            {"audio_mix_owner", audioMixOwner},
            {"audio_mix_hash", audioMixHash},
            {"encode_ms", encodeMs},
            {"validate_ms", validateMs},
            {"worker_ms", totalMs},
            {"background", true},
            {"completed_at_utc", utcStamp()}};
        {
            std::lock_guard<std::mutex> lock(gExportJob.mutex);
            gExportJob.finished = true;
            gExportJob.success = true;
            gExportJob.stage = "done";
            gExportJob.framesDone = totalFrames;
            gExportJob.resultJson = result.dump();
        }
        // Temp work files are not part of the validated output.
        fs::remove_all(workDir, ec);
    } catch (const std::exception& exception) {
        finishJobFailure("worker-exception", exception.what(), "worker", input.outputPath);
    } catch (...) {
        finishJobFailure("worker-exception", "unknown video export worker failure",
                         "worker", input.outputPath);
    }
}

// ── Package, probe and preview helpers ────────────────────────────────

json normalizeAssetRefs(const json& value)
{
    if (value.is_string()) {
        const std::string text = value.get<std::string>();
        std::error_code ec;
        if (!text.empty() && text.size() < 1024 && fs::is_regular_file(text, ec)) {
            const std::string hash = fileSha256(text);
            if (hash.size() == 64) return "sha256:" + hash;
        }
        return value;
    }
    if (value.is_array()) {
        json out = json::array();
        for (const auto& item : value) out.push_back(normalizeAssetRefs(item));
        return out;
    }
    if (value.is_object()) {
        json out = json::object();
        for (auto it = value.begin(); it != value.end(); ++it)
            out[it.key()] = normalizeAssetRefs(it.value());
        return out;
    }
    return value;
}

std::string compositionContentHash(const json& compositionObject,
                                   const json& state)
{
    json canonical = {
        {"composition", normalizeAssetRefs(compositionObject)},
        {"effects", json::array()},
        {"property_tracks", json::array()}};
    if (state.contains("objects") && state["objects"].is_object()) {
        for (auto it = state["objects"].begin(); it != state["objects"].end(); ++it) {
            if (!it.value().is_object() || it.value().value("deleted", false)) continue;
            EffectDefinition def;
            std::string defError;
            if (parseEffectDefinitionObject(it.value(), def, defError)) {
                json item = {{"effect_id", def.effectId}, {"name", def.name},
                             {"description", def.description}, {"kind", def.kind}};
                if (def.kind == "color_matrix") item["matrix"] = def.matrix;
                if (def.kind == "pipeline") item["steps"] = def.steps;
                canonical["effects"].push_back(item);
            }
        }
    }
    std::sort(canonical["effects"].begin(), canonical["effects"].end(),
        [](const json& a, const json& b) {
            return a.value("effect_id", std::string()) < b.value("effect_id", std::string());
        });
    if (state.contains("properties") && state["properties"].is_object()) {
        for (auto it = state["properties"].begin(); it != state["properties"].end(); ++it)
            canonical["property_tracks"].push_back({{"key", it.key()}, {"track", it.value()}});
        std::sort(canonical["property_tracks"].begin(), canonical["property_tracks"].end(),
            [](const json& a, const json& b) {
                return a.value("key", std::string()) < b.value("key", std::string());
            });
    }
    return bytesSha256(canonical.dump());
}

json replacePathsInJson(const json& value, const std::map<std::string, std::string>& mapping)
{
    if (value.is_string()) {
        std::string text = value.get<std::string>();
        bool changed = false;
        for (const auto& entry : mapping) {
            std::size_t pos = 0;
            while ((pos = text.find(entry.first, pos)) != std::string::npos) {
                text.replace(pos, entry.first.size(), entry.second);
                pos += entry.second.size();
                changed = true;
            }
        }
        return changed ? json(text) : value;
    }
    if (value.is_array()) {
        json out = json::array();
        for (const auto& item : value) out.push_back(replacePathsInJson(item, mapping));
        return out;
    }
    if (value.is_object()) {
        json out = json::object();
        for (auto it = value.begin(); it != value.end(); ++it)
            out[it.key()] = replacePathsInJson(it.value(), mapping);
        return out;
    }
    return value;
}

void collectPathStrings(const json& value, std::set<std::string>& out)
{
    if (value.is_string()) {
        const std::string text = value.get<std::string>();
        if ((text.rfind("replays/", 0) == 0 || text.rfind("replays\\", 0) == 0)) {
            out.insert(text);
            return;
        }
        if (!text.empty() && (text[0] == '{' || text[0] == '[')) {
            json parsed = json::parse(text, nullptr, false);
            if (!parsed.is_discarded()) collectPathStrings(parsed, out);
        }
        return;
    }
    if (value.is_array()) {
        for (const auto& item : value) collectPathStrings(item, out);
    } else if (value.is_object()) {
        for (auto it = value.begin(); it != value.end(); ++it)
            collectPathStrings(it.value(), out);
    }
}

bool copyAssetsForPackage(const json& state, const json& compositionJson,
                          const std::string& packagePath, json& assetsOut,
                          std::string& error)
{
    std::set<std::string> paths;
    collectPathStrings(compositionJson, paths);
    for (const auto& path : paths) {
        std::error_code ec;
        if (!fs::is_regular_file(path, ec)) {
            error = "package asset is missing: " + path;
            return false;
        }
        const std::uint64_t size = fs::file_size(path, ec);
        if (ec || size > 32ULL * 1024ULL * 1024ULL) {
            error = "package asset exceeds 32 MiB bound or is unreadable: " + path;
            return false;
        }
        std::string bytes;
        if (!readTextFile(path, bytes, error)) return false;
        const std::string hash = bytesSha256(bytes);
        std::string mediaType = "application/octet-stream";
        const std::string ext = extensionOf(path);
        if (ext == ".png") mediaType = "image/png";
        else if (ext == ".jpg" || ext == ".jpeg") mediaType = "image/jpeg";
        else if (ext == ".wav") mediaType = "audio/wav";
        else if (ext == ".json" || ext == ".jsonl") mediaType = "application/json";
        assetsOut.push_back({
            {"original_path", path},
            {"filename", fs::path(path).filename().string()},
            {"media_type", mediaType},
            {"byte_size", bytes.size()},
            {"sha256", hash},
            {"data_base64", base64Encode(bytes)}});
    }
    (void)state;
    (void)packagePath;
    return true;
}

bool parseJsonFileStrict(const std::string& path, json& out, std::string& error)
{
    std::string text;
    if (!readTextFile(path, text, error)) return false;
    out = json::parse(text, nullptr, false);
    if (out.is_discarded()) {
        error = "invalid JSON: " + path;
        return false;
    }
    return true;
}

bool submitKernelOp(const std::string& projectId, const std::string& operationType,
                    const std::string& operationId, const std::string& targetObject,
                    const std::string& targetProperty, const json& args,
                    std::string& error)
{
    const ProjectQuery query = CreativeKernel::instance().queryProject(projectId, "main");
    if (!query.found) {
        error = query.error.empty() ? "project-not-found" : query.error;
        return false;
    }
    OperationRequest request;
    request.schema_version = "2";
    request.operation_id = operationId;
    request.project_id = projectId;
    request.branch_id = "main";
    request.operation_type = operationType;
    request.author = "local";
    request.client_id = "console";
    request.session_id = "video_c09";
    request.interface_name = "video_c09";
    request.base_revision = query.revision;
    request.target_object_id = targetObject;
    request.target_property = targetProperty;
    request.args_json = args.dump();
    const OperationResult result = CreativeKernel::instance().submit(request);
    if (!result.accepted) {
        error = result.reason_code + ": " + result.reason;
        return false;
    }
    return true;
}

std::string nextOpId(const char* prefix)
{
    std::lock_guard<std::mutex> lock(gOperationSequenceMutex);
    return std::string(prefix) + "-" + std::to_string(nowUs()) + "-" +
           std::to_string(++gOperationSequence);
}

ReplayBodyPartState demoBodyPart(uint8_t partId, uint8_t parentId,
                                    const glm::vec3& position)
{
    ReplayBodyPartState part;
    part.partId = partId;
    part.parentPartId = parentId;
    part.position = position;
    part.rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    part.scale = glm::vec3(1.0f);
    return part;
}

void writeDemoReplayFixture(const std::string& path, int totalTicks = 120)
{
    std::error_code ec;
    if (fs::path(path).has_parent_path())
        fs::create_directories(fs::path(path).parent_path(), ec);

    ReplayRecorder recorder;
    ReplayCapture::configureNextSession("gameplay", path, true, nullptr);
    recorder.beginRecording(42.0f, "grasslands");
    recorder.registerAsset("map:active", "map_glb", "assets/maps/grasslands.glb",
                           {}, "basic", "world");
    recorder.registerAsset("model:player", "actor_glb",
                           "assets/entity/player/default/mimita-char-no-animations-v4.glb",
                           {}, "basic", "player");
    recorder.registerAsset("model:revolver", "weapon_glb",
                           "assets/objects/weapons/mimita-revolver-v1.glb",
                           {}, "basic", "weapon");
    recorder.registerAsset("model:shotgun", "weapon_glb",
                           "assets/objects/weapons/mimita-shotgun-v1.glb",
                           {}, "basic", "weapon");
    recorder.registerAsset("texture:outfit", "texture", "assets/outfits/suitv4debug.png",
                           {}, "", "outfit");
    ReplayWorldMetadata world;
    world.mapAssetId = "map:active";
    world.mapPath = "assets/maps/grasslands.glb";
    world.materials = {
        ReplayMaterialReference{"default", "", "basic"},
        ReplayMaterialReference{"concrete", "", "basic"},
        ReplayMaterialReference{"wood", "", "basic"}};
    recorder.setWorldMetadata(world);
    ReplayLightingState lighting;
    lighting.directionalLight = glm::vec3(-0.3289f, -0.0940f, -0.9397f);
    lighting.ambientStrength = 0.72f;
    lighting.diffuseStrength = 1.0f;
    lighting.edgeDarkness = 0.81f;
    lighting.edgeWidth = 1.02f;
    lighting.aoDarkness = 0.40f;
    lighting.aoContrast = 1.10f;
    lighting.textureContrast = 1.0f;
    lighting.textureBrightness = 1.0f;
    recorder.setLighting(lighting);

    for (int tick = 0; tick < totalTicks; ++tick) {
        InputFrame input{};
        recorder.recordFrame(input);

        ReplaySceneFrame frame;
        frame.tick = tick;
        frame.time = static_cast<float>(tick) / 60.0f;
        const float t = frame.time;
        frame.camera.position = glm::vec3(-3.8f + 0.4f * t, -56.8f - 0.15f * t,
                                          3.65f + 0.1f * t);
        frame.camera.rotation = glm::vec3(-8.0f, 0.0f, -90.0f + 1.5f * t);
        frame.camera.fov = 72.0f;

        ReplayActorState player;
        player.id = "player";
        player.name = "Player";
        player.type = "player";
        player.modelPath = "assets/entity/player/default/mimita-char-no-animations-v4.glb";
        player.outfitPath = "assets/outfits/suitv4debug.png";
        player.characterName = "DefaultGuy";
        player.avatarName = "abusiveboy";
        player.position = glm::vec3(-1.45f + 0.9f * t, -60.75f + 0.5f * t, 2.30f);
        player.rotation = glm::vec3(0.0f, 0.0f, -80.0f);
        player.velocity = glm::vec3(0.9f, 0.5f, 0.0f);
        player.health = 100;
        player.maxHealth = 100;
        player.currentAmmo = 6;
        player.reserveAmmo = 24;
        player.grounded = true;
        player.weaponName = "revolver";
        player.weaponModelPath = "assets/objects/weapons/mimita-revolver-v1.glb";
        player.bodyParts[0] = demoBodyPart(1, 0xFF, glm::vec3(0.0f, 0.0f, 0.38f)); // torso
        player.bodyParts[1] = demoBodyPart(0, 1, glm::vec3(0.0f, 0.0f, 0.52f));   // head
        player.bodyParts[2] = demoBodyPart(2, 1, glm::vec3(0.0f, 0.38f, -0.55f));
        player.bodyParts[3] = demoBodyPart(3, 1, glm::vec3(0.0f, 0.38f, 0.55f));
        player.bodyParts[4] = demoBodyPart(4, 1, glm::vec3(0.0f, -0.70f, -0.29f));
        player.bodyParts[5] = demoBodyPart(5, 1, glm::vec3(0.0f, -0.70f, 0.30f));
        player.bodyPartCount = 6;

        ReplayActorState npc;
        npc.id = "npc_1";
        npc.name = "NPC";
        npc.type = "npc";
        npc.modelPath = "assets/entity/player/default/mimita-char-no-animations-v4.glb";
        npc.characterName = "DefaultGuy";
        npc.avatarName = "goblin";
        npc.position = glm::vec3(-5.2f + 0.3f * t, -58.2f - 0.35f * t, 2.25f);
        npc.rotation = glm::vec3(0.0f, 0.0f, 90.0f);
        npc.velocity = glm::vec3(0.3f, -0.35f, 0.0f);
        npc.health = 100;
        npc.maxHealth = 100;
        npc.grounded = true;
        npc.weaponName = "shotgun";
        npc.weaponModelPath = "assets/objects/weapons/mimita-shotgun-v1.glb";
        npc.bodyParts[0] = demoBodyPart(1, 0xFF, glm::vec3(0.0f, 0.0f, 0.38f));
        npc.bodyParts[1] = demoBodyPart(0, 1, glm::vec3(0.0f, 0.0f, 0.52f));
        npc.bodyParts[2] = demoBodyPart(2, 1, glm::vec3(0.0f, 0.38f, -0.55f));
        npc.bodyParts[3] = demoBodyPart(3, 1, glm::vec3(0.0f, 0.38f, 0.55f));
        npc.bodyParts[4] = demoBodyPart(4, 1, glm::vec3(0.0f, -0.70f, -0.29f));
        npc.bodyParts[5] = demoBodyPart(5, 1, glm::vec3(0.0f, -0.70f, 0.30f));
        npc.bodyPartCount = 6;
        frame.actors = {player, npc};

        if (tick == 30) {
            ReplayEffectEvent gun;
            gun.eventId = 101;
            gun.type = "gunshot";
            gun.label = "player shot";
            gun.spawnTick = tick;
            gun.spawnTime = frame.time;
            gun.from = player.position + glm::vec3(0.0f, 0.0f, 1.32f);
            gun.to = npc.position + glm::vec3(0.0f, 0.0f, 1.30f);
            gun.position = gun.from;
            gun.direction = glm::normalize(gun.to - gun.from);
            gun.assetId = "revolver";
            gun.sourceActorId = "player";
            gun.targetActorId = "npc_1";
            gun.lifetime = 0.12f;
            gun.alpha = 1.0f;
            gun.scale = glm::vec3(1.0f);
            gun.color = glm::vec4(1.0f, 0.82f, 0.32f, 1.0f);
            frame.effects.push_back(gun);
        }
        if (tick == 60) {
            ReplayEffectEvent rocket;
            rocket.eventId = 102;
            rocket.type = "projectile_spawn";
            rocket.label = "rocket";
            rocket.spawnTick = tick;
            rocket.spawnTime = frame.time;
            rocket.position = player.position + glm::vec3(0.0f, 0.0f, 1.35f);
            rocket.velocity = glm::vec3(0.0f, 12.0f, 0.0f);
            rocket.assetId = "rocket_launcher";
            rocket.sourceActorId = "player";
            rocket.lifetime = 1.6f;
            rocket.radius = 0.18f;
            rocket.alpha = 1.0f;
            rocket.scale = glm::vec3(0.22f);
            rocket.color = glm::vec4(1.0f, 0.55f, 0.18f, 1.0f);
            frame.effects.push_back(rocket);
        }
        if (tick == 80) {
            ReplayEffectEvent burst;
            burst.eventId = 103;
            burst.type = "hit_burst";
            burst.label = "impact";
            burst.spawnTick = tick;
            burst.spawnTime = frame.time;
            burst.position = npc.position + glm::vec3(0.0f, 0.0f, 1.25f);
            burst.direction = glm::vec3(0.0f, -1.0f, 0.0f);
            burst.normal = glm::vec3(0.0f, 1.0f, 0.0f);
            burst.lifetime = 0.25f;
            burst.radius = 0.25f;
            burst.alpha = 1.0f;
            burst.scale = glm::vec3(0.25f);
            burst.color = glm::vec4(0.35f, 0.85f, 1.0f, 0.95f);
            burst.sourceActorId = "npc_1";
            frame.effects.push_back(burst);
        }
        recorder.recordSceneFrame(std::move(frame));
    }
    recorder.stopRecording();
}

void writeDemoWavFixture(const std::string& path)
{
    const std::uint32_t frames = 96000;
    std::vector<int16_t> samples(static_cast<std::size_t>(frames) * 2);
    for (std::uint32_t i = 0; i < frames; ++i) {
        const double t = static_cast<double>(i) / 48000.0;
        const double envelope = std::min(1.0, std::min(t / 0.04, (2.0 - t) / 0.12));
        const double left = 0.26 * envelope * std::sin(2.0 * 3.141592653589793 * 440.0 * t);
        const double right = 0.22 * envelope * std::sin(2.0 * 3.141592653589793 * 660.0 * t);
        samples[i * 2] = static_cast<int16_t>(std::lround(left * 32767.0));
        samples[i * 2 + 1] = static_cast<int16_t>(std::lround(right * 32767.0));
    }
    std::string error;
    writeWavFile(path, samples, 48000, 2, error);
}

void writeDemoImageFixtures(const std::string& pngPath, const std::string& jpgPath,
                            const std::string& corruptPng, const std::string& corruptJpg)
{
    const int w = 64, h = 48;
    std::vector<std::uint8_t> rgba(static_cast<std::size_t>(w) * h * 4, 255);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const std::size_t i = (static_cast<std::size_t>(y) * w + x) * 4;
            const bool border = x < 3 || y < 3 || x >= w - 3 || y >= h - 3;
            const bool stripe = ((x / 8 + y / 8) % 2) == 0;
            rgba[i] = border ? 255 : static_cast<std::uint8_t>(stripe ? 230 : 40);
            rgba[i + 1] = border ? 220 : static_cast<std::uint8_t>(stripe ? 90 : 170);
            rgba[i + 2] = border ? 80 : static_cast<std::uint8_t>(stripe ? 200 : 220);
            rgba[i + 3] = 255;
        }
    }
    stbi_write_png(pngPath.c_str(), w, h, 4, rgba.data(), w * 4);
    std::vector<std::uint8_t> rgb(32 * 24 * 3, 0);
    for (int y = 0; y < 24; ++y) {
        for (int x = 0; x < 32; ++x) {
            const std::size_t i = (static_cast<std::size_t>(y) * 32 + x) * 3;
            rgb[i] = static_cast<std::uint8_t>(40 + x * 6);
            rgb[i + 1] = static_cast<std::uint8_t>(60 + y * 6);
            rgb[i + 2] = static_cast<std::uint8_t>(200 - x * 3);
        }
    }
    stbi_write_jpg(jpgPath.c_str(), 32, 24, 3, rgb.data(), 90);
    std::string error;
    writeTextFileAtomic(corruptPng, "this is not a PNG image\n", error);
    writeTextFileAtomic(corruptJpg, "this is not a JPEG image\n", error);
}

enum class DemoProjectVariant {
    Standard,
    MissingMedia,
    Remap,
    BadReplay,
    Performance1080p60,
};

bool createDemoProject(const std::string& projectId, DemoProjectVariant variant,
                       std::string& error);

} // namespace

// ── Public API ────────────────────────────────────────────────────────

bool startVideoExport(const std::string& projectId,
                      const VideoExportOptions& options,
                      std::string& jobId, std::string& error)
{
    ensureBuiltinEffects();
    {
        std::lock_guard<std::mutex> lock(gExportJob.mutex);
        if (gExportJob.active) {
            error = "export-already-active";
            return false;
        }
    }
    const ProjectQuery query = CreativeKernel::instance().queryProject(projectId, "main");
    if (!query.found) {
        error = query.error.empty() ? "project-not-found" : query.error;
        emitC09("video_editor.export.failed", "project-not-found",
                {{"project_id", projectId}, {"job_id", ""}, {"reason", error},
                 {"reason_code", "project-not-found"}, {"partial_path", options.outputPath}},
                projectId);
        return false;
    }
    jobId = "video-export-" + std::to_string(nowUs());
    ExportJobInput input;
    input.jobId = jobId;
    input.projectId = projectId;
    input.outputPath = options.outputPath.empty()
        ? (fs::path("replays") / "exports" / (projectId + "-" + jobId + ".mp4")).string()
        : options.outputPath;
    input.options = options;
    input.options.outputPath = input.outputPath;
    input.stateJson = query.state_json;
    input.revision = query.revision;
    input.contentHash = query.content_hash;
    {
        std::lock_guard<std::mutex> lock(gExportJob.mutex);
        gExportJob.active = true;
        gExportJob.cancelled = false;
        gExportJob.errorCode.clear();
        gExportJob.error.clear();
        gExportJob.resultJson.clear();
        gExportJob.width = 0;
        gExportJob.height = 0;
        gExportJob.totalFrames = 0;
        gExportJob.framesDone = 0;
        gExportJob.fps = 0.0;
        gExportJob.durationUs = 0;
        gExportJob.active = true;
        gExportJob.finished = false;
        gExportJob.success = false;
        gExportJob.stage = "queued";
        gExportJob.jobId = jobId;
        gExportJob.projectId = projectId;
        gExportJob.outputPath = input.outputPath;
        gExportJob.startedMs = nowMs();
        gExportJob.lastProgressEmitMs = 0.0;
        gExportJob.lastProgressPercent = -100.0;
        gExportJob.lastProgressStage.clear();
        gExportJob.pollMaxMs = 0.0;
    }
    const std::string outputAbs = fs::absolute(input.outputPath).make_preferred().string();
    emitC09("creative.render.started", "started",
            {{"job_id", jobId}, {"project_id", projectId},
             {"width", options.width}, {"height", options.height},
             {"fps", options.fps}, {"duration_us", 0},
             {"expected_frames", 0}, {"container", options.container},
             {"output_path", outputAbs}, {"revision", query.revision},
             {"content_hash", query.content_hash}, {"started_at_utc", utcStamp()}},
            projectId);
    emitC09("creative.render.progressed", "queued",
            {{"job_id", jobId}, {"project_id", projectId}, {"stage", "queued"},
             {"frames_done", 0}, {"frames_total", 0}, {"percent", 0.0}},
            projectId);
    NotificationSystem::instance().pushImportant(
        "VIDEO EXPORT", "Rendering " + projectId + " in the background...", 240);
    const bool queued = mimita::game::runDetached([input]() {
        runExportWorker(input);
    }, "creative-video-export");
    if (!queued) {
        finishJobFailure("job-rejected", "host job service rejected video export",
                         "queued", input.outputPath);
        error = "host job service rejected video export";
        return false;
    }
    return true;
}

bool videoExportActive()
{
    std::lock_guard<std::mutex> lock(gExportJob.mutex);
    return gExportJob.active && !gExportJob.finished;
}

nlohmann::json videoExportStatus()
{
    std::lock_guard<std::mutex> lock(gExportJob.mutex);
    json out = {
        {"job_id", gExportJob.jobId}, {"project_id", gExportJob.projectId},
        {"active", gExportJob.active}, {"finished", gExportJob.finished},
        {"success", gExportJob.success}, {"cancelled", gExportJob.cancelled},
        {"stage", gExportJob.stage}, {"frames_done", gExportJob.framesDone},
        {"frames_total", gExportJob.totalFrames},
        {"output_path", gExportJob.outputPath},
        {"error_code", gExportJob.errorCode}, {"error", gExportJob.error},
        {"poll_max_ms", gExportJob.pollMaxMs}};
    if (!gExportJob.resultJson.empty()) {
        json parsed = json::parse(gExportJob.resultJson, nullptr, false);
        if (!parsed.is_discarded()) out["result"] = parsed;
    }
    return out;
}

bool cancelVideoExport(std::string& error)
{
    std::lock_guard<std::mutex> lock(gExportJob.mutex);
    if (!gExportJob.active || gExportJob.finished) {
        error = "no active export job";
        return false;
    }
    gExportJob.cancelled = true;
    return true;
}

void pollVideoExport()
{
    const double pollStart = nowMs();
    bool finished = false;
    bool success = false;
    std::string jobId, projectId, outputPath, stage, errorCode, error, resultJson;
    int framesDone = 0, totalFrames = 0;
    double startedMs = 0.0;
    bool emitProgress = false;
    double percent = 0.0;
    double elapsedMs = 0.0;
    double pollMax = 0.0;
    {
        std::lock_guard<std::mutex> lock(gExportJob.mutex);
        if (!gExportJob.active) return;
        const double now = nowMs();
        const double pollCost = now - pollStart;
        gExportJob.pollMaxMs = std::max(gExportJob.pollMaxMs, pollCost);
        if (gExportJob.finished) {
            finished = true;
            success = gExportJob.success;
            jobId = gExportJob.jobId;
            projectId = gExportJob.projectId;
            outputPath = gExportJob.outputPath;
            stage = gExportJob.stage;
            errorCode = gExportJob.errorCode;
            error = gExportJob.error;
            resultJson = gExportJob.resultJson;
            framesDone = gExportJob.framesDone;
            totalFrames = gExportJob.totalFrames;
            startedMs = gExportJob.startedMs;
            pollMax = gExportJob.pollMaxMs;
            gExportJob.active = false;
        } else {
            framesDone = gExportJob.framesDone;
            totalFrames = gExportJob.totalFrames;
            stage = gExportJob.stage;
            jobId = gExportJob.jobId;
            projectId = gExportJob.projectId;
            startedMs = gExportJob.startedMs;
            percent = totalFrames > 0
                ? std::min(99.0, static_cast<double>(framesDone) * 100.0 / totalFrames)
                : 0.0;
            elapsedMs = now - startedMs;
            const bool stageChanged = stage != gExportJob.lastProgressStage;
            const bool timeDue = now - gExportJob.lastProgressEmitMs >= 200.0;
            const bool percentDue = percent >= gExportJob.lastProgressPercent + 5.0;
            if ((stageChanged || timeDue || percentDue) &&
                stage != "done" && stage != "failed") {
                gExportJob.lastProgressEmitMs = now;
                gExportJob.lastProgressPercent = percent;
                gExportJob.lastProgressStage = stage;
                emitProgress = true;
            }
        }
    }
    if (finished) {
        json result = json::parse(resultJson.empty() ? "{}" : resultJson, nullptr, false);
        if (result.is_discarded() || !result.is_object()) result = json::object();
        if (success) {
            const std::string path = result.value("path", outputPath);
            const std::string sha = result.value("sha256", std::string());
            const std::string container = result.value("container", std::string());
            const std::string codec = result.value("codec", std::string());
            const double durationMs = result.value("duration_ms", 0.0);
            const int videoFrames = result.value("video_frames", 0);
            const std::uint64_t audioSamples = result.value("audio_samples", 0ULL);
            const int width = result.value("width", 0);
            const int height = result.value("height", 0);
            const double fps = result.value("fps", std::string("0")) == "" ? 0.0 :
                std::atof(result.value("fps", std::string("0")).c_str());
            const double workerMs = result.value("worker_ms", 0.0);
            json validation = result.value("validation", json::object());
            json validatedFields = result;
            validatedFields["full_decode"] = true;
            validatedFields["job_id"] = jobId;
            validatedFields["project_id"] = projectId;
            validatedFields["path"] = path;
            validatedFields["sha256"] = sha;
            emitC09("creative.render.validated", "full_decode",
                    validatedFields, projectId);
            emitC09("video_editor.export.validated", "full_decode",
                    {{"project_id", projectId}, {"job_id", jobId},
                     {"path", path}, {"sha256", sha}, {"container", container},
                     {"codec", codec}, {"duration_ms", durationMs},
                     {"video_frames", videoFrames}, {"audio_samples", audioSamples},
                     {"audio_present", result.value("audio_present", false)},
                     {"audio_duration_ms", result.value("audio_duration_ms", 0.0)},
                     {"audio_sync_error_ms", result.value("audio_sync_error_ms", 0.0)},
                     {"audio_sync_within_tolerance", result.value("audio_sync_within_tolerance", false)},
                     {"full_decode", true},
                     {"preview_export_aligned", result.value("preview_export_aligned", false)},
                     {"preview_mean_diff", result.value("preview_mean_diff", 0.0)},
                     {"decoded_frame_compared", result.value("decoded_frame_compared", false)},
                     {"decoded_mean_diff", result.value("decoded_mean_diff", 0.0)},
                     {"replay_ids", result.value("replay_ids", json::array())},
                     {"effects_used", result.value("effects_used", json::array())},
                     {"lua_effects_used", result.value("lua_effects_used", json::array())},
                     {"keyframed_parameters", result.value("keyframed_parameters", 0)},
                     {"width", width}, {"height", height}, {"fps", result.value("fps", std::string())},
                     {"validation", validation}},
                    projectId);
            emitC09("creative.render.progressed", "validated",
                    {{"job_id", jobId}, {"project_id", projectId},
                     {"stage", "validated"}, {"frames_done", totalFrames},
                     {"frames_total", totalFrames}, {"percent", 100.0},
                     {"elapsed_ms", nowMs() - startedMs}}, projectId);
            emitC09("creative.render.completed", "completed",
                    {{"job_id", jobId}, {"project_id", projectId},
                     {"path", path}, {"sha256", sha}, {"container", container},
                     {"codec", codec}, {"duration_ms", durationMs},
                     {"video_frames", videoFrames}, {"audio_samples", audioSamples},
                     {"width", width}, {"height", height},
                     {"background", true}, {"worker_ms", workerMs},
                     {"main_thread_poll_max_ms", pollMax},
                     {"effects_used", result.value("effects_used", json::array())},
                     {"lua_effects_used", result.value("lua_effects_used", json::array())},
                     {"keyframed_parameters", result.value("keyframed_parameters", 0)},
                     {"completed_at_utc", utcStamp()}}, projectId);
            emitC09("video_editor.export.completed", "completed",
                    {{"project_id", projectId}, {"job_id", jobId},
                     {"path", path}, {"sha256", sha}, {"container", container},
                     {"codec", codec}, {"duration_ms", durationMs},
                     {"video_frames", videoFrames}, {"audio_samples", audioSamples},
                     {"background", true}}, projectId);
            {
                std::lock_guard<std::mutex> lock(gLastExportMutex);
                gLastExports[projectId] = LastExportInfo{jobId, projectId, path};
            }
            NotificationSystem::instance().push(
                "EXPORT COMPLETE", projectId + " -> " + fs::path(path).filename().string() +
                " (click to open output folder)", 900,
                NotificationSystem::Action{NotificationSystem::ActionType::Callback, path, "OPEN FOLDER",
                 [projectId]() {
                     nlohmann::json ignored;
                     std::string openError;
                     openVideoExportOutput(projectId, "folder", false, ignored, openError);
                 }});
            emitC09("video_editor.export.notification.shown", "notification",
                    {{"job_id", jobId}, {"project_id", projectId},
                     {"action", "open_folder"}, {"label", "OPEN FOLDER"},
                     {"path", path}, {"shown", true}}, projectId);
        } else {
            emitC09("creative.render.failed", errorCode.c_str(),
                    {{"job_id", jobId}, {"project_id", projectId},
                     {"reason_code", errorCode}, {"reason", error},
                     {"stage", stage}, {"partial_path", outputPath},
                     {"output_exists", fs::exists(outputPath)}}, projectId);
            emitC09("video_editor.export.failed", errorCode.c_str(),
                    {{"project_id", projectId}, {"job_id", jobId},
                     {"reason", error}, {"reason_code", errorCode},
                     {"partial_path", outputPath}}, projectId);
            if (errorCode.find("validation") != std::string::npos ||
                errorCode.find("encode") != std::string::npos ||
                errorCode.find("invalid") != std::string::npos) {
                emitC09("video_editor.export.invalid", errorCode.c_str(),
                        {{"project_id", projectId}, {"job_id", jobId},
                         {"reason", error}, {"reason_code", errorCode},
                         {"partial_path", outputPath}}, projectId);
            }
            NotificationSystem::instance().pushCritical(
                "EXPORT FAILED", error.empty() ? errorCode : error, 600);
        }
        return;
    }
    if (emitProgress) {
        emitC09("creative.render.progressed", stage.c_str(),
                {{"job_id", jobId}, {"project_id", projectId}, {"stage", stage},
                 {"frames_done", framesDone}, {"frames_total", totalFrames},
                 {"percent", percent}, {"elapsed_ms", elapsedMs}}, projectId);
    }
}

bool renderVideoPreviewInternal(const std::string& projectId, std::int64_t timelineUs,
                                const VideoPreviewOptions& options,
                                nlohmann::json& result, std::string& error,
                                const std::function<bool()>& cancelled)
{
    auto isCancelled = [&]() { return cancelled && cancelled(); };
    if (isCancelled()) { error = "preview-cancelled"; return false; }
    ensureBuiltinEffects();
    ProjectQuery query;
    Composition comp;
    json state;
    json compJson;
    if (!loadProjectComposition(projectId, query, comp, state, compJson, error)) {
        emitC09("creative.render.failed", "preview-load-failed",
                {{"project_id", projectId}, {"reason", error},
                 {"reason_code", "composition-load-failed"}}, projectId);
        return false;
    }
    if (isCancelled()) { error = "preview-cancelled"; return false; }
    if (timelineUs < 0 || timelineUs >= comp.durationUs) {
        error = "preview timeline_us outside composition duration";
        emitC09("creative.render.failed", "preview-time-invalid",
                {{"project_id", projectId}, {"reason", error},
                 {"reason_code", "invalid-time"}, {"timeline_us", timelineUs}}, projectId);
        return false;
    }
    if (options.width > 0) comp.width = options.width;
    if (options.height > 0) comp.height = options.height;
    if (comp.width < kMinDimension || comp.width > kMaxDimension ||
        comp.height < kMinDimension || comp.height > kMaxDimension) {
        error = "preview dimensions out of range";
        return false;
    }
    PreparedMedia media;
    std::string reasonCode;
    std::string missingLayer;
    if (!prepareCompositionMedia(projectId, comp, state, media, reasonCode, error, &missingLayer)) {
        emitC09("creative.render.failed", reasonCode.c_str(),
                {{"project_id", projectId}, {"reason", error},
                 {"reason_code", reasonCode}, {"layer_id", missingLayer}}, projectId);
        return false;
    }
    const int totalFrames = static_cast<int>(std::max<int64_t>(1,
        frameCountForDuration(Rational(comp.durationUs, 1000000), comp.fps)));
    const int frameIndex = static_cast<int>(timelineToFrameFloor(
        Rational(timelineUs, 1000000), comp.fps));
    const std::string previewId = "preview-" + std::to_string(nowUs());
    std::error_code ec;

    // Real 3D provider pass for every active replay layer. Any unavailable
    // provider/source/camera/map/asset fails explicitly with no PNG output.
    json providerFrames = json::array();
    double providerWallMs = 0.0;
    double providerReconstructMs = 0.0;
    double providerRenderMs = 0.0;
    double providerReadbackMs = 0.0;
    double providerInitMs = 0.0;
    auto safeId = [](const std::string& id) {
        std::string out;
        for (char ch : id) out.push_back(std::isalnum(static_cast<unsigned char>(ch)) ? ch : '_');
        return out.empty() ? std::string("layer") : out;
    };
    for (const LayerSpec& layer : comp.layers) {
        if (layer.kind != "replay") continue;
        if (timelineUs < layer.startUs || timelineUs >= layer.endUs) continue;
        int64_t sourceTimeUs = 0;
        std::string sourceError;
        if (!evaluateReplaySourceTime(layer, timelineUs, sourceTimeUs, sourceError)) {
            error = sourceError;
            emitC09("creative.render.failed", "source-time-invalid",
                    {{"project_id", projectId}, {"layer_id", layer.id},
                     {"timeline_us", timelineUs}, {"reason", sourceError},
                     {"reason_code", "source-time-invalid"}}, projectId);
            return false;
        }
        const std::string rawPath = (fs::path("replays") / "exports" / "_previews" /
            (safeId(projectId) + "-" + previewId + "-" + safeId(layer.id) + ".rgb")).string();
        std::vector<ReplayFrameProvider::FrameRequest> requests;
        ReplayFrameProvider::FrameRequest fr;
        fr.output_index = frameIndex;
        fr.timeline_us = timelineUs;
        fr.source_time_us = sourceTimeUs;
        fr.track_time_us = timelineUs;
        requests.push_back(fr);
        json meta;
        std::string providerCode, providerError;
        const double pStart = nowMs();
        const bool providerOk = runReplayProviderLayer(
            projectId, state, comp, layer, requests, rawPath, meta,
            providerCode, providerError, cancelled);
        const double pWall = nowMs() - pStart;
        if (!providerOk) {
            fs::remove(rawPath, ec);
            if (isCancelled()) { error = "preview-cancelled"; return false; }
            const std::string code = providerCode.empty() ? "frame-provider-unavailable" : providerCode;
            error = code + ": " + (providerError.empty() ? "real 3D replay provider failed" : providerError);
            emitC09("creative.render.failed", code.c_str(),
                    {{"project_id", projectId}, {"preview_id", previewId},
                     {"layer_id", layer.id}, {"timeline_us", timelineUs},
                     {"reason_code", code}, {"reason", providerError},
                     {"provider", "replay-3d-offscreen"},
                     {"source_time_us", sourceTimeUs}}, projectId);
            return false;
        }
        if (isCancelled()) {
            fs::remove(rawPath, ec);
            error = "preview-cancelled";
            return false;
        }
        providerWallMs += pWall;
        providerReconstructMs += meta.value("reconstruct_ms", 0.0);
        providerRenderMs += meta.value("render_ms", 0.0);
        providerReadbackMs += meta.value("readback_ms", 0.0);
        providerInitMs += meta.value("init_ms", 0.0);
        ReplayProviderImage image;
        std::string frameError;
        const bool loaded = loadProviderFrameOrdinal(meta, rawPath, 0, comp.width, comp.height,
                                                      image, frameError);
        fs::remove(rawPath, ec);
        if (!loaded) {
            error = frameError;
            emitC09("creative.render.failed", "frame-provider-read-failed",
                    {{"project_id", projectId}, {"preview_id", previewId},
                     {"layer_id", layer.id}, {"timeline_us", timelineUs},
                     {"reason_code", "frame-provider-read-failed"},
                     {"reason", frameError}}, projectId);
            return false;
        }
        const json sampleMeta = image.meta;
        providerFrames.push_back(sampleMeta);
        emitC09("creative.render.replay_frame", "replay-3d-offscreen",
                providerFrameEventFields(projectId, "", previewId, layer, sampleMeta, &meta),
                projectId);
        media.replayFrames[layer.id] = std::move(image);
        media.replayFrameMeta[layer.id] = sampleMeta;
    }

    RenderEventContext ev;
    ev.previewId = previewId;
    ev.projectId = projectId;
    ev.emitEffectApplied = true;
    ev.emitParameterEvents = true;
    ev.frameIndex = frameIndex;
    ev.totalFrames = totalFrames;
    FrameBuffer frame;
    const double compositeStart = nowMs();
    if (!renderCompositionFrame(projectId, comp, state, media, frameIndex,
                                totalFrames, timelineUs, frame, error, ev)) {
        if (isCancelled()) { error = "preview-cancelled"; return false; }
        const std::string code = error.find(':') != std::string::npos
            ? error.substr(0, error.find(':')) : std::string("preview-render-failed");
        emitC09("creative.render.failed", code.c_str(),
                {{"project_id", projectId}, {"preview_id", previewId},
                 {"reason", error}, {"reason_code", code},
                 {"timeline_us", timelineUs}}, projectId);
        return false;
    }
    if (isCancelled()) { error = "preview-cancelled"; return false; }
    const double compositeMs = nowMs() - compositeStart;
    const std::vector<std::uint8_t> rgb = frameBufferToRgb(frame);
    const std::string pixelHash = bytesSha256(rgb.data(), rgb.size());
    std::uint64_t nonBlack = 0;
    std::uint64_t distinctColors = 0;
    double meanLuma = 0.0;
    computeImageMetrics(rgb, frame.w, frame.h, nonBlack, distinctColors, meanLuma);
    std::string pngPath = options.outputPath;
    if (pngPath.empty())
        pngPath = (fs::path("replays") / "exports" / "_previews" /
                   (projectId + "-" + previewId + ".png")).string();
    if (fs::path(pngPath).has_parent_path())
        fs::create_directories(fs::path(pngPath).parent_path(), ec);
    if (!stbi_write_png(pngPath.c_str(), frame.w, frame.h, 3, rgb.data(), frame.w * 3)) {
        error = "cannot write preview PNG: " + pngPath;
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(gPreviewMutex);
        PreviewSnapshot snapshot;
        snapshot.projectId = projectId;
        snapshot.timelineUs = timelineUs;
        snapshot.width = frame.w;
        snapshot.height = frame.h;
        snapshot.rgb = rgb;
        snapshot.pixelSha256 = pixelHash;
        const std::string key = previewKey(projectId, timelineUs);
        if (gPreviewSnapshots.find(key) == gPreviewSnapshots.end() &&
            gPreviewSnapshots.size() >= kMaxPreviewSnapshots) {
            gPreviewSnapshots.erase(gPreviewSnapshots.begin());
        }
        gPreviewSnapshots[key] = std::move(snapshot);
        gPreviewSnapshotCount.store(static_cast<int>(gPreviewSnapshots.size()),
                                    std::memory_order_relaxed);
    }
    const std::string absPng = fs::absolute(pngPath).make_preferred().string();
    result = {
        {"ok", true},
        {"project_id", projectId}, {"preview_id", previewId},
        {"timeline_us", timelineUs}, {"frame_index", frameIndex},
        {"width", frame.w}, {"height", frame.h}, {"path", absPng},
        {"pixel_sha256", pixelHash},
        {"frame_sha256", pixelHash},
        {"non_black_pixels", nonBlack},
        {"distinct_colors", distinctColors},
        {"mean_luma", meanLuma},
        {"revision", query.revision},
        {"content_hash", query.content_hash},
        {"layer_count", comp.layers.size()},
        {"effect_count", collectRenderSummary(comp, state, media).effectsApplied},
        {"provider", "replay-3d-offscreen"},
        {"provider_frames", providerFrames},
        {"provider_ms", providerWallMs},
        {"reconstruct_ms", providerReconstructMs},
        {"provider_render_ms", providerRenderMs},
        {"readback_ms", providerReadbackMs},
        {"provider_init_ms", providerInitMs},
        {"ipc_ms", std::max(0.0, providerWallMs - providerInitMs - providerReconstructMs -
                                      providerRenderMs - providerReadbackMs)},
        {"composite_ms", compositeMs}};
    if (!providerFrames.empty() && providerFrames.front().is_object()) {
        static const char* kTopFields[] = {
            "source_hash", "map_path", "map_name", "record_id", "source_kind",
            "schema_version", "tick_rate", "source_tick", "fractional_tick",
            "source_time_us", "time_us", "state_hash", "camera_id", "camera_mode",
            "camera_source", "camera_keyframed", "camera_position", "camera_quaternion",
            "camera_rotation", "camera_roll", "camera_fov", "visible_actor_ids",
            "hidden_actor_ids", "visible_effect_ids", "hidden_effect_ids",
            "visible_actor_count", "hidden_actor_count", "visible_effect_count",
            "hidden_effect_count", "inserted_count"};
        for (const char* key : kTopFields) {
            if (providerFrames.front().contains(key))
                result[key] = providerFrames.front()[key];
        }
    }
    json previewFields = {
        {"project_id", projectId}, {"preview_id", previewId},
        {"timeline_us", timelineUs}, {"frame_index", frameIndex},
        {"width", frame.w}, {"height", frame.h}, {"path", absPng},
        {"pixel_sha256", pixelHash}, {"revision", query.revision},
        {"content_hash", query.content_hash}, {"provider", "replay-3d-offscreen"},
        {"non_black_pixels", nonBlack}, {"distinct_colors", distinctColors},
        {"mean_luma", meanLuma}, {"frame_sha256", pixelHash},
        {"provider_ms", providerWallMs}, {"reconstruct_ms", providerReconstructMs},
        {"provider_render_ms", providerRenderMs}, {"readback_ms", providerReadbackMs},
        {"ipc_ms", result.value("ipc_ms", 0.0)}, {"composite_ms", compositeMs},
        {"provider_frames", providerFrames}};
    for (const auto& key : {"source_hash", "map_path", "source_tick", "source_time_us",
                            "camera_id", "camera_mode", "camera_position",
                            "camera_quaternion", "camera_rotation", "camera_roll",
                            "camera_fov", "visible_actor_ids", "hidden_actor_ids",
                            "visible_effect_ids", "hidden_effect_ids"}) {
        if (result.contains(key)) previewFields[key] = result[key];
    }
    emitC09("creative.render.preview", "rendered", previewFields, projectId);
    return true;
}

bool renderVideoPreview(const std::string& projectId, std::int64_t timelineUs,
                        const VideoPreviewOptions& options,
                        nlohmann::json& result, std::string& error)
{
    return renderVideoPreviewInternal(projectId, timelineUs, options, result, error, {});
}

namespace {

// Interactive preview has its own single-worker scheduler and latest-request
// mailbox. It never uses the shared host job queue that serializes exports, so
// a long export cannot block the interactive lane and a preview request cannot
// cause export to drop a frame. At most one preview is running and at most one
// newer request is pending; a newer request supersedes the old one.
struct PreviewMetrics {
    std::uint64_t requestedTotal = 0;
    std::uint64_t startedTotal = 0;
    std::uint64_t completedTotal = 0;
    std::uint64_t failedTotal = 0;
    std::uint64_t discardedSuperseded = 0;
    std::uint64_t discardedStopped = 0;
    std::uint64_t maxQueueDepth = 0;
    std::uint64_t maxOutstanding = 0;
    double maxRequestApiMs = 0.0;
    double maxPollApiMs = 0.0;
    double lastLatencyMs = 0.0;
    double maxLatencyMs = 0.0;
    double lastQueueWaitMs = 0.0;
    double maxQueueWaitMs = 0.0;
    double lastRenderMs = 0.0;
    double maxRenderMs = 0.0;
};

struct PreviewRequestState {
    enum class State { Pending, Running, Done };
    std::uint64_t id = 0;
    std::string projectId;
    std::int64_t timelineUs = 0;
    int width = 0;
    int height = 0;
    std::string path;
    State state = State::Pending;
    bool superseded = false;
    bool discardAccounted = false;
    bool ok = false;
    std::uint64_t supersededBy = 0;
    double submittedMs = 0.0;
    double startedMs = 0.0;
    double finishedMs = 0.0;
    nlohmann::json result = nlohmann::json::object();
    std::string errorCode;
    std::string error;
};

std::pair<double, double> previewProcessMemoryMb()
{
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS info{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &info, sizeof(info))) {
        constexpr double kMb = 1024.0 * 1024.0;
        return {static_cast<double>(info.WorkingSetSize) / kMb,
                static_cast<double>(info.PeakWorkingSetSize) / kMb};
    }
#endif
    return {0.0, 0.0};
}

class PreviewScheduler {
public:
    static PreviewScheduler& instance()
    {
        // Process-lifetime so worker shutdown never races static teardown.
        static PreviewScheduler* scheduler = new PreviewScheduler();
        return *scheduler;
    }

    bool submit(const std::string& projectId, std::int64_t timelineUs,
                int width, int height, std::uint64_t& outRequestId,
                std::string& outPngPath, nlohmann::json* outQueuedMeta,
                std::string& error)
    {
        const double apiStart = nowMs();
        outRequestId = 0;
        outPngPath.clear();
        if (projectId.empty()) {
            error = "preview project_id required";
            return false;
        }
        const std::uint64_t requestId = ++sequence;
        std::vector<std::pair<std::uint64_t, std::uint64_t>> supersededPending;
        std::uint64_t supersededRunning = 0;
        nlohmann::json discardedMetrics;
        std::string discardedProject;
        std::int64_t discardedTimeline = 0;
        {
            std::lock_guard<std::mutex> lock(mutex);
            const double now = nowMs();
            const std::uint64_t oldPending = pendingId;
            if (oldPending != 0) {
                auto old = requests.find(oldPending);
                if (old != requests.end() && old->second.state == PreviewRequestState::State::Pending) {
                    markSupersededLocked(old->second, requestId, now);
                    supersededPending.emplace_back(oldPending, requestId);
                    discardedProject = old->second.projectId;
                    discardedTimeline = old->second.timelineUs;
                    discardedMetrics = metricsFieldsLocked();
                    pendingId = 0;
                }
            }
            if (runningId != 0) {
                auto running = requests.find(runningId);
                if (running != requests.end() &&
                    running->second.state == PreviewRequestState::State::Running &&
                    !running->second.superseded) {
                    running->second.superseded = true;
                    running->second.supersededBy = requestId;
                    supersededRunning = runningId;
                }
            }
            const std::uint64_t oldLatest = latestRequestId;
            if (oldLatest != 0 && oldLatest != oldPending && oldLatest != runningId) {
                auto old = requests.find(oldLatest);
                if (old != requests.end()) old->second.superseded = true;
            }
            latestRequestId = requestId;
            latestAtomic.store(requestId, std::memory_order_release);
            pendingId = requestId;
            PreviewRequestState state;
            state.id = requestId;
            state.projectId = projectId;
            state.timelineUs = timelineUs;
            state.width = width;
            state.height = height;
            state.path = (fs::path("replays") / "exports" / "_previews" /
                (projectId + "-async-" + std::to_string(requestId) + ".png")).string();
            state.submittedMs = now;
            requests[requestId] = std::move(state);
            history.push_back(requestId);
            while (history.size() > 16) {
                const std::uint64_t oldest = history.front();
                history.pop_front();
                if (oldest != pendingId && oldest != runningId && oldest != latestRequestId) {
                    auto evict = requests.find(oldest);
                    if (evict != requests.end() &&
                        !(evict->second.state == PreviewRequestState::State::Done && evict->second.ok)) {
                        std::error_code ec;
                        if (!evict->second.path.empty()) fs::remove(evict->second.path, ec);
                    }
                    requests.erase(oldest);
                }
            }
            ++metrics.requestedTotal;
            const std::uint64_t depth = pendingId != 0 ? 1ULL : 0ULL;
            const std::uint64_t outstanding = depth + (runningId != 0 ? 1ULL : 0ULL);
            metrics.maxQueueDepth = std::max(metrics.maxQueueDepth, depth);
            metrics.maxOutstanding = std::max(metrics.maxOutstanding, outstanding);
            const double apiMs = nowMs() - apiStart;
            metrics.maxRequestApiMs = std::max(metrics.maxRequestApiMs, apiMs);
            outRequestId = requestId;
            outPngPath = requests[requestId].path;
            if (outQueuedMeta) {
                *outQueuedMeta = {
                    {"request_id", requestId}, {"project_id", projectId},
                    {"timeline_us", timelineUs}, {"width", width}, {"height", height},
                    {"path", outPngPath}, {"queued", true},
                    {"queue_depth", depth}, {"superseded_request_id",
                        supersededPending.empty() ? supersededRunning : supersededPending.front().first},
                    {"provider", "replay-3d-offscreen"}};
            }
            ensureWorkerLocked();
            cv.notify_all();
        }
        for (const auto& item : supersededPending) {
            emitDiscard(item.first, item.second, "superseded", discardedProject,
                        discardedTimeline, 0.0, 0.0, discardedMetrics);
        }
        return true;
    }

    bool poll(std::uint64_t requestId, nlohmann::json& outResult,
              std::string& error)
    {
        const double apiStart = nowMs();
        std::lock_guard<std::mutex> lock(mutex);
        const auto it = requests.find(requestId);
        if (it == requests.end()) {
            error = "preview-unknown: request id not found";
            return false;
        }
        PreviewRequestState& req = it->second;
        const bool obsolete = req.superseded || latestRequestId != requestId;
        if (obsolete) {
            outResult = {
                {"request_id", requestId}, {"ready", true}, {"pending", false},
                {"ok", false}, {"superseded", true},
                {"project_id", req.projectId}, {"timeline_us", req.timelineUs},
                {"width", req.width}, {"height", req.height}, {"path", req.path},
                {"error_code", "preview-superseded"},
                {"error", "preview request superseded by a newer request"}};
            metrics.maxPollApiMs = std::max(metrics.maxPollApiMs, nowMs() - apiStart);
            return true;
        }
        if (req.state == PreviewRequestState::State::Pending ||
            req.state == PreviewRequestState::State::Running) {
            outResult = {
                {"request_id", requestId}, {"ready", false}, {"pending", true},
                {"ok", true}, {"project_id", req.projectId},
                {"timeline_us", req.timelineUs}, {"width", req.width},
                {"height", req.height}, {"path", req.path}};
            metrics.maxPollApiMs = std::max(metrics.maxPollApiMs, nowMs() - apiStart);
            return true;
        }
        if (req.ok) {
            outResult = req.result;
            outResult["ready"] = true;
            outResult["pending"] = false;
            outResult["ok"] = true;
        } else {
            outResult = {
                {"request_id", requestId}, {"ready", true}, {"pending", false},
                {"ok", false}, {"project_id", req.projectId},
                {"timeline_us", req.timelineUs}, {"width", req.width},
                {"height", req.height}, {"path", req.path},
                {"error_code", req.errorCode}, {"error", req.error}};
        }
        metrics.maxPollApiMs = std::max(metrics.maxPollApiMs, nowMs() - apiStart);
        return true;
    }

    void stop()
    {
        {
            std::lock_guard<std::mutex> lock(mutex);
            stopping = true;
            stoppingAtomic.store(true, std::memory_order_release);
            latestAtomic.store(0, std::memory_order_release);
            pendingId = 0;
            for (auto& entry : requests) {
                if ((entry.second.state == PreviewRequestState::State::Pending ||
                     entry.second.state == PreviewRequestState::State::Running) &&
                    !entry.second.superseded) {
                    entry.second.superseded = true;
                    entry.second.discardAccounted = true;
                    ++metrics.discardedStopped;
                }
            }
            cv.notify_all();
        }
        if (worker.joinable()) worker.join();
        std::lock_guard<std::mutex> lock(mutex);
        requests.clear();
        history.clear();
        pendingId = 0;
        runningId = 0;
        latestRequestId = 0;
        sequence = 0;
        stopping = false;
        latestAtomic.store(0, std::memory_order_release);
    }

    nlohmann::json status()
    {
        std::lock_guard<std::mutex> lock(mutex);
        nlohmann::json out = metricsFieldsLocked();
        out["ok"] = true;
        out["queue_depth"] = pendingId != 0 ? 1 : 0;
        out["running"] = runningId != 0;
        out["worker_alive"] = worker.joinable() && !stopping;
        return out;
    }

    std::uint64_t latestPreviewRequestId() const
    {
        return latestAtomic.load(std::memory_order_acquire);
    }

private:
    void ensureWorkerLocked()
    {
        if (!worker.joinable()) {
            stopping = false;
            stoppingAtomic.store(false, std::memory_order_release);
            worker = std::thread([this]() { workerLoop(); });
        }
    }

    bool isCancelled(std::uint64_t requestId) const
    {
        return stoppingAtomic.load(std::memory_order_acquire) ||
               latestAtomic.load(std::memory_order_acquire) != requestId;
    }

    void markSupersededLocked(PreviewRequestState& req, std::uint64_t by, double now)
    {
        req.superseded = true;
        req.supersededBy = by;
        if (!req.discardAccounted) {
            req.discardAccounted = true;
            ++metrics.discardedSuperseded;
        }
        req.finishedMs = now;
        if (!req.path.empty()) {
            std::error_code ec;
            fs::remove(req.path, ec);
        }
    }

    nlohmann::json metricsFieldsLocked() const
    {
        const auto memory = previewProcessMemoryMb();
        nlohmann::json fields = {
            {"requested_total", metrics.requestedTotal},
            {"started_total", metrics.startedTotal},
            {"completed_total", metrics.completedTotal},
            {"failed_total", metrics.failedTotal},
            {"discarded_superseded_total", metrics.discardedSuperseded},
            {"discarded_stopped_total", metrics.discardedStopped},
            {"discarded_obsolete_total", metrics.discardedSuperseded + metrics.discardedStopped},
            {"queue_depth", pendingId != 0 ? 1 : 0},
            {"max_queue_depth", metrics.maxQueueDepth},
            {"outstanding", (pendingId != 0 ? 1 : 0) + (runningId != 0 ? 1 : 0)},
            {"max_outstanding", metrics.maxOutstanding},
            {"last_latency_ms", metrics.lastLatencyMs},
            {"max_latency_ms", metrics.maxLatencyMs},
            {"last_queue_wait_ms", metrics.lastQueueWaitMs},
            {"max_queue_wait_ms", metrics.maxQueueWaitMs},
            {"last_render_ms", metrics.lastRenderMs},
            {"max_render_ms", metrics.maxRenderMs},
            {"main_thread_request_max_ms", metrics.maxRequestApiMs},
            {"main_thread_poll_max_ms", metrics.maxPollApiMs},
            {"working_set_mb", memory.first},
            {"peak_working_set_mb", memory.second},
            {"preview_cache_entries", gPreviewSnapshotCount.load(std::memory_order_relaxed)}
        };
        return fields;
    }

    void emitDiscard(std::uint64_t requestId, std::uint64_t supersededBy,
                     const char* reason, const std::string& projectId,
                     std::int64_t timelineUs, double queueWaitMs,
                     double renderMs, const nlohmann::json& metricsSnapshot)
    {
        nlohmann::json fields = metricsSnapshot;
        fields["request_id"] = requestId;
        fields["project_id"] = projectId;
        fields["timeline_us"] = timelineUs;
        fields["reason"] = reason;
        fields["superseded_by"] = supersededBy;
        fields["queue_wait_ms"] = queueWaitMs;
        fields["render_ms"] = renderMs;
        emitC09("creative.preview.discarded", reason, fields, projectId);
        nlohmann::json m = fields;
        m["outcome"] = "discarded";
        emitC09("creative.preview.metrics", "discarded", m, projectId);
    }

    void workerLoop()
    {
        std::unique_lock<std::mutex> lock(mutex);
        while (true) {
            cv.wait(lock, [&]() { return stopping || pendingId != 0; });
            if (stopping && pendingId == 0) break;
            if (stopping) break;
            // Coalesce a burst of scrub/camera requests before starting a
            // child process: take the newest request once it has been quiet
            // for kCoalesceMs.
            while (!stopping && pendingId != 0) {
                auto pending = requests.find(pendingId);
                if (pending == requests.end() || pending->second.superseded) {
                    pendingId = 0;
                    break;
                }
                const double age = nowMs() - pending->second.submittedMs;
                if (age >= kCoalesceMs) break;
                cv.wait_for(lock, std::chrono::milliseconds(10));
            }
            if (stopping) break;
            if (pendingId == 0) continue;
            const std::uint64_t id = pendingId;
            pendingId = 0;
            auto it = requests.find(id);
            if (it == requests.end() || it->second.superseded || latestRequestId != id) {
                continue;
            }
            PreviewRequestState& req = it->second;
            req.state = PreviewRequestState::State::Running;
            req.startedMs = nowMs();
            runningId = id;
            ++metrics.startedTotal;
            const std::string projectId = req.projectId;
            const std::int64_t timelineUs = req.timelineUs;
            const int width = req.width;
            const int height = req.height;
            const std::string path = req.path;
            const double submittedMs = req.submittedMs;
            const double queueWaitMs = req.startedMs - submittedMs;
            metrics.lastQueueWaitMs = queueWaitMs;
            metrics.maxQueueWaitMs = std::max(metrics.maxQueueWaitMs, queueWaitMs);
            lock.unlock();

            VideoPreviewOptions options;
            options.width = width;
            options.height = height;
            options.outputPath = path;
            nlohmann::json rendered = nlohmann::json::object();
            std::string renderError;
            const double renderStart = nowMs();
            const bool ok = renderVideoPreviewInternal(
                projectId, timelineUs, options, rendered, renderError,
                [this, id]() { return isCancelled(id); });
            const double renderMs = nowMs() - renderStart;

            nlohmann::json readyPayload = nlohmann::json::object();
            nlohmann::json metricsPayload = nlohmann::json::object();
            std::string discProject;
            std::int64_t discTimeline = 0;
            double discQueue = 0.0;
            double discRender = 0.0;
            std::uint64_t discBy = 0;
            std::uint64_t discId = 0;
            const char* discReason = nullptr;

            lock.lock();
            runningId = 0;
            auto rit = requests.find(id);
            if (rit != requests.end()) {
                PreviewRequestState& done = rit->second;
                const bool stale = done.superseded || latestRequestId != id ||
                                   stopping;
                const double finished = nowMs();
                done.finishedMs = finished;
                done.state = PreviewRequestState::State::Done;
                if (stale) {
                    done.superseded = true;
                    done.ok = false;
                    done.errorCode = stopping ? "preview-stopped" : "preview-superseded";
                    done.error = stopping ? "preview scheduler stopped"
                                         : "preview request superseded by a newer request";
                    if (!ok) {
                        std::error_code ec;
                        fs::remove(path, ec);
                    }
                    if (!done.discardAccounted) {
                        done.discardAccounted = true;
                        if (stopping) ++metrics.discardedStopped;
                        else ++metrics.discardedSuperseded;
                    }
                    discId = id;
                    discBy = done.supersededBy;
                    discReason = stopping ? "stopped" : "superseded";
                    discProject = done.projectId;
                    discTimeline = done.timelineUs;
                    discQueue = queueWaitMs;
                    discRender = renderMs;
                    metrics.lastRenderMs = renderMs;
                    metrics.maxRenderMs = std::max(metrics.maxRenderMs, renderMs);
                    metricsPayload = metricsFieldsLocked();
                } else if (ok) {
                    done.ok = true;
                    done.result = rendered;
                    ++metrics.completedTotal;
                    const double latency = finished - done.submittedMs;
                    metrics.lastLatencyMs = latency;
                    metrics.maxLatencyMs = std::max(metrics.maxLatencyMs, latency);
                    metrics.lastRenderMs = renderMs;
                    metrics.maxRenderMs = std::max(metrics.maxRenderMs, renderMs);
                    metricsPayload = metricsFieldsLocked();
                    readyPayload = rendered;
                    readyPayload["request_id"] = id;
                    readyPayload["ready"] = true;
                    readyPayload["ok"] = true;
                    readyPayload["project_id"] = done.projectId;
                    readyPayload["timeline_us"] = done.timelineUs;
                    readyPayload["path"] = rendered.value("path", done.path);
                    readyPayload["provider"] = "replay-3d-offscreen";
                    for (auto itm = metricsPayload.begin(); itm != metricsPayload.end(); ++itm)
                        readyPayload[itm.key()] = itm.value();
                    readyPayload["queue_wait_ms"] = queueWaitMs;
                    readyPayload["render_ms"] = renderMs;
                    readyPayload["latency_ms"] = latency;
                } else {
                    done.ok = false;
                    done.errorCode = "preview-render-failed";
                    const std::size_t colon = renderError.find(':');
                    if (colon != std::string::npos && colon > 0)
                        done.errorCode = renderError.substr(0, colon);
                    done.error = renderError;
                    ++metrics.failedTotal;
                    metrics.lastRenderMs = renderMs;
                    metrics.maxRenderMs = std::max(metrics.maxRenderMs, renderMs);
                    metricsPayload = metricsFieldsLocked();
                    readyPayload = {
                        {"request_id", id}, {"ready", true}, {"ok", false},
                        {"project_id", done.projectId}, {"timeline_us", done.timelineUs},
                        {"path", done.path}, {"error_code", done.errorCode},
                        {"error", done.error}, {"provider", "replay-3d-offscreen"}};
                    for (auto itm = metricsPayload.begin(); itm != metricsPayload.end(); ++itm)
                        readyPayload[itm.key()] = itm.value();
                    readyPayload["queue_wait_ms"] = queueWaitMs;
                    readyPayload["render_ms"] = renderMs;
                }
            }
            lock.unlock();

            if (discReason) {
                emitDiscard(discId, discBy, discReason, discProject, discTimeline,
                            discQueue, discRender, metricsPayload);
            } else if (readyPayload.is_object() && !readyPayload.empty()) {
                const bool readyOk = readyPayload.value("ok", false);
                emitC09("creative.preview.ready", readyOk ? "ready" : "failed",
                        readyPayload, readyPayload.value("project_id", std::string()));
                nlohmann::json m = metricsPayload;
                m["request_id"] = id;
                m["outcome"] = readyOk ? "ready" : "failed";
                m["latency_ms"] = readyPayload.value("latency_ms", 0.0);
                m["queue_wait_ms"] = readyPayload.value("queue_wait_ms", 0.0);
                m["render_ms"] = readyPayload.value("render_ms", 0.0);
                emitC09("creative.preview.metrics", readyOk ? "ready" : "failed",
                        m, readyPayload.value("project_id", std::string()));
            }
            lock.lock();
        }
    }

    static constexpr double kCoalesceMs = 60.0;
    std::mutex mutex;
    std::condition_variable cv;
    std::thread worker;
    bool stopping = false;
    std::atomic<bool> stoppingAtomic{false};
    std::atomic<std::uint64_t> latestAtomic{0};
    std::uint64_t sequence = 0;
    std::uint64_t latestRequestId = 0;
    std::uint64_t pendingId = 0;
    std::uint64_t runningId = 0;
    std::map<std::uint64_t, PreviewRequestState> requests;
    std::deque<std::uint64_t> history;
    PreviewMetrics metrics;
};

PreviewScheduler& previewScheduler()
{
    return PreviewScheduler::instance();
}

} // namespace

bool requestReplayPreviewFrame(const std::string& projectId,
                               std::int64_t timelineUs,
                               int width, int height,
                               std::uint64_t& outRequestId,
                               std::string& outPngPath,
                               nlohmann::json* outQueuedMeta,
                               std::string& error)
{
    return previewScheduler().submit(projectId, timelineUs, width, height,
                                     outRequestId, outPngPath, outQueuedMeta, error);
}

bool pollReplayPreviewFrame(std::uint64_t requestId,
                            nlohmann::json& outResult,
                            std::string& error)
{
    return previewScheduler().poll(requestId, outResult, error);
}

bool requestReplayPreviewFrame(const std::string& projectId,
                               std::int64_t timelineUs,
                               int width, int height,
                               std::uint64_t& outRequestId,
                               nlohmann::json& outResult,
                               std::string& error)
{
    std::string pngPath;
    std::string requestError;
    nlohmann::json queued;
    if (!previewScheduler().submit(projectId, timelineUs, width, height,
                                   outRequestId, pngPath, &queued, requestError)) {
        error = requestError;
        outResult = {
            {"ok", false}, {"ready", false}, {"pending", false},
            {"project_id", projectId}, {"timeline_us", timelineUs},
            {"error", error}};
        return false;
    }
    outResult = queued;
    return true;
}

void stopReplayPreviewProvider()
{
    previewScheduler().stop();
}

nlohmann::json previewSchedulerStatus()
{
    return previewScheduler().status();
}

std::uint64_t latestReplayPreviewRequestId()
{
    return previewScheduler().latestPreviewRequestId();
}

bool probeVideoMedia(const std::string& path, nlohmann::json& inventory,
                     std::string& reasonCode, std::string& error)
{
    inventory = json::object();
    auto reject = [&](const char* code, const std::string& message) {
        reasonCode = code;
        error = message;
        const std::uint64_t bytes = fs::exists(path) ? fs::file_size(path) : 0;
        emitC09("creative.media.import_rejected", code,
                {{"path", path}, {"reason_code", code}, {"reason", message},
                 {"extension", extensionOf(path)}, {"byte_size", bytes}}, path);
        return false;
    };
    if (path.empty() || !fs::is_regular_file(path)) {
        return reject("file-missing", "media file is missing: " + path);
    }
    std::string bytes;
    std::string readError;
    if (!readTextFile(path, bytes, readError)) return reject("file-missing", readError);
    if (bytes.empty()) return reject("truncated", "media file is empty");
    const std::string ext = extensionOf(path);
    const std::string hash = bytesSha256(bytes);
    json base = {
        {"path", path}, {"sha256", hash}, {"byte_size", bytes.size()},
        {"extension", ext}, {"format", ""}, {"media_type", ""}};
    if (ext == ".png" || ext == ".jpg" || ext == ".jpeg") {
        int w = 0, h = 0, channels = 0;
        unsigned char* pixels = stbi_load_from_memory(
            reinterpret_cast<const unsigned char*>(bytes.data()),
            static_cast<int>(bytes.size()), &w, &h, &channels, 4);
        if (!pixels || w <= 0 || h <= 0) {
            if (pixels) stbi_image_free(pixels);
            return reject("decode-failed", "image decode failed for " + path);
        }
        stbi_image_free(pixels);
        base["format"] = (ext == ".png") ? "png" : "jpeg";
        base["media_type"] = "image";
        base["width"] = w;
        base["height"] = h;
        base["channels"] = channels;
        inventory = base;
        emitC09("creative.media.inventory", "probed", inventory, path);
        return true;
    }
    if (ext == ".wav") {
        WavData wav;
        std::string wavError;
        if (!parseWavBytes(bytes, wav, wavError)) {
            return reject(bytes.size() < 44 ? "truncated" : "decode-failed",
                          "WAV decode failed: " + wavError);
        }
        const std::uint64_t frames = wav.pcm.size() / static_cast<std::size_t>(wav.channels);
        base["format"] = "wav";
        base["media_type"] = "audio";
        base["sample_rate"] = wav.sampleRate;
        base["channels"] = wav.channels;
        base["bits"] = wav.bits;
        base["audio_frames"] = frames;
        base["audio_samples"] = wav.pcm.size();
        base["duration_ms"] = frames * 1000.0 / wav.sampleRate;
        inventory = base;
        emitC09("creative.media.inventory", "probed", inventory, path);
        return true;
    }
    if (ext == ".replaylog.jsonl" || ext == ".jsonl" ||
        bytes.find("mimita-replay-stream") != std::string::npos) {
        json describe;
        std::string describeError;
        if (!ReplayWorld::describeRecording(path, describe, describeError)) {
            return reject("invalid-replay",
                          describeError.empty() ? "verified C05 schema-v2 recording rejected"
                                                : describeError);
        }
        base["format"] = "replay";
        base["media_type"] = "replay";
        base["source_format"] = "mimita-replay-stream";
        base["schema_version"] = describe.value("schema_version", 0);
        base["record_id"] = describe.value("record_id", std::string());
        base["source_hash"] = describe.value("source_hash", std::string());
        base["tick_rate"] = describe.value("tick_rate", 60u);
        base["tick_count"] = describe.value("total_ticks", 0u);
        base["scene_frames"] = describe.value("total_ticks", 0u);
        base["duration_ms"] = describe.value("duration_ms", 0.0);
        base["map_name"] = describe.value("map_name", std::string());
        base["map_path"] = describe.value("map_path", std::string());
        base["map_identity"] = describe.value("map_identity", std::string());
        base["asset_count"] = describe.value("asset_count", 0);
        base["categories_present"] = describe.value("categories_present", json::array());
        base["categories_unsupported"] = describe.value("categories_unsupported", json::array());
        inventory = base;
        emitC09("creative.media.inventory", "probed", inventory, path);
        return true;
    }
    if (ext == ".json" || ext == ".replay.json" ||
        (!bytes.empty() && bytes[0] == '{')) {
        json parsed = json::parse(bytes, nullptr, false);
        if (parsed.is_discarded()) return reject("decode-failed", "JSON parse failed for " + path);
        if (parsed.is_object() && parsed.value("package_type", std::string()) ==
                "mimita-video-project-package") {
            if (parsed.value("schema_version", 0) != 1 ||
                !parsed.contains("package_hash") || !parsed["package_hash"].is_string()) {
                return reject("hash-mismatch", "portable package schema/hash missing");
            }
            json withoutHash = parsed;
            withoutHash.erase("package_hash");
            const std::string expected = bytesSha256(withoutHash.dump());
            if (expected != parsed["package_hash"].get<std::string>()) {
                return reject("hash-mismatch", "portable package hash mismatch");
            }
            base["format"] = "mimita-video-package";
            base["media_type"] = "package";
            base["asset_count"] = parsed.contains("assets") && parsed["assets"].is_array()
                ? parsed["assets"].size() : 0;
            base["composition_hash"] = parsed.value("composition_hash", std::string());
            inventory = base;
            emitC09("creative.media.inventory", "probed", inventory, path);
            return true;
        }
        return reject("invalid-replay",
                      "legacy replay JSON is not a verified C05 schema-v2 recording; "
                      "import a .replaylog.jsonl stream recording instead");
    }
    return reject("format-unsupported",
                  "unsupported media format '" + ext + "'; supported: png, jpg/jpeg, wav, verified C05 .replaylog.jsonl, portable package");
}

bool packageVideoProject(const std::string& projectId,
                         const std::string& packagePath,
                         nlohmann::json& result, std::string& error)
{
    if (packagePath.empty()) {
        error = "package path is required";
        return false;
    }
    ProjectQuery query;
    Composition comp;
    json state;
    json compJson;
    if (!loadProjectComposition(projectId, query, comp, state, compJson, error)) {
        emitC09("creative.project.package.rejected", "source-load-failed",
                {{"project_id", projectId}, {"package_path", packagePath},
                 {"reason", error}}, projectId);
        return false;
    }
    json assets = json::array();
    if (!copyAssetsForPackage(state, compJson, packagePath, assets, error)) {
        emitC09("creative.project.package.rejected", "asset-failed",
                {{"project_id", projectId}, {"package_path", packagePath},
                 {"reason", error}}, projectId);
        return false;
    }
    json effects = json::array();
    json objects = json::array();
    if (state.contains("objects") && state["objects"].is_object()) {
        for (auto it = state["objects"].begin(); it != state["objects"].end(); ++it) {
            if (!it.value().is_object() || it.value().value("deleted", false)) continue;
            const std::string type = it.value().value("type", std::string());
            json item = {
                {"object_id", it.key()}, {"type", type},
                {"properties", it.value().value("properties", json::object())}};
            objects.push_back(item);
            EffectDefinition def;
            std::string defError;
            if (parseEffectDefinitionObject(it.value(), def, defError)) {
                json fx = {{"effect_id", def.effectId}, {"name", def.name},
                           {"description", def.description}, {"kind", def.kind}};
                if (def.kind == "color_matrix") fx["matrix"] = def.matrix;
                if (def.kind == "pipeline") fx["steps"] = def.steps;
                effects.push_back(fx);
            }
        }
    }
    std::sort(effects.begin(), effects.end(), [](const json& a, const json& b) {
        return a.value("effect_id", std::string()) < b.value("effect_id", std::string());
    });
    json propertyTracks = json::array();
    if (state.contains("properties") && state["properties"].is_object()) {
        for (auto it = state["properties"].begin(); it != state["properties"].end(); ++it)
            propertyTracks.push_back({{"key", it.key()}, {"track", it.value()}});
    }
    const std::string compositionHash = compositionContentHash(compJson, state);
    json package = {
        {"schema_version", 1},
        {"package_type", "mimita-video-project-package"},
        {"source_project_id", projectId},
        {"source_revision", query.revision},
        {"source_content_hash", query.content_hash},
        {"composition_hash", compositionHash},
        {"composition", compJson},
        {"objects", objects},
        {"effect_definitions", effects},
        {"property_tracks", propertyTracks},
        {"assets", assets},
        {"created_at_utc", utcStamp()}};
    const std::string packageHash = bytesSha256(package.dump());
    package["package_hash"] = packageHash;
    const std::string bytes = package.dump(2) + "\n";
    if (!writeTextFileAtomic(packagePath, bytes, error)) {
        emitC09("creative.project.package.rejected", "write-failed",
                {{"project_id", projectId}, {"package_path", packagePath},
                 {"reason", error}}, projectId);
        return false;
    }
    result = {
        {"package_path", fs::absolute(packagePath).make_preferred().string()},
        {"project_id", projectId}, {"composition_hash", compositionHash},
        {"package_hash", packageHash}, {"asset_count", assets.size()},
        {"object_count", objects.size()},
        {"effect_count", effects.size()},
        {"property_track_count", propertyTracks.size()},
        {"package_bytes", bytes.size()}};
    emitC09("creative.project.package.created", "packaged", result, projectId);
    return true;
}

bool importVideoProjectPackage(const std::string& packagePath,
                               const std::string& newProjectId,
                               nlohmann::json& result, std::string& error)
{
    json package;
    if (!parseJsonFileStrict(packagePath, package, error)) {
        emitC09("creative.project.package.rejected", "parse-failed",
                {{"package_path", packagePath}, {"project_id", newProjectId},
                 {"reason", error}}, packagePath);
        return false;
    }
    auto reject = [&](const char* code, const std::string& message) {
        error = message;
        emitC09("creative.project.package.rejected", code,
                {{"package_path", packagePath}, {"project_id", newProjectId},
                 {"reason_code", code}, {"reason", message}}, packagePath);
        return false;
    };
    if (!package.is_object() || package.value("schema_version", 0) != 1 ||
        package.value("package_type", std::string()) != "mimita-video-project-package" ||
        !package.contains("package_hash") || !package["package_hash"].is_string()) {
        return reject("invalid-package", "portable package schema/type invalid");
    }
    json withoutHash = package;
    withoutHash.erase("package_hash");
    if (bytesSha256(withoutHash.dump()) != package["package_hash"].get<std::string>())
        return reject("hash-mismatch", "portable package hash mismatch");
    if (newProjectId.empty() || CreativeKernel::instance().projectExists(newProjectId))
        return reject("target-exists", "new project ID is invalid or already exists");
    if (!package.contains("assets") || !package["assets"].is_array())
        return reject("invalid-package", "package assets missing");
    std::map<std::string, std::string> pathMapping;
    const fs::path assetDir = fs::path("replays") / "c09-packages" / newProjectId / "assets";
    std::error_code ec;
    fs::create_directories(assetDir, ec);
    if (ec) return reject("write-failed", "cannot create package asset directory");
    for (const auto& asset : package["assets"]) {
        if (!asset.is_object() || !asset.contains("original_path") ||
            !asset.contains("filename") || !asset.contains("sha256") ||
            !asset.contains("data_base64")) {
            return reject("invalid-package", "package asset record invalid");
        }
        std::string bytes;
        if (!base64Decode(asset["data_base64"].get<std::string>(), bytes))
            return reject("invalid-package", "package asset base64 invalid");
        if (bytesSha256(bytes) != asset["sha256"].get<std::string>())
            return reject("hash-mismatch", "package asset hash mismatch");
        if (asset.contains("byte_size") && asset["byte_size"].is_number_unsigned() &&
            asset["byte_size"].get<std::uint64_t>() != bytes.size())
            return reject("hash-mismatch", "package asset byte size mismatch");
        const fs::path target = assetDir / fs::path(asset["filename"].get<std::string>()).filename();
        std::string writeError;
        if (!writeTextFileAtomic(target.string(), bytes, writeError))
            return reject("write-failed", writeError);
        pathMapping[asset["original_path"].get<std::string>()] = target.generic_string();
    }
    const ProjectQuery existing = CreativeKernel::instance().queryProject(newProjectId, "main");
    (void)existing;
    const OperationResult created = CreativeKernel::instance().createProject(
        newProjectId, "video", "local", newProjectId, "console", "video_c09_package",
        "video_project_import_package");
    if (!created.accepted && !CreativeKernel::instance().projectExists(newProjectId))
        return reject("create-failed", created.reason_code + ": " + created.reason);

    json objects = package.value("objects", json::array());
    std::string opError;
    int objectsRestored = 0;
    for (const auto& item : objects) {
        if (!item.is_object()) continue;
        const std::string objectId = item.value("object_id", std::string());
        const std::string type = item.value("type", std::string("test_object"));
        if (objectId.empty()) continue;
        json props = replacePathsInJson(item.value("properties", json::object()), pathMapping);
        json args = {{"object_type", type}, {"properties", props}};
        if (!submitKernelOp(newProjectId, "create", nextOpId("c09-pkg-obj-"),
                            objectId, "", args, opError))
            return reject("restore-failed", "object restore failed: " + opError);
        ++objectsRestored;
    }
    int tracksRestored = 0;
    int keyframesRestored = 0;
    for (const auto& item : package.value("property_tracks", json::array())) {
        if (!item.is_object() || !item.contains("track") || !item["track"].is_object()) continue;
        const json& trackJson = item["track"];
        PropertyTrack track;
        std::string trackError;
        if (!PropertyTrack::fromJson(trackJson, track, &trackError))
            return reject("restore-failed", "stored property track invalid: " + trackError);
        json defineArgs = {{"type", propertyTypeName(track.type)}};
        if (!submitKernelOp(newProjectId, "property.define", nextOpId("c09-pkg-prop-"),
                            track.target_id, track.property, defineArgs, opError)) {
            // Track may already exist from a previous duplicate; create is
            // explicitly rejected, so tolerate target-exists only.
            if (opError.find("target-exists") == std::string::npos)
                return reject("restore-failed", "property restore failed: " + opError);
        }
        ++tracksRestored;
        for (const auto& kf : track.keyframes) {
            json args = {
                {"action", "insert"}, {"keyframe_id", kf.id},
                {"time_us", kf.time_us}, {"value", kf.value},
                {"interpolation", interpolationModeName(kf.interpolation)}};
            if (!kf.custom_interpolator.empty())
                args["custom_interpolator"] = kf.custom_interpolator;
            if (kf.interpolation == InterpolationMode::CubicBezier) {
                args["bezier"] = {{"x1", kf.bezier.x1}, {"y1", kf.bezier.y1},
                                  {"x2", kf.bezier.x2}, {"y2", kf.bezier.y2}};
            }
            if (!submitKernelOp(newProjectId, "property.keyframe", nextOpId("c09-pkg-kf-"),
                                track.target_id, track.property, args, opError))
                return reject("restore-failed", "keyframe restore failed: " + opError);
            ++keyframesRestored;
        }
    }
    const ProjectQuery imported = CreativeKernel::instance().queryProject(newProjectId, "main");
    if (!imported.found)
        return reject("restore-failed", "imported project query failed");
    result = {
        {"package_path", fs::absolute(packagePath).make_preferred().string()},
        {"source_project_id", package.value("source_project_id", std::string())},
        {"project_id", newProjectId},
        {"composition_hash", package.value("composition_hash", std::string())},
        {"package_hash", package.value("package_hash", std::string())},
        {"assets_restored", pathMapping.size()},
        {"objects_restored", objectsRestored},
        {"property_tracks_restored", tracksRestored},
        {"keyframes_restored", keyframesRestored},
        {"revision", imported.revision},
        {"content_hash", imported.content_hash}};
    emitC09("creative.project.package.imported", "imported", result, newProjectId);
    return true;
}

bool verifyVideoProjectPackageRoundTrip(const std::string& sourceProjectId,
                                        const std::string& importedProjectId,
                                        std::int64_t sampleTimeUs,
                                        nlohmann::json& result,
                                        std::string& error)
{
    ProjectQuery sourceQuery, importedQuery;
    Composition sourceComp, importedComp;
    json sourceState, importedState, sourceCompJson, importedCompJson;
    if (!loadProjectComposition(sourceProjectId, sourceQuery, sourceComp, sourceState,
                                sourceCompJson, error))
        return false;
    if (!loadProjectComposition(importedProjectId, importedQuery, importedComp,
                                importedState, importedCompJson, error))
        return false;
    const std::string sourceHash = compositionContentHash(sourceCompJson, sourceState);
    const std::string importedHash = compositionContentHash(importedCompJson, importedState);
    PreparedMedia sourceMedia, importedMedia;
    std::string reasonCode;
    if (!prepareCompositionMedia(sourceProjectId, sourceComp, sourceState, sourceMedia,
                                 reasonCode, error) ||
        !prepareCompositionMedia(importedProjectId, importedComp, importedState,
                                 importedMedia, reasonCode, error)) {
        return false;
    }
    if (sampleTimeUs < 0 || sampleTimeUs >= sourceComp.durationUs ||
        sampleTimeUs >= importedComp.durationUs) {
        error = "package verification sample time out of range";
        return false;
    }
    const int totalFrames = static_cast<int>(std::max<int64_t>(1,
        frameCountForDuration(Rational(sourceComp.durationUs, 1000000), sourceComp.fps)));
    const int frameIndex = static_cast<int>(timelineToFrameFloor(
        Rational(sampleTimeUs, 1000000), sourceComp.fps));
    auto populateProvider = [&](const std::string& pid, const Composition& compForProvider,
                                const json& stateForProvider, PreparedMedia& mediaForProvider,
                                int& providerJobs, double& providerMs) -> bool {
        json tempMeta;
        for (const LayerSpec& layer : compForProvider.layers) {
            if (layer.kind != "replay") continue;
            if (sampleTimeUs < layer.startUs || sampleTimeUs >= layer.endUs) continue;
            int64_t sourceUs = 0;
            std::string sourceErr;
            if (!evaluateReplaySourceTime(layer, sampleTimeUs, sourceUs, sourceErr)) {
                error = sourceErr;
                return false;
            }
            ReplayFrameProvider::FrameRequest rq;
            rq.output_index = frameIndex;
            rq.timeline_us = sampleTimeUs;
            rq.source_time_us = sourceUs;
            rq.track_time_us = sampleTimeUs;
            std::vector<ReplayFrameProvider::FrameRequest> frames{rq};
            const std::string raw = (fs::path("replays") / "exports" / "_previews" /
                ("pkgverify-" + std::to_string(nowUs()) + "-" +
                 std::to_string(providerJobs) + ".rgb")).string();
            json meta;
            std::string pcode, perr;
            const double t0 = nowMs();
            if (!runReplayProviderLayer(pid, stateForProvider, compForProvider, layer,
                                        frames, raw, meta, pcode, perr)) {
                std::error_code rec;
                fs::remove(raw, rec);
                error = (pcode.empty() ? std::string("frame-provider-unavailable") : pcode) +
                        ": " + (perr.empty() ? std::string("provider failed") : perr);
                return false;
            }
            providerMs += nowMs() - t0;
            ++providerJobs;
            ReplayProviderImage image;
            std::string frameErr;
            const bool loaded = loadProviderFrameOrdinal(meta, raw, 0,
                                                         compForProvider.width,
                                                         compForProvider.height,
                                                         image, frameErr);
            std::error_code rec;
            fs::remove(raw, rec);
            if (!loaded) { error = frameErr; return false; }
            mediaForProvider.replayFrames[layer.id] = std::move(image);
        }
        return true;
    };
    int providerJobs = 0;
    double providerMs = 0.0;
    if (!populateProvider(sourceProjectId, sourceComp, sourceState, sourceMedia,
                          providerJobs, providerMs) ||
        !populateProvider(importedProjectId, importedComp, importedState, importedMedia,
                          providerJobs, providerMs))
        return false;
    RenderEventContext ev;
    ev.projectId = sourceProjectId;
    FrameBuffer sourceFrame, importedFrame;
    if (!renderCompositionFrame(sourceProjectId, sourceComp, sourceState, sourceMedia,
                                frameIndex, totalFrames, sampleTimeUs, sourceFrame, error, ev))
        return false;
    ev.projectId = importedProjectId;
    if (!renderCompositionFrame(importedProjectId, importedComp, importedState, importedMedia,
                                frameIndex, totalFrames, sampleTimeUs, importedFrame, error, ev))
        return false;
    std::vector<std::uint8_t> sourceRgb, importedRgb;
    if (sourceFrame.w == importedFrame.w && sourceFrame.h == importedFrame.h) {
        sourceRgb = frameBufferToRgb(sourceFrame);
        importedRgb = frameBufferToRgb(importedFrame);
    }
    const double meanDiff = meanAbsDiffRgb(sourceRgb, importedRgb);
    const bool pixelEqual = !sourceRgb.empty() && sourceRgb == importedRgb;
    const bool compositionEqual = sourceHash == importedHash && meanDiff <= 0.01;
    const bool assetsEqual = sourceMedia.images.size() == importedMedia.images.size() &&
                             sourceMedia.audio.size() == importedMedia.audio.size() &&
                             sourceMedia.replayDescribe.size() == importedMedia.replayDescribe.size();
    result = {
        {"source_project_id", sourceProjectId},
        {"imported_project_id", importedProjectId},
        {"sample_time_us", sampleTimeUs},
        {"source_composition_hash", sourceHash},
        {"imported_composition_hash", importedHash},
        {"composition_equal", compositionEqual},
        {"assets_equal", assetsEqual},
        {"pixel_equal", pixelEqual},
        {"preview_mean_diff", meanDiff},
        {"source_pixel_sha256", bytesSha256(sourceRgb.data(), sourceRgb.size())},
        {"imported_pixel_sha256", bytesSha256(importedRgb.data(), importedRgb.size())},
        {"provider_jobs", providerJobs}, {"provider_ms", providerMs}};
    emitC09("creative.project.package.verified", compositionEqual && pixelEqual ? "verified" : "mismatch",
            result, sourceProjectId);
    if (!compositionEqual || !pixelEqual) {
        error = "imported project does not reproduce source composition/preview";
        return false;
    }
    return true;
}

bool openVideoExportOutput(const std::string& projectId,
                           const std::string& mode, bool dryRun,
                           nlohmann::json& result, std::string& error)
{
    LastExportInfo info;
    {
        std::lock_guard<std::mutex> lock(gLastExportMutex);
        auto it = gLastExports.find(projectId);
        if (it == gLastExports.end()) {
            error = "no successful export recorded for project " + projectId;
            emitC09("video_editor.export.open_requested", "not-found",
                    {{"project_id", projectId}, {"job_id", ""},
                     {"error", error}}, projectId);
            return false;
        }
        info = it->second;
    }
    const bool openFile = lowerString(mode) == "file";
    const fs::path target = openFile ? fs::path(info.path) : fs::path(info.path).parent_path();
    if (!fs::exists(target)) {
        error = "export output path no longer exists: " + target.string();
        return false;
    }
    bool launched = false;
    if (!dryRun) {
#ifdef _WIN32
        if (openFile) {
            const HINSTANCE h = ShellExecuteA(nullptr, "open",
                fs::absolute(target).make_preferred().string().c_str(),
                nullptr, nullptr, SW_SHOWNORMAL);
            launched = reinterpret_cast<INT_PTR>(h) > 32;
        } else {
            const std::string params = "/select,\"" +
                fs::absolute(fs::path(info.path)).make_preferred().string() + "\"";
            const HINSTANCE h = ShellExecuteA(nullptr, "open", "explorer.exe",
                params.c_str(), nullptr, SW_SHOWNORMAL);
            launched = reinterpret_cast<INT_PTR>(h) > 32;
        }
#endif
    }
    result = {
        {"job_id", info.jobId}, {"project_id", projectId},
        {"mode", openFile ? "file" : "folder"},
        {"path", fs::absolute(target).make_preferred().string()},
        {"file_path", fs::absolute(info.path).make_preferred().string()},
        {"dry_run", dryRun}, {"launched", launched},
        {"action", openFile ? "open_file" : "open_folder"}};
    emitC09("video_editor.export.open_requested", "open_requested", result, projectId);
    return dryRun || launched;
}

namespace {

bool createDemoProject(const std::string& projectId, DemoProjectVariant variant,
                       std::string& error)
{
    const bool missingMedia = variant == DemoProjectVariant::MissingMedia;
    const bool remapMode = variant == DemoProjectVariant::Remap;
    const bool badReplay = variant == DemoProjectVariant::BadReplay;
    const bool perfMode = variant == DemoProjectVariant::Performance1080p60;
    if (projectId.empty()) {
        error = "project id is required";
        return false;
    }
    if (!CreativeKernel::instance().projectExists(projectId)) {
        const OperationResult created = CreativeKernel::instance().createProject(
            projectId, "video", "local", projectId, "console", "video_c09",
            "video_c09_demo");
        if (!created.accepted) {
            error = created.reason_code + ": " + created.reason;
            return false;
        }
    }
    const std::string imagePath = missingMedia
        ? "replays/c09-demo/assets/missing_overlay.png"
        : "replays/c09-demo/assets/overlay.png";
    json layers = json::array();
    layers.push_back({
        {"id", "bg"}, {"kind", "solid"}, {"z_order", 0},
        {"start_us", 0}, {"end_us", 2000000},
        {"rect", {{"x", 0.0}, {"y", 0.0}, {"w", 1.0}, {"h", 1.0}}},
        {"color", {{"r", 0.04}, {"g", 0.10}, {"b", 0.22}, {"a", 1.0}}},
        {"gradient", {{"r", 0.015}, {"g", 0.035}, {"b", 0.075}, {"a", 1.0}}}});
    if (!missingMedia) {
        const int64_t demoDurationUs = perfMode ? 4000000 : 2000000;
        const std::string replaySource = badReplay
            ? "replays/c09-demo/assets/legacy_replay.json"
            : (perfMode
                ? "replays/c09-demo/assets/demo_replay_perf.replaylog.jsonl"
                : "replays/c09-demo/assets/demo_replay.replaylog.jsonl");
        json replayLayer = {
            {"id", "replay_main"}, {"kind", "replay"}, {"z_order", 10},
            {"start_us", 0}, {"end_us", demoDurationUs},
            {"rect", {{"x", 0.0}, {"y", 0.0}, {"w", 1.0}, {"h", 1.0}}},
            {"source_path", replaySource},
            {"camera_id", "camera-main"}};
        if (perfMode || remapMode) {
            // C04 source-time remapping: timeline 4s/2s maps to source 2s/1s
            // at half speed. Used to prove remapped source evaluation and the
            // 4s 1080p60 real-3D export timing target.
            json remapSegment = json::object();
            remapSegment["timeline_start"] = "0";
            remapSegment["timeline_end"] = perfMode ? "4" : "2";
            remapSegment["source_start"] = "0";
            remapSegment["speed_start"] = "1/2";
            remapSegment["speed_end"] = "1/2";
            replayLayer["remap"] = json::array({remapSegment});
        }
        if (!perfMode) {
            replayLayer["effects"] = json::array({
                {{"instance_id", "fx_brightness"}, {"effect_id", "brightness"},
                 {"params", {{"level", 0.7}}}},
                {{"instance_id", "fx_saturation"}, {"effect_id", "saturation"},
                 {"params", {{"level", 1.3}}}},
                {{"instance_id", "fx_motion_blur"}, {"effect_id", "motion_blur"},
                 {"params", {{"length", 0.022}, {"samples", 5}, {"angle", 0.0}}}},
                {{"instance_id", "fx_chromatic"}, {"effect_id", "chromatic_aberration"},
                 {"params", {{"amount", 0.12}}}}});
        }
        layers.push_back(replayLayer);
        if (!perfMode) {
        layers.push_back({
            {"id", "adj_monochrome"}, {"kind", "adjustment"}, {"z_order", 20},
            {"start_us", 0}, {"end_us", 1000000},
            {"rect", {{"x", 0.0}, {"y", 0.0}, {"w", 1.0}, {"h", 1.0}}},
            {"effects", json::array({
                {{"instance_id", "fx_mono"}, {"effect_id", "monochrome"},
                 {"params", {{"strength", 1.0}}}}})}});
        layers.push_back({
            {"id", "adj_invert"}, {"kind", "adjustment"}, {"z_order", 21},
            {"start_us", 1000000}, {"end_us", 2000000},
            {"rect", {{"x", 0.0}, {"y", 0.0}, {"w", 1.0}, {"h", 1.0}}},
            {"effects", json::array({
                {{"instance_id", "fx_invert"}, {"effect_id", "invert"},
                 {"params", {{"strength", 0.85}}}}})}});
        layers.push_back({
            {"id", "overlay_image"}, {"kind", "image"}, {"z_order", 30},
            {"start_us", 0}, {"end_us", 2000000},
            {"rect", {{"x", 0.67}, {"y", 0.10}, {"w", 0.28}, {"h", 0.28}}},
            {"source_path", imagePath}, {"opacity", 1.0},
            {"effects", json::array({
                {{"instance_id", "fx_contrast"}, {"effect_id", "contrast"},
                 {"params", {{"level", 1.2}}}},
                {{"instance_id", "fx_sat_overlay"}, {"effect_id", "saturation"},
                 {"params", {{"level", 1.15}}}},
                {{"instance_id", "fx_lua_violet"}, {"effect_id", "lua_violet"},
                 {"params", {{"strength", 0.85}}}},
                {{"instance_id", "fx_vignette"}, {"effect_id", "vignette"},
                 {"params", {{"strength", 0.22}, {"radius", 0.78}}}}})}});
        layers.push_back({
            {"id", "title_text"}, {"kind", "text"}, {"z_order", 40},
            {"start_us", 0}, {"end_us", 2000000},
            {"rect", {{"x", 0.055}, {"y", 0.08}, {"w", 0.55}, {"h", 0.25}}},
            {"text", "MIMITA C09\nFIRST VIDEO"},
            {"font_size", 14.0},
            {"color", {{"r", 1.0}, {"g", 0.92}, {"b", 0.35}, {"a", 1.0}}},
            {"effects", json::array({
                {{"instance_id", "fx_text_brightness"}, {"effect_id", "brightness"},
                 {"params", {{"level", 1.05}}},
                 {"randomize", {{"param", "level"}, {"min", 0.98}, {"max", 1.05},
                                {"interval_frames", 15}, {"seed", 9}}}}})}});
        }
    } else {
        layers.push_back({
            {"id", "missing_image"}, {"kind", "image"}, {"z_order", 10},
            {"start_us", 0}, {"end_us", 1000000},
            {"rect", {{"x", 0.0}, {"y", 0.0}, {"w", 1.0}, {"h", 1.0}}},
            {"source_path", imagePath}, {"opacity", 1.0}});
    }
    const int64_t compDurationUs = perfMode ? 4000000
        : (missingMedia ? 1000000 : 2000000);
    json composition = {
        {"schema_version", 1},
        {"width", perfMode ? 1920 : 320}, {"height", perfMode ? 1080 : 180},
        {"fps", perfMode ? "60" : "30"}, {"duration_us", compDurationUs},
        {"background", {{"r", 0.02}, {"g", 0.03}, {"b", 0.05}, {"a", 1.0}}},
        {"layers", layers},
        {"audio", missingMedia ? json::array() : json::array({
            {{"id", "music"}, {"path", "replays/c09-demo/assets/music.wav"},
             {"start_us", 0}, {"source_start_us", 0}, {"duration_us", compDurationUs},
             {"volume", 0.55}, {"fade_in_us", 50000}, {"fade_out_us", 200000}}})}};
    if (!submitKernelOp(projectId, "create", nextOpId("c09-demo-comp"),
                        "c09_composition", "",
                        {{"object_type", "c09_composition"},
                         {"properties", composition}},
                        error))
        return false;
    if (!missingMedia) {
        if (!submitKernelOp(projectId, "property.define", nextOpId("c09-demo-pdef"),
                            "fx_brightness", "level", {{"type", "scalar"}}, error))
            return false;
        for (const auto& item : std::array<std::tuple<int64_t, double>, 3>{
                 std::tuple<int64_t, double>{0, 0.7},
                 std::tuple<int64_t, double>{1000000, 1.35},
                 std::tuple<int64_t, double>{2000000, 0.85}}) {
            if (!submitKernelOp(projectId, "property.keyframe", nextOpId("c09-demo-kf"),
                                "fx_brightness", "level",
                                {{"action", "insert"}, {"time_us", std::get<0>(item)},
                                 {"value", std::get<1>(item)}, {"interpolation", "linear"}},
                                error))
                return false;
        }
        // C01 independent camera object + C04 tracks: position, quaternion
        // rotation, roll and FOV are evaluated at project timeline time.
        if (!submitKernelOp(projectId, "create", nextOpId("c09-demo-cam"),
                            "camera-main", "",
                            {{"object_type", "camera"},
                             {"properties", {{"position", {-3.8, -56.8, 3.65}},
                                              {"fov", 72.0}}}},
                            error))
            return false;
        auto cameraQuat = [](float pitchDeg, float rollDeg, float yawDeg) {
            const float pitch = glm::radians(pitchDeg);
            const float yaw = glm::radians(yawDeg);
            const glm::vec3 front(std::cos(pitch) * std::cos(yaw),
                                  std::cos(pitch) * std::sin(yaw),
                                  std::sin(pitch));
            glm::quat q = glm::normalize(glm::quatLookAt(
                glm::normalize(front), glm::vec3(0.0f, 0.0f, 1.0f)));
            if (std::abs(rollDeg) > 1e-5f) {
                const glm::vec3 upBase = q * glm::vec3(0.0f, 1.0f, 0.0f);
                const glm::vec3 up = glm::normalize(glm::angleAxis(
                    glm::radians(rollDeg), glm::normalize(front)) * upBase);
                q = glm::normalize(glm::quatLookAt(glm::normalize(front), up));
            }
            return q;
        };
        const glm::quat q0 = cameraQuat(-8.0f, 0.0f, -90.0f);
        const glm::quat q1 = cameraQuat(-11.0f, 0.0f, -87.0f);
        const int64_t cameraEndUs = perfMode ? 4000000 : 2000000;
        if (!submitKernelOp(projectId, "property.define", nextOpId("c09-demo-pdef"),
                            "camera-main", "transform.position", {{"type", "position"}}, error))
            return false;
        if (!submitKernelOp(projectId, "property.define", nextOpId("c09-demo-pdef"),
                            "camera-main", "transform.rotation", {{"type", "rotation"}}, error))
            return false;
        if (!submitKernelOp(projectId, "property.define", nextOpId("c09-demo-pdef"),
                            "camera-main", "roll", {{"type", "scalar"}}, error))
            return false;
        if (!submitKernelOp(projectId, "property.define", nextOpId("c09-demo-pdef"),
                            "camera-main", "fov", {{"type", "scalar"}}, error))
            return false;
        if (!submitKernelOp(projectId, "property.keyframe", nextOpId("c09-demo-kf"),
                            "camera-main", "transform.position",
                            {{"action", "insert"}, {"keyframe_id", "cam_pos_0"},
                             {"time_us", 0}, {"value", {-3.8, -56.8, 3.65}},
                             {"interpolation", "linear"}}, error))
            return false;
        if (!submitKernelOp(projectId, "property.keyframe", nextOpId("c09-demo-kf"),
                            "camera-main", "transform.position",
                            {{"action", "insert"}, {"keyframe_id", "cam_pos_1"},
                             {"time_us", cameraEndUs}, {"value", {-2.4, -57.2, 4.0}},
                             {"interpolation", "linear"}}, error))
            return false;
        if (!submitKernelOp(projectId, "property.keyframe", nextOpId("c09-demo-kf"),
                            "camera-main", "transform.rotation",
                            {{"action", "insert"}, {"keyframe_id", "cam_rot_0"},
                             {"time_us", 0}, {"value", {q0.x, q0.y, q0.z, q0.w}},
                             {"interpolation", "quaternion_slerp"}}, error))
            return false;
        if (!submitKernelOp(projectId, "property.keyframe", nextOpId("c09-demo-kf"),
                            "camera-main", "transform.rotation",
                            {{"action", "insert"}, {"keyframe_id", "cam_rot_1"},
                             {"time_us", cameraEndUs}, {"value", {q1.x, q1.y, q1.z, q1.w}},
                             {"interpolation", "quaternion_slerp"}}, error))
            return false;
        for (const auto& item : std::array<std::tuple<int64_t, double>, 2>{
                 std::tuple<int64_t, double>{0, 0.0},
                 std::tuple<int64_t, double>{cameraEndUs, 6.0}}) {
            if (!submitKernelOp(projectId, "property.keyframe", nextOpId("c09-demo-kf"),
                                "camera-main", "roll",
                                {{"action", "insert"}, {"time_us", std::get<0>(item)},
                                 {"value", std::get<1>(item)}, {"interpolation", "linear"}},
                                error))
                return false;
        }
        for (const auto& item : std::array<std::tuple<int64_t, double>, 2>{
                 std::tuple<int64_t, double>{0, 72.0},
                 std::tuple<int64_t, double>{cameraEndUs, 86.0}}) {
            if (!submitKernelOp(projectId, "property.keyframe", nextOpId("c09-demo-kf"),
                                "camera-main", "fov",
                                {{"action", "insert"}, {"time_us", std::get<0>(item)},
                                 {"value", std::get<1>(item)}, {"interpolation", "linear"}},
                                error))
                return false;
        }
    }
    emitC09("creative.video.demo.composed", "composed",
            {{"project_id", projectId}, {"layer_count", layers.size()},
             {"effect_count", missingMedia ? 0 : 14},
             {"missing_media_project", missingMedia},
             {"property_tracks", missingMedia ? 0 : 6}},
            projectId);
    return true;
}

bool parseOptions(const std::vector<std::string>& args, VideoExportOptions& options,
                  std::string& projectId, std::string& error)
{
    if (args.empty()) {
        error = "project id is required";
        return false;
    }
    projectId = args[0];
    for (std::size_t i = 1; i < args.size(); ++i) {
        const std::string& arg = args[i];
        auto nextValue = [&](std::string& out) -> bool {
            if (i + 1 >= args.size()) return false;
            out = args[++i];
            return true;
        };
        std::string value;
        if (arg == "--out" || arg == "--output") {
            if (!nextValue(options.outputPath)) { error = "--out requires path"; return false; }
        } else if (arg == "--width") {
            if (!nextValue(value)) { error = "--width requires integer"; return false; }
            try { options.width = std::stoi(value); } catch (...) { error = "--width invalid"; return false; }
        } else if (arg == "--height") {
            if (!nextValue(value)) { error = "--height requires integer"; return false; }
            try { options.height = std::stoi(value); } catch (...) { error = "--height invalid"; return false; }
        } else if (arg == "--fps") {
            if (!nextValue(options.fps)) { error = "--fps requires rational"; return false; }
        } else if (arg == "--container") {
            if (!nextValue(options.container)) { error = "--container requires value"; return false; }
        } else if (arg == "--crf") {
            if (!nextValue(value)) { error = "--crf requires integer"; return false; }
            try { options.crf = std::stoi(value); } catch (...) { error = "--crf invalid"; return false; }
        } else if (arg == "--audio-bitrate") {
            if (!nextValue(value)) { error = "--audio-bitrate requires integer"; return false; }
            try { options.audioBitrateKbps = std::stoi(value); } catch (...) { error = "--audio-bitrate invalid"; return false; }
        } else if (arg == "--no-audio") {
            options.includeAudio = false;
        } else {
            error = "unknown option: " + arg;
            return false;
        }
    }
    return true;
}

} // namespace

void registerCreativeVideoCapabilities()
{
    using CapabilityRegistry::ArgumentInfo;
    using CapabilityRegistry::NativeCallHandler;
    auto arg = [](const std::string& name, const std::string& type, bool required,
                  const std::string& desc) {
        ArgumentInfo info;
        info.name = name;
        info.type = type;
        info.required = required;
        info.description = desc;
        return info;
    };
    auto registerCapability = [&](const std::string& name, const std::string& description,
                                  const std::string& returnType,
                                  std::vector<ArgumentInfo> args,
                                  const std::vector<std::string>& events,
                                  const std::string& example, NativeCallHandler handler) {
        if (CapabilityRegistry::find(name)) return;
        CapabilityRegistry::Capability capability;
        capability.name = name;
        capability.namespaceName = "creative";
        capability.kind = "native";
        capability.sourceLocation = "src/creative/creative-video.cpp";
        capability.owner = "src/creative/creative-video.cpp -> C09 compositor/export";
        capability.description = description;
        capability.args = std::move(args);
        capability.returnType = returnType;
        capability.permission = name;
        capability.sideEffects = "writes validated video/package artifacts or reads media";
        capability.reversibility = "nontransactional artifact; project edits reversible by C01 undo";
        capability.persistentState = true;
        capability.emittedEvents = events;
        capability.example = example;
        capability.contexts = {"console", "lua"};
        capability.contextLabel = "console+lua";
        capability.remoteSafe = false;
        capability.authority = "C09 video compositor/export owner over C01/C04/C05/C08/audio/notification/external FFmpeg";
        capability.failure = "returns false with reason_code/reason";
        capability.category = "creative";
        CapabilityRegistry::registerNativeCapability(capability, std::move(handler));
    };
    registerCapability("creative.video_export",
        "Render a C07/C01 video project timeline through the shared compositor and encode a validated MP4/MOV in a background host job.",
        "job_status", {arg("options_json", "json", true, "project_id and output/settings options")},
        {"creative.render.started", "creative.render.progressed", "creative.render.validated", "creative.render.completed", "video_editor.export.validated"},
        "creative.video_export({project_id='p', output_path='replays/exports/p.mp4', width=320, height=180, fps='30'})",
        [](const std::vector<std::string>& args, std::string& error) {
            std::string text;
            for (const auto& part : args) { if (!text.empty()) text.push_back(' '); text += part; }
            json options = json::parse(text, nullptr, false);
            if (options.is_discarded() || !options.is_object()) {
                error = "video_export requires one JSON object argument";
                return false;
            }
            VideoExportOptions opts;
            const std::string projectId = options.value("project_id", std::string());
            opts.outputPath = options.value("output_path", options.value("outputPath", std::string()));
            opts.width = options.value("width", 0);
            opts.height = options.value("height", 0);
            opts.fps = options.value("fps", std::string());
            opts.container = options.value("container", std::string());
            opts.crf = options.value("crf", 23);
            opts.audioBitrateKbps = options.value("audio_bitrate_kbps", 192);
            opts.includeAudio = options.value("include_audio", true);
            std::string jobId;
            return startVideoExport(projectId, opts, jobId, error);
        });
    registerCapability("creative.video_preview",
        "Render one composition frame at exact C04 rational timeline time through the shared preview/export evaluator and write PNG.",
        "preview_result", {arg("options_json", "json", true, "project_id, timeline_us, optional output/path and dimensions")},
        {"creative.render.preview", "creative.render.effect_applied"},
        "creative.video_preview({project_id='p', timeline_us=1000000, path='replays/exports/p.png'})",
        [](const std::vector<std::string>& args, std::string& error) {
            std::string text;
            for (const auto& part : args) { if (!text.empty()) text.push_back(' '); text += part; }
            json options = json::parse(text, nullptr, false);
            if (options.is_discarded() || !options.is_object()) {
                error = "video_preview requires JSON object";
                return false;
            }
            VideoPreviewOptions opts;
            opts.width = options.value("width", 0);
            opts.height = options.value("height", 0);
            opts.outputPath = options.value("path", options.value("output_path", std::string()));
            nlohmann::json result;
            return renderVideoPreview(options.value("project_id", std::string()),
                                      options.value("timeline_us", static_cast<std::int64_t>(0)),
                                      opts, result, error);
        });
    registerCapability("creative.video_media_probe",
        "Probe image/audio/replay/package media by content and emit inventory or actionable rejection.",
        "inventory", {arg("path", "string", true, "media file path")},
        {"creative.media.inventory", "creative.media.import_rejected"},
        "creative.video_media_probe('replays/c09-demo/assets/overlay.png')",
        [](const std::vector<std::string>& args, std::string& error) {
            if (args.empty()) { error = "media path required"; return false; }
            nlohmann::json inventory;
            std::string reason;
            return probeVideoMedia(args[0], inventory, reason, error);
        });
    registerCapability("creative.video_effect_define",
        "Register a bounded declarative Lua/console effect definition (color_matrix or pipeline).",
        "effect_definition", {arg("definition_json", "json", true, "effect_id/kind/matrix or steps")},
        {"creative.effect.registered"},
        "creative.video_effect_define({effect_id='lua_tint',kind='color_matrix',matrix={...}})",
        [](const std::vector<std::string>& args, std::string& error) {
            std::string text;
            for (const auto& part : args) { if (!text.empty()) text.push_back(' '); text += part; }
            json parsed = json::parse(text, nullptr, false);
            if (parsed.is_discarded() || !parsed.is_object()) {
                error = "effect_define requires JSON object";
                return false;
            }
            ensureBuiltinEffects();
            EffectDefinition def;
            if (!parseEffectDefinitionProperties(parsed, def, error)) return false;
            if (!registerPersistentEffectDefinition(def, error)) return false;
            emitC09("creative.effect.registered", "registered",
                    {{"effect_id", def.effectId}, {"name", def.name},
                     {"kind", def.kind}, {"source", "registry"}}, def.effectId);
            return true;
        });
    registerCapability("creative.video_project_package",
        "Export a portable editable project package (state/composition/effects/assets + hashes).",
        "package_result", {arg("project_id", "string", true, "source project"),
                           arg("package_path", "string", true, "output package JSON")},
        {"creative.project.package.created"},
        "creative.video_project_package('p','replays/exports/p.mimita-video.json')",
        [](const std::vector<std::string>& args, std::string& error) {
            if (args.size() < 2) { error = "usage: <project_id> <package_path>"; return false; }
            nlohmann::json result;
            return packageVideoProject(args[0], args[1], result, error);
        });
    registerCapability("creative.video_project_import_package",
        "Verify and import a portable project package as an independent editable project.",
        "import_result", {arg("package_path", "string", true, "package JSON"),
                          arg("new_project_id", "string", true, "new project id")},
        {"creative.project.package.imported"},
        "creative.video_project_import_package('p.mimita-video.json','p_copy')",
        [](const std::vector<std::string>& args, std::string& error) {
            if (args.size() < 2) { error = "usage: <package_path> <new_project_id>"; return false; }
            nlohmann::json result;
            return importVideoProjectPackage(args[0], args[1], result, error);
        });
}

void registerCreativeVideoCommands()
{
    registerCreativeVideoCapabilities();
    auto& terminal = Terminal::instance();
    terminal.registerCommand({
        "video_export",
        "Export a C01/C07 video project through the C09 compositor as a validated MP4/MOV",
        "video_export <project-id> --out <path> [--width N] [--height N] [--fps R] [--container mp4|mov] [--crf N] [--no-audio]",
        [](const std::vector<std::string>& args) {
            VideoExportOptions options;
            std::string projectId;
            std::string error;
            if (!parseOptions(args, options, projectId, error)) {
                Terminal::instance().addLog("[C09] " + error);
                return;
            }
            std::string jobId;
            if (!startVideoExport(projectId, options, jobId, error)) {
                Terminal::instance().addLog("[C09] export rejected: " + error);
                return;
            }
            Terminal::instance().addLog("[C09] export queued job=" + jobId +
                                        " project=" + projectId);
        }}, CommandCategory::Editor);
    terminal.registerCommand({
        "video_export_status",
        "Show the current/last C09 background video export job status",
        "video_export_status",
        [](const std::vector<std::string>&) {
            Terminal::instance().addLog("[C09] status=" + videoExportStatus().dump());
        }}, CommandCategory::Editor);
    terminal.registerCommand({
        "video_export_cancel",
        "Request cancellation of the active C09 background video export",
        "video_export_cancel",
        [](const std::vector<std::string>&) {
            std::string error;
            if (cancelVideoExport(error))
                Terminal::instance().addLog("[C09] cancellation requested");
            else
                Terminal::instance().addLog("[C09] " + error);
        }}, CommandCategory::Editor);
    terminal.registerCommand({
        "video_export_preview",
        "Render one C09 composition preview PNG at exact timeline time",
        "video_export_preview <project-id> <timeline-us> [--out <png>] [--width N] [--height N]",
        [](const std::vector<std::string>& args) {
            if (args.size() < 2) {
                Terminal::instance().addLog("[C09] usage: video_export_preview <project-id> <timeline-us> [--out png]");
                return;
            }
            VideoPreviewOptions options;
            try { (void)std::stoll(args[1]); }
            catch (...) {
                Terminal::instance().addLog("[C09] timeline-us must be integer");
                return;
            }
            const std::int64_t timeUs = std::stoll(args[1]);
            for (std::size_t i = 2; i < args.size(); ++i) {
                if (args[i] == "--out" && i + 1 < args.size()) options.outputPath = args[++i];
                else if (args[i] == "--width" && i + 1 < args.size())
                    try { options.width = std::stoi(args[++i]); } catch (...) {}
                else if (args[i] == "--height" && i + 1 < args.size())
                    try { options.height = std::stoi(args[++i]); } catch (...) {}
            }
            nlohmann::json result;
            std::string error;
            if (!renderVideoPreview(args[0], timeUs, options, result, error)) {
                Terminal::instance().addLog("[C09] preview failed: " + error);
                return;
            }
            Terminal::instance().addLog("[C09] preview=" + result.dump());
        }}, CommandCategory::Editor);
    terminal.registerCommand({
        "video_export_preview_async",
        "Queue non-blocking C07 replay preview frame (real 3D provider) and emit queued metadata",
        "video_export_preview_async <project-id> <timeline-us> [--width N] [--height N]",
        [](const std::vector<std::string>& args) {
            if (args.size() < 2) {
                Terminal::instance().addLog("[C09] usage: video_export_preview_async <project-id> <timeline-us>");
                return;
            }
            std::int64_t timelineUs = 0;
            try { timelineUs = std::stoll(args[1]); }
            catch (...) { Terminal::instance().addLog("[C09] timeline-us invalid"); return; }
            int width = 0, height = 0;
            for (std::size_t i = 2; i < args.size(); ++i) {
                if (args[i] == "--width" && i + 1 < args.size())
                    try { width = std::stoi(args[++i]); } catch (...) {}
                else if (args[i] == "--height" && i + 1 < args.size())
                    try { height = std::stoi(args[++i]); } catch (...) {}
            }
            std::uint64_t requestId = 0;
            std::string pngPath;
            json queued;
            std::string error;
            if (!requestReplayPreviewFrame(args[0], timelineUs, width, height,
                                           requestId, pngPath, &queued, error)) {
                emitC09("creative.preview.queue_failed", "queue-failed",
                        {{"project_id", args[0]}, {"timeline_us", timelineUs},
                         {"reason_code", error.substr(0, error.find(':'))},
                         {"reason", error}}, args[0]);
                Terminal::instance().addLog("[C09] async preview failed: " + error);
                return;
            }
            queued["request_id"] = requestId;
            queued["provider"] = "replay-3d-offscreen";
            emitC09("creative.preview.queued", "queued", queued, args[0]);
            Terminal::instance().addLog("[C09] async preview queued request=" +
                                        std::to_string(requestId) + " path=" + pngPath);
        }}, CommandCategory::Editor);
    terminal.registerCommand({
        "video_export_preview_poll",
        "Poll async replay preview request (numeric id or last) and emit result metadata",
        "video_export_preview_poll <request-id|last>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog("[C09] usage: video_export_preview_poll <request-id|last>");
                return;
            }
            std::uint64_t requestId = 0;
            if (args[0] == "last") requestId = latestReplayPreviewRequestId();
            else try { requestId = std::stoull(args[0]); } catch (...) { requestId = 0; }
            json result;
            std::string error;
            if (!pollReplayPreviewFrame(requestId, result, error)) {
                emitC09("creative.preview.polled", "unknown",
                        {{"request_id", requestId}, {"ready", false}, {"ok", false},
                         {"error_code", "preview-unknown"}, {"error", error}}, "");
                Terminal::instance().addLog("[C09] async poll failed: " + error);
                return;
            }
            result["request_id"] = requestId;
            emitC09("creative.preview.polled", result.value("ok", false) ? "ready" : "pending",
                    result, result.value("project_id", std::string()));
            Terminal::instance().addLog("[C09] async poll=" + result.dump());
        }}, CommandCategory::Editor);
    terminal.registerCommand({
        "video_preview_status",
        "Show bounded latest-request-wins interactive preview scheduler status and metrics",
        "video_preview_status",
        [](const std::vector<std::string>&) {
            Terminal::instance().addLog("[C09] preview=" +
                                        previewSchedulerStatus().dump());
        }}, CommandCategory::Editor);
    terminal.registerCommand({
        "video_export_open",
        "Open the last successful export file or containing folder",
        "video_export_open <project-id> [folder|file] [--dry-run]",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog("[C09] usage: video_export_open <project-id> [folder|file] [--dry-run]");
                return;
            }
            std::string mode = "folder";
            bool dryRun = false;
            for (std::size_t i = 1; i < args.size(); ++i) {
                if (args[i] == "--dry-run") dryRun = true;
                else if (args[i] == "file" || args[i] == "folder") mode = args[i];
            }
            nlohmann::json result;
            std::string error;
            if (!openVideoExportOutput(args[0], mode, dryRun, result, error)) {
                Terminal::instance().addLog("[C09] open failed: " + error);
                return;
            }
            Terminal::instance().addLog("[C09] open=" + result.dump());
        }}, CommandCategory::Editor);
    terminal.registerCommand({
        "video_media_probe",
        "Probe media by content and emit import inventory/rejection events",
        "video_media_probe <path>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog("[C09] usage: video_media_probe <path>");
                return;
            }
            nlohmann::json inventory;
            std::string reasonCode;
            std::string error;
            if (!probeVideoMedia(args[0], inventory, reasonCode, error)) {
                Terminal::instance().addLog("[C09] media rejected code=" + reasonCode +
                                            " reason=" + error);
                return;
            }
            Terminal::instance().addLog("[C09] media=" + inventory.dump());
        }}, CommandCategory::Editor);
    terminal.registerCommand({
        "video_effect_define",
        "Register a bounded declarative effect definition from JSON (color_matrix or pipeline)",
        "video_effect_define <json>",
        [](const std::vector<std::string>& args) {
            std::string text;
            for (const auto& part : args) { if (!text.empty()) text.push_back(' '); text += part; }
            json parsed = json::parse(text, nullptr, false);
            if (parsed.is_discarded() || !parsed.is_object()) {
                Terminal::instance().addLog("[C09] effect_define requires JSON object");
                return;
            }
            ensureBuiltinEffects();
            EffectDefinition def;
            std::string error;
            if (!parseEffectDefinitionProperties(parsed, def, error) ||
                !registerPersistentEffectDefinition(def, error)) {
                Terminal::instance().addLog("[C09] effect rejected: " + error);
                return;
            }
            emitC09("creative.effect.registered", "registered",
                    {{"effect_id", def.effectId}, {"name", def.name},
                     {"kind", def.kind}, {"source", "registry"}}, def.effectId);
            Terminal::instance().addLog("[C09] effect registered=" + def.effectId);
        }}, CommandCategory::Editor);
    terminal.registerCommand({
        "video_effect_list",
        "List builtin and registered C09 effects",
        "video_effect_list",
        [](const std::vector<std::string>&) {
            std::string ids;
            for (const auto& def : listAllEffectDefinitions()) {
                if (!ids.empty()) ids += ", ";
                ids += def.effectId + "(" + def.kind + ")";
            }
            Terminal::instance().addLog("[C09] effects=" + ids);
        }}, CommandCategory::Editor);
    terminal.registerCommand({
        "video_project_package",
        "Create a portable single-file editable project package with hashed assets",
        "video_project_package <project-id> <package-path>",
        [](const std::vector<std::string>& args) {
            if (args.size() < 2) {
                Terminal::instance().addLog("[C09] usage: video_project_package <project-id> <package-path>");
                return;
            }
            nlohmann::json result;
            std::string error;
            if (!packageVideoProject(args[0], args[1], result, error)) {
                Terminal::instance().addLog("[C09] package failed: " + error);
                return;
            }
            Terminal::instance().addLog("[C09] package=" + result.dump());
        }}, CommandCategory::Editor);
    terminal.registerCommand({
        "video_project_import_package",
        "Verify and import a portable project package as an independent project",
        "video_project_import_package <package-path> <new-project-id>",
        [](const std::vector<std::string>& args) {
            if (args.size() < 2) {
                Terminal::instance().addLog("[C09] usage: video_project_import_package <package-path> <new-project-id>");
                return;
            }
            nlohmann::json result;
            std::string error;
            if (!importVideoProjectPackage(args[0], args[1], result, error)) {
                Terminal::instance().addLog("[C09] import failed: " + error);
                return;
            }
            Terminal::instance().addLog("[C09] import=" + result.dump());
        }}, CommandCategory::Editor);
    terminal.registerCommand({
        "video_project_package_verify",
        "Verify an imported package reproduces the source composition and preview pixels",
        "video_project_package_verify <source-id> <imported-id> [timeline-us]",
        [](const std::vector<std::string>& args) {
            if (args.size() < 2) {
                Terminal::instance().addLog("[C09] usage: video_project_package_verify <source> <imported> [time_us]");
                return;
            }
            std::int64_t timeUs = 1000000;
            if (args.size() >= 3) {
                try { timeUs = std::stoll(args[2]); } catch (...) {}
            }
            nlohmann::json result;
            std::string error;
            if (!verifyVideoProjectPackageRoundTrip(args[0], args[1], timeUs, result, error)) {
                Terminal::instance().addLog("[C09] package verify failed: " + error);
                return;
            }
            Terminal::instance().addLog("[C09] package_verify=" + result.dump());
        }}, CommandCategory::Editor);
    terminal.registerCommand({
        "video_c09_demo_assets",
        "Create deterministic C09 demo media fixtures under replays/c09-demo/assets",
        "video_c09_demo_assets",
        [](const std::vector<std::string>&) {
            const fs::path dir = fs::path("replays") / "c09-demo" / "assets";
            std::error_code ec;
            fs::create_directories(dir, ec);
            writeDemoReplayFixture((dir / "demo_replay.replaylog.jsonl").string());
            writeDemoWavFixture((dir / "music.wav").string());
            writeDemoImageFixtures((dir / "overlay.png").string(), (dir / "overlay.jpg").string(),
                                   (dir / "corrupt.png").string(), (dir / "corrupt.jpg").string());
            std::string error;
            writeTextFileAtomic((dir / "corrupt.wav").string(), "RIFF\x24\x00\x00\x00WAVEbad", error);
            writeTextFileAtomic((dir / "corrupt_replay.replaylog.jsonl").string(),
                                "{\"r\":\"header\",\"format\":\"mimita-replay-stream\",\"schema_version\":2}\n",
                                error);
            writeTextFileAtomic((dir / "legacy_replay.json").string(),
                                "{\"header\":{\"tickRate\":60,\"tickCount\":1},\"sceneFrames\":[{\"tick\":0}]}\n", error);
            writeTextFileAtomic((dir / "corrupt_package.json").string(),
                                "{\"package_type\":\"mimita-video-project-package\",\"schema_version\":1,\"package_hash\":\"bad\"}\n",
                                error);
            writeTextFileAtomic((dir / "unsupported.bin").string(), "not media\n", error);
            emitC09("creative.video.demo.assets_ready", "assets_ready",
                    {{"dir", fs::absolute(dir).make_preferred().string()},
                     {"png", (dir / "overlay.png").generic_string()},
                     {"jpg", (dir / "overlay.jpg").generic_string()},
                     {"wav", (dir / "music.wav").generic_string()},
                     {"replay", (dir / "demo_replay.replaylog.jsonl").generic_string()}},
                    "c09-demo");
            Terminal::instance().addLog("[C09] demo assets ready at " + dir.string());
        }}, CommandCategory::Editor);
    terminal.registerCommand({
        "video_c09_demo_compose",
        "Create a C09 demo composition/keyframes in a C01 video project",
        "video_c09_demo_compose <project-id>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog("[C09] usage: video_c09_demo_compose <project-id>");
                return;
            }
            std::string error;
            if (!createDemoProject(args[0], DemoProjectVariant::Standard, error)) {
                Terminal::instance().addLog("[C09] demo compose failed: " + error);
                return;
            }
            Terminal::instance().addLog("[C09] demo composed project=" + args[0]);
        }}, CommandCategory::Editor);
    terminal.registerCommand({
        "video_c09_missing_project",
        "Create a C09 demo project with a missing media reference for failure proof",
        "video_c09_missing_project <project-id>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog("[C09] usage: video_c09_missing_project <project-id>");
                return;
            }
            std::string error;
            if (!createDemoProject(args[0], DemoProjectVariant::MissingMedia, error)) {
                Terminal::instance().addLog("[C09] missing project failed: " + error);
                return;
            }
            Terminal::instance().addLog("[C09] missing media project=" + args[0]);
        }}, CommandCategory::Editor);
    terminal.registerCommand({
        "video_c09_demo_remap",
        "Create a C09 demo project with C04 half-speed source-time remap for verification",
        "video_c09_demo_remap <project-id>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog("[C09] usage: video_c09_demo_remap <project-id>");
                return;
            }
            std::string error;
            if (!createDemoProject(args[0], DemoProjectVariant::Remap, error)) {
                Terminal::instance().addLog("[C09] remap project failed: " + error);
                return;
            }
            Terminal::instance().addLog("[C09] remap project=" + args[0]);
        }}, CommandCategory::Editor);
    terminal.registerCommand({
        "video_c09_bad_replay_project",
        "Create a C09 project referencing unsupported legacy replay JSON for explicit provider failure proof",
        "video_c09_bad_replay_project <project-id>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog("[C09] usage: video_c09_bad_replay_project <project-id>");
                return;
            }
            std::string error;
            if (!createDemoProject(args[0], DemoProjectVariant::BadReplay, error)) {
                Terminal::instance().addLog("[C09] bad replay project failed: " + error);
                return;
            }
            Terminal::instance().addLog("[C09] bad replay project=" + args[0]);
        }}, CommandCategory::Editor);
    terminal.registerCommand({
        "video_c09_perf_project",
        "Create the C09 4s 1920x1080@60fps real-3D export performance project",
        "video_c09_perf_project <project-id>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog("[C09] usage: video_c09_perf_project <project-id>");
                return;
            }
            std::string error;
            writeDemoReplayFixture("replays/c09-demo/assets/demo_replay_perf.replaylog.jsonl", 180);
            if (!createDemoProject(args[0], DemoProjectVariant::Performance1080p60, error)) {
                Terminal::instance().addLog("[C09] perf project failed: " + error);
                return;
            }
            Terminal::instance().addLog("[C09] perf project=" + args[0]);
        }}, CommandCategory::Editor);
    terminal.registerCommand({
        "video_c09_demo_cleanup",
        "Remove C09 demo fixtures/exports/packages (never other projects)",
        "video_c09_demo_cleanup",
        [](const std::vector<std::string>&) {
            std::error_code ec;
            fs::remove_all(fs::path("replays") / "c09-demo", ec);
            fs::remove_all(fs::path("replays") / "exports" / "c09-demo", ec);
            fs::remove_all(fs::path("replays") / "c09-packages", ec);
            Terminal::instance().addLog("[C09] demo output cleaned");
        }}, CommandCategory::Editor);
}

} // namespace MimitaCreative
