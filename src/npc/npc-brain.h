// 2026-12-06
/* purpose
* Defines the shared actor decision boundary owned by the NPC brain.
*
* An actor controller (NPC, AI-driven player, remote replica, replay) supplies
* a read-only ActorView, a Perception snapshot, the group Objective, and a
* WorldQuery. NpcBrain::decide returns an ActorIntent; the shared execution
* path (physics, weapons, collision, network validation) is unchanged and no
* decision source writes authoritative state directly.
*
* NpcBrainState is the persistent per-actor decision state. An Npc owns one by
* inheritance; a player controller owns one when it selects controller=npc_brain.
*
* The tactical pipeline is being moved behind this boundary in slices. Today
* decide owns the intent/facing boundary and the persistent facing state; the
* remaining nav/utility pipeline still feeds its wish through NpcBrainState.
* See docs/specs/npc-behavior/npc-brain.md for the contract and known gaps.
*/
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "actor/actor-intent.h"

// Read-only actor state the brain may observe. Values are copied from the
// execution body; the brain never holds a writable reference to it.
struct ActorView {
    std::uint32_t id = 0;
    int team = 0;
    glm::vec3 pos{0.0f};
    glm::vec3 vel{0.0f};
    glm::vec3 facing{1.0f, 0.0f, 0.0f};
    int hp = 0;
    int maxHp = 0;
    bool dead = false;
    bool grounded = false;
    std::string weaponId;
};

// One perceived actor. `visible` is the current line-of-sight observation;
// target memory keeps the last known position when visible is false.
struct PerceivedActor {
    std::uint32_t id = 0;
    int team = 0;
    glm::vec3 pos{0.0f};
    glm::vec3 vel{0.0f};
    bool dead = false;
    bool visible = false;
    float lastSeenAge = 0.0f;
};

struct Perception {
    bool hasTarget = false;
    bool hasVisibleTarget = false;
    bool hasRememberedTarget = false;
    std::uint32_t targetActorId = 0;
    glm::vec3 targetPos{0.0f};
    glm::vec3 targetVel{0.0f};
    float targetDistance = 0.0f;
    bool losBlocked = false;
    float time = 0.0f;
    // Nearby actors the brain may consider (squad, cover, threat). Immutable
    // snapshot for the tick; the vector is owned by the caller.
    const PerceivedActor* actors = nullptr;
    std::size_t actorCount = 0;
};

// The group objective. For payload this is the cart; other modes fill their
// own group objective. `valid == false` means "no objective known".
struct Objective {
    bool valid = false;
    std::uint32_t kind = 0;
    glm::vec3 position{0.0f};
    bool atObjective = false;
    bool canPlant = false;
    bool canDefuse = false;
    bool onDefense = false;
    float timeRemaining = 0.0f;
    int enemyCount = 0;
    int teamAlive = 0;
};

// World queries the brain may use. Implementations are supplied by the actor
// owner (server world, client world, or a test double). Defaults are safe
// no-op answers so a controller can implement only the queries it needs.
struct WorldQuery {
    virtual ~WorldQuery() = default;
    virtual bool lineOfSight(const glm::vec3& from, const glm::vec3& to) const {
        (void)from; (void)to; return true;
    }
    virtual float groundHeight(const glm::vec3& at, float maxDrop) const {
        (void)at; (void)maxDrop; return 0.0f;
    }
    virtual bool planPath(const glm::vec3& from, const glm::vec3& to,
                          std::vector<glm::vec3>& out) const {
        (void)from; (void)to; (void)out; return false;
    }
    virtual bool obstacleInDirection(const glm::vec3& pos,
                                     const glm::vec3& dir,
                                     float distance) const {
        (void)pos; (void)dir; (void)distance; return false;
    }
};

// Persistent per-actor decision state. Owned by the controller, never by the
// execution body. `wish*` is the current tactical output; decide owns turning
// it (and the persistent facing) into an ActorIntent.
struct NpcBrainState {
    // Smoothed facing and its aim-at-target / face-movement mode.
    glm::vec3 currentFacing{1.0f, 0.0f, 0.0f};
    bool facingTargetMode = true;
    float facingModeTimer = 0.0f;
    // Actor RNG. Kept here so a copied controller is deterministic.
    unsigned int rngState = 1;

    // Tactical wish for this tick, produced by the policy phase.
    glm::vec3 wishMoveDir{0.0f};
    bool wishJump = false;
    bool wishDash = false;
    bool wishAttack = false;
    bool wishDownDash = false;

    // Turn-rate inputs. Zero baseTurnSpeed falls back to live difficulty
    // config; a positive behavior turn speed overrides both.
    float baseTurnSpeedDegPerSec = 0.0f;
    float behaviorTurnSpeedDegPerSec = 0.0f;
};

namespace NpcBrain {

// Single decision boundary. Turns the actor view, perception, objective, and
// the state's tactical wish into the intent the shared execution path runs.
ActorIntent decide(NpcBrainState& state, const ActorView& self,
                   const Perception& perception, const Objective& objective,
                   WorldQuery& world, float dt);

} // namespace NpcBrain
