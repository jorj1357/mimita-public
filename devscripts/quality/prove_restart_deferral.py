"""Real isolated-run proof of staged-update restart deferral.

Uses the real published Windows game DLL/EXE through the root dev-loop
scenario runner with launcher-style MIMITA_UPDATE_STATE/COMMAND/BUILD_INFO
environment files. Proves deferral in a live multiplayer session and in an
unsaved map editor session, and a restart request after returning to a safe
main menu from multiplayer. No production credentials or publication involved.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
STAGED_BUILD = "unstable-eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee"
INSTALLED_BUILD = "unstable-aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"


def write_json(path: Path, value: dict) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(value, indent=2) + "\n", encoding="utf-8")


def run_scenario(dev_loop: Path, scenario_path: Path, env: dict, log_path: Path, timeout: float = 360.0):
    command = [sys.executable, str(dev_loop), "--scenario-file", str(scenario_path),
               "--no-dashboard", "--json"]
    completed = subprocess.run(
        command, cwd=str(ROOT), env=env, text=True, capture_output=True,
        timeout=timeout, encoding="utf-8", errors="replace")
    log_path.write_text((completed.stdout or "") + "\n--- STDERR ---\n" + (completed.stderr or ""),
                        encoding="utf-8")
    parsed = None
    for line in (completed.stdout or "").splitlines():
        if line.startswith("[DEV SCENARIO RESULT] "):
            match = re.search(r"result=(.+)$", line)
            if match:
                result_path = Path(match.group(1).strip())
                if result_path.is_file():
                    try:
                        parsed = json.loads(result_path.read_text(encoding="utf-8"))
                    except (OSError, ValueError):
                        parsed = None
    return completed.returncode, parsed, completed.stdout or "", completed.stderr or ""


def journal_event_lines(path: Path, names: set[str]) -> list[dict]:
    found = []
    if not path.is_file():
        return found
    for line in path.read_text(encoding="utf-8", errors="ignore").splitlines():
        try:
            record = json.loads(line)
        except ValueError:
            continue
        if str(record.get("event") or "") in names:
            found.append(record)
    return found


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--work", type=Path, default=ROOT / ".dev" / "update-deferral-proof")
    parser.add_argument("--evidence-out", type=Path,
                        default=ROOT / "docs" / "evidence" / "distribution" /
                        "20261221-restart-deferral-proof.json")
    parser.add_argument("--game-generation", type=int, default=0)
    args = parser.parse_args()
    work = args.work.resolve()
    if work.exists():
        shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True, exist_ok=True)
    game_generation = args.game_generation
    if game_generation <= 0:
        current = json.loads((ROOT / "build" / "game" / "current.json").read_text(encoding="utf-8"))
        game_generation = int(current.get("generation") or 0)
    state_path = work / "update-state.json"
    command_path = work / "update-command.json"
    build_info_path = work / "build-info.json"
    write_json(state_path, {
        "state": "staged", "build_id": STAGED_BUILD, "channel": "unstable",
        "message": "Update staged; will restart when safe",
        "restart_behavior": "auto_safe_menu",
    })
    write_json(build_info_path, {
        "channel": "unstable", "build_id": INSTALLED_BUILD,
        "build_time": "2026-12-21T00:00:00.000Z",
        "commit": "a" * 40, "publisher": "deferral-proof",
        "installed_sequence": 1, "notes": ["Installed base build"],
    })
    base_env = os.environ.copy()
    base_env.update({
        "MIMITA_UPDATE_STATE": str(state_path),
        "MIMITA_UPDATE_COMMAND": str(command_path),
        "MIMITA_BUILD_INFO": str(build_info_path),
        "MIMITA_TEST_MUTE_AUDIO": "1",
    })
    dev_loop = ROOT / "devscripts" / "dev-loop.py"
    proof = {
        "evidence_kind": "real-isolated-game-scenario-launcher-state",
        "note": "Real game/runtime deferral proof using launcher state file contract; no production publication proof.",
        "game_generation": game_generation,
        "staged_build_id": STAGED_BUILD,
        "installed_build_id": INSTALLED_BUILD,
        "work": str(work),
        "scenarios": [],
    }

    def run_case(name: str, scenario: dict, expect_command: bool | None):
        if command_path.exists():
            command_path.unlink()
        scenario_path = work / f"{name}.scenario.json"
        write_json(scenario_path, scenario)
        rc, parsed, stdout, stderr = run_scenario(
            dev_loop, scenario_path, base_env, work / f"{name}.log")
        client_journal = Path(str((parsed or {}).get("journal_paths", {}).get("client") or ""))
        interesting = {"distribution.update.prompted", "distribution.update.restart_deferred",
                       "distribution.update.restart_requested", "distribution.update.accepted",
                       "network.mode.start", "world-project.created", "map-editor.create.applied",
                       "map-editor.chunk.added", "map-editor.object.added", "process.crash"}
        event_lines = journal_event_lines(client_journal, interesting)
        command_doc = None
        if command_path.is_file():
            try:
                command_doc = json.loads(command_path.read_text(encoding="utf-8"))
            except ValueError:
                command_doc = {"raw": command_path.read_text(encoding="utf-8", errors="ignore")}
        entry = {
            "name": name,
            "scenario_id": scenario["id"],
            "returncode": rc,
            "verdict": (parsed or {}).get("verdict"),
            "run_id": (parsed or {}).get("run_id"),
            "client_journal": str(client_journal),
            "log": str(work / f"{name}.log"),
            "command_written": command_path.is_file(),
            "command_file": command_doc,
            "events": event_lines,
            "assertions": (parsed or {}).get("observed_behavior", {}).get("assertions"),
            "result_path": (parsed or {}).get("result_path", ""),
        }
        if expect_command is not None:
            entry["command_expectation"] = expect_command
            entry["pass"] = bool(rc == 0 and parsed and parsed.get("verdict") == "PASS"
                                 and command_path.is_file() == expect_command)
        else:
            entry["pass"] = bool(rc == 0 and parsed and parsed.get("verdict") == "PASS")
        proof["scenarios"].append(entry)
        return entry

    multiplayer_defer = {
        "schema_version": 1,
        "id": "updater_multiplayer_deferral_v1",
        "description": "Live isolated multiplayer client with staged update must emit restart_deferred and not request/perform restart while connected.",
        "launch": {"profile": "tdm-validation", "launch_mode": 31,
                   "map": "dust2cyberiav4", "game_generation": game_generation,
                   "run_scope": "isolated", "visibility": "visible",
                   "reuse_matching_run": False},
        "setup": [{"id": "wait_active", "wait_for_event": "network.mode.start",
                   "where": {"stage": "active"}, "timeout_seconds": 150}],
        "steps": [{"id": "observe_multiplayer", "wait_seconds": 4}],
        "assertions": [
            {"id": "A-DEFERRED", "type": "event_count_at_least",
             "event": "distribution.update.restart_deferred", "minimum": 1},
            {"id": "A-NO-RESTART", "type": "event_count_at_most",
             "event": "distribution.update.restart_requested", "maximum": 0},
            {"id": "A-NO-CRASH", "type": "event_absent", "event": "process.crash"},
        ],
        "timeout_seconds": 240,
    }
    run_case("multiplayer_deferral", multiplayer_defer, expect_command=False)

    project_id = f"updater_deferral_{int(time.time())}"
    editor_defer = {
        "schema_version": 1,
        "id": "updater_editor_deferral_v1",
        "description": "Map editor session with unsaved edits and staged update must emit restart_deferred and not request restart.",
        "launch": {"profile": "rpg-grasslands", "launch_mode": "82",
                   "map": "grasslands", "game_generation": game_generation,
                   "run_scope": "isolated", "visibility": "visible",
                   "reuse_matching_run": False},
        "steps": [
            {"id": "create_project", "command": "mapeditor_create",
             "args": [project_id, "unsaved editor deferral proof"], "delay_ms_after": 2500},
            {"id": "add_unsaved_block", "command": "mapeditor",
             "args": ["add", "block", "unsaved_deferral_probe"], "delay_ms_after": 800},
            {"id": "editor_status", "command": "mapeditor", "args": ["status"],
             "delay_ms_after": 300},
            {"id": "observe_editor", "wait_seconds": 4},
        ],
        "assertions": [
            {"id": "A-PROJECT", "type": "event_present", "event": "world-project.created",
             "where": {"project_id": project_id}},
            {"id": "A-EDITOR-ACTIVE", "type": "event_field_equals",
             "event": "map-editor.create.applied", "field": "editor_active", "equals": True},
            {"id": "A-DEFERRED", "type": "event_count_at_least",
             "event": "distribution.update.restart_deferred", "minimum": 1},
            {"id": "A-NO-RESTART", "type": "event_count_at_most",
             "event": "distribution.update.restart_requested", "maximum": 0},
            {"id": "A-NO-CRASH", "type": "event_absent", "event": "process.crash"},
        ],
        "timeout_seconds": 240,
    }
    run_case("editor_deferral", editor_defer, expect_command=False)

    multiplayer_safe = {
        "schema_version": 1,
        "id": "updater_multiplayer_safe_restart_v1",
        "description": "Live multiplayer client with staged update defers first, then requests restart after returning to main menu.",
        "launch": {"profile": "tdm-validation", "launch_mode": 31,
                   "map": "dust2cyberiav4", "game_generation": game_generation,
                   "run_scope": "isolated", "visibility": "visible",
                   "reuse_matching_run": False},
        "setup": [{"id": "wait_active", "wait_for_event": "network.mode.start",
                   "where": {"stage": "active"}, "timeout_seconds": 150}],
        "steps": [
            {"id": "observe_multiplayer", "wait_seconds": 3},
            {"id": "return_main_menu", "command": "mainmenu", "delay_ms_after": 2000},
            {"id": "observe_safe", "wait_seconds": 4},
        ],
        "assertions": [
            {"id": "A-DEFERRED", "type": "event_count_at_least",
             "event": "distribution.update.restart_deferred", "minimum": 1},
            {"id": "A-RESTART-REQUESTED", "type": "event_count_at_least",
             "event": "distribution.update.restart_requested", "minimum": 1},
            {"id": "A-NO-CRASH", "type": "event_absent", "event": "process.crash"},
        ],
        "timeout_seconds": 240,
    }
    # Only assert the command file when the safe-menu transition reaches the
    # main menu; the verdict covers the event contract.
    run_case("multiplayer_safe_restart", multiplayer_safe, expect_command=None)

    # Verify the safe case wrote the launcher exit command.
    safe_entry = proof["scenarios"][-1]
    safe_command_ok = safe_entry.get("command_file", {}) and str(
        safe_entry.get("command_file", {}).get("action") or "") == "exit"
    safe_entry["command_expectation"] = True
    safe_entry["pass"] = bool(safe_entry["pass"] and safe_command_ok)
    proof["all_passed"] = all(item["pass"] for item in proof["scenarios"])
    args.evidence_out.parent.mkdir(parents=True, exist_ok=True)
    args.evidence_out.write_text(json.dumps(proof, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(proof, indent=2))
    return 0 if proof["all_passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
