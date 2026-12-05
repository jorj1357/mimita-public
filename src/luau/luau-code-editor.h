#pragma once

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
