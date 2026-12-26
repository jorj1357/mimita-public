// 2026-12-16
/* purpose
* C09 real 3D replay frame provider (R-C09-REAL3D-01).
* Parent workers spawn mimita.exe --export-replay <provider manifest>; the
* child reconstructs each requested source time through C06
* ReplayWorld::reconstructPresentation and renders it with the existing engine
* offscreen replay renderer/FBO. No diagnostic or placeholder pixels are
* generated here; any missing source/map/camera/asset produces a typed error.
* Does NOT edit recording files, mutate a live replay-world session, or encode
* the final C09 composition.
*/
#include "physics/config.h"
#include "replay/replay-frame-provider.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <thread>
#include <string>
#include <unordered_set>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <GLFW/glfw3.h>
#include <nlohmann/json.hpp>

#include "camera.h"
#include "combat/weapon-model-cache.h"
#include "debug/debug-log.h"
#include "debug/debug-visuals.h"
#include "engine/engine-tick.h"
#include "engine/engine.h"
#include "game/file-bridge-module.h"
#include "game/game-state.h"
#include "game/resident-state-module.h"
#include "render/dynamic-light.h"
#include "render/post-fx.h"
#include "replay/replay-capture.h"
#include "replay/replay.h"
#include "replay/replay-export-target.h"
#include "replay/replay-export.h"
#include "replay/replay-world.h"
#include "terminal/terminal-state.h"
#include "world/world-gltf-loader.h"
#include "world/world.h"

using json = nlohmann::json;
namespace fs = std::filesystem;

extern ReplayExportJob gJob;

namespace ReplayFrameProvider {
namespace {

double nowMs()
{
    return std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

bool readJsonFile(const std::string& path, json& out, std::string& error)
{
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) {
        error = "cannot open " + path;
        return false;
    }
    try {
        out = json::parse(in);
    } catch (const std::exception& ex) {
        error = std::string("invalid JSON: ") + ex.what();
        return false;
    }
    return out.is_object();
}

bool writeJsonFile(const std::string& path, const json& value)
{
    std::error_code ec;
    const fs::path p(path);
    if (p.has_parent_path()) fs::create_directories(p.parent_path(), ec);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) return false;
    const std::string text = value.dump(2) + "\n";
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    out.flush();
    return out.good();
}

json vec3Json(const glm::vec3& v)
{
    return json::array({v.x, v.y, v.z});
}

json quatJson(const glm::quat& q)
{
    return json::array({q.x, q.y, q.z, q.w});
}

struct StoredFrame {
    ReplaySceneFrame scene;
    ReplayWorld::PresentationCamera camera;
    std::vector<ReplayWorld::PresentationInsertedObject> inserted;
};

struct SyntheticState {
    bool active = false;
    int width = 0;
    int height = 0;
    std::string layerId;
    std::string replayPath;
    std::string cameraId;
    std::string resultPath;
    std::string rawPath;
    std::string sourceHash;
    std::string mapPath;
    std::string mapName;
    std::string recordId;
    uint32_t tickRate = 60;
    uint32_t totalTicks = 0;
    double reconstructMs = 0.0;
    double initMs = 0.0;
    double frameLoopMs = 0.0;
    double engineTicksMs = 0.0;
    std::vector<StoredFrame> frames;
    json frameMeta = json::array();
    std::vector<double> engineTickMs;
};

SyntheticState gState;
std::mutex gStateMutex;

int currentFrameIndex()
{
    if (gState.frames.empty()) return -1;
    int idx = static_cast<int>(REPLAY_PLAYER.currentTick());
    if (idx < 0) idx = 0;
    if (idx >= static_cast<int>(gState.frames.size()))
        idx = static_cast<int>(gState.frames.size()) - 1;
    return idx;
}

json errorResult(const std::string& code, const std::string& message,
                 int framesRendered = 0)
{
    return json{
        {"schema", kResultSchema},
        {"ok", false},
        {"error_code", code},
        {"error", message},
        {"frames_rendered", framesRendered}};
}

bool failResult(const std::string& resultPath, const std::string& code,
                const std::string& message, std::string& error, int framesRendered = 0)
{
    error = code + ": " + message;
    json result = errorResult(code, message, framesRendered);
    if (!gState.sourceHash.empty()) result["source_hash"] = gState.sourceHash;
    if (!gState.mapPath.empty()) result["map_path"] = gState.mapPath;
    if (!gState.replayPath.empty()) result["replay_path"] = gState.replayPath;
    if (!gState.layerId.empty()) result["layer_id"] = gState.layerId;
    writeJsonFile(resultPath, result);
    return false;
}

bool waitForProviderWeaponModels(const std::vector<StoredFrame>& frames)
{
    std::vector<std::shared_ptr<PendingWeaponModel>> assets;
    std::unordered_set<std::string> paths;
    for (const StoredFrame& frame : frames) {
        for (const ReplayActorState& actor : frame.scene.actors) {
            if (!actor.weaponModelPath.empty() && paths.insert(actor.weaponModelPath).second)
                assets.push_back(WeaponModelCache::instance().request(actor.weaponModelPath));
        }
    }
    if (assets.empty()) return true;
    Debug::warn(Debug::Category::Replay,
        "[C09-PROVIDER] waiting for %zu replay weapon model(s)\n", assets.size());
    const double deadline = nowMs() + 30000.0;
    for (;;) {
        WeaponModelCache::instance().finalizeWeaponModelsIfReady();
        bool allReady = true;
        for (const auto& asset : assets) {
            if (!asset || !asset->ready.load()) { allReady = false; continue; }
            if (!asset->loadOk) {
                Debug::error(Debug::Category::Replay,
                    "[C09-PROVIDER] FAILED: weapon model could not load %s\n",
                    asset->path.c_str());
                return false;
            }
            if (!asset->gpuUploaded) allReady = false;
        }
        if (allReady) return true;
        if (nowMs() >= deadline) {
            Debug::error(Debug::Category::Replay,
                "[C09-PROVIDER] FAILED: timed out waiting for replay weapon models\n");
            return false;
        }
        glfwPollEvents();
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
}

bool parseRequest(const json& manifest, LayerRenderRequest& out,
                  json& projectState, std::string& projectId,
                  std::string& cameraId, std::string& error)
{
    if (!manifest.is_object() || manifest.value("schema", std::string()) != kManifestSchema) {
        error = "provider manifest schema mismatch";
        return false;
    }
    out.layer_id = manifest.value("layer_id", std::string());
    out.replay_path = manifest.value("replay_path", std::string());
    out.camera_id = manifest.value("camera_id", std::string());
    cameraId = out.camera_id;
    projectId = manifest.value("project_id", std::string());
    projectState = manifest.value("project_state", json::object());
    if (!projectState.is_object()) {
        error = "provider project_state must be an object";
        return false;
    }
    if (!manifest.contains("frames") || !manifest["frames"].is_array() ||
        manifest["frames"].empty()) {
        error = "provider manifest frames must be a non-empty array";
        return false;
    }
    if (manifest["frames"].size() > 36000) {
        error = "provider manifest exceeds frame bound";
        return false;
    }
    out.frames.clear();
    for (const auto& item : manifest["frames"]) {
        if (!item.is_object()) {
            error = "provider frame entry must be an object";
            return false;
        }
        FrameRequest req;
        req.output_index = item.value("output_index", 0);
        req.timeline_us = item.value("timeline_us", static_cast<int64_t>(0));
        req.source_time_us = item.value("source_time_us", static_cast<int64_t>(-1));
        req.track_time_us = item.value("track_time_us", static_cast<int64_t>(-1));
        if (!item.contains("source_time_us") || !item["source_time_us"].is_number_integer() ||
            req.source_time_us < 0) {
            error = "provider frame requires non-negative integer source_time_us";
            return false;
        }
        out.frames.push_back(req);
    }
    return true;
}

bool buildSyntheticPresentation(const LayerRenderRequest& request,
                                const json& projectState,
                                const std::string& projectId,
                                const std::string& cameraId,
                                const json& describe,
                                ReplayClip& clip,
                                json& frameMetaOut,
                                double& reconstructMs,
                                std::string& errorCode,
                                std::string& error)
{
    const uint32_t tickRate = describe.value("tick_rate", 60u);
    const uint64_t totalTicks = describe.value("total_ticks", 0ULL);
    const std::string mapPath = describe.value("map_path", std::string());
    if (tickRate == 0 || totalTicks == 0) {
        errorCode = "source-invalid";
        error = "source recording has no ticks or invalid tick rate";
        return false;
    }
    if (mapPath.empty() || !fs::is_regular_file(mapPath)) {
        errorCode = "map-load-failed";
        error = "recorded map path missing or unreadable: " + mapPath;
        return false;
    }
    const double maxTick = static_cast<double>(totalTicks - 1);
    const double t0 = nowMs();
    gState.frames.clear();
    gState.frames.reserve(request.frames.size());
    gState.frameMeta = json::array();
    frameMetaOut = json::array();
    clip = ReplayClip{};
    clip.header.version = 1;
    clip.header.tickRate = tickRate;
    clip.header.tickCount = static_cast<uint32_t>(request.frames.size());
    std::strncpy(clip.header.mapName,
                 describe.value("map_name", std::string("mimita")).c_str(),
                 sizeof(clip.header.mapName) - 1);
    clip.mapPath = mapPath;
    clip.sceneFrames.resize(request.frames.size());

    for (size_t i = 0; i < request.frames.size(); ++i) {
        const FrameRequest& req = request.frames[i];
        const double sourceTimeSec = static_cast<double>(req.source_time_us) / 1000000.0;
        const double fractionalTick = sourceTimeSec * static_cast<double>(tickRate);
        if (!std::isfinite(fractionalTick) || fractionalTick < -1e-6 ||
            fractionalTick > maxTick + 1e-4) {
            errorCode = "source-time-invalid";
            error = "requested source time " + std::to_string(req.source_time_us) +
                    "us maps to tick " + std::to_string(fractionalTick) +
                    " outside recording range 0.." + std::to_string(maxTick);
            return false;
        }
        ReplayWorld::PresentationFrame pf;
        std::string reconstructError;
        if (!ReplayWorld::reconstructPresentation(
                request.replay_path, std::clamp(fractionalTick, 0.0, maxTick),
                projectId, cameraId, &projectState, pf, reconstructError,
                req.track_time_us)) {
            errorCode = (reconstructError.find("camera") != std::string::npos)
                ? "camera-invalid"
                : (reconstructError.find("source") != std::string::npos ||
                   reconstructError.find("asset") != std::string::npos)
                    ? "source-invalid" : "reconstruct-failed";
            error = reconstructError.empty() ? "C06 presentation reconstruction failed"
                                             : reconstructError;
            return false;
        }
        if (!pf.ok) {
            errorCode = "reconstruct-failed";
            error = pf.error.empty() ? "C06 presentation frame not ok" : pf.error;
            return false;
        }
        if (!pf.camera.valid) {
            errorCode = "camera-invalid";
            error = "C06 presentation has no evaluated camera";
            return false;
        }
        if (pf.map_path.empty() || !fs::is_regular_file(pf.map_path)) {
            errorCode = "map-load-failed";
            error = "C06 presentation map path missing: " + pf.map_path;
            return false;
        }
        if (pf.map_path != mapPath) {
            errorCode = "map-load-failed";
            error = "presentation map path mismatch";
            return false;
        }
        StoredFrame stored;
        stored.scene = pf.scene;
        stored.scene.tick = pf.source_tick;
        stored.scene.time = static_cast<float>(pf.time_us) / 1000000.0f;
        stored.camera = pf.camera;
        stored.inserted = pf.inserted;
        gState.frames.push_back(std::move(stored));

        ReplaySceneFrame triggerFrame;
        triggerFrame.tick = static_cast<int>(i);
        triggerFrame.time = static_cast<float>(req.source_time_us) / 1000000.0f;
        triggerFrame.effects = pf.scene.effects;
        clip.sceneFrames[i] = std::move(triggerFrame);

        json visibleActorIds = json::array();
        for (const ReplayActorState& actor : pf.scene.actors)
            visibleActorIds.push_back(actor.id);
        json visibleEffectIds = json::array();
        for (const ReplayEffectEvent& fx : pf.scene.effects) {
            if (fx.eventId != 0) visibleEffectIds.push_back(std::to_string(fx.eventId));
            else visibleEffectIds.push_back(fx.type + ":" + std::to_string(fx.spawnTick));
        }
        json actorsMeta = json::array();
        for (const ReplayActorState& actor : pf.scene.actors) {
            json parts = json::array();
            for (uint8_t pi = 0; pi < actor.bodyPartCount; ++pi) {
                const ReplayBodyPartState& part = actor.bodyParts[pi];
                parts.push_back({
                    {"part_id", part.partId}, {"parent_part_id", part.parentPartId},
                    {"position", vec3Json(part.position)},
                    {"rotation", json::array({part.rotation.x, part.rotation.y,
                                             part.rotation.z, part.rotation.w})},
                    {"scale", vec3Json(part.scale)}});
            }
            json animation = json::object();
            for (const auto& anim : pf.actor_ext) {
                if ((!actor.id.empty() && std::to_string(anim.actor_id) == actor.id) ||
                    (actor.type == "player" && anim.actor_id == 0)) {
                    animation = {
                        {"animation_name", anim.animation_name},
                        {"action_id", anim.action_id},
                        {"action_definition_id", anim.action_definition_id},
                        {"action_start_tick", anim.action_start_tick},
                        {"action_phase_tick", anim.action_phase_tick},
                        {"rng_state", anim.rng_state},
                        {"spawn_generation", anim.spawn_generation},
                        {"transform_epoch", anim.transform_epoch}};
                    break;
                }
            }
            actorsMeta.push_back({
                {"id", actor.id}, {"name", actor.name}, {"type", actor.type},
                {"address", "actor:" + actor.id},
                {"model_path", actor.modelPath}, {"outfit_path", actor.outfitPath},
                {"character_name", actor.characterName}, {"avatar_name", actor.avatarName},
                {"weapon_name", actor.weaponName},
                {"weapon_model_path", actor.weaponModelPath},
                {"position", vec3Json(actor.position)},
                {"rotation", vec3Json(actor.rotation)},
                {"velocity", vec3Json(actor.velocity)},
                {"scale", actor.sizeScale}, {"health", actor.health},
                {"dead", actor.dead}, {"grounded", actor.grounded},
                {"shooting", actor.shooting}, {"reloading", actor.reloading},
                {"body_parts", parts}, {"animation", animation}});
        }
        json effectsMeta = json::array();
        for (const ReplayEffectEvent& fx : pf.scene.effects) {
            effectsMeta.push_back({
                {"event_id", fx.eventId}, {"type", fx.type}, {"label", fx.label},
                {"position", vec3Json(fx.position)}, {"from", vec3Json(fx.from)},
                {"to", vec3Json(fx.to)}, {"direction", vec3Json(fx.direction)},
                {"spawn_tick", fx.spawnTick}, {"lifetime", fx.lifetime},
                {"alpha", fx.alpha}, {"radius", fx.radius}, {"scale", vec3Json(fx.scale)},
                {"asset_id", fx.assetId}, {"source_actor_id", fx.sourceActorId},
                {"target_actor_id", fx.targetActorId}, {"visible", true}});
        }
        json insertedMeta = json::array();
        for (const auto& item : pf.inserted) {
            insertedMeta.push_back({
                {"id", item.id}, {"address", item.address}, {"kind", item.kind},
                {"name", item.name}, {"position", vec3Json(item.position)},
                {"size", vec3Json(item.size)}, {"rotation", vec3Json(item.rotation)},
                {"radius", item.radius}, {"intensity", item.intensity},
                {"color", json::array({item.color.r, item.color.g, item.color.b, item.color.a})},
                {"visible", item.visible}, {"enabled", item.enabled},
                {"overridden", item.overridden}});
        }
        json meta = {
            {"output_index", req.output_index},
            {"actors", actorsMeta},
            {"effects", effectsMeta},
            {"inserted", insertedMeta},
            {"timeline_us", req.timeline_us},
            {"track_time_us", pf.track_time_us},
            {"source_tick", pf.source_tick},
            {"fractional_tick", pf.fractional_tick},
            {"source_time_us", req.source_time_us},
            {"time_us", pf.time_us},
            {"replay_path", pf.replay_path},
            {"source_hash", pf.source_hash},
            {"map_path", pf.map_path},
            {"map_name", pf.map_name},
            {"map_identity", pf.map_identity},
            {"record_id", pf.record_id},
            {"source_kind", pf.source_kind},
            {"schema_version", pf.schema_version},
            {"source_format", pf.source_format},
            {"tick_rate", pf.tick_rate},
            {"total_ticks", pf.total_ticks},
            {"state_hash", pf.state_hash},
            {"camera_id", pf.camera.camera_id},
            {"camera_mode", pf.camera.mode},
            {"camera_source", pf.camera.source},
            {"camera_keyframed", pf.camera.keyframed},
            {"camera_position", vec3Json(pf.camera.position)},
            {"camera_quaternion", quatJson(pf.camera.quaternion)},
            {"camera_rotation", json::array({pf.camera.pitch, pf.camera.roll, pf.camera.yaw})},
            {"camera_roll", pf.camera.roll},
            {"camera_fov", pf.camera.fov},
            {"camera_front", vec3Json(pf.camera.front)},
            {"visible_actor_ids", visibleActorIds},
            {"hidden_actor_ids", pf.hidden_actor_ids},
            {"visible_effect_ids", visibleEffectIds},
            {"hidden_effect_ids", pf.hidden_effect_ids},
            {"actor_count", pf.actor_count},
            {"visible_actor_count", pf.visible_actor_count},
            {"hidden_actor_count", pf.hidden_actor_count},
            {"effect_count", pf.effect_count},
            {"visible_effect_count", pf.visible_effect_count},
            {"hidden_effect_count", pf.hidden_effect_count},
            {"inserted_count", pf.inserted_count},
            {"entity_count", pf.entity_count},
            {"weapon_count", pf.weapon_count},
            {"projectile_count", pf.projectile_count},
            {"hud_count", pf.hud_count},
            {"asset_count", pf.asset_count},
            {"lighting", pf.lighting},
            {"reconstruct_ms", 0.0},
        };
        gState.frameMeta.push_back(meta);
    }
    reconstructMs = nowMs() - t0;
    // Store per-frame reconstruct timing as average; total is reported globally.
    const double avg = request.frames.empty() ? 0.0 : reconstructMs / request.frames.size();
    for (auto& meta : gState.frameMeta) meta["reconstruct_ms"] = avg;
    frameMetaOut = gState.frameMeta;
    return true;
}

} // namespace

bool isManifestJson(const json& parsed)
{
    return parsed.is_object() && parsed.value("schema", std::string()) == kManifestSchema;
}

bool isManifestPath(const std::string& path)
{
    if (path.empty()) return false;
    std::error_code ec;
    if (!fs::is_regular_file(path, ec)) return false;
    const std::string name = fs::path(path).filename().string();
    const std::string suffix = ".manifest.json";
    if (name.size() >= suffix.size() &&
        name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0)
        return true;
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) return false;
    std::string text;
    char buf[4096];
    while (in) {
        in.read(buf, sizeof(buf));
        text.append(buf, static_cast<size_t>(in.gcount()));
    }
    return text.find(kManifestSchema) != std::string::npos &&
           text.find("\"frames\"") != std::string::npos;
}

bool syntheticCaptureActive()
{
    return gState.active;
}

const ReplaySceneFrame* syntheticSceneFrame()
{
    if (!gState.active) return nullptr;
    const int idx = currentFrameIndex();
    if (idx < 0) return nullptr;
    return &gState.frames[static_cast<size_t>(idx)].scene;
}

void applySyntheticCamera(Camera& camera)
{
    if (!gState.active) return;
    const int idx = currentFrameIndex();
    if (idx < 0) return;
    const ReplayWorld::PresentationCamera& pc = gState.frames[static_cast<size_t>(idx)].camera;
    if (!pc.valid) return;
    glm::quat q = pc.quaternion;
    if (!std::isfinite(q.w) || glm::length(q) < 1e-6f) q = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    q = glm::normalize(q);
    glm::vec3 front = q * glm::vec3(0.0f, 0.0f, -1.0f);
    if (glm::length(front) < 1e-5f) front = glm::vec3(1.0f, 0.0f, 0.0f);
    front = glm::normalize(front);
    glm::vec3 upBase = glm::vec3(0.0f, 0.0f, 1.0f) -
                       front * glm::dot(front, glm::vec3(0.0f, 0.0f, 1.0f));
    if (glm::length(upBase) < 1e-4f) {
        upBase = glm::vec3(0.0f, 1.0f, 0.0f) -
                 front * glm::dot(front, glm::vec3(0.0f, 1.0f, 0.0f));
    }
    if (glm::length(upBase) < 1e-4f) upBase = glm::vec3(1.0f, 0.0f, 0.0f);
    upBase = glm::normalize(upBase);
    glm::vec3 upActual = q * glm::vec3(0.0f, 1.0f, 0.0f);
    if (glm::length(upActual) < 1e-5f) upActual = upBase;
    upActual = glm::normalize(upActual);
    const float angle = std::acos(std::clamp(glm::dot(upBase, upActual), -1.0f, 1.0f));
    const float sign = glm::dot(glm::cross(upBase, upActual), front) < 0.0f ? -1.0f : 1.0f;
    camera.pos = pc.position;
    camera.front = front;
    camera.up = upBase;
    camera.right = glm::normalize(glm::cross(front, upBase));
    camera.yaw = glm::degrees(std::atan2(front.y, front.x));
    camera.pitch = glm::degrees(std::asin(std::clamp(front.z, -1.0f, 1.0f)));
    camera.roll = glm::degrees(angle * sign);
    camera.fov = std::isfinite(pc.fov) ? std::clamp(pc.fov, 1.0f, 179.0f) : 70.0f;
    camera.punchPitch = 0.0f;
    camera.punchYaw = 0.0f;
    camera.weaponRecoilPitch = 0.0f;
    camera.weaponRecoilYaw = 0.0f;
    camera.sway = Camera::CameraSwayState{};
}

void renderSyntheticInserted(const Camera& camera)
{
    if (!gState.active) return;
    const int idx = currentFrameIndex();
    if (idx < 0) return;
    const auto& inserted = gState.frames[static_cast<size_t>(idx)].inserted;
    int lightIndex = 0;
    for (const auto& item : inserted) {
        if (!item.visible || !item.enabled) continue;
        const std::string& kind = item.kind;
        const float radius = std::max(0.05f, item.radius);
        const float drawRadius = kind == "light"
            ? std::clamp(radius * 0.08f, 0.25f, 2.0f)
            : std::clamp(kind == "image" ? 0.8f : radius, 0.25f, 4.0f);
        glm::vec3 scale(1.0f);
        if (kind == "object") scale = glm::max(item.size, glm::vec3(0.1f));
        else if (kind == "image") scale = glm::vec3(1.0f, 0.15f, 0.65f);
        DebugVis::drawFilledSphere(camera, item.position, drawRadius, item.color, scale);
        if (kind == "light") {
            DynamicLightManager::instance().updateProjectileVisualLight(
                910000u + static_cast<uint32_t>(lightIndex++), true, item.position,
                glm::vec3(item.color.x, item.color.y, item.color.z),
                item.intensity, radius);
        }
    }
}

void noteEngineTickMs(double ms)
{
    if (!gState.active) return;
    gState.engineTicksMs += ms;
    gState.engineTickMs.push_back(ms);
}

void resetSyntheticState()
{
    gState = SyntheticState{};
}

bool completeSyntheticCapture(const std::string& raw_path,
                              const std::string& result_path)
{
    if (!gState.active) return false;
    gState.frameLoopMs = gState.engineTicksMs;
    bool ok = gJob.state == ReplayExportJob::Capturing ||
              gJob.state == ReplayExportJob::Done;
    std::string errorCode;
    std::string error;
    const uint64_t expectedBytes = static_cast<uint64_t>(gState.width) *
        static_cast<uint64_t>(gState.height) * 3ULL *
        static_cast<uint64_t>(gState.frames.size());
    std::error_code ec;
    const uint64_t rawBytes = fs::is_regular_file(raw_path, ec)
        ? static_cast<uint64_t>(fs::file_size(raw_path, ec)) : 0ULL;
    if (rawBytes != expectedBytes) {
        ok = false;
        errorCode = "frame-provider-truncated";
        error = "raw frame byte count mismatch: actual=" + std::to_string(rawBytes) +
                " expected=" + std::to_string(expectedBytes);
    }
    if (!ok) {
        json result = errorResult(errorCode.empty() ? "frame-provider-failed" : errorCode,
                                  error.empty() ? "capture did not complete" : error,
                                  static_cast<int>(std::min<uint64_t>(
                                      rawBytes / std::max<uint64_t>(1, static_cast<uint64_t>(gState.width) *
                                                                       gState.height * 3ULL),
                                      gState.frames.size())));
        result["replay_path"] = gState.replayPath;
        result["layer_id"] = gState.layerId;
        writeJsonFile(result_path, result);
        gJob.errorMsg = error;
        gJob.state = ReplayExportJob::Failed;
        return true;
    }
    const uint64_t rbFrames = static_cast<uint64_t>(std::min<size_t>(gState.frames.size(),
        static_cast<size_t>(std::max(0u, gJob.capturedTicks))));
    const double readbackMs = gExportTimingTotals.readPixelsMs;
    const double rawWriteMs = gExportTimingTotals.copyMs;
    const double engineTicks = gState.engineTicksMs;
    const double renderMs = std::max(0.0, engineTicks - readbackMs - rawWriteMs);
    json result = {
        {"schema", kResultSchema},
        {"ok", true},
        {"layer_id", gState.layerId},
        {"replay_path", gState.replayPath},
        {"camera_id", gState.cameraId},
        {"source_hash", gState.sourceHash},
        {"map_path", gState.mapPath},
        {"map_name", gState.mapName},
        {"record_id", gState.recordId},
        {"tick_rate", gState.tickRate},
        {"total_ticks", gState.totalTicks},
        {"width", gState.width},
        {"height", gState.height},
        {"raw_path", raw_path},
        {"raw_bytes", rawBytes},
        {"frame_count", gState.frames.size()},
        {"frames_rendered", rbFrames},
        {"expected_frame_bytes", static_cast<uint64_t>(gState.width) *
            gState.height * 3ULL},
        {"init_ms", gState.initMs},
        {"reconstruct_ms", gState.reconstructMs},
        {"render_ms", renderMs},
        {"readback_ms", readbackMs},
        {"raw_write_ms", rawWriteMs},
        {"frame_loop_ms", gState.frameLoopMs},
        {"render_pass_ms", gExportTimingTotals.renderMs},
        {"engine_frame_total_ms", gExportTimingTotals.totalMs},
        {"frames", gState.frameMeta},
    };
    if (!writeJsonFile(result_path, result)) {
        gJob.errorMsg = "cannot write provider result metadata";
        gJob.state = ReplayExportJob::Failed;
        return true;
    }
    gJob.state = ReplayExportJob::Done;
    return true;
}

bool runManifestSubprocess(Engine& engine, const std::string& manifestPath,
                           const std::string& resultPath, int width, int height)
{
    resetSyntheticState();
    const double initStart = nowMs();
    json manifest;
    std::string error;
    if (!readJsonFile(manifestPath, manifest, error)) {
        failResult(resultPath, "frame-provider-init-failed", error, error);
        gJob.state = ReplayExportJob::Failed;
        return false;
    }
    LayerRenderRequest request;
    json projectState;
    std::string projectId, cameraId;
    if (!parseRequest(manifest, request, projectState, projectId, cameraId, error)) {
        failResult(resultPath, "frame-provider-init-failed", error, error);
        gJob.state = ReplayExportJob::Failed;
        return false;
    }
    if (width <= 0 || height <= 0) {
        width = manifest.value("width", 0);
        height = manifest.value("height", 0);
    }
    if (width <= 0 || height <= 0 || width > 3840 || height > 2160) {
        failResult(resultPath, "frame-provider-init-failed",
                   "provider output dimensions invalid", error);
        gJob.state = ReplayExportJob::Failed;
        return false;
    }
    gState.active = true;
    gState.width = width;
    gState.height = height;
    gState.layerId = request.layer_id;
    gState.replayPath = request.replay_path;
    gState.cameraId = request.camera_id;
    gState.resultPath = resultPath;

    json describe;
    std::string describeError;
    if (!ReplayWorld::describeRecording(request.replay_path, describe, describeError)) {
        failResult(resultPath, "source-invalid",
                   describeError.empty() ? "source validation failed" : describeError, error);
        gJob.state = ReplayExportJob::Failed;
        resetSyntheticState();
        return false;
    }
    gState.sourceHash = describe.value("source_hash", std::string());
    gState.mapPath = describe.value("map_path", std::string());
    gState.mapName = describe.value("map_name", std::string());
    gState.recordId = describe.value("record_id", std::string());
    gState.tickRate = describe.value("tick_rate", 60u);
    gState.totalTicks = static_cast<uint32_t>(describe.value("total_ticks", 0ULL));

    ReplayClip syntheticClip;
    json frameMeta;
    std::string errorCode;
    if (!buildSyntheticPresentation(request, projectState, projectId, cameraId,
                                    describe, syntheticClip, frameMeta,
                                    gState.reconstructMs, errorCode, error)) {
        failResult(resultPath, errorCode, error, error);
        gJob.state = ReplayExportJob::Failed;
        resetSyntheticState();
        return false;
    }

    // Same hidden-window/offscreen setup as the existing real replay export.
    glfwShowWindow(engine.window());
    glfwSetWindowSize(engine.window(), width, height);
    glfwPollEvents();
    int framebufferWidth = width;
    int framebufferHeight = height;
    glfwGetFramebufferSize(engine.window(), &framebufferWidth, &framebufferHeight);
    engine.renderer->width = std::max(framebufferWidth, 1);
    engine.renderer->height = std::max(framebufferHeight, 1);
    PostFX::instance().initFBO(engine.renderer->width, engine.renderer->height);
    // Offscreen capture never needs a visible child window; hide it so C07
    // interaction and background exports are not obscured.
    glfwHideWindow(engine.window());
    glfwPollEvents();

    if (!loadWorldFromGLB(THE_WORLD, gState.mapPath.c_str())) {
        failResult(resultPath, "map-load-failed",
                   "loadWorldFromGLB failed for " + gState.mapPath, error);
        gJob.state = ReplayExportJob::Failed;
        resetSyntheticState();
        return false;
    }
    if (!waitForProviderWeaponModels(gState.frames)) {
        failResult(resultPath, "asset-missing",
                   "recorded weapon model asset did not load", error);
        gJob.state = ReplayExportJob::Failed;
        resetSyntheticState();
        return false;
    }
    WORLD_LOADED = true;
    ACTIVE_MAP_PATH = gState.mapPath;
    if (mimita::game::gameStatePtr()) *mimita::game::gameStatePtr() = GAME_PLAYING;

    if (!REPLAY_PLAYER.loadClip(std::move(syntheticClip))) {
        failResult(resultPath, "frame-provider-init-failed",
                   "synthetic provider clip rejected by replay player", error);
        gJob.state = ReplayExportJob::Failed;
        resetSyntheticState();
        return false;
    }
    const uint32_t totalFrames = static_cast<uint32_t>(gState.frames.size());
    gJob = ReplayExportJob{};
    gJob.state = ReplayExportJob::Capturing;
    gJob.jsonPath = manifestPath;
    gJob.totalTicks = totalFrames;
    gJob.capturedTicks = 0;
    gJob.exportTick = 0.0f;
    gJob.capWidth = width;
    gJob.capHeight = height;
    gJob.outputWidth = width;
    gJob.outputHeight = height;
    gJob.outputPath = resultPath;
    gJob.rawTempPath = manifest.value("raw_path", std::string());
    gJob.startTimeSec = replayExportNowSec();
    gState.rawPath = gJob.rawTempPath;
    replayExportTimingReset();
    gExportTimingTotals = ReplayExportFrameTimings{};
    if (gState.rawPath.empty()) {
        failResult(resultPath, "frame-provider-init-failed",
                   "provider manifest raw_path missing", error);
        gJob.state = ReplayExportJob::Failed;
        resetSyntheticState();
        return false;
    }
    std::error_code ec;
    if (fs::path(gState.rawPath).has_parent_path())
        fs::create_directories(fs::path(gState.rawPath).parent_path(), ec);
    gJob.rawFile = mimita::game::openFileWrite(gState.rawPath.c_str());
    if (!gJob.rawFile) {
        failResult(resultPath, "frame-provider-init-failed",
                   "cannot open provider raw frame output " + gState.rawPath, error);
        gJob.state = ReplayExportJob::Failed;
        resetSyntheticState();
        return false;
    }
    if (!replayExportTargetInit(width, height)) {
        mimita::game::closeFileHandle(gJob.rawFile);
        gJob.rawFile = 0;
        failResult(resultPath, "frame-provider-init-failed",
                   "offscreen replay export FBO creation failed", error);
        gJob.state = ReplayExportJob::Failed;
        resetSyntheticState();
        return false;
    }
    REPLAY_PLAYER.seekToTick(0);
    // Pre-seed the camera for frame 0; the synthetic camera hook applies the
    // exact C06 quaternion/roll/fov for every rendered synthetic frame.
    if (mimita::game::cameraPtr()) applySyntheticCamera(*mimita::game::cameraPtr());
    // Provider mode uses the existing world rendering path, not the gameplay
    // HUD/UI pass; skip menu overlays through the capture hook in UI code.
    gExportConfig.ui.chat = false;
    gExportConfig.ui.chatBubbles = false;
    gState.initMs = nowMs() - initStart;

    int iterations = 0;
    const int maxIterations = static_cast<int>(totalFrames) * 8 + 600;
    while (gJob.state == ReplayExportJob::Capturing && iterations < maxIterations) {
        const double t0 = nowMs();
        engineTick(engine);
        noteEngineTickMs(nowMs() - t0);
        ++iterations;
    }
    if (gJob.state == ReplayExportJob::Capturing) {
        failResult(resultPath, "frame-provider-timeout",
                   "provider render loop did not complete", error,
                   static_cast<int>(gJob.capturedTicks));
        gJob.state = ReplayExportJob::Failed;
    }
    if (gJob.rawFile) {
        mimita::game::closeFileHandle(gJob.rawFile);
        gJob.rawFile = 0;
    }
    replayExportTargetDestroy();
    const bool ok = gJob.state == ReplayExportJob::Done;
    resetSyntheticState();
    return ok;
}

bool renderLayerFrames(const LayerRenderRequest& request,
                       const json& project_state,
                       const std::string& project_id,
                       int width, int height,
                       const std::string& raw_path,
                       json& out_meta,
                       std::string& error_code,
                       std::string& error,
                       const std::function<bool()>& cancelled)
{
    out_meta = json::object();
    error_code.clear();
    error.clear();
    if (request.replay_path.empty()) {
        error_code = "source-invalid";
        error = "replay_path required";
        return false;
    }
    if (request.frames.empty()) {
        error_code = "frame-provider-unavailable";
        error = "no frames requested for replay layer";
        return false;
    }
    if (width <= 0 || height <= 0 || width > 3840 || height > 2160) {
        error_code = "frame-provider-init-failed";
        error = "provider output dimensions invalid";
        return false;
    }
    if (raw_path.empty()) {
        error_code = "frame-provider-init-failed";
        error = "provider raw_path required";
        return false;
    }
    std::error_code ec;
    if (fs::path(raw_path).has_parent_path())
        fs::create_directories(fs::path(raw_path).parent_path(), ec);
    const std::string manifest_path = raw_path + ".manifest.json";
    const std::string result_path = raw_path + ".meta.json";
    fs::remove(manifest_path, ec);
    fs::remove(result_path, ec);
    fs::remove(raw_path, ec);

    json manifest = {
        {"schema", kManifestSchema},
        {"layer_id", request.layer_id},
        {"replay_path", request.replay_path},
        {"camera_id", request.camera_id},
        {"project_id", project_id},
        {"project_state", project_state},
        {"width", width},
        {"height", height},
        {"raw_path", raw_path},
        {"frames", json::array()},
    };
    for (const FrameRequest& frame : request.frames) {
        manifest["frames"].push_back({
            {"output_index", frame.output_index},
            {"timeline_us", frame.timeline_us},
            {"source_time_us", frame.source_time_us},
            {"track_time_us", frame.track_time_us},
        });
    }
    if (!writeJsonFile(manifest_path, manifest)) {
        error_code = "frame-provider-init-failed";
        error = "cannot write provider manifest";
        return false;
    }

#ifdef _WIN32
    char exePathBuf[MAX_PATH] = {};
    if (!GetModuleFileNameA(nullptr, exePathBuf, MAX_PATH)) {
        error_code = "frame-provider-unavailable";
        error = "GetModuleFileName failed for provider child";
        return false;
    }
    std::string cmd = "\"" + std::string(exePathBuf) + "\" --export-replay \"" +
        manifest_path + "\" --output \"" + result_path + "\" --width " +
        std::to_string(width) + " --height " + std::to_string(height);
    std::vector<char> cmdMutable(cmd.begin(), cmd.end());
    cmdMutable.push_back('\0');
    STARTUPINFOA si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    const BOOL started = CreateProcessA(nullptr, cmdMutable.data(), nullptr, nullptr,
                                        FALSE, CREATE_NO_WINDOW, nullptr, nullptr,
                                        &si, &pi);
    if (!started) {
        error_code = "frame-provider-unavailable";
        error = "CreateProcess failed for provider child: " +
                std::to_string(GetLastError());
        return false;
    }
    CloseHandle(pi.hThread);
    const double startMs = nowMs();
    const double timeoutMs = 900000.0;
    bool processDone = false;
    bool wasCancelled = false;
    bool artifactsReady = false;
    double artifactsReadySince = 0.0;
    const uint64_t expectedBytes = static_cast<uint64_t>(width) * height * 3ULL *
        static_cast<uint64_t>(request.frames.size());
    for (;;) {
        const DWORD wait = WaitForSingleObject(pi.hProcess, 50);
        if (wait == WAIT_OBJECT_0) {
            processDone = true;
            break;
        }
        if (cancelled && cancelled()) {
            wasCancelled = true;
            TerminateProcess(pi.hProcess, 1);
            WaitForSingleObject(pi.hProcess, 2000);
            break;
        }
        if (nowMs() - startMs > timeoutMs) {
            TerminateProcess(pi.hProcess, 2);
            WaitForSingleObject(pi.hProcess, 2000);
            break;
        }
        if (!artifactsReady && fs::is_regular_file(result_path, ec)) {
            json probe;
            std::string probeError;
            if (readJsonFile(result_path, probe, probeError) &&
                probe.value("ok", false)) {
                const uint64_t rawBytesSeen = fs::is_regular_file(raw_path, ec)
                    ? static_cast<uint64_t>(fs::file_size(raw_path, ec)) : 0ULL;
                if (rawBytesSeen == expectedBytes) {
                    artifactsReady = true;
                    artifactsReadySince = nowMs();
                }
            }
        }
        if (artifactsReady && nowMs() - artifactsReadySince >= 250.0) {
            // Engine/static teardown after a completed capture can corrupt the
            // heap or hang; both artifacts are already complete and validated,
            // so terminate the finished child and consume them.
            TerminateProcess(pi.hProcess, 0);
            WaitForSingleObject(pi.hProcess, 2000);
            processDone = true;
            break;
        }
    }
    DWORD exitCode = 1;
    GetExitCodeProcess(pi.hProcess, &exitCode);
    CloseHandle(pi.hProcess);
    if (wasCancelled) {
        fs::remove(manifest_path, ec);
        fs::remove(result_path, ec);
        error_code = "cancelled";
        error = "provider render cancelled";
        return false;
    }
    json result;
    std::string readError;
    const bool haveResult = readJsonFile(result_path, result, readError);
    fs::remove(manifest_path, ec);
    fs::remove(result_path, ec);
    if (!processDone) {
        error_code = "frame-provider-timeout";
        error = "provider child timed out";
        return false;
    }
    if (!haveResult) {
        error_code = "frame-provider-crashed";
        error = "provider child produced no result metadata (exit=" +
                std::to_string(exitCode) + "): " + readError;
        return false;
    }
    if (!result.value("ok", false)) {
        error_code = result.value("error_code", std::string("frame-provider-crashed"));
        error = result.value("error", std::string("provider failed"));
        out_meta = result;
        return false;
    }
    // The child engine can hit a heap-corruption fault during process static
    // teardown (exit 0xC0000374) after it has already flushed complete result
    // metadata and raw RGB frames. Trust the completed artifacts after byte
    // validation rather than discarding a valid render at process exit.
    if (exitCode != 0)
        result["child_exit_code"] = static_cast<std::uint64_t>(exitCode);
    const uint64_t actualBytes = fs::is_regular_file(raw_path, ec)
        ? static_cast<uint64_t>(fs::file_size(raw_path, ec)) : 0ULL;
    if (actualBytes != expectedBytes) {
        error_code = "frame-provider-truncated";
        error = "provider raw frame size mismatch: actual=" +
                std::to_string(actualBytes) + " expected=" +
                std::to_string(expectedBytes);
        out_meta = result;
        return false;
    }
    out_meta = std::move(result);
    return true;
#else
    (void)cancelled;
    error_code = "frame-provider-unavailable";
    error = "provider child spawning is Windows-only";
    return false;
#endif
}

} // namespace ReplayFrameProvider
