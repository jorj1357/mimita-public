#include "physics/collision-primitives.h"
#include "map/map-boolean-geometry.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <functional>
#include <limits>
#include <unordered_map>

#include <nlohmann/json.hpp>

#include "impact/boolean-mesh.h"
#include "map/map-authored-geometry.h"

namespace {

using json = nlohmann::json;

// Same placement convention as map-authored-geometry.cpp (translation + Z,Y,X
// Euler order; primitive size is already baked into metre-space leaf vertices).
glm::mat4 authoredBooleanBlockPlacement(const AuthoredBlock& block)
{
    const glm::mat4 translate =
        glm::translate(glm::mat4(1.0f), block.position);
    const glm::mat4 rotateZ = glm::rotate(
        glm::mat4(1.0f), glm::radians(block.rotationEuler.z),
        glm::vec3(0.0f, 0.0f, 1.0f));
    const glm::mat4 rotateY = glm::rotate(
        glm::mat4(1.0f), glm::radians(block.rotationEuler.y),
        glm::vec3(0.0f, 1.0f, 0.0f));
    const glm::mat4 rotateX = glm::rotate(
        glm::mat4(1.0f), glm::radians(block.rotationEuler.x),
        glm::vec3(1.0f, 0.0f, 0.0f));
    return translate * rotateZ * rotateY * rotateX;
}

constexpr uint32_t kBooleanFormatVersion = 1;
constexpr uint32_t kBooleanGeneratorVersion = 1;
constexpr float kDefaultChordErrorM = 0.02f;
constexpr int kMinSphereSegments = 24;
constexpr int kMaxSphereSegments = 64;
constexpr uint32_t kMaxBooleanNodes = 64;
constexpr uint32_t kMaxBooleanDepth = 16;
constexpr uint32_t kMaxBooleanTriangles = 60000;

struct Node
{
    std::string kind; // box, sphere, subtract, union
    int left = -1;
    int right = -1;
    glm::vec3 size{1.0f};
    float radius = 1.0f;
    int segments = 32;
    std::string material;
    glm::mat4 transform{1.0f};
};

struct ParsedSource
{
    int root = -1;
    std::vector<Node> nodes;
    float chordErrorM = kDefaultChordErrorM;
};

struct ParsedDocument
{
    ParsedSource source;
    MapBooleanBakedMesh baked;
};

uint64_t fnv1aBytes(uint64_t hash, const void* data, size_t size)
{
    const auto* bytes = static_cast<const unsigned char*>(data);
    for (size_t i = 0; i < size; ++i)
    {
        hash ^= static_cast<uint64_t>(bytes[i]);
        hash *= 1099511628211ull;
    }
    return hash;
}

template <typename T>
uint64_t hashPod(uint64_t hash, const T& value)
{
    return fnv1aBytes(hash, &value, sizeof(T));
}

uint64_t hashString(uint64_t hash, const std::string& value)
{
    const uint64_t size = static_cast<uint64_t>(value.size());
    hash = hashPod(hash, size);
    return fnv1aBytes(hash, value.data(), value.size());
}

glm::vec3 finiteVec3(const glm::vec3& v, const glm::vec3& fallback)
{
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z)
        ? v : fallback;
}

void appendMatrixJson(json& out, const glm::mat4& matrix)
{
    out = json::array();
    for (int col = 0; col < 4; ++col)
        for (int row = 0; row < 4; ++row)
            out.push_back(matrix[col][row]);
}

glm::mat4 readMatrixJson(const json& value)
{
    glm::mat4 matrix(1.0f);
    if (!value.is_array() || value.size() < 16)
        return matrix;
    for (int col = 0; col < 4; ++col)
        for (int row = 0; row < 4; ++row)
        {
            const float f = value[static_cast<size_t>(col * 4 + row)].get<float>();
            matrix[col][row] = std::isfinite(f) ? f : (col == row ? 1.0f : 0.0f);
        }
    return matrix;
}

bool finiteMatrix(const glm::mat4& m)
{
    for (int c = 0; c < 4; ++c)
        for (int r = 0; r < 4; ++r)
            if (!std::isfinite(m[c][r]))
                return false;
    return true;
}

json nodeToJson(const Node& node)
{
    json result{{"kind", node.kind}};
    if (node.kind == "box")
    {
        result["size"] = {node.size.x, node.size.y, node.size.z};
    }
    else if (node.kind == "sphere")
    {
        result["radius"] = node.radius;
        result["segments"] = node.segments;
    }
    else
    {
        result["left"] = node.left;
        result["right"] = node.right;
    }
    result["material"] = node.material;
    appendMatrixJson(result["transform"], node.transform);
    return result;
}

bool parseNodeJson(const json& value, Node& node, std::string& error)
{
    if (!value.is_object())
    {
        error = "boolean_node_not_object";
        return false;
    }
    node.kind = value.value("kind", std::string{});
    if (node.kind == "box")
    {
        if (value.contains("size") && value["size"].is_array() &&
            value["size"].size() >= 3)
        {
            node.size = glm::vec3(value["size"][0].get<float>(),
                                  value["size"][1].get<float>(),
                                  value["size"][2].get<float>());
        }
        if (!std::isfinite(node.size.x) || !std::isfinite(node.size.y) ||
            !std::isfinite(node.size.z) || node.size.x <= 0.0f ||
            node.size.y <= 0.0f || node.size.z <= 0.0f)
        {
            error = "invalid_box_size";
            return false;
        }
    }
    else if (node.kind == "sphere")
    {
        node.radius = value.value("radius", 0.0f);
        node.segments = std::clamp(value.value("segments", 32),
                                   kMinSphereSegments, kMaxSphereSegments);
        if (!std::isfinite(node.radius) || node.radius <= 0.0f)
        {
            error = "invalid_sphere_radius";
            return false;
        }
    }
    else if (node.kind == "subtract" || node.kind == "union")
    {
        node.left = value.value("left", -1);
        node.right = value.value("right", -1);
    }
    else
    {
        error = "unsupported_boolean_node";
        return false;
    }
    node.material = value.value("material", std::string{});
    if (value.contains("transform"))
        node.transform = readMatrixJson(value["transform"]);
    if (!finiteMatrix(node.transform))
    {
        error = "non_finite_node_transform";
        return false;
    }
    return true;
}

json sourceToJson(const ParsedSource& source)
{
    json root{
        {"format", kBooleanFormatVersion},
        {"generator", kBooleanGeneratorVersion},
        {"chord_error_m", source.chordErrorM},
        {"root", source.root},
        {"nodes", json::array()},
    };
    for (const Node& node : source.nodes)
        root["nodes"].push_back(nodeToJson(node));
    return root;
}

bool parseSourceFromJson(const json& root, ParsedSource& source,
                         std::string& error)
{
    const uint32_t format = root.value("format", 0u);
    const uint32_t generator = root.value("generator", 0u);
    if (format != kBooleanFormatVersion)
    {
        error = "unsupported_boolean_format";
        return false;
    }
    if (generator > kBooleanGeneratorVersion || generator == 0u)
    {
        error = "unsupported_boolean_generator";
        return false;
    }
    source.chordErrorM = root.value("chord_error_m", kDefaultChordErrorM);
    if (!(source.chordErrorM > 0.0f) || !std::isfinite(source.chordErrorM))
        source.chordErrorM = kDefaultChordErrorM;
    if (!root.contains("nodes") || !root["nodes"].is_array())
    {
        error = "boolean_nodes_missing";
        return false;
    }
    if (root["nodes"].empty() || root["nodes"].size() > kMaxBooleanNodes)
    {
        error = "boolean_node_limit";
        return false;
    }
    source.nodes.clear();
    source.nodes.reserve(root["nodes"].size());
    for (const json& item : root["nodes"])
    {
        Node node;
        if (!parseNodeJson(item, node, error))
            return false;
        source.nodes.push_back(std::move(node));
    }
    source.root = root.value("root", -1);
    if (source.root < 0 ||
        source.root >= static_cast<int>(source.nodes.size()))
    {
        error = "boolean_root_invalid";
        return false;
    }
    // Validate child references and cycles before evaluation.
    std::vector<uint8_t> mark(source.nodes.size(), 0);
    std::function<bool(int, uint32_t)> visit = [&](int id, uint32_t depth) {
        if (id < 0 || id >= static_cast<int>(source.nodes.size()))
        {
            error = "boolean_child_invalid";
            return false;
        }
        if (depth > kMaxBooleanDepth)
        {
            error = "boolean_depth_limit";
            return false;
        }
        if (mark[static_cast<size_t>(id)] == 1)
        {
            error = "boolean_cycle";
            return false;
        }
        if (mark[static_cast<size_t>(id)] == 2)
            return true;
        mark[static_cast<size_t>(id)] = 1;
        const Node& node = source.nodes[static_cast<size_t>(id)];
        if (node.kind == "subtract" || node.kind == "union")
        {
            if (!visit(node.left, depth + 1) || !visit(node.right, depth + 1))
                return false;
        }
        mark[static_cast<size_t>(id)] = 2;
        return true;
    };
    if (!visit(source.root, 0))
        return false;
    return true;
}

bool parseDocument(const std::string& text, ParsedDocument& out,
                   std::string& error)
{
    const json root = json::parse(text, nullptr, false);
    if (root.is_discarded() || !root.is_object())
    {
        error = "boolean_json_invalid";
        return false;
    }
    if (!parseSourceFromJson(root, out.source, error))
        return false;
    if (!root.contains("baked") || !root["baked"].is_object())
    {
        error = "boolean_baked_missing";
        return false;
    }
    const json& baked = root["baked"];
    const uint32_t format = baked.value("format", 0u);
    const uint32_t generator = baked.value("generator", 0u);
    if (format != kBooleanFormatVersion)
    {
        error = "unsupported_boolean_baked_format";
        return false;
    }
    if (generator > kBooleanGeneratorVersion || generator == 0u)
    {
        error = "unsupported_boolean_baked_generator";
        return false;
    }
    out.baked.sourceHash = baked.value("source_hash", 0ull);
    out.baked.meshHash = baked.value("mesh_hash", 0ull);
    out.baked.volume = baked.value("volume", 0.0f);
    if (baked.contains("materials") && baked["materials"].is_array())
    {
        for (const json& item : baked["materials"])
            out.baked.materials.push_back(item.is_string()
                ? item.get<std::string>() : std::string{});
    }
    if (!baked.contains("vertices") || !baked["vertices"].is_array() ||
        !baked.contains("indices") || !baked["indices"].is_array())
    {
        error = "boolean_baked_mesh_missing";
        return false;
    }
    out.baked.vertices.reserve(baked["vertices"].size());
    for (const json& item : baked["vertices"])
    {
        if (!item.is_array() || item.size() < 9)
        {
            error = "boolean_baked_vertex_invalid";
            return false;
        }
        MapBooleanBakedVertex vertex;
        vertex.position = glm::vec3(item[0].get<float>(),
                                    item[1].get<float>(),
                                    item[2].get<float>());
        vertex.normal = glm::vec3(item[3].get<float>(),
                                  item[4].get<float>(),
                                  item[5].get<float>());
        vertex.uv = glm::vec2(item[6].get<float>(), item[7].get<float>());
        vertex.material = item[8].get<uint32_t>();
        if (!std::isfinite(vertex.position.x) ||
            !std::isfinite(vertex.position.y) ||
            !std::isfinite(vertex.position.z) ||
            !std::isfinite(vertex.normal.x) ||
            !std::isfinite(vertex.normal.y) ||
            !std::isfinite(vertex.normal.z) ||
            !std::isfinite(vertex.uv.x) || !std::isfinite(vertex.uv.y) ||
            vertex.material >= out.baked.materials.size())
        {
            error = "boolean_baked_vertex_non_finite";
            return false;
        }
        const float normalLength = glm::length(vertex.normal);
        if (normalLength <= 1e-8f)
        {
            error = "boolean_baked_normal_invalid";
            return false;
        }
        // Keep stored unit normals bit-stable across save/load; normalize only
        // when an external editor left a clearly non-unit vector.
        if (normalLength < 0.99f || normalLength > 1.01f)
            vertex.normal /= normalLength;
        out.baked.vertices.push_back(vertex);
    }
    out.baked.indices.reserve(baked["indices"].size());
    for (const json& item : baked["indices"])
    {
        if (!item.is_number_unsigned() && !item.is_number_integer())
        {
            error = "boolean_baked_index_invalid";
            return false;
        }
        const uint64_t index = item.get<uint64_t>();
        if (index >= out.baked.vertices.size())
        {
            error = "boolean_baked_index_out_of_range";
            return false;
        }
        out.baked.indices.push_back(static_cast<uint32_t>(index));
    }
    if (out.baked.indices.size() < 3 ||
        (out.baked.indices.size() % 3) != 0 ||
        out.baked.indices.size() / 3 > kMaxBooleanTriangles)
    {
        error = "boolean_baked_triangle_limit";
        return false;
    }
    return true;
}

uint64_t computeSourceHash(const ParsedSource& source)
{
    const std::string text = sourceToJson(source).dump();
    uint64_t hash = 1469598103934665603ull;
    hash = hashString(hash, text);
    return hash;
}

int64_t quantizeHashFloat(float value, double scale)
{
    return static_cast<int64_t>(std::llround(
        static_cast<double>(value) * scale));
}

uint64_t computeMeshHash(const MapBooleanBakedMesh& baked)
{
    uint64_t hash = 1469598103934665603ull;
    for (const std::string& material : baked.materials)
        hash = hashString(hash, material);
    hash = hashPod(hash, static_cast<uint64_t>(baked.vertices.size()));
    for (const MapBooleanBakedVertex& v : baked.vertices)
    {
        // Quantized at 1e-5 (positions/UVs) and 1e-4 (unit normals) so JSON
        // float round-trips and harmless renormalization do not invalidate a
        // valid cache; real geometry edits still change the hash.
        hash = hashPod(hash, quantizeHashFloat(v.position.x, 100000.0));
        hash = hashPod(hash, quantizeHashFloat(v.position.y, 100000.0));
        hash = hashPod(hash, quantizeHashFloat(v.position.z, 100000.0));
        hash = hashPod(hash, quantizeHashFloat(v.normal.x, 10000.0));
        hash = hashPod(hash, quantizeHashFloat(v.normal.y, 10000.0));
        hash = hashPod(hash, quantizeHashFloat(v.normal.z, 10000.0));
        hash = hashPod(hash, quantizeHashFloat(v.uv.x, 100000.0));
        hash = hashPod(hash, quantizeHashFloat(v.uv.y, 100000.0));
        hash = hashPod(hash, v.material);
    }
    hash = hashPod(hash, static_cast<uint64_t>(baked.indices.size()));
    for (uint32_t index : baked.indices)
        hash = hashPod(hash, index);
    return hash;
}

std::string serializedDocument(const ParsedSource& source,
                               const MapBooleanBakedMesh& baked)
{
    json root = sourceToJson(source);
    json bakedJson{
        {"format", kBooleanFormatVersion},
        {"generator", kBooleanGeneratorVersion},
        {"source_hash", baked.sourceHash},
        {"mesh_hash", baked.meshHash},
        {"volume", baked.volume},
        {"materials", baked.materials},
        {"vertices", json::array()},
        {"indices", json::array()},
    };
    for (const MapBooleanBakedVertex& v : baked.vertices)
    {
        bakedJson["vertices"].push_back(json::array({
            v.position.x, v.position.y, v.position.z,
            v.normal.x, v.normal.y, v.normal.z,
            v.uv.x, v.uv.y, v.material}));
    }
    for (uint32_t index : baked.indices)
        bakedJson["indices"].push_back(index);
    root["baked"] = std::move(bakedJson);
    return root.dump();
}

void transformMesh(MimitaImpact::BooleanMesh& mesh, const glm::mat4& matrix)
{
    if (!finiteMatrix(matrix))
        return;
    const glm::mat3 normalMatrix =
        glm::transpose(glm::inverse(glm::mat3(matrix)));
    for (MimitaImpact::BooleanMeshVertex& v : mesh.vertices)
    {
        v.position = glm::vec3(matrix * glm::vec4(v.position, 1.0f));
        const glm::vec3 transformed = normalMatrix * v.normal;
        const float len = glm::length(transformed);
        v.normal = len > 1e-8f ? transformed / len : v.normal;
    }
}

bool appendSubtree(const AuthoredBlock& block, const glm::mat4& extraTransform,
                   ParsedSource& target, int& rootId, std::string& error)
{
    if (block.shape == "boolean")
    {
        ParsedDocument doc;
        if (!parseDocument(block.booleanData, doc, error))
            return false;
        const int offset = static_cast<int>(target.nodes.size());
        if (target.nodes.size() + doc.source.nodes.size() > kMaxBooleanNodes)
        {
            error = "boolean_node_limit";
            return false;
        }
        std::vector<int> remap(doc.source.nodes.size(), -1);
        for (size_t i = 0; i < doc.source.nodes.size(); ++i)
            remap[i] = offset + static_cast<int>(i);
        for (size_t i = 0; i < doc.source.nodes.size(); ++i)
        {
            Node node = doc.source.nodes[i];
            if (node.kind == "subtract" || node.kind == "union")
            {
                node.left = node.left >= 0 &&
                            static_cast<size_t>(node.left) < remap.size()
                    ? remap[static_cast<size_t>(node.left)] : -1;
                node.right = node.right >= 0 &&
                             static_cast<size_t>(node.right) < remap.size()
                    ? remap[static_cast<size_t>(node.right)] : -1;
            }
            target.nodes.push_back(std::move(node));
        }
        if (doc.source.root < 0 ||
            static_cast<size_t>(doc.source.root) >= remap.size())
        {
            error = "boolean_operand_root_invalid";
            return false;
        }
        rootId = remap[static_cast<size_t>(doc.source.root)];
        target.nodes[static_cast<size_t>(rootId)].transform =
            extraTransform *
            target.nodes[static_cast<size_t>(rootId)].transform;
        return finiteMatrix(target.nodes[static_cast<size_t>(rootId)].transform);
    }

    if (block.shape != "box" && block.shape != "sphere")
    {
        error = "unsupported_boolean_operand_shape";
        return false;
    }
    if (target.nodes.size() >= kMaxBooleanNodes)
    {
        error = "boolean_node_limit";
        return false;
    }
    Node node;
    node.kind = block.shape;
    node.material = block.material;
    node.transform = extraTransform;
    if (block.shape == "box")
    {
        node.size = glm::abs(block.size);
        if (!std::isfinite(node.size.x) || !std::isfinite(node.size.y) ||
            !std::isfinite(node.size.z) || node.size.x <= 0.0f ||
            node.size.y <= 0.0f || node.size.z <= 0.0f)
        {
            error = "invalid_box_size";
            return false;
        }
    }
    else
    {
        node.radius = glm::abs(block.size.x);
        if (!std::isfinite(node.radius) || node.radius <= 0.0f)
        {
            error = "invalid_sphere_radius";
            return false;
        }
        node.segments = std::clamp(
            block.segments > 0 ? block.segments : 32,
            kMinSphereSegments, kMaxSphereSegments);
    }
    rootId = static_cast<int>(target.nodes.size());
    target.nodes.push_back(std::move(node));
    return true;
}

bool evaluateNode(const ParsedSource& source, int nodeId, uint32_t depth,
                  MimitaImpact::BooleanMesh& out, std::string& error,
                  uint32_t& outputTriangles)
{
    if (depth > kMaxBooleanDepth)
    {
        error = "boolean_depth_limit";
        return false;
    }
    if (nodeId < 0 ||
        nodeId >= static_cast<int>(source.nodes.size()))
    {
        error = "boolean_child_invalid";
        return false;
    }
    const Node& node = source.nodes[static_cast<size_t>(nodeId)];
    if (node.kind == "box")
    {
        out = MimitaImpact::buildBooleanBoxMeshSize(
            node.size, static_cast<uint32_t>(nodeId + 1));
        if (out.empty())
        {
            error = "boolean_box_build_failed";
            return false;
        }
    }
    else if (node.kind == "sphere")
    {
        out = MimitaImpact::buildBooleanSphereMesh(
            node.radius, node.segments, static_cast<uint32_t>(nodeId + 1));
        if (out.empty())
        {
            error = "boolean_sphere_build_failed";
            return false;
        }
    }
    else
    {
        MimitaImpact::BooleanMesh left;
        MimitaImpact::BooleanMesh right;
        if (!evaluateNode(source, node.left, depth + 1, left, error,
                          outputTriangles) ||
            !evaluateNode(source, node.right, depth + 1, right, error,
                          outputTriangles))
            return false;
        const MimitaImpact::BooleanOperation operation =
            node.kind == "union" ? MimitaImpact::BooleanOperation::Union
                                 : MimitaImpact::BooleanOperation::Subtract;
        MimitaImpact::BooleanApplyResult result =
            MimitaImpact::booleanApply(left, right, operation);
        if (!result.success)
        {
            error = result.message.empty() ? "boolean_failed" : result.message;
            if (result.error == MimitaImpact::BooleanError::EmptyResult)
                error = "boolean_empty_result";
            else if (result.error == MimitaImpact::BooleanError::NotManifold)
                error = "boolean_not_manifold";
            return false;
        }
        if (operation == MimitaImpact::BooleanOperation::Subtract &&
            !result.changed)
        {
            error = "boolean_no_change";
            return false;
        }
        out = std::move(result.mesh);
    }
    transformMesh(out, node.transform);
    if (out.triangleCount() > kMaxBooleanTriangles)
    {
        error = "boolean_triangle_limit";
        return false;
    }
    outputTriangles = static_cast<uint32_t>(out.triangleCount());
    return !out.empty();
}

uint32_t maxDepthOf(const ParsedSource& source, int id, uint32_t depth)
{
    if (id < 0 || id >= static_cast<int>(source.nodes.size()))
        return depth;
    const Node& node = source.nodes[static_cast<size_t>(id)];
    if (node.kind != "subtract" && node.kind != "union")
        return depth + 1;
    return std::max(maxDepthOf(source, node.left, depth + 1),
                    maxDepthOf(source, node.right, depth + 1));
}

} // namespace

bool mapBooleanBuildPart(const AuthoredBlock& base,
                         const AuthoredBlock& operand,
                         const std::string& operation,
                         AuthoredBlock& out,
                         MapBooleanStats* stats,
                         std::string& error)
{
    const auto started = std::chrono::steady_clock::now();
    error.clear();
    if (operation != "subtract" && operation != "union")
    {
        error = "unknown_boolean_operation";
        return false;
    }
    if (base.id.empty() || operand.id.empty() || base.id == operand.id)
    {
        error = "invalid_boolean_operands";
        return false;
    }
    if (!std::isfinite(base.position.x) || !std::isfinite(base.position.y) ||
        !std::isfinite(base.position.z) ||
        !std::isfinite(base.rotationEuler.x) ||
        !std::isfinite(base.rotationEuler.y) ||
        !std::isfinite(base.rotationEuler.z) ||
        !std::isfinite(operand.position.x) ||
        !std::isfinite(operand.position.y) ||
        !std::isfinite(operand.position.z) ||
        !std::isfinite(operand.rotationEuler.x) ||
        !std::isfinite(operand.rotationEuler.y) ||
        !std::isfinite(operand.rotationEuler.z))
    {
        error = "non_finite_operand_transform";
        return false;
    }

    ParsedSource source;
    source.chordErrorM = kDefaultChordErrorM;
    int baseNode = -1;
    int operandNode = -1;
    if (!appendSubtree(base, glm::mat4(1.0f), source, baseNode, error))
        return false;
    const glm::mat4 basePlacement = authoredBooleanBlockPlacement(base);
    const glm::mat4 operandPlacement = authoredBooleanBlockPlacement(operand);
    const glm::mat4 relativeOperand =
        glm::inverse(basePlacement) * operandPlacement;
    if (!finiteMatrix(relativeOperand))
    {
        error = "non_finite_relative_transform";
        return false;
    }
    if (!appendSubtree(operand, relativeOperand, source, operandNode, error))
        return false;
    if (source.nodes.size() + 1 > kMaxBooleanNodes)
    {
        error = "boolean_node_limit";
        return false;
    }
    Node root;
    root.kind = operation;
    root.left = baseNode;
    root.right = operandNode;
    root.material = base.material;
    root.transform = glm::mat4(1.0f);
    source.root = static_cast<int>(source.nodes.size());
    source.nodes.push_back(std::move(root));
    const uint32_t depth = maxDepthOf(source, source.root, 0);
    if (depth > kMaxBooleanDepth)
    {
        error = "boolean_depth_limit";
        return false;
    }

    MimitaImpact::BooleanMesh resultMesh;
    uint32_t outputTriangles = 0;
    if (!evaluateNode(source, source.root, 0, resultMesh, error,
                      outputTriangles))
        return false;
    if (resultMesh.empty())
    {
        error = "boolean_empty_result";
        return false;
    }
    if (resultMesh.triangleCount() > kMaxBooleanTriangles)
    {
        error = "boolean_triangle_limit";
        return false;
    }
    std::string validation;
    if (MimitaImpact::booleanValidate(resultMesh, &validation) !=
        MimitaImpact::BooleanError::None)
    {
        error = validation.empty() ? "boolean_result_invalid" : validation;
        return false;
    }

    MapBooleanBakedMesh baked;
    baked.materials.resize(source.nodes.size() + 1);
    for (size_t i = 0; i < source.nodes.size(); ++i)
        baked.materials[i + 1] = source.nodes[i].material;
    baked.sourceHash = computeSourceHash(source);
    baked.volume = 0.0f;
    baked.vertices.reserve(resultMesh.vertices.size());
    for (const MimitaImpact::BooleanMeshVertex& v : resultMesh.vertices)
    {
        MapBooleanBakedVertex outVertex;
        outVertex.position = v.position;
        outVertex.normal = v.normal;
        outVertex.uv = v.uv;
        outVertex.material = std::min<uint32_t>(
            v.materialId, static_cast<uint32_t>(baked.materials.size() - 1));
        baked.vertices.push_back(outVertex);
    }
    baked.indices = resultMesh.indices;
    baked.meshHash = computeMeshHash(baked);

    // Compute signed volume from the validated closed result.
    double volume = 0.0;
    for (size_t i = 0; i + 2 < baked.indices.size(); i += 3)
    {
        const glm::vec3 a =
            baked.vertices[baked.indices[i]].position;
        const glm::vec3 b =
            baked.vertices[baked.indices[i + 1]].position;
        const glm::vec3 c =
            baked.vertices[baked.indices[i + 2]].position;
        volume += static_cast<double>(glm::dot(a, glm::cross(b, c))) / 6.0;
    }
    baked.volume = static_cast<float>(std::fabs(volume));

    glm::vec3 boundsMin(std::numeric_limits<float>::max());
    glm::vec3 boundsMax(std::numeric_limits<float>::lowest());
    for (const MapBooleanBakedVertex& v : baked.vertices)
    {
        boundsMin = glm::min(boundsMin, v.position);
        boundsMax = glm::max(boundsMax, v.position);
    }
    const glm::vec3 boundsSize = glm::max(glm::vec3(0.05f),
                                          boundsMax - boundsMin);

    out = AuthoredBlock{};
    out.id.clear();
    out.shape = "boolean";
    out.position = base.position;
    out.rotationEuler = base.rotationEuler;
    out.size = boundsSize;
    out.material = base.material;
    out.materialPreset = base.materialPreset;
    out.color = base.color;
    out.opacity = base.opacity;
    out.uvScale = base.uvScale;
    out.collision = base.collision;
    out.anchored = base.anchored;
    out.density = base.density;
    out.friction = base.friction;
    out.restitution = base.restitution;
    out.massOverride = base.massOverride;
    out.enabled = true;
    out.visible = true;
    out.name = base.name;
    out.tags = base.tags;
    out.booleanData = serializedDocument(source, baked);

    if (stats)
    {
        stats->operation = operation;
        stats->inputTriangles = static_cast<uint32_t>(
            source.nodes[static_cast<size_t>(baseNode)].kind == "box" ? 12 : 0);
        stats->operandTriangles = 0;
        stats->outputTriangles = static_cast<uint32_t>(resultMesh.triangleCount());
        stats->nodeCount = static_cast<uint32_t>(source.nodes.size());
        stats->depth = depth;
        stats->volume = baked.volume;
        stats->sourceHash = baked.sourceHash;
        stats->meshHash = baked.meshHash;
        stats->elapsedMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - started).count();
    }
    return true;
}

bool mapBooleanExtractBaked(const AuthoredBlock& block,
                            MapBooleanBakedMesh& out,
                            std::string& error)
{
    error.clear();
    out = MapBooleanBakedMesh{};
    if (block.shape != "boolean")
    {
        error = "not_boolean_block";
        return false;
    }
    if (block.booleanData.empty())
    {
        error = "boolean_data_missing";
        return false;
    }
    ParsedDocument doc;
    if (!parseDocument(block.booleanData, doc, error))
        return false;
    const uint64_t actualSourceHash = computeSourceHash(doc.source);
    if (doc.baked.sourceHash != actualSourceHash)
    {
        error = "boolean_source_hash_mismatch";
        return false;
    }
    const uint64_t actualMeshHash = computeMeshHash(doc.baked);
    if (doc.baked.meshHash != actualMeshHash)
    {
        error = "boolean_baked_mesh_hash_mismatch";
        return false;
    }
    out = std::move(doc.baked);
    return true;
}

bool mapBooleanTriangles(const AuthoredBlock& block,
                         std::vector<CollisionTriangle>& out,
                         std::string& error)
{
    out.clear();
    MapBooleanBakedMesh baked;
    if (!mapBooleanExtractBaked(block, baked, error))
        return false;
    const glm::mat4 placement = authoredBooleanBlockPlacement(block);
    const glm::mat3 normalMatrix =
        glm::transpose(glm::inverse(glm::mat3(placement)));
    auto worldPoint = [&](uint32_t index) {
        return glm::vec3(placement *
                         glm::vec4(baked.vertices[index].position, 1.0f));
    };
    out.reserve(baked.indices.size() / 3);
    for (size_t i = 0; i + 2 < baked.indices.size(); i += 3)
    {
        const glm::vec3 a = worldPoint(baked.indices[i]);
        const glm::vec3 b = worldPoint(baked.indices[i + 1]);
        const glm::vec3 c = worldPoint(baked.indices[i + 2]);
        if (!std::isfinite(a.x) || !std::isfinite(a.y) ||
            !std::isfinite(a.z) || !std::isfinite(b.x) ||
            !std::isfinite(b.y) || !std::isfinite(b.z) ||
            !std::isfinite(c.x) || !std::isfinite(c.y) ||
            !std::isfinite(c.z))
        {
            error = "boolean_world_triangle_non_finite";
            out.clear();
            return false;
        }
        glm::vec3 normal = glm::cross(b - a, c - a);
        const float len = glm::length(normal);
        if (len <= 1e-8f)
            continue;
        normal /= len;
        // Keep the baked normal orientation transformed consistently; the
        // cross product above already gives the outward world normal for a
        // rigid placement.
        CollisionTriangle triangle;
        triangle.a = a;
        triangle.b = b;
        triangle.c = c;
        triangle.normal = normal;
        out.push_back(triangle);
    }
    (void)normalMatrix;
    if (out.empty())
    {
        error = "boolean_world_triangles_empty";
        return false;
    }
    return true;
}
