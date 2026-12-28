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
#ifdef _WIN32
#include <windows.h>
#endif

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
    state.installedBuildId = jsonStringOr(doc, "installed_build_id");
    state.candidateBuildId = jsonStringOr(doc, "candidate_build_id");
    if (state.candidateBuildId.empty()) state.candidateBuildId = state.buildId;
    state.channel = jsonStringOr(doc, "channel");
    state.message = jsonStringOr(doc, "message");
    state.reasonCode = jsonStringOr(doc, "reason_code");
    state.transferId = jsonStringOr(doc, "transfer_id");
    std::string restart = lowerCopy(jsonStringOr(doc, "restart_behavior", "ask"));
    if (restart == "ask" || restart == "next_launch" || restart == "auto_safe_menu")
        state.restartBehavior = restart;
    if (doc.is_object() && doc.contains("auto_download") && doc["auto_download"].is_boolean())
        state.autoDownload = doc["auto_download"].get<bool>();
    long long integer = 0;
    if (jsonInteger(doc, "percent", integer))
        state.percent = static_cast<int>(integer);
    if (jsonInteger(doc, "bytes_done", integer))
        state.bytesDone = integer;
    if (jsonInteger(doc, "bytes_total", integer))
        state.bytesTotal = integer;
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
std::string gDeferredLoggedKey;
std::string gRestartOfferedBuildId;
std::string gUnsafeReasons;
bool gSafeToRestart = false;
bool gStartupReadyWritten = false;
int gStartupReadyAttempts = 0;
bool gUiOpenRequested = false;
bool gLuauUiActive = false;
std::string gLastUiReportKey;
std::string gLastUiActionKey;
bool gMainMenuProgressLogged = false;
uint64_t gClientTick = 0;

void logDistributionEvent(const char* eventName, const std::string& reason,
                          const nlohmann::json& extra = nlohmann::json::object())
{
    nlohmann::json fields = extra;
    const std::string launcherSession = getEnvString("MIMITA_LAUNCHER_SESSION");
    if (!launcherSession.empty() && !fields.contains("launcher_session_id"))
        fields["launcher_session_id"] = launcherSession;
    if (gState.valid) {
        if (!gState.channel.empty() && !fields.contains("channel"))
            fields["channel"] = gState.channel;
        if (!gState.buildId.empty() && !fields.contains("build_id"))
            fields["build_id"] = gState.buildId;
        if (!gState.installedBuildId.empty() && !fields.contains("installed_build_id"))
            fields["installed_build_id"] = gState.installedBuildId;
        if (!gState.candidateBuildId.empty() && !fields.contains("candidate_build_id"))
            fields["candidate_build_id"] = gState.candidateBuildId;
    }
    if (!fields.contains("owner")) fields["owner"] = "game";
    if (!fields.contains("process_role")) fields["process_role"] = "game";
    if (!fields.contains("pid")) fields["pid"] = static_cast<unsigned long>(GetCurrentProcessId());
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

void requestRestart(const char* reason)
{
    if (gExitSentBuildId == gState.buildId) return;
    if (writeCommand("exit", gState.buildId)) {
        gExitSentBuildId = gState.buildId;
        logDistributionEvent("distribution.update.restart_requested",
                             "staged update requested a normal safe restart",
                             nlohmann::json{{"reason", reason}, {"safe", true}});
    }
}

void evaluateStagedRestart()
{
    if (!isPromptActive()) return;
    const std::string effective = effectiveState();
    if (effective == "available") {
        if (gPromptedLoggedBuildId != gState.buildId) {
            gPromptedLoggedBuildId = gState.buildId;
            logDistributionEvent("distribution.update.prompted",
                                 "a newer published build is available",
                                 nlohmann::json{{"auto_download", gState.autoDownload},
                                                {"restart_behavior", gState.restartBehavior}});
        }
    }
    if (effective != "staged") return;
    if (gSafeToRestart) {
        if (gState.restartBehavior == "next_launch") return;
        if (gRestartOfferedBuildId != gState.buildId) {
            gRestartOfferedBuildId = gState.buildId;
            logDistributionEvent("distribution.update.restart_offered",
                                 "verified update ready; safe restart available",
                                 nlohmann::json{{"safe", true},
                                                {"restart_behavior", gState.restartBehavior}});
        }
        // Default ASK never closes the game by itself; J / the Luau restart
        // button sends the request. Only explicit auto_safe_menu opts in.
        if (gState.restartBehavior == "auto_safe_menu")
            requestRestart("safe_menu_auto");
        return;
    }
    const std::string reasons = gUnsafeReasons.empty() ? "main_menu_not_safe" : gUnsafeReasons;
    const std::string key = gState.buildId + "|" + reasons;
    if (gDeferredLoggedKey != key) {
        gDeferredLoggedKey = key;
        logDistributionEvent("distribution.update.restart_deferred",
                             "staged update deferred while not safe to restart",
                             nlohmann::json{{"reason", "unsafe_state"},
                                            {"safe", false},
                                            {"safety_reasons", reasons}});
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
    if (next.buildId != previousBuildId || next.state != previousState) {
        // A new state/build must be reported by the live Luau app again before
        // the native fallback yields to it.
        if (next.buildId != previousBuildId) {
            gExitSentBuildId.clear();
            gPromptedLoggedBuildId.clear();
            gDeferredLoggedKey.clear();
            gRestartOfferedBuildId.clear();
            gAcceptedBuildId.clear();
        }
        gLuauUiActive = false;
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

void setMainMenuSafe(bool safe, const std::string& unsafeReasons)
{
    gSafeToRestart = safe;
    gUnsafeReasons = safe ? std::string() : unsafeReasons;
}

void openSettingsUi()
{
    gUiOpenRequested = true;
    logDistributionEvent("distribution.ui.settings.requested", "settings menu requested updater UI",
                         nlohmann::json{{"source", "settings_menu"}});
}

void closeSettingsUi()
{
    gUiOpenRequested = false;
    gLuauUiActive = false;
}

bool uiOpenRequested()
{
    return gUiOpenRequested;
}

void setLuauUiActive(bool active)
{
    gLuauUiActive = active;
}

bool luauUiActive()
{
    return gLuauUiActive;
}

void reportLuauUi(const std::string& phase, const std::string& detail)
{
    gLuauUiActive = true;
    const std::string state = gState.valid ? gState.state : std::string("none");
    const std::string build = gState.valid ? gState.buildId : std::string();
    const std::string key = phase + "|" + state + "|" + build + "|" + gUnsafeReasons;
    if (key == gLastUiReportKey) return;
    gLastUiReportKey = key;
    logDistributionEvent("distribution.ui.reported", "Luau updater UI rendered",
                         nlohmann::json{{"phase", phase},
                                        {"detail", detail},
                                        {"ui_state", state},
                                        {"auto_download", gState.valid ? gState.autoDownload : true},
                                        {"restart_behavior", gState.valid ? gState.restartBehavior : std::string("ask")},
                                        {"safe", gSafeToRestart},
                                        {"safety_reasons", gUnsafeReasons}});
}

void reportUiAction(const std::string& action, const std::string& detail)
{
    const std::string key = action + "|" + detail + "|" +
        (gState.valid ? gState.buildId : std::string());
    if (key == gLastUiActionKey) return;
    gLastUiActionKey = key;
    logDistributionEvent("distribution.ui.action", "Luau updater UI submitted action",
                         nlohmann::json{{"action", action}, {"detail", detail}});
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

bool writeSettingsCommand(const std::string& channel, bool autoDownload,
                          const std::string& restartBehavior)
{
    const std::string path = getEnvString("MIMITA_UPDATE_COMMAND");
    if (path.empty()) return false;
    nlohmann::json command = {
        {"action", "set_settings"},
        {"channel", channel},
        {"auto_download", autoDownload},
        {"restart_behavior", restartBehavior}
    };
    std::string text = command.dump();
    text.push_back('\n');
    std::string error;
    if (!MimitaPaths::writeTextAtomic(path, text, &error)) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Errors,
            "distribution.update.command_write_failed", "updater",
            "could not write settings command file", 0,
            nlohmann::json{{"action", "set_settings"}, {"path", path}, {"error", error}},
            __FILE__, __LINE__, __func__);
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
            if (gSafeToRestart && gExitSentBuildId != gState.buildId &&
                gState.restartBehavior != "next_launch")
                requestRestart("user_restart_button");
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
    // The live Luau updater app owns presentation when it has rendered the
    // current state. If the script is missing/failed, this native fallback
    // still draws the prompt and handles J/K.
    if (gLuauUiActive) return;
    const std::string effective = effectiveState();
    const std::string buildId = sanitizePromptText(gState.buildId, 48);

    std::string title;
    std::string detail;
    std::string controls;
    const std::string channelLabel = lowerCopy(gState.channel) == "unstable" ? "Unstable" : "Stable";
    if (effective == "available") {
        title = "New " + channelLabel + " version available: " + buildId;
        detail = !gState.message.empty()
            ? sanitizePromptText(gState.message, 92)
            : (gState.autoDownload ? "Preparing update in the background."
                                   : "Auto-download is off. J downloads this update.");
        controls = "J: Download and update    K: Dismiss";
    } else if (effective == "staging") {
        title = "Downloading " + channelLabel + " update: " + buildId;
        const int pct = gState.percent >= 0 ? std::max(0, std::min(100, gState.percent)) : -1;
        if (gState.bytesTotal > 0 && gState.bytesDone > 0) {
            const long long mbDone = gState.bytesDone / (1024 * 1024);
            const long long mbTotal = gState.bytesTotal / (1024 * 1024);
            detail = "Downloading and verifying " + std::to_string(mbDone) + " / " +
                     std::to_string(mbTotal) + " MB (" + std::to_string(pct < 0 ? 0 : pct) + "%)";
        } else {
            detail = pct >= 0 ? "Downloading and verifying update (" + std::to_string(pct) + "%)"
                              : "Downloading and verifying update...";
        }
        controls = "Gameplay continues normally.    K: Dismiss";
    } else if (effective == "staged") {
        title = "Update ready: " + buildId;
        if (!gSafeToRestart) {
            detail = "Restart deferred until multiplayer and unsaved editing are closed.";
            controls = "K: Dismiss";
        } else if (gState.restartBehavior == "next_launch") {
            detail = "Verified update will be installed automatically on next launch.";
            controls = "K: Dismiss";
        } else if (gState.restartBehavior == "auto_safe_menu") {
            detail = "Safe to restart. Restarting to finish updating...";
            controls = "The game will restart automatically.";
        } else {
            detail = "Safe to restart at the main menu.";
            controls = "J: Restart now    K: Dismiss";
        }
    } else {
        title = "Update failed: " + buildId;
        const std::string reason = gState.reasonCode.empty() ? std::string("stage_failed") : gState.reasonCode;
        detail = !gState.message.empty()
            ? sanitizePromptText(gState.message, 80) + " [" + sanitizePromptText(reason, 32) + "]"
            : "The update could not be staged (" + sanitizePromptText(reason, 40) + ").";
        controls = "J: Retry download    K: Dismiss";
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
