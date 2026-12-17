#include "gui/ui-scale.h"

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

namespace UiScale {
namespace {

constexpr const char* kConfigPath = "config/gui/ui-settings.json";
std::mutex gMutex;
std::atomic<float> gScale{1.0f};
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
            {"old_scale", oldScale},
            {"new_scale", newScale},
            {"old_percent", std::round(oldScale * 100.0f)},
            {"new_percent", std::round(newScale * 100.0f)},
            {"requested", requested},
            {"clamped", clamped},
            {"source", source ? source : "api"},
            {"persisted", persisted},
            {"config_path", kConfigPath}},
        __FILE__, __LINE__, __func__);
}

bool saveLocked(float scale, const char* source)
{
    std::error_code ec;
    const std::filesystem::path path(kConfigPath);
    if (path.has_parent_path())
        std::filesystem::create_directories(path.parent_path(), ec);
    const nlohmann::json doc = {
        {"schema_version", 1},
        {"ui_scale", scale},
        {"updated_by", source ? source : "api"}};
    const std::string temp = std::string(kConfigPath) + ".tmp";
    {
        std::ofstream out(temp, std::ios::trunc);
        if (!out.is_open()) return false;
        out << doc.dump(2) << '\n';
        if (!out.good()) return false;
    }
    std::filesystem::remove(path, ec);
    ec.clear();
    std::filesystem::rename(temp, path, ec);
    return !ec;
}

void loadOnce()
{
    if (gLoaded.load(std::memory_order_acquire)) return;
    std::lock_guard<std::mutex> lock(gMutex);
    if (gLoaded.load(std::memory_order_relaxed)) return;
    float loaded = 1.0f;
    bool found = false;
    std::ifstream input(kConfigPath);
    if (input.is_open()) {
        try {
            nlohmann::json doc;
            input >> doc;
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
    gLastSource = found ? "file" : "default";
    gScale.store(loaded, std::memory_order_release);
    gLoaded.store(true, std::memory_order_release);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Gui, StructuredLevel::Important,
        "ui.scale.loaded", "UI_SCALE",
        "global UI scale preference loaded", 0,
        nlohmann::json{
            {"scale", loaded},
            {"percent", std::round(loaded * 100.0f)},
            {"source", gLastSource},
            {"config_found", found},
            {"config_path", kConfigPath}},
        __FILE__, __LINE__, __func__);
}

}  // namespace

float current()
{
    loadOnce();
    return gScale.load(std::memory_order_acquire);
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
        {"scale", scale},
        {"percent", std::round(scale * 100.0f)},
        {"min_scale", kMinScale},
        {"max_scale", kMaxScale},
        {"config_path", kConfigPath},
        {"config_found", gConfigFound},
        {"last_source", gLastSource}};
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
