#include "engine/engine-tick-ui.h"
#include "game/resident-state-module.h"
#include "engine/engine.h"
#include "terminal/terminal-state.h"
#include <cstdio>
#include <algorithm>
#include <GLFW/glfw3.h>
#include "camera.h"
#include "combat/weapon-system.h"
#include "combat/weapon-registry.h"
#include "combat/death-system.h"
#include "effects/effect-part.h"
#include "replay/replay.h"
#include "replay/replay-export.h"
#include "replay/replay-export-ui.h"
#include "replay/replay-factory.h"
#include "gui/ui-system.h"
#include "gui/gui-layout.h"
#include "gui/gui-element-render.h"
#include "gui/hud/player-nameplates.h"
#include "gui/hud/chat-bubble.h"
#include "gui/hud/match-leaderboard.h"
#include "gui/hud/match-timer.h"
#include "gui/gui-editor.h"
#include "luau/luau-script-host.h"
#include "network/community-match-client.h"
#include "ui/hitmarker.h"
#include "crosshair/crosshair-render.h"
#include "crosshair/crosshair-config.h"
#include "devtools/dev-config.h"
#include "devtools/dev-npc-selection.h"
#include "devtools/dev-overlay.h"
#include "perf/perf.h"
#include "perf/perf-spike.h"
#include "video/frame-pacer.h"
#include "shadow/shadow-config.h"
#include "shadow/shadow-render.h"
#include "render/post-fx.h"
#include "render/lighting-config.h"
#include "audio/music-manager.h"
#include "game/duel.h"
#include "game/gamemode-manager.h"
#include "game/game-state.h"
#include "network/multiplayer-context.h"

#include "debug/debug-log.h"
#include "config/player-settings.h"
#include "npc/npc-combat.h"
#include "killfeed/killfeed.h"
#include "rl_lab/rl_lab_runtime_ui.h"

extern DuelManager gDuelManager;
extern GamemodeManager gGamemodeManager;
extern FramePacer gFramePacer;

void engineTickUIHUD(Engine& engine, float dt)
{
    { MIMITA_PERF_SCOPE("HUD::Replay"); engineTickUIReplayHUD(engine, dt); }
    { MIMITA_PERF_SCOPE("HUD::Game"); engineTickUIGameHUD(engine, dt); }
    { MIMITA_PERF_SCOPE("HUD::PhysicsLab");
      Camera& labCamera = engine.activeCamera ? *engine.activeCamera : THE_CAMERA;
      rl_lab::tickAndDrawPhysicsLab(engine.window(), labCamera, dt); }

    KillfeedManager& kf = KillfeedManager::instance();

    if (mimita::game::replayPlayerPtr() && mimita::game::replayPlayerPtr()->isPlaying()) {
        static thread_local std::vector<ReplayKillfeedEvent> killEvents;
        mimita::game::replayPlayerPtr()->takeTriggeredKillfeedEvents(killEvents);
        for (const ReplayKillfeedEvent& ev : killEvents) {
            kf.onKill(ev.killerName.empty() ? ev.killerId : ev.killerName,
                      ev.victimName.empty() ? ev.victimId : ev.victimName,
                      ev.weaponName.empty() ? "unknown" : ev.weaponName,
                      true, (uint32_t)std::max(ev.tick, 0));
        }
        // takeTriggeredKillfeedEvents() swaps into this reusable buffer.
        // Do not return consumed events to ReplayPlayer on the next frame.
        killEvents.clear();
    }

    { MIMITA_PERF_SCOPE("HUD::Killfeed");
    kf.update(dt);
    if (kf.mode() == "hud")
        kf.render(); }

    // Online match HUD: leaderboard + timer. R-TDM-LUAU-HUD-01: while the
    // bundled Luau client script is drawing the TDM HUD, keep the native TDM
    // score/elapsed overlays off to avoid duplicate presentation.
    const bool luauTdmHud =
        MimitaNet::CommunityMatchClient::instance().mode() == "tdm" &&
        LuauScriptHost::tdmClientHudReady();
    { MIMITA_PERF_SCOPE("HUD::Leaderboard");
    MatchLeaderboard::instance().update(dt);
    if (!luauTdmHud)
        MatchLeaderboard::instance().render(); }
    { MIMITA_PERF_SCOPE("HUD::Timer");
    MatchTimer::instance().update(dt);
    if (!luauTdmHud && MatchTimer::instance().isActive()) {
        std::string timer = MatchTimer::instance().formatElapsed();
        float timerW = uiMeasureText(timer.c_str(), 0.40f);
        uiDrawText(timer.c_str(), uiScreenW() * 0.5f - timerW * 0.5f, 18.0f, 0.40f,
                  {1.0f, 1.0f, 1.0f, 1.0f});
    } }
}
