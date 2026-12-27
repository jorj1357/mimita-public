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
    mScrollRegions.clear();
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
    if (!mScrollRegions.empty()) {
        const ScrollRegion& scope = mScrollRegions.back();
        region.priority = std::max(region.priority, scope.priority);
        const float left = std::max(fbRect.x, scope.rect.x);
        const float top = std::max(fbRect.y, scope.rect.y);
        const float right = std::min(fbRect.x + fbRect.w, scope.rect.x + scope.rect.w);
        const float bottom = std::min(fbRect.y + fbRect.h, scope.rect.y + scope.rect.h);
        region.rect = {left, top, std::max(0.0f, right - left), std::max(0.0f, bottom - top)};
        region.scrollRect = scope.rect;
        region.inScroll = true;
    }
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

const UiInputOwnership::Region* UiInputOwnership::topRegionAtScreen(float fbX, float fbY) const
{
    const Region* best = nullptr;
    for (const Region& region : mCommitted) {
        if (!region.blocksPointer || !contains(region.rect, fbX, fbY)) continue;
        if (!best || region.priority > best->priority ||
            (region.priority == best->priority && region.sequence > best->sequence))
            best = &region;
    }
    return best;
}

std::string UiInputOwnership::topmostAtScreen(float fbX, float fbY) const
{
    const Region* region = topRegionAtScreen(fbX, fbY);
    return region ? region->owner : std::string();
}

void UiInputOwnership::beginScrollRegion(const UIRect& fbRect)
{
    // Match the containing window's layer so its background cannot hide the
    // scroll area from the pointer router.
    int priority = mScrollRegions.empty() ? 0 : mScrollRegions.back().priority;
    const float x = fbRect.x + fbRect.w * 0.5f;
    const float y = fbRect.y + fbRect.h * 0.5f;
    for (const Region& region : mPending)
        if (region.blocksPointer && contains(region.rect, x, y))
            priority = std::max(priority, region.priority);
    mScrollRegions.push_back({fbRect, priority});
    registerRegion("ui.scroll", fbRect);
}

void UiInputOwnership::endScrollRegion()
{
    if (!mScrollRegions.empty()) mScrollRegions.pop_back();
}

bool UiInputOwnership::scrollAreaHovered(GLFWwindow* window, const UIRect& fbRect) const
{
    if (!window) return false;
    double x = 0.0, y = 0.0;
    InputRouter::cursorPos(window, &x, &y);
    double fx = x, fy = y;
    GuiCoordinateSystem::instance().cursorWindowToScreen(x, y, fx, fy);
    const Region* region = topRegionAtScreen((float)fx, (float)fy);
    return region && region->inScroll && region->scrollRect.x == fbRect.x &&
        region->scrollRect.y == fbRect.y && region->scrollRect.w == fbRect.w &&
        region->scrollRect.h == fbRect.h;
}

bool UiInputOwnership::scrollRegionHovered(GLFWwindow* window) const
{
    if (!window) return false;
    double x = 0.0, y = 0.0;
    InputRouter::cursorPos(window, &x, &y);
    double fx = x, fy = y;
    GuiCoordinateSystem::instance().cursorWindowToScreen(x, y, fx, fy);
    const Region* region = topRegionAtScreen((float)fx, (float)fy);
    return region && region->inScroll;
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
    // R-EDITOR-TEXT-01: hover is resolved from the topmost drawn region.
    const bool textHover = pointerOwner(window).rfind("ui.text:", 0) == 0;
    const UiCursorState effective = textHover ? UiCursorState::TextEditing
        : mCursorState == UiCursorState::TextEditing ? UiCursorState::Default : mCursorState;
    const int index = static_cast<int>(effective);
    if (index <= 0) {
        glfwSetCursor(window, nullptr);
        return;
    }
    if (index >= 5) return;
    if (!mStandardCursors[index]) {
        int shape = GLFW_ARROW_CURSOR;
        if (effective == UiCursorState::HoverHandle)
            shape = GLFW_POINTING_HAND_CURSOR;
        else if (effective == UiCursorState::Grabbing)
            shape = GLFW_RESIZE_ALL_CURSOR;
        else if (effective == UiCursorState::TextEditing)
            shape = GLFW_IBEAM_CURSOR;
        else if (effective == UiCursorState::CameraNavigation)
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
