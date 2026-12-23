// Shared UI selection for the animation editor curve strip. Header-inline so
// aim-commands and map-editor share the chosen channel without changing
// map-editor.h's large include fan-out.
#pragma once

namespace AnimationCurveUi {

inline int& channel()
{
    static int value = 0; // 0 rotation, 1 translation, 2 scale
    return value;
}

inline int& axis()
{
    static int value = 2; // X/Y/Z
    return value;
}

} // namespace AnimationCurveUi
