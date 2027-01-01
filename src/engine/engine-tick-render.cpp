// Behavior rule R-OVERLAY-VISIBILITY-01 / issue-848a5ba01470
// 08 19 2026, 09 41
/* purpose
* Renders the active world, replay actors, weapons, effects, and post-processing.
* Produces the completed world pass in the default framebuffer for later UI.
* Reports replay-export world-pass completion through centralized diagnostics.
* Does NOT draw the centralized gameplay HUD or capture encoder pixels.
* Does NOT advance replay export job state or encode video frames.
* Does NOT own menus, terminal rendering, or UI input.
*/
#include "map/map-mesh-types.h"
#include <nlohmann/json.hpp>
#include "entities/player-geometry.h"
#include "video/video-presentation.h"
#include "engine/engine-tick-render.h"
#include "game/resident-state-module.h"
#include "game/gl-resource-bridge-module.h"
#include "engine/engine-tick-camera.h"
#include "engine/engine.h"
#include "terminal/terminal-state.h"
#include "mapeditor/map-editor.h"
#include "replay/replay-world.h"
#include "replay/replay-frame-provider.h"
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cmath>
#include <chrono>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <GLFW/glfw3.h>
#include <glm/gtc/type_ptr.hpp>
#include "camera.h"
#include "config.h"
#include "entities/player.h"
#include "entities/actor-part-transforms.h"
#include "entities/player-avatar-animations.h"
#include "gamemode/map-config.h"
#include "avatar/avatar.h"
#include "avatar/cosmetic-system.h"
#include "world/world.h"
#include "npc/npc.h"
#include "render/render-world.h"
#include "render/skybox.h"
#include "render/post-fx.h"
#include "render/render-player.h"
#include "shadow/shadow-render.h"
#include "shadow/shadow-config.h"
#include "render/lighting-config.h"
#include "render/environment-runtime.h"
#include "combat/weapon-system.h"
#include "combat/weapon-rocket-launcher.h"
#include "combat/weapon-registry.h"
#include "combat/melee-client.h"
#include "network/multiplayer-context.h"
#include "physics/physical-entity.h"
#include "audio/audio.h"
#include "combat/melee-rules-config.h"
#include "combat/death-system.h"
#include "ragdoll/ragdoll-mode.h"
#include "effects/effect-part.h"
#include "effects/hit-effects.h"
#include "effects/rain-system.h"
#include "effects/zombie-tower-effects.h"
#include "gamemode/disaster-environment.h"
#include "render/dynamic-light.h"
#include "map/map_loader.h"
#include "physics/physical-entity.h"
#include "vehicles/vehicle-render.h"
#include "vehicles/vehicle-system.h"
#include "procedural/procedural-world-client.h"

#include "pobjects/persistent-physics.h"
#include "debug/debug-visuals.h"
#include "rl_lab/rl_lab_runtime_ui.h"
#include "debug/debug-diag.h"
#include "debug/debug-log.h"
#include "debug/config-npc.h"
#include "debug/structured-log.h"
#include "debug/crash-handler.h"
#include "debug/transform-debug.h"
#include "network/badconn/badconn.h"
#include "network/multiplayer-context.h"
#include "network/community-match-client.h"
#include "gamemode/gamemode.h"
#include "game/objective-state.h"
#include "config/networking-config.h"
#include "engine/engine-tick-net.h"
#include "perf/perf.h"
#include "perf/perf-gpu.h"
#include "perf/perf-spike.h"
#include "replay/replay.h"
#include "replay/replay-export.h"
#include "replay/replay-factory.h"
#include "world/texture-store.h"
#include "gui/gui-element-render.h"
#include "gui/hud/player-nameplates.h"
#include "devtools/dev-npc-selection.h"
#include "config/player-settings.h"
#include "game/duel.h"
#include "video/frame-pacer.h"
#include "render/render-command.h"
#include "render/world-shader.h"
#include "render/shader-program.h"
#include "camera-projection.h"
#include "game/gl-resource-bridge-module.h"
#include "game/vr-bridge-module.h"

namespace r = mimita::game::render;

extern FramePacer gFramePacer;
extern void drawDebugLabels(const Camera& camera);

// Cinematic impact frame state for replay export
struct KillImpactFrame {
    bool active = false;
    int remainingTicks = 0;
    glm::vec3 victimPosition{0.0f};
    std::string victimId;
};
static KillImpactFrame gKillImpactFrame;
static std::unordered_map<std::string, bool> gActorPrevDead;
static std::unordered_map<std::string, std::string> gReplayActorAvatarNames;
static std::unordered_map<std::string, bool> gReplayActorPrevDead;

// Config-driven objective pulse sphere. Reads the replicated objective position
// and state from CommunityMatchClient and the visual policy from the active
// gamemode JSON. Draws a production VFX sphere (depth-tested) via the shared
// DebugVis filled-triangle buffer, flushed by DebugVis::flushTris later in the
// render pass. Cosmetic only; it never decides objective state.
static void renderObjectivePulse(const Camera& camera)
{
    const MimitaNet::CommunityMatchClient& match =
        MimitaNet::CommunityMatchClient::instance();
    if (!match.active()) return;

    const auto& obj = match.objective();
    // Only render while the objective is actually in the world: carried,
    // dropped, or planted (not inactive/defused/exploded).
    const uint8_t state = obj.state;
    const bool inWorld =
        state == (uint8_t)ObjectiveState::Carried ||
        state == (uint8_t)ObjectiveState::Dropped ||
        state == (uint8_t)ObjectiveState::Planted;
    if (!obj.active || obj.kind != (uint8_t)ObjectiveKind::Bomb || !inWorld)
        return;

    const Gamemode& gm = GamemodeRegistry::instance().get(match.mode());
    const GamemodeObjectiveVisual* visual = nullptr;
    for (const auto& def : gm.objectives) {
        if (def.kind == "bomb" || def.id == obj.id) { visual = &def.visual; break; }
    }
    if (!visual || !visual->enabled) return;

    const float period = visual->periodSeconds > 0.0f ? visual->periodSeconds : 1.5f;
    const float phase = (float)((MimitaNet::nowMs() % (uint64_t)(period * 1000.0f))) /
                        (period * 1000.0f);
    const float pulse = 0.5f * (1.0f - std::cos(phase * 6.2831853f));
    const float radius = visual->radius + visual->pulseAmplitude * pulse;

    glm::vec4 color(visual->color, visual->alpha);
    // Planted: shift toward a hot warning tint so the armed state reads clearly.
    if (state == (uint8_t)ObjectiveState::Planted)
        color = glm::vec4(1.0f, 0.15f, 0.05f, std::min(1.0f, visual->alpha + 0.2f));

    DebugVis::drawFilledSphere(camera, obj.position, radius, color);
}

// Melee shield presentation: a cyan ellipsoid whose color and alpha track the
// replicated remaining-durability fraction. It is presentation only and never
// changes the body collider or gameplay state.
static void renderMeleeShield(const Player& player, const Camera& camera,
                              bool active, float fraction)
{
    const auto& visual = MimitaMeleeRules::Config::instance().rules().shieldVisual;
    if (!visual.enabled || !active || player.dead)
        return;
    const auto& rules = MimitaMeleeRules::Config::instance();
    const glm::vec3 center = player.pos + visual.centerOffset;
    const float radius = 0.5f;
    const glm::vec3 scale(
        std::max(0.01f, visual.size.x),
        std::max(0.01f, visual.size.y),
        std::max(0.01f, visual.size.z));
    const glm::vec4 color = rules.shieldColor(std::clamp(fraction, 0.0f, 1.0f));
    DebugVis::drawFilledSphere(camera, center, radius, color, scale);
}

// Renders the replay scene's actors (and cinematic kill-impact overlay) into the
// currently bound framebuffer. Shared by the visible window path and the
// offscreen export FBO so the captured clip always matches what is displayed.
static void renderReplayActors(
    const ReplaySceneFrame& replayFrame,
    const Camera& cam,
    const glm::mat4& view,
    const glm::mat4& proj,
    Engine& engine,
    float dt,
    std::unordered_map<std::string, std::unique_ptr<Player>>& replayActorModels,
    std::unordered_map<std::string, WeaponViewModel>& replayWeaponModels)
{
    MIMITA_PERF_SCOPE("Rendering::ReplayActors::Total");
    for (const ReplayActorState& actorState : replayFrame.actors) {
        MIMITA_PERF_SCOPE("Rendering::ReplayActors::Actor");
        std::unique_ptr<Player>& actor = replayActorModels[actorState.id];

        // Detect life transition: was dead last tick, alive this tick = new life
        bool& wasDead = gReplayActorPrevDead[actorState.id];
        const bool isNewLife = wasDead && !actorState.dead;
        const bool firstCreation = !actor;
        wasDead = actorState.dead;

        if (firstCreation) {
            Perf::ScopedTimer actorCreationTimer("Rendering::ReplayActors::Create");
            // Create player without loading current account's character
            actor = std::make_unique<Player>(false);
            // Load the recorded character (not the current account's)
            if (!actorState.characterName.empty())
                actor->loadCharacter(actorState.characterName);
            else if (!actorState.modelPath.empty())
                actor->loadModel(actorState.modelPath.c_str());

            // Per-instance avatar path: does NOT mutate singleton
            if (!actorState.avatarName.empty()) {
                Perf::ScopedTimer avatarTimer("Rendering::ReplayActors::Avatar");
                AvatarSystem::instance().applyAvatarToPlayer(*actor, actorState.avatarName);
                Debug::warn(Debug::Category::Replay,
                    "[REPLAY AVATAR] first creation actorId='%s' type='%s' avatar='%s' atlas=%u model=%s\n",
                    actorState.id.c_str(), actorState.type.c_str(), actorState.avatarName.c_str(),
                    actor->avatarInstance ? actor->avatarInstance->atlasTexture : 0,
                    actor->avatarInstance ? actor->avatarInstance->definition.playerModel.c_str() : "?");
            } else {
                Perf::ScopedTimer avatarTimer("Rendering::ReplayActors::Avatar");
                AvatarSystem::instance().applyToPlayer(*actor);
                Debug::warn(Debug::Category::Replay,
                    "[REPLAY AVATAR] first creation actorId='%s' type='%s' fallback to local avatar\n",
                    actorState.id.c_str(), actorState.type.c_str());
            }
            gReplayActorAvatarNames[actorState.id] = actorState.avatarName;

            // Outfit texture fallback if avatar pipeline failed
            if (!actor->avatarInstance) {
                const std::string& outfitToUse =
                    !actorState.outfitPath.empty()
                        ? actorState.outfitPath
                        : REPLAY_PLAYER.outfitPath();
                if (!outfitToUse.empty()) {
                    std::uint32_t tex = gTextures.getPath(outfitToUse);
                    if (tex) {
                        for (auto& mesh : actor->geometry().physicalBody.partMeshes)
                            for (auto& batch : mesh.batches)
                                batch.texture = tex;
                        actor->geometry().bodyPartMeshes = actor->geometry().physicalBody.partMeshes;
                    }
                }
            }
            printf("[REPLAY] loaded actor '%s' character=%s model=%s\n",
                   actorState.id.c_str(),
                   actorState.characterName.c_str(),
                   actorState.modelPath.c_str());
        }
        // Life transition (respawn)
        if (actor && isNewLife) {
            // Rule: real player actors keep the same avatar for the whole replay
            if (actorState.type == "player") {
                Debug::warn(Debug::Category::Replay,
                    "[REPLAY AVATAR] respawn LOCKED actorId='%s' type='player' keeping existing avatar atlas=%u\n",
                    actorState.id.c_str(),
                    actor->avatarInstance ? actor->avatarInstance->atlasTexture : 0);
            } else {
                // NPC/remote actors: apply the recorded avatar for this life
                std::string avName = actorState.avatarName;
                // If frame has no avatarName, reuse previous (don't overwrite map with empty)
                if (avName.empty()) {
                    auto prevIt = gReplayActorAvatarNames.find(actorState.id);
                    if (prevIt != gReplayActorAvatarNames.end() && !prevIt->second.empty())
                        avName = prevIt->second;
                }
                if (!avName.empty()) {
                    AvatarSystem::instance().applyAvatarToPlayer(*actor, avName);
                    Debug::warn(Debug::Category::Replay,
                        "[REPLAY AVATAR] respawn actorId='%s' type='%s' avatar='%s' atlas=%u\n",
                        actorState.id.c_str(), actorState.type.c_str(), avName.c_str(),
                        actor->avatarInstance ? actor->avatarInstance->atlasTexture : 0);
                    gReplayActorAvatarNames[actorState.id] = avName;
                }
            }
        }
        actor->username = actorState.name;
        actor->currentHp = actorState.health;
        actor->maxHp = actorState.maxHealth;
        actor->dead = actorState.dead;
        actor->sizeScale = actorState.sizeScale;
        actor->vel = actorState.velocity;
        actor->ground.onGround = actorState.grounded;
        actor->ground.stableOnGround = actor->ground.onGround;
        actor->equippedWeaponId = actorState.weaponName;
        {
            MIMITA_PERF_SCOPE("Rendering::ReplayActors::ApplyPose");
            const AvatarAnimationSet* replayAnimSet = actor->avatarName().empty()
                ? nullptr : AvatarAnimationRegistry::instance().getAnimationSet(
                    actor->avatarName(), (std::uint32_t)replayFrame.tick);
            const WeaponDefinition* replayWeapon =
                WeaponRegistry::instance().get(actorState.weaponName);
            actor->hasValidWeapon = replayWeapon != nullptr;
            actor->equippedSlot = replayWeapon ? replayWeapon->slot : 0;
            actor->pos = actorState.position;
            actor->yaw = actorState.rotation.z;
            actor->vel = actorState.velocity;
            actor->dead = actorState.dead;
            actor->ground.onGround = actorState.grounded;
            actor->ground.stableOnGround = actorState.grounded;
            actor->movementSimulationTick = (std::uint32_t)replayFrame.tick;
            if (replayAnimSet && replayAnimSet->valid) {
                // Replay uses the same avatar clip state machine as live actors.
                const glm::vec3 replayAim(std::cos(glm::radians(actorState.rotation.z)),
                                          std::sin(glm::radians(actorState.rotation.z)), 0.0f);
                actor->updateProceduralAnimation(
                    dt, replayAim, actorState.position,
                    glm::length(glm::vec2(actorState.velocity.x, actorState.velocity.y)) > 0.1f);
            } else {
                // Legacy recordings without an avatar animation set keep the
                // explicitly recorded body-part pose.
                actor->applyReplayPose(
                    actorState.position,
                    actorState.rotation.z,
                    actorState.bodyParts.data(),
                    actorState.bodyPartCount);
            }
        }

        const bool hideFirstPersonActor =
            REPLAY_PLAYER.cameraController().mode() ==
                ReplayCameraMode::FirstPerson &&
            actorState.id == REPLAY_PLAYER.killerId();
        if (!hideFirstPersonActor) {
            const bool isImpactVictim = gKillImpactFrame.active &&
                actorState.id == gKillImpactFrame.victimId;
            if (isImpactVictim) {
                auto& shader = r::worldShader();
                r::uniform1i(shader.uniform("uUseColor"), 1);
                r::uniform4f(shader.uniform("uColor"), 1.0f, 1.0f, 1.0f, 1.0f);
                { MIMITA_PERF_SCOPE("Rendering::ReplayActors::Mesh");
                  actor->renderCurrentPose(shader.programObject(), view, proj); }
                { MIMITA_PERF_SCOPE("Rendering::ReplayActors::Cosmetics");
                  CosmeticSystem::instance().renderCosmetics(*actor, view, proj); }
                r::uniform1i(shader.uniform("uUseColor"), 0);
            } else {
                { MIMITA_PERF_SCOPE("Rendering::ReplayActors::Mesh");
                  actor->renderCurrentPose(
                      r::worldShader().programObject(),
                      view, proj); }
                { MIMITA_PERF_SCOPE("Rendering::ReplayActors::Cosmetics");
                  CosmeticSystem::instance().renderCosmetics(*actor, view, proj); }
            }
        }

        const WeaponDefinition* definition =
            WeaponRegistry::instance().get(
                actorState.weaponName);
        if (definition && !actorState.weaponModelPath.empty()) {
            WeaponDefinition replayDefinition = *definition;
            replayDefinition.modelPath = actorState.weaponModelPath;
            actor->equippedSlot = replayDefinition.slot;
            const std::string weaponKey =
                actorState.id + ":" + replayDefinition.id;
            WeaponViewModel& viewModel =
                replayWeaponModels[weaponKey];
            { MIMITA_PERF_SCOPE("Rendering::ReplayActors::WeaponUpdate");
              viewModel.update(
                  cam, *actor, dt, &replayDefinition, false,
                  nullptr, true); }

            if (gReplayExportVerbose &&
                (!viewModel.vao || viewModel.heldMesh.verts.empty())) {
                Debug::warn(Debug::Category::Replay,
                    "[REPLAY WEAPON] not drawable actor=%s weapon=%s path=%s vao=%u verts=%zu slot=%d\n",
                    actorState.id.c_str(), actorState.weaponName.c_str(),
                    actorState.weaponModelPath.c_str(), viewModel.vao,
                    viewModel.heldMesh.verts.size(), actor->equippedSlot);
            }
            { MIMITA_PERF_SCOPE("Rendering::ReplayActors::WeaponDraw");
              viewModel.render(
                  cam, *actor, replayDefinition.slot); }
        } else if (gReplayExportVerbose && !actorState.weaponName.empty() &&
                   actorState.weaponName != "none") {
            Debug::warn(Debug::Category::Replay,
                "[REPLAY WEAPON] skipped actor=%s weapon=%s registry=%d recordedPath=%s\n",
                actorState.id.c_str(), actorState.weaponName.c_str(),
                definition ? 1 : 0, actorState.weaponModelPath.c_str());
        }
    }
    if (gKillImpactFrame.active) {
        // Red sphere at death position
        const auto& deCfg = HitEffects::config().deathEllipsoid;
        EffectPartSystem::instance().spawnDeathEllipsoid(
            gKillImpactFrame.victimPosition,
            glm::vec3(0.0f, 0.0f, 1.0f),
            deCfg.length, deCfg.radius, deCfg.lifetime);
        // Full-screen black overlay (impact frame)
        static std::uint32_t impactVao = 0, impactVbo = 0;
        if (!impactVao) {
            float verts[] = { -1,-1,0, 3,-1,0, -1,3,0 };
            impactVao = mimita::game::genVertexArray();
            impactVbo = mimita::game::genBuffer();
            r::bindVertexArray(impactVao);
            r::bindBuffer(r::BufferTarget::Array, impactVbo);
            r::bufferData(r::BufferTarget::Array, impactVbo, verts, sizeof(verts),
                          r::BufferUsage::Static);
            r::enableVertexAttribArray(0);
            r::vertexAttribPointer(0, 3, r::VertexType::Float, false, 0, 0);
        }
        auto& shader = r::worldShader();
        r::disable(r::Capability::DepthTest);
        r::useProgram(shader.program());
        glm::mat4 id(1.0f);
        r::uniformMatrix4fv(shader.uniform("model"), 1, &id[0][0]);
        r::uniformMatrix4fv(shader.uniform("view"), 1, &id[0][0]);
        r::uniformMatrix4fv(shader.uniform("projection"), 1, &id[0][0]);
        r::uniform1i(shader.uniform("uUseColor"), 1);
        r::uniform4f(shader.uniform("uColor"), 0.0f, 0.0f, 0.0f, 0.6f);
        r::bindVertexArray(impactVao);
        r::drawArrays(r::Primitive::Triangles, 0, 3);
        r::enable(r::Capability::DepthTest);
        r::uniform1i(shader.uniform("uUseColor"), 0);
    }
}

static void drawScreenOverlay(Engine& engine, const glm::vec4& color)
{
    if (color.a <= 0.001f) return;
    static std::uint32_t vao = 0, vbo = 0;
    if (!vao) {
        float verts[] = { -1,-1,0, 3,-1,0, -1,3,0 };
        vao = mimita::game::genVertexArray();
        vbo = mimita::game::genBuffer();
        r::bindVertexArray(vao);
        r::bindBuffer(r::BufferTarget::Array, vbo);
        r::bufferData(r::BufferTarget::Array, vbo, verts, sizeof(verts),
                      r::BufferUsage::Static);
        r::enableVertexAttribArray(0);
        r::vertexAttribPointer(0, 3, r::VertexType::Float, false, 0, 0);
    }
    auto& shader = r::worldShader();
    r::disable(r::Capability::DepthTest);
    r::enable(r::Capability::Blend);
    r::blendFunc(r::BlendFactor::SrcAlpha, r::BlendFactor::OneMinusSrcAlpha);
    r::useProgram(shader.program());
    glm::mat4 id(1.0f);
    r::uniformMatrix4fv(shader.uniform("model"), 1, &id[0][0]);
    r::uniformMatrix4fv(shader.uniform("view"), 1, &id[0][0]);
    r::uniformMatrix4fv(shader.uniform("projection"), 1, &id[0][0]);
    r::uniform1i(shader.uniform("uUseColor"), 1);
    r::uniform4f(shader.uniform("uColor"),
                color.r, color.g, color.b, std::clamp(color.a, 0.0f, 1.0f));
    r::bindVertexArray(vao);
    r::drawArrays(r::Primitive::Triangles, 0, 3);
    r::disable(r::Capability::Blend);
    r::enable(r::Capability::DepthTest);
}

void engineTickRender(Engine& engine, float dt, bool& worldPassRan)
{
    DebugVis::resetCameraVolumeOverlays();
    // One decay per rendered frame for reconciliation catch-up offsets. Doing
    // it here (not in physicalEntityRenderTransform, which can be called several
    // times per frame) keeps the ease time exact.
    updatePhysicalEntityRenderOffsets(dt);
    // Full-rate shadow refresh avoids stale shadow depth between moving frames.
    // Mode 2 remains available for performance comparisons when fullscreen visuals are stable.
    constexpr int kShadowUpdateMode = 1;
    Player& player = THE_PLAYER;
    Camera& camera = THE_CAMERA;
    World& world = THE_WORLD;
    NpcSystem& npcSystem = THE_NPC_SYSTEM;
    WeaponSystem& weapons = THE_WEAPONS;
    bool& worldLoaded = WORLD_LOADED;
    GameState& gameState = GAME_STATE;
    auto& replayActorModels = REPLAY_ACTOR_MODELS;
    auto& replayWeaponModels = REPLAY_WEAPON_MODELS;
    auto& mpContext = MP_CONTEXT;
    auto& gReplayPlayer = REPLAY_PLAYER;
    { MIMITA_PERF_SCOPE("Rendering::Prepare::MeleeRules");
      MimitaMeleeRules::Config::instance().pollReload(); }

    // Hotness proof: journal which binary executed the render path. Throttled
    // to one record per second so the journal stays readable.
    {
        static std::uint64_t lastRenderPathMs = 0;
        static std::uint64_t renderPathFrames = 0;
        ++renderPathFrames;
        const std::uint64_t nowMs = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch())
                .count());
        if (nowMs - lastRenderPathMs >= 1000) {
            lastRenderPathMs = nowMs;
#ifdef MIMITA_GAME_DLL
            const char* renderPath = "dll";
#else
            const char* renderPath = "legacy";
#endif
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Rendering, StructuredLevel::Important,
                "game.render.path", "render", "render path identity", 0,
                nlohmann::json{{"path", renderPath},
                               {"frames", renderPathFrames}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }
    const bool meleePresentation =
        MimitaNet::CommunityMatchClient::instance().mode() == "ssbm";

    const bool replayPlaybackActive = gReplayPlayer.isPlaying();
    const bool isExporting = getReplayExportJob().state == ReplayExportJob::Capturing;
    bool replayRenderActive = replayPlaybackActive ||
        (isExporting && gReplayPlayer.totalTicks() > 0);
    if (isExporting) {
        replayRenderActive = true;
    }

    // During replay export: detect kills and apply cinematic impact frame
    { MIMITA_PERF_SCOPE("Rendering::Prepare::ReplayState");
    if (isExporting && replayRenderActive) {
        if (gKillImpactFrame.active) {
            gKillImpactFrame.remainingTicks--;
            if (gKillImpactFrame.remainingTicks <= 0)
                gKillImpactFrame.active = false;
        }
        if (const ReplaySceneFrame* rf = gReplayPlayer.currentSceneFrame()) {
            for (const ReplayActorState& as : rf->actors) {
                bool& wasDead = gActorPrevDead[as.id];
                if (!wasDead && as.dead) {
                    gKillImpactFrame.active = true;
                    gKillImpactFrame.remainingTicks = 3;
                    gKillImpactFrame.victimPosition = as.position;
                    gKillImpactFrame.victimId = as.id;
                }
                wasDead = as.dead;
            }
        }
    } else {
        gKillImpactFrame.active = false;
        gKillImpactFrame.remainingTicks = 0;
        gKillImpactFrame.victimId.clear();
        gActorPrevDead.clear();
        gReplayActorPrevDead.clear();
        gReplayActorAvatarNames.clear();
    }
    } // Rendering::Prepare::ReplayState

    // Resolve the authored map environment before any owner consumes it.
    { MIMITA_PERF_SCOPE("Rendering::Environment::Update");
      mimita::game::render::EnvironmentRuntime::instance().update(dt); }

    // Update skybox animations and check for hot-reload
    { MIMITA_PERF_SCOPE("Rendering::Skybox::Reload"); gSkybox.pollReload(); }
    { MIMITA_PERF_SCOPE("Rendering::Skybox::Update"); gSkybox.update(dt); }

    {
    diagRenderFrameBegin(dt);
    { MIMITA_PERF_SCOPE("Rendering::Shadows");
      static uint32_t shadowFrameCounter = 0;
      static bool shadowModeLogged = false;
      if (!shadowModeLogged) {
          StructuredLogger::instance().writeEvent(
              StructuredCategory::Rendering, StructuredLevel::Important,
              "render.shadow_update_mode", "shadow-update-mode",
              "selected shadow map update cadence", 0,
              {{"mode", kShadowUpdateMode},
               {"updates_every_frame", kShadowUpdateMode == 1}},
              __FILE__, __LINE__, __func__);
          shadowModeLogged = true;
      }
      const bool renderShadowThisFrame = kShadowUpdateMode == 1 ||
          (kShadowUpdateMode == 2 && (shadowFrameCounter++ & 1u) == 0u);
      if (renderShadowThisFrame) {
          Perf::ScopedTimer _shadowDraw("Rendering::Shadows::Draw");
          recordCrashBreadcrumb("render-frame", "shadow-map begin");
          PerfGpu::beginRegion("GPU::Shadows");
          renderShadowMap(world, camera.pos);
          PerfGpu::endRegion();
          recordCrashBreadcrumb("render-frame", "shadow-map end");
      } }
    r::viewport(0, 0, engine.renderer->width, engine.renderer->height);
    { MIMITA_PERF_SCOPE("Rendering::PostFX::Bind"); PostFX::instance().bindFBO(); }
    diagRenderStage(1);
    // Skybox renders first (if loaded), otherwise fall back to mesh-based sky
    { MIMITA_PERF_SCOPE("Rendering::World");
    recordCrashBreadcrumb("render-frame", "world pass begin");
    PerfGpu::beginRegion("GPU::World");
    if (gSkybox.isEnabled()) {
        { MIMITA_PERF_SCOPE("Rendering::World::Skybox"); gSkybox.render(camera); }
    } else {
        { MIMITA_PERF_SCOPE("Rendering::World::Sky"); renderSky(world, camera); }
    }
    { MIMITA_PERF_SCOPE("Rendering::World::Mesh"); renderWorld(world, camera); }
    PerfGpu::endRegion();
    recordCrashBreadcrumb("render-frame", "world pass end");
    }
    { MIMITA_PERF_SCOPE("Rendering::World::Finalize"); PostFX::instance().consumeMagentaTest(); }
    diagRenderStage(2);
    {
        static uint64_t renderLogFrame = 0;
        if (gReplayExportVerbose &&
            (renderLogFrame++ % 60 == 0 || getReplayExportJob().state == ReplayExportJob::Capturing)) {
            Debug::log(Debug::Category::Replay, "[EXPORTTRACE] RENDER: replayRenderActive=%d hasSceneFrame=%d exportState=%d",
                   (int)replayRenderActive,
                   gReplayPlayer.currentSceneFrame() ? 1 : 0,
                   (int)getReplayExportJob().state);
        }
    }
    mimita::game::replayExportRenderModeRef() = isReplayExportActive();

    if (gReplayExportVerbose && isExporting)
        Debug::logThrottled(Debug::Category::Replay, "replay-export-ui-world", 1.0f,
            "[replay-export-ui] frame=%u world pass begin renderMode=%d viewport=%dx%d\n",
            getReplayExportJob().capturedTicks, (int)mimita::game::replayExportRenderModeRef(),
            engine.renderer->width, engine.renderer->height);
    if (replayRenderActive) {
        gReplayPlayer.pollPoseInvariant();
        const double tRender0 = replayExportNowSec();
        const bool providerFrameActive = ReplayFrameProvider::syntheticCaptureActive();
        const ReplaySceneFrame* replayFrame = ReplayFrameProvider::syntheticSceneFrame();
        if (!replayFrame) replayFrame = gReplayPlayer.currentSceneFrame();
        if (replayFrame) {
            ReplaySceneFrame presentedFrame;
            if (!providerFrameActive && ReplayWorld::isLoaded() &&
                ReplayWorld::applyPresentation(*replayFrame, presentedFrame)) {
                replayFrame = &presentedFrame;
            }
            const glm::mat4 replayView = camera.getView();
            const glm::mat4 replayProj = camera.getProj(
                (float)engine.renderer->sceneWidth,
                (float)engine.renderer->sceneHeight);
            { MIMITA_PERF_SCOPE("Rendering::ReplayActors");
              renderReplayActors(
                  *replayFrame, camera, replayView, replayProj,
                  engine, dt, replayActorModels, replayWeaponModels); }
            if (providerFrameActive)
                ReplayFrameProvider::renderSyntheticInserted(camera);
            else if (ReplayWorld::isLoaded())
                ReplayWorld::renderPresentationMarkers(camera);
            if (const WeaponDefinition* replayRocket =
                    WeaponRegistry::instance().get("rocket_launcher")) {
                WeaponRocketLauncher::render(
                    replayRocketState(), camera, *replayRocket);
            }
        }
        gExportFrameTimings.renderMs += (replayExportNowSec() - tRender0) * 1000.0;
    } else {
        { MIMITA_PERF_SCOPE("Rendering::Actors");
        recordCrashBreadcrumb("render-frame", "actors begin");
        PerfGpu::beginRegion("GPU::Actors");
        beginPlayerTrailBatch();
        static uint32_t remoteWeaponFrameCounter = 0;
        const bool updateRemoteWeaponAnimation =
            (remoteWeaponFrameCounter++ & 1u) == 0u;
        if (player.spawnFlashTimer > 0.0f)
            drawScreenOverlay(engine, glm::vec4(0.0f, 0.0f, 0.0f, 1.0f));
        if (player.darkbangTimer > 0.0f && player.darkbangIntensity > 0.001f)
            drawScreenOverlay(engine, glm::vec4(0.0f, 0.0f, 0.0f,
                player.darkbangIntensity));
        {
            const MapObjectiveConfig& localMapConfig =
                MapConfigRegistry::instance().current();
            if (const AuthoredActor* pcActor =
                    ActorParts::findPlayerCharacterActor(localMapConfig);
                pcActor &&
                ActorParts::actorHasPrimitiveParts(localMapConfig.attachments,
                                                    pcActor->id)) {
                const std::string rigSignature = "primitive/" + pcActor->id +
                    "/" + std::to_string(MapConfigRegistry::instance().revision());
                if (player.renderModelKey() != rigSignature ||
                    !player.modelLoaded || !ActorParts::isPrimitiveRig(player)) {
                    ActorParts::PrimitiveRigStats rigStats;
                    const bool built = ActorParts::buildPrimitiveRig(
                        player, *pcActor, localMapConfig.attachments,
                        rigSignature, &rigStats);
                    if (built) player.setAvatarName("primitive_actor");
                    static std::unordered_set<std::string> loggedLocalBinds;
                    const std::string key = pcActor->id + ":" + rigSignature;
                    if (loggedLocalBinds.insert(key).second) {
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Avatar,
                            StructuredLevel::Important,
                            built ? "client.player.primitive.bind"
                                  : "client.player.primitive.bind_failed",
                            pcActor->id,
                            built ? "local player bound to authored primitive-part character"
                                  : "local player primitive-part character bind rejected",
                            0,
                            nlohmann::json{
                                {"authored_actor_id", pcActor->id},
                                {"avatar", "primitive_actor"},
                                {"built", built},
                                {"parts", rigStats.parts},
                                {"rejected", rigStats.rejected},
                                {"error", rigStats.error},
                                {"names", rigStats.names},
                                {"model_loaded", player.modelLoaded},
                                {"source", "client_local_player"}},
                            __FILE__, __LINE__, __FUNCTION__);
                    }
                }
            }
        }
        { MIMITA_PERF_SCOPE("Rendering::Actors::LocalPlayer");
          recordCrashBreadcrumb("render-frame", "local player begin");
          Perf::state().renderPerf.actorLocal++;
          try {
              renderPlayer(player, camera);
          } catch (const std::exception& ex) {
              recordCrashBreadcrumb("render-local-player", "exception=%s", ex.what());
              throw;
          } catch (...) {
              recordCrashBreadcrumb("render-local-player", "unknown exception");
              throw;
          }
          recordCrashBreadcrumb("render-frame", "local player end");
        }
        clientProceduralTeleportShieldRender(player, camera);
        MimitaMelee::drawActiveHitbox(player, camera);
        if (meleePresentation) {
            renderMeleeShield(player, camera,
                              MimitaMelee::shieldHeld() || player.meleeShieldActive,
                              player.meleeShieldFraction);
        }
        // Draw the local weapon now while the shared viewmodel still contains
        // the local transform calculated during WeaponSystem::update().
        // This prevents renderRemoteWeapon (below) from overwriting the transform
        // before the local weapon renders.
        if (!replayPlaybackActive)
            { Perf::ScopedTimer _wr("WeaponRender");
              Perf::ScopedTimer _localWeapon("Rendering::Actors::LocalWeapon");
              weapons.render(camera, player); }
        const auto& communityMatch =
            MimitaNet::CommunityMatchClient::instance();
        int localOutlineTeam = player.matchTeam;
        const uint8_t replicatedLocalTeam =
            communityMatch.localTeam(mpContext.localPlayerId);
        if (replicatedLocalTeam != 0xFF)
            localOutlineTeam = static_cast<int>(replicatedLocalTeam);
        if (mpContext.active) {
            MIMITA_PERF_SCOPE("Rendering::Actors::NetworkEntities");
            const glm::mat4 remoteViewProjection =
                camera.getProj(static_cast<float>(engine.renderer->sceneWidth),
                               static_cast<float>(engine.renderer->sceneHeight)) *
                camera.getView();
            const auto remoteActorVisible = [&](const Player& actor) {
                const glm::vec4 clip = remoteViewProjection *
                    glm::vec4(actor.pos + glm::vec3(0.0f, 0.0f, 1.0f), 1.0f);
                if (clip.w <= 0.0f)
                    return false;
                // LOD tier 4: actors this far away are culled from the remote
                // draw and animation path entirely (client cost phase 1).
                if (clip.w > 150.0f)
                    return false;
                const float margin = clip.w * 0.25f;
                return std::abs(clip.x) <= clip.w + margin &&
                       std::abs(clip.y) <= clip.w + margin &&
                       clip.z >= -clip.w - margin &&
                       clip.z <= clip.w + margin;
            };
            // Presentation distance band for evidence only: 0 near (<25 m),
            // 1 mid (25-75 m), 2 far (75-150 m). The draw cull already removes
            // >150 m (docs/specs/performance/culling-and-work-avoidance.md).
            const auto remoteLodBand = [&](const Player& actor) -> int {
                const float distanceM = glm::length(actor.pos - camera.pos);
                return distanceM < 25.0f ? 0 : (distanceM < 75.0f ? 1 : 2);
            };
            // Bounded jitter evidence: once per second per actor, record the
            // snapshot target, interpolated render position, and previous
            // position so a two-position flicker is visible in events.jsonl.
            const auto traceReplica = [&](uint32_t id, const Player& actor,
                                          const MimitaNet::EntityInterpolationState* interp,
                                          const char* kind) {
                static std::unordered_map<uint32_t, uint64_t> lastTraceMs;
                const uint64_t now = static_cast<uint64_t>(
                    std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now().time_since_epoch()).count());
                auto& last = lastTraceMs[id];
                if (last != 0 && now - last < 1000) return;
                last = now;
                nlohmann::json fields{
                    {"entity_id", id}, {"kind", kind},
                    {"dead", actor.dead}, {"position", {actor.pos.x, actor.pos.y, actor.pos.z}},
                    {"spawn_generation", actor.spawnGeneration}};
                if (interp) {
                    fields["has_target"] = interp->hasTarget;
                    if (interp->hasTarget) {
                        fields["target_position"] = {interp->target.position.x,
                            interp->target.position.y, interp->target.position.z};
                        fields["target_server_tick"] = interp->target.serverTick;
                        fields["target_spawn_generation"] = interp->target.spawnGeneration;
                        fields["has_previous"] = interp->hasPrevious;
                        fields["previous_position"] = {interp->previous.position.x,
                            interp->previous.position.y, interp->previous.position.z};
                        fields["step_m"] = glm::length(actor.pos - interp->previous.position);
                    }
                }
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Rendering, StructuredLevel::Important,
                    "actor.replica.trace", std::to_string(id),
                    "remote actor render position evidence", 0, fields);
            };
            const MapObjectiveConfig& actorMapConfig =
                MapConfigRegistry::instance().current();
            const auto authoredActorForReplica =
                [&](const Player& actor) -> const AuthoredActor* {
                    if (actor.username.empty()) return nullptr;
                    const auto matchesWireName =
                        [&](const std::string& full) {
                            if (actor.username == full) return true;
                            // Snapshot displayName is capped at 31 bytes
                            // (MAX_NAME_BYTES - 1); actor IDs are longer, so a
                            // full-width prefix match still resolves the same
                            // authored actor on the runtime replica.
                            return actor.username.size() >= 31 &&
                                full.size() > actor.username.size() &&
                                full.compare(0, actor.username.size(),
                                             actor.username) == 0;
                        };
                    const AuthoredActor* prefixMatch = nullptr;
                    int prefixMatches = 0;
                    for (const AuthoredActor& authored :
                         actorMapConfig.authoredActors) {
                        if (!authored.enabled) continue;
                        if (actor.username == authored.id ||
                            (!authored.name.empty() &&
                             actor.username == authored.name))
                            return &authored;
                        if (matchesWireName(authored.id) ||
                            (!authored.name.empty() &&
                             matchesWireName(authored.name))) {
                            prefixMatch = &authored;
                            ++prefixMatches;
                        }
                    }
                    return prefixMatches == 1 ? prefixMatch : nullptr;
                };
            uint64_t sDrawnNpcs = 0;
            uint64_t sBandNear = 0;
            uint64_t sBandMid = 0;
            uint64_t sBandFar = 0;
            for (auto& kv : mpContext.remotePlayers) {
                Perf::state().renderPerf.actorRemotePlayers++;
                if (kv.second.dead) continue;
                if (!remoteActorVisible(kv.second))
                    continue;
                auto interpIt = mpContext.remotePlayerInterpolation.find(kv.first);
                traceReplica(kv.first, kv.second,
                    interpIt != mpContext.remotePlayerInterpolation.end() ? &interpIt->second : nullptr,
                    "remote_player");
                int remoteTeam = kv.second.matchTeam;
                const uint8_t replicatedTeam =
                    communityMatch.teamForActor(kv.first);
                if (replicatedTeam != 0xFF)
                    remoteTeam = static_cast<int>(replicatedTeam);
                try {
                    renderNetworkPlayer(kv.second, camera, kv.first, false,
                                        localOutlineTeam, remoteTeam);
                    if (meleePresentation)
                        renderMeleeShield(kv.second, camera,
                                          kv.second.meleeShieldActive,
                                          kv.second.meleeShieldFraction);
                    weapons.renderRemoteWeapon(kv.first, kv.second, camera, dt,
                                               updateRemoteWeaponAnimation);
                } catch (const std::exception& ex) {
                    recordCrashBreadcrumb("render-remote-player",
                        "entity=%u exception=%s", kv.first, ex.what());
                    throw;
                } catch (...) {
                    recordCrashBreadcrumb("render-remote-player",
                        "entity=%u unknown exception", kv.first);
                    throw;
                }
            }
            {
            MIMITA_PERF_SCOPE("Rendering::Actors::NetworkEntities::Loop");
            for (auto& kv : mpContext.remoteNpcs) {
                Perf::state().renderPerf.actorRemoteNpcs++;
                if (kv.second.dead) continue;
                const AuthoredActor* authoredActor =
                    authoredActorForReplica(kv.second);
                const bool primitiveActor = authoredActor &&
                    ActorParts::actorHasPrimitiveParts(
                        actorMapConfig.attachments, authoredActor->id);
                ActorParts::TransformStats actorPartStats;
                std::vector<ActorParts::TransformBackup> actorPartBackups;
                if (authoredActor && !primitiveActor) {
                    actorPartBackups = ActorParts::applyTransforms(
                        kv.second, *authoredActor, actorMapConfig.attachments,
                        false, actorPartStats);
                } else if (primitiveActor) {
                    const std::string rigSignature = "primitive/" +
                        authoredActor->id + "/" +
                        std::to_string(MapConfigRegistry::instance().revision());
                    if (kv.second.renderModelKey() != rigSignature ||
                        !kv.second.modelLoaded ||
                        !ActorParts::isPrimitiveRig(kv.second)) {
                        ActorParts::PrimitiveRigStats rigStats;
                        const bool built = ActorParts::buildPrimitiveRig(
                            kv.second, *authoredActor,
                            actorMapConfig.attachments, rigSignature,
                            &rigStats);
                        kv.second.username = authoredActor->name.empty()
                            ? authoredActor->id : authoredActor->name;
                        static std::unordered_set<std::string> loggedClientRigs;
                        const std::string key = authoredActor->id + ":" +
                            rigSignature;
                        if (loggedClientRigs.insert(key).second) {
                            StructuredLogger::instance().writeEvent(
                                StructuredCategory::Rendering,
                                StructuredLevel::Important,
                                "map-editor.actor.primitive.rig.built",
                                authoredActor->id,
                                built ? "client runtime primitive actor rig built"
                                      : "client runtime primitive actor rig rejected",
                                0,
                                nlohmann::json{
                                    {"actor_id", authoredActor->id},
                                    {"npc_id", kv.first},
                                    {"built", built},
                                    {"parts", rigStats.parts},
                                    {"rejected", rigStats.rejected},
                                    {"error", rigStats.error},
                                    {"names", rigStats.names},
                                    {"source", "client_runtime"}},
                                __FILE__, __LINE__, __FUNCTION__);
                        }
                    }
                }
                struct AuthoredPartRenderGuard
                {
                    Player& player;
                    const std::vector<ActorParts::TransformBackup>& backups;
                    ~AuthoredPartRenderGuard()
                    {
                        ActorParts::restoreTransforms(player, backups);
                    }
                } actorPartGuard{kv.second, actorPartBackups};
                if (authoredActor && actorPartStats.applied > 0) {
                    static std::unordered_set<std::string> loggedRuntimeParts;
                    if (loggedRuntimeParts.insert(authoredActor->id).second) {
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Rendering,
                            StructuredLevel::Important,
                            "map-editor.actor.parts.runtime.applied",
                            authoredActor->id,
                            "authored actor part position/rotation applied to runtime replica",
                            0,
                            nlohmann::json{
                                {"actor_id", authoredActor->id},
                                {"npc_id", kv.first},
                                {"applied", actorPartStats.applied},
                                {"missing", actorPartStats.missing},
                                {"position", true},
                                {"rotation", true},
                                {"scale_runtime", false},
                                {"collision_runtime", false},
                                {"source", "client_runtime"}},
                            __FILE__, __LINE__, __FUNCTION__);
                    }
                } else if (authoredActor && !primitiveActor) {
                    static std::unordered_set<std::string> loggedUnresolvedParts;
                    if (loggedUnresolvedParts.insert(authoredActor->id).second) {
                        std::string firstSourceModel;
                        std::string firstSourceNode;
                        for (const MapAttachment& attachment :
                             actorMapConfig.attachments) {
                            if (attachment.parentKind != "authored_actor" &&
                                attachment.parentKind != "attachment")
                                continue;
                            const nlohmann::json doc = nlohmann::json::parse(
                                attachment.value, nullptr, false);
                            const std::string sourceModel =
                                doc.is_object() ? doc.value("source_model", std::string())
                                                : std::string();
                            if (sourceModel.empty()) continue;
                            if (attachment.id.rfind(authoredActor->id, 0) == 0) {
                                firstSourceModel = sourceModel;
                                firstSourceNode = doc.value("source_node", std::string());
                                break;
                            }
                        }
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Rendering,
                            StructuredLevel::Important,
                            "map-editor.actor.parts.runtime.unresolved",
                            authoredActor->id,
                            "authored actor runtime replica has no applied part transforms yet",
                            0,
                            nlohmann::json{
                                {"actor_id", authoredActor->id},
                                {"npc_id", kv.first},
                                {"username", kv.second.username},
                                {"applied", actorPartStats.applied},
                                {"missing", actorPartStats.missing},
                                {"model_loaded", kv.second.modelLoaded},
                                {"render_model_key", kv.second.renderModelKey()},
                                {"node_count", kv.second.geometry().nodes.size()},
                                {"first_source_model", firstSourceModel},
                                {"first_source_node", firstSourceNode}},
                            __FILE__, __LINE__, __FUNCTION__);
                    }
                }
                if (!authoredActor && kv.second.username.rfind("actor_", 0) == 0) {
                    static std::unordered_set<std::string> loggedMissingActors;
                    if (loggedMissingActors.insert(kv.second.username).second) {
                        StructuredLogger::instance().writeEvent(
                            StructuredCategory::Rendering,
                            StructuredLevel::Important,
                            "map-editor.actor.parts.runtime.unresolved",
                            kv.second.username,
                            "remote npc username did not resolve to authored actor",
                            0,
                            nlohmann::json{
                                {"npc_id", kv.first},
                                {"username", kv.second.username},
                                {"reason", "authored_actor_not_found"},
                                {"model_loaded", kv.second.modelLoaded},
                                {"render_model_key", kv.second.renderModelKey()}},
                            __FILE__, __LINE__, __FUNCTION__);
                    }
                }
                if (!remoteActorVisible(kv.second))
                    continue;
                auto interpIt = mpContext.remoteNpcInterpolation.find(kv.first);
                traceReplica(kv.first, kv.second,
                    interpIt != mpContext.remoteNpcInterpolation.end() ? &interpIt->second : nullptr,
                    "remote_npc");
                int remoteTeam = kv.second.matchTeam;
                const uint8_t replicatedTeam =
                    communityMatch.teamForActor(kv.first);
                if (replicatedTeam != 0xFF)
                    remoteTeam = static_cast<int>(replicatedTeam);
                try {
                    MIMITA_PERF_SCOPE("Rendering::Actors::NetworkEntities::Draw");
                    renderNetworkPlayer(kv.second, camera, kv.first, false,
                                        localOutlineTeam, remoteTeam);
                    const int lodBand = remoteLodBand(kv.second);
                    if (lodBand == 0) ++sBandNear;
                    else if (lodBand == 1) ++sBandMid;
                    else ++sBandFar;
                    {
                        MIMITA_PERF_SCOPE("Combat::RemoteWeapon");
                        weapons.renderRemoteWeapon(kv.first, kv.second, camera, dt,
                                                   updateRemoteWeaponAnimation);
                    }
                    ++sDrawnNpcs;
                } catch (const std::exception& ex) {
                    recordCrashBreadcrumb("render-remote-npc",
                        "entity=%u exception=%s", kv.first, ex.what());
                    throw;
                } catch (...) {
                    recordCrashBreadcrumb("render-remote-npc",
                        "entity=%u unknown exception", kv.first);
                    throw;
                }
            }
            }
            // Actor budget evidence, 1 Hz: how many replicated actors exist,
            // how many passed the frustum test and were drawn this second.
            {
                static uint64_t sBudgetNpcsDrawn = 0;
                static uint64_t sBudgetNpcsTotal = 0;
                static uint64_t sBudgetPlayersTotal = 0;
                static uint64_t sBudgetFrames = 0;
                static uint64_t sBudgetLastMs = 0;
                static uint64_t sBudgetNear = 0;
                static uint64_t sBudgetMid = 0;
                static uint64_t sBudgetFar = 0;
                sBudgetNpcsDrawn += sDrawnNpcs;
                sBudgetNpcsTotal += mpContext.remoteNpcs.size();
                sBudgetPlayersTotal += mpContext.remotePlayers.size();
                sBudgetNear += sBandNear;
                sBudgetMid += sBandMid;
                sBudgetFar += sBandFar;
                ++sBudgetFrames;
                const uint64_t budgetNow = static_cast<uint64_t>(
                    std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now().time_since_epoch()).count());
                if (sBudgetLastMs == 0) sBudgetLastMs = budgetNow;
                if (budgetNow - sBudgetLastMs >= 1000) {
                    const uint64_t f = std::max<uint64_t>(1, sBudgetFrames);
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Performance, StructuredLevel::Important,
                        "client.actors.budget", "render",
                        "replicated actor visibility budget, 1 Hz", 0,
                        nlohmann::json{
                            {"remote_players", sBudgetPlayersTotal / f},
                            {"remote_npcs", sBudgetNpcsTotal / f},
                            {"npcs_drawn", sBudgetNpcsDrawn / f},
                            {"near", sBudgetNear / f},
                            {"mid", sBudgetMid / f},
                            {"far", sBudgetFar / f},
                            {"sampled_frames", sBudgetFrames}},
                        __FILE__, __LINE__, __FUNCTION__);
                    sBudgetNpcsDrawn = 0;
                    sBudgetNpcsTotal = 0;
                    sBudgetPlayersTotal = 0;
                    sBudgetNear = 0;
                    sBudgetMid = 0;
                    sBudgetFar = 0;
                    sBudgetFrames = 0;
                    sBudgetLastMs = budgetNow;
                }
            }
            if (DebugConfig::DEBUG_NPC_TRACE && DebugConfig::NPC_TRACE_TARGET != 0 &&
                mpContext.remoteNpcs.find(DebugConfig::NPC_TRACE_TARGET) ==
                    mpContext.remoteNpcs.end()) {
                static uint64_t sLastMissingTraceMs = 0;
                const uint64_t nowMissingTrace = (uint64_t)std::chrono::duration_cast<
                    std::chrono::milliseconds>(
                        std::chrono::steady_clock::now().time_since_epoch()).count();
                if (nowMissingTrace - sLastMissingTraceMs >= 1000) {
                    sLastMissingTraceMs = nowMissingTrace;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Network, StructuredLevel::Important,
                        "client.npc.trace", std::to_string(DebugConfig::NPC_TRACE_TARGET),
                        "focused NPC is absent from the client remote-NPC map", 0,
                        nlohmann::json{
                            {"actor_id", DebugConfig::NPC_TRACE_TARGET},
                            {"present_in_remote_npcs", false},
                            {"remote_npc_count", mpContext.remoteNpcs.size()},
                            {"server_tick", mpContext.latestServerTick}},
                        __FILE__, __LINE__, __FUNCTION__);
                }
            }

            // Bounded viewport evidence for actor-count performance runs.
            static auto lastNpcViewportLog = std::chrono::steady_clock::time_point{};
            const auto viewportNow = std::chrono::steady_clock::now();
            if (lastNpcViewportLog == std::chrono::steady_clock::time_point{} ||
                viewportNow - lastNpcViewportLog >= std::chrono::seconds(1)) {
                lastNpcViewportLog = viewportNow;
                uint32_t inView = 0;
                uint32_t inViewMoving = 0;
                uint32_t alive = 0;
                uint32_t dead = 0;
                uint32_t modelLoaded = 0;
                glm::vec3 sampleNpcPos{0.0f};
                float sampleNpcScale = 0.0f;
                bool sampleNpcAlive = false;
                if (!mpContext.remoteNpcs.empty()) {
                    const Player& sample = mpContext.remoteNpcs.begin()->second;
                    sampleNpcPos = sample.pos;
                    sampleNpcScale = sample.sizeScale;
                    sampleNpcAlive = !sample.dead;
                }
                for (const auto& kv : mpContext.remoteNpcs) {
                    const Player& npc = kv.second;
                    if (!npc.dead) ++alive;
                    else ++dead;
                    if (npc.modelLoaded) ++modelLoaded;
                    const glm::vec4 clip = remoteViewProjection *
                        glm::vec4(npc.pos + glm::vec3(0.0f, 0.0f, 1.0f), 1.0f);
                    if (clip.w <= 0.0f || std::abs(clip.x) > clip.w ||
                        std::abs(clip.y) > clip.w || std::abs(clip.z) > clip.w)
                        continue;
                    ++inView;
                    if (glm::dot(npc.vel, npc.vel) > 0.25f)
                        ++inViewMoving;
                }
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Performance, StructuredLevel::Important,
                    "client.npc.viewport-window", "juggernaut-performance",
                    "remote NPC centers inside camera projection",
                    static_cast<uint32_t>(mpContext.tick),
                    {                     {"remote_npcs", mpContext.remoteNpcs.size()},
                     {"alive", alive}, {"dead", dead}, {"model_loaded", modelLoaded},
                     {"in_view", inView}, {"in_view_moving", inViewMoving},
                     {"active_map", ACTIVE_MAP_PATH},
                     {"required_map", mpContext.requiredMapId},
                     {"camera_position", {camera.pos.x, camera.pos.y, camera.pos.z}},
                     {"sample_npc_position", {sampleNpcPos.x, sampleNpcPos.y, sampleNpcPos.z}},
                     {"sample_npc_alive", sampleNpcAlive},
                     {"sample_npc_size_scale", sampleNpcScale}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
            { Perf::ScopedTimer _networkProjectiles("Rendering::Actors::NetworkProjectiles");
              MimitaNet::mpRenderNetworkProjectiles(mpContext, camera); }
            // Render server position ghost if enabled
            engineRenderGhost(player, camera);
        }
        { MIMITA_PERF_SCOPE("Rendering::Actors::NPCSystem");
          Perf::state().renderPerf.actorNpcs += static_cast<uint32_t>(npcSystem.all().size());
          npcSystem.render(camera, localOutlineTeam); }
        if (!replayPlaybackActive) {
            for (const Npc& npc : npcSystem.all()) {
                if (npc.body.dead || npc.body.currentHp <= 0)
                    continue;
                weapons.renderRemoteWeapon(npc.id, npc.body, camera, dt, updateRemoteWeaponAnimation);
            }
        }
        { MIMITA_PERF_SCOPE("Rendering::Actors::Trails"); drawPlayerTrailBatch(camera); }
        PerfGpu::endRegion();
        } // Rendering::Actors
    }
    { MIMITA_PERF_SCOPE("Rendering::PostActors");
    diagRenderStage(3);
    {   static float rlogTimer = 0.0f; rlogTimer -= dt;
        if (rlogTimer <= 0.0f && replayPlaybackActive) {
            rlogTimer = 1.0f;
            const auto* rframe = gReplayPlayer.currentSceneFrame();
            printf("[REPLAY] cameraMode=%s freecam=%d paused=%d "
                   "viewingActor=%s tick=%u actorCount=%zu effectCount=%zu\n",
                   gReplayPlayer.cameraController().modeName(),
                   (int)(gReplayPlayer.cameraController().mode() == ReplayCameraMode::Freecam),
                   (int)gReplayPlayer.isPaused(),
                   rframe && !rframe->actors.empty() ? rframe->actors[0].name.c_str() : "none",
                   gReplayPlayer.currentTick(),
                   rframe ? rframe->actors.size() : 0,
                   gReplayPlayer.totalEffectCount());
        }
    }
    if (mpContext.active && !replayPlaybackActive)
    {
        static uint64_t lastReplicaRenderLogMs = 0;
        const uint64_t renderLogNow = MimitaNet::nowMs();
        if (renderLogNow - lastReplicaRenderLogMs >= 1000)
        {
            for (const auto& kv : mpContext.remotePlayers)
                printf("[CLIENT RENDER ENTITY] entityId=%u type=Player visible=%d mesh=%s "
                       "position=(%.2f,%.2f,%.2f)\n",
                       kv.first, (int)!kv.second.dead,
                       kv.second.modelLoaded ? "player-glb" : "fallback-capsule",
                       kv.second.pos.x, kv.second.pos.y, kv.second.pos.z);
            for (const auto& kv : mpContext.remoteNpcs)
                printf("[CLIENT RENDER ENTITY] entityId=%u type=NPC visible=%d mesh=%s "
                       "position=(%.2f,%.2f,%.2f)\n",
                       kv.first, (int)!kv.second.dead,
                       kv.second.modelLoaded ? "player-glb" : "fallback-capsule",
                       kv.second.pos.x, kv.second.pos.y, kv.second.pos.z);
            lastReplicaRenderLogMs = renderLogNow;
        }
    }
    { MIMITA_PERF_SCOPE("EffectRender"); DeathSystem::instance().render(camera); }
    { MIMITA_PERF_SCOPE("RagdollModeRender"); RagdollModeSystem::instance().render(camera); }
    // [RAGDOLL RENDER REMOVED] — DeadBody render handles corpses
    // Local weapon render moved earlier (before renderRemoteWeapon) to prevent
    // shared WeaponViewModel transform from being overwritten by remote players.
    diagRenderStage(4);

    if (mimita::game::netPresentationDebugRef() && mpContext.active)
    {
        float debugY = 120.0f;
        for (const auto& kv : mpContext.remotePlayers)
        {
            const Player& rp = kv.second;
            auto it = mpContext.remotePlayerInterpolation.find(kv.first);
            const MimitaNet::EntityInterpolationState* interp =
                it != mpContext.remotePlayerInterpolation.end() ? &it->second : nullptr;

            char buf[256];
            snprintf(buf, sizeof(buf),
                "REMOTE id=%u  weapon=%s  hp=%d  dead=%d  ground=%d  "
                "dashSer=%u  aim=(%.2f,%.2f)",
                kv.first, rp.equippedWeaponId.c_str(),
                rp.currentHp, (int)rp.dead, (int)rp.ground.onGround,
                (unsigned)rp.networkLastDashSerial,
                rp.aimDirection.x, rp.aimDirection.y);
            uiDrawText(buf, 10.0f, debugY, 0.32f,
                rp.dead ? glm::vec4(1,0,0,1) : glm::vec4(0.3f,1,0.5f,1));
            debugY += 22.0f;

            if (interp)
            {
                snprintf(buf, sizeof(buf),
                    "  pos=(%.1f,%.1f,%.1f)  vel=(%.1f,%.1f,%.1f)  yaw=%.1f",
                    rp.pos.x, rp.pos.y, rp.pos.z,
                    rp.vel.x, rp.vel.y, rp.vel.z, rp.yaw);
                uiDrawText(buf, 10.0f, debugY, 0.28f, {0.6f,0.7f,0.9f,1});
                debugY += 20.0f;
            }
        }
    }

    if (mpContext.active)
    {
        const NetworkingConfigData& netCfg = NetworkingConfig::instance().data();
        if (netCfg.debug.showBufferSize || netCfg.debug.showInterpolatedPosition ||
            MimitaNet::gNetInterpDebug)
        {
            float debugY = 300.0f;
            char buf[256];
            snprintf(buf, sizeof(buf), "NETINTERP renderTick=%.1f clockStarted=%d delayMs=%.0f",
                     mpContext.interpolationRenderTick,
                     (int)mpContext.interpolationClockStarted,
                     NetworkingConfig::instance().effectiveRemoteInterpolationDelaySeconds() * 1000.0);
            uiDrawText(buf, 10.0f, debugY, 0.28f, {0.9f, 0.9f, 0.4f, 1.0f});
            debugY += 18.0f;
            for (const auto& kv : mpContext.remotePlayerInterpolation)
            {
                snprintf(buf, sizeof(buf), "  id=%u buffer=%zu newestTick=%u pos=(%.1f,%.1f,%.1f)",
                         kv.first, kv.second.buffer.size(),
                         kv.second.hasTarget ? kv.second.target.serverTick : 0u,
                         kv.second.hasTarget ? kv.second.target.position.x : 0.0f,
                         kv.second.hasTarget ? kv.second.target.position.y : 0.0f,
                         kv.second.hasTarget ? kv.second.target.position.z : 0.0f);
                uiDrawText(buf, 10.0f, debugY, 0.24f, {0.7f, 0.8f, 1.0f, 1.0f});
                debugY += 16.0f;
            }
        }
    }

    if (mimita::game::netDebugEntitiesRef() && mpContext.active)
    {
        float debugY = 120.0f;
        auto drawEntityLine = [&](const char* label, uint32_t id,
            const Player& entity, const glm::vec4& color) {
            char buf[256];
            snprintf(buf, sizeof(buf),
                "%s id=%u  hp=%d  dead=%d  weapon=%s  "
                "pos=(%.1f,%.1f,%.1f)  yaw=%.1f",
                label, id, entity.currentHp, (int)entity.dead,
                entity.equippedWeaponId.c_str(),
                entity.pos.x, entity.pos.y, entity.pos.z, entity.yaw);
            uiDrawText(buf, 10.0f, debugY, 0.28f, color);
            debugY += 18.0f;
        };

        for (const auto& kv : mpContext.remotePlayers)
            drawEntityLine("PLAYER", kv.first, kv.second,
                kv.second.dead ? glm::vec4(1,0,0,1) : glm::vec4(0.3f,1,0.5f,1));

        for (const auto& kv : mpContext.remoteNpcs)
            drawEntityLine("NPC", kv.first, kv.second,
                kv.second.dead ? glm::vec4(1,0.3f,0,1) : glm::vec4(0.2f,0.8f,1,1));
    }
    } // Rendering::PostActors

    { MIMITA_PERF_SCOPE("Rendering::Effects::EffectParts");
      Perf::state().renderPerf.effectParts =
          static_cast<uint32_t>(EffectPartSystem::instance().activeCount());
      PerfGpu::beginRegion("GPU::Particles");
      EffectPartSystem::instance().render(camera);
      PerfGpu::endRegion(); }
    { MIMITA_PERF_SCOPE("Rendering::Effects::RagdollCorpses");
      Perf::state().renderPerf.deathGhosts =
          static_cast<uint32_t>(RagdollModeSystem::instance().corpseCount());
      RagdollModeSystem::instance().renderCorpses(camera); }
    { MIMITA_PERF_SCOPE("Rendering::Effects::PersistentPhysics");
      Perf::state().renderPerf.persistentPhysics++;
      PersistentPhysicsSystem::instance().render(camera); }
    { MIMITA_PERF_SCOPE("Rendering::Effects::HitBursts");
      Perf::state().renderPerf.hitBursts++;
      HitEffects::renderHitBursts(camera); }
    { MIMITA_PERF_SCOPE("Rendering::Effects::ObjectivePulse");
      renderObjectivePulse(camera); }
    { MIMITA_PERF_SCOPE("Rendering::Gameplay::PostActors");
    { MIMITA_PERF_SCOPE("Rendering::Gameplay::PhysicalEntities");
      drawPhysicalEntities(camera); }
    { MIMITA_PERF_SCOPE("Rendering::VehicleWheels");
      drawVehicleWheels(camera); }
    { MIMITA_PERF_SCOPE("Rendering::Vehicle::BoostPads");
      drawArenaBoostPads(camera); }
    if (vehicleAxesEnabled() && VehicleSystem::instance().hasLocalDriver())
    {
        MIMITA_PERF_SCOPE("Rendering::Debug::VehicleAxes");
        const uint32_t localId = VehicleSystem::instance().localVehicleId();
        const VehicleState* local = VehicleSystem::instance().find(localId);
        if (local)
        {
            const glm::vec3 origin = VehicleSystem::instance().localVehiclePosition();
            const glm::quat q = glm::normalize(local->orientation);
            const float len = 1.6f;
            const glm::vec3 f = q * glm::vec3(1.0f, 0.0f, 0.0f);
            const glm::vec3 r = q * glm::vec3(0.0f, 1.0f, 0.0f);
            const glm::vec3 u = q * glm::vec3(0.0f, 0.0f, 1.0f);
            DebugVis::drawLine(camera, origin, origin + f * len,
                               {0.95f, 0.15f, 0.15f, 1.0f});
            DebugVis::drawLine(camera, origin, origin - f * len,
                               {0.20f, 0.35f, 1.0f, 1.0f});
            DebugVis::drawLine(camera, origin, origin + r * len,
                               {0.20f, 0.95f, 0.25f, 1.0f});
            DebugVis::drawLine(camera, origin, origin - r * len,
                               {0.95f, 0.85f, 0.10f, 1.0f});
            DebugVis::drawLine(camera, origin, origin + u * len,
                               {1.0f, 1.0f, 1.0f, 1.0f});
            DebugVis::drawLine(camera, origin, origin - u * len,
                               {0.90f, 0.20f, 0.95f, 1.0f});
        }
    }
    const auto& match = MimitaNet::CommunityMatchClient::instance();
    DisasterEnvironment::instance().update(dt);
    ZombieTowerEffects& fx = ZombieTowerEffects::instance();
    const bool ztMode = match.active() && match.mode() == "zombie_tower";
    fx.setFogEnabled(ztMode && match.ztFog());
    fx.setRainEnabled(ztMode && match.ztRain());
    fx.setTorchEnabled(ztMode && match.ztTorchLighting());
    const auto& resolvedEnv =
        mimita::game::render::EnvironmentRuntime::instance().resolved();
    // A map-authored environment owns its rain answer; otherwise the existing
    // Zombie Tower presentation gate is unchanged.
    RainSystem::instance().setEnabled(resolvedEnv.authored
        ? resolvedEnv.rainEnabled
        : (fx.enabled() && fx.rainEnabled()));
    RainSystem::instance().setSettings(resolvedEnv.rainIntensity, resolvedEnv.rainSpeed,
        resolvedEnv.rainWindX, resolvedEnv.rainWindY, resolvedEnv.rainStreakLength);
    { MIMITA_PERF_SCOPE("Rendering::Environment::Rain");
      RainSystem::instance().updateAndRender(camera, dt); }
    if (fx.enabled() && fx.torchEnabled()) {
        const float flicker = 0.85f + 0.15f * std::sin((float)glfwGetTime() * 9.0f);
        for (const auto& light : gGLBDebug.lights) {
            if (light.type != "point" && light.type != "spot") continue;
            const glm::vec3 pos((float)light.position[0], (float)light.position[1],
                                (float)light.position[2]);
            if (glm::distance(pos, camera.pos) > 90.0f) continue;
            DynamicLightManager::instance().spawn(
                pos,
                glm::vec3((float)light.color[0], (float)light.color[1], (float)light.color[2]),
                std::min(8.0f, std::max(0.5f, (float)light.intensity * 0.01f)) * flicker,
                light.range > 0.0 ? (float)light.range : 9.0f,
                0.25f, 0.05f, 0.05f);
        }
    }
    if (PostFX::instance().presentationPatternFrames() > 0) {
        MIMITA_PERF_SCOPE("Rendering::Debug::TestPattern");
        // Deterministic shader test pattern in the world pass. Every tile is
        // achromatic (equal R/G/B), so its own colours contribute zero channel
        // misalignment; any score in the probe therefore comes from the
        // chromatic-aberration pass. The grid fills the probe's centre window,
        // so dark and bright samples are dominated by pattern pixels rather
        // than by level geometry.
        const glm::vec3 right = glm::normalize(glm::cross(camera.front, camera.up));
        const glm::vec3 up = glm::normalize(glm::cross(right, camera.front));
        const glm::vec4 black{0.0f, 0.0f, 0.0f, 1.0f};
        const glm::vec4 white{1.0f, 1.0f, 1.0f, 1.0f};
        for (int row = 0; row < 7; ++row) {
            for (int col = 0; col < 9; ++col) {
                const bool light = ((row + col) & 1) != 0;
                const glm::vec3 pos = camera.pos + camera.front * 2.0f +
                    right * ((float)(col - 4) * 0.22f) +
                    up * ((float)(row - 3) * 0.20f);
                DebugVis::drawFilledBillboard(
                    camera, pos, 0.19f, 0.0f, 1.0f, light ? white : black);
            }
        }
    }
    { MIMITA_PERF_SCOPE("Rendering::Debug::Flush");
      MimitaNet::MultiplayerContext* mp = ::mimita::game::mpContextPtr();
      if (mp && mp->active && mp->holdCount > 0 && gpPlayer)
      {
          const glm::vec3 hand = gpPlayer->pos + glm::vec3(0.0f, 0.0f, 1.5f);
          for (uint16_t i = 0; i < mp->holdCount; ++i)
          {
              const MimitaNet::HoldStateEntry& hold = mp->holdStates[i];
              if (hold.state == 0)
                  continue;
              glm::vec3 target = hand;
              if (hold.targetKind == MimitaNet::HOLD_TARGET_PART)
              {
                  if (PhysicalEntity* entity =
                          PhysicalEntitySystem::instance().findByNetworkId(
                              hold.targetId))
                      target = glm::vec3(entity->transform[3]);
              }
              DebugVis::drawWeaponLine(camera, hand, target,
                                       {1.0f, 1.0f, 1.0f, 0.9f});
              if ((mp->tick % 30u) == 0u)
                  playSoundAt("world_impact", target, 0.08f);
          }
      }
      // Editor geometry must use the scene's depth attachment before PostFX
      // unbinds it. Its screen-space labels are drawn after postprocessing.
      MapEditor::instance().renderWorld(camera);
      DebugVis::flushTris(camera);
      DebugVis::flushWeaponLines(camera); }
    }
    diagRenderStage(5);
    } // MIMITA_PERF_SCOPE Rendering

    PostFX::instance().advanceTime(dt);
    const bool fullFrameStretched = videoStretchesWholeFrame();
    if (!fullFrameStretched) {
        PostFX::instance().probeScene("before-postfx");
        PostFX::instance().unbindFBO();
        diagRenderStage(6);
        // PostFX hot-reload gated by master hot-reload config
        { Perf::ScopedTimer _pfx("PostFX");
          PerfGpu::beginRegion("GPU::PostFX");
          PostFX::instance().render();
          PerfGpu::endRegion(); }
    }
    renderShadowMapOverlay(
        fullFrameStretched ? engine.renderer->sceneWidth : engine.renderer->width,
        fullFrameStretched ? engine.renderer->sceneHeight : engine.renderer->height);
    if (fullFrameStretched)
        diagRenderStage(6);
    diagRenderStage(7);

    // ── Loss aftermath blackout + visible Jason mover ───────────────
    // The server authors a per-recipient mover position. Cover the world with
    // black, clear depth, then draw the existing remote Jason body at that
    // position so the scripted approach remains visible through geometry.
    {
        const MimitaNet::CommunityMatchClient& aftermath =
            MimitaNet::CommunityMatchClient::instance();
        if (aftermath.aftermathLocal() && aftermath.aftermathBlackout()) {
            static std::uint32_t aftermathVao = 0, aftermathVbo = 0;
            if (!aftermathVao) {
                float verts[] = { -1,-1,0, 3,-1,0, -1,3,0 };
                aftermathVao = mimita::game::genVertexArray();
                aftermathVbo = mimita::game::genBuffer();
                r::bindVertexArray(aftermathVao);
                r::bindBuffer(r::BufferTarget::Array, aftermathVbo);
                r::bufferData(r::BufferTarget::Array, aftermathVbo, verts,
                              sizeof(verts), r::BufferUsage::Static);
                r::enableVertexAttribArray(0);
                r::vertexAttribPointer(0, 3, r::VertexType::Float, false, 0, 0);
            }
            auto& shader = r::worldShader();
            r::disable(r::Capability::DepthTest);
            r::useProgram(shader.program());
            glm::mat4 identity(1.0f);
            r::uniformMatrix4fv(shader.uniform("model"), 1, &identity[0][0]);
            r::uniformMatrix4fv(shader.uniform("view"), 1, &identity[0][0]);
            r::uniformMatrix4fv(shader.uniform("projection"), 1, &identity[0][0]);
            r::uniform1i(shader.uniform("uUseColor"), 1);
            r::uniform4f(shader.uniform("uColor"), 0.0f, 0.0f, 0.0f, 1.0f);
            r::bindVertexArray(aftermathVao);
            r::drawArrays(r::Primitive::Triangles, 0, 3);
            r::uniform1i(shader.uniform("uUseColor"), 0);
            r::clear(false, true, false);
            r::enable(r::Capability::DepthTest);

            auto moverIt = mpContext.remoteNpcs.find(aftermath.aftermathMoverActorId());
            if (moverIt != mpContext.remoteNpcs.end()) {
                Player& mover = moverIt->second;
                const glm::vec3 savedPos = mover.pos;
                mover.pos = aftermath.aftermathMoverPos();
                mover.updateModelWorldTransforms();
                const int localTeam = MimitaNet::CommunityMatchClient::instance()
                    .localTeam(mpContext.localPlayerId);
                renderNetworkPlayer(mover, camera, moverIt->first, false,
                                    localTeam == 0xFF ? -1 : (int)localTeam, 1);
                mover.pos = savedPos;
                mover.updateModelWorldTransforms();
            }
            r::bindVertexArray(0);
        }
    }

    if (gReplayExportVerbose && isExporting)
        Debug::logThrottled(Debug::Category::Replay, "replay-export-ui-world-done", 1.0f,
            "[replay-export-ui] frame=%u world pass rendered\n",
            getReplayExportJob().capturedTicks);

    // Camera-inside volume fog/tint (smoke, fire, darkbang radius sphere).
    {
        glm::vec4 overlay;
        if (DebugVis::cameraVolumeOverlay(false, overlay))
            drawScreenOverlay(engine, overlay);
    }

    worldPassRan = true;

    // R-RL-LAB-03: render actual production solver states without requiring
    // the general debug-visual master toggle.
    rl_lab::drawProductionLabWorld(camera);

    if (gDebugVisEnabled || vehiclePhysicsDebugEnabled()) {
        MIMITA_PERF_SCOPE("Rendering::Debug::NpcSceneOverlay");
        if (gDebugVisEnabled)
            npcSystem.drawDebug(camera);
        drawDebugStuff(player, camera, world);
    }

    drawDebugLabels(camera);

    if (mpContext.active && mpContext.showDebugOverlay)
    {
        MIMITA_PERF_SCOPE("Rendering::Debug::NetworkOverlay");
        const glm::vec4 predictedColor{0.1f, 1.0f, 0.25f, 1.0f};
        const glm::vec4 serverColor{1.0f, 0.15f, 0.1f, 1.0f};
        const glm::vec4 remoteColor{0.15f, 0.55f, 1.0f, 1.0f};
        const glm::vec4 npcColor{0.1f, 1.0f, 0.9f, 1.0f};
        const auto drawReplicaCapsule =
            [&camera](const Player& replica, const glm::vec4& color)
            {
                const Capsule capsule = replica.getCapsule();
                const float giantRadius = capsule.r * 1.8f;
                DebugVis::drawDiagnosticWireSphere(
                    camera, capsule.a, giantRadius, color);
                DebugVis::drawDiagnosticWireSphere(
                    camera, capsule.b, giantRadius, color);
                DebugVis::drawDiagnosticLine(
                    camera, capsule.a, capsule.b, color);
            };

        if (!mpContext.serverViewOnly)
        {
            DebugVis::drawWireSphere(camera, player.pos, 0.72f, predictedColor);
            DebugVis::drawWorldLabel(
                player.pos + glm::vec3(0.0f, 0.0f, 2.0f),
                "LOCAL PREDICTED", predictedColor);
        }
        if (mpContext.hasLocalServerPosition)
        {
            DebugVis::drawWireSphere(
                camera, mpContext.localServerPosition, 0.78f, serverColor);
            DebugVis::drawLine(
                camera, player.pos, mpContext.localServerPosition, serverColor);
            char serverLabel[128];
            snprintf(serverLabel, sizeof(serverLabel),
                     "SERVER id=%u error=%.2fm",
                     mpContext.localPlayerId,
                     glm::length(player.pos - mpContext.localServerPosition));
            DebugVis::drawWorldLabel(
                mpContext.localServerPosition + glm::vec3(0.0f, 0.0f, 2.3f),
                serverLabel, serverColor);
        }

        if (badconn::active())
        {
            const badconn::BadConnMetrics& bc = badconn::metrics();
            char badConnLabel[256];
            snprintf(badConnLabel, sizeof(badConnLabel),
                     "BADCONN %s '%s' delay=%llu drop=%llu reorder=%llu "
                     "blackout=%d%s",
                     badconn::activePresetId().c_str(),
                     badconn::activePresetName().c_str(),
                     (unsigned long long)bc.packetsDelayed,
                     (unsigned long long)bc.packetsDropped,
                     (unsigned long long)bc.packetsReordered,
                     (int)bc.blackoutActive,
                     bc.blackoutActive ? " ACTIVE" : "");
            DebugVis::drawWorldLabel(
                player.pos + glm::vec3(0.0f, 0.0f, 3.4f),
                badConnLabel, glm::vec4(1.0f, 0.4f, 0.2f, 1.0f));
        }

        for (const auto& kv : mpContext.remotePlayers)
        {
            if (!mpContext.serverViewOnly)
                drawReplicaCapsule(kv.second, remoteColor);
            bool usedHeadTransform = false;
            const glm::vec3 healthbarAnchor =
                playerHealthbarAnchor(
                    kv.second, &usedHeadTransform);
            DebugVis::drawDiagnosticWireSphere(
                camera, healthbarAnchor, 0.16f,
                usedHeadTransform
                    ? glm::vec4(1.0f, 0.75f, 0.1f, 1.0f)
                    : glm::vec4(1.0f, 0.2f, 0.8f, 1.0f));
            const auto interpolation = mpContext.remotePlayerInterpolation.find(kv.first);
            if (interpolation != mpContext.remotePlayerInterpolation.end() &&
                interpolation->second.hasTarget)
            {
                DebugVis::drawDiagnosticWireSphere(
                    camera, interpolation->second.target.position, 0.36f, serverColor);
                DebugVis::drawDiagnosticLine(
                    camera, kv.second.pos, interpolation->second.target.position, serverColor);
            }
            char label[128];
            char interpBuf[32];
            if (interpolation != mpContext.remotePlayerInterpolation.end() &&
                interpolation->second.hasTarget)
            {
                if (NetworkingConfig::instance().data().remotePlayers.directRender)
                    snprintf(interpBuf, sizeof(interpBuf), "direct");
                else
                    snprintf(interpBuf, sizeof(interpBuf), "%.0fms",
                             (double)(MimitaNet::nowMs() -
                                      interpolation->second.target.receivedMs));
            }
            else
            {
                snprintf(interpBuf, sizeof(interpBuf), "n/a");
            }
            snprintf(
                label, sizeof(label),
                "REMOTE PLAYER id=%u HP=%d anchor=%s interp=%s",
                kv.first, kv.second.currentHp,
                usedHeadTransform ? "head" : "fallback", interpBuf);
            DebugVis::drawDiagnosticWorldLabel(
                healthbarAnchor + glm::vec3(0.0f, 0.0f, 0.25f),
                label, remoteColor);
        }
        for (const auto& kv : mpContext.remoteNpcs)
        {
            if (!mpContext.serverViewOnly)
                drawReplicaCapsule(kv.second, npcColor);
            const auto interpolation = mpContext.remoteNpcInterpolation.find(kv.first);
            if (interpolation != mpContext.remoteNpcInterpolation.end() &&
                interpolation->second.hasTarget)
            {
                DebugVis::drawDiagnosticWireSphere(
                    camera, interpolation->second.target.position, 0.36f, serverColor);
                DebugVis::drawDiagnosticLine(
                    camera, kv.second.pos, interpolation->second.target.position, serverColor);
            }
            char label[128];
            char interpBuf[32];
            if (interpolation != mpContext.remoteNpcInterpolation.end() &&
                interpolation->second.hasTarget)
            {
                if (NetworkingConfig::instance().data().remotePlayers.directRender)
                    snprintf(interpBuf, sizeof(interpBuf), "direct");
                else
                    snprintf(interpBuf, sizeof(interpBuf), "%.0fms",
                             (double)(MimitaNet::nowMs() -
                                      interpolation->second.target.receivedMs));
            }
            else
            {
                snprintf(interpBuf, sizeof(interpBuf), "n/a");
            }
            snprintf(label, sizeof(label), "NPC id=%u HP=%d interp=%s",
                     kv.first, kv.second.currentHp, interpBuf);
            DebugVis::drawDiagnosticWorldLabel(
                kv.second.pos + glm::vec3(0.0f, 0.0f, 2.0f),
                label, npcColor);
        }
    }

    if (DebugVis::enabled()) {
        NpcSelectionManager::instance().drawSelection(npcSystem, camera);
    }

    static bool firstFrameLogged = false;
    if (!firstFrameLogged && worldPassRan) {
        firstFrameLogged = true;
        const char* launchId = std::getenv("MIMITA_LAUNCH_ID");
        const char* runId = std::getenv("MIMITA_RUN_ID");
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Performance, StructuredLevel::Important,
            "client.first-frame", "launch-first-frame",
            "first rendered world frame for launch timing", 0,
            {{"frame_index", 1},
             {"elapsed_s", static_cast<double>(glfwGetTime())},
             {"launch_id", launchId ? launchId : ""},
             {"run_id", runId ? runId : ""},
             {"map_loaded", true}},
            __FILE__, __LINE__, __FUNCTION__);
    }
}

namespace {

struct VrPanelVertex {
    float x, y, z, u, v;
};

struct VrProjectionOverrideGuard {
    ~VrProjectionOverrideGuard() { cameraClearProjectionOverride(); }
};

}  // namespace

void engineTickRenderVrStereo(Engine& engine) {
    if (!engine.renderer || !mimita::game::hostVrAvailable()) return;
    mimita::host::VrFrameV1 frame{};
    if (!mimita::game::hostVrGetFrame(&frame)) return;
    if (!frame.should_render) return;
    if (frame.app_state != static_cast<std::int32_t>(mimita::host::VrAppStateV1::Running) &&
        frame.app_state != static_cast<std::int32_t>(mimita::host::VrAppStateV1::Suspended)) {
        return;
    }
    if (frame.eyes[0].target_fbo == 0 || frame.eyes[1].target_fbo == 0 ||
        frame.eyes[0].width <= 0 || frame.eyes[0].height <= 0 ||
        frame.eyes[1].width <= 0 || frame.eyes[1].height <= 0) {
        return;
    }

    std::int32_t desktopViewport[4] = {0, 0, 0, 0};
    r::getViewport(desktopViewport);
    const int panelW = desktopViewport[2] > 0 ? desktopViewport[2] : engine.renderer->width;
    const int panelH = desktopViewport[3] > 0 ? desktopViewport[3] : engine.renderer->height;

    // The UI panel is a live mirror of the same PC frame (world + UI), drawn
    // once into the desktop framebuffer and copied to a texture for eye
    // composition. This preserves one UI update/pass and keeps PC controls.
    static r::Texture panelTex = 0;
    static r::Framebuffer panelFbo = 0;
    static int panelTexW = 0;
    static int panelTexH = 0;
    static bool panelReady = false;
    bool blitPanel = false;
    if (panelW > 0 && panelH > 0) {
        if (!panelTex) panelTex = mimita::game::genTexture();
        if (!panelFbo) panelFbo = mimita::game::genFramebuffer();
        if (panelTex && panelFbo) {
            if (panelW != panelTexW || panelH != panelTexH) {
                r::activeTexture(0);
                r::bindTexture(r::TextureTarget::Texture2D, panelTex);
                r::texImage2D(r::TextureTarget::Texture2D, 0, r::TextureFormat::RGBA8,
                              panelW, panelH, 0, r::PixelFormat::RGBA,
                              r::PixelType::UnsignedByte, nullptr);
                r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::MinFilter,
                                 r::TextureValue::Linear);
                r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::MagFilter,
                                 r::TextureValue::Linear);
                r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::WrapS,
                                 r::TextureValue::ClampToEdge);
                r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::WrapT,
                                 r::TextureValue::ClampToEdge);
                r::bindFramebuffer(r::FramebufferTarget::Framebuffer, panelFbo);
                r::framebufferTexture2D(r::TextureTarget::Texture2D,
                                        r::FramebufferAttachment::Color0, panelTex);
                r::drawBuffer(r::FramebufferBuffer::Color0);
                r::readBuffer(r::FramebufferBuffer::Color0);
                panelReady = r::checkFramebufferStatus();
                r::bindFramebuffer(r::FramebufferTarget::Framebuffer, 0);
                panelTexW = panelW;
                panelTexH = panelH;
            }
            if (panelReady) {
                r::bindFramebuffer(r::FramebufferTarget::Read, 0);
                r::bindFramebuffer(r::FramebufferTarget::Draw, panelFbo);
                r::blitFramebuffer(0, 0, panelW, panelH, 0, 0, panelW, panelH,
                                   r::BlitMask::Color, r::BlitFilter::Nearest);
                r::bindFramebuffer(r::FramebufferTarget::Framebuffer, 0);
                blitPanel = true;
            }
        }
    }

    // Panel shader and quad buffer are owned by the active game generation.
    static r::ShaderProgram panelProgram;
    static r::VertexArray panelVao = 0;
    static r::Buffer panelVbo = 0;
    if (!panelProgram.valid()) {
        const char* vs = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec2 aUV;
uniform mat4 uView;
uniform mat4 uProj;
out vec2 vUV;
void main() {
    vUV = aUV;
    gl_Position = uProj * uView * vec4(aPos, 1.0);
}
)";
        const char* fs = R"(#version 330 core
in vec2 vUV;
uniform sampler2D uTex;
out vec4 FragColor;
void main() {
    FragColor = texture(uTex, vUV);
}
)";
        panelProgram.build(vs, fs);
    }
    if (panelProgram.valid() && blitPanel) {
        if (!panelVao) panelVao = mimita::game::genVertexArray();
        if (!panelVbo) panelVbo = mimita::game::genBuffer();
    }

    Camera& camera = THE_CAMERA;
    const glm::vec3 camFront = glm::length(camera.front) > 1e-5f
        ? glm::normalize(camera.front) : glm::vec3(0, 1, 0);
    const glm::vec3 camRight0 = glm::length(camera.right) > 1e-5f
        ? glm::normalize(camera.right) : glm::vec3(1, 0, 0);
    const glm::vec3 camUp = glm::normalize(glm::cross(camRight0, camFront));
    const glm::vec3 camRight = glm::normalize(glm::cross(camFront, camUp));
    const glm::mat3 camRot(camRight, camFront, camUp);
    const glm::quat camQ = glm::quat_cast(camRot);
    const glm::quat headQ = glm::normalize(glm::quat(
        frame.head_pose.orientation[3], frame.head_pose.orientation[0],
        frame.head_pose.orientation[1], frame.head_pose.orientation[2]));
    const glm::vec3 headPos(frame.head_pose.position[0], frame.head_pose.position[1],
                            frame.head_pose.position[2]);

    const float panelDistance = std::max(0.2f, frame.panel_distance_m);
    const float panelWidth = std::max(0.2f, frame.panel_width_m);
    const float panelHeight = panelW > 0 && panelH > 0
        ? panelWidth * (static_cast<float>(panelH) / static_cast<float>(panelW))
        : panelWidth;
    const glm::vec3 panelCenter = camera.pos + camRot * glm::vec3(0.0f, panelDistance, 0.0f);
    const glm::vec3 panelRight = camRot * glm::vec3(panelWidth * 0.5f, 0.0f, 0.0f);
    const glm::vec3 panelUp = camRot * glm::vec3(0.0f, 0.0f, panelHeight * 0.5f);

    int eyeWorldDraws[2] = {0, 0};
    int uiDraws = 0;
    bool eyeSubmitted[2] = {false, false};

    for (int eye = 0; eye < 2; ++eye) {
        const auto& view = frame.eyes[eye];
        if (view.target_fbo == 0 || view.width <= 0 || view.height <= 0) continue;
        const glm::vec3 eyeLocalPos(view.position[0], view.position[1], view.position[2]);
        const glm::quat eyeLocalQ = glm::normalize(glm::quat(
            view.orientation[3], view.orientation[0], view.orientation[1], view.orientation[2]));
        const glm::quat headFromEye = glm::inverse(headQ) * eyeLocalQ;
        const glm::vec3 eyeOffsetLocal = eyeLocalPos - headPos;
        const glm::vec3 eyeWorldPos = camera.pos + camRot * eyeOffsetLocal;
        const glm::quat eyeWorldQ = glm::normalize(camQ * headFromEye);
        glm::vec3 eyeFront = glm::normalize(eyeWorldQ * glm::vec3(0, 1, 0));
        glm::vec3 eyeUp = glm::normalize(eyeWorldQ * glm::vec3(0, 0, 1));
        glm::vec3 eyeRight = glm::normalize(glm::cross(eyeFront, eyeUp));
        eyeUp = glm::normalize(glm::cross(eyeRight, eyeFront));

        Camera eyeCam = camera;
        eyeCam.sway = {};
        eyeCam.roll = 0.0f;
        eyeCam.pos = eyeWorldPos;
        eyeCam.front = eyeFront;
        eyeCam.up = eyeUp;
        eyeCam.right = eyeRight;

        r::pushState();
        r::bindFramebuffer(r::FramebufferTarget::Framebuffer, view.target_fbo);
        r::viewport(0, 0, view.width, view.height);
        if (!r::checkFramebufferStatus()) {
            r::popState();
            continue;
        }
        r::enable(r::Capability::DepthTest);
        r::depthFunc(r::DepthFunc::Lequal);
        r::depthMask(true);
        r::enable(r::Capability::CullFace);
        r::cullFace(r::CullFaceMode::Back);
        r::clearColor(0.02f, 0.02f, 0.025f, 1.0f);
        r::clear(true, true, false);

        cameraSetProjectionOverride(view.projection);
        {
            VrProjectionOverrideGuard projectionGuard;
            int draws = 0;
            if (WORLD_LOADED) {
                if (gSkybox.isEnabled()) {
                    gSkybox.render(eyeCam);
                    ++draws;
                } else {
                    renderSky(THE_WORLD, eyeCam);
                    ++draws;
                }
                renderWorld(THE_WORLD, eyeCam);
                ++draws;
                renderPlayer(THE_PLAYER, eyeCam);
                ++draws;
                THE_WEAPONS.render(eyeCam, THE_PLAYER);
                ++draws;
                THE_NPC_SYSTEM.render(eyeCam, -1);
                ++draws;
                EffectPartSystem::instance().render(eyeCam);
                ++draws;
                DeathSystem::instance().render(eyeCam);
                ++draws;
                RagdollModeSystem::instance().render(eyeCam);
                ++draws;
            }
            eyeWorldDraws[eye] = draws;

            if (panelProgram.valid() && blitPanel && panelVao && panelVbo) {
                const glm::vec3 c0 = panelCenter - panelRight + panelUp;
                const glm::vec3 c1 = panelCenter + panelRight + panelUp;
                const glm::vec3 c2 = panelCenter + panelRight - panelUp;
                const glm::vec3 c3 = panelCenter - panelRight - panelUp;
                const VrPanelVertex verts[6] = {
                    {c0.x, c0.y, c0.z, 0.0f, 1.0f},
                    {c1.x, c1.y, c1.z, 1.0f, 1.0f},
                    {c2.x, c2.y, c2.z, 1.0f, 0.0f},
                    {c0.x, c0.y, c0.z, 0.0f, 1.0f},
                    {c2.x, c2.y, c2.z, 1.0f, 0.0f},
                    {c3.x, c3.y, c3.z, 0.0f, 0.0f},
                };
                r::disable(r::Capability::DepthTest);
                r::disable(r::Capability::CullFace);
                r::disable(r::Capability::Blend);
                panelProgram.use();
                const glm::mat4 viewMat = eyeCam.getView();
                const glm::mat4 projMat = glm::make_mat4(view.projection);
                r::uniformMatrix4fv(panelProgram.uniform("uView"), 1, &viewMat[0][0]);
                r::uniformMatrix4fv(panelProgram.uniform("uProj"), 1, &projMat[0][0]);
                r::activeTexture(0);
                r::bindTexture(r::TextureTarget::Texture2D, panelTex);
                r::uniform1i(panelProgram.uniform("uTex"), 0);
                r::bindVertexArray(panelVao);
                r::bindBuffer(r::BufferTarget::Array, panelVbo);
                r::bufferData(r::BufferTarget::Array, panelVbo, verts,
                              static_cast<std::uint32_t>(sizeof(verts)),
                              r::BufferUsage::Dynamic);
                r::enableVertexAttribArray(0);
                r::vertexAttribPointer(0, 3, r::VertexType::Float, false,
                                       static_cast<std::int32_t>(sizeof(VrPanelVertex)), 0);
                r::enableVertexAttribArray(1);
                r::vertexAttribPointer(1, 2, r::VertexType::Float, false,
                                       static_cast<std::int32_t>(sizeof(VrPanelVertex)),
                                       static_cast<std::uint32_t>(3 * sizeof(float)));
                r::drawArrays(r::Primitive::Triangles, 0, 6);
                r::bindVertexArray(0);
                uiDraws = 1;
            }
        }
        cameraClearProjectionOverride();
        r::popState();
        eyeSubmitted[eye] = true;
    }

    // Restore the desktop framebuffer state explicitly before the swap; the
    // host's next frame starts with the PC window as the live mirror.
    r::bindFramebuffer(r::FramebufferTarget::Framebuffer, 0);
    r::viewport(desktopViewport[0], desktopViewport[1],
                desktopViewport[2] > 0 ? desktopViewport[2] : engine.renderer->width,
                desktopViewport[3] > 0 ? desktopViewport[3] : engine.renderer->height);
    if (eyeSubmitted[0] && eyeSubmitted[1]) {
        mimita::game::hostVrReportRendered(3, eyeWorldDraws[0], eyeWorldDraws[1], uiDraws);
    } else if (eyeSubmitted[0] || eyeSubmitted[1]) {
        mimita::game::hostVrReportRendered(eyeSubmitted[0] ? 1 : 2,
                                           eyeWorldDraws[0], eyeWorldDraws[1], uiDraws);
    }
}
