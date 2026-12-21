#pragma once

#include <cstdint>
#include <glm/glm.hpp>

// Reusable client-tick driven contrast pulse for the main-menu build-behind
// status at 1000+ builds behind. This is a pure function of the fixed-step
// 60 Hz client tick, never render FPS.
//
// Mapping for the default periodTicks=59 (cycle of 59 ticks between white
// starts): tick 1 -> white (1.0), tick 59 -> black (0.0), tick 60 -> white
// (1.0). The paired text is drawn black while the outline uses this RGB value.
inline float uiPulseContrastBrightness(uint64_t clientTick, uint32_t periodTicks = 59)
{
    if (periodTicks <= 1) return 1.0f;
    const uint64_t period = static_cast<uint64_t>(periodTicks);
    const uint64_t phase = (clientTick + period - 1u) % period;
    return 1.0f - static_cast<float>(phase) /
                      static_cast<float>(periodTicks - 1u);
}

// Returns the grayscale RGB outline color for a client tick.
glm::vec3 uiPulseContrastOutline(uint64_t clientTick, uint32_t periodTicks = 59);
