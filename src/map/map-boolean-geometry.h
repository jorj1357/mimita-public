// 2026-12-23
/* purpose
* Author map-editor Boolean custom parts from exact primitive expression
* trees and bake deterministic closed triangle meshes for render/collision.
* Keeps source geometry, material provenance, tolerance and hashes; never
* exposes Manifold types outside the shared impact wrapper.
* Does NOT own map JSON persistence, editor history, render batching or
* collision broadphase; those remain with their existing owners.
*/
#pragma once

#include "physics/collision-primitives.h"
#include <cstdint>
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "gamemode/map-config.h"

struct MapBooleanStats
{
    std::string operation;
    uint32_t inputTriangles = 0;
    uint32_t operandTriangles = 0;
    uint32_t outputTriangles = 0;
    uint32_t nodeCount = 0;
    uint32_t depth = 0;
    float volume = 0.0f;
    double elapsedMs = 0.0;
    uint64_t sourceHash = 0;
    uint64_t meshHash = 0;
};

struct MapBooleanBakedVertex
{
    glm::vec3 position{0.0f};
    glm::vec3 normal{0.0f, 0.0f, 1.0f};
    glm::vec2 uv{0.0f};
    uint32_t material = 0;
};

struct MapBooleanBakedMesh
{
    std::vector<MapBooleanBakedVertex> vertices;
    std::vector<uint32_t> indices;
    std::vector<std::string> materials;
    uint64_t sourceHash = 0;
    uint64_t meshHash = 0;
    float volume = 0.0f;
};

// Builds one new Boolean block from base and operand. Supports box/sphere
// leaves and existing Boolean parts as operands (preserving the full source
// tree). out.id is left empty for the editor to allocate.
bool mapBooleanBuildPart(const AuthoredBlock& base,
                         const AuthoredBlock& operand,
                         const std::string& operation,
                         AuthoredBlock& out,
                         MapBooleanStats* stats,
                         std::string& error);

// Extracts and validates the baked mesh stored in block.booleanData. Rejects
// unsupported format/generator versions and stale/corrupt mesh caches.
bool mapBooleanExtractBaked(const AuthoredBlock& block,
                            MapBooleanBakedMesh& out,
                            std::string& error);

// World-space collision triangles from the validated baked mesh.
bool mapBooleanTriangles(const AuthoredBlock& block,
                         std::vector<CollisionTriangle>& out,
                         std::string& error);
