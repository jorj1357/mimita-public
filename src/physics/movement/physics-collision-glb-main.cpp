#include "entities/player-geometry.h"
#include "entities/player-dimensions.h"
#include "physics/collision-tuning.h"
#include "physics/movement/physics-collision-shared.h"
#include "physics/movement/physics-collision-glb-sweep.h"
#include "physics/movement/physics-collision-glb-body.h"
#include "physics/movement/physics-collision-glb-safety.h"
#include "physics/movement/physics-collision-glb-sweep-slide.h"
#include "physics/movement/actor-triangle-solver.h"
#include "physics/movement/physics-scratch.h"

#include <chrono>
#include <cstdio>
#include <cmath>
#include <vector>
#include <string>
#include <unordered_set>
#include <unordered_map>
#include <mutex>
#include <glm/glm.hpp>
#include "world/world.h"
#include "world/world-collision.h"
#include "entities/player.h"
#include "../../config.h"
#include "debug/debug-log.h"
#include "debug/debug-visuals.h"
#include "debug/structured-log.h"
#include "config/player-settings.h"
#include "perf/perf.h"
#include "physics/movement/physics-collision.h"

#define PHYS_LOG(...) Debug::logThrottled(Debug::Category::Collision, "physics-collision", DebugConfig::PRINT_INTERVAL, __VA_ARGS__)

namespace {
// Exact comparison is intentional: the root only changes when a collision stage
// adds a correction, so an unchanged root is bit-identical to the position the
// last updateModelWorldTransforms() call described.
inline bool rootPositionUnchanged(const glm::vec3& a, const glm::vec3& b)
{
    return glm::dot(a - b, a - b) == 0.0f;
}

struct FallbackLogState {
    uint32_t lastLoggedTick = 0;
    uint64_t suppressed = 0;
};

bool shouldLogActorTriangleFallback(const std::string& actorId, uint32_t tick,
                                    bool recovered, uint64_t& suppressed) {
    static std::mutex mutex;
    static std::unordered_map<std::string, FallbackLogState> states;
    std::lock_guard<std::mutex> lock(mutex);
    if (recovered) {
        states.erase(actorId);
        return false;
    }

    auto it = states.find(actorId);
    if (it == states.end()) {
        states.emplace(actorId, FallbackLogState{tick, 0});
        suppressed = 0;
        return true;
    }
    if (tick < it->second.lastLoggedTick ||
        tick - it->second.lastLoggedTick >= 1200) {
        suppressed = it->second.suppressed;
        it->second.lastLoggedTick = tick;
        it->second.suppressed = 0;
        return true;
    }
    ++it->second.suppressed;
    return false;
}
}

struct CollisionFrameDiag {
    double sweepSlideMs = 0.0;
    double depenGatherMs = 0.0;
    double depenSolveMs = 0.0;
    double floorRecoveryMs = 0.0;
    double bodyWeaponMs = 0.0;
    double emergencyCheckMs = 0.0;
    double emergencySearchMs = 0.0;
    double stuckTrackMs = 0.0;
    double debugVisMs = 0.0;
    double totalMs = 0.0;
    int depenIterations = 0;
    int depenContacts = 0;
    int emergencyDirsSearched = 0;
    bool emergencyTriggered = false;
};

// Spike detection: warns if a stage takes too long.
#define CHECK_COLL_SPIKE(NAME, MS) \
    do { \
        if ((MS) > 20.0f) \
            Debug::warn(Debug::Category::Collision, \
                "\033[31m[SPIKE]\033[0m %s %.1fms (threshold=20ms)\n", (NAME), (MS)); \
        else if ((MS) > 10.0f) \
            Debug::warn(Debug::Category::Collision, \
                "\033[38;5;214m[SPIKE]\033[0m %s %.1fms (threshold=10ms)\n", (NAME), (MS)); \
        else if ((MS) > 5.0f) \
            Debug::warn(Debug::Category::Collision, \
                "\033[33m[SPIKE]\033[0m %s %.1fms (threshold=5ms)\n", (NAME), (MS)); \
    } while(0)

static void logFrameSummary(const CollisionFrameDiag& d)
{
    CHECK_COLL_SPIKE("SweepSlide", d.sweepSlideMs);
    CHECK_COLL_SPIKE("Depen", d.depenGatherMs + d.depenSolveMs);
    CHECK_COLL_SPIKE("FloorRecovery", d.floorRecoveryMs);
    CHECK_COLL_SPIKE("BodyWeapon", d.bodyWeaponMs);
    CHECK_COLL_SPIKE("Emergency", d.emergencyCheckMs + d.emergencySearchMs);
    CHECK_COLL_SPIKE("StuckTracking", d.stuckTrackMs);
    CHECK_COLL_SPIKE("DebugVis", d.debugVisMs);

    Debug::logThrottled(Debug::Category::Collision, "frame-summary", 1.0f,
        "[COLLISION FRAME]\n"
        "  SweepSlide ......... %.2f ms\n"
        "  Depen .............. %.2f ms (gather=%.2f solve=%.2f iters=%d contacts=%d)\n"
        "  FloorRecovery ...... %.2f ms\n"
        "  BodyWeapon ......... %.2f ms\n"
        "  Emergency .......... %.2f ms (search=%.2f dirs=%d triggered=%d)\n"
        "  StuckTracking ...... %.2f ms\n"
        "  DebugVis ........... %.2f ms\n"
        "  Total .............. %.2f ms\n",
        d.sweepSlideMs,
        d.depenGatherMs + d.depenSolveMs, d.depenGatherMs, d.depenSolveMs,
        d.depenIterations, d.depenContacts,
        d.floorRecoveryMs,
        d.bodyWeaponMs,
        d.emergencyCheckMs + d.emergencySearchMs, d.emergencySearchMs,
        d.emergencyDirsSearched, (int)d.emergencyTriggered,
        d.stuckTrackMs,
        d.debugVisMs,
        d.totalMs);
}

static void logNpcCollisionSubstageSample(
    const Player& p, const World& world, float dt,
    const CollisionTraceSnapshot& trace, const CollisionFrameDiag& diag)
{
    if (!isCurrentEntityNpc() || diag.totalMs < 10.0)
        return;

    // The aggregate NPC update record shows collision cost but cannot identify
    // which legacy capsule pass owns an outlier. Keep this diagnostic bounded
    // across the whole server rather than emitting one row per NPC per tick.
    static auto nextLogTime = std::chrono::steady_clock::time_point{};
    static uint64_t suppressed = 0;
    const auto now = std::chrono::steady_clock::now();
    if (now < nextLogTime) {
        ++suppressed;
        return;
    }
    nextLogTime = now + std::chrono::milliseconds(250);
    const uint64_t suppressedSinceLast = suppressed;
    suppressed = 0;

    StructuredLogger::instance().writeEvent(
        StructuredCategory::Collision, StructuredLevel::Important,
        "npc.collision.substage-sample", p.username,
        "rate-limited legacy NPC collision outlier stage timings",
        static_cast<uint32_t>(p.movementSimulationTick),
        nlohmann::json{
            {"actor", p.username}, {"dt", dt}, {"total_ms", diag.totalMs},
            {"sweep_slide_ms", diag.sweepSlideMs},
            {"depenetration_gather_ms", diag.depenGatherMs},
            {"depenetration_solve_ms", diag.depenSolveMs},
            {"floor_recovery_ms", diag.floorRecoveryMs},
            {"emergency_check_ms", diag.emergencyCheckMs},
            {"emergency_search_ms", diag.emergencySearchMs},
            {"emergency_triggered", diag.emergencyTriggered},
            {"emergency_directions_searched", diag.emergencyDirsSearched},
            {"stuck_tracking_ms", diag.stuckTrackMs},
            {"debug_visualization_ms", diag.debugVisMs},
            {"initial_candidates", trace.initialCandidates},
            {"max_candidates", trace.maxCandidates},
            {"sweep_hits", trace.sweepHits},
            {"recovery_contacts", trace.maxRecoveryContacts},
            {"depenetration_iterations", diag.depenIterations},
            {"depenetration_contacts", diag.depenContacts},
            {"body_part_count", p.geometry().physicalBody.parts.size()},
            {"world_triangle_count", world.collision().collisionMesh.triangles.size()},
            {"position", {p.pos.x, p.pos.y, p.pos.z}},
            {"velocity", {p.vel.x, p.vel.y, p.vel.z}},
            {"suppressed_since_last", suppressedSinceLast}},
        __FILE__, __LINE__, __FUNCTION__);
}

static void trackGrowth(Player& p, int candidates, int contacts, int bodySpheres)
{
    auto& d = p.collision;
    if (candidates > d.diagPrevCandidates) d.diagCandidateGrowthFrames++;
    else if (candidates < d.diagPrevCandidates) d.diagCandidateGrowthFrames = 0;
    d.diagPrevCandidates = candidates;

    if (contacts > d.diagPrevContacts) d.diagContactGrowthFrames++;
    else if (contacts < d.diagPrevContacts) d.diagContactGrowthFrames = 0;
    d.diagPrevContacts = contacts;

    if (bodySpheres > d.diagPrevBodySpheres) d.diagBodySphereGrowthFrames++;
    else if (bodySpheres < d.diagPrevBodySpheres) d.diagBodySphereGrowthFrames = 0;
    d.diagPrevBodySpheres = bodySpheres;

    if (d.diagCandidateGrowthFrames >= 10)
        Debug::warn(Debug::Category::Collision,
            "[GROWTH WARNING] candidates increasing for %d frames (current=%d prev=%d)\n",
            d.diagCandidateGrowthFrames, candidates, d.diagPrevCandidates);
    if (d.diagContactGrowthFrames >= 10)
        Debug::warn(Debug::Category::Collision,
            "[GROWTH WARNING] contacts increasing for %d frames (current=%d prev=%d)\n",
            d.diagContactGrowthFrames, contacts, d.diagPrevContacts);
    if (d.diagBodySphereGrowthFrames >= 10)
        Debug::warn(Debug::Category::Collision,
            "[GROWTH WARNING] bodySpheres increasing for %d frames (current=%d prev=%d)\n",
            d.diagBodySphereGrowthFrames, bodySpheres, d.diagPrevBodySpheres);
}

void doGLBTriangleCollisions(
    Player& p,
    const World& world,
    bool& groundedThisFrame,
    float dt,
    bool includePhysicalEntities,
    bool slideOnly
) {
    const bool arcadeCollision =
        CollisionConfig::instance().arcadeCollision();
    // Bounded ownership proof: one row per second naming the active
    // actor-vs-entity contact owner. The owners are mode-exclusive.
    {
        static auto sNextOwnerLog = std::chrono::steady_clock::time_point{};
        const auto ownerNow = std::chrono::steady_clock::now();
        if (ownerNow >= sNextOwnerLog)
        {
            sNextOwnerLog = ownerNow + std::chrono::seconds(1);
            const bool triangleOwner =
                !arcadeCollision &&
                CollisionConfig::instance().actorTriangleSolver();
            const char* owner = arcadeCollision
                ? "arcade_capsule"
                : (triangleOwner ? "triangle_solver" : "legacy_glb");
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Collision, StructuredLevel::Important,
                "entity.contact.owner", owner,
                "one actor-vs-entity contact owner for the current mode",
                static_cast<uint32_t>(p.movementSimulationTick),
                nlohmann::json{{"owner", owner},
                               {"arcade", arcadeCollision},
                               {"multi_owner", false}});
        }
    }
    // ── Single actor-triangle owner (opt-in, hot-reloadable) ─────────────
    // When enabled, every living actor that has a physical body uses the one
    // triangle solver. NPCs intentionally share this owner; their navigation
    // code only supplies movement intent and must not select a legacy solver.
    // Arcade collision always uses the capsule path so limb/weapon geometry is
    // never part of collision.
    if (!arcadeCollision &&
        (slideOnly || CollisionConfig::instance().actorTriangleSolver()))
    {
        if (runActorTriangleCollisionStep(
                p, world, groundedThisFrame, dt,
                includePhysicalEntities, slideOnly))
        {
            if (isCurrentEntityNpc()) {
                uint64_t ignored = 0;
                shouldLogActorTriangleFallback(p.username,
                    static_cast<uint32_t>(p.movementSimulationTick), true, ignored);
            }
            gLastCollisionTrace = CollisionTraceSnapshot{};
            gLastCollisionTrace.startPos = p.pos;
            gLastCollisionTrace.finalPos = p.pos;
            return;
        }
        // Keep fallback explicit and searchable. This is temporary migration
        // evidence, not a second collision owner: missing world/body geometry
        // must be visible in events.jsonl instead of silently looking like a
        // successful triangle solve.
        if (isCurrentEntityNpc()) {
            uint64_t suppressed = 0;
            if (shouldLogActorTriangleFallback(p.username,
                    static_cast<uint32_t>(p.movementSimulationTick), false, suppressed)) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::Collision, StructuredLevel::Important,
                    "actor-collision.fallback", p.username,
                    "triangle backend unavailable for NPC", (uint32_t)p.movementSimulationTick,
                    {{"actor_kind", "npc"}, {"backend_requested", "triangle"},
                     {"fallback_backend", "legacy"}, {"reason", "missing_world_or_body_triangles"},
                     {"body_part_count", p.geometry().physicalBody.parts.size()},
                     {"world_triangle_count", world.collision().collisionMesh.triangles.size()},
                     {"suppressed_since_last", suppressed}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
        }
    }

    // NOTE: everything below this point is the LEGACY player GLB pipeline
    // (body/weapon, root capsule sweep-slide, batched capsule depenetration,
    // floor recovery, emergency stuck). The actor-triangle solver above
    // (runActorTriangleCollisionStep) is the intended replacement owner. Each
    // legacy phase below is marked TODO-DELETE with its own removal conditions.
    // Do not delete a phase until the triangle path is accepted by human
    // gameplay testing in Dust 3 Siberia, Trainkinda, and Chain of Judgement.
    CollisionFrameDiag diag;
    auto tFrameStart = std::chrono::steady_clock::now();
    constexpr float SURFACE_SLOP = 0.01f;
    constexpr float MAX_CORRECTION = 2.0f;

    glm::vec3 totalMove = (p.vel + p.externalImpulse) * dt;
    glm::vec3 remainingMove;
    CollisionTraceSnapshot trace;
    auto& scratch = physicsScratch();
    auto& candidates = scratch.ints;
    candidates.clear();
    if (candidates.capacity() < 512)
        candidates.reserve(512);

    // TODO-DELETE: Phase 1 — body/weapon pass call. Superseded by the actor
    // triangle solver (solveActorTriangleCollision). Remove when the toggle path
    // is accepted and doBodyWeaponCollisionPhase is deleted.
    // ── 1. Body + weapon collision (before root capsule sweep) ──
    // Run first so weapon contacts push player position before the
    // root capsule sweep resolves. This prevents the weapon from
    // entering geometry — the player is pushed away at the weapon's
    // contact point before the capsule can move further into the wall.
    if (!arcadeCollision && !isCurrentEntityNpc())
    {
        Perf::ScopedTimer _bw("WeaponCollisions");
        auto t0 = std::chrono::steady_clock::now();
        doBodyWeaponCollisionPhase(p, world, groundedThisFrame, dt);
        auto t1 = std::chrono::steady_clock::now();
        diag.bodyWeaponMs = std::chrono::duration<float, std::milli>(t1 - t0).count();
        // Recompute totalMove after body/weapon may have adjusted position
        totalMove = (p.vel + p.externalImpulse) * dt;
    }

    // TODO-DELETE: Phase 2 — root capsule sweep + slide. Superseded by the
    // actor triangle solver. Step-up currently lives only here; either port it
    // to the triangle owner or accept dropping it (spec decision) before delete.
    // ── 2. Sweep + slide ─────────────────────────────────
    glm::vec3 afterSweepPosition = p.pos;
    {
        Perf::ScopedTimer _st("SweepSlide");
        auto t0 = std::chrono::steady_clock::now();
        doGLBSweepSlide(p, world, groundedThisFrame, dt, totalMove, remainingMove, trace, candidates);
        afterSweepPosition = p.pos;
        auto t1 = std::chrono::steady_clock::now();
        diag.sweepSlideMs = std::chrono::duration<float, std::milli>(t1 - t0).count();

        // The final Arcade diagnostic is emitted after recovery below. Keep
        // this stage boundary so any root translation after the capsule sweep
        // is measurable instead of looking like ordinary collision motion.
        trace.finalPos = afterSweepPosition;
    }

    // TODO-DELETE: Phase 3 — batched root capsule depenetration. Superseded by
    // the final-pose depenetration inside solveActorTriangleCollision. Depends
    // on collectCapsuleRecoveryContacts, which other owners still use.
    // ── 3. Batched depenetration ─────────────────────────
    // The model world transforms are refreshed once here. Later stages may skip
    // their own full-skeleton rebuild when the root position is still exactly
    // the position those transforms describe (see phase 4/5 below).
    glm::vec3 posAtLastTransformUpdate = p.pos;
    bool depenetrationCleanAtEnd = false;
    {
        Perf::ScopedTimer _dt("Depenetration");
        auto t0 = std::chrono::steady_clock::now();
        p.updateModelWorldTransforms();
        posAtLastTransformUpdate = p.pos;
        Capsule cap = p.getCapsule();
        {
            auto tg0 = std::chrono::steady_clock::now();
            gatherGLBTriangles(candidates, world, cap, glm::vec3(0.0f), "Player_Capsule_Depen");
            auto tg1 = std::chrono::steady_clock::now();
            diag.depenGatherMs = std::chrono::duration<float, std::milli>(tg1 - tg0).count();
        }

        for (int depenIter = 0; depenIter < 4; ++depenIter)
        {
            std::vector<RecoveryContact> contacts = collectCapsuleRecoveryContacts(
                world, cap, candidates
            );
            trace.maxRecoveryContacts = std::max(trace.maxRecoveryContacts, (int)contacts.size());

            if (contacts.empty())
            {
                // No candidate triangle penetrates the capsule by more than
                // SURFACE_SLOP at this exact root position.
                depenetrationCleanAtEnd = true;
                break;
            }
            diag.depenIterations++;
            diag.depenContacts = (int)contacts.size();

            float iterMaxPen = 0.0f;
            glm::vec3 correction = solveActorWorldCorrection(
                contacts, SURFACE_SLOP,
                static_cast<std::uint32_t>(p.spawnGeneration),
                p.movementSimulationTick,
                &iterMaxPen, nullptr, totalMove);
            trace.maxPenetration = std::max(trace.maxPenetration, iterMaxPen);

            float corrLen = glm::length(correction);
            if (corrLen > MAX_CORRECTION)
                correction *= MAX_CORRECTION / corrLen;

            p.pos += correction;
            cap = p.getCapsule();

            for (const RecoveryContact& c : contacts)
                applyCollisionContact(p, groundedThisFrame, c.normal, c.point, c.penetration, c.triangleIndex, c.label);

            DebugVis::recordDepenetration(p.pos - correction, correction, "glb-batched-depen");

            if (glm::dot(correction, correction) < 0.0000001f)
                break;
        }
        auto t1 = std::chrono::steady_clock::now();
        diag.depenSolveMs = std::chrono::duration<float, std::milli>(t1 - t0).count() - diag.depenGatherMs;
    }

    // TODO-DELETE: Phase 4 — floor recovery call. Superseded by triangle
    // depenetration + triangle-only grounding. Remove with doFloorRecovery.
    // ── 4. Floor recovery ────────────────────────────────
    const bool floorTransformsCurrent =
        rootPositionUnchanged(p.pos, posAtLastTransformUpdate);
    {
        Perf::ScopedTimer _fr("GroundDetection");
        auto t0 = std::chrono::steady_clock::now();
        // Skip the redundant full-skeleton rebuild when the root is still at the
        // position the phase-3 update described.
        doFloorRecovery(p, world, groundedThisFrame, floorTransformsCurrent);
        auto t1 = std::chrono::steady_clock::now();
        diag.floorRecoveryMs = std::chrono::duration<float, std::milli>(t1 - t0).count();
    }
    const bool transformsCurrentAfterFloor =
        rootPositionUnchanged(p.pos, posAtLastTransformUpdate);

    // TODO-DELETE: Phase 5 — emergency stuck escape. This is the block that can
    // teleport the actor and set p.vel = 0. The triangle owner depenetrates
    // without erasing momentum; a rate-limited diagnostic replaces this. Remove
    // only after human testing proves the triangle path never leaves the actor
    // stuck in Dust 3 Siberia, Trainkinda, and Chain of Judgement.
    // ── 5. Emergency stuck escape ────────────────────────
    // Early-out: the phase-3 depenetration pass already proved that no candidate
    // triangle penetrates this exact root capsule by more than SURFACE_SLOP
    // (0.01 m). STUCK_THRESHOLD is 0.05 m, so the stuck test cannot fire; the
    // duplicate full candidate gather and contact scan would return an empty set
    // and only reset stuckFrames. Reuse the phase-3 result instead of re-running
    // it (one full BVH query and one skeleton rebuild saved per actor per tick).
    const bool stuckCheckProvablyClean =
        depenetrationCleanAtEnd && transformsCurrentAfterFloor;
    if (stuckCheckProvablyClean)
    {
        p.collision.stuckFrames = 0;
    }
    else
    {
        Perf::ScopedTimer _es("CharVsWorld");
        auto t0 = std::chrono::steady_clock::now();
        constexpr float STUCK_THRESHOLD = 0.05f;
        const float EMERGENCY_SEARCH_RADIUS = PLAYER_HEIGHT + PLAYER_RADIUS * 4.0f;

        if (!transformsCurrentAfterFloor)
            p.updateModelWorldTransforms();
        Capsule stuckCheckCap = p.getCapsule();
        auto& stuckCandidates = scratch.ints3;
        gatherGLBTriangles(stuckCandidates, world, stuckCheckCap,
                           glm::vec3(0.0f), "Player_Capsule_EmergencyCheck");
        std::vector<RecoveryContact> stuckContacts = collectCapsuleRecoveryContacts(
            world, stuckCheckCap, stuckCandidates
        );

        float worstPen = 0.0f;
        for (const auto& c : stuckContacts)
            worstPen = std::max(worstPen, c.penetration);

        if (worstPen > STUCK_THRESHOLD)
        {
            p.collision.stuckFrames++;
            if (p.collision.stuckFrames >= 3)
            {
                diag.emergencyTriggered = true;

                glm::vec3 bestPos = p.pos;
                float bestPen = worstPen;
                bool foundFree = false;
                int dirsSearched = 0;
                // Bound the worst case: 13 dirs × ~128 steps each would be ~1664
                // full collision gathers per frame for a stuck-embedded entity.
                // Directions are ordered UP/DOWN first so a player embedded in a
                // floor escapes within the first few dozen tests, well under the cap.
                constexpr int MAX_EMERGENCY_TESTS = 512;
                const glm::vec3 searchDirs[] = {
                    { 0, 0, 1}, { 0, 0,-1}, { 1, 0, 0}, {-1, 0, 0},
                    { 0, 1, 0}, { 0,-1, 0}, { 1, 1, 0}, { 1,-1, 0}, {-1, 1, 0}, {-1,-1, 0},
                    { 1, 0, 1}, {-1, 0, 1}, { 0, 1, 1}, { 0,-1, 1}
                };

                const auto searchStart = std::chrono::steady_clock::now();
                for (glm::vec3 dir : searchDirs)
                {
                    if (glm::length(dir) > 0.001f)
                        dir = glm::normalize(dir);

                    for (float dist = 0.05f; dist <= EMERGENCY_SEARCH_RADIUS; dist += 0.05f)
                    {
                        if (dirsSearched >= MAX_EMERGENCY_TESTS) break;
                        ++dirsSearched;
                        glm::vec3 testPos = p.pos + dir * dist;
                        Player testP = p;
                        testP.pos = testPos;
                        Capsule testCap = testP.getCapsule();
                        char searchTag[64];
                        std::snprintf(searchTag, sizeof(searchTag), "Player_Capsule_EmergencySearch_%d", dirsSearched);
                        auto& testCandidates = scratch.ints3;
                        gatherGLBTriangles(testCandidates, world, testCap,
                                           glm::vec3(0.0f), searchTag);
                        std::vector<RecoveryContact> testContacts;
                        {
                            std::vector<glm::vec3> emptySamples;
                            testContacts = collectGLBRecoveryContacts(
                                world, testCap, emptySamples, testCandidates, BODY_SAMPLE_RADIUS
                            );
                        }

                        float testPen = 0.0f;
                        for (const auto& tc : testContacts)
                            testPen = std::max(testPen, tc.penetration);

                        if (testPen < 0.01f)
                        {
                            bestPos = testPos;
                            bestPen = testPen;
                            foundFree = true;
                            break;
                        }
                        if (testPen < bestPen)
                        {
                            bestPos = testPos;
                            bestPen = testPen;
                        }
                    }
                    if (dirsSearched >= MAX_EMERGENCY_TESTS || foundFree) break;
                }
                diag.emergencySearchMs =
                    std::chrono::duration<double, std::milli>(
                        std::chrono::steady_clock::now() - searchStart).count();
                diag.emergencyDirsSearched = dirsSearched;

                if (foundFree || bestPen < worstPen)
                {
                    DebugVis::recordDepenetration(p.pos, bestPos - p.pos, "emergency-stuck-escape");
                    p.pos = bestPos;
                    trace.emergencyEscaped = true;
                    p.vel = glm::vec3(0.0f);
                    p.collision.stuckFrames = 0;
                }
            }
        }
        else
        {
            p.collision.stuckFrames = 0;
        }
        auto t1 = std::chrono::steady_clock::now();
        diag.emergencyCheckMs = std::chrono::duration<float, std::milli>(t1 - t0).count() -
            diag.emergencySearchMs;
    }

    // Bounded proof that the early-outs above actually fire plus per-second
    // substage attribution: one aggregate per process per second, never one row
    // per actor. Replaces guesswork about which collision stage owns the time.
    {
        static auto sNextWindow = std::chrono::steady_clock::time_point{};
        static uint64_t sSolves = 0;
        static uint64_t sPlayerSolves = 0;
        static uint64_t sDepenClean = 0;
        static uint64_t sStuckSkipped = 0;
        static uint64_t sFloorTransformSkipped = 0;
        static double sSweepMs = 0.0;
        static double sDepenGatherMs = 0.0;
        static double sDepenSolveMs = 0.0;
        static double sFloorMs = 0.0;
        static double sEmergencyMs = 0.0;
        static double sTotalMs = 0.0;

        ++sSolves;
        if (!isCurrentEntityNpc())
            ++sPlayerSolves;
        if (depenetrationCleanAtEnd)
            ++sDepenClean;
        if (stuckCheckProvablyClean)
            ++sStuckSkipped;
        if (floorTransformsCurrent)
            ++sFloorTransformSkipped;
        sSweepMs += diag.sweepSlideMs;
        sDepenGatherMs += diag.depenGatherMs;
        sDepenSolveMs += diag.depenSolveMs;
        sFloorMs += diag.floorRecoveryMs;
        sEmergencyMs += diag.emergencyCheckMs + diag.emergencySearchMs;
        sTotalMs += std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - tFrameStart).count();

        const auto now = std::chrono::steady_clock::now();
        if (sNextWindow.time_since_epoch().count() == 0)
            sNextWindow = now + std::chrono::seconds(1);
        if (now >= sNextWindow)
        {
            sNextWindow = now + std::chrono::seconds(1);
            const double solves = sSolves > 0 ? (double)sSolves : 1.0;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Collision, StructuredLevel::Important,
                "collision.early-out-window", "collision",
                "per-second collision solve count, skipped duplicate stages, and substage cost",
                0,
                nlohmann::json{
                    {"solves", sSolves},
                    {"player_solves", sPlayerSolves},
                    {"npc_solves", sSolves - sPlayerSolves},
                    {"depenetration_clean", sDepenClean},
                    {"stuck_check_skipped", sStuckSkipped},
                    {"floor_transform_rebuild_skipped", sFloorTransformSkipped},
                    {"total_ms", sTotalMs},
                    {"per_solve_us", sTotalMs * 1000.0 / solves},
                    {"sweep_slide_ms", sSweepMs},
                    {"depen_gather_ms", sDepenGatherMs},
                    {"depen_solve_ms", sDepenSolveMs},
                    {"floor_recovery_ms", sFloorMs},
                    {"emergency_ms", sEmergencyMs},
                    {"window_seconds", 1}},
                __FILE__, __LINE__, __FUNCTION__);
            sSolves = 0;
            sPlayerSolves = 0;
            sDepenClean = 0;
            sStuckSkipped = 0;
            sFloorTransformSkipped = 0;
            sSweepMs = 0.0;
            sDepenGatherMs = 0.0;
            sDepenSolveMs = 0.0;
            sFloorMs = 0.0;
            sEmergencyMs = 0.0;
            sTotalMs = 0.0;
        }
    }

    // ── 6. Stuck position tracking ───────────────────────
    {
        auto t0 = std::chrono::steady_clock::now();
        static int sf = 0;
        static glm::vec3 lastPos(0.0f);
        static float logTimer = 0.0f;
        logTimer += dt;
        float moveLen = glm::length(totalMove);
        float posDelta = glm::length(p.pos - lastPos);
        if (moveLen > 0.01f && posDelta < 0.005f)
        {
            sf++;
            if (sf >= 3 && logTimer >= 0.5f) {
                Capsule dcap = p.getCapsule();
                std::vector<int> dc = gatherGLBTriangles(world, dcap, glm::vec3(0.0f), "Player_Capsule_StuckTrack");
                PHYS_LOG(
                        "[COLLISION STUCK] frames=%d move=%.4f delta=%.4f pos=(%.2f %.2f %.2f) vel=(%.2f %.2f %.2f) candidates=%zu gnd=%d\n",
                        sf, moveLen, posDelta,
                        p.pos.x, p.pos.y, p.pos.z,
                        p.vel.x, p.vel.y, p.vel.z,
                        dc.size(), (int)groundedThisFrame
                    );
                for (int ci = 0; ci < (int)dc.size() && ci < 5; ++ci) {
                    const CollisionTriangle& tri = world.collision().collisionMesh.triangles[dc[ci]];
                    PHYS_LOG(
                        "  tri=%d normal=(%.3f %.3f %.3f)%s%s\n",
                        dc[ci],
                        tri.normal.x, tri.normal.y, tri.normal.z,
                        tri.normal.z >= MAX_WALKABLE_SLOPE_DOT ? " [WALKABLE]" : "",
                        tri.normal.z <= 0.0f ? " [BACKFACE]" : ""
                    );
                }
                logTimer = 0.0f;
            }
        } else {
            sf = 0;
        }
        lastPos = p.pos;
        auto t1 = std::chrono::steady_clock::now();
        diag.stuckTrackMs = std::chrono::duration<float, std::milli>(t1 - t0).count();
    }

    // TODO-DELETE: Phase 7 — legacy capsule/body-sample debug visualization.
    // Depends on collectCapsuleRecoveryContacts / collectPlayerBodyCollisionSamples.
    // Replace with a triangle-contact debug draw from ActorTriangleCollisionResult.
    // ── 7. Debug visualization ───────────────────────────
    {
        auto t0 = std::chrono::steady_clock::now();
        if (DebugConfig::DEBUG_COLLISION_SYSTEM)
        {
            Capsule debugCap = p.getCapsule();
            std::vector<int> debugCandidates = gatherGLBTriangles(world, debugCap, glm::vec3(0.0f), "Player_Capsule_DebugVis");
            std::vector<glm::vec3> debugSamples = collectPlayerBodyCollisionSamples(p);
            std::vector<RecoveryContact> debugContacts = collectGLBRecoveryContacts(
                world, debugCap, debugSamples, debugCandidates, BODY_SAMPLE_RADIUS
            );
            for (const RecoveryContact& c : debugContacts)
                DebugVis::recordContact(c.point, c.normal, c.penetration, c.triangleIndex, c.label);
        }
        auto t1 = std::chrono::steady_clock::now();
        diag.debugVisMs = std::chrono::duration<float, std::milli>(t1 - t0).count();
    }

    trace.finalPos = p.pos;
    gLastCollisionTrace = trace;

    if (arcadeCollision)
    {
        static thread_local auto sLastArcadeCapsuleFinal =
            std::chrono::steady_clock::time_point{};
        const auto now = std::chrono::steady_clock::now();
        if ((trace.sweepHits > 0 || trace.maxRecoveryContacts > 0 ||
             diag.emergencyTriggered) &&
            now - sLastArcadeCapsuleFinal >= std::chrono::seconds(1))
        {
            sLastArcadeCapsuleFinal = now;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Collision, StructuredLevel::Important,
                "collision.arcade_capsule.final", p.username,
                "final Arcade root-capsule result after recovery and floor stages",
                static_cast<uint32_t>(p.movementSimulationTick),
                nlohmann::json{
                    {"world_shape", "root_capsule"},
                    {"actor_world_shape", "capsule"},
                    {"start_position", {trace.startPos.x, trace.startPos.y,
                                          trace.startPos.z}},
                    {"after_sweep_position", {afterSweepPosition.x,
                                                afterSweepPosition.y,
                                                afterSweepPosition.z}},
                    {"final_position", {p.pos.x, p.pos.y, p.pos.z}},
                    {"post_sweep_root_correction",
                     {p.pos.x - afterSweepPosition.x,
                      p.pos.y - afterSweepPosition.y,
                      p.pos.z - afterSweepPosition.z}},
                    {"recovery_contacts", trace.maxRecoveryContacts},
                    {"max_penetration_m", trace.maxPenetration},
                    {"depenetration_iterations", diag.depenIterations},
                    {"emergency_escape", diag.emergencyTriggered},
                    {"sweep_hits", trace.sweepHits},
                    {"slide_contacts", trace.maxSlideContacts},
                    {"velocity", {p.vel.x, p.vel.y, p.vel.z}}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    // Headless NPCs have no body-part triangles, so the requested actor-triangle
    // backend falls back to this capsule owner. Capture the actual sweep inputs
    // and result while an NPC is descending without world grounding; this is
    // the evidence needed to tell a missed floor candidate from a missed sweep.
    // Gate it to the bottom of the map: a 30 m below-probe on every high fall
    // cost 56-96 ms in the gen-1071 run and diagnosed nothing for normal falls.
    const bool nearMapBottom =
        world.collision().collisionMesh.boundsMin.z > -1.0e5f &&
        p.pos.z < world.collision().collisionMesh.boundsMin.z + 15.0f;
    if (isCurrentEntityNpc() && !groundedThisFrame && p.vel.z < -5.0f &&
        nearMapBottom)
    {
        static std::unordered_map<std::string, uint32_t> lastFallSampleTick;
        const uint32_t tick = static_cast<uint32_t>(p.movementSimulationTick);
        uint32_t& lastTick = lastFallSampleTick[p.username];
        if (lastTick == 0 || tick - lastTick >= 30u)
        {
            lastTick = tick;
            const Capsule capsule = p.getCapsule();
            const glm::vec3 feet(capsule.a.x, capsule.a.y,
                                 capsule.a.z - capsule.r);
            // Discriminator for below-map falls: is the world triangle set
            // missing at this spot (unauthored edge) or present but not gathered
            // (broadphase/triangle-cache miss)? Count the same swept box the
            // gather used, the immediate foot column, and the 30 m below it.
            static thread_local std::vector<int> sFallExact;
            static thread_local std::vector<int> sFallColumn;
            static thread_local std::vector<int> sFallBelow;
            sFallExact.clear();
            sFallColumn.clear();
            sFallBelow.clear();
            const AABB fallSwept = makeSweptCapsuleAABB(capsule, trace.inputMove);
            // Match gatherGLBTriangles' extra AABB pads so exact_aabb_count is
            // directly comparable to the trace's candidate_count.
            AABB fallExactBounds = fallSwept;
            fallExactBounds.min.x -= 0.2f;
            fallExactBounds.min.y -= 0.2f;
            fallExactBounds.max.x += 0.2f;
            fallExactBounds.max.y += 0.2f;
            fallExactBounds.min.z -= 0.2f;
            fallExactBounds.max.z += 0.3f;
            appendChunkTrianglesForAABB(
                world, fallExactBounds,
                CollisionConfig::instance().collisionSkin(), sFallExact,
                "npcFallDiagExact");
            AABB fallColumn;
            fallColumn.min = glm::vec3(feet.x - 2.0f, feet.y - 2.0f,
                                       feet.z - 2.0f);
            fallColumn.max = glm::vec3(feet.x + 2.0f, feet.y + 2.0f,
                                       feet.z + 2.0f);
            appendChunkTrianglesForAABB(world, fallColumn, 0.0f, sFallColumn,
                                        "npcFallDiagColumn");
            AABB fallBelow;
            fallBelow.min = glm::vec3(feet.x - 2.0f, feet.y - 2.0f,
                                      feet.z - 30.0f);
            fallBelow.max = glm::vec3(feet.x + 2.0f, feet.y + 2.0f,
                                      feet.z - 0.5f);
            appendChunkTrianglesForAABB(world, fallBelow, 0.0f, sFallBelow,
                                        "npcFallDiagBelow");
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Collision, StructuredLevel::Important,
                "npc.collision.fall-sample", p.username,
                "NPC capsule collision result while descending without a world-floor contact",
                tick,
                {{"actor", p.username},
                 {"start_position", {trace.startPos.x, trace.startPos.y,
                                      trace.startPos.z}},
                 {"requested_move", {trace.inputMove.x, trace.inputMove.y,
                                      trace.inputMove.z}},
                 {"final_position", {trace.finalPos.x, trace.finalPos.y,
                                      trace.finalPos.z}},
                 {"velocity", {p.vel.x, p.vel.y, p.vel.z}},
                 {"grounded_this_tick", groundedThisFrame},
                 {"world_contact", p.ground.hasWorldContact},
                 {"capsule_feet_z", capsule.a.z - capsule.r},
                 {"candidate_count", trace.initialCandidates},
                 {"exact_aabb_count", sFallExact.size()},
                 {"column_count", sFallColumn.size()},
                 {"below_count", sFallBelow.size()},
                 {"column_min", {fallColumn.min.x, fallColumn.min.y,
                                  fallColumn.min.z}},
                 {"column_max", {fallColumn.max.x, fallColumn.max.y,
                                  fallColumn.max.z}},
                 {"mesh_bounds_min_z", world.collision().collisionMesh.boundsMin.z},
                 {"sweep_iterations", trace.sweepIterations},
                 {"sweep_hits", trace.sweepHits},
                 {"recovery_contacts", trace.maxRecoveryContacts},
                 {"max_penetration_m", trace.maxPenetration}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }

    auto tFrameEnd = std::chrono::steady_clock::now();
    diag.totalMs = std::chrono::duration<float, std::milli>(tFrameEnd - tFrameStart).count();

    // ── Per-frame summary ────────────────────────────────
    logFrameSummary(diag);
    logNpcCollisionSubstageSample(p, world, dt, trace, diag);

    // ── Growth tracking ──────────────────────────────────
    // Reuse one scratch buffer; the value-returning overload allocated a vector
    // per actor per tick just to read its size.
    static thread_local std::vector<glm::vec3> sBodySamples;
    collectPlayerBodyCollisionSamples(p, sBodySamples);
    int bodySphereCount = (int)sBodySamples.size();
    trackGrowth(p, trace.maxCandidates, trace.maxRecoveryContacts, bodySphereCount);

    // ── Trend detection: detect if any stage time grows for 20+ consecutive frames ──
    {
        static double prevSweepMs = 0, prevBodyMs = 0, prevDepenMs = 0;
        static int sweepGrowthFrames = 0, bodyGrowthFrames = 0, depenGrowthFrames = 0;

        auto checkTrend = [&](const char* name, double current, double& prev, int& frames) {
            if (current > prev + 0.1) frames++;
            else if (current < prev - 0.1) frames = 0;
            if (frames >= 20)
                Debug::log(Debug::Category::Collision,
                    "[TREND WARNING] %s increasing for %d frames (now=%.2fms, prev=%.2fms)\n",
                    name, frames, current, prev);
            prev = current;
        };

        checkTrend("SweepSlide", diag.sweepSlideMs, prevSweepMs, sweepGrowthFrames);
        checkTrend("BodyWeapon", diag.bodyWeaponMs, prevBodyMs, bodyGrowthFrames);
        checkTrend("Depen", diag.depenGatherMs + diag.depenSolveMs, prevDepenMs, depenGrowthFrames);
    }

    if (DebugConfig::DEBUG_COLLISION_TRACE)
        Debug::logThrottled(Debug::Category::Collision, "collision-trace",
            DebugConfig::PRINT_INTERVAL,
            "[COLLISION TRACE] start=(%.2f %.2f %.2f) final=(%.2f %.2f %.2f) move=(%.3f %.3f %.3f) candidates=%d/%d sweeps=%d hits=%d toiMax=%d slide=%d recovery=%d maxPen=%.4f features(f/e/v)=%d/%d/%d emergency=%d\n",
            trace.startPos.x, trace.startPos.y, trace.startPos.z,
            trace.finalPos.x, trace.finalPos.y, trace.finalPos.z,
            trace.inputMove.x, trace.inputMove.y, trace.inputMove.z,
            trace.initialCandidates, trace.maxCandidates,
            trace.sweepIterations, trace.sweepHits, trace.maxSimultaneousTOI,
            trace.maxSlideContacts, trace.maxRecoveryContacts,
            trace.maxPenetration,
            trace.faceHits, trace.edgeHits, trace.vertexHits,
            (int)trace.emergencyEscaped);
}
