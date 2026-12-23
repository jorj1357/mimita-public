// Editor/orthographic projection control kept out of camera.h to avoid
// rebuilding every camera.h consumer for one editor feature.
#pragma once

bool cameraOrthographicEnabled();
float cameraOrthographicHalfHeight();
void setCameraOrthographic(bool enabled, float halfHeightMeters = 6.0f);
