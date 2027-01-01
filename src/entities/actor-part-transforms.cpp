// R-MAP-EDITOR-AUTHORED-ACTOR-01: shared authored actor GLB part transform
// application for editor preview and runtime rendering.
#include "entities/player-geometry.h"
#include "entities/actor-part-transforms.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <limits>
#include <map>
#include <unordered_map>
#include <unordered_set>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include "entities/player.h"
#include "entities/luau-animation-authoring.h"
#include "entities/luau-rig-replication.h"
#include "gamemode/map-config.h"

namespace ActorParts
{
static bool descendsFromActor(const std::vector<MapAttachment>& attachments,
                              const MapAttachment& start,
                              const std::string& actorId);

bool actorPartType(const std::string& type)
{
    return type == "ActorPart" || type == "ActorLimb";
}

static bool readPrimitiveVec3(const nlohmann::json& doc, const char* key,
                              glm::vec3& out)
{
    if (!doc.is_object() || !doc.contains(key)) return false;
    const nlohmann::json& value = doc[key];
    if (!value.is_array() || value.size() < 3) return false;
    if (!value[0].is_number() || !value[1].is_number() ||
        !value[2].is_number())
        return false;
    out = glm::vec3(value[0].get<float>(), value[1].get<float>(),
                    value[2].get<float>());
    return std::isfinite(out.x) && std::isfinite(out.y) &&
           std::isfinite(out.z);
}

bool actorPartIsPrimitive(const MapAttachment& attachment)
{
    if (!actorPartType(attachment.type) || actorPartIsBound(attachment))
        return false;
    if (attachment.value.empty()) return false;
    const nlohmann::json doc = nlohmann::json::parse(
        attachment.value, nullptr, false);
    if (doc.is_discarded() || !doc.is_object()) return false;
    if (doc.value("primitive", false)) return true;
    return doc.contains("shape") && doc.contains("size");
}

std::string primitivePartNodeName(const MapAttachment& attachment)
{
    nlohmann::json doc = attachment.value.empty()
        ? nlohmann::json::object()
        : nlohmann::json::parse(attachment.value, nullptr, false);
    if (!doc.is_object()) doc = nlohmann::json::object();
    std::string name = doc.value("role", std::string());
    if (name.empty()) name = doc.value("part_name", std::string());
    if (name.empty()) name = attachment.name;
    if (name.empty()) name = attachment.id;
    return name;
}

bool actorHasPrimitiveParts(const std::vector<MapAttachment>& attachments,
                            const std::string& actorId)
{
    if (actorId.empty()) return false;
    for (const MapAttachment& attachment : attachments)
        if (actorPartIsPrimitive(attachment) &&
            descendsFromActor(attachments, attachment, actorId))
            return true;
    return false;
}

const AuthoredActor* findAuthoredActorForWire(const MapObjectiveConfig& map,
                                              const std::string& wireName)
{
    if (wireName.empty()) return nullptr;
    const auto matchesWireName = [&](const std::string& full) {
        if (wireName == full) return true;
        return wireName.size() >= 31 && full.size() > wireName.size() &&
               full.compare(0, wireName.size(), wireName) == 0;
    };
    const AuthoredActor* prefixMatch = nullptr;
    int prefixMatches = 0;
    for (const AuthoredActor& actor : map.authoredActors) {
        if (actor.enabled == false && actor.id.empty()) continue;
        if (wireName == actor.id ||
            (!actor.name.empty() && wireName == actor.name))
            return &actor;
        if (matchesWireName(actor.id) ||
            (!actor.name.empty() && matchesWireName(actor.name))) {
            prefixMatch = &actor;
            ++prefixMatches;
        }
    }
    return prefixMatches == 1 ? prefixMatch : nullptr;
}

const AuthoredActor* findPlayerCharacterActor(const MapObjectiveConfig& map)
{
    for (const AuthoredActor& actor : map.authoredActors) {
        if (!actor.playerCharacter || !actor.enabled || actor.id.empty())
            continue;
        return &actor;
    }
    return nullptr;
}

bool isPrimitiveRig(const Player& body)
{
    const auto& nodes = body.geometry().nodes;
    if (nodes.empty() || nodes[0].name != "__primitive_root") return false;
    const auto& perfect = body.geometry().perfectPoseSkeleton.nodes;
    return !perfect.empty() && perfect[0].name == "__primitive_root";
}

static void appendBoxTriangle(Collider& collider,
                              const glm::vec3& a, const glm::vec3& b,
                              const glm::vec3& c, const glm::vec3& normal)
{
    CollisionTriangle tri;
    tri.a = a;
    tri.b = b;
    tri.c = c;
    tri.normal = normal;
    collider.triangles.push_back(tri);
}

static Collider makePrimitiveBoxCollider(const glm::vec3& size,
                                         const glm::vec3& offset)
{
    const glm::vec3 half = size * 0.5f;
    const glm::vec3 mn = offset - half;
    const glm::vec3 mx = offset + half;
    Collider collider;
    collider.localMin = mn;
    collider.localMax = mx;
    for (int corner = 0; corner < 8; ++corner) {
        collider.samplePoints.emplace_back(
            (corner & 1) ? mx.x : mn.x,
            (corner & 2) ? mx.y : mn.y,
            (corner & 4) ? mx.z : mn.z);
    }
    auto quad = [&](const glm::vec3& a, const glm::vec3& b,
                    const glm::vec3& c, const glm::vec3& d,
                    const glm::vec3& normal) {
        appendBoxTriangle(collider, a, b, c, normal);
        appendBoxTriangle(collider, a, c, d, normal);
    };
    quad({mx.x, mn.y, mn.z}, {mx.x, mx.y, mn.z},
         {mx.x, mx.y, mx.z}, {mx.x, mn.y, mx.z}, {1, 0, 0});
    quad({mn.x, mn.y, mx.z}, {mn.x, mx.y, mx.z},
         {mn.x, mx.y, mn.z}, {mn.x, mn.y, mn.z}, {-1, 0, 0});
    quad({mn.x, mx.y, mn.z}, {mn.x, mx.y, mx.z},
         {mx.x, mx.y, mx.z}, {mx.x, mx.y, mn.z}, {0, 1, 0});
    quad({mn.x, mn.y, mx.z}, {mn.x, mn.y, mn.z},
         {mx.x, mn.y, mn.z}, {mx.x, mn.y, mx.z}, {0, -1, 0});
    quad({mn.x, mn.y, mx.z}, {mx.x, mn.y, mx.z},
         {mx.x, mx.y, mx.z}, {mn.x, mx.y, mx.z}, {0, 0, 1});
    quad({mx.x, mn.y, mn.z}, {mn.x, mn.y, mn.z},
         {mn.x, mx.y, mn.z}, {mx.x, mx.y, mn.z}, {0, 0, -1});
    return collider;
}

static Mesh makePrimitiveBoxMesh(const glm::vec3& size,
                                 const glm::vec3& offset,
                                 const glm::vec4& color)
{
    Mesh mesh;
    const glm::vec3 half = size * 0.5f;
    const glm::vec3 mn = offset - half;
    const glm::vec3 mx = offset + half;
    auto addQuad = [&](const glm::vec3& a, const glm::vec3& b,
                       const glm::vec3& c, const glm::vec3& d,
                       const glm::vec3& normal) {
        const glm::vec2 uvA(0.0f, 0.0f), uvB(1.0f, 0.0f);
        const glm::vec2 uvC(1.0f, 1.0f), uvD(0.0f, 1.0f);
        mesh.verts.push_back({a, normal, uvA});
        mesh.verts.push_back({b, normal, uvB});
        mesh.verts.push_back({c, normal, uvC});
        mesh.verts.push_back({a, normal, uvA});
        mesh.verts.push_back({c, normal, uvC});
        mesh.verts.push_back({d, normal, uvD});
    };
    addQuad({mx.x, mn.y, mn.z}, {mx.x, mx.y, mn.z},
            {mx.x, mx.y, mx.z}, {mx.x, mn.y, mx.z}, {1, 0, 0});
    addQuad({mn.x, mn.y, mx.z}, {mn.x, mx.y, mx.z},
            {mn.x, mx.y, mn.z}, {mn.x, mn.y, mn.z}, {-1, 0, 0});
    addQuad({mn.x, mx.y, mn.z}, {mn.x, mx.y, mx.z},
            {mx.x, mx.y, mx.z}, {mx.x, mx.y, mn.z}, {0, 1, 0});
    addQuad({mn.x, mn.y, mx.z}, {mn.x, mn.y, mn.z},
            {mx.x, mn.y, mn.z}, {mx.x, mn.y, mx.z}, {0, -1, 0});
    addQuad({mn.x, mn.y, mx.z}, {mx.x, mn.y, mx.z},
            {mx.x, mx.y, mx.z}, {mn.x, mx.y, mx.z}, {0, 0, 1});
    addQuad({mx.x, mn.y, mn.z}, {mn.x, mn.y, mn.z},
            {mn.x, mx.y, mn.z}, {mx.x, mx.y, mn.z}, {0, 0, -1});
    Mesh::Batch batch;
    batch.materialIndex = -1;
    batch.materialName = "default";
    batch.texture = 0;
    batch.first = 0;
    batch.count = mesh.verts.size();
    batch.tint = color;
    batch.opacity = color.a;
    batch.boundsMin = mn;
    batch.boundsMax = mx;
    batch.hasBounds = true;
    mesh.batches.push_back(batch);
    return mesh;
}

static int primitiveAttachmentDepth(const std::vector<MapAttachment>& attachments,
                                    const MapAttachment& attachment,
                                    const std::string& actorId)
{
    int depth = 0;
    std::string parentKind = attachment.parentKind;
    std::string parentId = attachment.parentId;
    int guard = 0;
    while (parentKind == "attachment" && guard++ < 64) {
        const MapAttachment* parent = nullptr;
        for (const MapAttachment& candidate : attachments)
            if (candidate.id == parentId) { parent = &candidate; break; }
        if (!parent || !actorPartType(parent->type)) break;
        ++depth;
        parentKind = parent->parentKind;
        parentId = parent->parentId;
    }
    if (parentKind != "authored_actor" || parentId != actorId) return -1;
    return depth;
}

struct PrimitivePartSpec
{
    const MapAttachment* attachment = nullptr;
    std::string nodeName;
    glm::vec3 size{0.25f};
    glm::vec3 offset{0.0f};
    glm::vec4 color{1.0f};
    glm::mat4 local{1.0f};
    int depth = 0;
    int parentNode = 0;
    bool collision = true;
};

static bool collectPrimitiveSpecs(
    const AuthoredActor& actor,
    const std::vector<MapAttachment>& attachments,
    std::vector<PrimitivePartSpec>& specs,
    PrimitiveRigStats& stats)
{
    specs.clear();
    stats = PrimitiveRigStats{};
    std::unordered_set<std::string> names;
    for (const MapAttachment& attachment : attachments) {
        if (!actorPartIsPrimitive(attachment)) continue;
        const int depth = primitiveAttachmentDepth(attachments, attachment,
                                                   actor.id);
        if (depth < 0) continue;
        const nlohmann::json doc = nlohmann::json::parse(
            attachment.value, nullptr, false);
        if (doc.is_discarded() || !doc.is_object()) {
            stats.rejected++;
            stats.error = "invalid_part_json";
            continue;
        }
        const std::string shape = doc.value("shape", std::string("box"));
        if (shape != "box") {
            stats.rejected++;
            stats.error = "unsupported_shape";
            continue;
        }
        PrimitivePartSpec spec;
        spec.attachment = &attachment;
        spec.nodeName = primitivePartNodeName(attachment);
        spec.depth = depth;
        spec.collision = actorPartXmlBool(doc, "collision", true);
        if (spec.nodeName.empty() || spec.nodeName.size() > 64) {
            stats.rejected++;
            stats.error = "invalid_part_name";
            continue;
        }
        if (!names.insert(spec.nodeName).second) {
            stats.rejected++;
            stats.error = "duplicate_part_name";
            continue;
        }
        if (!readPrimitiveVec3(doc, "size", spec.size)) {
            stats.rejected++;
            stats.error = "invalid_part_size";
            continue;
        }
        if (spec.size.x < 0.02f || spec.size.y < 0.02f ||
            spec.size.z < 0.02f || spec.size.x > 20.0f ||
            spec.size.y > 20.0f || spec.size.z > 20.0f) {
            stats.rejected++;
            stats.error = "invalid_part_size";
            continue;
        }
        if (doc.contains("offset") && !readPrimitiveVec3(doc, "offset",
                                                         spec.offset)) {
            stats.rejected++;
            stats.error = "invalid_part_offset";
            continue;
        }
        if (glm::any(glm::greaterThan(glm::abs(spec.offset),
                                      glm::vec3(20.0f)))) {
            stats.rejected++;
            stats.error = "invalid_part_offset";
            continue;
        }
        if (doc.contains("color")) {
            const auto& c = doc["color"];
            if (!c.is_array() || c.size() < 3 || !c[0].is_number() ||
                !c[1].is_number() || !c[2].is_number()) {
                stats.rejected++;
                stats.error = "invalid_part_color";
                continue;
            }
            spec.color = glm::vec4(c[0].get<float>(), c[1].get<float>(),
                                   c[2].get<float>(),
                                   c.size() >= 4 && c[3].is_number()
                                       ? c[3].get<float>() : 1.0f);
            if (!std::isfinite(spec.color.x) || !std::isfinite(spec.color.y) ||
                !std::isfinite(spec.color.z) || !std::isfinite(spec.color.w) ||
                glm::any(glm::lessThan(spec.color, glm::vec4(0.0f))) ||
                glm::any(glm::greaterThan(spec.color, glm::vec4(1.0f)))) {
                stats.rejected++;
                stats.error = "invalid_part_color";
                continue;
            }
        }
        if (!std::isfinite(attachment.localPosition.x) ||
            !std::isfinite(attachment.localPosition.y) ||
            !std::isfinite(attachment.localPosition.z) ||
            !std::isfinite(attachment.localRotation.x) ||
            !std::isfinite(attachment.localRotation.y) ||
            !std::isfinite(attachment.localRotation.z) ||
            !std::isfinite(attachment.localScale.x) ||
            !std::isfinite(attachment.localScale.y) ||
            !std::isfinite(attachment.localScale.z) ||
            attachment.localScale.x <= 0.0f ||
            attachment.localScale.y <= 0.0f ||
            attachment.localScale.z <= 0.0f) {
            stats.rejected++;
            stats.error = "invalid_part_transform";
            continue;
        }
        spec.local = actorPartComposeMatrix(attachment.localPosition,
                                            attachment.localRotation,
                                            attachment.localScale);
        specs.push_back(std::move(spec));
    }
    if (stats.rejected > 0 || specs.empty()) {
        if (stats.error.empty()) stats.error = "no_primitive_parts";
        return false;
    }
    std::sort(specs.begin(), specs.end(),
              [](const PrimitivePartSpec& a, const PrimitivePartSpec& b) {
                  if (a.depth != b.depth) return a.depth < b.depth;
                  return a.attachment->id < b.attachment->id;
              });
    std::unordered_map<std::string, int> nodeByAttachment;
    for (std::size_t i = 0; i < specs.size(); ++i) {
        PrimitivePartSpec& spec = specs[i];
        if (spec.attachment->parentKind == "attachment") {
            const auto parent = nodeByAttachment.find(
                spec.attachment->parentId);
            spec.parentNode = parent != nodeByAttachment.end()
                ? parent->second : 0;
        }
        nodeByAttachment[spec.attachment->id] = static_cast<int>(i) + 1;
    }
    return true;
}

static void hashPrimitiveLayoutBytes(std::uint64_t& h, const void* data,
                                     std::size_t size)
{
    const auto* bytes = static_cast<const unsigned char*>(data);
    for (std::size_t i = 0; i < size; ++i)
    {
        h ^= bytes[i];
        h *= 1099511628211ull;
    }
}

bool primitiveRigLayout(const AuthoredActor& actor,
                        const std::vector<MapAttachment>& attachments,
                        PrimitiveRigLayout& out)
{
    out = PrimitiveRigLayout{};
    std::vector<PrimitivePartSpec> specs;
    PrimitiveRigStats stats;
    if (!collectPrimitiveSpecs(actor, attachments, specs, stats))
        return false;
    std::uint64_t h = 1469598103934665603ull;
    const std::string rootName = "__primitive_root";
    const int rootParent = -1;
    const glm::mat4 identity(1.0f);
    hashPrimitiveLayoutBytes(h, rootName.data(), rootName.size());
    hashPrimitiveLayoutBytes(h, &rootParent, sizeof(rootParent));
    hashPrimitiveLayoutBytes(h, &identity, sizeof(identity));
    for (const PrimitivePartSpec& spec : specs) {
        hashPrimitiveLayoutBytes(h, spec.nodeName.data(), spec.nodeName.size());
        hashPrimitiveLayoutBytes(h, &spec.parentNode, sizeof(spec.parentNode));
        hashPrimitiveLayoutBytes(h, &spec.local, sizeof(spec.local));
        out.nodes.push_back(spec.nodeName);
        out.attachmentIds.push_back(spec.attachment->id);
    }
    char text[32]{};
    std::snprintf(text, sizeof(text), "%016llx",
                  static_cast<unsigned long long>(h));
    out.hash = text;
    out.found = true;
    return true;
}

const AuthoredActor* findPlayerCharacterPrimitive(const MapObjectiveConfig& map)
{
    const AuthoredActor* actor = findPlayerCharacterActor(map);
    if (!actor || !actorHasPrimitiveParts(map.attachments, actor->id))
        return nullptr;
    return actor;
}

bool buildPlayerCharacterPoseBoxes(std::uint32_t actorId,
                                   const glm::vec3& rootPos,
                                   float rootYawDegrees,
                                   std::uint64_t tick,
                                   std::vector<PrimitivePoseBox>& out)
{
    out.clear();
    const MapObjectiveConfig& map = MapConfigRegistry::instance().current();
    const AuthoredActor* actor = findPlayerCharacterPrimitive(map);
    if (!actor) return false;
    std::vector<PrimitivePartSpec> specs;
    PrimitiveRigStats stats;
    if (!collectPrimitiveSpecs(*actor, map.attachments, specs, stats))
        return false;

    LuauRigPose pose;
    const bool posed = LuauAnim::replicatedRigPose(actorId, pose, tick) &&
                       pose.active && pose.count > 0;
    std::vector<glm::mat4> world(specs.size() + 1, glm::mat4(1.0f));
    const glm::quat rootQ = glm::angleAxis(glm::radians(rootYawDegrees),
                                           glm::vec3(0.0f, 0.0f, 1.0f));
    const glm::mat4 rootWorld =
        glm::translate(glm::mat4(1.0f), rootPos) * glm::mat4_cast(rootQ);
    world[0] = rootWorld;
    for (std::size_t i = 0; i < specs.size(); ++i) {
        const PrimitivePartSpec& spec = specs[i];
        glm::mat4 local = spec.local;
        if (posed && i < pose.count) {
            const LuauRigLimbPose& limb = pose.limbs[i];
            glm::vec3 scale = limb.scale;
            if (!std::isfinite(scale.x) || !std::isfinite(scale.y) ||
                !std::isfinite(scale.z) || scale.x <= 0.0f ||
                scale.y <= 0.0f || scale.z <= 0.0f)
                scale = glm::vec3(1.0f);
            const glm::quat q = glm::normalize(limb.orientation);
            glm::vec3 t = limb.translation;
            if (!std::isfinite(t.x) || !std::isfinite(t.y) ||
                !std::isfinite(t.z))
                t = glm::vec3(0.0f);
            const glm::mat4 delta =
                glm::translate(glm::mat4(1.0f), t) *
                glm::mat4_cast(q) * glm::scale(glm::mat4(1.0f), scale);
            local = spec.local * delta;
        }
        const int parent = spec.parentNode >= 0 &&
                spec.parentNode <= static_cast<int>(i)
            ? spec.parentNode : 0;
        world[i + 1] = world[parent] * local;
    }
    for (std::size_t i = 0; i < specs.size(); ++i) {
        const PrimitivePartSpec& spec = specs[i];
        if (!spec.collision) continue;
        const glm::vec3 half = spec.size * 0.5f;
        glm::vec3 lo(std::numeric_limits<float>::max());
        glm::vec3 hi = -lo;
        for (int corner = 0; corner < 8; ++corner) {
            const glm::vec3 local =
                spec.offset + glm::vec3((corner & 1) ? half.x : -half.x,
                                        (corner & 2) ? half.y : -half.y,
                                        (corner & 4) ? half.z : -half.z);
            const glm::vec3 w = glm::vec3(world[i + 1] * glm::vec4(local, 1.0f));
            lo = glm::min(lo, w);
            hi = glm::max(hi, w);
        }
        if (glm::any(glm::greaterThan(lo, hi))) continue;
        PrimitivePoseBox box;
        box.center = (lo + hi) * 0.5f;
        box.half = (hi - lo) * 0.5f;
        box.name = spec.nodeName;
        out.push_back(std::move(box));
    }
    return true;
}

bool buildPrimitiveRig(Player& body, const AuthoredActor& actor,
                       const std::vector<MapAttachment>& attachments,
                       const std::string& signature,
                       PrimitiveRigStats* outStats)
{
    PrimitiveRigStats stats;
    std::vector<PrimitivePartSpec> specs;
    if (!collectPrimitiveSpecs(actor, attachments, specs, stats)) {
        if (outStats) *outStats = stats;
        return false;
    }

    // Validation passed: replace the Player geometry with the primitive rig.
    body.geometry().renderMesh = Mesh{};
    body.geometry().nodes.clear();
    body.geometry().restLocalTransforms.clear();
    body.geometry().bodyColliders.clear();
    body.geometry().bodyParts.clear();
    body.geometry().bodyPartMeshes.clear();
    body.geometry().perfectPoseSkeleton = PerfectPoseSkeleton{};
    body.geometry().physicalBody = PhysicalBody{};
    body.outfitPartColors.clear();
    body.avatarInstance = nullptr;
    body.avatarAtlasUvs = false;
    body.avatarAtlasFinalizeAttempted = false;
    body.clearCosmetics();
    body.setAvatarName("primitive_actor");

    const glm::mat4 identity(1.0f);
    TransformNode root;
    root.name = "__primitive_root";
    root.parent = -1;
    root.localTransform = identity;
    root.worldTransform = identity;
    body.geometry().nodes.push_back(root);
    body.geometry().restLocalTransforms.push_back(identity);
    body.geometry().perfectPoseSkeleton.nodes.push_back(root);
    body.geometry().perfectPoseSkeleton.restLocalTransforms.push_back(identity);

    stats.built = true;
    for (const PrimitivePartSpec& spec : specs) {
        const int nodeIndex = static_cast<int>(body.geometry().nodes.size());
        TransformNode node;
        node.name = spec.nodeName;
        node.parent = spec.parentNode;
        node.localTransform = spec.local;
        node.worldTransform = spec.local;
        body.geometry().nodes.push_back(node);
        body.geometry().restLocalTransforms.push_back(spec.local);
        body.geometry().perfectPoseSkeleton.nodes.push_back(node);
        body.geometry().perfectPoseSkeleton.restLocalTransforms.push_back(
            spec.local);
        if (spec.parentNode >= 0 &&
            spec.parentNode < static_cast<int>(body.geometry().nodes.size())) {
            body.geometry().nodes[spec.parentNode].children.push_back(nodeIndex);
            body.geometry().perfectPoseSkeleton.nodes[spec.parentNode]
                .children.push_back(nodeIndex);
        }
        Collider collider = makePrimitiveBoxCollider(spec.size, spec.offset);
        collider.name = spec.nodeName;
        if (!spec.collision) {
            // collision=false keeps render bounds for rendering/picking but
            // removes the part from every triangle-based collision/hit owner.
            collider.triangles.clear();
        }
        if (spec.collision) {
            BodyPart bodyPart;
            bodyPart.name = spec.nodeName;
            bodyPart.nodeIndex = nodeIndex;
            bodyPart.collider = collider;
            body.geometry().bodyColliders.push_back(collider);
            body.geometry().bodyParts.push_back(bodyPart);
        }
        PhysicalBodyPart physicalPart;
        physicalPart.name = spec.nodeName;
        physicalPart.nodeIndex = nodeIndex;
        physicalPart.collider = collider;
        body.geometry().physicalBody.parts.push_back(physicalPart);
        Mesh mesh = makePrimitiveBoxMesh(spec.size, spec.offset, spec.color);
        body.geometry().bodyPartMeshes.push_back(mesh);
        body.geometry().physicalBody.partMeshes.push_back(mesh);
        body.outfitPartColors.push_back(glm::vec3(spec.color));
        stats.parts++;
        stats.names.push_back(spec.nodeName);
        stats.attachmentIds.push_back(spec.attachment->id);
    }
    body.modelLoaded = true;
    body.equippedWeaponId.clear();
    body.hasValidWeapon = false;
    body.setRenderModelKeyFromPath(signature.empty()
        ? "primitive/" + actor.id
        : signature);
    body.updateModelWorldTransforms();
    if (outStats) *outStats = stats;
    return true;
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
    // Primitive-part actors are built directly from the authored part records
    // by buildPrimitiveRig; applying the legacy pivot delta on top would double
    // transform the synthetic skeleton.
    if (actorHasPrimitiveParts(attachments, actor.id)) return backups;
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
