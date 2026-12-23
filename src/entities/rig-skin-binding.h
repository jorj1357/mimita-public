// Weighted multi-joint skinning for authored custom rig meshes.
// The binding metadata is keyed by the live Player pointer so player.h does not
// need a new member or wide rebuild; all game TUs share these inline functions.
#pragma once

#include <algorithm>
#include <glm/glm.hpp>
#include <string>
#include <unordered_map>
#include <vector>

struct Player;
struct Mesh;

namespace mimita::game::render { class ShaderProgram; }

struct RigSkinnedVertex {
    glm::vec3 pos{0.0f};
    glm::vec3 normal{0.0f, 0.0f, 1.0f};
    glm::vec2 uv{0.0f};
};

struct RigSkinBinding {
    std::string meshName;
    std::string baseBone;
    std::vector<std::string> bones;
    std::vector<float> strengths;
    int axis = 2;
};

inline std::unordered_map<const Player*, std::vector<RigSkinBinding>>& rigSkinRegistry()
{
    static std::unordered_map<const Player*, std::vector<RigSkinBinding>> registry;
    return registry;
}

inline void rigSkinRegister(const Player* player, RigSkinBinding binding)
{
    if (!player || binding.meshName.empty()) return;
    auto& list = rigSkinRegistry()[player];
    for (RigSkinBinding& existing : list) {
        if (existing.meshName == binding.meshName) {
            existing = std::move(binding);
            return;
        }
    }
    list.push_back(std::move(binding));
}

inline const RigSkinBinding* rigSkinFind(const Player* player,
                                         const std::string& meshName)
{
    if (!player || meshName.empty()) return nullptr;
    auto it = rigSkinRegistry().find(player);
    if (it == rigSkinRegistry().end()) return nullptr;
    for (const RigSkinBinding& binding : it->second)
        if (binding.meshName == meshName) return &binding;
    return nullptr;
}

inline bool rigSkinHasAny(const Player* player)
{
    if (!player) return false;
    auto it = rigSkinRegistry().find(player);
    return it != rigSkinRegistry().end() && !it->second.empty();
}

inline void rigSkinClearMesh(const Player* player, const std::string& meshName)
{
    if (!player || meshName.empty()) return;
    auto it = rigSkinRegistry().find(player);
    if (it == rigSkinRegistry().end()) return;
    auto& list = it->second;
    list.erase(std::remove_if(list.begin(), list.end(),
                              [&](const RigSkinBinding& binding) {
                                  return binding.meshName == meshName;
                              }),
               list.end());
    if (list.empty()) rigSkinRegistry().erase(it);
}

inline void rigSkinClearPlayer(const Player* player)
{
    if (!player) return;
    rigSkinRegistry().erase(player);
}

// Compute CPU-skinned vertices in world space from the live pose skeleton and
// the authored rest transforms. Returns the original vertices when skeleton or
// weighted bones are missing/invalid, so a binding never silently vanishes.
std::vector<RigSkinnedVertex> skinRigBindingMesh(const Player& player,
                                                 const RigSkinBinding& binding,
                                                 const Mesh& mesh);

// Draw all weighted extra meshes bound to this player through a small dynamic
// VBO in world space. Bypasses the rigid combined-body part-matrix path.
bool drawSkinnedRigParts(const Player& player,
                         mimita::game::render::ShaderProgram& shader,
                         bool outlinePass, const glm::vec4& color);
