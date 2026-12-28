#pragma once

#include <cstdint>
#include <string>
#include <vector>

// Game-side Stage 1 updater client.
// Reads launcher-owned state/build-info files, writes command files atomically,
// reports the startup handshake, and renders the in-game update prompt.
namespace UpdateClient {

struct BuildInfo {
    bool available = false;
    std::string channel;
    std::string buildId;
    std::string buildTime;
    std::string commit;
    std::string publisher;
    bool hasInstalledSequence = false;
    long long installedSequence = 0;
    bool hasLatestSequence = false;
    long long latestSequence = 0;
    std::string latestBuildId;
    std::string latestChannel;
    std::vector<std::string> notes;
};

struct UpdateState {
    bool valid = false;
    std::string state;
    std::string buildId;
    std::string installedBuildId;
    std::string candidateBuildId;
    std::string channel;
    std::string message;
    std::string reasonCode;
    std::string restartBehavior = "ask";
    std::string transferId;
    bool autoDownload = true;
    int percent = -1;
    long long bytesDone = 0;
    long long bytesTotal = 0;
    std::vector<std::string> notes;
};

// Cached read of MIMITA_BUILD_INFO (build-info.json). Missing file yields
// available=false so the main menu can show "Status unavailable".
const BuildInfo& buildInfo();

// Last polled MIMITA_UPDATE_STATE (update-state.json).
const UpdateState& state();

// Call once per client tick. Polls the update state, emits bounded events,
// and writes the safe "exit" command when a staged update can restart.
void tick(uint64_t clientTick);

// Caller tells the module whether restarting now is safe (main menu visible
// and not in multiplayer or an editor), with bounded reason codes when not.
void setMainMenuSafe(bool safe, const std::string& unsafeReasons = std::string());

// True while a non-dismissed prompt should be shown/handled.
bool isPromptActive();

// Handle J/K while the prompt is active. Returns true when the key was
// consumed; returns false (leaving existing bindings untouched) otherwise.
bool handlePromptKey(int key, int action);

// Draw the self-contained turquoise update prompt overlay.
void renderPrompt();

// Call after the first successful main-menu frame has been rendered.
void notifyMainMenuFrameRendered();

// Emit a bounded startup progress event (simple logging; no file I/O).
void notifyStartupProgress(const std::string& stage, int percent = -1);

// Atomically write an update command to MIMITA_UPDATE_COMMAND.
bool writeCommand(const std::string& action, const std::string& buildId);

// Request launcher-owned settings (channel, auto-download, restart behavior).
// Presentation code never writes settings or install files directly.
bool writeSettingsCommand(const std::string& channel, bool autoDownload,
                          const std::string& restartBehavior);

// Shared presentation state between the settings menu, the Luau updater app
// and the native fallback. No trust/install authority lives here.
void openSettingsUi();
void closeSettingsUi();
bool uiOpenRequested();
void setLuauUiActive(bool active);
bool luauUiActive();
void reportLuauUi(const std::string& phase, const std::string& detail);
void reportUiAction(const std::string& action, const std::string& detail);

}  // namespace UpdateClient
