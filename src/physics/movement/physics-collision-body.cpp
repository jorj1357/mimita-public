#include "combat/player-weapon-collision-state.h"
#include "physics/collision-tuning.h"
#include "entities/player-geometry.h"
#include "combat/weapon-collision-debug.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <vector>
#include <cmath>
#include <glm/glm.hpp>
#include "entities/player.h"
#include "world/world.h"
#include "world/world-collision.h"
#include "physics/movement/physics-collision.h"
#include "physics/movement/physics-collision-shared.h"
#include "combat/weapon-collision-config.h"
#include "debug/debug-log.h"

#define BWLOG(...) Debug::logThrottled(Debug::Category::Collision, "bw-investigate", 1.0f, __VA_ARGS__)

// Default skin/margin fallback (used when per-weapon skin is unavailable).
constexpr float DEFAULT_WEAPON_COLLISION_SKIN = 0.04f;

BWInvestigate gBW;

static bool computeBodyPartCenter(
    const glm::mat4& xform,
    const Collider& collider,
    glm::vec3& outCenter,
    float& outRadius
) {
    glm::vec3 localCenter = (collider.localMin + collider.localMax) * 0.5f;
    glm::vec3 localExtents = (collider.localMax - collider.localMin) * 0.5f;

    outCenter = glm::vec3(xform * glm::vec4(localCenter, 1.0f));
    outRadius = std::max({localExtents.x, localExtents.y, localExtents.z, BODY_SAMPLE_RADIUS});
    outRadius = std::min(outRadius, 0.35f);
    return true;
}

// TODO-DELETE (conditional): recomputeWeaponCapsule.
// Builds the legacy weapon collision capsule from weaponCollisionWorld and the
// grip/muzzle/radius config. The triangle owner instead uses the weapon render
// mesh triangles (ensureActorWeaponColliderMeshFromEquipped +
// actor-triangle-solver.cpp).
// NOT deletable yet: combat/weapon-swordsword.cpp still calls it (sword swing
// geometry), and the legacy body phase calls it. Migrate those consumers first.
// DO NOT DELETE until human gameplay testing proves the triangle weapon path in
// Dust 3 Siberia, Trainkinda, and Chain of Judgement.
void recomputeWeaponCapsule(Player& p)
{
    // The weaponCollisionWorld transform is needed by applyCollisionConfig to
    // convert JSON local-space offsets to world-space collision spheres.
    // Compute it from the right arm attachment transform.
    bool foundArm = false;
    for (const PhysicalBodyPart& part : p.geometry().physicalBody.parts)
    {
        if (part.name != "rightArm")
            continue;
        foundArm = true;
        p.weaponCollisionState().weaponCollisionWorld = part.worldTransform * p.weaponCollisionState().weaponLocalToArm;
        if (p.hasValidWeapon && p.equippedSlot >= 1)
            p.weaponCollisionState().weaponModelTransform = p.weaponCollisionState().weaponCollisionWorld;
        break;
    }

    if (!foundArm) {
        p.weaponCollisionState().weaponCollisionWorld = glm::mat4(1.0f);
        p.weaponCollisionDebug->fromJsonConfig = false;
        p.weaponCollisionDebug->capsuleMode = false;
        p.weaponCollisionDebug->valid = false;
        p.weaponCollisionDebug->spheres.clear();
        p.weaponCollisionDebug->capsule.enabled = false;
        p.weaponCollisionDebug->capsules.clear();
        p.weaponCollisionDebug->usesJsonMesh = false;
        p.weaponCollisionState().weaponColliderMesh.clear();
        p.weaponCollisionState().weaponColliderMeshPath.clear();
        p.collision.hasWeaponCollisionCapsule = false;
        p.weaponCollisionState().weaponModelTransform = glm::mat4(1.0f);
        return;
    }

    // Apply JSON config — this is the ONLY source of weapon collision data.
    WeaponCollisionJsonConfig::instance().applyCollisionConfig(p);

    if (p.weaponCollisionDebug->usesJsonMesh)
        return;

    // Capsule mode (default): rebuild the world-space weapon collision capsule
    // from the local capsule shape (model-derived or config-overridden) via the
    // weapon's world transform, so the collision matches the rendered weapon.
    if (p.weaponCollisionDebug->capsuleMode) {
        Capsule cap;
        cap.a = glm::vec3(p.weaponCollisionState().weaponCollisionWorld * glm::vec4(p.weaponCollisionState().weaponGripLocal, 1.0f));
        cap.b = glm::vec3(p.weaponCollisionState().weaponCollisionWorld * glm::vec4(p.weaponCollisionState().weaponMuzzleLocal, 1.0f));
        cap.r = p.weaponCollisionState().weaponRadiusLocal;
        if (glm::length(cap.b - cap.a) > 0.001f && cap.r > 0.001f) {
            p.weaponCollisionState().weaponCollisionCapsule = cap;
            p.collision.hasWeaponCollisionCapsule = true;
            p.weaponCollisionDebug->valid = true;
        }
        return;
    }

    if (!p.weaponCollisionDebug->fromJsonConfig) {
        // No JSON config for this weapon: no weapon collision.
        // This is intentional — weapon collision is fully data-driven.
        p.weaponCollisionDebug->valid = false;
        p.weaponCollisionDebug->spheres.clear();
        p.weaponCollisionDebug->capsule.enabled = false;
    }
}

// Generate sphere samples for configurable weapon colliders from JSON collision config.
// Uses fixed 5 samples per collider along the dominant axis.
// Collect sphere samples from all body parts + weapon for contact testing.
// Simple capsule-only: 5 samples along weapon grip→tip axis + body part spheres.
// TODO-DELETE: collectBodyWeaponSpheres — one AABB sphere per body part plus
// JSON weapon spheres. Superseded by collectActorCollisionMeshes
// (actor-collision-mesh.cpp), which supplies the real body/weapon triangles.
// Kept until the legacy body phase and this sphere approximation are removed and
// human gameplay testing proves the triangle path in Dust 3 Siberia, Trainkinda,
// and Chain of Judgement. Consolidation target: collectActorCollisionMeshes.
std::vector<BodyWeaponSphere> collectBodyWeaponSpheres(Player& p, bool includeBodyParts)
{
    auto t0 = std::chrono::steady_clock::now();
    std::vector<BodyWeaponSphere> spheres;
    spheres.reserve(p.geometry().physicalBody.parts.size() + 64);

    glm::vec3 rootMove = p.vel * 0.0f;
    (void)rootMove;

    // 1. Body part spheres (one per part — no redundancy). Skipped when the
    //    caller uses the per-part mesh-triangle path for body collision.
    if (includeBodyParts)
    {
        auto tb0 = std::chrono::steady_clock::now();
        int partCount = 0;
        for (const PhysicalBodyPart& part : p.geometry().physicalBody.parts)
        {
            if (part.collider.triangles.empty())
                continue;
            glm::vec3 center;
            float radius;
            if (!computeBodyPartCenter(part.worldTransform, part.collider, center, radius))
                continue;
            ++partCount;

            glm::vec3 prevCenter;
            computeBodyPartCenter(part.previousWorldTransform, part.collider, prevCenter, radius);
            glm::vec3 sweepDelta = center - prevCenter;

            spheres.push_back({center, radius, part.name.c_str(), sweepDelta});
        }
        auto tb1 = std::chrono::steady_clock::now();
        gBW.bodyPartSphereCount = partCount;
        gBW.bodyPartSpheresMs = std::chrono::duration<float, std::milli>(tb1 - tb0).count();
    }

    // 2. Weapon collision samples. The active actor-triangle solver still uses
    // the old simple weapon hitbox mode here: explicit JSON spheres plus
    // sampled spheres for configured capsules. Weapon render triangles stay a
    // fallback only; they are not part of the normal weapon-world path yet.
    {
        auto tw0 = std::chrono::steady_clock::now();
        const auto& wcd = *p.weaponCollisionDebug;
        if (wcd.valid)
        {
            if (wcd.fromJsonConfig)
            {
                gBW.weaponCapsuleSphereCount = (int)wcd.spheres.size();
                for (const auto& ds : wcd.spheres)
                {
                    if (!ds.collidesWithWorld) continue;
                    spheres.push_back({ds.currentCenter, ds.radius,
                                       ds.name.c_str(), ds.sweepDelta});
                }
            }
            else if (wcd.capsuleMode)
            {
                // Capsule mode is the simple pre-triangle weapon collider.
                // Sample each configured capsule like the existing JSON mode
                // does, so the active solver receives the same world contacts
                // without introducing a second collision response owner.
                constexpr int CAPSULE_SAMPLES = 8;
                const auto addCapsuleSamples = [&](const WeaponColliderDebugCapsule& cap) {
                    if (!cap.enabled || cap.radius <= 0.0f) return;
                    for (int si = 0; si < CAPSULE_SAMPLES; ++si)
                    {
                        const float t = (CAPSULE_SAMPLES > 1)
                            ? static_cast<float>(si) / static_cast<float>(CAPSULE_SAMPLES - 1)
                            : 0.5f;
                        const glm::vec3 current =
                            cap.currentStart + (cap.currentEnd - cap.currentStart) * t;
                        const glm::vec3 previous =
                            cap.previousStart + (cap.previousEnd - cap.previousStart) * t;
                        spheres.push_back({current, cap.radius, "weapon",
                                           current - previous});
                    }
                };

                if (!wcd.capsules.empty())
                {
                    for (const auto& cap : wcd.capsules)
                        addCapsuleSamples(cap);
                }
                else
                {
                    addCapsuleSamples(wcd.capsule);
                }
                gBW.weaponCapsuleSphereCount =
                    static_cast<int>(spheres.size()) -
                    (includeBodyParts ? gBW.bodyPartSphereCount : 0);
            }
        }
        auto tw1 = std::chrono::steady_clock::now();
        gBW.weaponCapsuleSpheresMs = std::chrono::duration<float, std::milli>(tw1 - tw0).count();
    }

    gBW.sphereCount = (int)spheres.size();
    auto t1 = std::chrono::steady_clock::now();
    gBW.collectSpheresMs = std::chrono::duration<float, std::milli>(t1 - t0).count();

    return spheres;
}

// Collect world-triangle contacts from all body/weapon spheres.
// Returns RecoveryContacts compatible with the batched solver.
// Uses a single union broadphase gather for all spheres instead of per-sphere
// uncached gathers. This eliminates ~250 heap allocations and ~250 spatial hash
// queries per frame (6 substeps × 3 passes × ~15 spheres).
// TODO-DELETE: collectBodyWeaponContacts — sphere-triangle contact test for the
// legacy body/weapon spheres. Superseded by collectActorMeshContacts
// (physics-collision-mesh.cpp) via solveActorTriangleCollision, which tests the
// real actor triangles and produces the unified manifold.
// Kept only for the legacy body phase. DO NOT DELETE until that phase is removed
// and human gameplay testing proves the triangle path in Dust 3 Siberia,
// Trainkinda, and Chain of Judgement.
std::vector<RecoveryContact> collectBodyWeaponContacts(
    const Player& p,
    const World& world,
    const std::vector<BodyWeaponSphere>& spheres
) {
    auto t0 = std::chrono::steady_clock::now();
    std::vector<RecoveryContact> contacts;
    constexpr float SLIDE_SLOP = 0.002f;

    // Use per-weapon collision skin from config, fall back to default
    float skin = p.weaponCollisionDebug->valid
        ? p.weaponCollisionDebug->collisionSkin
        : DEFAULT_WEAPON_COLLISION_SKIN;

    gBW.candidateCount = 0;
    int totalTests = 0;
    int sweepHits = 0;

    if (spheres.empty()) return contacts;

    // Build a union AABB encompassing all body/weapon spheres. This is the key
    // optimization: instead of doing N separate uncached broadphase queries (one
    // per sphere), we do ONE query for the union region and then filter per sphere.
    // The union AABB is tight — it only covers the actual sphere positions + radii.
    AABB unionBounds;
    {
        const auto& first = spheres[0];
        float r0 = first.radius + skin;
        unionBounds.min = first.center - glm::vec3(r0);
        unionBounds.max = first.center + glm::vec3(r0);
        for (size_t i = 1; i < spheres.size(); ++i) {
            const auto& s = spheres[i];
            float r = s.radius + skin;
            unionBounds.min = glm::min(unionBounds.min, s.center - glm::vec3(r));
            unionBounds.max = glm::max(unionBounds.max, s.center + glm::vec3(r));
        }
    }

    // Single broadphase query for the union region
    std::vector<int> unionCandidates;
    appendChunkTrianglesForAABB(world, unionBounds, 0.0f, unionCandidates, "bwUnionGather");
    gBW.candidateCount = (int)unionCandidates.size();

    // Per-sphere contact testing against the union candidates
    for (const BodyWeaponSphere& bs : spheres)
    {
        for (int triIdx : unionCandidates)
        {
            ++totalTests;
            if (triIdx < 0 || triIdx >= (int)world.collision().collisionMesh.triangles.size())
                continue;

            const CollisionTriangle& tri = world.collision().collisionMesh.triangles[triIdx];

            // The union gather is shared by all weapon samples, but a revolver
            // capsule can still contain several samples while a slope chunk
            // contains many triangles. Reject triangles outside this sample's
            // swept sphere before paying for the narrowphase test.
            const float queryRadius = bs.radius + skin;
            AABB sphereBounds;
            sphereBounds.min = glm::min(bs.center, bs.center + bs.sweepDelta) -
                               glm::vec3(queryRadius);
            sphereBounds.max = glm::max(bs.center, bs.center + bs.sweepDelta) +
                               glm::vec3(queryRadius);
            if (!overlaps(sphereBounds, collisionTriangleAABB(world.collision().collisionMesh, triIdx)))
                continue;

            // Sweep test: skip for static spheres (no movement delta)
            // to avoid paying for sweepSphereTriangle when it always early-outs.
            if (glm::dot(bs.sweepDelta, bs.sweepDelta) > 0.000001f)
            {
                float hitTime = 1.0f;
                glm::vec3 hitNormal, hitPoint;
                auto tsw0 = std::chrono::steady_clock::now();
                bool sweepHit = sweepSphereTriangle(bs.center, bs.sweepDelta, bs.radius + skin, tri,
                                                     hitTime, hitNormal, hitPoint);
                auto tsw1 = std::chrono::steady_clock::now();
                gBW.sweepSphereTriangleMs += std::chrono::duration<float, std::milli>(tsw1 - tsw0).count();
                gBW.sweepTests++;

                if (sweepHit && hitTime < 1.0f)
                {
                    float depth = (bs.radius + skin) - glm::dot(bs.center - hitPoint, hitNormal);
                    depth = std::max(0.0f, depth - skin);
                    if (depth > SLIDE_SLOP) {
                        contacts.push_back({hitNormal, hitPoint, bs.sweepDelta, depth, triIdx, nullptr, bs.label});
                        ++sweepHits;
                        continue;
                    }
                }
            }

            auto tst0 = std::chrono::steady_clock::now();
            Contact c;
            bool staticHit = sphereTriangleContact(bs.center, bs.radius + skin, tri, c);
            auto tst1 = std::chrono::steady_clock::now();
            gBW.sphereTriangleContactMs += std::chrono::duration<float, std::milli>(tst1 - tst0).count();
            gBW.staticTests++;

            if (staticHit && c.penetration > (SLIDE_SLOP + skin))
            {
                float skinPen = std::max(0.0f, c.penetration - skin);
                contacts.push_back({c.normal, c.point, bs.sweepDelta, skinPen, triIdx, nullptr, bs.label});
            }
        }
    }

    gBW.triangleTests = totalTests;
    gBW.contactsProduced = (int)contacts.size();

    auto t1 = std::chrono::steady_clock::now();
    gBW.collectContactsMs = std::chrono::duration<float, std::milli>(t1 - t0).count();

    return contacts;
}

// TODO-DELETE (conditional): collectPlayerBodyCollisionSamples.
// Produces 3 sample points per body part along the collider axis. It fed the
// legacy root sweep broadphase and the debug recovery view; the triangle owner
// uses the real part triangles and does not need samples.
// NOT deletable yet: physics-collision-glb-sweep-slide.cpp and the debug branch
// in physics-collision-dispatch.cpp still use it. Migrate those first. DO NOT
// DELETE until human gameplay testing proves the triangle path in Dust 3
// Siberia, Trainkinda, and Chain of Judgement.
std::vector<glm::vec3> collectPlayerBodyCollisionSamples(Player& p)
{
    std::vector<glm::vec3> samples;
    collectPlayerBodyCollisionSamples(p, samples);
    return samples;
}

void collectPlayerBodyCollisionSamples(Player& p, std::vector<glm::vec3>& samples)
{
    samples.clear();

    // Defensive limits: a valid player body is only a few units across. If a body
    // part's world transform is garbage (scattered over hundreds of units — see the
    // node-order bug in updateModelWorldTransforms), reject it so broadphase queries
    // never build a map-sized AABB.
    constexpr float MAX_BODY_EXTENT = 8.0f;
    constexpr float MAX_COLLIDER_AXIS = 4.0f;

    for (const Collider& collider : p.geometry().bodyColliders)
    {
        auto it = std::find_if(p.geometry().nodes.begin(), p.geometry().nodes.end(), [&](const TransformNode& node) {
            return node.name == collider.name;
        });
        if (it == p.geometry().nodes.end())
            continue;

        const glm::mat4& xform = it->worldTransform;

        // Compute capsule axis from collider bounds, then sample along it.
        // This replaces the old per-vertex sampling that caused limb snagging
        // on world geometry corners.
        glm::vec3 localCenter = (collider.localMin + collider.localMax) * 0.5f;
        glm::vec3 localExtents = (collider.localMax - collider.localMin) * 0.5f;
        float axisLen = glm::length(localExtents);
        glm::vec3 axisDir(0.0f, 0.0f, 1.0f);
        if (axisLen > 0.001f)
            axisDir = localExtents / axisLen;
        axisLen = std::min(axisLen, MAX_COLLIDER_AXIS);

        glm::vec3 worldCenter = glm::vec3(xform * glm::vec4(localCenter, 1.0f));
        if (glm::length(worldCenter - p.pos) > MAX_BODY_EXTENT)
            continue; // garbage transform — ignore this body part

        float radius = std::min(localExtents.x, localExtents.y) * 1.5f;
        // Scale radius up slightly to fill gaps between old triangle vertices
        radius = std::max(radius, BODY_SAMPLE_RADIUS);
        radius = std::min(radius, 0.35f); // cap to avoid excessive size

        glm::vec3 worldA = worldCenter - glm::vec3(xform * glm::vec4(axisDir * axisLen, 0.0f));
        glm::vec3 worldB = worldCenter + glm::vec3(xform * glm::vec4(axisDir * axisLen, 0.0f));
        if (glm::length(worldB - worldA) < 0.001f) {
            // Nearly spherical part: emit a single sample
            samples.push_back(worldCenter);
            continue;
        }

        // Sample 3 spheres along the capsule axis for smooth sliding
        for (int i = 0; i < 3; i++) {
            float t = (float)i / 2.0f;
            glm::vec3 pt = worldA + (worldB - worldA) * t;
            samples.push_back(pt);
        }
    }

}
