// R-RL-INPUT-CURVE-01: one live controller curve owner.
// Loads config/input/controller-curves.json, evaluates the shared numerical
// curve, and exposes per-player shaped throttle/brake/steer/pitch/analog-air-roll
// values. Binary directional air roll stays a discrete +-1 action outside this
// analog shaping.
#pragma once

#include <cstdint>
#include <istream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

struct ControllerCurveChannelConfig {
    float lowerDeadzone = 0.0f;
    float upperSaturation = 1.0f;
    float sensitivity = 1.0f;
    float releaseSnap = 0.0f;
    std::vector<std::pair<float, float>> responseCurve{
        {0.0f, 0.0f}, {1.0f, 1.0f}};
};

struct ControllerAnalogAirRollConfig {
    bool enabled = true;
    std::string sourceAxis = "steer";
    ControllerCurveChannelConfig shape;
};

struct ControllerCurveProfile {
    ControllerCurveChannelConfig throttle;
    ControllerCurveChannelConfig brake;
    ControllerCurveChannelConfig steer;
    ControllerCurveChannelConfig pitch;
    ControllerAnalogAirRollConfig analogAirRoll;

    ControllerCurveProfile()
    {
        throttle.lowerDeadzone = 0.02f;
        throttle.upperSaturation = 0.85f;
        throttle.sensitivity = 1.0f;
        throttle.releaseSnap = 0.03f;
        brake = throttle;
        steer.lowerDeadzone = 0.10f;
        steer.upperSaturation = 1.0f;
        steer.sensitivity = 1.0f;
        steer.releaseSnap = 0.0f;
        pitch = steer;
        analogAirRoll.enabled = true;
        analogAirRoll.sourceAxis = "steer";
        analogAirRoll.shape = steer;
        analogAirRoll.shape.lowerDeadzone = 0.10f;
        analogAirRoll.shape.upperSaturation = 1.0f;
        analogAirRoll.shape.sensitivity = 1.0f;
        analogAirRoll.shape.releaseSnap = 0.0f;
    }
};

class ControllerCurveSystem {
public:
    static ControllerCurveSystem& instance();

    // Hot reload when config/input/controller-curves.json changes on disk.
    // Invalid edits keep the last known-good configuration.
    bool pollReload();
    bool reload();

    const ControllerCurveProfile& profile(uint32_t playerId) const;

    // Raw trigger travel 0..1 or signed stick travel -1..1.
    float shapeTrigger(const ControllerCurveChannelConfig& config,
                       float raw) const;
    float shapeSigned(const ControllerCurveChannelConfig& config,
                      float raw) const;

    float shapeThrottle(uint32_t playerId, float raw) const;
    float shapeBrake(uint32_t playerId, float raw) const;
    float shapeSteer(uint32_t playerId, float raw) const;
    float shapePitch(uint32_t playerId, float raw) const;
    // `raw` is the raw source axis value (-1..1) selected by the profile.
    float shapeAnalogAirRoll(uint32_t playerId, float raw) const;

    // Bounded diagnostic log for a channel transition; used by the vehicle
    // input owner instead of logging every frame.
    void logApplied(uint32_t playerId, const char* channel, float raw,
                    float shaped, uint32_t tick) const;

    const std::string& configPath() const { return mPath; }
    uint64_t revision() const { return mRevision; }
    const std::string& lastLoadResult() const { return mLastLoadResult; }

private:
    ControllerCurveSystem() = default;

    struct PlayerOverride {
        bool hasThrottle = false;
        bool hasBrake = false;
        bool hasSteer = false;
        bool hasPitch = false;
        bool hasAnalogAirRoll = false;
        ControllerCurveChannelConfig throttle;
        ControllerCurveChannelConfig brake;
        ControllerCurveChannelConfig steer;
        ControllerCurveChannelConfig pitch;
        ControllerAnalogAirRollConfig analogAirRoll;
    };

    bool loadFromStream(std::istream& input, bool logEvent);

    std::string mPath = "config/input/controller-curves.json";
    ControllerCurveProfile mDefault;
    std::unordered_map<std::string, PlayerOverride> mOverrides;
    mutable std::unordered_map<std::string, ControllerCurveProfile> mResolved;
    uint64_t mRevision = 0;
    long long mLastWrite = -1;
    bool mLoaded = false;
    std::string mLastLoadResult = "not_loaded";
};
