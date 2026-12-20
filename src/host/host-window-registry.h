#pragma once

struct GLFWwindow;

namespace mimita::host {

// Resident window handle for host-side fallback services. Set by Renderer when
// the device creates its window; cleared on shutdown.
void setResidentWindow(GLFWwindow* window);
GLFWwindow* residentWindow();

// Release any desktop cursor clip (Win32 ClipCursor). Resident-owned so the
// renderer shutdown path never needs to call a game-owned input symbol.
void releaseResidentCursorClip();

// Immediate process-local exit for explicit client close requests.
bool terminateClientProcess();

}  // namespace mimita::host
