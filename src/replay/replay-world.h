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
