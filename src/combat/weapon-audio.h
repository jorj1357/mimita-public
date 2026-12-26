#pragma once

#include "combat/weapon-runtime-types.h"
#include <string>
#include <glm/glm.hpp>

struct WeaponDefinition;
enum class AudioEventType;

namespace WeaponAudio {

void playShootSound(const WeaponDefinition& def, const glm::vec3& position,
                    float sizeScale = 1.0f, unsigned int actorId = 0);
void playReloadSound(const WeaponDefinition& def);
void playDryFireSound(const WeaponDefinition& def);
void playEquipSound(const WeaponDefinition& def);
void playHitSound(const WeaponDefinition& def, const glm::vec3& position);
void playContactSound(const WeaponDefinition& def, const glm::vec3& position, float force);
void playGodballWhoosh(const glm::vec3& position, float speed01);
void playGodballImpact(const glm::vec3& position, float damageFraction);
void playSwordswordHitSound(const glm::vec3& position, float strength01);
void playAltFireSound(const WeaponDefinition& def, const glm::vec3& position);

} // namespace WeaponAudio
