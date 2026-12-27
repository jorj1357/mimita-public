// 2026-12-26
// Background player-model load payload. Kept out of player.h so tinygltf and
// nlohmann/json are only parsed by the model-loader implementation.
#pragma once

#include <atomic>
#include <string>
#include <utility>
#include <vector>

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>
#include <tinygltf/tiny_gltf.h>

#include "entities/player-geometry.h"

struct PendingPlayerModel {
    std::atomic<bool> ready{false};
    std::string path;
    std::string resolvedPath;
    std::string renderModelKey;
    std::string glbDir;
    bool loadOk = false;
    std::string error;

    std::vector<TransformNode> nodes;
    std::vector<glm::mat4> restLocalTransforms;
    std::vector<Collider> bodyColliders;
    std::vector<BodyPart> bodyParts;
    std::vector<Mesh> bodyPartMeshes;
    PerfectPoseSkeleton perfectPose;
    PhysicalBody physicalBodyData;
    Mesh renderMeshData;

    std::vector<tinygltf::Image> images;
    int imageCount = 0;
    nlohmann::json bodypartOverrides;
    bool useModelTransforms = false;
    bool canonicalizePlayerModel = false;
    std::vector<std::pair<std::string, std::string>> rigExtraNodes;
};
