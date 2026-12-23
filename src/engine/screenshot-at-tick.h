// 2026-12-10
// On-demand client framebuffer capture at a requested tick.
// The command only queues a request; the render frame reads the presented
// framebuffer after the UI pass and writes a PNG plus an identity sidecar.
// This is the implementation of docs/specs/dev-loop/visual-proof-screenshots.md;
// it is not a desktop/window capture.
#pragma once

#include <string>

namespace mimita::game {

// tick < 0 means "the next rendered frame". name is sanitized by the sink.
void requestScreenshotAtTick(long long tick, const std::string& name);

// Queue a framebuffer capture written directly to relativePath (.png or .bmp)
// under logs/, with a sidecar JSON next to it. Replaces desktop BitBlt capture.
bool requestScreenshotToPath(const std::string& relativePath,
                             const std::string& name);

// Called from engineTickRenderFrame after the UI pass and before swap.
void capturePendingScreenshotAtRender();

void registerScreenshotCommands();

}  // namespace mimita::game
