#!/usr/bin/env python3
"""C09 compositor/real-3D-provider/effects/export static and mutation checks.

The runtime proof is devscripts/scenarios/creative_c09_video_export_v1.json plus
independent decode/PNG/provider-event verification in
devscripts/quality/verify_creative_c09.py. These checks keep the real 3D replay
frame provider contract and C09 compositor/export contract from regressing
without needing a compiler.
"""
from __future__ import annotations

import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CREATIVE = "src/creative/creative-video.cpp"
CREATIVE_H = "src/creative/creative-video.h"
PROVIDER = "src/replay/replay-frame-provider.cpp"
PROVIDER_H = "src/replay/replay-frame-provider.h"
SUBPROCESS = "src/replay/replay-export-subprocess.cpp"
EXPORT = "src/replay/replay-export.cpp"
ENGINE_CAMERA = "src/engine/engine-tick-camera.cpp"
ENGINE_RENDER = "src/engine/engine-tick-render.cpp"
ENGINE_UI = "src/engine/engine-tick-ui.cpp"
SCENARIO = ROOT / "devscripts/scenarios/creative_c09_video_export_v1.json"
ALL_FILES = (CREATIVE, CREATIVE_H, PROVIDER, PROVIDER_H, SUBPROCESS, EXPORT,
             ENGINE_CAMERA, ENGINE_RENDER, ENGINE_UI)


def load_sources() -> dict[str, str]:
    return {path: (ROOT / path).read_text(encoding="utf-8") for path in ALL_FILES}


def check_contract(sources: dict[str, str]) -> list[str]:
    issues: list[str] = []
    source = sources[CREATIVE]
    provider = sources[PROVIDER]
    header = sources[CREATIVE_H]
    scenario = json.loads(SCENARIO.read_text(encoding="utf-8"))

    # ── C09 composition/export contract retained ───────────────────────
    required_creative = [
        "frameToTimeline(", "frameCountForDuration(", "evaluatePropertyTrack(",
        "PropertyTrack::fromJson", "mimita::game::runDetached([input]() {", "validateEncodedOutput(",
        "fullDecode = true", "creative.render.validated",
        "video_editor.export.validated", "creative.render.failed",
        "video_editor.export.failed", "video_editor.export.invalid",
        "video_editor.export.notification.shown", "video_editor.export.open_requested",
        "creative.media.inventory", "creative.media.import_rejected",
        "creative.project.package.created", "creative.project.package.imported",
        "creative.project.package.verified", "creative.render.preview",
        "creative.render.effect_applied", "creative.render.parameter_evaluated",
        "creative.render.replay_frame", "creative.preview.queued",
        "creative.preview.ready", "creative.preview.polled",
        "preview_export_aligned", "decodeMfFrameRgb(",
        "renderCompositionFrame(", "startVideoExport(", "pollVideoExport(",
        "exportAudioFromState(",
        "if (!validateEncodedOutput(outputPath",
        "const Rational timeline = frameToTimeline(i, fps);",
        "if (layer.hasRemap) {",
    ]
    for token in required_creative:
        if token not in source:
            issues.append(f"missing C09 source token: {token}")

    if '"progress", "pipe:1"' in source:
        issues.append("validation uses pipe protocol unsupported by bundled FFmpeg")
    if '"-progress", progressPath' not in source or "decoded frame count missing" not in source:
        issues.append("validation must write progress to a file and require a parsed frame count")
    if 'if (container != "mp4" && container != "mov") {' not in source or "container-unsupported" not in source:
        issues.append("container mapping/AVI-MKV rejection not bounded to supported FFmpeg muxers")
    if 'fs::remove(outputPath, ec);' not in source:
        issues.append("invalid output is not removed before failure completion")
    if "preview_export_aligned" not in source or "decoded_mean_diff" not in source:
        issues.append("preview/export/decoded frame alignment check missing")
    if "audioSyncWithinTolerance" not in source or "audioSyncErrorMs" not in source:
        issues.append("audio/video synchronization tolerance check missing")

    # Adjustment layers operate on accumulated output below only.
    adj_pos = source.find('if (layer.kind == "adjustment")')
    replay_pos = source.find('} else if (layer.kind == "replay") {', adj_pos if adj_pos >= 0 else 0)
    if adj_pos < 0:
        issues.append("adjustment layer branch missing")
    else:
        replay_branch = source.find('} else if (layer.kind == "replay") {', adj_pos)
        adj_block = source[adj_pos:replay_branch] if replay_branch > adj_pos else ""
        if "applyColorMatrixEffect(out," not in adj_block or "applyBuiltinEffect(out," not in adj_block:
            issues.append("adjustment layers must apply effects to accumulated output below only")
    if "compositeLayer(out, *layerBuf, layer.opacity)" not in source:
        issues.append("normal layers must composite over accumulated frame")

    if source.count("const Rational timeline = frameToTimeline(i, fps);") < 2:
        issues.append("export/provider frame timing must use C04 frameToTimeline")
    if "const Rational timeline = Rational(i, 1)" in source:
        issues.append("export frame evaluation bypasses C04 rational fps")

    # Effect registry bounds and Lua/declarative definitions.
    if "color_matrix effect requires 12 finite matrix coefficients" not in source:
        issues.append("color_matrix coefficient count validation missing")
    if "if (std::fabs(value) > 8.0) {" not in source:
        issues.append("color_matrix coefficient bounds missing")
    if "pipeline effect requires 1-16 steps" not in source:
        issues.append("pipeline effect bounds missing")
    if "lua_project_object" not in source:
        issues.append("Lua project-object effect definition source not tracked")
    for op in ("brightness", "contrast", "saturation", "monochrome", "invert",
               "vignette", "chromatic_aberration", "lens_distortion", "pixelate",
               "posterize", "motion_blur", "blur", "grain"):
        if f'"{op}"' not in source:
            issues.append(f"missing effect implementation token: {op}")
    for code in ("file-missing", "decode-failed", "truncated", "invalid-replay",
                 "hash-mismatch", "format-unsupported"):
        if code not in source:
            issues.append(f"missing media rejection code: {code}")
    for token in ("mimita-video-project-package", "package_hash", "base64Decode(",
                  "bytesSha256(bytes) != asset", "compositionEqual", "pixelEqual"):
        if token not in source:
            issues.append(f"portable package integrity token missing: {token}")

    # ── R-C09-REAL3D-01: no placeholder imagery, real provider only ────
    for forbidden in ("faint grid lines", "drawReplayLayer(", "ReplaySample sampleReplay",
                      "std::sin(time * 0.7f)", "curve=0.92f"):
        if forbidden in source:
            issues.append(f"placeholder replay painter token present: {forbidden}")
    if "drawReplayLayerReal(" not in source:
        issues.append("real 3D replay layer draw helper missing")
    if "frame-provider-unavailable: no rendered 3D frame supplied for replay layer" not in source:
        issues.append("missing provider frame must fail explicitly, never placeholder fallback")
    if "media.replayFrames.find(layer.id)" not in source:
        issues.append("replay layer must consume provider RGB frame map")
    if "if (it == media.replayFrames.end() || !it->second.ready())" not in source:
        issues.append("provider frame availability guard missing")
    if "frame-provider-unavailable: no real 3D frame for replay layer" not in source:
        issues.append("blank provider frame must fail explicitly")

    # Provider request contract: verified C05/C06, engine map/render/FBO,
    # exact camera/remap evaluation and split timing metadata.
    required_provider = [
        "ReplayWorld::describeRecording",
        "ReplayWorld::reconstructPresentation",
        "const double sourceTimeSec = static_cast<double>(req.source_time_us) / 1000000.0;",
        "const double fractionalTick = sourceTimeSec * static_cast<double>(tickRate);",
        "loadWorldFromGLB(THE_WORLD, gState.mapPath.c_str())",
        "replayExportTargetInit(width, height)",
        "engineTick(engine)",
        "runManifestSubprocess",
        "error_code",
        "frame-provider-timeout",
        "frame-provider-crashed",
        "source-invalid",
        "map-load-failed",
        "camera-invalid",
        "asset-missing",
        "reconstruct_ms",
        "render_ms",
        "readback_ms",
        "raw_write_ms",
        "camera_position",
        "camera_quaternion",
        "camera_rotation",
        "camera_roll",
        "camera_fov",
        "visible_actor_ids",
        "hidden_actor_ids",
        "visible_effect_ids",
        "hidden_effect_ids",
        "actors",
        "effects",
        "inserted",
    ]
    if '"c09-replay-frame-provider/1"' not in sources[PROVIDER_H]:
        issues.append("missing provider manifest schema constant")
    for token in required_provider:
        if token not in provider:
            issues.append(f"missing real 3D provider token: {token}")
    if "drawReplayLayer" in provider:
        issues.append("provider contains placeholder rendering token")
    # Provider runs engine render hooks in a separate child process; GL is
    # never invoked on the editor/export worker thread.
    if "CreateProcessA(" not in provider or "--export-replay" not in provider:
        issues.append("provider is not process-isolated through --export-replay child")
    if "applyTransparent" in provider or "diagnostic fallback" in provider:
        issues.append("provider diagnostic fallback token present")
    if "ReplayFrameProvider::isManifestPath(clipPath)" not in sources[SUBPROCESS]:
        issues.append("replay export subprocess does not dispatch provider manifests")
    if "ReplayFrameProvider::completeSyntheticCapture(" not in sources[EXPORT]:
        issues.append("replay export capture completion does not finalize provider result")
    if "ReplayFrameProvider::syntheticCaptureActive()" not in sources[ENGINE_UI]:
        issues.append("provider render must skip gameplay HUD UI pass")
    if "ReplayFrameProvider::applySyntheticCamera(camera);" not in sources[ENGINE_CAMERA]:
        issues.append("engine camera pass does not apply C06 synthetic camera override")
    if "ReplayFrameProvider::syntheticSceneFrame()" not in sources[ENGINE_RENDER]:
        issues.append("engine replay render path does not consume provider scene frame")
    if "ReplayFrameProvider::renderSyntheticInserted(camera);" not in sources[ENGINE_RENDER]:
        issues.append("engine render path does not render C06 inserted markers/lights")
    if "ReplayWorld::applyPresentation" not in sources[ENGINE_RENDER]:
        issues.append("existing C06 presentation render hook was removed")
    if "ReplayWorld::isEffectVisible" not in source and "ReplayWorld::isEffectVisible" not in provider:
        # C06 effect visibility is consumed inside existing engine replay effect
        # spawn loop in engine-tick-camera.cpp.
        camera_src = sources[ENGINE_CAMERA]
        if "ReplayWorld::isEffectVisible" not in camera_src:
            issues.append("C06 effect visibility hook missing from engine replay effects")

    # C04 camera tracks and source time remap in C09 request generation.
    for token in ("bool evaluateReplaySourceTime(", "layer.remap.sourceAtTimeline(",
                  "source = Rational(layer.sourceStartUs, 1000000) + (timeline - start) * layer.speed;",
                  "std::string resolveReplayCameraId(",
                  'if (isProjectCameraObject(state, "camera-main")) return "camera-main";',
                  "runReplayProviderLayer(", "providerReconstructMs += meta.value(\"reconstruct_ms\"",
                  "providerRenderMs += meta.value(\"render_ms\"",
                  "providerReadbackMs += meta.value(\"readback_ms\"",
                  "providerRawWriteMs += meta.value(\"raw_write_ms\"",
                  "\"composite_ms\"", "\"provider_ms\"", "\"replay_provider_layers\"",
                  # non-blocking async preview API
                  "bool requestReplayPreviewFrame(", "bool pollReplayPreviewFrame(",
                  "outResult[\"ready\"] = true;", "creative.preview.queued",
                  "creative.preview.ready", "creative.preview.polled",
                  # schema-v2-only media probe + legacy explicit rejection
                  "verified C05 schema-v2 recording required",
                  "legacy replay JSON is not a verified C05 schema-v2 recording"):
        if token not in source and token not in header:
            issues.append(f"missing C04/provider integration token: {token}")
    if "ReplaySceneData" in source or "parseReplaySceneJson" in source:
        issues.append("legacy replay placeholder scene parser remains in C09")
    if "bool requestReplayPreviewFrame(" not in header or "bool pollReplayPreviewFrame(" not in header:
        issues.append("C09 async preview API declarations missing from creative-video.h")

    # Schema-v2 fixture generator uses the verified C05 stream recorder.
    if "ReplayCapture::configureNextSession(\"gameplay\", path, true" not in source:
        issues.append("fixture generator does not use C05 schema-v2 stream recorder")
    if "demo_replay.replaylog.jsonl" not in source:
        issues.append("scenario/demo fixture replay stream path missing")

    # ── Scenario contract ──────────────────────────────────────────────
    if scenario.get("id") != "creative_c09_video_export_v1":
        issues.append("scenario id mismatch")
    if not scenario.get("proof_grade"):
        issues.append("scenario must be proof_grade")
    launch = scenario.get("launch") or {}
    if launch.get("run_scope") != "isolated" or launch.get("visibility") != "visible":
        issues.append("scenario must be visible isolated run")
    steps = scenario.get("steps") or []
    assertions = scenario.get("assertions") or []
    if len(assertions) < 67:
        issues.append(f"expected >=67 assertions, got {len(assertions)}")
    events = {a.get("event") for a in assertions if a.get("event")}
    for event in (
        "creative.render.preview", "creative.render.replay_frame",
        "creative.render.effect_applied", "creative.render.parameter_evaluated",
        "creative.render.started", "creative.render.progressed",
        "creative.render.validated", "creative.render.completed",
        "creative.render.failed", "video_editor.export.validated",
        "video_editor.export.notification.shown", "video_editor.export.open_requested",
        "video_editor.export.failed", "creative.media.inventory",
        "creative.media.import_rejected", "video_editor.media.missing",
        "creative.project.package.created", "creative.project.package.imported",
        "creative.project.package.verified", "creative.preview.queued",
        "creative.preview.ready", "creative.preview.polled",
    ):
        if event not in events:
            issues.append(f"scenario missing assertion event: {event}")
    commands = [s.get("command") for s in steps]
    for cmd in ("video_c09_demo_assets", "video_c09_demo_compose",
                "video_c09_demo_remap", "video_c09_bad_replay_project",
                "video_export_preview", "video_export_preview_async",
                "video_export_preview_poll", "video_export", "video_export_open",
                "video_media_probe", "video_project_package",
                "video_project_import_package", "video_project_package_verify",
                "luau_eval", "video_effect_define"):
        if cmd not in commands:
            issues.append(f"scenario missing command step: {cmd}")
    if any(a.get("event") == "creative.render.replay_frame" and
           (a.get("where") or {}).get("source_time_us") == 500000 and
           (a.get("where") or {}).get("source_tick") == 30 for a in assertions) is False:
        issues.append("scenario lacks C04 source-time remap evidence assertion")
    if any(a.get("event") == "creative.render.failed" and
           (a.get("where") or {}).get("reason_code") == "source-invalid" for a in assertions) is False:
        issues.append("scenario lacks explicit provider failure assertion")
    for effect in ("monochrome", "invert", "motion_blur", "lua_violet"):
        if not any(a.get("event") == "creative.render.effect_applied" and
                   (a.get("where") or {}).get("effect_id") == effect for a in assertions):
            issues.append(f"scenario lacks effect applied assertion for {effect}")
    if not any(a.get("event") == "video_editor.export.validated" and
               (a.get("where") or {}).get("container") == "mov" for a in assertions):
        issues.append("scenario lacks MOV container validation assertion")
    if not any(a.get("event") == "video_editor.export.failed" and
               (a.get("where") or {}).get("reason_code") == "container-unsupported"
               for a in assertions):
        issues.append("scenario lacks AVI container rejection assertion")
    return issues


def run(sources: dict[str, str] | None = None) -> list[str]:
    return check_contract(sources if sources is not None else load_sources())


def main() -> int:
    sources = load_sources()
    issues = run(sources)
    if issues:
        for issue in issues:
            print("FAIL:", issue)
        return 1
    mutations = [
        ("M-C09-REAL3D-01-placeholder-fallback",
         CREATIVE,
         'if (it == media.replayFrames.end() || !it->second.ready()) {\n                error = "frame-provider-unavailable: no rendered 3D frame supplied for replay layer " +\n                        layer.id;\n                return false;\n            }',
         'if (false) {\n                error = "";\n                return false;\n            }'),
        ("M-C09-REAL3D-02-camera-track-ignored",
         CREATIVE,
         'if (isProjectCameraObject(state, "camera-main")) return "camera-main";',
         'if (isProjectCameraObject(state, "camera-main")) return "";'),
        ("M-C09-REAL3D-03-camera-hook-removed",
         ENGINE_CAMERA,
         "ReplayFrameProvider::applySyntheticCamera(camera);",
         "/* camera hook removed */"),
        ("M-C09-REAL3D-04-missing-map-geometry",
         PROVIDER,
         "if (!loadWorldFromGLB(THE_WORLD, gState.mapPath.c_str())) {",
         "if (false) {"),
        ("M-C09-REAL3D-05-source-time-wrong",
         PROVIDER,
         "const double fractionalTick = sourceTimeSec * static_cast<double>(tickRate);",
         "const double fractionalTick = static_cast<double>(req.output_index);"),
        ("M-C09-REAL3D-06-source-remap-ignored",
         CREATIVE,
         "if (layer.hasRemap) {",
         "if (false) {"),
        ("M-C09-REAL3D-07-synthetic-scene-hook-removed",
         ENGINE_RENDER,
         "const ReplaySceneFrame* replayFrame = ReplayFrameProvider::syntheticSceneFrame();",
         "const ReplaySceneFrame* replayFrame = nullptr;"),
        ("M-C09-01-bg-job-removed",
         CREATIVE,
         "mimita::game::runDetached([input]() {\n        runExportWorker(input);\n    }, \"creative-video-export\");",
         "runExportWorker(input);"),
        ("M-C09-02-rational-fps-dropped",
         CREATIVE,
         "const Rational timeline = frameToTimeline(i, fps);",
         "const Rational timeline = Rational(i, 1);"),
        ("M-C09-04-full-decode-skipped",
         CREATIVE,
         "if (!validateEncodedOutput(outputPath, container, width, height, fps,\n                                   totalFrames, comp.durationUs, requireAudio,\n                                   workDir.string(), validation)) {",
         "if (false && !validateEncodedOutput(outputPath, container, width, height, fps,\n                                   totalFrames, comp.durationUs, requireAudio,\n                                   workDir.string(), validation)) {"),
        ("M-C09-05-lua-matrix-unbounded",
         CREATIVE,
         "if (std::fabs(value) > 8.0) {",
         "if (false && std::fabs(value) > 8.0) {"),
        ("M-C09-06-container-unbounded",
         CREATIVE,
         'if (container != "mp4" && container != "mov") {',
         'if (false && container != "mp4" && container != "mov") {'),
    ]
    failures = 0
    for name, path, old, new in mutations:
        current = load_sources()
        if old not in current[path]:
            print(f"FAIL: mutation {name} anchor missing in {path}")
            failures += 1
            continue
        current[path] = current[path].replace(old, new)
        if not run(current):
            print(f"FAIL: mutation {name} was not detected")
            failures += 1
    if failures:
        return 1
    print(f"PASS: C09 real 3D provider/compositor/export static contract "
          f"({sum(len(v) for v in sources.values())} bytes, {len(mutations)} mutations detected)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
