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
struct LuauRigPose;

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
    std::uint32_t ownedMask = 0;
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

// Claim an actor for Luau ownership. An empty ownedNodes list claims the full
// skeleton (R-ANIM-LUA-03); a non-empty list claims only those rig nodes and
// legacy animation remains responsible for every unowned node/channel.
// Re-claiming with the same script/source hash keeps the active revision.
// A replacement script retains the last valid final pose until its own valid
// pose arrives, so reload never flashes neutral/rest.
ClaimOutcome claimActor(std::uint32_t actorId,
                        const std::string& actorKind,
                        const std::string& actorName,
                        Player* player,
                        const std::string& scriptId,
                        const std::string& sourceHash,
                        std::uint64_t tick,
                        const std::vector<PartPose>& neutral,
                        const std::vector<std::string>& ownedNodes = {});

// Submit one local-space pose intent for this fixed tick. Validation is atomic:
// an invalid part or value leaves the previous pose active. blendTicks > 0
// asks the existing interpolation primitive to transition from the last final
// pose over that many fixed ticks.
SubmitOutcome submitPose(std::uint32_t actorId,
                         const std::string& scriptId,
                         const std::string& sourceHash,
                         std::uint64_t tick,
                         std::vector<PartPose> parts,
                         double evalMs,
                         int blendTicks = 0);

// A replaced or removed script stops owning its claims but retains the last
// valid pose until a replacement submits or ownership is explicitly released.
void closeScript(const std::string& scriptId);

// Called by Player::updateProceduralAnimation before any legacy animation
// branch. Returns true when Luau owns the full pose and has written the
// skeleton; false for partial/no ownership so legacy can supply unowned parts.
bool applyOwnedPose(Player& player);

// Apply only the owned nodes/channels after the legacy composer has produced
// the unowned base pose. No-op for full ownership (already returned above).
void applyOwnedPoseOverlay(Player& player);

// True when Luau owns the complete skeleton and root presentation for this
// actor (authoritative server claim or replicated client ownership).
bool ownsFullPose(const Player& player);
bool ownsRootPresentation(const Player& player);

// Record replicated ownership for the client's local player actor id before
// the render Player object exists, so its first legacy update is already gated.
void noteReplicatedLocalOwnership(bool active, std::uint32_t ownedMask,
                                  std::uint32_t count);

// Associate a server-side actor body with its authoritative actor id before the
// shared animation update, so a Luau claim gates legacy on that body too.
void bindActor(Player& player, std::uint32_t actorId);

// Applies the accepted Luau pose for actorId directly to a caller-owned Player
// skeleton (server NPC primitive rigs, which do not run client presentation
// updateProceduralAnimation). Returns false when actorId is not claimed.
bool applyOwnedPoseForActor(std::uint32_t actorId, Player& player,
                            std::uint64_t tickOverride = 0);

// Called by the renderer after it consumed the current skeleton pose. Emits a
// bounded first-render event per (revision, has-pose) transition.
void noteRendered(const Player& player, std::uint64_t frameId);

// Build the locally authored channels for a currently owned actor so the server
// can replicate the authoritative Luau pose to remote clients. tick is the
// actual server tick for R-ENTITY-POSE-08 interpolation.
bool replicatedPose(std::uint32_t actorId, RagdollReplicationPose& out,
                    std::uint64_t tick = 0);

// Apply a server-authored local limb rotation pose to a client presentation
// Player. Used for remote actors and the local player when server owns limbs.
bool applyReplicatedLocalPose(Player& player, const RagdollReplicationPose& pose);

// Full-rig Luau pose (up to kMaxLuauRigParts local channels) for replication
// and client presentation beyond the legacy six-limb packet slots.
bool replicatedRigPose(std::uint32_t actorId, LuauRigPose& out,
                       std::uint64_t tick = 0);
bool applyReplicatedRigPose(Player& player, const LuauRigPose& pose);

} // namespace LuauAnim
