// 2026-11-13
#include "game/window-bridge-module.h"
#include "game/transport-bridge-module.h"
#include "engine/whole-game-entry.h"
#include "input/input-router.h"

#include <new>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <string>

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
struct AgentCommandFileState {
    std::string path;
    std::streamoff offset = 0;
    std::uintmax_t size = 0;
    std::filesystem::file_time_type writeTime{};
    bool initialized = false;
};

void executeAgentCommandFile() {
    const char* path = std::getenv("MIMITA_GAME_AGENT_COMMAND_FILE");
    if (!path || !*path)
        return;
    static AgentCommandFileState state;
    if (state.path != path) {
        state = AgentCommandFileState{};
        state.path = path;
    }
    std::error_code error;
    const std::uintmax_t size = std::filesystem::file_size(path, error);
    if (error)
        return;
    const auto writeTime = std::filesystem::last_write_time(path, error);
    if (error)
        return;
    if (state.initialized && state.size == size && state.writeTime == writeTime)
        return;
    state.size = size;
    state.writeTime = writeTime;
    state.initialized = true;
    if (state.offset > static_cast<std::streamoff>(size))
        state.offset = 0;

    std::ifstream file(path, std::ios::binary);
    if (!file.is_open())
        return;
    file.seekg(state.offset);
    std::string line;
    while (std::getline(file, line)) {
        const std::streampos next = file.tellg();
        state.offset = next >= 0 ? static_cast<std::streamoff>(next)
                                 : static_cast<std::streamoff>(size);
        if (line.empty())
            continue;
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
        const bool focusedBefore =
            mimita::game::hostWindowFocused();
        if (!focusedBefore) mimita::game::hostFocusWindow();
        StructuredLogger::instance().writeEvent(
            StructuredCategory::General, StructuredLevel::Important,
            "input.window-focus", "input",
            "hot client focused its gameplay window after generation init", 0,
            nlohmann::json{
                {"focused_before", focusedBefore},
                {"focused_after", mimita::game::hostWindowFocused()},
                {"iconified", mimita::game::hostWindowIconified()},
                {"visible", true}},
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
    // Stop generation-owned workers before unload so no thread can enter code
    // that the host is about to replace, and so a hot reload cannot accumulate
    // one thread per generation. Measured 2026-11-28: one 827 to 828 swap added
    // 7 threads across a client/server pair, including recursive json watchers.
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
