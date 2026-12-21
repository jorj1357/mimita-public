// Shared pointer/keyboard ownership for native and Lua GUI layers.
// A region is registered in framebuffer pixels while a UI pass draws. The next
// frame's input consumers (including 3D viewports) query the same topmost
// region before acting, so drawing order, z-order and hit testing agree.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "gui/ui-system.h"

struct GLFWwindow;
struct GLFWcursor;

enum class UiCursorState
{
    Default = 0,
    HoverHandle,
    Grabbing,
    TextEditing,
    CameraNavigation
};

class UiInputOwnership
{
public:
    static UiInputOwnership& instance();

    // Called once by the interactive UI pass. Regions registered during the
    // frame become visible to input consumers after endFrame().
    void beginFrame(const char* passName);
    void endFrame();

    // Framebuffer-space region. Higher priority wins; equal priority uses
    // registration order, which is draw order.
    void registerRegion(const std::string& owner, const UIRect& fbRect,
                        int priority = 0, bool blocksPointer = true,
                        bool textInput = false);
    void registerDesignRegion(const std::string& owner, const UIRect& designRect,
                              int priority = 0, bool blocksPointer = true,
                              bool textInput = false);

    // Topmost pointer-blocking owner at a framebuffer point, or empty.
    std::string topmostAtScreen(float fbX, float fbY) const;
    std::string pointerOwnerAtWindow(GLFWwindow* window, double winX,
                                     double winY) const;
    std::string pointerOwner(GLFWwindow* window) const;
    bool pointerCaptured(GLFWwindow* window) const;

    // Scroll scopes associate their controls with the enclosing scroll area.
    void beginScrollRegion(const UIRect& fbRect);
    void endScrollRegion();
    bool scrollAreaHovered(GLFWwindow* window, const UIRect& fbRect) const;
    bool scrollRegionHovered(GLFWwindow* window) const;

    // True while a committed or current-frame text field owns typing.
    bool textInputActive() const;

    // Shared cursor state. The map editor currently applies it on the owning
    // GLFW window; other 3D editors can call the same API.
    void setCursorState(UiCursorState state, const char* reason);
    UiCursorState cursorState() const { return mCursorState; }
    void applyCursor(GLFWwindow* window) const;

    // Capture ownership is explicit so a drag continues even when the pointer
    // passes over a GUI region. Empty means no capture.
    void beginPointerCapture(const std::string& owner);
    void endPointerCapture(const std::string& owner);
    const std::string& pointerCaptureOwner() const { return mCaptureOwner; }

    uint64_t frameSerial() const { return mFrameSerial; }
    const std::string& lastTopmost() const { return mLastTopmost; }

private:
    struct Region
    {
        std::string owner;
        UIRect rect{};
        int priority = 0;
        uint64_t sequence = 0;
        bool blocksPointer = true;
        bool textInput = false;
        UIRect scrollRect{};
        bool inScroll = false;
    };

    struct ScrollRegion { UIRect rect; int priority; };
    const Region* topRegionAtScreen(float x, float y) const;
    std::vector<ScrollRegion> mScrollRegions;

    UiInputOwnership() = default;

    std::vector<Region> mCommitted;
    std::vector<Region> mPending;
    bool mInFrame = false;
    uint64_t mSequence = 0;
    uint64_t mFrameSerial = 0;
    std::string mPassName;
    std::string mCaptureOwner;
    UiCursorState mCursorState = UiCursorState::Default;
    mutable GLFWcursor* mStandardCursors[5] = {};
    mutable std::string mLastTopmost;
};
