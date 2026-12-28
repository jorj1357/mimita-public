// 08 19 2026, 09 41
/* purpose
* Runs the centralized gameplay, replay, chat, killfeed, and overlay UI pass.
* Draws all HUD systems into the framebuffer bound by the main frame loop.
* Adds a debug-only replay export watermark after the HUD pass.
* Does NOT render the 3D world or capture framebuffer pixels.
* Does NOT encode replay video or advance export frame state.
* Does NOT own menu UI rendered outside gameplay.
*/
#include "engine/engine-tick-ui.h"
#include <nlohmann/json.hpp>
#include "game/resident-state-module.h"
#include "engine/engine.h"
#include "terminal/terminal-state.h"
#include <cstdio>
#include <chrono>
#include <cstdint>
#include <GLFW/glfw3.h>
#include "camera.h"
#include "avatar/avatar.h"
#include "entities/player.h"
#include "entities/player-avatar-animations.h"
#include "world/world.h"
#include "npc/npc.h"
#include "combat/weapon-system.h"
#include "combat/weapon-registry.h"
#include "combat/death-system.h"
#include "effects/effect-part.h"
#include "replay/replay.h"
#include "replay/replay-export.h"
#include "replay/replay-frame-provider.h"
#include "replay/replay-export-ui.h"
#include "replay/replay-factory.h"
#include "gui/ui-system.h"
#include "debug/debug-visuals.h"

#include <algorithm>
#include "gui/gui-layout.h"
#include "gui/gui-element-render.h"
#include "gui/hud/player-nameplates.h"
#include "gui/hud/chat-bubble.h"
#include "gui/gui-editor.h"
#include "ui/hitmarker.h"
#include "crosshair/crosshair-render.h"
#include "crosshair/crosshair-config.h"
#include "devtools/dev-config.h"
#include "devtools/dev-npc-selection.h"
#include "devtools/terminal.h"
#include "devtools/dev-overlay.h"
#include "perf/perf.h"
#include "perf/perf-spike.h"
#include "luau/luau-app-ui.h"
#include "video/frame-pacer.h"
#include "shadow/shadow-config.h"
#include "shadow/shadow-render.h"
#include "render/post-fx.h"
#include "render/lighting-config.h"
#include "audio/music-manager.h"
#include "game/duel.h"
#include "game/gamemode-manager.h"
#include "game/game-state.h"
#include "mapeditor/map-editor.h"
#include "network/multiplayer-context.h"
#include "network/community-match-client.h"

#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "config/player-settings.h"
#include "npc/npc-combat.h"
#include "network/server.h"
#include "gui/menus/pause-menu.h"

extern DuelManager gDuelManager;
extern GamemodeManager gGamemodeManager;
extern FramePacer gFramePacer;

void engineTickUI(Engine& engine, float dt, bool worldPassRan, bool useOutputFramebuffer)
{
    if (ReplayFrameProvider::syntheticCaptureActive())
        return; // real 3D provider layers render world/effects without HUD UI
    Player& player = THE_PLAYER;
    Camera& camera = THE_CAMERA;
    World& world = THE_WORLD;
    NpcSystem& npcSystem = THE_NPC_SYSTEM;
    WeaponSystem& weapons = THE_WEAPONS;
    bool& worldLoaded = WORLD_LOADED;
    GameState& gameState = GAME_STATE;
    bool& editorMode = EDITOR_MODE;
    std::string& activeGameMode = ACTIVE_GAME_MODE;
    std::string& activeMapPath = ACTIVE_MAP_PATH;
    int& selectedEditorObject = SELECTED_EDITOR_OBJ;
    bool& freecamEnabled = FREECAM_ENABLED;
    auto& replayActorModels = REPLAY_ACTOR_MODELS;
    auto& replayWeaponModels = REPLAY_WEAPON_MODELS;
    auto& mpContext = MP_CONTEXT;
    auto& G_COMMAND_BINDS = CMD_BINDS;
    auto& gReplayChatStates = REPLAY_CHAT_STATES;
    auto& gReplayRecorder = REPLAY_RECORDER;
    auto& gReplayPlayer = REPLAY_PLAYER;
    auto& gReplayFactory = REPLAY_FACTORY;
    auto& gReplayBrowser = REPLAY_BROWSER;
    auto& gReplayTimeline = REPLAY_TIMELINE;

    const bool replayPlaybackActive = gReplayPlayer.isPlaying();

    // Hotness proof: UI/menu render path identity, throttled to 1/s.
    {
        static std::uint64_t lastUiPathMs = 0;
        static std::uint64_t uiPathFrames = 0;
        ++uiPathFrames;
        const std::uint64_t nowMs = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch())
                .count());
        if (nowMs - lastUiPathMs >= 1000) {
            lastUiPathMs = nowMs;
#ifdef MIMITA_GAME_DLL
            const char* renderPath = "dll";
#else
            const char* renderPath = "legacy";
#endif
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Rendering, StructuredLevel::Important,
                "game.render.path", "ui", "ui/menu render path identity", 0,
                nlohmann::json{{"path", renderPath},
                               {"subpath", "menu"},
                               {"frames", uiPathFrames}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    { Perf::ScopedTimer _ui("UI");
    { MIMITA_PERF_SCOPE("UI::Begin"); uiBeginFrame(engine.window(), "game-debug-overlay", true, useOutputFramebuffer); }

    if (PostFX::instance().presentationPatternFrames() > 0) {
        // UI-side half of the deterministic shader test pattern. A dense
        // achromatic checkerboard gives many edges, so a chromatic-aberration
        // shift produces a measurable score even when the UI is stretched.
        const float centerX = uiScreenW() * 0.5f;
        const glm::vec4 black{0.0f, 0.0f, 0.0f, 1.0f};
        const glm::vec4 white{1.0f, 1.0f, 1.0f, 1.0f};
        const float cell = 12.0f;
        const int cols = 36;
        const int rows = 10;
        const float bandW = cell * (float)cols;
        // Draw at both possible UI y origins; the probe samples the top and
        // bottom quarters and one copy is guaranteed to land in each.
        for (float top : {20.0f, uiScreenH() - 140.0f}) {
            for (int row = 0; row < rows; ++row) {
                for (int col = 0; col < cols; ++col) {
                    const bool light = ((row + col) & 1) != 0;
                    uiDrawRect({centerX - bandW * 0.5f + (float)col * cell,
                                top + (float)row * cell, cell, cell},
                               light ? white : black,
                               "presentation-test-pattern");
                }
            }
        }
    }

    { MIMITA_PERF_SCOPE("UI::Text"); EffectPartSystem::instance().renderText(camera); }

    const MimitaNet::CommunityMatchClient& aftermathMatch =
        MimitaNet::CommunityMatchClient::instance();
    const bool aftermathHudHidden = aftermathMatch.aftermathLocal() &&
        aftermathMatch.aftermathHideHud();

    { MIMITA_PERF_SCOPE("UI::Aftermath"); engineTickAftermathUi(engine, dt); }

    if (!aftermathHudHidden) {
        { MIMITA_PERF_SCOPE("UI::HUD"); engineTickUIHUD(engine, dt); }

        { MIMITA_PERF_SCOPE("UI::Overlays");
        if (player.spawnFlashTimer <= 0.0f)
            engineTickUIOverlays(engine, dt, worldPassRan); }
    }

    if (gReplayPlayer.totalTicks() > 0) {
        const ReplaySceneFrame* cleanupFrame = gReplayPlayer.currentSceneFrame();
        static thread_local std::vector<std::string> toRemove;
        toRemove.clear();
        for (const auto& kv : replayActorModels) {
            if (!cleanupFrame ||
                std::none_of(cleanupFrame->actors.begin(),
                             cleanupFrame->actors.end(),
                             [&](const ReplayActorState& a) { return a.id == kv.first; })) {
                toRemove.push_back(kv.first);
            }
        }
        for (const std::string& id : toRemove)
            replayActorModels.erase(id);
    }

    Perf::state().npcCount = (int)npcSystem.all().size();
    if (Perf::state().npcCount > Perf::state().peakNpcCount)
        Perf::state().peakNpcCount = (float)Perf::state().npcCount;
    Perf::state().playerCount = 1;
    Perf::state().bloodCount = EffectPartSystem::instance().activeCount();
    Perf::state().particleCount = EffectPartSystem::instance().activeCount();
    Perf::state().effectCount = (int)EffectPartSystem::instance().activeCount();
    Perf::state().corpseCount = 0;
    Perf::state().animationSetCacheCount =
        (int)AvatarAnimationRegistry::instance().cacheSize();
    Perf::state().animationClipCacheCount =
        (int)AvatarAnimationRegistry::instance().cachedClipCount();
    Perf::state().avatarPendingLoads =
        (int)AvatarSystem::instance().pendingLoadCount();
    Perf::state().avatarCacheEntries =
        (int)AvatarSystem::instance().avatarCacheSize();
    Perf::state().modelUploadCacheEntries =
        (int)playerModelUploadCacheCount();
    if (gReplayPlayer.isPlaying())
        Perf::state().replayMemoryMb = (double)gReplayPlayer.totalTicks() * sizeof(ReplaySceneFrame) / (1024.0 * 1024.0);

    if (mimita::game::replayExportRenderModeRef() && gReplayExportVerbose) {
        uiDrawText("EXPORT HUD PASS", 16.0f, uiScreenH() - 28.0f, 0.34f,
                   {1.0f, 0.2f, 0.8f, 1.0f});
    }

    if (gReplayExportVerbose &&
        getReplayExportJob().state == ReplayExportJob::Capturing) {
        Debug::logThrottled(Debug::Category::Replay, "replay-export-ui-hud", 1.0f,
            "[replay-export-ui] frame=%u hud rendered chat=1 killfeed=1 "
            "crosshair=1 healthbars=1 replayInfo=1 renderMode=%d\n",
            getReplayExportJob().capturedTicks, (int)mimita::game::replayExportRenderModeRef());
    }
    MapEditor::instance().tick(dt);
    MapEditor::instance().renderUI(engine.window());
    // C03 Lua-authored app windows/widgets rendered through the shared native
    // ui-system primitives while inside the active UI pass.
    LuauAppUi::render(engine.window());

    // Darkbang/HUD-layer camera volume overlay. Drawn after the HUD so the
    // requested `world_hud` mode darkens the GUI as well as the world.
    {
        glm::vec4 overlay;
        const bool hasVolume = DebugVis::cameraVolumeOverlay(true, overlay);
        if (player.darkbangTimer > 0.0f && player.darkbangIntensity > 0.001f) {
            if (!hasVolume || player.darkbangIntensity > overlay.a)
                overlay = {0.0f, 0.0f, 0.0f,
                           std::clamp(player.darkbangIntensity, 0.0f, 1.0f)};
            uiDrawRect({0.0f, 0.0f, uiScreenW(), uiScreenH()}, overlay,
                       "darkbang-hud-overlay");
        } else if (hasVolume) {
            uiDrawRect({0.0f, 0.0f, uiScreenW(), uiScreenH()}, overlay,
                       "camera-volume-hud-overlay");
        }
    }

    // The pause modal is deliberately last in the gameplay UI pass: it must
    // cover the HUD and world without relying on depth ordering.
    { MIMITA_PERF_SCOPE("UI::End");
      PauseMenu::render(engine.window());
      uiEndFrame(); }

    if (GuiEditor::instance().isEnabled()) {
        GuiEditor::instance().setActiveLayout("config/gui/hud.json");
        GuiEditor::instance().update(engine.window());
    }
    } // Perf::ScopedTimer UI
}

