#include "world/world.h"
#include "npc/npc.h"
#include "world/world-render.h"
#include "engine/engine-tick-setup.h"
#include "game/resident-state-module.h"
#include <filesystem>
#include "engine/engine.h"
#include "render/world-shader.h"
#include "terminal/terminal-state.h"
#include "video/frame-pacer.h"
#include "perf/perf.h"
#include "perf/perf-spike.h"
#include "analytics/analytics-manager.h"
#include "avatar/avatar.h"
#include "ragdoll/ragdoll-mode-config.h"

#include "crosshair/crosshair-config.h"
#include "config/gameplay-config.h"
#include "config/movement-config.h"
#include "config/networking-config.h"
#include "config/size-scaling-config.h"
#include "config/collision-lod-config.h"
#include "config/collision-config.h"
#include "config/material-config.h"
#include "impact/destructible-world-config.h"
#include "map/map-loader-collision.h"
#include "gui/hud/healthbar-config.h"
#include "gui/hud/reward-popup.h"
#include "config/killfeed-config.h"
#include "effects/hit-effects.h"
#include "effects/muzzle-flash-config.h"
#include "render/dynamic-light-config.h"
#include "render/dynamic-light.h"
#include "network/disagreement-visuals.h"
#include "config/camera-config.h"
#include "config/weapon-hitfx-config.h"
#include "config/impact-decals-config.h"
#include "config/weapon-tracers-config.h"
#include "config/ragdoll-death-config.h"
#include "config/spawn-velocity-config.h"
#include "npc/npc-difficulty-config.h"
#include "gamemode/gamemode.h"
#include "gamemode/gamemode-runtime-resolver.h"
#include "gamemode/match-roles.h"
#include "network/community-match-client.h"
#include "combat/actor-preset-weapons.h"
#include "npc/npc-behavior.h"
#include "gamemode/gamemode-map-pool.h"
#include "gamemode/map-config.h"
#include "network/multiplayer-context.h"
#include "map/map-authored-geometry.h"
#include "interaction/world-interaction-runtime.h"
#include "procedural/infinite-world-runtime.h"
#include "hot-reload/module-host.h"
#include "mapeditor/map-editor-config.h"
#include "luau/luau-code-editor.h"
#include "vehicles/vehicle-system.h"
#include "config/player-visuals-config.h"
#include "notifications/notifications.h"
#include "gui/gui-layout.h"
#include "debug/debug-visuals.h"
#include "debug/structured-log.h"
#include "gui/ui-system.h"
#include "devtools/terminal.h"
#include "terminal/weapon-commands.h"
#include "render/post-fx.h"
#include "killfeed/killfeed.h"

#include <chrono>
#include <fstream>
#include <nlohmann/json.hpp>

extern FramePacer gFramePacer;

// ── Hot-reload master gate ─────────────────────────────────
// Reads config/hotreload.json once at startup. When enabled=false,
// zero config files are polled for changes (no filesystem overhead).
// When enabled=true, polling is throttled to every N frames.
static bool sHotReloadEnabled = true;
static constexpr auto HOT_RELOAD_POLL_INTERVAL = std::chrono::milliseconds(500);

static void loadHotReloadConfig()
{
    std::ifstream f("config/hotreload.json");
    if (!f.is_open()) {
        sHotReloadEnabled = true; // default to enabled if file missing
        return;
    }
    try {
        nlohmann::json root;
        f >> root;
        sHotReloadEnabled = root.value("enabled", true);
        printf("[HOTRELOAD] Master gate: %s\n", sHotReloadEnabled ? "ENABLED" : "DISABLED");
    } catch (...) {
        sHotReloadEnabled = true;
    }
}

void engineTickSetup(Engine& engine, float& dt, bool& worldPassRan)
{
    { MIMITA_PERF_SCOPE("Setup::HotReloadDLL");
      static auto nextDllPoll = std::chrono::steady_clock::now();
      const auto dllNow = std::chrono::steady_clock::now();
      if (sHotReloadEnabled && dllNow >= nextDllPoll) {
          nextDllPoll = dllNow + HOT_RELOAD_POLL_INTERVAL;
          ModuleHost::instance().poll();
          auto& world = mimita::game::render::worldShader();
          if (world.ensureLoaded())
              world.reloadIfChanged();
      } }
    // gFramePacer.beginFrame() and Perf::beginFrame() are now called in
    // engineTick() BEFORE the first MIMITA_PERF_SCOPE so the scope stack
    // is empty when perfResetScopes() runs.
    { MIMITA_PERF_SCOPE("Setup::BeginFrame"); dt = engine.beginFrame(); }
    { MIMITA_PERF_SCOPE("Setup::Analytics"); AnalyticsManager::instance().update(dt); }
    { MIMITA_PERF_SCOPE("Setup::PlayerHotReload"); updatePlayerProceduralHotReload(dt); }
    { MIMITA_PERF_SCOPE("Setup::AvatarBackgroundResults");
      AvatarSystem::instance().pollBackgroundAvatarLoads(); }

    // Load hot-reload config once at startup
    static bool sFirstFrame = true;
    if (sFirstFrame) {
        loadHotReloadConfig();
        ModuleHost::instance().startup();
        RewardPopupConfig::instance().load();
        KillfeedConfig::instance().load();
        KillfeedManager::instance().setMode(KillfeedConfig::instance().data().mode);
        MapEditorConfig::instance().load();
        sFirstFrame = false;
    }

    // Poll on wall time so high render rates do not multiply filesystem checks.
    // Six checks per second keeps live tuning responsive without tying the cost
    // to how many frames the machine can render.
    const auto hotReloadNow = std::chrono::steady_clock::now();
    static auto nextHotReloadPoll = hotReloadNow;
    static int pendingPollGroups = 0;
    static int nextPollGroup = 0;
    const bool pollDue = pendingPollGroups == 0 && hotReloadNow >= nextHotReloadPoll;
    if (pollDue) {
        nextHotReloadPoll = hotReloadNow + HOT_RELOAD_POLL_INTERVAL;
        if (sHotReloadEnabled) {
            nextPollGroup = 0;
            pendingPollGroups = 5;
        }
        // R-EDITOR-SCRIPT-FILE-01: share the config scheduler, with a 1 Hz
        // limit for the single open Luau document.
        static auto nextScriptPoll = hotReloadNow;
        if (LuauCodeEditor::luaAutoReloadEnabled() &&
            hotReloadNow >= nextScriptPoll) {
            nextScriptPoll = hotReloadNow + std::chrono::seconds(1);
            LuauCodeEditor::pollOpenProjectScript();
        }
    }

    { MIMITA_PERF_SCOPE("Setup::ConfigPolling");
    if (pendingPollGroups > 0) {
        const int group = nextPollGroup++;
        --pendingPollGroups;
        switch (group) {
        case 0: {
            MIMITA_PERF_SCOPE("Setup::ConfigPolling::Game0");
            { MIMITA_PERF_SCOPE("Setup::ConfigPolling::Gameplay");
              GameplayConfig::instance().pollReload(); }
            { MIMITA_PERF_SCOPE("Setup::ConfigPolling::Movement");
              MovementJsonConfig::instance().pollReload(); }
            CrosshairConfig::instance().pollReload();
            pollWorldCrosshairConfig();
            pollCoolShotLineConfig();
            WeaponTracersConfig::instance().pollReload();
            HealthbarConfig::instance().pollReload();
            { MIMITA_PERF_SCOPE("Setup::ConfigPolling::HitEffects");
              HitEffects::pollReload(); }
            MuzzleFlashConfig::instance().pollReload();
            { MIMITA_PERF_SCOPE("Setup::ConfigPolling::DynamicLight");
              DynamicLightConfig::instance().pollReload(); }
            MapEditorConfig::instance().pollReload();
            { MIMITA_PERF_SCOPE("Setup::ConfigPolling::Vehicle");
              VehicleSystem::instance().pollReload(); }
            break; }
        case 1: {
            MIMITA_PERF_SCOPE("Setup::ConfigPolling::Game1");
            { MIMITA_PERF_SCOPE("Setup::ConfigPolling::Avatar");
              AvatarSystem::instance().pollHotReload(); }
            MimitaNet::pollDisagreementReload();
            CamConfig::instance().pollReload();
            SizeScalingConfig::instance().pollReload();
            { MIMITA_PERF_SCOPE("Setup::ConfigPolling::Ragdoll");
              RagdollModeConfig::instance().pollReload();
              RagdollDeathConfig::instance().pollReload(); }
            SpawnVelocityConfig::instance().pollReload();
            break; }
        case 2: {
            MIMITA_PERF_SCOPE("Setup::ConfigPolling::Game2");
            if (NpcDifficultyConfig::instance().pollReload())
            {
                static uint64_t lastNpcDifficultyRevision = 0;
                if (lastNpcDifficultyRevision != NpcDifficultyConfig::instance().revision())
                {
                    THE_NPC_SYSTEM.refreshDifficultyTuning();
                    lastNpcDifficultyRevision = NpcDifficultyConfig::instance().revision();
                }
            }
            { MIMITA_PERF_SCOPE("Setup::ConfigPolling::Gamemode");
              if (GamemodeRegistry::instance().pollReload()) {
                  auto& match = MimitaNet::CommunityMatchClient::instance();
                  if (match.active())
                      GamemodeRuntimeResolver::applyClient(
                          GamemodeRegistry::instance().get(match.mode()));
              } }
            { MIMITA_PERF_SCOPE("Setup::ConfigPolling::MatchRoles");
              if (MatchRoleRegistry::instance().pollReload()) {
                  MimitaNet::CommunityMatchClient::instance().refreshActorPreset();
                  ActorPresetWeapons::refresh();
              } }
            BehaviorProfileRegistry::instance().pollReload();
            RoleMovementCache::instance().pollReload();
            GamemodeMapPool::instance().pollReload();
            break; }
        case 3: {
            MIMITA_PERF_SCOPE("Setup::ConfigPolling::Game3");
            { MIMITA_PERF_SCOPE("Setup::ConfigPolling::Map");
              MimitaNet::MultiplayerContext* mp = mimita::game::mpContextPtr();
              if (mp && WORLD_LOADED && !ACTIVE_MAP_PATH.empty()) {
                  MimitaNet::mpApplyPendingMapConfig(*mp, THE_WORLD,
                                                     ACTIVE_MAP_PATH);
              }
              if (!ACTIVE_MAP_PATH.empty()) {
                  const std::string mapId = std::filesystem::path(ACTIVE_MAP_PATH).stem().string();
                  const uint64_t before =
                      authoredGeometrySignatureLive(MapConfigRegistry::instance().current());
                  if (!mapId.empty() && MapConfigRegistry::instance().current().mapId != mapId)
                      MapConfigRegistry::instance().load(mapId);
                  else
                      MapConfigRegistry::instance().pollReload();
                  const uint64_t after =
                      authoredGeometrySignatureLive(MapConfigRegistry::instance().current());
                  const bool alreadyApplied = mp &&
                      mp->appliedGeometrySignature == after;
                  if (after != before && !alreadyApplied && WORLD_LOADED &&
                      !mapId.empty()) {
                      const auto start = std::chrono::steady_clock::now();
                      if (applyAuthoredMapGeometry(THE_WORLD, mapId)) {
                          if (mp)
                              mp->appliedGeometrySignature = after;
                          const double durationMs =
                              std::chrono::duration<double, std::milli>(
                                  std::chrono::steady_clock::now() - start).count();
                          StructuredLogger::instance().writeEvent(
                              StructuredCategory::World, StructuredLevel::Important,
                              "map.geometry.client-applied", mapId,
                              "client rebuilt authored geometry after live map change",
                              0,
                              {{"map", mapId},
                               {"geometry_signature", after},
                               {"config_revision",
                                MapConfigRegistry::instance().revision()},
                               {"render_revision", THE_WORLD.render().renderRevision},
                               {"duration_ms", durationMs}});
                      }
                  }
              }
              WorldInteractionRuntime::instance().syncIfChanged(
                  MapConfigRegistry::instance().current(),
                  MapConfigRegistry::instance().revision());
            }
            WeaponHitFxConfig::instance().pollReload();
            ImpactDecalsConfig::instance().pollReload();
            NotificationSystem::instance().pollReload();
            { MIMITA_PERF_SCOPE("Setup::ConfigPolling::GuiLayout");
              GuiLayoutManager::instance().pollReload(); }
            { MIMITA_PERF_SCOPE("Setup::ConfigPolling::Networking");
              NetworkingConfig::instance().pollReload(); }
            PlayerVisualsConfig::instance().pollReload();
            PostFX::instance().pollReload();
            {
                const auto& cameraConfig = CamConfig::instance().data();
                int edgeMode = 4; // circle
                if (cameraConfig.lensDistortionEdgeMode == "black") edgeMode = 0;
                else if (cameraConfig.lensDistortionEdgeMode == "vignette") edgeMode = 1;
                else if (cameraConfig.lensDistortionEdgeMode == "clamp") edgeMode = 2;
                else if (cameraConfig.lensDistortionEdgeMode == "repeat") edgeMode = 3;
                PostFX::instance().setCameraLensDistortion(
                    cameraConfig.lensDistortion, cameraConfig.lensDistortionCurve,
                    cameraConfig.lensDistortionZoom, edgeMode,
                    cameraConfig.lensDistortionEdgeRadius,
                    cameraConfig.lensDistortionEdgeSoftness,
                    cameraConfig.lensDistortionEdgeDarkness,
                    cameraConfig.lensDistortionPeripheralBlur);
            }
            break; }
        case 4: {
            MIMITA_PERF_SCOPE("Setup::ConfigPolling::Game4");
            { MIMITA_PERF_SCOPE("Setup::ConfigPolling::CollisionLod");
              if (CollisionLodConfig::instance().pollHotReload())
                  redecimateCollision(THE_WORLD); }
            { MIMITA_PERF_SCOPE("Setup::ConfigPolling::Collision");
              CollisionConfig::instance().pollHotReload(); }
            MimitaImpact::MaterialConfig::instance().pollReload();
            MimitaImpact::DestructibleWorldConfig::instance().pollReload();
            RewardPopupConfig::instance().pollReload();
            { MIMITA_PERF_SCOPE("Setup::ConfigPolling::Killfeed");
              if (KillfeedConfig::instance().pollReload())
                  KillfeedManager::instance().setMode(KillfeedConfig::instance().data().mode); }
            break; }
        default:
            pendingPollGroups = 0;
            break;
        }
    }
    }

    { MIMITA_PERF_SCOPE("Setup::DynamicLights"); DynamicLightManager::instance().update(dt); }
    worldPassRan = false;

    { MIMITA_PERF_SCOPE("Setup::Debug");
      DebugVis::update();
      uiSetDebug(DebugVis::ui()); }
}
