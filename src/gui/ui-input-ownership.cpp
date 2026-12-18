#include "gui/ui-input-ownership.h"

#include <algorithm>
#include <string>

#include <GLFW/glfw3.h>

#include "debug/structured-log.h"
#include "gui/gui-coord.h"
#include "input/input-router.h"

namespace {
bool contains(const UIRect& r, float x, float y)
{
    return r.w > 0.0f && r.h > 0.0f && x >= r.x && x <= r.x + r.w &&
           y >= r.y && y <= r.y + r.h;
}

const char* cursorName(UiCursorState state)
{
    switch (state) {
    case UiCursorState::HoverHandle: return "hover_handle";
    case UiCursorState::Grabbing: return "grabbing";
    case UiCursorState::TextEditing: return "text_editing";
    case UiCursorState::CameraNavigation: return "camera_navigation";
    default: return "default";
    }
}
}  // namespace

UiInputOwnership& UiInputOwnership::instance()
{
    static UiInputOwnership owner;
    return owner;
}

void UiInputOwnership::beginFrame(const char* passName)
{
    mPending.clear();
    mInFrame = true;
    mPassName = passName ? passName : "";
    ++mFrameSerial;
    mLastTopmost.clear();
}

void UiInputOwnership::endFrame()
{
    if (!mInFrame) return;
    // The next frame's updateInput runs before drawing, so publish the set of
    // regions that were actually drawn this frame.
    mCommitted = mPending;
    mPending.clear();
    mInFrame = false;
}

void UiInputOwnership::registerRegion(const std::string& owner, const UIRect& fbRect,
                                      int priority, bool blocksPointer,
                                      bool textInput)
{
    if (!mInFrame || owner.empty()) return;
    Region region;
    region.owner = owner;
    region.rect = fbRect;
    region.priority = priority;
    region.sequence = ++mSequence;
    region.blocksPointer = blocksPointer;
    region.textInput = textInput;
    mPending.push_back(std::move(region));
}

void UiInputOwnership::registerDesignRegion(const std::string& owner,
                                            const UIRect& designRect, int priority,
                                            bool blocksPointer, bool textInput)
{
    if (!mInFrame) return;
    registerRegion(owner, GuiCoordinateSystem::instance().designToScreen(designRect),
                   priority, blocksPointer, textInput);
}

std::string UiInputOwnership::topmostAtScreen(float fbX, float fbY) const
{
    const Region* best = nullptr;
    for (const Region& region : mCommitted) {
        if (!region.blocksPointer || !contains(region.rect, fbX, fbY)) continue;
        if (!best || region.priority > best->priority ||
            (region.priority == best->priority && region.sequence > best->sequence))
            best = &region;
    }
    return best ? best->owner : std::string();
}

std::string UiInputOwnership::pointerOwnerAtWindow(GLFWwindow* window,
                                                   double winX, double winY) const
{
    double fbx = winX;
    double fby = winY;
    GuiCoordinateSystem::instance().cursorWindowToScreen(winX, winY, fbx, fby);
    return topmostAtScreen((float)fbx, (float)fby);
}

std::string UiInputOwnership::pointerOwner(GLFWwindow* window) const
{
    if (!window) return {};
    double mx = 0.0, my = 0.0;
    InputRouter::cursorPos(window, &mx, &my);
    const std::string owner = pointerOwnerAtWindow(window, mx, my);
    mLastTopmost = owner;
    return owner;
}

bool UiInputOwnership::pointerCaptured(GLFWwindow* window) const
{
    return !mCaptureOwner.empty() || !pointerOwner(window).empty();
}

bool UiInputOwnership::textInputActive() const
{
    for (const Region& region : mCommitted)
        if (region.textInput) return true;
    for (const Region& region : mPending)
        if (region.textInput) return true;
    return false;
}

void UiInputOwnership::setCursorState(UiCursorState state, const char* reason)
{
    if (mCursorState == state) return;
    mCursorState = state;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Gui, StructuredLevel::Important,
        "ui.cursor.state", "editor-cursor",
        "shared editor cursor state changed", 0,
        nlohmann::json{{"state", cursorName(state)}, {"reason", reason ? reason : ""}},
        __FILE__, __LINE__, __FUNCTION__);
}

void UiInputOwnership::applyCursor(GLFWwindow* window) const
{
    if (!window) return;
    const int index = static_cast<int>(mCursorState);
    if (index <= 0) {
        glfwSetCursor(window, nullptr);
        return;
    }
    if (index >= 5) return;
    if (!mStandardCursors[index]) {
        int shape = GLFW_ARROW_CURSOR;
        if (mCursorState == UiCursorState::HoverHandle)
            shape = GLFW_POINTING_HAND_CURSOR;
        else if (mCursorState == UiCursorState::Grabbing)
            shape = GLFW_RESIZE_ALL_CURSOR;
        else if (mCursorState == UiCursorState::TextEditing)
            shape = GLFW_IBEAM_CURSOR;
        else if (mCursorState == UiCursorState::CameraNavigation)
            shape = GLFW_CROSSHAIR_CURSOR;
        mStandardCursors[index] = glfwCreateStandardCursor(shape);
    }
    glfwSetCursor(window, mStandardCursors[index]);
}

void UiInputOwnership::beginPointerCapture(const std::string& owner)
{
    mCaptureOwner = owner;
}

void UiInputOwnership::endPointerCapture(const std::string& owner)
{
    if (owner.empty() || mCaptureOwner == owner) mCaptureOwner.clear();
}
