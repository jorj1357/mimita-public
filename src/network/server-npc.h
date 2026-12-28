#pragma once

#include "physics/collision-primitives.h"
#include "network/net_common.h"
#include "network/actor-lifecycle.h"
#include "network/schema/packet-avatar.h"
#include "network/schema/packet-chat.h"
#include "network/schema/packet-combat.h"
#include "network/schema/packet-common.h"
#include "network/disagreement-rate-limit.h"
#include "network/ice/ice-agent.h"
#include "network/movement-validation-types.h"
#include "physics/movement/movement-types.h"
#include "entities/avatar-rig.h"
#include "entities/actor-body.h"
#include "combat/weapon-physical-contact.h"
#include "combat/attack-timeline.h"
#include "combat/weapon-quick-hit-state.h"
#include "combat/weapon-spyknife-state.h"
#include "vip/vip-appearance.h"
#include "ragdoll/ragdoll-replication.h"

#include <memory>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <deque>
#include <limits>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>

class NpcSystem;
class Npc;
struct World;
struct Player;
struct NavigationAgentProfile;
class RecastNavMeshCandidate;
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>

namespace MimitaNet {

enum class ServerNpcState {
    Chase,
    Strafe,
    Retreat,
    Orbit
};

struct ServerNpcBodyPartSample {
    float cx = 0.0f, cy = 0.0f, cz = 0.0f; // world AABB center
    float hx = 0.0f, hy = 0.0f, hz = 0.0f; // half extents
    uint8_t bodyPart = 0; // WeaponExecution::HitBodyPart (0=torso 1=head 2=leg)
    uint8_t actorPart = 0xFF; // ActorBodyPart (six-part identity)
    uint8_t pad[2] = {};
};

// Standard player body-part template (world-space offset from the body root at
// yaw 0, default pose) captured from the first loaded NPC body. The server uses
// it to reconstruct PLAYER body-part hitboxes at the rewound pose — so player
// hits are validated against real body parts, never an invisible capsule.
struct ServerPlayerBodyPartTemplate {
    std::string name;
    glm::vec3 offset{0.0f};
    glm::vec3 half{0.0f};
    glm::mat4 restTransform{1.0f}; // node transform relative to the model root
    uint8_t bodyPart = 0; // WeaponExecution::HitBodyPart
    uint8_t actorPart = 0xFF; // ActorBodyPart (six-part identity)
    uint8_t pad[2] = {};
};

struct ServerNpcPositionSample {
    glm::vec3 pos{0.0f};
    glm::vec3 vel{0.0f};
    float yaw = 0.0f;
    uint32_t tick = 0;
    // The NPC's rendered body-part AABBs at this tick, matching the client's
    // collideBeam hitboxes so the server re-trace (and hit rewind) validate
    // against exactly what attackers saw — no invisible capsule.
    std::array<ServerNpcBodyPartSample, 16> parts{};
    uint8_t partCount = 0;
    uint8_t pad3[3] = {};
};

struct ServerNpc
{
    uint32_t entityId = 0;
    std::string name;
    std::string avatarName;
    // R-ANIM-EDITOR-CLIP-01: index into the authoritative map npc_presets for
    // this NPC's template binding (255 = none). Replicated so clients resolve
    // the assigned animation clip through the same map config.
    uint8_t npcPresetIndex = 255;
    glm::vec3 pos{0.0f};
    glm::vec3 vel{0.0f};
    glm::vec3 aim{1.0f, 0.0f, 0.0f};  // planar facing (n.currentFacing) replicated so clients orient the NPC muzzle like players
    float yaw = 0.0f;
    float sizeScale = 1.0f;
    // Lifecycle counter mirrored from the simulated Npc body so the snapshot
    // can carry it to clients (they hard-snap the body + reset death state on
    // a change). Starts at 1, bumped once per respawn, never 0.
    uint16_t transformEpoch = 1;
    int health = 100;
    ActorBodyState body;
    int matchTeam = -1;
    bool onGround = false;
    float phase = 0.0f;
    float difficulty = 1.0f;
    float lastAttackTime = 0.0f;
    float strafeDir = 1.0f;
    float stateTimer = 0.0f;
    float orbitAngle = 0.0f;
    ServerNpcState aiState = ServerNpcState::Chase;
    glm::vec3 knockbackImpulse{0.0f};
    // ── Melee NPC action state (Captain Falcon move set) ──────────────
    // Mirrors the ServerPlayer Melee fields so an NPC fighter uses the same
    // move-set actions, percent, and knockback as a player.
    bool meleeActionActive = false;
    std::string meleeActionId;
    // Retained after the action timeline ends so a late client contact claim
    // can still resolve the exact authored action damage/rev profile.
    std::string lastMeleeActionId;
    std::string meleeActionMovementState;
    uint32_t meleeActionStartTick = 0;
    glm::vec3 meleeActionForward{1.0f, 0.0f, 0.0f};
    float meleeActionYaw = 0.0f;
    std::unordered_set<uint32_t> meleeHitTargets;
    float meleePercent = 0.0f;
    uint32_t meleeNextAttackTick = 0;
    // Replicated weapon presentation: which slot the NPC holds and its
    // runtime state (firing / reloading / empty), mirroring player snapshots.
    int16_t equippedSlot = 0;
    std::string equippedWeaponId;
    uint8_t weaponState = 0;
    // Client-side presentation events. The dedicated server never plays
    // audio; these serials tell clients which one-shot movement sounds to
    // present at the NPC's replicated world position.
    uint16_t dashSerial = 0;
    uint16_t groundJumpSerial = 0;
    uint16_t airJumpSerial = 0;
    uint16_t downDashSerial = 0;
    uint16_t freezeSerial = 0;
    // Per-tick broadcast position history for hit-rewind validation. The
    // client fires at the NPC pose it actually saw (the newest snapshot),
    // so the server validates the trace against the matching historical pose
    // instead of the NPC's current position. Mirrors ServerPlayer::posHistory.
    std::deque<ServerNpcPositionSample> posHistory;
    // Last authoritative weapon capsule sampled by the physical-contact pass.
    // Scenario v2 capture reads this so playback can compare the exact contact
    // shape the server used without re-deriving it.
    WeaponExecution::PhysicalContactShape lastPhysicalWeaponShape;
    bool hasLastPhysicalWeaponShape = false;
    // Scenario replay proxy state mirrored from the real Npc so the normal
    // contact pass can consume the recorded authoritative pose/shape.
    bool replayControlled = false;
    uint32_t replayTrackId = 0;
    bool hasReplayWeaponShape = false;
    glm::vec3 replayBladePreviousA{0.0f};
    glm::vec3 replayBladePreviousB{0.0f};
    glm::vec3 replayBladeCurrentA{0.0f};
    glm::vec3 replayBladeCurrentB{0.0f};
    float replayBladeRadius = 0.0f;
    // Current-tick body-part AABBs computed during rebuild so pushNpcPositionHistory
    // can snapshot them into the history for hit rewind.
    std::array<ServerNpcBodyPartSample, 16> bodyParts{};
    uint8_t bodyPartCount = 0;
    // 10 seconds of broadcast history at 60 Hz so hit rewind always has the
    // exact pose the shooter rendered, even across long lag/blackout windows.
    static constexpr size_t MAX_POS_HISTORY = 600;
    // ── Procedural world membership ─────────────────────────────────
    // 0 = ordinary NPC (sandbox/gamemode). >= 1 = encounter NPC owned by the
    // procedural world's room with this number. Procedural encounters never
    // respawn and are removed together by procedural_world_stop.
    uint32_t proceduralRoomNumber = 0;
    // Authored map-entity owner for monster-zone NPCs; empty for ordinary NPCs.
    std::string spawnZoneId;
};

} // namespace MimitaNet
