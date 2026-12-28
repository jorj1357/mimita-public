// 07 21 2026, 17 25
/* purpose
* Runs local body-part and equipped-weapon collision against GLB world geometry.
* Emits typed body/weapon-sourced movement contacts while preserving correction behavior.
* Keeps body/weapon collision diagnostics bounded and local to the collision system.
* Does NOT own movement reset formulas, weapon firing, damage, packets, rendering, or audio.
* Does NOT network body or weapon contacts, projectile hits, or explosion resets.
* Does NOT replace root capsule, sweep-slide, safety, or block collision phases.
*/

#include "physics/movement/collision-movement-contact.h"
#include "physics/collision-tuning.h"
#include "combat/player-weapon-collision-state.h"
#include "entities/player-geometry.h"
#include "combat/weapon-collision-debug.h"
#include "physics/movement/physics-collision-glb-body.h"
#include "physics/movement/physics-collision-shared.h"
#include "world/world.h"
#include "entities/player.h"
#include "physics/movement/player-movement-state.h"
#include "debug/debug-log.h"
#include "debug/debug-visuals.h"
#include "../../config.h"
#include "effects/effect-part.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <glm/glm.hpp>
#include <vector>

#define PHYS_LOG(...) Debug::logThrottled(Debug::Category::Collision, "physics-collision", DebugConfig::PRINT_INTERVAL, __VA_ARGS__)
#define BODY_LOG(...) Debug::logThrottled(Debug::Category::Collision, "body-weapon", 1.0f, __VA_ARGS__)

static MovementContactSource bodyWeaponContactSource(const char* label)
{
    return label && std::strcmp(label, "weapon") == 0
        ? MovementContactSource::Weapon
        : MovementContactSource::PlayerBody;
}

// TODO-DELETE: runBodyWeaponPass / doBodyWeaponCollisionPhase — superseded by
// the actor-triangle solver.
// Owner that replaces them: src/physics/movement/actor-triangle-solver.cpp
// (solveActorTriangleCollision) plus
// src/physics/movement/actor-collision-mesh.cpp (collectActorCollisionMeshes).
// These functions run a separate body-mesh + weapon-sphere/capsule pass and
// apply correction/response before the root sweep; the triangle owner instead
// builds ONE manifold for body + weapon + world and responds once.
// DO NOT DELETE until:
//   1. human gameplay testing proves the triangle path is at least as good in
//      Dust 3 Siberia, Trainkinda, and Chain of Judgement;
//   2. the weapon JSON capsule/sphere config path (collectBodyWeaponSpheres /
//      collectBodyWeaponContacts / recomputeWeaponCapsule) has been retired, and
//      the in-game weapon render-mesh transform is verified against the
//      collider mesh;
//   3. the body-contact spark boundary is confirmed preserved by
//      runActorTriangleCollisionStep (it currently is).
static int runBodyWeaponPass(
    Player& p, const World& world, bool& groundedThisFrame,
    bool& groundedByWeapon, int pass, int maxPasses,
    const std::vector<glm::mat4>& preservedPreviousTransforms, float dt)
{
    gBW = BWInvestigate{};

    auto t0 = std::chrono::steady_clock::now();
    p.updateModelWorldTransforms();
    // Refresh the current pose for this pass, but do not overwrite the pose
    // from the start of the tick. Mesh collision needs both poses to sweep the
    // actual limb triangles through the world.
    for (size_t i = 0; i < p.geometry().physicalBody.parts.size() &&
                       i < preservedPreviousTransforms.size(); ++i) {
        p.geometry().physicalBody.parts[i].previousWorldTransform =
            preservedPreviousTransforms[i];
    }
    recomputeWeaponCapsule(p);

    // Body collision: real per-part mesh triangles when enabled, else the
    // one-sphere-per-part approximation. Weapon collision stays on its
    // configured spheres/capsule either way.
    const bool useMeshBody = CollisionConfig::instance().bodyMeshCollision();
    std::vector<BodyWeaponSphere> weaponSpheres = collectBodyWeaponSpheres(p, !useMeshBody);
    std::vector<RecoveryContact> bwContacts;
    if (useMeshBody)
        bwContacts = collectBodyMeshContacts(p, world);
    if (weaponSpheres.empty() && bwContacts.empty()) return -1;

    char rootTag[64];
    std::snprintf(rootTag, sizeof(rootTag), "Player_Body_RootPass_%d", pass);
    Capsule rootCap = p.getCapsule();
    std::vector<int> sharedCandidates = gatherGLBTriangles(world, rootCap, p.aimDirection * 1.5f, rootTag);
    gBW.candidateCount = (int)sharedCandidates.size();

    {
        std::vector<RecoveryContact> weaponContacts =
            collectBodyWeaponContacts(p, world, weaponSpheres);
        bwContacts.insert(bwContacts.end(), weaponContacts.begin(),
                          weaponContacts.end());
    }

    // Weapon capsules: the weapon's solid bounding volume, tested exactly
    // against nearby world triangles.
    if (p.weaponCollisionDebug->capsuleMode && p.collision.hasWeaponCollisionCapsule) {
        const Capsule& wCap = p.weaponCollisionState().weaponCollisionCapsule;
        std::vector<int> weaponCands = gatherGLBTriangles(
            world, wCap, glm::vec3(0.0f), "weaponGather");
        std::vector<RecoveryContact> weaponCapsuleContacts =
            collectCapsuleRecoveryContacts(world, wCap, weaponCands, "weapon");
        int totalWeaponContacts = (int)weaponCapsuleContacts.size();
        bwContacts.insert(bwContacts.end(), weaponCapsuleContacts.begin(), weaponCapsuleContacts.end());
        gBW.weaponCapsuleContactCount = totalWeaponContacts;
    }

    for (const auto& c : bwContacts) {
        p.ground.realWorldContactThisFrame = true;
        p.ground.hasWorldContact = true;
        p.ground.worldContactLostTimer = 0.033f;

        // Canonical contact: kind/source/point/normal/penetration are identical
        // to the previous appendPlayerMovementContactForNormal call; the adapter
        // only adds the shape, subshape, sweep velocity, and material metadata.
        const bool isWeapon = c.label && std::strcmp(c.label, "weapon") == 0;
        const MovementShapeKind shapeKind = isWeapon
            ? MovementShapeKind::Capsule
            : (useMeshBody ? MovementShapeKind::TriangleMesh
                           : MovementShapeKind::Sphere);
        const MovementContact canonical = movementContactFromRecoveryContact(
            c,
            classifyCollisionMovementContactKind(
                c.normal, c.normal.z > MAX_WALKABLE_SLOPE_DOT, false),
            bodyWeaponContactSource(c.label),
            shapeKind,
            p.movementSimulationTick,
            MovementLifecycleIdentity{p.spawnGeneration, 0});
        p.movementState().movementContacts.addDeduplicated(canonical);

        if (DebugConfig::COLLISION_VERBOSE)
            Debug::log(Debug::Category::Collision,
                "[CANONICAL CONTACT] part=%s shape=%d sub=%d tri=%d pen=%.4f sweep=(%.3f %.3f %.3f) tick=%llu\n",
                c.label ? c.label : "?", (int)shapeKind, (int)canonical.subshape,
                c.triangleIndex, c.penetration,
                canonical.sweepVelocity.x, canonical.sweepVelocity.y,
                canonical.sweepVelocity.z,
                (unsigned long long)p.movementSimulationTick);

        if (c.label && std::strcmp(c.label, "weapon") != 0 &&
            p.bodySparkTick != p.movementSimulationTick) {
            EffectPart* spawned = EffectPartSystem::instance().spawnBodyContactSpark(p.pos, c.point, p.vel, 0.1f);
            if (spawned) p.bodySparkTick = p.movementSimulationTick;
        }
    }

    if (bwContacts.empty())
        return (pass == 0) ? -1 : 0;

    // Split body contacts into true foot-ground and push contacts. A walkable
    // normal alone is NOT enough: an arm/torso/weapon resting on a shallow slope
    // is not the ground under the feet. Only a walkable contact whose point is
    // near the feet grounds the player; every other body contact pushes the body
    // and is depenetrated below, so a limb can no longer jam inside a walkable
    // slope while the root is still.
    const Capsule groundCap = p.getCapsule();
    const float feetZ = groundCap.a.z - groundCap.r;
    std::vector<RecoveryContact> groundContacts, bodyPushContacts;
    for (const auto& c : bwContacts) {
        const bool walkable = c.normal.z > MAX_WALKABLE_SLOPE_DOT;
        const bool nearFeet = c.point.z <= feetZ + 0.15f;
        if (walkable && nearFeet)
            groundContacts.push_back(c);
        else
            bodyPushContacts.push_back(c);
    }

    // Ground contacts support player weight by default
    for (const RecoveryContact& gc : groundContacts) {
        applyCollisionContact(p, groundedThisFrame, gc.normal, gc.point, gc.penetration, gc.triangleIndex, gc.label);
        if (!groundedByWeapon && gc.label && std::strcmp(gc.label, "weapon") == 0) {
            groundedByWeapon = true;
            groundedThisFrame = true;
            if (p.vel.z < 0.0f) p.vel.z = 0.0f;
        }
    }

    // Root capsule contacts
    std::vector<RecoveryContact> bwRootContacts = collectCapsuleRecoveryContacts(world, rootCap, sharedCandidates);

    // Solver: combine root + ALL body push contacts (walkable-non-foot
    // included), so a limb touching any surface depenetrates instead of staying
    // embedded.
    std::vector<RecoveryContact> solverContacts;
    solverContacts.reserve(bwRootContacts.size() + bodyPushContacts.size());
    solverContacts.insert(solverContacts.end(), bwRootContacts.begin(), bwRootContacts.end());
    solverContacts.insert(solverContacts.end(), bodyPushContacts.begin(), bodyPushContacts.end());

    if (!solverContacts.empty()) {
        glm::vec3 correction = solveActorWorldCorrection(
            solverContacts, 0.01f,
            static_cast<std::uint32_t>(p.spawnGeneration),
            p.movementSimulationTick,
            nullptr, nullptr, p.vel);
        // NaN/infinity guard
        if (!std::isfinite(correction.x) || !std::isfinite(correction.y) || !std::isfinite(correction.z)) {
            BODY_LOG("[BODY WEAPON SAFETY] NaN correction in pass %d — zeroing", pass);
            correction = glm::vec3(0.0f);
        }
        float corrLen = glm::length(correction);
        if (corrLen > 0.001f) {
            constexpr float MAX_CORR_PER_PASS = 0.5f;
            if (corrLen > MAX_CORR_PER_PASS) correction *= MAX_CORR_PER_PASS / corrLen;
            p.pos += correction;
        }
    }

    if (pass == maxPasses - 1) {
        // Pass each contact's own swept part velocity and penetration so a
        // moving (or statically embedded) arm/leg/weapon pushes the whole body
        // even when the root is not moving into the wall.
        for (const auto& pc : bodyPushContacts) {
            const bool weaponContact =
                pc.label && std::strcmp(pc.label, "weapon") == 0;
            float bounceScale = 1.0f;
            if (weaponContact) {
                switch (p.weaponCollisionDebug->bounceMode) {
                case WeaponBounceMode::Custom:
                    bounceScale = p.weaponCollisionDebug->playerBounce;
                    break;
                case WeaponBounceMode::None:
                    bounceScale = 0.0f;
                    break;
                case WeaponBounceMode::InheritActor:
                default:
                    bounceScale = 1.0f;
                    break;
                }
            }
            respondVelocityAgainstNormal(
                p, pc.normal, actorSweepVelocity(pc.sweepDelta, dt), true,
                pc.penetration, pc.label, pc.triangleIndex, bounceScale);
        }
    }

    auto t1 = std::chrono::steady_clock::now();
    double totalMs = std::chrono::duration<float, std::milli>(t1 - t0).count();

    BODY_LOG(
        "[BODY PASS] pass=%d body=%s weaponSpheres=%zu candidates=%zu contacts=%zu elapsedMs=%.2f\n",
        pass, useMeshBody ? "mesh" : "sphere", weaponSpheres.size(),
        sharedCandidates.size(), bwContacts.size(), totalMs);

    return (int)bwContacts.size();
}

// TODO-DELETE: see the TODO-DELETE comment on runBodyWeaponPass above. This is
// the same owner's public entry point (called by doGLBTriangleCollisions only
// when config "actorTriangleSolver" is off).
void doBodyWeaponCollisionPhase(
    Player& p, const World& world, bool& groundedThisFrame, float dt)
{
    auto t0 = std::chrono::steady_clock::now();
    constexpr int MAX_PASSES = 3;
    constexpr float MAX_TOTAL_CORRECTION = 1.5f;
    int passesUsed = 0;
    bool groundedByWeapon = false;
    glm::vec3 totalCorrection(0.0f);
    std::vector<glm::mat4> preservedPreviousTransforms;
    preservedPreviousTransforms.reserve(p.geometry().physicalBody.parts.size());
    for (const PhysicalBodyPart& part : p.geometry().physicalBody.parts)
        preservedPreviousTransforms.push_back(part.previousWorldTransform);

    for (int pass = 0; pass < MAX_PASSES; ++pass) {
        glm::vec3 beforePos = p.pos;
        int result = runBodyWeaponPass(p, world, groundedThisFrame,
            groundedByWeapon, pass, MAX_PASSES, preservedPreviousTransforms, dt);
        if (result < 0) { passesUsed = pass + 1; break; }
        passesUsed = pass + 1;
        totalCorrection += p.pos - beforePos;
    }

    // Clamp total correction for the entire phase
    float totalCorrLen = glm::length(totalCorrection);
    if (totalCorrLen > MAX_TOTAL_CORRECTION) {
        BODY_LOG("[BODY WEAPON SAFETY] total correction %.3f exceeds max %.3f — clamping",
            totalCorrLen, MAX_TOTAL_CORRECTION);
        // Undo excess: scale back the final position
        glm::vec3 excess = totalCorrection * (1.0f - MAX_TOTAL_CORRECTION / totalCorrLen);
        p.pos -= excess;
    }

    auto t1 = std::chrono::steady_clock::now();
    float elapsedMs = std::chrono::duration<float, std::milli>(t1 - t0).count();
    BODY_LOG("[BODY PHASE] passes=%d totalMs=%.2f totalCorr=%.3f\n",
        passesUsed, elapsedMs, totalCorrLen);
}
