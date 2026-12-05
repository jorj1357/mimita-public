#pragma once

// Result of the last Camera::smoothCollision probe. The vehicle chase camera
// clamps its minimum distance against this so it can never be pushed back
// through the surface the probe just found. Kept out of camera.h so changing
// the camera layout does not fan out to every camera.h consumer.
float cameraLastCollisionDistance();
bool cameraLastCollisionHit();
