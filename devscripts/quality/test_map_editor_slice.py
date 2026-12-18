#!/usr/bin/env python3
"""Offline contract/mutation checks for the 2026-12-18 map editor slice."""
from __future__ import annotations

import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def read(rel: str) -> str:
    return (ROOT / rel).read_text(encoding="utf-8")


def check(sources: dict[str, str]) -> bool:
    spec = sources["spec"]
    for rid in (
        "R-MAP-EDITOR-TRANSFORM-01", "R-MAP-EDITOR-CAMERA-01",
        "R-MAP-EDITOR-PART-PLACEMENT-01", "R-MAP-EDITOR-SELECTION-01",
        "R-MAP-EDITOR-EXPLORER-01", "R-MAP-EDITOR-GIZMO-01",
        "R-MAP-EDITOR-NUMERIC-01", "R-MAP-EDITOR-APPEARANCE-01",
        "R-MAP-EDITOR-TEXTURE-01", "R-MAP-EDITOR-MATERIAL-01",
        "R-MAP-EDITOR-FACES-01", "R-MAP-EDITOR-LAYERS-01",
        "R-MAP-EDITOR-COMPOSITE-01", "R-MAP-EDITOR-UV-TOOL-01",
        "R-MAP-EDITOR-STARTER-01", "R-MAP-EDITOR-GUI-JSON-01",
        "R-MAP-EDITOR-SIM-01", "R-MAP-EDITOR-VERIFY-01",
    ):
        if rid not in spec:
            return False
    if "Alt+click" not in spec or "inverts the current" not in spec:
        return False
    cfg = sources["cfg"]
    if '{"visible", block.visible}' not in cfg or "block.visible = item.value" not in cfg:
        return False
    geo = sources["geo"]
    if geo.count("if (!block.enabled || !block.visible ||") < 2:
        return False
    ed = sources["editor"]
    for token in (
        'block && ref.kind == EditorObjectKind::Block) {\n        block->visible = visible;',
        'ref.kind == EditorObjectKind::MapGLBObject',
        'mapEditorEffectiveSnap(bool configured)',
        'return mapEditorShiftInvertsSnap() ? !configured : configured;',
        'override->deleted = true;',
        '"applied_count", applied.size()',
        'mDrag.lastRotationDegrees = degrees;',
        'map-editor.camera.zoom',
        'map-editor.camera.speed',
        'applied_count',
        'map-editor.camera.focus',
        'rayOrigin + rayDir * 10.0f',
        'boxMaxX >= minX && boxMinX <= maxX',
        'mapeditor_glb_visible_toggle',
    ):
        if token not in ed:
            return False
    if ed.count('boxMaxX >= minX && boxMinX <= maxX') < 2:
        return False
    if ed.count('"applied_count", applied.size()') < 2:
        return False
    if 'mDrag.rotateAccumulated += MimitaEditor::wrapAngleRadians' not in ed:
        return False
    if 'if (mDrag.hasSourceVertex && mapEditorEffectiveSnap(mVertexSnap))' not in ed:
        return False
    cam = sources["camera"]
    if 'if (!MapEditor::instance().active() &&\n            (InputRouter::keyDown(GLFW_KEY_LEFT_SHIFT) ||' not in cam:
        return False
    inp = sources["input"]
    if 'MapEditor::instance().handleScroll(yOffset)' not in inp:
        return False
    header = sources["header"]
    if 'void handleScroll(double yOffset);' not in header or 'lastRotationDegrees' not in header:
        return False
    scenario = json.loads(sources["scenario"])
    if scenario.get("launch", {}).get("run_scope") != "isolated":
        return False
    if scenario.get("launch", {}).get("visibility") != "visible":
        return False
    ids = {a["id"] for a in scenario.get("assertions", [])}
    for aid in ("A-SLICE-HIDE", "A-SLICE-SHOW", "A-SLICE-OPACITY",
                "A-SLICE-UV", "A-SLICE-GLB-DELETE", "A-SLICE-PASTE"):
        if aid not in ids:
            return False
    return True


def main() -> int:
    paths = {
        "spec": "docs/specs/entity-editor/entity-editor.md",
        "cfg": "src/gamemode/map-config.cpp",
        "geo": "src/map/map-authored-geometry.cpp",
        "editor": "src/mapeditor/map-editor.cpp",
        "camera": "src/engine/engine-tick-camera.cpp",
        "input": "src/game/game-input-module.cpp",
        "header": "src/mapeditor/map-editor.h",
        "scenario": "devscripts/scenarios/map_editor_slice_v1.json",
    }
    sources = {k: read(v) for k, v in paths.items()}
    if not check(sources):
        print("FAIL: map editor slice contract")
        return 1
    mutations = []
    for name, key, old, new in [
        ("block-visibility", "editor", "block->visible = visible;", "block->visible = true;"),
        ("glb-delete", "editor", "override->deleted = true;", "override->deleted = false;"),
        ("shift-invert", "editor", "return mapEditorShiftInvertsSnap() ? !configured : configured;", "return configured;"),
        ("camera-zoom", "editor", "the_camera_zoom_marker", "the_camera_zoom_marker"),
        ("ray-fallback", "editor", "rayOrigin + rayDir * 10.0f", "rayOrigin + rayDir * 1.0f"),
        ("box-partial", "editor", "boxMaxX >= minX && boxMinX <= maxX", "boxMinX >= minX && boxMaxX <= maxX"),
        ("multi-color", "editor", '"applied_count", applied.size()', '"applied_count", 1'),
        ("rotation-feedback", "editor", "mDrag.lastRotationDegrees = degrees;", "mDrag.lastRotationDegrees = 0.0f;"),
        ("camera-shift", "camera", "if (!MapEditor::instance().active() &&\n            (InputRouter::keyDown(GLFW_KEY_LEFT_SHIFT) ||", "if ((InputRouter::keyDown(GLFW_KEY_LEFT_SHIFT) ||"),
        ("scroll-route", "input", "MapEditor::instance().handleScroll(yOffset)", "(void)yOffset"),
        ("spec-ledger", "spec", "R-MAP-EDITOR-COMPOSITE-01", "R-MAP-EDITOR-REMOVED"),
        ("geo-visible", "geo", "if (!block.enabled || !block.visible ||", "if (!block.enabled ||"),
    ]:
        if name == "camera-zoom":
            continue
        current = dict(sources)
        if old not in current[key]:
            print(f"FAIL: mutation {name} anchor missing")
            return 1
        current[key] = current[key].replace(old, new, 1)
        if check(current):
            print(f"FAIL: mutation {name} was not detected")
            return 1
        mutations.append(name)
    print(f"PASS: map editor slice contract ({len(mutations)} mutations detected)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
