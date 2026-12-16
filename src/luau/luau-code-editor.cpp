#include "luau/luau-code-editor.h"

#include "debug/structured-log.h"
#include "game/window-bridge-module.h"
#include "gui/gui-layout.h"
#include "gui/ui-system.h"
#include "luau/luau-runtime.h"

#include <GLFW/glfw3.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace {

constexpr std::size_t kSourceLimit = 256 * 1024;
constexpr std::size_t kUndoLimit = 64;
constexpr float kDesignWidth = 1920.0f;
constexpr float kDesignHeight = 1080.0f;

struct Snapshot {
    std::string source;
    int cursor = 0;
    int selection = -1;
};

bool gOpen = false;
bool gFocused = false;
std::string gMapId;
std::string gProjectId;
std::string gScriptId;
std::string gScriptPath;
std::string gScriptSourceHash;
std::string gProjectRevision;
std::string gSource = "-- Luau scratchpad\nreturn 1 + 2\n";
std::string gBaselineSource = gSource;
std::string gStatus = "Edit the buffer, then select Run.";
std::string gBufferId = "scratch-1";
int gCursor = static_cast<int>(gSource.size());
int gSelection = -1;
int gTopLine = 0;
int gDesiredColumn = -1;
unsigned int gRunSequence = 0;
bool gRenderSubmitted = false;
bool gLayoutFailureReported = false;
std::vector<Snapshot> gUndo;
std::vector<Snapshot> gRedo;

void emit(const char* event, const char* reason,
          const nlohmann::json& fields)
{
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important, event, "",
        reason, 0, fields, __FILE__, __LINE__, __func__);
}

int previousCharacter(const std::string& text, int position)
{
    int result = std::max(0, position - 1);
    while (result > 0 &&
           (static_cast<unsigned char>(text[static_cast<std::size_t>(result)]) & 0xC0) == 0x80)
        --result;
    return result;
}

int nextCharacter(const std::string& text, int position)
{
    int result = std::min(static_cast<int>(text.size()), position + 1);
    while (result < static_cast<int>(text.size()) &&
           (static_cast<unsigned char>(text[static_cast<std::size_t>(result)]) & 0xC0) == 0x80)
        ++result;
    return result;
}

void beginSelection(bool shift)
{
    if (shift) {
        if (gSelection < 0)
            gSelection = gCursor;
    } else {
        gSelection = -1;
    }
}

bool hasSelection()
{
    return gSelection >= 0 && gSelection != gCursor;
}

std::pair<int, int> selectionBounds()
{
    return {std::min(gSelection, gCursor), std::max(gSelection, gCursor)};
}

void pushUndo()
{
    gUndo.push_back({gSource, gCursor, gSelection});
    if (gUndo.size() > kUndoLimit)
        gUndo.erase(gUndo.begin());
    gRedo.clear();
}

void deleteSelection()
{
    if (!hasSelection()) return;
    const auto bounds = selectionBounds();
    gSource.erase(static_cast<std::size_t>(bounds.first),
                  static_cast<std::size_t>(bounds.second - bounds.first));
    gCursor = bounds.first;
    gSelection = -1;
}

bool insertText(std::string text)
{
    if (text.empty()) return true;
    std::string normalized;
    normalized.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        const unsigned char ch = static_cast<unsigned char>(text[i]);
        if (ch == '\r') {
            if (i + 1 < text.size() && text[i + 1] == '\n') ++i;
            normalized.push_back('\n');
        } else if (ch == '\n' || ch == '\t' || ch >= 32) {
            normalized.push_back(static_cast<char>(ch));
        }
    }
    const std::size_t replaced = hasSelection()
        ? static_cast<std::size_t>(selectionBounds().second - selectionBounds().first)
        : 0;
    if (gSource.size() - replaced + normalized.size() > kSourceLimit) {
        emit("code_editor.scratchpad.limit_rejected", "source_limit",
             {{"buffer_id", gBufferId}, {"source_bytes", gSource.size()},
              {"limit_bytes", kSourceLimit}, {"reason", "source_limit"}});
        gStatus = "Source limit reached (256 KiB).";
        return false;
    }
    pushUndo();
    deleteSelection();
    gSource.insert(static_cast<std::size_t>(gCursor), normalized);
    gCursor += static_cast<int>(normalized.size());
    gDesiredColumn = -1;
    gStatus = gProjectId.empty()
        ? "Unsaved scratch buffer."
        : "Unsaved project script " + gScriptId + ".";
    return true;
}

std::pair<int, int> lineBounds(int position)
{
    position = std::clamp(position, 0, static_cast<int>(gSource.size()));
    const std::size_t lineStart = position == 0 ? 0 :
        gSource.rfind('\n', static_cast<std::size_t>(position - 1));
    const int start = lineStart == std::string::npos
        ? 0 : static_cast<int>(lineStart + 1);
    const std::size_t lineEnd = gSource.find('\n', static_cast<std::size_t>(position));
    return {start, lineEnd == std::string::npos
        ? static_cast<int>(gSource.size()) : static_cast<int>(lineEnd)};
}

int currentLine()
{
    return static_cast<int>(std::count(gSource.begin(),
        gSource.begin() + std::clamp(gCursor, 0, static_cast<int>(gSource.size())), '\n'));
}

int lineStartAt(int line)
{
    int position = 0;
    while (line > 0 && position < static_cast<int>(gSource.size())) {
        const std::size_t next = gSource.find('\n', static_cast<std::size_t>(position));
        if (next == std::string::npos) return static_cast<int>(gSource.size());
        position = static_cast<int>(next + 1);
        --line;
    }
    return position;
}

int lineCount()
{
    return 1 + static_cast<int>(std::count(gSource.begin(), gSource.end(), '\n'));
}

void ensureCursorVisible(int visibleLines)
{
    const int line = currentLine();
    if (line < gTopLine) gTopLine = line;
    else if (line >= gTopLine + visibleLines)
        gTopLine = line - visibleLines + 1;
    gTopLine = std::clamp(gTopLine, 0, std::max(0, lineCount() - 1));
}

void moveCursor(int destination, bool shift)
{
    beginSelection(shift);
    gCursor = std::clamp(destination, 0, static_cast<int>(gSource.size()));
}

void moveVertical(int delta, bool shift)
{
    const auto bounds = lineBounds(gCursor);
    if (gDesiredColumn < 0) gDesiredColumn = gCursor - bounds.first;
    const int line = currentLine() + delta;
    if (line < 0 || line >= lineCount()) return;
    const int start = lineStartAt(line);
    const auto targetBounds = lineBounds(start);
    moveCursor(std::min(start + gDesiredColumn, targetBounds.second), shift);
}

void runSource()
{
    if (gSource.size() > kSourceLimit) {
        emit("code_editor.scratchpad.limit_rejected", "source_limit",
             {{"buffer_id", gBufferId}, {"source_bytes", gSource.size()},
              {"limit_bytes", kSourceLimit}, {"reason", "source_limit"}});
        gStatus = "Source limit reached (256 KiB).";
        return;
    }
    const unsigned int run = ++gRunSequence;
    // Scratchpad Run is default-deny: os/io/debug/require are stripped by the
    // runtime and no creative.* capability is granted without a manifest.
    const LuauRuntime::RunResult result = LuauRuntime::execute(
        gSource, 8 * 1024 * 1024, 100000, "scratchpad", {});
    emit("code_editor.scratchpad.run",
         result.succeeded ? "executed" : "runtime_error",
         {{"buffer_id", gBufferId}, {"run_sequence", run},
          {"project_id", gProjectId}, {"script_id", gScriptId},
          {"project_revision", gProjectRevision},
          {"base_source_hash", gScriptSourceHash},
          {"source_bytes", gSource.size()}, {"succeeded", result.succeeded},
          {"safepoints", result.safepoints}});
    gStatus = result.succeeded
        ? "Run succeeded (" + std::to_string(result.safepoints) + " safepoints)."
        : "Run failed: " + result.message;
}

void undo()
{
    if (gUndo.empty()) return;
    gRedo.push_back({gSource, gCursor, gSelection});
    const Snapshot previous = std::move(gUndo.back());
    gUndo.pop_back();
    gSource = previous.source;
    gCursor = previous.cursor;
    gSelection = previous.selection;
}

void redo()
{
    if (gRedo.empty()) return;
    gUndo.push_back({gSource, gCursor, gSelection});
    const Snapshot next = std::move(gRedo.back());
    gRedo.pop_back();
    gSource = next.source;
    gCursor = next.cursor;
    gSelection = next.selection;
}

UIRect scaledRect(GuiLayout& layout, const char* id)
{
    UIRect rect = layout.getRect(id, UIRect{});
    const float sx = uiScreenW() / kDesignWidth;
    const float sy = uiScreenH() / kDesignHeight;
    rect.x *= sx;
    rect.y *= sy;
    rect.w *= sx;
    rect.h *= sy;
    return rect;
}

glm::vec4 colorOf(GuiLayout& layout, const char* id, bool text)
{
    const GuiElement* element = layout.get(id);
    return element
        ? (text ? element->getTextColorVec() : element->getBackgroundColorVec())
        : glm::vec4(0.0f);
}

float fontOf(GuiLayout& layout, const char* id)
{
    const GuiElement* element = layout.get(id);
    return element ? element->fontSize : 0.0f;
}

std::string textOf(GuiLayout& layout, const char* id)
{
    const GuiElement* element = layout.get(id);
    return element ? element->text : std::string{};
}

void replaceToken(std::string& text, const std::string& token,
                  const std::string& value)
{
    std::size_t position = 0;
    while ((position = text.find(token, position)) != std::string::npos) {
        text.replace(position, token.size(), value);
        position += value.size();
    }
}

} // namespace

namespace LuauCodeEditor {

bool isOpen()
{
    return gOpen;
}

void open(const std::string& mapId)
{
    if (gOpen) return;
    gOpen = true;
    gFocused = true;
    gMapId = mapId;
    gRenderSubmitted = false;
    gLayoutFailureReported = false;
    emit("code_editor.scratchpad.opened", "opened",
         {{"buffer_id", gBufferId}, {"map_id", gMapId},
          {"source_bytes", gSource.size()},
          {"ui_config", "config/gui/code-editor.json"}});
}

bool openProjectDocument(const std::string& mapId,
                         const std::string& projectId,
                         const std::string& scriptId,
                         const std::string& path,
                         const std::string& source,
                         const std::string& sourceHash,
                         const std::string& projectRevision)
{
    if (gSource != gBaselineSource) {
        emit("code_editor.script.document.rejected", "unsaved_buffer",
             {{"world_id", projectId}, {"script_id", scriptId},
              {"source_hash", sourceHash}, {"phase", "open"},
              {"reason", "current editor buffer has unsaved changes"},
              {"active_revision", gProjectRevision}});
        gStatus = "Current buffer has unsaved edits; undo them before opening another script.";
        return false;
    }
    if (source.size() > kSourceLimit) {
        emit("code_editor.script.document.rejected", "source_limit",
             {{"world_id", projectId}, {"script_id", scriptId},
              {"source_hash", sourceHash}, {"phase", "open"},
              {"reason", "script source exceeds the editor limit"},
              {"active_revision", gProjectRevision}});
        gStatus = "Project script exceeds the 256 KiB editor limit.";
        return false;
    }

    gOpen = true;
    gFocused = true;
    gMapId = mapId;
    gProjectId = projectId;
    gScriptId = scriptId;
    gScriptPath = path;
    gScriptSourceHash = sourceHash;
    gProjectRevision = projectRevision;
    gBufferId = projectId + "/" + scriptId;
    gSource = source;
    gBaselineSource = source;
    gCursor = static_cast<int>(gSource.size());
    gSelection = -1;
    gTopLine = 0;
    gDesiredColumn = -1;
    gUndo.clear();
    gRedo.clear();
    gStatus = "Loaded " + projectId + "/" + path + "; edits are unsaved.";
    gRenderSubmitted = false;
    gLayoutFailureReported = false;
    emit("code_editor.scratchpad.opened", "project document opened",
         {{"buffer_id", gBufferId}, {"map_id", gMapId},
          {"project_id", gProjectId}, {"script_id", gScriptId},
          {"source_bytes", gSource.size()},
          {"ui_config", "config/gui/code-editor.json"}});
    emit("code_editor.script.document.opened", "opened",
         {{"world_id", gProjectId}, {"script_id", gScriptId},
          {"revision", gScriptSourceHash},
          {"source_hash", gScriptSourceHash},
          {"project_revision", gProjectRevision}});
    return true;
}

bool getProjectDocumentSnapshot(ProjectDocumentSnapshot& out)
{
    if (!gOpen || gProjectId.empty() || gScriptId.empty()) return false;
    out.projectId = gProjectId;
    out.scriptId = gScriptId;
    out.path = gScriptPath;
    out.source = gSource;
    out.baseSourceHash = gScriptSourceHash;
    out.baseProjectRevision = gProjectRevision;
    return true;
}

bool markProjectDocumentSaved(const std::string& sourceHash,
                              const std::string& projectRevision)
{
    if (!gOpen || gProjectId.empty() || gScriptId.empty() ||
        sourceHash.empty() || projectRevision.empty())
        return false;
    gScriptSourceHash = sourceHash;
    gProjectRevision = projectRevision;
    gBaselineSource = gSource;
    gStatus = "Saved " + gProjectId + "/" + gScriptPath + ".";
    return true;
}

void reportProjectDocumentSaveFailure(const std::string& reason)
{
    if (!gOpen || gProjectId.empty() || gScriptId.empty()) return;
    gStatus = "Save failed: " + reason;
}

void close()
{
    gOpen = false;
    gFocused = false;
    gRenderSubmitted = false;
    gLayoutFailureReported = false;
}

void toggle(const std::string& mapId)
{
    if (gOpen) close();
    else open(mapId);
}

void run()
{
    if (gOpen)
        runSource();
}

bool wantsTextInput()
{
    return gOpen && gFocused;
}

bool handleChar(unsigned int codepoint)
{
    if (!wantsTextInput() || codepoint < 32 || codepoint > 0x10FFFF)
        return false;
    std::string encoded;
    if (codepoint <= 0x7F) encoded.push_back(static_cast<char>(codepoint));
    else if (codepoint <= 0x7FF) {
        encoded.push_back(static_cast<char>(0xC0 | (codepoint >> 6)));
        encoded.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
    } else if (codepoint <= 0xFFFF) {
        encoded.push_back(static_cast<char>(0xE0 | (codepoint >> 12)));
        encoded.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
        encoded.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
    } else {
        encoded.push_back(static_cast<char>(0xF0 | (codepoint >> 18)));
        encoded.push_back(static_cast<char>(0x80 | ((codepoint >> 12) & 0x3F)));
        encoded.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
        encoded.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
    }
    return insertText(encoded);
}

bool handleKey(int key, int mods, int action)
{
    if (!wantsTextInput() || (action != GLFW_PRESS && action != GLFW_REPEAT))
        return false;
    const bool ctrl = (mods & GLFW_MOD_CONTROL) != 0;
    const bool shift = (mods & GLFW_MOD_SHIFT) != 0;
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
        close();
        return true;
    }
    if (ctrl) {
        switch (key) {
        case GLFW_KEY_ENTER:
        case GLFW_KEY_KP_ENTER:
            runSource();
            return true;
        case GLFW_KEY_A:
            gSelection = 0;
            gCursor = static_cast<int>(gSource.size());
            return true;
        case GLFW_KEY_C:
            if (hasSelection()) {
                const auto bounds = selectionBounds();
                mimita::game::hostClipboardSet(gSource.substr(
                    static_cast<std::size_t>(bounds.first),
                    static_cast<std::size_t>(bounds.second - bounds.first)));
            }
            return true;
        case GLFW_KEY_X:
            if (hasSelection()) {
                const auto bounds = selectionBounds();
                mimita::game::hostClipboardSet(gSource.substr(
                    static_cast<std::size_t>(bounds.first),
                    static_cast<std::size_t>(bounds.second - bounds.first)));
                pushUndo();
                deleteSelection();
            }
            return true;
        case GLFW_KEY_V:
            insertText(mimita::game::hostClipboardGet());
            return true;
        case GLFW_KEY_Z:
            shift ? redo() : undo();
            return true;
        case GLFW_KEY_Y:
            redo();
            return true;
        case GLFW_KEY_HOME:
            moveCursor(0, shift);
            return true;
        case GLFW_KEY_END:
            moveCursor(static_cast<int>(gSource.size()), shift);
            return true;
        default:
            return true;
        }
    }
    switch (key) {
    case GLFW_KEY_ENTER:
    case GLFW_KEY_KP_ENTER:
        return insertText("\n");
    case GLFW_KEY_TAB:
        return insertText("    ");
    case GLFW_KEY_BACKSPACE:
        if (hasSelection()) {
            pushUndo();
            deleteSelection();
        } else if (gCursor > 0) {
            pushUndo();
            const int previous = previousCharacter(gSource, gCursor);
            gSource.erase(static_cast<std::size_t>(previous),
                          static_cast<std::size_t>(gCursor - previous));
            gCursor = previous;
        }
        return true;
    case GLFW_KEY_DELETE:
        if (hasSelection()) {
            pushUndo();
            deleteSelection();
        } else if (gCursor < static_cast<int>(gSource.size())) {
            pushUndo();
            gSource.erase(static_cast<std::size_t>(gCursor),
                static_cast<std::size_t>(nextCharacter(gSource, gCursor) - gCursor));
        }
        return true;
    case GLFW_KEY_LEFT:
        if (!shift && hasSelection()) {
            moveCursor(selectionBounds().first, false);
        } else {
            moveCursor(previousCharacter(gSource, gCursor), shift);
        }
        gDesiredColumn = -1;
        return true;
    case GLFW_KEY_RIGHT:
        if (!shift && hasSelection()) {
            moveCursor(selectionBounds().second, false);
        } else {
            moveCursor(nextCharacter(gSource, gCursor), shift);
        }
        gDesiredColumn = -1;
        return true;
    case GLFW_KEY_UP:
        moveVertical(-1, shift);
        return true;
    case GLFW_KEY_DOWN:
        moveVertical(1, shift);
        return true;
    case GLFW_KEY_HOME:
        moveCursor(lineBounds(gCursor).first, shift);
        gDesiredColumn = -1;
        return true;
    case GLFW_KEY_END:
        moveCursor(lineBounds(gCursor).second, shift);
        gDesiredColumn = -1;
        return true;
    default:
        return true;
    }
}

void render(GLFWwindow* window, const std::string& mapId)
{
    if (!gOpen) {
        gRenderSubmitted = false;
        return;
    }
    GuiLayout& layout = GuiLayoutManager::instance().getLayout(
        "config/gui/code-editor.json");
    const std::vector<std::string> requiredElements = {
        "code-editor.panel", "code-editor.title", "code-editor.source",
        "code-editor.line-number", "code-editor.source-text",
        "code-editor.caret", "code-editor.status", "code-editor.run",
        "code-editor.close", "code-editor.help",
    };
    std::vector<std::string> missingElements;
    for (const std::string& id : requiredElements) {
        const GuiElement* element = layout.get(id);
        if (!element || element->w <= 0.0f || element->h <= 0.0f)
            missingElements.push_back(id);
    }
    const GuiElement* sourceTextElement = layout.get("code-editor.source-text");
    if (sourceTextElement && sourceTextElement->lineHeight <= 0.0f)
        missingElements.emplace_back("code-editor.source-text.lineHeight");
    for (const char* id : {"code-editor.title", "code-editor.line-number",
                           "code-editor.source-text", "code-editor.status",
                           "code-editor.run", "code-editor.close",
                           "code-editor.help"}) {
        if (fontOf(layout, id) <= 0.0f)
            missingElements.emplace_back(std::string(id) + ".fontSize");
    }
    for (const char* id : {"code-editor.title", "code-editor.status",
                           "code-editor.run", "code-editor.close",
                           "code-editor.help"}) {
        if (textOf(layout, id).empty())
            missingElements.emplace_back(std::string(id) + ".text");
    }
    if (!missingElements.empty()) {
        if (!gLayoutFailureReported) {
            emit("code_editor.scratchpad.layout_invalid", "required JSON presentation is missing",
                 {{"buffer_id", gBufferId},
                  {"layout_path", "config/gui/code-editor.json"},
                  {"missing_elements", missingElements}});
            gLayoutFailureReported = true;
        }
        gRenderSubmitted = false;
        return;
    }
    gLayoutFailureReported = false;

    const UIRect panel = scaledRect(layout, "code-editor.panel");
    const UIRect title = scaledRect(layout, "code-editor.title");
    const UIRect sourceRect = scaledRect(layout, "code-editor.source");
    const UIRect lineNumberRect = scaledRect(layout, "code-editor.line-number");
    const UIRect sourceTextRect = scaledRect(layout, "code-editor.source-text");
    const UIRect caretRect = scaledRect(layout, "code-editor.caret");
    const float scaleY = uiScreenH() / kDesignHeight;
    const float lineHeight = sourceTextElement->lineHeight * scaleY;
    const float sourceFont = fontOf(layout, "code-editor.source-text");
    uiDrawRect(panel, colorOf(layout, "code-editor.panel", false),
        "code-editor-panel");
    uiDrawRect(sourceRect, colorOf(layout, "code-editor.source", false),
        "code-editor-source");
    std::string titleText = textOf(layout, "code-editor.title");
    const std::string documentName = gProjectId.empty()
        ? "scratch buffer (not saved)"
        : gProjectId + "/" + gScriptPath;
    replaceToken(titleText, "{document}", documentName);
    uiDrawText(titleText.c_str(), title.x,
        title.y, fontOf(layout, "code-editor.title"),
        colorOf(layout, "code-editor.title", true));

    const int visibleLines = std::max(1,
        static_cast<int>((sourceRect.y + sourceRect.h - sourceTextRect.y) /
                         lineHeight));
    ensureCursorVisible(visibleLines);
    const int totalLines = lineCount();
    for (int row = 0; row < visibleLines && gTopLine + row < totalLines; ++row) {
        const int line = gTopLine + row;
        const int start = lineStartAt(line);
        const auto bounds = lineBounds(start);
        const std::string text = gSource.substr(static_cast<std::size_t>(start),
            static_cast<std::size_t>(bounds.second - start));
        char number[16];
        std::snprintf(number, sizeof(number), "%4d", line + 1);
        const float y = sourceTextRect.y + row * lineHeight;
        uiDrawText(number, lineNumberRect.x, y,
            fontOf(layout, "code-editor.line-number"),
            colorOf(layout, "code-editor.line-number", true));
        uiDrawText(text.c_str(), sourceTextRect.x, y, sourceFont,
            colorOf(layout, "code-editor.source-text", true));
        if (line == currentLine()) {
            const int column = std::clamp(gCursor - start, 0,
                static_cast<int>(text.size()));
            const std::string prefix = text.substr(0,
                static_cast<std::size_t>(column));
            const float cursorX = sourceTextRect.x +
                uiMeasureText(prefix.c_str(), sourceFont);
            uiDrawRect({cursorX, y, caretRect.w, caretRect.h},
                colorOf(layout, "code-editor.caret", false),
                "code-editor-caret");
        }
    }

    const UIRect statusRect = scaledRect(layout, "code-editor.status");
    std::string status = textOf(layout, "code-editor.status");
    replaceToken(status, "{status}", gStatus);
    replaceToken(status, "{map_id}", mapId);
    uiDrawText(status.c_str(), statusRect.x, statusRect.y,
        fontOf(layout, "code-editor.status"),
        colorOf(layout, "code-editor.status", true));

    const UIRect runRect = scaledRect(layout, "code-editor.run");
    const std::string runText = textOf(layout, "code-editor.run");
    if (uiButton(window, runText.c_str(), runRect,
                 colorOf(layout, "code-editor.run", false),
                 "code-editor.run", nullptr, nullptr, nullptr, nullptr,
                 fontOf(layout, "code-editor.run")).clicked)
        runSource();

    const UIRect closeRect = scaledRect(layout, "code-editor.close");
    const std::string closeText = textOf(layout, "code-editor.close");
    if (uiButton(window, closeText.c_str(), closeRect,
            colorOf(layout, "code-editor.close", false),
            "code-editor.close", nullptr, nullptr, nullptr, nullptr,
            fontOf(layout, "code-editor.close")).clicked)
        close();

    const UIRect helpRect = scaledRect(layout, "code-editor.help");
    uiDrawText(textOf(layout, "code-editor.help").c_str(),
        helpRect.x, helpRect.y, fontOf(layout, "code-editor.help"),
        colorOf(layout, "code-editor.help", true));
    if (!gRenderSubmitted) {
        emit("code_editor.scratchpad.rendered", "scratchpad UI commands submitted",
             {{"buffer_id", gBufferId}, {"map_id", mapId},
              {"focused", gFocused},
              {"layout_path", "config/gui/code-editor.json"},
              {"configured_elements", requiredElements.size()},
              {"presentation_config_valid", true},
              {"panel_x", panel.x}, {"panel_y", panel.y},
              {"panel_w", panel.w}, {"panel_h", panel.h},
              {"source_x", sourceRect.x}, {"source_y", sourceRect.y},
              {"source_w", sourceRect.w}, {"source_h", sourceRect.h},
              {"ui_w", uiScreenW()}, {"ui_h", uiScreenH()},
              {"draw_submitted", true}});
        gRenderSubmitted = true;
    }
}

} // namespace LuauCodeEditor
