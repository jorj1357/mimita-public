// 2026-11-28
/* purpose
* Own per-avatar/clip animation override files:
* config/animations/overrides/<avatar>/<clip>.json.
* Parse, deterministically sample, atomically save, and hot reload per-part
* rotation/translation/scale tracks authored over an immutable base clip.
* Also owns the canonical base-clip hash an override was authored against.
* Does NOT write base clips, evaluate the pose pipeline, or render.
*/
#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "animation-clip-sampling.h"

struct AnimOverrideKey {
    int tick = 0;
    int interp = 0;
    glm::vec3 translation{0.0f};
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 scale{1.0f};
};

struct AnimOverrideTrack {
    // Each channel is independently authoritative when non-empty. A missing
    // channel falls back to the base clip sample.
    std::vector<AnimOverrideKey> rotation;
    std::vector<AnimOverrideKey> translation;
    std::vector<AnimOverrideKey> scale;

    bool empty() const {
        return rotation.empty() && translation.empty() && scale.empty();
    }
};

struct AnimTimelineMarker {
    std::string name;
    int tick = 0;
};

struct AnimationClipOverride {
    int version = 1;
    std::string avatar;
    std::string clip;
    std::string baseClipSha256;
    int tickRate = 60;
    // R-ANIM-EDITOR-CLIP-01: a standalone override defines a whole new clip
    // rather than patching a base clip from the avatar's included library.
    bool standalone = false;
    int durationTicks = 60;
    bool loop = true;
    std::unordered_map<std::string, AnimOverrideTrack> tracks;
    // R-ANIM-EDITOR-TIMELINE-01: named timeline markers (labels only; they
    // never change gameplay phase timing).
    std::vector<AnimTimelineMarker> markers;

    bool empty() const {
        for (const auto& entry : tracks)
            if (!entry.second.empty()) return false;
        return true;
    }
};

class AnimationOverrideRegistry {
public:
    static AnimationOverrideRegistry& instance();

    // Cached override for an avatar/clip, or nullptr when no file exists.
    // While the editor is previewing this pair, returns the draft instead.
    const AnimationClipOverride* activeFor(const std::string& avatar,
                                           const std::string& clip);

    // R-ANIM-EDITOR-CLIP-01: build a standalone authored clip from the
    // override file when present; false leaves the base/lib path unchanged.
    bool standaloneFor(const std::string& avatar, const std::string& clip,
                       AnimClip& out);
    static std::string directoryFor(const std::string& avatar);
    static std::vector<std::string> listStandaloneClipFiles(
        const std::string& avatar);
    static bool loadStandaloneClipFile(const std::string& path, AnimClip& out,
                                       std::string* outClipId = nullptr);

    // Atomic save. Creates parent directories and replaces the file.
    bool save(const AnimationClipOverride& data, std::string* error = nullptr);

    // Drop a cached entry so the next lookup re-reads the file.
    void invalidate(const std::string& avatar, const std::string& clip);
    void invalidateAll();

    // Editor draft pointer. Owned by the caller; must outlive the preview.
    void setPreview(const AnimationClipOverride* preview) { mPreview = preview; }
    const AnimationClipOverride* preview() const { return mPreview; }

    static std::string pathFor(const std::string& avatar, const std::string& clip);

    // Canonical hash of the parsed base clip (not the file bytes). Deterministic
    // across runs so an override can detect a base change.
    static std::string baseClipHash(const AnimClip& clip);

    // Apply override channels for one part onto a sampled pose. Returns true
    // when at least one channel replaced the base value.
    static bool applyToPart(const AnimationClipOverride& data,
                            const std::string& part, float tick,
                            int durationTicks, bool loop,
                            AnimSampling::OverlayResult& inOut);

    // Capture one part of the base clip at a tick (editor "key current pose").
    static bool captureBasePart(const AnimClip& clip, const std::string& part,
                                float tick, AnimSampling::Sample& out);

    // Re-stat loaded files (100 ms throttle). Safe to call every tick.
    void pollReload();

private:
    AnimationOverrideRegistry() = default;

    struct Entry {
        AnimationClipOverride data;
        std::string path;
        std::uint64_t write = 0;
        bool exists = false;
        bool loaded = false;
    };

    static std::string cacheKey(const std::string& avatar,
                                const std::string& clip);
    static std::string safeSegment(const std::string& value);
    bool avatarHasOverrides(const std::string& avatar);

    std::unordered_map<std::string, Entry> mEntries;
    std::unordered_map<std::string, bool> mAvatarDirs;
    const AnimationClipOverride* mPreview = nullptr;
    std::uint64_t mLastPollMs = 0;
    std::uint64_t mLastDirPollMs = 0;
};
