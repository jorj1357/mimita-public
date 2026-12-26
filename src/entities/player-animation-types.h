// 2026-12-26
// Per-avatar animation configuration vocabulary shared by the player config
// loader, AvatarAnimationRegistry, and procedural animation. Kept out of
// player.h so Player only stores a forward-declared AvatarAnimationSet pointer.
#pragma once

#include <string>
#include <unordered_map>

#include <glm/glm.hpp>

#include "entities/animation-clip-types.h"

// ── Per-avatar animation set (animations.json + includes) ──────────
struct AvatarStateMap {
    std::string def = "idle";
    std::string walk = "walk";
    std::string fly = "fly";
    std::string crawl = "crawl";
    std::string swim = "swim";
    // Optional per-state clips; empty means "not provided" and the legacy
    // locomotion/default selection is used for that state.
    std::string run;      // fast grounded locomotion
    std::string jump;     // airborne and rising
    std::string fall;     // airborne and falling
    std::string land;     // brief landing pose
    std::string crouch;   // grounded crouch
    std::string crouchWalk; // grounded crouched locomotion
    std::string crouchIn; // transition into crouch
    std::string crouchOut;// transition out of crouch
    std::string dash;     // authored dash pose
    std::string downDash; // authored down-dash pose
    std::string freeze;   // authored freeze pose
    std::string knockback;// authored knockback pose
    std::string respawn;  // brief spawn pose
    std::string attack;   // empty = off
    std::string equip;    // tool equip clip
    std::string hurt;     // generic hurt fallback
    std::string hurtSmall;
    std::string hurtNormal;
    std::string hurtLarge;
    std::string death;    // generic death fallback
    std::string deathSmall;
};

struct AvatarAnimationSet {
    bool valid = false;
    // Opt-in authored base-pose policy (avatar.json `animation_profile.poseComposition`).
    // Other procedural pose layers are suppressed; AimBody remains layered
    // unless the selected clip sets aimLayer to false.
    bool authoredOnly = false;
    // Opt-in NPC playback: advance one authored clip tick per simulation tick
    // and ignore velocity/multiplier playback scaling. Player actors ignore it.
    bool npcTickLocked = false;
    std::unordered_map<std::string, AnimClip> clips;
    AvatarStateMap states;
};

struct AxisLock {
    bool x = true;
    bool y = true;
    bool z = true;
};

struct WeaponPoseConfig {
    bool useWeaponPose = true;
    AnimKeyframePart leftArm;
    AnimKeyframePart rightArm;
};

struct LayeredAnimConfig {
    std::unordered_map<std::string, AnimClip> animations;
    AnimKeyframePart reloadOverlay;
};

// Generic pose overlay config — used by dashPose, freezePose, etc.
// Each body part has rotation (Euler degrees) + translation (meters).
struct PoseOverlayConfig {
    glm::vec3 torsoRotation{0.0f};
    glm::vec3 torsoTranslation{0.0f};
    glm::vec3 headRotation{0.0f};
    glm::vec3 headTranslation{0.0f};
    glm::vec3 leftArmRotation{0.0f};
    glm::vec3 leftArmTranslation{0.0f};
    glm::vec3 rightArmRotation{0.0f};
    glm::vec3 rightArmTranslation{0.0f};
    glm::vec3 leftLegRotation{0.0f};
    glm::vec3 leftLegTranslation{0.0f};
    glm::vec3 rightLegRotation{0.0f};
    glm::vec3 rightLegTranslation{0.0f};
    float blendInTime = 0.08f;
    float blendOutTime = 0.12f;
    bool snapIn = false;
};

struct DashPoseConfig : PoseOverlayConfig {
    DashPoseConfig() {
        torsoRotation = {10.0f, 0.0f, 0.0f};
        torsoTranslation = {0.1f, 0.0f, 0.0f};
        headRotation = {5.0f, 0.0f, 0.0f};
        headTranslation = {0.05f, 0.0f, 0.0f};
        leftArmRotation = {0.0f, 0.0f, 160.0f};
        rightArmRotation = {0.0f, 0.0f, -160.0f};
        leftLegRotation = {0.0f, 0.0f, -30.0f};
        rightLegRotation = {0.0f, 0.0f, 50.0f};
        blendInTime = 0.08f;
        blendOutTime = 0.12f;
    }
};

struct FreezePoseConfig : PoseOverlayConfig {
    FreezePoseConfig() {
        torsoRotation = {18.0f, 0.0f, -10.0f};
        torsoTranslation = {0.15f, -0.05f, 0.0f};
        headRotation = {-10.0f, 0.0f, -8.0f};
        headTranslation = {0.1f, -0.05f, 0.0f};
        leftArmRotation = {-20.0f, 20.0f, 85.0f};
        leftArmTranslation = {0.18f, 0.05f, 0.0f};
        rightArmRotation = {10.0f, -15.0f, -55.0f};
        rightArmTranslation = {0.12f, -0.05f, 0.0f};
        leftLegRotation = {12.0f, 0.0f, -10.0f};
        rightLegRotation = {12.0f, 0.0f, 10.0f};
        blendInTime = 0.03f;
        blendOutTime = 0.05f;
        snapIn = true;
    }
};

struct PlayerProceduralConfig {
    float weaponSwayAmount = 0.15f;
    float weaponSwaySpeed = 8.0f;
    float torsoAimYawStrength = 0.6f;
    float torsoAimPitchStrength = 0.3f;
    float armAimYawStrength = 0.25f;
    float armAimPitchStrength = 0.45f;
    float armSwingAmount = 75.0f;
    float legSwingAmount = 65.0f;
    float torsoLeanAmount = -20.0f;
    float headCounterAmount = 12.0f;
    float bobHeight = 0.12f;
    float walkFrequency = 6.5f;
    float walkFrequencyMultiplier = 6.0f;
    float idleSwayAmount = 0.05f;
    float idleSwaySpeed = 3.0f;
    float idleArmRotationDeg = 3.0f;
    float idleLegRotationDeg = 3.0f;
    float idleTorsoRotationDeg = 1.0f;
    float idleHeadRotationDeg = 0.5f;
    float idleArmSpeed = 2.0f;
    float idleLegSpeed = 1.8f;
    float idleTorsoSpeed = 1.5f;
    float idleHeadSpeed = 1.0f;
    float idleBreathingAmount = 0.02f;
    float idleBreathingSpeed = 1.0f;
    float idleDebugStrength = 1.0f;
    LayeredAnimConfig layers;
    std::unordered_map<std::string, WeaponPoseConfig> weaponPoses;
    std::unordered_map<std::string, AxisLock> axisLocks;
    DashPoseConfig dashPose;
    FreezePoseConfig freezePose;
    int walkStartTickOnEnter = 7;
    int animationStateTransitionFrames = 1;
};

extern PlayerProceduralConfig gPlayerProcedural;

// Poll config/player-procedural.json for changes.
void updatePlayerProceduralHotReload(float dt);
bool reloadPlayerProceduralConfig();
