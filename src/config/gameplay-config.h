#pragma once

#include <filesystem>
#include <optional>
#include <string>

enum class GameplayAimMode {
    Crosshair,
    WorldHit,
    Farpoint,
    CamForward,
    Physical
};

const char* gameplayAimModeName(GameplayAimMode mode);

// Where a first-person hitscan trace begins. Muzzle preserves the shared
// weapon-barrel behavior; Camera is an opt-in mode policy for modes whose
// gameplay origin is the camera/head position.
enum class GameplayAimOrigin {
    Muzzle,
    Camera
};

const char* gameplayAimOriginName(GameplayAimOrigin origin);

enum class DashMode {
    Glide,
    TF2
};

const char* dashModeName(DashMode mode);

struct GameplayConfigData {
    GameplayAimMode aimMode = GameplayAimMode::Crosshair;
    GameplayAimOrigin aimOrigin = GameplayAimOrigin::Muzzle;
    DashMode dashMode = DashMode::Glide;
    float farpointDistance = 1000000.0f;
};

class GameplayConfig {
public:
    static GameplayConfig& instance();

    bool load(const std::string& path = "config/gameplay.json");
    bool pollReload();

    // Per-match override owned by GamemodeRuntimeResolver. The JSON file stays
    // the base value and is never rewritten by a mode.
    void setAimModeOverride(GameplayAimMode mode) { mAimModeOverride = mode; }
    void clearAimModeOverride() { mAimModeOverride.reset(); }
    bool hasAimModeOverride() const { return mAimModeOverride.has_value(); }

    void setAimOriginOverride(GameplayAimOrigin origin) { mAimOriginOverride = origin; }
    void clearAimOriginOverride() { mAimOriginOverride.reset(); }
    bool hasAimOriginOverride() const { return mAimOriginOverride.has_value(); }

    GameplayAimMode aimMode() const {
        return mAimModeOverride.value_or(mData.aimMode);
    }
    const char* aimModeName() const { return gameplayAimModeName(aimMode()); }
    GameplayAimOrigin aimOrigin() const {
        return mAimOriginOverride.value_or(mData.aimOrigin);
    }
    const char* aimOriginName() const { return gameplayAimOriginName(aimOrigin()); }
    DashMode dashMode() const { return mData.dashMode; }
    const char* dashModeName() const { return ::dashModeName(mData.dashMode); }
    float farpointDistance() const { return mData.farpointDistance; }

private:
    GameplayConfig() = default;

    GameplayConfigData mData;
    std::optional<GameplayAimMode> mAimModeOverride;
    std::optional<GameplayAimOrigin> mAimOriginOverride;
    std::string mPath = "config/gameplay.json";
    std::filesystem::file_time_type mLastWrite{};
    bool mWatchLogged = false;
};
