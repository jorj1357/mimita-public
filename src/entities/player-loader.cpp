#include "map/map-mesh-types.h"
#include "entities/player-dimensions.h"
#include "entities/player-geometry.h"
#include "entities/player-model-load.h"
#include "avatar/avatar.h"
#include "player.h"
#include "game/gl-resource-bridge-module.h"
#include "game/job-bridge-module.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <functional>
#include <cstring>
#include <filesystem>
#include <limits>
#include <string>
#include <thread>
#include <unordered_set>
#include <unordered_map>
#include <vector>

#include <GLFW/glfw3.h>

#include "avatar/character-registry.h"
#include "camera.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "devtools/terminal.h"
#include "map/map_loader.h"
#include "tinygltf/tiny_gltf.h"
#include <nlohmann/json.hpp>
#include "utils/path_utils.h"
#include "world/texture-store.h"
#include "entities/actor-body.h"
#include "entities/rig-skin-binding.h"
#include "render/render-command.h"

namespace r = mimita::game::render;

struct Renderer;
extern Renderer* gRenderer;

// Global avatar bodypart overrides, set by AvatarSystem before loadModel.
// Used by applyBodypartConfigOverrides to layer per-avatar overrides on
// top of the global config/bodyparts.json defaults.
nlohmann::json gAvatarBodypartOverrides;
bool gAvatarUseModelTransforms = false;
bool gAvatarCanonicalizePlayerModel = false;
// Render-only animated parts declared by the avatar rig, as (partName, nodeName).
// Set by AvatarSystem before loadModel; consumed to build extra render meshes.
std::vector<std::pair<std::string, std::string>> gAvatarRigExtraNodes;

glm::mat4 nodeMatrix(const tinygltf::Node& node)
{
    if (node.matrix.size() == 16)
    {
        glm::mat4 m(1.0f);
        for (int col = 0; col < 4; ++col)
            for (int row = 0; row < 4; ++row)
                m[col][row] = (float)node.matrix[col * 4 + row];
        return m;
    }

    glm::vec3 t(0.0f);
    if (node.translation.size() == 3)
        t = {(float)node.translation[0], (float)node.translation[1], (float)node.translation[2]};

    glm::quat r(1, 0, 0, 0);
    if (node.rotation.size() == 4)
        r = glm::quat((float)node.rotation[3], (float)node.rotation[0], (float)node.rotation[1], (float)node.rotation[2]);

    glm::vec3 s(1.0f);
    if (node.scale.size() == 3)
        s = {(float)node.scale[0], (float)node.scale[1], (float)node.scale[2]};

    return glm::translate(glm::mat4(1.0f), t) * glm::mat4_cast(r) * glm::scale(glm::mat4(1.0f), s);
}

namespace {
const unsigned char* accessorPtr(const tinygltf::Model& model, const tinygltf::Accessor& accessor)
{
    const tinygltf::BufferView& view = model.bufferViews[accessor.bufferView];
    const tinygltf::Buffer& buffer = model.buffers[view.buffer];
    return buffer.data.data() + view.byteOffset + accessor.byteOffset;
}

size_t accessorStride(const tinygltf::Model& model, const tinygltf::Accessor& accessor)
{
    const tinygltf::BufferView& view = model.bufferViews[accessor.bufferView];
    size_t stride = accessor.ByteStride(view);
    if (stride != 0)
        return stride;
    return (size_t)tinygltf::GetComponentSizeInBytes(accessor.componentType) *
           (size_t)tinygltf::GetNumComponentsInType(accessor.type);
}

glm::vec3 readVec3(const tinygltf::Model& model, const tinygltf::Accessor& accessor, size_t index)
{
    if (accessor.componentType != TINYGLTF_COMPONENT_TYPE_FLOAT || accessor.type != TINYGLTF_TYPE_VEC3)
        return glm::vec3(0.0f);
    const unsigned char* base = accessorPtr(model, accessor);
    const float* f = reinterpret_cast<const float*>(base + index * accessorStride(model, accessor));
    return {f[0], f[1], f[2]};
}

glm::vec2 readVec2(const tinygltf::Model& model, const tinygltf::Accessor& accessor, size_t index)
{
    if (accessor.componentType != TINYGLTF_COMPONENT_TYPE_FLOAT || accessor.type != TINYGLTF_TYPE_VEC2)
        return glm::vec2(0.0f);
    const unsigned char* base = accessorPtr(model, accessor);
    const float* f = reinterpret_cast<const float*>(base + index * accessorStride(model, accessor));
    return {f[0], f[1]};
}

unsigned int readIndex(const tinygltf::Model& model, const tinygltf::Accessor& accessor, size_t i)
{
    const unsigned char* base = accessorPtr(model, accessor);
    const unsigned char* p = base + i * accessorStride(model, accessor);
    switch (accessor.componentType)
    {
        case TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE:
            return *reinterpret_cast<const unsigned char*>(p);
        case TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT:
            return *reinterpret_cast<const unsigned short*>(p);
        case TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT:
            return *reinterpret_cast<const unsigned int*>(p);
        default:
            return 0;
    }
}

} // anonymous namespace

static std::atomic<std::uint32_t> gOpaqueWhiteTexture{0};

static std::uint32_t getOpaqueWhiteTexture() {
    std::uint32_t tex = gOpaqueWhiteTexture.load(std::memory_order_acquire);
    if (tex) return tex;
    // Model jobs run on a worker. Only the GL owner thread may create the
    // shared white texture; requestModelLoad prewarms it before dispatching.
    if (!gRenderer) return 0;
    tex = mimita::game::genTexture();
    if (!tex) return 0;
    r::bindTexture(r::TextureTarget::Texture2D, tex);
    unsigned char white[] = {255, 255, 255, 255};
    r::texImage2D(r::TextureTarget::Texture2D, 0, r::TextureFormat::RGBA,
                  1, 1, 0, r::PixelFormat::RGBA, r::PixelType::UnsignedByte, white);
    r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::WrapS,
                     r::TextureValue::Repeat);
    r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::WrapT,
                     r::TextureValue::Repeat);
    r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::MinFilter,
                     r::TextureValue::Nearest);
    r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::MagFilter,
                     r::TextureValue::Nearest);
    gOpaqueWhiteTexture.store(tex, std::memory_order_release);
    return tex;
}

// Blender appends a ".NNN" duplicate suffix to datablock names (for example
// "torso.184", "leftLeg.001", "plrOrigin.091"). The engine identifies body
// parts by their base name, so strip a trailing ".<digits>" before matching,
// storing, or looking up a part.
std::string playerBodyPartBaseName(const std::string& name)
{
    const size_t dot = name.rfind('.');
    if (dot == std::string::npos || dot + 1 >= name.size())
        return name;
    for (size_t i = dot + 1; i < name.size(); ++i)
        if (name[i] < '0' || name[i] > '9')
            return name;
    return name.substr(0, dot);
}

bool isPlayerBodyPart(const std::string& name)
{
    const std::string base = playerBodyPartBaseName(name);
    return base == "head" || base == "torso" ||
           base == "leftArm" || base == "rightArm" ||
           base == "leftLeg" || base == "rightLeg";
}

static nlohmann::json vec3Json(const glm::vec3& v)
{
    return {v.x, v.y, v.z};
}

static nlohmann::json mat4Json(const glm::mat4& m)
{
    nlohmann::json out = nlohmann::json::array();
    for (int col = 0; col < 4; ++col)
        for (int row = 0; row < 4; ++row)
            out.push_back(m[col][row]);
    return out;
}

static std::string modelSourceSignature(const std::string& path)
{
    std::error_code ec;
    const auto size = std::filesystem::file_size(path, ec);
    const auto stamp = std::filesystem::last_write_time(path, ec).time_since_epoch().count();
    const std::string input = path + ":" + std::to_string(size) + ":" + std::to_string(stamp);
    return std::to_string(std::hash<std::string>{}(input));
}

static glm::vec3 readAccessorVec3(const tinygltf::Model& model,
                                  const tinygltf::Accessor& accessor,
                                  size_t index)
{
    const unsigned char* base = accessorPtr(model, accessor);
    const size_t stride = accessorStride(model, accessor);
    glm::vec3 value(0.0f);
    std::memcpy(&value.x, base + index * stride + sizeof(float) * 0, sizeof(float));
    std::memcpy(&value.y, base + index * stride + sizeof(float) * 1, sizeof(float));
    std::memcpy(&value.z, base + index * stride + sizeof(float) * 2, sizeof(float));
    return value;
}

static void writeAccessorVec3(const tinygltf::Model& model,
                              const tinygltf::Accessor& accessor,
                              size_t index,
                              const glm::vec3& value)
{
    const tinygltf::BufferView& view = model.bufferViews[accessor.bufferView];
    tinygltf::Buffer& buffer = const_cast<tinygltf::Buffer&>(model.buffers[view.buffer]);
    unsigned char* base = buffer.data.data() + view.byteOffset + accessor.byteOffset;
    const size_t stride = accessorStride(model, accessor);
    unsigned char* dst = base + index * stride;
    std::memcpy(dst + sizeof(float) * 0, &value.x, sizeof(float));
    std::memcpy(dst + sizeof(float) * 1, &value.y, sizeof(float));
    std::memcpy(dst + sizeof(float) * 2, &value.z, sizeof(float));
}

static bool accessorFiniteAndBounds(const tinygltf::Model& model,
                                    const tinygltf::Accessor& accessor,
                                    glm::vec3& outMin,
                                    glm::vec3& outMax)
{
    if (accessor.type != TINYGLTF_TYPE_VEC3 ||
        accessor.componentType != TINYGLTF_COMPONENT_TYPE_FLOAT ||
        accessor.count == 0 || accessor.bufferView < 0 ||
        accessor.bufferView >= (int)model.bufferViews.size())
        return false;

    outMin = glm::vec3(std::numeric_limits<float>::max());
    outMax = glm::vec3(std::numeric_limits<float>::lowest());
    for (size_t i = 0; i < accessor.count; ++i) {
        const glm::vec3 p = readAccessorVec3(model, accessor, i);
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z))
            return false;
        outMin = glm::min(outMin, p);
        outMax = glm::max(outMax, p);
    }
    return true;
}

// Convert a rigid multipart custom model into the same bind-frame convention
// used by the default player GLB. The visible rest pose is preserved by moving
// the inverse correction into mesh-local vertices. This is intentionally
// player-only and runs before the immutable model cache is published.
static bool normalizePlayerModelTransforms(tinygltf::Model& model,
                                            const std::string& resolvedPath)
{
    const std::string signature = modelSourceSignature(resolvedPath);
    int rootIndex = -1;
    std::unordered_map<std::string, int> partIndices;
    for (int i = 0; i < (int)model.nodes.size(); ++i) {
        const std::string name = playerBodyPartBaseName(model.nodes[i].name);
        if (name == "plrOrigin")
            rootIndex = rootIndex < 0 ? i : -2;
        if (isPlayerBodyPart(name))
            partIndices[name] = i;
    }

    const char* required[] = {"head", "torso", "leftArm", "rightArm", "leftLeg", "rightLeg"};
    if (rootIndex < 0 || rootIndex == -2 || partIndices.size() != 6) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Avatar, StructuredLevel::Important,
            "avatar.model.normalized-node", signature,
            "canonicalization rejected: root or required parts invalid", 0,
            {{"model_path", resolvedPath}, {"result", "rejected"},
             {"reason", "root_or_required_parts"}},
            __FILE__, __LINE__, __FUNCTION__);
        return false;
    }

    std::vector<int> parents(model.nodes.size(), -1);
    for (int i = 0; i < (int)model.nodes.size(); ++i)
        for (int child : model.nodes[i].children)
            if (child >= 0 && child < (int)parents.size())
                parents[child] = i;

    std::vector<int> visiting(model.nodes.size(), 0);
    std::vector<glm::mat4> worlds(model.nodes.size(), glm::mat4(1.0f));
    std::function<bool(int)> computeWorld = [&](int index) {
        if (index < 0 || index >= (int)model.nodes.size()) return false;
        if (visiting[index] == 2) return true;
        if (visiting[index] == 1) return false;
        visiting[index] = 1;
        const int parent = parents[index];
        worlds[index] = parent >= 0
            ? worlds[parent] * nodeMatrix(model.nodes[index])
            : nodeMatrix(model.nodes[index]);
        if (parent >= 0 && !computeWorld(parent)) return false;
        if (parent >= 0)
            worlds[index] = worlds[parent] * nodeMatrix(model.nodes[index]);
        visiting[index] = 2;
        return true;
    };
    for (int i = 0; i < (int)model.nodes.size(); ++i)
        if (!computeWorld(i))
            return false;

    for (const char* requiredName : required) {
        const int index = partIndices[requiredName];
        if (parents[index] != rootIndex) {
            StructuredLogger::instance().writeEvent(
                StructuredCategory::Avatar, StructuredLevel::Important,
                "avatar.model.normalized-node", signature,
                "canonicalization rejected: body part is not a direct root child", 0,
                {{"model_path", resolvedPath}, {"part", requiredName},
                 {"result", "rejected"}, {"reason", "non_direct_parent"}},
                __FILE__, __LINE__, __FUNCTION__);
            return false;
        }
    }

    const glm::quat canonicalRotation = glm::angleAxis(
        glm::radians(90.0f), glm::vec3(1.0f, 0.0f, 0.0f));
    std::unordered_set<int> transformedMeshes;
    for (const char* requiredName : required) {
        const int index = partIndices[requiredName];
        const tinygltf::Node& rawNode = model.nodes[index];
        const glm::mat4 rawWorld = worlds[index];
        const glm::vec3 rawPosition = glm::vec3(rawWorld[3]);
        const int meshIndex = rawNode.mesh;
        if (meshIndex < 0 || meshIndex >= (int)model.meshes.size())
            return false;
        if (!transformedMeshes.insert(meshIndex).second)
            return false;

        glm::vec3 rawBoundsMin(0.0f), rawBoundsMax(0.0f);
        size_t rawVertexCount = 0;
        bool rawBoundsValid = false;
        for (const tinygltf::Primitive& primitive : model.meshes[meshIndex].primitives) {
            auto posIt = primitive.attributes.find("POSITION");
            if (posIt == primitive.attributes.end()) return false;
            const tinygltf::Accessor& posAccessor = model.accessors[posIt->second];
            rawBoundsValid = accessorFiniteAndBounds(
                model, posAccessor, rawBoundsMin, rawBoundsMax);
            rawVertexCount += posAccessor.count;
            if (!rawBoundsValid) return false;
        }

        StructuredLogger::instance().writeEvent(
            StructuredCategory::Avatar, StructuredLevel::Important,
            "avatar.model.raw-node", signature,
            "raw custom player model node", 0,
            {{"model_path", resolvedPath}, {"part", requiredName},
             {"node_index", index}, {"parent_index", parents[index]},
             {"mesh_index", meshIndex}, {"world_matrix", mat4Json(rawWorld)},
             {"world_position", vec3Json(rawPosition)},
             {"local_matrix", mat4Json(nodeMatrix(rawNode))},
             {"vertex_count", rawVertexCount},
             {"bounds_min", vec3Json(rawBoundsMin)},
             {"bounds_max", vec3Json(rawBoundsMax)},
             {"finite_vertices", rawBoundsValid}},
            __FILE__, __LINE__, __FUNCTION__);

        const glm::mat4 canonicalWorld =
            glm::translate(glm::mat4(1.0f), rawPosition) *
            glm::mat4_cast(canonicalRotation);
        const glm::mat4 meshCorrection = glm::inverse(canonicalWorld) * rawWorld;
        const glm::mat3 normalCorrection = glm::transpose(glm::inverse(glm::mat3(meshCorrection)));

        tinygltf::Mesh& mesh = model.meshes[meshIndex];
        for (tinygltf::Primitive& primitive : mesh.primitives) {
            auto posIt = primitive.attributes.find("POSITION");
            if (posIt == primitive.attributes.end()) return false;
            const tinygltf::Accessor& posAccessor = model.accessors[posIt->second];
            glm::vec3 mn, mx;
            if (!accessorFiniteAndBounds(model, posAccessor, mn, mx)) return false;
            for (size_t v = 0; v < posAccessor.count; ++v) {
                const glm::vec3 p = glm::vec3(meshCorrection * glm::vec4(
                    readAccessorVec3(model, posAccessor, v), 1.0f));
                writeAccessorVec3(model, posAccessor, v, p);
            }
            auto normalIt = primitive.attributes.find("NORMAL");
            if (normalIt != primitive.attributes.end()) {
                const tinygltf::Accessor& normalAccessor = model.accessors[normalIt->second];
                for (size_t v = 0; v < normalAccessor.count; ++v) {
                    glm::vec3 n = normalCorrection * readAccessorVec3(model, normalAccessor, v);
                    if (glm::dot(n, n) > 0.000001f) n = glm::normalize(n);
                    writeAccessorVec3(model, normalAccessor, v, n);
                }
            }
        }

        tinygltf::Node& normalizedNode = model.nodes[index];
        normalizedNode.matrix.clear();
        normalizedNode.translation = {rawPosition.x, rawPosition.y, rawPosition.z};
        normalizedNode.rotation = {canonicalRotation.x, canonicalRotation.y,
                                   canonicalRotation.z, canonicalRotation.w};
        normalizedNode.scale = {1.0, 1.0, 1.0};

        StructuredLogger::instance().writeEvent(
            StructuredCategory::Avatar, StructuredLevel::Important,
            "avatar.model.normalized-node", signature,
            "custom player model node normalized", 0,
            {{"model_path", resolvedPath}, {"part", requiredName},
             {"node_index", index}, {"result", "normalized"},
             {"source_world_matrix", mat4Json(rawWorld)},
             {"output_world_matrix", mat4Json(canonicalWorld)},
             {"mesh_correction", mat4Json(meshCorrection)},
             {"canonical_rotation", {canonicalRotation.x, canonicalRotation.y,
                                      canonicalRotation.z, canonicalRotation.w}},
             {"pivot", vec3Json(rawPosition)}, {"scale_baked", true}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    tinygltf::Node& root = model.nodes[rootIndex];
    root.matrix.clear();
    root.translation = {0.0, 0.0, 0.0};
    root.rotation = {0.0, 0.0, 0.0, 1.0};
    root.scale = {1.0, 1.0, 1.0};

    StructuredLogger::instance().writeEvent(
        StructuredCategory::Avatar, StructuredLevel::Important,
        "avatar.model.normalized-node", signature,
        "custom player model canonicalization complete", 0,
        {{"model_path", resolvedPath}, {"result", "success"},
         {"root_index", rootIndex}, {"root_reset_identity", true},
         {"part_count", 6}, {"canonical_axis", "default_player_bind_frame"}},
        __FILE__, __LINE__, __FUNCTION__);
    return true;
}

// ── Immutable GLB parse cache ─────────────────────────────────────
// Parsing a player GLB (tinygltf file IO + hierarchy + colliders +
// part meshes) is expensive and identical for every replica of the same
// model. Cache the immutable parsed result per resolved path so creating
// a remote player replica reuses CPU/GPU-ready data instead of reparsing.
// Mutable per-player state (animation time, health, transform, runtime
// weapon state, interpolation buffer) stays on the Player, never shared.
struct CachedPlayerModel
{
    Mesh renderMesh;
    std::vector<TransformNode> nodes;
    std::vector<glm::mat4> restLocalTransforms;
    std::vector<Collider> bodyColliders;
    std::vector<BodyPart> bodyParts;
    std::vector<Mesh> bodyPartMeshes;
    std::vector<PhysicalBodyPart> extraParts;
    std::vector<Mesh> extraPartMeshes;
    PerfectPoseSkeleton perfectPose;
    bool valid = false;
};

std::unordered_map<std::string, CachedPlayerModel>& playerModelCache()
{
    static std::unordered_map<std::string, CachedPlayerModel> cache;
    return cache;
}

static std::string playerModelCacheKey(const std::string& resolvedPath)
{
    std::string key = resolvedPath +
        (gAvatarCanonicalizePlayerModel ? "|player_canonical" : "|authored");
    // Extra render parts depend on the avatar rig, so include it in the key.
    for (const auto& [partName, nodeName] : gAvatarRigExtraNodes)
        key += "|" + partName + ":" + nodeName;
    return key;
}

void clearPlayerModelCache()
{
    playerModelCache().clear();
}

// Copies the immutable parsed model data into a Player, then rebuilds the
// physical body with FRESH collider references so mutable per-player pose,
// spring, and world-transform state is never shared across replicas.
void copyCachedModelIntoPlayer(const CachedPlayerModel& cached, Player& player)
{
    player.geometry().renderMesh = cached.renderMesh;
    player.geometry().nodes = cached.nodes;
    player.geometry().restLocalTransforms = cached.restLocalTransforms;
    player.geometry().bodyColliders = cached.bodyColliders;
    player.geometry().bodyParts = cached.bodyParts;
    player.geometry().bodyPartMeshes = cached.bodyPartMeshes;
    player.geometry().perfectPoseSkeleton = cached.perfectPose;
    player.geometry().physicalBody.parts.clear();
    player.geometry().physicalBody.partMeshes.clear();
    for (const BodyPart& part : cached.bodyParts)
    {
        PhysicalBodyPart physicalPart;
        physicalPart.name = part.name;
        physicalPart.nodeIndex = part.nodeIndex;
        physicalPart.collider = part.collider;
        player.geometry().physicalBody.parts.push_back(physicalPart);
    }
    player.geometry().physicalBody.partMeshes = cached.bodyPartMeshes;
    player.geometry().physicalBody.extraParts = cached.extraParts;
    player.geometry().physicalBody.extraPartMeshes = cached.extraPartMeshes;
    player.modelLoaded = !player.geometry().renderMesh.verts.empty();
}

void appendNodeRenderMesh(const tinygltf::Model& model, int nodeIndex, Mesh& out);
void appendNodeCollider(const tinygltf::Model& model, int nodeIndex, Collider& collider);

// Load every remaining mesh node (not already a physical or rig part) as a
// render-only animated part. This makes an avatar with arbitrary node names
// (e.g. "Cone.042", "Sphere.055") a real, animated, rendered body instead of
// silently falling back to the default model. Names use the base node name and
// are de-duplicated.
static void appendGenericRenderParts(
        const tinygltf::Model& model,
        const std::vector<TransformNode>& nodes,
        const std::vector<PhysicalBodyPart>& physical,
        std::vector<PhysicalBodyPart>& extras,
        std::vector<Mesh>& extraMeshes,
        bool buildRenderMeshes)
{
    std::unordered_set<int> used;
    for (const auto& p : physical)
        if (p.nodeIndex >= 0) used.insert(p.nodeIndex);
    for (const auto& p : extras)
        if (p.nodeIndex >= 0) used.insert(p.nodeIndex);

    std::unordered_map<std::string, int> nameCount;
    for (int i = 0; i < (int)nodes.size(); ++i) {
        if (used.count(i))
            continue;
        const tinygltf::Node& node = model.nodes[i];
        if (node.mesh < 0 || node.mesh >= (int)model.meshes.size())
            continue;
        Mesh mesh;
        if (buildRenderMeshes)
        {
            appendNodeRenderMesh(model, i, mesh);
            if (mesh.verts.empty())
                continue;
        }

        std::string base = playerBodyPartBaseName(nodes[i].name);
        if (base.empty())
            base = "part";
        int& c = nameCount[base];
        const std::string name = (c == 0) ? base : base + "_" + std::to_string(c);
        ++c;

        PhysicalBodyPart part;
        part.name = name;
        part.nodeIndex = i;
        appendNodeCollider(model, i, part.collider);
        extras.push_back(std::move(part));
        if (buildRenderMeshes)
            extraMeshes.push_back(std::move(mesh));
    }
}

// Build render-only parts (wings/stinger/tail) declared by the avatar rig.
// Each extra node is looked up by base name, given a render mesh and a
// nodeIndex, and animated by the same clip runtime as physical parts.
static void buildExtraRenderPartsFromModel(
        const tinygltf::Model& model,
        const std::vector<std::pair<std::string, std::string>>& extraNodes,
        std::vector<PhysicalBodyPart>& outParts,
        std::vector<Mesh>& outMeshes,
        const std::vector<TransformNode>& nodes,
        bool buildRenderMeshes)
{
    outParts.clear();
    outMeshes.clear();
    if (extraNodes.empty())
        return;

    for (const auto& [partName, nodeName] : extraNodes) {
        // Prefer an exact node-name match (rigs may reference distinct duplicate
        // nodes such as "Cone.042".."Cone.059"); fall back to a base-name match
        // so a Blender ".NNN" suffix is still tolerated.
        int idx = -1;
        for (int i = 0; i < (int)nodes.size(); ++i) {
            if (nodes[i].name == nodeName) { idx = i; break; }
        }
        if (idx < 0) {
            const std::string base = playerBodyPartBaseName(nodeName);
            for (int i = 0; i < (int)nodes.size(); ++i) {
                if (playerBodyPartBaseName(nodes[i].name) == base) { idx = i; break; }
            }
        }
        if (idx < 0) {
            Debug::warn(Debug::Category::GLB,
                "[PLAYER GLB] rig part '%s' node '%s' not found\n",
                partName.c_str(), nodeName.c_str());
            continue;
        }
        Mesh mesh;
        if (buildRenderMeshes)
        {
            appendNodeRenderMesh(model, idx, mesh);
            if (mesh.verts.empty())
                continue;
        }
        PhysicalBodyPart part;
        part.name = partName;
        part.nodeIndex = idx;
        appendNodeCollider(model, idx, part.collider);
        outParts.push_back(std::move(part));
        if (buildRenderMeshes)
            outMeshes.push_back(std::move(mesh));
    }

    nlohmann::json resolved = nlohmann::json::array();
    for (const auto& p : outParts)
        resolved.push_back({{"name", p.name}, {"node_index", p.nodeIndex}});
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Avatar, StructuredLevel::Important,
        "anim.rig.parts", "rig",
        "render-only rig parts resolved", 0,
        {{"declared", extraNodes.size()}, {"resolved", outParts.size()},
         {"parts", resolved}},
        __FILE__, __LINE__, __FUNCTION__);
}

// Loads the legacy config/bodyparts.json and avatar overrides for each
// matching body part node. Custom authored-model avatars bypass this layer.
static void applyBodypartConfigOverrides(
    std::vector<glm::mat4>& restLocalTransforms,
    const std::vector<TransformNode>& nodes,
    bool useModelTransforms = false)
{
    if (useModelTransforms) {
        gAvatarBodypartOverrides = nullptr;
        return;
    }
    std::ifstream file("config/bodyparts.json");
    if (!file.is_open()) {
        Debug::log(Debug::Category::General,
            "[BODYPART] config/bodyparts.json not found, using GLB defaults\n");
        return;
    }
    nlohmann::json j;
    try { j = nlohmann::json::parse(file, nullptr, true, true); } catch (...) {
        Debug::warn(Debug::Category::General,
            "[BODYPART] Failed to parse config/bodyparts.json\n");
        return;
    }

    int overrides = 0;
    for (int i = 0; i < (int)nodes.size(); ++i) {
        const std::string name = playerBodyPartBaseName(nodes[i].name);
        if (!j.contains(name)) continue;
        if (!isPlayerBodyPart(name)) continue;

        auto& part = j[name];
        float tX = 0, tY = 0, tZ = 0;
        float rX = 0, rY = 0, rZ = 0;
        float sX = 1, sY = 1, sZ = 1;

        if (part.contains("offset") && part["offset"].is_array() && part["offset"].size() >= 3) {
            tX = part["offset"][0].get<float>();
            tY = part["offset"][1].get<float>();
            tZ = part["offset"][2].get<float>();
        }
        if (part.contains("rotation") && part["rotation"].is_array() && part["rotation"].size() >= 3) {
            rX = part["rotation"][0].get<float>();
            rY = part["rotation"][1].get<float>();
            rZ = part["rotation"][2].get<float>();
        }
        if (part.contains("scale") && part["scale"].is_array() && part["scale"].size() >= 3) {
            sX = part["scale"][0].get<float>();
            sY = part["scale"][1].get<float>();
            sZ = part["scale"][2].get<float>();
        }

        // Build transform: T * Rz * Ry * Rx * S
        glm::mat4 m = glm::translate(glm::mat4(1.0f), glm::vec3(tX, tY, tZ));
        if (rZ != 0) m = glm::rotate(m, glm::radians(rZ), glm::vec3(0, 0, 1));
        if (rY != 0) m = glm::rotate(m, glm::radians(rY), glm::vec3(0, 1, 0));
        if (rX != 0) m = glm::rotate(m, glm::radians(rX), glm::vec3(1, 0, 0));
        m = glm::scale(m, glm::vec3(sX, sY, sZ));

        restLocalTransforms[i] = m;
        overrides++;
        Debug::log(Debug::Category::General,
            "[BODYPART] Override '%s': offset=(%.2f,%.2f,%.2f) rot=(%.1f,%.1f,%.1f) scale=(%.2f,%.2f,%.2f)\n",
            name.c_str(), tX, tY, tZ, rX, rY, rZ, sX, sY, sZ);
    }
    printf("[BODYPART] Applied %d body part overrides from config/bodyparts.json\n", overrides);

    // Apply per-avatar overrides (set via gAvatarBodypartOverrides)
    if (!gAvatarBodypartOverrides.is_null() && gAvatarBodypartOverrides.is_object()) {
        int avOverrides = 0;
        for (int i = 0; i < (int)nodes.size(); ++i) {
            const std::string name = playerBodyPartBaseName(nodes[i].name);
            if (!gAvatarBodypartOverrides.contains(name)) continue;
            if (!isPlayerBodyPart(name)) continue;

            auto& part = gAvatarBodypartOverrides[name];
            float tX = 0, tY = 0, tZ = 0;
            float rX = 0, rY = 0, rZ = 0;
            float sX = 1, sY = 1, sZ = 1;

            if (part.contains("offset") && part["offset"].is_array() && part["offset"].size() >= 3) {
                tX = part["offset"][0].get<float>();
                tY = part["offset"][1].get<float>();
                tZ = part["offset"][2].get<float>();
            }
            if (part.contains("rotation") && part["rotation"].is_array() && part["rotation"].size() >= 3) {
                rX = part["rotation"][0].get<float>();
                rY = part["rotation"][1].get<float>();
                rZ = part["rotation"][2].get<float>();
            }
            if (part.contains("scale") && part["scale"].is_array() && part["scale"].size() >= 3) {
                sX = part["scale"][0].get<float>();
                sY = part["scale"][1].get<float>();
                sZ = part["scale"][2].get<float>();
            }

            glm::mat4 m = glm::translate(glm::mat4(1.0f), glm::vec3(tX, tY, tZ));
            if (rZ != 0) m = glm::rotate(m, glm::radians(rZ), glm::vec3(0, 0, 1));
            if (rY != 0) m = glm::rotate(m, glm::radians(rY), glm::vec3(0, 1, 0));
            if (rX != 0) m = glm::rotate(m, glm::radians(rX), glm::vec3(1, 0, 0));
            m = glm::scale(m, glm::vec3(sX, sY, sZ));

            restLocalTransforms[i] = m;
            avOverrides++;
            Debug::log(Debug::Category::General,
                "[BODYPART] Avatar override '%s': offset=(%.2f,%.2f,%.2f) rot=(%.1f,%.1f,%.1f) scale=(%.2f,%.2f,%.2f)\n",
                name.c_str(), tX, tY, tZ, rX, rY, rZ, sX, sY, sZ);
        }
        if (avOverrides > 0)
            printf("[BODYPART] Applied %d avatar body part overrides\n", avOverrides);
    }
    // Clear the global overrides after consuming them
    gAvatarBodypartOverrides = nullptr;
}

void appendNodeCollider(
    const tinygltf::Model& model,
    int nodeIndex,
    Collider& collider
) {
    const tinygltf::Node& node = model.nodes[nodeIndex];
    if (node.mesh < 0 || node.mesh >= (int)model.meshes.size())
        return;

    bool boundsSet = false;
    const tinygltf::Mesh& mesh = model.meshes[node.mesh];
    for (const tinygltf::Primitive& primitive : mesh.primitives)
    {
        auto posIt = primitive.attributes.find("POSITION");
        if (posIt == primitive.attributes.end())
            continue;

        const tinygltf::Accessor& posAccessor = model.accessors[posIt->second];
        std::vector<glm::vec3> positions;
        if (primitive.indices >= 0)
        {
            const tinygltf::Accessor& indexAccessor = model.accessors[primitive.indices];
            positions.reserve(indexAccessor.count);
            for (size_t i = 0; i < indexAccessor.count; ++i)
                positions.push_back(readVec3(model, posAccessor, readIndex(model, indexAccessor, i)));
        }
        else
        {
            positions.reserve(posAccessor.count);
            for (size_t i = 0; i < posAccessor.count; ++i)
                positions.push_back(readVec3(model, posAccessor, i));
        }

        for (size_t i = 0; i + 2 < positions.size(); i += 3)
        {
            CollisionTriangle tri;
            tri.a = positions[i + 0];
            tri.b = positions[i + 1];
            tri.c = positions[i + 2];
            glm::vec3 n = glm::cross(tri.b - tri.a, tri.c - tri.a);
            float len = glm::length(n);
            if (len < 0.000001f)
                continue;
            tri.normal = n / len;
            collider.triangles.push_back(tri);

            auto addSample = [&](glm::vec3 p) {
                for (glm::vec3 existing : collider.samplePoints)
                    if (glm::length(existing - p) < 0.0001f)
                        return;
                collider.samplePoints.push_back(p);
            };
            addSample(tri.a);
            addSample(tri.b);
            addSample(tri.c);

            glm::vec3 mn = glm::min(glm::min(tri.a, tri.b), tri.c);
            glm::vec3 mx = glm::max(glm::max(tri.a, tri.b), tri.c);
            if (!boundsSet)
            {
                collider.localMin = mn;
                collider.localMax = mx;
                boundsSet = true;
            }
            else
            {
                collider.localMin = glm::min(collider.localMin, mn);
                collider.localMax = glm::max(collider.localMax, mx);
            }
        }
    }
}

void appendNodeRenderMesh(
    const tinygltf::Model& model,
    int nodeIndex,
    Mesh& out
) {
    const tinygltf::Node& node = model.nodes[nodeIndex];
    if (node.mesh < 0 || node.mesh >= (int)model.meshes.size())
        return;

    const tinygltf::Mesh& mesh = model.meshes[node.mesh];
    for (const tinygltf::Primitive& primitive : mesh.primitives)
    {
        if (primitive.mode != TINYGLTF_MODE_TRIANGLES)
            continue;

        auto posIt = primitive.attributes.find("POSITION");
        if (posIt == primitive.attributes.end())
            continue;

        const tinygltf::Accessor& posAccessor = model.accessors[posIt->second];
        const tinygltf::Accessor* normalAccessor = nullptr;
        const tinygltf::Accessor* uvAccessor = nullptr;

        auto normalIt = primitive.attributes.find("NORMAL");
        if (normalIt != primitive.attributes.end())
            normalAccessor = &model.accessors[normalIt->second];

        auto uvIt = primitive.attributes.find("TEXCOORD_0");
        if (uvIt != primitive.attributes.end())
            uvAccessor = &model.accessors[uvIt->second];

        Mesh::Batch batch;
        batch.materialIndex = primitive.material;
        batch.materialName = "player_body";
        batch.texture = getOpaqueWhiteTexture();
        batch.first = out.verts.size();
        // Read doubleSided from GLTF material if available
        if (primitive.material >= 0 && primitive.material < (int)model.materials.size())
            batch.doubleSided = model.materials[primitive.material].doubleSided;

        auto pushVertex = [&](size_t vertexIndex) {
            Vertex v{};
            v.pos = readVec3(model, posAccessor, vertexIndex);
            v.normal = normalAccessor ? readVec3(model, *normalAccessor, vertexIndex) : glm::vec3(0.0f, 0.0f, 1.0f);
            v.uv = uvAccessor ? readVec2(model, *uvAccessor, vertexIndex) : glm::vec2(0.0f);
            out.verts.push_back(v);
        };

        if (primitive.indices >= 0)
        {
            const tinygltf::Accessor& indexAccessor = model.accessors[primitive.indices];
            for (size_t i = 0; i < indexAccessor.count; ++i)
            {
                unsigned int vertexIndex = readIndex(model, indexAccessor, i);
                if (vertexIndex < posAccessor.count)
                    pushVertex(vertexIndex);
            }
        }
        else
        {
            for (size_t i = 0; i < posAccessor.count; ++i)
                pushVertex(i);
        }

        batch.count = out.verts.size() - batch.first;
        if (batch.count > 0)
            out.batches.push_back(batch);
    }
}

// Build a progressively smaller copy of a body-part mesh for the meat/bone
// layers. Shrinking toward the part's node-local collider center keeps the
// layer inside the skin shell without requiring authored inner geometry.
void buildInnerLayerMesh(const Mesh& source, const Collider& collider,
                         float scale, std::uint32_t texture, Mesh& out)
{
    out = source;
    const glm::vec3 center = (collider.localMin + collider.localMax) * 0.5f;
    for (Vertex& vertex : out.verts)
        vertex.pos = center + (vertex.pos - center) * scale;
    for (Mesh::Batch& batch : out.batches)
    {
        batch.texture = texture;
        batch.boundsMin = glm::vec3(std::numeric_limits<float>::max());
        batch.boundsMax = glm::vec3(std::numeric_limits<float>::lowest());
        batch.hasBounds = false;
        const size_t end = std::min(out.verts.size(), batch.first + batch.count);
        for (size_t i = batch.first; i < end; ++i)
        {
            batch.boundsMin = glm::min(batch.boundsMin, out.verts[i].pos);
            batch.boundsMax = glm::max(batch.boundsMax, out.verts[i].pos);
            batch.hasBounds = true;
        }
    }
}

// Authored meat/bone body layers. Each GLB carries the same six part node
// names as the skin model. Meshes are cached in node-local space and copied
// per actor; the texture is applied by the caller.
struct BodyLayerAssetPart {
    Mesh mesh;
    glm::vec3 nodeTranslation{0.0f};
};

struct BodyLayerAsset {
    bool attempted = false;
    bool ready = false;
    std::unordered_map<std::string, BodyLayerAssetPart> parts;
};

static const BodyLayerAsset& loadBodyLayerAsset(const std::string& path)
{
    static std::unordered_map<std::string, BodyLayerAsset> cache;
    BodyLayerAsset& asset = cache[path];
    if (asset.attempted)
        return asset;
    asset.attempted = true;
    const std::string resolved = resolveAssetPath(path);
    tinygltf::TinyGLTF loader;
    tinygltf::Model model;
    std::string err;
    std::string warn;
    if (!loader.LoadBinaryFromFile(&model, &err, &warn, resolved)) {
        Debug::warn(Debug::Category::General,
            "[BODY LAYER] failed to load %s: %s\n", resolved.c_str(), err.c_str());
        return asset;
    }
    for (int i = 0; i < (int)model.nodes.size(); ++i) {
        const std::string name = playerBodyPartBaseName(model.nodes[i].name);
        if (!isPlayerBodyPart(name))
            continue;
        Mesh mesh;
        appendNodeRenderMesh(model, i, mesh);
        if (mesh.verts.empty())
            continue;
        BodyLayerAssetPart part;
        part.mesh = std::move(mesh);
        if (model.nodes[i].translation.size() == 3) {
            part.nodeTranslation = glm::vec3(
                (float)model.nodes[i].translation[0],
                (float)model.nodes[i].translation[1],
                (float)model.nodes[i].translation[2]);
        }
        asset.parts[name] = std::move(part);
    }
    asset.ready = !asset.parts.empty();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "bloodtest.body.layer.loaded", path,
        asset.ready ? "authored body layer loaded" : "authored body layer missing",
        0, nlohmann::json{{"path", path},
                          {"parts", (int)asset.parts.size()},
                          {"ready", asset.ready}});
    return asset;
}

// Build the nested meat/bone meshes on the main thread. Texture lookup and
// upload must not run on the async model-load worker.
static void buildPlayerPartLayerMeshes(Player& player)
{
    const ActorBodyConfig& bodyConfig = ActorBodyConfig::instance();
    const std::uint32_t meatTexture = gTextures.getPath("assets/textureshq/meat1.png");
    const std::uint32_t boneTexture = getOpaqueWhiteTexture();
    const BodyLayerAsset& meatAsset =
        loadBodyLayerAsset("assets/entity/player/default/bodylayers/mimita-meat-v3.glb");
    const BodyLayerAsset& boneAsset =
        loadBodyLayerAsset("assets/entity/player/default/bodylayers/mimita-bone-v1.glb");
    const size_t count = std::min(player.geometry().physicalBody.parts.size(),
                                  player.geometry().physicalBody.partMeshes.size());
    int authoredMeat = 0;
    int authoredBone = 0;
    for (size_t i = 0; i < count; ++i)
    {
        PhysicalBodyPart& part = player.geometry().physicalBody.parts[i];
        const Mesh& source = player.geometry().physicalBody.partMeshes[i];
        if (source.verts.empty())
            continue;

        const glm::vec3 skinNodeTranslation = part.nodeIndex >= 0 &&
            part.nodeIndex < (int)player.geometry().restLocalTransforms.size()
                ? glm::vec3(player.geometry().restLocalTransforms[part.nodeIndex][3])
                : glm::vec3(0.0f);

        const auto meatIt = meatAsset.parts.find(part.name);
        if (meatIt != meatAsset.parts.end() && !meatIt->second.mesh.verts.empty()) {
            part.layerMeshes[1] = meatIt->second.mesh;
            const glm::vec3 delta = meatIt->second.nodeTranslation - skinNodeTranslation;
            for (Vertex& vertex : part.layerMeshes[1].verts)
                vertex.pos += delta;
            for (Mesh::Batch& batch : part.layerMeshes[1].batches)
                batch.texture = meatTexture;
            ++authoredMeat;
        } else {
            buildInnerLayerMesh(source, part.collider, bodyConfig.meatShellScale,
                                meatTexture, part.layerMeshes[1]);
        }

        const auto boneIt = boneAsset.parts.find(part.name);
        if (boneIt != boneAsset.parts.end() && !boneIt->second.mesh.verts.empty()) {
            part.layerMeshes[2] = boneIt->second.mesh;
            const glm::vec3 delta = boneIt->second.nodeTranslation - skinNodeTranslation;
            for (Vertex& vertex : part.layerMeshes[2].verts)
                vertex.pos += delta;
            for (Mesh::Batch& batch : part.layerMeshes[2].batches)
                batch.texture = boneTexture;
            ++authoredBone;
        } else {
            buildInnerLayerMesh(source, part.collider, bodyConfig.boneShellScale,
                                boneTexture, part.layerMeshes[2]);
        }
    }

    uint64_t dimensionsHash = 1469598103934665603ull;
    float massKg = 0.0f;
    for (size_t i = 0; i < count; ++i) {
        const PhysicalBodyPart& part = player.geometry().physicalBody.parts[i];
        const glm::vec3 size = part.collider.localMax - part.collider.localMin;
        const float values[3] = {size.x, size.y, size.z};
        for (float value : values) {
            uint32_t bits = 0;
            std::memcpy(&bits, &value, sizeof(bits));
            dimensionsHash ^= bits;
            dimensionsHash *= 1099511628211ull;
        }
        massKg += std::max(0.0f, size.x * size.y * size.z) * 1000.0f;
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Animation, StructuredLevel::Important,
        "bloodtest.body.definition.loaded",
        player.username.empty() ? "local" : player.username,
        "avatar body damage layers generated", 0,
        nlohmann::json{
            {"actor_id", player.username.empty() ? "local" : player.username},
            {"role_id", player.avatarName()},
            {"body_revision", std::to_string(dimensionsHash)},
            {"part_count", (int)count},
            {"authored_meat_layers", authoredMeat},
            {"authored_bone_layers", authoredBone},
            {"joint_count", (int)player.geometry().perfectPoseSkeleton.nodes.size()},
            {"part_dimensions_hash", dimensionsHash},
            {"mass_kg", massKg},
            {"valid", count > 0}},
        __FILE__, __LINE__, __FUNCTION__);
}

// ── Shared CPU model builders ─────────────────────────────────────
// These build the skeleton and per-part collision triangles from an already
// parsed GLB with no GL calls. They are used by Player::loadModel (after the
// GL render mesh is loaded) and by Player::loadModelColliders (headless actors).
static void buildNodeHierarchyFromModel(const tinygltf::Model& model, Player& player)
{
    player.geometry().nodes.clear();
    player.geometry().nodes.resize(model.nodes.size());
    player.geometry().restLocalTransforms.clear();
    player.geometry().restLocalTransforms.resize(model.nodes.size(), glm::mat4(1.0f));
    player.geometry().bodyColliders.clear();
    player.geometry().bodyParts.clear();
    player.geometry().bodyPartMeshes.clear();
    player.geometry().perfectPoseSkeleton.nodes.clear();
    player.geometry().perfectPoseSkeleton.nodes.resize(model.nodes.size());
    player.geometry().perfectPoseSkeleton.restLocalTransforms.clear();
    player.geometry().perfectPoseSkeleton.restLocalTransforms.resize(model.nodes.size(), glm::mat4(1.0f));
    player.geometry().physicalBody.parts.clear();
    player.geometry().physicalBody.partMeshes.clear();

    for (int i = 0; i < (int)model.nodes.size(); ++i)
    {
        const tinygltf::Node& gltfNode = model.nodes[i];
        TransformNode& node = player.geometry().nodes[i];
        node.name = gltfNode.name;
        node.localTransform = nodeMatrix(gltfNode);
        player.geometry().restLocalTransforms[i] = node.localTransform;
        node.worldTransform = node.localTransform;
        node.children = gltfNode.children;

        TransformNode& poseNode = player.geometry().perfectPoseSkeleton.nodes[i];
        poseNode.name = gltfNode.name;
        poseNode.localTransform = node.localTransform;
        poseNode.worldTransform = node.worldTransform;
        poseNode.children = node.children;
        player.geometry().perfectPoseSkeleton.restLocalTransforms[i] = node.localTransform;

        for (int child : gltfNode.children)
            if (child >= 0 && child < (int)player.geometry().nodes.size())
            {
                player.geometry().nodes[child].parent = i;
                player.geometry().perfectPoseSkeleton.nodes[child].parent = i;
            }
    }
}

// After applyBodypartConfigOverrides mutates restLocalTransforms, push the
// result into the pose skeleton and legacy nodes so world transforms match.
static void syncPoseSkeletonFromRestLocal(Player& player)
{
    for (int i = 0; i < (int)player.geometry().restLocalTransforms.size(); ++i) {
        player.geometry().perfectPoseSkeleton.restLocalTransforms[i] = player.geometry().restLocalTransforms[i];
        player.geometry().nodes[i].localTransform = player.geometry().restLocalTransforms[i];
        player.geometry().perfectPoseSkeleton.nodes[i].localTransform = player.geometry().restLocalTransforms[i];
    }
}

// ── Body socket hierarchy and per-avatar sockets (2026-11-27) ─────
// Authored player GLBs use a flat root rig: plrOrigin owns six sibling part
// nodes. A body is a socket hierarchy: the torso owns the head, arms and legs,
// so a torso rotation carries the whole upper body and every limb rotates
// about its own socket (1:1 rotation, no shear). Sockets are converted once
// after per-avatar overrides, preserving each part's rest world transform.
// Per-avatar socket edits live in config/rig-sockets.json, keyed by avatar
// name and model path; config/bodyparts.json stays the model fallback.
static constexpr const char* kRigSocketConfigPath = "config/rig-sockets.json";

static const char* kRigSocketPartNames[] = {
    "head", "leftArm", "rightArm", "leftLeg", "rightLeg"};
static constexpr int kRigSocketPartCount = 5;

static bool gRigEditorActive = false;
static std::string gRigEditorSelected = "head";
static std::string gRigAvatarKey;
static std::string gRigModelKey;
// Model-derived socket for each part, keyed by avatar|model, used by reset.
static std::unordered_map<std::string,
    std::unordered_map<std::string, glm::mat4>> gRigBaseSockets;

static std::string rigBaseKey()
{
    return gRigAvatarKey + "|" + gRigModelKey;
}

static int findRigNode(const std::vector<TransformNode>& nodes, const char* base)
{
    for (int i = 0; i < (int)nodes.size(); ++i)
        if (playerBodyPartBaseName(nodes[i].name) == base)
            return i;
    return -1;
}

static bool rigPartNameValid(const Player& player, const std::string& name)
{
    for (const char* part : kRigSocketPartNames)
        if (name == part)
            return true;
    // R-RIG-JOINT-01: any named skeleton node is an editable rig joint/socket.
    if (name.empty()) return false;
    for (const TransformNode& node : player.geometry().nodes)
        if (playerBodyPartBaseName(node.name) == name)
            return true;
    return false;
}

static bool readRigVec3(const nlohmann::json& obj, const char* key, glm::vec3& out)
{
    if (!obj.contains(key) || !obj[key].is_array() || obj[key].size() < 3)
        return false;
    out = glm::vec3(obj[key][0].get<float>(), obj[key][1].get<float>(),
                    obj[key][2].get<float>());
    return true;
}

struct RigSocketValue {
    bool present = false;
    glm::vec3 offset{0.0f};
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 scale{1.0f};
    std::string source = "model";
};

static RigSocketValue decomposeRigSocket(const glm::mat4& m)
{
    RigSocketValue v;
    v.present = true;
    v.offset = glm::vec3(m[3]);
    v.scale = glm::vec3(glm::length(glm::vec3(m[0])),
                        glm::length(glm::vec3(m[1])),
                        glm::length(glm::vec3(m[2])));
    glm::mat3 basis(
        glm::vec3(m[0]) / std::max(v.scale.x, 1e-6f),
        glm::vec3(m[1]) / std::max(v.scale.y, 1e-6f),
        glm::vec3(m[2]) / std::max(v.scale.z, 1e-6f));
    v.rotation = glm::normalize(glm::quat_cast(basis));
    return v;
}

static glm::mat4 composeRigSocket(const RigSocketValue& v)
{
    glm::mat4 m = glm::translate(glm::mat4(1.0f), v.offset) *
                  glm::mat4_cast(v.rotation);
    return glm::scale(m, v.scale);
}

static nlohmann::json loadRigSocketJson()
{
    std::ifstream file(kRigSocketConfigPath);
    if (!file.is_open())
        return nlohmann::json::object();
    try {
        return nlohmann::json::parse(file, nullptr, true, true);
    } catch (...) {
        Debug::warn(Debug::Category::GLB,
            "[RIG SOCKET] failed to parse %s; using model sockets\n",
            kRigSocketConfigPath);
        return nlohmann::json::object();
    }
}

static RigSocketValue lookupRigSocket(const nlohmann::json& root,
                                      const std::string& part)
{
    auto readSection = [&](const char* section, const std::string& key,
                           const char* source) -> RigSocketValue {
        RigSocketValue v;
        if (key.empty() || !root.contains(section) || !root[section].is_object())
            return v;
        const auto& table = root[section];
        if (!table.contains(key) || !table[key].is_object())
            return v;
        const auto& entry = table[key];
        if (!entry.contains(part) || !entry[part].is_object())
            return v;
        const auto& p = entry[part];
        bool authored = false;
        if (readRigVec3(p, "offset", v.offset)) authored = true;
        if (p.contains("quat") && p["quat"].is_array() && p["quat"].size() == 4) {
            v.rotation = glm::normalize(glm::quat(
                p["quat"][3].get<float>(), p["quat"][0].get<float>(),
                p["quat"][1].get<float>(), p["quat"][2].get<float>()));
            authored = true;
        }
        if (readRigVec3(p, "scale", v.scale)) authored = true;
        v.present = authored;
        v.source = source;
        return v;
    };
    RigSocketValue v = readSection("avatars", gRigAvatarKey, "avatar");
    if (!v.present)
        v = readSection("models", gRigModelKey, "model");
    return v;
}

// Convert sibling parts to torso-relative sockets. originalRest receives the
// pre-conversion root-relative rest transforms for the attachment check.
static int reparentBodyPartsToTorso(Player& player,
                                    std::vector<glm::mat4>& originalRest)
{
    originalRest = player.geometry().restLocalTransforms;
    const int torso = findRigNode(player.geometry().nodes, "torso");
    if (torso < 0 || torso >= (int)player.geometry().restLocalTransforms.size())
        return 0;
    const int torsoParent = player.geometry().nodes[torso].parent;
    const glm::mat4 torsoRest = player.geometry().restLocalTransforms[torso];
    const float det = glm::determinant(glm::mat4(glm::mat3(torsoRest)));
    if (!(std::fabs(det) > 1e-8f))
        return 0;
    const glm::mat4 invTorso = glm::inverse(torsoRest);

    int converted = 0;
    for (const char* partName : kRigSocketPartNames) {
        const int child = findRigNode(player.geometry().nodes, partName);
        if (child < 0 || child >= (int)player.geometry().restLocalTransforms.size())
            continue;
        if (child == torso || player.geometry().nodes[child].parent != torsoParent)
            continue; // already socketed or belongs to another rig
        const glm::mat4 socket = invTorso * player.geometry().restLocalTransforms[child];
        player.geometry().restLocalTransforms[child] = socket;
        player.geometry().perfectPoseSkeleton.restLocalTransforms[child] = socket;

        if (torsoParent >= 0 && torsoParent < (int)player.geometry().nodes.size()) {
            auto& siblings = player.geometry().nodes[torsoParent].children;
            siblings.erase(std::remove(siblings.begin(), siblings.end(), child),
                           siblings.end());
        }
        auto& torsoChildren = player.geometry().nodes[torso].children;
        if (std::find(torsoChildren.begin(), torsoChildren.end(), child) ==
            torsoChildren.end())
            torsoChildren.push_back(child);
        player.geometry().nodes[child].parent = torso;
        player.geometry().perfectPoseSkeleton.nodes[child].parent = torso;
        ++converted;
    }
    player.geometry().perfectPoseSkeleton.nodes[torso].children = player.geometry().nodes[torso].children;
    return converted;
}

static void emitRigLayoutEvents(const Player& player,
                                const std::vector<glm::mat4>& originalRest,
                                const std::vector<glm::mat4>& reparentedRest,
                                int converted,
                                const nlohmann::json& socketConfig,
                                const std::string& modelPath)
{
    const int torso = findRigNode(player.geometry().nodes, "torso");
    if (torso < 0)
        return;
    const std::string actor = player.username.empty() ? "local" : player.username;
    const glm::mat4 torsoRest = player.geometry().restLocalTransforms[torso];

    double attachmentMax = 0.0;
    int socketCount = 0;
    nlohmann::json sockets = nlohmann::json::array();
    for (const char* partName : kRigSocketPartNames) {
        const int idx = findRigNode(player.geometry().nodes, partName);
        if (idx < 0 || idx >= (int)player.geometry().restLocalTransforms.size())
            continue;
        const RigSocketValue socket =
            decomposeRigSocket(player.geometry().restLocalTransforms[idx]);
        // Does the part's rest world still match the authored model rest?
        if (idx < (int)originalRest.size() &&
            idx < (int)reparentedRest.size()) {
            const glm::vec3 composed =
                glm::vec3(torsoRest * glm::vec4(
                    glm::vec3(reparentedRest[idx][3]), 1.0f));
            attachmentMax = std::max<double>(
                attachmentMax,
                glm::length(composed - glm::vec3(originalRest[idx][3])));
        }
        const RigSocketValue authored = lookupRigSocket(socketConfig, partName);
        nlohmann::json rec{
            {"actor", actor}, {"part", partName}, {"parent", "torso"},
            {"offset", {socket.offset.x, socket.offset.y, socket.offset.z}},
            {"quat", {socket.rotation.x, socket.rotation.y,
                      socket.rotation.z, socket.rotation.w}},
            {"scale", {socket.scale.x, socket.scale.y, socket.scale.z}},
            {"source", authored.present ? authored.source : "model"}};
        sockets.push_back(rec);
        ++socketCount;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Avatar, StructuredLevel::Important,
            "rig.socket", actor, "body part socket resolved", 0, rec);
    }

    StructuredLogger::instance().writeEvent(
        StructuredCategory::Avatar, StructuredLevel::Important,
        "rig.hierarchy", actor, "torso-relative body socket hierarchy", 0,
        nlohmann::json{
            {"actor", actor},
            {"root", player.geometry().nodes[torso].parent >= 0
                ? player.geometry().nodes[player.geometry().nodes[torso].parent].name : "root"},
            {"torso", "torso"},
            {"children", player.geometry().nodes[torso].children},
            {"converted", converted},
            {"socket_count", socketCount},
            {"avatar_key", gRigAvatarKey},
            {"model_path", modelPath},
            {"model_key", gRigModelKey}});

    // Child-follows-torso check: a 15 degree torso twist must carry the head.
    const int head = findRigNode(player.geometry().nodes, "head");
    double followMeters = 0.0;
    double torsoScaleError = 0.0;
    int torsoScale = 1;
    if (head >= 0 && head < (int)player.geometry().restLocalTransforms.size()) {
        const glm::mat4 twist =
            glm::rotate(glm::mat4(1.0f), glm::radians(15.0f), glm::vec3(0, 0, 1));
        const glm::vec3 before =
            glm::vec3(torsoRest * player.geometry().restLocalTransforms[head] *
                      glm::vec4(0, 0, 0, 1));
        const glm::vec3 after =
            glm::vec3(torsoRest * twist * player.geometry().restLocalTransforms[head] *
                      glm::vec4(0, 0, 0, 1));
        followMeters = glm::length(after - before);
    }
    const glm::vec3 torsoAxisX = glm::vec3(torsoRest[0]);
    const glm::vec3 torsoAxisY = glm::vec3(torsoRest[1]);
    const glm::vec3 torsoAxisZ = glm::vec3(torsoRest[2]);
    const float meanScale = (glm::length(torsoAxisX) + glm::length(torsoAxisY) +
                             glm::length(torsoAxisZ)) / 3.0f;
    torsoScale = (int)std::lround(meanScale * 100.0f);
    torsoScaleError = (double)std::fabs(meanScale - 1.0f);
    torsoScaleError = std::max({torsoScaleError,
        (double)std::fabs(glm::length(torsoAxisX) - glm::length(torsoAxisY)),
        (double)std::fabs(glm::length(torsoAxisY) - glm::length(torsoAxisZ))});

    const double attachTolerance = 0.002; // metres; pure float round-trip
    const bool valid = converted > 0 && attachmentMax <= attachTolerance &&
        torsoScaleError <= 0.1 && followMeters > 0.01;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Avatar, StructuredLevel::Important,
        "rig.verdict", actor, "body socket hierarchy verdict", 0,
        nlohmann::json{
            {"actor", actor},
            {"parts_reparented", converted},
            {"sockets", sockets},
            {"attachment_error_max_m", attachmentMax},
            {"attachment_tolerance_m", attachTolerance},
            {"torso_scale_pct", torsoScale},
            {"torso_scale_error", torsoScaleError},
            {"child_follows_torso_m", followMeters},
            {"avatar_key", gRigAvatarKey},
            {"model_path", modelPath},
            {"model_key", gRigModelKey},
            {"valid", valid}});
}

// R-RIG-JOINT-01: author-created custom joints are named skeleton nodes with
// no mesh binding. They live under avatars.<key>.custom_joints (or models for
// an avatar-less model) and are appended to the shared pose skeleton so the
// rig editor and animation editor can target them like any model node.
static int ensureCustomRigJoint(Player& player, const std::string& name,
                                const std::string& parentName,
                                const glm::vec3& offset,
                                const glm::vec3& rotationDeg)
{
    if (name.empty() || parentName.empty()) return -1;
    int parentIndex = findRigNode(player.geometry().nodes, parentName.c_str());
    if (parentIndex < 0) return -1;
    const glm::mat4 local =
        glm::translate(glm::mat4(1.0f), offset) *
        glm::mat4_cast(glm::quat(glm::radians(rotationDeg)));
    const int existing = findRigNode(player.geometry().nodes, name.c_str());
    if (existing >= 0 && existing < (int)player.geometry().restLocalTransforms.size()) {
        player.geometry().restLocalTransforms[existing] = local;
        player.geometry().perfectPoseSkeleton.restLocalTransforms[existing] = local;
        player.geometry().nodes[existing].parent = parentIndex;
        player.geometry().perfectPoseSkeleton.nodes[existing].parent = parentIndex;
        return existing;
    }
    const int index = (int)player.geometry().nodes.size();
    if ((int)player.geometry().perfectPoseSkeleton.nodes.size() != index ||
        (int)player.geometry().restLocalTransforms.size() != index ||
        (int)player.geometry().perfectPoseSkeleton.restLocalTransforms.size() != index)
        return -1;
    TransformNode node;
    node.name = name;
    node.parent = parentIndex;
    node.localTransform = local;
    node.worldTransform = local;
    player.geometry().nodes.push_back(node);
    player.geometry().restLocalTransforms.push_back(local);
    player.geometry().perfectPoseSkeleton.nodes.push_back(node);
    player.geometry().perfectPoseSkeleton.restLocalTransforms.push_back(local);
    player.geometry().nodes[parentIndex].children.push_back(index);
    player.geometry().perfectPoseSkeleton.nodes[parentIndex].children.push_back(index);
    return index;
}

static Mesh makeRigBindingBoxMesh(const glm::vec3& size,
                                  const glm::vec3& offset)
{
    Mesh mesh;
    const glm::vec3 half = glm::clamp(size, glm::vec3(0.01f), glm::vec3(8.0f)) * 0.5f;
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
    batch.tint = glm::vec4(0.92f, 0.78f, 0.42f, 1.0f);
    batch.opacity = 1.0f;
    batch.boundsMin = offset - half;
    batch.boundsMax = offset + half;
    batch.hasBounds = true;
    mesh.batches.push_back(batch);
    return mesh;
}

static int ensureRigBoundMesh(
    Player& player, const std::string& jointName, int nodeIndex,
    const glm::vec3& size, const glm::vec3& offset,
    const std::vector<std::pair<std::string, float>>& weights = {})
{
    if (nodeIndex < 0 || nodeIndex >= (int)player.geometry().nodes.size()) return -1;
    const std::string& meshName = jointName;
    int boundIndex = -1;
    for (size_t i = 0; i < player.geometry().physicalBody.extraParts.size(); ++i) {
        if (player.geometry().physicalBody.extraParts[i].name != meshName) continue;
        player.geometry().physicalBody.extraParts[i].nodeIndex = nodeIndex;
        player.geometry().physicalBody.extraParts[i].collider = Collider{};
        if (i >= player.geometry().physicalBody.extraPartMeshes.size())
            player.geometry().physicalBody.extraPartMeshes.resize(i + 1);
        player.geometry().physicalBody.extraPartMeshes[i] =
            makeRigBindingBoxMesh(size, offset);
        boundIndex = (int)i;
        break;
    }
    if (boundIndex < 0) {
        PhysicalBodyPart part;
        part.name = meshName;
        part.nodeIndex = nodeIndex;
        player.geometry().physicalBody.extraParts.push_back(part);
        player.geometry().physicalBody.extraPartMeshes.push_back(
            makeRigBindingBoxMesh(size, offset));
        boundIndex = (int)player.geometry().physicalBody.extraParts.size() - 1;
    }
    std::vector<std::string> validBones;
    std::vector<float> validStrength;
    for (const auto& weight : weights) {
        if (findRigNode(player.geometry().nodes, weight.first.c_str()) < 0) continue;
        if (!std::isfinite(weight.second) || weight.second <= 0.0f) continue;
        if (std::find(validBones.begin(), validBones.end(), weight.first) !=
            validBones.end())
            continue;
        validBones.push_back(weight.first);
        validStrength.push_back(weight.second);
    }
    if (validBones.size() >= 2) {
        RigSkinBinding binding;
        binding.meshName = meshName;
        binding.baseBone = jointName;
        binding.bones = std::move(validBones);
        binding.strengths = std::move(validStrength);
        const glm::vec3 axisSize(std::fabs(size.x), std::fabs(size.y),
                                 std::fabs(size.z));
        binding.axis = axisSize.x >= axisSize.y && axisSize.x >= axisSize.z
            ? 0 : (axisSize.y >= axisSize.z ? 1 : 2);
        rigSkinRegister(&player, std::move(binding));
    } else {
        rigSkinClearMesh(&player, meshName);
    }
    player.updateModelWorldTransforms();
    return boundIndex;
}

static void removeRigBoundMesh(Player& player, const std::string& jointName)
{
    const std::string& meshName = jointName;
    rigSkinClearMesh(&player, meshName);
    for (size_t i = player.geometry().physicalBody.extraParts.size(); i-- > 0;) {
        if (player.geometry().physicalBody.extraParts[i].name != meshName) continue;
        player.geometry().physicalBody.extraParts.erase(
            player.geometry().physicalBody.extraParts.begin() + (std::ptrdiff_t)i);
        if (i < player.geometry().physicalBody.extraPartMeshes.size())
            player.geometry().physicalBody.extraPartMeshes.erase(
                player.geometry().physicalBody.extraPartMeshes.begin() +
                (std::ptrdiff_t)i);
    }
}

static void applyCustomRigJointsFromConfig(Player& player,
                                           const nlohmann::json& root,
                                           const char* section,
                                           const std::string& key)
{
    if (section == nullptr || key.empty() || !root.is_object() ||
        !root.contains(section) || !root[section].is_object() ||
        !root[section].contains(key) || !root[section][key].is_object())
        return;
    const auto& entry = root[section][key];
    if (!entry.contains("custom_joints") ||
        !entry["custom_joints"].is_object())
        return;
    // First create every joint so a weighted mesh may reference joints that
    // appear later in the JSON object iteration order.
    for (auto it = entry["custom_joints"].begin();
         it != entry["custom_joints"].end(); ++it) {
        if (!it.value().is_object()) continue;
        const std::string parent = it.value().value("parent", std::string());
        glm::vec3 offset(0.0f), rotation(0.0f);
        readRigVec3(it.value(), "offset", offset);
        readRigVec3(it.value(), "rotation", rotation);
        ensureCustomRigJoint(player, it.key(), parent, offset, rotation);
    }
    for (auto it = entry["custom_joints"].begin();
         it != entry["custom_joints"].end(); ++it) {
        if (!it.value().is_object()) continue;
        const int index = findRigNode(player.geometry().nodes, it.key().c_str());
        if (index < 0) continue;
        if (!it.value().contains("mesh") || !it.value()["mesh"].is_object())
            continue;
        const auto& mesh = it.value()["mesh"];
        if (mesh.value("shape", std::string()) != "box") continue;
        glm::vec3 meshSize(0.18f), meshOffset(0.0f);
        readRigVec3(mesh, "size", meshSize);
        readRigVec3(mesh, "offset", meshOffset);
        std::vector<std::pair<std::string, float>> weights;
        if (mesh.contains("weights") && mesh["weights"].is_array()) {
            for (const auto& w : mesh["weights"]) {
                if (!w.is_object()) continue;
                const std::string bone = w.value("bone", std::string());
                const float strength = static_cast<float>(
                    w.value("weight", 0.0));
                if (!bone.empty() && std::isfinite(strength) &&
                    strength > 0.0f)
                    weights.emplace_back(bone, strength);
            }
        }
        ensureRigBoundMesh(player, it.key(), index, meshSize, meshOffset,
                           weights);
    }
}

// Apply the socket hierarchy to one loaded player. Called after body-part
// overrides and after damage-layer meshes (those use root-relative node
// translations), and before the first world-transform update.
void applyAvatarBodyRig(Player& player, const std::string& modelPath)
{
    // Keys identify this player's avatar and model. They must follow the player
    // being edited, never whichever avatar happened to load last.
    rigSkinClearPlayer(&player);
    gRigAvatarKey = player.avatarName();
    gRigModelKey = player.renderModelKey();
    std::vector<glm::mat4> originalRest;
    const int converted = reparentBodyPartsToTorso(player, originalRest);
    const std::vector<glm::mat4> reparentedRest = player.geometry().restLocalTransforms;
    const nlohmann::json socketConfig = loadRigSocketJson();
    auto& baseSockets = gRigBaseSockets[rigBaseKey()];

    const int torso = findRigNode(player.geometry().nodes, "torso");
    if (torso >= 0) {
        for (int idx = 0; idx < (int)player.geometry().restLocalTransforms.size(); ++idx) {
            if (idx >= (int)player.geometry().nodes.size()) break;
            const std::string base = playerBodyPartBaseName(player.geometry().nodes[idx].name);
            if (!base.empty()) baseSockets[base] = player.geometry().restLocalTransforms[idx];
        }
        // Apply saved model-level first, then avatar-level sockets so avatar
        // entries win, matching lookupRigSocket precedence.
        const auto applySection = [&](const char* section, const std::string& key) {
            if (key.empty() || !socketConfig.contains(section) ||
                !socketConfig[section].is_object() ||
                !socketConfig[section].contains(key) ||
                !socketConfig[section][key].is_object())
                return;
            const auto& entry = socketConfig[section][key];
            for (auto it = entry.begin(); it != entry.end(); ++it) {
                if (it.key() == "custom_joints") continue;
                const int idx = findRigNode(player.geometry().nodes, it.key().c_str());
                if (idx < 0 || idx >= (int)player.geometry().restLocalTransforms.size())
                    continue;
                RigSocketValue v;
                if (!it.value().is_object()) continue;
                if (readRigVec3(it.value(), "offset", v.offset)) v.present = true;
                if (it.value().contains("quat") &&
                    it.value()["quat"].is_array() &&
                    it.value()["quat"].size() == 4) {
                    v.rotation = glm::normalize(glm::quat(
                        it.value()["quat"][3].get<float>(),
                        it.value()["quat"][0].get<float>(),
                        it.value()["quat"][1].get<float>(),
                        it.value()["quat"][2].get<float>()));
                    v.present = true;
                }
                if (readRigVec3(it.value(), "scale", v.scale)) v.present = true;
                if (!v.present) continue;
                player.geometry().restLocalTransforms[idx] = composeRigSocket(v);
                player.geometry().perfectPoseSkeleton.restLocalTransforms[idx] =
                    player.geometry().restLocalTransforms[idx];
            }
        };
        applySection("models", gRigModelKey);
        applySection("avatars", gRigAvatarKey);
    }
    // Custom joints load before the shared rest/pose sync so every later
    // animation/rig query sees the appended skeleton nodes.
    applyCustomRigJointsFromConfig(player, socketConfig, "models",
                                   gRigModelKey);
    applyCustomRigJointsFromConfig(player, socketConfig, "avatars",
                                   gRigAvatarKey);

    syncPoseSkeletonFromRestLocal(player);
    player.updateModelWorldTransforms();
    if (converted > 0)
        emitRigLayoutEvents(player, originalRest, reparentedRest, converted,
                            socketConfig, modelPath);
}

// ── Live rig editor ───────────────────────────────────────────────
bool playerRigEditorActive() { return gRigEditorActive; }
const std::string& playerRigEditorSelected() { return gRigEditorSelected; }

// The editor acts on the player passed by the command, so its avatar/model
// keys must come from that player, not from the most recent model load.
static void syncRigEditorKeys(const Player& player)
{
    gRigAvatarKey = player.avatarName();
    gRigModelKey = player.renderModelKey();
}

void playerRigEditorToggle(Player& player)
{
    syncRigEditorKeys(player);
    gRigEditorActive = !gRigEditorActive;
    const int torso = findRigNode(player.geometry().nodes, "torso");
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Avatar, StructuredLevel::Important,
        "rig.editor", player.username.empty() ? "local" : player.username,
        "rig editor toggled", 0,
        nlohmann::json{{"active", gRigEditorActive},
                       {"selected", gRigEditorSelected},
                       {"torso", torso >= 0},
                       {"avatar_key", gRigAvatarKey},
                       {"model_key", gRigModelKey}});
    Terminal::instance().addLog(
        std::string("[RIG] editor ") + (gRigEditorActive ? "ON" : "OFF") +
        " selected=" + gRigEditorSelected);
}

void playerRigEditorSelect(Player& player, const std::string& part)
{
    syncRigEditorKeys(player);
    if (!rigPartNameValid(player, part)) {
        Terminal::instance().addLog(
            "[RIG] unknown rig part; rig_editor_print lists available nodes");
        return;
    }
    gRigEditorSelected = part;
    playerRigEditorPrint(player);
}

void playerRigEditorNudge(Player& player, const glm::vec3& delta)
{
    syncRigEditorKeys(player);
    const int idx = findRigNode(player.geometry().nodes, gRigEditorSelected.c_str());
    if (idx < 0 || idx >= (int)player.geometry().restLocalTransforms.size())
        return;
    glm::mat4& socket = player.geometry().restLocalTransforms[idx];
    socket[3] += glm::vec4(delta, 0.0f);
    player.geometry().perfectPoseSkeleton.restLocalTransforms[idx] = socket;
    player.updateModelWorldTransforms();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Avatar, StructuredLevel::Important,
        "rig.socket.edited", player.username.empty() ? "local" : player.username,
        "rig socket moved", 0,
        nlohmann::json{{"part", gRigEditorSelected},
                       {"offset", {socket[3].x, socket[3].y, socket[3].z}},
                       {"delta", {delta.x, delta.y, delta.z}}});
}

void playerRigEditorRotate(Player& player, const glm::vec3& eulerDeg)
{
    syncRigEditorKeys(player);
    const int idx = findRigNode(player.geometry().nodes, gRigEditorSelected.c_str());
    if (idx < 0 || idx >= (int)player.geometry().restLocalTransforms.size())
        return;
    glm::mat4& socket = player.geometry().restLocalTransforms[idx];
    const glm::vec3 pivot = glm::vec3(socket[3]);
    const glm::quat delta = glm::quat(glm::radians(eulerDeg));
    socket = glm::translate(glm::mat4(1.0f), pivot) * glm::mat4_cast(delta) *
             glm::translate(glm::mat4(1.0f), -pivot) * socket;
    player.geometry().perfectPoseSkeleton.restLocalTransforms[idx] = socket;
    player.updateModelWorldTransforms();
    const RigSocketValue value = decomposeRigSocket(socket);
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Avatar, StructuredLevel::Important,
        "rig.socket.edited", player.username.empty() ? "local" : player.username,
        "rig socket rotated", 0,
        nlohmann::json{{"part", gRigEditorSelected},
                       {"quat", {value.rotation.x, value.rotation.y,
                                 value.rotation.z, value.rotation.w}},
                       {"euler_delta", {eulerDeg.x, eulerDeg.y, eulerDeg.z}}});
}

bool playerRigEditorSave(Player& player)
{
    syncRigEditorKeys(player);
    nlohmann::json root = loadRigSocketJson();
    if (!root.is_object())
        root = nlohmann::json::object();
    const bool useModelKey = gRigAvatarKey.empty();
    const std::string& key = useModelKey ? gRigModelKey : gRigAvatarKey;
    if (key.empty()) {
        Terminal::instance().addLog("[RIG] cannot save: no avatar or model key");
        return false;
    }
    const char* section = useModelKey ? "models" : "avatars";
    if (!root.contains(section) || !root[section].is_object())
        root[section] = nlohmann::json::object();
    auto& entry = root[section][key];
    if (!entry.is_object())
        entry = nlohmann::json::object();
    int saved = 0;
    auto writePart = [&](const std::string& partName) {
        if (partName.empty()) return;
        const int idx = findRigNode(player.geometry().nodes, partName.c_str());
        if (idx < 0 || idx >= (int)player.geometry().restLocalTransforms.size())
            return;
        const RigSocketValue v = decomposeRigSocket(player.geometry().restLocalTransforms[idx]);
        entry[partName] = {
            {"offset", {v.offset.x, v.offset.y, v.offset.z}},
            {"quat", {v.rotation.x, v.rotation.y, v.rotation.z, v.rotation.w}},
            {"scale", {v.scale.x, v.scale.y, v.scale.z}}};
        ++saved;
    };
    for (const char* partName : kRigSocketPartNames)
        writePart(partName);
    if (!gRigEditorSelected.empty())
        writePart(gRigEditorSelected);
    std::ofstream out(kRigSocketConfigPath, std::ios::trunc);
    if (!out.is_open()) {
        Terminal::instance().addLog("[RIG] cannot write config/rig-sockets.json");
        return false;
    }
    out << root.dump(2) << "\n";
    out.close();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Avatar, StructuredLevel::Important,
        "rig.socket.saved", player.username.empty() ? "local" : player.username,
        "rig sockets saved", 0,
        nlohmann::json{{"section", section}, {"key", key}, {"parts", saved}});
    Terminal::instance().addLog(
        std::string("[RIG] saved ") + std::to_string(saved) + " sockets to " +
        section + "/" + key);
    return true;
}

void playerRigEditorReset(Player& player)
{
    syncRigEditorKeys(player);
    int restored = 0;
    const auto baseIt = gRigBaseSockets.find(rigBaseKey());
    if (baseIt != gRigBaseSockets.end()) {
        auto restorePart = [&](const std::string& partName) {
            const int idx = findRigNode(player.geometry().nodes, partName.c_str());
            if (idx < 0 || idx >= (int)player.geometry().restLocalTransforms.size())
                return;
            const auto it = baseIt->second.find(partName);
            if (it == baseIt->second.end()) return;
            player.geometry().restLocalTransforms[idx] = it->second;
            player.geometry().perfectPoseSkeleton.restLocalTransforms[idx] = it->second;
            ++restored;
        };
        for (const char* partName : kRigSocketPartNames)
            restorePart(partName);
        if (!gRigEditorSelected.empty())
            restorePart(gRigEditorSelected);
    }
    player.updateModelWorldTransforms();
    Terminal::instance().addLog(
        "[RIG] reset " + std::to_string(restored) + " sockets to model rest");
}

bool playerRigEditorAddJoint(Player& player, const std::string& name,
                             const std::string& parent,
                             const glm::vec3& offset,
                             const glm::vec3& rotationDeg,
                             std::string& error)
{
    syncRigEditorKeys(player);
    if (name.empty() || name.size() > 48 || name == "custom_joints") {
        error = "invalid_joint_name";
        return false;
    }
    for (char c : name)
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_' && c != '-') {
            error = "invalid_joint_name";
            return false;
        }
    if (!std::isfinite(offset.x) || !std::isfinite(offset.y) ||
        !std::isfinite(offset.z) || !std::isfinite(rotationDeg.x) ||
        !std::isfinite(rotationDeg.y) || !std::isfinite(rotationDeg.z)) {
        error = "invalid_joint_transform";
        return false;
    }
    if (findRigNode(player.geometry().nodes, parent.c_str()) < 0) {
        error = "parent_not_found";
        return false;
    }
    if (findRigNode(player.geometry().nodes, name.c_str()) >= 0) {
        error = "joint_exists";
        return false;
    }
    const bool useModelKey = gRigAvatarKey.empty();
    const std::string& key = useModelKey ? gRigModelKey : gRigAvatarKey;
    if (key.empty()) {
        error = "no_avatar_or_model_key";
        return false;
    }
    const int index = ensureCustomRigJoint(player, name, parent, offset,
                                           rotationDeg);
    if (index < 0) {
        error = "skeleton_capacity";
        return false;
    }
    nlohmann::json root = loadRigSocketJson();
    if (!root.is_object()) root = nlohmann::json::object();
    const char* section = useModelKey ? "models" : "avatars";
    if (!root.contains(section) || !root[section].is_object())
        root[section] = nlohmann::json::object();
    auto& entry = root[section][key];
    if (!entry.is_object()) entry = nlohmann::json::object();
    if (!entry.contains("custom_joints") ||
        !entry["custom_joints"].is_object())
        entry["custom_joints"] = nlohmann::json::object();
    entry["custom_joints"][name] = {
        {"parent", parent},
        {"offset", {offset.x, offset.y, offset.z}},
        {"rotation", {rotationDeg.x, rotationDeg.y, rotationDeg.z}}};
    std::ofstream out(kRigSocketConfigPath, std::ios::trunc);
    if (!out.is_open()) {
        error = "config_write_failed";
        return false;
    }
    out << root.dump(2) << "\n";
    out.close();
    gRigEditorSelected = name;
    player.updateModelWorldTransforms();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Avatar, StructuredLevel::Important,
        "rig.joint.created", player.username.empty() ? "local" : player.username,
        "custom rig joint created and persisted", 0,
        nlohmann::json{{"name", name}, {"parent", parent},
                       {"offset", {offset.x, offset.y, offset.z}},
                       {"rotation", {rotationDeg.x, rotationDeg.y,
                                     rotationDeg.z}},
                       {"node_index", index},
                       {"total_nodes", player.geometry().nodes.size()},
                       {"section", section}, {"key", key}});
    Terminal::instance().addLog(
        "[RIG] created joint " + name + " parent=" + parent +
        " node=" + std::to_string(index));
    return true;
}

static bool writeRigSocketConfig(const nlohmann::json& root)
{
    std::ofstream out(kRigSocketConfigPath, std::ios::trunc);
    if (!out.is_open()) return false;
    out << root.dump(2) << "\n";
    out.flush();
    return out.good();
}

static nlohmann::json& ensureCustomJointConfigEntry(
    nlohmann::json& root, const char* section, const std::string& key,
    const std::string& name, const Player& player, int nodeIndex)
{
    if (!root.is_object()) root = nlohmann::json::object();
    if (!root.contains(section) || !root[section].is_object())
        root[section] = nlohmann::json::object();
    if (!root[section].contains(key) || !root[section][key].is_object())
        root[section][key] = nlohmann::json::object();
    auto& entry = root[section][key];
    if (!entry.contains("custom_joints") ||
        !entry["custom_joints"].is_object())
        entry["custom_joints"] = nlohmann::json::object();
    auto& joints = entry["custom_joints"];
    if (!joints.contains(name) || !joints[name].is_object()) {
        const RigSocketValue v = nodeIndex >= 0 &&
                nodeIndex < (int)player.geometry().restLocalTransforms.size()
            ? decomposeRigSocket(player.geometry().restLocalTransforms[(size_t)nodeIndex])
            : RigSocketValue{};
        const int parentIndex = nodeIndex >= 0 &&
                nodeIndex < (int)player.geometry().nodes.size()
            ? player.geometry().nodes[(size_t)nodeIndex].parent : -1;
        const std::string parentName = parentIndex >= 0 &&
                parentIndex < (int)player.geometry().nodes.size()
            ? player.geometry().nodes[(size_t)parentIndex].name : std::string("torso");
        joints[name] = {
            {"parent", parentName},
            {"offset", {v.offset.x, v.offset.y, v.offset.z}},
            {"rotation", {0.0f, 0.0f, 0.0f}}};
    }
    return joints[name];
}

bool playerRigEditorReparentJoint(Player& player, const std::string& name,
                                  const std::string& parent,
                                  std::string& error)
{
    syncRigEditorKeys(player);
    const int childIndex = findRigNode(player.geometry().nodes, name.c_str());
    const int parentIndex = findRigNode(player.geometry().nodes, parent.c_str());
    if (childIndex < 0) { error = "joint_not_found"; return false; }
    if (parentIndex < 0) { error = "parent_not_found"; return false; }
    if (parentIndex == childIndex) { error = "parent_is_self"; return false; }
    for (int walk = parentIndex, guard = 0; walk >= 0 && guard++ < 128;
         walk = walk < (int)player.geometry().nodes.size() ? player.geometry().nodes[(size_t)walk].parent : -1) {
        if (walk == childIndex) {
            error = "parent_cycle";
            return false;
        }
    }
    const int oldParentIndex = player.geometry().nodes[(size_t)childIndex].parent;
    const std::string oldParent = oldParentIndex >= 0 &&
            oldParentIndex < (int)player.geometry().nodes.size()
        ? player.geometry().nodes[(size_t)oldParentIndex].name : std::string();
    auto reparentNodeList = [&](std::vector<TransformNode>& nodes) {
        if (oldParentIndex >= 0 && oldParentIndex < (int)nodes.size()) {
            auto& siblings = nodes[(size_t)oldParentIndex].children;
            siblings.erase(std::remove(siblings.begin(), siblings.end(),
                                       childIndex), siblings.end());
        }
        nodes[(size_t)childIndex].parent = parentIndex;
        auto& nextSiblings = nodes[(size_t)parentIndex].children;
        if (std::find(nextSiblings.begin(), nextSiblings.end(), childIndex) ==
            nextSiblings.end())
            nextSiblings.push_back(childIndex);
    };
    reparentNodeList(player.geometry().nodes);
    reparentNodeList(player.geometry().perfectPoseSkeleton.nodes);
    const bool useModelKey = gRigAvatarKey.empty();
    const std::string& key = useModelKey ? gRigModelKey : gRigAvatarKey;
    if (key.empty()) { error = "no_avatar_or_model_key"; return false; }
    nlohmann::json root = loadRigSocketJson();
    auto& joint = ensureCustomJointConfigEntry(
        root, useModelKey ? "models" : "avatars", key, name, player,
        childIndex);
    joint["parent"] = parent;
    if (!writeRigSocketConfig(root)) {
        error = "config_write_failed";
        return false;
    }
    player.updateModelWorldTransforms();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Avatar, StructuredLevel::Important,
        "rig.joint.reparented", player.username.empty() ? "local" : player.username,
        "custom rig joint hierarchy parent updated", 0,
        nlohmann::json{{"name", name}, {"old_parent", oldParent},
                       {"parent", parent}, {"node_index", childIndex},
                       {"section", useModelKey ? "models" : "avatars"},
                       {"key", key}});
    Terminal::instance().addLog(
        "[RIG] reparented " + name + " -> " + parent);
    return true;
}

static bool bindJointMeshInternal(
    Player& player, const std::string& name, const std::string& shape,
    const glm::vec3& size, const glm::vec3& offset,
    const std::vector<std::pair<std::string, float>>& requestedWeights,
    std::string& error)
{
    syncRigEditorKeys(player);
    const int index = findRigNode(player.geometry().nodes, name.c_str());
    if (index < 0) { error = "joint_not_found"; return false; }
    if (shape != "box") { error = "unsupported_shape"; return false; }
    if (!std::isfinite(size.x) || !std::isfinite(size.y) ||
        !std::isfinite(size.z) || !std::isfinite(offset.x) ||
        !std::isfinite(offset.y) || !std::isfinite(offset.z) ||
        size.x <= 0.0f || size.y <= 0.0f || size.z <= 0.0f) {
        error = "invalid_mesh_transform";
        return false;
    }
    std::vector<std::pair<std::string, float>> weights;
    for (const auto& item : requestedWeights) {
        if (findRigNode(player.geometry().nodes, item.first.c_str()) < 0) {
            error = "weight_bone_not_found:" + item.first;
            return false;
        }
        if (!std::isfinite(item.second) || item.second <= 0.0f) {
            error = "invalid_weight_strength";
            return false;
        }
        const bool duplicate = std::any_of(
            weights.begin(), weights.end(),
            [&](const auto& w) { return w.first == item.first; });
        if (!duplicate) weights.push_back(item);
    }
    if (requestedWeights.size() == 1 &&
        requestedWeights[0].first == name &&
        std::fabs(requestedWeights[0].second - 1.0f) < 0.0001f)
        weights.clear();
    if (!weights.empty() && weights.size() < 2) {
        error = "weighted_binding_needs_two_bones";
        return false;
    }
    if (weights.size() > 4) { error = "weighted_binding_max_four_bones"; return false; }
    const int boundIndex = ensureRigBoundMesh(player, name, index, size,
                                               offset, weights);
    if (boundIndex < 0) { error = "mesh_bind_failed"; return false; }
    const bool useModelKey = gRigAvatarKey.empty();
    const std::string& key = useModelKey ? gRigModelKey : gRigAvatarKey;
    if (key.empty()) { error = "no_avatar_or_model_key"; return false; }
    nlohmann::json root = loadRigSocketJson();
    auto& joint = ensureCustomJointConfigEntry(
        root, useModelKey ? "models" : "avatars", key, name, player, index);
    joint["mesh"] = {{"shape", "box"},
                     {"size", {size.x, size.y, size.z}},
                     {"offset", {offset.x, offset.y, offset.z}},
                     {"binding", weights.size() >= 2
                                      ? "linear_blend_multi_joint"
                                      : "rigid_single_joint_weight_1"}};
    const RigSkinBinding* active = rigSkinFind(&player, name);
    nlohmann::json weightsJson = nlohmann::json::array();
    if (!weights.empty() && active != nullptr) {
        joint["mesh"]["skinning_axis"] = active->axis;
        for (const auto& w : weights) {
            joint["mesh"]["weights"].push_back(
                {{"bone", w.first}, {"weight", w.second}});
            weightsJson.push_back({{"bone", w.first}, {"weight", w.second}});
        }
    }
    if (!writeRigSocketConfig(root)) {
        error = "config_write_failed";
        return false;
    }
    player.updateModelWorldTransforms();
    const std::string bindingName = weights.size() >= 2
        ? "linear_blend_multi_joint" : "rigid_single_joint_weight_1";
    nlohmann::json event{
        {"name", name}, {"node_index", index},
        {"shape", shape},
        {"size", {size.x, size.y, size.z}},
        {"offset", {offset.x, offset.y, offset.z}},
        {"binding", bindingName},
        {"weighted", weights.size() >= 2},
        {"bone_count", weights.empty() ? 1 : (int)weights.size()},
        {"weights", weightsJson},
        {"mesh_vertices", player.geometry().physicalBody.extraPartMeshes.empty()
             ? 0u : (unsigned)player.geometry().physicalBody.extraPartMeshes
                         [(size_t)boundIndex].verts.size()},
        {"extra_part_count", player.geometry().physicalBody.extraParts.size()},
        {"section", useModelKey ? "models" : "avatars"},
        {"key", key}};
    if (weights.size() >= 2 && active != nullptr)
        event["skinning_axis"] = active->axis;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Avatar, StructuredLevel::Important,
        "rig.joint.mesh_bound", player.username.empty() ? "local" : player.username,
        weights.size() >= 2
            ? "mesh bound with weighted multi-joint skinning"
            : "mesh bound rigidly to custom rig joint",
        0, event);
    Terminal::instance().addLog(
        std::string("[RIG] bound ") +
        (weights.size() >= 2 ? "weighted" : "rigid") + " box mesh to " + name);
    return true;
}

bool playerRigEditorBindJointMesh(Player& player, const std::string& name,
                                  const std::string& shape,
                                  const glm::vec3& size,
                                  const glm::vec3& offset,
                                  std::string& error)
{
    return bindJointMeshInternal(player, name, shape, size, offset, {}, error);
}

bool playerRigEditorBindJointMeshWeighted(
    Player& player, const std::string& name, const std::string& shape,
    const glm::vec3& size, const glm::vec3& offset,
    const std::vector<std::pair<std::string, float>>& weights,
    std::string& error)
{
    return bindJointMeshInternal(player, name, shape, size, offset, weights,
                                 error);
}

bool playerRigEditorClearJointMesh(Player& player, const std::string& name,
                                   std::string& error)
{
    syncRigEditorKeys(player);
    const int index = findRigNode(player.geometry().nodes, name.c_str());
    if (index < 0) { error = "joint_not_found"; return false; }
    removeRigBoundMesh(player, name);
    const bool useModelKey = gRigAvatarKey.empty();
    const std::string& key = useModelKey ? gRigModelKey : gRigAvatarKey;
    if (key.empty()) { error = "no_avatar_or_model_key"; return false; }
    nlohmann::json root = loadRigSocketJson();
    auto& joint = ensureCustomJointConfigEntry(
        root, useModelKey ? "models" : "avatars", key, name, player, index);
    joint.erase("mesh");
    if (!writeRigSocketConfig(root)) {
        error = "config_write_failed";
        return false;
    }
    player.updateModelWorldTransforms();
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Avatar, StructuredLevel::Important,
        "rig.joint.mesh_cleared", player.username.empty() ? "local" : player.username,
        "custom rig joint mesh binding cleared", 0,
        nlohmann::json{{"name", name}, {"node_index", index},
                       {"section", useModelKey ? "models" : "avatars"},
                       {"key", key}});
    return true;
}

void playerRigEditorProbe(Player& player, const std::string& name)
{
    syncRigEditorKeys(player);
    player.updateModelWorldTransforms();
    const int index = findRigNode(player.geometry().nodes, name.c_str());
    if (index < 0) {
        Terminal::instance().addLog("[RIG] probe unknown node " + name);
        return;
    }
    const TransformNode& node = player.geometry().perfectPoseSkeleton.nodes[(size_t)index];
    const int parentIndex = node.parent;
    const std::string parentName = parentIndex >= 0 &&
            parentIndex < (int)player.geometry().nodes.size()
        ? player.geometry().nodes[(size_t)parentIndex].name : std::string();
    const glm::vec3 worldPos = glm::vec3(node.worldTransform[3]);
    const glm::vec3 localOffset = index < (int)player.geometry().restLocalTransforms.size()
        ? glm::vec3(player.geometry().restLocalTransforms[(size_t)index][3]) : glm::vec3(0.0f);
    const std::string& meshName = name;
    bool hasMesh = false;
    int meshVerts = 0;
    glm::vec3 meshWorldCenter(0.0f);
    glm::vec3 meshWorldMin(0.0f), meshWorldMax(0.0f);
    const RigSkinBinding* skinBinding = rigSkinFind(&player, meshName);
    for (size_t i = 0; i < player.geometry().physicalBody.extraParts.size(); ++i) {
        if (player.geometry().physicalBody.extraParts[i].name != meshName) continue;
        hasMesh = true;
        if (i < player.geometry().physicalBody.extraPartMeshes.size()) {
            const Mesh& mesh = player.geometry().physicalBody.extraPartMeshes[i];
            meshVerts = (int)mesh.verts.size();
            if (!mesh.verts.empty()) {
                if (skinBinding) {
                    const std::vector<RigSkinnedVertex> skinned =
                        skinRigBindingMesh(player, *skinBinding, mesh);
                    if (!skinned.empty()) {
                        bool first = true;
                        for (const RigSkinnedVertex& v : skinned) {
                            meshWorldCenter += v.pos;
                            if (first) {
                                meshWorldMin = meshWorldMax = v.pos;
                                first = false;
                            } else {
                                meshWorldMin = glm::min(meshWorldMin, v.pos);
                                meshWorldMax = glm::max(meshWorldMax, v.pos);
                            }
                        }
                        meshWorldCenter /= (float)skinned.size();
                    }
                } else {
                    glm::vec3 localCenter(0.0f);
                    for (const Vertex& v : mesh.verts) localCenter += v.pos;
                    localCenter /= (float)mesh.verts.size();
                    meshWorldCenter = glm::vec3(
                        player.geometry().physicalBody.extraParts[i].worldTransform *
                        glm::vec4(localCenter, 1.0f));
                    bool first = true;
                    for (const Vertex& v : mesh.verts) {
                        const glm::vec3 world = glm::vec3(
                            player.geometry().physicalBody.extraParts[i].worldTransform *
                            glm::vec4(v.pos, 1.0f));
                        if (first) {
                            meshWorldMin = meshWorldMax = world;
                            first = false;
                        } else {
                            meshWorldMin = glm::min(meshWorldMin, world);
                            meshWorldMax = glm::max(meshWorldMax, world);
                        }
                    }
                }
            }
        }
        break;
    }
    nlohmann::json skinBones = nlohmann::json::array();
    if (skinBinding) {
        for (const std::string& bone : skinBinding->bones)
            skinBones.push_back(bone);
    }
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Avatar, StructuredLevel::Important,
        "rig.pose.sample", player.username.empty() ? "local" : player.username,
        "custom rig joint live pose and bound mesh sample", 0,
        nlohmann::json{{"name", name}, {"node_index", index},
                       {"parent", parentName}, {"parent_index", parentIndex},
                       {"local_offset", {localOffset.x, localOffset.y, localOffset.z}},
                       {"world_position", {worldPos.x, worldPos.y, worldPos.z}},
                       {"has_mesh", hasMesh}, {"mesh_name", hasMesh ? meshName : ""},
                       {"mesh_vertices", meshVerts},
                       {"skinning", skinBinding
                            ? "linear_blend_multi_joint"
                            : "rigid_single_joint_weight_1"},
                       {"skin_bone_count", skinBinding
                            ? (int)skinBinding->bones.size() : 1},
                       {"skin_bones", skinBones},
                       {"skin_axis", skinBinding ? skinBinding->axis : -1},
                       {"mesh_center_world", {meshWorldCenter.x,
                                              meshWorldCenter.y,
                                              meshWorldCenter.z}},
                       {"mesh_world_min", {meshWorldMin.x, meshWorldMin.y,
                                           meshWorldMin.z}},
                       {"mesh_world_max", {meshWorldMax.x, meshWorldMax.y,
                                           meshWorldMax.z}}});
    char line[256];
    std::snprintf(line, sizeof(line),
                  "[RIG] probe %s node=%d parent=%s world=(%.3f %.3f %.3f) mesh=%s verts=%d",
                  name.c_str(), index, parentName.c_str(), worldPos.x,
                  worldPos.y, worldPos.z, hasMesh ? meshName.c_str() : "-",
                  meshVerts);
    Terminal::instance().addLog(line);
}

void playerRigEditorPrint(const Player& player)
{
    syncRigEditorKeys(player);
    const int torso = findRigNode(player.geometry().nodes, "torso");
    Terminal::instance().addLog(
        std::string("[RIG] active=") + (gRigEditorActive ? "1" : "0") +
        " avatar=" + (gRigAvatarKey.empty() ? "-" : gRigAvatarKey) +
        " model=" + (gRigModelKey.empty() ? "-" : gRigModelKey) +
        " selected=" + gRigEditorSelected);
    for (const char* partName : kRigSocketPartNames) {
        const int idx = findRigNode(player.geometry().nodes, partName);
        if (idx < 0 || idx >= (int)player.geometry().restLocalTransforms.size())
            continue;
        const RigSocketValue v = decomposeRigSocket(player.geometry().restLocalTransforms[idx]);
        char buf[256];
        snprintf(buf, sizeof(buf),
                 "  %-8s parent=%d offset=(%.3f %.3f %.3f) quat=(%.3f %.3f %.3f %.3f)%s",
                 partName, player.geometry().nodes[idx].parent, v.offset.x, v.offset.y,
                 v.offset.z, v.rotation.x, v.rotation.y, v.rotation.z,
                 v.rotation.w, (gRigEditorSelected == partName) ? "  <" : "");
        Terminal::instance().addLog(buf);
    }
    if (torso >= 0)
        Terminal::instance().addLog(
            "[RIG] torso children=" +
            std::to_string(player.geometry().nodes[torso].children.size()) +
            " (expect 5)");
}

// Node-local collision triangles and render meshes per body part. The triangles
// stay node-local; part.worldTransform (set by updateModelWorldTransforms)
// places them in the world for both the renderer and the collision owner.
// buildRenderMeshes must be false on a headless actor: appendNodeRenderMesh
// resolves a GL texture and requires a context.
static void buildBodyPartCollidersFromModel(const tinygltf::Model& model, Player& player,
                                            bool buildRenderMeshes)
{
    for (int i = 0; i < (int)model.nodes.size(); ++i)
    {
        const std::string name = playerBodyPartBaseName(player.geometry().nodes[i].name);
        if (!isPlayerBodyPart(name))
            continue;

        Collider collider;
        collider.name = name;
        appendNodeCollider(model, i, collider);
        player.geometry().bodyColliders.push_back(collider);

        BodyPart part;
        part.name = name;
        part.nodeIndex = i;
        part.collider = collider;
        player.geometry().bodyParts.push_back(part);

        PhysicalBodyPart physicalPart;
        physicalPart.name = name;
        physicalPart.nodeIndex = i;
        physicalPart.collider = collider;
        player.geometry().physicalBody.parts.push_back(physicalPart);

        size_t renderVerts = 0;
        if (buildRenderMeshes)
        {
            Mesh bodyMesh;
            appendNodeRenderMesh(model, i, bodyMesh);
            renderVerts = bodyMesh.verts.size();
            player.geometry().bodyPartMeshes.push_back(bodyMesh);
            player.geometry().physicalBody.partMeshes.push_back(bodyMesh);
        }

        Debug::log(
            Debug::Category::GLB,
            "[PLAYER GLB] body collider=%s localTriangles=%zu localVerts=%zu localMin=(%.2f %.2f %.2f) localMax=(%.2f %.2f %.2f)\n",
            collider.name.c_str(),
            collider.triangles.size(),
            renderVerts,
            collider.localMin.x, collider.localMin.y, collider.localMin.z,
            collider.localMax.x, collider.localMax.y, collider.localMax.z
        );
    }

    buildExtraRenderPartsFromModel(model, gAvatarRigExtraNodes,
                                   player.geometry().physicalBody.extraParts,
                                   player.geometry().physicalBody.extraPartMeshes,
                                   player.geometry().nodes, buildRenderMeshes);
    // Expose every remaining mesh node (arbitrary names, additional nested
    // parts, non-humanoid rigs) as a render/physical extra part so the editor
    // and owner-part binding can see actual GLB geometry, not only six names.
    appendGenericRenderParts(model, player.geometry().nodes, player.geometry().physicalBody.parts,
                             player.geometry().physicalBody.extraParts,
                             player.geometry().physicalBody.extraPartMeshes,
                             buildRenderMeshes);
}

bool Player::loadModel(const char* path)
{
    const std::string resolvedPath = resolveAssetPath(path);
    // A new model starts with raw GLB UVs; avatar atlas application marks the
    // upload identity again after it rewrites UVs.
    avatarAtlasUvs = false;
    auto& cache = playerModelCache();
    const std::string cacheKey = playerModelCacheKey(resolvedPath);

    // Fast path: reuse the parsed immutable GLB data. The cache stores the
    // pristine skeleton as read from the file (pre-override); per-avatar
    // body-part overrides are applied fresh on this player's copy, so shared
    // cache entries never leak mutable per-player state.
    auto cacheIt = cache.find(cacheKey);
    if (cacheIt != cache.end() && cacheIt->second.valid)
    {
        const CachedPlayerModel& cached = cacheIt->second;
        copyCachedModelIntoPlayer(cached, *this);
        setRenderModelKeyFromPath(cacheKey);

        // Apply body part config overrides from config/bodyparts.json + avatar overrides
        applyBodypartConfigOverrides(geometry().restLocalTransforms, geometry().nodes, gAvatarUseModelTransforms);
        for (int i = 0; i < (int)geometry().restLocalTransforms.size(); ++i) {
            geometry().perfectPoseSkeleton.restLocalTransforms[i] = geometry().restLocalTransforms[i];
            geometry().nodes[i].localTransform = geometry().restLocalTransforms[i];
            geometry().perfectPoseSkeleton.nodes[i].localTransform = geometry().restLocalTransforms[i];
        }

        updateModelWorldTransforms();
        buildPlayerPartLayerMeshes(*this);
        applyAvatarBodyRig(*this, resolvedPath);
        printf("[AVATAR CACHE] model=%s result=hit\n", resolvedPath.c_str());
        return modelLoaded;
    }

    geometry().renderMesh = loadGLB(path);
    modelLoaded = !geometry().renderMesh.verts.empty();

    tinygltf::TinyGLTF loader;
    tinygltf::Model model;
    std::string err;
    std::string warn;
    bool ok = loader.LoadBinaryFromFile(&model, &err, &warn, resolvedPath);

    if (!warn.empty()) printf("[PLAYER GLB WARNING] %s\n", warn.c_str());
    if (!err.empty()) printf("[PLAYER GLB ERROR] %s\n", err.c_str());
    if (!ok)
    {
        printf("[PLAYER GLB ERROR] failed hierarchy load %s\n", resolvedPath.c_str());
        return modelLoaded;
    }

    if (gAvatarCanonicalizePlayerModel &&
        !normalizePlayerModelTransforms(model, resolvedPath)) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Avatar, StructuredLevel::Important,
            "avatar.model.normalized-node", modelSourceSignature(resolvedPath),
            "canonicalization rejected; preserving authored model", 0,
            {{"model_path", resolvedPath}, {"result", "fallback_authored"}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    buildNodeHierarchyFromModel(model, *this);

    // ── Snapshot pristine (pre-override) skeleton + mesh data ─────────
    // Body-part overrides mutate restLocalTransforms/nodes per avatar, so
    // they must be re-applied on every load, not baked into the cache.
    CachedPlayerModel cached;
    cached.renderMesh = geometry().renderMesh;
    cached.nodes = geometry().nodes;
    cached.restLocalTransforms = geometry().restLocalTransforms;
    cached.perfectPose = geometry().perfectPoseSkeleton;
    cached.valid = true;

    // Apply body part config overrides from config/bodyparts.json + avatar overrides
    applyBodypartConfigOverrides(geometry().restLocalTransforms, geometry().nodes, gAvatarUseModelTransforms);
    syncPoseSkeletonFromRestLocal(*this);

    buildBodyPartCollidersFromModel(model, *this, /*buildRenderMeshes=*/true);
    buildPlayerPartLayerMeshes(*this);
    // The rig editor and render uploads key on the resolved model identity, so
    // set it before applying sockets.
    setRenderModelKeyFromPath(cacheKey);
    applyAvatarBodyRig(*this, resolvedPath);

    // Publish the full immutable parse result into the cache.
    cached.bodyColliders = geometry().bodyColliders;
    cached.bodyParts = geometry().bodyParts;
    cached.bodyPartMeshes = geometry().bodyPartMeshes;
    cached.extraParts = geometry().physicalBody.extraParts;
    cached.extraPartMeshes = geometry().physicalBody.extraPartMeshes;
    cache[cacheKey] = std::move(cached);
    printf("[AVATAR CACHE] model=%s result=miss (skeleton)\n", resolvedPath.c_str());

    updateModelWorldTransforms();
    printf("[PLAYER GLB] hierarchy nodes=%zu bodyColliders=%zu root=plrOrigin expected\n",
           geometry().nodes.size(), geometry().bodyColliders.size());
    return modelLoaded;
}

bool Player::loadModelColliders(const char* path)
{
    const std::string resolvedPath = resolveAssetPath(path);
    auto& cache = playerModelCache();
    const std::string cacheKey = playerModelCacheKey(resolvedPath);

    // Reuse an already-parsed model when a client has cached it. The cache
    // holds the pristine skeleton; overrides are re-applied per actor.
    auto cacheIt = cache.find(cacheKey);
    if (cacheIt != cache.end() && cacheIt->second.valid)
    {
        copyCachedModelIntoPlayer(cacheIt->second, *this);
        setRenderModelKeyFromPath(cacheKey);
        applyBodypartConfigOverrides(geometry().restLocalTransforms, geometry().nodes, gAvatarUseModelTransforms);
        syncPoseSkeletonFromRestLocal(*this);
        applyAvatarBodyRig(*this, resolvedPath);
        return !geometry().physicalBody.parts.empty() || !geometry().physicalBody.extraParts.empty();
    }

    tinygltf::TinyGLTF loader;
    tinygltf::Model model;
    std::string err;
    std::string warn;
    if (!loader.LoadBinaryFromFile(&model, &err, &warn, resolvedPath))
    {
        Debug::warn(Debug::Category::GLB,
            "[PLAYER GLB HEADLESS] failed to load %s: %s\n",
            resolvedPath.c_str(), err.c_str());
        return false;
    }

    if (gAvatarCanonicalizePlayerModel &&
        !normalizePlayerModelTransforms(model, resolvedPath)) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Avatar, StructuredLevel::Important,
            "avatar.model.normalized-node", modelSourceSignature(resolvedPath),
            "canonicalization rejected; preserving authored collider model", 0,
            {{"model_path", resolvedPath}, {"result", "fallback_authored"}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    buildNodeHierarchyFromModel(model, *this);
    applyBodypartConfigOverrides(geometry().restLocalTransforms, geometry().nodes, gAvatarUseModelTransforms);
    syncPoseSkeletonFromRestLocal(*this);
    buildBodyPartCollidersFromModel(model, *this, /*buildRenderMeshes=*/false);
    setRenderModelKeyFromPath(cacheKey);
    applyAvatarBodyRig(*this, resolvedPath);

    // Do not publish into the shared cache: this actor has no GL render mesh,
    // and a cache entry with an empty render mesh would break later client loads.
    return !geometry().physicalBody.parts.empty() || !geometry().physicalBody.extraParts.empty();
}

bool Player::loadCharacter(const std::string& characterName)
{
    const CharacterManifest* manifest = CharacterRegistry::instance().get(characterName);
    if (!manifest)
    {
        printf("[PLAYER] character '%s' not found in registry, trying DefaultGuy\n", characterName.c_str());
        manifest = CharacterRegistry::instance().get("DefaultGuy");
        if (!manifest)
        {
            printf("[PLAYER] DefaultGuy not found either, using hardcoded path\n");
            return loadModel("assets/entity/player/default/mimita-char-no-animations-v4.glb");
        }
    }

    std::string glbPath = "Characters/" + characterName + "/" + manifest->model;
    printf("[PLAYER] loading character '%s' from %s\n", characterName.c_str(), glbPath.c_str());
    bool ok = loadModel(glbPath.c_str());
    if (!ok)
    {
        printf("[PLAYER] failed to load character GLB, trying DefaultGuy\n");
        const CharacterManifest* fallback = CharacterRegistry::instance().get("DefaultGuy");
        if (fallback && fallback->name != characterName)
        {
            std::string fallbackPath = "Characters/" + fallback->name + "/" + fallback->model;
            return loadModel(fallbackPath.c_str());
        }
        return loadModel("assets/entity/player/default/mimita-char-no-animations-v4.glb");
    }

    mCharacterName = characterName;

    // Update physics capsule from manifest
    PLAYER_RADIUS = manifest->capsule.radius;
    PLAYER_HEIGHT = manifest->capsule.height;

    printf("[PLAYER] character '%s' loaded: capsule=(%.2f, %.2f) camera=(%.2f, %.2f, %.2f)\n",
           characterName.c_str(),
           manifest->capsule.radius, manifest->capsule.height,
           manifest->camera.distance, manifest->camera.height, manifest->camera.shoulderOffset);
    return true;
}

void Player::ensureCharacterLoaded()
{
    if (modelLoaded || mLazyLoadRequested)
        return;
    mLazyLoadRequested = true;
    printf("[PLAYER] lazy-loading character '%s'\n", mCharacterName.c_str());
    loadCharacter(mCharacterName);
}

// ── Threaded model load ──────────────────────────────────────────

static void buildPlayerDataFromModel(PendingPlayerModel* d, const tinygltf::Model& model)
{
    d->nodes.resize(model.nodes.size());
    d->restLocalTransforms.resize(model.nodes.size(), glm::mat4(1.0f));
    d->perfectPose.nodes.clear();
    d->perfectPose.nodes.resize(model.nodes.size());
    d->perfectPose.restLocalTransforms.clear();
    d->perfectPose.restLocalTransforms.resize(model.nodes.size(), glm::mat4(1.0f));

    for (int i = 0; i < (int)model.nodes.size(); ++i)
    {
        const tinygltf::Node& gltfNode = model.nodes[i];
        TransformNode& node = d->nodes[i];
        node.name = gltfNode.name;
        node.localTransform = nodeMatrix(gltfNode);
        d->restLocalTransforms[i] = node.localTransform;
        node.worldTransform = node.localTransform;
        node.children = gltfNode.children;

        TransformNode& poseNode = d->perfectPose.nodes[i];
        poseNode.name = gltfNode.name;
        poseNode.localTransform = node.localTransform;
        poseNode.worldTransform = node.worldTransform;
        poseNode.children = node.children;
        d->perfectPose.restLocalTransforms[i] = node.localTransform;

        for (int child : gltfNode.children)
            if (child >= 0 && child < (int)d->nodes.size())
            {
                d->nodes[child].parent = i;
                d->perfectPose.nodes[child].parent = i;
            }
    }

    for (int i = 0; i < (int)model.nodes.size(); ++i)
    {
        const std::string name = playerBodyPartBaseName(d->nodes[i].name);
        if (!isPlayerBodyPart(name))
            continue;

        Collider collider;
        collider.name = name;
        appendNodeCollider(model, i, collider);
        d->bodyColliders.push_back(collider);

        BodyPart part;
        part.name = name;
        part.nodeIndex = i;
        part.collider = collider;
        d->bodyParts.push_back(part);

        PhysicalBodyPart physicalPart;
        physicalPart.name = name;
        physicalPart.nodeIndex = i;
        physicalPart.collider = collider;
        d->physicalBodyData.parts.push_back(physicalPart);

        Mesh bodyMesh;
        appendNodeRenderMesh(model, i, bodyMesh);
        d->bodyPartMeshes.push_back(bodyMesh);
        d->physicalBodyData.partMeshes.push_back(bodyMesh);
    }

    buildExtraRenderPartsFromModel(model, d->rigExtraNodes,
                                   d->physicalBodyData.extraParts,
                                   d->physicalBodyData.extraPartMeshes,
                                   d->nodes, true);
    appendGenericRenderParts(model, d->nodes, d->physicalBodyData.parts,
                             d->physicalBodyData.extraParts,
                             d->physicalBodyData.extraPartMeshes, true);
}

static void modelLoadThreadFunc(PendingPlayerModel* d)
{
    tinygltf::TinyGLTF loader;
    tinygltf::Model model;
    std::string err, warn;

    std::error_code pathEc;
    if (d->resolvedPath.empty() || !std::filesystem::exists(d->resolvedPath, pathEc)) {
        d->error = d->resolvedPath.empty() ? "resolved_path_empty"
                                           : "resolved_path_missing";
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Avatar, StructuredLevel::Important,
            "player.model.load.invalid-path", d->path,
            "refused async player model load: resolved model path is unusable", 0,
            {{"condition", d->error},
             {"expected", "existing .glb file"},
             {"actual", d->resolvedPath},
             {"owner", "modelLoadThreadFunc"},
             {"suggestion",
              "resolveAssetPath did not yield an existing .glb; check the caller "
              "model path and asset root, then fall back to the default player model"}},
            __FILE__, __LINE__, __FUNCTION__);
        d->ready = true;
        return;
    }

    bool ok = loader.LoadBinaryFromFile(&model, &err, &warn, d->resolvedPath);
    if (!warn.empty()) printf("[PLAYER GLB WARNING] %s\n", warn.c_str());
    if (!err.empty()) printf("[PLAYER GLB ERROR] %s\n", err.c_str());
    if (!ok) {
        d->error = err.empty() ? "LoadBinaryFromFile failed" : err;
        printf("[PLAYER GLB ERROR] failed async load %s reason=%s\n",
               d->path.c_str(), d->error.c_str());
        d->ready = true;
        return;
    }

    if (d->canonicalizePlayerModel &&
        !normalizePlayerModelTransforms(model, d->resolvedPath)) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Avatar, StructuredLevel::Important,
            "avatar.model.normalized-node", modelSourceSignature(d->resolvedPath),
            "canonicalization rejected; preserving authored async model", 0,
            {{"model_path", d->resolvedPath}, {"result", "fallback_authored"}},
            __FILE__, __LINE__, __FUNCTION__);
    }

    d->loadOk = true;
    d->glbDir = std::filesystem::path(d->resolvedPath).parent_path().string();
    d->images = std::move(model.images);
    d->imageCount = (int)d->images.size();

    buildPlayerDataFromModel(d, model);
    d->ready = true;
}

void Player::requestModelLoad(const std::string& filepath)
{
    if (modelLoaded) return;
    if (mPendingModel) return;

    if (filepath.empty()) {
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Avatar, StructuredLevel::Important,
            "player.model.load.invalid-path", username,
            "refused async player model load: empty model path", 0,
            {{"condition", "model_path_empty"},
             {"expected", "non-empty asset path"},
             {"actual", ""},
             {"owner", "Player::requestModelLoad"},
             {"player", username},
             {"suggestion",
              "caller passed an empty model path; verify avatar.json playerModel/"
              "model manifest and fall back to "
              "assets/entity/player/default/mimita-char-no-animations-v4.glb"}},
            __FILE__, __LINE__, __FUNCTION__);
        return;
    }

    auto data = std::make_shared<PendingPlayerModel>();
    data->path = filepath;
    data->resolvedPath = resolveAssetPath(filepath);
    if (!gAvatarBodypartOverrides.is_null())
        data->bodypartOverrides = gAvatarBodypartOverrides;
    data->useModelTransforms = gAvatarUseModelTransforms;
    data->canonicalizePlayerModel = gAvatarCanonicalizePlayerModel;
    data->rigExtraNodes = gAvatarRigExtraNodes;
    data->renderModelKey = playerModelCacheKey(data->resolvedPath);

    mPendingModel = data;

    // Must run on the GL thread before the model job calls appendNodeRenderMesh.
    getOpaqueWhiteTexture();
    // Capture the owning shared_ptr, not a raw pointer. The detached job must keep
    // PendingPlayerModel alive even if this Player is destroyed while the load is in
    // flight (e.g. actor/scene churn on server join). A raw pointer here was a
    // use-after-free: modelLoadThreadFunc read freed d->resolvedPath and crashed in
    // tinygltf's UTF8ToWchar with an ACCESS_VIOLATION on a garbage path pointer.
    mimita::game::runDetached([data] { modelLoadThreadFunc(data.get()); },
                              "player-model-load");
}

static std::uint32_t uploadPlayerTexture(const tinygltf::Image& image)
{
    if (image.image.empty() || image.width <= 0 || image.height <= 0)
        return 0;
    if (image.component < 1 || image.component > 4)
        return 0;

    std::uint32_t tex = 0;
    tex = mimita::game::genTexture();
    if (!tex) return 0;
    r::bindTexture(r::TextureTarget::Texture2D, tex);

    r::PixelFormat srcFormat = r::PixelFormat::RGBA;
    if (image.component == 1) srcFormat = r::PixelFormat::Red;
    else if (image.component == 2) srcFormat = r::PixelFormat::RG;
    else if (image.component == 3) srcFormat = r::PixelFormat::RGB;

    r::pixelStorei(r::PixelStoreParameter::UnpackAlignment, 1);
    r::texImage2D(r::TextureTarget::Texture2D, 0, r::TextureFormat::RGBA,
                  image.width, image.height, 0, srcFormat,
                  r::PixelType::UnsignedByte, image.image.data());
    r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::WrapS,
                     r::TextureValue::Repeat);
    r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::WrapT,
                     r::TextureValue::Repeat);
    r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::MinFilter,
                     r::TextureValue::LinearMipmapLinear);
    r::texParameteri(r::TextureTarget::Texture2D, r::TextureParameter::MagFilter,
                     r::TextureValue::Linear);
    r::generateMipmap(r::TextureTarget::Texture2D);
    r::pixelStorei(r::PixelStoreParameter::UnpackAlignment, 4);

    return tex;
}

void Player::finalizeModelIfReady()
{
    if (!mPendingModel || modelLoaded) return;
    if (!mPendingModel->ready.load()) return;

    PendingPlayerModel* d = mPendingModel.get();
    if (!d->loadOk) {
        const std::string failedPath = d->path;
        const std::string reason = d->error.empty() ? "unknown model load failure" : d->error;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Avatar, StructuredLevel::Important,
            "player.model.load.failed", failedPath,
            "async player model load failed", 0,
            {{"model_path", failedPath},
             {"resolved_path", d->resolvedPath},
             {"reason", reason},
             {"player", username}},
            __FILE__, __LINE__, __FUNCTION__);
        mPendingModel.reset();
        static constexpr const char* kDefaultPlayerModel =
            "assets/entity/player/default/mimita-char-no-animations-v4.glb";
        if (failedPath != kDefaultPlayerModel)
            requestModelLoad(kDefaultPlayerModel);
        return;
    }

    // Upload textures to GL (must be on main thread)
    std::vector<std::uint32_t> texIds;
    texIds.reserve(d->images.size());
    for (const auto& img : d->images) {
        std::uint32_t t = uploadPlayerTexture(img);
        texIds.push_back(t);
    }

    // Build combined renderMesh from body part meshes
    {
        Mesh combined;
        size_t offset = 0;
        for (const auto& bpm : d->bodyPartMeshes) {
            combined.verts.insert(combined.verts.end(), bpm.verts.begin(), bpm.verts.end());
            for (const auto& batch : bpm.batches) {
                Mesh::Batch cb = batch;
                cb.first += offset;
                combined.batches.push_back(cb);
            }
            offset += bpm.verts.size();
        }
        geometry().renderMesh = std::move(combined);
    }

    // Assign all data to Player
    geometry().nodes = std::move(d->nodes);
    geometry().restLocalTransforms = std::move(d->restLocalTransforms);
    geometry().bodyColliders = std::move(d->bodyColliders);
    geometry().bodyParts = std::move(d->bodyParts);
    geometry().bodyPartMeshes = std::move(d->bodyPartMeshes);
    geometry().perfectPoseSkeleton = std::move(d->perfectPose);
    geometry().physicalBody = std::move(d->physicalBodyData);
    buildPlayerPartLayerMeshes(*this);

    if (geometry().physicalBody.parts.empty())
    {
        static constexpr const char* kDefaultPlayerModel =
            "assets/entity/player/default/mimita-char-no-animations-v4.glb";
        const std::string failedPath = d->path;
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Avatar, StructuredLevel::Important,
            "player.model.empty-body", failedPath,
            "async player model produced no body parts", 0,
            {{"model_path", failedPath},
             {"player", username},
             {"fallback", failedPath != kDefaultPlayerModel}},
            __FILE__, __LINE__, __FUNCTION__);
        mPendingModel.reset();
        if (failedPath != kDefaultPlayerModel)
            requestModelLoad(kDefaultPlayerModel);
        return;
    }

    // Assign texture IDs to body part mesh batches (overwrite any existing)
    int tidx = 0;
    for (Mesh& bpm : geometry().bodyPartMeshes) {
        for (auto& batch : bpm.batches) {
            if (tidx < (int)texIds.size()) {
                batch.texture = texIds[tidx++];
            }
        }
    }
    for (Mesh& bpm : geometry().physicalBody.partMeshes) {
        for (auto& batch : bpm.batches) {
            if (tidx < (int)texIds.size()) {
                batch.texture = texIds[tidx++];
            }
        }
    }
    for (Mesh& bpm : geometry().physicalBody.extraPartMeshes) {
        for (auto& batch : bpm.batches) {
            if (tidx < (int)texIds.size()) {
                batch.texture = texIds[tidx++];
            }
        }
    }

    // Restore bodypart overrides from saved state (in case global was overwritten)
    if (!d->bodypartOverrides.is_null() && !d->useModelTransforms)
        gAvatarBodypartOverrides = d->bodypartOverrides;
    gAvatarUseModelTransforms = d->useModelTransforms;

    // Apply bodypart config overrides
    applyBodypartConfigOverrides(geometry().restLocalTransforms, geometry().nodes, gAvatarUseModelTransforms);
    for (int i = 0; i < (int)geometry().restLocalTransforms.size(); ++i) {
        geometry().perfectPoseSkeleton.restLocalTransforms[i] = geometry().restLocalTransforms[i];
        geometry().nodes[i].localTransform = geometry().restLocalTransforms[i];
        geometry().perfectPoseSkeleton.nodes[i].localTransform = geometry().restLocalTransforms[i];
    }

    updateModelWorldTransforms();
    modelLoaded = true;
    avatarAtlasUvs = false;
    setRenderModelKeyFromPath(d->renderModelKey);
    applyAvatarBodyRig(*this, d->resolvedPath.empty() ? d->path : d->resolvedPath);

    // Avatar application can happen before this async model finishes. Complete
    // the per-player atlas, body overrides, and cosmetics at the ready boundary
    // so joining never requires avatar.reload.
    if (avatarInstance)
        AvatarSystem::instance().finalizeAvatarForPlayer(*this);

    printf("[PLAYER] async model loaded: path=%s nodes=%zu bodyParts=%zu textures=%d\n",
           d->path.c_str(), geometry().nodes.size(), geometry().bodyParts.size(), (int)texIds.size());
    mPendingModel.reset();
}
