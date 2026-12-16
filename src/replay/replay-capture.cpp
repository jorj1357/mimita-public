// 2026-12-15
/* purpose
* Presentation-complete replay capture extension (schema v2) implementation:
* manifest/category coverage, stable-ID entity/HUD/actor-ext/lifecycle capture,
* incremental append-only streaming writer with footer index and SHA-256,
* legacy JSON enrichment/hash validation, bounded checkpoint emission, and
* incremental bounded-memory verification/inspection.
* Does NOT own replay ring buffers, rendering, networking or editor projects.
*/
#include "replay/replay-capture.h"

#include "replay/replay.h"
#include "replay/replay-io.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

#include <nlohmann/json.hpp>

#include "debug/structured-log.h"
#include "input/input-frame.h"
#include "worldproject/world-project-sha256.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>

using json = nlohmann::json;
using MimitaWorldProject::Sha256Stream;
using MimitaWorldProject::sha256Hex;

namespace ReplayCapture {
namespace {

constexpr uint32_t kRingCapacity = 3600;
constexpr size_t kMaxIndexEntries = 2048;
constexpr size_t kMaxTrackedIdsPerCategory = 8192;
constexpr size_t kMaxCheckpoints = 32;
constexpr double kPositionTolerance = 1e-4;
constexpr double kRotationTolerance = 1e-4;
constexpr double kFovTolerance = 1e-3;

struct UnsupportedCapability {
    const char* category;
    const char* reason;
    const char* reconstructionPlan;
};

const UnsupportedCapability kUnsupported[] = {
    {"skeletal_full_rig",
     "Replay capture records the existing 6-part body rig, not a full skinned skeleton or GLB clip.",
     "Extend ReplayBodyPartPose to the skeleton node table in a later schema version while keeping the recorded entity ID contract."},
    {"ragdoll_joint_physics",
     "Replay capture records corpse actor poses and death events, not full ragdoll joint/constraint state.",
     "Capture ragdoll constraint/joint state from the ragdoll owner alongside the existing corpse pose."},
    {"captions",
     "No caption/layout snapshot owner exists; chat bubbles and messages are captured as effect events and HUD elements.",
     "Add a semantic HUD/caption snapshot element channel from the GUI layout owner; keep existing element IDs stable."},
    {"voice_chat",
     "Microphone/voice-chat continuous audio is not enabled or captured in the current audio owner.",
     "When capture configuration enables voice, add the voice track/bus events with source ticks alongside game audio events."},
};

struct CoverageAcc {
    std::map<std::string, uint64_t> counts;
    std::map<std::string, std::set<std::string>> ids;
    uint64_t ticks = 0;
    int firstTick = -1;
    int lastTick = -1;
    uint64_t gaps = 0;

    void add(const std::string& category, const std::string& id = std::string(), uint64_t n = 1) {
        if (n == 0) return;
        counts[category] += n;
        if (!id.empty() && ids[category].size() < kMaxTrackedIdsPerCategory)
            ids[category].insert(id);
    }
    void consumeTick(const json& t) {
        if (!t.is_object()) return;
        const int tick = t.value("tick", 0);
        if (firstTick < 0) firstTick = tick;
        if (lastTick >= 0 && tick != lastTick + 1) gaps += (uint64_t)std::max(0, tick - lastTick - 1);
        lastTick = tick;
        ticks++;
        add("tick_order", std::to_string(tick));
        if (t.contains("camera") && t["camera"].is_object()) add("cameras", std::to_string(tick));
        if (t.contains("actors") && t["actors"].is_array()) {
            for (const auto& a : t["actors"]) {
                if (!a.is_object()) continue;
                const std::string id = a.value("id", "");
                add("actors", id);
                const std::string weapon = a.value("weaponName", "");
                if (!weapon.empty() && weapon != "none") add("weapons", id);
                if (a.contains("bodyParts") && a["bodyParts"].is_object() && !a["bodyParts"].empty())
                    add("skeletal_poses", id);
                const std::string type = a.value("type", "");
                if (type == "corpse") add("ragdolls", id);
            }
        }
        if (t.contains("effects") && t["effects"].is_array()) {
            for (const auto& e : t["effects"]) {
                if (!e.is_object()) continue;
                const std::string type = e.value("type", "");
                const std::string eid = std::to_string(e.value("eventId", (uint64_t)0));
                if (type == "projectile_spawn" || type == "persistent_spawn" || type == "rocket" ||
                    type == "grenade" || type == "projectile")
                    add("projectiles", eid);
                if (type == "tracer" || type == "gunshot") add("hitscan_tracers", eid);
                if (type == "damage_number") add("damage_numbers", eid);
                if (type == "blood_splatter" || type == "bullet_hole" || type == "world_crack" ||
                    type == "explosion_mark" || type == "decal" || type == "world_hit_crack")
                    add("decals", eid);
                if (type == "death") add("ragdolls", eid);
                if (type.find("particle") != std::string::npos ||
                    type == "blood_spurt_emitter" || type == "debris" ||
                    type == "debris_block" || type == "debris_batch" || type == "impact_tick" ||
                    type == "muzzle_flash" || type == "hit_burst" || type == "dash" ||
                    type == "down_dash" || type == "footstep" || type == "freeze" ||
                    type == "freeze_trail" || type == "body_spark" || type == "contact_sphere" ||
                    type == "melee_contact_sphere" || type == "damage_impact_sphere" ||
                    type == "impact_world" || type == "impact_entity" || type == "explosion")
                    add("particles", eid);
            }
        }
        if (t.contains("entities") && t["entities"].is_array()) {
            for (const auto& ent : t["entities"]) {
                if (!ent.is_object()) continue;
                const std::string id = ent.value("entityId", "");
                const std::string kind = ent.value("kind", "");
                if (kind == "projectile") add("projectiles", id);
                if (kind == "vehicle") add("vehicles", id);
                if (kind == "ball") add("ball", id);
                if (kind == "dynamic_light" || kind == "light") add("dynamic_lights", id);
                if (kind == "world_object" || kind == "prop" || kind == "persistent") add("world_objects", id);
            }
        }
        if (t.contains("hud") && t["hud"].is_array()) {
            for (const auto& h : t["hud"]) {
                if (!h.is_object()) continue;
                if (h.value("removed", false)) continue;
                const std::string id = h.value("elementId", "");
                if (!id.empty()) add("hud", id);
            }
        }
        if (t.contains("actorExt") && t["actorExt"].is_array()) {
            for (const auto& ax : t["actorExt"]) {
                if (!ax.is_object()) continue;
                const std::string id = std::to_string(ax.value("actorId", 0u));
                const std::string anim = ax.value("animationName", "");
                const std::string action = ax.value("actionId", "");
                if (!anim.empty() || !action.empty()) add("animations", id);
                if (ax.value("rngState", 0u) != 0u) add("rng_seeds", "rng:" + id);
            }
        }
        if (t.contains("sounds") && t["sounds"].is_array()) {
            for (const auto& s : t["sounds"]) {
                if (!s.is_object()) continue;
                add("audio_events", s.value("soundPath", ""));
            }
        }
        if (t.contains("lifecycle") && t["lifecycle"].is_array()) {
            for (const auto& l : t["lifecycle"]) {
                if (!l.is_object()) continue;
                add("creation_destruction", l.value("entityId", "") + ":" + l.value("event", ""));
            }
        }
    }
    void consumeMeta(const json& meta) {
        if (!meta.is_object()) return;
        if (meta.contains("map_name") || meta.contains("map_path")) {
            const std::string map = meta.value("map_name", meta.value("map_path", ""));
            add("map_identity", map);
        }
        if (meta.contains("assets") && meta["assets"].is_array()) {
            for (const auto& a : meta["assets"]) {
                if (!a.is_object()) continue;
                const std::string id = a.value("id", "");
                add("assets", id);
                if (a.contains("materials") && a["materials"].is_array()) {
                    for (const auto& m : a["materials"])
                        if (m.is_object()) add("materials", m.value("name", ""));
                }
            }
        }
        if (meta.contains("world") && meta["world"].is_object()) {
            const auto& w = meta["world"];
            if (w.contains("materials") && w["materials"].is_array()) {
                for (const auto& m : w["materials"])
                    if (m.is_object()) add("materials", m.value("name", ""));
            }
        }
        if (meta.contains("random_seed")) add("rng_seeds", "header");
    }
};

struct RecorderState {
    std::mutex mutex;
    bool active = false;
    bool completed = false;
    std::string recordId;
    std::string sourceKind = "gameplay";
    uint32_t tickRate = 60;
    uint32_t startTick = 0;
    std::string startAtUtc;
    std::string stopAtUtc;
    float randomSeed = 0.0f;
    std::string mapName;
    std::string mapPath;
    std::string mapIdentity;
    std::string configHash;
    std::string buildId;
    json assets = json::array();
    json world = json::object();
    json lighting = json::object();

    bool streamEnabled = true;
    bool streamOpened = false;
    bool streamFailed = false;
    std::string streamError;
    std::string streamPath;
    std::ofstream stream;
    std::ofstream checkpointSidecar;
    Sha256Stream streamHash;
    uint64_t bytesBeforeFooter = 0;
    uint64_t lastFlushBytes = 0;
    Sha256Stream sha;
    uint64_t flushCount = 0;
    double writeMsTotal = 0.0;
    double writeMsMax = 0.0;
    uint64_t eventsWritten = 0;

    struct IndexEntry { uint32_t tick = 0; uint64_t offset = 0; };
    std::vector<IndexEntry> index;
    uint32_t indexStride = 60;

    uint32_t currentTick = 0;
    uint32_t lastCommittedTick = 0;
    bool hasCommittedTick = false;
    json pendingInput = nullptr;
    bool hasInput = false;

    std::unordered_map<std::string, EntityState> tickEntities;
    std::unordered_set<std::string> seenEntities;
    std::unordered_map<std::string, HudElementState> tickHud;
    std::unordered_map<uint32_t, ActorExtState> tickActorExt;
    std::vector<LifecycleEvent> pendingLifecycle;
    std::vector<ReplaySoundEvent> pendingSounds;
    std::vector<ReplayKillfeedEvent> pendingKillfeeds;

    std::map<std::string, json> liveActorJson;
    std::map<std::string, bool> liveActorDead;
    std::map<std::string, json> liveEntityJson;
    std::map<std::string, json> liveHudJson;
    std::map<uint32_t, json> liveActorExtJson;
    std::map<uint32_t, json> extByTick;
    std::deque<int> audioTicksTail;
    uint64_t totalAudioEvents = 0;
    uint64_t totalEffectEvents = 0;
    uint64_t ticksWritten = 0;
    uint64_t bytesWritten = 0;
    uint64_t rssStartBytes = 0;
    uint64_t rssPeakBytes = 0;
    uint32_t checkpointsEmitted = 0;

    CoverageAcc coverage;
    SessionSummary summary;

    void resetSession() {
        if (stream.is_open()) stream.close();
        if (checkpointSidecar.is_open()) checkpointSidecar.close();
        active = false;
        completed = false;
        recordId.clear();
        sourceKind = "gameplay";
        tickRate = 60;
        startTick = 0;
        startAtUtc.clear();
        stopAtUtc.clear();
        randomSeed = 0.0f;
        mapName.clear();
        mapPath.clear();
        mapIdentity.clear();
        configHash.clear();
        buildId.clear();
        assets = json::array();
        world = json::object();
        lighting = json::object();
        streamEnabled = true;
        streamOpened = false;
        streamFailed = false;
        streamError.clear();
        streamPath.clear();
        stream = std::ofstream();
        streamHash = Sha256Stream();
        bytesBeforeFooter = 0;
        lastFlushBytes = 0;
        sha = Sha256Stream();
        flushCount = 0;
        writeMsTotal = 0.0;
        writeMsMax = 0.0;
        eventsWritten = 0;
        index.clear();
        indexStride = 60;
        currentTick = 0;
        lastCommittedTick = 0;
        hasCommittedTick = false;
        pendingInput = nullptr;
        hasInput = false;
        tickEntities.clear();
        seenEntities.clear();
        tickHud.clear();
        tickActorExt.clear();
        pendingLifecycle.clear();
        pendingSounds.clear();
        pendingKillfeeds.clear();
        liveActorJson.clear();
        liveActorDead.clear();
        liveEntityJson.clear();
        liveHudJson.clear();
        liveActorExtJson.clear();
        extByTick.clear();
        audioTicksTail.clear();
        totalAudioEvents = 0;
        totalEffectEvents = 0;
        ticksWritten = 0;
        bytesWritten = 0;
        rssStartBytes = 0;
        rssPeakBytes = 0;
        checkpointsEmitted = 0;
        coverage = CoverageAcc{};
        summary = SessionSummary{};
    }
};


std::mutex gStateMutex;
std::unordered_map<const ReplayRecorder*, std::shared_ptr<RecorderState>> gStates;
struct NextSessionConfig {
    bool configured = false;
    std::string sourceKind = "gameplay";
    std::string path;
    bool streamingEnabled = true;
};
NextSessionConfig gNextConfig;
RecorderState* gActiveCapture = nullptr;
std::atomic<uint64_t> gRecordCounter{1};
std::mutex gPlayerLoadMutex;
std::unordered_map<const ReplayPlayer*, std::pair<std::string, std::string>> gPlayerLoads;
std::mutex gExportMutex;
struct ExportJobState {
    std::string jobId;
    std::string sourcePath;
    std::string sourceHash;
    std::string outputPath;
    std::chrono::steady_clock::time_point lastProgress;
    uint32_t lastProgressTick = 0;
};
ExportJobState gExportState;

std::string jsonString(const json& v, const char* key, const std::string& fallback = "") {
    if (!v.is_object() || !v.contains(key)) return fallback;
    const auto& x = v[key];
    if (x.is_string()) return x.get<std::string>();
    if (x.is_null()) return fallback;
    return x.dump();
}

std::string utcNowIso() {
    const std::time_t now = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    gmtime_s(&tm, &now);
#else
    gmtime_r(&now, &tm);
#endif
    char buf[32]{};
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tm);
    return buf;
}

std::string utcCompact() {
    const std::time_t now = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    gmtime_s(&tm, &now);
#else
    gmtime_r(&now, &tm);
#endif
    char buf[32]{};
    std::strftime(buf, sizeof(buf), "%Y%m%d_%H%M%S", &tm);
    return buf;
}

uint64_t rssBytes() {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS info{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &info, sizeof(info)))
        return (uint64_t)info.WorkingSetSize;
#endif
    return 0;
}

std::string fileIdentity(const std::string& path, bool hashContents) {
    if (path.empty()) return std::string();
    std::error_code ec;
    if (!std::filesystem::exists(path, ec) || ec) return "missing";
    const auto size = std::filesystem::file_size(path, ec);
    if (ec) return "missing";
    if (hashContents && size <= 32u * 1024u * 1024u) {
        std::ifstream in(path, std::ios::binary);
        if (in.is_open()) {
            std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            return "sha256:" + sha256Hex(bytes);
        }
    }
    const auto mt = std::filesystem::last_write_time(path, ec);
    return "size:" + std::to_string(size) + ":mtime:" + std::to_string(mt.time_since_epoch().count());
}

std::string computeConfigHash() {
    std::vector<std::string> paths = {
        "config/replay/replay-export.json",
        "config/audio/replay-hitmarkers.json",
    };
    std::error_code ec;
    const std::filesystem::path weaponsRoot("config/weapons");
    if (std::filesystem::exists(weaponsRoot, ec) && !ec) {
        for (const auto& entry : std::filesystem::directory_iterator(weaponsRoot, ec)) {
            if (ec) { ec.clear(); continue; }
            if (!entry.is_directory(ec) || ec) { ec.clear(); continue; }
            const std::filesystem::path cfg = entry.path() / "config.json";
            if (std::filesystem::exists(cfg, ec) && !ec)
                paths.push_back(cfg.generic_string());
        }
    }
    std::sort(paths.begin(), paths.end());
    std::string combined;
    for (const std::string& path : paths) {
        combined += path;
        combined += "=";
        combined += fileIdentity(path, true);
        combined += "\n";
    }
    return sha256Hex(combined);
}

std::string computeBuildId() {
    const char* env = std::getenv("MIMITA_BUILD_ID");
    if (env && env[0]) return env;
    std::ifstream in("version.txt");
    std::string version;
    if (in.is_open()) std::getline(in, version);
    return version.empty() ? std::string("unknown") : version;
}

void replayEvent(const std::string& eventName, const std::string& correlationId,
                 const std::string& reason, uint32_t tick, const json& fields) {
    // General/Important is always enabled in the canonical journal (Replay is
    // off by default and the game-DLL log bridge forwards through the host's
    // category filter). Event names remain the canonical replay.* vocabulary.
    StructuredLogger::instance().writeEventChecked(
        StructuredCategory::General, StructuredLevel::Important,
        eventName, correlationId, reason, tick, fields,
        __FILE__, __LINE__, __FUNCTION__);
}

json vec3JsonLocal(const glm::vec3& v) { return {v.x, v.y, v.z}; }
json vec4JsonLocal(const glm::vec4& v) { return {v.x, v.y, v.z, v.w}; }
json quatArray(const glm::quat& q) { return {q.w, q.x, q.y, q.z}; }

json entityJson(const EntityState& e) {
    return {
        {"entityId", e.entityId},
        {"kind", e.kind},
        {"label", e.label},
        {"assetId", e.assetId},
        {"ownerId", e.ownerId},
        {"position", vec3JsonLocal(e.position)},
        {"rotation", quatArray(e.rotation)},
        {"velocity", vec3JsonLocal(e.velocity)},
        {"angularVelocity", vec3JsonLocal(e.angularVelocity)},
        {"scale", vec3JsonLocal(e.scale)},
        {"color", vec4JsonLocal(e.color)},
        {"alpha", e.alpha},
        {"radius", e.radius},
        {"intensity", e.intensity},
        {"lifetime", e.lifetime},
        {"age", e.age},
        {"active", e.active},
        {"state", e.state},
    };
}

json hudJson(const HudElementState& h) {
    return {
        {"elementId", h.elementId},
        {"kind", h.kind},
        {"text", h.text},
        {"visible", h.visible},
        {"value", h.value},
        {"maxValue", h.maxValue},
        {"x", h.x},
        {"y", h.y},
    };
}

json hudRemovedJson(const std::string& elementId) {
    return {{"elementId", elementId}, {"removed", true}};
}

json actorExtJson(const ActorExtState& a) {
    return {
        {"actorId", a.actorId},
        {"animationName", a.animationName},
        {"actionId", a.actionId},
        {"actionDefinitionId", a.actionDefinitionId},
        {"actionStartTick", a.actionStartTick},
        {"actionPhaseTick", a.actionPhaseTick},
        {"rngState", a.rngState},
        {"spawnGeneration", a.spawnGeneration},
        {"transformEpoch", a.transformEpoch},
    };
}

json lifecycleJson(const LifecycleEvent& l) {
    return {
        {"entityId", l.entityId},
        {"kind", l.kind},
        {"event", l.event},
        {"sourceId", l.sourceId},
        {"position", vec3JsonLocal(l.position)},
        {"tick", l.tick},
    };
}

json soundEventJson(const ReplaySoundEvent& sound) {
    json entry = {
        {"tick", sound.tick},
        {"soundPath", sound.soundPath},
        {"world", sound.world},
        {"position", vec3JsonLocal(sound.position)},
        {"volume", sound.volume},
        {"pitch", sound.pitch},
        {"maxDistance", sound.maxDistance},
    };
    if (sound.listenerValid) {
        entry["listenerPosition"] = vec3JsonLocal(sound.listenerPosition);
        entry["listenerForward"] = vec3JsonLocal(sound.listenerForward);
    }
    return entry;
}

json killfeedJson(const ReplayKillfeedEvent& kf) {
    return {
        {"eventId", kf.eventId},
        {"tick", kf.tick},
        {"killerId", kf.killerId},
        {"killerName", kf.killerName},
        {"victimId", kf.victimId},
        {"victimName", kf.victimName},
        {"weaponName", kf.weaponName},
    };
}

json inputFrameJson(const InputFrame& f) {
    return {
        {"moveX", f.moveX},
        {"moveY", f.moveY},
        {"jump", f.jump},
        {"jumpPressed", f.jumpPressed},
        {"dashPressed", f.dashPressed},
        {"groundReturnPressed", f.groundReturnPressed},
        {"freezeHeld", f.freezeHeld},
        {"movementPressed", f.movementPressed},
        {"reloadPressed", f.reloadPressed},
        {"lookYaw", f.lookYaw},
        {"lookPitch", f.lookPitch},
    };
}

std::shared_ptr<RecorderState> stateFor(const ReplayRecorder& recorder, bool create) {
    std::lock_guard<std::mutex> lock(gStateMutex);
    auto it = gStates.find(&recorder);
    if (it != gStates.end()) return it->second;
    if (!create) return nullptr;
    auto state = std::make_shared<RecorderState>();
    gStates[&recorder] = state;
    return state;
}

std::shared_ptr<RecorderState> activeState() {
    ReplayRecorder* rec = gActiveReplayRecorder;
    if (!rec) return nullptr;
    return stateFor(*rec, false);
}

json coverageObject(const CoverageAcc& acc) {
    json out = json::object();
    for (const std::string& category : requiredCategories()) {
        json entry;
        entry["category"] = category;
        const uint64_t count = acc.counts.count(category) ? acc.counts.at(category) : 0;
        entry["count"] = count;
        auto it = acc.ids.find(category);
        entry["distinct_ids"] = it == acc.ids.end() ? 0 : (uint64_t)it->second.size();
        const UnsupportedCapability* unsupported = nullptr;
        for (const auto& u : kUnsupported) {
            if (category == u.category) { unsupported = &u; break; }
        }
        if (category == "captions" || category == "voice_chat") {
            entry["status"] = "unsupported";
            for (const auto& u : kUnsupported) {
                if (category == u.category) {
                    entry["reason"] = u.reason;
                    entry["reconstruction_plan"] = u.reconstructionPlan;
                }
            }
            // Must be stored before continuing; otherwise the unsupported
            // categories are omitted from the footer coverage matrix and
            // verifyStreamDetailed reports category_missing:captions.
            out[category] = std::move(entry);
            continue;
        }
        if (unsupported) {
            entry["status"] = "unsupported";
            entry["reason"] = unsupported->reason;
            entry["reconstruction_plan"] = unsupported->reconstructionPlan;
        } else if (count > 0) {
            entry["status"] = "present";
            entry["reason"] = "captured";
        } else {
            entry["status"] = "absent_supported";
            entry["reason"] = "supported by capture architecture; no occurrence observed in this session";
        }
        out[category] = std::move(entry);
    }
    return out;
}

void addCoverageSummary(const CoverageAcc& acc, json& target) {
    const json cov = coverageObject(acc);
    json present = json::array();
    json absent = json::array();
    json unsupportedNames = json::array();
    json unsupportedDetails = json::array();
    for (auto it = cov.begin(); it != cov.end(); ++it) {
        const std::string status = it.value().value("status", "");
        if (status == "present") present.push_back(it.key());
        else if (status == "absent_supported") absent.push_back(it.key());
        else if (status == "unsupported") {
            unsupportedNames.push_back(it.key());
            unsupportedDetails.push_back({
                {"category", it.key()},
                {"reason", it.value().value("reason", "")},
                {"reconstruction_plan", it.value().value("reconstruction_plan", "")},
            });
        }
    }
    for (const auto& u : kUnsupported) {
        if (std::string(u.category) == "captions" || std::string(u.category) == "voice_chat")
            continue;
        unsupportedDetails.push_back({
            {"category", u.category},
            {"reason", u.reason},
            {"reconstruction_plan", u.reconstructionPlan},
        });
    }
    target["coverage"] = cov;
    target["coverage_counts"] = [&]() {
        json c = json::object();
        for (auto it = cov.begin(); it != cov.end(); ++it)
            c[it.key()] = {
                {"count", it.value().value("count", (uint64_t)0)},
                {"distinct_ids", it.value().value("distinct_ids", (uint64_t)0)},
                {"status", it.value().value("status", "")},
            };
        return c;
    }();
    target["categories_present"] = present;
    target["categories_absent"] = absent;
    target["categories_unsupported"] = unsupportedNames;
    target["categories_unsupported_details"] = unsupportedDetails;
    target["unsupported_details"] = unsupportedDetails;
    target["tick_continuity"] = {
        {"first_tick", acc.firstTick},
        {"last_tick", acc.lastTick},
        {"ticks", acc.ticks},
        {"gaps", acc.gaps},
    };
}

json coverageMetaForExport(const json& root) {
    json meta = json::object();
    meta["assets"] = root.value("assets", json::array());
    meta["world"] = root.value("world", json::object());
    const json header = root.value("header", json::object());
    meta["random_seed"] = header.value("randomSeed", 0.0f);
    const json manifest = root.value("manifest", json::object());
    meta["map_name"] = manifest.value("map_name", header.value("mapName", std::string()));
    meta["map_path"] = manifest.value("map_path", "");
    meta["source_kind"] = manifest.value("source_kind", std::string("gameplay"));
    return meta;
}

json buildHeaderMeta(const json& header);

void openStreamIfNeeded(RecorderState& s) {
    if (!s.streamEnabled || s.streamOpened || s.streamFailed) return;
    std::error_code ec;
    const std::filesystem::path path(s.streamPath);
    if (path.has_parent_path())
        std::filesystem::create_directories(path.parent_path(), ec);
    s.stream.open(path, std::ios::out | std::ios::trunc | std::ios::binary);
    if (!s.stream.is_open()) {
        s.streamFailed = true;
        s.streamError = "cannot_open_stream_file";
        return;
    }
    s.streamOpened = true;
    // Persist bounded checkpoint events alongside the recording so verifying a
    // copied/mutated file later does not depend on the verifier's current run
    // journal. The sidecar is rewritten on each recording session.
    if (s.checkpointSidecar.is_open()) s.checkpointSidecar.close();
    s.checkpointSidecar.open(s.streamPath + ".checkpoints.jsonl",
                             std::ios::out | std::ios::trunc | std::ios::binary);
    s.sha = Sha256Stream();
    s.streamHash = Sha256Stream();
    s.bytesBeforeFooter = 0;
    s.eventsWritten = 0;
    s.flushCount = 0;
    s.writeMsTotal = 0.0;
    s.writeMsMax = 0.0;
    s.mapPath = jsonString(s.world, "mapPath", s.mapPath);
    if (s.mapPath.empty())
        s.mapPath = jsonString(s.world, "mapPath", "");
    if (s.mapPath.empty() && !s.mapName.empty()) {
        const std::string candidate = "assets/maps/" + s.mapName + ".glb";
        std::error_code fec;
        if (std::filesystem::exists(candidate, fec)) s.mapPath = candidate;
    }
    if (s.mapIdentity.empty())
        s.mapIdentity = fileIdentity(s.mapPath, true);
    json header = {
        {"r", "header"},
        {"record", "header"},
        {"format", kStreamFormat},
        {"schema_version", kSchemaVersion},
        {"record_id", s.recordId},
        {"source_kind", s.sourceKind},
        {"tick_rate", s.tickRate},
        {"start_tick", s.startTick},
        {"start_at_utc", s.startAtUtc},
        {"random_seed", s.randomSeed},
        {"map_name", s.mapName},
        {"map_path", s.mapPath},
        {"map_identity", s.mapIdentity},
        {"config_hash", s.configHash},
        {"build_id", s.buildId},
        {"assets", s.assets},
        {"world", s.world},
        {"lighting", s.lighting},
        {"capture_schema", "presentation_v2"},
    };
    s.coverage.consumeMeta(buildHeaderMeta(header));
    const std::string line = header.dump() + "\n";
    s.stream.write(line.data(), (std::streamsize)line.size());
    if (!s.stream) { s.streamFailed = true; s.streamError = "header_write_failed"; return; }
    s.sha.update(line);
    s.streamHash.update(line);
    s.bytesBeforeFooter += line.size();
    s.bytesWritten = s.bytesBeforeFooter;
}

bool writeStreamRecord(RecorderState& s, const json& record) {
    if (!s.streamEnabled || s.streamFailed) return true;
    openStreamIfNeeded(s);
    if (s.streamFailed) return false;
    const std::string line = record.dump() + "\n";
    const auto t0 = std::chrono::steady_clock::now();
    s.stream.write(line.data(), (std::streamsize)line.size());
    const bool ok = (bool)s.stream;
    const double ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - t0).count();
    s.writeMsTotal += ms;
    if (ms > s.writeMsMax) s.writeMsMax = ms;
    if (!ok) {
        s.streamFailed = true;
        s.streamError = "stream_write_failed";
        return false;
    }
    s.sha.update(line);
    s.streamHash.update(line);
    s.bytesBeforeFooter += line.size();
    s.bytesWritten = s.bytesBeforeFooter;
    s.eventsWritten++;
    return true;
}

void maybeFlushStream(RecorderState& s, bool force) {
    if (!s.streamEnabled || !s.streamOpened || !s.stream.is_open()) return;
    if (force || !s.hasCommittedTick || (s.currentTick % 6u) == 0u ||
        s.bytesBeforeFooter - s.lastFlushBytes >= 64u * 1024u) {
        const auto t0 = std::chrono::steady_clock::now();
        s.stream.flush();
        const double ms = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - t0).count();
        s.writeMsTotal += ms;
        if (ms > s.writeMsMax) s.writeMsMax = ms;
        s.lastFlushBytes = s.bytesBeforeFooter;
        s.flushCount++;
        if (!s.stream) {
            s.streamFailed = true;
            s.streamError = "stream_flush_failed";
        }
    }
}

void appendIndex(RecorderState& s, uint32_t tick, uint64_t offset) {
    if (!s.index.empty() && tick < s.index.back().tick + s.indexStride) return;
    s.index.push_back({tick, offset});
    if (s.index.size() >= kMaxIndexEntries) {
        std::vector<RecorderState::IndexEntry> thinned;
        thinned.reserve(s.index.size() / 2 + 1);
        for (size_t i = 0; i < s.index.size(); i += 2) thinned.push_back(s.index[i]);
        s.index.swap(thinned);
        s.indexStride *= 2;
    }
}

void emitCheckpoint(RecorderState& s, const json& tickJson) {
    if (s.checkpointsEmitted >= kMaxCheckpoints) return;
    const uint32_t tick = tickJson.value("tick", 0u);
    const uint32_t rel = tick >= s.startTick ? tick - s.startTick : 0;
    if (!(tick == s.startTick || rel == 60 || (rel > 0 && rel % 600 == 0))) return;
    json actors = json::array();
    int actorSampled = 0;
    for (const auto& kv : s.liveActorJson) {
        if (actorSampled++ >= 4) break;
        const json& a = kv.second;
        actors.push_back({
            {"id", a.value("id", "")},
            {"position", a.value("position", json::array())},
            {"rotation", a.value("rotation", json::array())},
            {"velocity", a.value("velocity", json::array())},
            {"health", a.value("health", 100)},
            {"dead", a.value("dead", false)},
            {"weaponName", a.value("weaponName", "")},
            {"bodyParts", a.value("bodyParts", json::object())},
        });
    }
    json entities = json::array();
    int entSampled = 0;
    for (const auto& kv : s.liveEntityJson) {
        if (entSampled++ >= 6) break;
        entities.push_back({
            {"entityId", kv.second.value("entityId", "")},
            {"kind", kv.second.value("kind", "")},
            {"position", kv.second.value("position", json::array())},
            {"rotation", kv.second.value("rotation", json::array())},
            {"velocity", kv.second.value("velocity", json::array())},
            {"state", kv.second.value("state", json::object())},
        });
    }
    json hud = json::array();
    int hudSampled = 0;
    for (const auto& kv : s.liveHudJson) {
        if (hudSampled++ >= 10) break;
        hud.push_back(kv.second);
    }
    json audioTail = json::array();
    for (int t : s.audioTicksTail) audioTail.push_back(t);
    json fields = {
        {"record_id", s.recordId},
        {"tick", tick},
        {"checkpoint_index", s.checkpointsEmitted},
        {"camera", tickJson.value("camera", json::object())},
        {"actor_count", s.liveActorJson.size()},
        {"actors", actors},
        {"entities", entities},
        {"hud", hud},
        {"audio_event_count", s.totalAudioEvents},
        {"audio_event_ticks_tail", audioTail},
        {"effect_event_count", s.totalEffectEvents},
        {"schema_version", kSchemaVersion},
    };
    replayEvent("replay.record.checkpoint", s.recordId,
                "bounded live expected playback state for reconstruction verification",
                tick, fields);
    if (s.checkpointSidecar.is_open()) {
        const std::string sidecarLine =
            json{{"event", "replay.record.checkpoint"}, {"fields", fields}}
                .dump() + "\n";
        s.checkpointSidecar.write(sidecarLine.data(),
                                  (std::streamsize)sidecarLine.size());
        s.checkpointSidecar.flush();
    }
    s.checkpointsEmitted++;
}

json buildCheckpointActorJson(const json& actor, const std::string& id) {
    return actor;
}

void processCommit(RecorderState& s, const ReplaySceneFrame& frame) {
    s.currentTick = (uint32_t)std::max(0, frame.tick);
    openStreamIfNeeded(s);
    if (s.streamEnabled) appendIndex(s, s.currentTick, s.bytesBeforeFooter);

    json tickLine = json::object();
    tickLine["r"] = "tick";
    tickLine["tick"] = frame.tick;
    tickLine["time"] = frame.time;
    tickLine["camera"] = {
        {"position", vec3JsonLocal(frame.camera.position)},
        {"rotation", vec3JsonLocal(frame.camera.rotation)},
        {"fov", frame.camera.fov},
    };

    json lifecycle = json::array();
    for (const auto& l : s.pendingLifecycle) lifecycle.push_back(lifecycleJson(l));
    s.pendingLifecycle.clear();

    // Entities/HUD are JSON objects parsed from state; avoid nlohmann
    // std::vector<json> implicit assignment ambiguity by always building arrays.
    json actors = json::array();
    for (const ReplayActorState& actor : frame.actors) {
        json actorJ = actorJson(actor);
        const std::string id = actor.id;
        auto prevIt = s.liveActorJson.find(id);
        if (prevIt == s.liveActorJson.end()) {
            lifecycle.push_back(lifecycleJson(LifecycleEvent{id, "actor", "spawn", "", actor.position, frame.tick}));
            s.liveActorDead[id] = actor.dead;
            s.liveActorJson[id] = actorJ;
            actors.push_back(std::move(actorJ));
        } else {
            const bool wasDead = s.liveActorDead[id];
            if (actor.dead && !wasDead) {
                lifecycle.push_back(lifecycleJson(LifecycleEvent{id, "actor", "death", "", actor.position, frame.tick}));
            }
            s.liveActorDead[id] = actor.dead;
            // Lossless delta: emit only fields that changed since the last
            // committed state. Static identity strings and unchanged pose
            // tables are not repeated for every moving actor/tick.
            json delta = json::object();
            delta["id"] = id;
            delta["delta"] = true;
            bool changed = false;
            for (auto it = actorJ.begin(); it != actorJ.end(); ++it) {
                if (it.key() == "id") continue;
                auto prev = prevIt->second.find(it.key());
                if (prev == prevIt->second.end() || *prev != it.value()) {
                    delta[it.key()] = it.value();
                    changed = true;
                }
            }
            s.liveActorJson[id] = actorJ;
            if (changed) actors.push_back(std::move(delta));
        }
    }
    tickLine["actors"] = std::move(actors);

    json effects = json::array();
    for (const ReplayEffectEvent& effect : frame.effects) {
        effects.push_back(effectJson(effect));
        s.totalEffectEvents++;
        if (effect.type == "death" || effect.type == "respawn" || effect.type == "spawn") {
            const std::string target = !effect.targetActorId.empty() ? effect.targetActorId : effect.sourceActorId;
            lifecycle.push_back(lifecycleJson(LifecycleEvent{target, "actor", effect.type,
                effect.sourceActorId, effect.position, frame.tick}));
        }
    }
    tickLine["effects"] = std::move(effects);

    json entities = json::array();
    {
        std::map<std::string, json> current;
        for (const auto& kv : s.tickEntities) current[kv.first] = entityJson(kv.second);
        for (const auto& kv : current) {
            auto old = s.liveEntityJson.find(kv.first);
            if (old == s.liveEntityJson.end()) {
                const EntityState& e = s.tickEntities[kv.first];
                lifecycle.push_back(lifecycleJson(LifecycleEvent{kv.first, e.kind, "spawn",
                    e.ownerId, e.position, frame.tick}));
                entities.push_back(kv.second);
            } else if (old->second != kv.second) {
                entities.push_back(kv.second);
            }
        }
        for (auto it = s.liveEntityJson.begin(); it != s.liveEntityJson.end();) {
            if (!current.count(it->first)) {
                const auto& prev = it->second;
                glm::vec3 p = {0, 0, 0};
                if (prev.contains("position") && prev["position"].is_array() && prev["position"].size() >= 3)
                    p = {prev["position"][0].get<float>(), prev["position"][1].get<float>(), prev["position"][2].get<float>()};
                lifecycle.push_back(lifecycleJson(LifecycleEvent{it->first,
                    prev.value("kind", ""), "despawn", prev.value("ownerId", ""), p, frame.tick}));
                it = s.liveEntityJson.erase(it);
            } else {
                ++it;
            }
        }
        for (auto& kv : current)
            s.liveEntityJson[kv.first] = std::move(kv.second);
        s.tickEntities.clear();
        s.seenEntities.clear();
    }
    tickLine["entities"] = std::move(entities);

    json hud = json::array();
    {
        std::map<std::string, json> current;
        for (const auto& kv : s.tickHud) current[kv.first] = hudJson(kv.second);
        for (const auto& kv : current) {
            auto old = s.liveHudJson.find(kv.first);
            if (old == s.liveHudJson.end() || old->second != kv.second)
                hud.push_back(kv.second);
        }
        for (auto it = s.liveHudJson.begin(); it != s.liveHudJson.end();) {
            if (!current.count(it->first)) {
                hud.push_back(hudRemovedJson(it->first));
                it = s.liveHudJson.erase(it);
            } else {
                ++it;
            }
        }
        for (auto& kv : current) s.liveHudJson[kv.first] = std::move(kv.second);
        s.tickHud.clear();
    }
    tickLine["hud"] = std::move(hud);

    json actorExt = json::array();
    {
        for (const auto& kv : s.tickActorExt) {
            json j = actorExtJson(kv.second);
            auto old = s.liveActorExtJson.find(kv.first);
            if (old == s.liveActorExtJson.end() || old->second != j)
                actorExt.push_back(j);
            s.liveActorExtJson[kv.first] = j;
        }
        s.tickActorExt.clear();
    }
    tickLine["actorExt"] = std::move(actorExt);

    json sounds = json::array();
    for (const ReplaySoundEvent& sound : s.pendingSounds) {
        sounds.push_back(soundEventJson(sound));
        s.totalAudioEvents++;
        if ((int)s.audioTicksTail.size() >= 16) s.audioTicksTail.pop_front();
        s.audioTicksTail.push_back(sound.tick);
    }
    s.pendingSounds.clear();
    tickLine["sounds"] = std::move(sounds);

    json killfeeds = json::array();
    for (const ReplayKillfeedEvent& kf : s.pendingKillfeeds) killfeeds.push_back(killfeedJson(kf));
    s.pendingKillfeeds.clear();
    tickLine["killfeeds"] = std::move(killfeeds);
    tickLine["lifecycle"] = std::move(lifecycle);

    if (s.hasInput) tickLine["input"] = s.pendingInput;
    else tickLine["input"] = nullptr;
    s.hasInput = false;
    s.pendingInput = nullptr;

    // Keep a bounded ring of tick extension data for legacy JSON export.
    json ext = json::object();
    ext["entities"] = tickLine["entities"];
    ext["hud"] = tickLine["hud"];
    ext["actorExt"] = tickLine["actorExt"];
    ext["lifecycle"] = tickLine["lifecycle"];
    s.extByTick[s.currentTick] = ext;
    while (s.extByTick.size() > kRingCapacity) s.extByTick.erase(s.extByTick.begin());

    s.coverage.consumeTick(tickLine);
    writeStreamRecord(s, tickLine);

    s.ticksWritten++;
    s.lastCommittedTick = s.currentTick;
    s.hasCommittedTick = true;
    emitCheckpoint(s, tickLine);
    maybeFlushStream(s, false);
    if (s.rssPeakBytes == 0) s.rssPeakBytes = rssBytes();
    else {
        const uint64_t nowRss = rssBytes();
        if (nowRss > s.rssPeakBytes) s.rssPeakBytes = nowRss;
    }
}

json buildHeaderMeta(const json& header) {
    json meta = json::object();
    meta["assets"] = header.value("assets", json::array());
    meta["world"] = header.value("world", json::object());
    meta["map_name"] = header.value("map_name", std::string());
    meta["map_path"] = header.value("map_path", std::string());
    meta["random_seed"] = header.value("random_seed", 0.0f);
    return meta;
}

void updateSummary(RecorderState& s, bool failed, const std::string& error) {
    s.summary.valid = true;
    s.summary.recordId = s.recordId;
    s.summary.sourceKind = s.sourceKind;
    s.summary.path = s.streamPath;
    s.summary.sourceHash = failed ? std::string() : s.summary.sourceHash;
    s.summary.totalTicks = s.ticksWritten;
    s.summary.bytes = s.bytesWritten;
    s.summary.error = error.empty() ? s.streamError : error;
}

struct StreamFooterInfo {
    bool valid = false;
    std::string reason;
    json footer = json::object();
    uint64_t footerOffset = 0;
    uint64_t fileSize = 0;
};

bool readLastLine(const std::string& path, std::string& outLine, uint64_t& outOffset,
                  uint64_t& outSize, std::string* reason) {
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) { if (reason) *reason = "source_missing"; return false; }
    in.seekg(0, std::ios::end);
    const std::streamoff endPos = in.tellg();
    if (endPos <= 0) { if (reason) *reason = "source_empty"; return false; }
    outSize = (uint64_t)endPos;
    std::streamoff pos = endPos;
    while (pos > 0) {
        char c = 0;
        in.seekg(pos - 1);
        in.read(&c, 1);
        if (c == '\n' || c == '\r') --pos;
        else break;
    }
    const std::streamoff lineEnd = pos;
    if (lineEnd <= 0) { if (reason) *reason = "source_empty"; return false; }
    const std::streamoff chunkSize = 64 * 1024;
    std::streamoff lineStart = 0;
    while (pos > 0) {
        const std::streamoff start = std::max<std::streamoff>(0, pos - chunkSize);
        const size_t len = (size_t)(pos - start);
        std::string chunk(len, '\0');
        in.seekg(start);
        in.read(&chunk[0], (std::streamsize)len);
        const size_t found = chunk.find_last_of('\n');
        if (found != std::string::npos) {
            lineStart = start + (std::streamoff)found + 1;
            break;
        }
        pos = start;
    }
    if (lineEnd <= lineStart) { if (reason) *reason = "source_empty"; return false; }
    outLine.assign((size_t)(lineEnd - lineStart), '\0');
    in.seekg(lineStart);
    in.read(&outLine[0], (std::streamsize)outLine.size());
    if (!outLine.empty() && outLine.back() == '\r') outLine.pop_back();
    outOffset = (uint64_t)lineStart;
    return !outLine.empty();
}

bool readFirstLine(const std::string& path, std::string& outLine, std::string* reason) {
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) {
        if (reason) *reason = "source_missing";
        return false;
    }
    if (!std::getline(in, outLine)) {
        if (reason) *reason = "source_empty";
        return false;
    }
    if (!outLine.empty() && outLine.back() == '\r') outLine.pop_back();
    return true;
}

bool parseFooter(const std::string& path, StreamFooterInfo& info, std::string* reason) {
    std::string line;
    if (!readLastLine(path, line, info.footerOffset, info.fileSize, reason))
        return false;
    try {
        info.footer = json::parse(line);
    } catch (...) {
        if (reason) *reason = "source_corrupt_footer";
        return false;
    }
    const std::string r = info.footer.value("r", info.footer.value("record", ""));
    if (r != "footer") {
        if (reason) *reason = "source_missing_footer";
        return false;
    }
    info.valid = true;
    return true;
}

std::string canonicalJsonHash(const json& root) {
    json copy = root;
    if (copy.contains("manifest") && copy["manifest"].is_object())
        copy["manifest"].erase("source_hash");
    return sha256Hex(copy.dump());
}

bool verifyStreamHashAndHeader(const std::string& path, std::string* reason,
                               std::string* hashOut, json* footerOut,
                               json* headerOut = nullptr) {
    StreamFooterInfo finfo;
    std::string localReason;
    if (!parseFooter(path, finfo, &localReason)) {
        if (reason) *reason = localReason;
        return false;
    }
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) {
        if (reason) *reason = "source_missing";
        return false;
    }
    Sha256Stream hash;
    uint64_t offset = 0;
    std::string line;
    bool first = true;
    while (offset < finfo.footerOffset && std::getline(in, line)) {
        std::string raw = line;
        raw.push_back('\n');
        const uint64_t expectedLen = (uint64_t)raw.size();
        if (offset + expectedLen > finfo.footerOffset) {
            if (reason) *reason = "source_footer_offset_mismatch";
            return false;
        }
        hash.update(raw);
        offset += expectedLen;
        if (first) {
            first = false;
            if (headerOut) {
                try { *headerOut = json::parse(line); } catch (...) {
                    if (reason) *reason = "source_corrupt_header";
                    return false;
                }
            }
        }
    }
    if (offset != finfo.footerOffset) {
        if (reason) *reason = "source_corrupt_prefix";
        return false;
    }
    const std::string expected = finfo.footer.value("source_hash", "");
    const std::string actual = hash.finalHex();
    if (hashOut) *hashOut = actual;
    if (footerOut) *footerOut = finfo.footer;
    if (expected.empty() || expected != actual) {
        if (reason) *reason = "source_hash_mismatch";
        return false;
    }
    return true;
}

bool verifyAssetCompatibility(const std::string& mapPath, const std::string& mapIdentity,
                              const std::string& configHash) {
    if (!mapIdentity.empty()) {
        if (mapIdentity == "missing") return false;
        if (!mapPath.empty()) {
            const std::string actual = fileIdentity(mapPath, true);
            if (actual != mapIdentity) return false;
        }
    }
    if (!configHash.empty()) {
        const std::string actualConfig = computeConfigHash();
        if (actualConfig != configHash) return false;
    }
    return true;
}

bool validateJsonSource(const json& root, std::string* reason, std::string* sourceHash,
                        bool checkCompatibility) {
    if (!root.contains("manifest") || !root["manifest"].is_object()) {
        // Legacy v1 replay: load for backward compatibility without schema v2 manifest.
        if (sourceHash) sourceHash->clear();
        return true;
    }
    const json& manifest = root["manifest"];
    const int schema = manifest.value("schema_version", 0);
    if (schema > kSchemaVersion) {
        if (reason) *reason = "schema_version_incompatible";
        return false;
    }
    if (schema < 2) {
        if (sourceHash) sourceHash->clear();
        return true;
    }
    const std::string recorded = manifest.value("source_hash", "");
    if (recorded.empty()) {
        if (reason) *reason = "source_hash_missing";
        return false;
    }
    const std::string actual = canonicalJsonHash(root);
    if (sourceHash) *sourceHash = actual;
    if (actual != recorded) {
        if (reason) *reason = "source_hash_mismatch";
        return false;
    }
    if (checkCompatibility) {
        const std::string mapPath = manifest.value("map_path", "");
        const std::string mapIdentity = manifest.value("map_identity", "");
        const std::string configHash = manifest.value("config_hash", "");
        if (!mapIdentity.empty()) {
            if (mapIdentity == "missing") { if (reason) *reason = "asset_missing"; return false; }
            if (!mapPath.empty()) {
                const std::string actualMap = fileIdentity(mapPath, true);
                if (actualMap != mapIdentity) {
                    if (reason) *reason = actualMap == "missing" ? "asset_missing" : "asset_hash_mismatch";
                    return false;
                }
            }
        }
        if (!configHash.empty() && computeConfigHash() != configHash) {
            if (reason) *reason = "config_hash_mismatch";
            return false;
        }
    }
    return true;
}

// ── Verification reconstruction state ──
struct ReconState {
    std::map<std::string, json> actors;
    std::map<std::string, json> entities;
    std::map<std::string, json> hud;
    std::map<uint32_t, json> actorExt;
    json camera = json::object();
    int lastTick = -1;
    bool hasTick = false;
    uint64_t tickCount = 0;
    uint64_t gaps = 0;
    int firstTick = -1;
    uint64_t audioCount = 0;
    std::deque<int> audioTail;
    uint64_t effectCount = 0;
    std::string lastCameraJson;

    void consumeTick(const json& t) {
        const int tick = t.value("tick", 0);
        if (firstTick < 0) firstTick = tick;
        if (lastTick >= 0 && tick != lastTick + 1) gaps += (uint64_t)std::max(0, tick - lastTick - 1);
        lastTick = tick;
        tickCount++;
        if (t.contains("camera")) camera = t["camera"];
        if (t.contains("actors") && t["actors"].is_array()) {
            for (const auto& a : t["actors"]) {
                if (!a.is_object()) continue;
                const std::string id = a.value("id", "");
                if (a.value("delta", false)) {
                    json merged = actors.count(id) ? actors[id] : json::object();
                    for (auto it = a.begin(); it != a.end(); ++it) {
                        if (it.key() == "delta") continue;
                        merged[it.key()] = it.value();
                    }
                    actors[id] = std::move(merged);
                } else {
                    actors[id] = a;
                }
            }
        }
        if (t.contains("entities") && t["entities"].is_array()) {
            for (const auto& e : t["entities"]) {
                if (e.is_object()) entities[e.value("entityId", "")] = e;
            }
        }
        if (t.contains("hud") && t["hud"].is_array()) {
            for (const auto& h : t["hud"]) {
                if (!h.is_object()) continue;
                const std::string id = h.value("elementId", "");
                if (h.value("removed", false)) hud.erase(id);
                else hud[id] = h;
            }
        }
        if (t.contains("actorExt") && t["actorExt"].is_array()) {
            for (const auto& x : t["actorExt"]) {
                if (x.is_object()) actorExt[x.value("actorId", 0u)] = x;
            }
        }
        if (t.contains("lifecycle") && t["lifecycle"].is_array()) {
            for (const auto& l : t["lifecycle"]) {
                if (!l.is_object()) continue;
                const std::string ev = l.value("event", "");
                const std::string id = l.value("entityId", "");
                if (ev == "despawn") {
                    entities.erase(id);
                    actors.erase(id);
                }
            }
        }
        if (t.contains("sounds") && t["sounds"].is_array()) {
            for (const auto& s : t["sounds"]) {
                if (!s.is_object()) continue;
                audioCount++;
                const int st = s.value("tick", tick);
                if (audioTail.size() >= 16) audioTail.pop_front();
                audioTail.push_back(st);
            }
        }
        if (t.contains("effects") && t["effects"].is_array())
            effectCount += t["effects"].size();
        lastCameraJson = camera.dump();
    }
};

double asNumber(const json& v, double fallback = 0.0) {
    if (v.is_number()) return v.get<double>();
    if (v.is_boolean()) return v.get<bool>() ? 1.0 : 0.0;
    return fallback;
}

bool approxVec3(const json& a, const json& b, double tol, std::string* detail) {
    if (!a.is_array() || !b.is_array() || a.size() < 3 || b.size() < 3) {
        if (detail) *detail = "missing_array";
        return false;
    }
    for (int i = 0; i < 3; ++i) {
        if (std::fabs(asNumber(a[i]) - asNumber(b[i])) > tol) {
            if (detail) *detail = "component_" + std::to_string(i);
            return false;
        }
    }
    return true;
}

bool quatClose(const json& a, const json& b, double tol, std::string* detail) {
    if (!a.is_array() || !b.is_array() || a.size() < 4 || b.size() < 4) {
        if (detail) *detail = "missing_quat";
        return false;
    }
    double sign = 1.0;
    // wxyz arrays; allow q vs -q
    for (int i = 0; i < 4; ++i)
        if (std::fabs(asNumber(a[i]) - asNumber(b[i])) > tol &&
            std::fabs(asNumber(a[i]) + asNumber(b[i])) > tol) {
            if (detail) *detail = "quat_component_" + std::to_string(i);
            return false;
        }
    (void)sign;
    return true;
}

std::string fmtDouble(double v) {
    std::ostringstream out;
    out << std::setprecision(6) << v;
    return out.str();
}

bool compareCheckpoint(const json& cp, const ReconState& recon, std::string& failReason) {
    const json& f = cp.contains("fields") && cp["fields"].is_object() ? cp["fields"] : cp;
    const int tick = f.value("tick", 0);
    auto fail = [&](const std::string& what) {
        failReason = "checkpoint_mismatch:" + what + "@tick=" + std::to_string(tick);
        return false;
    };
    if (f.contains("camera") && f["camera"].is_object()) {
        const json& cc = f["camera"];
        if (!recon.camera.contains("position") ||
            !approxVec3(cc.value("position", json::array()), recon.camera.value("position", json::array()), kPositionTolerance, nullptr))
            return fail("camera_position");
        if (!approxVec3(cc.value("rotation", json::array()), recon.camera.value("rotation", json::array()), kRotationTolerance, nullptr))
            return fail("camera_rotation");
        if (std::fabs(asNumber(cc.value("fov", 0.0)) - asNumber(recon.camera.value("fov", 0.0))) > kFovTolerance)
            return fail("camera_fov");
    }
    if (f.contains("actors") && f["actors"].is_array()) {
        for (const auto& a : f["actors"]) {
            const std::string id = a.value("id", "");
            auto it = recon.actors.find(id);
            if (it == recon.actors.end()) return fail("actor_missing:" + id);
            if (!approxVec3(a.value("position", json::array()), it->second.value("position", json::array()), kPositionTolerance, nullptr))
                return fail("actor_position:" + id);
            if (!approxVec3(a.value("rotation", json::array()), it->second.value("rotation", json::array()), kRotationTolerance, nullptr))
                return fail("actor_rotation:" + id);
            if (a.contains("bodyParts") && a["bodyParts"].is_object()) {
                const json& bps = a["bodyParts"];
                const json& live = it->second.value("bodyParts", json::object());
                for (auto bp = bps.begin(); bp != bps.end(); ++bp) {
                    if (!live.contains(bp.key())) return fail("bodypart_missing:" + id + ":" + bp.key());
                    if (!approxVec3(bp.value().value("position", json::array()),
                                    live[bp.key()].value("position", json::array()), kPositionTolerance, nullptr))
                        return fail("bodypart_position:" + id + ":" + bp.key());
                    if (bp.value().contains("rotation") && live[bp.key()].contains("rotation")) {
                        if (!quatClose(bp.value()["rotation"], live[bp.key()]["rotation"], kRotationTolerance, nullptr))
                            return fail("bodypart_rotation:" + id + ":" + bp.key());
                    }
                }
            }
        }
    }
    if (f.contains("entities") && f["entities"].is_array()) {
        for (const auto& e : f["entities"]) {
            const std::string id = e.value("entityId", "");
            auto it = recon.entities.find(id);
            if (it == recon.entities.end()) return fail("entity_missing:" + id);
            if (!approxVec3(e.value("position", json::array()), it->second.value("position", json::array()), kPositionTolerance, nullptr))
                return fail("entity_position:" + id);
            if (!quatClose(e.value("rotation", json::array()), it->second.value("rotation", json::array()), kRotationTolerance, nullptr))
                return fail("entity_rotation:" + id);
            if (!approxVec3(e.value("velocity", json::array()), it->second.value("velocity", json::array()), kPositionTolerance, nullptr))
                return fail("entity_velocity:" + id);
            if (e.value("state", json::object()) != it->second.value("state", json::object()))
                return fail("entity_state:" + id);
        }
    }
    if (f.contains("hud") && f["hud"].is_array()) {
        for (const auto& h : f["hud"]) {
            const std::string id = h.value("elementId", "");
            auto it = recon.hud.find(id);
            if (it == recon.hud.end()) return fail("hud_missing:" + id);
            if (h.value("text", "") != it->second.value("text", "")) return fail("hud_text:" + id);
            if (h.value("visible", true) != it->second.value("visible", true)) return fail("hud_visible:" + id);
            if (std::fabs(asNumber(h.value("value", 0.0)) - asNumber(it->second.value("value", 0.0))) > kPositionTolerance)
                return fail("hud_value:" + id);
        }
    }
    if (f.contains("audio_event_count")) {
        const uint64_t expected = f.value("audio_event_count", (uint64_t)0);
        if (expected != recon.audioCount)
            return fail("audio_event_count:" + std::to_string(recon.audioCount) + "!=" + std::to_string(expected));
    }
    if (f.contains("audio_event_ticks_tail") && f["audio_event_ticks_tail"].is_array()) {
        json actual = json::array();
        for (int t : recon.audioTail) actual.push_back(t);
        if (actual.size() >= f["audio_event_ticks_tail"].size()) {
            const size_t offset = actual.size() - f["audio_event_ticks_tail"].size();
            for (size_t i = 0; i < f["audio_event_ticks_tail"].size(); ++i) {
                if (actual[offset + i].get<int>() != f["audio_event_ticks_tail"][i].get<int>())
                    return fail("audio_event_ticks");
            }
        } else if (actual != f["audio_event_ticks_tail"]) {
            return fail("audio_event_ticks");
        }
    }
    if (f.contains("effect_event_count")) {
        const uint64_t expected = f.value("effect_event_count", (uint64_t)0);
        if (expected != recon.effectCount)
            return fail("effect_event_count");
    }
    return true;
}

json checkpointActorSample(const json& actor) { return actor; }

json parseJsonForSource(const std::string& path, std::string* reason) {
    std::ifstream in(path);
    if (!in.is_open()) { if (reason) *reason = "source_missing"; return json(); }
    try {
        json root;
        in >> root;
        return root;
    } catch (...) {
        if (reason) *reason = "source_corrupt_json";
        return json();
    }
}

// Stream reader helper shared by load/verify/inspect.
template <typename HeaderFn, typename TickFn, typename FooterFn>
bool streamRecording(const std::string& path, HeaderFn onHeader, TickFn onTick, FooterFn onFooter,
                     uint64_t* bytesReadOut, std::string* reason, std::string* hashOut) {
    StreamFooterInfo finfo;
    std::string localReason;
    if (!parseFooter(path, finfo, &localReason)) {
        if (reason) *reason = localReason;
        return false;
    }
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) { if (reason) *reason = "source_missing"; return false; }
    Sha256Stream hash;
    uint64_t offset = 0;
    uint64_t bytesRead = 0;
    std::string line;
    bool headerSeen = false;
    while (std::getline(in, line)) {
        std::string raw = line;
        raw.push_back('\n');
        if (offset == finfo.footerOffset) break;
        if (offset + raw.size() > finfo.footerOffset) {
            if (reason) *reason = "source_footer_offset_mismatch";
            return false;
        }
        hash.update(raw);
        bytesRead += raw.size();
        offset += raw.size();
        try {
            if (!headerSeen) {
                json header = json::parse(line);
                if (header.value("r", header.value("record", "")) != "header") {
                    if (reason) *reason = "source_corrupt_header";
                    return false;
                }
                headerSeen = true;
                if (!onHeader(header)) return false;
            } else {
                json rec = json::parse(line);
                const std::string r = rec.value("r", rec.value("record", ""));
                if (r == "tick" || r == "frame") {
                    if (!onTick(rec)) return false;
                }
            }
        } catch (...) {
            if (reason) *reason = "source_corrupt_record";
            return false;
        }
    }
    if (offset != finfo.footerOffset) {
        if (reason) *reason = "source_corrupt_prefix";
        return false;
    }
    const std::string actual = hash.finalHex();
    if (hashOut) *hashOut = actual;
    const std::string expected = finfo.footer.value("source_hash", "");
    if (expected.empty() || expected != actual) {
        if (reason) *reason = "source_hash_mismatch";
        return false;
    }
    if (!onFooter(finfo.footer)) return false;
    if (bytesReadOut) *bytesReadOut = bytesRead;
    return true;
}

void consumeCheckpointJournal(const std::string& journal,
                              const std::string& recordId,
                              std::map<int, json>& out) {
    if (journal.empty()) return;
    std::ifstream in(journal);
    if (!in.is_open()) return;
    std::string line;
    while (std::getline(in, line)) {
        if (line.find("replay.record.checkpoint") == std::string::npos) continue;
        try {
            json ev = json::parse(line);
            if (ev.value("event", "") != "replay.record.checkpoint") continue;
            const json& fields = ev.value("fields", json::object());
            if (!fields.is_object() ||
                fields.value("record_id", "") != recordId) continue;
            const int tick = fields.value("tick", 0);
            out[tick] = ev;
        } catch (...) {}
    }
}

std::map<int, json> loadCheckpoints(const std::string& recordId,
                                    const std::string& sourcePath = "") {
    std::map<int, json> out;
    std::string journal = StructuredLogger::instance().eventsPath();
    // The game-DLL StructuredLogger bridge does not own the host journal path
    // (eventsPath() is empty inside a replaceable generation). The runtime
    // exports the active journal path in MIMITA_EVENTS_FILE.
    if (journal.empty()) {
        if (const char* envPath = std::getenv("MIMITA_EVENTS_FILE")) {
            if (envPath && *envPath) journal = envPath;
        }
    }
    consumeCheckpointJournal(journal, recordId, out);
    if (!out.empty()) return out;
    // Verifying a prepared/mutated replay file in a later run: the current
    // run journal has no checkpoints for that record_id. Read the bounded
    // checkpoint sidecar written alongside the recording (and copied by
    // prepare-mutations for fixture files).
    if (!sourcePath.empty())
        consumeCheckpointJournal(sourcePath + ".checkpoints.jsonl", recordId, out);
    return out;
}

std::string latestRecordingPathInternal() {
    std::error_code ec;
    const std::filesystem::path root = "replays/recordings";
    if (!std::filesystem::exists(root, ec)) return std::string();
    std::pair<std::filesystem::file_time_type, std::string> best;
    bool found = false;
    for (const auto& entry : std::filesystem::directory_iterator(root, ec)) {
        if (ec) { ec.clear(); continue; }
        if (!entry.is_regular_file(ec) || ec) { ec.clear(); continue; }
        const std::string name = entry.path().filename().string();
        const std::string suffix = kStreamRecordExtension;
        if (name.size() < suffix.size() ||
            name.compare(name.size() - suffix.size(), suffix.size(), suffix) != 0)
            continue;
        const auto mt = entry.last_write_time(ec);
        if (ec) { ec.clear(); continue; }
        if (!found || mt > best.first) {
            best = {mt, entry.path().generic_string()};
            found = true;
        }
    }
    return found ? best.second : std::string();
}

bool verifyStreamDetailed(const std::string& path, bool verbose, std::string* failReason,
                          json* summaryOut) {
    StreamFooterInfo finfo;
    std::string localReason;
    if (!parseFooter(path, finfo, &localReason)) {
        if (failReason) *failReason = localReason;
        return false;
    }
    json header = json::object();
    std::string headerLoaded;
    // Stream the whole prefix; hash/content/checkpoints are verified in one pass.
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) { if (failReason) *failReason = "source_missing"; return false; }
    Sha256Stream hash;
    uint64_t offset = 0;
    uint64_t bytesRead = 0;
    std::string line;
    bool headerSeen = false;
    bool footerSeen = false;
    json footer = finfo.footer;
    ReconState recon;
    CoverageAcc acc;
    std::map<int, json> checkpoints;
    uint64_t checkpointsChecked = 0;
    uint64_t ticksVerified = 0;
    int expectedTick = -1;
    bool failed = false;
    std::string fail;
    int failTick = -1;
    auto failAt = [&](const std::string& why, int tick) {
        if (failed) return;
        failed = true;
        fail = why;
        failTick = tick;
    };
    const auto t0 = std::chrono::steady_clock::now();
    while (std::getline(in, line)) {
        std::string raw = line;
        raw.push_back('\n');
        if (offset == finfo.footerOffset) {
            // Parse footer line from `line`.
            try { footer = json::parse(line); footerSeen = true; } catch (...) { failAt("source_corrupt_footer", -1); }
            break;
        }
        if (offset + raw.size() > finfo.footerOffset) { failAt("source_footer_offset_mismatch", -1); break; }
        hash.update(raw);
        bytesRead += raw.size();
        offset += raw.size();
        try {
            json rec = json::parse(line);
            const std::string r = rec.value("r", rec.value("record", ""));
            if (!headerSeen) {
                if (r != "header") { failAt("source_corrupt_header", -1); break; }
                header = rec;
                headerSeen = true;
                if (header.value("schema_version", 0) != kSchemaVersion) {
                    failAt("schema_version_incompatible", -1);
                    break;
                }
                acc.consumeMeta(buildHeaderMeta(header));
                const std::string recordId = header.value("record_id", "");
                checkpoints = loadCheckpoints(recordId, path);
                expectedTick = header.value("start_tick", 0);
            } else if (r == "tick" || r == "frame") {
                const int tick = rec.value("tick", 0);
                if (tick != expectedTick) {
                    failAt("tick_continuity_gap:expected=" + std::to_string(expectedTick) + ",actual=" + std::to_string(tick), tick);
                    break;
                }
                expectedTick = tick + 1;
                recon.consumeTick(rec);
                acc.consumeTick(rec);
                ticksVerified++;
                auto cp = checkpoints.find(tick);
                if (cp != checkpoints.end()) {
                    std::string mismatch;
                    if (!compareCheckpoint(cp->second, recon, mismatch)) {
                        failAt(mismatch, tick);
                        break;
                    }
                    checkpointsChecked++;
                }
            }
        } catch (...) {
            failAt("source_corrupt_record", -1);
            break;
        }
    }
    const double durationMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - t0).count();
    if (!failed) {
        if (!headerSeen) failAt("source_corrupt_header", -1);
        else if (!footerSeen) failAt("source_corrupt_footer", -1);
    }
    if (!failed) {
        const std::string actualHash = hash.finalHex();
        const std::string expectedHash = footer.value("source_hash", "");
        if (expectedHash.empty() || expectedHash != actualHash)
            failAt("source_hash_mismatch", -1);
        else if (offset != finfo.footerOffset || footer.value("bytes_before_footer", (uint64_t)0) != finfo.footerOffset)
            failAt("source_footer_offset_mismatch", -1);
        else if ((uint64_t)footer.value("total_ticks", (uint64_t)0) != ticksVerified)
            failAt("total_ticks_mismatch", -1);
        else if (acc.gaps != 0)
            failAt("tick_continuity_gap", -1);
    }
    if (!failed) {
        // Compare footer coverage counts with reconstructed content counts.
        const json recordedCoverage = footer.value("coverage", json::object());
        const json actualCoverage = coverageObject(acc);
        for (const std::string& cat : requiredCategories()) {
            if (!recordedCoverage.contains(cat)) {
                failAt("category_missing:" + cat, -1);
                break;
            }
            const uint64_t recordedCount = recordedCoverage[cat].value("count", (uint64_t)0);
            const uint64_t actualCount = acc.counts.count(cat) ? acc.counts.at(cat) : 0;
            if (recordedCount != actualCount) {
                failAt("coverage_count_mismatch:" + cat + ":recorded=" + std::to_string(recordedCount) +
                       ",actual=" + std::to_string(actualCount), -1);
                break;
            }
            const std::string reportedStatus = recordedCoverage[cat].value("status", "");
            const std::string actualStatus = actualCoverage[cat].value("status", "");
            if (reportedStatus != actualStatus) {
                failAt("category_status_mismatch:" + cat + ":recorded=" + reportedStatus +
                       ",actual=" + actualStatus, -1);
                break;
            }
        }
        // Map/config compatibility for recorded source.
        if (!failed) {
            const std::string configHash = header.value("config_hash", "");
            if (!configHash.empty() && computeConfigHash() != configHash)
                failAt("config_hash_mismatch", -1);
        }
        if (!failed) {
            const std::string mapIdentity = header.value("map_identity", "");
            if (!mapIdentity.empty() && mapIdentity != "missing") {
                const std::string mapPath = header.value("map_path", "");
                if (!mapPath.empty()) {
                    const std::string actualMap = fileIdentity(mapPath, true);
                    if (actualMap != mapIdentity)
                        failAt(actualMap == "missing" ? "asset_missing" : "asset_hash_mismatch", -1);
                }
            }
        }
    }
    if (failed) {
        if (failReason) *failReason = fail;
        if (summaryOut) {
            (*summaryOut)["failed"] = true;
            (*summaryOut)["reason"] = fail;
            (*summaryOut)["fail_tick"] = failTick;
            (*summaryOut)["ticks_verified"] = ticksVerified;
            (*summaryOut)["checkpoints_checked"] = checkpointsChecked;
            (*summaryOut)["bytes_read"] = bytesRead;
            (*summaryOut)["duration_ms"] = durationMs;
            if (offset == finfo.footerOffset) {
                (*summaryOut)["actual_hash"] = hash.finalHex();
                (*summaryOut)["expected_hash"] = footer.value("source_hash", "");
            }
        }
        return false;
    }
    if (summaryOut) {
        const std::string actualHash = hash.finalHex();
        (*summaryOut)["path"] = path;
        (*summaryOut)["source_hash"] = actualHash;
        (*summaryOut)["record_id"] = header.value("record_id", "");
        (*summaryOut)["source_kind"] = header.value("source_kind", "");
        (*summaryOut)["total_ticks"] = ticksVerified;
        (*summaryOut)["bytes_read"] = bytesRead;
        (*summaryOut)["duration_ms"] = durationMs;
        (*summaryOut)["checkpoints_checked"] = checkpointsChecked;
        (*summaryOut)["peak_reconstructed_state_entries"] =
            recon.actors.size() + recon.entities.size() + recon.hud.size() + recon.actorExt.size();
        json cov = coverageObject(acc);
        (*summaryOut)["coverage"] = cov;
        (*summaryOut)["categories_present"] = [&]() {
            json a = json::array();
            for (auto it = cov.begin(); it != cov.end(); ++it)
                if (it.value().value("status", "") == "present") a.push_back(it.key());
            return a;
        }();
        (*summaryOut)["categories_unsupported"] = [&]() {
            json a = json::array();
            for (auto it = cov.begin(); it != cov.end(); ++it)
                if (it.value().value("status", "") == "unsupported") a.push_back(it.key());
            return a;
        }();
        (*summaryOut)["ticks_verified"] = ticksVerified;
        (*summaryOut)["footer_index_entries"] = footer.contains("index") && footer["index"].is_array() ? footer["index"].size() : 0;
    }
    if (verbose) {
        std::printf("[REPLAY VERIFY] path=%s total_ticks=%llu checkpoints=%llu bytes=%llu ok=1\n",
                    path.c_str(), (unsigned long long)ticksVerified,
                    (unsigned long long)checkpointsChecked, (unsigned long long)bytesRead);
    }
    return true;
}

bool verifyJsonDetailed(const json& root, const std::string& path, bool verbose,
                        std::string* failReason, json* summaryOut) {
    StreamFooterInfo dummy;
    const json manifest = root.value("manifest", json::object());
    const std::string recordId = manifest.value("record_id", "");
    ReconState recon;
    CoverageAcc acc;
    acc.consumeMeta(coverageMetaForExport(root));
    const std::map<int, json> checkpoints = loadCheckpoints(recordId, path);
    uint64_t checkpointsChecked = 0;
    uint64_t ticksVerified = 0;
    bool failed = false;
    std::string fail;
    auto failAt = [&](const std::string& why) { if (!failed) { failed = true; fail = why; } };
    std::map<int, std::vector<json>> soundsByTick;
    if (root.contains("soundEvents") && root["soundEvents"].is_array())
        for (const auto& s : root["soundEvents"])
            if (s.is_object()) soundsByTick[s.value("tick", 0)].push_back(s);
    std::map<int, std::vector<json>> killfeedsByTick;
    if (root.contains("killfeedEvents") && root["killfeedEvents"].is_array())
        for (const auto& k : root["killfeedEvents"])
            if (k.is_object()) killfeedsByTick[k.value("tick", 0)].push_back(k);
    const json sceneFrames = root.value("sceneFrames", json::array());
    int expectedTick = manifest.value("start_tick", 0);
    for (const auto& sf : sceneFrames) {
        if (!sf.is_object()) continue;
        json tickLine = sf;
        tickLine["tick"] = sf.value("tick", expectedTick);
        json tickSounds = json::array();
        for (const auto& s : soundsByTick[tickLine["tick"].get<int>()]) tickSounds.push_back(s);
        json tickKillfeeds = json::array();
        for (const auto& k : killfeedsByTick[tickLine["tick"].get<int>()]) tickKillfeeds.push_back(k);
        tickLine["sounds"] = std::move(tickSounds);
        tickLine["killfeeds"] = std::move(tickKillfeeds);
        if (!tickLine.contains("entities")) tickLine["entities"] = json::array();
        if (!tickLine.contains("hud")) tickLine["hud"] = json::array();
        if (!tickLine.contains("actorExt")) tickLine["actorExt"] = json::array();
        if (!tickLine.contains("lifecycle")) tickLine["lifecycle"] = json::array();
        const int tick = tickLine["tick"].get<int>();
        if (tick != expectedTick) {
            failAt("tick_continuity_gap:expected=" + std::to_string(expectedTick) + ",actual=" + std::to_string(tick));
            break;
        }
        expectedTick++;
        recon.consumeTick(tickLine);
        acc.consumeTick(tickLine);
        ticksVerified++;
        auto cp = checkpoints.find(tick);
        if (cp != checkpoints.end()) {
            std::string mismatch;
            if (!compareCheckpoint(cp->second, recon, mismatch)) {
                failAt(mismatch);
                break;
            }
            checkpointsChecked++;
        }
    }
    if (!failed) {
        const json recordedCoverage = root.value("coverage", json::object());
        const json actualCoverage = coverageObject(acc);
        for (const std::string& cat : requiredCategories()) {
            if (!recordedCoverage.contains(cat)) { failAt("category_missing:" + cat); break; }
            const uint64_t rc = recordedCoverage[cat].value("count", (uint64_t)0);
            const uint64_t ac = acc.counts.count(cat) ? acc.counts.at(cat) : 0;
            if (rc != ac) {
                failAt("coverage_count_mismatch:" + cat + ":recorded=" + std::to_string(rc) +
                       ",actual=" + std::to_string(ac));
                break;
            }
            if (recordedCoverage[cat].value("status", "") != actualCoverage[cat].value("status", "")) {
                failAt("category_status_mismatch:" + cat);
                break;
            }
        }
    }
    if (failed) {
        if (failReason) *failReason = fail;
        if (summaryOut) {
            (*summaryOut)["failed"] = true;
            (*summaryOut)["reason"] = fail;
            (*summaryOut)["ticks_verified"] = ticksVerified;
            (*summaryOut)["checkpoints_checked"] = checkpointsChecked;
        }
        return false;
    }
    if (summaryOut) {
        const std::string hash = canonicalJsonHash(root);
        (*summaryOut)["path"] = path;
        (*summaryOut)["source_hash"] = hash;
        (*summaryOut)["record_id"] = recordId;
        (*summaryOut)["source_kind"] = manifest.value("source_kind", "");
        (*summaryOut)["total_ticks"] = ticksVerified;
        (*summaryOut)["bytes_read"] = fileIdentity(path, false);
        (*summaryOut)["checkpoints_checked"] = checkpointsChecked;
        (*summaryOut)["ticks_verified"] = ticksVerified;
        json cov = coverageObject(acc);
        (*summaryOut)["coverage"] = cov;
        (*summaryOut)["categories_present"] = [&]() {
            json a = json::array();
            for (auto it = cov.begin(); it != cov.end(); ++it)
                if (it.value().value("status", "") == "present") a.push_back(it.key());
            return a;
        }();
    }
    if (verbose) {
        std::printf("[REPLAY VERIFY] path=%s json total_ticks=%llu checkpoints=%llu ok=1\n",
                    path.c_str(), (unsigned long long)ticksVerified,
                    (unsigned long long)checkpointsChecked);
    }
    return true;
}

} // namespace

// ── Category contract ─────────────────────────────────────────────
const std::vector<std::string>& requiredCategories() {
    static const std::vector<std::string> kCategories = {
        "actors", "cameras", "weapons", "projectiles", "hitscan_tracers",
        "damage_numbers", "particles", "decals", "dynamic_lights", "animations",
        "skeletal_poses", "vehicles", "ball", "ragdolls", "world_objects",
        "audio_events", "hud", "materials", "assets", "map_identity",
        "rng_seeds", "tick_order", "creation_destruction", "captions",
        "voice_chat",
    };
    return kCategories;
}

json categoryMatrixJson() {
    CoverageAcc empty;
    json matrix = json::array();
    for (const std::string& cat : requiredCategories()) {
        const bool unsupported = (cat == "captions" || cat == "voice_chat");
        json row = {{"category", cat}, {"supported", !unsupported}};
        if (unsupported) {
            for (const auto& u : kUnsupported)
                if (cat == u.category) {
                    row["reason"] = u.reason;
                    row["reconstruction_plan"] = u.reconstructionPlan;
                }
        }
        matrix.push_back(row);
    }
    return {{"schema_version", kSchemaVersion},
            {"required_categories", requiredCategories()},
            {"categories", matrix},
            {"unsupported_capabilities", [&]() {
                json a = json::array();
                for (const auto& u : kUnsupported)
                    a.push_back({{"category", u.category},
                                 {"reason", u.reason},
                                 {"reconstruction_plan", u.reconstructionPlan}});
                return a;
            }()}};
}

// ── Recorder hooks ────────────────────────────────────────────────
bool configureNextSession(const std::string& sourceKind,
                          const std::string& streamingPath,
                          bool streamingEnabled,
                          std::string* error) {
    std::lock_guard<std::mutex> lock(gStateMutex);
    gNextConfig.configured = true;
    gNextConfig.sourceKind = sourceKind.empty() ? "gameplay" : sourceKind;
    gNextConfig.path = streamingPath;
    gNextConfig.streamingEnabled = streamingEnabled;
    if (error) error->clear();
    return true;
}

void onRecordingBegin(ReplayRecorder& recorder, float randomSeed, const char* mapName) {
    auto state = stateFor(recorder, true);
    std::lock_guard<std::mutex> lock(state->mutex);
    state->resetSession();
    NextSessionConfig cfg;
    {
        std::lock_guard<std::mutex> glock(gStateMutex);
        cfg = gNextConfig;
        gNextConfig = NextSessionConfig{};
        gNextConfig.streamingEnabled = true;
    }
    const uint64_t seq = gRecordCounter.fetch_add(1);
    state->recordId = "rpl-" + utcCompact() + "-" + std::to_string((unsigned long)GetCurrentProcessId()) + "-" + std::to_string(seq);
    state->sourceKind = cfg.configured ? (cfg.sourceKind.empty() ? "gameplay" : cfg.sourceKind) : "gameplay";
    state->tickRate = 60;
    state->startTick = 0;
    state->startAtUtc = utcNowIso();
    state->randomSeed = randomSeed;
    state->mapName = mapName ? mapName : "mimita";
    state->configHash = computeConfigHash();
    state->buildId = computeBuildId();
    state->rssStartBytes = rssBytes();
    state->rssPeakBytes = state->rssStartBytes;
    state->streamEnabled = cfg.configured ? cfg.streamingEnabled : true;
    if (!cfg.path.empty()) state->streamPath = cfg.path;
    else if (state->streamEnabled)
        state->streamPath = "replays/recordings/" + utcCompact() + "-" + state->recordId + kStreamRecordExtension;
    state->active = true;
    state->summary = SessionSummary{};
    state->coverage = CoverageAcc{};
    state->liveActorJson.clear();
    state->liveEntityJson.clear();
    state->liveHudJson.clear();
    state->liveActorExtJson.clear();
    state->extByTick.clear();
    state->pendingLifecycle.clear();
    state->pendingSounds.clear();
    state->pendingKillfeeds.clear();
    {
        std::lock_guard<std::mutex> glock(gStateMutex);
        gActiveCapture = state.get();
    }
    json fields = {
        {"record_id", state->recordId},
        {"source_kind", state->sourceKind},
        {"schema_version", kSchemaVersion},
        {"tick_rate", state->tickRate},
        {"start_tick", state->startTick},
        {"start_at_utc", state->startAtUtc},
        {"map_name", state->mapName},
        {"random_seed", state->randomSeed},
        {"path", state->streamPath},
        {"streaming", state->streamEnabled},
        {"format", kStreamFormat},
        {"build_id", state->buildId},
        {"config_hash", state->configHash},
        {"required_categories", requiredCategories()},
    };
    replayEvent("replay.record.started", state->recordId,
                "replay recording started with presentation capture schema v2",
                0, fields);
}

void onRegisterAsset(ReplayRecorder& recorder, const std::string& id,
                     const std::string& type, const std::string& path,
                     const std::vector<ReplayMaterialReference>& materials,
                     const std::string& shaderName, const std::string& source) {
    auto state = stateFor(recorder, false);
    if (!state) return;
    std::lock_guard<std::mutex> lock(state->mutex);
    if (!state->active) return;
    json mats = json::array();
    for (const auto& m : materials) mats.push_back(materialJson(m));
    json entry = {{"id", id}, {"type", type}, {"path", path},
                  {"shader", shaderName}, {"source", source}, {"materials", mats}};
    for (auto& existing : state->assets) {
        if (existing.is_object() && existing.value("id", "") == id) {
            existing = entry;
            return;
        }
    }
    state->assets.push_back(std::move(entry));
}

void onSetWorldMetadata(ReplayRecorder& recorder, const ReplayWorldMetadata& world) {
    auto state = stateFor(recorder, false);
    if (!state) return;
    std::lock_guard<std::mutex> lock(state->mutex);
    json materials = json::array();
    for (const auto& m : world.materials) materials.push_back(materialJson(m));
    state->world = {
        {"mapAssetId", world.mapAssetId},
        {"mapPath", world.mapPath},
        {"materials", materials},
    };
    if (!world.mapPath.empty()) state->mapPath = world.mapPath;
}

void onSetLighting(ReplayRecorder& recorder, const ReplayLightingState& lighting) {
    auto state = stateFor(recorder, false);
    if (!state) return;
    std::lock_guard<std::mutex> lock(state->mutex);
    state->lighting = {
        {"directionalLight", vec3JsonLocal(lighting.directionalLight)},
        {"ambientStrength", lighting.ambientStrength},
        {"diffuseStrength", lighting.diffuseStrength},
        {"edgeDarkness", lighting.edgeDarkness},
        {"edgeWidth", lighting.edgeWidth},
        {"aoDarkness", lighting.aoDarkness},
        {"aoContrast", lighting.aoContrast},
        {"textureContrast", lighting.textureContrast},
        {"textureBrightness", lighting.textureBrightness},
    };
}

void onRecordingFrame(ReplayRecorder& recorder, uint32_t tick, const InputFrame& input) {
    auto state = stateFor(recorder, false);
    if (!state) return;
    std::lock_guard<std::mutex> lock(state->mutex);
    if (!state->active) return;
    state->currentTick = tick;
    state->pendingInput = inputFrameJson(input);
    state->hasInput = true;
    state->tickEntities.clear();
    state->seenEntities.clear();
    state->tickHud.clear();
    state->tickActorExt.clear();
}

void onSoundEvent(ReplayRecorder& recorder, const ReplaySoundEvent& event) {
    auto state = stateFor(recorder, false);
    if (!state) return;
    std::lock_guard<std::mutex> lock(state->mutex);
    if (!state->active) return;
    state->pendingSounds.push_back(event);
}

void onKillfeedEvent(ReplayRecorder& recorder, const ReplayKillfeedEvent& event) {
    auto state = stateFor(recorder, false);
    if (!state) return;
    std::lock_guard<std::mutex> lock(state->mutex);
    if (!state->active) return;
    state->pendingKillfeeds.push_back(event);
}

void onEffectEvent(ReplayRecorder&, const ReplayEffectEvent&) {}

void onRecordingSceneCommit(ReplayRecorder& recorder, const ReplaySceneFrame& frame) {
    auto state = stateFor(recorder, false);
    if (!state) return;
    std::lock_guard<std::mutex> lock(state->mutex);
    if (!state->active) return;
    processCommit(*state, frame);
}

void onRecordingSceneFrame(ReplayRecorder& recorder, const ReplaySceneFrame& frame) {
    onRecordingSceneCommit(recorder, frame);
}

void onRecordingStop(ReplayRecorder& recorder) {
    auto state = stateFor(recorder, false);
    if (!state) return;
    std::lock_guard<std::mutex> lock(state->mutex);
    if (!state->active && state->completed) return;
    if (!state->active) return;
    state->stopAtUtc = utcNowIso();
    state->active = false;
    state->completed = true;
    {
        std::lock_guard<std::mutex> glock(gStateMutex);
        if (gActiveCapture == state.get()) gActiveCapture = nullptr;
    }
    // Ensure header exists even for zero-tick recordings.
    openStreamIfNeeded(*state);
    if (state->streamEnabled && state->streamOpened) {
        const uint64_t rssStop = rssBytes();
        if (rssStop > state->rssPeakBytes) state->rssPeakBytes = rssStop;
        const std::string sourceHash = state->sha.finalHex();
        state->summary.sourceHash = sourceHash;
        const uint64_t footerOffset = state->bytesBeforeFooter;
        json index = json::array();
        for (const auto& e : state->index)
            index.push_back({{"tick", e.tick}, {"offset", e.offset}});
        json footer = {
            {"r", "footer"},
            {"record", "footer"},
            {"format", kStreamFormat},
            {"schema_version", kSchemaVersion},
            {"record_id", state->recordId},
            {"source_kind", state->sourceKind},
            {"tick_rate", state->tickRate},
            {"start_tick", state->startTick},
            {"stop_tick", state->lastCommittedTick},
            {"stop_at_utc", state->stopAtUtc},
            {"total_ticks", state->ticksWritten},
            {"duration_ticks", state->ticksWritten},
            {"bytes_before_footer", footerOffset},
            {"source_hash", sourceHash},
            {"map_name", state->mapName},
            {"map_path", state->mapPath},
            {"map_identity", state->mapIdentity},
            {"config_hash", state->configHash},
            {"build_id", state->buildId},
            {"random_seed", state->randomSeed},
            {"index", index},
            {"index_stride", state->indexStride},
            {"perf", {
                {"ticks_written", state->ticksWritten},
                {"events_written", state->eventsWritten},
                {"flush_count", state->flushCount},
                {"write_ms_total", state->writeMsTotal},
                {"write_ms_max", state->writeMsMax},
                {"write_ms_avg", state->eventsWritten ? state->writeMsTotal / (double)state->eventsWritten : 0.0},
                {"bytes_before_footer", footerOffset},
                {"bytes_per_tick", state->ticksWritten ? (double)footerOffset / (double)state->ticksWritten : 0.0},
                {"rss_start_bytes", state->rssStartBytes},
                {"rss_stop_bytes", rssStop},
                {"rss_peak_bytes", state->rssPeakBytes},
                {"ring_capacity_ticks", kRingCapacity},
                {"bounded_ext_ring", state->extByTick.size()},
            }},
        };
        addCoverageSummary(state->coverage, footer);
        const std::string footerLine = footer.dump() + "\n";
        const auto t0 = std::chrono::steady_clock::now();
        state->stream.write(footerLine.data(), (std::streamsize)footerLine.size());
        state->stream.flush();
        const double flushMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - t0).count();
        state->writeMsTotal += flushMs;
        if (flushMs > state->writeMsMax) state->writeMsMax = flushMs;
        state->bytesWritten = footerOffset + footerLine.size();
        state->flushCount++;
        const bool streamOk = (bool)state->stream && !state->streamFailed;
        state->stream.close();
        state->summary.path = state->streamPath;
        state->summary.bytes = state->bytesWritten;
        state->summary.totalTicks = state->ticksWritten;
        state->summary.valid = streamOk;
        state->summary.error = streamOk ? "" : (state->streamError.empty() ? "stream_write_failed" : state->streamError);
        json fields = {
            {"record_id", state->recordId},
            {"source_kind", state->sourceKind},
            {"schema_version", kSchemaVersion},
            {"tick_rate", state->tickRate},
            {"start_tick", state->startTick},
            {"stop_tick", state->lastCommittedTick},
            {"start_at_utc", state->startAtUtc},
            {"stop_at_utc", state->stopAtUtc},
            {"duration_ticks", state->ticksWritten},
            {"total_ticks", state->ticksWritten},
            {"path", state->streamPath},
            {"source_hash", sourceHash},
            {"bytes", state->bytesWritten},
            {"stream_ok", streamOk},
            {"perf", footer["perf"]},
            {"tick_continuity", footer["tick_continuity"]},
            {"coverage", footer["coverage"]},
            {"categories_present", footer["categories_present"]},
            {"categories_absent", footer["categories_absent"]},
            {"categories_unsupported", footer["categories_unsupported"]},
            {"categories_unsupported_details", footer["categories_unsupported_details"]},
            {"unsupported_details", footer["unsupported_details"]},
        };
        replayEvent("replay.record.stopped", state->recordId,
                    "replay recording stopped; stream footer, hash and category coverage written",
                    state->lastCommittedTick, fields);
    } else {
        json fields = {
            {"record_id", state->recordId},
            {"source_kind", state->sourceKind},
            {"schema_version", kSchemaVersion},
            {"tick_rate", state->tickRate},
            {"start_tick", state->startTick},
            {"stop_tick", state->lastCommittedTick},
            {"start_at_utc", state->startAtUtc},
            {"stop_at_utc", state->stopAtUtc},
            {"duration_ticks", state->ticksWritten},
            {"total_ticks", state->ticksWritten},
            {"path", ""},
            {"source_hash", ""},
            {"bytes", 0},
            {"coverage", coverageObject(state->coverage)},
            {"tick_continuity", {
                {"first_tick", state->coverage.firstTick},
                {"last_tick", state->coverage.lastTick},
                {"ticks", state->ticksWritten},
                {"gaps", state->coverage.gaps},
            }},
        };
        addCoverageSummary(state->coverage, fields);
        replayEvent("replay.record.stopped", state->recordId,
                    "replay recording stopped without streaming stream output",
                    state->lastCommittedTick, fields);
        state->summary.valid = false;
        state->summary.error = "stream_disabled";
    }
    if (state->checkpointSidecar.is_open()) state->checkpointSidecar.close();
}

void onExportJson(const ReplayRecorder& recorder, json& root) {
    auto state = stateFor(recorder, false);
    std::unique_lock<std::mutex> lock;
    std::shared_ptr<RecorderState> lockedState;
    if (state) {
        lock = std::unique_lock<std::mutex>(state->mutex);
        lockedState = state;
    }
    json manifest = {
        {"schema_version", kSchemaVersion},
        {"format", "mimita-replay-v2"},
        {"record_id", state ? state->recordId : ""},
        {"source_kind", state ? state->sourceKind : "gameplay"},
        {"tick_rate", root.value("header", json::object()).value("tickRate", 60u)},
        {"start_tick", 0},
        {"stop_tick", state ? state->lastCommittedTick : 0},
        {"start_at_utc", state ? state->startAtUtc : ""},
        {"stop_at_utc", state ? state->stopAtUtc : ""},
        {"map_name", state ? state->mapName : root.value("header", json::object()).value("mapName", std::string())},
        {"map_path", state ? state->mapPath : ""},
        {"map_identity", state ? state->mapIdentity : ""},
        {"config_hash", state ? state->configHash : computeConfigHash()},
        {"build_id", state ? state->buildId : computeBuildId()},
        {"random_seed", root.value("header", json::object()).value("randomSeed", 0.0f)},
        {"coordinate_system", "Z_UP"},
        {"distance_unit", "meters"},
        {"source_hash", ""},
    };
    if (state && manifest["map_path"].get<std::string>().empty()) {
        if (root.contains("world") && root["world"].is_object())
            manifest["map_path"] = root["world"].value("mapPath", "");
        if (manifest["map_path"].get<std::string>().empty() && !state->mapName.empty()) {
            const std::string candidate = "assets/maps/" + state->mapName + ".glb";
            std::error_code ec;
            if (std::filesystem::exists(candidate, ec)) manifest["map_path"] = candidate;
        }
    }
    if (manifest["map_identity"].get<std::string>().empty()) {
        const std::string mp = manifest["map_path"].get<std::string>();
        manifest["map_identity"] = mp.empty() ? std::string() : fileIdentity(mp, true);
    }
    root["manifest"] = manifest;
    if (root.contains("metadata") && root["metadata"].is_object()) {
        root["metadata"]["sceneCaptureVersion"] = kSchemaVersion;
        root["metadata"]["captureSchemaVersion"] = kSchemaVersion;
        root["metadata"]["captureFormat"] = kStreamFormat;
    }
    // Attach extension channels to scene frames and compute exact coverage.
    CoverageAcc acc;
    acc.consumeMeta(coverageMetaForExport(root));
    std::map<int, std::vector<json>> soundsByTick;
    if (root.contains("soundEvents") && root["soundEvents"].is_array())
        for (const auto& s : root["soundEvents"])
            if (s.is_object()) soundsByTick[s.value("tick", 0)].push_back(s);
    std::map<int, std::vector<json>> killfeedsByTick;
    if (root.contains("killfeedEvents") && root["killfeedEvents"].is_array())
        for (const auto& k : root["killfeedEvents"])
            if (k.is_object()) killfeedsByTick[k.value("tick", 0)].push_back(k);
    if (root.contains("sceneFrames") && root["sceneFrames"].is_array()) {
        for (auto& sf : root["sceneFrames"]) {
            if (!sf.is_object()) continue;
            const int tick = sf.value("tick", 0);
            if (state) {
                auto it = state->extByTick.find((uint32_t)tick);
                if (it != state->extByTick.end() && it->second.is_object()) {
                    for (auto k = it->second.begin(); k != it->second.end(); ++k)
                        sf[k.key()] = k.value();
                }
            }
            if (!sf.contains("entities")) sf["entities"] = json::array();
            if (!sf.contains("hud")) sf["hud"] = json::array();
            if (!sf.contains("actorExt")) sf["actorExt"] = json::array();
            if (!sf.contains("lifecycle")) sf["lifecycle"] = json::array();
            json tickLine = sf;
            json tickSounds = json::array();
            for (const auto& s : soundsByTick[tick]) tickSounds.push_back(s);
            json tickKillfeeds = json::array();
            for (const auto& k : killfeedsByTick[tick]) tickKillfeeds.push_back(k);
            tickLine["sounds"] = std::move(tickSounds);
            tickLine["killfeeds"] = std::move(tickKillfeeds);
            acc.consumeTick(tickLine);
        }
    }
    addCoverageSummary(acc, root);
    root["capture_summary"] = {
        {"schema_version", kSchemaVersion},
        {"record_id", manifest["record_id"]},
        {"total_ticks", root.value("sceneFrames", json::array()).size()},
        {"categories_present", root["categories_present"]},
        {"categories_unsupported", root["categories_unsupported"]},
    };
    root["manifest"]["source_hash"] = canonicalJsonHash(root);
}

const SessionSummary* lastSessionSummary() {
    // Owned by the most recently created state; only valid after stop.
    std::lock_guard<std::mutex> lock(gStateMutex);
    static SessionSummary cached;
    cached = SessionSummary{};
    for (const auto& kv : gStates) {
        if (kv.second && kv.second->summary.valid) {
            if (!cached.valid || kv.second->recordId > cached.recordId)
                cached = kv.second->summary;
        }
    }
    return &cached;
}

// ── Live capture APIs ────────────────────────────────────────────
void recordEntity(const EntityState& state) {
    if (state.entityId.empty()) return;
    auto active = activeState();
    if (!active) return;
    std::lock_guard<std::mutex> lock(active->mutex);
    if (!active->active) return;
    active->tickEntities[state.entityId] = state;
    active->seenEntities.insert(state.entityId);
}

void recordEntities(const std::vector<EntityState>& states) {
    for (const auto& s : states) recordEntity(s);
}

void recordHud(const std::vector<HudElementState>& elements) {
    auto active = activeState();
    if (!active) return;
    std::lock_guard<std::mutex> lock(active->mutex);
    if (!active->active) return;
    active->tickHud.clear();
    for (const auto& e : elements) {
        if (!e.elementId.empty()) active->tickHud[e.elementId] = e;
    }
}

void recordActorExt(const ActorExtState& state) {
    auto active = activeState();
    if (!active) return;
    std::lock_guard<std::mutex> lock(active->mutex);
    if (!active->active) return;
    active->tickActorExt[state.actorId] = state;
}

void recordLifecycle(const LifecycleEvent& event) {
    auto active = activeState();
    if (!active) return;
    std::lock_guard<std::mutex> lock(active->mutex);
    if (!active->active) return;
    active->pendingLifecycle.push_back(event);
}

// ── Validation / player / export hooks ───────────────────────────
bool validateSourceBeforeLoad(const std::string& path,
                              const json* parsedJsonRoot,
                              std::string* reason,
                              std::string* sourceHash) {
    std::error_code ec;
    if (!std::filesystem::exists(path, ec) || ec) {
        if (reason) *reason = "source_missing";
        return false;
    }
    std::string first;
    std::string localReason;
    if (!readFirstLine(path, first, &localReason)) {
        if (reason) *reason = localReason;
        return false;
    }
    bool isStream = false;
    try {
        json probe = json::parse(first);
        const std::string r = probe.value("r", probe.value("record", ""));
        if (r == "header" && probe.value("format", "") == kStreamFormat) isStream = true;
    } catch (...) {
        if (reason) *reason = "source_corrupt_json";
        return false;
    }
    if (isStream) {
        json header;
        json footer;
        std::string fail;
        std::string hash;
        if (!verifyStreamHashAndHeader(path, &fail, &hash, &footer, &header)) {
            if (reason) *reason = fail;
            return false;
        }
        if (sourceHash) *sourceHash = hash;
        if (header.value("schema_version", 0) != kSchemaVersion) {
            if (reason) *reason = "schema_version_incompatible";
            return false;
        }
        const std::string mapPath = header.value("map_path", "");
        const std::string mapIdentity = header.value("map_identity", "");
        if (!mapIdentity.empty() && mapIdentity != "missing" && !mapPath.empty()) {
            const std::string actual = fileIdentity(mapPath, true);
            if (actual != mapIdentity) {
                if (reason) *reason = actual == "missing" ? "asset_missing" : "asset_hash_mismatch";
                return false;
            }
        }
        const std::string configHash = header.value("config_hash", "");
        if (!configHash.empty() && computeConfigHash() != configHash) {
            if (reason) *reason = "config_hash_mismatch";
            return false;
        }
        return true;
    }
    json root;
    if (parsedJsonRoot) root = *parsedJsonRoot;
    else {
        root = parseJsonForSource(path, &localReason);
        if (root.is_null()) {
            if (reason) *reason = localReason;
            return false;
        }
    }
    return validateJsonSource(root, reason, sourceHash, true);
}

void emitSourceRejected(const std::string& path, const std::string& reason,
                        const std::string& expectedHash,
                        const std::string& actualHash,
                        const std::string& context) {
    json fields = {
        {"path", path},
        {"reason", reason},
        {"expected_hash", expectedHash},
        {"actual_hash", actualHash},
        {"context", context},
        {"prohibited_event", "silent_substitution"},
    };
    replayEvent("replay.source.rejected", path, "replay source rejected: " + reason, 0, fields);
}

void onPlayerLoaded(ReplayPlayer& player, const std::string& path,
                    const std::string& sourceHash) {
    std::lock_guard<std::mutex> lock(gPlayerLoadMutex);
    gPlayerLoads[&player] = {path, sourceHash};
}

void onPlayerPlaybackStarted(ReplayPlayer& player) {
    std::string path, hash;
    {
        std::lock_guard<std::mutex> lock(gPlayerLoadMutex);
        auto it = gPlayerLoads.find(&player);
        if (it != gPlayerLoads.end()) { path = it->second.first; hash = it->second.second; }
    }
    json fields = {
        {"replay_id", path.empty() ? std::string("loaded-clip") : std::filesystem::path(path).filename().string()},
        {"source_hash", hash},
        {"path", path},
        {"start_tick", player.header().tickCount > 0 ? 0 : 0},
        {"timebase", "60hz_simulation_tick"},
        {"output_fps", 60},
        {"instance_id", std::string("replay-player")},
        {"rate", player.timescale()},
    };
    replayEvent("replay.playback.started", path.empty() ? "replay-player" : path,
                "replay playback started from verified source", 0, fields);
}

std::string onExportStarted(const std::string& sourcePath,
                            const std::string& outputPath,
                            int width, int height,
                            const std::string& sourceHash,
                            const std::string& sourceId) {
    std::lock_guard<std::mutex> lock(gExportMutex);
    {
        const uint64_t seq = gRecordCounter.fetch_add(1);
        gExportState.jobId = "rplx-" + utcCompact() + "-" + std::to_string((unsigned long)GetCurrentProcessId()) + "-" + std::to_string(seq);
    }
    gExportState.sourcePath = sourcePath;
    gExportState.sourceHash = sourceHash;
    gExportState.outputPath = outputPath;
    gExportState.lastProgress = std::chrono::steady_clock::now();
    gExportState.lastProgressTick = 0;
    json fields = {
        {"job_id", gExportState.jobId},
        {"source_replay_id", sourceId.empty() ? std::filesystem::path(sourcePath).filename().string() : sourceId},
        {"source_hash", sourceHash},
        {"project_id", ""},
        {"output_path", outputPath},
        {"range", {{"start_tick", 0}, {"end_tick", -1}}},
        {"settings", {{"width", width}, {"height", height}, {"fps", 60}}},
        {"started_at_utc", utcNowIso()},
    };
    replayEvent("replay.export.started", gExportState.jobId,
                "replay export job started", 0, fields);
    return gExportState.jobId;
}

void onExportProgress(const std::string& jobId, const std::string& sourcePath,
                      uint32_t capturedTicks, uint32_t totalTicks,
                      float progress, const std::string& sourceHash) {
    std::lock_guard<std::mutex> lock(gExportMutex);
    if (gExportState.jobId.empty()) gExportState.jobId = jobId;
    const auto now = std::chrono::steady_clock::now();
    if (capturedTicks <= gExportState.lastProgressTick) return;
    if (std::chrono::duration<double>(now - gExportState.lastProgress).count() < 1.0 &&
        capturedTicks - gExportState.lastProgressTick < 60)
        return;
    gExportState.lastProgress = now;
    gExportState.lastProgressTick = capturedTicks;
    json fields = {
        {"job_id", gExportState.jobId},
        {"source_replay_id", std::filesystem::path(sourcePath).filename().string()},
        {"source_hash", sourceHash.empty() ? gExportState.sourceHash : sourceHash},
        {"progress", progress},
        {"frames_done", capturedTicks},
        {"frames_total", totalTicks},
        {"sample_at_utc", utcNowIso()},
    };
    replayEvent("replay.export.progressed", gExportState.jobId,
                "replay export capture progress (bounded)", capturedTicks, fields);
}

void onExportFinished(const std::string& jobId, const std::string& sourcePath,
                      const std::string& outputPath, bool success,
                      const std::string& error, uint32_t frames,
                      uint32_t totalTicks, const std::string& sourceHash,
                      bool validated, const json& validationFields) {
    std::lock_guard<std::mutex> lock(gExportMutex);
    const std::string jid = gExportState.jobId.empty() ? jobId : gExportState.jobId;
    if (!success) {
        json fields = {
            {"job_id", jid},
            {"source_replay_id", std::filesystem::path(sourcePath).filename().string()},
            {"source_hash", sourceHash.empty() ? gExportState.sourceHash : sourceHash},
            {"output_path", outputPath},
            {"reason_code", "export_failed"},
            {"reason", error.empty() ? std::string("replay export failed") : error},
            {"failed_at_utc", utcNowIso()},
        };
        replayEvent("replay.export.failed", jid,
                    "replay export failed: " + error, frames, fields);
        gExportState = ExportJobState{};
        return;
    }
    json base = {
        {"job_id", jid},
        {"source_replay_id", std::filesystem::path(sourcePath).filename().string()},
        {"source_hash", sourceHash.empty() ? gExportState.sourceHash : sourceHash},
        {"project_id", ""},
        {"path", outputPath},
        {"output_path", outputPath},
        {"frames", frames},
        {"total_ticks", totalTicks},
        {"completed_at_utc", utcNowIso()},
    };
    if (validated) {
        json v = validationFields.is_object() ? validationFields : json::object();
        for (auto it = v.begin(); it != v.end(); ++it) base[it.key()] = it.value();
        base["job_id"] = jid;
        base["path"] = outputPath;
        base["full_decode"] = true;
        base["validated_at_utc"] = utcNowIso();
        if (!base.contains("source_hash"))
            base["source_hash"] = sourceHash;
        if (!base.contains("container")) base["container"] = "mp4";
        if (!base.contains("video_frames")) base["video_frames"] = frames;
        replayEvent("replay.export.validated", jid,
                    "replay export fully decoded and validated", frames, base);
    }
    replayEvent("replay.export.completed", jid,
                "replay export completed", frames, base);
    gExportState = ExportJobState{};
}

std::string activeExportJobId() {
    std::lock_guard<std::mutex> lock(gExportMutex);
    return gExportState.jobId;
}

// ── Stream loading for ReplayClip/ReplayPlayer ───────────────────
bool loadStreamClip(const std::string& path, ReplayClip& outClip,
                    std::vector<ReplayAsset>* outAssets,
                    std::string* outMapPath, std::string* outError) {
    outClip = ReplayClip{};
    outClip.frames.clear();
    outClip.sceneFrames.clear();
    outClip.soundEvents.clear();
    outClip.killfeedEvents.clear();
    if (outAssets) outAssets->clear();
    std::string reason;
    if (!validateSourceBeforeLoad(path, nullptr, &reason, nullptr)) {
        emitSourceRejected(path, reason, "", "", "load");
        if (outError) *outError = reason;
        return false;
    }
    std::map<std::string, json> actorCarry;
    bool ok = false;
    std::string fail;
    ReplayHeader header{};
    header.version = kSchemaVersion;
    ok = streamRecording(path,
        [&](const json& h) {
            header.version = h.value("schema_version", kSchemaVersion);
            header.tickCount = h.value("total_ticks", 0u);
            header.tickRate = h.value("tick_rate", 60u);
            header.randomSeed = h.value("random_seed", 0.0f);
            const std::string mapName = h.value("map_name", "");
            std::strncpy(header.mapName, mapName.c_str(), sizeof(header.mapName) - 1);
            if (outMapPath) *outMapPath = h.value("map_path", "");
            if (outAssets && h.contains("assets") && h["assets"].is_array()) {
                for (const auto& ja : h["assets"]) {
                    ReplayAsset asset;
                    asset.id = ja.value("id", "");
                    asset.type = ja.value("type", "");
                    asset.path = ja.value("path", "");
                    asset.shaderName = ja.value("shader", "");
                    asset.source = ja.value("source", "");
                    if (ja.contains("materials") && ja["materials"].is_array()) {
                        for (const auto& jm : ja["materials"]) {
                            ReplayMaterialReference m;
                            m.materialName = jm.value("name", "");
                            m.texturePath = jm.value("texturePath", "");
                            m.shaderName = jm.value("shader", "");
                            asset.materials.push_back(m);
                        }
                    }
                    outAssets->push_back(std::move(asset));
                }
            }
            return true;
        },
        [&](const json& t) {
            ReplayFrame rf;
            rf.tick = (uint32_t)t.value("tick", 0);
            if (t.contains("input") && t["input"].is_object()) {
                const json& in = t["input"];
                rf.inputs.moveX = in.value("moveX", 0.0f);
                rf.inputs.moveY = in.value("moveY", 0.0f);
                rf.inputs.jump = in.value("jump", false);
                rf.inputs.jumpPressed = in.value("jumpPressed", false);
                rf.inputs.dashPressed = in.value("dashPressed", false);
                rf.inputs.groundReturnPressed = in.value("groundReturnPressed", false);
                rf.inputs.freezeHeld = in.value("freezeHeld", false);
                rf.inputs.movementPressed = in.value("movementPressed", false);
                rf.inputs.reloadPressed = in.value("reloadPressed", false);
                rf.inputs.lookYaw = in.value("lookYaw", 0.0f);
                rf.inputs.lookPitch = in.value("lookPitch", 0.0f);
            }
            outClip.frames.push_back(rf);
            ReplaySceneFrame sf;
            sf.tick = t.value("tick", 0);
            sf.time = t.value("time", (float)sf.tick / 60.0f);
            if (t.contains("camera") && t["camera"].is_object()) {
                sf.camera.position = jsonVec3(t["camera"].value("position", json::array()));
                sf.camera.rotation = jsonVec3(t["camera"].value("rotation", json::array()));
                sf.camera.fov = t["camera"].value("fov", 70.0f);
            }
            if (t.contains("actors") && t["actors"].is_array()) {
                for (const auto& a : t["actors"]) {
                    if (!a.is_object()) continue;
                    const std::string id = a.value("id", "");
                    if (a.value("delta", false)) {
                        json merged = actorCarry.count(id) ? actorCarry[id] : json::object();
                        for (auto it = a.begin(); it != a.end(); ++it) {
                            if (it.key() == "delta") continue;
                            merged[it.key()] = it.value();
                        }
                        actorCarry[id] = std::move(merged);
                    } else {
                        actorCarry[id] = a;
                    }
                }
            }
            if (t.contains("lifecycle") && t["lifecycle"].is_array()) {
                for (const auto& l : t["lifecycle"]) {
                    if (!l.is_object()) continue;
                    if (l.value("event", "") == "despawn") actorCarry.erase(l.value("entityId", ""));
                }
            }
            for (const auto& kv : actorCarry) sf.actors.push_back(parseActor(kv.second));
            if (t.contains("effects") && t["effects"].is_array()) {
                for (const auto& e : t["effects"]) sf.effects.push_back(parseEffect(e));
            }
            outClip.sceneFrames.push_back(std::move(sf));
            if (t.contains("sounds") && t["sounds"].is_array()) {
                for (const auto& s : t["sounds"]) {
                    ReplaySoundEvent sound;
                    sound.tick = s.value("tick", 0);
                    sound.soundPath = s.value("soundPath", "");
                    sound.world = s.value("world", false);
                    sound.position = jsonVec3(s.value("position", json::array()));
                    sound.volume = s.value("volume", 1.0f);
                    sound.pitch = s.value("pitch", 1.0f);
                    sound.maxDistance = s.value("maxDistance", 0.0f);
                    if (s.contains("listenerPosition")) {
                        sound.listenerPosition = jsonVec3(s["listenerPosition"]);
                        sound.listenerForward = jsonVec3(s.value("listenerForward", json::array({0.0f, 1.0f, 0.0f})));
                        sound.listenerValid = true;
                    }
                    outClip.soundEvents.push_back(std::move(sound));
                }
            }
            if (t.contains("killfeeds") && t["killfeeds"].is_array()) {
                for (const auto& k : t["killfeeds"]) {
                    ReplayKillfeedEvent kf;
                    kf.eventId = k.value("eventId", (uint64_t)0);
                    kf.tick = k.value("tick", 0);
                    kf.killerId = k.value("killerId", "");
                    kf.killerName = k.value("killerName", "");
                    kf.victimId = k.value("victimId", "");
                    kf.victimName = k.value("victimName", "");
                    kf.weaponName = k.value("weaponName", "");
                    outClip.killfeedEvents.push_back(std::move(kf));
                }
            }
            return true;
        },
        [&](const json& f) {
            header.tickCount = f.value("total_ticks", (uint32_t)outClip.sceneFrames.size());
            return true;
        },
        nullptr, &fail, nullptr);
    if (!ok) {
        emitSourceRejected(path, fail, "", "", "load");
        if (outError) *outError = fail;
        return false;
    }
    outClip.header = header;
    outClip.header.tickCount = (uint32_t)outClip.sceneFrames.size();
    outClip.mapPath = outMapPath ? *outMapPath : std::string();
    if (outClip.sceneFrames.empty() && outClip.frames.empty()) {
        if (outError) *outError = "source_empty";
        return false;
    }
    return true;
}

void expandExportJsonFrames(json& root) {
    if (!root.is_object() || !root.contains("sceneFrames") || !root["sceneFrames"].is_array())
        return;
    if (!root.contains("manifest") || !root["manifest"].is_object()) return;
    std::map<std::string, json> carry;
    for (auto& sf : root["sceneFrames"]) {
        if (!sf.is_object()) continue;
        if (sf.contains("actors") && sf["actors"].is_array()) {
            for (const auto& a : sf["actors"])
                if (a.is_object()) carry[a.value("id", "")] = a;
        }
        if (sf.contains("lifecycle") && sf["lifecycle"].is_array()) {
            for (const auto& l : sf["lifecycle"]) {
                if (!l.is_object()) continue;
                if (l.value("event", "") == "despawn") carry.erase(l.value("entityId", ""));
            }
        }
        json expanded = json::array();
        for (const auto& kv : carry) expanded.push_back(kv.second);
        sf["actors"] = std::move(expanded);
    }
}

// ── Verify / inspect commands ────────────────────────────────────
bool verifyPath(const std::string& path, bool verbose) {
    const auto start = std::chrono::steady_clock::now();
    auto elapsedMs = [&]() {
        return std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - start).count();
    };
    std::string reason;
    std::string actualHash;
    std::string first;
    std::error_code ec;
    if (!std::filesystem::exists(path, ec) || ec) {
        reason = "source_missing";
    } else if (!readFirstLine(path, first, &reason)) {
        // reason set by readFirstLine
    }
    bool isStream = false;
    if (reason.empty()) {
        try {
            json probe = json::parse(first);
            if (probe.value("r", probe.value("record", "")) == "header" &&
                probe.value("format", "") == kStreamFormat) isStream = true;
        } catch (...) {
            reason = "source_corrupt_json";
        }
    }
    if (!reason.empty()) {
        const double ms = elapsedMs();
        emitSourceRejected(path, reason, "", "", "verify");
        json fail = {
            {"path", path},
            {"reason", reason},
            {"source_hash", ""},
            {"duration_ms", ms},
            {"failed_at_utc", utcNowIso()},
            {"prohibited_event", "unverified_source_accepted"},
        };
        replayEvent("replay.verify.failed", path, "replay verification failed: " + reason, 0, fail);
        return false;
    }
    json summary;
    std::string verifyReason;
    bool ok = false;
    if (isStream) {
        // Single streaming pass: validateSourceBeforeLoad() would read and hash
        // the entire prefix again before verifyStreamDetailed() parses it.
        ok = verifyStreamDetailed(path, verbose, &verifyReason, &summary);
        const double ms = elapsedMs();
        if (!ok) {
            const std::string failedReason = verifyReason.empty()
                ? summary.value("reason", std::string("verify_failed")) : verifyReason;
            const std::string actual = summary.value("actual_hash", "");
            const std::string expected = summary.value("expected_hash", "");
            emitSourceRejected(path, failedReason, expected, actual, "verify");
            json fail = summary;
            fail["path"] = path;
            fail["reason"] = failedReason;
            fail["duration_ms"] = ms;
            fail["failed_at_utc"] = utcNowIso();
            fail["prohibited_event"] = "unverified_source_accepted";
            replayEvent("replay.verify.failed", path,
                        "replay verification failed: " + failedReason, 0, fail);
            if (verbose) {
                std::printf("[REPLAY VERIFY] FAILED path=%s reason=%s\n",
                            path.c_str(), failedReason.c_str());
            }
            return false;
        }
        summary["duration_ms"] = ms;
        summary["verified_at_utc"] = utcNowIso();
        summary["source_hash_verified"] = true;
        summary["tick_continuity"] = true;
        summary["bounded_read"] = true;
        replayEvent("replay.verify.completed", path,
                    "replay source hash, continuity, coverage and reconstructed checkpoints verified",
                    (uint32_t)summary.value("total_ticks", (uint64_t)0), summary);
        return true;
    }
    if (!validateSourceBeforeLoad(path, nullptr, &reason, &actualHash)) {
        emitSourceRejected(path, reason, "", actualHash, "verify");
        json fail = {
            {"path", path},
            {"reason", reason},
            {"source_hash", actualHash},
            {"duration_ms", elapsedMs()},
            {"failed_at_utc", utcNowIso()},
            {"prohibited_event", "unverified_source_accepted"},
        };
        replayEvent("replay.verify.failed", path, "replay verification failed: " + reason, 0, fail);
        return false;
    }
    json root = parseJsonForSource(path, &verifyReason);
    if (root.is_null()) ok = false;
    else ok = verifyJsonDetailed(root, path, verbose, &verifyReason, &summary);
    const double ms = elapsedMs();
    if (!ok) {
        json fail = summary;
        fail["path"] = path;
        fail["reason"] = verifyReason.empty() ? summary.value("reason", std::string("verify_failed")) : verifyReason;
        fail["duration_ms"] = ms;
        fail["failed_at_utc"] = utcNowIso();
        fail["prohibited_event"] = "unverified_source_accepted";
        const std::string failedReason = fail["reason"].get<std::string>();
        emitSourceRejected(path, failedReason, "", actualHash, "verify");
        replayEvent("replay.verify.failed", path,
                    "replay verification failed: " + failedReason, 0, fail);
        if (verbose) {
            std::printf("[REPLAY VERIFY] FAILED path=%s reason=%s\n",
                        path.c_str(), failedReason.c_str());
        }
        return false;
    }
    summary["duration_ms"] = ms;
    summary["verified_at_utc"] = utcNowIso();
    summary["source_hash_verified"] = true;
    summary["tick_continuity"] = true;
    summary["bounded_read"] = false;
    replayEvent("replay.verify.completed", path,
                "replay source hash, continuity, coverage and reconstructed checkpoints verified",
                (uint32_t)summary.value("total_ticks", (uint64_t)0), summary);
    return true;
}

bool verifyLatest(bool verbose) {
    const std::string path = latestRecordingPathInternal();
    if (path.empty()) {
        emitSourceRejected("", "source_missing", "", "", "verify");
        json fail = {{"path", ""}, {"reason", "source_missing"}, {"failed_at_utc", utcNowIso()}};
        replayEvent("replay.verify.failed", "latest", "no recording found to verify", 0, fail);
        if (verbose) std::printf("[REPLAY VERIFY] FAILED: no recording found\n");
        return false;
    }
    return verifyPath(path, verbose);
}

bool inspectPath(const std::string& path, uint32_t tick, bool latest) {
    const std::string targetPath = latest ? latestRecordingPathInternal() : path;
    if (targetPath.empty()) return false;
    std::string reason;
    std::string hash;
    if (!validateSourceBeforeLoad(targetPath, nullptr, &reason, &hash)) {
        emitSourceRejected(targetPath, reason, "", hash, "inspect");
        return false;
    }
    ReconState recon;
    bool foundTick = false;
    auto consumeAt = [&](const json& line) {
        recon.consumeTick(line);
        if ((uint32_t)line.value("tick", 0u) == tick) foundTick = true;
    };
    std::string first;
    readFirstLine(targetPath, first, nullptr);
    bool isStream = first.find("\"format\":\"" + std::string(kStreamFormat) + "\"") != std::string::npos ||
                    first.find("\"format\": \"" + std::string(kStreamFormat) + "\"") != std::string::npos;
    std::string mapPath;
    std::string recordId;
    json header = json::object();
    if (isStream) {
        std::string fail;
        bool ok = streamRecording(targetPath,
            [&](const json& h) { header = h; recordId = h.value("record_id", ""); return true; },
            [&](const json& t) {
                if ((uint32_t)t.value("tick", 0u) <= tick) {
                    consumeAt(t);
                    return (uint32_t)t.value("tick", 0u) < tick;
                }
                return false;
            },
            [&](const json&) { return true; },
            nullptr, &fail, nullptr);
        (void)ok;
    } else {
        json root = parseJsonForSource(targetPath, &reason);
        if (root.is_null()) return false;
        header = root.value("header", json::object());
        recordId = root.value("manifest", json::object()).value("record_id", "");
        std::map<int, std::vector<json>> soundsByTick;
        if (root.contains("soundEvents") && root["soundEvents"].is_array())
            for (const auto& s : root["soundEvents"])
                if (s.is_object()) soundsByTick[s.value("tick", 0)].push_back(s);
        std::map<int, std::vector<json>> killfeedsByTick;
        if (root.contains("killfeedEvents") && root["killfeedEvents"].is_array())
            for (const auto& k : root["killfeedEvents"])
                if (k.is_object()) killfeedsByTick[k.value("tick", 0)].push_back(k);
        for (const auto& sf : root.value("sceneFrames", json::array())) {
            if (!sf.is_object()) continue;
            json t = sf;
            const int st = t.value("tick", 0);
            if ((uint32_t)st > tick) break;
            json tSounds = json::array();
            for (const auto& s : soundsByTick[st]) tSounds.push_back(s);
            json tKillfeeds = json::array();
            for (const auto& k : killfeedsByTick[st]) tKillfeeds.push_back(k);
            t["sounds"] = std::move(tSounds);
            t["killfeeds"] = std::move(tKillfeeds);
            consumeAt(t);
        }
    }
    if (!foundTick) return false;
    bool checkpointRecorded = false;
    bool checkpointVerified = false;
    std::string checkpointFailure;
    if (!recordId.empty()) {
        const std::map<int, json> checkpoints = loadCheckpoints(recordId, targetPath);
        auto cp = checkpoints.find((int)tick);
        if (cp != checkpoints.end()) {
            checkpointRecorded = true;
            checkpointVerified = compareCheckpoint(cp->second, recon, checkpointFailure);
        }
    }
    const bool tickVerified = foundTick && checkpointVerified;
    json actors = json::array();
    int n = 0;
    for (const auto& kv : recon.actors) {
        if (n++ >= 8) break;
        actors.push_back({
            {"id", kv.second.value("id", "")},
            {"position", kv.second.value("position", json::array())},
            {"rotation", kv.second.value("rotation", json::array())},
            {"weaponName", kv.second.value("weaponName", "")},
        });
    }
    json entities = json::array();
    n = 0;
    for (const auto& kv : recon.entities) {
        if (n++ >= 8) break;
        entities.push_back({
            {"entityId", kv.second.value("entityId", "")},
            {"kind", kv.second.value("kind", "")},
            {"position", kv.second.value("position", json::array())},
        });
    }
    json hud = json::array();
    for (const auto& kv : recon.hud) hud.push_back(kv.second);
    json fields = {
        {"path", targetPath},
        {"record_id", recordId},
        {"source_hash", hash},
        {"tick", tick},
        {"camera", recon.camera},
        {"actor_count", recon.actors.size()},
        {"actors", actors},
        {"entity_count", recon.entities.size()},
        {"entities", entities},
        {"hud", hud},
        {"audio_event_count", recon.audioCount},
        {"effect_event_count", recon.effectCount},
        {"tick_found", foundTick},
        {"checkpoint_recorded", checkpointRecorded},
        {"checkpoint_verified", checkpointVerified},
        {"checkpoint_failure", checkpointFailure},
        {"tick_verified", tickVerified},
    };
    replayEvent("replay.inspect.sampled", targetPath,
                "reconstructed recorded state at requested source tick", tick, fields);
    if (true) {
        std::printf("[REPLAY INSPECT] path=%s tick=%u actors=%zu entities=%zu hud=%zu audio_events=%llu effects=%llu checkpoint_verified=%d\n",
                    targetPath.c_str(), tick, recon.actors.size(), recon.entities.size(),
                    recon.hud.size(), (unsigned long long)recon.audioCount,
                    (unsigned long long)recon.effectCount, checkpointVerified ? 1 : 0);
    }
    return true;
}

std::string latestRecordingPath() { return latestRecordingPathInternal(); }

std::string activeRecordingPath() {
    auto state = activeState();
    if (!state) return std::string();
    std::lock_guard<std::mutex> lock(state->mutex);
    return state->streamPath;
}

} // namespace ReplayCapture
