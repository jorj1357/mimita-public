#include "gui/ui-scale.h"
#include <nlohmann/json.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

#include "debug/structured-log.h"
#include "devtools/terminal.h"
#include "config/runtime-paths.h"

namespace UiScale {
namespace {

double jsonScale(float value)
{
    return std::round(static_cast<double>(value) * 100.0) / 100.0;
}

constexpr const char* kLegacyConfigPath = "config/gui/ui-settings.json";
constexpr const char* kProfileConfigRelative = "gui/ui-settings.json";
std::mutex gMutex;
std::atomic<float> gScale{1.0f};
std::atomic<float> gGeometryScale{1.0f};
std::atomic<float> gLastViewportFitRequested{-1.0f};
std::atomic<bool> gLoaded{false};
bool gConfigFound = false;
std::string gLastSource = "default";

float normalize(float value)
{
    if (!std::isfinite(value)) value = 1.0f;
    value = std::clamp(value, kMinScale, kMaxScale);
    return std::round(value * 100.0f) / 100.0f;
}

void emitChanged(float oldScale, float newScale, float requested,
                 const char* source, bool persisted)
{
    const bool clamped = std::fabs(requested - newScale) > 0.0001f;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Gui, StructuredLevel::Important,
        "ui.scale.changed", "UI_SCALE",
        "global UI scale changed live", 0,
        nlohmann::json{
            {"old_scale", jsonScale(oldScale)},
            {"new_scale", jsonScale(newScale)},
            {"old_percent", std::round(oldScale * 100.0f)},
            {"new_percent", std::round(newScale * 100.0f)},
            {"requested", jsonScale(requested)},
            {"clamped", clamped},
            {"source", source ? source : "api"},
            {"persisted", persisted},
            {"config_path", MimitaPaths::profilePath(kProfileConfigRelative)},
            {"profile_id", MimitaPaths::runtimeProfileId()}},
        __FILE__, __LINE__, __func__);
}

bool saveLocked(float scale, const char* source)
{
    const std::string path = MimitaPaths::profilePath(kProfileConfigRelative);
    const nlohmann::json doc = {
        {"schema_version", 1},
        {"ui_scale", jsonScale(scale)},
        {"updated_by", source ? source : "api"}};
    return MimitaPaths::writeTextAtomic(path, doc.dump(2) + "\n");
}

void loadOnce()
{
    if (gLoaded.load(std::memory_order_acquire)) return;
    std::lock_guard<std::mutex> lock(gMutex);
    if (gLoaded.load(std::memory_order_relaxed)) return;
    float loaded = 1.0f;
    bool found = false;
    std::string content;
    bool usedLegacy = false;
    if (MimitaPaths::readProfileOrDefault(kProfileConfigRelative,
                                          kLegacyConfigPath, content,
                                          &usedLegacy)) {
        try {
            nlohmann::json doc = nlohmann::json::parse(content);
            if (doc.is_object() && doc.contains("ui_scale") &&
                doc["ui_scale"].is_number()) {
                loaded = normalize(doc["ui_scale"].get<float>());
                found = true;
            }
        } catch (...) {
            loaded = 1.0f;
            found = false;
        }
    }
    gConfigFound = found;
    gLastSource = found ? (usedLegacy ? "legacy_file" : "file") : "default";
    gScale.store(loaded, std::memory_order_release);
    gLoaded.store(true, std::memory_order_release);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Gui, StructuredLevel::Important,
        "ui.scale.loaded", "UI_SCALE",
        "global UI scale preference loaded", 0,
        nlohmann::json{
            {"scale", jsonScale(loaded)},
            {"percent", std::round(loaded * 100.0f)},
            {"source", gLastSource},
            {"config_found", found},
            {"config_path", MimitaPaths::profilePath(kProfileConfigRelative)},
            {"legacy_path", kLegacyConfigPath},
            {"profile_id", MimitaPaths::runtimeProfileId()}},
        __FILE__, __LINE__, __func__);
}

}  // namespace

float current()
{
    loadOnce();
    return gScale.load(std::memory_order_acquire);
}

float geometryScale()
{
    loadOnce();
    return gGeometryScale.load(std::memory_order_acquire);
}

void setGeometryScale(float scale)
{
    if (!std::isfinite(scale) || scale <= 0.0f) scale = 1.0f;
    const float clamped = std::clamp(scale, kMinScale, kMaxScale);
    gGeometryScale.store(clamped, std::memory_order_release);
    if (gLoaded.load() && std::fabs(current() - clamped) > 0.0001f) {
        const float requested = current();
        const float previousWarned =
            gLastViewportFitRequested.exchange(requested, std::memory_order_acq_rel);
        if (std::fabs(previousWarned - requested) > 0.0001f) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Gui, StructuredLevel::Important,
                "ui.scale.viewport_fit", "UI_SCALE",
                "geometry scale clamped to keep fixed design canvas inside viewport",
                0,
                nlohmann::json{{"requested_scale", jsonScale(requested)},
                               {"effective_geometry_scale", jsonScale(clamped)}},
                __FILE__, __LINE__, __func__);
        }
    }
}

float set(float requested, const char* source, bool persist)
{
    loadOnce();
    float oldScale = 1.0f;
    float newScale = 1.0f;
    bool persisted = false;
    bool changed = false;
    {
        std::lock_guard<std::mutex> lock(gMutex);
        oldScale = gScale.load(std::memory_order_relaxed);
        newScale = normalize(requested);
        changed = std::fabs(newScale - oldScale) > 0.0001f;
        if (changed) {
            gScale.store(newScale, std::memory_order_release);
            gLastSource = source ? source : "api";
            if (persist) persisted = saveLocked(newScale, source);
            else persisted = true;
        } else {
            persisted = true;
        }
    }
    if (changed)
        emitChanged(oldScale, newScale, requested, source, persisted);
    return newScale;
}

float adjustWheel(double yOffset, const char* source)
{
    if (!std::isfinite(yOffset) || yOffset == 0.0)
        return current();
    const float step = static_cast<float>(std::clamp(yOffset, -3.0, 3.0)) * 0.05f;
    return set(current() + step, source, true);
}

nlohmann::json status()
{
    loadOnce();
    const float scale = gScale.load(std::memory_order_acquire);
    return {
        {"ok", true},
        {"scale", jsonScale(scale)},
        {"percent", std::round(scale * 100.0f)},
        {"min_scale", kMinScale},
        {"max_scale", kMaxScale},
        {"effective_geometry_scale", jsonScale(gGeometryScale.load(std::memory_order_acquire))},
        {"config_path", MimitaPaths::profilePath(kProfileConfigRelative)},
        {"config_found", gConfigFound},
        {"last_source", gLastSource},
        {"profile_id", MimitaPaths::runtimeProfileId()}};
}

void registerCommands()
{
    static bool registered = false;
    if (registered) return;
    registered = true;
    Terminal::instance().registerCommand({
        "ui_scale",
        "Get/set the global UI scale (50%-300%) live and persist it",
        "ui_scale [50-300|0.5-3.0|status|reset]",
        [](const std::vector<std::string>& args) {
            if (args.empty() || args[0] == "status") {
                Terminal::instance().addLog("[UI] ui_scale=" + status().dump());
                return;
            }
            if (args[0] == "reset") {
                const float result = set(1.0f, "console_reset");
                Terminal::instance().addLog(
                    "[UI] ui_scale reset=" + std::to_string(result));
                return;
            }
            std::string token = args[0];
            const bool percentSign = !token.empty() && token.back() == '%';
            if (percentSign) token.pop_back();
            double value = 0.0;
            try { value = std::stod(token); }
            catch (...) {
                Terminal::instance().addLog(
                    "[UI] usage: ui_scale [50-300|0.5-3.0|status|reset]");
                return;
            }
            float requested = 1.0f;
            if (percentSign || value > 3.0) requested = static_cast<float>(value / 100.0);
            else requested = static_cast<float>(value);
            const float actual = set(requested, "console", true);
            Terminal::instance().addLog(
                "[UI] ui_scale=" + std::to_string(actual) +
                " (" + std::to_string(static_cast<int>(std::round(actual * 100.0f))) + "%)");
        }}, CommandCategory::Editor);
}

}  // namespace UiScale
