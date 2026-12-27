#pragma once

#include <cstdint>
#include <string>

struct GLFWwindow;

namespace LuauCodeEditor {

struct ProjectDocumentSnapshot {
    std::string projectId;
    std::string scriptId;
    std::string path;
    std::string source;
    std::string baseSourceHash;
    std::string baseProjectRevision;
};

// R-EDITOR-AGENT-02: one live view of the open editor buffer shared by the
// visible UI, human typing, and external agent requests.
struct BufferState {
    bool open = false;
    std::string projectId;
    std::string scriptId;
    std::string path;
    std::string source;
    std::string sourceHash;
    std::string savedSourceHash;
    std::string projectRevision;
    std::uint64_t revision = 0;
    bool dirty = false;
    int cursor = 0;
    int selection = -1;
};

struct BufferEditResult {
    bool ok = false;
    std::string reason;
    BufferState state;
};

BufferState bufferState();
BufferEditResult replaceBufferText(const std::string& expectedRevision,
                                   const std::string& expectedHash,
                                   const std::string& text,
                                   int rangeStart, int rangeEnd);
BufferEditResult restoreBufferHistory(bool redo);

// R-EDITOR-SCRIPT-FILE-01: shared config-poll cadence drives the open file.
bool luaAutoReloadEnabled();
void setLuaAutoReloadEnabled(bool enabled);
void pollOpenProjectScript();

bool isOpen();
void open(const std::string& mapId);
bool openProjectDocument(const std::string& mapId,
                         const std::string& projectId,
                         const std::string& scriptId,
                         const std::string& path,
                         const std::string& source,
                         const std::string& sourceHash,
                         const std::string& projectRevision);
bool getProjectDocumentSnapshot(ProjectDocumentSnapshot& out);
bool markProjectDocumentSaved(const std::string& sourceHash,
                              const std::string& projectRevision);
void reportProjectDocumentSaveFailure(const std::string& reason);
void close();
void toggle(const std::string& mapId);
void run();
bool handleChar(unsigned int codepoint);
bool handleKey(int key, int mods, int action);
bool wantsTextInput();
void render(GLFWwindow* window, const std::string& mapId);

} // namespace LuauCodeEditor
