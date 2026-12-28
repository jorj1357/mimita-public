#pragma once

// Global, persistent UI scale (50%-300%) for every MiMITA native menu, HUD and
// Lua application. One owner; GuiCoordinateSystem and the shared text
// measurement/draw path read this value every frame so changes apply live with
// no recompilation or restart.

#include <nlohmann/json_fwd.hpp>

namespace UiScale {

constexpr float kMinScale = 0.5f;
constexpr float kMaxScale = 3.0f;

// Current clamped scale factor (1.0 = 100%). Loads config/gui/ui-settings.json
// lazily on first use.
float current();

// Scale actually used for geometry/text this frame. Equals current() unless the
// viewport-fit guard clamps an over-zoomed fixed canvas so essential controls
// remain on-screen. Text scale is intentionally independent via UiTypography.
float geometryScale();
void setGeometryScale(float scale);

// Set and persist the scale. Accepts a factor (0.5..3.0); out-of-range values
// clamp. Emits ui.scale.changed with the requested and actual values.
float set(float scale, const char* source = "api", bool persist = true);

// Ctrl + wheel helper. yOffset follows GLFW wheel sign (positive = zoom in).
// Returns the resulting scale. Callers invoke this only when Ctrl is held so
// ordinary scrolling/app controls keep their existing behavior.
float adjustWheel(double yOffset, const char* source = "ctrl_wheel");

nlohmann::json status();
void registerCommands();

}  // namespace UiScale
