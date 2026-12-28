"""Real isolated-game proof that the Luau updater UI renders and interacts.

Uses the real published Windows game DLL/EXE through the root dev-loop
scenario runner with launcher-style update state. It proves the Luau app
reports banner/settings rendering and submits a preference request through
the narrow update capability; native launcher/install authority is not mocked.
"""

from __future__ import annotations

import argparse
import json
import os
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
QUALITY = Path(__file__).resolve().parent
if str(QUALITY) not in sys.path:
    sys.path.insert(0, str(QUALITY))

from prove_restart_deferral import run_scenario, journal_event_lines, write_json, STAGED_BUILD, INSTALLED_BUILD  # noqa: E402


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--work", type=Path, default=ROOT / ".dev" / "update-ui-proof")
    parser.add_argument("--evidence-out", type=Path,
                        default=ROOT / "docs" / "evidence" / "distribution" / "20261227-luau-update-ui-proof.json")
    parser.add_argument("--game-generation", type=int, default=0)
    args = parser.parse_args()
    work = args.work.resolve()
    if work.exists():
        import shutil
        shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True, exist_ok=True)
    generation = args.game_generation
    if generation <= 0:
        generation = int(json.loads((ROOT / "build" / "game" / "current.json").read_text(encoding="utf-8")).get("generation") or 0)
    state_path = work / "update-state.json"
    command_path = work / "update-command.json"
    build_info_path = work / "build-info.json"
    write_json(state_path, {
        "state": "staged", "build_id": STAGED_BUILD, "channel": "unstable",
        "message": "Update staged; will restart when safe",
        "restart_behavior": "ask", "auto_download": True,
        "installed_build_id": INSTALLED_BUILD,
    })
    write_json(build_info_path, {
        "channel": "unstable", "build_id": INSTALLED_BUILD,
        "build_time": "2026-12-27T00:00:00.000Z", "commit": "a" * 40,
        "publisher": "ui-proof", "installed_sequence": 1,
    })
    env = os.environ.copy()
    env.update({
        "MIMITA_UPDATE_STATE": str(state_path),
        "MIMITA_UPDATE_COMMAND": str(command_path),
        "MIMITA_BUILD_INFO": str(build_info_path),
        "MIMITA_TEST_MUTE_AUDIO": "1",
    })
    scenario = {
        "schema_version": 1,
        "id": "updater_luau_ui_v1",
        "description": "Luau updater UI renders the staged update and submits preference actions.",
        "launch": {"profile": "tdm-validation", "launch_mode": 31,
                   "map": "dust2cyberiav4", "game_generation": generation,
                   "run_scope": "isolated", "visibility": "visible",
                   "reuse_matching_run": False},
        "setup": [],
        "steps": [
            {"id": "observe_banner", "wait_seconds": 3},
            {"id": "open_settings_ui", "command": "update_ui", "args": ["open"], "delay_ms_after": 1500},
            {"id": "toggle_auto_off", "command": "agent.mouse_click",
             "args": ["239", "144", "left"],
             "delay_ms_after": 1500},
            {"id": "observe_ui", "wait_seconds": 2},
        ],
        "assertions": [
            {"id": "A-BANNER", "type": "event_present", "event": "distribution.ui.reported",
             "where": {"phase": "banner_shown"}},
            {"id": "A-SETTINGS-OPEN", "type": "event_present", "event": "distribution.ui.reported",
             "where": {"phase": "settings_opened"}},
            {"id": "A-ACTION", "type": "event_present", "event": "distribution.ui.action",
             "where": {"action": "set_preferences"}},
            {"id": "A-DEFERRED", "type": "event_count_at_least", "event": "distribution.update.restart_deferred", "minimum": 1},
            {"id": "A-NO-RESTART", "type": "event_count_at_most", "event": "distribution.update.restart_requested", "maximum": 0},
            {"id": "A-NO-CRASH", "type": "event_absent", "event": "process.crash"},
        ],
        "timeout_seconds": 240,
    }
    scenario_path = work / "scenario.json"
    write_json(scenario_path, scenario)
    rc, parsed, stdout, stderr = run_scenario(ROOT / "devscripts" / "dev-loop.py", scenario_path, env, work / "scenario.log")
    client_journal = Path(str((parsed or {}).get("journal_paths", {}).get("client") or ""))
    names = {"distribution.ui.reported", "distribution.ui.action", "distribution.ui.settings.requested",
             "distribution.update.restart_deferred", "distribution.update.restart_requested",
             "distribution.update.dismissed", "distribution.update.accepted", "luau.api.call",
             "luau.api.denied", "process.crash"}
    events = journal_event_lines(client_journal, names)
    command_doc = None
    if command_path.is_file():
        try:
            command_doc = json.loads(command_path.read_text(encoding="utf-8"))
        except ValueError:
            command_doc = None
    proof = {
        "evidence_kind": "real-isolated-game-luau-updater-ui",
        "note": "Local mock launcher state files; no production signing/publication.",
        "game_generation": generation,
        "run_id": (parsed or {}).get("run_id"),
        "verdict": (parsed or {}).get("verdict"),
        "client_journal": str(client_journal),
        "command_file": command_doc,
        "events": events,
        "assertions": (parsed or {}).get("observed_behavior", {}).get("assertions"),
        "all_passed": bool(rc == 0 and parsed and parsed.get("verdict") == "PASS"),
    }
    evidence = json.dumps(proof, indent=2) + "\n"
    args.evidence_out.parent.mkdir(parents=True, exist_ok=True)
    args.evidence_out.write_text(evidence, encoding="utf-8")
    print(evidence)
    return 0 if proof["all_passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
