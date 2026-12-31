// 2026-12-26
// Full Luau ownership of one actor's final skeleton pose (R-ANIM-LUA-03).
// Luau submits authored rig-node poses; the existing Player animation owner
// validates and applies them once, with no legacy contribution.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <glm/glm.hpp>

struct Player;
struct RagdollReplicationPose;

namespace LuauAnim {

struct PartPose
{
    std::string name;
    int nodeIndex = -1;
    bool hasRotation = false;
    bool hasTranslation = false;
    bool hasScale = false;
    glm::vec3 rotation{0.0f};     // Euler XYZ degrees, local delta from rest
    glm::vec3 translation{0.0f};  // metres, local delta from rest
    glm::vec3 scale{1.0f};
    std::string space = "local";
};

struct ClaimOutcome
{
    bool accepted = false;
    bool activated = false;
    std::uint64_t revision = 0;
    std::string rigHash;
    std::string reason;
};

struct SubmitOutcome
{
    bool accepted = false;
    bool sampleDue = false;
    std::uint64_t revision = 0;
    std::uint64_t poseRevision = 0;
    std::string intentId;
    std::string rigHash;
    std::string reason;
};

struct RigInfo
{
    bool accepted = false;
    std::string rigHash;
    std::vector<std::string> nodes;
    std::string reason;
};

// Return the stable rig hash and skeleton node names for a live actor so Luau
// can select only nodes the current avatar actually provides.
RigInfo describeRig(const Player* player);

// Claim an actor for full Luau ownership. Re-claiming with the same script and
// source hash keeps the active revision; a new hash activates a new revision
// and starts in the supplied neutral pose.
ClaimOutcome claimActor(std::uint32_t actorId,
                        const std::string& actorKind,
                        const std::string& actorName,
                        Player* player,
                        const std::string& scriptId,
                        const std::string& sourceHash,
                        std::uint64_t tick,
                        const std::vector<PartPose>& neutral);

// Submit one complete local-space pose intent for this fixed tick. Validation
// is atomic: an invalid part or value leaves the previous pose active.
SubmitOutcome submitPose(std::uint32_t actorId,
                         const std::string& scriptId,
                         const std::string& sourceHash,
                         std::uint64_t tick,
                         std::vector<PartPose> parts,
                         double evalMs);

// A replaced or removed script stops owning its claims. Claims stay in neutral
// hold until another script claims them or the actor is released.
void closeScript(const std::string& scriptId);

// Called by Player::updateProceduralAnimation before any legacy animation
// branch. Returns true when Luau owns this actor and has written the skeleton.
bool applyOwnedPose(Player& player);

// Applies the accepted Luau pose for actorId directly to a caller-owned Player
// skeleton (server NPC primitive rigs, which do not run client presentation
// updateProceduralAnimation). Returns false when actorId is not claimed.
bool applyOwnedPoseForActor(std::uint32_t actorId, Player& player,
                            std::uint64_t tickOverride = 0);

// Called by the renderer after it consumed the current skeleton pose. Emits a
// bounded first-render event per (revision, has-pose) transition.
void noteRendered(const Player& player, std::uint64_t frameId);

// Build the six canonical limb world transforms for a currently owned actor so
// the server can replicate the authoritative Luau pose to remote clients.
bool replicatedPose(std::uint32_t actorId, RagdollReplicationPose& out);

// Apply a server-authored local limb rotation pose to a client presentation
// Player. Used for remote actors and the local player when server owns limbs.
bool applyReplicatedLocalPose(Player& player, const RagdollReplicationPose& pose);

} // namespace LuauAnim
