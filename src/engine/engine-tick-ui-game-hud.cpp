// 08 19 2026, 09 50
/* purpose
* Draws gameplay HUD elements shared by live play and replay playback.
* Renders crosshair, player status, ammo, healthbars, chat, and mode text.
* Uses replay actor state when replay playback or export is active.
* Does NOT render the 3D world, replay camera, or encode video frames.
* Does NOT own replay export framebuffer capture or encoder state.
* Does NOT implement replay controls, timeline, or info panels.
*/
#include "combat/player-weapon-runtime.h"
#include "entities/player-dimensions.h"
#include "config.h"
#include "gui/hud/chat-history.h"
#include "video/video-presentation.h"
#include "engine/engine-tick-ui.h"
#include "game/resident-state-module.h"
#include "engine/engine.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include "terminal/terminal-state.h"
#include "devtools/terminal.h"
#include "input/input-router.h"
#include <cstdio>
#include <vector>
#include <GLFW/glfw3.h>
#include "camera.h"
#include "entities/player.h"
#include "physics/movement/player-movement-state.h"
#include "world/world.h"
#include "npc/npc.h"
#include "combat/weapon-system.h"
#include "combat/weapon-registry.h"
#include "network/multiplayer-context.h"
#include "network/community-match-client.h"
#include "procedural/procedural-world-client.h"
#include "network/community-server-config.h"
#include "combat/death-system.h"
#include "effects/effect-part.h"
#include "replay/replay.h"
#include "replay/replay-export.h"
#include "replay/replay-export-ui.h"
#include "replay/replay-factory.h"
#include "gui/ui-system.h"
#include "gui/gui-layout.h"
#include "gui/gui-window.h"
#include "gui/gui-coord.h"
#include "gui/gui-text-focus.h"
#include "gui/ui-text-input.h"
#include "gui/gui-element-render.h"
#include "gui/hud/player-nameplates.h"
#include "gui/hud/healthbar-config.h"
#include "gui/hud/chat-bubble.h"
#include "gui/hud/world-labels.h"
#include "vehicles/vehicle-system.h"
#include "physics/physical-entity.h"
#include "rpg/rpg-profile-store.h"
#include "rpg/rpg-shop.h"
#include "gui/hud/chat-window.h"
#include "gui/gui-editor.h"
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
#include "duel/duel-queue.h"
#include "game/gamemode-manager.h"
#include "gamemode/gamemode.h"
#include "game/game-state.h"
#include "network/multiplayer-context.h"

#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "debug/jitter-probe.h"
#include "config/player-settings.h"
#include "config/gameplay-config.h"
#include "npc/npc-combat.h"
#include "network/server.h"
#include "debug/debug-visuals.h"
#include "vip/vip-name-render.h"
#include "interaction/interaction-system.h"
#include "vehicles/vehicle-hud.h"

extern DuelManager gDuelManager;
extern GamemodeManager gGamemodeManager;
extern FramePacer gFramePacer;

void engineTickUIGameHUD(Engine& engine, float dt)
{
    clientProceduralTeleportShieldRenderUi();
    Player& player = THE_PLAYER;
    auto& communityMatch = MimitaNet::CommunityMatchClient::instance();
    const auto enemyHealthbarForActor = [&](uint32_t actorId) {
        if (!communityMatch.active()) return false;
        const uint8_t localTeam = communityMatch.localTeam(MP_CONTEXT.localPlayerId);
        const uint8_t actorTeam = communityMatch.teamForActor(actorId);
        return localTeam == 0xFF || actorTeam == 0xFF || localTeam != actorTeam;
    };
    Camera& camera = THE_CAMERA;
    World& world = THE_WORLD;
    NpcSystem& npcSystem = THE_NPC_SYSTEM;
    WeaponSystem& weapons = THE_WEAPONS;
    bool& editorMode = EDITOR_MODE;
    std::string& activeGameMode = ACTIVE_GAME_MODE;
    bool& freecamEnabled = FREECAM_ENABLED;
    auto& replayActorModels = REPLAY_ACTOR_MODELS;
    auto& mpContext = MP_CONTEXT;
    auto& gReplayChatStates = REPLAY_CHAT_STATES;
    auto& gReplayRecorder = REPLAY_RECORDER;
    auto& gReplayPlayer = REPLAY_PLAYER;

    // A seated Rocket League arena player gets the arena HUD only: no combat
    // health/ammo/crosshair/killfeed/hotbar. Chat and system overlays remain.
    const bool arenaPresentation = vehicleArenaHudActive();

    const bool replayPlaybackActive = gReplayPlayer.isPlaying();

    // During replay, force spawn flash off so the full HUD is visible.
    if (replayPlaybackActive)
        player.spawnFlashTimer = 0.0f;

    // During replay playback, read from the viewed replay actor instead of
    // the local player so HUD displays correct values at correct positions.
    const ReplayActorState* replayViewedActor = nullptr;
    if (replayPlaybackActive) {
        const ReplaySceneFrame* rf = gReplayPlayer.currentSceneFrame();
        if (rf && !rf->actors.empty())
            replayViewedActor = &rf->actors[0];
    }

    GuiLayout& hudLayout = GuiLayoutManager::instance().getLayout("config/gui/hud.json");

    // Draw all panel elements from hud.json (backgrounds, containers, etc.)
    // This makes JSON-edited panels visible, matching the server browser pattern.
    if (!arenaPresentation)
    { MIMITA_PERF_SCOPE("HUD::Panels");
    for (const auto& id : hudLayout.elementIds())
    {
        const GuiElement* el = hudLayout.get(id);
        if (el && el->type == "panel" && el->visible && id != "deathOverlay")
            drawGuiElement(engine.window(), *el);
    } }

    auto hudText = [&](const std::string& id, const std::string& text,
                       float alpha = 1.0f) {
        const GuiElement* el = hudLayout.get(id);
        if (!el) return;
        float scale = el->fontSize > 0.0f ? el->fontSize : 0.32f;
        glm::vec4 color = el->getTextColorVec();
        color.a *= std::clamp(alpha, 0.0f, 1.0f);
        uiDrawText(text.c_str(), uiScaleX(el->x), uiScaleY(el->y), scale, color);
    };

    auto ammoStateColor = [&](const char* id, glm::vec4 fallback) -> glm::vec4 {
        const GuiElement* el = hudLayout.get(id);
        return el ? el->getTextColorVec() : fallback;
    };

    // Ammo indicator centered below the crosshair. Color + blink state come
    // from JSON elements in hud.json: full=white, 1 bullet=blink white/red
    // every 30 ticks, 0=red, reloading=blue with a fast-ticking countdown.
    auto drawAmmoIndicator = [&](const std::string& weaponName, int ammo, int reserve,
                                 int maxAmmo, bool reloading, float reloadTimer) {
        const GuiElement* el = hudLayout.get("ammoText");
        if (!el || !el->visible) return;
        if (!reloading && maxAmmo <= 0) return;  // melee / no ammo concept
        float scale = el->fontSize > 0.0f ? el->fontSize : 0.5f;
        glm::vec4 color;
        char text[128];
        if (reloading) {
            color = ammoStateColor("ammoColorReload", {0.3f, 0.6f, 1.0f, 1.0f});
            if (reloadTimer > 0.0f)
                snprintf(text, sizeof(text), "reloading %.2f", std::max(0.0f, reloadTimer));
            else
                snprintf(text, sizeof(text), "reloading...");
        } else if (ammo == 1) {
            const bool blinkOn = (gChatUiTickClock.getTick() / 30u) % 2u == 0u;
            color = ammoStateColor(blinkOn ? "ammoColorLowA" : "ammoColorLowB",
                                   blinkOn ? glm::vec4(1.0f)
                                           : glm::vec4(1.0f, 0.15f, 0.15f, 1.0f));
            snprintf(text, sizeof(text), "%s: %d / %d", weaponName.c_str(), ammo, reserve);
        } else if (ammo <= 0) {
            color = ammoStateColor("ammoColorEmpty", {1.0f, 0.15f, 0.15f, 1.0f});
            snprintf(text, sizeof(text), "%s: %d / %d", weaponName.c_str(), ammo, reserve);
        } else {
            color = ammoStateColor("ammoColorFull", {1.0f, 1.0f, 1.0f, 1.0f});
            snprintf(text, sizeof(text), "%s: %d / %d", weaponName.c_str(), ammo, reserve);
        }
        float textW = uiMeasureText(text, scale);
        uiDrawText(text, uiScaleX(el->x) - textW * 0.5f, uiScaleY(el->y), scale, color);
    };

    {
        float hitmarkerX = uiScreenW() * 0.5f;
        float hitmarkerY = uiScreenH() * 0.5f;
        glm::vec3 vel = replayViewedActor ? replayViewedActor->velocity : player.vel;
        bool grounded = replayViewedActor ? replayViewedActor->grounded : player.ground.onGround;
        bool shooting = replayViewedActor ? replayViewedActor->shooting : weapons.isShooting();
        bool didDash = replayViewedActor ? false : player.dash.didDash;
        const WeaponDefinition* currentDef = weapons.getCurrentDef(player);
        const bool currentWeaponHasCrosshair = replayViewedActor
            ? replayViewedActor->weaponName != "nothing"
            : (currentDef && currentDef->id != "nothing");
        if (!arenaPresentation && currentWeaponHasCrosshair && uiHudShowCrosshair()) {
            updateCrosshairDynamic(dt, glm::length(glm::vec2(vel)), grounded, didDash, shooting);
            const bool fullScreenStretch = engine.renderer &&
                videoStretchesWholeFrame();
            const int lensMode = PostFX::instance().effectiveLensMode();
            // Whole-frame modes draw the HUD into the 1024x768 scene target.
            const bool sceneHud = fullScreenStretch;
            float cx = uiScreenW() * 0.5f, cy = uiScreenH() * 0.5f;
            bool physicalAimUsed = false;
            if (GameplayConfig::instance().aimMode() == GameplayAimMode::Physical &&
                weapons.mPhysicalAimValid &&
                DebugVis::projectToScreen(camera, weapons.mPhysicalAimPoint, cx, cy)) {
                // Crosshair sits on the laser impact instead of screen center.
                // In whole-frame modes projectToScreen resolves the scene size,
                // so the point lands in the same stretched HUD space.
                physicalAimUsed = true;
            }
            const GuiElement* dryFireEl = hudLayout.get("dryFireIndicator");
            bool dryFireEnabled = dryFireEl && dryFireEl->visible;
            std::string modeId = communityMatch.mode();
            if (modeId.empty()) modeId = activeGameMode;
            if (modeId == "bomb_tag") modeId = "bombtag";
            else if (modeId == "team_deathmatch") modeId = "tdm";
            else if (modeId == "free_for_all") modeId = "ffa";
            if (dryFireEl && !modeId.empty() &&
                GamemodeRegistry::instance().has(modeId)) {
                const auto& mode = GamemodeRegistry::instance().get(modeId);
                if (mode.presentation.hasDryFireIndicator)
                    dryFireEnabled = mode.presentation.dryFireIndicator;
            }
            const float dryFireFade = dryFireEnabled && dryFireEl
                ? dryFireFeedbackFade(gChatUiTickClock.getTick(), dryFireEl->fadeTicks)
                : 0.0f;
            drawCrosshair(cx, cy, 1.0f, dryFireFade > 0.0f);
            {
                static std::uint64_t lastLogMs = 0;
                static float lastW = -1.0f, lastH = -1.0f;
                static int lastMode = -1, lastLens = -1;
                static bool lastPhysical = false;
                const std::uint64_t nowMs =
                    static_cast<std::uint64_t>(glfwGetTime() * 1000.0);
                const int fullscreenMode = engine.renderer
                    ? videoAppliedMode() : -1;
                const float screenW = uiScreenW();
                const float screenH = uiScreenH();
                const float centerX = screenW * 0.5f;
                const float centerY = screenH * 0.5f;
                // The expected draw position follows the resolved mode rule:
                // physical aim -> weapon point, otherwise -> HUD centre.
                const float expectedX = physicalAimUsed ? cx : centerX;
                const float expectedY = physicalAimUsed ? cy : centerY;
                const float dx = cx - expectedX;
                const float dy = cy - expectedY;
                const float centerOffsetX = cx - centerX;
                const float centerOffsetY = cy - centerY;
                const char* aimSource = physicalAimUsed ? "physical" : "center";
                JitterProbe::sampleHud(cx, cy, centerX, centerY,
                                       !physicalAimUsed);
                const bool changed = screenW != lastW || screenH != lastH ||
                    fullscreenMode != lastMode || lensMode != lastLens ||
                    physicalAimUsed != lastPhysical;
                if (changed || nowMs - lastLogMs >= 1000) {
                    lastLogMs = nowMs;
                    lastW = screenW;
                    lastH = screenH;
                    lastMode = fullscreenMode;
                    lastLens = lensMode;
                    lastPhysical = physicalAimUsed;
                    const bool matches = physicalAimUsed
                        ? (cx >= 0.0f && cx <= screenW &&
                           cy >= 0.0f && cy <= screenH)
                        : (std::fabs(dx) < 0.5f && std::fabs(dy) < 0.5f);
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Gui, StructuredLevel::Important,
                        "hud.crosshair.center", modeId,
                        "crosshair drawn in the active HUD coordinate space",
                        gChatUiTickClock.getTick(),
                        nlohmann::json{
                            {"x", cx}, {"y", cy},
                            {"expected_center_x", centerX},
                            {"expected_center_y", centerY},
                            {"center_offset_x", centerOffsetX},
                            {"center_offset_y", centerOffsetY},
                            {"dx", dx}, {"dy", dy},
                            {"screen_width", screenW},
                            {"screen_height", screenH},
                            {"hud_space", sceneHud ? "scene" : "output"},
                            {"whole_frame", fullScreenStretch},
                            {"fullscreen_mode", fullscreenMode},
                            {"lens_mode", lensMode},
                            {"lens_mode_name", PostFX::lensModeName(lensMode)},
                            {"aim_source", aimSource},
                            {"centered", !physicalAimUsed},
                            {"physical_aim_used", physicalAimUsed}},
                        __FILE__, __LINE__, __FUNCTION__);
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Gui, StructuredLevel::Important,
                        "hud.crosshair.verdict", modeId,
                        "crosshair position matches the mode aim rule",
                        gChatUiTickClock.getTick(),
                        nlohmann::json{
                            {"x", cx}, {"y", cy},
                            {"expected_center_x", centerX},
                            {"expected_center_y", centerY},
                            {"center_offset_x", centerOffsetX},
                            {"center_offset_y", centerOffsetY},
                            {"dx", dx}, {"dy", dy},
                            {"tolerance_px", 0.5},
                            {"aim_source", aimSource},
                            {"physical_aim_used", physicalAimUsed},
                            {"whole_frame", fullScreenStretch},
                            {"matches", matches}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
            }
            if (dryFireFade > 0.0f && dryFireEl && !dryFireEl->text.empty()) {
                glm::vec4 color = dryFireEl->getTextColorVec();
                color.a *= dryFireEl->opacity * dryFireFade;
                const float scale = dryFireEl->fontSize > 0.0f
                    ? dryFireEl->fontSize : 0.32f;
                const float markerX = cx + crosshairRightExtent() + uiScaleX(dryFireEl->x);
                const float markerY = cy + uiScaleY(dryFireEl->y);
                uiDrawText(dryFireEl->text.c_str(),
                           markerX, markerY, scale, color);
                static bool loggedDryFireDraw = false;
                static uint64_t lastDryFireDrawTick = 0;
                const uint64_t uiTick = gChatUiTickClock.getTick();
                if (!loggedDryFireDraw || uiTick >= lastDryFireDrawTick + 60) {
                    loggedDryFireDraw = true;
                    lastDryFireDrawTick = uiTick;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Weapons, StructuredLevel::Important,
                        "weapon.dry_fire_hud_drawn", modeId,
                        "dry-fire marker submitted to gameplay HUD", uiTick,
                        {{"mode", modeId}, {"text", dryFireEl->text},
                         {"alpha", color.a}, {"x", markerX}, {"y", markerY},
                         {"crosshair_x", cx}, {"crosshair_y", cy},
                         {"crosshair_tinted", true}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
            }
            // Queued-fire marker: the client has predicted a shot and the
            // server has not committed it yet. Dark blue, presentation-only;
            // the marker disappears when the terminal result arrives.
            if (mpContext.active && !mpContext.pendingAttackRequests.empty())
            {
                uint32_t oldestTick = 0xffffffffu;
                for (const auto& pending : mpContext.pendingAttackRequests)
                    oldestTick = std::min(oldestTick,
                                          pending.second.clientSimulationTick);
                const uint32_t waited = mpContext.clientSimulationTick > oldestTick
                    ? mpContext.clientSimulationTick - oldestTick : 0u;
                const std::string queuedText =
                    "QUEUED: " + std::to_string(waited);
                uiDrawText(queuedText.c_str(),
                           cx + crosshairRightExtent() + 8.0f,
                           cy + 24.0f, 0.28f,
                           {0.25f, 0.45f, 1.0f, 0.9f});
            }
            hitmarkerX = cx;
            hitmarkerY = cy;
        }
        // Keep hit feedback attached to the same projected aim point as the
        // physical-aim crosshair, rather than using a second center-screen
        // coordinate calculation in the hitmarker renderer.
        drawHitmarker(dt, hitmarkerX, hitmarkerY);
    }
    if (player.spawnFlashTimer > 0.0f)
    {
        Debug::logThrottled(Debug::Category::Audio, "spawnflash", 1.0f,
            "[SPAWN FX] hiding GUI for spawn flash (timer=%.0f)\n", player.spawnFlashTimer);
    }
    else
    {
    {
        const GuiElement* nameEl = hudLayout.get("playerName");
        if (!arenaPresentation && nameEl)
        {
            float scale = nameEl->fontSize > 0.0f ? nameEl->fontSize : 0.32f;
            const std::string displayName = replayViewedActor ? replayViewedActor->name : player.username;
            if (replayViewedActor)
            {
                glm::vec4 color = nameEl->getTextColorVec();
                uiDrawText(displayName.c_str(), uiScaleX(nameEl->x), uiScaleY(nameEl->y), scale, color);
            }
            else
            {
                VipNameDrawOptions nameOpts;
                nameOpts.scale = scale;
                nameOpts.alpha = 1.0f;
                nameOpts.phase = 0.0f;
                nameOpts.drawBadge = false;
                nameOpts.detail = &player.vipStyleDetail();
                vipDrawStyledNameCentered(displayName, player.vipAppearance(),
                                          uiScaleX(nameEl->x + nameEl->w * 0.5f), uiScaleY(nameEl->y), nameOpts);
            }
        }
    }
    int hp = replayViewedActor ? replayViewedActor->health : player.currentHp;
    int maxHp = replayViewedActor ? replayViewedActor->maxHealth : player.maxHp;
    bool dead = replayViewedActor ? replayViewedActor->dead : player.dead;
    constexpr uint64_t DEATH_POPUP_DURATION_TICKS = 600;
    static bool deathPopupStarted = false;
    static uint64_t deathPopupStartTick = 0;
    bool drawDeathPopup = false;
    float deathPopupAlpha = 0.0f;
    if (dead) {
        if (!deathPopupStarted) {
            deathPopupStarted = true;
            deathPopupStartTick = gChatUiTickClock.getTick();
        }
        const uint64_t elapsedTicks =
            gChatUiTickClock.getElapsedTicks(deathPopupStartTick);
        if (elapsedTicks < DEATH_POPUP_DURATION_TICKS) {
            drawDeathPopup = true;
            deathPopupAlpha = 1.0f -
                static_cast<float>(elapsedTicks) /
                static_cast<float>(DEATH_POPUP_DURATION_TICKS);
        }
    } else {
        deathPopupStarted = false;
    }
    char hpText[64];
    snprintf(hpText, sizeof(hpText), "HP: %d/%d", hp, maxHp);
    if (!arenaPresentation)
        hudText("hpText", hpText);
    if (!arenaPresentation && drawDeathPopup &&
        gDuelManager.phase() != DuelPhase::MatchEnd &&
        !DuelQueue::instance().matchOver()) {
        if (!mimita::game::replayExportRenderModeRef() || ReplayExportUI::showDeathScreen())
        {
        // Draw death overlay from layout JSON
        const GuiElement* doEl = hudLayout.get("deathOverlay");
        if (doEl && doEl->visible) {
            GuiElement fadedOverlay = *doEl;
            fadedOverlay.opacity *= deathPopupAlpha;
            drawGuiElement(engine.window(), fadedOverlay);
        }

        std::string deathText = "you died to " +
            (player.killedBy.empty() ? std::string("unknown") : player.killedBy);
        char respawnBuf[128];
        snprintf(respawnBuf, sizeof(respawnBuf),
                 "respawning automatically in %.3f...", player.respawnTimer);
        hudText("deathText", deathText, deathPopupAlpha);
        hudText("respawnText", respawnBuf, deathPopupAlpha);
        // Show Space hint only when instant respawn would actually work.
        // Local/offline duel only. Network duels are controlled by DuelQueue + server DuelStatePacket.
        const bool duelBlocksRespawn = gDuelManager.enabled() && gDuelManager.phase() != DuelPhase::Off;
        hudText("respawnHint", duelBlocksRespawn ? "" : "press space to respawn instantly actually trolled it doesnt work as of 2026 10 21 lolllolloloolo -jorj1357 Hehhehehs",
                deathPopupAlpha);
        }
    }
    if (!arenaPresentation &&
        (!mimita::game::replayExportRenderModeRef() || ReplayExportUI::showSpeedDisplay()))
    {
        glm::vec3 totalVel = replayViewedActor ? replayViewedActor->velocity : player.vel;
        float speed = glm::length(totalVel);
        char spBuf[64];
        snprintf(spBuf, sizeof(spBuf), "Speed: %.2f m/s", speed);
        hudText("speedText", spBuf);
    }
    if (!arenaPresentation && DebugConfig::DEBUG_PHYSICS &&
        (!mimita::game::replayExportRenderModeRef() || ReplayExportUI::showSpeedDisplay()))
    {
        char dbg[512];
        int y = 200;
        snprintf(dbg, sizeof(dbg),
            "gnd:%d stb:%d raw:%d realC:%d wc:%d pos:(%.1f %.1f %.1f) vel.z:%.1f",
            (int)player.ground.onGround, (int)player.ground.stableOnGround,
            (int)player.ground.wasOnGround,
            (int)player.ground.realWorldContactThisFrame, (int)player.ground.hasWorldContact,
            player.pos.x, player.pos.y, player.pos.z,
            player.vel.z);
        uiDrawText(dbg, 24.0f, (float)y, 0.28f, {0.3f, 1.0f, 0.6f, 1.0f}); y += 16;
        snprintf(dbg, sizeof(dbg),
            "jmpI:%.2f aj:%d da:%d grAv:%d ddAv:%d jc:%d",
            player.jump.jumpIntentTimer, player.jump.airJumpsLeft,
            (int)player.dash.dashAvailable, (int)player.groundReturn.available,
                    (int)player.dash.downDashAvailable);
        uiDrawText(dbg, 24.0f, (float)y, 0.28f, {0.3f, 1.0f, 0.6f, 1.0f}); y += 16;
        float feetZ = player.pos.z - PLAYER_HEIGHT * 0.5f;
        snprintf(dbg, sizeof(dbg),
            "feetZ:%.2f landCD:%.2f fzAv:%d",
            feetZ, player.ground.landingCooldown, (int)player.freeze.freezeAvailable);
        uiDrawText(dbg, 24.0f, (float)y, 0.28f, {0.3f, 1.0f, 0.6f, 1.0f}); y += 16;
        snprintf(dbg, sizeof(dbg),
            "didLand:%d wasGnd:%d stbGnd:%d gLost:%.2f airT:%.2f",
            (int)player.ground.didLand, (int)player.ground.wasOnGround,
            (int)player.ground.stableOnGround, player.ground.groundLostTimer, player.ground.airborneTimer);
        uiDrawText(dbg, 24.0f, (float)y, 0.28f, {0.3f, 1.0f, 0.6f, 1.0f});
    }
    if (!arenaPresentation &&
        (!mimita::game::replayExportRenderModeRef() || ReplayExportUI::showModeText()))
    {
        char modeText[128];
        snprintf(modeText, sizeof(modeText), "%s | %s | slot %d",
                 editorMode ? "EDITOR" : "PLAYING", activeGameMode.c_str(), player.equippedSlot);
        hudText("modeText", modeText);
        if (replayViewedActor) {
            const char* weaponName = replayViewedActor->weaponName.empty() ? "?" : replayViewedActor->weaponName.c_str();
            const WeaponDefinition* replayDef = WeaponRegistry::instance().get(weaponName);
            drawAmmoIndicator(weaponName, replayViewedActor->currentAmmo,
                              replayViewedActor->reserveAmmo,
                              replayDef ? replayDef->magazineSize : 0,
                              replayViewedActor->reloading, 0.0f);
        } else {
            const WeaponDefinition* curDef = nullptr;
            for (const auto& pair : WeaponRegistry::instance().all()) {
                if (pair.second.slot == player.equippedSlot) {
                    curDef = &pair.second;
                    break;
                }
            }
            if (curDef) {
                auto it = player.weaponRuntimeState().runtimes.find(curDef->id);
                if (it != player.weaponRuntimeState().runtimes.end()) {
                    const WeaponRuntime& rt = it->second;
                    drawAmmoIndicator(curDef->displayName, rt.currentAmmo,
                                      std::max(0, rt.reserveAmmo), curDef->magazineSize,
                                      rt.isReloading, rt.reloadTimer);
                }
            }
        }
        // R-SHOP-OPEN-01 / R-GUI-WINDOW-01: shop and inventory are separate
        // floating windows. X closes the focused window; the window manager
        // releases or restores the cursor and blocks gameplay clicks.
        GuiWindowManager& windows = GuiWindowManager::instance();
        windows.tick();
        // R-UI-TEXT-FOCUS-01: closing a window clears its text field and focus,
        // so a closed window can never keep capturing typed characters.
        if (!windows.isOpen("inventory") &&
            GuiTextFocus::instance().windowId() == "inventory")
            GuiTextFocus::instance().clear("inventory");
        if (!windows.isOpen("shop") &&
            GuiTextFocus::instance().windowId() == "shop")
            GuiTextFocus::instance().clear("shop");
        static bool windowXPrev = false;
        const bool windowXDown = InputRouter::keyDown(GLFW_KEY_X);
        // Typing "x" in a focused field must reach the field, not close the
        // window. X closes only when no text field owns typing.
        if (windowXDown && !windowXPrev && windows.anyOpen() &&
            !GuiTextFocus::instance().focused()) {
            const std::string focused = windows.focused();
            if (focused == "shop") {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::General, StructuredLevel::Important,
                    "rpg.shop.close", "rpg-shop-panel",
                    "RPG shop window closed", 0,
                    {{"reason", "key_x"}}, __FILE__, __LINE__, __func__);
            } else if (focused == "inventory") {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::General, StructuredLevel::Important,
                    "inventory.ui.closed", "rpg-inventory-window",
                    "inventory window closed", 0,
                    {{"reason", "key_x"}}, __FILE__, __LINE__, __func__);
            }
            windows.closeFocused("key_x");
        }
        windowXPrev = windowXDown;
        // R-ITEM-DROP-01: Backspace edge drops the held weapon only when
        // gameplay owns input (no window, terminal, or chat). The terminal
        // command remains the single drop transaction owner.
        static bool dropHeldPrev = false;
        const bool dropHeldDown = InputRouter::keyDown(GLFW_KEY_BACKSPACE);
        if (dropHeldDown && !dropHeldPrev && !windows.anyOpen() &&
            !Terminal::instance().isOpen() && !isChatOpen())
        {
            const std::string& heldWeaponId = player.equippedWeaponId;
            if (!heldWeaponId.empty() && heldWeaponId != "nothing")
            {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::General, StructuredLevel::Important,
                    "rpg.backspace.drop.requested", "rpg-item-drop",
                    "Backspace edge requested a held-weapon drop", 0,
                    {{"item_id", heldWeaponId},
                     {"player", player.username},
                     {"window_open", windows.anyOpen()},
                     {"terminal_open", Terminal::instance().isOpen()},
                     {"chat_open", isChatOpen()}},
                    __FILE__, __LINE__, __func__);
                Terminal::instance().execute("item_drop " + heldWeaponId);
            }
        }
        dropHeldPrev = dropHeldDown;
        if (!replayViewedActor) {
            GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
            auto screenRect = [&](const UIRect& r) { return cs.designToScreen(r); };
            auto screenText = [&](const char* text, float x, float y,
                                  float scale, glm::vec4 color) {
                uiDrawText(text, cs.designToScreenX(x),
                           cs.designToScreenY(y), scale, color);
            };
            auto& shop = RpgShop::instance();
            if (shop.offers().empty()) shop.load();
            auto& profileStore = RpgProfileStore::instance();
            auto profile = profileStore.snapshot();
            static std::string shopMessage;
            windows.beginFrame();
            for (const std::string& windowId : windows.drawOrder()) {
                if (!windows.window(engine.window(), windowId)) continue;
                const UIRect content = windows.contentRect(windowId);
                const float rowH = 27.0f;
                const int maxRows = std::max<int>(
                    1, (int)((content.h - 60.0f) / rowH));
                char header[192];
                if (windowId == "shop") {
                    snprintf(header, sizeof(header),
                             "gold %lld   xp %lld   items %zu",
                             (long long)profile.gold, (long long)profile.xp,
                             profile.items.size());
                    screenText(header, content.x, content.y, 0.30f,
                               {0.95f, 0.95f, 1.0f, 1.0f});
                    float rowY = content.y + 24.0f;
                    int drawn = 0;
                    for (const auto& offer : shop.offers()) {
                        if (drawn++ >= maxRows) break;
                        const bool owned =
                            profile.items.find(offer.item) != profile.items.end();
                        char label[192];
                        snprintf(label, sizeof(label), "%s   %lldg%s",
                                 offer.name.c_str(), (long long)offer.cost,
                                 owned ? "   OWNED" : "");
                        const UIRect row{content.x, rowY, content.w - 18.0f,
                                         rowH - 3.0f};
                        const glm::vec4 color = owned
                            ? glm::vec4(0.20f, 0.28f, 0.24f, 0.95f)
                            : (profile.gold >= offer.cost
                                ? glm::vec4(0.14f, 0.22f, 0.34f, 0.95f)
                                : glm::vec4(0.22f, 0.14f, 0.14f, 0.95f));
                        char buttonId[96];
                        snprintf(buttonId, sizeof(buttonId), "rpg-shop-%s",
                                 offer.id.c_str());
                        if (uiButton(engine.window(), label, row, color,
                                     buttonId).clicked && !owned) {
                            if (MimitaNet::mpRequestShopPurchase(MP_CONTEXT,
                                                                 offer.id))
                                shopMessage = "requested " + offer.name;
                            else
                                shopMessage =
                                    "purchase needs an active server session";
                        }
                        rowY += rowH;
                    }
                    if (!shopMessage.empty())
                        screenText(shopMessage.c_str(), content.x, rowY + 2.0f,
                                   0.26f, {0.85f, 0.9f, 1.0f, 1.0f});
                    const UIRect closeRow{content.x, content.y + content.h - 30.0f,
                                          120.0f, 26.0f};
                    if (uiButton(engine.window(), "Close", closeRow,
                                 {0.22f, 0.18f, 0.18f, 0.95f},
                                 "rpg-shop-close").clicked) {
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::General,
                            StructuredLevel::Important, "rpg.shop.close",
                            "rpg-shop-panel", "RPG shop window closed", 0,
                            {{"reason", "close_button"}}, __FILE__, __LINE__,
                            __func__);
                        windows.closeWindow("shop", "close_button");
                    }
                } else if (windowId == "inventory") {
                    static std::string inventoryFilter = "all";
                    static std::string inventorySelected;
                    // R-UI-TEXT-FOCUS-01: the search box owns its state in the
                    // text-focus owner so commands and the mouse share it.
                    UITextInputState& inventorySearchState =
                        GuiTextFocus::instance().field("inventory", "search");
                    GuiTextFocus::instance().bind("inventory", "search");
                    auto displayNameOf = [&](const std::string& itemId) {
                        for (const auto& offer : shop.offers())
                            if (offer.item == itemId) return offer.name;
                        return itemId;
                    };
                    auto lowerCopy = [](std::string text) {
                        for (char& c : text)
                            c = static_cast<char>(
                                std::tolower(static_cast<unsigned char>(c)));
                        return text;
                    };
                    auto searchMatches = [&](const std::string& itemId) {
                        const std::string query =
                            lowerCopy(inventorySearchState.value);
                        if (query.empty()) return true;
                        return lowerCopy(displayNameOf(itemId)).find(query) !=
                                   std::string::npos ||
                               lowerCopy(itemId).find(query) != std::string::npos;
                    };
                    std::vector<std::pair<std::string, int64_t>> ownedItems(
                        profile.items.begin(), profile.items.end());
                    std::stable_sort(ownedItems.begin(), ownedItems.end(),
                        [](const auto& a, const auto& b) {
                            return a.first < b.first;
                        });
                    std::stable_sort(ownedItems.begin(), ownedItems.end(),
                        [&](const auto& a, const auto& b) {
                            return lowerCopy(displayNameOf(a.first)) <
                                   lowerCopy(displayNameOf(b.first));
                        });
                    snprintf(header, sizeof(header),
                             "gold %lld   xp %lld   items %zu   rev %llu",
                             (long long)profile.gold, (long long)profile.xp,
                             ownedItems.size(),
                             (unsigned long long)profile.revision);
                    screenText(header, content.x, content.y, 0.30f,
                               {0.95f, 0.95f, 1.0f, 1.0f});
                    // Category filter + case-insensitive name/id search.
                    const float filterY = content.y + 24.0f;
                    const glm::vec4 filterOn{0.16f, 0.30f, 0.48f, 0.98f};
                    const glm::vec4 filterOff{0.10f, 0.12f, 0.18f, 0.98f};
                    auto filterButton = [&](const char* label, const char* id,
                                            const char* value, float x,
                                            float w) {
                        if (uiButton(engine.window(), label,
                                     {content.x + x, filterY, w, 22.0f},
                                     inventoryFilter == value ? filterOn
                                                              : filterOff,
                                     id).clicked) {
                            inventoryFilter = value;
                        }
                    };
                    filterButton("All", "rpg-inv-filter-all", "all", 0.0f, 54.0f);
                    filterButton("Weapons", "rpg-inv-filter-weapon", "weapon",
                                 58.0f, 84.0f);
                    filterButton("Upgrades", "rpg-inv-filter-upgrade", "upgrade",
                                 146.0f, 90.0f);
                    UITextInputOptions searchOptions;
                    searchOptions.maxLength = 48;
                    searchOptions.placeholder = "search items";
                    searchOptions.selectAllOnFocus = true;
                    searchOptions.interactive = true;
                    const UIRect searchRect{
                        content.x + 244.0f, filterY,
                        std::max(80.0f, content.w - 244.0f - 18.0f), 22.0f};
                    uiTextInputRender(engine.window(), "rpg-inv-search",
                                      searchRect, inventorySearchState,
                                      searchOptions);
                    auto categoryOf = [&](const std::string& itemId) {
                        for (const auto& offer : shop.offers())
                            if (offer.item == itemId) return offer.kind;
                        return std::string("item");
                    };
                    const float listTop = filterY + 30.0f;
                    const float detailH = 92.0f;
                    const float listBottom = content.y + content.h - detailH - 40.0f;
                    float rowY = listTop;
                    int drawn = 0;
                    int categoryMatches = 0;
                    int searchMatchCount = 0;
                    for (const auto& item : ownedItems) {
                        const std::string& itemId = item.first;
                        const int64_t count = item.second;
                        const std::string category = categoryOf(itemId);
                        if (inventoryFilter != "all" && category != inventoryFilter)
                            continue;
                        ++categoryMatches;
                        if (!searchMatches(itemId))
                            continue;
                        ++searchMatchCount;
                        if (rowY + rowH > listBottom) break;
                        ++drawn;
                        std::string name = displayNameOf(itemId);
                        char label[224];
                        snprintf(label, sizeof(label), "%s%s   x%lld   [%s]",
                                 name.c_str(),
                                 name == itemId ? " (unknown)" : "",
                                 (long long)count, category.c_str());
                        char rowId[128];
                        snprintf(rowId, sizeof(rowId), "rpg-inv-item-%s",
                                 itemId.c_str());
                        const bool selected = inventorySelected == itemId;
                        if (uiButton(engine.window(), label,
                                     {content.x, rowY, content.w - 18.0f,
                                      rowH - 3.0f},
                                     selected ? glm::vec4(0.20f, 0.34f, 0.46f, 0.98f)
                                              : glm::vec4(0.12f, 0.18f, 0.24f, 0.95f),
                                     rowId).clicked) {
                            inventorySelected = itemId;
                            StructuredLogger::instance().writeEvent(
                                StructuredCategory::General,
                                StructuredLevel::Important,
                                "inventory.ui.selection", "rpg-inventory-window",
                                "inventory item selected", 0,
                                {{"player", player.username},
                                 {"item_id", itemId}, {"name", name},
                                 {"category", category},
                                 {"profile_revision", profile.revision},
                                 {"source", "mouse"}},
                                __FILE__, __LINE__, __func__);
                        }
                        rowY += rowH;
                    }
                    if (drawn == 0)
                        screenText("No items in this filter", content.x,
                                   listTop, 0.26f,
                                   {0.8f, 0.85f, 0.9f, 1.0f});
                    // R-UI-TEXT-FOCUS-01: sample the effective query once per
                    // change so the filtered result is provable from the
                    // journal.
                    static std::string lastInventorySearch;
                    if (inventorySearchState.value != lastInventorySearch)
                    {
                        lastInventorySearch = inventorySearchState.value;
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::General,
                            StructuredLevel::Important,
                            "inventory.ui.search", "rpg-inventory-window",
                            "inventory search filter applied", 0,
                            {{"player", player.username},
                             {"query", inventorySearchState.value},
                             {"matches", searchMatchCount},
                             {"total", categoryMatches},
                             {"filter", inventoryFilter},
                             {"profile_revision", profile.revision},
                             {"source", "text_focus"}},
                            __FILE__, __LINE__, __func__);
                    }
                    // Detail panel.
                    const UIRect detail{content.x,
                                        content.y + content.h - detailH - 36.0f,
                                        content.w, detailH};
                    uiDrawRect(screenRect(detail),
                               {0.07f, 0.10f, 0.15f, 0.96f},
                               "rpg-inventory-detail");
                    uiDrawRectOutline(screenRect(detail),
                                      {0.35f, 0.55f, 0.75f, 0.7f},
                                      "rpg-inventory-detail-border");
                    const auto selectedIt = inventorySelected.empty()
                        ? profile.items.end()
                        : profile.items.find(inventorySelected);
                    if (selectedIt != profile.items.end()) {
                        std::string name = inventorySelected;
                        std::string description;
                        std::string kind = "item";
                        for (const auto& offer : shop.offers())
                            if (offer.item == inventorySelected) {
                                name = offer.name;
                                description = offer.description;
                                kind = offer.kind;
                                break;
                            }
                        char line[256];
                        snprintf(line, sizeof(line), "%s   x%lld   %s",
                                 name.c_str(), (long long)selectedIt->second,
                                 kind.c_str());
                        screenText(line, detail.x + 8.0f, detail.y + 6.0f,
                                   0.28f, {0.95f, 0.97f, 1.0f, 1.0f});
                        if (!description.empty())
                            screenText(description.c_str(), detail.x + 8.0f,
                                       detail.y + 28.0f, 0.24f,
                                       {0.78f, 0.84f, 0.92f, 1.0f});
                        if (kind == "weapon") {
                            if (uiButton(engine.window(), "Equip",
                                         {detail.x + 8.0f,
                                          detail.y + detailH - 30.0f,
                                          100.0f, 24.0f},
                                         {0.18f, 0.34f, 0.22f, 0.98f},
                                         "rpg-inv-equip").clicked) {
                                StructuredLogger::instance().writeEvent(
                                    StructuredCategory::General,
                                    StructuredLevel::Important,
                                    "inventory.equip.requested",
                                    "rpg-inventory-window",
                                    "inventory equip requested", 0,
                                    {{"player", player.username},
                                     {"item_id", inventorySelected},
                                     {"profile_revision", profile.revision}},
                                    __FILE__, __LINE__, __func__);
                                Terminal::instance().execute(
                                    "equipweapon " + inventorySelected);
                                StructuredLogger::instance().writeEvent(
                                    StructuredCategory::General,
                                    StructuredLevel::Important,
                                    "inventory.equip.dispatched",
                                    "rpg-inventory-window",
                                    "inventory equip dispatched to the shared weapon owner; weapon.equip.* owns the result",
                                    0,
                                    {{"player", player.username},
                                     {"item_id", inventorySelected},
                                     {"profile_revision", profile.revision}},
                                    __FILE__, __LINE__, __func__);
                            }
                        } else {
                            screenText("Passive item (no equip action)",
                                       detail.x + 8.0f, detail.y + 48.0f,
                                       0.24f, {0.72f, 0.76f, 0.82f, 1.0f});
                        }
                        // R-ITEM-DROP-01: one server transaction moves the copy
                        // from the profile to a session world entity.
                        if (uiButton(engine.window(), "Drop",
                                     {detail.x + (kind == "weapon"
                                                      ? 116.0f : 8.0f),
                                      detail.y + detailH - 30.0f,
                                      100.0f, 24.0f},
                                     {0.36f, 0.20f, 0.14f, 0.98f},
                                     "rpg-inv-drop").clicked) {
                            Terminal::instance().execute(
                                "item_drop " + inventorySelected);
                        }
                    } else {
                        screenText("Select an item to inspect it",
                                   detail.x + 8.0f, detail.y + 8.0f, 0.26f,
                                   {0.7f, 0.76f, 0.84f, 1.0f});
                    }
                    // Close.
                    const UIRect closeRow{content.x,
                                          content.y + content.h - 30.0f,
                                          120.0f, 26.0f};
                    if (uiButton(engine.window(), "Close", closeRow,
                                 {0.22f, 0.18f, 0.18f, 0.95f},
                                 "rpg-inventory-close").clicked) {
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::General,
                            StructuredLevel::Important, "inventory.ui.closed",
                            "rpg-inventory-window", "inventory window closed", 0,
                            {{"reason", "close_button"}}, __FILE__, __LINE__,
                            __func__);
                        windows.closeWindow("inventory", "close_button");
                    }
                }
            }
            windows.endFrame();
        }
    }

    // ── Hotbar from JSON config ────────────────────────────────────
    { MIMITA_PERF_SCOPE("HUD::Hotbar");
        auto readVal = [&](const char* id, float defaultVal) -> float {
            const GuiElement* el = hudLayout.get(id);
            return el ? el->x : defaultVal;
        };
        auto readCol = [&](const char* id, glm::vec4 defaultVal) -> glm::vec4 {
            const GuiElement* el = hudLayout.get(id);
            return el ? el->getBackgroundColorVec() : defaultVal;
        };
        auto readTextCol = [&](const char* id, glm::vec4 defaultVal) -> glm::vec4 {
            const GuiElement* el = hudLayout.get(id);
            return el ? el->getTextColorVec() : defaultVal;
        };

        float slotSize = readVal("hotbarSlotSize", 44.0f);
        float gap = readVal("hotbarGap", 7.0f);
        float yOffset = readVal("hotbarY", 70.0f);
        struct HotbarEntry {
            int logicalSlot = 0;
            const WeaponDefinition* definition = nullptr;
            std::string label;
            std::string shortName;
        };
        static std::vector<HotbarEntry> cachedEntries;
        static int cachedWeaponSetId = -1;
        static uint64_t cachedRegistryRevision = ~0ull;
        static int cachedConfiguredSlotCount = -1;
        static size_t cachedWeaponCount = 0;
        int configuredSlotCount = (int)readVal("hotbarSlotCount", 10.0f);
        auto& cfg = MimitaNet::CommunityServerConfig::instance();
        if (cfg.weaponSets().empty()) cfg.load();
        const int weaponSetId = MP_CONTEXT.communityWeaponSetId > 0
            ? MP_CONTEXT.communityWeaponSetId : 1;
        const auto* set = cfg.weaponSetById(weaponSetId);
        const uint64_t registryRevision = WeaponRegistry::instance().revision();
        const size_t weaponCount = set ? set->weapons.size() : 0;
        if (cachedWeaponSetId != weaponSetId ||
            cachedRegistryRevision != registryRevision ||
            cachedConfiguredSlotCount != configuredSlotCount ||
            cachedWeaponCount != weaponCount) {
            cachedWeaponSetId = weaponSetId;
            cachedRegistryRevision = registryRevision;
            cachedConfiguredSlotCount = configuredSlotCount;
            cachedWeaponCount = weaponCount;
            cachedEntries.clear();
            if (set && !(set->weapons.size() == 1 && set->weapons.front() == "*")) {
                for (int logicalSlot = 1; logicalSlot <= static_cast<int>(set->weapons.size()); ++logicalSlot) {
                    const auto* id = cfg.weaponForSlot(weaponSetId, logicalSlot);
                    const WeaponDefinition* def = id ? WeaponRegistry::instance().get(*id) : nullptr;
                    if (def && def->id != "nothing" && def->behaviorType != WeaponBehaviorType::None)
                        cachedEntries.push_back({logicalSlot, def,
                            logicalSlot == 10 ? "0" : std::to_string(logicalSlot), {}});
                }
            }
            if (cachedEntries.empty()) {
                for (int nativeSlot = 1; nativeSlot <= configuredSlotCount; ++nativeSlot) {
                    const WeaponDefinition* def = nullptr;
                    for (const auto& pair : WeaponRegistry::instance().all()) {
                        if (pair.second.slot == nativeSlot) {
                            def = &pair.second;
                            break;
                        }
                    }
                    if (def && def->id != "nothing" && def->behaviorType != WeaponBehaviorType::None)
                        cachedEntries.push_back({nativeSlot, def,
                            nativeSlot == 10 ? "0" : std::to_string(nativeSlot), {}});
                }
            }
            for (HotbarEntry& entry : cachedEntries) {
                entry.shortName = entry.definition->id.substr(0, 3);
                std::transform(entry.shortName.begin(), entry.shortName.end(),
                               entry.shortName.begin(), ::toupper);
            }
        }
        glm::vec4 bgEq = readCol("hotbarBgEquipped", {0.32f,0.32f,0.36f,0.95f});
        glm::vec4 bgNorm = readCol("hotbarBgNormal", {0.12f,0.12f,0.14f,0.92f});
        glm::vec4 borderEq = readTextCol("hotbarBorderEquipped", {1,1,1,1});
        glm::vec4 borderNorm = readTextCol("hotbarBorderNormal", {0.45f,0.45f,0.48f,1});
        glm::vec4 wepCol = readTextCol("hotbarWeaponColor", {0.55f,0.55f,0.58f,1});
        glm::vec4 wepColEq = readTextCol("hotbarWeaponColorEquipped", {1.0f,0.85f,0.35f,1});

        const int slotCount = static_cast<int>(cachedEntries.size());
        if (!arenaPresentation && uiHudShowHotbar() && slotCount > 0) {
            float totalWidth = slotSize * slotCount + gap * (slotCount - 1);
            float x = uiScreenW() * 0.5f - totalWidth * 0.5f;
            float y = uiScreenH() - yOffset;
            for (const HotbarEntry& entry : cachedEntries) {
                const WeaponDefinition* slotDef = entry.definition;
                bool equipped = player.equippedSlot == slotDef->slot;
                float size = equipped ? slotSize * 1.2f : slotSize;
                float offset = (size - slotSize) * 0.5f;
                UIRect rect{x - offset, y - offset, size, size};
                uiDrawRect(rect, equipped ? bgEq : bgNorm, "hotbar-slot");
                uiDrawRectOutline(rect, equipped ? borderEq : borderNorm, "hotbar-border");
                uiDrawText(entry.label.c_str(), rect.x + 5, rect.y + 16, 0.30f, {1,1,1,1});
                uiDrawText(entry.shortName.c_str(), rect.x + 13, rect.y + 34, 0.20f,
                           equipped ? wepColEq : wepCol);
                x += slotSize + gap;
            }
        }
    }

    // ── Self-healthbar (world-space, reuses NPC healthbar style) ──
    { MIMITA_PERF_SCOPE("HUD::WorldOverlays");
    const bool worldHealthbarsVisible = !arenaPresentation &&
        HealthbarConfig::instance().worldHealthbarsVisible();
    if (worldHealthbarsVisible) {
        if (!dead && !replayPlaybackActive) {
            Debug::log(Debug::Category::Gui,
                "[HEALTHBAR SELF] calling drawPlayerHealthbar hp=%d/%d pos=(%.2f %.2f %.2f)\n",
                player.currentHp, player.maxHp,
                player.pos.x, player.pos.y, player.pos.z);
            drawPlayerHealthbar(player, camera, "self-hp", "live_world");
        }
        for (const Npc& npc : npcSystem.all()) {
            if (npc.body.dead) {
                continue;
            }
            drawPlayerHealthbar(npc.body, camera, "npc-hp", "live_world",
                                enemyHealthbarForActor(npc.id));
        }
    }

    // Generic Lua-configured world-space labels (vehicle nametags etc.). The
    // native renderer resolves entity attachments and projects anchors through
    // the same DebugVis::projectToScreen + uiDrawText path used by
    // player-nameplates.cpp; no per-label render pipeline is created.
    if (!replayPlaybackActive && !mimita::game::replayExportRenderModeRef()) {
        WorldLabels::renderWorldLabels(
            camera, mpContext.localPlayerId,
            VehicleSystem::instance().localVehicleId(),
            static_cast<uint32_t>(PhysicalEntitySystem::instance().simulationTick()));
    }

    if (!mimita::game::replayExportRenderModeRef() || ReplayExportUI::showChatBubbles()) {
        renderChatBubbles(player.chatState.get(), player, camera);
        if (!replayPlaybackActive)
        {
            for (auto& kv : mpContext.remotePlayers)
                renderChatBubbles(kv.second.chatState.get(), kv.second, camera);
        }
        else
        {
            for (const auto& kv : gReplayChatStates)
            {
                auto actorIt = replayActorModels.find(kv.first);
                if (actorIt != replayActorModels.end() && actorIt->second)
                    renderChatBubbles(kv.second, *actorIt->second, camera);
            }
        }
    }

    // Typing indicators above players
    if (!mimita::game::replayExportRenderModeRef()) {
        renderTypingIndicator(player, camera, true);
        if (!replayPlaybackActive)
        {
            for (const auto& kv : mpContext.remotePlayers)
                renderTypingIndicator(kv.second, camera, false);
        }
    }

    if (mpContext.active)
    {
        static uint64_t lastHealthbarLogMs = 0;
        const uint64_t healthbarNowMs = MimitaNet::nowMs();
        const bool logHealthbars =
            mpContext.showDebugOverlay &&
            healthbarNowMs - lastHealthbarLogMs >= 1000;

        if (worldHealthbarsVisible) {
        for (const auto& kv : mpContext.remotePlayers)
        {
            const HealthbarRenderResult result =
                drawPlayerHealthbar(
                    kv.second, camera, "network-player-hp", "live_world",
                    enemyHealthbarForActor(kv.first));
            if (logHealthbars)
            {
                printf(
                    "[NET HEALTHBAR] entityId=%u owner=remote "
                    "health=%d/%d anchor=%s "
                    "world=(%.2f %.2f %.2f) screen=(%.1f %.1f) "
                    "distance=%.1f rendered=%d cull=%s\n",
                    kv.first,
                    kv.second.currentHp, kv.second.maxHp,
                    result.usedHeadTransform ? "head" : "fallback",
                    result.anchor.x, result.anchor.y, result.anchor.z,
                    result.screen.x, result.screen.y,
                    result.distance, (int)result.rendered,
                    healthbarCullReasonName(result.cullReason));
            }
        }

        // Server-authoritative NPCs render as network entities (no local
        // NpcSystem mirror), so draw their health bars here too.
        for (const auto& kv : mpContext.remoteNpcs)
        {
            if (kv.second.dead || kv.second.currentHp <= 0) continue;
            drawPlayerHealthbar(kv.second, camera, "network-npc-hp", "live_world",
                                enemyHealthbarForActor(kv.first));
        }
        } // worldHealthbarsVisible

        if (logHealthbars)
            lastHealthbarLogMs = healthbarNowMs;
    }
    } // HUD::WorldOverlays
    {
        static float hpLogTimer = 0.0f; hpLogTimer -= 0.016f;
        if (hpLogTimer <= 0.0f && !npcSystem.all().empty()) {
            hpLogTimer = 1.0f;
            printf("[PLAYER HP FRAME] hp=%d/%d pos=(%.1f %.1f %.1f)\n",
                   player.currentHp, player.maxHp,
                   player.pos.x, player.pos.y, player.pos.z);
        }
    }
    if (DebugConfig::DEBUG_MOVEMENT_HUD &&
        (!mimita::game::replayExportRenderModeRef() || ReplayExportUI::showDebugVis()))
    {
        char dbg[256];
        snprintf(dbg, sizeof(dbg), "dt %.3f grounded %d vel %.2f %.2f %.2f cam %.1f %.1f %.1f",
                 dt, (int)player.ground.onGround, player.vel.x, player.vel.y, player.vel.z,
                 camera.pos.x, camera.pos.y, camera.pos.z);
        uiDrawText(dbg, 24, 184, 0.30f, {1.0f, 0.9f, 0.45f, 1.0f});
    }
    }

    // ── Sprint stamina (mode-owned) ──────────────────────
    if (!arenaPresentation && player.movementState().sprint.staminaMax > 0.0f &&
        (player.movementState().sprint.active ||
         player.movementState().sprint.stamina < player.movementState().sprint.staminaMax - 0.01f))
    {
        const float barW = 220.0f;
        const float barH = 6.0f;
        const float x = uiScreenW() * 0.5f - barW * 0.5f;
        const float y = uiScreenH() - 92.0f;
        const float t = std::clamp(
            player.movementState().sprint.stamina / std::max(0.01f, player.movementState().sprint.staminaMax),
            0.0f, 1.0f);
        uiDrawRect({x, y, barW, barH}, {0.03f, 0.03f, 0.03f, 0.72f},
                   "stamina-bg");
        const glm::vec4 fill = player.movementState().sprint.exhausted
            ? glm::vec4(0.7f, 0.18f, 0.08f, 0.9f)
            : glm::vec4(0.92f, 0.72f, 0.18f, 0.9f);
        uiDrawRect({x, y, barW * t, barH}, fill, "stamina-fill");
        uiDrawRectOutline({x, y, barW, barH}, {0.85f, 0.85f, 0.85f, 0.55f},
                          "stamina-border");
    }

    // ── Chat Window ─────────────────────────────────────
    Debug::logThrottled(Debug::Category::Chat, "chat-trace-render-before", 1.0f,
                        "[CHAT TRACE 3 BEFORE HUD GATE] mimita::game::chatHistoryPtr()=%p chatOpen=%d\n",
                        (void*)mimita::game::chatHistoryPtr(),
                        (int)gChatWindowState.open);
    if (uiHudShowChat() && mimita::game::chatHistoryPtr() && (!mimita::game::replayExportRenderModeRef() || ReplayExportUI::showChat()))
    {
        renderChatWindow(gChatWindowState, engine.window(), gChatHistory,
                         gChatUiTickClock, uiScreenW(), uiScreenH());
        Debug::logThrottled(Debug::Category::Chat, "chat-trace-render-after", 1.0f,
                            "[CHAT TRACE 3 AFTER HUD RENDER] mimita::game::chatHistoryPtr()=%p chatOpen=%d\n",
                            (void*)mimita::game::chatHistoryPtr(),
                            (int)gChatWindowState.open);
    }
    else
    {
        Debug::warn(Debug::Category::Chat,
                    "[CHAT TRACE 3 PROBLEM] mimita::game::chatHistoryPtr() is NULL; renderChatWindow was skipped\n");
    }

    { MIMITA_PERF_SCOPE("HUD::Vehicle"); drawVehicleHud(); }
    { MIMITA_PERF_SCOPE("HUD::Interaction");
      InteractionSystem::instance().draw(camera); }
}



