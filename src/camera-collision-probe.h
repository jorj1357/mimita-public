#pragma once

// Owner spec: docs/specs/vehicles/rl-freeplay-1to1.md#R-RL-CAMERA-LIVE-TUNING-01

// Result of the last Camera::smoothCollision probe. The vehicle chase camera
// clamps its minimum distance against this so it can never be pushed back
// through the surface the probe just found. Kept out of camera.h so changing
// the camera layout does not fan out to every camera.h consumer.
float cameraLastCollisionDistance();
bool cameraLastCollisionHit();

// One-call vehicle-camera override. Kept here instead of camera.h so camera
// tuning does not rebuild every camera consumer.
void cameraSetNextCollisionResponseRates(float intoSurfacePerSec,
                                         float awayFromSurfacePerSec);
