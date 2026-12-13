# Game static gate (2026-11-12)

**Status:** static scan of game-owned sources for raw lifetime patterns that
must use a resident capability instead. Per-call local file handles with a
matching fclose are allowed; persistent handles are not. This is not a semantic
review and not runtime evidence.

- Game sources scanned: 740
- Violations: 20
- Files with violations: 10

## Rule counts

| Rule | Capability | Violations |
|---|---|---:|
| raw_thread | CAP_JOBS | 10 |
| raw_gl_resource | CAP_RESOURCES | 0 |
| raw_socket | CAP_TRANSPORT | 1 |
| raw_file_handle | CAP_RESOURCES | 0 |
| hot_window_glfw | CAP_INPUT / HostCapabilityId::Window | 9 |

## Files

| File | Rule | Line | Snippet |
|---|---|---:|---|
| `src/audio/audio.cpp` | raw_thread | 126 | `static std::thread gSoundLoadThread;` |
| `src/audio/audio.cpp` | raw_thread | 639 | `gSoundLoadThread = std::thread(soundLoadWorker);` |
| `src/audio/music-manager.cpp` | raw_thread | 326 | `mMusicPredecodeThread = std::thread([this, paths = std::move(paths)]() {` |
| `src/duel/duel-queue.cpp` | raw_thread | 103 | `mPollThread = std::thread(&DuelQueue::pollThread, this);` |
| `src/engine/whole-game-entry.cpp` | raw_thread | 65 | `std::thread thread;` |
| `src/engine/whole-game-entry.cpp` | raw_thread | 150 | `state.thread = std::thread(agentCommandReaderLoop, state.path);` |
| `src/entities/player-loader.cpp` | raw_socket | 1117 | `// about its own socket (1:1 rotation, no shear). Sockets are converted once` |
| `src/gui/gui-text-focus.cpp` | hot_window_glfw | 137 | `uiTextInputHandleKey(glfwGetCurrentContext(), state, key, action, mods,` |
| `src/mapeditor/map-editor.cpp` | hot_window_glfw | 6039 | `const int left = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT);` |
| `src/mapeditor/map-editor.cpp` | hot_window_glfw | 6040 | `const int right = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT);` |
| `src/mapeditor/map-editor.cpp` | hot_window_glfw | 6050 | `(glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS ||` |
| `src/mapeditor/map-editor.cpp` | hot_window_glfw | 6051 | `glfwGetKey(window, GLFW_KEY_RIGHT_CONTROL) == GLFW_PRESS ? GLFW_MOD_CONTROL : 0) |` |
| `src/mapeditor/map-editor.cpp` | hot_window_glfw | 6052 | `(glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||` |
| `src/mapeditor/map-editor.cpp` | hot_window_glfw | 6053 | `glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS ? GLFW_MOD_SHIFT : 0) |` |
| `src/mapeditor/map-editor.cpp` | hot_window_glfw | 6054 | `(glfwGetKey(window, GLFW_KEY_LEFT_ALT) == GLFW_PRESS ||` |
| `src/mapeditor/map-editor.cpp` | hot_window_glfw | 6055 | `glfwGetKey(window, GLFW_KEY_RIGHT_ALT) == GLFW_PRESS ? GLFW_MOD_ALT : 0);` |
| `src/network/server-authored-rebuild.cpp` | raw_thread | 70 | `std::thread thread;` |
| `src/network/server-authored-rebuild.cpp` | raw_thread | 151 | `mImpl->thread = std::thread([this] { mImpl->run(); });` |
| `src/network/server-npcs.cpp` | raw_thread | 657 | `gNpcRecastPrewarm = std::async(` |
| `src/npc/npc-avatar.cpp` | raw_thread | 123 | `gAvatarChoicesRefresh = std::async(std::launch::async, [] {` |
