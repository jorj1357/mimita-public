// R-MAP-EDITOR-AUTHORED-ACTOR-01: shared authored actor GLB part transform
// application for editor preview and runtime rendering.
#include "entities/player-geometry.h"
#include "entities/actor-part-transforms.h"

#include <algorithm>
#include <cmath>
#include <unordered_set>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include "entities/player.h"
#include "gamemode/map-config.h"

namespace ActorParts
{
bool actorPartType(const std::string& type)
{
    return type == "ActorPart" || type == "ActorLimb";
}

bool actorPartXmlBool(const nlohmann::json& doc, const char* key, bool fallback)
{
    if (!doc.is_object() || !doc.contains(key)) return fallback;
    if (doc[key].is_boolean()) return doc[key].get<bool>();
    if (doc[key].is_number_integer()) return doc[key].get<int>() != 0;
    return fallback;
}

bool actorPartIsBound(const MapAttachment& attachment)
{
    if (!actorPartType(attachment.type)) return false;
    nlohmann::json doc = attachment.value.empty()
        ? nlohmann::json::object()
        : nlohmann::json::parse(attachment.value, nullptr, false);
    return !doc.is_discarded() && doc.is_object() &&
        doc.contains("source_node_index") &&
        doc["source_node_index"].is_number_integer() &&
        doc.contains("rest_position") && doc["rest_position"].is_array();
}

glm::mat4 actorPartComposeMatrix(const glm::vec3& pos, const glm::vec3& rotDeg,
                        const glm::vec3& scale)
{
    glm::mat4 m = glm::translate(glm::mat4(1.0f), pos);
    m = glm::rotate(m, glm::radians(rotDeg.x), glm::vec3(1, 0, 0));
    m = glm::rotate(m, glm::radians(rotDeg.y), glm::vec3(0, 1, 0));
    m = glm::rotate(m, glm::radians(rotDeg.z), glm::vec3(0, 0, 1));
    return glm::scale(m, scale);
}

void actorPartDecomposeMatrix(const glm::mat4& m, glm::vec3& pos, glm::vec3& rotDeg,
                     glm::vec3& scale)
{
    pos = glm::vec3(m[3]);
    scale = glm::vec3(glm::length(glm::vec3(m[0])),
                      glm::length(glm::vec3(m[1])),
                      glm::length(glm::vec3(m[2])));
    glm::mat3 basis(
        glm::vec3(m[0]) / std::max(scale.x, 1e-6f),
        glm::vec3(m[1]) / std::max(scale.y, 1e-6f),
        glm::vec3(m[2]) / std::max(scale.z, 1e-6f));
    const glm::quat q = glm::normalize(glm::quat_cast(basis));
    rotDeg = glm::degrees(glm::eulerAngles(q));
}

glm::mat4 actorNodeRestWorld(const Player& body, int index, int guard)
{
    if (index < 0 || index >= static_cast<int>(body.geometry().nodes.size()) || guard > 128)
        return glm::mat4(1.0f);
    const glm::mat4 local = index < static_cast<int>(body.geometry().restLocalTransforms.size())
        ? body.geometry().restLocalTransforms[index]
        : body.geometry().nodes[index].localTransform;
    const int parent = body.geometry().nodes[index].parent;
    if (parent < 0 || parent >= static_cast<int>(body.geometry().nodes.size()))
        return local;
    return actorNodeRestWorld(body, parent, guard + 1) * local;
}

glm::mat4 actorPartAuthoredMatrix(const MapAttachment& attachment,
                         const nlohmann::json& doc, bool includeScale)
{
    const bool bound = doc.is_object() && doc.contains("pivot_local") &&
        doc["pivot_local"].is_array() && doc["pivot_local"].size() >= 3;
    if (!bound)
        return actorPartComposeMatrix(attachment.localPosition, attachment.localRotation,
                             attachment.localScale);
    const glm::vec3 center(doc["pivot_local"][0].get<float>(),
                           doc["pivot_local"][1].get<float>(),
                           doc["pivot_local"][2].get<float>());
    const glm::mat4 auth = actorPartComposeMatrix(
        attachment.localPosition, attachment.localRotation,
        includeScale ? attachment.localScale : glm::vec3(1.0f));
    return auth * glm::translate(glm::mat4(1.0f), -center);
}

glm::mat4 actorPartRestMatrix(const nlohmann::json& doc, bool includeScale)
{
    if (!doc.is_object()) return glm::mat4(1.0f);
    auto readVec = [&](const char* key, glm::vec3 fallback) {
        if (!doc.contains(key) || !doc[key].is_array() || doc[key].size() < 3)
            return fallback;
        return glm::vec3(doc[key][0].get<float>(), doc[key][1].get<float>(),
                         doc[key][2].get<float>());
    };
    const glm::vec3 pos = readVec("rest_position", glm::vec3(0.0f));
    const glm::vec3 rot = readVec("rest_rotation", glm::vec3(0.0f));
    const glm::vec3 scale = includeScale
        ? readVec("rest_scale", glm::vec3(1.0f)) : glm::vec3(1.0f);
    const glm::vec3 center = readVec("pivot_local", glm::vec3(0.0f));
    return actorPartComposeMatrix(pos, rot, scale) *
        glm::translate(glm::mat4(1.0f), -center);
}

static bool descendsFromActor(const std::vector<MapAttachment>& attachments,
                              const MapAttachment& start,
                              const std::string& actorId)
{
    std::string parentKind = start.parentKind;
    std::string parentId = start.parentId;
    int guard = 0;
    while (parentKind == "attachment" && guard++ < 64) {
        if (parentKind == "authored_actor" || parentId.empty()) break;
        const MapAttachment* parent = nullptr;
        for (const MapAttachment& candidate : attachments)
            if (candidate.id == parentId) { parent = &candidate; break; }
        if (!parent) return false;
        parentKind = parent->parentKind;
        parentId = parent->parentId;
    }
    return parentKind == "authored_actor" && parentId == actorId;
}

std::vector<TransformBackup> applyTransforms(
    Player& body, const AuthoredActor& actor,
    const std::vector<MapAttachment>& attachments, bool includeScale,
    TransformStats& stats)
{
    std::vector<TransformBackup> backups;
    stats = TransformStats{};
    std::vector<const MapAttachment*> parts;
    for (const MapAttachment& attachment : attachments)
        if (actorPartType(attachment.type) &&
            descendsFromActor(attachments, attachment, actor.id))
            parts.push_back(&attachment);
    if (parts.empty()) return backups;
    body.updateModelWorldTransforms();
    const int nodeCount = static_cast<int>(body.geometry().perfectPoseSkeleton.nodes.size());
    std::unordered_set<int> modifiedNodes;
    auto backupNode = [&](int nodeIndex) {
        if (nodeIndex < 0 || nodeIndex >= nodeCount) return;
        if (!modifiedNodes.insert(nodeIndex).second) return;
        TransformBackup backup;
        backup.nodeIndex = nodeIndex;
        backup.perfectLocal = body.geometry().perfectPoseSkeleton.nodes[nodeIndex].localTransform;
        backup.nodeLocal = nodeIndex < static_cast<int>(body.geometry().nodes.size())
            ? body.geometry().nodes[nodeIndex].localTransform : backup.perfectLocal;
        backups.push_back(backup);
    };
    for (const MapAttachment* attachment : parts) {
        nlohmann::json doc = attachment->value.empty()
            ? nlohmann::json::object()
            : nlohmann::json::parse(attachment->value, nullptr, false);
        if (doc.is_discarded() || !doc.is_object()) doc = nlohmann::json::object();
        const bool visible = actorPartXmlBool(doc, "visible", true);
        if (actorPartIsBound(*attachment)) {
            const int nodeIndex = doc.value("source_node_index", -1);
            const std::string expectedNode = doc.value("source_node", std::string());
            if (nodeIndex < 0 || nodeIndex >= nodeCount) { ++stats.missing; continue; }
            if (!expectedNode.empty() && body.geometry().nodes.size() > static_cast<size_t>(nodeIndex) &&
                body.geometry().nodes[nodeIndex].name != expectedNode) {
                ++stats.missing;
                continue;
            }
            const std::string sourceModel = doc.value("source_model", std::string());
            if (!sourceModel.empty() && !body.renderModelKey().empty() &&
                sourceModel != body.renderModelKey()) {
                ++stats.missing;
                continue;
            }
            const glm::mat4 auth = actorPartAuthoredMatrix(*attachment, doc, includeScale);
            const glm::mat4 rest = actorPartRestMatrix(doc, includeScale);
            glm::mat4 deltaParent = auth * glm::inverse(rest);
            if (!visible && includeScale) {
                deltaParent = deltaParent * glm::scale(glm::mat4(1.0f),
                                                       glm::vec3(0.0001f));
                ++stats.hidden;
            }
            const int parentPartNode = doc.value("source_parent_node", -1);
            const glm::mat4 parentPartWorld = parentPartNode >= 0
                ? actorNodeRestWorld(body, parentPartNode) : glm::mat4(1.0f);
            const int directParent = body.geometry().nodes[nodeIndex].parent;
            const glm::mat4 directParentWorld = directParent >= 0
                ? actorNodeRestWorld(body, directParent) : glm::mat4(1.0f);
            const glm::mat4 m = glm::inverse(parentPartWorld) * directParentWorld;
            const glm::mat4 deltaDirect = glm::inverse(m) * deltaParent * m;
            backupNode(nodeIndex);
            const glm::mat4 newLocal =
                deltaDirect * body.geometry().perfectPoseSkeleton.nodes[nodeIndex].localTransform;
            body.geometry().perfectPoseSkeleton.nodes[nodeIndex].localTransform = newLocal;
            if (nodeIndex < static_cast<int>(body.geometry().nodes.size()))
                body.geometry().nodes[nodeIndex].localTransform = newLocal;
            ++stats.applied;
            continue;
        }
        // Legacy unbound ActorLimb: semantic role-based animated-pivot delta.
        const std::string role = doc.value("role", attachment->name);
        bool applied = false;
        for (PhysicalBodyPart& part : body.geometry().physicalBody.parts) {
            if (playerBodyPartBaseName(part.name) != role) continue;
            if (part.nodeIndex < 0 || part.nodeIndex >= nodeCount) continue;
            const TransformNode& node = body.geometry().perfectPoseSkeleton.nodes[part.nodeIndex];
            const glm::mat4 actorWorld = glm::translate(glm::mat4(1.0f), actor.position) *
                glm::rotate(glm::mat4(1.0f), glm::radians(actor.yaw), glm::vec3(0, 0, 1));
            const glm::mat4 invActor = glm::inverse(actorWorld);
            const glm::mat4 animatedLocal = invActor * part.worldTransform;
            const glm::vec3 pivot(animatedLocal[3]);
            glm::mat4 delta = glm::translate(glm::mat4(1.0f),
                attachment->localPosition + pivot);
            delta = glm::rotate(delta, glm::radians(attachment->localRotation.x),
                                glm::vec3(1, 0, 0));
            delta = glm::rotate(delta, glm::radians(attachment->localRotation.y),
                                glm::vec3(0, 1, 0));
            delta = glm::rotate(delta, glm::radians(attachment->localRotation.z),
                                glm::vec3(0, 0, 1));
            glm::vec3 scale = includeScale ? attachment->localScale : glm::vec3(1.0f);
            if (!visible && includeScale) { scale *= 0.0001f; ++stats.hidden; }
            delta = glm::scale(delta, scale);
            delta = glm::translate(delta, -pivot);
            const glm::mat4 parentWorld = node.parent >= 0 && node.parent < nodeCount
                ? body.geometry().perfectPoseSkeleton.nodes[node.parent].worldTransform
                : glm::mat4(1.0f);
            const glm::mat4 desiredWorld = actorWorld * delta * animatedLocal;
            const glm::mat4 newLocal = glm::inverse(parentWorld) * desiredWorld;
            backupNode(part.nodeIndex);
            body.geometry().perfectPoseSkeleton.nodes[part.nodeIndex].localTransform = newLocal;
            if (part.nodeIndex < static_cast<int>(body.geometry().nodes.size()))
                body.geometry().nodes[part.nodeIndex].localTransform = newLocal;
            applied = true;
            break;
        }
        if (applied) ++stats.applied;
        else ++stats.missing;
    }
    if (stats.applied > 0 || stats.hidden > 0)
        body.updateModelWorldTransforms();
    return backups;
}

void restoreTransforms(Player& body, const std::vector<TransformBackup>& backups)
{
    if (backups.empty()) return;
    for (const TransformBackup& backup : backups) {
        if (backup.nodeIndex < 0) continue;
        if (backup.nodeIndex < static_cast<int>(body.geometry().perfectPoseSkeleton.nodes.size()))
            body.geometry().perfectPoseSkeleton.nodes[backup.nodeIndex].localTransform =
                backup.perfectLocal;
        if (backup.nodeIndex < static_cast<int>(body.geometry().nodes.size()))
            body.geometry().nodes[backup.nodeIndex].localTransform = backup.nodeLocal;
    }
    body.updateModelWorldTransforms();
}
}
