#include "animation-overrides.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>

#include <nlohmann/json.hpp>

#include "animation-rotation.h"
#include "animation-tick-rate.h"
#include "debug/debug-log.h"
#include "debug/structured-log.h"
#include "utils/path_utils.h"
#include "worldproject/world-project-sha256.h"

namespace {

using nlohmann::json;

std::uint64_t fileWriteStamp(const std::string& path)
{
    std::error_code ec;
    const auto t = std::filesystem::last_write_time(path, ec);
    if (ec)
        return 0;
    return (std::uint64_t)t.time_since_epoch().count();
}

std::uint64_t nowMs()
{
    return (std::uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

int parseInterpValue(const json& value)
{
    if (value.is_number_integer()) {
        const int raw = value.get<int>();
        if (raw >= 0 && raw <= (int)AnimInterp::Step)
            return raw;
        return (int)AnimInterp::Linear;
    }
    if (!value.is_string())
        return (int)AnimInterp::Linear;
    const std::string text = value.get<std::string>();
    if (text == "smooth") return (int)AnimInterp::Smooth;
    if (text == "ease_in" || text == "easein") return (int)AnimInterp::EaseIn;
    if (text == "ease_out" || text == "easeout") return (int)AnimInterp::EaseOut;
    if (text == "ease_in_out" || text == "easeinout") return (int)AnimInterp::EaseInOut;
    if (text == "step") return (int)AnimInterp::Step;
    return (int)AnimInterp::Linear;
}

const char* interpName(int interp)
{
    switch (static_cast<AnimInterp>(interp)) {
        case AnimInterp::Smooth:    return "smooth";
        case AnimInterp::EaseIn:    return "ease_in";
        case AnimInterp::EaseOut:   return "ease_out";
        case AnimInterp::EaseInOut: return "ease_in_out";
        case AnimInterp::Step:      return "step";
        case AnimInterp::Linear:
        default:                    return "linear";
    }
}

bool readVec3(const json& value, glm::vec3& out)
{
    if (!value.is_array() || value.size() < 3)
        return false;
    for (int i = 0; i < 3; ++i) {
        if (!value[(std::size_t)i].is_number())
            return false;
        out[i] = value[(std::size_t)i].get<float>();
    }
    return true;
}

bool readQuat(const json& value, glm::quat& out)
{
    if (!value.is_array() || value.size() < 4)
        return false;
    for (int i = 0; i < 4; ++i) {
        if (!value[(std::size_t)i].is_number())
            return false;
        out[i] = value[(std::size_t)i].get<float>();
    }
    return true;
}

void normalizeKeys(std::vector<AnimOverrideKey>& keys)
{
    std::stable_sort(keys.begin(), keys.end(),
        [](const AnimOverrideKey& a, const AnimOverrideKey& b) {
            return a.tick < b.tick;
        });
    // A duplicate tick keeps the last authored value so hand edits stay sane.
    std::vector<AnimOverrideKey> unique;
    unique.reserve(keys.size());
    for (const AnimOverrideKey& key : keys) {
        if (!unique.empty() && unique.back().tick == key.tick)
            unique.back() = key;
        else
            unique.push_back(key);
    }
    keys.swap(unique);
}

void parseTrackChannel(const json& keysJson, bool rotationChannel,
                       bool translationChannel,
                       std::vector<AnimOverrideKey>& out)
{
    if (!keysJson.is_array())
        return;
    for (const auto& item : keysJson) {
        if (!item.is_object())
            continue;
        AnimOverrideKey key;
        key.tick = item.value("tick", 0);
        key.interp = parseInterpValue(item.contains("interp") ? item["interp"]
                                                              : json("linear"));
        if (rotationChannel) {
            if (item.contains("quat") && readQuat(item["quat"], key.rotation)) {
                key.rotation = AnimRotation::safeNormalize(key.rotation);
            } else if (item.contains("rotationEulerDegrees")) {
                glm::vec3 degrees{0.0f};
                if (readVec3(item["rotationEulerDegrees"], degrees))
                    key.rotation = AnimRotation::eulerXyzDegreesToQuat(degrees);
            }
        }
        if (translationChannel) {
            if (item.contains("offset"))
                readVec3(item["offset"], key.translation);
            else if (item.contains("translation"))
                readVec3(item["translation"], key.translation);
        }
        if (!rotationChannel && !translationChannel) {
            if (item.contains("value"))
                readVec3(item["value"], key.scale);
            else if (item.contains("scale"))
                readVec3(item["scale"], key.scale);
        }
        out.push_back(key);
    }
    normalizeKeys(out);
}

json writeTrackChannel(const std::vector<AnimOverrideKey>& keys,
                       const char* valueName, bool rotationChannel,
                       bool translationChannel)
{
    json array = json::array();
    for (const AnimOverrideKey& key : keys) {
        json item;
        item["tick"] = key.tick;
        item["interp"] = interpName(key.interp);
        if (rotationChannel) {
            item["quat"] = {key.rotation.x, key.rotation.y,
                            key.rotation.z, key.rotation.w};
        } else if (translationChannel) {
            item[valueName] = {key.translation.x, key.translation.y,
                               key.translation.z};
        } else {
            item[valueName] = {key.scale.x, key.scale.y, key.scale.z};
        }
        array.push_back(std::move(item));
    }
    return array;
}

// Sample one override channel list. Keys are sorted and duplicate-free.
AnimOverrideKey sampleKeys(const std::vector<AnimOverrideKey>& keys,
                           float tick, int durationTicks, bool loop)
{
    if (keys.empty())
        return AnimOverrideKey{};
    if (keys.size() == 1)
        return keys.front();

    const float duration = (float)std::max(1, durationTicks);
    const AnimOverrideKey* prev = &keys.front();
    const AnimOverrideKey* next = &keys.front();
    bool wrapped = false;

    if (tick < (float)keys.front().tick) {
        if (loop) {
            prev = &keys.back();
            next = &keys.front();
            wrapped = true;
        } else {
            return keys.front();
        }
    } else if (tick > (float)keys.back().tick) {
        if (loop) {
            prev = &keys.back();
            next = &keys.front();
            wrapped = true;
        } else {
            return keys.back();
        }
    } else {
        for (std::size_t i = 0; i < keys.size(); ++i) {
            if ((float)keys[i].tick <= tick) prev = &keys[i];
            if ((float)keys[i].tick >= tick) { next = &keys[i]; break; }
        }
    }

    float t = 0.0f;
    if (prev != next) {
        if (wrapped) {
            const float prevTick = (tick < (float)keys.front().tick)
                ? (float)keys.back().tick - duration
                : (float)keys.back().tick;
            const float nextTick = (tick < (float)keys.front().tick)
                ? (float)keys.front().tick
                : (float)keys.front().tick + duration;
            const float range = nextTick - prevTick;
            t = range > 0.001f ? (tick - prevTick) / range : 0.0f;
        } else {
            const float range = (float)(next->tick - prev->tick);
            t = range > 0.001f ? (tick - (float)prev->tick) / range : 0.0f;
        }
    }
    t = AnimSampling::applyEase(t, prev->interp);

    AnimOverrideKey out = *prev;
    out.tick = (int)std::lround(tick);
    out.translation = glm::mix(prev->translation, next->translation, t);
    out.rotation = AnimRotation::safeNormalize(
        AnimRotation::slerpShortest(prev->rotation, next->rotation, t));
    out.scale = glm::mix(prev->scale, next->scale, t);
    return out;
}

void parseOverrideJson(const json& root, const std::string& fallbackAvatar,
                       const std::string& fallbackClip,
                       AnimationClipOverride& parsed)
{
    parsed = AnimationClipOverride{};
    parsed.version = root.value("version", 1);
    parsed.avatar = root.value("avatar", fallbackAvatar);
    parsed.clip = root.value("clip", fallbackClip);
    parsed.baseClipSha256 = root.value("base_clip_sha256", std::string{});
    parsed.tickRate = root.value("tick_rate", (int)AnimTick::kAuthoredHz);
    parsed.standalone = root.value("standalone", false);
    parsed.durationTicks = std::clamp(root.value("duration_ticks", 60), 1, 600);
    parsed.loop = root.value("loop", true);
    if (root.contains("tracks") && root["tracks"].is_object()) {
        for (auto t = root["tracks"].begin(); t != root["tracks"].end(); ++t) {
            if (!t.value().is_object()) continue;
            AnimOverrideTrack track;
            if (t.value().contains("rotation"))
                parseTrackChannel(t.value()["rotation"], true, false,
                                  track.rotation);
            if (t.value().contains("translation"))
                parseTrackChannel(t.value()["translation"], false, true,
                                  track.translation);
            if (t.value().contains("scale"))
                parseTrackChannel(t.value()["scale"], false, false,
                                  track.scale);
            if (!track.empty())
                parsed.tracks[t.key()] = std::move(track);
        }
    }
    if (root.contains("markers") && root["markers"].is_array()) {
        for (const json& item : root["markers"]) {
            if (!item.is_object()) continue;
            AnimTimelineMarker marker;
            marker.name = item.value("name", std::string{});
            marker.tick = item.value("tick", 0);
            if (marker.name.empty()) continue;
            parsed.markers.push_back(std::move(marker));
        }
    }
}

void buildStandaloneClipData(const AnimationClipOverride& data, AnimClip& out)
{
    out = AnimClip{};
    out.durationTicks = std::clamp(data.durationTicks, 1, 600);
    out.loop = data.loop;
    // Standalone authored clips display exactly the keyed pose: no velocity
    // scaling, no aim overlay, and authored root translation is kept.
    out.aimLayer = false;
    out.speedBased = false;
    out.speedScaleFromVelocity = false;
    out.rootTranslationMode = 1;
    out.rootTranslationScale = 1.0f;
    out.speedMultiplier = 1.0f;

    std::vector<int> ticks;
    for (const auto& [part, track] : data.tracks) {
        (void)part;
        for (const auto* keys : {&track.rotation, &track.translation,
                                 &track.scale})
            for (const AnimOverrideKey& key : *keys)
                ticks.push_back(key.tick);
    }
    std::sort(ticks.begin(), ticks.end());
    ticks.erase(std::unique(ticks.begin(), ticks.end()), ticks.end());
    if (ticks.empty()) ticks.push_back(0);

    int fallbackInterp = (int)AnimInterp::Linear;
    for (const auto& [part, track] : data.tracks) {
        (void)part;
        for (const auto* keys : {&track.rotation, &track.translation,
                                 &track.scale})
            if (!keys->empty()) {
                fallbackInterp = std::clamp(keys->front().interp, 0,
                    (int)AnimInterp::Step);
                break;
            }
        if (fallbackInterp != 0) break;
    }

    out.keyframes.reserve(ticks.size());
    for (int tick : ticks) {
        AnimKeyframe keyframe;
        keyframe.tick = tick;
        int interp = fallbackInterp;
        bool foundInterp = false;
        for (const auto& [part, track] : data.tracks) {
            for (const auto* keys : {&track.rotation, &track.translation,
                                     &track.scale})
                for (const AnimOverrideKey& key : *keys)
                    if (key.tick == tick && !foundInterp) {
                        interp = std::clamp(key.interp, 0,
                                            (int)AnimInterp::Step);
                        foundInterp = true;
                    }
            AnimOverrideKey rotation = track.rotation.empty()
                ? AnimOverrideKey{}
                : sampleKeys(track.rotation, (float)tick,
                             out.durationTicks, out.loop);
            AnimOverrideKey translation = track.translation.empty()
                ? AnimOverrideKey{}
                : sampleKeys(track.translation, (float)tick,
                             out.durationTicks, out.loop);
            AnimOverrideKey scale = track.scale.empty()
                ? AnimOverrideKey{}
                : sampleKeys(track.scale, (float)tick,
                             out.durationTicks, out.loop);
            AnimKeyframePart animPart;
            animPart.translation = translation.translation;
            animPart.rotationQuat = rotation.rotation;
            animPart.rotation =
                AnimRotation::eulerXyzDegreesFromQuat(rotation.rotation);
            animPart.scale = scale.scale;
            keyframe.parts[part] = animPart;
        }
        keyframe.interp = static_cast<AnimInterp>(interp);
        out.keyframes.push_back(std::move(keyframe));
    }
}

} // namespace

AnimationOverrideRegistry& AnimationOverrideRegistry::instance()
{
    static AnimationOverrideRegistry registry;
    return registry;
}

std::string AnimationOverrideRegistry::safeSegment(const std::string& value)
{
    std::string out;
    out.reserve(value.size());
    for (unsigned char c : value) {
        const bool keep = std::isalnum(c) != 0 || c == '_' || c == '-' || c == '.';
        out.push_back(keep ? (char)c : '_');
    }
    if (out.empty())
        out = "unnamed";
    return out;
}

std::string AnimationOverrideRegistry::pathFor(const std::string& avatar,
                                               const std::string& clip)
{
    const std::filesystem::path base =
        std::filesystem::path(resolveAssetPath("config/animations/overrides"));
    return (base / safeSegment(avatar) / (safeSegment(clip) + ".json")).string();
}

std::string AnimationOverrideRegistry::directoryFor(const std::string& avatar)
{
    const std::filesystem::path base =
        std::filesystem::path(resolveAssetPath("config/animations/overrides"));
    return (base / safeSegment(avatar)).string();
}

std::vector<std::string> AnimationOverrideRegistry::listStandaloneClipFiles(
    const std::string& avatar)
{
    std::vector<std::string> files;
    if (avatar.empty()) return files;
    const std::string dir = directoryFor(avatar);
    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec)) return files;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (ec) break;
        if (!entry.is_regular_file()) continue;
        if (entry.path().extension() != ".json") continue;
        files.push_back(entry.path().string());
    }
    std::sort(files.begin(), files.end());
    return files;
}

bool AnimationOverrideRegistry::loadStandaloneClipFile(
    const std::string& path, AnimClip& out, std::string* outClipId)
{
    std::ifstream file(path);
    if (!file.is_open()) return false;
    try {
        const json root = json::parse(file, nullptr, true, true);
        AnimationClipOverride parsed;
        parseOverrideJson(root, "", "", parsed);
        if (!parsed.standalone) return false;
        if (parsed.clip.empty())
            parsed.clip = std::filesystem::path(path).stem().string();
        if (parsed.clip.empty()) return false;
        if (outClipId) *outClipId = parsed.clip;
        buildStandaloneClipData(parsed, out);
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

bool AnimationOverrideRegistry::standaloneFor(const std::string& avatar,
                                               const std::string& clip,
                                               AnimClip& out)
{
    const AnimationClipOverride* data = activeFor(avatar, clip);
    if (data == nullptr || !data->standalone) return false;
    buildStandaloneClipData(*data, out);
    return true;
}

std::string AnimationOverrideRegistry::cacheKey(const std::string& avatar,
                                                const std::string& clip)
{
    return avatar + "\n" + clip;
}

std::string AnimationOverrideRegistry::baseClipHash(const AnimClip& clip)
{
    json root;
    root["durationTicks"] = clip.durationTicks;
    root["loop"] = clip.loop;
    root["aimLayer"] = clip.aimLayer;
    root["rootTranslationMode"] = clip.rootTranslationMode;
    root["rootTranslationScale"] = clip.rootTranslationScale;
    root["speedMultiplier"] = clip.speedMultiplier;
    root["partMask"] = clip.partMask;

    json keyframes = json::array();
    for (const AnimKeyframe& keyframe : clip.keyframes) {
        json kf;
        kf["tick"] = keyframe.tick;
        kf["interp"] = (int)keyframe.interp;
        json parts = json::object();
        for (const auto& entry : keyframe.parts) {
            const AnimKeyframePart& part = entry.second;
            parts[entry.first] = json{
                {"translation", {part.translation.x, part.translation.y,
                                 part.translation.z}},
                {"quat", {part.rotationQuat.x, part.rotationQuat.y,
                          part.rotationQuat.z, part.rotationQuat.w}},
                {"scale", {part.scale.x, part.scale.y, part.scale.z}}};
        }
        kf["parts"] = std::move(parts);
        keyframes.push_back(std::move(kf));
    }
    root["keyframes"] = std::move(keyframes);
    return MimitaWorldProject::sha256Hex(root.dump());
}

bool AnimationOverrideRegistry::captureBasePart(const AnimClip& clip,
                                                const std::string& part,
                                                float tick,
                                                AnimSampling::Sample& out)
{
    return AnimSampling::samplePart(clip, part, tick, out);
}

bool AnimationOverrideRegistry::applyToPart(const AnimationClipOverride& data,
                                            const std::string& part, float tick,
                                            int durationTicks, bool loop,
                                            AnimSampling::OverlayResult& inOut)
{
    const auto it = data.tracks.find(part);
    if (it == data.tracks.end())
        return false;
    const AnimOverrideTrack& track = it->second;
    bool applied = false;
    if (!track.rotation.empty()) {
        const AnimOverrideKey key =
            sampleKeys(track.rotation, tick, durationTicks, loop);
        inOut.rotation = AnimRotation::eulerXyzDegreesFromQuat(key.rotation);
        applied = true;
    }
    if (!track.translation.empty()) {
        inOut.translation =
            sampleKeys(track.translation, tick, durationTicks, loop).translation;
        applied = true;
    }
    if (!track.scale.empty()) {
        inOut.scale = sampleKeys(track.scale, tick, durationTicks, loop).scale;
        applied = true;
    }
    return applied;
}

bool AnimationOverrideRegistry::avatarHasOverrides(const std::string& avatar)
{
    const std::uint64_t now = nowMs();
    if (mLastDirPollMs == 0 || now - mLastDirPollMs >= 500) {
        mLastDirPollMs = now;
        mAvatarDirs.clear();
    }
    const auto it = mAvatarDirs.find(avatar);
    if (it != mAvatarDirs.end())
        return it->second;
    const std::filesystem::path dir =
        std::filesystem::path(resolveAssetPath("config/animations/overrides")) /
        safeSegment(avatar);
    std::error_code ec;
    const bool exists = std::filesystem::is_directory(dir, ec);
    mAvatarDirs[avatar] = exists;
    return exists;
}

const AnimationClipOverride* AnimationOverrideRegistry::activeFor(
    const std::string& avatar, const std::string& clip)
{
    if (avatar.empty() || clip.empty())
        return nullptr;
    if (mPreview && mPreview->avatar == avatar && mPreview->clip == clip)
        return mPreview;
    if (!avatarHasOverrides(avatar))
        return nullptr;

    pollReload();
    const std::string key = cacheKey(avatar, clip);
    auto it = mEntries.find(key);
    if (it == mEntries.end() || !it->second.loaded) {
        Entry entry;
        entry.path = pathFor(avatar, clip);
        entry.data.avatar = avatar;
        entry.data.clip = clip;
        entry.write = fileWriteStamp(entry.path);
        entry.exists = entry.write != 0;
        entry.loaded = true;
        if (entry.exists) {
            std::ifstream file(entry.path);
            if (file.is_open()) {
                try {
                    json root = json::parse(file, nullptr, true, true);
                    AnimationClipOverride parsed;
                    parseOverrideJson(root, avatar, clip, parsed);
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Animation, StructuredLevel::Important,
                        "anim.override.loaded", avatar,
                        "animation clip override loaded", 0,
                        {{"avatar", avatar}, {"clip", clip},
                         {"path", entry.path},
                         {"base_clip_sha256", parsed.baseClipSha256},
                         {"standalone", parsed.standalone},
                         {"duration_ticks", parsed.durationTicks},
                         {"loop", parsed.loop},
                         {"parts", parsed.tracks.size()}});
                    entry.data = std::move(parsed);
                } catch (const std::exception& e) {
                    entry.exists = false;
                    StructuredLogger::instance().writeEvent(
                        StructuredCategory::Animation, StructuredLevel::Errors,
                        "anim.override.rejected", avatar,
                        "animation clip override rejected; base clip used", 0,
                        {{"avatar", avatar}, {"clip", clip},
                         {"path", entry.path}, {"reason", e.what()}});
                }
            } else {
                entry.exists = false;
            }
        }
        it = mEntries.insert_or_assign(key, std::move(entry)).first;
        if (mEntries.size() > 512) {
            for (auto e = mEntries.begin(); e != mEntries.end(); ) {
                if (!e->second.exists)
                    e = mEntries.erase(e);
                else
                    ++e;
            }
        }
    }
    return it->second.exists ? &it->second.data : nullptr;
}

void AnimationOverrideRegistry::pollReload()
{
    const std::uint64_t now = nowMs();
    if (mLastPollMs != 0 && now - mLastPollMs < 100)
        return;
    mLastPollMs = now;

    for (auto& entry : mEntries) {
        Entry& e = entry.second;
        if (e.path.empty())
            continue;
        const std::uint64_t write = fileWriteStamp(e.path);
        if (write == e.write)
            continue;
        e.loaded = false;
        if (write == 0)
            e.exists = false;
    }
}

bool AnimationOverrideRegistry::save(const AnimationClipOverride& data,
                                     std::string* error)
{
    if (data.avatar.empty() || data.clip.empty()) {
        if (error) *error = "avatar and clip are required";
        return false;
    }
    const std::string path = pathFor(data.avatar, data.clip);
    std::error_code ec;
    std::filesystem::create_directories(
        std::filesystem::path(path).parent_path(), ec);

    json root;
    root["version"] = 1;
    root["avatar"] = data.avatar;
    root["clip"] = data.clip;
    root["base_clip_sha256"] = data.baseClipSha256;
    root["tick_rate"] = data.tickRate;
    if (data.standalone) {
        root["standalone"] = true;
        root["duration_ticks"] = std::clamp(data.durationTicks, 1, 600);
        root["loop"] = data.loop;
    }
    json tracks = json::object();
    for (const auto& [part, track] : data.tracks) {
        if (track.empty())
            continue;
        json partJson;
        if (!track.rotation.empty())
            partJson["rotation"] =
                writeTrackChannel(track.rotation, "quat", true, false);
        if (!track.translation.empty())
            partJson["translation"] =
                writeTrackChannel(track.translation, "offset", false, true);
        if (!track.scale.empty())
            partJson["scale"] =
                writeTrackChannel(track.scale, "value", false, false);
        tracks[part] = std::move(partJson);
    }
    root["tracks"] = std::move(tracks);
    if (!data.markers.empty()) {
        json markers = json::array();
        for (const AnimTimelineMarker& marker : data.markers) {
            markers.push_back({{"name", marker.name}, {"tick", marker.tick}});
        }
        root["markers"] = std::move(markers);
    }

    const std::string tmp = path + ".tmp";
    {
        std::ofstream file(tmp, std::ios::trunc);
        if (!file.is_open()) {
            if (error) *error = "cannot open " + tmp;
            return false;
        }
        file << root.dump(2) << '\n';
        file.flush();
        if (!file.good()) {
            if (error) *error = "write failed " + tmp;
            return false;
        }
    }
    std::filesystem::rename(tmp, path, ec);
    if (ec) {
        std::filesystem::remove(path, ec);
        ec.clear();
        std::filesystem::rename(tmp, path, ec);
        if (ec) {
            if (error) *error = "rename failed " + path + ": " + ec.message();
            return false;
        }
    }

    Entry entry;
    entry.path = path;
    entry.data = data;
    entry.data.avatar = data.avatar;
    entry.data.clip = data.clip;
    entry.write = fileWriteStamp(path);
    entry.exists = entry.write != 0;
    entry.loaded = true;
    mEntries.insert_or_assign(cacheKey(data.avatar, data.clip), std::move(entry));
    mAvatarDirs[data.avatar] = true;
    return true;
}

void AnimationOverrideRegistry::invalidate(const std::string& avatar,
                                           const std::string& clip)
{
    const auto it = mEntries.find(cacheKey(avatar, clip));
    if (it != mEntries.end())
        it->second.loaded = false;
}

void AnimationOverrideRegistry::invalidateAll()
{
    for (auto& entry : mEntries)
        entry.second.loaded = false;
}
