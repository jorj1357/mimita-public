#include "update/update-client.h"

#include "config/runtime-paths.h"
#include "debug/structured-log.h"
#include "gui/ui-system.h"

#include <GLFW/glfw3.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <initializer_list>
#include <string>
#include <vector>

namespace UpdateClient {
namespace {

std::string getEnvString(const char* name)
{
    const char* value = std::getenv(name);
    return value && *value ? std::string(value) : std::string();
}

std::string lowerCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

bool jsonString(const nlohmann::json& doc, const char* key, std::string& out)
{
    if (!doc.is_object() || !doc.contains(key)) return false;
    const auto& value = doc[key];
    if (!value.is_string()) return false;
    out = value.get<std::string>();
    return true;
}

std::string jsonStringOr(const nlohmann::json& doc, const char* key,
                         const std::string& fallback = std::string())
{
    std::string out;
    return jsonString(doc, key, out) ? out : fallback;
}

bool jsonInteger(const nlohmann::json& doc, const char* key, long long& out)
{
    if (!doc.is_object() || !doc.contains(key)) return false;
    const auto& value = doc[key];
    if (value.is_number_integer()) {
        out = value.get<long long>();
        return true;
    }
    if (value.is_number_unsigned()) {
        out = static_cast<long long>(value.get<unsigned long long>());
        return true;
    }
    if (value.is_number_float()) {
        out = static_cast<long long>(value.get<double>());
        return true;
    }
    if (value.is_string()) {
        try {
            out = std::stoll(value.get<std::string>());
            return true;
        } catch (...) {
            return false;
        }
    }
    return false;
}

void parseNotes(const nlohmann::json& doc, const char* key,
                std::vector<std::string>& out)
{
    out.clear();
    if (!doc.is_object() || !doc.contains(key)) return;
    const auto& value = doc[key];
    if (value.is_array()) {
        for (const auto& entry : value) {
            if (entry.is_string()) {
                out.push_back(entry.get<std::string>());
            } else if (entry.is_object()) {
                std::string text;
                if (jsonString(entry, "text", text) || jsonString(entry, "message", text))
                    out.push_back(text);
            }
        }
    } else if (value.is_string()) {
        const std::string text = value.get<std::string>();
        std::size_t start = 0;
        while (start <= text.size()) {
            std::size_t end = text.find('\n', start);
            if (end == std::string::npos) end = text.size();
            std::string line = text.substr(start, end - start);
            while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
                line.pop_back();
            if (!line.empty()) out.push_back(std::move(line));
            if (end == text.size()) break;
            start = end + 1;
        }
    }
}

std::string parsePublisher(const nlohmann::json& doc)
{
    if (!doc.is_object() || !doc.contains("publisher")) return {};
    const auto& value = doc["publisher"];
    if (value.is_string()) return value.get<std::string>();
    if (value.is_object()) {
        std::string out;
        if (jsonString(value, "login", out) && !out.empty()) return out;
        if (jsonString(value, "provider", out) && !out.empty()) return out;
        if (jsonString(value, "id", out) && !out.empty()) return out;
    }
    return {};
}

BuildInfo parseBuildInfoDocument(const nlohmann::json& doc)
{
    BuildInfo info;
    if (!doc.is_object()) return info;
    info.available = true;
    info.channel = jsonStringOr(doc, "channel");
    info.buildId = jsonStringOr(doc, "build_id");
    if (!jsonString(doc, "build_time", info.buildTime))
        if (!jsonString(doc, "build_utc", info.buildTime))
            info.buildTime = jsonStringOr(doc, "built_at");
    info.commit = jsonStringOr(doc, "commit");
    info.publisher = parsePublisher(doc);
    parseNotes(doc, "notes", info.notes);

    long long sequence = 0;
    if (jsonInteger(doc, "installed_sequence", sequence) ||
        jsonInteger(doc, "sequence", sequence) ||
        jsonInteger(doc, "channel_sequence", sequence)) {
        info.hasInstalledSequence = true;
        info.installedSequence = sequence;
    }

    if (jsonInteger(doc, "latest_sequence", sequence)) {
        info.hasLatestSequence = true;
        info.latestSequence = sequence;
    }
    info.latestBuildId = jsonStringOr(doc, "latest_build_id");
    if (info.latestBuildId.empty())
        info.latestBuildId = jsonStringOr(doc, "available_build_id");
    info.latestChannel = jsonStringOr(doc, "latest_channel");

    for (const char* nestedKey : {"available", "latest"}) {
        if (!doc.contains(nestedKey) || !doc[nestedKey].is_object()) continue;
        const auto& nested = doc[nestedKey];
        if (!info.hasLatestSequence) {
            long long nestedSeq = 0;
            if (jsonInteger(nested, "channel_sequence", nestedSeq) ||
                jsonInteger(nested, "sequence", nestedSeq) ||
                jsonInteger(nested, "installed_sequence", nestedSeq)) {
                info.hasLatestSequence = true;
                info.latestSequence = nestedSeq;
            }
        }
        if (info.latestBuildId.empty())
            info.latestBuildId = jsonStringOr(nested, "build_id");
        if (info.latestChannel.empty())
            info.latestChannel = jsonStringOr(nested, "channel");
    }
    // The launcher omits latest_channel when the feed belongs to the installed
    // channel; assume the installed channel unless explicitly different.
    if (info.latestChannel.empty()) info.latestChannel = info.channel;
    return info;
}

UpdateState parseUpdateStateDocument(const nlohmann::json& doc)
{
    UpdateState state;
    if (!doc.is_object()) return state;
    state.valid = true;
    state.state = lowerCopy(jsonStringOr(doc, "state"));
    state.buildId = jsonStringOr(doc, "build_id");
    state.channel = jsonStringOr(doc, "channel");
    state.message = jsonStringOr(doc, "message");
    parseNotes(doc, "notes", state.notes);
    return state;
}

// Process-lifetime module state.
BuildInfo gBuildInfo;
std::string gBuildInfoPath;
bool gBuildInfoExists = false;
std::filesystem::file_time_type gBuildInfoMtime{};

UpdateState gState;
std::string gDismissedBuildId;
std::string gAcceptedBuildId;
std::string gExitSentBuildId;
std::string gPromptedLoggedBuildId;
std::string gDeferredLoggedBuildId;
bool gSafeToRestart = false;
bool gStartupReadyWritten = false;
int gStartupReadyAttempts = 0;
bool gMainMenuProgressLogged = false;
uint64_t gClientTick = 0;

void logDistributionEvent(const char* eventName, const std::string& reason,
                          const nlohmann::json& extra = nlohmann::json::object())
{
    nlohmann::json fields = extra;
    if (gState.valid) {
        if (!gState.channel.empty() && !fields.contains("channel"))
            fields["channel"] = gState.channel;
        if (!gState.buildId.empty() && !fields.contains("build_id"))
            fields["build_id"] = gState.buildId;
    }
    if (!fields.contains("client_tick"))
        fields["client_tick"] = gClientTick;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        eventName, "updater", reason,
        static_cast<uint32_t>(gClientTick), fields,
        __FILE__, __LINE__, __func__);
}

std::string effectiveState()
{
    if (!gState.valid) return {};
    // Optimistically show staging after J until the launcher advances the
    // state file, so repeated J presses do not duplicate the accept command.
    if (!gAcceptedBuildId.empty() && gAcceptedBuildId == gState.buildId &&
        (gState.state == "available" || gState.state == "failed")) {
        return "staging";
    }
    return gState.state;
}

bool isPromptState(const std::string& state)
{
    return state == "available" || state == "staging" ||
           state == "staged" || state == "failed";
}

std::string sanitizePromptText(const std::string& input, std::size_t maxChars)
{
    std::string out;
    out.reserve(std::min(input.size(), maxChars));
    bool lastSpace = true;
    for (unsigned char c : input) {
        if (c == '\t' || c == '\n' || c == '\r') c = ' ';
        if (c < 0x20 || c > 0x7e) continue;
        if (c == ' ') {
            if (lastSpace) continue;
            lastSpace = true;
        } else {
            lastSpace = false;
        }
        out.push_back(static_cast<char>(c));
        if (out.size() > maxChars) break;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    if (out.size() > maxChars) {
        if (maxChars > 3) out.resize(maxChars - 3);
        out += "...";
    }
    return out;
}

void writeStartupReadyIfNeeded()
{
    if (gStartupReadyWritten) return;
    const std::string readyPath = getEnvString("MIMITA_STARTUP_READY");
    if (readyPath.empty()) return;
    const std::string token = getEnvString("MIMITA_HANDSHAKE_TOKEN");
    std::string buildId = buildInfo().buildId;
    if (buildId.empty()) buildId = getEnvString("MIMITA_BUILD_ID");

    nlohmann::json doc = {
        {"token", token},
        {"build_id", buildId}
    };
    std::string text = doc.dump();
    text.push_back('\n');
    std::string error;
    if (!MimitaPaths::writeTextAtomic(readyPath, text, &error)) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Errors,
            "distribution.startup.ready_write_failed", "updater",
            "could not write startup-ready handshake", 0,
            nlohmann::json{{"path", readyPath}, {"error", error}},
            __FILE__, __LINE__, __func__);
        return;
    }
    gStartupReadyWritten = true;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        "distribution.startup.ready", "updater",
        "first main-menu frame rendered; startup ready reported", 0,
        nlohmann::json{{"build_id", buildId},
                       {"token_present", !token.empty()}},
        __FILE__, __LINE__, __func__);
}

void evaluateStagedRestart()
{
    if (!isPromptActive()) return;
    const std::string effective = effectiveState();
    if (effective == "available") {
        if (gPromptedLoggedBuildId != gState.buildId) {
            gPromptedLoggedBuildId = gState.buildId;
            logDistributionEvent("distribution.update.prompted",
                                 "a newer published build is available");
        }
    }
    if (effective != "staged") return;
    if (gSafeToRestart) {
        if (gExitSentBuildId == gState.buildId) return;
        if (writeCommand("exit", gState.buildId)) {
            gExitSentBuildId = gState.buildId;
            logDistributionEvent("distribution.update.restart_requested",
                                 "staged update safe to activate after normal exit");
        }
        return;
    }
    if (gDeferredLoggedBuildId != gState.buildId) {
        gDeferredLoggedBuildId = gState.buildId;
        logDistributionEvent("distribution.update.restart_deferred",
                             "staged update deferred while not on the main menu",
                             nlohmann::json{{"reason", "main_menu_not_safe"}});
    }
}

void pollState()
{
    const std::string path = getEnvString("MIMITA_UPDATE_STATE");
    if (path.empty()) {
        gState = UpdateState{};
        return;
    }
    std::string text;
    UpdateState next;
    if (MimitaPaths::readText(path, text) && !text.empty()) {
        try {
            next = parseUpdateStateDocument(nlohmann::json::parse(text));
        } catch (const std::exception&) {
            next = UpdateState{};
        }
    }

    const std::string previousState = gState.state;
    const std::string previousBuildId = gState.buildId;
    if (next.buildId != previousBuildId) {
        gExitSentBuildId.clear();
        gPromptedLoggedBuildId.clear();
        gDeferredLoggedBuildId.clear();
        gAcceptedBuildId.clear();
    }
    if (next.state == "failed" && previousState != "failed")
        gAcceptedBuildId.clear();
    if (!isPromptState(next.state))
        gAcceptedBuildId.clear();
    gState = std::move(next);
}

}  // namespace

const BuildInfo& buildInfo()
{
    const std::string path = getEnvString("MIMITA_BUILD_INFO");
    if (path.empty()) {
        gBuildInfo = BuildInfo{};
        gBuildInfoPath.clear();
        gBuildInfoExists = false;
        return gBuildInfo;
    }

    std::error_code ec;
    const bool exists = std::filesystem::is_regular_file(path, ec) && !ec;
    std::filesystem::file_time_type mtime{};
    if (exists) {
        ec.clear();
        mtime = std::filesystem::last_write_time(path, ec);
        if (ec) {
            // Keep the existing cached value if the file is transiently
            // unavailable while being replaced.
            if (path == gBuildInfoPath && gBuildInfoExists) return gBuildInfo;
            gBuildInfo = BuildInfo{};
            gBuildInfoPath = path;
            gBuildInfoExists = false;
            return gBuildInfo;
        }
    }

    const bool changed = path != gBuildInfoPath || exists != gBuildInfoExists ||
                         (exists && mtime != gBuildInfoMtime);
    if (!changed) return gBuildInfo;

    gBuildInfoPath = path;
    gBuildInfoExists = exists;
    gBuildInfoMtime = exists ? mtime : std::filesystem::file_time_type{};
    gBuildInfo = BuildInfo{};
    if (!exists) return gBuildInfo;

    std::string text;
    if (!MimitaPaths::readText(path, text) || text.empty()) return gBuildInfo;
    try {
        gBuildInfo = parseBuildInfoDocument(nlohmann::json::parse(text));
    } catch (const std::exception&) {
        gBuildInfo = BuildInfo{};
    }
    return gBuildInfo;
}

const UpdateState& state()
{
    return gState;
}

void setMainMenuSafe(bool safe)
{
    gSafeToRestart = safe;
}

bool isPromptActive()
{
    if (!gState.valid) return false;
    if (gState.buildId.empty()) return false;
    if (gState.buildId == gDismissedBuildId) return false;
    return isPromptState(effectiveState());
}

void tick(uint64_t clientTick)
{
    gClientTick = clientTick;
    pollState();
    evaluateStagedRestart();
}

bool writeCommand(const std::string& action, const std::string& buildId)
{
    const std::string path = getEnvString("MIMITA_UPDATE_COMMAND");
    if (path.empty()) return false;
    nlohmann::json command = {
        {"action", action},
        {"build_id", buildId}
    };
    std::string text = command.dump();
    text.push_back('\n');
    std::string error;
    if (!MimitaPaths::writeTextAtomic(path, text, &error)) {
        static std::string lastFailureKey;
        const std::string failureKey = action + "|" + buildId + "|" + path + "|" + error;
        if (failureKey != lastFailureKey) {
            lastFailureKey = failureKey;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::General, StructuredLevel::Errors,
                "distribution.update.command_write_failed", "updater",
                "could not write update command file", 0,
                nlohmann::json{{"action", action}, {"build_id", buildId},
                               {"path", path}, {"error", error}},
                __FILE__, __LINE__, __func__);
        }
        return false;
    }
    return true;
}

bool handlePromptKey(int key, int action)
{
    if (action != GLFW_PRESS) return false;
    if (!isPromptActive()) return false;
    const std::string effective = effectiveState();
    if (key == GLFW_KEY_J) {
        if (effective == "available" || effective == "failed") {
            if (writeCommand("accept", gState.buildId)) {
                gAcceptedBuildId = gState.buildId;
                logDistributionEvent("distribution.update.accepted",
                                     "user accepted the update prompt",
                                     nlohmann::json{{"action", "accept"}});
            }
            return true;
        }
        if (effective == "staged") {
            if (gSafeToRestart && gExitSentBuildId != gState.buildId)
                evaluateStagedRestart();
            return true;
        }
        // staging: consume J while the prompt owns the keys.
        return true;
    }
    if (key == GLFW_KEY_K) {
        if (effective == "staged" && gExitSentBuildId == gState.buildId)
            return true;
        const bool wrote = writeCommand("dismiss", gState.buildId);
        gDismissedBuildId = gState.buildId;
        logDistributionEvent("distribution.update.dismissed",
                             "user dismissed the update prompt for this build",
                             nlohmann::json{{"command_written", wrote}});
        return true;
    }
    return false;
}

void renderPrompt()
{
    if (!isPromptActive()) return;
    const std::string effective = effectiveState();
    const std::string buildId = sanitizePromptText(gState.buildId, 48);

    std::string title;
    std::string detail;
    std::string controls;
    if (effective == "available") {
        title = "Update available: " + buildId;
        detail = !gState.message.empty()
            ? sanitizePromptText(gState.message, 92)
            : "A newer published build is available.";
        controls = "J: Download and update    K: Dismiss";
    } else if (effective == "staging") {
        title = "Update staging: " + buildId;
        detail = !gState.message.empty()
            ? sanitizePromptText(gState.message, 92)
            : "Downloading and verifying update...";
        controls = "Please wait...    K: Dismiss";
    } else if (effective == "staged") {
        title = "Update ready: " + buildId;
        if (gSafeToRestart) {
            detail = "Restarting to update...";
            controls = "The game will restart to finish updating.";
        } else {
            detail = "Restart deferred while in game or editor. Return to the main menu to update.";
            controls = "K: Dismiss";
        }
    } else {
        title = "Update failed: " + buildId;
        detail = !gState.message.empty()
            ? sanitizePromptText(gState.message, 92)
            : "The update could not be staged.";
        controls = "J: Download and update    K: Dismiss";
    }

    const float screenW = uiScreenW();
    const float screenH = uiScreenH();
    const float w = std::min(660.0f, std::max(360.0f, screenW - 40.0f));
    const float h = 168.0f;
    const float x = (screenW - w) * 0.5f;
    const float y = std::max(24.0f, std::min(96.0f, screenH * 0.09f));

    const glm::vec4 panelColor{0.02f, 0.10f, 0.12f, 0.93f};
    const glm::vec4 turquoise{0.10f, 0.78f, 0.80f, 1.0f};
    const glm::vec4 titleColor{0.82f, 1.0f, 1.0f, 1.0f};
    const glm::vec4 detailColor{0.78f, 0.95f, 0.96f, 1.0f};

    uiDrawRect({x, y, w, h}, panelColor, "update-prompt-bg");
    uiDrawRect({x, y, 6.0f, h}, turquoise, "update-prompt-accent");
    uiDrawRectOutline({x, y, w, h}, turquoise, "update-prompt-border");
    uiDrawText(title.c_str(), x + 24.0f, y + 16.0f, 0.40f, titleColor);
    uiDrawText(detail.c_str(), x + 24.0f, y + 62.0f, 0.28f, detailColor);
    uiDrawText(controls.c_str(), x + 24.0f, y + h - 42.0f, 0.30f, turquoise);
}

void notifyMainMenuFrameRendered()
{
    if (!gMainMenuProgressLogged) {
        gMainMenuProgressLogged = true;
        notifyStartupProgress("main_menu_frame", 100);
    }
    if (!gStartupReadyWritten && gStartupReadyAttempts < 3) {
        ++gStartupReadyAttempts;
        writeStartupReadyIfNeeded();
    }
}

void notifyStartupProgress(const std::string& stage, int percent)
{
    if (stage.empty()) return;
    nlohmann::json fields = {
        {"stage", stage},
        {"percent", percent},
        {"channel", buildInfo().channel},
        {"build_id", buildInfo().buildId}
    };
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        "distribution.startup.progress", "updater",
        "bounded client startup progress", 0, fields,
        __FILE__, __LINE__, __func__);
}

}  // namespace UpdateClient
