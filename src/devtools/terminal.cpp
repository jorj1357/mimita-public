#include "terminal.h"
#include "npc/npc-spawn-config.h"
#include "luau/capability-registry.h"
#include "npc/npc.h"
#include "game/resident-state-module.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <sstream>
#include <filesystem>
#include <fstream>
#include <chrono>
#include <ctime>
#include <stdexcept>
#include <windows.h>
#include <nlohmann/json.hpp>

#include "devtools/dev-config.h"
#include "devtools/dev-overlay.h"
#include "devtools/account-config.h"
#include "gui/ui-text-input.h"
#include "input/input-commands.h"
#include "replay/replay.h"
#include "entities/player.h"
#include "terminal/terminal-state.h"
#include "game/spawn-override.h"
#include "network/server.h"
#include "debug/structured-log.h"
#include "devtools/scenario-recorder.h"
#include "network/multiplayer-context.h"

namespace {

constexpr const char* COMMAND_ALIASES_PATH = "config/command-aliases.json";
constexpr int MAX_COMMAND_ALIAS_DEPTH = 16;

std::string trimCommandText(std::string text)
{
    const size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return {};
    const size_t last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

// issue-eb1310e3795e: command evidence must stay inside the host 16 KB log
// payload while preserving command name and correlation fields. Keep short
// arguments verbatim and summarize oversized ones deterministically.
nlohmann::json boundedTerminalArguments(const std::vector<std::string>& args)
{
    constexpr size_t kMaxArgChars = 256;
    constexpr size_t kMaxTotalChars = 4096;
    nlohmann::json out = nlohmann::json::array();
    size_t used = 0;
    for (const std::string& arg : args)
    {
        if (arg.size() <= kMaxArgChars && used + arg.size() <= kMaxTotalChars)
        {
            out.push_back(arg);
            used += arg.size();
            continue;
        }
        uint64_t hash = 1469598103934665603ull;
        for (unsigned char c : arg)
        {
            hash ^= static_cast<uint64_t>(c);
            hash *= 1099511628211ull;
        }
        char summary[160];
        std::snprintf(summary, sizeof(summary),
                      "<omitted %zu bytes fnv1a64=%016llx>",
                      arg.size(), static_cast<unsigned long long>(hash));
        const std::string text(summary);
        out.push_back(text);
        used += text.size();
    }
    return out;
}

uint32_t gNextBookmarkNumber = 1;

struct RuntimeTickSnapshot {
    uint64_t clientTick = 0;
    uint32_t serverTick = 0;
    const char* serverTickSource = "unavailable";
};

RuntimeTickSnapshot captureRuntimeTicks()
{
    RuntimeTickSnapshot snapshot;
    snapshot.clientTick = mimita::game::playerPtr() ? mimita::game::playerPtr()->movementSimulationTick : 0;
    if (mimita::game::mpContextPtr()) {
        snapshot.serverTick = mimita::game::mpContextPtr()->latestServerTick;
        snapshot.serverTickSource = mimita::game::mpContextPtr()->active
            ? "latest_received_server_tick" : "disconnected_context";
    }
    return snapshot;
}

std::string currentExecutablePath()
{
    char path[MAX_PATH]{};
    const DWORD length = GetModuleFileNameA(nullptr, path, MAX_PATH);
    return length > 0 ? std::string(path, length) : std::string("(unknown)");
}

uint64_t processUptimeMs()
{
    FILETIME creation{}, exitTime{}, kernelTime{}, userTime{};
    if (!GetProcessTimes(GetCurrentProcess(), &creation, &exitTime,
                         &kernelTime, &userTime))
        return 0;

    FILETIME now{};
    GetSystemTimeAsFileTime(&now);
    ULARGE_INTEGER start{};
    start.LowPart = creation.dwLowDateTime;
    start.HighPart = creation.dwHighDateTime;
    ULARGE_INTEGER current{};
    current.LowPart = now.dwLowDateTime;
    current.HighPart = now.dwHighDateTime;
    return current.QuadPart > start.QuadPart
        ? (current.QuadPart - start.QuadPart) / 10000ull : 0;
}

std::string bookmarkIso8601Now()
{
    const std::time_t now = std::time(nullptr);
    std::tm utc{};
#ifdef _WIN32
    gmtime_s(&utc, &now);
#else
    gmtime_r(&now, &utc);
#endif
    char buffer[32]{};
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", &utc);
    return buffer;
}

void createBookmark()
{
    const uint32_t bookmarkNumber = gNextBookmarkNumber++;
    const std::string isoTime = bookmarkIso8601Now();
    const RuntimeTickSnapshot ticks = captureRuntimeTicks();
    const uint64_t clientTick = ticks.clientTick;
    const uint32_t serverTick = ticks.serverTick;

    ScenarioRecorder& recorder = ScenarioRecorder::instance();
    const std::string scenarioId = recorder.active() ? recorder.scenarioId() : "";
    const uint32_t frame = recorder.active() ? recorder.frames() : 0;
    const std::string journalPath = StructuredLogger::instance().eventsPath();
    const bool recording = recorder.active();

    nlohmann::json fields = {
        {"bookmark_number", bookmarkNumber},
        {"scenario_id", scenarioId},
        {"frame", frame},
        {"recording_active", recording},
        {"client_tick", clientTick},
        {"server_tick", serverTick},
        {"server_tick_source", ticks.serverTickSource},
        {"iso8601_time", isoTime},
        {"journal_path", journalPath},
        {"pinned", false}
    };
    if (recording)
        fields["pinned"] = StructuredLogger::instance().pinCurrentRun(
            scenarioId, bookmarkNumber);
    StructuredLogger::instance().writeEventChecked(
        StructuredCategory::General,
        StructuredLevel::Important,
        "bookmark.created",
        scenarioId.empty() ? "manual-bookmark" : scenarioId,
        recording ? "bookmark linked to the active scenario recording"
                  : "manual bookmark created without an active recording",
        static_cast<uint32_t>(clientTick),
        fields,
        __FILE__, __LINE__, __FUNCTION__);

    if (recording && MP_CONTEXT.active)
    {
        MimitaNet::mpSendServerCommand(
            MP_CONTEXT,
            "scenario_server_bookmark " + std::to_string(bookmarkNumber) +
                " " + std::to_string(clientTick));
    }

    DevOverlay::instance().showNotification(
        recording
            ? "Bookmark " + std::to_string(bookmarkNumber) +
                " saved for scenario " + scenarioId +
                " (frame " + std::to_string(frame) +
                ", server tick " + std::to_string(serverTick) + ")"
            : "Bookmark " + std::to_string(bookmarkNumber) +
                " saved (no active scenario)",
        6.0f);
}

void printVersionInfo()
{
    const RuntimeTickSnapshot ticks = captureRuntimeTicks();
    const std::string exePath = currentExecutablePath();
    const std::string eventsPath = StructuredLogger::instance().eventsPath();
    const std::string runId = StructuredLogger::instance().runId();

    const char* roleEnv = std::getenv("MIMITA_PROCESS_ROLE");
    const std::string processRole = roleEnv && *roleEnv ? roleEnv : "client";
    auto& terminal = Terminal::instance();
    terminal.addLog("[VERSIONINFO] process=" +
                    processRole +
                    " pid=" + std::to_string(GetCurrentProcessId()) +
                    " run_id=" + (runId.empty() ? "(none)" : runId) +
                    " uptime_ms=" + std::to_string(processUptimeMs()));
    terminal.addLog("[VERSIONINFO] exe=" + exePath);
    terminal.addLog("[VERSIONINFO] events_jsonl=" +
                    (eventsPath.empty() ? "(not initialized)" : eventsPath));
    terminal.addLog("[VERSIONINFO] client_tick=" + std::to_string(ticks.clientTick) +
                    " server_tick=" + std::to_string(ticks.serverTick) +
                    " server_tick_source=" + ticks.serverTickSource);
    terminal.addLog("[VERSIONINFO] room=" +
                    (mimita::game::mpContextPtr() && !mimita::game::mpContextPtr()->currentRoomCode.empty()
                        ? mimita::game::mpContextPtr()->currentRoomCode : "(none)") +
                    " server=" +
                    (mimita::game::mpContextPtr() && !mimita::game::mpContextPtr()->serverName.empty()
                        ? mimita::game::mpContextPtr()->serverName : "(none)"));

    StructuredLogger::instance().writeEvent(
        StructuredCategory::General,
        StructuredLevel::Important,
        "versioninfo.executed",
        "runtime-identity",
        "versioninfo command executed",
        static_cast<uint32_t>(ticks.clientTick),
        nlohmann::json{
            {"exe_path", exePath},
            {"events_jsonl", eventsPath},
            {"run_id", runId},
            {"pid", GetCurrentProcessId()},
            {"uptime_ms", processUptimeMs()},
            {"client_tick", ticks.clientTick},
            {"server_tick", ticks.serverTick},
            {"server_tick_source", ticks.serverTickSource},
            {"hot_dll_loaded", false},
            {"hot_generation", 0}
        },
        __FILE__, __LINE__, __FUNCTION__);
}

} // namespace

Terminal& Terminal::instance() {
    static Terminal t;
    return t;
}

void Terminal::init(GLFWwindow* window) {
    mWindow = window;
    mTextState = new UITextInputState();
    addLog("[TERMINAL] initialized. type 'help' for commands.");

    registerTerminalBuiltins();

    registerTerminalBuiltins();

    registerCommand({
        "bookmark",
        "Save an exact client/server tick bookmark and optional detail",
        "bookmark",
        [](const std::vector<std::string>& args) {
            (void)args;
            createBookmark();
        },
        "2026-09-29",
        CommandCategory::Debug
    });

    registerCommand({
        "versioninfo",
        "Print the running EXE, process, ticks, hot state, and JSONL path",
        "versioninfo",
        [](const std::vector<std::string>& args) {
            (void)args;
            printVersionInfo();
        },
        "2026-09-29",
        CommandCategory::Debug
    });

    registerCommand({
        "npc_spawn_legacy",
        "Legacy NPC spawn position command",
        "npc_spawn_legacy [cursor|<x> <y> <z>] [difficulty]",
        [](const std::vector<std::string>& args) {
            extern void QueueNpcSpawnCommand(const std::vector<std::string>& args);
            QueueNpcSpawnCommand(args);
        }
    });

    registerCommand({
        "npc_spawn_training",
        "Spawn a training NPC",
        "npc_spawn_training [cursor|<x> <y> <z>] [difficulty]",
        [](const std::vector<std::string>& args) {
            extern void QueueNpcTrainingSpawnCommand(const std::vector<std::string>& args);
            QueueNpcTrainingSpawnCommand(args);
        }
    });

    registerCommand({
        "npc_spawn_training_mode",
        "Set training NPC mode: 0=idle, 1=flee, 2=attack",
        "npc_spawn_training_mode <0|1|2>",
        [](const std::vector<std::string>& args) {
            extern int gNpcTrainingMode;
            if (args.empty()) {
                Terminal::instance().addLog("Current training mode: " + std::to_string(gNpcTrainingMode));
                return;
            }
            int mode = std::clamp(std::stoi(args[0]), 0, 2);
            gNpcTrainingMode = mode;
            Terminal::instance().addLog("Training mode set to " + std::to_string(mode));
        }
    });

    registerCommand({
        "npc_training_health",
        "Set training NPC health (applies to future spawns)",
        "npc_training_health <number>",
        [](const std::vector<std::string>& args) {
            extern int gNpcTrainingHealth;
            if (args.empty()) {
                Terminal::instance().addLog("Current training health: " + std::to_string(gNpcTrainingHealth));
                return;
            }
            int hp = std::max(1, std::stoi(args[0]));
            gNpcTrainingHealth = hp;
            Terminal::instance().addLog("Training health set to " + std::to_string(hp));
        }
    });

    registerCommand({
        "npc_spawnpoint",
        "Set the global NPC spawn point",
        "npc_spawnpoint <x> <y> <z>",
        [](const std::vector<std::string>& args) {
            if (args.size() < 3) {
                Terminal::instance().addLog(
                    "Current spawn point: (" +
                    std::to_string(npcSpawnPoint.x) + ", " +
                    std::to_string(npcSpawnPoint.y) + ", " +
                    std::to_string(npcSpawnPoint.z) + ")");
                return;
            }
            npcSpawnPoint.x = std::stof(args[0]);
            npcSpawnPoint.y = std::stof(args[1]);
            npcSpawnPoint.z = std::stof(args[2]);
            Terminal::instance().addLog(
                "[NPC] Spawn point set to (" +
                std::to_string(npcSpawnPoint.x) + ", " +
                std::to_string(npcSpawnPoint.y) + ", " +
                std::to_string(npcSpawnPoint.z) + ")");
        }
    });

    registerCommand({
        "setspawn_set",
        "HOST ONLY — set the server-authoritative spawn position (for ALL players and NPCs) to where you're standing now",
        "setspawn_set",
        [](const std::vector<std::string>& args) {
            (void)args;
            if (!(::mimita::game::mpContextPtr() && ::mimita::game::mpContextPtr()->active) && MimitaNet::isServerHost())
            {
                auto& o = MimitaNet::serverGameOverrides();
                o.spawnOverridePosition = THE_PLAYER.pos;
                o.spawnOverrideEnabled = true;
                Terminal::instance().addLog("[SETSPAWN] set to (" +
                    std::to_string(o.spawnOverridePosition.x) + " " +
                    std::to_string(o.spawnOverridePosition.y) + " " +
                    std::to_string(o.spawnOverridePosition.z) + ") — every player and NPC spawns here.");
                return;
            }
            if (::mimita::game::mpContextPtr() && ::mimita::game::mpContextPtr()->active)
            {
                // Send multiple times — idempotent command, safe to duplicate.
                // Under packet loss (badconn), one copy out of many survives.
                for (int i = 0; i < 5; ++i)
                    MimitaNet::mpSendServerCommand(*::mimita::game::mpContextPtr(), "setspawn_set");
                Terminal::instance().addLog("[SETSPAWN] Sent to server (host only) — uses your current position.");
                return;
            }
            Terminal::instance().addLog("[SETSPAWN] HOST ONLY — run this on the server host (or while connected to your own server).");
        }
    });
    registerCommand({
        "setspawn",
        "HOST ONLY — enable/disable the server spawn override. setspawn 1 = use the set position, setspawn 0 = default spawn points",
        "setspawn <0|1>",
        [](const std::vector<std::string>& args) {
            if (!(::mimita::game::mpContextPtr() && ::mimita::game::mpContextPtr()->active) && MimitaNet::isServerHost())
            {
                if (args.empty()) {
                    auto& o = MimitaNet::serverGameOverrides();
                    Terminal::instance().addLog("[SETSPAWN] enabled=" + std::to_string((int)o.spawnOverrideEnabled) +
                        " position=(" + std::to_string(o.spawnOverridePosition.x) + " " +
                        std::to_string(o.spawnOverridePosition.y) + " " +
                        std::to_string(o.spawnOverridePosition.z) + ")");
                    return;
                }
                bool on = args[0] == "1";
                MimitaNet::serverGameOverrides().spawnOverrideEnabled = on;
                Terminal::instance().addLog(on ? "[SETSPAWN] enabled — all entities spawn at the set position"
                                              : "[SETSPAWN] disabled — using default spawn points");
                return;
            }
            if (::mimita::game::mpContextPtr() && ::mimita::game::mpContextPtr()->active)
            {
                if (args.empty())
                {
                    Terminal::instance().addLog("[SETSPAWN] Usage: setspawn <0|1>");
                    return;
                }
                const std::string cmd = std::string("setspawn ") + (args[0] == "1" ? "1" : "0");
                // Send multiple times — idempotent command, safe to duplicate.
                // Under packet loss (badconn), one copy out of many survives.
                for (int i = 0; i < 3; ++i)
                    MimitaNet::mpSendServerCommand(*::mimita::game::mpContextPtr(), cmd);
                Terminal::instance().addLog("[SETSPAWN] Sent to server (host only).");
                return;
            }
            Terminal::instance().addLog("[SETSPAWN] HOST ONLY — run this on the server host (or while connected to your own server).");
        }
    });

    registerCommand({
        "spawnoverride_set",
        "Set spawn override to current position",
        "spawnoverride_set [<x> <y> <z>]",
        [](const std::vector<std::string>& args) {
            if (args.size() >= 3) {
                glm::vec3 pos(std::stof(args[0]), std::stof(args[1]), std::stof(args[2]));
                setSpawnOverridePosition(pos);
                Terminal::instance().addLog("[SPAWN OVERRIDE] set to (" + args[0] + " " + args[1] + " " + args[2] + ")");
            } else {
                glm::vec3 pos = THE_PLAYER.pos;
                setSpawnOverridePosition(pos);
                Terminal::instance().addLog("[SPAWN OVERRIDE] set to (" +
                    std::to_string(pos.x) + " " + std::to_string(pos.y) + " " + std::to_string(pos.z) + ")");
            }
        }
    });
    registerCommand({
        "spawnoverride",
        "Enable or disable spawn override",
        "spawnoverride <0|1>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                auto& o = getSpawnOverride();
                Terminal::instance().addLog("[SPAWN OVERRIDE] enabled=" + std::to_string((int)o.enabled) +
                    " position=(" + std::to_string(o.position.x) + " " +
                    std::to_string(o.position.y) + " " + std::to_string(o.position.z) + ")");
                return;
            }
            bool on = args[0] == "1";
            setSpawnOverrideEnabled(on);
            Terminal::instance().addLog(on ? "[SPAWN OVERRIDE] enabled" : "[SPAWN OVERRIDE] disabled");
        }
    });
    registerCommand({
        "spawnoverride_info",
        "Show current spawn override state",
        "spawnoverride_info",
        [](const std::vector<std::string>&) {
            auto& o = getSpawnOverride();
            Terminal::instance().addLog("[SPAWN OVERRIDE] enabled=" + std::to_string((int)o.enabled));
            Terminal::instance().addLog("[SPAWN OVERRIDE] position=(" +
                std::to_string(o.position.x) + " " + std::to_string(o.position.y) + " " + std::to_string(o.position.z) + ")");
        }
    });

    registerCommand({
        "account",
        "Show current account and config",
        "account",
        [](const std::vector<std::string>&) {
            Terminal::instance().addLog("Account: default");
            Terminal::instance().addLog("Config: config/accounts/default.json");
        }
    });

    registerCommand({
        "config.save",
        "Save current binds to account config",
        "config.save [account_name]",
        [](const std::vector<std::string>& args) {
            std::string account = args.empty() ? "default" : args[0];
            extern bool SaveAccountConfig(const std::string& account);
            if (SaveAccountConfig(account)) {
                Terminal::instance().addLog("[OK] Config saved for account: " + account);
            } else {
                Terminal::instance().addLog("[ERROR] Failed to save config");
            }
        }
    });

    registerCommand({
        "config.load",
        "Load binds from account config",
        "config.load <account_name>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog("[ERROR] Usage: config.load <account_name>");
                return;
            }
            extern bool LoadAccountConfig(const std::string& account);
            if (LoadAccountConfig(args[0])) {
                Terminal::instance().addLog("[OK] Config loaded for account: " + args[0]);
                DevOverlay::instance().showNotification("Config loaded: " + args[0], 3.0f);
            } else {
                Terminal::instance().addLog("[ERROR] Failed to load config");
            }
        }
    });


}

void Terminal::toggle() {
    mOpen = !mOpen;
    InputCommandSystem::instance().setKeyboardEnabled(!mOpen);
    if (mOpen) {
        if (mTextState) {
            mTextState->value.clear();
            mTextState->cursorPos = 0;
            mTextState->selectionStart = -1;
        }
        mHistoryIndex = -1;
        mHistorySavedLine.clear();
        mScrollOffset = 0;
        mTabCycleIndex = -1;
        printf("[TERMINAL] opened\n");
    } else {
        printf("[TERMINAL] closed\n");
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important,
        mOpen ? "terminal.opened" : "terminal.closed", "terminal",
        mOpen ? "terminal opened by input owner" : "terminal closed by input owner",
        0, nlohmann::json{{"open", mOpen}}, __FILE__, __LINE__, __FUNCTION__);
}

// Greedy word wrap to `columns` characters, breaking at spaces when possible and
// hard-splitting a word that is longer than a whole line. Keeps the scrollback
// one visual line per entry so scroll offsets stay line-based.
static void wrapTerminalLine(const std::string& text, int columns,
                             std::vector<std::string>& out)
{
    if (columns < 8) columns = 8;
    const size_t n = text.size();
    size_t start = 0;
    while (start < n)
    {
        const size_t remaining = n - start;
        if ((int)remaining <= columns)
        {
            out.push_back(text.substr(start));
            break;
        }
        const size_t limit = start + (size_t)columns;
        size_t breakAt = std::string::npos;
        for (size_t k = limit; k > start; --k)
            if (text[k] == ' ') { breakAt = k; break; }
        if (breakAt == std::string::npos || breakAt == start)
        {
            out.push_back(text.substr(start, (size_t)columns));
            start += (size_t)columns;
        }
        else
        {
            out.push_back(text.substr(start, breakAt - start));
            start = breakAt + 1;
        }
        while (start < n && text[start] == ' ')
            ++start;
    }
}

void Terminal::addLog(const std::string& text) {
    // Split multi-line strings into separate entries so each entry is exactly one
    // visual line, then word-wrap each line to the current terminal width.
    std::vector<std::string> wrapped;
    size_t pos = 0, next;
    while ((next = text.find('\n', pos)) != std::string::npos) {
        std::string line = text.substr(pos, next - pos);
        if (!line.empty())
            wrapTerminalLine(line, mWrapColumns, wrapped);
        pos = next + 1;
    }
    if (pos < text.size())
        wrapTerminalLine(text.substr(pos), mWrapColumns, wrapped);

    const int added = (int)wrapped.size();
    for (std::string& line : wrapped)
        mScrollback.push_back(std::move(line));
    if ((int)mScrollback.size() > MAX_SCROLLBACK)
        mScrollback.erase(mScrollback.begin(), mScrollback.begin() + ((int)mScrollback.size() - MAX_SCROLLBACK));
    if (mScrollOffset > 0)
        mScrollOffset = std::min(mScrollOffset + added, std::max(0, (int)mScrollback.size() - 1));
}

void Terminal::addHistory(const std::string& input) {
    if (input.empty())
        return;
    std::string historyEntry = input;
    std::istringstream historyParser(trimCommandText(input));
    std::string historyCommand;
    historyParser >> historyCommand;
    if (historyCommand == "adminadmin")
        historyEntry = "adminadmin <redacted>";
    if (!mHistory.empty() && mHistory.back() == historyEntry)
        return;
    mHistory.push_back(std::move(historyEntry));
    if ((int)mHistory.size() > MAX_HISTORY)
        mHistory.erase(mHistory.begin());
    mHistoryIndex = -1;
}

void Terminal::startExportPicker() {
    mExportPickerReplays.clear();
    mExportPickerIndex = 0;
    mExportPickerScroll = 0;

    std::vector<std::string> paths;
    std::error_code ec;
    const std::filesystem::path baseDir = "replays";
    if (std::filesystem::exists(baseDir, ec)) {
        for (const auto& entry : std::filesystem::recursive_directory_iterator(baseDir, ec)) {
            if (ec || !entry.is_regular_file()) continue;
            const std::string name = entry.path().filename().string();
            if (name.find("-validation") != std::string::npos) continue;
            if ((name.size() > 5 && name.rfind(".json") == name.size() - 5) ||
                (name.size() > 11 && name.rfind(".mclip.json") == name.size() - 11)) {
                paths.push_back(entry.path().string());
            }
        }
    }

    // Sort by modified time ascending (oldest first)
    std::sort(paths.begin(), paths.end(), [](const std::string& a, const std::string& b) {
        return std::filesystem::last_write_time(a) < std::filesystem::last_write_time(b);
    });

    for (const std::string& p : paths) {
        ReplayPickerEntry e;
        e.path = p;
        e.filename = std::filesystem::path(p).filename().string();
        e.fileSize = std::filesystem::file_size(p, ec);

        // Try to load clip info for tick count
        ReplayClip clip;
        if (clip.load(p)) {
            e.tickCount = clip.header.tickCount;
            e.durationSec = (double)e.tickCount / 60.0;
        }

        // Format date
        auto ft = std::filesystem::last_write_time(p, ec);
        if (!ec) {
            auto sft = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
                ft - std::filesystem::file_time_type::clock::now() + std::chrono::system_clock::now());
            std::time_t t = std::chrono::system_clock::to_time_t(sft);
            std::tm tm{};
#ifdef _WIN32
            localtime_s(&tm, &t);
#else
            localtime_r(&t, &tm);
#endif
            char buf[32];
            std::strftime(buf, sizeof(buf), "%m/%d/%Y %I:%M %p", &tm);
            e.dateStr = buf;
        }

        mExportPickerReplays.push_back(e);
    }

    addLog("[REPLAY PICKER] found " + std::to_string(mExportPickerReplays.size()) + " replays");
    if (!mExportPickerReplays.empty())
        mExportPickerIndex = (int)mExportPickerReplays.size() - 1; // start at newest
    mExportPickerActive = true;
    mExportPickerScroll = std::max(0, (int)mExportPickerReplays.size() - 20);
}

void Terminal::closeExportPicker() {
    mExportPickerActive = false;
    mExportPickerReplays.clear();
    mExportPickerIndex = 0;
    mExportPickerScroll = 0;
}

void Terminal::executeCurrent() {
    std::string input = mTextState ? mTextState->value : "";
    addLog("] " + input);
    addHistory(input);

    if (hasPendingInput()) {
        // Interactive prompts must receive an empty Enter as a valid answer;
        // do not discard it through the normal empty-command path.
        execute(input);
    } else {
        execute(input);
    }

    if (mTextState) {
        mTextState->value.clear();
        mTextState->cursorPos = 0;
        mTextState->selectionStart = -1;
    }
    mHistoryIndex = -1;
    mHistorySavedLine.clear();
    mTabCycleIndex = -1;
}

void Terminal::requestInput(const std::string& prompt,
                            std::function<void(const std::string&)> callback)
{
    mPendingPrompt = prompt;
    mPendingCallback = std::move(callback);
}

void Terminal::pollCommandAliases()
{
    std::error_code ec;
    const auto writeTime = std::filesystem::last_write_time(COMMAND_ALIASES_PATH, ec);
    if (ec)
    {
        if (!mCommandAliasesLoaded)
        {
            mCommandAliasesLoaded = true;
            mCommandAliases.clear();
            addLog("[ALIASES] no config found: " + std::string(COMMAND_ALIASES_PATH));
        }
        return;
    }
    if (mCommandAliasesLoaded && writeTime == mCommandAliasesLastWrite)
        return;

    std::unordered_map<std::string, std::string> nextAliases;
    try
    {
        std::ifstream file(COMMAND_ALIASES_PATH);
        nlohmann::json root = nlohmann::json::parse(file, nullptr, true, true);
        if (!root.is_object() || !root.contains("aliases") || !root["aliases"].is_object())
            throw std::runtime_error("expected an object named 'aliases'");

        for (const auto& [name, value] : root["aliases"].items())
        {
            if (name.empty() || name.find_first_of(" \t\r\n;") != std::string::npos)
                throw std::runtime_error("alias names must be one command token: '" + name + "'");
            if (!value.is_string())
                throw std::runtime_error("alias '" + name + "' must map to a string");
            const std::string target = trimCommandText(value.get<std::string>());
            if (target.empty())
                throw std::runtime_error("alias '" + name + "' cannot be empty");
            if (mCommands.find(name) != mCommands.end())
            {
                addLog("[ALIASES] ignored '" + name + "': a real command already owns that name");
                continue;
            }
            nextAliases[name] = target;
        }
    }
    catch (const std::exception& e)
    {
        addLog("[ALIASES] keeping previous config; " + std::string(COMMAND_ALIASES_PATH) +
               ": " + e.what());
        mCommandAliasesLoaded = true;
        mCommandAliasesLastWrite = writeTime;
        return;
    }

    mCommandAliases = std::move(nextAliases);
    mCommandAliasesLoaded = true;
    mCommandAliasesLastWrite = writeTime;
    mCacheDirty = true;
    addLog("[ALIASES] loaded " + std::to_string(mCommandAliases.size()) +
           " alias(es) from " + COMMAND_ALIASES_PATH);
}

void Terminal::execute(const std::string& input)
{
    const std::string requestId = mCurrentRequestId;
    executeWithRequestId(input, requestId);
}

bool Terminal::invokeRegisteredCommand(const std::string& name,
                                       const std::vector<std::string>& args)
{
    auto it = mCommands.find(name);
    if (it == mCommands.end())
        return false;
    it->second.fn(args);
    return true;
}

void Terminal::executeWithRequestId(const std::string& input, const std::string& requestId)
{
    const std::string previousRequestId = mCurrentRequestId;
    mCurrentRequestId = requestId;
    pollCommandAliases();
    executeInternal(input, 0);
    mCurrentRequestId = previousRequestId;
}

std::string Terminal::resolveCommandAlias(const std::string& input)
{
    pollCommandAliases();
    std::string text = trimCommandText(input);
    for (int depth = 0; depth < MAX_COMMAND_ALIAS_DEPTH; ++depth)
    {
        std::istringstream stream(text);
        std::string name;
        stream >> name;
        const auto aliasIt = mCommandAliases.find(name);
        if (aliasIt == mCommandAliases.end())
            break;
        std::string typedArgs;
        std::getline(stream, typedArgs);
        text = trimCommandText(aliasIt->second + typedArgs);
    }
    return text;
}

void Terminal::executeInternal(const std::string& input, int aliasDepth) {
    // Pending interactive prompt: route the raw line to the callback instead
    // of running it as a command.
    if (mPendingCallback)
    {
        std::string answer = input;
        // Trim surrounding whitespace.
        size_t first = answer.find_first_not_of(" \t");
        size_t last = answer.find_last_not_of(" \t");
        if (first == std::string::npos)
            answer.clear();
        else
            answer = answer.substr(first, last - first + 1);

        auto callback = std::move(mPendingCallback);
        mPendingCallback = nullptr;
        mPendingPrompt.clear();
        callback(answer);
        return;
    }

    size_t chainStart = 0;
    while (true)
    {
        const size_t chainEnd = input.find(';', chainStart);
        const std::string part = trimCommandText(input.substr(
            chainStart, chainEnd == std::string::npos ? std::string::npos : chainEnd - chainStart));
        if (!part.empty())
        {
            std::istringstream aliasStream(part);
            std::string aliasName;
            aliasStream >> aliasName;
            const auto aliasIt = mCommandAliases.find(aliasName);
            if (aliasIt != mCommandAliases.end())
            {
                if (aliasDepth >= MAX_COMMAND_ALIAS_DEPTH)
                {
                    addLog("[ALIASES] expansion limit reached; possible alias cycle at '" + aliasName + "'");
                    return;
                }
                std::string typedArgs;
                std::getline(aliasStream, typedArgs);
                executeInternal(trimCommandText(aliasIt->second + typedArgs), aliasDepth + 1);
            }
            else
            {
                std::istringstream iss(part);
                std::string cmdName;
                iss >> cmdName;
                std::vector<std::string> args;
                std::string arg;
                while (iss >> arg)
                    args.push_back(arg);

                const RuntimeTickSnapshot commandTicks = captureRuntimeTicks();
                const bool recordCommandEvidence = !mCurrentRequestId.empty();
                if (recordCommandEvidence)
                {
                    const std::vector<std::string> safeArgs =
                        cmdName == "adminadmin"
                            ? std::vector<std::string>{"<redacted>"}
                            : args;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::General,
                        StructuredLevel::Important,
                        "terminal.command.received",
                        mCurrentRequestId,
                        "terminal command entered command registry",
                        static_cast<uint32_t>(commandTicks.clientTick),
                        {{"request_id", mCurrentRequestId},
                         {"command", cmdName},
                         {"arguments", boundedTerminalArguments(safeArgs)},
                         {"client_tick", commandTicks.clientTick}},
                        __FILE__, __LINE__, __func__);
                }

                const bool isWeaponSlotCommand =
                    cmdName.rfind("equipslot", 0) == 0;
                if (isWeaponSlotCommand) {
                    std::string argumentText;
                    for (const std::string& value : args) {
                        if (!argumentText.empty()) argumentText += " ";
                        argumentText += value;
                    }
                    const RuntimeTickSnapshot ticks = captureRuntimeTicks();
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Weapons,
                        StructuredLevel::Important,
                        "terminal.command.dispatch",
                        "terminal-command-" + std::to_string(ticks.clientTick),
                        "weapon_slot_command_received",
                        static_cast<uint32_t>(ticks.clientTick),
                        {
                            {"command", cmdName},
                            {"arguments", argumentText}
                        },
                        __FILE__,
                        __LINE__,
                        __func__);
                }

                auto it = mCommands.find(cmdName);
                if (it == mCommands.end()) {
                    if (recordCommandEvidence)
                    {
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::General,
                            StructuredLevel::Important,
                            "terminal.command.unknown",
                            mCurrentRequestId,
                            "terminal command was not registered",
                            static_cast<uint32_t>(commandTicks.clientTick),
                            {{"request_id", mCurrentRequestId},
                             {"command", cmdName},
                             {"build_command_line", "client"}},
                            __FILE__, __LINE__, __func__);
                    }
                    addLog("[ERROR] unknown command: " + cmdName);
                    addLog("type 'help' for a list of commands");
                    return;
                }

                if (recordCommandEvidence)
                {
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::General,
                        StructuredLevel::Important,
                        "terminal.command.resolved",
                        mCurrentRequestId,
                        "terminal command handler resolved",
                        static_cast<uint32_t>(commandTicks.clientTick),
                        {{"request_id", mCurrentRequestId},
                         {"command", cmdName},
                         {"arguments", boundedTerminalArguments(args)},
                         {"client_tick", commandTicks.clientTick}},
                        __FILE__, __LINE__, __func__);
                }

                try {
                    it->second.fn(args);
                    if (recordCommandEvidence)
                    {
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::General,
                            StructuredLevel::Important,
                            "terminal.command.completed",
                            mCurrentRequestId,
                            "terminal command handler returned",
                            static_cast<uint32_t>(captureRuntimeTicks().clientTick),
                            {{"request_id", mCurrentRequestId},
                             {"command", cmdName},
                             {"success", true}},
                            __FILE__, __LINE__, __func__);
                    }
                } catch (const std::exception& e) {
                    char buf[256];
                    snprintf(buf, sizeof(buf), "[ERROR] %s: %s", cmdName.c_str(), e.what());
                    addLog(buf);
                    if (recordCommandEvidence)
                    {
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::General,
                            StructuredLevel::Important,
                            "terminal.command.completed",
                            mCurrentRequestId,
                            "terminal command handler threw",
                            static_cast<uint32_t>(captureRuntimeTicks().clientTick),
                            {{"request_id", mCurrentRequestId},
                             {"command", cmdName},
                             {"success", false},
                             {"error", e.what()}},
                            __FILE__, __LINE__, __func__);
                    }
                }
            }
        }
        if (chainEnd == std::string::npos)
            break;
        chainStart = chainEnd + 1;
    }
}

namespace {
std::string defaultConsoleCapabilityPermission(const std::string&)
{
    // Discovery subcommands declare explicit metadata; every other console
    // command is local-console-only unless it opts in.
    return "console.local";
}

std::vector<std::string> parseConsoleUsageArgs(const std::string& usage)
{
    std::vector<std::string> out;
    std::istringstream stream(usage);
    std::string token;
    bool first = true;
    while (stream >> token)
    {
        if (first)
        {
            first = false;
            continue;
        }
        while (!token.empty() && (token.front() == '<' || token.front() == '[' ||
                                  token.front() == '(' || token.front() == '{'))
            token.erase(token.begin());
        while (!token.empty() && (token.back() == '>' || token.back() == ']' ||
                                  token.back() == ')' || token.back() == '}'))
            token.pop_back();
        if (!token.empty())
            out.push_back(token);
    }
    return out;
}

void notifyCapabilityRegistry(const ConsoleCommand& cmd)
{
    CapabilityRegistry::Capability capability;
    capability.name = cmd.name;
    const std::size_t dot = cmd.name.find('.');
    capability.namespaceName = "console";
    if (dot != std::string::npos && dot > 0)
        capability.namespaceName = cmd.name.substr(0, dot);
    capability.kind = "console";
    capability.sourceLocation = cmd.sourceLocation.empty()
        ? std::string("src/devtools/terminal.cpp") : cmd.sourceLocation;
    capability.owner = cmd.owner.empty()
        ? std::string("Terminal::registerCommand -> ") + categoryName(cmd.category)
        : cmd.owner;
    capability.description = cmd.description.empty()
        ? std::string("Console command ") + cmd.name : cmd.description;
    for (const std::string& arg : parseConsoleUsageArgs(cmd.usage))
    {
        CapabilityRegistry::ArgumentInfo info;
        info.name = arg;
        info.type = "string";
        info.required = true;
        info.defaultValue.clear();
        capability.args.push_back(info);
    }
    capability.returnType = "console output (void)";
    capability.permission = cmd.permission.empty()
        ? defaultConsoleCapabilityPermission(cmd.name) : cmd.permission;
    capability.sideEffects = cmd.sideEffects.empty()
        ? std::string("local console output/state") : cmd.sideEffects;
    capability.reversibility = cmd.reversibility.empty()
        ? std::string("nontransactional") : cmd.reversibility;
    capability.persistentState = cmd.persistentState;
    capability.emittedEvents = cmd.emittedEvents.empty()
        ? std::vector<std::string>{"terminal.command.received",
                                   "terminal.command.resolved",
                                   "terminal.command.completed"}
        : cmd.emittedEvents;
    capability.example = cmd.example.empty()
        ? (cmd.usage.empty() ? cmd.name : cmd.usage) : cmd.example;
    capability.contexts = cmd.contexts.empty()
        ? std::vector<std::string>{cmd.remoteSafe ? "console" : "console"}
        : cmd.contexts;
    if (cmd.remoteSafe &&
        std::find(capability.contexts.begin(), capability.contexts.end(), "remote") ==
            capability.contexts.end())
        capability.contexts.push_back("remote");
    capability.contextLabel.clear();
    for (const std::string& context : capability.contexts)
    {
        if (!capability.contextLabel.empty())
            capability.contextLabel += "+";
        capability.contextLabel += context;
    }
    capability.remoteSafe = cmd.remoteSafe;
    capability.usage = cmd.usage;
    capability.category = categoryName(cmd.category);
    capability.aliases = cmd.aliases;
    capability.dateAdded = cmd.dateAdded;
    CapabilityRegistry::registerConsoleCapability(capability);
}
} // namespace

void Terminal::registerCommand(const ConsoleCommand& cmd) {
    if (mCommands.find(cmd.name) != mCommands.end()) {
        std::string msg = "[DUPLICATE COMMAND] " + cmd.name;
        addLog(msg);
        printf("%s\n", msg.c_str());
        return;
    }
    mCommands[cmd.name] = cmd;
    mRegistrationOrder.push_back(cmd.name);
    mCacheDirty = true;
    notifyCapabilityRegistry(mCommands[cmd.name]);
    for (const std::string& alias : cmd.aliases)
    {
        ConsoleCommand a = cmd;
        a.name = alias;
        a.aliases.clear();
        mCommands[alias] = a;
        mRegistrationOrder.push_back(alias);
    }
}

void Terminal::registerCommand(const ConsoleCommand& cmd, const std::string& dateAdded) {
    if (mCommands.find(cmd.name) != mCommands.end()) {
        addLog("[DUPLICATE COMMAND] " + cmd.name);
        return;
    }
    mCommands[cmd.name] = cmd;
    mCommands[cmd.name].dateAdded = dateAdded;
    mRegistrationOrder.push_back(cmd.name);
    mCacheDirty = true;
    notifyCapabilityRegistry(mCommands[cmd.name]);
    for (const std::string& alias : cmd.aliases)
    {
        ConsoleCommand a = cmd;
        a.name = alias;
        a.aliases.clear();
        a.dateAdded = dateAdded;
        mCommands[alias] = a;
        mRegistrationOrder.push_back(alias);
    }
}

void Terminal::registerCommand(const ConsoleCommand& cmd, CommandCategory category) {
    if (mCommands.find(cmd.name) != mCommands.end()) {
        addLog("[DUPLICATE COMMAND] " + cmd.name);
        return;
    }
    mCommands[cmd.name] = cmd;
    mCommands[cmd.name].category = category;
    mRegistrationOrder.push_back(cmd.name);
    mCacheDirty = true;
    notifyCapabilityRegistry(mCommands[cmd.name]);
    for (const std::string& alias : cmd.aliases)
    {
        ConsoleCommand a = cmd;
        a.name = alias;
        a.aliases.clear();
        a.category = category;
        mCommands[alias] = a;
        mRegistrationOrder.push_back(alias);
    }
}

UITextInputState* Terminal::textState() { return mTextState; }
const UITextInputState* Terminal::textState() const { return mTextState; }

void Terminal::registerCommand(const ConsoleCommand& cmd, const std::string& dateAdded, CommandCategory category) {
    if (mCommands.find(cmd.name) != mCommands.end()) {
        addLog("[DUPLICATE COMMAND] " + cmd.name);
        return;
    }
    mCommands[cmd.name] = cmd;
    mCommands[cmd.name].dateAdded = dateAdded;
    mCommands[cmd.name].category = category;
    mRegistrationOrder.push_back(cmd.name);
    mCacheDirty = true;
    notifyCapabilityRegistry(mCommands[cmd.name]);
    for (const std::string& alias : cmd.aliases)
    {
        ConsoleCommand a = cmd;
        a.name = alias;
        a.aliases.clear();
        a.dateAdded = dateAdded;
        a.category = category;
        mCommands[alias] = a;
        mRegistrationOrder.push_back(alias);
    }
}
