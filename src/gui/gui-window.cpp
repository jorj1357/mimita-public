#include "gui/gui-window.h"

#include "gui/gui-coord.h"
#include "gui/ui-input-ownership.h"
#include "gui/gui-layout.h"
#include "gui/ui-system.h"
#include "gui/ui-system-internal.h"
#include "input/input-router.h"
#include "debug/structured-log.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {
constexpr float kDesignW = 1920.0f;
constexpr float kDesignH = 1080.0f;
constexpr float kResizeHandle = 18.0f;

uint64_t nowMs()
{
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
}

bool intersects(const UIRect& a, const UIRect& b)
{
    return a.x < b.x + b.w && a.x + a.w > b.x &&
           a.y < b.y + b.h && a.y + a.h > b.y;
}

const char* labelFor(const GuiElement* element, const std::string& id)
{
    if (element && !element->title.empty()) return element->title.c_str();
    return id.c_str();
}
}  // namespace

GuiWindowManager& GuiWindowManager::instance()
{
    static GuiWindowManager manager;
    return manager;
}

void GuiWindowManager::ensureLoaded()
{
    if (mLoaded) return;
    mLayout = &GuiLayoutManager::instance().getLayout(kLayoutPath);
    mLoaded = true;
}

GuiWindowManager::Runtime& GuiWindowManager::runtime(const std::string& id)
{
    return mRuntime[id];
}

const GuiWindowManager::Runtime* GuiWindowManager::findRuntime(
    const std::string& id) const
{
    const auto it = mRuntime.find(id);
    return it == mRuntime.end() ? nullptr : &it->second;
}

bool GuiWindowManager::isOpen(const std::string& id) const
{
    const Runtime* rt = findRuntime(id);
    return rt && rt->open;
}

bool GuiWindowManager::anyOpen() const
{
    for (const auto& entry : mRuntime)
        if (entry.second.open) return true;
    return false;
}

UIRect GuiWindowManager::rectOf(const std::string& id) const
{
    if (mLayout) {
        const GuiElement* element = mLayout->get(id);
        if (element) return {element->x, element->y, element->w, element->h};
    }
    return {40.0f, 240.0f, 470.0f, 420.0f};
}

void GuiWindowManager::setRect(const std::string& id, const UIRect& rect)
{
    if (mLayout) mLayout->set(id, rect.x, rect.y, rect.w, rect.h);
}

UIRect GuiWindowManager::contentRect(const std::string& id) const
{
    const UIRect r = rectOf(id);
    return {r.x + 10.0f, r.y + kTitleH + 8.0f, r.w - 20.0f,
            std::max(0.0f, r.h - kTitleH - 18.0f)};
}

void GuiWindowManager::focus(const std::string& id)
{
    Runtime& rt = runtime(id);
    rt.focusSeq = ++mFocusCounter;
    mFocused = id;
}

std::string GuiWindowManager::topmostAt(float designX, float designY) const
{
    std::string best;
    int bestLayer = -1000000;
    uint64_t bestSeq = 0;
    for (const auto& entry : mRuntime) {
        if (!entry.second.open) continue;
        const UIRect r = rectOf(entry.first);
        if (designX < r.x || designX > r.x + r.w ||
            designY < r.y || designY > r.y + r.h)
            continue;
        const GuiElement* element = mLayout ? mLayout->get(entry.first) : nullptr;
        const int layer = element ? element->layer : 0;
        if (layer > bestLayer ||
            (layer == bestLayer && entry.second.focusSeq > bestSeq)) {
            best = entry.first;
            bestLayer = layer;
            bestSeq = entry.second.focusSeq;
        }
    }
    return best;
}

std::vector<std::string> GuiWindowManager::drawOrder() const
{
    std::vector<std::string> ids;
    for (const auto& entry : mRuntime)
        if (entry.second.open) ids.push_back(entry.first);
    std::sort(ids.begin(), ids.end(), [&](const std::string& a,
                                          const std::string& b) {
        const GuiElement* ea = mLayout ? mLayout->get(a) : nullptr;
        const GuiElement* eb = mLayout ? mLayout->get(b) : nullptr;
        const int la = ea ? ea->layer : 0;
        const int lb = eb ? eb->layer : 0;
        if (la != lb) return la < lb;
        const Runtime* ra = findRuntime(a);
        const Runtime* rb = findRuntime(b);
        return (ra ? ra->focusSeq : 0) < (rb ? rb->focusSeq : 0);
    });
    return ids;
}

bool GuiWindowManager::openWindow(const std::string& id, const char* source)
{
    ensureLoaded();
    const GuiElement* element = mLayout ? mLayout->get(id) : nullptr;
    if (!element || element->type != "window") {
        event("gui.window.missing", id, rectOf(id), source, "not a window element");
        return false;
    }
    Runtime& rt = runtime(id);
    if (!mPointerLockSaved) {
        mRestorePointerLock = InputRouter::pointerLocked();
        mPointerLockSaved = true;
    }
    // Opening a gameplay window releases the cursor so the player can click it.
    InputRouter::setPointerLock(false);
    if (rt.open) {
        focus(id);
        return true;
    }
    rt.open = true;
    focus(id);
    const UIRect r = rectOf(id);
    event("gui.window.opened", id, r, source ? source : "open", "");
    return true;
}

bool GuiWindowManager::closeWindow(const std::string& id, const char* source)
{
    const auto it = mRuntime.find(id);
    if (it == mRuntime.end() || !it->second.open) return false;
    Runtime& rt = it->second;
    rt.open = false;
    rt.dragging = false;
    rt.resizing = false;
    const UIRect r = rectOf(id);
    event("gui.window.closed", id, r, source ? source : "close", "");
    if (mFocused == id) {
        mFocused.clear();
        std::string next;
        int bestLayer = -1000000;
        uint64_t bestSeq = 0;
        for (const auto& entry : mRuntime) {
            if (!entry.second.open) continue;
            const GuiElement* element = mLayout ? mLayout->get(entry.first) : nullptr;
            const int layer = element ? element->layer : 0;
            if (layer > bestLayer ||
                (layer == bestLayer && entry.second.focusSeq > bestSeq)) {
                next = entry.first;
                bestLayer = layer;
                bestSeq = entry.second.focusSeq;
            }
        }
        if (!next.empty()) focus(next);
    }
    if (!anyOpen() && mPointerLockSaved) {
        if (mRestorePointerLock) InputRouter::setPointerLock(true);
        mPointerLockSaved = false;
    }
    saveIfDue(true);
    return true;
}

bool GuiWindowManager::toggleWindow(const std::string& id, const char* source)
{
    if (isOpen(id)) return closeWindow(id, source);
    return openWindow(id, source);
}

bool GuiWindowManager::closeFocused(const char* source)
{
    std::string target = mFocused;
    if (target.empty() || !isOpen(target)) {
        // Fall back to the topmost open window.
        for (const auto& entry : mRuntime)
            if (entry.second.open) {
                if (target.empty()) target = entry.first;
            }
    }
    if (target.empty()) return false;
    return closeWindow(target, source);
}

bool GuiWindowManager::moveWindow(const std::string& id, float x, float y,
                                  const char* source)
{
    if (!isOpen(id)) return false;
    const UIRect previous = rectOf(id);
    UIRect next{previous.x, previous.y, previous.w, previous.h};
    // x/y are the requested top-left corner in design space.
    next.x = x;
    next.y = y;
    clampToScreen(next);
    snapToTargets(id, next);
    next = resolveOverlap(id, next, previous);
    setRect(id, next);
    saveIfDue(true);
    event("gui.window.moved", id, next, source ? source : "command", "");
    return true;
}

bool GuiWindowManager::resizeWindow(const std::string& id, float w, float h,
                                    const char* source)
{
    if (!isOpen(id)) return false;
    const GuiElement* element = mLayout ? mLayout->get(id) : nullptr;
    const UIRect previous = rectOf(id);
    UIRect next = previous;
    next.w = std::max(element ? element->minW : 160.0f, w);
    next.h = std::max(element ? element->minH : 80.0f, h);
    clampToScreen(next);
    setRect(id, next);
    saveIfDue(true);
    event("gui.window.resized", id, next, source ? source : "command", "");
    return true;
}

void GuiWindowManager::clampToScreen(UIRect& rect) const
{
    rect.w = std::min(rect.w, kDesignW);
    rect.h = std::min(rect.h, kDesignH);
    rect.x = std::max(0.0f, std::min(rect.x, kDesignW - rect.w));
    rect.y = std::max(0.0f, std::min(rect.y, kDesignH - rect.h));
}

bool GuiWindowManager::overlapsAny(const std::string& id,
                                   const UIRect& rect) const
{
    for (const auto& entry : mRuntime) {
        if (!entry.second.open || entry.first == id) continue;
        if (intersects(rect, rectOf(entry.first))) return true;
    }
    return false;
}

void GuiWindowManager::snapToTargets(const std::string& id, UIRect& rect) const
{
    const float snap = kSnapPx;
    UIRect candidate = rect;
    bool snapped = false;

    // Screen edges.
    if (std::fabs(candidate.x) <= snap) { candidate.x = 0.0f; snapped = true; }
    if (std::fabs(candidate.x + candidate.w - kDesignW) <= snap) {
        candidate.x = kDesignW - candidate.w;
        snapped = true;
    }
    if (std::fabs(candidate.y) <= snap) { candidate.y = 0.0f; snapped = true; }
    if (std::fabs(candidate.y + candidate.h - kDesignH) <= snap) {
        candidate.y = kDesignH - candidate.h;
        snapped = true;
    }

    // Other open windows: align edges or sit flush beside them, but never
    // accept a snap that creates an overlap.
    for (const auto& entry : mRuntime) {
        if (!entry.second.open || entry.first == id) continue;
        const UIRect other = rectOf(entry.first);
        auto trySnap = [&](float nx, float ny) {
            if (std::fabs(candidate.x - nx) <= snap ||
                std::fabs(candidate.y - ny) <= snap) {
                UIRect test = candidate;
                test.x = nx;
                test.y = ny;
                if (!intersects(test, other)) {
                    candidate = test;
                    snapped = true;
                }
            }
        };
        trySnap(other.x, candidate.y);
        trySnap(other.x + other.w - candidate.w, candidate.y);
        trySnap(other.x + other.w, candidate.y);
        trySnap(other.x - candidate.w, candidate.y);
        trySnap(candidate.x, other.y);
        trySnap(candidate.x, other.y + other.h - candidate.h);
        trySnap(candidate.x, other.y + other.h);
        trySnap(candidate.x, other.y - candidate.h);
    }

    if (snapped) rect = candidate;
}

UIRect GuiWindowManager::resolveOverlap(const std::string& id, UIRect rect,
                                        const UIRect& previous) const
{
    for (int pass = 0; pass < 3; ++pass) {
        bool moved = false;
        for (const auto& entry : mRuntime) {
            if (!entry.second.open || entry.first == id) continue;
            const UIRect other = rectOf(entry.first);
            if (!intersects(rect, other)) continue;
            const float pushLeft = other.x - (rect.x + rect.w);
            const float pushRight = (other.x + other.w) - rect.x;
            const float pushUp = other.y - (rect.y + rect.h);
            const float pushDown = (other.y + other.h) - rect.y;
            const float dx = std::fabs(pushLeft) < std::fabs(pushRight)
                ? pushLeft : pushRight;
            const float dy = std::fabs(pushUp) < std::fabs(pushDown)
                ? pushUp : pushDown;
            if (std::fabs(dx) <= std::fabs(dy)) rect.x += dx;
            else rect.y += dy;
            clampToScreen(rect);
            moved = true;
        }
        if (!moved) break;
    }
    if (overlapsAny(id, rect)) {
        event("gui.window.overlap", id, rect, "drag",
              "overlap prevention could not place the window");
        return previous;
    }
    return rect;
}

void GuiWindowManager::beginFrame()
{
    ensureLoaded();
    if (!UISys::gWindow) return;
    GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
    double mx = 0.0, my = 0.0;
    InputRouter::cursorPos(UISys::gWindow, &mx, &my);
    double fbx = mx, fby = my;
    cs.cursorWindowToScreen(mx, my, fbx, fby);
    mCursorX = cs.screenToDesignX((float)fbx);
    mCursorY = cs.screenToDesignY((float)fby);

    const bool down = UISys::gMouseDown;
    const bool editMode = UISys::gUiEditMode;

    if (!editMode && down && !mPrevDown) {
        const std::string hit = topmostAt(mCursorX, mCursorY);
        if (!hit.empty()) {
            focus(hit);
            const UIRect r = rectOf(hit);
            Runtime& rt = runtime(hit);
            const bool overTitle = mCursorY >= r.y && mCursorY <= r.y + kTitleH;
            const bool overClose = overTitle &&
                mCursorX >= r.x + r.w - 34.0f;
            const bool overResize =
                mCursorX >= r.x + r.w - kResizeHandle &&
                mCursorY >= r.y + r.h - kResizeHandle;
            const GuiElement* element = mLayout ? mLayout->get(hit) : nullptr;
            const bool draggable = !element || element->draggable;
            const bool resizable = !element || element->resizable;
            if (overTitle && !overClose && draggable) {
                rt.dragging = true;
                rt.dragOffsetX = mCursorX - r.x;
                rt.dragOffsetY = mCursorY - r.y;
                UISys::gMouseClickEdge = false;
                UISys::gMouseClickEdgeFramesRemaining = 0;
            } else if (overResize && resizable) {
                rt.resizing = true;
                rt.startX = mCursorX;
                rt.startY = mCursorY;
                rt.startW = r.w;
                rt.startH = r.h;
                UISys::gMouseClickEdge = false;
                UISys::gMouseClickEdgeFramesRemaining = 0;
            }
        }
    }
    mPrevDown = down;

    if (!down) {
        bool wasActive = false;
        for (auto& entry : mRuntime) {
            if (entry.second.dragging || entry.second.resizing) wasActive = true;
            entry.second.dragging = false;
            entry.second.resizing = false;
        }
        if (wasActive) saveIfDue(true);
    } else {
        const uint64_t now = nowMs();
        for (auto& entry : mRuntime) {
            Runtime& rt = entry.second;
            if (!rt.open || (!rt.dragging && !rt.resizing)) continue;
            const std::string& id = entry.first;
            const GuiElement* element = mLayout ? mLayout->get(id) : nullptr;
            const UIRect previous = rectOf(id);
            UIRect next = previous;
            if (rt.dragging) {
                next.x = mCursorX - rt.dragOffsetX;
                next.y = mCursorY - rt.dragOffsetY;
                clampToScreen(next);
                snapToTargets(id, next);
                next = resolveOverlap(id, next, previous);
                if (next.x != previous.x || next.y != previous.y) {
                    setRect(id, next);
                    markDirty();
                    if (now - rt.lastMoveLogMs >= 250) {
                        rt.lastMoveLogMs = now;
                        event("gui.window.moved", id, next, "drag", "");
                    }
                }
            } else if (rt.resizing) {
                const float minW = element ? element->minW : 160.0f;
                const float minH = element ? element->minH : 80.0f;
                next.w = std::max(minW, rt.startW + (mCursorX - rt.startX));
                next.h = std::max(minH, rt.startH + (mCursorY - rt.startY));
                clampToScreen(next);
                if (next.w != previous.w || next.h != previous.h) {
                    setRect(id, next);
                    markDirty();
                    if (now - rt.lastResizeLogMs >= 250) {
                        rt.lastResizeLogMs = now;
                        event("gui.window.resized", id, next, "resize", "");
                    }
                }
            }
        }
    }
}

bool GuiWindowManager::window(GLFWwindow* glfw, const std::string& id)
{
    if (!isOpen(id)) return false;
    ensureLoaded();
    GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
    const UIRect design = rectOf(id);
    UiInputOwnership::instance().registerDesignRegion(
        "gui.window:" + id, design, 1);
    const GuiElement* element = mLayout ? mLayout->get(id) : nullptr;

    const glm::vec4 bg = element ? element->getBackgroundColorVec()
                                 : glm::vec4(0.04f, 0.05f, 0.08f, 0.94f);
    uiDrawRect(cs.designToScreen(design), bg, id.c_str());
    uiDrawRectOutline(cs.designToScreen(design), {0.45f, 0.75f, 1.0f, 0.85f},
                      "window-border");

    const UIRect title{design.x, design.y, design.w, kTitleH};
    uiDrawRect(cs.designToScreen(title), {0.10f, 0.16f, 0.24f, 0.98f},
               "window-title");
    uiDrawText(labelFor(element, id), cs.designToScreenX(design.x + 10.0f),
               cs.designToScreenY(design.y + 7.0f), 0.30f,
               {0.92f, 0.96f, 1.0f, 1.0f});

    char closeId[160];
    std::snprintf(closeId, sizeof(closeId), "gui-window-close-%s", id.c_str());
    if (glfw && uiButton(glfw, "X",
                         {design.x + design.w - 28.0f, design.y + 4.0f,
                          22.0f, 20.0f},
                         {0.30f, 0.12f, 0.12f, 0.98f}, closeId).clicked) {
        closeWindow(id, "close_button");
        return false;
    }

    // Corner grip. It is visual; the hit area is checked in beginFrame.
    uiDrawRect(cs.designToScreen({design.x + design.w - 14.0f,
                                  design.y + design.h - 14.0f, 10.0f, 10.0f}),
               {0.45f, 0.75f, 1.0f, 0.55f}, "window-resize-grip");
    return true;
}

void GuiWindowManager::endFrame()
{
    saveIfDue(false);
}

bool GuiWindowManager::pointerInsideOpenWindow() const
{
    if (!mLoaded || !anyOpen() || !UISys::gWindow) return false;
    GuiCoordinateSystem& cs = GuiCoordinateSystem::instance();
    double mx = 0.0, my = 0.0;
    InputRouter::cursorPos(UISys::gWindow, &mx, &my);
    double fbx = mx, fby = my;
    cs.cursorWindowToScreen(mx, my, fbx, fby);
    const float dx = cs.screenToDesignX((float)fbx);
    const float dy = cs.screenToDesignY((float)fby);
    return !topmostAt(dx, dy).empty();
}

void GuiWindowManager::tick()
{
    ensureLoaded();
    saveIfDue(false);
}

void GuiWindowManager::saveIfDue(bool force)
{
    if (!mDirty && !force) return;
    const uint64_t now = nowMs();
    if (!force && now - mLastSaveMs < kSaveIntervalMs) return;
    GuiLayoutManager::instance().saveLayout(kLayoutPath);
    mDirty = false;
    mLastSaveMs = now;
}

void GuiWindowManager::event(const char* name, const std::string& id,
                             const UIRect& r, const char* source,
                             const char* reason) const
{
    const GuiElement* element = mLayout ? mLayout->get(id) : nullptr;
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Gui,
        std::string(name) == "gui.window.overlap" ? StructuredLevel::Errors
                                                  : StructuredLevel::Important,
        name, id, reason ? reason : "", 0,
        {{"window", id}, {"x", r.x}, {"y", r.y}, {"w", r.w}, {"h", r.h},
         {"layer", element ? element->layer : 0},
         {"source", source ? source : ""}, {"reason", reason ? reason : ""}},
        __FILE__, __LINE__, __FUNCTION__);
}
