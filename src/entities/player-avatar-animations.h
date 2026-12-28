#pragma once

// 2026-10-14
/* purpose
* Resolve and cache the per-avatar rig and animation set declared in
* assets/avatars/<name>/avatar.json and assets/avatars/<name>/animations.json.
* Merge shared clips from the config/animations library via "include".
* Provide one profile per avatar name so players, NPCs, and remote replicas run
* the same clips (see docs/specs/animations/animations.md).
* Does NOT evaluate clips, does not own the state machine, does not render.
*/

#include <string>
#include <cstdint>
#include <unordered_map>

#include <nlohmann/json_fwd.hpp>

#include "entities/avatar-rig.h"
#include "entities/player-animation-types.h"

class Player;

// Parse the avatar.json "rig" object into an AvatarRig. Shared by the sync
// avatar loader, the per-instance parser, and the animation registry.
void parseAvatarRigJson(const nlohmann::json& root, AvatarRig& out);

// Runtime animation settings, hot-reloaded from config/animations/settings.json.
struct AnimationRuntimeSettings {
    int rootTranslationMode = 2;
    int animationAdvanceMode = 2;
    float crouchHeightScale = 0.5f;
    // R-MOVE-CROUCH-ANCHOR-01: 1 bottom, 2 center, 3 top.
    int crouchHitboxAnchorMode = 3;
    float crouchLegSocketLiftM = 0.35f;
    float crouchSocketBlendSeconds = 0.12f;
    bool renderPoseInterpolation = true;
    // Mode-wide damped follow for the normal-play absolute-arm aim layer.
    // 0 preserves the pre-2026-12-02 behavior; higher values make the rendered
    // arm rotate toward the camera aim target more calmly. Applied at the fixed
    // tick for players, NPCs, and remote replicas.
    float armAimFollowResponseSeconds = 0.0f;
    // R-ARM-AIM-01: used for weapon ADS arms only, including ADS blend-out.
    float adsArmAimFollowResponseSeconds = 0.0f;
    std::string deathPresentation = "auto";
    int hurtTierMode = 1;
    float hurtPercentSmallMax = 15.0f;
    float hurtPercentNormalMax = 30.0f;
    int hurtFixedSmallMax = 10;
    int hurtFixedNormalMax = 50;
    // 2026-11-26 mode 2: keep limb rotations but soft-tether each part's local
    // translation so a limb can never drift far from its socket. Values are
    // metres and are intentionally small.
    float tetherTorso = 0.005f;
    float tetherHead = 0.005f;
    float tetherLeftArm = 0.01f;
    float tetherRightArm = 0.01f;
    float tetherLeftLeg = 0.01f;
    float tetherRightLeg = 0.01f;
    std::unordered_map<std::string, int> statePriorities;
};

const AnimationRuntimeSettings& animationRuntimeSettings();
void pollAnimationRuntimeSettings();
int animationStatePriority(const std::string& state);
// Effective mode/limits including live overrides. 0 override means "use JSON".
int animationRootTranslationMode();
float animationTetherBudget(const std::string& part);
void setAnimationRootTranslationModeOverride(int mode);
void setAnimationTetherBudgetOverride(const std::string& part, float meters);
void clearAnimationTetherBudgetOverrides();
void setAnimationTetherDiagnosticActor(const std::string& actor);
const std::string& animationTetherDiagnosticActor();
// Presentation-only interpolation factor between the last two fixed poses.
float animationRenderAlpha();
void setAnimationRenderAlpha(float alpha);

class AvatarAnimationRegistry {
public:
    static AvatarAnimationRegistry& instance();

    // The animation set for an avatar name. Never returns null; when no
    // animations file exists the returned set has valid=false so callers fall
    // back to the global profile.
    const AvatarAnimationSet* getAnimationSet(const std::string& avatarName,
                                              std::uint32_t activationTick = 0);

    // The rig for an avatar name. present=false when no rig is declared.
    const AvatarRig* getRig(const std::string& avatarName);

    // Bounded cache-size counters for performance evidence.
    std::size_t cacheSize() const { return mEntries.size(); }
    std::size_t cachedClipCount() const {
        std::size_t count = 0;
        for (const auto& item : mEntries)
            count += item.second.set.clips.size();
        return count;
    }

    // Drop one entry (or all) so the next get() re-reads from disk.
    void invalidate(const std::string& avatarName = "");

    // Re-read changed per-avatar files (live actor update path, 100 ms throttle).
    void pollReload(std::uint32_t activationTick = 0);

private:
    AvatarAnimationRegistry() = default;

    struct Entry {
        AvatarRig rig;
        AvatarAnimationSet set;
        bool loaded = false;
        std::uint64_t avatarWrite = 0;
        std::uint64_t animWrite = 0;
        std::uint64_t revision = 0;
        std::string animPath;
        std::unordered_map<std::string, std::uint64_t> dependencyWrites;
    };

    Entry& load(const std::string& avatarName, std::uint32_t activationTick = 0);

    std::unordered_map<std::string, Entry> mEntries;
    std::uint64_t mLastPollMs = 0;
};

// R-ANIM-EDITOR-CLIP-01: assigned animation clip for a replicated NPC,
// resolved from the authoritative map preset via the snapshot preset index.
// Stored beside the player-animation state so game logic lives in the
// animation owner; keyed by actor pointer on the owning thread to avoid
// extending the widely included player.h layout.
std::string npcAssignedAnimationClip(const Player& player);
void setNpcAssignedAnimationClip(const Player& player,
                                 const std::string& clip);
void clearNpcAssignedAnimationClip(const Player& player);

// Stops and joins the config watcher thread. The generation calls this on
// unload so a hot reload cannot leak another recursive watcher.
void shutdownAnimationFileWatch();
