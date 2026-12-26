// 08 15 2026, 22 40
/* purpose
* Hot-reloadable config that drives how each body limb rotates with the camera
* look pitch (up/down). One JSON file (config/aimbody.json) controls, per limb,
* how much it pitches/rolls/yaws and around which character axis, all live.
* Does NOT own the animation math, the pose pipeline, or firing logic.
* Does NOT define movement physics or camera behavior.
*/
#pragma once

#include <string>
#include <unordered_map>

#include <glm/glm.hpp>

struct LimbAim {
    float pitch = 0.0f;  // rotation about the character's left-right axis (tilt up/down)
    float yaw = 0.0f;    // rotation about the character's up axis (turn left/right)
    float roll = 0.0f;   // rotation about the character's forward axis (tilt sideways)
};

// R-ARM-AIM-02: independent camera-follow presentation for selected upper-body
// parts. locomotionWeight 1 fully replaces the clip orientation for that part,
// 0 leaves the clip unchanged. Weights are look degrees per camera degree.
struct LimbPresentation {
    float pitchWeight = 1.0f;
    float yawWeight = 1.0f;
    float locomotionWeight = 1.0f;
    float pitchLimitDeg = 90.0f;
    float yawLimitDeg = 90.0f;
    float blendSeconds = 0.15f;
};

class AimBodyConfig {
public:
    static AimBodyConfig& instance();

    bool load(const std::string& path = "config/aimbody.json");
    bool save();
    bool reload();
    bool pollReload();

    // Per-match overrides owned by GamemodeRuntimeResolver. The authored JSON
    // values remain the base and save() always round-trips them unchanged.
    struct ModeResponseOverride {
        float headResponseSeconds = 0.12f;
        float torsoResponseSeconds = 0.18f;
        float armResponseSeconds = 0.14f;
        float weaponStabilitySeconds = 0.10f;
        // Body-led camera: the torso turns toward the wish direction and the
        // head follows the torso instead of chasing the mouse independently.
        bool headFollowsBody = false;
        // Suppress aim-motor torque and bleed angular velocity when the body is
        // within this angular distance of its target. Stops standing jitter.
        float settleDeadbandDegrees = 0.0f;
    };
    void setBodycamResponseOverride(const ModeResponseOverride& value) {
        mBodycamResponseOverride = value;
        mHasBodycamResponseOverride = true;
    }
    void clearBodycamResponseOverride() {
        mHasBodycamResponseOverride = false;
    }
    const ModeResponseOverride* bodycamResponseOverride() const {
        return mHasBodycamResponseOverride ? &mBodycamResponseOverride : nullptr;
    }

    void setEnabledOverride(bool on) { mHasEnabledOverride = true; mEnabledOverride = on; }
    void clearEnabledOverride() { mHasEnabledOverride = false; }
    void setModeOverride(const std::string& mode) {
        mModeOverride = mode;
        mHasModeOverride = true;
    }
    void clearModeOverride() { mHasModeOverride = false; }

    bool enabled() const { return mHasEnabledOverride ? mEnabledOverride : mEnabled; }
    void setEnabled(bool on) { mEnabled = on; }
    bool smoothMode() const { return mode() == "smooth"; }
    // Experimental bodily-momentum mode: the normal-play body is physically
    // simulated and the camera look is a wished orientation (torque, not snap).
    bool physicalMode() const { return mode() == "physical"; }
    // Hybrid: the body is physically simulated but limbs are also sprung toward
    // the procedural animation pose, so it follows animations and weapons while
    // still carrying momentum and colliding.
    bool hybridMode() const { return mode() == "hybrid"; }
    // In hybrid body mode, choose whether the arms keep the physical hybrid
    // target or are driven toward their normal default aimbody pose.
    bool armsDefaultMode() const { return mArmsMode == "default"; }
    const std::string& armsMode() const { return mArmsMode; }
    // Normal-play right-arm pointing policy. "rmb" uses held RMB to aim the
    // physical right arm along camera forward; "off" preserves the existing
    // weapon/animation pose.
    bool rightArmPointingRmb() const { return mRightArmPointingMode == "rmb"; }
    // Player-local target for the physical right-arm center while RMB is held:
    // X = forward, Y = lateral, Z = up.
    const glm::vec3& rightArmPointingCenterOffset() const {
        return mRightArmPointingCenterOffset;
    }
    const glm::vec3& rightArmPointingRotationDegrees() const {
        return mRightArmPointingRotationDegrees;
    }
    float rightArmPointingBlendRate() const { return mRightArmPointingBlendRate; }
    // RMB-only post-physics precision correction rate. 0 disables the extra
    // correction; higher values make the physically aimed right arm settle
    // more strongly toward the weapon/camera target.
    float rightArmPointingStabilityMultiplier() const {
        return mRightArmPointingStabilityMultiplier;
    }
    // Multiplier for the physical RMB target response. 1 = current loose
    // behavior; higher values hold the aim target more strongly.
    float rightArmPointingAimStrength() const { return mRightArmPointingAimStrength; }
    // Higher values make the physical arm catch up more calmly.
    float rightArmPointingFollowDamping() const { return mRightArmPointingFollowDamping; }
    // Angular-speed ceiling for the arm's correction, in radians per second.
    float rightArmPointingMaxFollowSpeed() const { return mRightArmPointingMaxFollowSpeed; }
    bool rightArmPointingFovEnabled() const { return mRightArmPointingFovEnabled; }
    float rightArmPointingFovMultiplier() const { return mRightArmPointingFovMultiplier; }
    float rightArmPointingFovDuration() const { return mRightArmPointingFovDuration; }
    const std::string& rightArmPointingFovEasing() const { return mRightArmPointingFovEasing; }
    float updateRightArmPointingFovBlend(bool held, float dt);
    bool bodyPhysicsMode() const { return physicalMode() || hybridMode(); }
    const std::string& mode() const {
        return mHasModeOverride ? mModeOverride : mMode;
    }
    float smoothingFactor() const { return mSmoothingFactor; }
    float normalMovementArmAimResponseMultiplier() const {
        return mNormalMovementArmAimResponseMultiplier;
    }

    float smoothAngle(float current, float desired, float dt) const;
    float smoothValue(float current, float desired, float dt) const;

    // Returns the per-limb aim gains for a body part name, or nullptr if the
    // limb is not configured.
    const LimbAim* limb(const std::string& name) const;

    bool presentationEnabled() const { return mPresentationEnabled; }
    const LimbPresentation* presentation(const std::string& name) const;
    const std::unordered_map<std::string, LimbPresentation>& presentations() const {
        return mPresentations;
    }

    const std::unordered_map<std::string, LimbAim>& limbs() const { return mLimbs; }
    void setLimb(const std::string& name, const LimbAim& v) { mLimbs[name] = v; }
    void setLimbPitch(const std::string& name, float v) { mLimbs[name].pitch = v; }
    void setLimbYaw(const std::string& name, float v) { mLimbs[name].yaw = v; }
    void setLimbRoll(const std::string& name, float v) { mLimbs[name].roll = v; }

    // Diagnostics for aimbody_dump: set by the animation when it applied a
    // rotation last frame.
    bool appliedLastFrame() const { return mAppliedLastFrame; }
    float lastLookPitch() const { return mLastLookPitch; }
    void setApplied(float lookPitch) { mAppliedLastFrame = true; mLastLookPitch = lookPitch; }
    void clearApplied() { mAppliedLastFrame = false; }

private:
    AimBodyConfig() = default;

    bool mEnabled = true;
    bool mHasEnabledOverride = false;
    bool mEnabledOverride = true;
    bool mHasBodycamResponseOverride = false;
    ModeResponseOverride mBodycamResponseOverride;
    std::string mMode = "default";
    std::string mModeOverride;
    bool mHasModeOverride = false;
    std::string mArmsMode = "hybrid";
    std::string mRightArmPointingMode = "off";
    glm::vec3 mRightArmPointingCenterOffset{0.2f, 0.0f, 0.4f};
    glm::vec3 mRightArmPointingRotationDegrees{0.0f};
    float mRightArmPointingBlendRate = 10.0f;
    float mRightArmPointingStabilityMultiplier = 0.0f;
    float mRightArmPointingAimStrength = 10.0f;
    float mRightArmPointingFollowDamping = 1.0f;
    float mRightArmPointingMaxFollowSpeed = 30.0f;
    bool mRightArmPointingFovEnabled = true;
    float mRightArmPointingFovMultiplier = 0.5f;
    float mRightArmPointingFovDuration = 0.5f;
    std::string mRightArmPointingFovEasing = "ease_in_out";
    float mRightArmPointingFovBlend = 0.0f;
    float mSmoothingFactor = 1.0f;
    float mNormalMovementArmAimResponseMultiplier = 1.5f;
    bool mPresentationEnabled = false;
    std::unordered_map<std::string, LimbAim> mLimbs;
    std::unordered_map<std::string, LimbPresentation> mPresentations;
    std::string mPath = "config/aimbody.json";
    int64_t mLastModified = 0;
    int64_t mLastPollMs = 0;

    bool mAppliedLastFrame = false;
    float mLastLookPitch = 0.0f;
};
