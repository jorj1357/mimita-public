#pragma once
// R-GUI-WINDOW-01: gameplay panels are floating windows. Rectangles live in
// config/gui/rpg-windows.json (GuiLayout, live-editable); open state, focus and
// drag/resize belong to this runtime. One hit owner: a click on a window never
// reaches the scene or a control behind it.

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

struct UIRect;
struct GLFWwindow;
class GuiLayout;

class GuiWindowManager
{
public:
    static GuiWindowManager& instance();

    // Hot reload and throttled persistence. Call once per UI pass.
    void tick();

    bool isOpen(const std::string& id) const;
    bool anyOpen() const;
    const std::string& focused() const { return mFocused; }

    bool openWindow(const std::string& id, const char* source);
    bool closeWindow(const std::string& id, const char* source);
    bool toggleWindow(const std::string& id, const char* source);
    bool closeFocused(const char* source);
    // Design-space placement for authoring and deterministic tests. Applies
    // the same clamp/snap/overlap rules as drag.
    bool moveWindow(const std::string& id, float x, float y, const char* source);
    bool resizeWindow(const std::string& id, float w, float h, const char* source);

    // Frame: beginFrame(); for (id : drawOrder()) window(glfw, id) + content;
    // endFrame().
    void beginFrame();
    std::vector<std::string> drawOrder() const;
    bool window(GLFWwindow* glfw, const std::string& id);
    UIRect contentRect(const std::string& id) const;
    void endFrame();

    // True when the cursor is over any open window. Gameplay pointer actions
    // use this so a GUI click cannot also fire a weapon.
    bool pointerInsideOpenWindow() const;

    const char* layoutPath() const { return kLayoutPath; }

private:
    static constexpr const char* kLayoutPath = "config/gui/rpg-windows.json";
    static constexpr float kTitleH = 28.0f;
    static constexpr float kSnapPx = 12.0f;
    static constexpr uint64_t kSaveIntervalMs = 500;

    struct Runtime
    {
        bool open = false;
        uint64_t focusSeq = 0;
        bool dragging = false;
        bool resizing = false;
        float dragOffsetX = 0.0f;
        float dragOffsetY = 0.0f;
        float startX = 0.0f;
        float startY = 0.0f;
        float startW = 0.0f;
        float startH = 0.0f;
        uint64_t lastMoveLogMs = 0;
        uint64_t lastResizeLogMs = 0;
    };

    GuiWindowManager() = default;

    void ensureLoaded();
    Runtime& runtime(const std::string& id);
    const Runtime* findRuntime(const std::string& id) const;
    UIRect rectOf(const std::string& id) const;
    void setRect(const std::string& id, const UIRect& rect);
    std::string topmostAt(float designX, float designY) const;
    bool overlapsAny(const std::string& id, const UIRect& rect) const;
    UIRect resolveOverlap(const std::string& id, UIRect rect,
                          const UIRect& previous) const;
    void snapToTargets(const std::string& id, UIRect& rect) const;
    void focus(const std::string& id);
    void clampToScreen(UIRect& rect) const;
    void saveIfDue(bool force);
    void markDirty() { mDirty = true; }
    void event(const char* name, const std::string& id, const UIRect& r,
               const char* source, const char* reason) const;

    GuiLayout* mLayout = nullptr;
    bool mLoaded = false;
    bool mDirty = false;
    uint64_t mLastSaveMs = 0;
    uint64_t mFocusCounter = 0;
    std::string mFocused;
    bool mPointerLockSaved = false;
    bool mRestorePointerLock = false;
    float mCursorX = 0.0f;
    float mCursorY = 0.0f;
    bool mPrevDown = false;
    std::unordered_map<std::string, Runtime> mRuntime;
};
