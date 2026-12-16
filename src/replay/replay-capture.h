// 2026-12-15
/* purpose
* Presentation-complete replay capture extension (schema v2): capture
* manifest/categories, stable-ID world entities/HUD/actor-ext/lifecycle,
* incremental append-only .replaylog.jsonl writer + bounded reader, source
* SHA-256 verification and replay lifecycle events.
* This file DOES NOT own replay ring storage, rendering, networking or editor
* project state; it hooks the existing ReplayRecorder/ReplayPlayer owners.
*/
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <nlohmann/json.hpp>

#include "replay/replay-scene.h"

class ReplayRecorder;
class ReplayPlayer;
struct ReplayClip;
struct InputFrame;

namespace ReplayCapture {

constexpr int kSchemaVersion = 2;
constexpr const char* kStreamFormat = "mimita-replay-stream";
constexpr const char* kStreamRecordExtension = ".replaylog.jsonl";
// Required presentation categories and their explicit support status. Every
// recording reports each category as present, absent_supported or unsupported
// (with reason + reconstruction plan).
const std::vector<std::string>& requiredCategories();

struct EntityState {
    std::string entityId;
    std::string kind;
    std::string label;
    std::string assetId;
    std::string ownerId;
    glm::vec3 position{0.0f};
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 velocity{0.0f};
    glm::vec3 angularVelocity{0.0f};
    glm::vec3 scale{1.0f};
    glm::vec4 color{1.0f, 1.0f, 1.0f, 1.0f};
    float alpha = 1.0f;
    float radius = 0.0f;
    float intensity = 0.0f;
    float lifetime = 0.0f;
    float age = 0.0f;
    bool active = true;
    nlohmann::json state = nlohmann::json::object();
};

struct HudElementState {
    std::string elementId;
    std::string kind;
    std::string text;
    bool visible = true;
    float value = 0.0f;
    float maxValue = 0.0f;
    float x = 0.0f;
    float y = 0.0f;
};

struct ActorExtState {
    uint32_t actorId = 0;
    std::string animationName;
    std::string actionId;
    std::string actionDefinitionId;
    uint32_t actionStartTick = 0;
    int actionPhaseTick = -1;
    uint32_t rngState = 0;
    uint32_t spawnGeneration = 0;
    uint32_t transformEpoch = 0;
};

struct LifecycleEvent {
    std::string entityId;
    std::string kind;
    std::string event; // spawn/despawn/death/respawn
    std::string sourceId;
    glm::vec3 position{0.0f};
    int tick = 0;
};

struct SessionSummary {
    bool valid = false;
    std::string recordId;
    std::string sourceKind;
    std::string path;
    std::string sourceHash;
    uint64_t totalTicks = 0;
    uint64_t bytes = 0;
    std::string error;
};

// ── Recorder hooks (called by ReplayRecorder implementation only) ──
bool configureNextSession(const std::string& sourceKind,
                          const std::string& streamingPath,
                          bool streamingEnabled,
                          std::string* error = nullptr);
void onRecordingBegin(ReplayRecorder& recorder, float randomSeed, const char* mapName);
void onRecordingFrame(ReplayRecorder& recorder, uint32_t tick, const InputFrame& input);
void onRecordingSceneCommit(ReplayRecorder& recorder, const ReplaySceneFrame& frame);
void onRecordingSceneFrame(ReplayRecorder& recorder, const ReplaySceneFrame& frame);
void onRecordingStop(ReplayRecorder& recorder);
void onRegisterAsset(ReplayRecorder& recorder, const std::string& id,
                     const std::string& type, const std::string& path,
                     const std::vector<ReplayMaterialReference>& materials,
                     const std::string& shaderName,
                     const std::string& source);
void onSetWorldMetadata(ReplayRecorder& recorder, const ReplayWorldMetadata& world);
void onSetLighting(ReplayRecorder& recorder, const ReplayLightingState& lighting);
void onSoundEvent(ReplayRecorder& recorder, const ReplaySoundEvent& event);
void onKillfeedEvent(ReplayRecorder& recorder, const ReplayKillfeedEvent& event);
void onExportJson(const ReplayRecorder& recorder, nlohmann::json& root);
const SessionSummary* lastSessionSummary();

// ── Live capture APIs (fixed tick / owner events) ──
void recordEntity(const EntityState& state);
void recordEntities(const std::vector<EntityState>& states);
void recordHud(const std::vector<HudElementState>& elements);
void recordActorExt(const ActorExtState& state);
void recordLifecycle(const LifecycleEvent& event);

// ── Source validation / stream loading / player hooks ──
bool validateSourceBeforeLoad(const std::string& path,
                              const nlohmann::json* parsedJsonRoot,
                              std::string* reason,
                              std::string* sourceHash);
void emitSourceRejected(const std::string& path, const std::string& reason,
                        const std::string& expectedHash,
                        const std::string& actualHash,
                        const std::string& context);
void onPlayerLoaded(ReplayPlayer& player, const std::string& path,
                    const std::string& sourceHash);
void onPlayerPlaybackStarted(ReplayPlayer& player);
bool loadStreamClip(const std::string& path, ReplayClip& outClip,
                    std::vector<ReplayAsset>* outAssets,
                    std::string* outMapPath, std::string* outError);
// Expands dirty-actor scene frames (schema v2 JSON export/hash verified) into
// carried full actor state per tick for playback compatibility.
void expandExportJsonFrames(nlohmann::json& root);

// ── Export lifecycle helper hooks ──
std::string onExportStarted(const std::string& sourcePath,
                            const std::string& outputPath,
                            int width, int height,
                            const std::string& sourceHash,
                            const std::string& sourceId);
void onExportProgress(const std::string& jobId, const std::string& sourcePath,
                      uint32_t capturedTicks, uint32_t totalTicks,
                      float progress, const std::string& sourceHash);
void onExportFinished(const std::string& jobId, const std::string& sourcePath,
                      const std::string& outputPath, bool success,
                      const std::string& error, uint32_t frames,
                      uint32_t totalTicks, const std::string& sourceHash,
                      bool validated, const nlohmann::json& validationFields);
std::string activeExportJobId();

// ── Verification / inspection (incremental read, bounded memory) ──
bool verifyPath(const std::string& path, bool verbose);
bool verifyLatest(bool verbose);
bool inspectPath(const std::string& path, uint32_t tick, bool latest);
std::string latestRecordingPath();
std::string activeRecordingPath();
nlohmann::json categoryMatrixJson();

// Shared console recording session helpers (record_start/record_stop/replay.record/replay.stop).
bool startInteractiveRecording(ReplayRecorder& recorder,
                               const std::string& sourceKind,
                               std::string* error = nullptr);
std::string stopInteractiveRecording(ReplayRecorder& recorder,
                                     bool alsoExportJson,
                                     std::string* error = nullptr);

} // namespace ReplayCapture

void registerReplayRecordingCommands();
