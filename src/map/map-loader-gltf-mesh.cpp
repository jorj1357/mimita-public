#include "map/map-mesh-types.h"
#include "map_common.h"
#include <cstdint>
#include "map_loader.h"
#include "map-loader-mesh.h"
#include "map-loader-gltf-accessors.h"

#include <glm/glm.hpp>
#include <vector>

extern void appendPrimitive(
    const tinygltf::Model& model,
    int meshIndex,
    int primitiveIndex,
    const tinygltf::Primitive& primitive,
    const glm::mat4& transform,
    const std::vector<std::uint32_t>& materialTextures,
    Mesh& mesh,
    std::uint32_t fallbackTexture = 0
);

void appendGLBMeshPrimitive(
    const tinygltf::Model& model,
    int meshIndex,
    int primitiveIndex,
    const tinygltf::Primitive& primitive,
    const glm::mat4& transform,
    const std::vector<std::uint32_t>& materialTextures,
    Mesh& mesh,
    std::uint32_t fallbackTexture
) {
    appendPrimitive(model, meshIndex, primitiveIndex, primitive, transform,
                    materialTextures, mesh, fallbackTexture);
}
