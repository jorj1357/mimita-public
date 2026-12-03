// 2026-11-28
/* purpose
* Own the per-avatar procedural/IK profile:
* config/animations/procedural/<avatar>.json.
* Parse, validate, atomically save, and hot reload foot IK, aim, and weapon
* clearance tuning used by the M3 pose layer.
* Does NOT evaluate the pose, query the world, or render debug lines.
*/
#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>

struct ProceduralFootIkConfig {
    bool enabled = true;
    float footRadiusM = 0.08f;
    float forwardBiasM = 0.06f;
    // Maximum distance a foot may pass behind the hip while moving. The
    // grounded lead-foot policy keeps the moving stance ahead of this plane;
    // the idle split stance is exempt because it deliberately puts the trail
    // foot behind the hip.
    float maxBehindM = 0.0f;
    float groundOffsetM = 0.0f;
    // A rigid one-bone leg needs a larger angle when the lead foot moves from
    // the hip plane to the forward stance band.
    float maxHipAngleDeg = 45.0f;
    float responseSeconds = 0.08f;
};

struct ProceduralAimConfig {
    bool enabled = true;
    // Absolute aim blend: 0 = clip pose, 1 = point at the camera target.
    bool absoluteArms = true;
    float armWeight = 0.9f;
    float headWeight = 0.9f;
    float torsoYawWeight = 0.5f;
    float torsoPitchWeight = 0.5f;
    float headPitchLimitDeg = 55.0f;
};

struct ProceduralGaitConfig {
    bool enabled = true;
    // 0 = keep the clip's leg target, 1 = use the gait target fully.
    float weight = 1.0f;
    float strideLengthM = 0.8f;
    // Absolute minimum forward lead in metres. The effective lead is
    // max(leadM, leadFraction * measuredLegReach), clamped to the rigid leg.
    float leadM = 0.05f;
    // Fraction of measured leg reach that must stay ahead of the hip while
    // moving and while standing.
    float leadFraction = 0.20f;
    float idleLeadFraction = 0.20f;
    // Useful forward reach as a fraction of the rigid leg length. A larger
    // value keeps a longer stride but needs a lower hip and more bob.
    float maxReachFraction = 0.55f;
    float swingFraction = 0.5f;
    float liftM = 0.12f;
    float minSpeedMps = 0.15f;
};

struct ProceduralClearanceConfig {
    bool enabled = true;
    float minMuzzleClearanceM = 0.25f;
};

struct AnimationProceduralProfile {
    int version = 1;
    std::string avatar;
    ProceduralFootIkConfig footIk;
    ProceduralAimConfig aim;
    ProceduralClearanceConfig clearance;
    ProceduralGaitConfig gait;
};

class AnimationProceduralConfig {
public:
    static AnimationProceduralConfig& instance();

    // Cached profile for an avatar. Always returns a valid profile: when no
    // file exists the compiled defaults are used.
    const AnimationProceduralProfile& forAvatar(const std::string& avatar);
    bool save(const AnimationProceduralProfile& profile, std::string* error = nullptr);
    void invalidate(const std::string& avatar);
    static std::string pathFor(const std::string& avatar);

    // Editor draft for live tuning. Owned by the caller.
    void setPreview(const AnimationProceduralProfile* preview) {
        mPreview = preview;
    }
    const AnimationProceduralProfile* preview() const { return mPreview; }

private:
    AnimationProceduralConfig() = default;

    struct Entry {
        AnimationProceduralProfile profile;
        std::uint64_t write = 0;
        bool loaded = false;
    };

    static std::string safeSegment(const std::string& value);
    void load(const std::string& avatar, Entry& entry);

    std::unordered_map<std::string, Entry> mEntries;
    const AnimationProceduralProfile* mPreview = nullptr;
    std::uint64_t mLastPollMs = 0;
};
