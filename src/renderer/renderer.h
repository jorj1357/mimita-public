// C:\important\quiet\n\mimita-public-main\src\renderer\renderer.h
// jan 25 2026 small clean refactor

#pragma once
#ifndef GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_NONE
#endif
#include <GLFW/glfw3.h>
#include <atomic>
#include <cstdint>
#include <thread>
#include "video/video-mode.h"

struct Renderer {
    GLFWwindow* window = nullptr;
    GLFWcursor* customCursor = nullptr;
    int width = 0;
    int height = 0;
    int sceneWidth = 0;
    int sceneHeight = 0;

    Renderer(int w, int h, const char* title);
    bool installCustomCursor(const char* path, bool centeredHotspot);
    void destroyCustomCursor();
    float beginFrame();
    void endFrame();
    bool shouldClose();
    void shutdown();
    FullscreenMode applyVideoMode(int gameWidth, int gameHeight, FullscreenMode mode);
    bool stretchesWholeFrame() const { return fullscreenModeStretchesWholeFrame(mAppliedVideoMode); }
    int appliedVideoMode() const { return static_cast<int>(mAppliedVideoMode); }
    void setVSync(bool on);
    bool vsync() const { return mVSync; }

    // Force VSync OFF at the driver level. Called after context creation,
    // fullscreen transitions, config loads, and any attempt to enable VSync.
    void forceVSyncOff(const char* reason);

private:
    // Window lifetime/thread ownership guard: GLFW polling must never touch a
    // destroyed/foreign-thread window reference (human session crash
    // 20261217_202652_01 at mimita.exe+0x103b24 in GLFW modifier sync).
    std::atomic<bool> mWindowAlive{false};
    std::thread::id mOwnerThread{};
    bool mVSync = false;
    FullscreenMode mAppliedVideoMode = FullscreenMode::Windowed;
    int mWindowedX = 100;
    int mWindowedY = 100;
    bool mHasWindowedPosition = false;
    int mDesktopWidth = 0;
    int mDesktopHeight = 0;
    int mDesktopRefreshRate = GLFW_DONT_CARE;
};
