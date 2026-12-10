#pragma once
// R-UI-TEXT-FOCUS-01: one owner for gameplay-window text focus. A gameplay
// window field (for example the inventory search box) registers here each
// frame; when its UITextInputState is focused, typed characters and editing
// keys reach only that field. Terminal and chat still take priority because
// the input dispatcher checks them before this owner.
//
// Does NOT own the fields themselves or their rendering; it only routes input
// and unbinds/clears the tracked field.

#include <string>
#include <unordered_map>

#include "gui/ui-text-input.h"

class GuiTextFocus
{
public:
    static GuiTextFocus& instance();

    // Persistent field state keyed by window + field. The HUD renders this
    // state; a command may prefill it before the window opens.
    UITextInputState& field(const std::string& windowId,
                            const std::string& fieldId);

    // Mark the field that may receive typing this frame. The field must still
    // report focused == true for input to be consumed.
    void bind(const std::string& windowId, const std::string& fieldId);
    void unbind(const std::string& windowId);

    // True when a bound field is focused and therefore owns typing.
    bool focused() const;
    bool active() const { return focused(); }

    const std::string& windowId() const { return mWindowId; }
    const std::string& fieldId() const { return mFieldId; }

    void setText(const std::string& windowId, const std::string& fieldId,
                 const std::string& text);
    std::string text(const std::string& windowId,
                     const std::string& fieldId) const;

    // Clear focus and the field value for one window (called on close).
    void clear(const std::string& windowId);

    // Input dispatch. Returns true when the event was consumed by the focused
    // field and must not reach gameplay.
    bool handleChar(unsigned int codepoint);
    bool handleKey(int key, int action, int mods);

private:
    GuiTextFocus() = default;

    static std::string keyFor(const std::string& windowId,
                              const std::string& fieldId);

    std::unordered_map<std::string, UITextInputState> mStates;
    std::string mWindowId;
    std::string mFieldId;
    std::string mBoundKey;
};
