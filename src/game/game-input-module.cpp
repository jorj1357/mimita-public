// Owner spec: docs/specs/input/input-router.md#R-INPUT-CONSOLE-01
// 2026-11-14
// Host-dispatched input handlers for the active game generation.

#include "game/game-input-module.h"
#include "luau/luau-app-ui.h"
#include "input/input-commands.h"
#include "input/input-router.h"
#include "renderer/renderer.h"
extern Renderer* gRenderer;
#include "debug/structured-log.h"

#include <string>
#include <vector>
#include <cstdio>
#include <nlohmann/json.hpp>
#include <chrono>

#include <GLFW/glfw3.h>

#include "auth/auth-popup.h"
#include "devtools/terminal.h"
#include "gui/gui-bindings.h"
#include "gui/gui-editor.h"
#include "gui/gui-text-focus.h"
#include "gui/ui-input-ownership.h"
#include "gui/ui-scroll-navigation.h"
#include "gui/ui-scale.h"
#include "gui/ui-system-internal.h"
#include "gui/hud/chat-window.h"
#include "gui/menus/sign-in-menu.h"
#include "gui/menus/server-info-menu.h"
#include "gui/menus/online-menu.h"
#include "gui/menus/pause-menu.h"
#include "gui/password-popup.h"
#include "mapeditor/map-editor.h"
#include "avatar/avatar-editor.h"
#include "luau/luau-script-host.h"
#include "network/multiplayer-context.h"
#include "update/update-client.h"
#include "notifications/notifications.h"
#include "game/resident-state-module.h"

void requestSendChatMessage(const std::string& message);

namespace mimita::game {

namespace {
// GLFW sends a character event after the grave key event. The key event may
// open the terminal, so consume that same key's text event before it reaches
// the newly focused command line.
bool suppressConsoleToggleCharacter = false;
}

// One keyboard dispatch owner for host-forwarded, resident and agent-injected
// key events. Priority: modal terminal/pause, auth/menus, chat, text fields,
// map editor shortcuts, then GUI bindings.
void dispatchKeyEventToOwners(int key, int action, int mods) {
    if (action != GLFW_PRESS && action != GLFW_REPEAT) return;

    // The hot DLL has its own static GLFW copy, so frame-level key polling
    // cannot see the resident window. Handle the two global modal keys on the
    // host-dispatched event path.
    if (action == GLFW_PRESS && key == GLFW_KEY_GRAVE_ACCENT) {
        Terminal::instance().toggle();
        suppressConsoleToggleCharacter = true;
        return;
    }
    if (action == GLFW_PRESS && key == GLFW_KEY_ESCAPE) {
        GLFWwindow* window = gRenderer ? gRenderer->window : nullptr;
        if (Terminal::instance().isOpen()) {
            Terminal::instance().toggle();
            return;
        }
        if (PasswordPopup::isOpen()) {
            if (window) PasswordPopup::handleKey(window, GLFW_KEY_ESCAPE, GLFW_PRESS);
            return;
        }
        if (PauseMenu::isOpen()) {
            if (window) PauseMenu::handleKey(window, GLFW_KEY_ESCAPE, GLFW_PRESS);
            return;
        }
    }

    // An open terminal owns typing before editor shortcuts, matching the
    // resident InputCommandSystem callback's established priority.
    if (Terminal::instance().isOpen()) {
        Terminal::instance().handleKey(key, mods);
        return;
    }

    authPopupHandleKey(key, action);
    signInMenuHandleKey(key, action);
    if (avatarEditorHandleKey(key, action, mods)) return;
    serverInfoMenuHandleKey(key, action, mods);
    onlineMenuHandleKey(key, action);
    std::string chatMsg;
    const bool consumed = handleChatWindowKey(
        gChatWindowState, key, action, mods, nullptr,
        gChatUiTickClock, chatMsg);
    if (!chatMsg.empty()) requestSendChatMessage(chatMsg);
    if (consumed) return;

    // R-UI-TEXT-FOCUS-01: a focused gameplay-window field owns typing before
    // editor shortcuts and gameplay. Terminal and chat were handled above and
    // still win when they are open.
    if (!Terminal::instance().isOpen() && !gChatWindowState.open &&
        GuiTextFocus::instance().handleKey(key, action, mods)) return;
    if (!Terminal::instance().isOpen() && !gChatWindowState.open &&
        LuauAppUi::handleKey(key, action, mods)) return;

    // A visibly rendered JOIN action owns K before the updater prompt on this
    // host/agent dispatch path too. Terminal, chat, Luau UI and text fields
    // already returned above.
    if (!Terminal::instance().isOpen() && !gChatWindowState.open &&
        !MapEditor::instance().wantsTextInput() &&
        key == GLFW_KEY_K &&
        NotificationSystem::instance().activateLatestJoinAction())
        return;

    // The active updater prompt owns J/K before gameplay, editor, and GUI
    // bindings, but never before terminal/chat/text input.
    if (!MapEditor::instance().wantsTextInput() &&
        UpdateClient::handlePromptKey(key, action)) return;

    // Route host-dispatched keyboard events through the same editor owners as
    // the resident callback. A focused field gets text editing priority;
    // otherwise the editor handles its map shortcuts.
    if (MapEditor::instance().active() || MapEditor::instance().playtestActive()) {
        if (MapEditor::instance().handleTextKey(key, mods, action)) return;
    }

    // R-GUI-SCROLL-OWNERSHIP-01: host and agent keys use this dispatch path.
    if (!MapEditor::instance().wantsTextInput() &&
        uiQueueScrollNavigation(gRenderer ? gRenderer->window : nullptr, key, mods))
        return;
    if (MapEditor::instance().active() &&
        MapEditor::instance().handleKey(key, mods, action)) return;

    guiBindingsHandleKey(key, action, mods);
}

void handleGameInputKey(int key, int scancode, int action, int mods) {
    InputCommandSystem::instance().ingestHostKey(key, scancode, action, mods);
    {
        static std::uint64_t lastKeyLogMs = 0;
        const auto nowMs = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count());
        if (action == GLFW_PRESS && nowMs - lastKeyLogMs >= 250) {
            lastKeyLogMs = nowMs;
            StructuredLogger::instance().writeEvent(
                StructuredCategory::General, StructuredLevel::Important,
                "input.host-key", "input", "resident key event reached game DLL", 0,
                nlohmann::json{{"key", key}, {"action", action}, {"mods", mods}},
                __FILE__, __LINE__, __FUNCTION__);
        }
    }
    dispatchKeyEventToOwners(key, action, mods);
}

void handleAgentKeyInput(int key, int action, int mods) {
    InputRouter::ingestKey(key, 0, action, mods,
                           InputRouter::Source::Agent);
    dispatchKeyEventToOwners(key, action, mods);
}

void handleGameInputChar(unsigned int codepoint) {
    if (suppressConsoleToggleCharacter) {
        suppressConsoleToggleCharacter = false;
        if (codepoint == '`' || codepoint == '~') return;
    }
    authPopupHandleChar(codepoint);
    signInMenuHandleChar(codepoint);
    if (avatarEditorHandleChar(codepoint)) return;
    serverInfoMenuHandleChar(codepoint);
    onlineMenuHandleChar(codepoint);
    handleChatWindowChar(gChatWindowState, codepoint);
    if (MapEditor::instance().handleChar(codepoint)) return;
    if (LuauAppUi::handleChar(codepoint)) return;
    // R-UI-TEXT-FOCUS-01: typed characters reach only the focused gameplay
    // window field and never gameplay. Terminal and chat keep priority.
    if (!Terminal::instance().isOpen() && !gChatWindowState.open &&
        GuiTextFocus::instance().handleChar(codepoint)) return;
    guiBindingsHandleChar(codepoint);
    Terminal::instance().handleChar(codepoint);
    GuiEditor::instance().handleChar(codepoint);
}

void handleGameInputScroll(double xOffset, double yOffset, int mods) {
    (void)xOffset;
    if ((mods & GLFW_MOD_CONTROL) != 0) {
        UiScale::adjustWheel(yOffset, "ctrl_wheel");
        return;
    }
    Terminal::instance().handleScroll(yOffset);
    // UI consumes the wheel during its next draw. Keep the editor camera still
    // while the pointer is over a UI region, including a panel's children.
    GLFWwindow* window = gRenderer ? gRenderer->window : nullptr;
    const bool scrollHovered =
        UiInputOwnership::instance().scrollRegionHovered(window);
    const bool uiHovered =
        !UiInputOwnership::instance().pointerOwner(window).empty();
    if (MapEditor::instance().active() && yOffset != 0.0) {
        double cursorX = 0.0, cursorY = 0.0;
        if (window) InputRouter::cursorPos(window, &cursorX, &cursorY);
        const std::string owner = UiInputOwnership::instance().pointerOwner(window);
        const bool captured = UiInputOwnership::instance().pointerCaptured(window);
        const char* route = scrollHovered ? "ui_scroll" : captured ? "pointer_capture_or_ui"
            : uiHovered ? "ui" : MapEditor::instance().wantsTextInput() ? "text_focus"
            : "editor_camera";
        StructuredLogger::instance().writeEvent(
            StructuredCategory::Gui, StructuredLevel::Important,
            "ui.scroll.route", "R-GUI-SCROLL-OWNERSHIP-01",
            "map editor wheel input routing decision", 0,
            {{"delta", yOffset}, {"owner", owner}, {"scroll_hovered", scrollHovered},
             {"pointer_captured", captured}, {"window_cursor", {cursorX, cursorY}},
             {"route", route}}, __FILE__, __LINE__, __FUNCTION__);
    }
    UISys::gScrollYOffset = !MapEditor::instance().active() ||
        scrollHovered ? yOffset : 0.0;
    if (UiInputOwnership::instance().pointerCaptured(window)) return;
    if (scrollHovered) return;
    if (yOffset != 0.0 && MapEditor::instance().active() && uiHovered) {
        UISys::gScrollYOffset = 0.0;
        return;
    }
    if (yOffset != 0.0 && MapEditor::instance().active() &&
        !MapEditor::instance().wantsTextInput()) {
        MapEditor::instance().handleScroll(yOffset);
        UISys::gScrollYOffset = 0.0;
        return;
    }
    // A live world script may use the wheel as a tool input (grab distance).
    if (yOffset != 0.0 && LuauScriptHost::loaded()) {
        auto* context = ::mimita::game::mpContextPtr();
        if (context && context->active) {
            char command[64];
            std::snprintf(command, sizeof(command), "luau_scroll %.3f", yOffset);
            MimitaNet::mpSendServerCommand(*context, command);
        }
    }
}

void handleGameInputDrop(int count, const char** paths) {
    std::vector<std::string> luaPaths;
    luaPaths.reserve(static_cast<std::size_t>(std::max(0, count)));
    for (int i = 0; i < count; ++i)
        if (paths && paths[i]) luaPaths.emplace_back(paths[i]);
    if (!luaPaths.empty())
        LuauAppUi::queueDrop(luaPaths);
    avatarEditorHandleDrop(count, paths);
}

void handleGameInputEvent(const mimita::host::GameInputEventV1& event) {
    if (event.version != 2 ||
        event.structSize < sizeof(mimita::host::GameInputEventV1)) {
        return;
    }
    switch (event.kind) {
        case mimita::host::GameInputKind::Key:
            handleGameInputKey(event.key, event.scancode, event.action, event.mods);
            break;
        case mimita::host::GameInputKind::Char:
            handleGameInputChar(event.codepoint);
            break;
        case mimita::host::GameInputKind::Scroll:
            handleGameInputScroll(event.scrollX, event.scrollY, event.mods);
            break;
        case mimita::host::GameInputKind::MouseButton:
            if (event.action == GLFW_PRESS) {
                StructuredLogger::instance().writeEvent(
                    StructuredCategory::General, StructuredLevel::Important,
                    "input.host-mouse", "input",
                    "resident mouse-button event reached game DLL", 0,
                    nlohmann::json{{"button", event.key},
                                   {"action", event.action},
                                   {"mods", event.mods}},
                    __FILE__, __LINE__, __FUNCTION__);
            }
            InputRouter::ingestMouseButton(event.key, event.action,
                                           InputRouter::Source::Host);
            break;
        case mimita::host::GameInputKind::Cursor:
            InputRouter::ingestCursor(event.cursorX, event.cursorY,
                                      InputRouter::Source::Host);
            break;
        case mimita::host::GameInputKind::Drop: {
            const char* paths[8] = {};
            const std::uint32_t count = event.pathCount < 8 ? event.pathCount : 8;
            for (std::uint32_t i = 0; i < count; ++i) paths[i] = event.paths[i];
            handleGameInputDrop(static_cast<int>(count), paths);
            break;
        }
    }
}

}  // namespace mimita::game
