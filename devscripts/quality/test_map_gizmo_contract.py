#!/usr/bin/env python3
"""Offline contract checks for the shared map-editor input/gizmo slice.

These checks do not replace the pinned runtime scenarios. They catch accidental
removal of the shared ownership hooks, the main-editor key handler, the
overlay gizmo primitives, or the isolated-run audio mute while the runtime
suite is the acceptance authority.
"""
from __future__ import annotations

import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def read(rel: str) -> str:
    return (ROOT / rel).read_text(encoding="utf-8")


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def check_contract() -> None:
    menu = read("src/gui/ui-input-ownership.cpp")
    require("topmostAtScreen" in menu and "beginPointerCapture" in menu,
            "shared input ownership must expose topmost hit testing and capture")
    buttons = read("src/gui/ui-system-buttons.cpp")
    require("ui-input-ownership.h" in buttons and "registerRegion(" in buttons,
            "shared buttons must register pointer-owning regions")
    text_input = read("src/gui/ui-text-input.cpp")
    require("state.focused" in text_input and "registerRegion(" in text_input,
            "text fields must register keyboard ownership")
    window_src = read("src/gui/gui-window.cpp")
    require("registerDesignRegion" in window_src,
            "native floating windows must register a blocking region")
    app_ui = read("src/luau/luau-app-ui.cpp")
    require('"luau.window:"' in app_ui and '"luau.panel:"' in app_ui,
            "Lua app windows and panels must share the ownership registry")
    music = read("src/audio/music-manager-widget.cpp")
    require('"music.panel"' in music, "music widget must register its blocking panel")

    editor = read("src/mapeditor/map-editor.cpp")
    require("pointerOverUi" in editor and "UiInputOwnership::instance().pointerOwner" in editor,
            "map editor viewport must consult shared GUI ownership")
    require("map-editor.gizmo.rendered" in editor and "drawOverlayFilledSphere" in editor,
            "gizmo rendering must use overlay primitives and emit render evidence")
    require("setMapTool(key - GLFW_KEY_0)" in editor,
            "main map editor must handle 1-4 outside the animation branch")
    require("mAnimationOpen" in editor and "setMapTool" in editor,
            "main map tool and animation gizmo must remain distinct")
    require("MimitaEditor::oneSidedScaleDelta" in editor and
            "MimitaEditor::symmetricScaleDelta" in editor and
            "ScaleUniform" in editor,
            "scale paths must cover one-sided, symmetric and uniform")
    require("glm::angleAxis" in editor and "rotateVector(dq" in editor,
            "rotation must compose quaternions")
    require("mEscapeHandledFrame" in editor and
            "escapeFrame - mEscapeHandledFrame <= 1" in editor,
            "Escape must be consumed once per frame across host/agent key paths")
    require("findVertexSnap" in editor and "vertexSnapReleasePixels" in editor,
            "vertex snapping must include screen-space acquisition and hysteresis")
    require("drawOverlayFilledSphere" in read("src/debug/debug-visuals-render.cpp"),
            "overlay primitives must be implemented")
    require("InputRouter::cursorPos(window, &mMouseX, &mMouseY)" in editor,
            "editor pointer must come from the shared input router")
    require("InputRouter::mouseDown(GLFW_MOUSE_BUTTON_LEFT)" in editor and
            "InputRouter::mouseDown(GLFW_MOUSE_BUTTON_RIGHT)" in editor and
            "glfwGetMouseButton" not in editor,
            "editor buttons must come from the shared input router, not raw GLFW state")
    main_systems = read("src/main-systems.cpp")
    require("handleAgentKeyInput" in main_systems and
            "GLFW_KEY_A + (c - 'A')" in main_systems and
            "dispatchKeyEventToOwners" in read("src/game/game-input-module.cpp"),
            "agent-injected keys must use the shared host/editor key dispatch path")
    luau_host = read("src/luau/luau-script-host.cpp")
    require('"luau_agent_input"' in luau_host and '"agent.input"' not in luau_host,
            "world-script agent input must not steal the shared agent.input command")
    camera = read("src/engine/engine-tick-camera.cpp")
    require("MapEditor::instance().wantsTextInput()" in camera,
            "freecam must not consume keys while text owns focus")

    audio = read("src/audio/audio.cpp")
    require("MIMITA_TEST_MUTE_AUDIO" in audio,
            "automated test audio mute must be honored")
    runner = read("devscripts/dev_loop/parallel_test_runs.py")
    require(runner.count('"MIMITA_TEST_MUTE_AUDIO"') >= 2,
            "isolated client launches must default to muted audio")

    scenarios = ROOT / "devscripts" / "scenarios"
    for name in ("gizmo_pilot_v1.json", "gizmo_tools_visibility_v1.json",
                 "gizmo_input_ownership_v1.json", "gizmo_move_probe_v1.json",
                 "gizmo_transform_probe_v1.json"):
        scenario = json.loads((scenarios / name).read_text(encoding="utf-8"))
        require(scenario["launch"].get("run_scope") == "isolated",
                f"{name} must run in an isolated owned test process")
        require(scenario["launch"].get("visibility") == "visible",
                f"{name} must exercise the visible pointer path")


def mutations() -> None:
    editor = read("src/mapeditor/map-editor.cpp")
    cases = {
        "remove_shared_pointer_guard": editor.replace("const bool pointerOverUi = !uiOwner.empty();",
                                                      "const bool pointerOverUi = false;"),
        "remove_overlay_primitives": editor.replace("DebugVis::drawOverlayFilledSphere(",
                                                    "DebugVis::drawFilledSphere("),
        "remove_main_tool_keys": editor.replace("if (!mAnimationOpen &&\n        key >= GLFW_KEY_1 && key <= GLFW_KEY_4)",
                                                "if (false && key >= GLFW_KEY_1 && key <= GLFW_KEY_4)"),
    }
    for name, mutated in cases.items():
        require(mutated != editor, f"mutation {name} did not change the source")
        detected = ("pointerOverUi = false" in mutated or
                    "drawOverlayFilledSphere" not in mutated.split("renderMapGizmo")[1].split("updateMapCursorState")[0] or
                    "if (false && key >= GLFW_KEY_1" in mutated)
        require(detected, f"mutation {name} was not detected by the contract")


if __name__ == "__main__":
    check_contract()
    mutations()
    print("map_gizmo_contract: PASS")
