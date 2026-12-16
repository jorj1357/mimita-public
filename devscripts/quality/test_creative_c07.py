#!/usr/bin/env python3
"""C07 first playable video editor offline regression + mutation checks.

Proves the static contract used by the visible video_editor_slice_v1 scenario:
the Lua-authored editor script is capability-manifested and uses the shared
C01/C04/C08/C09 operation surfaces, Main Menu -> Create -> Video is wired to
launch it, the video.* Lua bindings are declared in the C02 registry/docs, and
the scenario exercises the full 14-step workflow. Mutations of each contract
are detected in-process. Runtime proof is separate (see the scenario run).
"""
from __future__ import annotations

import copy
import importlib.util
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
if str(ROOT / "devscripts") not in sys.path:
    sys.path.insert(0, str(ROOT / "devscripts"))

SCRIPT = "scripts/apps/video-editor.luau"
GUI_MAIN = "src/gui/gui-main.cpp"
GUI_HEADER = "src/gui/gui-main.h"
HOST = "src/luau/luau-script-host.cpp"
HOST_HEADER = "src/luau/luau-script-host.h"
REGISTRY = "config/luau/capabilities.json"
CREATE_VIDEO_MENU = "config/gui/create-video-menu.json"
SCENARIO = "devscripts/scenarios/video_editor_slice_v1.json"


def _read(rel: str, root: Path = ROOT) -> str:
    return (root / rel).read_text(encoding="utf-8")


def _registry(root: Path = ROOT) -> dict:
    return json.loads(_read(REGISTRY, root))


def check_lua_capabilities(root: Path = ROOT) -> list[str]:
    issues: list[str] = []
    script = _read(SCRIPT, root)
    lines = script.splitlines()
    if not any(line.strip() == "-- @context editor" for line in lines[:8]):
        issues.append("video editor script must declare -- @context editor")
    header = ""
    for line in lines[:12]:
        if line.startswith("-- @capabilities"):
            header = line.split("@capabilities", 1)[1].strip()
            break
    if not header:
        return issues + ["video editor script missing @capabilities header"]
    declared = {part.strip() for part in header.split(",") if part.strip()}
    entries = {e["name"]: e for e in _registry(root)["entries"]}
    for capability in sorted(declared):
        entry = entries.get(capability)
        if not entry:
            issues.append(f"declared capability not in registry: {capability}")
            continue
        if "editor" not in entry.get("contexts", []):
            issues.append(f"declared capability unavailable in editor context: {capability}")
    used = set()
    for match in re.finditer(r"mimita\.([A-Za-z_][A-Za-z0-9_]*)\.([A-Za-z_][A-Za-z0-9_]*)", script):
        used.add(f"{match.group(1)}.{match.group(2)}")
    for capability in sorted(used - declared):
        issues.append(f"script calls undeclared capability: {capability}")
    # No direct OS/IO names globally available in Luau app scripts.
    for forbidden in ("io.open", "os.time", "os.execute", "require(", "dofile("):
        if forbidden in script:
            issues.append(f"script uses forbidden native/OS symbol: {forbidden}")
    # The editor is genuinely Lua-authored over shared owners: it must submit
    # C01 operations and use C04 timeline/property/keyframe and C08 audio ops.
    for required in (
        "mimita.creative.submit",
        "mimita.creative.query",
        "mimita.creative.undo",
        "mimita.creative.redo",
        '"timeline.create"',
        '"timeline.track"',
        '"timeline.clip"',
        '"timeline.marker"',
        'operation_type = "property.define"',
        'operation_type = "property.keyframe"',
        'operation_type = "audio.import"',
        'operation_type = "audio.clip"',
        'operation_type = "import"',
        '"c09_composition"',
        "camera-main",
        'property = "fov"',
    ):
        if required not in script:
            issues.append(f"video editor script missing shared-owner operation: {required}")
    # The primary replay layer id is camera-main so C09 reads the shared C04
    # camera FOV track through propertyTrackKey(layer.id, "fov").
    if 'layerId = "camera-main"' not in script:
        issues.append("primary replay layer is not bound to camera-main FOV track")
    # Save/reopen and export/open must use the native C07 bindings, not stub UI.
    for required in (
        'action = "save"',
        'action = "reopen"',
        'action = "open_output"',
        'action = "preview"',
        'action = "start"',
        "mimita.video.preview",
        "mimita.video.editor",
        "mimita.video.export",
        "mimita.video.media",
        "gui.image",
        "video-editor-session.txt",
        "1920x1080",
        "splitTabs",
        'string.find(text, "\\t", start, true)',
        'action = "list_recordings"',
        'action = "recorded_camera"',
        'action = "frame"',
        'action = "pick_replay"',
        'action = "pick_export_path"',
        "splitSelectedVideoClip",
        "timelineViewSpanUs",
        "timelineZoom",
        "timelineScrollUs",
        "useRecordedCamera",
        "adjustCameraPosition",
        "adjustCameraRotation",
        "keyframeCameraPose",
        "recorded_camera",
        'kind = "timeline_split"',
        'kind = "timeline_zoom"',
        'kind = "timeline_scroll"',
        'kind = "marker_shortcut"',
        'kind = "save_shortcut"',
        'kind = "export_settings_changed"',
        'kind = "export_cancel_requested"',
        "exportCancelRequested",
        "worldCall",
        "openWorldSession",
        "refreshWorldObjects",
        "trackSelectedWorldObject",
        "nudgeWorldObject",
        "toggleWorldVisibility",
        "toggleFlyMode",
        "updateFlyCamera",
        "replay.world.override",
        "replay.world.camera_track",
        "replay.world.camera_activate",
        "replay.world.fly",
        "activateCameraMode",
        "cameraMode",
        'camera_id = c07.cameraMode',
        'input.key_pressed',
        "@capabilities",
    ):
        if required not in script:
            issues.append(f"video editor script missing required workflow token: {required}")
    for forbidden in ('"replay.save"', 'replay.save('):
        if forbidden in script:
            issues.append(f"video editor script requires a legacy replay.save intermediate: {forbidden}")
    return issues


def check_create_video_wiring(root: Path = ROOT) -> list[str]:
    issues: list[str] = []
    gui = _read(GUI_MAIN, root)
    header = _read(GUI_HEADER, root)
    if "GUI_MENU_CREATE_VIDEO" not in header or "GUI_MENU_VIDEO_EDITOR" not in header:
        issues.append("gui-main.h missing Create Video / Video Editor menu states")
    if 'if (id == "videoButton")' not in gui:
        issues.append("Create menu videoButton does not route to the video project flow")
    if 'gGuiMenuState = GUI_MENU_CREATE_VIDEO;' not in gui:
        issues.append("videoButton does not enter GUI_MENU_CREATE_VIDEO")
    click_start = gui.find('id == "videoButton"')
    click_end = gui.find('id == "audioButton"', click_start) if click_start >= 0 else -1
    video_click_branch = gui[click_start:click_end] if click_start >= 0 and click_end > click_start else ""
    if not video_click_branch or 'this creator is not implemented yet' in video_click_branch:
        issues.append("videoButton missing branch or still uses the not-implemented placeholder")
    if "static void drawCreateVideoMenu" not in gui:
        issues.append("drawCreateVideoMenu missing")
    if "LuauScriptHost::launchVideoEditorProject(projectId, title" not in gui:
        issues.append("Create Video button does not call launchVideoEditorProject")
    if "LuauScriptHost::editorTick(dt);" not in gui or "LuauAppUi::render(win);" not in gui:
        issues.append("GUI_MENU_VIDEO_EDITOR does not tick/render the Lua editor app")
    if "LuauScriptHost::stopVideoEditorProject" not in gui or "GUI_MENU_MAIN" not in gui:
        issues.append("video editor close does not return to Main Menu")
    if "config/gui/create-video-menu.json" not in gui:
        issues.append("create-video-menu layout not registered in layoutFileForMenu")
    menu = json.loads(_read(CREATE_VIDEO_MENU, root))
    elements = menu.get("elements", {})
    if elements.get("suffixInput", {}).get("binding") != "creator.project_suffix":
        issues.append("create video suffix field not bound to creator.project_suffix")
    text = " ".join(str(v.get("text", "")) for v in elements.values())
    if "1920x1080" not in text or "60 FPS" not in text:
        issues.append("create video menu does not expose 1920x1080 60 FPS defaults")
    if "createButton" not in elements or "prefixText" not in elements:
        issues.append("create video menu missing createButton or ISO prefixText")
    host_header = _read(HOST_HEADER, root)
    for decl in ("launchVideoEditorProject", "editorTick", "stopVideoEditorProject"):
        if decl not in host_header:
            issues.append(f"luau-script-host.h missing C07 declaration: {decl}")
    host = _read(HOST, root)
    for token in (
        "openVideoEditorProjectSession",
        "video_editor.app.launched",
        "video_editor-session.txt" if False else "video-editor-session.txt",
        "kVideoEditorRuntimeProject",
        "listVideoRecordings",
        "api_video_preview",
        "api_video_editor",
        "api_video_export",
        "api_video_media",
        "api_gui_image",
        "requestReplayPreviewFrame",
        "pollReplayPreviewFrame",
        "stopReplayPreviewProvider",
        "recorded_camera",
        'action == "ui_event"',
        'action == "world_call"',
        "ReplayWorld::capabilityCall",
        "replay.world.",
        "video_editor.preview.frame_ready",
        "video_editor.preview.frame_requested",
        "video_editor.preview.recorded_camera",
        "audio_waveform",
        "audio_ui",
        "audio_sync",
    ):
        if token not in host:
            issues.append(f"luau-script-host.cpp missing C07 native surface: {token}")
    return issues


def check_registry_and_docs(root: Path = ROOT) -> list[str]:
    issues: list[str] = []
    data = _registry(root)
    entries = {e["name"]: e for e in data["entries"]}
    for name, emitted in (
        ("video.preview", ["video_editor.preview.scrubbed", "video_editor.preview.played", "video_editor.preview.paused", "video_editor.preview.frame_requested", "video_editor.preview.frame_ready", "video_editor.preview.frame_failed", "video_editor.preview.recorded_camera"]),
        ("video.editor", ["video_editor.project.saved", "video_editor.edit.rejected", "video_editor.camera.keyframed", "video_editor.audio.waveform.rendered", "video_editor.audio.split.committed", "video_editor.timeline.split", "video_editor.timeline.zoom", "video_editor.timeline.scroll", "video_editor.marker.shortcut", "video_editor.save.shortcut", "video_editor.export.settings.changed", "video_editor.export.cancel_requested"]),
        ("video.export", ["video_editor.export.validated", "video_editor.export.open_requested", "creative.render.preview"]),
        ("video.media", ["video_editor.media.recordings.listed", "video_editor.media.picked"]),
        ("gui.image", ["creative.capability.called"]),
    ):
        entry = entries.get(name)
        if not entry:
            issues.append(f"registry missing capability {name}")
            continue
        if "editor" not in entry.get("contexts", []):
            issues.append(f"registry capability {name} is not available in editor context")
        for event in emitted:
            if event not in entry.get("emitted_events", []):
                issues.append(f"registry capability {name} missing emitted event {event}")
    docs = _read("docs/specs/mods/luau-api-reference.md", root)
    stub = _read("config/luau/mimita-api.luau", root)
    for name in ("video.preview", "video.editor", "video.export"):
        if f"`{name}`" not in docs:
            issues.append(f"generated Lua API reference missing {name}")
        if f"mimita.video.{name.split('.', 1)[1]}" not in stub:
            issues.append(f"generated Lua API stub missing {name}")
    return issues


def check_scenario(root: Path = ROOT) -> list[str]:
    issues: list[str] = []
    scenario = json.loads(_read(SCENARIO, root))
    # Reuse the one canonical scenario validator from dev-loop.py.
    spec = importlib.util.spec_from_file_location("c07_devloop", ROOT / "devscripts" / "dev-loop.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    try:
        module._scenario_validate(scenario, ROOT / SCENARIO)
    except Exception as error:  # noqa: BLE001
        issues.append(f"scenario fails canonical validator: {error}")
    steps = scenario.get("steps", [])
    setup = scenario.get("setup", [])
    commands = [f"{s.get('command', '')} {' '.join(str(a) for a in s.get('args', []))}" for s in steps]
    joined = "\n".join(commands)
    for required in (
        "record_start",
        "record_stop",
        "mainmenu",
        "luau_gui_pointer",
        "luau_gui_mouse",
        "luau_gui_key",
        "luau_gui_drop docs/evidence/creative-c07/c07_music.wav",
        "agent.snapshot",
    ):
        if required not in joined:
            issues.append(f"scenario missing command: {required}")
    if "replay.save" in joined or any(s.get("id") == "replay_save_json" for s in steps):
        issues.append("scenario still requires legacy replay.save intermediate instead of direct schema-v2 stream import")
    step_ids = {str(s.get("id") or "") for s in steps}
    for required_id in (
        "media_refresh", "import_recording_row1", "use_recorded_camera",
        "split_video", "zoom_in", "scroll_right", "shortcut_m_down",
        "shortcut_ctrl_down", "shortcut_s_down", "world_open",
        "world_track", "world_nudge_x", "world_hide", "fly_toggle_on",
        "fly_w_down", "cam_rec", "cam_main", "export_video",
        "export_preset_720", "export_cancel",
        "export_start_final", "wait_export_validated",
        "main_create_fallback_hover",
    ):
        if not any(sid == required_id or sid.startswith(required_id + "_") for sid in step_ids):
            issues.append(f"scenario missing required visible step: {required_id}")
    scenario_text = json.dumps(scenario, indent=2)
    for coordinate in (
        '"232",\n        "203"', '"1654",\n        "175"', '"119",\n        "682"',
        '"294",\n        "682"', '"517",\n        "682"', '"772",\n        "271"',
        '"761",\n        "508"', '"599",\n        "508"',
    ):
        if coordinate not in scenario_text:
            issues.append(f"scenario missing exact visible control coordinate: {coordinate!r}")
    event_waits = [s.get("wait_for_event", "") for s in setup + steps if s.get("wait_for_event")]
    for required_event in (
        "replay.record.stopped",
        "ui.button_input",
        "video_editor.app.launched",
        "luau.script.loaded",
        "luau.app.registered",
        "video_editor.media.recordings.listed",
        "video_editor.clip.added",
        "creative.timeline.clip.added",
        "video_editor.preview.frame_requested",
        "video_editor.preview.frame_ready",
        "video_editor.preview.played",
        "video_editor.preview.paused",
        "video_editor.preview.scrubbed",
        "video_editor.preview.recorded_camera",
        "video_editor.camera.keyframed",
        "video_editor.timeline.zoom",
        "video_editor.timeline.scroll",
        "video_editor.timeline.split",
        "replay.world.opened",
        "replay.world.objects.listed",
        "replay.world.camera.tracked",
        "replay.world.override.set",
        "replay.world.fly.updated",
        "replay.world.camera.activated",
        "audio_editor.media.imported",
        "creative.audio.clip.added",
        "video_editor.marker.shortcut",
        "creative.timeline.marker.created",
        "video_editor.save.shortcut",
        "video_editor.project.saved",
        "video_editor.project.opened",
        "creative.render.preview",
        "video_editor.export.settings.changed",
        "creative.render.started",
        "video_editor.export.cancel_requested",
        "creative.render.failed",
        "video_editor.export.validated",
        "video_editor.export.notification.shown",
        "video_editor.export.open_requested",
        "video_editor.app.close_requested",
    ):
        if required_event not in event_waits:
            issues.append(f"scenario never waits for required event: {required_event}")
    assertions = scenario.get("assertions", [])
    by_name = {a.get("id"): a for a in assertions}
    assertion_events = {a.get("event") for a in assertions}
    for required_event in (
        "video_editor.app.launched",
        "video_editor.media.recordings.listed",
        "video_editor.clip.added",
        "creative.timeline.clip.added",
        "video_editor.preview.frame_ready",
        "video_editor.preview.scrubbed",
        "video_editor.preview.recorded_camera",
        "creative.keyframe.created",
        "video_editor.camera.keyframed",
        "creative.timeline.clip.trimmed",
        "video_editor.timeline.zoom",
        "video_editor.timeline.scroll",
        "video_editor.timeline.split",
        "replay.world.opened",
        "replay.world.objects.listed",
        "replay.world.camera.tracked",
        "replay.world.override.set",
        "replay.world.fly.updated",
        "replay.world.camera.activated",
        "audio_editor.media.imported",
        "creative.audio.clip.added",
        "video_editor.marker.shortcut",
        "video_editor.save.shortcut",
        "creative.timeline.marker.created",
        "creative.render.preview",
        "video_editor.project.saved",
        "video_editor.project.opened",
        "video_editor.export.settings.changed",
        "video_editor.export.cancel_requested",
        "video_editor.export.validated",
        "creative.render.completed",
        "video_editor.export.open_requested",
        "video_editor.app.close_requested",
    ):
        if required_event not in assertion_events:
            issues.append(f"scenario missing positive assertion for {required_event}")
    for absent in ("luau.script.failed", "luau.api.denied", "video_editor.export.invalid",
                   "creative.operation.rejected", "process.crash",
                   "video_editor.preview.frame_failed"):
        matching = [a for a in assertions if a.get("type") == "event_absent" and a.get("event") == absent]
        if not matching:
            issues.append(f"scenario missing prohibited-event assertion for {absent}")
    if not any(a.get("type") == "event_fields_equal" and
               a.get("left", {}).get("event") == "video_editor.project.saved" and
               a.get("right", {}).get("event") == "video_editor.project.opened"
               for a in assertions):
        issues.append("scenario missing save/reopen revision equality assertion")
    for assertion_id, field, minimum in (
        ("A-V07-PREVIEW-FRAME-READY", "non_black_pixels", 1000),
        ("A-V07-PREVIEW-FRAME-COLORS", "distinct_colors", 50),
        ("A-V07-PREVIEW-FRAME-LUMA", "mean_luma", 0.02),
    ):
        a = by_name.get(assertion_id, {})
        if a.get("field") != field or (a.get("value") or 0) < minimum:
            issues.append(f"scenario missing real 3D frame metric assertion {assertion_id} ({field} >= {minimum})")
    validated = next((a for a in assertions if a.get("event") == "video_editor.export.validated"), {})
    where = validated.get("where", {})
    if where.get("video_frames") != 240 or where.get("width") != 1920 or where.get("fps") != "60":
        issues.append("scenario export assertion does not pin 1920x1080/60 240 frames")
    if where.get("full_decode") is not True or where.get("preview_export_aligned") is not True:
        issues.append("scenario export assertion missing full_decode/preview alignment")
    if not any(a.get("event") == "video_editor.export.cancel_requested" and
               a.get("where", {}).get("requested") is True for a in assertions):
        issues.append("scenario missing export cancel requested=true assertion")
    for assertion_id, cam in (
        ("A-V07-CAMERA-RECORDED-ACTIVE", "recorded"),
        ("A-V07-PREVIEW-RECORDED-CAMERA", "recorded"),
        ("A-V07-CAMERA-MAIN-ACTIVE", "camera-main"),
        ("A-V07-PREVIEW-MAIN-CAMERA", "camera-main"),
    ):
        a = by_name.get(assertion_id, {})
        if a.get("where", {}).get("camera_id") != cam:
            issues.append(f"scenario missing camera mode assertion {assertion_id} camera_id={cam}")
    cancelled = [a for a in assertions if a.get("event") == "creative.render.failed"]
    if not any(a.get("where", {}).get("reason_code") == "cancelled" for a in cancelled):
        issues.append("scenario missing cancelled export outcome assertion")
    for required_id in ("createButton", "videoButton"):
        if required_id not in scenario_text:
            issues.append(f"scenario missing native navigation button {required_id}")
    if "CREATE PROJECT" not in scenario_text:
        issues.append("scenario missing CREATE PROJECT click")
    return issues


def check_all(root: Path = ROOT) -> list[str]:
    return (check_lua_capabilities(root) + check_create_video_wiring(root)
            + check_registry_and_docs(root) + check_scenario(root))


def main() -> int:
    issues = check_all()
    if issues:
        for issue in issues:
            print("FAIL:", issue)
        return 1
    print("PASS: C07 static contract (Lua editor capabilities/owners, Create->Video wiring, registry/docs, scenario)")
    # Mutation checks: prove each static contract catches a deliberate defect.
    mutations: list[tuple[str, callable]] = []
    import tempfile
    import shutil

    def mutated_root(mutator):
        tmp = Path(tempfile.mkdtemp(prefix="c07-mut-"))
        for rel in (SCRIPT, GUI_MAIN, GUI_HEADER, HOST, HOST_HEADER, REGISTRY,
                    CREATE_VIDEO_MENU, SCENARIO, "config/luau/mimita-api.luau",
                    "docs/specs/mods/luau-api-reference.md"):
            dest = tmp / rel
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(ROOT / rel, dest)
        # dev-loop validator imports jsonc from devscripts; mutate_root only needs files.
        mutator(tmp)
        return tmp

    def replace_file(tmp: Path, rel: str, old: str, new: str):
        p = tmp / rel
        text = p.read_text(encoding="utf-8")
        assert old in text, (rel, old)
        p.write_text(text.replace(old, new), encoding="utf-8")

    def m1(tmp: Path):
        replace_file(tmp, GUI_MAIN, 'id == "videoButton"', 'id == "__mutated_videoButton"')

    def m2(tmp: Path):
        p = tmp / REGISTRY
        data = json.loads(p.read_text(encoding="utf-8"))
        data["entries"] = [e for e in data["entries"] if e["name"] != "video.preview"]
        p.write_text(json.dumps(data, indent=2), encoding="utf-8")

    def m3(tmp: Path):
        replace_file(tmp, SCRIPT, 'operation_type = "audio.clip"', 'operation_type = "__mutated_audio_clip"')

    def m4(tmp: Path):
        replace_file(tmp, GUI_MAIN, "LuauScriptHost::editorTick(dt);", "// mutated no editor tick")

    def m5(tmp: Path):
        p = tmp / SCENARIO
        data = json.loads(p.read_text(encoding="utf-8"))
        data["steps"] = [s for s in data["steps"] if s.get("id") != "wait_export_validated"]
        p.write_text(json.dumps(data, indent=2), encoding="utf-8")

    def m6(tmp: Path):
        p = tmp / SCENARIO
        data = json.loads(p.read_text(encoding="utf-8"))
        data["assertions"] = [a for a in data["assertions"] if a.get("event") != "creative.timeline.marker.created"]
        p.write_text(json.dumps(data, indent=2), encoding="utf-8")

    def m7(tmp: Path):
        replace_file(tmp, SCRIPT, 'layerId = "camera-main"', 'layerId = "__mutated_layer"')

    def m8(tmp: Path):
        replace_file(tmp, SCRIPT, "mimita.video.export(", "mimita.__mutated_export(")

    def m9(tmp: Path):
        replace_file(tmp, SCRIPT, 'string.find(text, "\\t", start, true)',
                     'string.find(text, "%t", start, true)')

    def m10(tmp: Path):
        p = tmp / SCENARIO
        data = json.loads(p.read_text(encoding="utf-8"))
        data["steps"] = [s for s in data["steps"]
                         if not str(s.get("id", "")).startswith("main_create_fallback")]
        p.write_text(json.dumps(data, indent=2), encoding="utf-8")

    def m11(tmp: Path):
        replace_file(tmp, SCRIPT, 'kind = "marker_shortcut"', 'kind = "__mutated_marker_shortcut"')

    def m12(tmp: Path):
        replace_file(tmp, SCRIPT, 'action = "frame"', 'action = "__mutated_frame"')

    def m13(tmp: Path):
        p = tmp / SCENARIO
        data = json.loads(p.read_text(encoding="utf-8"))
        data["assertions"] = [a for a in data["assertions"] if a.get("id") != "A-V07-EXPORT-CANCELLED"]
        p.write_text(json.dumps(data, indent=2), encoding="utf-8")

    def m14(tmp: Path):
        p = tmp / SCENARIO
        data = json.loads(p.read_text(encoding="utf-8"))
        data["steps"] = [s for s in data["steps"]
                         if not str(s.get("id", "")).startswith("split_video")]
        p.write_text(json.dumps(data, indent=2), encoding="utf-8")

    def m15(tmp: Path):
        p = tmp / SCENARIO
        data = json.loads(p.read_text(encoding="utf-8"))
        data["assertions"] = [a for a in data["assertions"]
                              if a.get("id") != "A-V07-PREVIEW-FRAME-READY"]
        p.write_text(json.dumps(data, indent=2), encoding="utf-8")

    detectors = [
        ("M-C07-01 menu route removed", m1, check_create_video_wiring),
        ("M-C07-02 capability registry entry removed", m2, check_registry_and_docs),
        ("M-C07-03 shared audio operation removed", m3, check_lua_capabilities),
        ("M-C07-04 editor tick skipped", m4, check_create_video_wiring),
        ("M-C07-05 export wait removed", m5, check_scenario),
        ("M-C07-06 marker assertion removed", m6, check_scenario),
        ("M-C07-07 camera FOV owner binding removed", m7, check_lua_capabilities),
        ("M-C07-08 export binding replaced", m8, check_lua_capabilities),
        ("M-C07-09 session tab parser regressed to %t", m9, check_lua_capabilities),
        ("M-C07-10 main-menu fallback click removed", m10, check_scenario),
        ("M-C07-11 marker shortcut removed", m11, check_lua_capabilities),
        ("M-C07-12 real preview frame request removed", m12, check_lua_capabilities),
        ("M-C07-13 export cancel outcome assertion removed", m13, check_scenario),
        ("M-C07-14 split video step removed", m14, check_scenario),
        ("M-C07-15 real 3D frame metric assertion removed", m15, check_scenario),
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
    print(f"PASS: C07 offline mutation checks ({len(detectors)}/{len(detectors)} detected)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
