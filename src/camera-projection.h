// Editor/orthographic projection control kept out of camera.h to avoid
// rebuilding every camera.h consumer for one editor feature.
#pragma once

bool cameraOrthographicEnabled();
float cameraOrthographicHalfHeight();
void setCameraOrthographic(bool enabled, float halfHeightMeters = 6.0f);

// OpenXR stereo views supply an asymmetric per-eye projection matrix. This
// override is presentation-only and is always cleared after the eye pass.
void cameraSetProjectionOverride(const float* columnMajor16);
void cameraClearProjectionOverride();
bool cameraProjectionOverrideActive();
