// 2026-11-29
/* purpose
* Own the authored held-weapon pose: config/weapons/pose/<weapon>.json.
* Parse, validate, atomically save, and hot reload the socket/hand, the base
* offset/rotation/scale, and the fire/reload/ADS/support-hand tracks that the
* viewmodel applies. One pose feeds the first-person viewmodel, the
* third-person weapon transform, the muzzle, and the projectile origin.
* Does NOT own weapon damage, recoil accumulation, rendering, or the editor UI.
*/
#pragma once

#include <glm/glm.hpp>
#include <cstdint>
#include <string>
#include <unordered_map>

struct WeaponPoseTrack {
    bool enabled = false;
    float durationSeconds = 0.12f;
    glm::vec3 offset{0.0f};
    glm::vec3 rotationDegrees{0.0f};
    glm::vec3 scale{1.0f};
};

struct WeaponPoseSupportHand {
    bool enabled = false;
    std::string target = "foregrip";
};

struct WeaponPoseDef {
    bool present = false;
    int version = 1;
    std::string weapon;
    std::string socket = "hand.R";
    std::string hand = "rightArm";
    glm::vec3 offset{0.0f};
    glm::vec3 rotationDegrees{0.0f};
    glm::vec3 scale{1.0f};
    WeaponPoseTrack fire;
    WeaponPoseTrack reload;
    WeaponPoseTrack ads;
    // Action-phase attachment used by authored windup/active/recovery/
    // return-to-idle actions. Applied on top of the base pose while the actor's
    // replicated action phase matches; never changes damage.
    WeaponPoseTrack windup;
    WeaponPoseTrack active;
    WeaponPoseTrack recovery;
    WeaponPoseTrack returnPose;
    WeaponPoseSupportHand supportHand;
};

class WeaponPoseCatalog {
public:
    static WeaponPoseCatalog& instance();

    // Cached pose for a weapon id. Returns nullptr when no pose file exists.
    const WeaponPoseDef* forWeapon(const std::string& weaponId);
    bool save(const WeaponPoseDef& pose, std::string* error = nullptr);
    void invalidate(const std::string& weaponId);
    static std::string pathFor(const std::string& weaponId);

    // Editor draft for live preview. Owned by the caller.
    void setPreview(const WeaponPoseDef* preview) { mPreview = preview; }
    const WeaponPoseDef* preview() const { return mPreview; }

private:
    WeaponPoseCatalog() = default;

    struct Entry {
        WeaponPoseDef pose;
        std::uint64_t write = 0;
        // Hot-path guard: the pose file may be edited at any time, but the
        // per-call write-stamp check is a filesystem stat. Config reload policy
        // is 1 Hz (server-tick-budget / culling-and-work-avoidance), so a
        // rendered actor never pays a stat per frame.
        std::uint64_t checkedMs = 0;
        bool loaded = false;
    };

    static std::string safeSegment(const std::string& value);
    void load(const std::string& weaponId, Entry& entry);

    std::unordered_map<std::string, Entry> mEntries;
    const WeaponPoseDef* mPreview = nullptr;
};
