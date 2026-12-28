// 2026-11-13
// R-DASHBOARD-CONTAINER-01: respect agent focus policy during game initialization.
#include "game/window-bridge-module.h"
#include "game/vr-input-adapter.h"
#include "game/transport-bridge-module.h"
#include "engine/whole-game-entry.h"
#include "game/resident-state-module.h"
#include "social/discord-presence.h"
#include "social/social-client.h"
#include "input/input-router.h"

#include <new>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <exception>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>

#include <GLFW/glfw3.h>
#include <nlohmann/json.hpp>
#include "debug/structured-log.h"

#include "engine/engine.h"
#include "audio/audio.h"
#include "entities/player-avatar-animations.h"
#include "combat/weapon-json-config.h"
#include "network/server-authored-rebuild.h"
#include "duel/duel-queue.h"
#include "main-init.h"
#include "engine/engine-tick.h"
#include "network/multiplayer-context.h"
#include "perf/perf-frame.h"
#include "perf/perf-spike.h"
#include "terminal/terminal-state.h"
#include "devtools/terminal.h"

#include <vector>

namespace mimita::game {
namespace {

Engine* gWholeGameEngine = nullptr;
bool gWholeGameReady = false;
bool gFirstTickEmitted = false;
EngineFrameState gWholeGameFrameState;
std::vector<std::string> gStartupCommands;

// Rule: R-RL-SCENARIO-01 (docs/specs/vehicles/rl-freeplay-1to1.md).
// The isolated test client is game-frame-owned, so the resident host's
// --agent-command-file loop is not guaranteed to run. This bounded reader is
// the same JSONL contract on the game-owned frame path; it is inert unless
// MIMITA_GAME_AGENT_COMMAND_FILE is set by the root dev-loop.
//
// The file is polled on a worker thread, not on the render/simulation thread.
// Gen1158 handoff runs 20261210_010036/010056/010115 each froze the main thread
// for 3.7-4.7 s in a blocking `basic_ifstream::open` on this file, queued ~4 s
// of ball snapshots, and then produced a metre-scale `snap_divergence` when the
// client resumed. The command file is a test input; its I/O must never stall a
// frame. The worker only stats/reads and queues raw lines; JSON parsing and
// execution stay on the game thread.
struct AgentCommandReaderState {
    std::mutex mutex;
    std::deque<std::string> pendingLines;
    std::thread thread;
    std::atomic<bool> stop{false};
    std::string path;
    std::streamoff offset = 0;
    std::uintmax_t size = 0;
    std::filesystem::file_time_type writeTime{};
    bool initialized = false;
    bool started = false;
    // Worker-thread phase/counters for bounded stall diagnostics. The frame
    // thread watchdog reads these without taking the queue mutex.
    std::atomic<int> readerPhase{0}; // 0 idle, 1 stat, 2 open, 3 read
    std::atomic<std::uint64_t> readerPhaseStartedNs{0};
    std::atomic<std::uint64_t> readerPolls{0};
    std::atomic<std::uint64_t> readerQueuedLines{0};
    std::atomic<bool> readerOpened{false};
    std::uint64_t lastStallReportNs = 0; // frame thread only
};

AgentCommandReaderState& agentCommandReader() {
    static AgentCommandReaderState state;
    return state;
}

std::uint64_t steadyNowNs() {
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
}

const char* commandReaderPhaseName(int phase) {
    switch (phase) {
        case 1: return "stat";
        case 2: return "open";
        case 3: return "read";
        default: return "idle";
    }
}

void agentCommandReaderLoop(std::string path) {
    AgentCommandReaderState& state = agentCommandReader();
    auto lastDiagnostic = std::chrono::steady_clock::time_point{};
    auto shouldLogDiagnostic = [&lastDiagnostic]() {
        const auto now = std::chrono::steady_clock::now();
        if (lastDiagnostic.time_since_epoch().count() != 0 &&
            std::chrono::duration_cast<std::chrono::seconds>(now - lastDiagnostic).count() < 1)
            return false;
        lastDiagnostic = now;
        return true;
    };
    auto beginPhase = [&state](int phase) {
        state.readerPhaseStartedNs.store(steadyNowNs(), std::memory_order_relaxed);
        state.readerPhase.store(phase, std::memory_order_release);
    };
    auto endPhase = [&state]() {
        state.readerPhase.store(0, std::memory_order_release);
    };
    // Open the precreated queue file once and keep the handle for the run:
    // repeated CreateFile/ifstream::open calls on this file intermittently
    // block for seconds (gen1158 stack 3.7-4.7s; gen1312 run 20261216_024309
    // lost the first command after the reader thread stopped making progress).
    std::ifstream persistentFile;
    bool opened = false;
    while (!state.stop.load(std::memory_order_relaxed)) {
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
        if (!opened) {
            beginPhase(1);
            std::error_code error;
            const std::uintmax_t size = std::filesystem::file_size(path, error);
            endPhase();
            if (error) {
                if (shouldLogDiagnostic()) {
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::General, StructuredLevel::Important,
                        "dev-loop.command.reader-stat-failed", "agent-command-queue",
                        "reader could not stat queue file", 0,
                        {{"path", path}, {"error", error.message()}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
                continue;
            }
            (void)size;
            beginPhase(2);
            const std::uint64_t openStartNs = steadyNowNs();
            persistentFile.open(path, std::ios::binary);
            const double openMs =
                static_cast<double>(steadyNowNs() - openStartNs) / 1000000.0;
            endPhase();
            if (!persistentFile.is_open()) {
                if (shouldLogDiagnostic()) {
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::General, StructuredLevel::Important,
                        "dev-loop.command.reader-open-failed", "agent-command-queue",
                        "reader could not open queue file", 0,
                        {{"path", path}, {"open_ms", openMs}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
                continue;
            }
            opened = true;
            state.readerOpened.store(true, std::memory_order_release);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::General, StructuredLevel::Important,
                "dev-loop.command.reader-opened", "agent-command-queue",
                "game-owned reader opened persistent queue handle", 0,
                {{"path", path}, {"open_ms", openMs},
                 {"slow_open", openMs > 250.0}},
                __FILE__, __LINE__, __FUNCTION__);
        }
        beginPhase(3);
        persistentFile.clear();
        persistentFile.seekg(state.offset, std::ios::beg);
        if (!persistentFile.good()) {
            endPhase();
            persistentFile.close();
            opened = false;
            state.readerOpened.store(false, std::memory_order_release);
            continue;
        }
        std::string data;
        char chunk[4096];
        while (persistentFile.read(chunk, sizeof(chunk)) ||
               persistentFile.gcount() > 0) {
            data.append(chunk, static_cast<std::size_t>(persistentFile.gcount()));
        }
        const bool readBad = persistentFile.bad();
        endPhase();
        if (readBad) {
            persistentFile.close();
            opened = false;
            state.readerOpened.store(false, std::memory_order_release);
            continue;
        }
        state.readerPolls.fetch_add(1, std::memory_order_relaxed);
        if (data.empty()) continue;
        // Consume only complete LF-terminated records and leave any partial
        // trailing record at the previous offset for the next poll.
        std::size_t queuedCount = 0;
        std::vector<std::string> queuedIds;
        const std::size_t bytesRead = data.size();
        std::uint64_t offsetAfter = 0;
        const std::uint64_t cursorBefore = static_cast<std::uint64_t>(state.offset);
        {
            std::lock_guard<std::mutex> lock(state.mutex);
            std::size_t consumed = 0;
            while (consumed < data.size()) {
                const std::size_t newline = data.find('\n', consumed);
                if (newline == std::string::npos) break;
                std::string line = data.substr(consumed, newline - consumed);
                consumed = newline + 1;
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (line.empty()) continue;
                const std::string marker = "\"request_id\":\"";
                const std::size_t markerPos = line.find(marker);
                if (markerPos != std::string::npos) {
                    const std::size_t start = markerPos + marker.size();
                    const std::size_t end = line.find('"', start);
                    if (end != std::string::npos && queuedIds.size() < 8)
                        queuedIds.push_back(line.substr(start, end - start));
                }
                state.pendingLines.push_back(std::move(line));
                ++queuedCount;
            }
            state.offset += static_cast<std::streamoff>(consumed);
            offsetAfter = static_cast<std::uint64_t>(state.offset);
        }
        if (queuedCount > 0) {
            state.readerQueuedLines.fetch_add(queuedCount, std::memory_order_relaxed);
            StructuredLogger::instance().writeEvent(
                StructuredCategory::General, StructuredLevel::Important,
                "dev-loop.command.reader-observed",
                queuedIds.empty() ? "agent-command-queue" : queuedIds[0],
                "game-owned reader consumed complete queued command records", 0,
                {{"path", path}, {"count", queuedCount}, {"request_ids", queuedIds},
                 {"bytes_read", bytesRead}, {"offset_before", cursorBefore},
                 {"offset_after", offsetAfter}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }
    if (persistentFile.is_open())
        persistentFile.close();
    state.readerPhase.store(0, std::memory_order_release);
    state.readerPhaseStartedNs.store(0, std::memory_order_relaxed);
    state.readerOpened.store(false, std::memory_order_release);
}

void shutdownAgentCommandReader() {
    AgentCommandReaderState& state = agentCommandReader();
    state.stop.store(true, std::memory_order_relaxed);
    if (state.thread.joinable())
        state.thread.join();
    // Allow a same-module re-initialization to start a worker again while
    // preserving the queue offset so already-consumed commands are not replayed.
    state.started = false;
    state.stop.store(false, std::memory_order_relaxed);
    state.readerPhase.store(0, std::memory_order_release);
    state.readerPhaseStartedNs.store(0, std::memory_order_relaxed);
    state.readerOpened.store(false, std::memory_order_release);
}

void executeAgentCommandFile() {
    const char* path = std::getenv("MIMITA_GAME_AGENT_COMMAND_FILE");
    if (!path || !*path)
        return;
    AgentCommandReaderState& state = agentCommandReader();
    if (!state.started) {
        state.started = true;
        if (state.path != path) {
            state.path = path;
            state.offset = 0;
            std::lock_guard<std::mutex> lock(state.mutex);
            state.pendingLines.clear();
        }
        state.thread = std::thread(agentCommandReaderLoop, state.path);
    }
    {
        const int phase = state.readerPhase.load(std::memory_order_acquire);
        const std::uint64_t phaseStart =
            state.readerPhaseStartedNs.load(std::memory_order_relaxed);
        const std::uint64_t nowNs = steadyNowNs();
        if (phase != 0 && phaseStart != 0 && nowNs > phaseStart) {
            const std::uint64_t stalledNs = nowNs - phaseStart;
            if (stalledNs >= 1000000000ULL &&
                (state.lastStallReportNs == 0 ||
                 nowNs - state.lastStallReportNs >= 1000000000ULL)) {
                state.lastStallReportNs = nowNs;
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::General, StructuredLevel::Important,
                    "dev-loop.command.reader-stalled", "agent-command-queue",
                    "game-owned reader thread is blocked in file operation", 0,
                    {{"path", path}, {"phase", commandReaderPhaseName(phase)},
                     {"stalled_ms", static_cast<double>(stalledNs) / 1000000.0},
                     {"opened", state.readerOpened.load(std::memory_order_acquire)},
                     {"polls", state.readerPolls.load(std::memory_order_relaxed)},
                     {"queued_lines",
                      state.readerQueuedLines.load(std::memory_order_relaxed)}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
    }
    std::deque<std::string> lines;
    {
        std::lock_guard<std::mutex> lock(state.mutex);
        lines.swap(state.pendingLines);
    }
    for (const std::string& line : lines) {
        try {
            const nlohmann::json request = nlohmann::json::parse(line);
            const std::string command = request.value("command", "");
            if (command.empty())
                continue;
            const std::string requestId = request.value("request_id", "");
            StructuredLogger::instance().writeEvent(
                StructuredCategory::General, StructuredLevel::Important,
                "dev-loop.command.delivered", requestId,
                "game-owned frame consumed queued agent command", 0,
                {{"command", command},
                 {"scenario_id", request.value("scenario_id", "")},
                 {"source", "game_command_file"}},
                __FILE__, __LINE__, __func__);
            Terminal::instance().executeWithRequestId(command, requestId);
        } catch (const std::exception& error) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::General, StructuredLevel::Errors,
                "dev-loop.command.invalid", "game-command-file",
                "game-owned command file JSON parse failed", 0,
                {{"path", path}, {"error", error.what()}},
                __FILE__, __LINE__, __func__);
        }
    }
}

void executePendingStartupCommands() {
    if (gStartupCommands.empty()) {
        return;
    }
    if (!gpMpContext || !gpMpContext->connected || !gpWorldLoaded ||
        !*gpWorldLoaded) {
        return;
    }
    for (const std::string& command : gStartupCommands) {
        Terminal::instance().execute(command);
    }
    gStartupCommands.clear();
}

}  // namespace

void queueStartupCommand(const std::string& command) {
    if (!command.empty()) {
        gStartupCommands.push_back(command);
    }
}

bool initializeWholeGameEntry(int width, int height, const char* title) {
    if (gWholeGameReady)
        return true;
    gWholeGameEngine = new (std::nothrow) Engine();
    if (!gWholeGameEngine)
        return false;
    gWholeGameEngine->init(width, height, title);
    if (!gWholeGameEngine->renderer) {
        delete gWholeGameEngine;
        gWholeGameEngine = nullptr;
        return false;
    }
    gWholeGameFrameState = EngineFrameState{};
    gameInit(0, nullptr, *gWholeGameEngine);
    if (GLFWwindow* window = gWholeGameEngine->window()) {
        const char* suppress = std::getenv("MIMITA_SUPPRESS_WINDOW_FOCUS");
        const char* headless = std::getenv("MIMITA_AGENT_HEADLESS_GUI");
        const bool focusSuppressed = (suppress && std::string(suppress) == "1") ||
                                     (headless && std::string(headless) == "1");
        const bool focusedBefore =
            mimita::game::hostWindowFocused();
        if (!focusedBefore && !focusSuppressed) mimita::game::hostFocusWindow();
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Important,
            "input.window-focus", "input",
            focusSuppressed ? "game initialization left window focus unchanged by policy"
                            : "game initialization requested window focus", 0,
            nlohmann::json{
                {"focused_before", focusedBefore},
                {"focused_after", mimita::game::hostWindowFocused()},
                {"iconified", mimita::game::hostWindowIconified()},
                {"focus_suppressed", focusSuppressed}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    gFirstTickEmitted = false;
    gWholeGameReady = true;
    return true;
}

bool wholeGameShouldClose() {
    // A freshly activated generation is not initialized yet. Let the host loop
    // call tick once so lazy bootstrap can acquire the resident renderer.
    if (!gWholeGameReady || !gWholeGameEngine)
        return false;
    return !gWholeGameEngine->running();
}

void tickWholeGame(double deltaSeconds) {
    (void)deltaSeconds;
    if (!gWholeGameReady || !gWholeGameEngine)
        return;
    // Sample the resident XR frame once per game frame before simulation so
    // shared VR bindings, UI pointer rays and head look are applied before the
    // fixed-tick input builder consumes them.
    mimita::game::updateVrInputFrame();
    // Closing the game window must never leave the desktop cursor clipped.
    // This is a DLL-owned path; the resident renderer shutdown also releases.
    if (!gWholeGameEngine->running())
        InputRouter::setPointerLock(false);
    if (!gFirstTickEmitted)
    {
        gFirstTickEmitted = true;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Important,
            "game.generation.first_tick", "generation",
            "first gameplay tick after generation initialization", 0, {},
            __FILE__, __LINE__, __FUNCTION__);
        mimita::host::TransportSwapStateV1 swapState{};
        const bool swapStateKnown =
            mimita::game::queryTransportSwapState(&swapState);
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Network, StructuredLevel::Important,
            "network.hotswap.queue_drained", "generation",
            swapStateKnown
                ? "generation attached to the resident transport swap state"
                : "resident transport swap state unavailable",
            0,
            nlohmann::json{{"result", swapStateKnown ? "skipped" : "failed"},
                           {"reason_code", "resident_pump_not_installed"},
                           {"messages", swapStateKnown
                                ? swapState.queuedEvents : 0},
                           {"bytes", 0},
                           {"overflow", false},
                           {"session_count", swapStateKnown
                                ? swapState.sessionCount : 0},
                           {"queued_events", swapStateKnown
                                ? swapState.queuedEvents : 0},
                           {"suspended", swapStateKnown
                                ? (swapState.suspended != 0) : false},
                           {"generation_attached", swapStateKnown
                                ? (swapState.generationAttached != 0) : false}},
            __FILE__, __LINE__, __FUNCTION__);
    }
    engineTickSimulate(*gWholeGameEngine, gWholeGameFrameState);
    // R-DISCORD-PRESENCE-01: only the interactive client publishes activity.
    const auto* gameState = mimita::game::gameStatePtr();
    const auto* multiplayer = mimita::game::mpContextPtr();
    const char* headless = std::getenv("MIMITA_AGENT_HEADLESS_GUI");
    const char* proof = std::getenv("MIMITA_DISCORD_PRESENCE_PROOF");
    const bool interactiveClient = gWholeGameEngine->window() &&
        (!(headless && std::string(headless) == "1") || (proof && std::string(proof) == "1"));
    if (interactiveClient) {
        const bool playing = gameState && *gameState == GAME_PLAYING;
        const bool mp = multiplayer && multiplayer->active;
        tickSocialClient(playing, mp);
        tickDiscordPresence(playing, mp);
    }
    { MIMITA_PERF_SCOPE("EngineTick::StartupCommands");
      executePendingStartupCommands(); }
    { MIMITA_PERF_SCOPE("EngineTick::AgentCommands");
      executeAgentCommandFile(); }
}

void renderWholeGame(void* renderContext) {
    (void)renderContext;
    if (!gWholeGameReady || !gWholeGameEngine)
        return;
    // The host calls tick then render every frame, so the render half completes
    // the pacing/perf frame that tickWholeGame started.
    engineTickRenderFrame(*gWholeGameEngine, gWholeGameFrameState);
}

void shutdownWholeGameEntry() {
    shutdownSocialClient();
    shutdownDiscordPresence();
    // Stop generation-owned workers before unload so no thread can enter code
    // that the host is about to replace, and so a hot reload cannot accumulate
    // one thread per generation. Measured 2026-11-28: one 827 to 828 swap added
    // 7 threads across a client/server pair, including recursive json watchers.
    shutdownAgentCommandReader();
    shutdownAnimationFileWatch();
    WeaponData::shutdownWeaponFileWatch();
    MimitaNet::AuthoredWorldRebuildWorker::instance().shutdown();
    DuelQueue::instance().endPolling();
    shutdownAudio();
    perfStopResourceWatchdog();
    // The resident host owns the device and Renderer. Do not call
    // Engine::shutdown here: in DLL mode it would shut down the resident device.
    delete gWholeGameEngine;
    gWholeGameEngine = nullptr;
    gWholeGameReady = false;
    gStartupCommands.clear();
}

}  // namespace mimita::game
