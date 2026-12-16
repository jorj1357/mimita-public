#!/usr/bin/env python3
"""C09 compositor/effects/export static and mutation checks.

The runtime proof is devscripts/scenarios/creative_c09_video_export_v1.json plus
independent decode verification in devscripts/quality/verify_creative_c09.py.
These checks keep the implementation contract from regressing without needing
a compiler: shared preview/export renderer, C04 rational frame time/keyframes,
adjustment layers applying only to accumulated below layers, bounded Lua
effects, background host job + full-decode validation, container justification,
media probe rejection codes, portable package hash checks and demo scenario.
"""
from __future__ import annotations

import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "src/creative/creative-video.cpp"
HEADER = ROOT / "src/creative/creative-video.h"
SCENARIO = ROOT / "devscripts/scenarios/creative_c09_video_export_v1.json"


def check_contract(source: str) -> list[str]:
    issues: list[str] = []
    required = [
        "frameToTimeline(",
        "frameCountForDuration(",
        "evaluatePropertyTrack(",
        "PropertyTrack::fromJson",
        "runDetached(",
        "validateEncodedOutput(",
        "fullDecode = true",
        "creative.render.validated",
        "video_editor.export.validated",
        "creative.render.failed",
        "video_editor.export.failed",
        "video_editor.export.invalid",
        "video_editor.export.notification.shown",
        "video_editor.export.open_requested",
        "creative.media.inventory",
        "creative.media.import_rejected",
        "creative.project.package.created",
        "creative.project.package.imported",
        "creative.project.package.verified",
        "creative.render.preview",
        "creative.render.effect_applied",
        "creative.render.parameter_evaluated",
        "preview_export_aligned",
        "decodeMfFrameRgb(",
        "renderCompositionFrame(",
        "startVideoExport(",
        "pollVideoExport(",
        "exportAudioFromState(",
    ]
    for token in required:
        if token not in source:
            issues.append(f"missing C09 source token: {token}")

    # One shared renderer used by preview and export worker.
    if source.count("renderCompositionFrame(") < 4:
        issues.append("preview/export shared renderer call sites missing")
    if "renderVideoPreview" not in source or "runExportWorker" not in source:
        issues.append("preview or export worker entry missing")
    if "if (!validateEncodedOutput(outputPath" not in source:
        issues.append("export validation gate not active before validated/completed")

    # Adjustment layers operate on the accumulated output (below layers), not
    # on a source layer buffer and never after layers above them.
    adj_pos = source.find('if (layer.kind == "adjustment")')
    normal_pos = source.find('FrameBuffer layerBuf(comp.width, comp.height, true);', adj_pos)
    if adj_pos < 0 or normal_pos < 0 or normal_pos <= adj_pos:
        issues.append("adjustment layer branch must precede/capture normal layer compositing")
    adj_block = source[adj_pos:normal_pos] if adj_pos >= 0 and normal_pos > adj_pos else ""
    if "applyColorMatrixEffect(out," not in adj_block or "applyBuiltinEffect(out," not in adj_block:
        issues.append("adjustment layers must apply effects to accumulated output below only")
    if "compositeLayer(out, layerBuf" not in source:
        issues.append("normal layers must composite over accumulated frame")

    # C04 rational clock and keyframe reuse.
    if "const Rational timeline = frameToTimeline(i, fps);" not in source:
        issues.append("export frame evaluation does not use C04 frameToTimeline")
    if "Rational(i, 1)" in source.replace("Rational(layer.startUs, 1000000)", ""):
        # only reject obvious synthetic rational frame shortcuts; other layer
        # conversions are legitimate.
        if "const Rational timeline = Rational(i, 1)" in source:
            issues.append("export frame evaluation bypasses C04 rational fps")
    if "evaluatePropertyTrack(*track, timeUs" not in source:
        issues.append("effect parameter keyframes do not use C04 evaluatePropertyTrack")
    if "keyframedParameters" not in source:
        issues.append("keyframe evaluation accounting missing")

    # Background export and validation-before-success.
    if "mimita::game::runDetached([input]()" not in source:
        issues.append("export worker is not launched through background host job")
    if 'if (container != "mp4" && container != "mov") {' not in source or "container-unsupported" not in source:
        issues.append("container mapping/AVI-MKV rejection not bounded to supported FFmpeg muxers")
    if 'fs::remove(outputPath, ec);' not in source:
        issues.append("invalid output is not removed before failure completion")
    if "preview_export_aligned" not in source or "decoded_mean_diff" not in source:
        issues.append("preview/export/decoded frame alignment check missing")
    if "audioSyncWithinTolerance" not in source or "audioSyncErrorMs" not in source:
        issues.append("audio/video synchronization tolerance check missing")
    if '"progress", "pipe:1"' in source:
        issues.append("validation uses pipe protocol unsupported by bundled FFmpeg")
    if '"-progress", progressPath' not in source or "decoded frame count missing" not in source:
        issues.append("validation must write progress to a file and require a parsed frame count")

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

    # Media probe and actionable rejection codes.
    for code in ("file-missing", "decode-failed", "truncated", "invalid-replay",
                 "hash-mismatch", "format-unsupported"):
        if code not in source:
            issues.append(f"missing media rejection code: {code}")

    # Portable package integrity and restore.
    for token in ("mimita-video-project-package", "package_hash", "base64Decode(",
                  "bytesSha256(bytes) != asset", "compositionEqual", "pixelEqual"):
        if token not in source:
            issues.append(f"portable package integrity token missing: {token}")

    return issues


def check_scenario(scenario: dict, source: str) -> list[str]:
    issues: list[str] = []
    if scenario.get("id") != "creative_c09_video_export_v1":
        issues.append("scenario id mismatch")
    if not scenario.get("proof_grade"):
        issues.append("scenario must be proof_grade")
    launch = scenario.get("launch") or {}
    if launch.get("run_scope") != "isolated" or launch.get("visibility") != "visible":
        issues.append("scenario must be visible isolated run")
    steps = scenario.get("steps") or []
    assertions = scenario.get("assertions") or []
    if len(assertions) < 40:
        issues.append(f"expected >=40 assertions, got {len(assertions)}")
    events = {a.get("event") for a in assertions if a.get("event")}
    for event in (
        "creative.render.preview", "creative.render.effect_applied",
        "creative.render.parameter_evaluated", "creative.render.started",
        "creative.render.progressed", "creative.render.validated",
        "creative.render.completed", "video_editor.export.validated",
        "video_editor.export.notification.shown", "video_editor.export.open_requested",
        "video_editor.export.failed", "creative.media.inventory",
        "creative.media.import_rejected", "video_editor.media.missing",
        "creative.project.package.created", "creative.project.package.imported",
        "creative.project.package.verified",
    ):
        if event not in events:
            issues.append(f"scenario missing assertion event: {event}")
    commands = [s.get("command") for s in steps]
    for cmd in ("video_c09_demo_assets", "video_c09_demo_compose",
                "video_export_preview", "video_export", "video_export_open",
                "video_media_probe", "video_project_package",
                "video_project_import_package", "video_project_package_verify",
                "luau_eval", "video_effect_define"):
        if cmd not in commands:
            issues.append(f"scenario missing command step: {cmd}")
    # Lua-authored effect without C++ edits: scenario defines lua_violet via
    # luau_eval creative.submit create effect_definition and asserts applied.
    lua_defs = [s for s in steps if s.get("command") == "luau_eval" and
                "effect_definition" in " ".join(s.get("args") or []) and
                "lua_violet" in " ".join(s.get("args") or [])]
    if not lua_defs:
        issues.append("scenario does not define Lua-authored effect through creative.submit")
    # Adjustment-layer assertions present for both monochrome and inversion.
    for effect in ("monochrome", "invert", "motion_blur", "lua_violet"):
        if not any(a.get("event") == "creative.render.effect_applied" and
                   (a.get("where") or {}).get("effect_id") == effect for a in assertions):
            issues.append(f"scenario lacks effect applied assertion for {effect}")
    # Container justification: MOV accepted, AVI explicitly rejected and absent.
    if not any(a.get("event") == "video_editor.export.validated" and
               (a.get("where") or {}).get("container") == "mov" for a in assertions):
        issues.append("scenario lacks MOV container validation assertion")
    if not any(a.get("event") == "video_editor.export.failed" and
               (a.get("where") or {}).get("reason_code") == "container-unsupported"
               for a in assertions):
        issues.append("scenario lacks AVI container rejection assertion")
    return issues


def run(mutated_source: str | None = None) -> list[str]:
    source = SOURCE.read_text(encoding="utf-8")
    if mutated_source is not None:
        source = mutated_source
    scenario = json.loads(SCENARIO.read_text(encoding="utf-8"))
    return check_contract(source) + check_scenario(scenario, source)


def main() -> int:
    source = SOURCE.read_text(encoding="utf-8")
    issues = run()
    if issues:
        for issue in issues:
            print("FAIL:", issue)
        return 1
    mutations = [
        ("M-C09-01-bg-job-removed",
         "mimita::game::runDetached([input]() {\n        runExportWorker(input);\n    }, \"creative-video-export\");",
         "runExportWorker(input);"),
        ("M-C09-02-rational-fps-dropped",
         "const Rational timeline = frameToTimeline(i, fps);",
         "const Rational timeline = Rational(i, 1);"),
        ("M-C09-03-adjustment-on-above",
         "applyBuiltinEffect(out, def.effectId, evaluatedParams, frameIndex,",
         "applyBuiltinEffect(layerBuf, def.effectId, evaluatedParams, frameIndex,"),
        ("M-C09-04-full-decode-skipped",
         "if (!validateEncodedOutput(outputPath, container, width, height, fps,\n                                   totalFrames, comp.durationUs, requireAudio,\n                                   workDir.string(), validation)) {",
         "if (false && !validateEncodedOutput(outputPath, container, width, height, fps,\n                                   totalFrames, comp.durationUs, requireAudio,\n                                   workDir.string(), validation)) {"),
        ("M-C09-05-lua-matrix-unbounded",
         "if (std::fabs(value) > 8.0) {",
         "if (false && std::fabs(value) > 8.0) {"),
        ("M-C09-06-container-unbounded",
         'if (container != "mp4" && container != "mov") {',
         'if (false && container != "mp4" && container != "mov") {'),
    ]
    failures = 0
    for name, old, new in mutations:
        if old not in source:
            print(f"FAIL: mutation {name} anchor missing")
            failures += 1
            continue
        mutated = source.replace(old, new, 1)
        if not run_with_source(mutated):
            print(f"FAIL: mutation {name} was not detected")
            failures += 1
    if failures:
        return 1
    print(f"PASS: C09 video compositor/export static contract "
          f"({len(source)} bytes, {len(mutations)} mutations detected)")
    return 0


def run_with_source(source: str) -> list[str]:
    scenario = json.loads(SCENARIO.read_text(encoding="utf-8"))
    return check_contract(source) + check_scenario(scenario, source)


if __name__ == "__main__":
    raise SystemExit(main())
