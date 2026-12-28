// 2026-12-27
// Collision-producer adapters that append canonical movement contacts.
// Split from physics-collision-shared.h so collision implementation files that
// never append contacts do not inherit the movement contact vocabulary.
#pragma once

#include <glm/glm.hpp>

#include "physics/movement/movement-contact-types.h"

class Player;

MovementContactKind classifyCollisionMovementContactKind(const glm::vec3& normal,
                                                         bool grounded,
                                                         bool step = false);
void appendPlayerMovementContact(Player& p,
                                 MovementContactKind kind,
                                 const glm::vec3& normal,
                                 glm::vec3 point,
                                 float penetration,
                                 int triangleIndex,
                                 MovementContactSource source =
                                     MovementContactSource::StaticWorld);
void appendPlayerMovementContactForNormal(Player& p,
                                          bool grounded,
                                          bool step,
                                          const glm::vec3& normal,
                                          glm::vec3 point,
                                          float penetration,
                                          int triangleIndex,
                                          MovementContactSource source =
                                              MovementContactSource::StaticWorld);
