// 2026-12-15
/* purpose
* Console commands and shared session helpers for presentation-complete replay
* recording: record_start/record_stop, replay.verify[/_latest], and
* replay.inspect[/_latest]. Reuses the existing ReplayRecorder / ReplayPlayer
* owners and the replay-capture schema-v2 stream.
* DOES NOT own replay ring storage, capture schema internals or export encoding.
*/
#include "map/map-mesh-types.h"
#include "replay/replay-capture.h"
#include "replay/replay.h"
#include "replay/replay-io.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <utility>

#include "combat/weapon-system.h"
#include "config/player-settings.h"
#include "devtools/terminal.h"
#include "game/job-bridge-module.h"
#include "render/lighting-config.h"
#include "terminal/terminal-state.h"
#include "world/world.h"

#include "world/world-render.h"
namespace {
// Verification/inspection open and read recording + journal files. OS file
// opens can stall for seconds on Windows (observed >17s CreateFileA in
// NtCreateFile on a freshly stopped recording), so they must never run on the
// game frame thread. The host Jobs capability runs each job with a lifetime
// lease; the mutex serializes heavy I/O when multiple jobs are submitted.
std::mutex gReplayCaptureIoMutex;

bool queueReplayCaptureIo(std::function<void()> work, const char* tag) {
    if (!work) return false;
    return mimita::game::runDetached(
        [work = std::move(work)]() {
            std::lock_guard<std::mutex> lock(gReplayCaptureIoMutex);
            work();
        },
        tag);
}
} // namespace

namespace ReplayCapture {

bool startInteractiveRecording(ReplayRecorder& recorder,
                               const std::string& sourceKind,
                               std::string* error) {
    if (recorder.isRecording()) {
        if (error) *error = "already_recording";
        return false;
    }
    if (ACTIVE_MAP_PATH.empty()) {
        if (error) *error = "no_active_map";
        return false;
    }
    configureNextSession(sourceKind.empty() ? "gameplay" : sourceKind, "", true, error);
    recorder.beginRecording(0.0f, "mimita");

    const std::string mapPath = ACTIVE_MAP_PATH;
    const std::string playerPath = "assets/entity/player/default/mimita-char-no-animations-v4.glb";
    const std::string revolverPath = "assets/objects/weapons/mimita-revolver-v1.glb";
    recorder.registerAsset("map:active", "map_glb", mapPath, {}, "basic", "world");
    recorder.registerAsset("model:player", "actor_glb", playerPath, {}, "basic", "player");
    recorder.registerAsset("model:revolver", "weapon_glb", revolverPath, {}, "basic", "weapon");
    const std::string shotgunPath = "assets/objects/weapons/mimita-shotgun-v1.glb";
    recorder.registerAsset("model:shotgun", "weapon_glb", shotgunPath, {}, "basic", "weapon");
    recorder.registerAsset("texture:outfit", "texture", GetPlayerSettings().outfitPath, {}, {}, "outfit");

    ReplayWorldMetadata replayWorld;
    replayWorld.mapAssetId = "map:active";
    replayWorld.mapPath = mapPath;
    for (const Mesh::Batch& batch : THE_WORLD.render().mesh.batches) {
        const std::string materialName = batch.materialName.empty() ? "default" : batch.materialName;
        bool alreadyRegistered = false;
        for (const ReplayMaterialReference& material : replayWorld.materials) {
            if (material.materialName == materialName) {
                alreadyRegistered = true;
                break;
            }
        }
        if (!alreadyRegistered)
            replayWorld.materials.push_back({materialName, "", "basic"});
    }
    recorder.setWorldMetadata(replayWorld);

    ReplayLightingState replayLighting;
    auto& lc = LightingConfig::instance();
    replayLighting.directionalLight = lc.lightDir();
    replayLighting.ambientStrength = lc.ambientStrength();
    replayLighting.diffuseStrength = lc.diffuseStrength();
    replayLighting.edgeDarkness = lc.edgeDarkness();
    replayLighting.edgeWidth = lc.edgeWidth();
    replayLighting.aoDarkness = lc.aoDarkness();
    replayLighting.aoContrast = lc.aoContrast();
    replayLighting.textureContrast = lc.textureContrast();
    replayLighting.textureBrightness = lc.textureBrightness();
    recorder.setLighting(replayLighting);
    return true;
}

std::string stopInteractiveRecording(ReplayRecorder& recorder,
                                     bool alsoExportJson,
                                     std::string* error) {
    if (!recorder.isRecording()) {
        if (error) *error = "not_recording";
        return std::string();
    }
    const std::string streamPath = activeRecordingPath();
    recorder.stopRecording();
    const SessionSummary* summary = lastSessionSummary();
    std::string summaryPath = (summary && !summary->path.empty()) ? summary->path : streamPath;
    std::string jsonPath;
    if (alsoExportJson) {
        jsonPath = generateReplayExportPath();
        if (!recorder.exportToJSON(jsonPath) && error)
            *error = "json_export_failed";
    }
    if (error && summary && !summary->error.empty() && error->empty())
        *error = summary->error;
    if (!jsonPath.empty()) return jsonPath;
    return summaryPath;
}

} // namespace ReplayCapture

void registerReplayRecordingCommands() {
    Terminal::instance().registerCommand({
        "record_start",
        "Start a presentation-complete gameplay recording (schema v2 stream)",
        "record_start [gameplay|test|creative]",
        [](const std::vector<std::string>& args) {
            const std::string kind = args.empty() ? "gameplay" : args[0];
            std::string error;
            if (!ReplayCapture::startInteractiveRecording(REPLAY_RECORDER, kind, &error)) {
                Terminal::instance().addLog("[RECORD] start rejected: " + error);
                return;
            }
            const std::string path = ReplayCapture::activeRecordingPath();
            Terminal::instance().addLog("[RECORD] Recording started (" + kind + ")");
            Terminal::instance().addLog("[RECORD] Stream: " + path);
        }
    });

    Terminal::instance().registerCommand({
        "record_stop",
        "Stop the active recording and finalize the incremental replay stream",
        "record_stop",
        [](const std::vector<std::string>&) {
            std::string error;
            const std::string path = ReplayCapture::stopInteractiveRecording(REPLAY_RECORDER, false, &error);
            if (path.empty()) {
                Terminal::instance().addLog("[RECORD] stop rejected: " + (error.empty() ? "not_recording" : error));
                return;
            }
            const ReplayCapture::SessionSummary* summary = ReplayCapture::lastSessionSummary();
            Terminal::instance().addLog("[RECORD] Recording stopped: " + path);
            if (summary && summary->valid) {
                Terminal::instance().addLog("[RECORD] hash=" + summary->sourceHash +
                    " ticks=" + std::to_string(summary->totalTicks) +
                    " bytes=" + std::to_string(summary->bytes));
            } else if (!error.empty()) {
                Terminal::instance().addLog("[RECORD] warning: " + error);
            }
        }
    });

    Terminal::instance().registerCommand({
        "replay.verify_latest",
        "Queue verification of the newest incremental recording (hash, ticks, coverage, checkpoints)",
        "replay.verify_latest",
        [](const std::vector<std::string>&) {
            const bool queued = queueReplayCaptureIo([]() {
                const bool ok = ReplayCapture::verifyLatest(true);
                std::printf("[REPLAY] verify_latest %s\n", ok ? "OK" : "FAILED");
            }, "replay-verify-latest");
            Terminal::instance().addLog(queued ? "[REPLAY] verify_latest queued"
                                               : "[REPLAY] verify_latest queue rejected");
        }
    });

    Terminal::instance().registerCommand({
        "replay.verify",
        "Queue verification of a replay source file (hash, ticks, coverage, reconstructed state)",
        "replay.verify <path>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog("[REPLAY] usage: replay.verify <path>");
                return;
            }
            const std::string path = args[0];
            const bool queued = queueReplayCaptureIo([path]() {
                const bool ok = ReplayCapture::verifyPath(path, true);
                std::printf("[REPLAY] verify %s: %s\n", ok ? "OK" : "FAILED", path.c_str());
            }, "replay-verify");
            Terminal::instance().addLog(queued ? "[REPLAY] verify queued: " + path
                                               : "[REPLAY] verify queue rejected: " + path);
        }
    });

    Terminal::instance().registerCommand({
        "replay.inspect_latest",
        "Queue reconstruction of recorded state at a tick from the newest recording",
        "replay.inspect_latest <tick>",
        [](const std::vector<std::string>& args) {
            if (args.empty()) {
                Terminal::instance().addLog("[REPLAY] usage: replay.inspect_latest <tick>");
                return;
            }
            const uint32_t tick = (uint32_t)std::max(0, std::atoi(args[0].c_str()));
            const bool queued = queueReplayCaptureIo([tick]() {
                const bool ok = ReplayCapture::inspectPath("", tick, true);
                std::printf("[REPLAY] inspect_latest %s: tick %u\n",
                            ok ? "OK" : "FAILED", tick);
            }, "replay-inspect-latest");
            Terminal::instance().addLog(queued
                ? "[REPLAY] inspect_latest queued: tick " + std::to_string(tick)
                : "[REPLAY] inspect_latest queue rejected");
        }
    });

    Terminal::instance().registerCommand({
        "replay.inspect",
        "Queue reconstruction of recorded state at a tick from a replay source",
        "replay.inspect <path> <tick>",
        [](const std::vector<std::string>& args) {
            if (args.size() < 2) {
                Terminal::instance().addLog("[REPLAY] usage: replay.inspect <path> <tick>");
                return;
            }
            const std::string path = args[0];
            const uint32_t tick = (uint32_t)std::max(0, std::atoi(args[1].c_str()));
            const bool queued = queueReplayCaptureIo([path, tick]() {
                const bool ok = ReplayCapture::inspectPath(path, tick, false);
                std::printf("[REPLAY] inspect %s: %s tick %u\n",
                            ok ? "OK" : "FAILED", path.c_str(), tick);
            }, "replay-inspect");
            Terminal::instance().addLog(queued ? "[REPLAY] inspect queued: " + path
                                               : "[REPLAY] inspect queue rejected: " + path);
        }
    });

    Terminal::instance().registerCommand({
        "replay.capture_info",
        "Print replay capture schema/category matrix",
        "replay.capture_info",
        [](const std::vector<std::string>&) {
            const auto matrix = ReplayCapture::categoryMatrixJson();
            Terminal::instance().addLog("[REPLAY] capture schema=" +
                std::to_string(matrix.value("schema_version", 0)) +
                " categories=" + std::to_string(matrix["required_categories"].size()));
        }
    });
}
