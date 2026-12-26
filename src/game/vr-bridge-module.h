// Game-DLL side of the resident VR capability (OpenXR session owner).
#pragma once
#include <string>

#include "host/abi/vr-capability.h"

namespace mimita::game {
void initializeHostVr(const void* services);
bool hostVrAvailable();
bool hostVrRunning();
bool hostVrRequestEnter();
bool hostVrRequestExit();
std::string hostVrStatus();
std::string hostVrPreference();
bool hostVrSetPreference(const std::string& value);

// Current resident XR frame snapshot. Safe to call on the game main thread
// during the render/input phase; returns false when no session frame exists.
bool hostVrGetFrame(mimita::host::VrFrameV1* out);
void hostVrReportRendered(int eyeMask, int eye0WorldDraws,
                          int eye1WorldDraws, int uiDraws);
void hostVrRequestRecenter();
void hostVrClearInputRequest();
}  // namespace mimita::game
