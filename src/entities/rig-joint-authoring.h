// Custom rig joint authoring kept in a small header so player.h consumers do
// not rebuild for the rig editor command surface.
#pragma once

#include <string>
#include <utility>
#include <vector>

#include <glm/glm.hpp>

struct Player;

bool playerRigEditorAddJoint(Player& player, const std::string& name,
                             const std::string& parent,
                             const glm::vec3& offset,
                             const glm::vec3& rotationDeg,
                             std::string& error);
bool playerRigEditorReparentJoint(Player& player, const std::string& name,
                                  const std::string& parent,
                                  std::string& error);
bool playerRigEditorBindJointMesh(Player& player, const std::string& name,
                                  const std::string& shape,
                                  const glm::vec3& size,
                                  const glm::vec3& offset,
                                  std::string& error);
bool playerRigEditorBindJointMeshWeighted(
    Player& player, const std::string& name, const std::string& shape,
    const glm::vec3& size, const glm::vec3& offset,
    const std::vector<std::pair<std::string, float>>& weights,
    std::string& error);
bool playerRigEditorClearJointMesh(Player& player, const std::string& name,
                                   std::string& error);
void playerRigEditorProbe(Player& player, const std::string& name);
