#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>
#include <functional>
#include <unordered_map>

struct GLFWwindow;
struct UITextInputState;

void registerTerminalBuiltins();

enum class CommandCategory {
    Uncategorized,
    Replay,
    NPC,
    Weapon,
    Inventory,
    Duel,
    Network,
    Debug,
    Player,
    Editor,
    UI,
    Physics
};

inline const char* categoryName(CommandCategory c) {
    switch (c) {
        case CommandCategory::Replay: return "Replay";
        case CommandCategory::NPC: return "NPC";
        case CommandCategory::Weapon: return "Weapon";
        case CommandCategory::Inventory: return "Inventory";
        case CommandCategory::Duel: return "Duel";
        case CommandCategory::Network: return "Network";
        case CommandCategory::Debug: return "Debug";
        case CommandCategory::Player: return "Player";
        case CommandCategory::Editor: return "Editor";
        case CommandCategory::UI: return "UI";
        case CommandCategory::Physics: return "Physics";
        default: return "Uncategorized";
    }
}

struct ConsoleCommand {
    std::string name;
    std::string description;
    std::string usage;
    std::function<void(const std::vector<std::string>& args)> fn;
    std::string dateAdded;
    CommandCategory category = CommandCategory::Uncategorized;
    std::vector<std::string> aliases;
    // Optional discoverable-capability metadata. Defaults are filled by the
    // shared capability registry at registration time; a command may set
    // explicit owner/source/permission/remote-safe/effect/event metadata.
    std::string owner;
    std::string sourceLocation;
    std::string permission;
    bool remoteSafe = false;
    std::string sideEffects;
    std::string reversibility;
    bool persistentState = false;
    std::vector<std::string> emittedEvents;
    std::string example;
    std::vector<std::string> contexts;
};

class Terminal {
public:
    static Terminal& instance();

    void init(GLFWwindow* window);
    GLFWwindow* window() const { return mWindow; }
    void toggle();
    bool isOpen() const { return mOpen; }

    void handleChar(unsigned int codepoint);
    void handleKey(int key, int mods);
    void handleScroll(double yOffset);

    void render();

    void registerCommand(const ConsoleCommand& cmd);
    void registerCommand(const ConsoleCommand& cmd, const std::string& dateAdded);
    void registerCommand(const ConsoleCommand& cmd, CommandCategory category);
    void registerCommand(const ConsoleCommand& cmd, const std::string& dateAdded, CommandCategory category);
    void execute(const std::string& input);
    void executeWithRequestId(const std::string& input, const std::string& requestId);
    // Capability-registry dispatch: invoke one already-registered command
    // handler directly with explicit arguments (no string re-tokenization).
    bool invokeRegisteredCommand(const std::string& name,
                                 const std::vector<std::string>& args);
    // Expand the shared config/command-aliases.json table for any command
    // surface (chat/voice as well as the local terminal). One owner, no
    // duplicate alias list (2026-12-10 alias report).
    std::string resolveCommandAlias(const std::string& input);
    const std::string& currentRequestId() const { return mCurrentRequestId; }
    void addLog(const std::string& text);

    // Multi-step interactive input: the next submitted line is routed to the
    // callback (instead of being run as a command). Used by interactive flows
    // such as 'networkconfig save'. Pass an empty string to cancel/clear.
    void requestInput(const std::string& prompt,
                      std::function<void(const std::string&)> callback);
    bool hasPendingInput() const { return mPendingCallback != nullptr; }
    const std::string& pendingPrompt() const { return mPendingPrompt; }

    struct ReplayPickerEntry {
        std::string path;
        std::string filename;
        uint64_t fileSize = 0;
        uint32_t tickCount = 0;
        std::string dateStr;
        double durationSec = 0.0;
    };
    void startExportPicker();
    void closeExportPicker();
    bool isExportPickerActive() const { return mExportPickerActive; }
    void renderExportPicker();

private:
    bool mExportPickerActive = false;
    std::vector<ReplayPickerEntry> mExportPickerReplays;
    int mExportPickerIndex = 0;
    int mExportPickerScroll = 0;
    Terminal() = default;
    friend void registerTerminalBuiltins();
    friend void registerHelpCommands();
    friend void registerDebugToggleCommands();
    friend void registerConfigCommands();

    void executeCurrent();
    void executeInternal(const std::string& input, int aliasDepth);
    void addHistory(const std::string& input);
    void pollCommandAliases();

    // Text editing delegated to UITextInputState
    UITextInputState* textState();
    const UITextInputState* textState() const;

    GLFWwindow* mWindow = nullptr;
    bool mOpen = false;

    UITextInputState* mTextState = nullptr;
    std::string mHistorySavedLine;
    int mTabCycleIndex = -1;

    std::vector<std::string> mScrollback;
    std::vector<std::string> mHistory;
    int mHistoryIndex = -1;
    std::string mCurrentRequestId;

    std::unordered_map<std::string, ConsoleCommand> mCommands;
    std::unordered_map<std::string, std::string> mCommandAliases;
    std::filesystem::file_time_type mCommandAliasesLastWrite{};
    bool mCommandAliasesLoaded = false;
    std::vector<std::string> mRegistrationOrder;

    std::string mPendingPrompt;
    std::function<void(const std::string&)> mPendingCallback;

    float mCursorBlink = 0.0f;
    int mScrollOffset = 0;
    // Wrap width in characters, refreshed from the draw width each frame so
    // long log lines are stored pre-wrapped and scrolling stays line-based.
    int mWrapColumns = 180;

    static constexpr int MAX_SCROLLBACK = 256;
    static constexpr int MAX_HISTORY = 64;

    struct CachedCommand {
        const ConsoleCommand* cmd;
        std::string lowerName;
        std::string lowerDesc;
    };
    std::vector<CachedCommand> mCachedCommands;
    bool mCacheDirty = true;

    struct SearchResult {
        const ConsoleCommand* cmd;
        int score;
        std::vector<int> matchPositions;
    };
    std::vector<SearchResult> mSearchResults;
    std::string mLastSearchInput;
    std::string mGhostSuffix;
    int mSelectedResult = -1;

    void rebuildCache();
    void updateSearch();
    std::string computeGhostSuffix(const std::string& input) const;
    void drawAutocompleteMenu(float inputLineY, float lineHeight);
};
