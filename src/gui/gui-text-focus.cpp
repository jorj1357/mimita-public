#include "gui/gui-text-focus.h"

#include "gui/gui-window.h"
#include "gui/ui-text-input.h"
#include "debug/structured-log.h"

#include <GLFW/glfw3.h>

std::string GuiTextFocus::keyFor(const std::string& windowId,
                                 const std::string& fieldId)
{
    return windowId + "." + fieldId;
}

GuiTextFocus& GuiTextFocus::instance()
{
    static GuiTextFocus focus;
    return focus;
}

UITextInputState& GuiTextFocus::field(const std::string& windowId,
                                      const std::string& fieldId)
{
    return mStates[keyFor(windowId, fieldId)];
}

void GuiTextFocus::bind(const std::string& windowId,
                        const std::string& fieldId)
{
    mWindowId = windowId;
    mFieldId = fieldId;
    mBoundKey = keyFor(windowId, fieldId);
}

void GuiTextFocus::unbind(const std::string& windowId)
{
    if (mWindowId != windowId) return;
    mWindowId.clear();
    mFieldId.clear();
    mBoundKey.clear();
}

bool GuiTextFocus::focused() const
{
    if (mBoundKey.empty()) return false;
    const auto it = mStates.find(mBoundKey);
    return it != mStates.end() && it->second.focused;
}

void GuiTextFocus::setText(const std::string& windowId,
                           const std::string& fieldId,
                           const std::string& text)
{
    UITextInputState& state = field(windowId, fieldId);
    state.value = text;
    state.cursorPos = static_cast<int>(state.value.size());
    state.selectionStart = -1;
}

std::string GuiTextFocus::text(const std::string& windowId,
                               const std::string& fieldId) const
{
    const auto it = mStates.find(keyFor(windowId, fieldId));
    return it == mStates.end() ? std::string() : it->second.value;
}

void GuiTextFocus::clear(const std::string& windowId)
{
    const auto it = mStates.find(keyFor(windowId, mFieldId));
    if (!mWindowId.empty() && mWindowId == windowId &&
        it != mStates.end())
    {
        it->second.value.clear();
        it->second.cursorPos = 0;
        it->second.selectionStart = -1;
        it->second.focused = false;
    }
    // Also clear any other field owned by this window so a closed window never
    // keeps stale focus or text.
    const std::string prefix = windowId + ".";
    for (auto& entry : mStates)
    {
        if (entry.first.rfind(prefix, 0) == 0)
        {
            entry.second.value.clear();
            entry.second.cursorPos = 0;
            entry.second.selectionStart = -1;
            entry.second.focused = false;
        }
    }
    unbind(windowId);
}

bool GuiTextFocus::handleChar(unsigned int codepoint)
{
    if (!focused()) return false;
    UITextInputOptions opts;
    opts.maxLength = 48;
    opts.selectAllOnFocus = true;
    UITextInputState& state = mStates[mBoundKey];
    if (!uiTextInputHandleChar(state, codepoint, opts)) return false;
    // R-UI-TEXT-FOCUS-01: prove the typed character reached only the field.
    // Log the codepoint and length, never the field text itself.
    StructuredLogger::instance().writeEvent(
        StructuredCategory::Gui, StructuredLevel::Important,
        "gui.text-focus.char", mWindowId + "." + mFieldId,
        "typed character consumed by the focused gameplay field", 0,
        {{"window", mWindowId}, {"field", mFieldId},
         {"codepoint", codepoint},
         {"value_length", state.value.size()}},
        __FILE__, __LINE__, __func__);
    return true;
}

bool GuiTextFocus::handleKey(int key, int action, int mods)
{
    if (action != GLFW_PRESS && action != GLFW_REPEAT) return false;
    if (!focused()) return false;

    UITextInputState& state = mStates[mBoundKey];
    UITextInputOptions opts;
    opts.maxLength = 48;
    opts.selectAllOnFocus = true;

    if (key == GLFW_KEY_ESCAPE || key == GLFW_KEY_TAB)
    {
        state.focused = false;
        GuiWindowManager::instance().closeWindow(
            mWindowId, key == GLFW_KEY_ESCAPE ? "key_escape" : "key_tab");
        return true;
    }
    if (key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER)
    {
        state.focused = false;
        return true;
    }
    uiTextInputHandleKey(glfwGetCurrentContext(), state, key, action, mods,
                         opts);
    return true;
}
