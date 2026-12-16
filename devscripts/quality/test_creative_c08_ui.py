#!/usr/bin/env python3
"""C08 human-facing video-editor audio controls offline regression + mutation checks.

Verifies the Lua-authored timeline/audio controls, native C08 editor bindings,
atomic C01 audio.clip split and C04 timeline.clip trim operations, registry/doc
contracts, WAV-first format investigation, and the visible proof scenario.
Runtime proof is separate (see the scenario run and measured events).
"""
from __future__ import annotations

import copy
import importlib.util
import json
import shutil
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
if str(ROOT / "devscripts") not in sys.path:
    sys.path.insert(0, str(ROOT / "devscripts"))

SCRIPT = "scripts/apps/video-editor.luau"
KERNEL = "src/creative/creative-kernel.cpp"
SERVICE = "src/creative/creative-service.cpp"
HOST = "src/luau/luau-script-host.cpp"
REGISTRY = "config/luau/capabilities.json"
SPEC = "docs/specs/creator-tools/video-editor.md"
FORMAT_DOC = "docs/evidence/creative-c08/c08-input-format-investigation.md"
SCENARIO = "devscripts/scenarios/video_editor_audio_controls_v1.json"


def _read(rel: str, root: Path = ROOT) -> str:
    return (root / rel).read_text(encoding="utf-8")


def check_lua_controls(root: Path = ROOT) -> list[str]:
    issues: list[str] = []
    script = _read(SCRIPT, root)
    lines = script.splitlines()
    if not any(line.strip() == "-- @context editor" for line in lines[:8]):
        issues.append("video editor script must declare -- @context editor")
    header = next((l.split("@capabilities", 1)[1].strip()
                   for l in lines[:12] if l.startswith("-- @capabilities")), "")
    if not header:
        return issues + ["video editor script missing @capabilities header"]
    declared = {p.strip() for p in header.split(",") if p.strip()}
    entries = {e["name"]: e for e in json.loads(_read(REGISTRY, root))["entries"]}
    for cap in sorted(declared):
        entry = entries.get(cap)
        if not entry:
            issues.append(f"declared capability not in registry: {cap}")
        elif "editor" not in entry.get("contexts", []):
            issues.append(f"declared capability unavailable in editor context: {cap}")
    for cap in ("video.editor", "video.preview", "video.media", "gui.text_input",
                "input.cursor", "input.mouse_down"):
        if cap not in declared:
            issues.append(f"audio editor script missing required capability: {cap}")
    import re
    used = {f"{m.group(1)}.{m.group(2)}" for m in
            re.finditer(r"mimita\.([A-Za-z_][A-Za-z0-9_]*)\.([A-Za-z_][A-Za-z0-9_]*)", script)}
    for cap in sorted(used - declared):
        issues.append(f"script calls undeclared capability: {cap}")
    required_tokens = (
        # shared operation owners
        'operation_type = "audio.import"', 'operation_type = "audio.clip"',
        'operation_type = "audio.annotation"', 'operation_type = "property.keyframe"',
        '"timeline.clip"', 'operation_type = "property.define"',
        'mimita.creative.undo', 'mimita.creative.redo',
        # native audio controls / waveform / sync / picker
        'action = "audio_waveform"', 'action = "audio_ui"', 'action = "audio_sync"',
        'action = "pick_music"', 'audition = audition == true',
        'emitAudioUi("waveform.rendered"', 'emitAudioUi("drag.committed"',
        'emitAudioUi("trim.committed"', 'emitAudioUi("split.committed"',
        '"volume.changed"', '"fade.changed"',
        'emitAudioUi("keyframe.changed"', 'emitAudioUi("tempo.changed"',
        'emitAudioUi("lyric.added"', 'emitAudioUi("snap.changed"',
        'emitAudioUi("audition"', 'emitAudioUi("picker.opened"',
        'emitAudioUi("file.imported"',
        # visible widgets and direct manipulation
        'id = "audioVolumeSlider"', 'id = "audioFadeInSlider"', 'id = "audioFadeOutSlider"',
        'id = "audioImportButton"', 'id = "audioSplitButton"',
        'id = "addVolumeKeyframeButton"', 'id = "deleteVolumeKeyframeButton"',
        'id = "snapToggleButton"', 'id = "auditionToggleButton"',
        'id = "audioBpmInput"', 'id = "audioApplyBpmButton"', 'id = "audioAddLyricButton"',
        'id = "audioPickerPanel"', 'id = "audioPickerPathInput"',
        'id = "audioPickerCandidateButton"', 'id = "audioPickerBrowseButton"',
        'findAudioKeyframeAt', 'clipRegionAt', 'snapTime', 'commitAudioMove',
        'commitAudioTrim', 'commitVideoMove', 'commitVideoTrim', 'splitSelectedAudioClip',
        'updateVolumeKeyframe', 'deleteSelectedVolumeKeyframe', 'openAudioPicker',
        'auditionScrubAt', 'playbackSyncSample', 'requestWaveformIfNeeded',
        'audioWaveBar_', 'audioFadeIn_', 'audioFadeOut_', 'audioAutomation_',
        'audioKeyframeMarker_', 'beatLine_', 'lyricLine_', 'lyricLabel_',
        'unsupported-audio-format', 'WAV-first',
    )
    for token in required_tokens:
        if token not in script:
            issues.append(f"audio editor script missing control/owner token: {token}")
    # The C07 work was merged back into the single canonical editor script;
    # any duplicate runtime-only copy must be gone so one source is loaded.
    if (root / "scripts/apps/video-editor-c07.luau").exists():
        issues.append("duplicate runtime editor script video-editor-c07.luau still exists")
    # Preserve C07 widget IDs/coordinates that the existing slice scenario clicks.
    for token in ('id = "saveButton", text = "Save", x = 1120, y = 74',
                  'id = "reopenButton", text = "Reopen", x = 1214, y = 74',
                  'id = "playButton"', 'id = "pauseButton"',
                  'id = "trimStartButton"', 'id = "trimEndButton"',
                  'id = "addMarkerButton"', 'id = "undoButton"', 'id = "redoButton"',
                  'id = "mediaDrop", x = dropTargetX, y = dropTargetY'):
        if token not in script:
            issues.append(f"C07 widget contract changed in Lua editor: {token}")
    return issues


def check_native_owners(root: Path = ROOT) -> list[str]:
    issues: list[str] = []
    kernel = _read(KERNEL, root)
    for token in (
        'action != "split"', 'action == "split"', 'new_clip_id', 'split_us',
        'creative.audio.clip.split', 'creative.timeline.clip.trimmed',
        'action == "trim"', 'source_split_us', 'left_timeline_end_us',
        'right_timeline_start_us',
    ):
        if token not in kernel:
            issues.append(f"creative kernel missing atomic split/trim token: {token}")
    if 'reason = "audio.clip split requires new_clip_id"' not in kernel:
        issues.append("audio.clip split validation reason missing")
    service = _read(SERVICE, root)
    for token in ('creative.audio.clip.split', 'creative.timeline.clip.trimmed'):
        if token not in service:
            issues.append(f"creative service capability metadata missing event: {token}")
    host = _read(HOST, root)
    for token in (
        'action == "audio_waveform"', 'action == "audio_ui"', 'action == "audio_sync"',
        'action == "pick_music"', 'generateWaveformForAsset', 'audioProjectSync',
        'video_editor.audio.', '"split.committed"', '"waveform.rendered"',
        '"file.imported"', 'fieldBool(L, 1, "audition", false)',
        'audioTransportPlay', 'audioTransportSeek',
    ):
        if token not in host:
            issues.append(f"script host missing C08 native audio control token: {token}")
    entries = {e["name"]: e for e in json.loads(_read(REGISTRY, root))["entries"]}
    editor = entries.get("video.editor", {})
    event_text = " ".join(editor.get("emitted_events", []))
    for event in (
        "video_editor.audio.waveform.rendered", "video_editor.audio.drag.committed",
        "video_editor.audio.trim.committed", "video_editor.audio.split.committed",
        "video_editor.audio.volume.changed", "video_editor.audio.fade.changed",
        "video_editor.audio.keyframe.changed", "video_editor.audio.tempo.changed",
        "video_editor.audio.lyric.added", "video_editor.audio.snap.changed",
        "video_editor.audio.audition", "video_editor.audio.picker.opened",
        "video_editor.audio.file.imported",
    ):
        if event not in event_text:
            issues.append(f"registry video.editor missing emitted event: {event}")
    for cap in ("video.media", "gui.image", "video.editor", "video.preview"):
        if cap not in entries:
            issues.append(f"registry missing editor capability: {cap}")
    return issues


def check_docs(root: Path = ROOT) -> list[str]:
    issues: list[str] = []
    spec = _read(SPEC, root)
    fmt = _read(FORMAT_DOC, root)
    for token in ("R-VIDEO-AUDIO-UI-01", "video_editor.audio.waveform.rendered",
                  "video_editor.audio.drag.committed", "video_editor.audio.trim.committed",
                  "video_editor.audio.split.committed", "video_editor.audio.keyframe.changed",
                  "video_editor.audio.tempo.changed", "video_editor.audio.lyric.added",
                  "video_editor.audio.snap.changed", "video_editor.audio.audition",
                  "video_editor.audio.picker.opened", "video_editor.audio.file.imported",
                  "Decision log", "WAV-first", "64 buckets", "sync_error", "C08 human-facing"):
        if token not in spec:
            issues.append(f"video-editor spec missing C08 UI contract token: {token}")
    fmt_norm = " ".join(fmt.split())
    for token in ("WAV-first", "miniaudio", "FLAC", "MP3", "OGG", "FFmpeg",
                  "No new decoder"):
        if token not in fmt_norm:
            issues.append(f"C08 format investigation missing evidence token: {token}")
    return issues


def check_scenario(root: Path = ROOT) -> list[str]:
    issues: list[str] = []
    scenario = json.loads(_read(SCENARIO, root))
    spec = importlib.util.spec_from_file_location("c08_devloop", ROOT / "devscripts/dev-loop.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    try:
        module._scenario_validate(scenario, ROOT / SCENARIO)
    except Exception as error:  # noqa: BLE001
        issues.append(f"scenario fails canonical validator: {error}")
    steps = scenario.get("steps", [])
    setup = scenario.get("setup", [])
    steps_json = json.dumps(scenario)
    commands = "\n".join(f"{s.get('command','')} {' '.join(str(a) for a in s.get('args', []))}"
                         for s in steps)
    for required in (
        "luau_gui_pointer", "luau_gui_mouse", "luau_gui_drop docs/evidence/creative-c07/c07_music.wav",
        "luau_gui_drop README.md", "agent.snapshot", "main_create", "createButton", "videoButton",
        "CREATE PROJECT",
    ):
        if required not in steps_json and required not in commands and required not in _read(SCENARIO, root):
            issues.append(f"scenario missing required visible interaction: {required}")
    event_waits = [s.get("wait_for_event", "") for s in setup + steps if s.get("wait_for_event")]
    for event in (
        "video_editor.app.launched", "luau.script.loaded", "audio_editor.media.imported",
        "creative.audio.clip.added", "video_editor.audio.file.imported",
        "video_editor.audio.waveform.rendered", "video_editor.audio.picker.opened",
        "video_editor.audio.tempo.changed", "creative.audio.annotation.updated",
        "video_editor.audio.lyric.added", "video_editor.audio.audition",
        "audio_editor.sync.verified", "audio_editor.transport.started",
        "video_editor.audio.keyframe.changed", "creative.keyframe.created",
        "creative.keyframe.updated", "creative.keyframe.deleted",
        "video_editor.audio.volume.changed", "video_editor.audio.fade.changed",
        "video_editor.audio.snap.changed", "video_editor.audio.split.committed",
        "creative.audio.clip.split", "video_editor.audio.drag.committed",
        "creative.audio.clip.moved", "video_editor.audio.trim.committed",
        "creative.audio.clip.trimmed", "creative.operation.undone",
        "creative.operation.redone", "video_editor.edit.rejected",
        "video_editor.project.saved", "video_editor.app.close_requested",
    ):
        if event not in event_waits:
            issues.append(f"scenario never waits for required C08 event: {event}")
    assertions = scenario.get("assertions", [])
    by_event: dict[str, list[dict]] = {}
    for a in assertions:
        by_event.setdefault(str(a.get("event", "")), []).append(a)
    for event in (
        "video_editor.audio.waveform.rendered", "video_editor.audio.picker.opened",
        "video_editor.audio.file.imported", "video_editor.audio.tempo.changed",
        "video_editor.audio.lyric.added", "video_editor.audio.audition",
        "video_editor.audio.keyframe.changed", "video_editor.audio.volume.changed",
        "video_editor.audio.fade.changed", "video_editor.audio.snap.changed",
        "video_editor.audio.split.committed", "creative.audio.clip.split",
        "video_editor.audio.drag.committed", "video_editor.audio.trim.committed",
        "creative.operation.undone", "creative.operation.redone",
        "video_editor.edit.rejected", "video_editor.project.saved",
        "video_editor.app.close_requested",
    ):
        if not any(a.get("type") in ("event_present", "event_field_equals", "event_field_last_between",
                                     "event_field_last_at_least", "event_field_any_between",
                                     "event_count_at_least")
                   for a in by_event.get(event, [])):
            issues.append(f"scenario missing positive assertion for C08 event: {event}")
    # Exact event assertions for measured controls.
    for aid in ("A-V08-WAVEFORM-UI", "A-V08-AUDITION-SYNC-ERROR", "A-V08-SPLIT-OWNER",
                "A-V08-DRAG-UI", "A-V08-TRIM-UI", "A-V08-KEYFRAME-INSERT-UI",
                "A-V08-KEYFRAME-MOVE-UI", "A-V08-KEYFRAME-DELETE-UI",
                "A-V08-VOLUME-CHANGED", "A-V08-FADE-UI", "A-V08-SNAP-OFF",
                "A-V08-MULTIPLE-AUDIO-CLIPS", "A-V08-UNDO", "A-V08-REDO"):
        if not any(a.get("id") == aid for a in assertions):
            issues.append(f"scenario missing exact assertion {aid}")
    # Measured fields must exist for waveform/sync/interaction latency.
    for field in ("generation_ms", "display_ms", "elapsed_ms", "sync_error", "snap_kind"):
        if f'"{field}"' not in json.dumps(assertions) and not any(
                f'"{field}"' in json.dumps(a) for a in assertions):
            issues.append(f"scenario missing measured field assertion: {field}")
    for absent in ("luau.script.failed", "luau.api.denied", "video_editor.export.failed",
                   "creative.operation.rejected", "process.crash"):
        if not any(a.get("type") == "event_absent" and a.get("event") == absent for a in assertions):
            issues.append(f"scenario missing prohibited-event assertion for {absent}")
    # Ensure scenario tests exact UI coordinates/control IDs from the Lua layout.
    if '"args": [\n        "1625",\n        "455"\n      ]' not in _read(SCENARIO, root):
        issues.append("scenario does not click volume slider at expected design coordinate")
    return issues


def check_all(root: Path = ROOT) -> list[str]:
    return (check_lua_controls(root) + check_native_owners(root)
            + check_docs(root) + check_scenario(root))


def main() -> int:
    issues = check_all()
    if issues:
        for issue in issues:
            print("FAIL:", issue)
        return 1
    print("PASS: C08 UI static contract (Lua controls, native bindings, atomic ops, docs, scenario)")
    tracked = (SCRIPT, KERNEL, SERVICE, HOST, REGISTRY, SPEC, FORMAT_DOC, SCENARIO)

    def mutated_root(mutator):
        tmp = Path(tempfile.mkdtemp(prefix="c08ui-mut-"))
        for rel in tracked:
            dest = tmp / rel
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(ROOT / rel, dest)
        mutator(tmp)
        return tmp

    def replace_file(tmp: Path, rel: str, old: str, new: str):
        p = tmp / rel
        text = p.read_text(encoding="utf-8")
        assert old in text, (rel, old)
        p.write_text(text.replace(old, new, 1), encoding="utf-8")

    def m1(tmp): replace_file(tmp, SCRIPT, 'action = "audio_waveform"', 'action = "__mutated_waveform"')
    def m2(tmp): replace_file(tmp, SCRIPT, 'emitAudioUi("drag.committed"', 'emitAudioUi("__mutated_drag"')
    def m3(tmp):
        p = tmp / SCRIPT
        p.write_text(p.read_text(encoding="utf-8").replace("commitAudioTrim", "__mutated_trim_commit"), encoding="utf-8")
    def m4(tmp): replace_file(tmp, SCRIPT, 'id = "audioVolumeSlider"', 'id = "__mutated_volume"')
    def m5(tmp): replace_file(tmp, KERNEL, 'action != "split"', 'action != "__mutated_split"')
    def m6(tmp): replace_file(tmp, KERNEL, 'creative.audio.clip.split', 'creative.audio.__mutated_split')
    def m7(tmp): replace_file(tmp, KERNEL, 'creative.timeline.clip.trimmed', 'creative.timeline.__mutated_trim')
    def m8(tmp): replace_file(tmp, HOST, 'action == "audio_ui"', 'action == "__mutated_audio_ui"')
    def m9(tmp):
        p = tmp / HOST
        p.write_text(p.read_text(encoding="utf-8").replace("pick_music", "__mutated_pick_music"), encoding="utf-8")
    def m10(tmp):
        p = tmp / REGISTRY
        data = json.loads(p.read_text(encoding="utf-8"))
        for e in data["entries"]:
            if e.get("name") == "video.editor":
                e["emitted_events"] = [x for x in e.get("emitted_events", [])
                                       if x != "video_editor.audio.waveform.rendered"]
        p.write_text(json.dumps(data, indent=2), encoding="utf-8")
    def m11(tmp):
        p = tmp / FORMAT_DOC
        p.write_text(p.read_text(encoding="utf-8").replace("WAV-first", "CODE-first"), encoding="utf-8")
    def m12(tmp): replace_file(tmp, SPEC, "R-VIDEO-AUDIO-UI-01", "R-VIDEO-__MUTATED")
    def m13(tmp):
        p = tmp / SCENARIO
        data = json.loads(p.read_text(encoding="utf-8"))
        data["assertions"] = [a for a in data["assertions"] if a.get("id") != "A-V08-SPLIT-OWNER"]
        p.write_text(json.dumps(data, indent=2), encoding="utf-8")
    def m14(tmp):
        p = tmp / SCENARIO
        data = json.loads(p.read_text(encoding="utf-8"))
        data["steps"] = [s for s in data["steps"] if s.get("id") != "wait_audition_scrub"]
        p.write_text(json.dumps(data, indent=2), encoding="utf-8")
    def m15(tmp): replace_file(tmp, SCRIPT, 'id = "audioPickerPathInput"', 'id = "__mutated_picker_input"')

    detectors = [
        ("M-C08UI-01 waveform native request removed", m1, check_lua_controls),
        ("M-C08UI-02 drag committed UI event removed", m2, check_lua_controls),
        ("M-C08UI-03 audio trim edge interaction removed", m3, check_lua_controls),
        ("M-C08UI-04 volume slider removed", m4, check_lua_controls),
        ("M-C08UI-05 audio.clip split validation removed", m5, check_native_owners),
        ("M-C08UI-06 split owner event removed", m6, check_native_owners),
        ("M-C08UI-07 timeline trim owner event removed", m7, check_native_owners),
        ("M-C08UI-08 audio_ui binding removed", m8, check_native_owners),
        ("M-C08UI-09 native WAV picker removed", m9, check_native_owners),
        ("M-C08UI-10 waveform registry event removed", m10, check_native_owners),
        ("M-C08UI-11 WAV-first format decision removed", m11, check_docs),
        ("M-C08UI-12 C08 UI spec rule removed", m12, check_docs),
        ("M-C08UI-13 split assertion removed", m13, check_scenario),
        ("M-C08UI-14 audition scrub wait removed", m14, check_scenario),
        ("M-C08UI-15 audio picker path input removed", m15, check_lua_controls),
    ]
    missed = []
    for name, mutator, checker in detectors:
        tmp = mutated_root(mutator)
        try:
            found = checker(tmp)
        finally:
            shutil.rmtree(tmp, ignore_errors=True)
        if not found:
            missed.append(name)
        else:
            print(f"PASS: mutation detected: {name}")
    if missed:
        for name in missed:
            print("FAIL: mutation not detected:", name)
        return 1
    print(f"PASS: C08 UI offline mutation checks ({len(detectors)}/{len(detectors)} detected)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
