#pragma once

#include <atomic>
#include <filesystem>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "miniaudio.h"

class MusicManager {
public:
    enum class PlaylistMode { Linear, Shuffle };

    static MusicManager& instance();

    void init();
    void shutdown();
    void update(float dt);

    void enterMenuMode();
    void enterGameMode();
    // Mode-owned track playback. The server selects the track; the client only
    // plays it and reports the end so every client stays on the same song.
    bool playModeTrack(const std::string& path);
    void stopModeTrack();
    bool trackEnded() const { return mTrackEnded; }
    void consumeTrackEnded() { mTrackEnded = false; }

    void pause();
    void resume();
    void skip();
    void previous();
    void setPlaylistMode(PlaylistMode mode);
    PlaylistMode playlistMode() const { return mPlaylistMode; }
    void setPersonalMusicOverride(bool enabled);
    bool personalMusicOverride() const { return mPersonalMusicOverride; }
    void stop();
    void reload();

    void setVolume(float vol);
    float volume() const;
    void setPlaybackSpeed(float speed);
    float playbackSpeed() const;

    void setMuted(bool m);
    bool muted() const;

    bool isPlaying() const;
    bool isMenuMode() const;

    bool trackJustChanged() const;
    float timeSinceTrackChange() const;
    std::string currentTrackInfo() const;

    void drawNowPlayingPopup();
    void drawMusicWidget();
    void drawAllOverlay();

    // Music widget debug
    void setWidgetDebug(bool enabled) { mWidgetDebug = enabled; }
    bool widgetDebug() const { return mWidgetDebug; }
    void setPopupEnabled(bool enabled);
    bool popupEnabled() const { return mPopupEnabled; }
    void dismissPopup();
    void restorePopup();
    bool popupDismissed() const { return mPopupDismissed; }

private:
    MusicManager() = default;
    ~MusicManager();
    MusicManager(const MusicManager&) = delete;
    MusicManager& operator=(const MusicManager&) = delete;

    struct TrackEntry {
        std::string path;
        std::string filename;
    };

    void scanFolder(const std::string& dir, std::vector<TrackEntry>& out);
    void loadCredits(const std::string& path);
    std::string displayName(const std::string& filename) const;
    bool startTrack(const std::string& path, bool addToHistory = true);
    std::string resolvePlaybackPath(const std::string& path);
    void playNextIngame();
    void startIngamePlaylist();
    void rebuildIngamePlaylist(bool preserveCurrent);
    bool playHistoryTrack(size_t index);
    void rememberTrack(const std::string& path);
    void logMusicEvent(const std::string& eventName, const std::string& path,
                       const std::string& reason) const;
    void pickMenuTrack();
    void startMusicPredecode();
    void stopMusicPredecode();
    void applyVolume();
    void applyPlaybackSpeed();
    void uninitSound();

    std::vector<TrackEntry> mMenuTracks;
    std::vector<TrackEntry> mIngameTracks;
    std::vector<TrackEntry> mPlaylist;
    size_t mPlaylistIndex = 0;
    std::vector<std::string> mTrackHistory;
    size_t mTrackHistoryIndex = 0;
    bool mHasTrackHistoryIndex = false;
    std::unordered_set<std::string> mLoggedLoadFailures;
    std::unordered_set<std::string> mLoggedSkipFailures;
    PlaylistMode mPlaylistMode = PlaylistMode::Shuffle;
    bool mPersonalMusicOverride = false;

    std::unordered_map<std::string, std::pair<std::string, std::string>> mCredits;
    std::thread mMusicPredecodeThread;
    std::atomic<bool> mMusicPredecodeStop{false};

    ma_engine* mEngine = nullptr;
    ma_sound* mCurrentSound = nullptr;

    enum class Mode { None, Menu, Ingame };
    Mode mMode = Mode::None;

    float mVolume = 1.0f;
    bool mMuted = false;
    float mPlaybackSpeed = 1.0f;
    std::string mCurrentPath;
    std::string mCurrentFilename;
    std::string mCurrentArtist;
    std::string mCurrentTitle;

    bool mTrackJustChanged = false;
    bool mTrackEnded = false;
    bool mModeTrackMode = false;
    std::string mModeTrackPath;
    bool mNoPlayableTracksReported = false;
    float mTrackRetryTimer = 0.0f;
    float mTimeSinceTrackChange = 0.0f;
    float mPopupAlpha = 0.0f;
    float mPopupSlide = 0.0f;

    std::mt19937 mRng;

    bool mInitialized = false;
    bool mFirstBootComplete = false;

    // Music widget hover state
    float mWidgetDt = 0.0f;
    float mWidgetCloseTimer = 0.0f;
    bool mWidgetPanelOpen = false;
    bool mWidgetDebug = false;
    bool mPopupEnabled = true;
    bool mPopupDismissed = false;

    // Config persistence
    std::string mConfigPath = "config/audio/music-settings.json";
    std::filesystem::file_time_type mConfigLastWrite;
    void loadConfig();
    void saveConfig();
};
