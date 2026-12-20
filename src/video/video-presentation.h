#pragma once

#include "video/video-settings.h"

// R-FULLFRAME-01: presentation policy belongs to the game. The resident
// Renderer may have a different private C++ layout after a hot reload.
inline int videoAppliedMode()
{
    return static_cast<int>(VideoSettings::instance().fullscreenMode());
}

inline bool videoStretchesWholeFrame()
{
    return fullscreenModeStretchesWholeFrame(VideoSettings::instance().fullscreenMode());
}
