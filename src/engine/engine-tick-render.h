#pragma once

struct Engine;

void engineTickRender(Engine& engine, float dt, bool& worldPassRan);
// Render the active XR frame's two eye views plus the live PC mirror/UI panel
// into the resident eye targets. Called once per game render frame before the
// desktop buffer swap; restores the desktop framebuffer and viewport.
void engineTickRenderVrStereo(Engine& engine);
