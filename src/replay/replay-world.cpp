// 2026-12-16
// C06 non-destructive replay-world editing and independent cameras
// (R-REPLAY-WORLD-01, issue-55a96d192b8b).
#include "replay/replay-world.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <initializer_list>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

#include "camera.h"
#include "config/player-settings.h"
#include "creative/creative-kernel.h"
#include "creative/creative-property.h"
#include "debug/debug-visuals.h"
#include "debug/structured-log.h"
#include "devtools/terminal.h"
#include "lua.h"
#include "lualib.h"
#include "luau/capability-registry.h"
#include "render/dynamic-light.h"
#include "replay/replay-capture.h"
#include "replay/replay.h"
#include "terminal/terminal-state.h"
#include "worldproject/world-project-sha256.h"

namespace ReplayWorld {
namespace {

using json = nlohmann::json;

struct FlyState {
    bool initialized = false;
    glm::vec3 position{0.0f};
    float yaw = -90.0f;
    float pitch = 0.0f;
    float roll = 0.0f;
    float fov = 70.0f;
};

struct ActorRecord {
    std::string id;
    std::string address;
    std::string type;
    int firstTick = -1;
    int lastTick = -1;
};

struct Session {
    bool loaded = false;
    bool playerBound = false;
    std::string projectId;
    std::string replayPath;
    std::string sourceHash;
    std::string recordId;
    std::string sourceKind;
    std::string schemaVersion;
    std::string mapName;
    std::string mapPath;
    uint32_t tickRate = 60;
    uint32_t totalTicks = 0;
    int lastTick = 0;
    double currentTick = 0.0;
    std::string cameraMode = "recorded";
    std::string activeCameraId;
    FlyState fly;
    ReplayClip clip;
    std::vector<ReplayAsset> assets;
    json header = json::object();
    json footer = json::object();
    json unsupportedCategories = json::array();
    json unsupportedDetails = json::array();
    json categoriesPresent = json::array();
    json coverage = json::object();
    std::map<std::string, std::string> actorAddresses;
    std::map<std::string, ActorRecord> actorRecords;
    std::set<std::string> effectTypes;
    std::set<uint64_t> effectEventIds;
    size_t objectCount = 0;
};

std::mutex gMutex;
Session gSession;
std::atomic<uint64_t> gOpCounter{0};

void emitEvent(const char* name, const std::string& correlation,
               const std::string& reason, const json& fields,
               int tick = 0) {
    StructuredLogger::instance().writeEvent(
        StructuredCategory::General, StructuredLevel::Important, name,
        correlation, reason, static_cast<uint32_t>(std::max(0, tick)), fields,
        __FILE__, __LINE__, __func__);
}

std::string nextOpId(const char* prefix) {
    const uint64_t seq = ++gOpCounter;
    const auto now = std::chrono::steady_clock::now().time_since_epoch();
    const uint64_t ms = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(now).count());
    return std::string(prefix) + "-" + std::to_string(ms) + "-" + std::to_string(seq);
}

json vec3Json(const glm::vec3& v) { return json::array({v.x, v.y, v.z}); }
json vec4Json(const glm::vec4& v) { return json::array({v.x, v.y, v.z, v.w}); }

float finiteOr(float value, float fallback) {
    return std::isfinite(value) ? value : fallback;
}

bool jsonVec3(const json& j, glm::vec3& out) {
    if (!j.is_array() || j.size() < 3) return false;
    if (!j[0].is_number() || !j[1].is_number() || !j[2].is_number()) return false;
    out = glm::vec3(j[0].get<float>(), j[1].get<float>(), j[2].get<float>());
    return std::isfinite(out.x) && std::isfinite(out.y) && std::isfinite(out.z);
}

bool jsonVec4(const json& j, glm::vec4& out) {
    if (!j.is_array() || j.size() < 4) return false;
    if (!j[0].is_number() || !j[1].is_number() || !j[2].is_number() || !j[3].is_number())
        return false;
    out = glm::vec4(j[0].get<float>(), j[1].get<float>(), j[2].get<float>(),
                    j[3].get<float>());
    return std::isfinite(out.x) && std::isfinite(out.y) && std::isfinite(out.z) &&
           std::isfinite(out.w);
}

std::string sanitizeAddress(const std::string& prefix, const std::string& raw) {
    std::string out = prefix + ":";
    static const char* hex = "0123456789ABCDEF";
    for (unsigned char c : raw) {
        const bool keep = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                          (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.';
        if (keep) out.push_back(static_cast<char>(c));
        else {
            out.push_back('_');
            out.push_back(hex[(c >> 4) & 0xF]);
            out.push_back(hex[c & 0xF]);
        }
    }
    if (out.size() > 120) {
        const std::string digest = MimitaWorldProject::sha256Hex(raw).substr(0, 12);
        out = out.substr(0, 96) + "_" + digest;
    }
    return out;
}

std::string actorAddress(const std::string& actorId) {
    return sanitizeAddress("actor", actorId);
}
std::string effectAddressForId(uint64_t eventId) {
    return sanitizeAddress("effect", std::to_string(eventId));
}
std::string effectAddressForType(const std::string& type) {
    return sanitizeAddress("effect_type", type);
}

bool readStreamMeta(const std::string& path, json& header, json& footer,
                    std::string& error) {
    header = json::object();
    footer = json::object();
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) { error = "cannot_open_replay"; return false; }
    std::string first;
    if (!std::getline(in, first)) { error = "source_empty"; return false; }
    try { header = json::parse(first); }
    catch (...) { error = "source_corrupt_header"; return false; }
    in.clear();
    in.seekg(0, std::ios::end);
    const std::streamoff endPos = in.tellg();
    if (endPos <= 0) { error = "source_empty"; return false; }
    const std::streamoff chunk = std::min<std::streamoff>(1024 * 1024, endPos);
    in.seekg(endPos - chunk, std::ios::beg);
    std::string tail;
    tail.resize(static_cast<size_t>(chunk));
    in.read(&tail[0], chunk);
    const size_t end = tail.find_last_not_of("\r\n");
    if (end == std::string::npos) { error = "source_corrupt_footer"; return false; }
    const size_t previous = tail.rfind('\n', end);
    const size_t start = previous == std::string::npos ? 0 : previous + 1;
    try { footer = json::parse(tail.substr(start, end - start + 1)); }
    catch (...) { error = "source_corrupt_footer"; return false; }
    return true;
}

bool readBoolValue(const json& v, bool fallback) {
    if (v.is_boolean()) return v.get<bool>();
    if (v.is_number()) return v.get<double>() != 0.0;
    if (v.is_string()) {
        const std::string s = v.get<std::string>();
        return s == "true" || s == "1" || s == "yes" || s == "on";
    }
    return fallback;
}
bool optBool(const json& o, const char* key, bool fallback = false) {
    if (o.is_object() && o.contains(key)) return readBoolValue(o[key], fallback);
    return fallback;
}
double optNumber(const json& o, const char* key, double fallback = 0.0) {
    if (!o.is_object() || !o.contains(key)) return fallback;
    const json& v = o[key];
    if (v.is_number()) return v.get<double>();
    if (v.is_string()) {
        try { return std::stod(v.get<std::string>()); } catch (...) {}
    }
    return fallback;
}
int64_t optInt64(const json& o, const char* key, int64_t fallback = 0) {
    const double d = optNumber(o, key, static_cast<double>(fallback));
    return static_cast<int64_t>(std::llround(d));
}
std::string optString(const json& o, const char* key, const std::string& fallback = "") {
    if (!o.is_object() || !o.contains(key)) return fallback;
    const json& v = o[key];
    if (v.is_string()) return v.get<std::string>();
    if (v.is_number_integer()) return std::to_string(v.get<int64_t>());
    if (v.is_number_unsigned()) return std::to_string(v.get<uint64_t>());
    return fallback;
}
bool allDigits(const std::string& s) {
    return !s.empty() && std::all_of(s.begin(), s.end(), [](unsigned char c) {
        return c >= '0' && c <= '9';
    });
}

// ── C01 / C04 glue ───────────────────────────────────────────────────────────

bool ensureProject(const std::string& projectId, bool createProject,
                   std::string& error) {
    auto& kernel = MimitaCreative::CreativeKernel::instance();
    if (kernel.projectExists(projectId)) {
        const auto opened = kernel.openProject(projectId);
        if (!opened.accepted) {
            error = "project_open_failed:" + opened.reason_code + ":" + opened.reason;
            return false;
        }
        return true;
    }
    if (!createProject) { error = "project_missing"; return false; }
    const auto created = kernel.createProject(
        projectId, "test", "local", projectId, "console", "local", "replay_world");
    if (!created.accepted) {
        error = "project_create_failed:" + created.reason_code + ":" + created.reason;
        return false;
    }
    return true;
}

bool queryState(const std::string& projectId, json& state, uint64_t* revision,
                std::string* contentHash, std::string& error) {
    const auto query = MimitaCreative::CreativeKernel::instance().queryProject(projectId, "main");
    if (!query.found) {
        error = query.error.empty() ? "project-not-found" : query.error;
        return false;
    }
    if (revision) *revision = query.revision;
    if (contentHash) *contentHash = query.content_hash;
    try { state = json::parse(query.state_json); }
    catch (const std::exception& ex) {
        error = std::string("project_state_invalid:") + ex.what();
        return false;
    }
    if (!state.is_object()) state = json::object();
    return true;
}

bool submitOperation(const std::string& projectId, const std::string& type,
                     const std::string& targetObject,
                     const std::string& targetProperty, const json& args,
                     const std::string& author, json* resultOut,
                     std::string& error) {
    auto& kernel = MimitaCreative::CreativeKernel::instance();
    const auto query = kernel.queryProject(projectId, "main");
    if (!query.found) { error = "project-not-found"; return false; }
    MimitaCreative::OperationRequest req;
    req.project_id = projectId;
    req.branch_id = "main";
    req.operation_type = type;
    req.operation_id = nextOpId("rpcw");
    req.author = author.empty() ? "local" : author;
    req.client_id = "console";
    req.session_id = "replay-world";
    req.interface_name = "replay_world";
    req.base_revision = query.revision;
    req.target_object_id = targetObject;
    req.target_property = targetProperty;
    req.args_json = args.dump();
    const auto res = kernel.submit(req);
    if (resultOut) {
        *resultOut = {{"accepted", res.accepted},
                      {"rejected", res.rejected},
                      {"operation_id", res.operation_id},
                      {"operation_type", res.operation_type},
                      {"project_id", projectId},
                      {"revision", res.revision},
                      {"server_seq", res.server_seq},
                      {"reason_code", res.reason_code},
                      {"reason", res.reason},
                      {"content_hash", res.content_hash}};
    }
    if (!res.accepted) {
        error = (res.reason_code.empty() ? std::string("operation-rejected")
                                         : res.reason_code) +
                ": " + res.reason;
        return false;
    }
    return true;
}

const json* findTrack(const json& state, const std::string& target,
                      const std::string& property) {
    if (!state.is_object()) return nullptr;
    const auto props = state.find("properties");
    if (props == state.end() || !props->is_object()) return nullptr;
    const auto it = props->find(MimitaCreative::propertyTrackKey(target, property));
    if (it == props->end() || !it->is_object()) return nullptr;
    return &(*it);
}

bool evaluateTrack(const json& state, const std::string& target,
                   const std::string& property, int64_t timeUs, json& outValue,
                   std::string* error = nullptr) {
    const json* trackJson = findTrack(state, target, property);
    if (!trackJson) return false;
    MimitaCreative::PropertyTrack track;
    std::string parseError;
    if (!MimitaCreative::PropertyTrack::fromJson(*trackJson, track, &parseError)) {
        if (error) *error = "property_track_invalid:" + parseError;
        return false;
    }
    MimitaCreative::CustomInterpolationFn builtin =
        [](const json& from, const json& to, double t, const std::string& id) {
            json value;
            std::string err;
            if (!MimitaCreative::applyValidatedCustomInterpolator(id, from, to, t, value, &err))
                throw std::runtime_error(err);
            return value;
        };
    json value;
    std::string evalError;
    try {
        if (!MimitaCreative::evaluatePropertyTrack(track, timeUs, value, &builtin, &evalError)) {
            if (error) *error = "property_eval_failed:" + evalError;
            return false;
        }
    } catch (const std::exception& ex) {
        if (error) *error = std::string("property_eval_failed:") + ex.what();
        return false;
    }
    outValue = std::move(value);
    return true;
}

bool evaluateAnyTrack(const json& state, const std::string& target,
                      std::initializer_list<const char*> properties,
                      int64_t timeUs, json& outValue,
                      std::string* error = nullptr) {
    for (const char* property : properties) {
        if (findTrack(state, target, property)) {
            return evaluateTrack(state, target, property, timeUs, outValue, error);
        }
    }
    return false;
}

bool anyTrackExists(const json& state, const std::string& target,
                    std::initializer_list<const char*> properties) {
    for (const char* property : properties)
        if (findTrack(state, target, property)) return true;
    return false;
}

bool setTrackKeyframe(const std::string& projectId, const std::string& target,
                      const std::string& property, const std::string& typeName,
                      int64_t timeUs, const json& value,
                      const std::string& interpolation, const std::string& author,
                      json* opResult, std::string& error) {
    json state;
    uint64_t revision = 0;
    if (!queryState(projectId, state, &revision, nullptr, error)) return false;
    if (!findTrack(state, target, property)) {
        json defResult;
        if (!submitOperation(projectId, "property.define", target, property,
                             json{{"type", typeName}}, author, &defResult, error))
            return false;
        if (defResult.contains("revision") && defResult["revision"].is_number_unsigned())
            revision = defResult["revision"].get<uint64_t>();
    }
    // C01's insert+replace filters same-time keyframes only after its duplicate-id
    // check, so use a revision-scoped keyframe id for each replacement write.
    const std::string keyframeId = "kf_" + std::to_string(timeUs) + "_r" +
                                   std::to_string(revision + 1);
    json args = {{"action", "insert"},
                 {"replace", true},
                 {"keyframe_id", keyframeId},
                 {"time_us", timeUs},
                 {"value", value},
                 {"interpolation", interpolation.empty() ? std::string("constant") : interpolation}};
    return submitOperation(projectId, "property.keyframe", target, property, args,
                           author, opResult, error);
}

std::string actorResolvedAddress(const Session& s, const std::string& targetId) {
    const auto it = s.actorAddresses.find(targetId);
    if (it != s.actorAddresses.end()) return it->second;
    if (targetId.rfind("actor:", 0) == 0 || targetId.rfind("effect:", 0) == 0 ||
        targetId.rfind("effect_type:", 0) == 0)
        return targetId;
    if (allDigits(targetId)) return effectAddressForId(std::stoull(targetId));
    return targetId;
}

// ── Camera math (replay-editor -Z forward quaternion convention) ────────────

glm::quat lookAtSafe(const glm::vec3& direction, const glm::vec3& upHint) {
    glm::vec3 front = glm::normalize(direction);
    glm::vec3 up = upHint;
    if (glm::length(up) < 1e-5f || std::abs(glm::dot(front, glm::normalize(up))) > 0.9999f) {
        up = std::abs(front.z) < 0.9f ? glm::vec3(0.0f, 0.0f, 1.0f)
                                       : glm::vec3(0.0f, 1.0f, 0.0f);
    }
    glm::vec3 upN = glm::normalize(up);
    if (std::abs(glm::dot(front, upN)) > 0.9999f) {
        upN = std::abs(front.z) < 0.9f ? glm::vec3(0.0f, 0.0f, 1.0f)
                                       : glm::vec3(0.0f, 1.0f, 0.0f);
    }
    return glm::normalize(glm::quatLookAt(front, upN));
}

glm::quat quatFromYawPitchRoll(float pitchDeg, float rollDeg, float yawDeg) {
    const float yaw = glm::radians(yawDeg);
    const float pitch = glm::radians(pitchDeg);
    const float roll = glm::radians(rollDeg);
    const glm::vec3 front(std::cos(pitch) * std::cos(yaw),
                          std::cos(pitch) * std::sin(yaw),
                          std::sin(pitch));
    glm::quat q = lookAtSafe(front, glm::vec3(0.0f, 0.0f, 1.0f));
    if (std::abs(roll) > 1e-6f) {
        const glm::vec3 upBase = q * glm::vec3(0.0f, 1.0f, 0.0f);
        const glm::vec3 up = glm::normalize(glm::angleAxis(roll, glm::normalize(front)) * upBase);
        q = lookAtSafe(front, up);
    }
    return q;
}

void eulerFromQuat(glm::quat q, float& pitchDeg, float& rollDeg, float& yawDeg,
                   glm::vec3& frontOut, glm::quat& normalized) {
    if (glm::length(q) < 1e-8f) q = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    normalized = glm::normalize(q);
    glm::vec3 front = normalized * glm::vec3(0.0f, 0.0f, -1.0f);
    if (glm::length(front) < 1e-6f) front = glm::vec3(1.0f, 0.0f, 0.0f);
    front = glm::normalize(front);
    frontOut = front;
    yawDeg = finiteOr(glm::degrees(std::atan2(front.y, front.x)), 0.0f);
    pitchDeg = finiteOr(glm::degrees(std::asin(std::clamp(front.z, -1.0f, 1.0f))), 0.0f);
    const glm::quat base = lookAtSafe(front, glm::vec3(0.0f, 0.0f, 1.0f));
    const glm::vec3 upBase = base * glm::vec3(0.0f, 1.0f, 0.0f);
    const glm::vec3 upActual = normalized * glm::vec3(0.0f, 1.0f, 0.0f);
    const float angle = std::acos(std::clamp(glm::dot(upBase, upActual), -1.0f, 1.0f));
    const float sign = glm::dot(glm::cross(upBase, upActual), front) < 0.0f ? -1.0f : 1.0f;
    rollDeg = finiteOr(glm::degrees(angle * sign), 0.0f);
}

glm::quat mixQuat(const glm::quat& a, const glm::quat& b, float t) {
    return glm::normalize(glm::slerp(a, b, std::clamp(t, 0.0f, 1.0f)));
}

ReplayBodyPartState mixBodyPart(const ReplayBodyPartState& a,
                                const ReplayBodyPartState& b, float t) {
    ReplayBodyPartState r = a;
    r.parentPartId = t < 0.5f ? a.parentPartId : b.parentPartId;
    r.position = glm::mix(a.position, b.position, t);
    r.rotation = mixQuat(a.rotation, b.rotation, t);
    r.scale = glm::mix(a.scale, b.scale, t);
    return r;
}

bool buildSourceFrame(const Session& s, double tick, ReplaySceneFrame& out,
                      std::string& error) {
    if (s.clip.sceneFrames.empty()) { error = "replay_empty"; return false; }
    const double clamped = std::clamp(tick, 0.0, static_cast<double>(s.lastTick));
    auto upper = std::lower_bound(
        s.clip.sceneFrames.begin(), s.clip.sceneFrames.end(), clamped,
        [](const ReplaySceneFrame& frame, double t) {
            return static_cast<double>(frame.tick) < t;
        });
    if (upper == s.clip.sceneFrames.begin()) { out = *upper; return true; }
    if (upper == s.clip.sceneFrames.end()) { out = s.clip.sceneFrames.back(); return true; }
    if (std::abs(static_cast<double>(upper->tick) - clamped) < 1e-7) {
        out = *upper;
        return true;
    }
    const ReplaySceneFrame& a = *(upper - 1);
    const ReplaySceneFrame& b = *upper;
    const double span = std::max(1.0, static_cast<double>(b.tick - a.tick));
    const float t = static_cast<float>(std::clamp((clamped - a.tick) / span, 0.0, 1.0));
    out = a;
    out.tick = a.tick;
    out.time = static_cast<float>(clamped / static_cast<double>(std::max<uint32_t>(1, s.tickRate)));
    out.camera.position = glm::mix(a.camera.position, b.camera.position, t);
    out.camera.rotation = glm::mix(a.camera.rotation, b.camera.rotation, t);
    out.camera.fov = glm::mix(a.camera.fov, b.camera.fov, t);
    std::map<std::string, ReplayActorState> merged;
    for (const auto& actor : a.actors) merged[actor.id] = actor;
    for (const auto& actor : b.actors) {
        auto it = merged.find(actor.id);
        if (it == merged.end()) {
            // An actor born on the next source tick appears only after that tick.
            continue;
        }
        ReplayActorState r = it->second;
        r.position = glm::mix(it->second.position, actor.position, t);
        r.rotation = glm::mix(it->second.rotation, actor.rotation, t);
        r.velocity = glm::mix(it->second.velocity, actor.velocity, t);
        r.health = t < 0.5f ? it->second.health : actor.health;
        r.dead = t < 0.5f ? it->second.dead : actor.dead;
        r.weaponName = t < 0.5f ? it->second.weaponName : actor.weaponName;
        for (uint8_t i = 0; i < r.bodyPartCount; ++i) {
            for (uint8_t j = 0; j < actor.bodyPartCount; ++j) {
                if (actor.bodyParts[j].partId == r.bodyParts[i].partId) {
                    r.bodyParts[i] = mixBodyPart(r.bodyParts[i], actor.bodyParts[j], t);
                    break;
                }
            }
        }
        it->second = r;
    }
    out.actors.clear();
    for (auto& kv : merged) out.actors.push_back(kv.second);
    out.effects = a.effects;
    return true;
}

json makeCameraJson(const glm::vec3& position, float pitch, float roll, float yaw,
                    float fov, const glm::quat& normalized, const std::string& source,
                    const std::string& mode, const std::string& cameraId,
                    bool keyframed, const json& tracking = json()) {
    glm::vec3 front = normalized * glm::vec3(0.0f, 0.0f, -1.0f);
    if (glm::length(front) < 1e-6f) front = glm::vec3(1.0f, 0.0f, 0.0f);
    front = glm::normalize(front);
    const json trackObj = tracking.is_object() ? tracking : json{{"enabled", false}};
    json cam = {
        {"mode", mode},
        {"source", source},
        {"camera_id", cameraId},
        {"active_camera_id", cameraId},
        {"keyframed", keyframed},
        {"position", vec3Json(position)},
        {"rotation", json::array({pitch, roll, yaw})},
        {"yaw", yaw},
        {"pitch", pitch},
        {"roll", roll},
        {"fov", fov},
        {"quaternion", json::array({normalized.x, normalized.y, normalized.z, normalized.w})},
        {"front", vec3Json(front)},
        {"pos_x", position.x},
        {"pos_y", position.y},
        {"pos_z", position.z},
        {"front_x", front.x},
        {"front_y", front.y},
        {"front_z", front.z},
        {"tracking", trackObj},
        {"tracked_target_id", trackObj.value("target_id", std::string())},
        {"tracked_target_x", 0.0f},
        {"tracked_target_y", 0.0f},
        {"tracked_target_z", 0.0f},
        {"tracked_target_distance", trackObj.value("distance", 0.0f)},
        {"keyframed_properties", json::array()},
    };
    if (trackObj.contains("target_position") && trackObj["target_position"].is_array() &&
        trackObj["target_position"].size() >= 3) {
        cam["tracked_target_x"] = trackObj["target_position"][0];
        cam["tracked_target_y"] = trackObj["target_position"][1];
        cam["tracked_target_z"] = trackObj["target_position"][2];
    }
    return cam;
}

json evaluateCameraCore(const Session& s, const json& projectState,
                        const std::string& modeIn, const std::string& cameraId,
                        int64_t timeUs, const ReplaySceneFrame& sourceFrame,
                        const std::map<std::string, glm::vec3>& actorPositions,
                        const std::map<std::string, json>& insertedMap,
                        std::string* errorOut = nullptr) {
    std::string mode = modeIn;
    if (mode.empty()) mode = "recorded";
    if (mode == "recorded" || cameraId == "recorded") {
        const auto& c = sourceFrame.camera;
        const float pitch = finiteOr(c.rotation.x, 0.0f);
        const float roll = finiteOr(c.rotation.y, 0.0f);
        const float yaw = finiteOr(c.rotation.z, 0.0f);
        const float fov = finiteOr(c.fov, 70.0f);
        const glm::quat q = quatFromYawPitchRoll(pitch, roll, yaw);
        return makeCameraJson(c.position, pitch, roll, yaw, fov, q, "recorded",
                              "recorded", "recorded", false);
    }
    if (mode == "fly" || cameraId == "fly") {
        const glm::quat q = quatFromYawPitchRoll(s.fly.pitch, s.fly.roll, s.fly.yaw);
        return makeCameraJson(s.fly.position, s.fly.pitch, s.fly.roll, s.fly.yaw,
                              s.fly.fov, q, "fly", "fly", "fly", false);
    }
    const auto objectsIt = projectState.find("objects");
    if (objectsIt == projectState.end() || !objectsIt->is_object() ||
        !objectsIt->contains(cameraId) || !(*objectsIt)[cameraId].is_object() ||
        (*objectsIt)[cameraId].value("type", std::string()) != "camera" ||
        (*objectsIt)[cameraId].value("deleted", false)) {
        if (errorOut) *errorOut = "camera_not_found";
        return json();
    }
    const json& obj = (*objectsIt)[cameraId];
    const json baseProps = obj.contains("properties") && obj["properties"].is_object()
        ? obj["properties"] : json::object();
    glm::vec3 position(0.0f);
    json positionJson = baseProps.value("position", json::array({0.0, 0.0, 0.0}));
    jsonVec3(positionJson, position);
    float fov = baseProps.value("fov", 70.0f);
    float roll = baseProps.value("roll", 0.0f);
    bool haveRollTrack = false;
    float explicitRoll = roll;
    float pitch = 0.0f;
    float yaw = 0.0f;
    bool haveQuat = false;
    glm::quat q(1.0f, 0.0f, 0.0f, 0.0f);
    json tmp;
    if (evaluateAnyTrack(projectState, cameraId,
                         {"transform.position", "position"}, timeUs, tmp) &&
        jsonVec3(tmp, position)) {
        positionJson = tmp;
    }
    if (evaluateAnyTrack(projectState, cameraId,
                         {"transform.rotation", "rotation"}, timeUs, tmp)) {
        if (tmp.is_array() && tmp.size() == 4) {
            glm::vec4 qv;
            if (jsonVec4(tmp, qv)) {
                if (glm::length(glm::vec3(qv.x, qv.y, qv.z)) +
                        std::abs(qv.w) > 1e-8f) {
                    q = glm::normalize(glm::quat(qv.w, qv.x, qv.y, qv.z));
                    haveQuat = true;
                }
            }
        } else if (tmp.is_array() && tmp.size() >= 3) {
            pitch = tmp[0].get<float>();
            roll = tmp[1].get<float>();
            yaw = tmp[2].get<float>();
        }
    } else if (baseProps.contains("rotation") && baseProps["rotation"].is_array() &&
               baseProps["rotation"].size() >= 3) {
        pitch = baseProps["rotation"][0].get<float>();
        roll = baseProps["rotation"][1].get<float>();
        yaw = baseProps["rotation"][2].get<float>();
    }
    if (evaluateTrack(projectState, cameraId, "roll", timeUs, tmp) &&
        tmp.is_number()) {
        explicitRoll = tmp.get<float>();
        haveRollTrack = true;
        roll = explicitRoll;
    }
    if (evaluateTrack(projectState, cameraId, "fov", timeUs, tmp) &&
        tmp.is_number()) {
        fov = glm::clamp(tmp.get<float>(), 1.0f, 179.0f);
    }
    fov = finiteOr(fov, 70.0f);
    glm::vec3 front;
    if (haveQuat) {
        eulerFromQuat(q, pitch, roll, yaw, front, q);
        if (haveRollTrack) {
            roll = explicitRoll;
            q = quatFromYawPitchRoll(pitch, roll, yaw);
            front = glm::normalize(q * glm::vec3(0.0f, 0.0f, -1.0f));
        }
    } else {
        q = quatFromYawPitchRoll(pitch, roll, yaw);
        front = glm::normalize(q * glm::vec3(0.0f, 0.0f, -1.0f));
    }

    json tracking = {{"enabled", false}};
    if (evaluateTrack(projectState, cameraId, "track_target", timeUs, tmp) &&
        tmp.is_string() && !tmp.get<std::string>().empty()) {
        const std::string target = tmp.get<std::string>();
        glm::vec3 offset(0.0f);
        json offsetTmp;
        if (evaluateTrack(projectState, cameraId, "track_offset", timeUs, offsetTmp))
            jsonVec3(offsetTmp, offset);
        bool found = false;
        glm::vec3 targetPos(0.0f);
        const auto actorIt = actorPositions.find(target);
        if (actorIt != actorPositions.end()) {
            targetPos = actorIt->second;
            found = true;
        } else if (const auto insertedIt = insertedMap.find(target);
                   insertedIt != insertedMap.end()) {
            glm::vec3 ip(0.0f);
            if (jsonVec3(insertedIt->second.value("position", json::array()), ip)) {
                targetPos = ip;
                found = true;
            }
        }
        if (found) {
            targetPos += offset;
            const glm::vec3 dir = targetPos - position;
            const float distance = glm::length(dir);
            if (distance > 1e-6f) {
                const glm::vec3 lookFront = glm::normalize(dir);
                glm::quat lookQ = lookAtSafe(lookFront, glm::vec3(0.0f, 0.0f, 1.0f));
                const float trackRoll = haveRollTrack ? explicitRoll : 0.0f;
                if (std::abs(trackRoll) > 1e-6f) {
                    const glm::vec3 upBase = lookQ * glm::vec3(0.0f, 1.0f, 0.0f);
                    const glm::vec3 up = glm::normalize(
                        glm::angleAxis(glm::radians(trackRoll), lookFront) * upBase);
                    lookQ = lookAtSafe(lookFront, up);
                }
                eulerFromQuat(lookQ, pitch, roll, yaw, front, q);
            }
            tracking = {{"enabled", true},
                        {"found", true},
                        {"target_id", target},
                        {"target_position", vec3Json(targetPos)},
                        {"offset", vec3Json(offset)},
                        {"distance", distance}};
        } else {
            tracking = {{"enabled", false}, {"found", false},
                        {"target_id", target}};
        }
    }
    std::vector<std::string> keyframedProps;
    for (const char* p : {"transform.position", "position", "transform.rotation",
                          "rotation", "roll", "fov", "track_target", "track_offset"}) {
        if (findTrack(projectState, cameraId, p)) keyframedProps.push_back(p);
    }
    json cam = makeCameraJson(position, pitch, roll, yaw, fov, q, "independent",
                              "independent", cameraId, !keyframedProps.empty(), tracking);
    cam["keyframed_properties"] = keyframedProps;
    return cam;
}

// ── Inserted objects/lights ─────────────────────────────────────────────────

json color4Json(const json& value, const json& fallback = json::array({1.0, 1.0, 1.0, 1.0})) {
    if (!value.is_array() || value.size() < 3) return fallback;
    if (!value[0].is_number() || !value[1].is_number() || !value[2].is_number()) return fallback;
    json out = {value[0], value[1], value[2], 1.0};
    if (value.size() >= 4 && value[3].is_number()) out[3] = value[3];
    return out;
}

void collectInserted(const Session& s, const json& projectState, int64_t timeUs,
                     json& insertedOut, std::map<std::string, json>& insertedMap) {
    insertedOut = json::array();
    insertedMap.clear();
    (void)s;
    const json objects = projectState.value("objects", json::object());
    if (!objects.is_object()) return;
    for (auto it = objects.begin(); it != objects.end(); ++it) {
        if (!it.value().is_object() || it.value().value("deleted", false)) continue;
        if (it.value().value("type", std::string()) != "world_object") continue;
        const json base = it.value().value("properties", json::object());
        const std::string kind = base.value("kind", std::string("object"));
        if (kind != "light" && kind != "image" && kind != "object") continue;
        const std::string id = it.key();
        json entry = {
            {"id", id},
            {"address", id},
            {"kind", kind},
            {"name", base.value("name", id)},
            {"material", base.value("material", std::string())},
            {"position", base.value("position", json::array({0.0, 0.0, 0.0}))},
            {"size", base.value("size", json::array({1.0, 1.0, 1.0}))},
            {"yaw", base.value("yaw", 0.0f)},
            {"roll", 0.0f},
            {"radius", base.value("radius", kind == "light" ? 5.0f : 1.0f)},
            {"color", json::array({1.0, 1.0, 1.0, 1.0})},
            {"intensity", 1.0f},
            {"fov", 60.0f},
            {"visible", base.value("visible", true)},
            {"enabled", base.value("enabled", true)},
        };
        json tmp;
        if (evaluateTrack(projectState, id, "position", timeUs, tmp) && tmp.is_array())
            entry["position"] = tmp;
        if (evaluateTrack(projectState, id, "rotation", timeUs, tmp) &&
            tmp.is_array() && tmp.size() >= 3) {
            entry["yaw"] = tmp[2];
            entry["roll"] = tmp[1];
        }
        if (evaluateTrack(projectState, id, "yaw", timeUs, tmp) && tmp.is_number())
            entry["yaw"] = tmp;
        if (evaluateTrack(projectState, id, "roll", timeUs, tmp) && tmp.is_number())
            entry["roll"] = tmp;
        if (evaluateTrack(projectState, id, "visible", timeUs, tmp) && tmp.is_boolean())
            entry["visible"] = tmp;
        if (evaluateTrack(projectState, id, "enabled", timeUs, tmp) && tmp.is_boolean())
            entry["enabled"] = tmp;
        if (evaluateTrack(projectState, id, "color", timeUs, tmp))
            entry["color"] = color4Json(tmp);
        if (evaluateTrack(projectState, id, "intensity", timeUs, tmp) && tmp.is_number())
            entry["intensity"] = tmp;
        if (evaluateTrack(projectState, id, "radius", timeUs, tmp) && tmp.is_number())
            entry["radius"] = tmp;
        if (evaluateTrack(projectState, id, "fov", timeUs, tmp) && tmp.is_number())
            entry["fov"] = tmp;
        entry["rotation"] = json::array({0.0, entry["roll"], entry["yaw"]});
        insertedMap[id] = entry;
        insertedOut.push_back(std::move(entry));
    }
}

// ── Core reconstruction ─────────────────────────────────────────────────────

struct Reconstructed {
    json state = json::object();
    ReplaySceneFrame sourceFrame;
    int sourceTick = 0;
    double fractionalTick = 0.0;
    int64_t timeUs = 0;
};

Reconstructed reconstructCore(const Session& s, const json& projectState,
                              double tick, uint64_t revision,
                              const std::string& contentHash,
                              std::string& error) {
    Reconstructed out;
    if (!s.loaded) {
        error = "replay_world_not_loaded";
        out.state = json{{"ok", false}, {"error", error}};
        return out;
    }
    const double clamped = std::clamp(tick, 0.0, static_cast<double>(s.lastTick));
    out.fractionalTick = clamped;
    out.sourceTick = static_cast<int>(std::floor(clamped));
    out.timeUs = static_cast<int64_t>(std::llround(
        clamped * 1000000.0 / static_cast<double>(std::max<uint32_t>(1, s.tickRate))));
    if (!buildSourceFrame(s, clamped, out.sourceFrame, error)) {
        out.state = json{{"ok", false}, {"error", error}};
        return out;
    }
    json actors = json::array();
    int visibleActors = 0;
    int hiddenActors = 0;
    std::map<std::string, glm::vec3> actorPositions;
    for (const ReplayActorState& sourceActor : out.sourceFrame.actors) {
        const std::string address = actorAddress(sourceActor.id);
        bool visible = true;
        float opacity = 1.0f;
        glm::vec3 position = sourceActor.position;
        glm::vec3 rotation = sourceActor.rotation;
        float scale = sourceActor.sizeScale;
        json tmp;
        if (evaluateTrack(projectState, address, "visible", out.timeUs, tmp) &&
            tmp.is_boolean())
            visible = tmp.get<bool>();
        if (evaluateTrack(projectState, address, "opacity", out.timeUs, tmp) &&
            tmp.is_number())
            opacity = glm::clamp(tmp.get<float>(), 0.0f, 1.0f);
        if (evaluateTrack(projectState, address, "position", out.timeUs, tmp) &&
            jsonVec3(tmp, position)) {}
        if (evaluateTrack(projectState, address, "rotation", out.timeUs, tmp) &&
            tmp.is_array() && tmp.size() >= 3) {
            rotation = glm::vec3(tmp[0].get<float>(), tmp[1].get<float>(),
                                 tmp[2].get<float>());
        }
        if (evaluateTrack(projectState, address, "scale", out.timeUs, tmp) &&
            tmp.is_number())
            scale = std::max(0.01f, tmp.get<float>());
        if (visible && opacity <= 0.001f) visible = false;
        if (visible) ++visibleActors; else ++hiddenActors;
        actorPositions[sourceActor.id] = position;
        actorPositions[address] = position;
        bool overridden = false;
        for (const char* prop : {"visible", "opacity", "position", "rotation", "scale"}) {
            if (findTrack(projectState, address, prop)) { overridden = true; break; }
        }
        json actor = {
            {"id", sourceActor.id},
            {"address", address},
            {"type", sourceActor.type},
            {"weapon", sourceActor.weaponName},
            {"position", vec3Json(position)},
            {"rotation", vec3Json(rotation)},
            {"opacity", opacity},
            {"scale", scale},
            {"visible", visible},
            {"health", sourceActor.health},
            {"dead", sourceActor.dead},
            {"overridden", overridden},
        };
        actors.push_back(std::move(actor));
    }
    json effects = json::array();
    int visibleEffects = 0;
    int hiddenEffects = 0;
    for (const ReplayEffectEvent& fx : out.sourceFrame.effects) {
        const std::string eventAddr = fx.eventId != 0
            ? effectAddressForId(fx.eventId) : std::string();
        const std::string typeAddr = effectAddressForType(fx.type);
        bool visible = true;
        json tmp;
        if (!eventAddr.empty() &&
            evaluateTrack(projectState, eventAddr, "visible", out.timeUs, tmp) &&
            tmp.is_boolean())
            visible = tmp.get<bool>();
        if (evaluateTrack(projectState, typeAddr, "visible", out.timeUs, tmp) &&
            tmp.is_boolean())
            visible = visible && tmp.get<bool>();
        if (visible) ++visibleEffects; else ++hiddenEffects;
        json effect = {
            {"event_id", fx.eventId},
            {"address", eventAddr.empty() ? typeAddr : eventAddr},
            {"type_address", typeAddr},
            {"type", fx.type},
            {"label", fx.label},
            {"position", vec3Json(fx.position)},
            {"visible", visible},
        };
        effects.push_back(std::move(effect));
    }
    json inserted = json::array();
    std::map<std::string, json> insertedMap;
    collectInserted(s, projectState, out.timeUs, inserted, insertedMap);

    const std::string mode = s.cameraMode.empty() ? std::string("recorded") : s.cameraMode;
    const std::string camId = mode == "independent" ? s.activeCameraId
                              : (mode == "fly" ? std::string("fly") : std::string("recorded"));
    json cameraState = evaluateCameraCore(s, projectState, mode, camId, out.timeUs,
                                          out.sourceFrame, actorPositions,
                                          insertedMap, nullptr);
    if (cameraState.is_null()) {
        emitEvent("replay.world.camera.evaluation_failed", s.projectId,
                  "active camera could not be evaluated",
                  {{"error", "camera_not_found"}, {"camera_id", camId}});
        const auto& c = out.sourceFrame.camera;
        const glm::quat q = quatFromYawPitchRoll(c.rotation.x, c.rotation.y, c.rotation.z);
        cameraState = makeCameraJson(c.position, c.rotation.x, c.rotation.y,
                                     c.rotation.z, c.fov, q, "recorded",
                                     "recorded", "recorded", false);
    }
    size_t overrideCount = 0;
    if (projectState.contains("properties") && projectState["properties"].is_object())
        overrideCount = projectState["properties"].size();

    json state = {
        {"ok", true},
        {"project_id", s.projectId},
        {"replay_path", s.replayPath},
        {"source_hash", s.sourceHash},
        {"record_id", s.recordId},
        {"source_kind", s.sourceKind},
        {"schema_version", s.schemaVersion},
        {"map_name", s.mapName},
        {"map_path", s.mapPath},
        {"tick_rate", s.tickRate},
        {"total_ticks", s.totalTicks},
        {"source_tick", out.sourceTick},
        {"fractional_tick", out.fractionalTick},
        {"time_us", out.timeUs},
        {"revision", revision},
        {"content_hash", contentHash},
        {"camera", cameraState},
        {"camera_mode", cameraState.value("mode", std::string())},
        {"camera_source", cameraState.value("source", std::string())},
        {"active_camera_id", cameraState.value("camera_id", std::string())},
        {"camera_pos_x", cameraState.value("pos_x", 0.0f)},
        {"camera_pos_y", cameraState.value("pos_y", 0.0f)},
        {"camera_pos_z", cameraState.value("pos_z", 0.0f)},
        {"camera_pitch", cameraState.value("pitch", 0.0f)},
        {"camera_roll", cameraState.value("roll", 0.0f)},
        {"camera_yaw", cameraState.value("yaw", 0.0f)},
        {"camera_fov", cameraState.value("fov", 70.0f)},
        {"camera_front_x", cameraState.value("front_x", 0.0f)},
        {"camera_front_y", cameraState.value("front_y", 1.0f)},
        {"camera_front_z", cameraState.value("front_z", 0.0f)},
        {"camera_quat_x", cameraState["quaternion"][0]},
        {"camera_quat_y", cameraState["quaternion"][1]},
        {"camera_quat_z", cameraState["quaternion"][2]},
        {"camera_quat_w", cameraState["quaternion"][3]},
        {"camera_keyframed", cameraState.value("keyframed", false)},
        {"tracked_target_id", cameraState.value("tracked_target_id", std::string())},
        {"tracked_target_x", cameraState.value("tracked_target_x", 0.0f)},
        {"tracked_target_y", cameraState.value("tracked_target_y", 0.0f)},
        {"tracked_target_z", cameraState.value("tracked_target_z", 0.0f)},
        {"tracked_target_distance", cameraState.value("tracked_target_distance", 0.0f)},
        {"actors", actors},
        {"actor_count", actors.size()},
        {"visible_actor_count", visibleActors},
        {"hidden_actor_count", hiddenActors},
        {"effects", effects},
        {"effect_count", effects.size()},
        {"visible_effect_count", visibleEffects},
        {"hidden_effect_count", hiddenEffects},
        {"inserted", inserted},
        {"inserted_count", inserted.size()},
        {"override_count", overrideCount},
        {"unsupported_categories", s.unsupportedCategories},
        {"unsupported_details", s.unsupportedDetails},
        {"categories_present", s.categoriesPresent},
        {"coverage", s.coverage},
        {"source_record_id", s.recordId},
        {"stable_actor_ids", s.actorRecords.size()},
        {"identity_count", s.objectCount},
        {"immutable_source", true},
        {"live_session_mutated", false},
    };
    if (!actors.empty()) {
        const json& a = actors.front();
        state["primary_actor_id"] = a.value("id", std::string());
        state["primary_actor_address"] = a.value("address", std::string());
        state["primary_actor_visible"] = a.value("visible", true);
        state["primary_actor_opacity"] = a.value("opacity", 1.0f);
        state["primary_actor_scale"] = a.value("scale", 1.0f);
        if (a.contains("position") && a["position"].is_array() && a["position"].size() >= 3) {
            state["primary_actor_x"] = a["position"][0];
            state["primary_actor_y"] = a["position"][1];
            state["primary_actor_z"] = a["position"][2];
        }
    }
    state["state_hash"] = MimitaWorldProject::sha256Hex(state.dump());
    out.state = std::move(state);
    return out;
}

json mergeStateResult(const Reconstructed& rec, const json& extra = json::object()) {
    json out = rec.state;
    if (extra.is_object())
        for (auto it = extra.begin(); it != extra.end(); ++it) out[it.key()] = it.value();
    return out;
}

void refreshInventory(Session& s) {
    s.actorAddresses.clear();
    s.actorRecords.clear();
    s.effectTypes.clear();
    s.effectEventIds.clear();
    for (const auto& frame : s.clip.sceneFrames) {
        for (const auto& actor : frame.actors) {
            if (actor.id.empty()) continue;
            ActorRecord& rec = s.actorRecords[actor.id];
            rec.id = actor.id;
            rec.address = actorAddress(actor.id);
            if (rec.firstTick < 0) rec.firstTick = frame.tick;
            rec.lastTick = frame.tick;
            if (!actor.type.empty()) rec.type = actor.type;
            s.actorAddresses[actor.id] = rec.address;
        }
        for (const auto& fx : frame.effects) {
            if (!fx.type.empty()) s.effectTypes.insert(fx.type);
            if (fx.eventId != 0) s.effectEventIds.insert(fx.eventId);
        }
    }
    s.objectCount = s.actorRecords.size() + s.effectTypes.size() + s.effectEventIds.size();
}

bool loadClipSource(Session& s, const std::string& replayPath,
                    std::string& sourceHash, std::string& error) {
    if (replayPath.empty()) { error = "replay_path required"; return false; }
    std::string reason;
    if (!ReplayCapture::validateSourceBeforeLoad(replayPath, nullptr, &reason, &sourceHash)) {
        ReplayCapture::emitSourceRejected(replayPath, reason, "", "", "replay-world");
        error = "source_rejected:" + reason;
        return false;
    }
    ReplayClip clip;
    std::vector<ReplayAsset> assets;
    std::string mapPath;
    std::string loadError;
    if (!ReplayCapture::loadStreamClip(replayPath, clip, &assets, &mapPath, &loadError)) {
        error = "load_failed:" + loadError;
        return false;
    }
    if (clip.sceneFrames.empty()) { error = "replay_empty"; return false; }
    json header, footer;
    std::string metaError;
    if (!readStreamMeta(replayPath, header, footer, metaError)) {
        error = "metadata_failed:" + metaError;
        return false;
    }
    s.loaded = true;
    s.playerBound = false;
    s.replayPath = replayPath;
    s.sourceHash = sourceHash;
    s.recordId = header.value("record_id", footer.value("record_id", std::string()));
    s.sourceKind = header.value("source_kind", footer.value("source_kind", std::string("gameplay")));
    s.schemaVersion = std::to_string(header.value("schema_version", 0));
    s.mapName = header.value("map_name", std::string(clip.header.mapName));
    s.mapPath = mapPath;
    s.tickRate = header.value("tick_rate", clip.header.tickRate);
    if (s.tickRate == 0) s.tickRate = 60;
    s.clip = std::move(clip);
    s.assets = std::move(assets);
    s.totalTicks = footer.value("total_ticks", static_cast<uint32_t>(s.clip.sceneFrames.size()));
    s.lastTick = s.clip.sceneFrames.back().tick;
    s.currentTick = static_cast<double>(s.clip.sceneFrames.front().tick);
    s.cameraMode = "recorded";
    s.activeCameraId.clear();
    s.fly = FlyState{};
    s.header = header;
    s.footer = footer;
    s.unsupportedCategories = footer.value("categories_unsupported", json::array());
    json details = footer.value("categories_unsupported_details", json::array());
    if (details.empty()) details = footer.value("unsupported_details", json::array());
    s.unsupportedDetails = details.is_array() ? details : json::array();
    s.categoriesPresent = footer.value("categories_present", json::array());
    s.coverage = footer.value("coverage", json::object());
    refreshInventory(s);
    return true;
}

bool bindReplayPlayer(Session& s, std::string& error) {
    (void)error;
    if (s.clip.sceneFrames.empty()) return false;
    if (!REPLAY_PLAYER.loadClip(s.clip)) return false;
    REPLAY_PLAYER.beginPlayback();
    REPLAY_PLAYER.seekToTick(static_cast<uint32_t>(std::max(0.0, std::floor(s.currentTick))));
    REPLAY_PLAYER.pause();
    s.playerBound = true;
    return true;
}

void syncBoundPlayer(const Session& s) {
    if (!s.playerBound) return;
    const uint32_t tick = static_cast<uint32_t>(std::max(0.0, std::floor(s.currentTick)));
    REPLAY_PLAYER.seekToTick(tick);
    REPLAY_PLAYER.pause();
}

Reconstructed reconstructInternal(double tick, bool emitError) {
    Reconstructed out;
    std::string error;
    json state;
    uint64_t revision = 0;
    std::string contentHash;
    if (!gSession.loaded) {
        error = "replay_world_not_loaded";
        out.state = json{{"ok", false}, {"error", error}};
        return out;
    }
    if (!queryState(gSession.projectId, state, &revision, &contentHash, error)) {
        out.state = json{{"ok", false}, {"error", error}};
        return out;
    }
    out = reconstructCore(gSession, state, tick, revision, contentHash, error);
    if (!out.state.value("ok", false) && emitError) {
        emitEvent("replay.world.reconstruction.failed", gSession.projectId,
                  error, {{"error", error}, {"source_hash", gSession.sourceHash}});
    }
    return out;
}

void closeUnlocked() {
    if (gSession.playerBound) {
        REPLAY_PLAYER.stopPlayback();
    }
    gSession = Session{};
}

bool seekImpl(double tick, const std::string& action, json& result,
              std::string& error) {
    if (!gSession.loaded) { error = "replay_world_not_loaded"; return false; }
    const double previous = gSession.currentTick;
    const double target = std::clamp(tick, 0.0, static_cast<double>(gSession.lastTick));
    gSession.currentTick = target;
    syncBoundPlayer(gSession);
    const Reconstructed rec = reconstructInternal(target, true);
    if (!rec.state.value("ok", false)) {
        error = rec.state.value("error", std::string("reconstruct_failed"));
        return false;
    }
    const std::string direction = target < previous - 1e-9 ? "backward"
                                : (target > previous + 1e-9 ? "forward" : "hold");
    emitEvent("replay.world.seeked", gSession.projectId,
              "replay-world random-access seek/scrub completed",
              {{"project_id", gSession.projectId},
               {"replay_path", gSession.replayPath},
               {"source_hash", gSession.sourceHash},
               {"action", action},
               {"from_tick", previous},
               {"to_tick", target},
               {"source_tick", rec.sourceTick},
               {"fractional_tick", rec.fractionalTick},
               {"time_us", rec.timeUs},
               {"direction", direction},
               {"delta_ticks", target - previous},
               {"camera_mode", rec.state.value("camera_mode", std::string())},
               {"camera_pos_x", rec.state.value("camera_pos_x", 0.0f)},
               {"camera_pos_y", rec.state.value("camera_pos_y", 0.0f)},
               {"camera_pos_z", rec.state.value("camera_pos_z", 0.0f)},
               {"camera_fov", rec.state.value("camera_fov", 70.0f)}},
              rec.sourceTick);
    emitEvent("replay.world.state.reconstructed", gSession.projectId,
              "reconstructed recorded world state at requested source tick/fractional time",
              rec.state, rec.sourceTick);
    result = mergeStateResult(rec, {{"action", action}, {"direction", direction}});
    return true;
}

bool jsonFieldEquals(const json& want, const json& got) {
    if (want.is_number() && got.is_number()) {
        const double tolerance = std::max(1e-4, std::abs(want.get<double>()) * 1e-5);
        return std::abs(want.get<double>() - got.get<double>()) <= tolerance;
    }
    return want == got;
}

std::string jsonTypeForProperty(const std::string& property) {
    if (property == "visible" || property == "enabled" || property == "tracking_enabled")
        return "boolean";
    if (property == "position" || property == "transform.position" ||
        property == "track_offset")
        return "position";
    if (property == "transform.rotation") return "rotation";
    if (property == "rotation") return "vector3";
    if (property == "color") return "color";
    if (property == "track_target" || property == "name") return "string";
    return "scalar";
}

std::string normalizeCameraProperty(const std::string& property) {
    if (property == "position" || property == "transform.position")
        return "transform.position";
    if (property == "rotation" || property == "transform.rotation")
        return "transform.rotation";
    return property;
}

bool validateOverrideValue(const std::string& property, const json& value,
                           std::string& error) {
    if (property == "visible" || property == "enabled") {
        if (!value.is_boolean()) { error = property + " requires boolean"; return false; }
    } else if (property == "position" || property == "track_offset") {
        glm::vec3 v;
        if (!jsonVec3(value, v)) { error = property + " requires [x,y,z]"; return false; }
    } else if (property == "rotation") {
        if (!value.is_array() || value.size() < 3 || !value[0].is_number() ||
            !value[1].is_number() || !value[2].is_number()) {
            error = "rotation requires [pitch,roll,yaw]"; return false;
        }
    } else if (property == "opacity" || property == "scale" || property == "intensity" ||
               property == "radius" || property == "fov" || property == "yaw" ||
               property == "roll") {
        if (!value.is_number() || !std::isfinite(value.get<double>())) {
            error = property + " requires finite number"; return false;
        }
    } else if (property == "color") {
        if (!value.is_array() || value.size() < 3 || !value[0].is_number() ||
            !value[1].is_number() || !value[2].is_number()) {
            error = "color requires [r,g,b] or [r,g,b,a]"; return false;
        }
    }
    return true;
}

bool trackExistsForCamera(const json& state, const std::string& cameraId,
                          const std::string& property) {
    const std::string norm = normalizeCameraProperty(property);
    if (norm == "transform.position")
        return anyTrackExists(state, cameraId, {"transform.position", "position"});
    if (norm == "transform.rotation")
        return anyTrackExists(state, cameraId, {"transform.rotation", "rotation"});
    return findTrack(state, cameraId, property) != nullptr;
}

} // namespace

// ── Public session API ──────────────────────────────────────────────────────

bool open(const std::string& projectId, const std::string& replayPath,
          bool createProject, json& result, std::string& error) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (projectId.empty() || replayPath.empty()) {
        error = "project_id and replay_path are required";
        return false;
    }
    Session fresh;
    fresh.projectId = projectId;
    std::string sourceHash;
    if (!loadClipSource(fresh, replayPath, sourceHash, error)) {
        emitEvent("replay.world.open.rejected", projectId,
                  "recorded source failed validation",
                  {{"replay_path", replayPath}, {"reason", error}});
        return false;
    }
    if (!ensureProject(projectId, createProject, error)) {
        emitEvent("replay.world.open.rejected", projectId,
                  "creative project open/create failed",
                  {{"replay_path", replayPath}, {"reason", error}});
        return false;
    }
    json projectState;
    uint64_t revision = 0;
    std::string contentHash;
    if (!queryState(projectId, projectState, &revision, &contentHash, error)) return false;
    closeUnlocked();
    fresh.playerBound = false;
    gSession = std::move(fresh);
    bindReplayPlayer(gSession, error);
    const Reconstructed rec = reconstructInternal(gSession.currentTick, false);
    result = rec.state;
    result["creative_revision"] = revision;
    result["creative_content_hash"] = contentHash;
    emitEvent("replay.world.opened", projectId,
              "loaded verified recorded world into non-destructive editor session",
              {{"project_id", projectId},
               {"replay_path", replayPath},
               {"source_hash", sourceHash},
               {"record_id", gSession.recordId},
               {"source_kind", gSession.sourceKind},
               {"schema_version", gSession.schemaVersion},
               {"map_name", gSession.mapName},
               {"map_path", gSession.mapPath},
               {"tick_rate", gSession.tickRate},
               {"total_ticks", gSession.totalTicks},
               {"scene_frames", gSession.clip.sceneFrames.size()},
               {"stable_actor_ids", gSession.actorRecords.size()},
               {"identity_count", gSession.objectCount},
               {"unsupported_categories", gSession.unsupportedCategories},
               {"unsupported_details", gSession.unsupportedDetails},
               {"creative_revision", revision},
               {"creative_content_hash", contentHash},
               {"immutable_source", true}});
    return true;
}

void close() {
    std::lock_guard<std::mutex> lock(gMutex);
    closeUnlocked();
    emitEvent("replay.world.closed", "", "replay-world session closed", 
              {{"source_immutable", true}});
}

bool isLoaded() {
    std::lock_guard<std::mutex> lock(gMutex);
    return gSession.loaded;
}
std::string projectId() {
    std::lock_guard<std::mutex> lock(gMutex);
    return gSession.projectId;
}
std::string replayPath() {
    std::lock_guard<std::mutex> lock(gMutex);
    return gSession.replayPath;
}
std::string sourceHash() {
    std::lock_guard<std::mutex> lock(gMutex);
    return gSession.sourceHash;
}
uint32_t tickRate() {
    std::lock_guard<std::mutex> lock(gMutex);
    return gSession.tickRate;
}
uint32_t totalTicks() {
    std::lock_guard<std::mutex> lock(gMutex);
    return gSession.totalTicks;
}
double currentTick() {
    std::lock_guard<std::mutex> lock(gMutex);
    return gSession.currentTick;
}
std::string cameraMode() {
    std::lock_guard<std::mutex> lock(gMutex);
    return gSession.cameraMode;
}
std::string activeCameraId() {
    std::lock_guard<std::mutex> lock(gMutex);
    return gSession.activeCameraId;
}

json statusJson() {
    std::lock_guard<std::mutex> lock(gMutex);
    json out = {
        {"version", kVersion},
        {"loaded", gSession.loaded},
        {"project_id", gSession.projectId},
        {"replay_path", gSession.replayPath},
        {"source_hash", gSession.sourceHash},
        {"record_id", gSession.recordId},
        {"source_kind", gSession.sourceKind},
        {"schema_version", gSession.schemaVersion},
        {"map_name", gSession.mapName},
        {"map_path", gSession.mapPath},
        {"tick_rate", gSession.tickRate},
        {"total_ticks", gSession.totalTicks},
        {"last_tick", gSession.lastTick},
        {"current_tick", gSession.currentTick},
        {"camera_mode", gSession.cameraMode},
        {"active_camera_id", gSession.activeCameraId},
        {"stable_actor_ids", gSession.actorRecords.size()},
        {"identity_count", gSession.objectCount},
        {"unsupported_categories", gSession.unsupportedCategories},
        {"unsupported_details", gSession.unsupportedDetails},
        {"categories_present", gSession.categoriesPresent},
        {"coverage", gSession.coverage},
        {"player_bound", gSession.playerBound},
    };
    return out;
}

json objectsJson() {
    std::lock_guard<std::mutex> lock(gMutex);
    if (!gSession.loaded) return {{"loaded", false}, {"objects", json::array()}};
    json objects = json::array();
    for (const auto& kv : gSession.actorRecords) {
        const ActorRecord& rec = kv.second;
        objects.push_back({{"id", rec.id},
                           {"address", rec.address},
                           {"kind", "actor"},
                           {"type", rec.type},
                           {"first_tick", rec.firstTick},
                           {"last_tick", rec.lastTick}});
    }
    for (const auto& type : gSession.effectTypes) {
        objects.push_back({{"id", "type:" + type},
                           {"address", effectAddressForType(type)},
                           {"kind", "effect_type"},
                           {"type", "effect"},
                           {"name", type}});
    }
    if (!gSession.projectId.empty()) {
        std::string error;
        json projectState;
        if (queryState(gSession.projectId, projectState, nullptr, nullptr, error)) {
            const json objs = projectState.value("objects", json::object());
            if (objs.is_object()) {
                for (auto it = objs.begin(); it != objs.end(); ++it) {
                    if (!it.value().is_object() || it.value().value("deleted", false)) continue;
                    const std::string type = it.value().value("type", std::string());
                    if (type == "world_object" || type == "camera") {
                        const json base = it.value().value("properties", json::object());
                        objects.push_back({
                            {"id", it.key()},
                            {"address", it.key()},
                            {"kind", type == "camera" ? "camera" : base.value("kind", std::string("object"))},
                            {"type", type},
                            {"name", base.value("name", it.key())},
                        });
                    }
                }
            }
        }
    }
    emitEvent("replay.world.objects.listed", gSession.projectId,
              "listed stable recorded object identities and inserted objects/cameras",
              {{"project_id", gSession.projectId},
               {"source_hash", gSession.sourceHash},
               {"stable_actor_ids", gSession.actorRecords.size()},
               {"object_count", objects.size()},
               {"objects", objects}});
    return {{"loaded", true},
            {"project_id", gSession.projectId},
            {"replay_path", gSession.replayPath},
            {"source_hash", gSession.sourceHash},
            {"object_count", objects.size()},
            {"objects", objects}};
}

bool seekTick(double tick, json& result, std::string& error, const char* action) {
    std::lock_guard<std::mutex> lock(gMutex);
    return seekImpl(tick, (action && *action) ? action : "seek", result, error);
}

bool scrub(double deltaTicks, json& result, std::string& error) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (!gSession.loaded) { error = "replay_world_not_loaded"; return false; }
    return seekImpl(gSession.currentTick + deltaTicks, "scrub", result, error);
}

void syncPlaybackTick(double tick) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (!gSession.loaded) return;
    gSession.currentTick = std::clamp(tick, 0.0, static_cast<double>(gSession.lastTick));
}

json reconstructAt(double tick, std::string* error) {
    std::lock_guard<std::mutex> lock(gMutex);
    const Reconstructed rec = reconstructInternal(tick, true);
    if (!rec.state.value("ok", false) && error)
        *error = rec.state.value("error", std::string("reconstruct_failed"));
    return rec.state;
}

bool reconstructSource(const std::string& replayPath, double tick,
                       const std::string& projectId, json& result,
                       std::string& error) {
    Session local;
    std::string sourceHash;
    if (!loadClipSource(local, replayPath, sourceHash, error)) {
        emitEvent("replay.world.reconstruct_source.rejected", projectId,
                  "offline source reconstruction rejected",
                  {{"replay_path", replayPath}, {"reason", error}});
        return false;
    }
    json projectState = json::object();
    uint64_t revision = 0;
    std::string contentHash;
    if (!projectId.empty()) {
        auto& kernel = MimitaCreative::CreativeKernel::instance();
        if (kernel.projectExists(projectId)) {
            if (!queryState(projectId, projectState, &revision, &contentHash, error)) {
                emitEvent("replay.world.reconstruct_source.rejected", projectId,
                          "offline project state query failed",
                          {{"replay_path", replayPath}, {"reason", error}});
                return false;
            }
        }
    }
    local.projectId = projectId;
    const Reconstructed rec = reconstructCore(local, projectState, tick, revision,
                                              contentHash, error);
    if (!rec.state.value("ok", false)) return false;
    result = rec.state;
    result["offline"] = true;
    result["live_session_mutated"] = false;
    emitEvent("replay.world.state.reconstructed", projectId,
              "offline verified source reconstruction at requested source time",
              result, rec.sourceTick);
    return true;
}

bool compareAt(double tick, const json& expected, json& result, std::string& error) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (!gSession.loaded) { error = "replay_world_not_loaded"; return false; }
    if (!expected.is_object()) { error = "expected must be an object"; return false; }
    const double target = std::clamp(tick, 0.0, static_cast<double>(gSession.lastTick));
    const Reconstructed rec = reconstructInternal(target, true);
    if (!rec.state.value("ok", false)) {
        error = rec.state.value("error", std::string("reconstruct_failed"));
        return false;
    }
    const json& actualState = rec.state;
    json actual = json::object();
    json exp = json::object();
    json mismatches = json::array();
    int compared = 0;
    int mismatchCount = 0;
    for (auto it = expected.begin(); it != expected.end(); ++it) {
        const std::string& key = it.key();
        const json& want = it.value();
        json got = actualState.contains(key) ? actualState[key] : json();
        exp[key] = want;
        actual[key] = got;
        ++compared;
        if (!jsonFieldEquals(want, got)) {
            ++mismatchCount;
            mismatches.push_back({{"field", key}, {"expected", want}, {"actual", got}});
        }
    }
    json fields = {
        {"project_id", gSession.projectId},
        {"replay_path", gSession.replayPath},
        {"source_hash", gSession.sourceHash},
        {"source_tick", rec.sourceTick},
        {"fractional_tick", rec.fractionalTick},
        {"time_us", rec.timeUs},
        {"match", mismatchCount == 0},
        {"mismatch_count", mismatchCount},
        {"compared_count", compared},
        {"expected", exp},
        {"actual", actual},
        {"mismatches", mismatches},
        {"state_hash", actualState.value("state_hash", std::string())},
        {"camera_mode", actualState.value("camera_mode", std::string())},
        {"camera_pos_x", actualState.value("camera_pos_x", 0.0f)},
        {"camera_pos_y", actualState.value("camera_pos_y", 0.0f)},
        {"camera_pos_z", actualState.value("camera_pos_z", 0.0f)},
        {"camera_fov", actualState.value("camera_fov", 70.0f)},
        {"active_camera_id", actualState.value("active_camera_id", std::string())},
        {"camera_yaw", actualState.value("camera_yaw", 0.0f)},
        {"camera_pitch", actualState.value("camera_pitch", 0.0f)},
        {"camera_roll", actualState.value("camera_roll", 0.0f)},
        {"camera_quat_x", actualState.value("camera_quat_x", 0.0f)},
        {"camera_quat_y", actualState.value("camera_quat_y", 0.0f)},
        {"camera_quat_z", actualState.value("camera_quat_z", 0.0f)},
        {"camera_quat_w", actualState.value("camera_quat_w", 1.0f)},
        {"visible_actor_count", actualState.value("visible_actor_count", 0)},
        {"hidden_actor_count", actualState.value("hidden_actor_count", 0)},
        {"actor_count", actualState.value("actor_count", 0)},
        {"effect_count", actualState.value("effect_count", 0)},
        {"visible_effect_count", actualState.value("visible_effect_count", 0)},
        {"hidden_effect_count", actualState.value("hidden_effect_count", 0)},
        {"inserted_count", actualState.value("inserted_count", 0)},
        {"override_count", actualState.value("override_count", 0)},
        {"tracked_target_id", actualState.value("tracked_target_id", std::string())},
        {"primary_actor_id", actualState.value("primary_actor_id", std::string())},
        {"primary_actor_visible", actualState.value("primary_actor_visible", true)},
        {"primary_actor_opacity", actualState.value("primary_actor_opacity", 1.0f)},
        {"primary_actor_scale", actualState.value("primary_actor_scale", 1.0f)},
        {"primary_actor_x", actualState.value("primary_actor_x", 0.0f)},
        {"primary_actor_y", actualState.value("primary_actor_y", 0.0f)},
        {"primary_actor_z", actualState.value("primary_actor_z", 0.0f)},
    };
    emitEvent("replay.world.state.compared", gSession.projectId,
              "compared expected versus reconstructed world state at source time",
              fields, rec.sourceTick);
    result = mergeStateResult(rec, {{"match", mismatchCount == 0},
                                    {"mismatch_count", mismatchCount},
                                    {"compared_count", compared},
                                    {"expected", exp},
                                    {"actual", actual},
                                    {"mismatches", mismatches}});
    return mismatchCount == 0;
}

bool setOverride(const std::string& targetId, const std::string& property,
                 const json& value, const std::string& interpolation,
                 const std::string& author, json& result, std::string& error) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (!gSession.loaded) { error = "replay_world_not_loaded"; return false; }
    if (targetId.empty() || property.empty()) {
        error = "target and property required";
        return false;
    }
    const std::string address = actorResolvedAddress(gSession, targetId);
    json projectState;
    if (!queryState(gSession.projectId, projectState, nullptr, nullptr, error))
        return false;
    bool knownTarget = false;
    if (address.rfind("actor:", 0) == 0) {
        for (const auto& kv : gSession.actorRecords) {
            if (kv.second.address == address) { knownTarget = true; break; }
        }
    } else if (address.rfind("effect:", 0) == 0) {
        for (uint64_t id : gSession.effectEventIds) {
            if (effectAddressForId(id) == address) { knownTarget = true; break; }
        }
        if (!knownTarget && allDigits(targetId)) {
            try {
                knownTarget = gSession.effectEventIds.count(std::stoull(targetId)) != 0;
            } catch (...) {}
        }
    } else if (address.rfind("effect_type:", 0) == 0) {
        for (const auto& type : gSession.effectTypes) {
            if (effectAddressForType(type) == address) { knownTarget = true; break; }
        }
    } else {
        const json objects = projectState.value("objects", json::object());
        knownTarget = objects.is_object() && objects.contains(targetId) &&
            objects[targetId].is_object() &&
            !objects[targetId].value("deleted", false);
    }
    if (!knownTarget) {
        error = "unknown target: " + targetId;
        emitEvent("replay.world.override.rejected", gSession.projectId,
                  "non-destructive override rejected",
                  {{"project_id", gSession.projectId},
                   {"source_hash", gSession.sourceHash},
                   {"target", targetId}, {"address", address},
                   {"property", property}, {"reason", error}});
        return false;
    }
    if (!validateOverrideValue(property, value, error)) {
        emitEvent("replay.world.override.rejected", gSession.projectId,
                  "non-destructive override rejected",
                  {{"project_id", gSession.projectId},
                   {"source_hash", gSession.sourceHash},
                   {"target", targetId}, {"address", address},
                   {"property", property}, {"reason", error}});
        return false;
    }
    const std::string typeName = jsonTypeForProperty(property);
    json opRes;
    if (!setTrackKeyframe(gSession.projectId, address, property, typeName, 0, value,
                          interpolation.empty() ? "constant" : interpolation,
                          author, &opRes, error)) {
        emitEvent("replay.world.override.rejected", gSession.projectId,
                  "non-destructive override rejected",
                  {{"project_id", gSession.projectId},
                   {"source_hash", gSession.sourceHash},
                   {"target", targetId}, {"address", address},
                   {"property", property}, {"reason", error}});
        return false;
    }
    result = opRes;
    result["target_id"] = targetId;
    result["address"] = address;
    result["property"] = property;
    result["value"] = value;
    result["source_hash"] = gSession.sourceHash;
    result["source_immutable"] = true;
    emitEvent("replay.world.override.set", gSession.projectId,
              "non-destructive property override persisted through C01/C04",
              {{"project_id", gSession.projectId},
               {"source_hash", gSession.sourceHash},
               {"target_id", targetId},
               {"address", address},
               {"property", property},
               {"value", value},
               {"type", typeName},
               {"interpolation", interpolation.empty() ? std::string("constant") : interpolation},
               {"author", author.empty() ? std::string("local") : author},
               {"revision", opRes.value("revision", 0ull)},
               {"content_hash", opRes.value("content_hash", std::string())},
               {"source_immutable", true}});
    return true;
}

bool setEffectVisibility(const std::string& target, bool visible,
                         const std::string& author, json& result, std::string& error) {
    std::string address;
    if (target.rfind("effect_type:", 0) == 0)
        address = effectAddressForType(target.substr(std::strlen("effect_type:")));
    else if (target.rfind("effect:", 0) == 0)
        address = target;
    else if (allDigits(target))
        address = effectAddressForId(std::stoull(target));
    else
        address = effectAddressForType(target);
    // setOverride keeps an existing colon-qualified address as-is. Validate
    // target and write property visibility via the shared override pipeline.
    if (!setOverride(address, "visible", json(visible), "constant", author, result, error))
        return false;
    emitEvent("replay.world.effects.updated", gSession.projectId,
              "recorded effect visibility override persisted",
              {{"project_id", gSession.projectId},
               {"source_hash", gSession.sourceHash},
               {"target", target}, {"address", address}, {"visible", visible},
               {"revision", result.value("revision", 0ull)},
               {"content_hash", result.value("content_hash", std::string())},
               {"source_immutable", true}});
    result["effect_target"] = target;
    result["visible"] = visible;
    return true;
}

bool insertObject(const std::string& objectId, const std::string& kind,
                  const json& options, const std::string& author,
                  json& result, std::string& error) {
    std::string projectId;
    std::string sourceHash;
    {
        std::lock_guard<std::mutex> lock(gMutex);
        if (!gSession.loaded) { error = "replay_world_not_loaded"; return false; }
        projectId = gSession.projectId;
        sourceHash = gSession.sourceHash;
    }
    if (objectId.empty()) { error = "object_id required"; return false; }
    const std::string k = kind.empty() ? optString(options, "kind", "object") : kind;
    if (k != "light" && k != "image" && k != "object") {
        error = "kind must be light, image or object";
        return false;
    }
    glm::vec3 position(0.0f);
    if (options.contains("position")) jsonVec3(options["position"], position);
    glm::vec3 size(1.0f);
    if (options.contains("size")) jsonVec3(options["size"], size);
    const double radius = optNumber(options, "radius", k == "light" ? 5.0 : 1.0);
    const json baseProps = {
        {"kind", k},
        {"name", optString(options, "name", objectId)},
        {"material", optString(options, "material", "")},
        {"position", vec3Json(position)},
        {"size", vec3Json(size)},
        {"yaw", optNumber(options, "yaw", 0.0)},
        {"radius", radius},
        {"visible", optBool(options, "visible", true)},
        {"enabled", optBool(options, "enabled", true)},
    };
    json opRes;
    if (!submitOperation(projectId, "create", objectId, "",
                         json{{"object_type", "world_object"}, {"properties", baseProps}},
                         author, &opRes, error))
        return false;
    json color = options.value("color", json::array({1.0, 1.0, 1.0, 1.0}));
    color = color4Json(color);
    const double intensity = optNumber(options, "intensity", 1.0);
    json tmpRes;
    if (!setOverride(objectId, "color", color, "constant", author, tmpRes, error))
        return false;
    if (!setOverride(objectId, "intensity", json(intensity), "constant", author,
                     tmpRes, error))
        return false;
    if (options.contains("roll")) {
        if (!setOverride(objectId, "roll", options["roll"], "constant", author,
                         tmpRes, error))
            return false;
    }
    result = tmpRes;
    result["object_id"] = objectId;
    result["kind"] = k;
    result["position"] = vec3Json(position);
    result["radius"] = radius;
    result["color"] = color;
    result["intensity"] = intensity;
    result["visible"] = baseProps["visible"];
    result["source_hash"] = sourceHash;
    result["source_immutable"] = true;
    emitEvent("replay.world.object.inserted", projectId,
              "additional non-destructive light/image/object inserted through C01/C04",
              {{"project_id", projectId},
               {"source_hash", sourceHash},
               {"object_id", objectId},
               {"kind", k},
               {"name", baseProps["name"]},
               {"position", vec3Json(position)},
               {"radius", radius},
               {"color", color},
               {"intensity", intensity},
               {"visible", baseProps["visible"]},
               {"author", author.empty() ? std::string("local") : author},
               {"revision", result.value("revision", 0ull)},
               {"content_hash", result.value("content_hash", std::string())},
               {"source_immutable", true}});
    return true;
}

bool createCamera(const std::string& cameraId, const std::string& name,
                  const std::string& author, json& result, std::string& error) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (!gSession.loaded) { error = "replay_world_not_loaded"; return false; }
    if (cameraId.empty()) { error = "camera_id required"; return false; }
    if (cameraId == "recorded" || cameraId == "fly") {
        error = "reserved camera id";
        return false;
    }
    const std::string displayName = name.empty() ? cameraId : name;
    const json props = {
        {"name", displayName},
        {"enabled", true},
        {"position", json::array({0.0, 0.0, 0.0})},
        {"rotation", json::array({0.0, 0.0, 0.0})},
        {"fov", 70.0},
    };
    json opRes;
    if (!submitOperation(gSession.projectId, "create", cameraId, "",
                         json{{"object_type", "camera"}, {"properties", props}},
                         author, &opRes, error))
        return false;
    result = opRes;
    result["camera_id"] = cameraId;
    result["name"] = displayName;
    result["source_hash"] = gSession.sourceHash;
    emitEvent("replay.world.camera.created", gSession.projectId,
              "independent editable camera created through C01",
              {{"project_id", gSession.projectId},
               {"source_hash", gSession.sourceHash},
               {"camera_id", cameraId},
               {"name", displayName},
               {"author", author.empty() ? std::string("local") : author},
               {"revision", opRes.value("revision", 0ull)},
               {"content_hash", opRes.value("content_hash", std::string())},
               {"source_immutable", true}});
    return true;
}

bool setCameraProperty(const std::string& cameraId, const std::string& property,
                       const json& value, const std::string& author,
                       json& result, std::string& error) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (!gSession.loaded) { error = "replay_world_not_loaded"; return false; }
    if (cameraId.empty() || cameraId == "recorded" || cameraId == "fly") {
        error = "camera_id required (not recorded/fly)";
        return false;
    }
    json projectState;
    if (!queryState(gSession.projectId, projectState, nullptr, nullptr, error)) return false;
    const json objects = projectState.value("objects", json::object());
    if (!objects.is_object() || !objects.contains(cameraId) ||
        !objects[cameraId].is_object() ||
        objects[cameraId].value("type", std::string()) != "camera" ||
        objects[cameraId].value("deleted", false)) {
        error = "camera_not_found";
        return false;
    }
    const std::string prop = normalizeCameraProperty(property);
    json opRes;
    if (prop == "name" || prop == "enabled") {
        if (prop == "name" && !value.is_string()) { error = "name requires string"; return false; }
        if (prop == "enabled" && !value.is_boolean()) { error = "enabled requires boolean"; return false; }
        if (!submitOperation(gSession.projectId, "set", cameraId, prop,
                             json{{"value", value}}, author, &opRes, error))
            return false;
    } else if (prop == "transform.position" || prop == "fov" || prop == "roll" ||
               prop == "transform.rotation") {
        json normalized = value;
        std::string typeName;
        if (prop == "transform.position") {
            glm::vec3 p;
            if (!jsonVec3(value, p)) { error = "position requires [x,y,z]"; return false; }
            typeName = "position";
            normalized = vec3Json(p);
        } else if (prop == "transform.rotation") {
            typeName = "rotation";
            if (value.is_array() && value.size() == 4) {
                glm::vec4 qv;
                if (!jsonVec4(value, qv)) { error = "rotation quaternion invalid"; return false; }
                const glm::quat q(qv.w, qv.x, qv.y, qv.z);
                if (glm::length(q) < 1e-8f) { error = "rotation quaternion must be non-zero"; return false; }
                const glm::quat n = glm::normalize(q);
                normalized = json::array({n.x, n.y, n.z, n.w});
            } else if (value.is_array() && value.size() >= 3 &&
                       value[0].is_number() && value[1].is_number() && value[2].is_number()) {
                const glm::quat q = quatFromYawPitchRoll(value[0].get<float>(),
                                                         value[1].get<float>(),
                                                         value[2].get<float>());
                normalized = json::array({q.x, q.y, q.z, q.w});
            } else {
                error = "rotation requires [pitch,roll,yaw] or quaternion [x,y,z,w]";
                return false;
            }
        } else {
            if (!value.is_number() || !std::isfinite(value.get<double>())) {
                error = prop + " requires finite number";
                return false;
            }
            typeName = "scalar";
            if (prop == "fov") normalized = glm::clamp(value.get<double>(), 1.0, 179.0);
        }
        if (!setTrackKeyframe(gSession.projectId, cameraId, prop, typeName, 0,
                              normalized, "constant", author, &opRes, error))
            return false;
        result = opRes;
        result["value"] = normalized;
    } else {
        error = "unsupported camera property: " + property;
        return false;
    }
    result["camera_id"] = cameraId;
    result["property"] = prop;
    if (!result.contains("value")) result["value"] = value;
    result["source_hash"] = gSession.sourceHash;
    emitEvent("replay.world.camera.updated", gSession.projectId,
              "independent camera property persisted through C01/C04",
              {{"project_id", gSession.projectId},
               {"source_hash", gSession.sourceHash},
               {"camera_id", cameraId},
               {"property", prop},
               {"value", result["value"]},
               {"author", author.empty() ? std::string("local") : author},
               {"revision", result.value("revision", 0ull)},
               {"content_hash", result.value("content_hash", std::string())},
               {"source_immutable", true}});
    return true;
}

bool cameraKeyframe(const std::string& cameraId, const std::string& property,
                    int64_t timeUs, const json& value,
                    const std::string& interpolation, const std::string& author,
                    json& result, std::string& error) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (!gSession.loaded) { error = "replay_world_not_loaded"; return false; }
    if (cameraId.empty() || cameraId == "recorded" || cameraId == "fly") {
        error = "camera_id required (not recorded/fly)";
        return false;
    }
    if (timeUs < 0) { error = "time_us must be non-negative"; return false; }
    const std::string prop = normalizeCameraProperty(property);
    std::string typeName;
    json normalized = value;
    std::string interp = interpolation;
    if (prop == "transform.position") {
        glm::vec3 p;
        if (!jsonVec3(value, p)) { error = "position requires [x,y,z]"; return false; }
        typeName = "position";
        normalized = vec3Json(p);
        if (interp.empty()) interp = "linear";
    } else if (prop == "transform.rotation") {
        if (!value.is_array() || value.size() != 4) {
            error = "camera rotation keyframe requires quaternion [x,y,z,w]";
            return false;
        }
        glm::vec4 qv;
        if (!jsonVec4(value, qv)) { error = "rotation quaternion invalid"; return false; }
        const glm::quat q(qv.w, qv.x, qv.y, qv.z);
        if (glm::length(q) < 1e-8f) { error = "rotation quaternion must be non-zero"; return false; }
        const glm::quat n = glm::normalize(q);
        typeName = "rotation";
        normalized = json::array({n.x, n.y, n.z, n.w});
        if (interp.empty()) interp = "quaternion_slerp";
    } else if (prop == "roll" || prop == "fov") {
        if (!value.is_number() || !std::isfinite(value.get<double>())) {
            error = prop + " requires finite number";
            return false;
        }
        typeName = "scalar";
        if (prop == "fov") normalized = glm::clamp(value.get<double>(), 1.0, 179.0);
        if (interp.empty()) interp = "linear";
    } else if (prop == "track_target") {
        if (!value.is_string()) { error = "track_target requires string"; return false; }
        typeName = "string";
        if (interp.empty()) interp = "constant";
        interp = "constant";
    } else if (prop == "track_offset") {
        glm::vec3 o;
        if (!jsonVec3(value, o)) { error = "track_offset requires [x,y,z]"; return false; }
        typeName = "position";
        normalized = vec3Json(o);
        if (interp.empty()) interp = "constant";
    } else {
        error = "unsupported camera track property: " + property;
        return false;
    }
    json opRes;
    if (!setTrackKeyframe(gSession.projectId, cameraId, prop, typeName, timeUs,
                          normalized, interp, author, &opRes, error))
        return false;
    result = opRes;
    result["camera_id"] = cameraId;
    result["property"] = prop;
    result["time_us"] = timeUs;
    result["value"] = normalized;
    result["interpolation"] = interp;
    result["source_hash"] = gSession.sourceHash;
    result["source_immutable"] = true;
    emitEvent("replay.world.camera.keyframed", gSession.projectId,
              "camera keyframe committed through C01/C04 shared property owner",
              {{"project_id", gSession.projectId},
               {"source_hash", gSession.sourceHash},
               {"camera_id", cameraId},
               {"property", prop},
               {"time_us", timeUs},
               {"value", normalized},
               {"interpolation", interp},
               {"author", author.empty() ? std::string("local") : author},
               {"revision", result.value("revision", 0ull)},
               {"content_hash", result.value("content_hash", std::string())},
               {"source_immutable", true}});
    return true;
}

bool activateCamera(const std::string& cameraId, json& result, std::string& error) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (!gSession.loaded) { error = "replay_world_not_loaded"; return false; }
    if (cameraId.empty() || cameraId == "recorded") {
        gSession.cameraMode = "recorded";
        gSession.activeCameraId.clear();
    } else if (cameraId == "fly") {
        if (!gSession.fly.initialized) {
            const Reconstructed rec = reconstructInternal(gSession.currentTick, false);
            const json& c = rec.state.contains("camera") ? rec.state["camera"] : json::object();
            gSession.fly.position = glm::vec3(c.value("pos_x", 0.0f),
                                              c.value("pos_y", 0.0f),
                                              c.value("pos_z", 0.0f));
            gSession.fly.yaw = c.value("yaw", -90.0f);
            gSession.fly.pitch = c.value("pitch", 0.0f);
            gSession.fly.roll = c.value("roll", 0.0f);
            gSession.fly.fov = c.value("fov", 70.0f);
            gSession.fly.initialized = true;
        }
        gSession.cameraMode = "fly";
        gSession.activeCameraId = "fly";
    } else {
        json projectState;
        if (!queryState(gSession.projectId, projectState, nullptr, nullptr, error)) return false;
        const json objects = projectState.value("objects", json::object());
        if (!objects.is_object() || !objects.contains(cameraId) ||
            !objects[cameraId].is_object() ||
            objects[cameraId].value("type", std::string()) != "camera" ||
            objects[cameraId].value("deleted", false)) {
            error = "camera_not_found";
            return false;
        }
        gSession.cameraMode = "independent";
        gSession.activeCameraId = cameraId;
    }
    const std::string displayId = gSession.cameraMode == "independent"
        ? gSession.activeCameraId : gSession.cameraMode;
    result = {{"ok", true},
              {"project_id", gSession.projectId},
              {"source_hash", gSession.sourceHash},
              {"camera_id", displayId},
              {"mode", gSession.cameraMode},
              {"active_camera_id", gSession.activeCameraId},
              {"source_tick", static_cast<int>(std::floor(gSession.currentTick))},
              {"fractional_tick", gSession.currentTick}};
    emitEvent("replay.world.camera.activated", gSession.projectId,
              "replay-world camera playback mode selected",
              {{"project_id", gSession.projectId},
               {"source_hash", gSession.sourceHash},
               {"camera_id", displayId},
               {"mode", gSession.cameraMode},
               {"active_camera_id", gSession.activeCameraId},
               {"source_tick", static_cast<int>(std::floor(gSession.currentTick))},
               {"fractional_tick", gSession.currentTick}});
    return true;
}

bool trackCamera(const std::string& cameraId, const std::string& targetId,
                 const glm::vec3& offset, const std::string& author,
                 json& result, std::string& error) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (!gSession.loaded) { error = "replay_world_not_loaded"; return false; }
    if (cameraId.empty() || cameraId == "recorded" || cameraId == "fly") {
        error = "camera_id required (not recorded/fly)";
        return false;
    }
    std::string normalized = (targetId == "none" || targetId == "clear" || targetId.empty())
        ? std::string() : targetId;
    if (!normalized.empty() && gSession.actorAddresses.count(normalized) == 0 &&
        normalized.rfind("actor:", 0) != 0) {
        // Inserted object IDs, inserted cameras and actor addresses pass through.
        json projectState;
        if (!queryState(gSession.projectId, projectState, nullptr, nullptr, error)) return false;
        const json objects = projectState.value("objects", json::object());
        if (!objects.is_object() || !objects.contains(normalized))
            normalized = actorResolvedAddress(gSession, normalized);
    } else if (!normalized.empty() && gSession.actorAddresses.count(normalized)) {
        normalized = gSession.actorAddresses[normalized];
    }
    json opRes;
    if (!setTrackKeyframe(gSession.projectId, cameraId, "track_target", "string", 0,
                          json(normalized), "constant", author, &opRes, error))
        return false;
    if (!normalized.empty()) {
        if (!setTrackKeyframe(gSession.projectId, cameraId, "track_offset", "position", 0,
                              vec3Json(offset), "constant", author, &opRes, error))
            return false;
    }
    result = opRes;
    result["camera_id"] = cameraId;
    result["target_id"] = normalized;
    result["offset"] = vec3Json(offset);
    result["tracking_enabled"] = !normalized.empty();
    result["source_hash"] = gSession.sourceHash;
    result["source_immutable"] = true;
    emitEvent("replay.world.camera.tracked", gSession.projectId,
              normalized.empty() ? "camera object tracking cleared"
                                 : "camera object tracking target persisted through C01/C04",
              {{"project_id", gSession.projectId},
               {"source_hash", gSession.sourceHash},
               {"camera_id", cameraId},
               {"target_id", normalized},
               {"tracking_enabled", !normalized.empty()},
               {"offset", vec3Json(offset)},
               {"author", author.empty() ? std::string("local") : author},
               {"revision", result.value("revision", 0ull)},
               {"content_hash", result.value("content_hash", std::string())},
               {"source_immutable", true}});
    return true;
}

json evaluateCamera(const std::string& cameraId, int64_t timeUs, std::string* error) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (!gSession.loaded) {
        if (error) *error = "replay_world_not_loaded";
        return json{{"ok", false}, {"error", "replay_world_not_loaded"}};
    }
    json projectState;
    std::string err;
    if (!queryState(gSession.projectId, projectState, nullptr, nullptr, err)) {
        if (error) *error = err;
        return json{{"ok", false}, {"error", err}};
    }
    const double tick = static_cast<double>(timeUs) * static_cast<double>(gSession.tickRate) / 1000000.0;
    ReplaySceneFrame frame;
    if (!buildSourceFrame(gSession, tick, frame, err)) {
        if (error) *error = err;
        return json{{"ok", false}, {"error", err}};
    }
    std::map<std::string, glm::vec3> actorPositions;
    for (const auto& a : frame.actors) {
        actorPositions[a.id] = a.position;
        actorPositions[actorAddress(a.id)] = a.position;
    }
    json inserted = json::array();
    std::map<std::string, json> insertedMap;
    collectInserted(gSession, projectState, timeUs, inserted, insertedMap);
    const std::string mode = (cameraId.empty() || cameraId == "recorded") ? "recorded"
                           : (cameraId == "fly" ? "fly" : "independent");
    const std::string effectiveId = mode == "independent" ? cameraId : cameraId;
    const json cam = evaluateCameraCore(gSession, projectState, mode, effectiveId,
                                        timeUs, frame, actorPositions, insertedMap,
                                        error);
    if (cam.is_null()) {
        return json{{"ok", false},
                    {"error", error && !error->empty() ? *error : std::string("camera_not_found")}};
    }
    json result = {{"ok", true},
                   {"project_id", gSession.projectId},
                   {"source_hash", gSession.sourceHash},
                   {"camera_id", cameraId.empty() ? std::string("recorded") : cameraId},
                   {"time_us", timeUs},
                   {"source_tick", static_cast<int>(std::floor(tick))},
                   {"fractional_tick", tick},
                   {"camera", cam},
                   {"position", cam["position"]},
                   {"rotation", cam["rotation"]},
                   {"quaternion", cam["quaternion"]},
                   {"pos_x", cam["pos_x"]},
                   {"pos_y", cam["pos_y"]},
                   {"pos_z", cam["pos_z"]},
                   {"front_x", cam["front_x"]},
                   {"front_y", cam["front_y"]},
                   {"front_z", cam["front_z"]},
                   {"quat_x", cam["quaternion"][0]},
                   {"quat_y", cam["quaternion"][1]},
                   {"quat_z", cam["quaternion"][2]},
                   {"quat_w", cam["quaternion"][3]},
                   {"yaw", cam["yaw"]},
                   {"pitch", cam["pitch"]},
                   {"roll", cam["roll"]},
                   {"fov", cam["fov"]},
                   {"mode", mode},
                   {"source", cam["source"]},
                   {"keyframed", cam["keyframed"]},
                   {"keyframed_properties", cam["keyframed_properties"]},
                   {"tracking", cam["tracking"]},
                   {"tracked_target_id", cam["tracked_target_id"]},
                   {"tracked_target_x", cam["tracked_target_x"]},
                   {"tracked_target_y", cam["tracked_target_y"]},
                   {"tracked_target_z", cam["tracked_target_z"]},
                   {"tracked_target_distance", cam["tracked_target_distance"]}};
    json fields = result;
    fields.erase("camera");
    fields["pos_x"] = cam["pos_x"];
    fields["pos_y"] = cam["pos_y"];
    fields["pos_z"] = cam["pos_z"];
    fields["front_x"] = cam["front_x"];
    fields["front_y"] = cam["front_y"];
    fields["front_z"] = cam["front_z"];
    fields["quat_x"] = cam["quaternion"][0];
    fields["quat_y"] = cam["quaternion"][1];
    fields["quat_z"] = cam["quaternion"][2];
    fields["quat_w"] = cam["quaternion"][3];
    emitEvent("replay.world.camera.evaluated", gSession.projectId,
              "independent camera evaluated at source time through C04 property tracks",
              fields, static_cast<int>(std::floor(tick)));
    return result;
}

bool flyCommand(const std::string& action, const json& options, json& result,
                std::string& error) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (!gSession.loaded) { error = "replay_world_not_loaded"; return false; }
    const std::string act = action.empty() ? "status" : action;
    auto seedFlyFromCurrent = [&]() {
        if (gSession.fly.initialized) return;
        const Reconstructed rec = reconstructInternal(gSession.currentTick, false);
        const json& c = rec.state.contains("camera") ? rec.state["camera"] : json::object();
        gSession.fly.position = glm::vec3(c.value("pos_x", 0.0f),
                                          c.value("pos_y", 0.0f),
                                          c.value("pos_z", 0.0f));
        gSession.fly.yaw = c.value("yaw", -90.0f);
        gSession.fly.pitch = c.value("pitch", 0.0f);
        gSession.fly.roll = c.value("roll", 0.0f);
        gSession.fly.fov = c.value("fov", 70.0f);
        gSession.fly.initialized = true;
    };
    if (act == "on") {
        seedFlyFromCurrent();
        gSession.cameraMode = "fly";
        gSession.activeCameraId = "fly";
    } else if (act == "off") {
        gSession.cameraMode = "recorded";
        gSession.activeCameraId.clear();
    } else if (act == "set") {
        seedFlyFromCurrent();
        gSession.cameraMode = "fly";
        gSession.activeCameraId = "fly";
        if (options.contains("position") && options["position"].is_array()) {
            glm::vec3 p;
            if (jsonVec3(options["position"], p)) gSession.fly.position = p;
        }
        if (options.contains("x")) gSession.fly.position.x = optNumber(options, "x", gSession.fly.position.x);
        if (options.contains("y")) gSession.fly.position.y = optNumber(options, "y", gSession.fly.position.y);
        if (options.contains("z")) gSession.fly.position.z = optNumber(options, "z", gSession.fly.position.z);
        if (options.contains("yaw")) gSession.fly.yaw = optNumber(options, "yaw", gSession.fly.yaw);
        if (options.contains("pitch")) gSession.fly.pitch = optNumber(options, "pitch", gSession.fly.pitch);
        if (options.contains("roll")) gSession.fly.roll = optNumber(options, "roll", gSession.fly.roll);
        if (options.contains("fov"))
            gSession.fly.fov = glm::clamp(optNumber(options, "fov", gSession.fly.fov), 1.0, 179.0);
    } else if (act == "move") {
        seedFlyFromCurrent();
        gSession.cameraMode = "fly";
        gSession.activeCameraId = "fly";
        gSession.fly.position += glm::vec3(optNumber(options, "dx", 0.0),
                                           optNumber(options, "dy", 0.0),
                                           optNumber(options, "dz", 0.0));
    } else if (act == "rotate") {
        seedFlyFromCurrent();
        gSession.cameraMode = "fly";
        gSession.activeCameraId = "fly";
        gSession.fly.yaw += optNumber(options, "dyaw", 0.0);
        gSession.fly.pitch = glm::clamp(gSession.fly.pitch + optNumber(options, "dpitch", 0.0),
                                        -89.0, 89.0);
        gSession.fly.roll += optNumber(options, "droll", 0.0);
    } else if (act == "input") {
        seedFlyFromCurrent();
        gSession.cameraMode = "fly";
        gSession.activeCameraId = "fly";
        const float forward = optNumber(options, "forward", 0.0);
        const float right = optNumber(options, "right", 0.0);
        const float up = optNumber(options, "up", 0.0);
        const float dt = optNumber(options, "dt", 0.0);
        const float speed = GetPlayerSettings().freecamSpeed;
        const glm::vec3 flatForward(std::cos(glm::radians(gSession.fly.yaw)),
                                    std::sin(glm::radians(gSession.fly.yaw)), 0.0f);
        const glm::vec3 flatRight = glm::cross(flatForward, glm::vec3(0.0f, 0.0f, 1.0f));
        glm::vec3 move = flatForward * forward + flatRight * right +
                         glm::vec3(0.0f, 0.0f, up);
        if (glm::length(move) > 0.001f)
            gSession.fly.position += glm::normalize(move) * speed * dt;
        gSession.fly.yaw += optNumber(options, "dyaw", 0.0);
        gSession.fly.pitch = glm::clamp(gSession.fly.pitch + optNumber(options, "dpitch", 0.0),
                                        -89.0, 89.0);
        gSession.fly.roll += optNumber(options, "droll", 0.0);
    } else if (act != "status") {
        error = "unknown fly action: " + act;
        return false;
    }
    const glm::quat q = quatFromYawPitchRoll(gSession.fly.pitch, gSession.fly.roll,
                                             gSession.fly.yaw);
    result = {{"ok", true},
              {"project_id", gSession.projectId},
              {"source_hash", gSession.sourceHash},
              {"action", act},
              {"camera_mode", gSession.cameraMode},
              {"position", vec3Json(gSession.fly.position)},
              {"x", gSession.fly.position.x},
              {"y", gSession.fly.position.y},
              {"z", gSession.fly.position.z},
              {"yaw", gSession.fly.yaw},
              {"pitch", gSession.fly.pitch},
              {"roll", gSession.fly.roll},
              {"fov", gSession.fly.fov},
              {"quaternion", json::array({q.x, q.y, q.z, q.w})}};
    emitEvent("replay.world.fly.updated", gSession.projectId,
              "replay-world fly camera state updated",
              {{"project_id", gSession.projectId},
               {"source_hash", gSession.sourceHash},
               {"action", act},
               {"camera_mode", gSession.cameraMode},
               {"position", vec3Json(gSession.fly.position)},
               {"x", gSession.fly.position.x},
               {"y", gSession.fly.position.y},
               {"z", gSession.fly.position.z},
               {"yaw", gSession.fly.yaw},
               {"pitch", gSession.fly.pitch},
               {"roll", gSession.fly.roll},
               {"fov", gSession.fly.fov}});
    return true;
}

bool capabilityCall(const std::string& operation, const json& options,
                    json& result, std::string& error) {
    if (!options.is_object() && !options.is_null()) {
        error = "options must be a JSON object";
        return false;
    }
    const json opts = options.is_object() ? options : json::object();
    if (operation == "replay.world.open") {
        return open(optString(opts, "project_id"),
                    optString(opts, "replay_path", optString(opts, "path")),
                    optBool(opts, "create", true), result, error);
    }
    if (operation == "replay.world.status") { result = statusJson(); return true; }
    if (operation == "replay.world.objects") { result = objectsJson(); return true; }
    if (operation == "replay.world.close") {
        close();
        result = {{"ok", true}};
        return true;
    }
    if (operation == "replay.world.seek") {
        const double tick = optNumber(opts, "tick",
                                      optNumber(opts, "source_tick", currentTick()));
        return seekTick(tick, result, error, "seek");
    }
    if (operation == "replay.world.scrub") {
        return scrub(optNumber(opts, "delta_ticks", optNumber(opts, "delta", 0.0)),
                     result, error);
    }
    if (operation == "replay.world.reconstruct") {
        std::lock_guard<std::mutex> lock(gMutex);
        const double tick = optNumber(opts, "tick", optNumber(opts, "source_tick",
                                                               gSession.currentTick));
        const Reconstructed rec = reconstructInternal(tick, true);
        if (!rec.state.value("ok", false)) {
            error = rec.state.value("error", std::string("reconstruct_failed"));
            return false;
        }
        emitEvent("replay.world.state.reconstructed", gSession.projectId,
                  "reconstructed recorded world state at requested source tick/fractional time",
                  rec.state, rec.sourceTick);
        result = rec.state;
        return true;
    }
    if (operation == "replay.world.reconstruct_source") {
        const double tick = optNumber(opts, "tick", optNumber(opts, "source_tick", 0.0));
        return reconstructSource(optString(opts, "replay_path", optString(opts, "path")),
                                 tick, optString(opts, "project_id"), result, error);
    }
    if (operation == "replay.world.compare") {
        const double tick = optNumber(opts, "tick", optNumber(opts, "source_tick",
                                                               currentTick()));
        const json expected = opts.contains("expected") && opts["expected"].is_object()
            ? opts["expected"] : json::object();
        if (!opts.contains("expected")) { error = "compare requires expected object"; return false; }
        const bool match = compareAt(tick, expected, result, error);
        if (!result.contains("ok")) return false;
        if (match) result["match"] = true;
        return true;
    }
    if (operation == "replay.world.override") {
        return setOverride(optString(opts, "target_id", optString(opts, "target")),
                           optString(opts, "property"),
                           opts.value("value", json()),
                           optString(opts, "interpolation"),
                           optString(opts, "author", "local"), result, error);
    }
    if (operation == "replay.world.effect_visibility") {
        return setEffectVisibility(optString(opts, "target", optString(opts, "effect")),
                                   optBool(opts, "visible", true),
                                   optString(opts, "author", "local"), result, error);
    }
    if (operation == "replay.world.insert") {
        return insertObject(optString(opts, "object_id", optString(opts, "id")),
                            optString(opts, "kind", "object"), opts,
                            optString(opts, "author", "local"), result, error);
    }
    if (operation == "replay.world.camera_create") {
        return createCamera(optString(opts, "camera_id", optString(opts, "id")),
                            optString(opts, "name"),
                            optString(opts, "author", "local"), result, error);
    }
    if (operation == "replay.world.camera_set") {
        return setCameraProperty(optString(opts, "camera_id", optString(opts, "id")),
                                 optString(opts, "property"),
                                 opts.value("value", json()),
                                 optString(opts, "author", "local"), result, error);
    }
    if (operation == "replay.world.camera_keyframe") {
        return cameraKeyframe(optString(opts, "camera_id", optString(opts, "id")),
                              optString(opts, "property"),
                              optInt64(opts, "time_us", 0),
                              opts.value("value", json()),
                              optString(opts, "interpolation"),
                              optString(opts, "author", "local"), result, error);
    }
    if (operation == "replay.world.camera_activate") {
        return activateCamera(optString(opts, "camera_id", optString(opts, "id")),
                              result, error);
    }
    if (operation == "replay.world.camera_track") {
        glm::vec3 offset(0.0f);
        if (opts.contains("offset")) jsonVec3(opts["offset"], offset);
        return trackCamera(optString(opts, "camera_id", optString(opts, "id")),
                           optString(opts, "target_id", optString(opts, "target")),
                           offset, optString(opts, "author", "local"), result, error);
    }
    if (operation == "replay.world.camera_evaluate") {
        std::string err;
        result = evaluateCamera(optString(opts, "camera_id",
                                          optString(opts, "id", "recorded")),
                                optInt64(opts, "time_us", 0), &err);
        if (!result.value("ok", false)) {
            error = err.empty() ? "camera_evaluate_failed" : err;
            return false;
        }
        return true;
    }
    if (operation == "replay.world.fly") {
        return flyCommand(optString(opts, "action", "status"), opts, result, error);
    }
    error = "unknown replay-world operation: " + operation;
    return false;
}

// ── Engine / renderer integration ───────────────────────────────────────────

bool applyPresentation(const ReplaySceneFrame& input, ReplaySceneFrame& output) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (!gSession.loaded) return false;
    json projectState;
    uint64_t revision = 0;
    std::string contentHash;
    std::string error;
    if (!queryState(gSession.projectId, projectState, &revision, &contentHash, error))
        return false;
    const int64_t timeUs = static_cast<int64_t>(std::llround(
        static_cast<double>(input.tick) * 1000000.0 /
        static_cast<double>(std::max<uint32_t>(1, gSession.tickRate))));
    output = input;
    output.actors.clear();
    for (const ReplayActorState& source : input.actors) {
        const std::string address = actorAddress(source.id);
        bool visible = true;
        float opacity = 1.0f;
        ReplayActorState actor = source;
        json tmp;
        if (evaluateTrack(projectState, address, "visible", timeUs, tmp) &&
            tmp.is_boolean())
            visible = tmp.get<bool>();
        if (evaluateTrack(projectState, address, "opacity", timeUs, tmp) &&
            tmp.is_number())
            opacity = glm::clamp(tmp.get<float>(), 0.0f, 1.0f);
        if (!visible || opacity <= 0.001f) continue;
        if (evaluateTrack(projectState, address, "position", timeUs, tmp) &&
            tmp.is_array() && tmp.size() >= 3) {
            actor.position = glm::vec3(tmp[0].get<float>(), tmp[1].get<float>(),
                                       tmp[2].get<float>());
        }
        if (evaluateTrack(projectState, address, "rotation", timeUs, tmp) &&
            tmp.is_array() && tmp.size() >= 3) {
            actor.rotation = glm::vec3(tmp[0].get<float>(), tmp[1].get<float>(),
                                       tmp[2].get<float>());
        }
        if (evaluateTrack(projectState, address, "scale", timeUs, tmp) &&
            tmp.is_number())
            actor.sizeScale = std::max(0.01f, tmp.get<float>());
        output.actors.push_back(std::move(actor));
    }
    output.effects.clear();
    for (const ReplayEffectEvent& source : input.effects) {
        bool visible = true;
        json tmp;
        if (source.eventId != 0) {
            const std::string addr = effectAddressForId(source.eventId);
            if (evaluateTrack(projectState, addr, "visible", timeUs, tmp) &&
                tmp.is_boolean())
                visible = tmp.get<bool>();
        }
        if (visible) {
            const std::string typeAddr = effectAddressForType(source.type);
            if (evaluateTrack(projectState, typeAddr, "visible", timeUs, tmp) &&
                tmp.is_boolean())
                visible = tmp.get<bool>();
        }
        if (visible) output.effects.push_back(source);
    }
    return true;
}

bool applyActiveCamera(Camera& camera, float dt) {
    (void)dt;
    std::lock_guard<std::mutex> lock(gMutex);
    if (!gSession.loaded || gSession.cameraMode == "recorded") return false;
    json projectState;
    std::string error;
    if (!queryState(gSession.projectId, projectState, nullptr, nullptr, error)) return false;
    ReplaySceneFrame frame;
    if (!buildSourceFrame(gSession, gSession.currentTick, frame, error)) return false;
    std::map<std::string, glm::vec3> actorPositions;
    for (const auto& a : frame.actors) {
        actorPositions[a.id] = a.position;
        actorPositions[actorAddress(a.id)] = a.position;
    }
    json inserted = json::array();
    std::map<std::string, json> insertedMap;
    const int64_t timeUs = static_cast<int64_t>(std::llround(
        gSession.currentTick * 1000000.0 /
        static_cast<double>(std::max<uint32_t>(1, gSession.tickRate))));
    collectInserted(gSession, projectState, timeUs, inserted, insertedMap);
    const json cam = evaluateCameraCore(gSession, projectState, gSession.cameraMode,
                                        gSession.cameraMode == "fly"
                                            ? std::string("fly") : gSession.activeCameraId,
                                        timeUs, frame, actorPositions, insertedMap,
                                        nullptr);
    if (cam.is_null()) return false;
    camera.pos = glm::vec3(cam.value("pos_x", 0.0f), cam.value("pos_y", 0.0f),
                           cam.value("pos_z", 0.0f));
    camera.yaw = cam.value("yaw", -90.0f);
    camera.pitch = cam.value("pitch", 0.0f);
    camera.roll = cam.value("roll", 0.0f);
    camera.fov = cam.value("fov", 70.0f);
    camera.updateVectors();
    return true;
}

bool flyControls(Camera& camera, float dt, float forward, float right, float up,
                 float speedMultiplier) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (!gSession.loaded || gSession.cameraMode != "fly") return false;
    if (!gSession.fly.initialized) {
        gSession.fly.position = camera.pos;
        gSession.fly.yaw = camera.yaw;
        gSession.fly.pitch = camera.pitch;
        gSession.fly.roll = camera.roll;
        gSession.fly.fov = camera.fov;
        gSession.fly.initialized = true;
    }
    gSession.fly.yaw = camera.yaw;
    gSession.fly.pitch = camera.pitch;
    const glm::vec3 flatForward(std::cos(glm::radians(gSession.fly.yaw)),
                                std::sin(glm::radians(gSession.fly.yaw)), 0.0f);
    const glm::vec3 flatRight = glm::cross(flatForward, glm::vec3(0.0f, 0.0f, 1.0f));
    glm::vec3 move = flatForward * forward + flatRight * right +
                     glm::vec3(0.0f, 0.0f, up);
    const float speed = GetPlayerSettings().freecamSpeed * std::max(0.01f, speedMultiplier);
    if (glm::length(move) > 0.001f)
        gSession.fly.position += glm::normalize(move) * speed * dt;
    camera.pos = gSession.fly.position;
    camera.yaw = gSession.fly.yaw;
    camera.pitch = gSession.fly.pitch;
    camera.roll = gSession.fly.roll;
    camera.fov = gSession.fly.fov;
    camera.updateVectors();
    return true;
}

bool isEffectVisible(const ReplayEffectEvent& effect) {
    std::lock_guard<std::mutex> lock(gMutex);
    if (!gSession.loaded) return true;
    json projectState;
    std::string error;
    if (!queryState(gSession.projectId, projectState, nullptr, nullptr, error)) return true;
    const int64_t timeUs = static_cast<int64_t>(std::llround(
        gSession.currentTick * 1000000.0 /
        static_cast<double>(std::max<uint32_t>(1, gSession.tickRate))));
    bool visible = true;
    json tmp;
    if (effect.eventId != 0) {
        const std::string addr = effectAddressForId(effect.eventId);
        if (evaluateTrack(projectState, addr, "visible", timeUs, tmp) &&
            tmp.is_boolean())
            visible = tmp.get<bool>();
    }
    if (visible) {
        const std::string typeAddr = effectAddressForType(effect.type);
        if (evaluateTrack(projectState, typeAddr, "visible", timeUs, tmp) &&
            tmp.is_boolean())
            visible = tmp.get<bool>();
    }
    return visible;
}

json presentationMarkersUnlocked() {
    json markers = json::array();
    if (!gSession.loaded) return markers;
    json projectState;
    std::string error;
    if (!queryState(gSession.projectId, projectState, nullptr, nullptr, error)) return markers;
    const int64_t timeUs = static_cast<int64_t>(std::llround(
        gSession.currentTick * 1000000.0 /
        static_cast<double>(std::max<uint32_t>(1, gSession.tickRate))));
    json inserted = json::array();
    std::map<std::string, json> insertedMap;
    collectInserted(gSession, projectState, timeUs, inserted, insertedMap);
    for (const auto& entry : inserted) {
        if (!entry.value("visible", true) || !entry.value("enabled", true)) continue;
        markers.push_back({{"id", entry.value("id", std::string())},
                           {"kind", entry.value("kind", std::string())},
                           {"position", entry.value("position", json::array())},
                           {"color", entry.value("color", json::array())},
                           {"radius", entry.value("radius", 1.0f)},
                           {"intensity", entry.value("intensity", 1.0f)},
                           {"size", entry.value("size", json::array())}});
    }
    return markers;
}

json presentationMarkers() {
    std::lock_guard<std::mutex> lock(gMutex);
    return presentationMarkersUnlocked();
}

void renderPresentationMarkers(const Camera& camera) {
    std::lock_guard<std::mutex> lock(gMutex);
    const json markers = presentationMarkersUnlocked();
    int lightIndex = 0;
    for (const auto& marker : markers) {
        glm::vec3 pos(0.0f);
        if (!jsonVec3(marker.value("position", json::array()), pos)) continue;
        const std::string kind = marker.value("kind", std::string());
        const json c = color4Json(marker.value("color", json::array()));
        const glm::vec4 color(c[0].get<float>(), c[1].get<float>(),
                              c[2].get<float>(), c[3].get<float>());
        const float radius = std::max(0.05f, marker.value("radius", 1.0f));
        const float intensity = marker.value("intensity", 1.0f);
        const float drawRadius = kind == "light" ? std::clamp(radius * 0.08f, 0.25f, 2.0f)
                                                 : std::clamp(radius, 0.25f, 4.0f);
        glm::vec3 scale(1.0f);
        if (kind == "object" && marker.contains("size") && marker["size"].is_array()) {
            if (jsonVec3(marker["size"], scale)) scale = glm::max(scale, glm::vec3(0.1f));
        } else if (kind == "image") {
            scale = glm::vec3(1.0f, 0.15f, 0.65f);
        }
        DebugVis::drawFilledSphere(camera, pos, drawRadius, color, scale);
        if (kind == "light") {
            DynamicLightManager::instance().updateProjectileVisualLight(
                900000u + static_cast<uint32_t>(lightIndex++), true, pos,
                glm::vec3(color.x, color.y, color.z), intensity, radius);
        }
    }
}

// ── Console commands ────────────────────────────────────────────────────────

namespace {

json parseConsoleValue(const std::string& text) {
    try {
        json parsed = json::parse(text);
        if (!parsed.is_null()) return parsed;
    } catch (...) {}
    if (text == "true") return true;
    if (text == "false") return false;
    return text;
}

std::string normalizeAction(std::string action) {
    std::replace(action.begin(), action.end(), '-', '_');
    return action;
}

} // namespace

void registerCommands() {
    auto handler = [](const std::vector<std::string>& args) {
        if (args.empty()) {
            Terminal::instance().addLog(
                "[REPLAYWORLD] usage: replayworld <open|status|objects|seek|scrub|reconstruct|"
                "reconstruct-source|compare|override|effect-visibility|insert|camera-create|"
                "camera-set|camera-keyframe|camera-activate|camera-track|camera-evaluate|"
                "fly|close> [key=value ...]");
            return;
        }
        const std::string action = normalizeAction(args[0]);
        json options = json::object();
        for (size_t i = 1; i < args.size(); ++i) {
            std::string token = args[i];
            const size_t eq = token.find('=');
            if (eq != std::string::npos) {
                const std::string key = token.substr(0, eq);
                options[key] = parseConsoleValue(token.substr(eq + 1));
            } else if (i + 1 < args.size()) {
                const std::string key = token;
                options[key] = parseConsoleValue(args[++i]);
            } else {
                Terminal::instance().addLog(
                    "[REPLAYWORLD] argument must be key=value: " + token);
                return;
            }
        }
        const std::string operation = action == "open" ? "replay.world.open"
            : action == "status" ? "replay.world.status"
            : action == "objects" ? "replay.world.objects"
            : action == "close" ? "replay.world.close"
            : action == "seek" ? "replay.world.seek"
            : action == "scrub" ? "replay.world.scrub"
            : action == "reconstruct" ? "replay.world.reconstruct"
            : action == "reconstruct_source" ? "replay.world.reconstruct_source"
            : action == "compare" ? "replay.world.compare"
            : action == "override" ? "replay.world.override"
            : action == "effect_visibility" ? "replay.world.effect_visibility"
            : action == "insert" ? "replay.world.insert"
            : action == "camera_create" ? "replay.world.camera_create"
            : action == "camera_set" ? "replay.world.camera_set"
            : action == "camera_keyframe" ? "replay.world.camera_keyframe"
            : action == "camera_activate" ? "replay.world.camera_activate"
            : action == "camera_track" ? "replay.world.camera_track"
            : action == "camera_evaluate" ? "replay.world.camera_evaluate"
            : action == "fly" ? "replay.world.fly"
            : std::string();
        if (operation.empty()) {
            Terminal::instance().addLog("[REPLAYWORLD] unknown action: " + action);
            return;
        }
        json result = json::object();
        std::string error;
        if (!capabilityCall(operation, options, result, error)) {
            Terminal::instance().addLog("[REPLAYWORLD] " + action + " failed: " +
                                        (error.empty() ? std::string("operation failed") : error));
            return;
        }
        if (action == "compare") {
            const bool match = result.value("match", false);
            const int mismatches = result.value("mismatch_count", 0);
            Terminal::instance().addLog(
                std::string("[REPLAYWORLD] compare ") + (match ? "MATCH" : "MISMATCH") +
                " mismatches=" + std::to_string(mismatches));
        } else if (action == "overview" || action == "status") {
            Terminal::instance().addLog(
                "[REPLAYWORLD] status loaded=" + std::string(result.value("loaded", false) ? "1" : "0") +
                " outcome=ok");
        } else {
            Terminal::instance().addLog("[REPLAYWORLD] " + action + " ok");
        }
    };
    Terminal::instance().registerCommand({
        "replayworld",
        "Non-destructive replay-world session, overrides, inserted objects and independent cameras",
        "replayworld <action> [key=value ...]",
        handler
    });
    Terminal::instance().registerCommand({
        "replay.world",
        "Alias for replayworld non-destructive replay-world editing",
        "replay.world <action> [key=value ...]",
        handler
    });
}

// ── C02 discoverable native capabilities ────────────────────────────────────

void registerCapabilities() {
    using CapabilityRegistry::ArgumentInfo;
    struct Entry {
        const char* name;
        const char* description;
        const char* result;
        std::vector<ArgumentInfo> args;
        const char* sideEffects;
        const char* reversibility;
        bool persistent;
        std::vector<std::string> events;
        const char* example;
    };
    auto arg = [](const std::string& name, const std::string& type, bool required,
                  const std::string& desc) {
        ArgumentInfo info;
        info.name = name;
        info.type = type;
        info.required = required;
        info.description = desc;
        return info;
    };
    const std::vector<Entry> entries = {
        {"replay.world.open",
         "Load a verified recorded gameplay world into a non-destructive replay-world session.",
         "state",
         {arg("project_id", "string", true, "C01 project id"),
          arg("replay_path", "string", true, "verified C05 recording path"),
          arg("create", "boolean", false, "create project if missing")},
         "verifies source and opens/creates C01 project", "non-destructive to source recording",
         true, {"replay.world.opened"}, "replayworld open project_id=c06-edits replay_path=replays/recordings/x.replaylog.jsonl create=1"},
        {"replay.world.status", "Read current replay-world session/source/camera metadata.",
         "json", {}, "read-only", "read-only", false, {}, "replayworld status"},
        {"replay.world.objects", "List stable recorded object identities and addresses plus inserted objects/cameras.",
         "objects", {}, "read-only", "read-only", false, {"replay.world.objects.listed"}, "replayworld objects"},
        {"replay.world.seek", "Seek to a source tick or fractional tick and reconstruct layered state.",
         "state", {arg("tick", "number", true, "source tick or fractional tick")},
         "updates session tick and replay preview; emits reconstructed state",
         "read-only source; view state only", false,
         {"replay.world.seeked", "replay.world.state.reconstructed"}, "replayworld seek tick=60.5"},
        {"replay.world.scrub", "Scrub forward/backward by a relative tick delta.",
         "state", {arg("delta_ticks", "number", true, "signed tick delta")},
         "updates session tick and replay preview; emits reconstructed state",
         "reversible by opposite scrub", false,
         {"replay.world.seeked", "replay.world.state.reconstructed"}, "replayworld scrub delta_ticks=-30"},
        {"replay.world.reconstruct", "Reconstruct actual layered world state at a tick or fractional time.",
         "state", {arg("tick", "number", false, "optional tick; default current")},
         "emits replay.world.state.reconstructed", "read-only", false,
         {"replay.world.state.reconstructed"}, "replayworld reconstruct tick=60.5"},
        {"replay.world.reconstruct_source", "Validate a C05 recording and deterministically reconstruct source state at time without mutating the live session.",
         "state", {arg("replay_path", "string", true, "recording path"),
                   arg("tick", "number", true, "source tick or fractional tick"),
                   arg("project_id", "string", false, "optional project overrides to evaluate read-only")},
         "reads source and optional project state; no live session/source mutation",
         "read-only", false, {"replay.world.state.reconstructed"},
         "replayworld reconstruct-source replay_path=replays/recordings/x.replaylog.jsonl tick=60"},
        {"replay.world.compare", "Compare expected versus actual reconstructed world state at source time.",
         "comparison", {arg("tick", "number", true, "source tick or fractional tick"),
                        arg("expected", "json", true, "expected top-level field map")},
         "emits compared result", "read-only", false,
         {"replay.world.state.compared"}, "replayworld compare tick=60 expected={\"camera_fov\":110}"},
        {"replay.world.override", "Persist a non-destructive property override track through C01/C04.",
         "operation_result",
         {arg("target_id", "string", true, "recorded/inserted id or stable address"),
          arg("property", "string", true, "property name"),
          arg("value", "json", true, "value"),
          arg("interpolation", "string", false, "interpolation"),
          arg("author", "string", false, "author")},
         "submits C01 property.define/property.keyframe; emits creative.* and replay.world.override.set",
         "reversible by C01 undo", true,
         {"replay.world.override.set", "creative.keyframe.created"},
         "replayworld override target_id=actor:foo property=visible value=false"},
        {"replay.world.effect_visibility", "Persist visibility override for recorded effects (event id, effect:event, effect_type:type).",
         "operation_result", {arg("target", "string", true, "effect id/type"),
                              arg("visible", "boolean", true, "visibility")},
         "submits C01/C04 override", "reversible by C01 undo", true,
         {"replay.world.effects.updated", "replay.world.override.set"},
         "replayworld effect-visibility target=effect_type:impact_world visible=0"},
        {"replay.world.insert", "Insert an additional light, image or object into the edited world.",
         "operation_result",
         {arg("object_id", "string", true, "stable inserted id"),
          arg("kind", "string", true, "light|image|object"),
          arg("position", "json", false, "position [x,y,z]"),
          arg("color", "json", false, "color [r,g,b,a]"),
          arg("intensity", "number", false, "light intensity"),
          arg("radius", "number", false, "radius"),
          arg("name", "string", false, "display name")},
         "submits C01 create and C04 tracks", "reversible by C01 delete/undo", true,
         {"replay.world.object.inserted", "replay.world.override.set"},
         "replayworld insert object_id=key_light kind=light position=[1,2,3] intensity=4"},
        {"replay.world.camera_create", "Create an independent editable camera object.",
         "operation_result",
         {arg("camera_id", "string", true, "camera id (camera-main default convention)"),
          arg("name", "string", false, "display name"),
          arg("author", "string", false, "author")},
         "submits C01 create", "reversible by C01 delete/undo", true,
         {"replay.world.camera.created"}, "replayworld camera-create camera_id=cam_intro name=Intro"},
        {"replay.world.camera_set", "Set base independent camera position/rotation/roll/fov/name/enabled.",
         "operation_result",
         {arg("camera_id", "string", true, "camera id"),
          arg("property", "string", true, "position|rotation|roll|fov|name|enabled"),
          arg("value", "json", true, "value"),
          arg("author", "string", false, "author")},
         "submits C01 set/C04 track", "reversible by C01 undo", true,
         {"replay.world.camera.updated"},
         "replayworld camera-set camera_id=cam_intro property=fov value=60"},
        {"replay.world.camera_keyframe", "Commit a camera property keyframe through C04 shared property owner.",
         "operation_result",
         {arg("camera_id", "string", true, "camera id"),
          arg("property", "string", true, "position|rotation|roll|fov"),
          arg("time_us", "integer", true, "time in microseconds"),
          arg("value", "json", true, "value"),
          arg("interpolation", "string", false, "interpolation"),
          arg("author", "string", false, "author")},
         "submits C01 property.define/property.keyframe", "reversible by C01 undo", true,
         {"replay.world.camera.keyframed", "creative.keyframe.created"},
         "replayworld camera-keyframe camera_id=cam_intro property=fov time_us=0 value=70 interpolation=linear"},
        {"replay.world.camera_activate", "Select recorded, independent camera id, or fly camera for playback.",
         "boolean", {arg("camera_id", "string", true, "recorded|fly|camera id")},
         "view state only", "reversible by selecting another camera", false,
         {"replay.world.camera.activated"}, "replayworld camera-activate camera_id=cam_intro"},
        {"replay.world.camera_track", "Track a recorded/inserted object from an independent camera.",
         "operation_result",
         {arg("camera_id", "string", true, "camera id"),
          arg("target_id", "string", true, "stable object id or none"),
          arg("offset", "json", false, "look offset"),
          arg("author", "string", false, "author")},
         "submits C01/C04 tracking tracks", "reversible by setting none/undo", true,
         {"replay.world.camera.tracked"},
         "replayworld camera-track camera_id=cam_intro target_id=actor:foo offset=[0,0,1]"},
        {"replay.world.camera_evaluate", "Evaluate independent camera property tracks at source time through C04.",
         "camera",
         {arg("camera_id", "string", true, "camera id or recorded"),
          arg("time_us", "integer", true, "time in microseconds")},
         "emits replay.world.camera.evaluated", "read-only", false,
         {"replay.world.camera.evaluated"},
         "replayworld camera-evaluate camera_id=cam_intro time_us=250000"},
        {"replay.world.fly", "Update fly-camera state using map-editor-style forward/right/up/look controls.",
         "camera",
         {arg("action", "string", true, "on|off|set|move|rotate|input|status"),
          arg("forward", "number", false, "forward axis"),
          arg("right", "number", false, "right axis"),
          arg("up", "number", false, "up axis"),
          arg("dt", "number", false, "delta seconds"),
          arg("x", "number", false, "x position (set)"),
          arg("y", "number", false, "y position (set)"),
          arg("z", "number", false, "z position (set)"),
          arg("yaw", "number", false, "yaw degrees"),
          arg("pitch", "number", false, "pitch degrees"),
          arg("roll", "number", false, "roll degrees"),
          arg("fov", "number", false, "field of view")},
         "updates session view state; emits replay.world.fly.updated", "view state only", false,
         {"replay.world.fly.updated"}, "replayworld fly action=input forward=1 dt=0.1"},
        {"replay.world.close", "Close the non-destructive replay-world session.",
         "boolean", {}, "clears session memory; source untouched", "view state only", false,
         {"replay.world.closed"}, "replayworld close"},
    };
    for (const Entry& e : entries) {
        CapabilityRegistry::Capability existing;
        if (CapabilityRegistry::find(e.name, &existing)) continue;
        CapabilityRegistry::Capability cap;
        cap.name = e.name;
        cap.namespaceName = "replay.world";
        cap.kind = "native";
        cap.sourceLocation = "src/replay/replay-world.cpp";
        cap.owner = "src/replay/replay-world.cpp -> C01 CreativeKernel + C04 property evaluation";
        cap.description = e.description;
        cap.args = e.args;
        cap.returnType = e.result;
        cap.permission = e.name;
        cap.sideEffects = e.sideEffects;
        cap.reversibility = e.reversibility;
        cap.persistentState = e.persistent;
        cap.emittedEvents = e.events;
        cap.example = e.example;
        cap.contexts = {"console", "lua"};
        cap.contextLabel = "console+lua";
        cap.remoteSafe = false;
        cap.authority = "C01 creative kernel operation journal/state and C04 property/keyframe evaluator";
        cap.failure = "returns false with reason/error; source recording never rewritten";
        cap.category = "replay";
        cap.dateAdded = "2026-12-16";
        CapabilityRegistry::registerNativeCapability(
            cap, [name = std::string(e.name)](const std::vector<std::string>& rawArgs,
                                               std::string& error) {
                json opts = json::object();
                if (!rawArgs.empty()) {
                    std::string joined;
                    for (const auto& part : rawArgs) {
                        if (!joined.empty()) joined.push_back(' ');
                        joined += part;
                    }
                    bool parsedObject = false;
                    try {
                        json probe = json::parse(joined);
                        if (probe.is_object()) { opts = probe; parsedObject = true; }
                    } catch (...) {}
                    if (!parsedObject) {
                        for (size_t i = 0; i < rawArgs.size(); ++i) {
                            const std::string& token = rawArgs[i];
                            const size_t eq = token.find('=');
                            if (eq != std::string::npos) {
                                opts[token.substr(0, eq)] =
                                    parseConsoleValue(token.substr(eq + 1));
                            } else if (i + 1 < rawArgs.size()) {
                                opts[token] = parseConsoleValue(rawArgs[++i]);
                            }
                        }
                    }
                }
                json result = json::object();
                const bool ok = capabilityCall(name, opts, result, error);
                if (!ok) {
                    if (error.empty()) error = "replay-world operation failed";
                    return false;
                }
                return true;
            });
    }
}

// ── Lua bindings (installed into creative table; wrapped by LuauRuntime) ────

namespace {

json luaValueToJson(lua_State* state, int index, int depth) {
    if (depth > 16) return nullptr;
    const int type = lua_type(state, index);
    if (type == LUA_TNIL) return nullptr;
    if (type == LUA_TBOOLEAN) return lua_toboolean(state, index) != 0;
    if (type == LUA_TNUMBER) {
        const double value = lua_tonumber(state, index);
        if (std::isfinite(value) && std::floor(value) == value &&
            std::fabs(value) < 9.0e15)
            return static_cast<int64_t>(value);
        return value;
    }
    if (type == LUA_TSTRING) {
        size_t length = 0;
        const char* text = lua_tolstring(state, index, &length);
        return text ? std::string(text, length) : std::string();
    }
    if (type == LUA_TTABLE) {
        const int absolute = index < 0 ? lua_gettop(state) + index + 1 : index;
        bool allArray = true;
        int count = 0;
        lua_pushnil(state);
        while (lua_next(state, absolute) != 0) {
            ++count;
            if (lua_type(state, -2) != LUA_TNUMBER) allArray = false;
            lua_pop(state, 1);
        }
        if (allArray && count > 0) {
            json array = json::array();
            for (int i = 1; i <= count; ++i) {
                lua_rawgeti(state, absolute, i);
                array.push_back(luaValueToJson(state, -1, depth + 1));
                lua_pop(state, 1);
            }
            return array;
        }
        json object = json::object();
        lua_pushnil(state);
        while (lua_next(state, absolute) != 0) {
            if (lua_type(state, -2) == LUA_TSTRING) {
                size_t length = 0;
                const char* text = lua_tolstring(state, -2, &length);
                const std::string key = text ? std::string(text, length) : std::string();
                object[key] = luaValueToJson(state, -1, depth + 1);
            }
            lua_pop(state, 1);
        }
        return object;
    }
    return nullptr;
}

void jsonToLua(lua_State* state, const json& value) {
    if (value.is_null()) lua_pushnil(state);
    else if (value.is_boolean()) lua_pushboolean(state, value.get<bool>() ? 1 : 0);
    else if (value.is_number_unsigned())
        lua_pushnumber(state, static_cast<double>(value.get<uint64_t>()));
    else if (value.is_number_integer())
        lua_pushnumber(state, static_cast<double>(value.get<int64_t>()));
    else if (value.is_number_float()) lua_pushnumber(state, value.get<double>());
    else if (value.is_string()) lua_pushstring(state, value.get<std::string>().c_str());
    else if (value.is_array()) {
        lua_createtable(state, static_cast<int>(value.size()), 0);
        int index = 1;
        for (const auto& item : value) {
            jsonToLua(state, item);
            lua_rawseti(state, -2, index++);
        }
    } else if (value.is_object()) {
        lua_createtable(state, 0, static_cast<int>(value.size()));
        for (auto it = value.begin(); it != value.end(); ++it) {
            lua_pushstring(state, it.key().c_str());
            jsonToLua(state, it.value());
            lua_settable(state, -3);
        }
    } else lua_pushnil(state);
}

int lReplayWorldCall(lua_State* state) {
    const char* opPtr = lua_tostring(state, lua_upvalueindex(1));
    const std::string operation = opPtr ? opPtr : "replay.world.status";
    json options = json::object();
    if (lua_gettop(state) >= 1 && lua_type(state, 1) == LUA_TTABLE)
        options = luaValueToJson(state, 1, 0);
    else if (lua_gettop(state) >= 1) {
        lua_pushnil(state);
        lua_pushstring(state, "expected an options table");
        return 2;
    }
    if (!options.is_object()) {
        lua_pushnil(state);
        lua_pushstring(state, "options table must have string keys");
        return 2;
    }
    json result = json::object();
    std::string error;
    if (!capabilityCall(operation, options, result, error)) {
        lua_pushnil(state);
        lua_pushstring(state, error.empty() ? "replay-world operation failed" : error.c_str());
        return 2;
    }
    jsonToLua(state, result);
    return 1;
}

} // namespace

void installLuauBindings(lua_State* state) {
    lua_getglobal(state, "creative");
    if (!lua_istable(state, -1)) {
        lua_pop(state, 1);
        return;
    }
    struct Binding { const char* field; const char* operation; };
    const Binding bindings[] = {
        {"replayworld_open", "replay.world.open"},
        {"replayworld_status", "replay.world.status"},
        {"replayworld_objects", "replay.world.objects"},
        {"replayworld_seek", "replay.world.seek"},
        {"replayworld_scrub", "replay.world.scrub"},
        {"replayworld_reconstruct", "replay.world.reconstruct"},
        {"replayworld_reconstruct_source", "replay.world.reconstruct_source"},
        {"replayworld_compare", "replay.world.compare"},
        {"replayworld_override", "replay.world.override"},
        {"replayworld_effect_visibility", "replay.world.effect_visibility"},
        {"replayworld_insert", "replay.world.insert"},
        {"replayworld_camera_create", "replay.world.camera_create"},
        {"replayworld_camera_set", "replay.world.camera_set"},
        {"replayworld_camera_keyframe", "replay.world.camera_keyframe"},
        {"replayworld_camera_activate", "replay.world.camera_activate"},
        {"replayworld_camera_track", "replay.world.camera_track"},
        {"replayworld_camera_evaluate", "replay.world.camera_evaluate"},
        {"replayworld_fly", "replay.world.fly"},
        {"replayworld_close", "replay.world.close"},
    };
    for (const Binding& b : bindings) {
        lua_pushstring(state, b.operation);
        lua_pushcclosure(state, lReplayWorldCall, "replay_world", 1);
        lua_setfield(state, -2, b.field);
    }
    lua_pop(state, 1);
}

} // namespace ReplayWorld
