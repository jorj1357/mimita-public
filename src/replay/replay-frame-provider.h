// 2026-12-16
/* purpose
* C09 real 3D replay frame provider contract (R-C09-REAL3D-01).
* Spawns the existing engine offscreen replay renderer as a dedicated child
* process, reconstructs every requested source time through C06 worker-safe
* PresentationFrame state, renders real map/actor/weapon/effect/camera frames
* with the engine GL path, and returns typed metadata plus RGB24 frames.
* Does NOT paint placeholder/diagnostic imagery, own C05 recording format,
* mutate the live editor session, or run GL on the editor/export worker thread.
*/
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

struct Engine;
class Camera;
struct ReplaySceneFrame;

namespace ReplayFrameProvider {

constexpr const char* kManifestSchema = "c09-replay-frame-provider/1";
constexpr const char* kResultSchema = "c09-replay-frame-provider-result/1";

struct FrameRequest {
    int output_index = 0;
    std::int64_t timeline_us = 0;
    std::int64_t source_time_us = 0;
    std::int64_t track_time_us = -1;
};

struct LayerRenderRequest {
    std::string layer_id;
    std::string replay_path;
    std::string camera_id;
    std::vector<FrameRequest> frames;
};

// Parent/worker API: runs one process-isolated provider job for a replay layer.
// Raw RGB24 frames are appended top-down in request order to raw_path; metadata
// is returned in out_meta. On failure error_code is one of:
// frame-provider-unavailable, frame-provider-init-failed, frame-provider-timeout,
// frame-provider-crashed, source-invalid, source-time-invalid, map-load-failed,
// camera-invalid, asset-missing, reconstruct-failed, cancelled.
bool renderLayerFrames(const LayerRenderRequest& request,
                       const nlohmann::json& project_state,
                       const std::string& project_id,
                       int width, int height,
                       const std::string& raw_path,
                       nlohmann::json& out_meta,
                       std::string& error_code,
                       std::string& error,
                       const std::function<bool()>& cancelled = {});

bool isManifestPath(const std::string& path);
bool isManifestJson(const nlohmann::json& parsed);

// Child entry called by runExportSubprocess when the --export-replay path is a
// provider manifest. Leaves gJob.state Done on success or Failed on error.
bool runManifestSubprocess(Engine& engine, const std::string& manifest_path,
                           const std::string& result_path, int width, int height);

// Engine child hooks (active only during a provider render job).
bool syntheticCaptureActive();
const ReplaySceneFrame* syntheticSceneFrame();
void applySyntheticCamera(Camera& camera);
void renderSyntheticInserted(const Camera& camera);
bool completeSyntheticCapture(const std::string& raw_path,
                              const std::string& result_path);
void noteEngineTickMs(double ms);
void resetSyntheticState();

} // namespace ReplayFrameProvider
