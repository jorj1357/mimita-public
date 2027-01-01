#include "network/schema/packet-header.h"
#include "network/server-listen-state.h"
#include "entities/player.h"
#include "npc/npc.h"
#include "gui/hud/chat-bubble.h"
#include "combat/weapon-viewmodel.h"
#include "video/video-presentation.h"
#include "engine/engine-tick.h"
#include "game/window-bridge-module.h"
#include "game/resident-state-module.h"
#include "engine/engine-tick-setup.h"
#include "engine/engine-tick-audio.h"
#include "engine/engine-tick-state.h"
#include "engine/engine-tick-replay.h"
#include "engine/engine-tick-net.h"
#include "engine/engine-tick-camera.h"
#include "engine/engine-tick-combat.h"
#include "engine/engine-tick-render.h"
#include "engine/engine-tick-ui.h"
#include "terminal/rpg-profile-commands.h"
#include "luau/luau-script-host.h"

#include <chrono>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <shellapi.h>
#include <windows.h>
#include "stb_image_write.h"
#include "render/render-command.h"
#include "engine/screenshot-at-tick.h"
#include "physics/physical-entity.h"
#include "worldproject/world-project-sha256.h"

namespace r = mimita::game::render;
#include "engine/engine.h"
#include "render/post-fx.h"
#include "gui/gui-main.h"
#include "gui/ui-system.h"
#include "gui/hud/chat-window.h"
#include "gui/menus/online-menu.h"
#include "notifications/notifications.h"
#include "gui/hud/reward-popup.h"
#include "persistence/persistence-queue.h"
#include "input/mouse-lock.h"
#include "input/input-commands.h"
#include "input/input-router.h"
#include "game/hot-status-tips.h"
#include "devtools/dev-overlay.h"
#include "devtools/terminal.h"
#include "debug/debug-diag.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "debug/jitter-probe.h"
#include "perf/perf.h"
#include "perf/perf-spike.h"
#include "perf/perf-frame.h"
#include "perf/perf-gpu.h"
#include "perf/npc-cpu-probe.h"
#include "video/frame-pacer.h"
#include "replay/replay-editor.h"
#include "replay/replay-export.h"
#include "creative/creative-video.h"
#include "replay/replay-export-ui.h"
#include "game/duel.h"
#include "duel/duel-queue.h"
#include "game/gamemode-manager.h"
#include "game/game-cli.h"
#include "game/game-state.h"
#include "replay/replay.h"
#include "network/multiplayer-context.h"
#include "network/community-match-client.h"
#include "network/server.h"
#include "network/server-browser.h"
#include "gui/gui-main.h"
#include "gui/gui-editor.h"
#include "gui/gui-layout.h"
#include "gui/ui-system.h"
#include "luau/luau-code-editor.h"
#include "terminal/terminal-state.h"
#include "mapeditor/map-editor.h"
#include "gui/menus/pause-menu.h"
#include "gui/password-popup.h"
#include "effects/effect-part.h"
#include "update/update-client.h"

extern DuelManager gDuelManager;
extern GamemodeManager gGamemodeManager;
extern FramePacer gFramePacer;

static std::string gRoomCodeFilePath;
static uint64_t gLastRoomCodeFilePollMs = 0;

namespace mimita::game {
namespace {

struct ScreenshotRequestState {
    bool pending = false;
    long long requestedTick = -1;
    std::string name = "capture";
    std::string explicitPath;
};

ScreenshotRequestState gScreenshotRequest;

std::string sanitizeScreenshotName(std::string name) {
    if (name.empty())
        return "capture";
    for (char& c : name) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (!std::isalnum(u) && c != '-' && c != '_')
            c = '_';
    }
    if (name.size() > 64)
        name.resize(64);
    return name;
}

const char* screenshotEnv(const char* key) {
    const char* value = std::getenv(key);
    return value ? value : "";
}

}  // namespace

void requestScreenshotAtTick(long long tick, const std::string& name) {
    gScreenshotRequest.pending = true;
    gScreenshotRequest.requestedTick = tick;
    gScreenshotRequest.name = sanitizeScreenshotName(name);
    gScreenshotRequest.explicitPath.clear();
}

bool requestScreenshotToPath(const std::string& relativePath,
                             const std::string& name) {
    const std::filesystem::path relative(relativePath);
    auto lowerExtension = relative.extension().string();
    for (char& c : lowerExtension)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (relative.empty() || relative.is_absolute() || relative.has_root_name() ||
        (lowerExtension != ".png" && lowerExtension != ".bmp")) {
        return false;
    }
    for (const auto& part : relative) {
        if (part == "..") return false;
    }
    if (relative.generic_string().rfind("logs/", 0) != 0) return false;
    gScreenshotRequest.pending = true;
    gScreenshotRequest.requestedTick = -1;
    gScreenshotRequest.name = sanitizeScreenshotName(name);
    gScreenshotRequest.explicitPath = relative.generic_string();
    return true;
}

static bool writeScreenshotBmp24(const std::filesystem::path& path,
                                 int width, int height,
                                 const std::vector<unsigned char>& rgb,
                                 std::string& error) {
    // rgb is bottom-up already (readPixels origin is bottom-left).
    const int rowBytes = width * 3;
    const int stride = (rowBytes + 3) & ~3;
    std::vector<unsigned char> bgr(static_cast<size_t>(stride) * height, 0);
    for (int row = 0; row < height; ++row) {
        const unsigned char* src = rgb.data() + static_cast<size_t>(row) * rowBytes;
        unsigned char* dst = bgr.data() + static_cast<size_t>(row) * stride;
        for (int x = 0; x < width; ++x) {
            dst[x * 3 + 0] = src[x * 3 + 2];
            dst[x * 3 + 1] = src[x * 3 + 1];
            dst[x * 3 + 2] = src[x * 3 + 0];
        }
    }
    const std::uint32_t pixelBytes = static_cast<std::uint32_t>(bgr.size());
    const std::uint32_t fileSize = 54u + pixelBytes;
    std::vector<unsigned char> header(54, 0);
    header[0] = 'B'; header[1] = 'M';
    std::memcpy(header.data() + 2, &fileSize, 4);
    const std::uint32_t offset = 54u;
    std::memcpy(header.data() + 10, &offset, 4);
    const std::uint32_t dibSize = 40u;
    std::memcpy(header.data() + 14, &dibSize, 4);
    const std::int32_t w = width, h = height;
    std::memcpy(header.data() + 18, &w, 4);
    std::memcpy(header.data() + 22, &h, 4);
    const std::uint16_t planes = 1, bits = 24;
    std::memcpy(header.data() + 26, &planes, 2);
    std::memcpy(header.data() + 28, &bits, 2);
    std::memcpy(header.data() + 34, &pixelBytes, 4);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        error = "could not open screenshot output";
        return false;
    }
    out.write(reinterpret_cast<const char*>(header.data()), 54);
    out.write(reinterpret_cast<const char*>(bgr.data()),
              static_cast<std::streamsize>(bgr.size()));
    if (!out.good()) {
        error = "could not write screenshot output";
        return false;
    }
    return true;
}

void capturePendingScreenshotAtRender() {
    if (!gScreenshotRequest.pending)
        return;
    const long long currentTick = static_cast<long long>(
        PhysicalEntitySystem::instance().simulationTick());
    const long long requested = gScreenshotRequest.requestedTick;
    if (requested >= 0 && currentTick < requested)
        return;

    const long long capturedTick = currentTick;
    const bool missed = requested >= 0 && capturedTick > requested + 2;
    const std::string name = gScreenshotRequest.name;
    gScreenshotRequest.pending = false;

    std::int32_t viewport[4] = {};
    r::getViewport(viewport);
    const int width = viewport[2];
    const int height = viewport[3];
    const char* runIdEnv = std::getenv("MIMITA_RUN_ID");
    const std::string runId =
        runIdEnv && *runIdEnv ? runIdEnv : StructuredLogger::instance().runId();
    const std::string instanceId = screenshotEnv("MIMITA_INSTANCE_ID");
    const std::string eventsPath = StructuredLogger::instance().eventsPath();
    std::filesystem::path clientDir =
        eventsPath.empty() ? std::filesystem::path()
                           : std::filesystem::path(eventsPath).parent_path();
    // The DLL logger proxy can be empty in a resident host run. Derive the
    // run/client directory from the launch identity so captures never land in
    // a shared repository-root folder.
    if (runId.size() >= 9 && runId[8] == '_') {
        const std::string date = runId.substr(0, 4) + "-" +
                                 runId.substr(4, 2) + "-" + runId.substr(6, 2);
        const std::string leaf = instanceId.empty() ? "client" : instanceId;
        const std::filesystem::path derived =
            std::filesystem::path("logs") / date / runId / leaf;
        if (clientDir.empty() || clientDir.filename() != leaf)
            clientDir = derived;
    }
    if (clientDir.empty())
        clientDir = std::filesystem::path("logs");
    std::string journalPath =
        eventsPath.empty() ? (clientDir / "events.jsonl").string() : eventsPath;
    const std::filesystem::path screenshotDir = clientDir / "screenshots";
    std::error_code dirError;
    std::filesystem::create_directories(screenshotDir, dirError);

    const std::string stem = std::to_string(capturedTick) + "-" + name;
    std::filesystem::path pngPath = screenshotDir / (stem + ".png");
    if (!gScreenshotRequest.explicitPath.empty()) {
        pngPath = std::filesystem::path(gScreenshotRequest.explicitPath);
    }
    const std::filesystem::path sidecarPath =
        pngPath.parent_path() / (pngPath.stem().string() + ".json");
    std::error_code explicitError;
    std::filesystem::create_directories(pngPath.parent_path(), explicitError);

    std::string result = "failed";
    std::string error;
    std::string sha256;
    std::int64_t nonBlack = 0;
    std::int64_t totalPixels = 0;
    if (dirError || explicitError) {
        error = "could not create screenshots directory";
    } else if (width <= 0 || height <= 0) {
        error = "viewport is empty";
    } else {
        std::vector<unsigned char> pixels(
            static_cast<size_t>(width) * height * 3);
        r::bindFramebuffer(r::FramebufferTarget::Read, 0);
        r::readPixels(0, 0, width, height, r::PixelFormat::RGB,
                      r::PixelType::UnsignedByte, pixels.data());
        for (size_t i = 0; i + 2 < pixels.size(); i += 3) {
            if (pixels[i] || pixels[i + 1] || pixels[i + 2])
                ++nonBlack;
        }
        totalPixels = static_cast<std::int64_t>(width) * height;
        std::string extension = pngPath.extension().string();
        for (char& c : extension)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (extension == ".bmp") {
            if (!writeScreenshotBmp24(pngPath, width, height, pixels, error)) {
                // error already set
            } else {
                sha256 = MimitaWorldProject::sha256File(pngPath.string(), &error);
                result = missed ? "missed" : "captured";
            }
        } else {
            std::vector<unsigned char> pngPixels(pixels.size());
            const size_t rowBytes = static_cast<size_t>(width) * 3u;
            for (int row = 0; row < height; ++row) {
                std::copy_n(pixels.data() + static_cast<size_t>(row) * rowBytes,
                            rowBytes,
                            pngPixels.data() +
                                static_cast<size_t>(height - 1 - row) * rowBytes);
            }
            if (!stbi_write_png(pngPath.string().c_str(), width, height, 3,
                                pngPixels.data(), width * 3)) {
                error = "stbi_write_png failed";
            } else {
                sha256 = MimitaWorldProject::sha256File(pngPath.string(), &error);
                result = missed ? "missed" : "captured";
            }
        }
    }

    const Camera& camera = THE_CAMERA;
    const Player& player = THE_PLAYER;
    const bool headless =
        std::string(screenshotEnv("MIMITA_AGENT_HEADLESS_GUI")) == "1";
    nlohmann::json sidecar{
        {"schema_version", 1},
        {"run_id", runId},
        {"instance_id", instanceId},
        {"launch_id", screenshotEnv("MIMITA_LAUNCH_ID")},
        {"build_id", screenshotEnv("MIMITA_BUILD_ID")},
        {"pid", static_cast<long long>(GetCurrentProcessId())},
        {"requested_tick", requested},
        {"captured_tick", capturedTick},
        {"result", result},
        {"error", error},
        {"backend", "framebuffer"},
        {"headless", headless},
        {"visible", !headless},
        {"ui_visible", GAME_STATE == GAME_PLAYING},
        {"viewport", {{"width", width}, {"height", height}}},
        {"framebuffer", {{"non_black_pixels", nonBlack},
                         {"total_pixels", totalPixels}}},
        {"camera", {{"position", {camera.pos.x, camera.pos.y, camera.pos.z}},
                    {"front", {camera.front.x, camera.front.y, camera.front.z}},
                    {"yaw", camera.yaw},
                    {"pitch", camera.pitch},
                    {"fov", camera.fov}}},
        {"player", {{"position", {player.pos.x, player.pos.y, player.pos.z}},
                    {"velocity", {player.vel.x, player.vel.y, player.vel.z}},
                    {"health", player.currentHp},
                    {"seated_vehicle_id", player.seatedVehicleId}}},
        {"png", pngPath.string()},
        {"image", pngPath.string()},
        {"png_sha256", sha256},
        {"journal_path", journalPath}};
    std::ofstream sidecarFile(sidecarPath, std::ios::binary | std::ios::trunc);
    if (sidecarFile.is_open())
        sidecarFile << sidecar.dump(2) << "\n";
    else if (result != "failed")
        error = "could not write sidecar";

    StructuredLogger::instance().writeEvent(
        StructuredCategory::Rendering, StructuredLevel::Important,
        result == "captured" ? "agent.screenshot.captured"
        : result == "missed" ? "agent.screenshot.missed"
                             : "agent.screenshot.failed",
        "screenshot-at-tick",
        result == "captured" ? "client framebuffer captured at tick"
        : result == "missed" ? "client framebuffer captured at the nearest tick"
                             : "client framebuffer capture failed",
        static_cast<uint32_t>(capturedTick),
        {{"requested_tick", requested},
         {"captured_tick", capturedTick},
         {"result", result},
         {"error", error},
         {"png", pngPath.string()},
         {"sidecar", sidecarPath.string()},
         {"png_sha256", sha256},
         {"backend", "framebuffer"},
         {"width", width},
         {"height", height},
         {"non_black_pixels", nonBlack}},
        __FILE__, __LINE__, __FUNCTION__);
}

void registerScreenshotCommands() {
    Terminal::instance().registerCommand({
        "screenshot_at_tick",
        "Capture the client framebuffer after the UI pass at a tick (or now).",
        "screenshot_at_tick <tick|now> [name]",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog(
                    "[SCREENSHOT] usage: screenshot_at_tick <tick|now> [name]");
                return;
            }
            long long tick = -1;
            if (args[0] != "now") {
                try {
                    tick = std::stoll(args[0]);
                } catch (const std::exception&) {
                    Terminal::instance().addLog(
                        "[SCREENSHOT] bad tick");
                    return;
                }
            }
            const std::string name = args.size() >= 2 ? args[1] : "capture";
            requestScreenshotAtTick(tick, name);
            Terminal::instance().addLog(
                "[SCREENSHOT] queued at " +
                (tick < 0 ? std::string("now") : std::to_string(tick)) +
                " name=" + name);
        },
        "2026-12-10", CommandCategory::Debug
    });
}

}  // namespace mimita::game

void engineSetRoomCodeFilePath(const std::string& path)
{
    gRoomCodeFilePath = path;
    gLastRoomCodeFilePollMs = 0;
}

// Heartbeat: logs at most once per 0.5s, used to identify where the frame loop stops.
#define HEARTBEAT(MSG) \
    Debug::logThrottled(Debug::Category::General, "heartbeat", 0.5f, "[HB] " MSG "\n")

// Spike detection: warns if a stage takes too long.
#define CHECK_SPIKE(NAME, MS, THRESHOLD) \
    do { \
        if ((MS) > (THRESHOLD)) { \
            const char* __colors[] = {"", "\033[33m", "\033[38;5;214m", "\033[31m"}; \
            int __idx = (MS) > 20.0f ? 3 : ((MS) > 10.0f ? 2 : ((MS) > 5.0f ? 1 : 0)); \
            Debug::warn(Debug::Category::General, \
                "\033[33m[SPIKE]\033[0m %s %.1fms (threshold=%dms)\n", \
                (NAME), (MS), (THRESHOLD)); \
        } \
    } while(0)

void engineTickSimulate(Engine& engine, EngineFrameState& state)
{
    perfSetProgressMonitorThread(GetCurrentThreadId());
    state.frameStart = std::chrono::steady_clock::now();
    // Begin frame pacing and perf tracking BEFORE any scopes so the scope
    // stack is empty when perfResetScopes() runs.  This fixes the profiler
    // bug where Perf::beginFrame() was called inside two existing scopes,
    // corrupting the parent-child relationships.
    gFramePacer.beginFrame();
    Perf::beginFrame();
    float& dt = state.dt;
    bool& worldPassRan = state.worldPassRan;
    { MIMITA_PERF_PROGRESS("EngineTick::Simulate");
      MIMITA_PERF_SCOPE("EngineTick::Simulate");
      [[maybe_unused]] PerfNpcCpuProbe cpuProbe(
          PerfCpuProbeSite::EngineSimulate, __FILE__, __LINE__, __FUNCTION__);

    // The pre-frame game tasks are measured separately; an EngineTick scope
    // would end after Perf::endFrame() and therefore be recorded one frame late.
    // Step UI tick clock (60 Hz fixed step, independent of render FPS)
    { MIMITA_PERF_PROGRESS("EngineTick::Preamble");
      MIMITA_PERF_SCOPE("EngineTick::Preamble");
    EffectPartSystem::instance().beginFrame();
    InputCommandSystem::instance().beginFrame();
    mimita::game::updateHotStatusTips();
    const uint64_t rewardTicks = gChatUiTickClock.tick();
    updateChatTypingHeartbeat(gChatWindowState, gChatUiTickClock);
    NotificationSystem::instance().advanceTicks();
    {
        // Defer automatic update restart while multiplayer is active or any
        // editor still owns unsaved work. The currently running build stays
        // untouched until the user is safely back on the main menu.
        const bool luauBufferDirty = LuauCodeEditor::isOpen() &&
            LuauCodeEditor::bufferState().dirty;
        const bool unsavedEditorWork =
            MapEditor::instance().active() ||
            MapEditor::instance().playtestActive() ||
            MapEditor::instance().dirty() ||
            GuiEditor::instance().isEnabled() ||
            GuiLayoutManager::instance().hasUnsaved() ||
            luauBufferDirty;
        bool updateSafe = GAME_STATE == GAME_MENU &&
            gGuiMenuState == GUI_MENU_MAIN &&
            !MP_CONTEXT.active &&
            !unsavedEditorWork;
        {
            const char* testMutant = std::getenv("MIMITA_TEST_UPDATE_MUTANT");
            const char* testRoot = std::getenv("MIMITA_TEST_UPDATE_ROOT");
            const char* installRoot = std::getenv("MIMITA_INSTALL_ROOT");
            if (testMutant && testRoot && installRoot &&
                std::string(testMutant) == "unsafe_restart" &&
                std::string(testRoot) == std::string(installRoot)) {
                updateSafe = true;
            }
        }
        std::vector<std::string> unsafeReasons;
        if (GAME_STATE != GAME_MENU) unsafeReasons.push_back("playing");
        if (gGuiMenuState != GUI_MENU_MAIN) unsafeReasons.push_back("main_menu_not_active");
        if (MP_CONTEXT.active) unsafeReasons.push_back("multiplayer_active");
        if (MapEditor::instance().active() || MapEditor::instance().playtestActive())
            unsafeReasons.push_back("map_editor_active");
        if (MapEditor::instance().dirty()) unsafeReasons.push_back("map_editor_unsaved");
        if (GuiEditor::instance().isEnabled() || GuiLayoutManager::instance().hasUnsaved())
            unsafeReasons.push_back("gui_editor_unsaved");
        if (luauBufferDirty) unsafeReasons.push_back("luau_buffer_unsaved");
        std::string unsafeReasonText;
        for (size_t i = 0; i < unsafeReasons.size(); ++i) {
            if (i) unsafeReasonText += ",";
            unsafeReasonText += unsafeReasons[i];
        }
        UpdateClient::setMainMenuSafe(updateSafe, unsafeReasonText);
        UpdateClient::tick(gChatUiTickClock.getTick());
        LuauScriptHost::updaterUiTick(dt);
        LuauScriptHost::settingsUiTick(dt);
    }
    NotificationSystem::instance().updateDevTimerTips();
    for (uint64_t i = 0; i < rewardTicks; ++i) RewardPopupSystem::instance().tick();
    if (GAME_STATE == GAME_PLAYING)
        NotificationSystem::instance().updateTips();
    MimitaNet::serverBrowserTick();
    rpgProfileTick();
    {
        std::vector<MimitaNet::ServerAnnouncementWithdrawal> withdrawals;
        MimitaNet::serverBrowserTakeWithdrawals(withdrawals);
        for (const auto& w : withdrawals)
            NotificationSystem::instance().withdrawNotice(w.noticeId, w.reason);

        std::vector<MimitaNet::ServerAnnouncement> announcements;
        MimitaNet::serverBrowserTakeAnnouncements(announcements);
        const char* mutationEnv = std::getenv("MIMITA_TEST_MUTATION");
        const std::string mutation = mutationEnv ? mutationEnv : "";
        const bool dropCallback = mutation == "drop_callback";
        const bool swapRoom = mutation == "swap_room";
        const bool duplicateNotice = mutation == "duplicate_notice";
        const bool notificationsRenderInGameplay =
            GAME_STATE != GAME_PLAYING || NotificationSystem::instance().showInGame();
        if (!notificationsRenderInGameplay)
            announcements.clear();
        for (const auto& a : announcements) {
            const std::string name = a.serverName.empty() ? "MiMITA Server" : a.serverName;
            const std::string host = a.hostPlayerName.empty() ? "Someone" : a.hostPlayerName;
            const bool compatible = a.protocolVersion == 0 ||
                a.protocolVersion == (int)MimitaNet::PROTOCOL_VERSION;
            const bool full = a.maxPlayers > 0 && a.players >= a.maxPlayers;
            std::string status = "Press K or click JOIN!!!1!!!!!";
            if (!compatible) status = "Incompatible game version dude.... Noooo dude....";
            else if (full) status = "Server full... Wtf.... ";
            const std::string message = host + " started " + name + "\n"
                "Mode: " + (a.gamemode.empty() ? "unknown" : a.gamemode) +
                "   Map: " + (a.map.empty() ? "unknown" : a.map) + "\n"
                "Players: " + std::to_string(a.players) + "/" + std::to_string(a.maxPlayers) +
                (a.passwordProtected ? "   Private (password)" : "") + "\n" + status;
            NotificationSystem::Action action;
            action.noticeId = a.noticeId;
            if (!dropCallback && compatible && !full) {
                action.type = NotificationSystem::ActionType::Callback;
                action.id = "join_server";
                action.hotkey = "K";
                action.payload = swapRoom ? std::string("WRONGROOM") : a.code;
                action.label = "JOIN";
                action.callback = [a, name, actionCode = action.payload] {
                    ServerJoinRequest request;
                    request.roomCode = actionCode;
                    request.serverName = name;
                    request.mapName = a.map;
                    request.noticeId = a.noticeId;
                    request.passwordProtected = a.passwordProtected;
                    request.source = "notice";
                    if (queueServerJoin(request))
                        MimitaNet::serverBrowserDismissNotice(a.noticeId);
                };
            }
            if (NotificationSystem::instance().pushImportantAction(
                    "PUBLIC SERVER", message, 1800, action, true) && duplicateNotice) {
                NotificationSystem::instance().pushImportantAction(
                    "PUBLIC SERVER", message, 1800, action, true);
            }
        }
    }
    }
    HEARTBEAT("FRAME START");

    { MIMITA_PERF_PROGRESS("Setup");
      MIMITA_PERF_SCOPE("Setup"); engineTickSetup(engine, dt, worldPassRan); }
    { MIMITA_PERF_PROGRESS("PostFX::FrameBind");
      MIMITA_PERF_SCOPE("PostFX::FrameBind");
      if (engine.renderer && videoStretchesWholeFrame())
          PostFX::instance().bindFBO(); }
    { MIMITA_PERF_PROGRESS("Audio");
      MIMITA_PERF_SCOPE("Audio"); engineTickAudio(dt); }
    // Always tick listen server if hosting (receives packets, sends snapshots)
    {
        MIMITA_PERF_PROGRESS("ListenServer");
        MIMITA_PERF_SCOPE("ListenServer");
        MimitaNet::ListenServerState* ls = getListenServerState();
        if (ls && ls->active)
            MimitaNet::tickListenServer(*ls, dt);
    }
    { MIMITA_PERF_PROGRESS("State");
      MIMITA_PERF_SCOPE("State");
      if (!gRoomCodeFilePath.empty()) {
          const uint64_t now = MimitaNet::nowMs();
          if (now - gLastRoomCodeFilePollMs >= 100) {
              gLastRoomCodeFilePollMs = now;
              FILE* roomFile = fopen(gRoomCodeFilePath.c_str(), "r");
              if (roomFile) {
                  char code[128]{};
                  const bool read = fgets(code, sizeof(code), roomFile) != nullptr;
                  fclose(roomFile);
                  std::string roomCode = read ? code : "";
                  while (!roomCode.empty() &&
                         (roomCode.back() == '\n' || roomCode.back() == '\r'))
                      roomCode.pop_back();
                  if (!roomCode.empty() && MP_CONTEXT.currentRoomCode != roomCode) {
                      MP_CONTEXT.currentRoomCode = roomCode;
                      StructuredLogger::instance().writeEvent(
                          StructuredCategory::Network, StructuredLevel::Important,
                          "network.room-code.hud-source-updated", roomCode,
                          "registered room code became available to the gameplay HUD", 0,
                          {{"room_code", roomCode}}, __FILE__, __LINE__, __func__);
                  }
                  if (!roomCode.empty())
                      gRoomCodeFilePath.clear();
              }
          }
      }
      guiTickPendingServerRoomCode(GAME_STATE);
      engineTickState(engine, dt); }
    HEARTBEAT("after state");

    const bool replayExportForceRender =
        (getReplayExportJob().state == ReplayExportJob::Capturing ||
         getReplayExportJob().state == ReplayExportJob::Encoding) && WORLD_LOADED;

    if (GAME_STATE == GAME_PLAYING || GAME_STATE == GAME_LOADING_MAP || replayExportForceRender)
    {
        { MIMITA_PERF_PROGRESS("Replay");
          MIMITA_PERF_SCOPE("Replay"); engineTickReplay(engine, dt); } HEARTBEAT("after replay");
        { MIMITA_PERF_PROGRESS("Networking");
          MIMITA_PERF_SCOPE("Networking");
          [[maybe_unused]] PerfNpcCpuProbe cpuProbe(
              PerfCpuProbeSite::Networking, __FILE__, __LINE__, __FUNCTION__);
          engineTickNet(engine, dt); } HEARTBEAT("after net");
        if (GAME_STATE == GAME_PLAYING) {
            { MIMITA_PERF_PROGRESS("Camera");
              MIMITA_PERF_SCOPE("Camera"); engineTickCamera(engine, dt); } HEARTBEAT("after camera");
            { MIMITA_PERF_PROGRESS("Combat");
              MIMITA_PERF_SCOPE("Combat"); engineTickCombat(engine, dt); } HEARTBEAT("after combat");
            { MIMITA_PERF_PROGRESS("LuauClient");
              MIMITA_PERF_SCOPE("LuauClient");
              LuauScriptHost::clientTick(dt); } HEARTBEAT("after luau client");
        }   // if (GAME_STATE == GAME_PLAYING) — simulation half
    }       // replay/net gate — simulation half
    } // MIMITA_PERF_SCOPE("EngineTick::Simulate")
}

void engineTickRenderFrame(Engine& engine, EngineFrameState& state)
{
    float& dt = state.dt;
    bool& worldPassRan = state.worldPassRan;
    const auto tFrameStart = state.frameStart;
    { MIMITA_PERF_PROGRESS("EngineTick::Render");
      MIMITA_PERF_SCOPE("EngineTick::Render");
      [[maybe_unused]] PerfNpcCpuProbe cpuProbe(
          PerfCpuProbeSite::EngineRender, __FILE__, __LINE__, __FUNCTION__);
    const bool replayExportForceRender =
        (getReplayExportJob().state == ReplayExportJob::Capturing ||
         getReplayExportJob().state == ReplayExportJob::Encoding) && WORLD_LOADED;
    const bool wholeFrame = engine.renderer &&
        videoStretchesWholeFrame();
    const int lensMode = PostFX::instance().effectiveLensMode();
    // Modes 5/6 compose the whole game frame (world, GUI, HUD, crosshair) at
    // 1024x768 and stretch it together (graphics-resolution.md). Lens modes
    // still decide how the scene is processed, but they must not move the HUD
    // back to output resolution in a whole-frame mode.
    const bool uiInScene = wholeFrame;

    if (GAME_STATE == GAME_PLAYING || GAME_STATE == GAME_LOADING_MAP || replayExportForceRender)
    {
        if (GAME_STATE == GAME_PLAYING) {
            {
                // Capture render prep (skybox/replay selection) together with
                // the render pass so the scope tree has one Rendering owner.
                MIMITA_PERF_PROGRESS("Rendering");
                MIMITA_PERF_SCOPE("Rendering");
                engineTickRender(engine, dt, worldPassRan);
            } HEARTBEAT("after render");
            const bool hudDeferred = wholeFrame && !uiInScene;
            {
                // Bounded evidence for the one-draw HUD/console contract.
                static int lastDrawPath = -1;
                const int drawPath = uiInScene ? 1 : 0;
                if (drawPath != lastDrawPath) {
                    lastDrawPath = drawPath;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::General, StructuredLevel::Important,
                        "ui.scene.draw_path", "hud",
                        "resolved whole-frame HUD and console draw path", 0,
                        nlohmann::json{
                            {"whole_frame", wholeFrame},
                            {"configured_scene_layer", uiHudSceneLayer()},
                            {"lens_mode", lensMode},
                            {"lens_mode_name", PostFX::lensModeName(lensMode)},
                            {"ui_in_scene", uiInScene},
                            {"hud_in_scene", uiInScene},
                            {"postfx_hud", !uiInScene},
                            {"console_draw_count", 1}});
                }
            }
            if (!hudDeferred) {
                MIMITA_PERF_PROGRESS("UI");
                MIMITA_PERF_SCOPE("UI");
                engineTickUI(engine, dt, worldPassRan);
                // Whole-frame modes draw the console into the same stretched
                // scene target as the world and HUD. Drawing it again after
                // PostFX produced a second, differently-sized console.
                Terminal::instance().render();
                HEARTBEAT("after ui");
            }
        }
        MIMITA_PERF_PROGRESS("DevOverlay");
        { MIMITA_PERF_SCOPE("DevOverlay");
        if (!mimita::game::replayExportRenderModeRef() || ReplayExportUI::showDevOverlay())
            DevOverlay::instance().render();
        }
    }

    { MIMITA_PERF_PROGRESS("Menus");
      MIMITA_PERF_SCOPE("Menus");
    uiUpdateMedia(dt);

    if (GAME_STATE == GAME_MENU && !isReplayExportActive())
    {
        guiMain(engine.window(), GAME_STATE);
    }
    }

    { MIMITA_PERF_PROGRESS("InputKeys");
      MIMITA_PERF_SCOPE("InputKeys");
    static bool escapePrev = false;
    bool escapeDown = InputRouter::keyDown(GLFW_KEY_ESCAPE);
    if (escapeDown && !escapePrev)
    {
        if (PasswordPopup::isOpen()) {
            PasswordPopup::handleKey(engine.window(), GLFW_KEY_ESCAPE, GLFW_PRESS);
        } else if (PauseMenu::isOpen()) {
            PauseMenu::handleKey(engine.window(), GLFW_KEY_ESCAPE, GLFW_PRESS);
        } else if (gReplayEditor.keyframePromptStage > 0) {
            // handled in engine-tick-camera.cpp
        } else if (Terminal::instance().isOpen()) {
            Terminal::instance().toggle();
            bool duelMatchOver = gDuelManager.phase() == DuelPhase::MatchEnd;
            mimita::game::hostSetCursorMode(
                GAME_STATE == GAME_PLAYING && !duelMatchOver && MouseLock::locked()
                    ? 2 : 0);
        } else if (MapEditor::instance().active() && !isChatOpen()) {
            MapEditor::instance().handleEscape();
        } else if (REPLAY_PLAYER.isPlaying()) {
            printf("[MAINMENU] cleaning replay\n");
            REPLAY_PLAYER.stopPlayback();
            REPLAY_ACTOR_MODELS.clear();
            REPLAY_WEAPON_MODELS.clear();
            REPLAY_CHAT_STATES.clear();
            printf("[MAINMENU] switching to replay menu\n");
            gGuiMenuState = GUI_MENU_REPLAY;
            GAME_STATE = GAME_MENU;
            MouseLock::set(engine.window(), false);
        } else if (GAME_STATE == GAME_MENU && gGuiMenuState == GUI_MENU_REPLAY) {
            printf("[MAINMENU] switching to main menu\n");
            gGuiMenuState = GUI_MENU_MAIN;
        } else if (GAME_STATE == GAME_PLAYING && !isChatOpen()) {
            PauseMenu::toggle(engine.window());
        } else if (DuelQueue::instance().isActive()) {
            DuelQueueState qs = DuelQueue::instance().state();
            if (qs == DuelQueueState::InDuel || qs == DuelQueueState::MatchEnd)
            {
                // Esc after a duel → back into the queue (sandbox practice).
                // returnToQueue() shows the "left duel with <name> in room <code>" notif.
                DuelQueue::instance().returnToQueue();
                Debug::log(Debug::Category::Duel, "[DUEL QUEUE] escape from duel — returning to queue\n");
            }
            else
            {
                // Esc while queuing / connecting → leave to the main menu.
                DuelQueue::instance().stopQueue();
                NotificationSystem::instance().push(
                    "Left the queue", "Back to the main menu", 180, {});
                GAME_STATE = GAME_MENU;
                mimita::game::hostSetCursorMode(0);
                Debug::log(Debug::Category::Duel, "[DUEL QUEUE] escape from queue — to main menu\n");
            }
        } else {
            if (gDuelManager.phase() != DuelPhase::Off) {
                Debug::log(Debug::Category::Duel, "[DUEL] escape pressed during duel (phase=%d) — cleaning up", (int)gDuelManager.phase());
                REPLAY_PLAYER.stopPlayback();
                if (REPLAY_RECORDER.isRecording())
                    REPLAY_RECORDER.stopRecording();
                gDuelManager.stopDuel();
                THE_NPC_SYSTEM.destroyAll();
            }
            // mpShutdown cancels any in-flight async ICE connect first, then
            // tears down an active session. Safe to call even when not active.
            MimitaNet::mpShutdown(MP_CONTEXT);
            onlineMenuSetServerCode("");
            onlineMenuSetServerRunning(false);
            Debug::log(Debug::Category::Duel, "[DUEL] escape: transitioning to main menu");
            GAME_STATE = GAME_MENU;
            mimita::game::hostSetCursorMode(0);
        }
    }
    escapePrev = escapeDown;

    // L key toggles gameplay mouse lock so the cursor can click notifications.
    static bool mouseLockKeyPrev = false;
    bool mouseLockKeyDown = InputRouter::keyDown(GLFW_KEY_L);
    if (mouseLockKeyDown && !mouseLockKeyPrev) {
        const bool accepted = GAME_STATE == GAME_PLAYING && !PauseMenu::isOpen() &&
            InputCommandSystem::instance().isKeyboardEnabled() && !REPLAY_PLAYER.isPlaying();
        const auto& match = MimitaNet::CommunityMatchClient::instance();
        const uint8_t localTeam = match.localTeam(MP_CONTEXT.localPlayerId);
        if (StructuredLogger::instance().shouldLog(
                StructuredCategory::Gui, StructuredLevel::Important)) {
            nlohmann::json fields = {
                {"accepted", accepted},
                {"game_state_playing", GAME_STATE == GAME_PLAYING},
                {"pause_open", PauseMenu::isOpen()},
                {"keyboard_enabled", InputCommandSystem::instance().isKeyboardEnabled()},
                {"replay_playing", REPLAY_PLAYER.isPlaying()},
                {"mouse_lock_before", MouseLock::locked()},
                {"cursor_mode_before", mimita::game::hostCursorMode()},
                {"match_active", match.active()},
                {"mode", match.mode()},
                {"local_team", localTeam},
                {"local_team_name", localTeam < 3 ? match.teamName(localTeam) : ""},
                {"spectator_team", localTeam == 2},
                {"local_actor_state", match.localActorState(MP_CONTEXT.localPlayerId)}
            };
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Gui, StructuredLevel::Important,
                "cursor.l_pressed", "CURSOR_L",
                "L key edge detected for gameplay cursor lock investigation", 0, fields,
                __FILE__, __LINE__, __FUNCTION__);
        }
        if (accepted) {
            MouseLock::toggle(engine.window());
            Debug::log(Debug::Category::Gui, "[MOUSELOCK] toggled via L: %s\n",
                       MouseLock::locked() ? "locked" : "unlocked");
        }
    }
    mouseLockKeyPrev = mouseLockKeyDown;

    // Space on the duel win/lose screen → skip the rematch timer.
    static bool spacePrev = false;
    bool spaceDown = InputRouter::keyDown(GLFW_KEY_SPACE);
    if (GAME_STATE == GAME_PLAYING && !PauseMenu::isOpen() && spaceDown && !spacePrev &&
        InputCommandSystem::instance().isKeyboardEnabled() &&
        DuelQueue::instance().state() == DuelQueueState::MatchEnd)
    {
        DuelQueue::instance().requestRematchNow();
    }
    spacePrev = spaceDown;

    static bool f10Prev = false;
    bool f10Down = InputRouter::keyDown(GLFW_KEY_F10);
    if (!PauseMenu::isOpen() && InputCommandSystem::instance().isKeyboardEnabled() && f10Down && !f10Prev) {
        ShellExecuteA(NULL, "open", "replays", NULL, NULL, SW_SHOWNORMAL);
        Debug::log(Debug::Category::General, "[MAIN] opened replays folder");
    }
    f10Prev = f10Down;

    static bool f12Prev = false;
    bool f12Down = InputRouter::keyDown(GLFW_KEY_F12);
    if (!PauseMenu::isOpen() && f12Down && !f12Prev && InputCommandSystem::instance().isKeyboardEnabled()) {
        Debug::log(Debug::Category::General, "[MAINMENU] F12 pressed — forcing main menu");
        forceMainMenu();
        DevOverlay::instance().showNotification("Returned to Main Menu (F12)", 3.0f);
        Terminal::instance().addLog("[MAINMENU] triggered via F12 key");
    }
    f12Prev = f12Down;
    } // InputKeys

    if (GAME_STATE == GAME_MENU && gDuelManager.phase() != DuelPhase::Off) {
        Debug::log(Debug::Category::Duel, "[DUEL FAILSAFE] gameState=MENU but duel phase=%d — forcing cleanup", (int)gDuelManager.phase());
        forceMainMenu();
    }

    extern void* sExportSubprocess;
    if (isReplayExportActive() || sExportSubprocess) {
        updateReplayExport();
    } else if (isReplayBatchExportActive()) {
        updateReplayBatchExport();
    }
    MimitaCreative::pollVideoExport();

    HEARTBEAT("before terminal");
    if (!uiInScene) {
        MIMITA_PERF_PROGRESS("Terminal");
        MIMITA_PERF_SCOPE("Terminal");
        Terminal::instance().render();
    }
    { Perf::ScopedTimer _t("Diag"); diagRenderStage(8); }

    if (wholeFrame) {
        PostFX::instance().probeScene("before-postfx-stretched");
        { MIMITA_PERF_PROGRESS("PostFX::Unbind");
          MIMITA_PERF_SCOPE("PostFX::Unbind"); PostFX::instance().unbindFBO(); }
        { MIMITA_PERF_PROGRESS("PostFX");
          MIMITA_PERF_SCOPE("PostFX");
          PerfGpu::beginRegion("GPU::PostFX");
          PostFX::instance().render();
          PerfGpu::endRegion(); }
        if (!uiInScene) {
            MIMITA_PERF_PROGRESS("UI");
            MIMITA_PERF_SCOPE("UI");
            engineTickUI(engine, dt, worldPassRan, true);
            HEARTBEAT("after ui");
        }
    }

    PostFX::instance().consumePresentationPatternFrame();
    tickPresentationProbeFrame();
    JitterProbe::endFrame();
    HEARTBEAT("end frame");

    // Visual proof: read the presented framebuffer after the UI pass and
    // before swap, at the requested client tick.
    mimita::game::capturePendingScreenshotAtRender();

    // One-shot framebuffer probe: read the presented pixels, save a PNG, and
    // journal the center pixel + non-black count. This distinguishes a black
    // render output from a swap/window problem.
    {
        auto probeFramebuffer = [&](const char* phase, const char* pngPath) {
            std::int32_t viewport[4] = {};
            r::getViewport(viewport);
            const int probeW = viewport[2];
            const int probeH = viewport[3];
            if (probeW <= 0 || probeH <= 0) {
                return;
            }
            std::vector<unsigned char> pixels(
                static_cast<size_t>(probeW) * probeH * 3);
            r::bindFramebuffer(r::FramebufferTarget::Read, 0);
            r::readPixels(0, 0, probeW, probeH, r::PixelFormat::RGB,
                          r::PixelType::UnsignedByte, pixels.data());
            unsigned char center[3] = {0, 0, 0};
            r::readPixels(probeW / 2, probeH / 2, 1, 1,
                          r::PixelFormat::RGB,
                          r::PixelType::UnsignedByte, center);
            stbi_write_png(pngPath, probeW, probeH, 3, pixels.data(),
                           probeW * 3);
            std::uint64_t nonBlack = 0;
            for (size_t i = 0; i + 2 < pixels.size(); i += 3) {
                if (pixels[i] || pixels[i + 1] || pixels[i + 2]) ++nonBlack;
            }
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Rendering, StructuredLevel::Important,
                "presentation.framebuffer_probe", "render",
                "presented framebuffer pixel readback", 0,
                nlohmann::json{
                    {"phase", phase},
                    {"center_r", center[0]},
                    {"center_g", center[1]},
                    {"center_b", center[2]},
                    {"non_black_pixels", nonBlack},
                    {"total_pixels",
                     static_cast<std::uint64_t>(probeW) * probeH},
                    {"viewport_w", probeW},
                    {"viewport_h", probeH},
                    {"png", pngPath}},
                __FILE__, __LINE__, __FUNCTION__);
        };
        static int probeCount = 0;
        if (probeCount < 2) {
            ++probeCount;
            probeFramebuffer("startup", "build/framebuffer-probe.png");
        }
        static bool lateProbeDone = false;
        static std::uint64_t renderFrameIndex = 0;
        ++renderFrameIndex;
        if (!lateProbeDone && renderFrameIndex > 1200) {
            lateProbeDone = true;
            probeFramebuffer("late", "build/framebuffer-probe-late.png");
        }
    }
    { MIMITA_PERF_PROGRESS("Swap");
      MIMITA_PERF_SCOPE("Swap");
      Perf::ScopedTimer _beforeSwap("FramePacing::BeforeSwap");
      { Perf::ScopedTimer _vrStereo("Render::VrStereo");
        engineTickRenderVrStereo(engine); }
      { Perf::ScopedTimer _engineEndFrame("FramePacing::EngineEndFrame");
        engine.endFrame(); }
    }
    { Perf::ScopedTimer _t("Diag"); diagRenderStage(9); }
    { Perf::ScopedTimer _t("Diag"); diagRenderFrameEnd(); }

    // Sleep BEFORE Perf::endFrame() so the Sleep scope is measured and the
    // spike report sees the full frame time (work + sleep).
    { MIMITA_PERF_PROGRESS("Sleep");
      MIMITA_PERF_SCOPE("Sleep");
      Perf::ScopedTimer _pacerSleep("FramePacing::PacerSleep");
      gFramePacer.endFrame();
    }
    } // MIMITA_PERF_SCOPE("EngineTick::Render")

    // Pass the current frame's actual wall-clock time so the profiler doesn't
    // use the stale "previous frame" time from gFramePacer.frameTimeMs().
    auto tNow = std::chrono::steady_clock::now();
    float frameMs = std::chrono::duration<float, std::milli>(tNow - tFrameStart).count();
    state.frameMs = frameMs;
    Perf::endFrame(frameMs);

    // ── Structured logger config hot-reload + tick ────
    StructuredLogger::instance().pollConfig();
    StructuredLogger::instance().tick();

    // ── Frame timing breakdown ───────────────────────
    {
        CHECK_SPIKE("FRAME TOTAL", frameMs, 20);

        static auto sLastReport = std::chrono::steady_clock::now();
        float sinceReport = std::chrono::duration<float>(tNow - sLastReport).count();
        if (sinceReport >= 1.0f) {
            sLastReport = tNow;

            // Enriched frame timing with entity counts
            int lastIdx = gFrameHistoryCount > 0
                ? (gFrameHistoryIndex - 1 + FRAME_HISTORY_CAPACITY) % FRAME_HISTORY_CAPACITY
                : -1;
            int npcs = (lastIdx >= 0) ? gFrameHistory[lastIdx].npcCount : 0;
            int efx  = (lastIdx >= 0) ? gFrameHistory[lastIdx].effectCount : 0;
            int aud  = (lastIdx >= 0) ? gFrameHistory[lastIdx].audioCount : 0;

            Debug::log(Debug::Category::General,
                "[FRAME TIMING] %.1fms  fps=%.0f  dt=%.3f  npcs=%d  effects=%d  audio=%d\n",
                frameMs, 1000.0f / (frameMs > 0.1f ? frameMs : 1.0f), dt,
                npcs, efx, aud);
        }
    }
}

// Legacy single-call frame used by the resident EXE path. Keeps the exact
// simulate-then-render order while the module path calls the two halves
// separately at their owning boundaries.
void engineTick(Engine& engine)
{
    EngineFrameState state;
    engineTickSimulate(engine, state);
    engineTickRenderFrame(engine, state);
}


