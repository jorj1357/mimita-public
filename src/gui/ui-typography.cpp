#include "gui/ui-typography.h"
#include <nlohmann/json.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <filesystem>
#include <mutex>
#include <string>

#include "config/runtime-paths.h"
#include "debug/structured-log.h"
#include "devtools/terminal.h"
#include "gui/ui-scale.h"

namespace UiTypography {
namespace {

constexpr const char* kTrackedConfigPath = "config/gui/typography.json";
constexpr const char* kProfileRelativePath = "gui/typography.json";

std::mutex gMutex;
std::atomic<bool> gInitialized{false};
std::atomic<float> gTextScale{1.0f};
std::atomic<float> gDpiScale{1.0f};
std::atomic<float> gMinimumReadable{14.0f};
std::atomic<float> gBody{16.0f};
std::atomic<float> gLabel{16.0f};
std::atomic<float> gButton{16.0f};
std::atomic<float> gHeading{24.0f};
std::atomic<float> gSmall{14.0f};
std::mutex gFamilyMutex;
std::string gFamily = "default";
std::filesystem::file_time_type gTrackedMtime{};
std::filesystem::file_time_type gProfileMtime{};
bool gTrackedSeen = false;
bool gProfileSeen = false;
bool gLoadedOnce = false;

std::filesystem::file_time_type mtimeOf(const std::string& path, bool* exists)
{
    std::error_code ec;
    const bool regular = std::filesystem::is_regular_file(path, ec);
    if (exists) *exists = regular;
    if (!regular) return {};
    return std::filesystem::last_write_time(path, ec);
}

void applyJson(const nlohmann::json& doc)
{
    if (!doc.is_object()) throw std::runtime_error("typography root must be an object");
    if (doc.contains("text_scale")) {
        float v = doc["text_scale"].get<float>();
        if (!std::isfinite(v)) throw std::runtime_error("text_scale must be finite");
        gTextScale.store(std::clamp(v, 0.5f, 3.0f), std::memory_order_release);
    }
    const nlohmann::json& typo = doc.contains("typography") && doc["typography"].is_object()
        ? doc["typography"] : doc;
    auto readSize = [&](const char* key, std::atomic<float>& target) {
        if (!typo.contains(key)) return;
        float v = typo[key].get<float>();
        if (!std::isfinite(v)) throw std::runtime_error(std::string(key) + " must be finite");
        target.store(std::clamp(v, 8.0f, 96.0f), std::memory_order_release);
    };
    readSize("body_size", gBody);
    readSize("label_size", gLabel);
    readSize("button_size", gButton);
    readSize("heading_size", gHeading);
    readSize("small_text_size", gSmall);
    if (typo.contains("minimum_readable_size")) {
        float v = typo["minimum_readable_size"].get<float>();
        if (!std::isfinite(v)) throw std::runtime_error("minimum_readable_size must be finite");
        gMinimumReadable.store(std::clamp(v, 8.0f, 48.0f), std::memory_order_release);
    }
    if (typo.contains("font_family")) {
        std::string family = typo["font_family"].get<std::string>();
        if (family.empty()) family = "default";
        // Only the bundled bitmap family is currently registered. Unknown
        // families fall back rather than pretending another font is active.
        if (family != "default" && family != "noto-serif-cjk" &&
            family != "droid-sans") {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Gui, StructuredLevel::Important,
                "ui.typography.font_fallback", "UI_TYPOGRAPHY",
                "unsupported font family; retaining default", 0,
                nlohmann::json{{"requested", family}, {"active", "default"}},
                __FILE__, __LINE__, __func__);
            family = "default";
        }
        std::lock_guard<std::mutex> lock(gFamilyMutex);
        gFamily = family;
    }
}

bool parseFile(const std::string& path, nlohmann::json& doc, std::string& error)
{
    std::string bytes;
    if (!MimitaPaths::readText(path, bytes)) {
        error = "cannot read " + path;
        return false;
    }
    try {
        doc = nlohmann::json::parse(bytes);
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
}

bool loadAllLocked(const char* source, bool emitEvents)
{
    const std::string tracked = kTrackedConfigPath;
    const std::string profile = MimitaPaths::profilePath(kProfileRelativePath);
    bool trackedExists = false;
    bool profileExists = false;
    const auto trackedMtime = mtimeOf(tracked, &trackedExists);
    const auto profileMtime = mtimeOf(profile, &profileExists);

    // Parse into temporary copies first; only commit if every present file is
    // valid. An invalid edit keeps the last-known-good configuration active.
    float oldTextScale = gTextScale.load();
    nlohmann::json trackedDoc;
    nlohmann::json profileDoc;
    std::string error;
    if (trackedExists && !parseFile(tracked, trackedDoc, error)) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Gui, StructuredLevel::Errors,
            "ui.typography.reload.rejected", "UI_TYPOGRAPHY",
            "typography JSON invalid; retaining last-known-good", 0,
            nlohmann::json{{"path", tracked}, {"error", error}, {"source", source}},
            __FILE__, __LINE__, __func__);
        return false;
    }
    if (profileExists && !parseFile(profile, profileDoc, error)) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Gui, StructuredLevel::Errors,
            "ui.typography.reload.rejected", "UI_TYPOGRAPHY",
            "typography JSON invalid; retaining last-known-good", 0,
            nlohmann::json{{"path", profile}, {"error", error}, {"source", source}},
            __FILE__, __LINE__, __func__);
        return false;
    }
    try {
        // Reset defaults before applying the file chain so removing a key has
        // deterministic behavior across reloads.
        gTextScale.store(1.0f);
        gBody.store(16.0f); gLabel.store(16.0f); gButton.store(16.0f);
        gHeading.store(24.0f); gSmall.store(14.0f); gMinimumReadable.store(14.0f);
        { std::lock_guard<std::mutex> lock(gFamilyMutex); gFamily = "default"; }
        if (trackedExists) applyJson(trackedDoc);
        if (profileExists) applyJson(profileDoc);
    } catch (const std::exception& e) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Gui, StructuredLevel::Errors,
            "ui.typography.reload.rejected", "UI_TYPOGRAPHY",
            "typography values invalid; retaining last-known-good", 0,
            nlohmann::json{{"error", e.what()}, {"source", source}},
            __FILE__, __LINE__, __func__);
        return false;
    }
    gTrackedMtime = trackedMtime;
    gProfileMtime = profileMtime;
    gTrackedSeen = trackedExists;
    gProfileSeen = profileExists;
    gLoadedOnce = true;
    if (emitEvents) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Gui, StructuredLevel::Important,
            "ui.typography.loaded", "UI_TYPOGRAPHY",
            "typography configuration loaded", 0,
            nlohmann::json{
                {"ok", true},
                {"text_scale", gTextScale.load()},
                {"dpi_scale", gDpiScale.load()},
                {"font_family", fontFamily()},
                {"typography", {
                    {"body_size", gBody.load()},
                    {"label_size", gLabel.load()},
                    {"button_size", gButton.load()},
                    {"heading_size", gHeading.load()},
                    {"small_text_size", gSmall.load()},
                    {"minimum_readable_size", gMinimumReadable.load()}}}},
            __FILE__, __LINE__, __func__);
    }
    if (std::fabs(oldTextScale - gTextScale.load()) > 0.0001f && emitEvents)
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Gui, StructuredLevel::Important,
            "ui.typography.changed", "UI_TYPOGRAPHY",
            "text scaling changed live", 0,
            nlohmann::json{{"old_text_scale", oldTextScale},
                           {"new_text_scale", gTextScale.load()},
                           {"source", source}},
            __FILE__, __LINE__, __func__);
    return true;
}

void ensureInit()
{
    if (gInitialized.load(std::memory_order_acquire)) return;
    std::lock_guard<std::mutex> lock(gMutex);
    if (gInitialized.load(std::memory_order_relaxed)) return;
    loadAllLocked("startup", true);
    gInitialized.store(true, std::memory_order_release);
}

float roleBase(const std::string& role)
{
    if (role == "body") return gBody.load();
    if (role == "label") return gLabel.load();
    if (role == "button") return gButton.load();
    if (role == "heading") return gHeading.load();
    if (role == "small") return gSmall.load();
    return gBody.load();
}

const char* roleKey(const std::string& role)
{
    if (role == "body") return "body_size";
    if (role == "label") return "label_size";
    if (role == "button") return "button_size";
    if (role == "heading") return "heading_size";
    if (role == "small") return "small_text_size";
    return nullptr;
}

bool saveProfileOverrides(const char* source)
{
    // Emit every effective value so the profile file is self-contained and
    // future tracked-default edits cannot silently overwrite user choices.
    nlohmann::json doc = {
        {"schema_version", 1},
        {"text_scale", gTextScale.load()},
        {"updated_by", source ? source : "api"},
        {"typography", {
            {"font_family", fontFamily()},
            {"body_size", gBody.load()},
            {"label_size", gLabel.load()},
            {"button_size", gButton.load()},
            {"heading_size", gHeading.load()},
            {"small_text_size", gSmall.load()},
            {"minimum_readable_size", gMinimumReadable.load()}}}};
    const std::string path = MimitaPaths::profilePath(kProfileRelativePath);
    std::string error;
    if (!MimitaPaths::writeTextAtomic(path, doc.dump(2) + "\n", &error)) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Gui, StructuredLevel::Errors,
            "ui.typography.save.failed", "UI_TYPOGRAPHY",
            "could not persist typography override", 0,
            nlohmann::json{{"path", path}, {"error", error}},
            __FILE__, __LINE__, __func__);
        return false;
    }
    bool exists = false;
    gProfileMtime = mtimeOf(path, &exists);
    gProfileSeen = exists;
    return true;
}

}  // namespace

void init()
{
    ensureInit();
}

void pollReload()
{
    ensureInit();
    bool trackedExists = false;
    bool profileExists = false;
    const auto trackedMtime = mtimeOf(kTrackedConfigPath, &trackedExists);
    const auto profileMtime = mtimeOf(MimitaPaths::profilePath(kProfileRelativePath), &profileExists);
    if (trackedExists == gTrackedSeen && profileExists == gProfileSeen &&
        trackedMtime == gTrackedMtime && profileMtime == gProfileMtime)
        return;
    std::lock_guard<std::mutex> lock(gMutex);
    if (!loadAllLocked("file_watch", true)) {
        // Record observed mtimes so a broken file is not reparsed every frame;
        // the last-known-good values stay active until the next actual edit.
        gTrackedMtime = trackedMtime; gTrackedSeen = trackedExists;
        gProfileMtime = profileMtime; gProfileSeen = profileExists;
    }
}

nlohmann::json status()
{
    ensureInit();
    const float interfaceScale = UiScale::geometryScale();
    auto roleLinePx = [&](const char* role) {
        return 48.0f * resolveRoleScale(role, interfaceScale, 48.0f);
    };
    return {
        {"ok", true},
        {"text_scale", gTextScale.load()},
        {"dpi_scale", gDpiScale.load()},
        {"font_family", fontFamily()},
        {"typography", {
            {"body_size", gBody.load()},
            {"label_size", gLabel.load()},
            {"button_size", gButton.load()},
            {"heading_size", gHeading.load()},
            {"small_text_size", gSmall.load()},
            {"minimum_readable_size", gMinimumReadable.load()}}},
        {"resolved_line_heights_px", {
            {"legacy_0_14", 48.0f * resolveLegacyScale(0.14f, interfaceScale, 48.0f)},
            {"small", roleLinePx("small")},
            {"body", roleLinePx("body")},
            {"label", roleLinePx("label")},
            {"button", roleLinePx("button")},
            {"heading", roleLinePx("heading")}}},
        {"tracked_config_path", kTrackedConfigPath},
        {"profile_config_path", MimitaPaths::profilePath(kProfileRelativePath)},
        {"profile_id", MimitaPaths::runtimeProfileId()}};
}

float textScale() { return gTextScale.load(std::memory_order_acquire); }
float dpiScale() { return gDpiScale.load(std::memory_order_acquire); }
void setDpiScale(float scale) {
    if (!std::isfinite(scale) || scale <= 0.0f) scale = 1.0f;
    gDpiScale.store(std::clamp(scale, 0.5f, 4.0f), std::memory_order_release);
}
float minimumReadableSize() { ensureInit(); return gMinimumReadable.load(); }
std::string fontFamily() { std::lock_guard<std::mutex> lock(gFamilyMutex); return gFamily; }
float rolePixelSize(const std::string& role) { ensureInit(); return roleBase(role); }

float resolveLegacyScale(float legacyScale, float interfaceScale,
                         float lineHeightPx)
{
    ensureInit();
    if (!std::isfinite(legacyScale) || legacyScale <= 0.0f) legacyScale = 0.3f;
    if (!std::isfinite(interfaceScale) || interfaceScale <= 0.0f) interfaceScale = 1.0f;
    const float dpi = dpiScale();
    float effective = legacyScale * interfaceScale * textScale() * dpi;
    const float line = lineHeightPx > 0.0f ? lineHeightPx : 48.0f;
    const float minScale = (minimumReadableSize() * dpi) / line;
    if (effective < minScale) effective = minScale;
    return effective;
}

float resolveRoleScale(const std::string& role, float interfaceScale,
                       float lineHeightPx)
{
    ensureInit();
    if (!std::isfinite(interfaceScale) || interfaceScale <= 0.0f) interfaceScale = 1.0f;
    const float dpi = dpiScale();
    float px = roleBase(role) * interfaceScale * textScale() * dpi;
    const float floorPx = minimumReadableSize() * dpi;
    if (px < floorPx) px = floorPx;
    const float line = lineHeightPx > 0.0f ? lineHeightPx : 48.0f;
    return px / line;
}

bool setTextScale(float value, const char* source, bool persist)
{
    ensureInit();
    if (!std::isfinite(value)) return false;
    std::lock_guard<std::mutex> lock(gMutex);
    const float old = gTextScale.load();
    const float next = std::clamp(std::round(value * 100.0f) / 100.0f, 0.5f, 3.0f);
    gTextScale.store(next, std::memory_order_release);
    bool saved = true;
    if (persist) saved = saveProfileOverrides(source);
    if (std::fabs(old - next) > 0.0001f) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Gui, StructuredLevel::Important,
            "ui.typography.changed", "UI_TYPOGRAPHY",
            "text scaling changed live", 0,
            nlohmann::json{{"old_text_scale", old}, {"new_text_scale", next},
                           {"source", source ? source : "api"}, {"persisted", saved}},
            __FILE__, __LINE__, __func__);
    }
    return saved;
}

bool setRoleSize(const std::string& role, float pixels, const char* source,
                 bool persist)
{
    ensureInit();
    const char* key = roleKey(role);
    if (!key || !std::isfinite(pixels)) return false;
    pixels = std::clamp(std::round(pixels * 10.0f) / 10.0f, 8.0f, 96.0f);
    if (role == "body") gBody.store(pixels);
    else if (role == "label") gLabel.store(pixels);
    else if (role == "button") gButton.store(pixels);
    else if (role == "heading") gHeading.store(pixels);
    else if (role == "small") gSmall.store(pixels);
    const bool saved = persist ? saveProfileOverrides(source) : true;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Gui, StructuredLevel::Important,
        "ui.typography.role_changed", "UI_TYPOGRAPHY",
        "typography role size changed live", 0,
        nlohmann::json{{"role", role}, {"pixels", pixels},
                       {"source", source ? source : "api"}, {"persisted", saved}},
        __FILE__, __LINE__, __func__);
    return saved;
}

bool setFontFamily(const std::string& family, const char* source, bool persist)
{
    ensureInit();
    if (family != "default" && family != "noto-serif-cjk" &&
        family != "droid-sans") return false;
    { std::lock_guard<std::mutex> lock(gFamilyMutex); gFamily = family; }
    const bool saved = persist ? saveProfileOverrides(source) : true;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Gui, StructuredLevel::Important,
        "ui.typography.family_changed", "UI_TYPOGRAPHY",
        "font family selection changed", 0,
        nlohmann::json{{"family", family}, {"source", source ? source : "api"},
                       {"persisted", saved}},
        __FILE__, __LINE__, __func__);
    return saved;
}

bool reloadNow(const char* source)
{
    ensureInit();
    std::lock_guard<std::mutex> lock(gMutex);
    return loadAllLocked(source ? source : "console", true);
}

void registerCommands()
{
    static bool registered = false;
    if (registered) return;
    registered = true;
    Terminal::instance().registerCommand({
        "ui_typography",
        "Get/set independent typography (text scale, role sizes, font family) live",
        "ui_typography [status|metrics|reload|text_scale <0.5-3.0>|font <name>|set <body|label|button|heading|small> <px>]",
        [](const std::vector<std::string>& args) {
            if (args.empty() || args[0] == "status") {
                Terminal::instance().addLog(
                    "[UI TYPOGRAPHY] " + status().dump());
                return;
            }
            if (args[0] == "reload") {
                const bool ok = reloadNow("console");
                Terminal::instance().addLog(ok
                    ? "[UI TYPOGRAPHY] reloaded"
                    : "[UI TYPOGRAPHY] reload rejected; last-known-good retained");
                return;
            }
            if (args[0] == "metrics") {
                const nlohmann::json s = status();
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Gui, StructuredLevel::Important,
                    "ui.typography.metrics", "UI_TYPOGRAPHY",
                    "resolved typography metrics snapshot", 0, s,
                    __FILE__, __LINE__, __func__);
                Terminal::instance().addLog("[UI TYPOGRAPHY] metrics=" + s.dump());
                return;
            }
            if (args[0] == "text_scale" && args.size() >= 2) {
                try {
                    float value = std::stof(args[1]);
                    if (value > 3.0f) value /= 100.0f;
                    const bool ok = setTextScale(value, "console", true);
                    Terminal::instance().addLog(
                        std::string("[UI TYPOGRAPHY] text_scale=") +
                        std::to_string(textScale()) + (ok ? "" : " (persist failed)"));
                } catch (...) {
                    Terminal::instance().addLog("[UI TYPOGRAPHY] invalid text_scale");
                }
                return;
            }
            if (args[0] == "font" && args.size() >= 2) {
                const bool ok = setFontFamily(args[1], "console", true);
                Terminal::instance().addLog(ok
                    ? "[UI TYPOGRAPHY] font_family=" + args[1]
                    : "[UI TYPOGRAPHY] unsupported font family (supported: default, noto-serif-cjk, droid-sans)");
                return;
            }
            if (args[0] == "set" && args.size() >= 3) {
                try {
                    const bool ok = setRoleSize(args[1], std::stof(args[2]), "console", true);
                    Terminal::instance().addLog(ok
                        ? "[UI TYPOGRAPHY] " + args[1] + "_size=" + args[2]
                        : "[UI TYPOGRAPHY] usage: set <body|label|button|heading|small> <px>");
                } catch (...) {
                    Terminal::instance().addLog("[UI TYPOGRAPHY] invalid pixel size");
                }
                return;
            }
            Terminal::instance().addLog(
                "[UI TYPOGRAPHY] usage: ui_typography [status|reload|text_scale <n>|font <name>|set <role> <px>]");
        }}, CommandCategory::Editor);
}

}  // namespace UiTypography
