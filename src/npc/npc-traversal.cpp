// 09 10 2026
/* purpose
* Implements the capability-aware traversal layer.
* Selects walk/jump/drop/dash/dash-jump from the navigator's waypoint info and
* the actor's MovementConfig, keeps a traversal stable across ticks, and emits
* the matching input intent. Failures request a navigator replan and avoid
* repeatedly retrying the same impossible action.
* Does NOT own pathfinding, combat decisions, or physics.
*/

#include "combat/player-weapon-runtime.h"
#include "combat/weapon-definition.h"
#include "npc/npc-traversal.h"

#include <algorithm>
#include <cmath>

#include "npc/npc.h"
#include "npc/npc-internal.h"
#include "config/movement-config.h"
#include "combat/weapon-registry.h"
#include "debug/debug-log.h"
#include "hot-reload/module-host.h"

bool npcFindRocketJumpWeapon(const Npc& npc, std::string& outWeaponId)
{
    outWeaponId.clear();
    for (const auto& kv : npc.body.weaponRuntimeState().runtimes)
    {
        const WeaponDefinition* def = WeaponRegistry::instance().get(kv.first);
        if (!def) continue;
        if (def->behaviorType != WeaponBehaviorType::RocketLauncher &&
            def->behaviorType != WeaponBehaviorType::Projectile)
            continue;
        if (kv.second.currentAmmo > 0 || kv.second.reserveAmmo > 0)
        {
            outWeaponId = kv.first;
            return true;
        }
    }
    return false;
}

namespace {

// A rocket jump needs a rocket-family weapon in the loadout with ammo (it is
// equipped for the launch), enough health for the normal self-damage, and an
// off-cooldown self-launch. The numbers come from the resolved profile.
bool npcCanRocketJump(const Npc& npc)
{
    const auto& tuning = npc.behavior.techniques.rocketJump;
    if (!tuning.enabled) return false;
    if (npc.rocketJumpCooldown > 0.0f) return false;
    if (static_cast<float>(npc.body.currentHp) < tuning.minHealth) return false;
    std::string weaponId;
    return npcFindRocketJumpWeapon(npc, weaponId);
}

} // anonymous namespace

const char* traversalTypeName(TraversalType type)
{
    switch (type) {
        case TraversalType::Walk:     return "walk";
        case TraversalType::Jump:     return "jump";
        case TraversalType::Drop:     return "drop";
        case TraversalType::Dash:     return "dash";
        case TraversalType::DashJump: return "dash_jump";
        case TraversalType::RocketJump: return "rocket_jump";
        case TraversalType::Ladder:   return "ladder";
    }
    return "walk";
}

void NpcTraversalExecutor::reset()
{
    mActive = false;
    mType = TraversalType::Walk;
    mLastType = TraversalType::Walk;
    mTarget = glm::vec3(0.0f);
    mTicks = 0;
    mJumpIssued = false;
    mDashIssued = false;
    mLastDist = 1e18f;
    mNoProgressTicks = 0;
    mFailCooldown = 0.0f;
    mDashBanTimer = 0.0f;
}

TraversalType NpcTraversalExecutor::select(Npc& npc, const NpcNavResult& nav,
                                           const MovementConfig& cfg, bool& feasible) const
{
    feasible = true;
    const auto& tuning = npc.behavior.techniques;
    const float singleJump = npcMaxJumpHeight(cfg);
    const bool dashReady = cfg.dashEnabled && npc.body.dash.dashAvailable &&
                           mDashBanTimer <= 0.0f;
    const bool optionalDashReady = dashReady && npc.dashCooldown <= 0.0f &&
                                   npc.optionalDashCooldown <= 0.0f;
    const float dz = nav.heightDelta;
    const float dist = nav.distance;

    if (nav.capability == NavCapability::Ladder)
        return TraversalType::Ladder;
    if (nav.hasGap) {
        if (!dashReady) { feasible = false; return TraversalType::Walk; }
        return dz > tuning.traversal.stepUpM
            ? TraversalType::DashJump : TraversalType::Dash;
    }
    // A walkable slope is walked in either direction; only steeper/larger
    // height changes become jump/drop traversals.
    const float slope = nav.distance > 0.01f ? dz / nav.distance : 0.0f;
    if (std::fabs(dz) < tuning.traversal.dropThresholdM &&
        std::fabs(slope) <= tuning.traversal.walkableSlope) {
        // Long open run: profile chance controls optional dash use. Dashes
        // needed for gaps or large steps above remain traversal requirements.
        const float dashChance = std::clamp(
            tuning.dash.optionalChance, 0.0f, 1.0f);
        if (optionalDashReady && dist > tuning.traversal.dashMinDistanceM) {
            const std::uint32_t tick = static_cast<std::uint32_t>(
                npc.sensors.time * 60.0f);
            const bool useDash = ModuleHost::instance().npcBehaviorLoaded()
                ? ModuleHost::instance().npcBehaviorDashChoice(
                      npc.id, tick, dashChance)
                : random01(npc.rngState) < dashChance;
            if (useDash) {
                npc.optionalDashCooldown =
                    tuning.dash.optionalCooldownSeconds;
                return TraversalType::Dash;
            }
        }
        return TraversalType::Walk;
    }
    if (dz > 0.0f) {
        if (dz <= singleJump) return TraversalType::Jump;
        if (dashReady && dz <= singleJump + tuning.traversal.dashJumpExtraRiseM)
            return TraversalType::DashJump;  // horizontal assist
        // Above jump+dash reach: only a rocket jump can gain the height.
        if (npcCanRocketJump(npc)) return TraversalType::RocketJump;
        feasible = false;
        return TraversalType::Walk;
    }
    return TraversalType::Drop;
}

void NpcTraversalExecutor::begin(const Npc& npc, TraversalType type,
                                 const glm::vec3& target)
{
    mActive = true;
    mType = type;
    mTarget = target;
    mTicks = 0;
    mJumpIssued = false;
    mDashIssued = false;
    mLastDist = 1e18f;
    mNoProgressTicks = 0;
    // Log traversal starts for interesting changes only (non-walk, or a change
    // of traversal type), so consecutive walk waypoints do not flood the log.
    if (type != TraversalType::Walk || type != mLastType) {
        Debug::log(Debug::Category::NpcMovement,
            "[NPC TRAVERSAL] actor=%u type=%s target=(%.1f,%.1f,%.1f)\n",
            npc.id, traversalTypeName(mType), target.x, target.y, target.z);
    }
    mLastType = type;
}

void NpcTraversalExecutor::finish(const Npc& npc, bool completed)
{
    if (mActive && completed && mType != TraversalType::Walk) {
        Debug::log(Debug::Category::NpcMovement,
            "[NPC TRAVERSAL] actor=%u complete type=%s\n",
            npc.id, traversalTypeName(mType));
    }
    mActive = false;
    mJumpIssued = false;
    mDashIssued = false;
}

void NpcTraversalExecutor::fail(Npc& npc, const char* reason)
{
    Debug::log(Debug::Category::NpcMovement,
        "[NPC TRAVERSAL] actor=%u fail type=%s reason=%s\n",
        npc.id, traversalTypeName(mType), reason);
    if (mType == TraversalType::Dash || mType == TraversalType::DashJump)
        mDashBanTimer = npc.behavior.techniques.traversal.dashBanSeconds;
    npc.navigator.requestRepath();
    mFailCooldown = npc.behavior.techniques.traversal.failCooldownSeconds;
    mActive = false;
}

NpcTraversalStep NpcTraversalExecutor::update(Npc& npc, const NpcNavResult& nav,
                                              const MovementConfig* movement, float dt)
{
    NpcTraversalStep step;
    if (mFailCooldown > 0.0f) mFailCooldown -= dt;
    if (mDashBanTimer > 0.0f) mDashBanTimer -= dt;

    if (!nav.valid) {
        if (mActive) finish(npc, true);
        return step;
    }

    const MovementConfig& cfg = movement ? *movement
                                         : MovementJsonConfig::instance().config();
    const auto& tuning = npc.behavior.techniques.traversal;
    const auto& downTuning = npc.behavior.techniques.downDash;
    const glm::vec3 target = nav.hasPath ? nav.waypoint : nav.destination;
    const float dx = target.x - npc.body.pos.x;
    const float dy = target.y - npc.body.pos.y;
    const float planar = std::sqrt(dx * dx + dy * dy);
    const float vertical = std::fabs(target.z - npc.body.pos.z);

    // A material waypoint change ends the current traversal (it completed the
    // previous segment); the next tick selects for the new target.
    if (mActive && glm::length(target - mTarget) > tuning.retargetDistanceM)
        finish(npc, true);

    // Direct destination arrival (no multi-node path left).
    if (!nav.hasPath && planar <= tuning.arriveXzM &&
        vertical <= tuning.arriveZM) {
        if (mActive) finish(npc, true);
        return step;
    }

    if (!mActive && mFailCooldown <= 0.0f) {
        bool feasible = true;
        const TraversalType type = select(npc, nav, cfg, feasible);
        if (!feasible) {
            mType = nav.hasGap ? TraversalType::Dash
                 : (nav.heightDelta > tuning.stepUpM ? TraversalType::Jump
                                                     : TraversalType::Walk);
            fail(npc, nav.hasGap ? "no_dash" : "no_jump");
            return step;
        }
        begin(npc, type, target);
    }

    if (!mActive) {
        // Cooling down: walk toward the target without special actions.
        if (planar > 0.001f)
            step.direction = glm::vec3(dx / planar, dy / planar, 0.0f);
        return step;
    }

    step.active = true;
    step.type = mType;
    if (planar > 0.001f)
        step.direction = glm::vec3(dx / planar, dy / planar, 0.0f);
    ++mTicks;

    switch (mType) {
        case TraversalType::Walk:
            break;
        case TraversalType::Jump:
            if (!mJumpIssued && npc.sensors.touchFloor &&
                planar <= tuning.jumpTakeoffDistanceM) {
                step.jump = true;
                mJumpIssued = true;
            }
            break;
        case TraversalType::Drop:
            if (cfg.downDashEnabled && downTuning.enabled &&
                !mDashIssued && !npc.sensors.touchFloor) {
                step.downDash = true;
                mDashIssued = true;
            } else if (downTuning.slopeChain && mDashIssued &&
                       npc.sensors.touchFloor && npc.body.dash.dashAvailable) {
                // Down-dash chain: convert the landing into a forward dash
                // while the shared dash ability is still available.
                step.dash = true;
            }
            break;
        case TraversalType::Dash:
            if (!mDashIssued && npc.body.dash.dashAvailable) {
                step.dash = true;
                mDashIssued = true;
            }
            break;
        case TraversalType::DashJump:
            if (!mDashIssued && npc.body.dash.dashAvailable) {
                step.dash = true;
                mDashIssued = true;
            }
            if (!mJumpIssued && npc.sensors.touchFloor &&
                planar <= tuning.jumpTakeoffDistanceM) {
                step.jump = true;
                mJumpIssued = true;
            }
            break;
        case TraversalType::RocketJump: {
            // One self-launch per traversal while grounded. The fire path owns
            // the projectile, explosion, self-damage, and knockback; this only
            // requests the intent for this tick. A spawn wave enters this
            // traversal on the same tick, so spread the launch per actor by a
            // deterministic tick offset (still within ~0.35 s) instead of
            // firing the whole roster at once. Waiting here, rather than in the
            // input owner, keeps the one-shot per traversal.
            if (!mJumpIssued && npc.sensors.touchFloor) {
                const uint32_t gateTick =
                    static_cast<uint32_t>(npc.sensors.time * 60.0f);
                if ((gateTick + npc.id * 13u) % 21u == 0u) {
                    step.rocketJump = true;
                    mJumpIssued = true;
                }
            }
            break;
        }
        case TraversalType::Ladder:
            // Shared movement kernel owns attach/climb/detach. Steering keeps
            // pushing toward the ladder waypoint; no jump/dash is needed.
            break;
    }

    // Fail when the actor stops making progress (do not retry forever).
    // A ladder climb makes progress vertically while planar distance stays
    // fixed on the ladder face, so use the remaining vertical distance there.
    const float progressMetric = (mType == TraversalType::Ladder)
        ? std::fabs(target.z - npc.body.pos.z) : planar;
    if (progressMetric < mLastDist - tuning.progressEpsilonM) {
        mLastDist = progressMetric;
        mNoProgressTicks = 0;
    } else {
        ++mNoProgressTicks;
    }
    if (mNoProgressTicks > tuning.stuckTicks || mTicks > tuning.timeoutTicks) {
        fail(npc, mNoProgressTicks > tuning.stuckTicks ? "blocked" : "timeout");
        step.active = false;
        return step;
    }
    return step;
}
