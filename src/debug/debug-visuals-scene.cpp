#include "combat/player-weapon-collision-state.h"
#include "entities/player-dimensions.h"
#include "physics/collision-tuning.h"
#include "entities/player-geometry.h"
#include "combat/weapon-collision-debug.h"
#include "debug/debug-visuals.h"
// Debug drawing uses the movement-owned crouch anchor:
// docs/specs/movement/movement.md#R-MOVE-CROUCH-ANCHOR-01
#include "game/resident-state-module.h"

#include <cstdio>
#include <cmath>
#include <algorithm>
#include <vector>

#include <glm/glm.hpp>

#include "camera.h"
#include "entities/player.h"
#include "physics/movement/player-movement-state.h"
#include "entities/player-avatar-animations.h"
#include "renderer/renderer.h"
#include "world/world.h"
#include "world/world-collision.h"
#include "debug/config-npc.h"
#include "debug/entity-visibility.h"
#include "mapeditor/map-editor.h"
#include "vehicles/vehicle-render.h"
#include "config.h"
#include "config/actor-collision-config.h"
#include "config/movement-config.h"
#include "gamemode/map-config.h"
#include "network/community-match-client.h"
#include "network/multiplayer-context.h"
#include "npc/npc.h"
#include "physics/constraints/constraint-debug.h"
#include "physics/movement/actor-pair-collision.h"
#include "render/render-command.h"
#include "render/world-shader.h"

namespace r = mimita::game::render;

extern Renderer* gRenderer;

extern void flushDebugTris(const Camera& camera);
extern void flushDebugLines(const Camera& camera);
extern void drawDebugLabels(const Camera& camera);
extern void drawLine(const Camera& camera, glm::vec3 a, glm::vec3 b, glm::vec4 color);
extern void drawPointCross(const Camera& camera, glm::vec3 p, float size, glm::vec4 color);
extern void drawBox(const Camera& camera, glm::vec3 center, glm::vec3 half, glm::vec4 color);
extern void drawOrientedBounds(const Camera& camera, const glm::mat4& transform, glm::vec3 localMin, glm::vec3 localMax, glm::vec4 color);
extern void drawWireSphere(const Camera& camera, glm::vec3 center, float radius, glm::vec4 color);
extern void drawWorldLabel(glm::vec3 worldPos, const char* text, glm::vec4 color);
extern void drawWorldLabelFaded(glm::vec3 worldPos, const char* text, glm::vec4 color,
                                float nearAlpha, float farDistance);
extern bool projectToScreen(const Camera& camera, glm::vec3 worldPos, float& x, float& y);
extern void drawCapsuleApprox(const Player& player, const Camera& camera);
extern void drawPlayerArchitectureDebug(const Player& player, const Camera& camera);
extern void drawRigEditorOverlay(const Player& player, const Camera& camera);
extern void drawCollisionEvents(const Camera& camera);
extern void drawCapsuleWire(const Camera& camera, const Capsule& c, glm::vec4 color);
extern void drawTransformAxes(const Camera& camera, const glm::mat4& transform, float scale);

// Camera axis debug: draws RGB axes at camera origin
// Red = right, Green = up, Blue = forward
// Toggle with: cam_axis_debug 1|0
bool gCamAxisDebug = false;

// Bunny-hop / air-acceleration overlay. Gated only by the movement config's
// debug_draw_enabled flag so it works independently of the master debug gate.
static void drawBhopDebug(const Player& player, const Camera& camera)
{
    const auto& cfg = MovementJsonConfig::instance().config();
    if (!cfg.debugDrawEnabled)
        return;

    // Horizontal velocity line
    const glm::vec4 velColor{0.0f, 1.0f, 0.4f, 1.0f};
    drawLine(camera, player.pos,
             player.pos + glm::vec3(player.vel.x, player.vel.y, 0.0f) * 0.25f,
             velColor);

    // Wish direction arrow (camera-relative wish rotated into world space)
    const glm::vec2 wish = player.inputWishMove;
    if (glm::length(wish) > 0.001f)
    {
        const float yawRad = glm::radians(player.yaw);
        const glm::vec2 forward(std::cos(yawRad), std::sin(yawRad));
        const glm::vec2 right(-forward.y, forward.x);
        const glm::vec2 worldWish = wish.x * right + wish.y * forward;
        drawLine(camera, player.pos,
                 player.pos + glm::vec3(worldWish.x, worldWish.y, 0.0f) * 0.5f,
                 {1.0f, 0.6f, 0.0f, 1.0f});
    }

    // Speed / cap label
    const float hSpeed = glm::length(glm::vec2(player.vel.x, player.vel.y));
    const float airWish = cfg.airMaxWishspeed > 0.0f
        ? std::min(cfg.airSpeed, cfg.airMaxWishspeed)
        : cfg.airSpeed;
    char buf[256];
    if (cfg.walkMode == MovementWalkMode::Source) {
        std::snprintf(buf, sizeof(buf),
            "SOURCE speed=%.1f ground=%d maxSpeed=%.1f stop=%.2f friction=%.2f "
            "dashGrace=%.2f bleed=%.2f imp=%.1f",
            hSpeed, (int)player.ground.onGround,
            cfg.sourceMaxSpeed > 0.0f ? cfg.sourceMaxSpeed : cfg.groundSpeed,
            cfg.stopspeed, cfg.sourceFriction,
            player.dash.dashGraceTimer, cfg.landingOverspeedBleed,
            player.externalImpulseMagnitude);
        // Air-strafe projection (Source PM_AirAccelerate) values while airborne:
        // horizontalVelocity, wishDir, currentSpeed = dot(vel, wishDir),
        // addSpeed, accelSpeed applied.
        if (!player.ground.onGround) {
            const MovementAirDebug& a = player.movementState().airDebug;
            std::snprintf(buf, sizeof(buf),
                "AIR hvel=(%.2f,%.2f) wish=(%.2f,%.2f) cur=%.2f add=%.2f "
                "accel=%.2f applied=%d",
                a.horizontalVelocity.x, a.horizontalVelocity.y,
                a.wishDir.x, a.wishDir.y, a.currentSpeed, a.addSpeed,
                a.accelSpeed, (int)a.applied);
            drawWorldLabel(player.pos + glm::vec3(0.0f, 0.0f, 1.7f), buf,
                           {1.0f, 1.0f, 0.4f, 1.0f});
        }
    } else {
        std::snprintf(buf, sizeof(buf),
            "BHOP speed=%.1f ground=%d airWish=%.1f cap=%.1f mode=%s strafeTol=%.0f",
            hSpeed, (int)player.ground.onGround, airWish, cfg.bunnyHopSpeedCap,
            cfg.maximumBhopSpeedMode == MovementSpeedCapMode::Hard ? "hard" :
            cfg.maximumBhopSpeedMode == MovementSpeedCapMode::Soft ? "soft" : "none",
            cfg.strafeAngularToleranceDegrees);
    }
    drawWorldLabel(player.pos + glm::vec3(0.0f, 0.0f, 1.2f), buf,
                   {0.0f, 1.0f, 1.0f, 1.0f});
}

void drawDebugStuff(const Player& player, const Camera& camera, const World& world)
{
    EntityVisibility::pollReload();
    drawBhopDebug(player, camera);

    const bool localVisibility = EntityVisibility::master();
    // The vehicle wheel/hitbox overlay is an explicit opt-in on top of the
    // debug master; it must reach flushDebugLines even when no legacy category
    // (DEBUG_PHYSICS and friends) is enabled, otherwise vehicle_wheels draws
    // nothing at all (R-RL-COLLISION-VISUAL-01).
    if (!DebugVis::enabled() && !localVisibility &&
        !vehiclePhysicsDebugEnabled())
        return;

    if (localVisibility)
    {
        const ActorCollisionConfig& collisionConfig = ActorCollisionConfig::instance();

        if (EntityVisibility::draw(EntityVisibility::Category::ActorCapsules))
        {
            EntityVisibility::setActiveDrawCategory(
                EntityVisibility::Category::ActorCapsules);
            const std::string localPreset =
                MimitaNet::CommunityMatchClient::instance().active()
                    ? MimitaNet::CommunityMatchClient::instance().actorPresetId()
                    : std::string();
            const auto drawActor = [&](const Player& actor, const std::string& preset,
                                       const glm::vec4& color,
                                       bool selected = false) {
                const ActorCollisionProfile& profile = collisionConfig.profileFor(preset);
                const bool crouching = actor.crouching;
                const Capsule capsule = actorPairCapsuleFor(
                    profile, actor.pos, actor.yaw, actor.sizeScale, actor.dead,
                    crouching ? animationRuntimeSettings().crouchHeightScale : 1.0f,
                    crouching ? animationRuntimeSettings().crouchHitboxAnchorMode : 1);
                const glm::vec4 faded = EntityVisibility::applyFade(
                    EntityVisibility::Category::ActorCapsules, selected,
                    glm::length(actor.pos - camera.pos), color);
                drawCapsuleWire(camera, capsule, faded);
            };

            drawActor(player, localPreset, {0.1f, 0.9f, 1.0f, 0.9f}, true);
            drawWorldLabel(player.pos + glm::vec3(0.0f, 0.0f, 2.2f),
                           ("actor capsule " + collisionConfig.profileFor(localPreset).id).c_str(),
                           EntityVisibility::applyFade(
                               EntityVisibility::Category::ActorCapsules, true,
                               glm::length(player.pos - camera.pos),
                               {0.1f, 0.9f, 1.0f, 1.0f}));

            if (mimita::game::npcSystemPtr())
                for (const Npc& npc : mimita::game::npcSystemPtr()->all()) {
                    const std::string actorId = "npc:" + std::to_string(npc.id) +
                        ":" + std::to_string(npc.transformEpoch);
                    const bool selected =
                        MapEditor::instance().isEditorObjectSelected(
                            EditorObjectKind::Actor, actorId);
                    drawActor(npc.body, npc.actorPresetId,
                              {1.0f, 0.55f, 0.15f, 0.9f}, selected);
                }

            if (mimita::game::mpContextPtr() && mimita::game::mpContextPtr()->active)
            {
                for (const auto& entry : mimita::game::mpContextPtr()->remotePlayers) {
                    const std::string actorId = "player:" +
                        std::to_string(entry.first);
                    const bool selected =
                        MapEditor::instance().isEditorObjectSelected(
                            EditorObjectKind::Actor, actorId);
                    drawActor(entry.second, std::string(),
                              {0.25f, 0.55f, 1.0f, 0.85f}, selected);
                }
                for (const auto& entry : mimita::game::mpContextPtr()->remoteNpcs)
                    drawActor(entry.second, std::string(), {0.8f, 0.35f, 1.0f, 0.85f});
            }
            EntityVisibility::clearActiveDrawCategory();
        }

        if (EntityVisibility::draw(EntityVisibility::Category::WeaponHitboxes))
        {
            EntityVisibility::setActiveDrawCategory(
                EntityVisibility::Category::WeaponHitboxes);
            const glm::vec4 hitboxColor{1.0f, 0.35f, 1.0f, 0.95f};
            const auto drawWeaponHitboxes = [&](const Player& actor,
                                                bool selected = false) {
                const glm::vec4 color = EntityVisibility::applyFade(
                    EntityVisibility::Category::WeaponHitboxes, selected,
                    glm::length(actor.pos - camera.pos), hitboxColor);
                const auto& dbgCaps = actor.weaponCollisionDebug->capsules;
                if (!dbgCaps.empty()) {
                    for (const auto& cap : dbgCaps) {
                        if (!cap.enabled) continue;
                        Capsule weaponCap;
                        weaponCap.a = cap.currentStart;
                        weaponCap.b = cap.currentEnd;
                        weaponCap.r = cap.radius;
                        drawCapsuleWire(camera, weaponCap, color);
                    }
                } else if (actor.collision.hasWeaponCollisionCapsule) {
                    drawCapsuleWire(camera, actor.weaponCollisionState().weaponCollisionCapsule, color);
                }
            };

            drawWeaponHitboxes(player, true);
            if (mimita::game::npcSystemPtr())
                for (const Npc& npc : mimita::game::npcSystemPtr()->all())
                    drawWeaponHitboxes(npc.body);
            if (mimita::game::mpContextPtr() && mimita::game::mpContextPtr()->active)
            {
                for (const auto& entry : mimita::game::mpContextPtr()->remotePlayers)
                    drawWeaponHitboxes(entry.second);
                for (const auto& entry : mimita::game::mpContextPtr()->remoteNpcs)
                    drawWeaponHitboxes(entry.second);
            }
            EntityVisibility::clearActiveDrawCategory();
        }

        if (EntityVisibility::draw(EntityVisibility::Category::NpcPositions) && mimita::game::npcSystemPtr())
        {
            EntityVisibility::setActiveDrawCategory(
                EntityVisibility::Category::NpcPositions);
            const glm::vec4 npcColor{0.15f, 1.0f, 0.4f, 0.9f};
            const std::vector<Npc>& liveNpcs =
                mimita::game::npcSystemPtr()->all();
            const std::vector<DebugVis::NpcDebugInfo> npcDebug =
                mimita::game::npcSystemPtr()->debugInfo();
            for (std::size_t i = 0; i < npcDebug.size(); ++i)
            {
                const DebugVis::NpcDebugInfo& npc = npcDebug[i];
                bool selected = false;
                if (i < liveNpcs.size()) {
                    const std::string actorId = "npc:" +
                        std::to_string(liveNpcs[i].id) + ":" +
                        std::to_string(liveNpcs[i].transformEpoch);
                    selected = MapEditor::instance().isEditorObjectSelected(
                        EditorObjectKind::Actor, actorId);
                }
                const glm::vec4 faded = EntityVisibility::applyFade(
                    EntityVisibility::Category::NpcPositions, selected,
                    glm::length(npc.position - camera.pos), npcColor);
                drawWireSphere(camera, npc.position, 0.18f, faded);
                drawLine(camera, npc.position,
                         npc.position + glm::vec3(0.0f, 0.0f, 1.8f), faded);
                drawLine(camera, npc.position, npc.pathTarget,
                         EntityVisibility::applyFade(
                             EntityVisibility::Category::NpcPositions, selected,
                             glm::length(npc.position - camera.pos),
                             {0.2f, 0.65f, 1.0f, 0.85f}));
                char label[160];
                std::snprintf(label, sizeof(label), "NPC %s speed=%.1f %s",
                              npc.action.c_str(), npc.finalSpeed,
                              npc.onFloor ? "grounded" : "airborne");
                drawWorldLabel(npc.position + glm::vec3(0.0f, 0.0f, 2.1f),
                               label, faded);
            }
            EntityVisibility::clearActiveDrawCategory();
        }
    }

    if (DebugVis::physics()) {
        drawCapsuleApprox(player, camera);
        drawLine(camera, player.pos, player.pos + player.vel * 0.25f, {0.0f,1.0f,0.2f,1.0f});
        drawLine(camera, player.pos, player.pos + glm::vec3(0,0,-3), {0.2f,0.5f,1.0f,1.0f});
        drawLine(camera, player.pos, player.pos + glm::vec3(0,0,2), {1.0f,1.0f,0.0f,1.0f});
        for (const Collider& collider : player.geometry().bodyColliders) {
            auto it = std::find_if(player.geometry().nodes.begin(), player.geometry().nodes.end(), [&](const TransformNode& node) {
                return node.name == collider.name;
            });
            if (it != player.geometry().nodes.end())
            {
                drawOrientedBounds(camera, it->worldTransform, collider.localMin, collider.localMax, {1.0f,0.2f,0.9f,0.85f});
                glm::vec3 origin = glm::vec3(it->worldTransform[3]);
                glm::vec3 xAxis = glm::normalize(glm::vec3(it->worldTransform[0])) * 0.25f;
                glm::vec3 yAxis = glm::normalize(glm::vec3(it->worldTransform[1])) * 0.25f;
                glm::vec3 zAxis = glm::normalize(glm::vec3(it->worldTransform[2])) * 0.25f;
                drawLine(camera, origin, origin + xAxis, {1.0f,0.1f,0.1f,1.0f});
                drawLine(camera, origin, origin + yAxis, {0.1f,1.0f,0.1f,1.0f});
                drawLine(camera, origin, origin + zAxis, {0.1f,0.4f,1.0f,1.0f});
            }
        }
    }

    if (DebugVis::playerArchitecture()) {
        drawPlayerArchitectureDebug(player, camera);
    }

    if (playerRigEditorActive()) {
        drawRigEditorOverlay(player, camera);
    }

    if (DebugVis::collision()) {
        drawCollisionEvents(camera);
    }

    if (DebugConfig::DEBUG_COLLISION_PLAYER) {
        Capsule cap = player.getCapsule();
        glm::vec4 capColor = player.ground.stableOnGround
            ? glm::vec4(0.0f, 1.0f, 0.0f, 0.6f)
            : glm::vec4(1.0f, 0.3f, 0.0f, 0.6f);
        drawWireSphere(camera, cap.a, cap.r, capColor);
        drawWireSphere(camera, cap.b, cap.r, capColor);
        for (int i = 0; i <= 8; i++) {
            float t = (float)i / 8.0f;
            glm::vec3 pA = cap.a + glm::vec3(cos(t * 6.2832f) * cap.r, sin(t * 6.2832f) * cap.r, 0.0f);
            glm::vec3 pB = cap.b + glm::vec3(cos(t * 6.2832f) * cap.r, sin(t * 6.2832f) * cap.r, 0.0f);
            drawLine(camera, pA, pB, capColor);
        }

        char info[128];
        if (player.ground.stableOnGround) {
            snprintf(info, sizeof(info), "GROUNDED stable=%d lostTimer=%.3f",
                     (int)player.ground.onGround, player.ground.groundLostTimer);
        } else {
            snprintf(info, sizeof(info), "AIR vel.z=%.2f",
                     player.vel.z);
        }
        drawWorldLabel(player.pos + glm::vec3(0, 0, PLAYER_HEIGHT + 0.8f), info, capColor);
    }

    if (DebugConfig::DEBUG_COLLISION_LIMB) {
        const glm::vec4 limbColor{0.8f, 0.4f, 0.1f, 0.8f};
        for (const Collider& collider : player.geometry().bodyColliders)
        {
            auto it = std::find_if(player.geometry().nodes.begin(), player.geometry().nodes.end(), [&](const TransformNode& node) {
                return node.name == collider.name;
            });
            if (it == player.geometry().nodes.end()) continue;

            const glm::mat4& xform = it->worldTransform;
            glm::vec3 localCenter = (collider.localMin + collider.localMax) * 0.5f;
            glm::vec3 localExtents = (collider.localMax - collider.localMin) * 0.5f;
            float axisLen = glm::length(localExtents);
            glm::vec3 axisDir(0.0f, 0.0f, 1.0f);
            if (axisLen > 0.001f)
                axisDir = localExtents / axisLen;
            glm::vec3 worldCenter = glm::vec3(xform * glm::vec4(localCenter, 1.0f));
            float radius = std::min(localExtents.x, localExtents.y) * 1.5f;
            radius = std::max(radius, BODY_SAMPLE_RADIUS);
            radius = std::min(radius, 0.35f);
            glm::vec3 worldA = worldCenter - glm::vec3(xform * glm::vec4(axisDir * axisLen, 0.0f));
            glm::vec3 worldB = worldCenter + glm::vec3(xform * glm::vec4(axisDir * axisLen, 0.0f));

            if (glm::length(worldB - worldA) > 0.001f) {
                drawWireSphere(camera, worldA, radius, limbColor);
                drawWireSphere(camera, worldB, radius, limbColor);
                for (int i = 0; i <= 6; i++) {
                    float t2 = (float)i / 6.0f;
                    glm::vec3 pA = worldA + glm::vec3(cos(t2 * 6.2832f) * radius, sin(t2 * 6.2832f) * radius, 0.0f);
                    glm::vec3 pB = worldB + glm::vec3(cos(t2 * 6.2832f) * radius, sin(t2 * 6.2832f) * radius, 0.0f);
                    drawLine(camera, pA, pB, limbColor);
                }
            } else {
                drawWireSphere(camera, worldCenter, radius, limbColor);
            }
            drawWorldLabel(worldCenter + glm::vec3(0.0f, 0.0f, radius + 0.3f),
                          collider.name.c_str(), limbColor);
        }

        if (player.collision.hasWeaponCollisionCapsule) {
            const glm::vec4 weaponColor{1.0f, 0.85f, 0.15f, 0.9f};
            // Draw all capsules from multi-capsule config
            const auto& dbgCaps = player.weaponCollisionDebug->capsules;
            if (!dbgCaps.empty()) {
                for (size_t ci = 0; ci < dbgCaps.size(); ++ci) {
                    if (!dbgCaps[ci].enabled) continue;
                    Capsule wCap;
                    wCap.a = dbgCaps[ci].currentStart;
                    wCap.b = dbgCaps[ci].currentEnd;
                    wCap.r = dbgCaps[ci].radius;
                    drawCapsuleWire(camera, wCap, weaponColor);
                    glm::vec3 center = (wCap.a + wCap.b) * 0.5f;
                    char lbl[96];
                    std::snprintf(lbl, sizeof(lbl), "weapon[%zu] r=%.2f", ci, wCap.r);
                    drawWorldLabel(center + glm::vec3(0.0f, 0.0f, wCap.r + 0.3f), lbl, weaponColor);
                }
            } else {
                // Fallback: single primary capsule
                const Capsule& weaponCap = player.weaponCollisionState().weaponCollisionCapsule;
                drawCapsuleWire(camera, weaponCap, weaponColor);
                glm::vec3 center = (weaponCap.a + weaponCap.b) * 0.5f;
                drawWorldLabel(center + glm::vec3(0.0f, 0.0f, weaponCap.r + 0.3f),
                               player.weaponCollisionState().weaponCollisionName.empty()
                                   ? "weapon"
                                   : player.weaponCollisionState().weaponCollisionName.c_str(),
                               weaponColor);
            }
        }

        if (DebugConfig::DEBUG_WEAPON_HITBOX && player.collision.hasWeaponCollisionCapsule) {
            const glm::vec4 hitboxColor{1.0f, 0.4f, 1.0f, 0.95f};
            // Draw all hitbox capsules
            const auto& dbgCaps = player.weaponCollisionDebug->capsules;
            if (!dbgCaps.empty()) {
                for (size_t ci = 0; ci < dbgCaps.size(); ++ci) {
                    if (!dbgCaps[ci].enabled) continue;
                    Capsule hCap;
                    hCap.a = dbgCaps[ci].currentStart;
                    hCap.b = dbgCaps[ci].currentEnd;
                    hCap.r = dbgCaps[ci].radius;
                    drawCapsuleWire(camera, hCap, hitboxColor);
                    char label[96];
                    std::snprintf(label, sizeof(label), "hitbox[%zu] r=%.2f", ci, hCap.r);
                    glm::vec3 center = (hCap.a + hCap.b) * 0.5f;
                    drawWorldLabel(center + glm::vec3(0.0f, 0.0f, hCap.r + 0.35f), label, hitboxColor);
                }
            } else {
                drawCapsuleWire(camera, player.weaponCollisionState().weaponCollisionCapsule, hitboxColor);
                char label[96];
                const Capsule& cap = player.weaponCollisionState().weaponCollisionCapsule;
                std::snprintf(label, sizeof(label), "weapon hitbox r=%.2f", cap.r);
                glm::vec3 center = (cap.a + cap.b) * 0.5f;
                drawWorldLabel(center + glm::vec3(0.0f, 0.0f, cap.r + 0.35f), label, hitboxColor);
            }
        }

        if (DebugConfig::DEBUG_COLLISION_BODY_PUSH)
        {
            glm::vec3 bodyPush = player.debugBodyCollisionPush;
            float bodyPushLen = glm::length(bodyPush);
            if (bodyPushLen > 0.001f) {
                glm::vec3 start = player.pos + glm::vec3(0.0f, 0.0f, PLAYER_HEIGHT * 0.5f);
                glm::vec3 end = start + bodyPush * (1.0f / bodyPushLen) * std::min(bodyPushLen * 5.0f, 2.0f);
                drawLine(camera, start, end, glm::vec4(1.0f, 0.3f, 0.1f, 0.9f));
                drawPointCross(camera, end, 0.1f, glm::vec4(1.0f, 0.3f, 0.1f, 0.9f));
            }

            glm::vec3 weaponPush = player.debugWeaponCollisionPush;
            float weaponPushLen = glm::length(weaponPush);
            if (weaponPushLen > 0.001f) {
                glm::vec3 start = player.pos + glm::vec3(0.0f, 0.0f, PLAYER_HEIGHT * 0.5f);
                glm::vec3 end = start + weaponPush * (1.0f / weaponPushLen) * std::min(weaponPushLen * 5.0f, 2.0f);
                drawLine(camera, start, end, glm::vec4(0.85f, 1.0f, 0.15f, 0.9f));
                drawPointCross(camera, end, 0.1f, glm::vec4(0.85f, 1.0f, 0.15f, 0.9f));
            }
        }
    }

    if (DebugConfig::DEBUG_COLLISION_SYSTEM) {
        drawCollisionEvents(camera);
    }

    if (DebugConfig::DEBUG_COLLISION_GRID) {
        int drawn = 0;
        int capped = 0;
        for (const CollisionTriangle& tri : world.collision().collisionMesh.triangles) {
            drawLine(camera, tri.a, tri.b, {1.0f, 0.3f, 0.0f, 0.55f});
            drawLine(camera, tri.b, tri.c, {1.0f, 0.3f, 0.0f, 0.55f});
            drawLine(camera, tri.c, tri.a, {1.0f, 0.3f, 0.0f, 0.55f});
            if (++drawn >= 8192) { capped = 1; break; }
        }
        if (capped) {
            char msg[128];
            snprintf(msg, sizeof(msg), "COLLISION TRIANGLE DRAW CAPPED at %d (total %zu)", drawn, world.collision().collisionMesh.triangles.size());
            drawWorldLabel(player.pos + glm::vec3(0.0f, 0.0f, PLAYER_HEIGHT + 1.2f), msg, {1.0f, 0.5f, 0.0f, 1.0f});
        }
    }

    if (DebugVis::render()) {
        drawLine(camera, camera.pos, camera.pos + camera.front * 5.0f, {0.2f,0.8f,1.0f,1.0f});

        const auto drawSpawn = [&](size_t i, const glm::vec3& position,
                                   const glm::vec3& forward, const std::string& tag,
                                   bool selected) {
            const glm::vec4 color = selected
                ? glm::vec4(1.0f, 0.85f, 0.1f, 1.0f)
                : glm::vec4(0.2f, 1.0f, 0.55f, 1.0f);
            const float radius = selected ? 0.55f : 0.35f;
            DebugVis::drawWireSphere(camera, position, radius, color);
            DebugVis::drawPointCross(camera, position, radius * 1.4f, color);
            DebugVis::drawLine(camera, position,
                               position + glm::vec3(0.0f, 0.0f, 1.5f), color);
            DebugVis::drawLine(camera, position, position + forward * 1.2f,
                               {0.25f, 0.65f, 1.0f, 1.0f});
            char label[192];
            snprintf(label, sizeof(label),
                     "SPAWN %zu%s %s (%.2f %.2f %.2f)",
                     i, selected ? " SELECTED" : "", tag.c_str(),
                     position.x, position.y, position.z);
            DebugVis::drawWorldLabel(
                position + glm::vec3(0.0f, 0.0f, 1.7f), label, color);
        };
        const auto& registry = MapConfigRegistry::instance();
        if (registry.hasCompleteSpawnManifest()) {
            // R-MAP-EDITOR-DELETE-03: do not redraw deleted raw GLB points.
            const auto& entries = registry.spawnManifestEntries();
            for (size_t i = 0; i < entries.size(); ++i) {
                const auto& entry = entries[i];
                if (entry.source != "map_glb" || !entry.enabled || entry.orphaned)
                    continue;
                const float yaw = glm::radians(entry.yaw);
                const glm::vec3 forward(-std::sin(yaw), std::cos(yaw), 0.0f);
                drawSpawn(i, entry.position, forward, entry.tag, false);
            }
        } else {
            for (size_t i = 0; i < world.spawnPoints.size(); ++i) {
                const SpawnPoint& spawn = world.spawnPoints[i];
                drawSpawn(i, spawn.position,
                          spawn.rotation * glm::vec3(0.0f, 1.0f, 0.0f),
                          spawn.tag, (int)i == world.selectedSpawnIndex);
            }
        }
    }

    if (EntityVisibility::draw(EntityVisibility::Category::MapObjects)) {
        EntityVisibility::setActiveDrawCategory(
            EntityVisibility::Category::MapObjects);
        for (const MapEntity& entity : MapConfigRegistry::instance().current().entities) {
            if (!entity.visible) continue;
            glm::vec4 color(0.2f, 0.8f, 1.0f, 1.0f);
            if (entity.type == "monster_zone") color = {1.0f, 0.25f, 0.15f, 1.0f};
            else if (entity.type == "checkpoint") color = {0.2f, 1.0f, 0.35f, 1.0f};
            else if (entity.type == "pickup") color = {1.0f, 0.85f, 0.1f, 1.0f};
            else if (entity.type == "damage_volume") color = {0.8f, 0.15f, 1.0f, 1.0f};
            else if (entity.type == "boss_trigger") color = {1.0f, 0.1f, 0.55f, 1.0f};
            const bool selected = MapEditor::instance().isEditorObjectSelected(
                EditorObjectKind::Entity, entity.id);
            color = EntityVisibility::applyFade(
                EntityVisibility::Category::MapObjects, selected,
                glm::length(entity.position - camera.pos), color);
            const glm::vec3 markerSize = glm::vec3(
                (std::isfinite(entity.size.x) && entity.size.x > 0.001f) ? entity.size.x : 1.0f,
                (std::isfinite(entity.size.y) && entity.size.y > 0.001f) ? entity.size.y : 1.0f,
                (std::isfinite(entity.size.z) && entity.size.z > 0.001f) ? entity.size.z : 1.0f);
            drawBox(camera, entity.position, markerSize * 0.5f, color);
            if (entity.type == "spawnpoint") {
                drawPointCross(camera, entity.position, 0.5f, color);
            } else if (entity.type == "pickup") {
                drawWireSphere(camera, entity.position, std::max(0.25f, entity.radius), color);
                drawLine(camera, entity.position, entity.position + glm::vec3(0.0f, 0.0f, 1.0f), color);
            } else {
                if (entity.radius > 0.0f)
                    drawWireSphere(camera, entity.position, entity.radius, {color.r, color.g, color.b, 0.35f});
            }
            char label[256];
            std::snprintf(label, sizeof(label), "%s %s", entity.type.c_str(), entity.id.c_str());
            drawWorldLabel(entity.position + glm::vec3(0.0f, 0.0f, markerSize.z), label,
                           {color.r, color.g, color.b, color.a});
        }
        EntityVisibility::clearActiveDrawCategory();
    }

    if (DebugVis::bounds()) {
        drawBox(camera, player.pos + glm::vec3(0,0,1), {0.55f,0.55f,1.0f}, {1.0f,0.0f,1.0f,1.0f});
        int drawn = 0;
        if (!world.collision().collisionMesh.empty()) {
            if (!world.collision().collisionChunks.empty() && world.collision().collisionChunkSize > 0.001f) {
                glm::ivec3 pc(
                    (int)std::floor(player.pos.x / world.collision().collisionChunkSize),
                    (int)std::floor(player.pos.y / world.collision().collisionChunkSize),
                    (int)std::floor(player.pos.z / world.collision().collisionChunkSize)

                );
                int chunkDrawn = 0;

                for (int x = pc.x - 1; x <= pc.x + 1; ++x)
                for (int y = pc.y - 1; y <= pc.y + 1; ++y)
                for (int z = pc.z - 1; z <= pc.z + 1; ++z) {
                    if (world.collision().collisionChunks.find(glm::ivec3(x, y, z)) == world.collision().collisionChunks.end())
                        continue;
                    glm::vec3 center = (glm::vec3(x, y, z) + glm::vec3(0.5f)) * world.collision().collisionChunkSize;
                    drawBox(camera, center, glm::vec3(world.collision().collisionChunkSize * 0.5f), {0.0f,1.0f,0.3f,0.35f});
                    if (++chunkDrawn >= 16)
                        break;
                }
            }
            for (const CollisionTriangle& tri : world.collision().collisionMesh.triangles) {
                drawLine(camera, tri.a, tri.b, {1.0f,0.85f,0.0f,0.65f});
                drawLine(camera, tri.b, tri.c, {1.0f,0.85f,0.0f,0.65f});
                drawLine(camera, tri.c, tri.a, {1.0f,0.85f,0.0f,0.65f});

                if (DebugVis::normals()) {
                    glm::vec3 center = (tri.a + tri.b + tri.c) / 3.0f;
                    drawLine(camera, center, center + tri.normal * 0.35f, {0.2f,1.0f,1.0f,0.8f});
                }
                if (++drawn >= 96) break;
            }
        } else {
            for (const Block& b : world.blocks) {
                drawBox(camera, b.pos, b.size * 0.5f, {1.0f,1.0f,0.0f,0.85f});
                if (++drawn >= 24) break;
            }
        }
    }

    if (gRenderer && r::worldShader().ensureLoaded()) {
        r::useProgram(r::worldShader().program());

        r::uniform1i(r::worldShader().uniform("uUseColor"), 0);
    }
    drawConstraintDebug(camera);
    flushDebugTris(camera);
    flushDebugLines(camera);
    drawDebugLabels(camera);

    // ── Camera axis debug ─────────────────────────────────
    // Draws RGB arrows at the camera origin.
    // Red = right, Green = up, Blue = forward.
    if (gCamAxisDebug) {
        const float axisLen = 1.5f;
        glm::vec3 origin = camera.pos;
        // Right (+X) in world space
        ::drawLine(camera, origin, origin + camera.right * axisLen,
                   {1.0f, 0.0f, 0.0f, 1.0f});  // red
        // Up (+Z in Z-up system)
        ::drawLine(camera, origin, origin + camera.up * axisLen,
                   {0.0f, 1.0f, 0.0f, 1.0f});  // green
        // Forward
        ::drawLine(camera, origin, origin + camera.front * axisLen,
                   {0.0f, 0.0f, 1.0f, 1.0f});  // blue
        // Also draw a small cross at origin
        ::drawPointCross(camera, origin, 0.1f, {1.0f, 1.0f, 1.0f, 1.0f});
    }
}

namespace DebugVis {

void drawNpcDebugStuff(const std::vector<NpcDebugInfo>& npcs,
                             const Camera& camera)
{
    if (!DebugVis::masterEnabled() || !DebugConfig::DEBUG_NPC)
        return;

    const glm::vec4 awarenessColor{1.0f, 0.35f, 0.05f, 0.28f};
    const glm::vec4 moveColor{0.15f, 1.0f, 0.35f, 0.95f};
    const glm::vec4 targetColor{1.0f, 0.12f, 0.12f, 0.9f};
    const glm::vec4 pathColor{0.2f, 0.6f, 1.0f, 0.95f};
    const glm::vec4 groundedColor{0.1f, 1.0f, 0.25f, 1.0f};
    const glm::vec4 airborneColor{1.0f, 0.25f, 0.1f, 1.0f};

    for (const NpcDebugInfo& npc : npcs)
    {
        ::drawWireSphere(camera, npc.position, npc.awarenessRadius, awarenessColor);
        ::drawLine(camera, npc.position, npc.position + npc.velocity * 0.20f, {0.0f, 1.0f, 1.0f, 0.9f});
        ::drawLine(camera, npc.position, npc.position + npc.acceleration * 0.02f, {1.0f, 0.2f, 1.0f, 0.9f});
        ::drawLine(camera, npc.position, npc.position + npc.moveDirection * 2.0f, moveColor);
        ::drawLine(camera, npc.position, npc.pathTarget, pathColor);
        ::drawWireSphere(
            camera,
            npc.position + glm::vec3(0.0f, 0.0f, 0.15f),
            0.18f,
            npc.onFloor ? groundedColor : airborneColor
        );

        if (npc.hasTarget)
            ::drawLine(camera, npc.position + glm::vec3(0.0f, 0.0f, 1.2f),
                     npc.targetPosition + glm::vec3(0.0f, 0.0f, 1.2f),
                     targetColor);

        char label[160];
        snprintf(label, sizeof(label), "NPC d=%.1f %s speed=%.1f %s",
                 npc.difficulty,
                 npc.action.c_str(),
                 npc.finalSpeed,
                 npc.onFloor ? "grounded" : "airborne");
        ::drawWorldLabel(
            npc.position + glm::vec3(0.0f, 0.0f, 2.25f),
            label,
            npc.onFloor ? groundedColor : airborneColor
        );
    }
}

} // namespace DebugVis
