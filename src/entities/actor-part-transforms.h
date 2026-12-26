#pragma once

#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

struct AuthoredActor;
struct MapAttachment;
struct Player;

// One owner for authored actor GLB part transform math. Preview, editor
// picking and runtime render paths all consume the same saved part records;
// no path keeps a second mesh or transform database.
namespace ActorParts
{
bool actorPartType(const std::string& type);
bool actorPartXmlBool(const nlohmann::json& doc, const char* key, bool fallback);
bool actorPartIsBound(const MapAttachment& attachment);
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
