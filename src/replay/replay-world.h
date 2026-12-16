// 2026-12-16
/* purpose
* C06 non-destructive replay-world editing and independent cameras
* (R-REPLAY-WORLD-01, issue-55a96d192b8b).
* Loads a verified C05 schema-v2 recording, reconstructs source frames at
* integer or fractional presentation times, and layers C01-persisted / C04-
* evaluated overrides, inserted objects/lights, effect visibility and
* independent camera tracks without ever mutating the source recording.
* Does NOT own the C05 stream format, C01 operation kernel, C04 property /
* keyframe evaluation, video-editor project store, or renderer primitives.
*/
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include "replay/replay-scene.h"

class Camera;
struct lua_State;

namespace ReplayWorld {

constexpr const char* kVersion = "c06-replay-world/1";

// Generalized worker-safe presentation state. Pure data: no GL/rendering or
// live-session mutation; C07/C09 renderers consume this struct from preview or
// background export workers.
struct PresentationCamera {
    bool valid = false;
    bool keyframed = false;
    std::string mode;       // recorded | independent | fly
    std::string source;     // recorded | independent | fly
    std::string camera_id;
    std::string tracked_target_id;
    glm::vec3 position{0.0f};
    glm::vec3 front{1.0f, 0.0f, 0.0f};
    glm::vec3 tracked_target_position{0.0f};
    float pitch = 0.0f;
    float roll = 0.0f;
    float yaw = 0.0f;
    float fov = 70.0f;
    float tracked_target_distance = 0.0f;
    glm::quat quaternion{1.0f, 0.0f, 0.0f, 0.0f};
    std::vector<std::string> keyframed_properties;
    nlohmann::json tracking = nlohmann::json::object();
};

struct PresentationInsertedObject {
    std::string id;
    std::string address;
    std::string kind;
    std::string name;
    std::string material;
    glm::vec3 position{0.0f};
    glm::vec3 size{1.0f};
    glm::vec3 rotation{0.0f};
    float yaw = 0.0f;
    float roll = 0.0f;
    float radius = 1.0f;
    float intensity = 1.0f;
    float fov = 60.0f;
    glm::vec4 color{1.0f, 1.0f, 1.0f, 1.0f};
    bool visible = true;
    bool enabled = true;
    bool overridden = false;
};

struct PresentationEntity {
    std::string id;
    std::string address;
    std::string kind;
    std::string label;
    std::string asset_id;
    std::string owner_id;
    glm::vec3 position{0.0f};
    glm::vec3 velocity{0.0f};
    glm::vec3 angular_velocity{0.0f};
    glm::vec3 scale{1.0f};
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec4 color{1.0f, 1.0f, 1.0f, 1.0f};
    float alpha = 1.0f;
    float radius = 0.0f;
    float intensity = 0.0f;
    float lifetime = 0.0f;
    float age = 0.0f;
    bool active = true;
    bool visible = true;
    bool overridden = false;
    nlohmann::json state = nlohmann::json::object();
};

struct PresentationHudElement {
    std::string id;
    std::string address;
    std::string kind;
    std::string text;
    bool visible = true;
    float value = 0.0f;
    float max_value = 0.0f;
    float x = 0.0f;
    float y = 0.0f;
};

struct PresentationAnimation {
    uint32_t actor_id = 0;
    std::string animation_name;
    std::string action_id;
    std::string action_definition_id;
    uint32_t action_start_tick = 0;
    int action_phase_tick = -1;
    uint32_t rng_state = 0;
    uint32_t spawn_generation = 0;
    uint32_t transform_epoch = 0;
    nlohmann::json raw = nlohmann::json::object();
};

struct PresentationLifecycle {
    std::string entity_id;
    std::string kind;
    std::string event;
    std::string source_id;
    glm::vec3 position{0.0f};
    int tick = 0;
};

struct PresentationAsset {
    std::string id;
    std::string type;
    std::string path;
    std::string shader_name;
    std::string source;
    std::vector<ReplayMaterialReference> materials;
};

struct PresentationWeapon {
    std::string actor_id;
    std::string actor_address;
    std::string weapon_name;
    std::string weapon_model_path;
    int current_ammo = 0;
    int reserve_ammo = 0;
    bool shooting = false;
    bool reloading = false;
};

struct PresentationProjectile {
    std::string source; // effect | entity
    std::string id;
    std::string event_address;
    std::string type;
    glm::vec3 position{0.0f};
    glm::vec3 velocity{0.0f};
    glm::vec3 from{0.0f};
    glm::vec3 to{0.0f};
    float radius = 0.0f;
    glm::vec4 color{1.0f, 1.0f, 1.0f, 1.0f};
    float alpha = 1.0f;
    int spawn_tick = 0;
    float lifetime = 0.0f;
    std::string source_actor_id;
    std::string target_actor_id;
    bool visible = true;
};

struct PresentationFrame {
    bool ok = false;
    std::string error;
    std::string replay_path;
    std::string source_hash;
    std::string map_path;
    std::string map_name;
    std::string map_identity;
    std::string record_id;
    std::string source_kind;
    std::string schema_version;
    std::string source_format;
    uint32_t tick_rate = 60;
    uint32_t total_ticks = 0;
    int source_tick = 0;
    double fractional_tick = 0.0;
    std::int64_t time_us = 0;
    std::int64_t track_time_us = 0;
    std::uint64_t project_revision = 0;
    std::string project_content_hash;
    std::string state_hash;
    // Supported scene with overrides applied; hidden actors/effects are omitted
    // from scene and listed in hidden_*_ids (their ids also remain in state).
    ReplaySceneFrame scene;
    std::vector<PresentationInsertedObject> inserted;
    std::vector<PresentationEntity> entities;
    std::vector<PresentationHudElement> hud;
    std::vector<PresentationAnimation> actor_ext;
    std::vector<PresentationLifecycle> lifecycle;
    std::vector<PresentationAsset> assets;
    std::vector<PresentationWeapon> weapons;
    std::vector<PresentationProjectile> projectiles;
    nlohmann::json lighting = nlohmann::json::object();
    nlohmann::json world = nlohmann::json::object();
    PresentationCamera camera;
    PresentationCamera recorded_camera;
    std::vector<PresentationCamera> cameras;
    std::vector<std::string> hidden_actor_ids;
    std::vector<std::string> hidden_effect_ids;
    nlohmann::json unsupported_categories = nlohmann::json::array();
    nlohmann::json unsupported_details = nlohmann::json::array();
    nlohmann::json categories_present = nlohmann::json::array();
    nlohmann::json coverage = nlohmann::json::object();
    int actor_count = 0;
    int visible_actor_count = 0;
    int hidden_actor_count = 0;
    int effect_count = 0;
    int visible_effect_count = 0;
    int hidden_effect_count = 0;
    int entity_count = 0;
    int visible_entity_count = 0;
    int inserted_count = 0;
    int weapon_count = 0;
    int projectile_count = 0;
    int hud_count = 0;
    int asset_count = 0;
    bool immutable_source = true;
    nlohmann::json state = nlohmann::json::object();
};

bool open(const std::string& projectId, const std::string& replayPath,
          bool createProject, nlohmann::json& result, std::string& error);
void close();
bool isLoaded();
std::string projectId();
std::string replayPath();
std::string sourceHash();
uint32_t tickRate();
uint32_t totalTicks();
double currentTick();
std::string cameraMode();
std::string activeCameraId();

nlohmann::json statusJson();
nlohmann::json objectsJson();
bool seekTick(double tick, nlohmann::json& result, std::string& error,
              const char* action);
bool scrub(double deltaTicks, nlohmann::json& result, std::string& error);
void syncPlaybackTick(double tick);
nlohmann::json reconstructAt(double tick, std::string* error = nullptr);
bool compareAt(double tick, const nlohmann::json& expected,
               nlohmann::json& result, std::string& error);

// C09 offline deterministic reconstruction: validates the source recording
// and returns source (or optional project-overridden) state at tick without
// mutating or depending on the live replay-world session.
bool reconstructSource(const std::string& replayPath, double tick,
                       const std::string& projectId, nlohmann::json& result,
                       std::string& error);

// Generalized worker-safe presentation reconstruction (C06 -> C07/C09). Pass
// projectStateOverride to avoid project/kernel access in background workers;
// pass trackTimeUs >= 0 to evaluate C04 camera/override tracks at project
// timeline time while sampling the source at fractionalTick. Strict camera
// selection: empty/"recorded" selects the recorded camera; "fly" uses the live
// fly state when available; any other id must name a C01 camera object.
bool reconstructPresentation(const std::string& replayPath, double fractionalTick,
                             const std::string& projectId,
                             const std::string& cameraId,
                             const nlohmann::json* projectStateOverride,
                             PresentationFrame& out, std::string& error,
                             std::int64_t trackTimeUs = -1);
nlohmann::json presentationToJson(const PresentationFrame& frame);
// Validates a direct schema-v2 recording and returns its import manifest
// without loading scene frames into memory or mutating any session.
bool describeRecording(const std::string& replayPath, nlohmann::json& manifest,
                       std::string& error);

bool setOverride(const std::string& targetId, const std::string& property,
                 const nlohmann::json& value, const std::string& interpolation,
                 const std::string& author, nlohmann::json& result,
                 std::string& error);
bool setEffectVisibility(const std::string& target, bool visible,
                         const std::string& author, nlohmann::json& result,
                         std::string& error);
bool insertObject(const std::string& objectId, const std::string& kind,
                  const nlohmann::json& options, const std::string& author,
                  nlohmann::json& result, std::string& error);
bool createCamera(const std::string& cameraId, const std::string& name,
                  const std::string& author, nlohmann::json& result,
                  std::string& error);
bool setCameraProperty(const std::string& cameraId, const std::string& property,
                       const nlohmann::json& value, const std::string& author,
                       nlohmann::json& result, std::string& error);
bool cameraKeyframe(const std::string& cameraId, const std::string& property,
                    std::int64_t timeUs, const nlohmann::json& value,
                    const std::string& interpolation, const std::string& author,
                    nlohmann::json& result, std::string& error);
bool activateCamera(const std::string& cameraId, nlohmann::json& result,
                    std::string& error);
bool trackCamera(const std::string& cameraId, const std::string& targetId,
                 const glm::vec3& offset, const std::string& author,
                 nlohmann::json& result, std::string& error);
nlohmann::json evaluateCamera(const std::string& cameraId, std::int64_t timeUs,
                              std::string* error = nullptr);
bool flyCommand(const std::string& action, const nlohmann::json& options,
                nlohmann::json& result, std::string& error);

// Shared operation entrypoint used by native capabilities and Lua bindings.
bool capabilityCall(const std::string& operation, const nlohmann::json& options,
                    nlohmann::json& result, std::string& error);

// Engine/renderer integration hooks. Source recording data is never modified.
bool applyPresentation(const ReplaySceneFrame& input, ReplaySceneFrame& output);
bool applyActiveCamera(Camera& camera, float dt);
bool flyControls(Camera& camera, float dt, float forward, float right,
                 float up, float speedMultiplier);
bool isEffectVisible(const ReplayEffectEvent& effect);
void renderPresentationMarkers(const Camera& camera);
nlohmann::json presentationMarkers();

void registerCommands();
void registerCapabilities();
void installLuauBindings(lua_State* state);

} // namespace ReplayWorld
