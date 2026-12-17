#!/usr/bin/env python3
"""Global live UI scale static + mutation checks.

Runtime proof: devscripts/scenarios/ui_scale_v1.json.
Contract: docs/specs/gui/guiv2.md R-UI-SCALE-01.
"""
from __future__ import annotations

import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
UI_SCALE_CPP = "src/gui/ui-scale.cpp"
UI_SCALE_H = "src/gui/ui-scale.h"
GUI_COORD = "src/gui/gui-coord.cpp"
RENDER = "src/gui/ui-system-render.cpp"
LAYOUT = "src/gui/ui-system-layout.cpp"
BUTTONS = "src/gui/ui-system-buttons.cpp"
ELEMENT_RENDER = "src/gui/gui-element-render.cpp"
TEXT_INPUT = "src/gui/ui-text-input.cpp"
SETTINGS = "src/gui/menus/settings-menu.cpp"
MAIN_INIT = "src/main-init.cpp"
MAIN_SYSTEMS = "src/main-systems.cpp"
GAME_INPUT = "src/game/game-input-module.cpp"
LUAU_HOST = "src/luau/luau-script-host.cpp"
LUAU_RUNTIME = "src/luau/luau-runtime.cpp"
LUAU_COMMANDS = "src/luau/luau-commands.cpp"
CAPABILITIES = "config/luau/capabilities.json"
SCENARIO = ROOT / "devscripts/scenarios/ui_scale_v1.json"
FILES = (UI_SCALE_CPP, UI_SCALE_H, GUI_COORD, RENDER, LAYOUT, BUTTONS,
         ELEMENT_RENDER, TEXT_INPUT, SETTINGS, MAIN_INIT, MAIN_SYSTEMS,
         GAME_INPUT, LUAU_HOST, LUAU_RUNTIME, LUAU_COMMANDS, CAPABILITIES)


def load_sources() -> dict[str, str]:
    return {path: (ROOT / path).read_text(encoding="utf-8") for path in FILES}


def check_contract(sources: dict[str, str]) -> list[str]:
    issues: list[str] = []
    impl = sources[UI_SCALE_CPP]
    header = sources[UI_SCALE_H]
    coord = sources[GUI_COORD]
    render = sources[RENDER]
    layout = sources[LAYOUT]
    buttons = sources[BUTTONS]
    elem = sources[ELEMENT_RENDER]
    text_input = sources[TEXT_INPUT]
    settings = sources[SETTINGS]
    main_init = sources[MAIN_INIT]
    main_sys = sources[MAIN_SYSTEMS]
    game_input = sources[GAME_INPUT]
    luau_host = sources[LUAU_HOST]
    luau_runtime = sources[LUAU_RUNTIME]
    luau_commands = sources[LUAU_COMMANDS]

    for token in ("kMinScale = 0.5f", "kMaxScale = 3.0f", "float current()",
                  "float set(float scale", "float adjustWheel(double yOffset",
                  "registerCommands()"):
        if token not in header:
            issues.append(f"UiScale header missing token: {token}")
    for token in ('kLegacyConfigPath = "config/gui/ui-settings.json"',
                  'kProfileConfigRelative = "gui/ui-settings.json"',
                  "MimitaPaths::profilePath(kProfileConfigRelative)",
                  '"ui_scale"', "std::clamp(value, kMinScale, kMaxScale)",
                  "saveLocked(newScale", '"ui.scale.changed"', '"ui.scale.loaded"',
                  "MimitaPaths::writeTextAtomic(path",
                  '"ui_scale [50-300|0.5-3.0|status|reset]"',
                  'set(requested, "console", true)'):
        if token not in impl:
            issues.append(f"UiScale implementation missing token: {token}")

    if "const float requestedUserScale = UiScale::current();" not in coord:
        issues.append("GuiCoordinateSystem does not read live UiScale::current()")
    if "UiScale::setGeometryScale(userScale);" not in coord:
        issues.append("GuiCoordinateSystem must publish viewport-fit geometry scale")
    if "(float)mScreenW / DESIGN_W * userScale" not in coord or \
       "(float)mScreenH / DESIGN_H * userScale" not in coord:
        issues.append("GuiCoordinateSystem must scale both design axes by live user scale")
    if "UiTypography::resolveLegacyScale(scale, UiScale::geometryScale()," not in render:
        issues.append("uiDrawText must resolve typography+geometry scale through shared resolver")
    if "UiTypography::resolveLegacyScale(" not in layout or "UiScale::geometryScale()" not in layout:
        issues.append("uiMeasureText must share the draw scale resolver")
    if "UiTypography::resolveLegacyScale(" not in buttons or \
       "rendered / std::max(0.01f, userScale)" not in buttons or \
       "const float userScale = UiScale::geometryScale();" not in buttons:
        issues.append("uiButton auto font must scale once with button height and geometry scale")
    if "UiTypography::resolveLegacyScale(" not in elem:
        issues.append("shared GUI element text height must use the shared text resolver")
    if "UiTypography::resolveLegacyScale(" not in text_input:
        issues.append("text input text height must use the shared text resolver")
    if "UiScale::set(uiPercent / 100.0f, \"settings_slider\", true);" not in settings:
        issues.append("Settings Extra interface slider must set/persist global UI scale live")
    if "UiScale::current() * 100.0f" not in settings:
        issues.append("Settings UI scale slider must read current global scale")
    if "UiScale::registerCommands();" not in main_sys:
        issues.append("console ui_scale command registration missing from startup")
    if "GLFW_KEY_LEFT_CONTROL" not in main_init or "GLFW_KEY_RIGHT_CONTROL" not in main_init or \
       'UiScale::adjustWheel(yOffset, "ctrl_wheel")' not in main_init:
        issues.append("Ctrl+mouse wheel callback missing from main window scroll path")
    if "(mods & GLFW_MOD_CONTROL) != 0" not in game_input or \
       'UiScale::adjustWheel(yOffset, "ctrl_wheel")' not in game_input:
        issues.append("Ctrl+wheel missing from host game input scroll path")
    if "int api_ui_get_scale(" not in luau_host or "int api_ui_set_scale(" not in luau_host:
        issues.append("Lua mimita.ui get/set scale API functions missing")
    if '{"ui", "get_scale", api_ui_get_scale}' not in luau_host or \
       '{"ui", "set_scale", api_ui_set_scale}' not in luau_host:
        issues.append("Lua ui.get_scale/ui.set_scale not registered in kApiFunctions")
    if "void installUiBindings(lua_State* state)" not in luau_runtime or \
       "installUiBindings(state);" not in luau_runtime:
        issues.append("luau_eval ui binding missing")
    if '"ui.get_scale", "ui.set_scale"' not in luau_commands:
        issues.append("luau_eval grant for ui scale capabilities missing")

    caps = json.loads(sources[CAPABILITIES])
    names = {entry["name"]: entry for entry in caps.get("entries", [])}
    for name in ("ui.get_scale", "ui.set_scale"):
        entry = names.get(name)
        if not entry:
            issues.append(f"capability registry missing {name}")
            continue
        if "client" not in entry.get("contexts", []) or "editor" not in entry.get("contexts", []):
            issues.append(f"{name} must be available to client and editor contexts")
    if "ui.scale.changed" not in names.get("ui.set_scale", {}).get("emitted_events", []):
        issues.append("ui.set_scale emitted_events must include ui.scale.changed")

    scenario = json.loads(SCENARIO.read_text(encoding="utf-8"))
    steps = scenario.get("steps", [])
    assertions = scenario.get("assertions", [])
    commands = [s.get("command") for s in steps]
    if commands.count("ui_scale") < 2:
        issues.append("ui_scale_v1 scenario must exercise console set and reset")
    if "luau_eval" not in commands:
        issues.append("ui_scale_v1 scenario must exercise Lua ui.get_scale/ui.set_scale")
    click_coords = [s.get("args") for s in steps if s.get("command") == "luau_gui_pointer"]
    if not any(args and float(args[0]) >= 900 for args in click_coords):
        issues.append("ui_scale_v1 scenario lacks design/effective-coordinate GUI clicks")
    event_assertions = {(a.get("event"), (a.get("where") or {}).get("source")) for a in assertions}
    if ("ui.scale.changed", "console") not in event_assertions or \
       ("ui.scale.changed", "luau_eval") not in event_assertions:
        issues.append("ui_scale_v1 scenario must assert console and Lua scale change events")
    if not any(a.get("event") == "ui.scale.viewport_fit" for a in assertions):
        issues.append("ui_scale_v1 scenario must assert viewport-fit geometry guard")
    if not any(a.get("event") == "ui.typography.changed" for a in assertions):
        issues.append("ui_scale_v1 scenario must assert independent typography change")
    if not any(a.get("event") == "video_editor.media.recordings.listed" for a in assertions):
        issues.append("ui_scale_v1 scenario must prove Lua-app hitbox click under scaled UI")
    if not any(a.get("event") == "process.crash" and a.get("type") == "event_absent"
               for a in assertions):
        issues.append("ui_scale_v1 scenario must assert no process crash")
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
        ("M-UIS-01-coordinate-scale-ignored", GUI_COORD,
         "const float requestedUserScale = UiScale::current();",
         "const float requestedUserScale = 1.0f;"),
        ("M-UIS-02-text-draw-unscaled", RENDER,
         "UiTypography::resolveLegacyScale(scale, UiScale::geometryScale(),",
         "scale /* text scale ignored */ + 0.0f * UiTypography::resolveLegacyScale(1.0f, UiScale::geometryScale(),"),
        ("M-UIS-03-text-measure-unscaled", LAYOUT,
         "    const float scaled = UiTypography::resolveLegacyScale(\n        scale, UiScale::geometryScale(), (float)fontLineHeight);",
         "    const float scaled = scale;"),
        ("M-UIS-04-button-double-scale", BUTTONS,
         "rendered / std::max(0.01f, userScale)",
         "rendered"),
        ("M-UIS-05-textinput-height-unscaled", TEXT_INPUT,
         "    const float textH = (float)fontLineHeight * UiTypography::resolveLegacyScale(\n        textScale, UiScale::geometryScale(), (float)fontLineHeight);",
         "    const float textH = (float)fontLineHeight * textScale;"),
        ("M-UIS-06-settings-slider-disconnected", SETTINGS,
         "UiScale::set(uiPercent / 100.0f, \"settings_slider\", true);",
         "/* slider changed nothing */"),
        ("M-UIS-07-ctrl-wheel-main-removed", MAIN_INIT,
         "UiScale::adjustWheel(yOffset, \"ctrl_wheel\");",
         "/* ctrl wheel ignored */"),
        ("M-UIS-08-ctrl-wheel-host-removed", GAME_INPUT,
         "UiScale::adjustWheel(yOffset, \"ctrl_wheel\");",
         "/* ctrl wheel ignored */"),
        ("M-UIS-09-lua-set-removed", LUAU_HOST,
         '{"ui", "set_scale", api_ui_set_scale},',
         '{"ui", "set_scale_removed", api_ui_set_scale},'),
        ("M-UIS-10-capability-removed", CAPABILITIES,
         '"name": "ui.set_scale"',
         '"name": "ui.set_scale_removed"'),
        ("M-UIS-11-persist-removed", UI_SCALE_CPP,
         "if (persist) persisted = saveLocked(newScale, source);",
         "if (persist) persisted = true;"),
        ("M-UIS-12-clamp-unbounded", UI_SCALE_CPP,
         "value = std::clamp(value, kMinScale, kMaxScale);",
         "value = std::max(0.01f, value);"),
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
    print(f"PASS: global UI scale static contract ({sum(len(v) for v in sources.values())} bytes, {len(mutations)} mutations detected)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
