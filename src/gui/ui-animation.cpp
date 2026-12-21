#include "gui/ui-animation.h"

glm::vec3 uiPulseContrastOutline(uint64_t clientTick, uint32_t periodTicks)
{
    const float v = uiPulseContrastBrightness(clientTick, periodTicks);
    return glm::vec3(v, v, v);
}
