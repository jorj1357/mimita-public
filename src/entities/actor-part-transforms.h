#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

struct AuthoredActor;
struct MapAttachment;
struct MapObjectiveConfig;
struct Player;

// One owner for authored actor GLB part transform math. Preview, editor
// picking and runtime render paths all consume the same saved part records;
// no path keeps a second mesh or transform database.
namespace ActorParts
{
bool actorPartType(const std::string& type);
bool actorPartXmlBool(const nlohmann::json& doc, const char* key, bool fallback);
bool actorPartIsBound(const MapAttachment& attachment);
// R-MAP-EDITOR-AUTHORED-ACTOR-01 primitive-part actor: an ActorPart with
// primitive JSON metadata (shape/size/offset/color) and no GLB source binding.
bool actorPartIsPrimitive(const MapAttachment& attachment);
bool actorHasPrimitiveParts(const std::vector<MapAttachment>& attachments,
                            const std::string& actorId);
std::string primitivePartNodeName(const MapAttachment& attachment);
// Resolves an authored actor from the snapshot displayName/wire name using the
// same id/name/prefix rules as the runtime replica resolver.
const AuthoredActor* findAuthoredActorForWire(const MapObjectiveConfig& map,
                                              const std::string& wireName);
// R-MAP-EDITOR-AUTHORED-ACTOR-01: the enabled authored actor flagged as the
// playable character, if any. The same record drives local and remote player
// primitive-rig binding.
const AuthoredActor* findPlayerCharacterActor(const MapObjectiveConfig& map);

struct PrimitiveRigStats
{
    bool built = false;
    int parts = 0;
    int rejected = 0;
    std::string error;
    std::vector<std::string> names;
    std::vector<std::string> attachmentIds;
};

// True when this Player body carries the synthetic primitive-part skeleton.
bool isPrimitiveRig(const Player& body);
// Rebuilds the shared Player geometry/skeleton/render meshes/collision parts
// from authored primitive ActorPart records. One owner for editor preview,
// server Play Test NPCs and client runtime replicas.
bool buildPrimitiveRig(Player& body, const AuthoredActor& actor,
                       const std::vector<MapAttachment>& attachments,
                       const std::string& signature,
                       PrimitiveRigStats* stats = nullptr);

// Shared primitive rig order/hash for callers without a loaded Player body
// (dedicated-server player claims, server-authoritative hitboxes). Nodes follow
// the exact buildPrimitiveRig order/hash: depth then attachment id, root
// excluded from `nodes`.
struct PrimitiveRigLayout
{
    bool found = false;
    std::string hash;
    std::vector<std::string> nodes;
    std::vector<std::string> attachmentIds;
};
bool primitiveRigLayout(const AuthoredActor& actor,
                        const std::vector<MapAttachment>& attachments,
                        PrimitiveRigLayout& out);
// The enabled playable-character authored actor when it has primitive parts.
const AuthoredActor* findPlayerCharacterPrimitive(const MapObjectiveConfig& map);

// Server-authoritative per-part world boxes for the playable primitive
// character. Uses the authored part definitions plus the latest owned Luau
// pose for `actorId` (rest pose when unclaimed) and the rewound root position
// and yaw. collision=false parts are excluded. Returns true when the map has a
// playable primitive character (out may be empty when every part is
// non-colliding), false when the standard player template should be used.
struct PrimitivePoseBox
{
    glm::vec3 center{0.0f};
    glm::vec3 half{0.0f};
    std::string name;
};
bool buildPlayerCharacterPoseBoxes(std::uint32_t actorId,
                                   const glm::vec3& rootPos,
                                   float rootYawDegrees,
                                   std::uint64_t tick,
                                   std::vector<PrimitivePoseBox>& out);
glm::mat4 actorPartComposeMatrix(const glm::vec3& pos, const glm::vec3& rotDeg,
                        const glm::vec3& scale);
void actorPartDecomposeMatrix(const glm::mat4& m, glm::vec3& pos, glm::vec3& rotDeg,
                     glm::vec3& scale);
glm::mat4 actorNodeRestWorld(const Player& body, int index, int guard = 0);
glm::mat4 actorPartAuthoredMatrix(const MapAttachment& attachment,
                         const nlohmann::json& doc, bool includeScale);
glm::mat4 actorPartRestMatrix(const nlohmann::json& doc, bool includeScale);

struct TransformBackup
{
    int nodeIndex = -1;
    glm::mat4 perfectLocal{1.0f};
    glm::mat4 nodeLocal{1.0f};
};

struct TransformStats
{
    int applied = 0;
    int missing = 0;
    int hidden = 0;
};

// Applies authored part deltas on top of the player's current skeleton.
// includeScale=false is the runtime (position/rotation only) contract;
// includeScale=true is editor preview authoring.
std::vector<TransformBackup> applyTransforms(
    Player& body, const AuthoredActor& actor,
    const std::vector<MapAttachment>& attachments, bool includeScale,
    TransformStats& stats);

void restoreTransforms(Player& body, const std::vector<TransformBackup>& backups);
}
