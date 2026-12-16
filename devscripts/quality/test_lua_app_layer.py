#!/usr/bin/env python3
"""C03 Lua application layer offline regression and mutation checks.

These checks validate the static contract that the live scenario
(devscripts/scenarios/lua_app_layer_v1.json) proves at runtime: default-deny
capability manifests, stripped unsafe libraries, editor context routing,
per-script hot reload with last-good and state migration, generation-leased
jobs, and capability-registry coverage for the gui/app/state/input/window/
clipboard/notification/project/file_dialog/job/video/render/creative bindings.
They are mutation-tested in-process against copies of the source strings.
"""
from __future__ import annotations

import importlib.util
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
if str(ROOT / "devscripts") not in sys.path:
    sys.path.insert(0, str(ROOT / "devscripts"))


def _source(rel: str) -> str:
    return (ROOT / rel).read_text(encoding="utf-8")


def _load_dev_loop():
    spec = importlib.util.spec_from_file_location("devloop_c03", ROOT / "devscripts/dev-loop.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


HOST = "src/luau/luau-script-host.cpp"
RUNTIME = "src/luau/luau-runtime.cpp"
APP_UI = "src/luau/luau-app-ui.cpp"


def check_default_deny(host: str) -> list[str]:
    issues = []
    if "bool allowed = false;" not in host:
        issues.append("requireCapability is not default-deny")
    if "if (script.capabilities.empty())\n        principal.permissions.insert(\"*\");" in host:
        issues.append("scriptPrincipal still grants wildcard on empty manifest")
    if "if (declared == \"*\" || declared == capability" not in host:
        issues.append("explicit capability match missing")
    return issues


def check_runtime_creative_grant(runtime: str) -> list[str]:
    issues = []
    if 'const std::string capability = "creative." + fieldName;' not in runtime:
        issues.append("wrapCreativeBindings does not prefix capability with creative.")
    if '"creative." + fieldName' not in runtime:
        issues.append("creative capability key prefix missing")
    if 'lua_setfield(state, table, fieldName.c_str());' not in runtime:
        issues.append("creative table field must stay unprefixed")
    if 'capabilityAllowed(*limits, name)' not in runtime:
        issues.append("gatedCreativeCall must check the manifest")
    return issues


def check_unsafe_libs(source: str, label: str) -> list[str]:
    issues = []
    for lib in ("io", "os", "package", "debug", "require", "dofile", "loadfile"):
        if f'"{lib}"' not in source:
            issues.append(f"{label}: unsafe library {lib} not stripped")
    return issues


def check_editor_context(host: str) -> list[str]:
    issues = []
    if 'header.context != "editor"' not in host:
        issues.append("editor context not accepted by header parser")
    if 'bool contextMatchesRole(' not in host or 'if (role == "editor") return context == "editor";' not in host:
        issues.append("editor context role routing missing")
    if "ScriptRuntime gEditorRuntime;" not in host:
        issues.append("editor runtime state missing")
    if "gEditorRuntime.role = \"editor\";" not in host:
        issues.append("editor runtime not ticked")
    return issues


def check_reload_last_good(host: str) -> list[str]:
    issues = []
    start = host.find("bool reloadRuntime(")
    end = host.find("void pollRuntime(ScriptRuntime&", start)
    block = host[start:end]
    if "rejectedCount" not in block:
        issues.append("per-script rejection accounting missing")
    if "keep the previous valid VM" not in block:
        issues.append("last-good retention missing")
    if 'emitEvent("code_editor.live_reload.rejected"' not in block:
        issues.append("per-script rejected event missing")
    if 'emitEvent("luau.script.state.preserved"' not in block:
        issues.append("state preserved event missing")
    if "captureScriptState(*old" not in block or "restoreScriptState(*script" not in block:
        issues.append("state capture/restore missing")
    if "pendingMigration = true" not in block or "finishPendingMigration" not in host:
        issues.append("state migration path missing")
    mig_start = host.find("void finishPendingMigration(")
    mig_end = host.find("// ── Background job bridge", mig_start)
    mig_block = host[mig_start:mig_end] if mig_start >= 0 and mig_end > mig_start else ""
    if 'lua_getglobal(script.state, "migrateState")' in mig_block or 'lua_getfield(script.state, -1, "migrateState")' not in mig_block or "lua_getfenv(script.state, -1)" not in mig_block:
        issues.append("migration looks up migrateState on main globals instead of sandboxed thread environment")
    restore_start = host.find("void restoreScriptState(")
    restore_end = host.find("void emitScriptStateEvent", restore_start)
    restore_block = host[restore_start:restore_end] if restore_start >= 0 and restore_end > restore_start else ""
    if "lua_settable(state, -3);" not in restore_block or "lua_settable(state, -2);" in restore_block:
        issues.append("restoreScriptState uses wrong Lua table stack index")
    if "lastCapabilityEmitTick" not in host:
        issues.append("capability aggregate emission is not spread across ticks")
    if "if (!runtime.scripts.empty())" in block and "rejected = true; break;" in block:
        issues.append("whole-batch rejection still present")
    return issues


def check_jobs(host: str) -> list[str]:
    issues = []
    if "cancelJobsForScript" not in host:
        issues.append("job cancellation on unload missing")
    if 'emitEvent("luau.job.cancelled", "generation_unloaded"' not in host:
        issues.append("generation_unloaded cancellation event missing")
    if "job->generation != completion.generation" not in host or "script->generation == job.generation" not in host:
        issues.append("VM generation check missing in job completion")
    if "job.completeTick" not in host:
        issues.append("deferred job tick horizon missing")
    return issues


def check_app_ui(ui: str) -> list[str]:
    issues = []
    for token in ("uiButton(", "uiCheckbox(", "uiSlider(", "uiTextInputRender(",
                  "uiBeginScrollArea(", "uiEndScrollArea(", "uiDrawRect(",
                  "uiDrawText(", "r::scissor(", "gui.button.clicked",
                  "gui.window.resized", "gui.drop.received", "gui.text_input.changed"):
        if token not in ui:
            issues.append(f"luau-app-ui missing native reuse/event token {token}")
    return issues


def check_registry(registry: dict, host: str) -> list[str]:
    issues = []
    entries = {e["name"]: e for e in registry.get("entries", [])}
    bindings = set(re.findall(r'\{\s*"([^"]*)"\s*,\s*"([^"]+)"\s*,\s*api_[A-Za-z0-9_]+\s*\}', host))
    names = {f"{ns}.{n}" if ns else n for ns, n in bindings} | {"wait"}
    lua_entries = {n for n, e in entries.items() if e.get("kind") == "lua"}
    if names - lua_entries:
        issues.append(f"undocumented bindings: {sorted(names - lua_entries)[:5]}")
    if lua_entries - names:
        issues.append(f"registry entries without binding: {sorted(lua_entries - names)[:5]}")
    required = {
        "gui.begin", "gui.window", "gui.button", "gui.checkbox", "gui.slider",
        "gui.text_input", "gui.scroll_begin", "gui.scroll_end", "gui.clip_begin",
        "gui.clip_end", "gui.drop_target", "gui.on_drop", "app.register",
        "app.navigate", "state.get", "state.set", "input.cursor",
        "window.info", "clipboard.get", "notification.show", "file_dialog.open",
        "job.start", "job.poll", "job.on_complete", "video.project_state",
        "render.postfx", "creative.submit", "creative.query",
    }
    missing = sorted(required - set(entries))
    if missing:
        issues.append(f"missing C03 registry entries: {missing}")
    for name in required & set(entries):
        entry = entries[name]
        contexts = entry.get("contexts") or []
        if name.startswith(("gui.", "app.", "input.", "window.", "clipboard.",
                            "notification.", "file_dialog.", "render.")):
            if "editor" not in contexts or "client" not in contexts:
                issues.append(f"{name}: expected client+editor contexts, got {contexts}")
        if "server" in contexts and name.startswith(("gui.", "app.", "input.")):
            issues.append(f"{name}: editor/client GUI capability must not allow server")
        if not entry.get("remote_safe") is False:
            issues.append(f"{name}: expected remote_safe=false")
    return issues


def check_scenario() -> list[str]:
    issues = []
    path = ROOT / "devscripts/scenarios/lua_app_layer_v1.json"
    if not path.is_file():
        return ["lua_app_layer_v1 scenario missing"]
    data = json.loads(path.read_text(encoding="utf-8"))
    sandbox = ROOT / "devscripts/scenarios/lua_sandbox_regression_v1.json"
    try:
        dev_loop = _load_dev_loop()
        dev_loop._scenario_validate(data, path)
        if not sandbox.is_file():
            issues.append("lua_sandbox_regression_v1 (T-LUA-03) scenario missing")
        else:
            dev_loop._scenario_validate(
                json.loads(sandbox.read_text(encoding="utf-8")), sandbox)
    except Exception as error:  # noqa: BLE001
        issues.append(f"scenario invalid: {error}")
    assertions = " ".join(a.get("id", "") for a in data.get("assertions", []))
    for requirement in (
        "A-LUA-01", "A-LUA-02", "A-LUA-03", "A-LUA-04", "A-LUA-05", "A-LUA-06",
    ):
        if requirement not in assertions:
            issues.append(f"scenario missing assertion family {requirement}")
    text = path.read_text(encoding="utf-8")
    for needed in ("luau_app_hot_reload_variant", "luau_app_hot_reload_batch",
                   "luau_app_hot_reload_migrate", "luau_gui_pointer",
                   "luau_gui_drop", "luau_gui_scroll", "luau.job.cancelled"):
        if needed not in text:
            issues.append(f"scenario missing step/event {needed}")
    return issues


def main() -> int:
    host = _source(HOST)
    runtime = _source(RUNTIME)
    ui = _source(APP_UI)
    registry = json.loads(_source("config/luau/capabilities.json"))

    issues: list[str] = []
    issues += check_default_deny(host)
    issues += check_unsafe_libs(host, "host")
    issues += check_unsafe_libs(runtime, "luau-runtime")
    issues += check_runtime_creative_grant(runtime)
    issues += check_editor_context(host)
    issues += check_reload_last_good(host)
    issues += check_jobs(host)
    issues += check_app_ui(ui)
    issues += check_registry(registry, host)
    issues += check_scenario()
    if issues:
        print("FAIL:\n  " + "\n  ".join(issues))
        return 1

    # Mutation checks: mutate copies and verify the checks catch the fault
    # (M-LUA-01 sandbox/allow-all, M-LUA-02 whole-batch reject, M-LUA-03
    # generation-unload callback/state).
    mutations = [
        ("M-LUA-01-default-deny", check_default_deny(
            host.replace("bool allowed = false;", "bool allowed = script.capabilities.empty();", 1))),
        ("M-LUA-01-creative-prefix", check_runtime_creative_grant(
            runtime.replace('const std::string capability = "creative." + fieldName;',
                            'const std::string capability = fieldName;', 1))),
        ("M-LUA-01-unsafe-os", check_unsafe_libs(
            host.replace('const char* names[] = {"io", "os",', 'const char* names[] = {"io",', 1), "host")),
        ("M-LUA-02-state-capture", check_reload_last_good(
            host.replace("captureScriptState(*old", "captureScriptState_mutated(*old", 1))),
        ("M-LUA-05-restore-stack", check_reload_last_good(
            host.replace(
                "for (auto it = parsed.begin(); it != parsed.end(); ++it)\n    {\n        lua_pushlstring(state, it.key().data(), it.key().size());\n        pushJson(state, it.value());\n        lua_settable(state, -3);",
                "for (auto it = parsed.begin(); it != parsed.end(); ++it)\n    {\n        lua_pushlstring(state, it.key().data(), it.key().size());\n        pushJson(state, it.value());\n        lua_settable(state, -2);",
                1))),
        ("M-LUA-06-migration-env", check_reload_last_good(
            host.replace(
                'lua_getfenv(script.state, -1);\n        lua_getfield(script.state, -1, "migrateState");',
                'lua_pop(script.state, 1);\n        lua_getglobal(script.state, "migrateState");',
                1))),
        ("M-LUA-03-generation-check", check_jobs(
            host.replace("script->generation == job.generation", "true", 1))),
        ("M-LUA-03-cancel-event", check_jobs(
            host.replace('emitEvent("luau.job.cancelled", "generation_unloaded"',
                         'emitEvent("luau.job.cancelled.mutated", "generation_unloaded"', 1))),
    ]
    for name, found in mutations:
        if not found:
            print(f"FAIL: mutation {name} was not detected")
            return 1
    print(f"PASS: C03 Lua app layer static contract ({len(registry['entries'])} registry entries, "
          f"{len(mutations)} mutations detected)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
