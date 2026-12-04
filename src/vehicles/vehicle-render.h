// 2026-10-27
/* purpose
* Draw the visible vehicle body helper and smooth cylinder wheels from the
* shared vehicle runtime state.
* Does NOT simulate vehicles or own their mass/tire data.
*/
#pragma once

class Camera;

void drawVehicleWheels(const Camera& camera);

// Arena boost pad spheres (collected = grey) and the local-car axis arrows.
void drawArenaBoostPads(const Camera& camera);
void setVehicleAxesEnabled(bool enabled);
bool vehicleAxesEnabled();

// Draw the physics envelope the wheels actually use: suspension ray, hub,
// contact point, radius sphere, and chassis hitbox box.
void setVehiclePhysicsDebugEnabled(bool enabled);
bool vehiclePhysicsDebugEnabled();
