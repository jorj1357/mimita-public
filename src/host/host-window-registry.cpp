#include "host/host-window-registry.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#define GLFW_INCLUDE_NONE
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>

namespace mimita::host {
namespace {
GLFWwindow* gResidentWindow = nullptr;
HWND gCloseWindow = nullptr;
WNDPROC gPreviousWindowProc = nullptr;

// R-WINDOW-CLOSE-01: terminate before waiting for another game frame.
LRESULT CALLBACK clientWindowProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    const bool close = message == WM_CLOSE ||
        (message == WM_SYSCOMMAND && (wparam & 0xfff0) == SC_CLOSE) ||
        (message == WM_SYSKEYDOWN && wparam == VK_F4 && (lparam & (1L << 29)));
    if (close && terminateClientProcess()) return 0;
    return gPreviousWindowProc
        ? CallWindowProcW(gPreviousWindowProc, hwnd, message, wparam, lparam)
        : DefWindowProcW(hwnd, message, wparam, lparam);
}
}

void setResidentWindow(GLFWwindow* window) {
    if (gCloseWindow && gPreviousWindowProc) {
        SetWindowLongPtrW(gCloseWindow, GWLP_WNDPROC,
                          reinterpret_cast<LONG_PTR>(gPreviousWindowProc));
        gCloseWindow = nullptr;
        gPreviousWindowProc = nullptr;
    }
    gResidentWindow = window;
    if (window) {
        HWND hwnd = glfwGetWin32Window(window);
        if (hwnd) {
            auto previous = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(
                hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&clientWindowProc)));
            if (previous) {
                gCloseWindow = hwnd;
                gPreviousWindowProc = previous;
            } else {
                OutputDebugStringW(L"MiMITA: could not install client close handler");
            }
        }
    }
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

bool terminateClientProcess() {
    if (!gResidentWindow) return false;
    // Explicit close discards unsaved state and skips static teardown.
    ::ClipCursor(nullptr);
    return ::TerminateProcess(::GetCurrentProcess(), 0) != 0;
}

}  // namespace mimita::host
