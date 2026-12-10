#include "host/host-window-registry.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace mimita::host {
namespace {
GLFWwindow* gResidentWindow = nullptr;
}

void setResidentWindow(GLFWwindow* window) {
    gResidentWindow = window;
}

GLFWwindow* residentWindow() {
    return gResidentWindow;
}

void releaseResidentCursorClip() {
    // Idempotent: safe when nothing is clipped. The game-owned pointer-lock
    // state reset stays in the game DLL (InputRouter); this only releases
    // the desktop-global Win32 clip before the resident window is destroyed.
    ::ClipCursor(nullptr);
}

}  // namespace mimita::host
