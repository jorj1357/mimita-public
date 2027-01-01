"""Final integrated TDM acceptance on the pinned integration generation.

Normal menu launch -> two clients -> default-timing full round -> live Luau
edits (valid + invalid retention) -> results -> authored project map vote via
real operator pointer click -> map switch -> client-02 leave/rejoin reconnects
-> baseline restore. All user-facing actions and live script saves are
executed through the autonomous operator; clips/evidence are collected after.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import time
from datetime import datetime, timezone
from pathlib import Path

ROOT = Path(r"C:\mimita-v9")
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))
BASE_TMP = Path(__file__).resolve().parent
if str(BASE_TMP) not in sys.path:
    sys.path.insert(0, str(BASE_TMP))
import tdm_ui_proof as base  # noqa: E402

base.FOCUS_EVENTS.update({
    "community.preset.selected", "community.preset.launch_requested",
    "community.preset.invalid", "community.preset.launch_rejected",
    "network.gui-server.launch", "network.gui-server.local-gameplay-ready",
    "network.client.join.accepted", "network.client.join.playable",
    "network.client.disconnect.requested", "network.client.disconnect.sent",
    "network.client.connect.requested", "network.client.hello.sent",
    "network.mode.active", "network.mode.start",
    "luau.remote_project.received", "luau.remote_project.rejected",
    "luau.game.map_vote_opened", "luau.game.map_vote_cast",
    "luau.game.vote_map_sent", "luau.game.map_vote_result",
    "luau.game.map_vote_rejected", "luau.game.request_map",
    "map.swap.applied", "luau.snapshot.rejected", "luau.snapshot.superseded",
    "luau.map_vote.received", "cursor.l_pressed",
    "code_editor.script.save_rejected", "code_editor.script.document.persisted",
    "code_editor.external_file.detected",
    "cursor.mouse_lock_set", "cursor.launch_policy",
    "game.generation.swap_begin", "network.hotswap.suspend", "run.started",
})

WORK = ROOT / ".dev" / "tdm-final-acceptance"
AUTHORED_ID = "creator_tdm_map_proof_v1"
PROJECT_MAP = f"project:{AUTHORED_ID}"
HUD_TITLE_EDITED = "TEAM DEATHMATCH FINAL ACCEPT"
_PERSISTENT_OPERATOR = None
_ALL_OPERATOR_SPECS: list[dict] = []


def now_utc() -> str:
    return datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def write_plan(path: Path, plan_id: str, steps: list[dict]) -> Path:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps({
        "schema_version": 1, "id": plan_id,
        "description": "Final integrated TDM default-timing two-client acceptance via autonomous operator",
        "steps": steps,
    }, indent=2) + "\n", encoding="utf-8")
    return path


def refresh_operator_cache(op) -> None:
    if op is None:
        return
    try:
        children = sorted(op.run_dir.iterdir())
    except OSError:
        return
    for inst_dir in children:
        if not inst_dir.is_dir():
            continue
        if not inst_dir.name.startswith("client-"):
            continue
        files = sorted(inst_dir.glob("events-*.jsonl"))
        active = inst_dir / "events.jsonl"
        if active.is_file():
            files.append(active)
        for path in files:
            try:
                op._read_file_records(path, inst_dir.name)
            except OSError:
                continue


def ensure_persistent_operator(run_dir: Path, steps: list[dict]):
    global _PERSISTENT_OPERATOR, _ALL_OPERATOR_SPECS
    if _PERSISTENT_OPERATOR is not None:
        return _PERSISTENT_OPERATOR
    for entry in (str(ROOT), str(ROOT / "devscripts")):
        if entry not in sys.path:
            sys.path.insert(0, entry)
    from devscripts.dev_loop.operator import Operator, utc_now
    import os as _os

    class FocusedOperator(Operator):
        """In-process operator limited to client evidence and running saves."""

        def _events(self):
            result = []
            for instance in self.clients:
                instance_dir = self.run_dir / instance
                if not instance_dir.is_dir():
                    continue
                files = sorted(instance_dir.glob("events-*.jsonl"))
                active = instance_dir / "events.jsonl"
                if active.is_file():
                    files.append(active)
                sequence = 0
                for path in files:
                    for record in self._read_file_records(path, instance):
                        sequence += 1
                        record["line"] = sequence
                        result.append(record)
            return result

        def _save(self, status, current=None):
            if status != "running":
                return super()._save(status, current)
            report = {
                "schema_version": 1, "kind": "agent_operator_report",
                "updated_utc": utc_now(), "run_id": self.run_id, "owner": self.owner,
                "status": status, "current": current or {}, "steps": self.records,
                "packet_summary": {}, "packet": {},
            }
            target = self.evidence_dir / "operator.json"
            tmp = target.with_suffix(".tmp")
            tmp.write_text(json.dumps(report, indent=2), encoding="utf-8")
            _os.replace(tmp, target)
            return report

    op = FocusedOperator(run_dir, owner="creator-authoring", command_timeout=45)
    report_path = run_dir / "evidence" / "operator.json"
    if report_path.is_file():
        existing = json.loads(report_path.read_text(encoding="utf-8"))
        by_id = {str(step.get("id")): step for step in steps}
        for record in existing.get("steps") or []:
            if record.get("verdict") != "evidenced" or record.get("id") not in by_id:
                continue
            attempts = record.get("attempts") or []
            corr = str((attempts[-1].get("packet_step") or {}).get("correlation_id") or "") if attempts else ""
            step = by_id[record["id"]]
            expect = step.get("expect") or {}
            spec = {
                "id": record["id"],
                "command": step.get("command") or record.get("command") or "",
                "correlation_id": corr,
                "expect": {key: expect[key] for key in ("consumed", "state_changed", "persisted")
                           if key in expect},
                "visible": bool(step.get("visible")),
            }
            if step.get("screenshot_name") and record.get("image"):
                spec["screenshot"] = record.get("image")
                if record.get("images"):
                    spec["images"] = record["images"]
            _ALL_OPERATOR_SPECS.append(spec)
            op.records.append(record)
    op.specs = []
    _PERSISTENT_OPERATOR = op
    return op


def run_single_step(run_dir: Path, step: dict) -> dict:
    global _PERSISTENT_OPERATOR
    from devscripts.dev_loop.operator import render_report
    op = _PERSISTENT_OPERATOR
    assert op is not None
    op.specs = []
    record = op.run_step(step, len(op.records) + 1)
    if record.get("verdict") != "evidenced":
        report = {
            "schema_version": 1, "kind": "agent_operator_report",
            "updated_utc": now_utc(), "run_id": op.run_id, "owner": op.owner,
            "status": "failed",
            "current": {"id": record.get("id"), "status": "failed",
                        "first_missing_stage": record.get("first_missing_stage"),
                        "failure_reason": record.get("failure_reason")},
            "steps": op.records, "packet_summary": {}, "packet": {},
        }
        evidence = run_dir / "evidence"
        evidence.mkdir(parents=True, exist_ok=True)
        (evidence / "operator.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
        (evidence / "operator.md").write_text(render_report(report), encoding="utf-8")
        raise RuntimeError(f"operator step {step.get('id')} failed: "
                           f"{record.get('first_missing_stage')} / {record.get('failure_reason')}")
    if op.specs:
        _ALL_OPERATOR_SPECS.append(op.specs[-1])
    return record


def finalize_operator(run_dir: Path) -> dict:
    from devscripts.dev_loop.operator import render_report
    from devscripts.dev_loop.evidence_packet import build_packet
    op = _PERSISTENT_OPERATOR
    refresh_operator_cache(op)
    events = op._events()
    packet = build_packet(run_dir, _ALL_OPERATOR_SPECS, events=events)
    by_id = {str(step.get("id")): step for step in packet.get("steps") or []}
    for record in op.records:
        for attempt in record.get("attempts") or []:
            ps = attempt.get("packet_step")
            if ps and str(ps.get("id")) in by_id:
                attempt["packet_step"] = by_id[str(ps["id"])]
    report = {
        "schema_version": 1, "kind": "agent_operator_report",
        "updated_utc": now_utc(), "run_id": op.run_id, "owner": op.owner,
        "status": "complete", "current": {"id": "", "status": "complete"},
        "steps": op.records,
        "packet_summary": packet.get("summary", {}),
        "packet": packet,
    }
    evidence = run_dir / "evidence"
    (evidence / "operator.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    (evidence / "operator.md").write_text(render_report(report), encoding="utf-8")
    return report


def menu_steps() -> list[dict]:
    return [
        {"id": "tdm_menu_observe", "command": "agent.gui_scan", "visible": True,
         "screenshot_name": "tdm_main_menu", "timeout_seconds": 15},
        {"id": "tdm_menu_play", "command": "agent.mouse_click 350 406 left", "visible": True,
         "screenshot_name": "tdm_after_play_click", "record_frames": 3,
         "record_interval_seconds": 0.3, "timeout_seconds": 15},
        {"id": "tdm_play_menu_observe", "command": "agent.gui_scan", "visible": True,
         "screenshot_name": "tdm_play_menu", "timeout_seconds": 15},
        {"id": "tdm_community_click", "command": "agent.mouse_click 517 490 left", "visible": True,
         "screenshot_name": "tdm_community_menu", "record_frames": 4,
         "record_interval_seconds": 0.3, "timeout_seconds": 15},
        {"id": "tdm_preset_category_open", "command": "agent.mouse_click 811 270 left",
         "visible": True, "screenshot_name": "tdm_category_open", "record_frames": 2,
         "record_interval_seconds": 0.3, "timeout_seconds": 15},
        {"id": "tdm_preset_category_competitive", "command": "agent.mouse_click 811 348 left",
         "visible": True, "screenshot_name": "tdm_category_competitive_plus",
         "record_frames": 2, "record_interval_seconds": 0.3, "timeout_seconds": 15},
        {"id": "tdm_preset_dropdown_open", "command": "agent.mouse_click 811 316 left",
         "visible": True, "screenshot_name": "tdm_preset_open", "record_frames": 2,
         "record_interval_seconds": 0.3, "timeout_seconds": 15},
        {"id": "tdm_preset_select_tdm", "command": "agent.mouse_click 811 445 left",
         "visible": True, "screenshot_name": "tdm_preset_selected", "record_frames": 2,
         "record_interval_seconds": 0.3, "timeout_seconds": 15},
        {"id": "tdm_preset_launch", "command": "agent.mouse_click 752 412 left",
         "expect": {"state_changed": ["community.preset.launch_requested"]},
         "visible": True, "screenshot_name": "tdm_preset_launched", "timeout_seconds": 20},
    ]


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--game-generation", type=int, default=0)
    parser.add_argument("--out", type=Path,
                        default=Path(r"C:\Users\guita\AppData\Local\Temp\opencode\tdm-final-report.json"))
    parser.add_argument("--stop-on-finish", action="store_true")
    args = parser.parse_args()
    generation = args.game_generation
    if generation <= 0:
        generation = int(json.loads((ROOT / "build" / "game" / "current.json")
                                    .read_text(encoding="utf-8")).get("generation") or 0)
    baseline_client = (ROOT / "scripts" / "modes" / "tdm" / "client.luau").read_text(encoding="utf-8")
    baseline_main = (ROOT / "scripts" / "modes" / "tdm" / "init.luau").read_text(encoding="utf-8")
    edited_client = baseline_client.replace(
        'local HUD_TITLE = "TEAM DEATHMATCH"',
        f'local HUD_TITLE = "{HUD_TITLE_EDITED}"', 1)
    if edited_client == baseline_client:
        raise RuntimeError("client HUD_TITLE marker not found for live edit")
    baseline_hash = hashlib.sha256(
        (ROOT / "scripts" / "modes" / "tdm" / "client.luau").read_bytes()).hexdigest()
    edited_hash = hashlib.sha256(edited_client.replace(";", ",").encode("utf-8")).hexdigest()
    baseline_main_hash = hashlib.sha256(
        (ROOT / "scripts" / "modes" / "tdm" / "init.luau").read_bytes()).hexdigest()
    report = {
        "kind": "tdm-final-integrated-acceptance",
        "rule": "R-TDM-LUAU-HUD-01",
        "started_utc": now_utc(),
        "game_generation": generation,
        "baseline_client_hash": baseline_hash,
        "edited_client_hash": edited_hash,
        "baseline_server_hash": baseline_main_hash,
        "authored_project": AUTHORED_ID,
        "authored_project_map": PROJECT_MAP,
        "default_timings_required": {
            "time_limit_seconds": 180, "results_seconds": 5,
            "map_vote_seconds": 8, "goal_value": 30,
        },
        "steps": [], "operator": {}, "clips": {}, "screenshots": {},
    }
    run_id = ""
    observer = None
    world_root = ROOT / ".dev" / "tdm-final-acceptance-worldprojects"
    fixture_src = ROOT / ".dev" / "tdm-acceptance-worldprojects-v2" / AUTHORED_ID
    if not fixture_src.is_dir():
        local = Path(os.path.expandvars(r"%LOCALAPPDATA%\Mimita\WorldProjects")) / AUTHORED_ID
        if local.is_dir():
            fixture_src = local
    try:
        if not fixture_src.is_dir():
            raise RuntimeError(f"authored project fixture missing: {fixture_src}")
        shutil.rmtree(world_root, ignore_errors=True)
        world_root.mkdir(parents=True, exist_ok=True)
        shutil.copytree(fixture_src, world_root / AUTHORED_ID)
        os.environ["MIMITA_WORLD_PROJECTS"] = str(world_root)
        report["world_projects_root"] = str(world_root)
        report["authored_project_fixture"] = str(fixture_src)

        start_attempts = []
        for attempt in range(1, 4):
            try:
                observer = base.start_run(generation, "tdm-validation", "30", "atdm")
                start_attempts.append({"attempt": attempt, "ok": True})
                break
            except Exception as start_error:
                start_attempts.append({"attempt": attempt, "ok": False,
                                       "error": f"{type(start_error).__name__}: {start_error}"})
                time.sleep(5.0)
        report["start_attempts"] = start_attempts
        if observer is None:
            raise RuntimeError(f"could not start isolated run: {start_attempts[-1].get('error')}")
        run_id = observer.run_id
        run_dir = observer.run_dir
        report["run_id"] = run_id
        report["run_dir"] = str(run_dir)
        report["launch_profile"] = "tdm-validation"
        report["launch_mode"] = "30"
        build_identity = json.loads(
            (run_dir / "run.json").read_text(encoding="utf-8")).get("build_identity") or {}
        report["build_identity"] = build_identity
        private_ready = run_dir / "game-ready.json"
        if not private_ready.is_file():
            raise RuntimeError(f"run private game-ready.json missing: {private_ready}")
        ready_payload = json.loads(private_ready.read_text(encoding="utf-8"))
        if int(ready_payload.get("generation") or 0) != generation:
            raise RuntimeError(
                f"private game-ready.json generation {ready_payload.get('generation')} "
                f"does not match pinned generation {generation}")
        # issue-1540e405a223 workaround: start_second_client merges os.environ
        # but does not set MIMITA_GAME_DLL/MIMITA_GAME_READY itself, so pass
        # the pinned run's DLL and private ready manifest through. This keeps
        # client-02 on the pinned generation even if a newer one publishes
        # mid-run.
        os.environ["MIMITA_GAME_DLL"] = str(build_identity.get("game_dll") or "")
        os.environ["MIMITA_GAME_READY"] = str(private_ready)
        report["client02_generation_pinning"] = {
            "MIMITA_GAME_DLL": os.environ["MIMITA_GAME_DLL"],
            "MIMITA_GAME_READY": os.environ["MIMITA_GAME_READY"],
            "private_ready_generation": ready_payload.get("generation"),
            "private_ready_dll": ready_payload.get("dll"),
        }

        def wait_cmd(client: str, command: str, timeout: float = 30.0, label: str = "") -> dict:
            mark = observer.event_count()
            sent = base.send(run_id, command, client=client, timeout=timeout)
            if sent.get("rc") != 0:
                raise RuntimeError(f"queue {label or command[:40]} failed: {sent}")
            req = sent.get("request_id")
            done = observer.wait_event(
                lambda e: e["instance"] == client and e["event"] == "terminal.command.completed"
                and base.script_fields(e).get("request_id") == req
                and base.script_fields(e).get("success") is True,
                timeout=timeout, start=mark)
            if not done:
                raise RuntimeError(f"client command {label or command[:40]} did not complete on {client}")
            return {"label": label, "client": client, "request_id": req, "completed": done}

        base.send(run_id, "resolution 2")
        time.sleep(1.3)

        # Start client-02 early while the bootstrap server is idle, then wait
        # until both clients answer a command before touching the menu.
        c2 = None
        attempts = []
        for attempt in range(1, 4):
            try:
                c2 = base.start_client02(run_id)
                attempts.append({"attempt": attempt, "ok": True, "result": c2})
                break
            except Exception as error:
                attempts.append({"attempt": attempt, "ok": False,
                                 "error": f"{type(error).__name__}: {error}"})
                time.sleep(3.0)
        report["client02_start_attempts"] = attempts
        if not c2:
            raise RuntimeError("could not start client-02")
        report["client02_start"] = c2
        base.send(run_id, "perf_report 0", client="client-01")
        base.send(run_id, "perf_report 0", client="client-02")
        for client in ("client-01", "client-02"):
            report["steps"].append(wait_cmd(client, "agent.gui_scan", timeout=150,
                                            label=f"startup_responsive_{client}"))

        report["steps"].append(wait_cmd("client-01", "mainmenu", timeout=20, label="mainmenu"))
        time.sleep(3.0)

        steps = menu_steps()
        mark_menu = observer.event_count()
        plan_path = write_plan(WORK / "plan_menu.json", "tdm_final_menu_v1", steps)
        completed = subprocess.run(
            [sys.executable, str(ROOT / "devscripts" / "agent-operator.py"),
             "--run-id", run_id, "--plan", str(plan_path),
             "--owner", "creator-authoring", "--resume", "--command-timeout", "45"],
            cwd=str(ROOT), capture_output=True, text=True, timeout=900,
            encoding="utf-8", errors="replace")
        menu_report = json.loads((run_dir / "evidence" / "operator.json").read_text(encoding="utf-8"))
        if completed.returncode != 0 or menu_report.get("status") != "complete":
            raise RuntimeError(f"menu operator failed rc={completed.returncode} "
                               f"status={menu_report.get('status')} current={menu_report.get('current')}")
        report["operator"]["menu"] = menu_report

        ensure_persistent_operator(run_dir, steps)
        observer.cache_refresher = lambda: refresh_operator_cache(_PERSISTENT_OPERATOR)
        launch = observer.wait_event(
            lambda e: e["instance"] == "client-01" and e["event"] == "community.preset.launch_requested",
            timeout=30, start=mark_menu)
        launch_fields = base.script_fields(launch or {})
        report["preset_launch_requested"] = launch
        if launch_fields.get("preset_id") != "tdm_1":
            raise RuntimeError(f"wrong preset selected: {launch_fields}")
        gui_launch = observer.wait_event(
            lambda e: e["instance"] == "client-01" and e["event"] == "network.gui-server.launch",
            timeout=30, start=mark_menu)
        report["gui_server_launch"] = gui_launch
        port = int(base.script_fields(gui_launch or {}).get("selected_port") or 1357)
        report["gui_server_port"] = port
        server_project = observer.wait_event(
            lambda e: str(e.get("instance", "")).startswith("server-gui-")
            and e["event"] == "luau.tdm.project_loaded",
            timeout=15, start=mark_menu)
        report["server_project_loaded"] = server_project
        if not server_project or base.script_fields(server_project).get("script_hash") != baseline_main_hash:
            raise RuntimeError("GUI TDM server did not load the default bundled tdm-main")

        join1 = observer.wait_event(
            lambda e: e["instance"] == "client-01" and e["event"] in
            ("network.client.join.playable", "network.mode.active"),
            timeout=90, start=mark_menu)
        load1 = observer.wait_event(
            lambda e: e["instance"] == "client-01" and (
                (e["event"] in ("luau.script.loaded", "luau.script.reloaded")
                 and base.script_fields(e).get("script_id") == "tdm-client")
                or e["event"] == "luau.remote_project.received"),
            timeout=90, start=mark_menu)
        state1 = observer.wait_event(
            lambda e: e["instance"] == "client-01" and base.named_event(e, "tdm.hud.state")
            and base.script_fields(e).get("script_id") == "tdm-client"
            and base.script_fields(e).get("fields", {}).get("map") == "dust2cyberiav4",
            timeout=90, start=mark_menu)
        report["client01_tdm"] = {"join": join1, "script_loaded": load1, "hud_state": state1}
        if not (join1 and load1 and state1):
            raise RuntimeError("client-01 did not join/load the GUI TDM server")

        mark2 = observer.event_count()
        join2_step = {
            "id": "tdm_client02_join", "command": f"agent.join 127.0.0.1:{port}",
            "client": "client-02",
            "visible": True, "visible_clients": ["client-02"], "screenshot_name": "tdm_client02_joined",
            "timeout_seconds": 90,
        }
        steps.append(join2_step)
        report["operator"]["client02_join"] = run_single_step(run_dir, join2_step)
        join2 = observer.wait_event(
            lambda e: e["instance"] == "client-02" and e["event"] == "network.client.join.playable",
            timeout=60, start=mark2)
        load2 = observer.wait_event(
            lambda e: e["instance"] == "client-02" and (
                (e["event"] in ("luau.script.loaded", "luau.script.reloaded")
                 and base.script_fields(e).get("script_id") == "tdm-client")
                or e["event"] == "luau.remote_project.received"),
            timeout=90, start=mark2)
        state2 = observer.wait_event(
            lambda e: e["instance"] == "client-02" and base.named_event(e, "tdm.hud.state")
            and base.script_fields(e).get("script_id") == "tdm-client"
            and base.script_fields(e).get("fields", {}).get("map") == "dust2cyberiav4",
            timeout=90, start=mark2)
        report["client02_tdm"] = {"join": join2, "script_loaded": load2, "hud_state": state2}
        if not (join2 and load2 and state2):
            raise RuntimeError("client-02 did not join/load the GUI TDM server")

        active1 = observer.wait_event(
            lambda e: e["instance"] == "client-01" and base.named_event(e, "tdm.hud.state")
            and base.script_fields(e).get("fields", {}).get("map") == "dust2cyberiav4"
            and base.script_fields(e).get("fields", {}).get("phase") == "active",
            timeout=60, start=mark2)
        active2 = observer.wait_event(
            lambda e: e["instance"] == "client-02" and base.named_event(e, "tdm.hud.state")
            and base.script_fields(e).get("fields", {}).get("map") == "dust2cyberiav4"
            and base.script_fields(e).get("fields", {}).get("phase") == "active",
            timeout=60, start=mark2)
        report["active_state"] = {"client01": active1, "client02": active2}
        if not (active1 and active2):
            raise RuntimeError("both clients did not reach active phase on dust2cyberiav4")
        fields1 = base.script_fields(active1).get("fields", {})
        if int(fields1.get("time_limit_seconds") or 0) != 180 or int(fields1.get("goal") or 0) != 30:
            raise RuntimeError(f"default timing check failed: {fields1}")

        def run_ordered(step: dict, phase: str) -> dict:
            steps.append(step)
            rec = run_single_step(run_dir, step)
            report["operator"].setdefault(phase, []).append(rec)
            return rec

        # Active HUD / scoreboard captures.
        run_ordered({
            "id": "tdm_hud_active_both", "command": "agent.gui_scan",
            "visible": True, "visible_clients": ["client-01", "client-02"],
            "screenshot_name": "tdm_hud_active", "record_frames": 4,
            "record_interval_seconds": 0.25, "record_clients": ["client-01", "client-02"],
            "timeout_seconds": 15,
        }, "active")
        run_ordered({
            "id": "tdm_scoreboard_open_a", "command": "agent.input key TAB down",
            "client": "client-01", "visible": True, "visible_clients": ["client-01", "client-02"],
            "screenshot_name": "tdm_scoreboard_open_a", "record_frames": 3,
            "record_interval_seconds": 0.25, "record_clients": ["client-01", "client-02"],
            "timeout_seconds": 15,
        }, "active")
        run_ordered({
            "id": "tdm_scoreboard_scan_a", "command": "agent.gui_scan",
            "client": "client-01", "visible": True, "visible_clients": ["client-01", "client-02"],
            "screenshot_name": "tdm_scoreboard_scan_a", "timeout_seconds": 15,
        }, "active")
        run_ordered({
            "id": "tdm_scoreboard_close_a", "command": "agent.input key TAB up",
            "client": "client-01", "visible": True, "visible_clients": ["client-01", "client-02"],
            "screenshot_name": "tdm_scoreboard_closed_a", "record_frames": 1,
            "record_interval_seconds": 0.25, "timeout_seconds": 15,
        }, "active")
        run_ordered({
            "id": "tdm_scoreboard_open_b", "command": "agent.input key TAB down",
            "client": "client-02", "visible": True, "visible_clients": ["client-02"],
            "screenshot_name": "tdm_scoreboard_open_b", "record_frames": 2,
            "record_interval_seconds": 0.25, "timeout_seconds": 15,
        }, "active")
        run_ordered({
            "id": "tdm_scoreboard_close_b", "command": "agent.input key TAB up",
            "client": "client-02", "visible": True, "visible_clients": ["client-02"],
            "screenshot_name": "tdm_scoreboard_closed_b", "record_frames": 1,
            "record_interval_seconds": 0.25, "timeout_seconds": 15,
        }, "active")

        # issue-3eb6fc359e3d: hold the readable destination open while saving.
        # The save must be rejected and the old working script bytes/manifest
        # must stay intact; after release the regular live edit must succeed.
        readable_dir = world_root / "tdm-luau" / "working" / "scripts"
        readable_path = readable_dir / "tdm-client.luau"
        script_manifest = world_root / "tdm-luau" / "working" / "scripts.json"
        if not readable_path.is_file() or not script_manifest.is_file():
            raise RuntimeError("seeded tdm-luau working script/manifest missing")
        readable_before_hash = hashlib.sha256(readable_path.read_bytes()).hexdigest()
        manifest_before_bytes = script_manifest.read_bytes()
        lock_source = baseline_client.replace(
            'local HUD_TITLE = "TEAM DEATHMATCH"',
            'local HUD_TITLE = "TEAM DEATHMATCH LOCKED SAVE"', 1)
        lock_hash = hashlib.sha256(lock_source.encode("utf-8")).hexdigest()
        lock_cmd = ("worldproject script-save tdm-luau tdm-client scripts/tdm-client.luau " +
                    base.encode_source(lock_source))
        mark_lock = observer.event_count()
        lock_handle = open(readable_path, "r+b")
        try:
            lock_sent = base.send(run_id, lock_cmd, client="client-01", timeout=25)
            if lock_sent.get("rc") != 0:
                raise RuntimeError(f"queue forced-lock save failed: {lock_sent}")
            lock_req = str(lock_sent.get("request_id") or "")
            lock_rejected = observer.wait_event(
                lambda e: e["instance"] == "client-01" and
                e["event"] == "code_editor.script.save_rejected" and
                base.script_fields(e).get("script_id") == "tdm-client" and
                base.script_fields(e).get("source_hash") == lock_hash,
                timeout=20, start=mark_lock)
            lock_done = observer.wait_event(
                lambda e: e["instance"] == "client-01" and
                e["event"] == "terminal.command.completed" and
                base.script_fields(e).get("request_id") == lock_req and
                base.script_fields(e).get("success") is True,
                timeout=20, start=mark_lock)
            readable_after_hash = hashlib.sha256(readable_path.read_bytes()).hexdigest()
            manifest_after_bytes = script_manifest.read_bytes()
            temp_leftovers = sorted(
                p.name for p in readable_dir.iterdir()
                if p.is_file() and (".tmp." in p.name or p.name.startswith(".write-")))
        finally:
            lock_handle.close()
        report["forced_replace_failure"] = {
            "request_id": lock_req, "rejected": lock_rejected, "completed": lock_done,
            "readable_hash_before": readable_before_hash,
            "readable_hash_after": readable_after_hash,
            "manifest_unchanged": manifest_before_bytes == manifest_after_bytes,
            "temp_leftovers": temp_leftovers, "locked_source_hash": lock_hash,
        }
        if not (lock_rejected and lock_done and
                readable_before_hash == baseline_hash and
                readable_after_hash == baseline_hash and
                manifest_before_bytes == manifest_after_bytes and
                not temp_leftovers):
            raise RuntimeError(f"forced replace failure did not preserve prior script: "
                               f"{report['forced_replace_failure']}")

        # Live Luau edits through the autonomous operator (long command proves
        # issue-eb1310e3795e bounded terminal evidence + correlation).
        mark_edit = observer.event_count()
        edit_cmd = ("worldproject script-save tdm-luau tdm-client scripts/tdm-client.luau " +
                    base.encode_source(edited_client))
        edit_step = {
            "id": "tdm_live_edit_valid", "command": edit_cmd, "client": "client-01",
            "expect": {"consumed": ["luau\\.script\\.reloaded"]},
            "visible": False, "timeout_seconds": 25,
        }
        report["long_edit_command_bytes"] = len(edit_cmd)
        live_rec = run_single_step(run_dir, edit_step)
        report["operator"]["live_edit_step"] = live_rec
        edit_req_id = str(((live_rec.get("attempts") or [{}])[-1]
                           .get("command_result") or {}).get("result", {}).get("request_id") or "")
        report["live_edit_request_id"] = edit_req_id
        steps.append(edit_step)
        reload1 = observer.wait_event(
            lambda e: e["instance"] == "client-01" and e["event"] in
            ("luau.script.reloaded", "luau.script.loaded")
            and base.script_fields(e).get("script_id") == "tdm-client"
            and base.script_fields(e).get("source_hash") == edited_hash,
            timeout=25, start=mark_edit)
        reload2 = observer.wait_event(
            lambda e: e["instance"] == "client-02" and e["event"] in
            ("luau.script.reloaded", "luau.script.loaded")
            and base.script_fields(e).get("script_id") == "tdm-client"
            and base.script_fields(e).get("source_hash") == edited_hash,
            timeout=25, start=mark_edit)
        title1 = observer.wait_event(
            lambda e: e["instance"] == "client-01" and base.named_event(e, "tdm.hud.state")
            and base.script_fields(e).get("fields", {}).get("title") == HUD_TITLE_EDITED,
            timeout=20, start=mark_edit)
        title2 = observer.wait_event(
            lambda e: e["instance"] == "client-02" and base.named_event(e, "tdm.hud.state")
            and base.script_fields(e).get("fields", {}).get("title") == HUD_TITLE_EDITED,
            timeout=20, start=mark_edit)
        report["live_edit"] = {"client01_reload": reload1, "client02_reload": reload2,
                               "client01_state": title1, "client02_state": title2}
        if not (reload1 and reload2 and title1 and title2):
            raise RuntimeError("valid live edit did not reach both clients")
        run_ordered({
            "id": "tdm_live_edit_capture", "command": "agent.gui_scan",
            "visible": True, "visible_clients": ["client-01", "client-02"],
            "screenshot_name": "tdm_live_edit", "record_frames": 4,
            "record_interval_seconds": 0.25, "record_clients": ["client-01", "client-02"],
            "timeout_seconds": 15,
        }, "live_edit")

        mark_invalid = observer.event_count()
        invalid_cmd = ("worldproject script-save tdm-luau tdm-client scripts/tdm-client.luau " +
                       base.encode_source(edited_client + "\nthis is not valid luau !!!\n"))
        invalid_step = {
            "id": "tdm_live_edit_invalid", "command": invalid_cmd, "client": "client-01",
            "expect": {"consumed": ["luau\\.script\\.failed"]},
            "visible": False, "timeout_seconds": 25,
        }
        report["operator"]["invalid_edit_step"] = run_single_step(run_dir, invalid_step)
        steps.append(invalid_step)
        fail1 = observer.wait_event(
            lambda e: e["instance"] == "client-01" and e["event"] == "luau.script.failed"
            and base.script_fields(e).get("script_id") == "tdm-client",
            timeout=25, start=mark_invalid)
        fail2 = observer.wait_event(
            lambda e: e["instance"] == "client-02" and e["event"] == "luau.script.failed"
            and base.script_fields(e).get("script_id") == "tdm-client",
            timeout=25, start=mark_invalid)
        report["invalid_edit"] = {"client01_fail": fail1, "client02_fail": fail2,
                                  "retained_hash": base.script_fields(fail1 or {}).get("active_hash")}
        if not (fail1 and fail2) or report["invalid_edit"]["retained_hash"] != edited_hash:
            raise RuntimeError("invalid live edit was not rejected with retained edited hash")
        run_ordered({
            "id": "tdm_invalid_retained_capture", "command": "agent.gui_scan",
            "visible": True, "visible_clients": ["client-01", "client-02"],
            "screenshot_name": "tdm_invalid_retained", "record_frames": 3,
            "record_interval_seconds": 0.25, "record_clients": ["client-01", "client-02"],
            "timeout_seconds": 15,
        }, "invalid_edit")

        # Restore the valid edited script after the invalid-retention probe so
        # the working project used for results/vote/reconnect is valid again.
        mark_restore_edit = observer.event_count()
        restore_edit_cmd = ("worldproject script-save tdm-luau tdm-client scripts/tdm-client.luau " +
                            base.encode_source(edited_client))
        restore_edit_step = {
            "id": "tdm_restore_edited_after_invalid",
            "command": restore_edit_cmd, "client": "client-01",
            "expect": {"consumed": ["code_editor\\.script\\.document\\.persisted"]},
            "visible": False, "timeout_seconds": 25,
        }
        report["operator"]["restore_edited_step"] = run_single_step(run_dir, restore_edit_step)
        steps.append(restore_edit_step)
        deadline = time.time() + 10
        restored_working = False
        while time.time() < deadline:
            try:
                manifest = json.loads(script_manifest.read_text(encoding="utf-8"))
                entry = next((s for s in manifest.get("scripts", [])
                              if s.get("script_id") == "tdm-client"), None)
                readable_ok = (readable_path.is_file() and
                               hashlib.sha256(readable_path.read_bytes()).hexdigest() == edited_hash)
                if entry and entry.get("source_sha256") == edited_hash and readable_ok:
                    restored_working = True
                    break
            except (OSError, ValueError):
                pass
            time.sleep(0.2)
        report["restore_edited_after_invalid"] = {
            "working_has_edited_hash": restored_working,
            "readable_hash": (hashlib.sha256(readable_path.read_bytes()).hexdigest()
                              if readable_path.is_file() else ""),
        }
        if not restored_working:
            raise RuntimeError("valid edited working script was not restored after invalid probe")

        # The test client launches with --unlock-cursor; only press L if the
        # observed gameplay cursor is actually still locked. Pressing L on an
        # already-unlocked cursor would re-lock it and block the vote click.
        cursor_events = [
            e for e in observer.all_events()
            if e["instance"] == "client-01" and e["event"] in
            ("cursor.mouse_lock_set", "cursor.launch_policy")
        ]
        last_locked = None
        for cursor_event in cursor_events:
            cursor_fields = base.script_fields(cursor_event)
            if isinstance(cursor_fields.get("locked"), bool):
                last_locked = cursor_fields["locked"]
            elif isinstance(cursor_fields.get("mouse_lock_locked"), bool):
                last_locked = cursor_fields["mouse_lock_locked"]
        if last_locked is False:
            report["cursor_unlock"] = {
                "status": "already_unlocked",
                "source": cursor_events[-1] if cursor_events else None,
                "observed_events": len(cursor_events),
            }
        else:
            mark_cursor = observer.event_count()
            run_ordered({
                "id": "tdm_vote_unlock_cursor", "command": "agent.input key l tap",
                "client": "client-01", "visible": True, "visible_clients": ["client-01"],
                "screenshot_name": "tdm_vote_unlocked", "record_frames": 2,
                "record_interval_seconds": 0.2, "timeout_seconds": 15,
            }, "pre_vote")
            cursor_event = observer.wait_event(
                lambda e: e["instance"] == "client-01" and
                e["event"] == "cursor.l_pressed" and
                base.script_fields(e).get("accepted") is True,
                timeout=10, start=mark_cursor)
            report["cursor_unlock"] = {"status": "pressed_l", "event": cursor_event,
                                       "observed_events": len(cursor_events)}
            if not cursor_event:
                raise RuntimeError("L cursor unlock was not accepted before vote window")

        # Default results phase on both clients (5 second window).
        mark_results = observer.event_count()
        mark_vote = mark_results
        result1 = observer.wait_event(
            lambda e: e["instance"] == "client-01" and base.named_event(e, "tdm.results.shown"),
            timeout=260, start=mark_results)
        result2 = observer.wait_event(
            lambda e: e["instance"] == "client-02" and base.named_event(e, "tdm.results.shown"),
            timeout=20, start=mark_results)
        report["results"] = {"client01": result1, "client02": result2}
        if not (result1 and result2):
            raise RuntimeError("results phase did not reach both clients")
        r1 = base.script_fields(result1).get("fields", {})
        if int(r1.get("remaining_seconds") or 0) != 5:
            raise RuntimeError(f"default results timing check failed: {r1}")
        run_ordered({
            "id": "tdm_results_both", "command": "agent.gui_scan",
            "visible": True, "visible_clients": ["client-01", "client-02"],
            "screenshot_name": "tdm_results", "record_frames": 2,
            "record_interval_seconds": 0.2, "record_clients": ["client-01", "client-02"],
            "timeout_seconds": 15,
        }, "results")

        # Wait for the intermission map vote window, then select the authored
        # project map via a real operator pointer click inside the 8s default window.
        vote_open = observer.wait_event(
            lambda e: str(e.get("instance", "")).startswith("server-gui-")
            and e["event"] == "luau.game.map_vote_opened",
            timeout=70, start=mark_results)
        vote_fields = base.script_fields(vote_open or {})
        candidates = list(vote_fields.get("candidates") or [])
        report["map_vote_open"] = vote_open
        if PROJECT_MAP not in candidates:
            raise RuntimeError(f"authored project map missing from vote candidates: {candidates}")
        if float(vote_fields.get("duration_seconds") or 0) != 8.0:
            raise RuntimeError(f"default map vote duration check failed: {vote_fields}")
        vote_index = candidates.index(PROJECT_MAP) + 1
        vote_widget = f"tdm_vote_{vote_index}"
        vote_render = observer.wait_event(
            lambda e: e["instance"] == "client-01" and e["event"] == "gui.rendered"
            and base.script_fields(e).get("widget_id") == "tdm_vote_window",
            timeout=15, start=mark_vote)
        report["map_vote_window_render"] = vote_render
        if not vote_render:
            raise RuntimeError("map vote window did not render on client-01")
        vote_step = {
            "id": "tdm_vote_authored_project", "command": f"agent.gui_button tdm-client:tdm-hud:{vote_widget} click",
            "client": "client-01",
            "visible": True, "visible_clients": ["client-01", "client-02"],
            "screenshot_name": "tdm_vote_project_clicked", "record_frames": 3,
            "record_interval_seconds": 0.2, "record_clients": ["client-01", "client-02"],
            "timeout_seconds": 15,
        }
        report["operator"]["vote"] = run_single_step(run_dir, vote_step)
        steps.append(vote_step)
        vote_req = observer.wait_event(
            lambda e: e["instance"] == "client-01" and base.named_event(e, "tdm.vote.requested")
            and base.script_fields(e).get("fields", {}).get("map") == PROJECT_MAP,
            timeout=10, start=mark_vote)
        vote_cast = observer.wait_event(
            lambda e: str(e.get("instance", "")).startswith("server-gui-")
            and e["event"] in ("luau.game.map_vote_cast", "luau.game.vote_map_sent")
            and base.script_fields(e).get("map") == PROJECT_MAP,
            timeout=10, start=mark_vote)
        report["vote_request"] = vote_req
        report["vote_cast"] = vote_cast
        if not (vote_req and vote_cast):
            raise RuntimeError("authored project map vote was not accepted by server")
        vote_result = observer.wait_event(
            lambda e: str(e.get("instance", "")).startswith("server-gui-")
            and e["event"] == "luau.game.map_vote_result"
            and base.script_fields(e).get("selected_map") == PROJECT_MAP,
            timeout=20, start=mark_vote)
        map_req = observer.wait_event(
            lambda e: str(e.get("instance", "")).startswith("server-gui-")
            and e["event"] == "luau.game.request_map"
            and base.script_fields(e).get("map") == PROJECT_MAP
            and base.script_fields(e).get("accepted") is True,
            timeout=20, start=mark_vote)
        swap = observer.wait_event(
            lambda e: str(e.get("instance", "")).startswith("server-gui-")
            and e["event"] == "map.swap.applied"
            and base.script_fields(e).get("map") == PROJECT_MAP,
            timeout=60, start=mark_vote)
        report["map_switch"] = {"result": vote_result, "request_map": map_req, "swap": swap}
        if not (vote_result and map_req and swap):
            raise RuntimeError("authored project map vote did not resolve into map.swap.applied")
        proj_active1 = observer.wait_event(
            lambda e: e["instance"] == "client-01" and e["event"] == "network.mode.active"
            and base.script_fields(e).get("map") == PROJECT_MAP,
            timeout=60, start=mark_vote)
        proj_active2 = observer.wait_event(
            lambda e: e["instance"] == "client-02" and e["event"] == "network.mode.active"
            and base.script_fields(e).get("map") == PROJECT_MAP,
            timeout=60, start=mark_vote)
        proj_state1 = observer.wait_event(
            lambda e: e["instance"] == "client-01" and base.named_event(e, "tdm.hud.state")
            and base.script_fields(e).get("fields", {}).get("map") == PROJECT_MAP,
            timeout=60, start=mark_vote)
        proj_state2 = observer.wait_event(
            lambda e: e["instance"] == "client-02" and base.named_event(e, "tdm.hud.state")
            and base.script_fields(e).get("fields", {}).get("map") == PROJECT_MAP,
            timeout=60, start=mark_vote)
        report["project_map_active"] = {"client01_mode": proj_active1, "client02_mode": proj_active2,
                                        "client01_hud": proj_state1, "client02_hud": proj_state2}
        if not (proj_active1 and proj_active2 and proj_state1 and proj_state2):
            raise RuntimeError("both clients did not reach active state on authored project map")

        run_ordered({
            "id": "tdm_project_map_active_both", "command": "agent.gui_scan",
            "visible": True, "visible_clients": ["client-01", "client-02"],
            "screenshot_name": "tdm_project_map_active", "record_frames": 6,
            "record_interval_seconds": 0.25, "record_clients": ["client-01", "client-02"],
            "timeout_seconds": 15,
        }, "project_map")
        run_ordered({
            "id": "tdm_project_scoreboard_open_a", "command": "agent.input key TAB down",
            "client": "client-01", "visible": True, "visible_clients": ["client-01", "client-02"],
            "screenshot_name": "tdm_project_scoreboard_open", "record_frames": 3,
            "record_interval_seconds": 0.25, "record_clients": ["client-01", "client-02"],
            "timeout_seconds": 15,
        }, "project_map")
        run_ordered({
            "id": "tdm_project_scoreboard_close_a", "command": "agent.input key TAB up",
            "client": "client-01", "visible": True, "visible_clients": ["client-01", "client-02"],
            "screenshot_name": "tdm_project_scoreboard_closed", "record_frames": 1,
            "record_interval_seconds": 0.25, "timeout_seconds": 15,
        }, "project_map")

        def reconnect_client02(label: str, phase: str, expected_hash: str, title: str):
            leave_step = {
                "id": f"tdm_{label}_leave", "command": "agent.leave", "client": "client-02",
                "visible": False, "timeout_seconds": 15,
            }
            mark_leave = observer.event_count()
            leave_rec = run_single_step(run_dir, leave_step)
            steps.append(leave_step)
            # Wait briefly for the disconnect event on client-02.
            disc = observer.wait_event(
                lambda e: e["instance"] == "client-02" and e["event"] in
                ("network.client.disconnect.requested", "network.client.disconnect.sent"),
                timeout=15, start=mark_leave)
            time.sleep(1.0)
            join_step = {
                "id": f"tdm_{label}_join", "command": f"agent.join 127.0.0.1:{port}",
                "client": "client-02",
                "visible": True, "visible_clients": ["client-02"],
                "screenshot_name": f"tdm_{label}_joined", "timeout_seconds": 60,
            }
            mark_rejoin = observer.event_count()
            join_rec = run_single_step(run_dir, join_step)
            steps.append(join_step)
            joined = observer.wait_event(
                lambda e: e["instance"] == "client-02" and e["event"] == "network.client.join.playable",
                timeout=60, start=mark_rejoin)
            remote = observer.wait_event(
                lambda e: e["instance"] == "client-02" and e["event"] == "luau.remote_project.received",
                timeout=60, start=mark_rejoin)
            state = observer.wait_event(
                lambda e: e["instance"] == "client-02" and base.named_event(e, "tdm.hud.state")
                and base.script_fields(e).get("source_hash") == expected_hash
                and base.script_fields(e).get("fields", {}).get("map") == PROJECT_MAP
                and base.script_fields(e).get("fields", {}).get("title") == title,
                timeout=60, start=mark_rejoin)
            # An already-active script with the same hash is reused on rejoin,
            # so a new loaded/reloaded event is optional; the HUD state's
            # source_hash/title proves the active script version.
            loaded = observer.wait_event(
                lambda e: e["instance"] == "client-02" and e["event"] in
                ("luau.script.loaded", "luau.script.reloaded")
                and base.script_fields(e).get("script_id") == "tdm-client"
                and base.script_fields(e).get("source_hash") == expected_hash,
                timeout=2.0, start=mark_rejoin)
            if not (disc and joined and remote and state):
                raise RuntimeError(f"client-02 reconnect {label} incomplete: "
                                   f"disc={bool(disc)} join={bool(joined)} remote={bool(remote)} "
                                   f"loaded={bool(loaded)} state={bool(state)}")
            return {"leave": leave_rec, "join": join_rec, "disconnect": disc,
                    "join_event": joined, "remote_project": remote,
                    "loaded": loaded, "state": state,
                    "state_source_hash": base.script_fields(state).get("source_hash"),
                    "state_title": base.script_fields(state).get("fields", {}).get("title"),
                    "state_map": base.script_fields(state).get("fields", {}).get("map")}

        report["reconnect_1"] = reconnect_client02(
            "reconnect1", "reconnect", edited_hash, HUD_TITLE_EDITED)
        run_ordered({
            "id": "tdm_reconnect_capture", "command": "agent.gui_scan",
            "visible": True, "visible_clients": ["client-01", "client-02"],
            "screenshot_name": "tdm_reconnect_active", "record_frames": 4,
            "record_interval_seconds": 0.25, "record_clients": ["client-01", "client-02"],
            "timeout_seconds": 15,
        }, "reconnect")

        # Restore baseline client script through the operator, then prove a
        # second reconnect receives the baseline project snapshot.
        mark_baseline = observer.event_count()
        restore_cmd = ("worldproject script-save tdm-luau tdm-client scripts/tdm-client.luau " +
                       base.encode_source(baseline_client))
        restore_step = {
            "id": "tdm_restore_baseline", "command": restore_cmd, "client": "client-01",
            "expect": {"consumed": ["luau\\.script\\.reloaded"]},
            "visible": False, "timeout_seconds": 25,
        }
        report["operator"]["restore_baseline"] = run_single_step(run_dir, restore_step)
        steps.append(restore_step)
        restore1 = observer.wait_event(
            lambda e: e["instance"] == "client-01" and e["event"] in
            ("luau.script.reloaded", "luau.script.loaded")
            and base.script_fields(e).get("script_id") == "tdm-client"
            and base.script_fields(e).get("source_hash") == baseline_hash,
            timeout=25, start=mark_baseline)
        restore2 = observer.wait_event(
            lambda e: e["instance"] == "client-02" and e["event"] in
            ("luau.script.reloaded", "luau.script.loaded")
            and base.script_fields(e).get("script_id") == "tdm-client"
            and base.script_fields(e).get("source_hash") == baseline_hash,
            timeout=25, start=mark_baseline)
        report["restore_baseline"] = {"client01": restore1, "client02": restore2}
        if not (restore1 and restore2):
            raise RuntimeError("baseline script restore did not reload both clients")
        run_ordered({
            "id": "tdm_baseline_restored_capture", "command": "agent.gui_scan",
            "visible": True, "visible_clients": ["client-01", "client-02"],
            "screenshot_name": "tdm_baseline_restored", "record_frames": 3,
            "record_interval_seconds": 0.25, "record_clients": ["client-01", "client-02"],
            "timeout_seconds": 15,
        }, "restore")
        report["reconnect_2"] = reconnect_client02(
            "reconnect2", "reconnect", baseline_hash, "TEAM DEATHMATCH")
        run_ordered({
            "id": "tdm_reconnect_baseline_capture", "command": "agent.gui_scan",
            "visible": True, "visible_clients": ["client-01", "client-02"],
            "screenshot_name": "tdm_reconnect_baseline_active", "record_frames": 3,
            "record_interval_seconds": 0.25, "record_clients": ["client-01", "client-02"],
            "timeout_seconds": 15,
        }, "reconnect")

        # Post-run audit of snapshot assembly and long-command evidence.
        audit = {}
        for inst in ("client-01", "client-02"):
            rejected = 0
            superseded = 0
            remote_ok = 0
            journals = sorted((run_dir / inst).glob("events-*.jsonl"))
            active = run_dir / inst / "events.jsonl"
            if active.is_file():
                journals.append(active)
            for path in journals:
                with open(path, encoding="utf-8", errors="ignore") as handle:
                    for line in handle:
                        if "luau.snapshot.rejected" in line:
                            rejected += 1
                        elif "luau.snapshot.superseded" in line:
                            superseded += 1
                        elif "luau.remote_project.received" in line:
                            remote_ok += 1
            audit[inst] = {"snapshot_rejected": rejected, "snapshot_superseded": superseded,
                           "remote_project_received": remote_ok}
        report["snapshot_audit"] = audit
        if any(v["snapshot_rejected"] or v["snapshot_superseded"] for v in audit.values()):
            raise RuntimeError(f"snapshot audit failed: {audit}")
        # Confirm bounded terminal evidence for the operator's valid live-save
        # request, matched by its exact correlation id.
        long_received = None
        long_resolved = None
        journals = sorted((run_dir / "client-01").glob("events-*.jsonl"))
        active = run_dir / "client-01" / "events.jsonl"
        if active.is_file():
            journals.append(active)
        for path in journals:
            with open(path, encoding="utf-8", errors="ignore") as handle:
                for line in handle:
                    if "terminal.command." not in line:
                        continue
                    try:
                        rec = json.loads(line)
                    except ValueError:
                        continue
                    fields = rec.get("fields") or {}
                    if (base.script_fields(rec).get("request_id") != edit_req_id or
                            fields.get("command") != "worldproject"):
                        continue
                    argument_values = fields.get("arguments") or []
                    bounded = any(isinstance(a, str) and a.startswith("<omitted ")
                                  for a in argument_values)
                    if rec.get("event") == "terminal.command.received" and bounded:
                        long_received = rec
                    elif rec.get("event") == "terminal.command.resolved" and bounded:
                        long_resolved = rec
        long_received_ok = bool(long_received and long_resolved)
        report["long_command_evidence"] = {"received": long_received,
                                           "resolved": long_resolved}
        report["long_command_bounded_evidence"] = long_received_ok
        if not long_received_ok:
            raise RuntimeError("long script-save terminal evidence was not bounded/present")
        temp_adoption = []
        for server_dir in sorted(run_dir.glob("server-gui-*")):
            for path in list(sorted(server_dir.glob("events-*.jsonl"))) + [
                    server_dir / "events.jsonl"]:
                if not path.is_file():
                    continue
                with open(path, encoding="utf-8", errors="ignore") as handle:
                    for line in handle:
                        if "code_editor.external_file.detected" not in line:
                            continue
                        try:
                            rec = json.loads(line)
                        except ValueError:
                            continue
                        rel = str((rec.get("fields") or {}).get("relative_path") or "")
                        if ".tmp" in rel or "/." in rel or rel.startswith("."):
                            temp_adoption.append(rec)
        report["temp_file_adoption_events"] = len(temp_adoption)
        if temp_adoption:
            raise RuntimeError(f"reconciliation adopted temp files: {len(temp_adoption)}")
        # Prove every process in this run stayed on the pinned generation.
        pinned_identity = {}
        for inst in ("server-01", "client-01", "client-02"):
            swaps = 0
            suspends = 0
            started_gen = None
            inst_dir = run_dir / inst
            journals = sorted(inst_dir.glob("events-*.jsonl"))
            active = inst_dir / "events.jsonl"
            if active.is_file():
                journals.append(active)
            for path in journals:
                with open(path, encoding="utf-8", errors="ignore") as handle:
                    for line in handle:
                        if "game.generation.swap_begin" in line:
                            swaps += 1
                        elif "network.hotswap.suspend" in line:
                            suspends += 1
                        elif started_gen is None and '"event":"run.started"' in line:
                            try:
                                rec = json.loads(line)
                            except ValueError:
                                continue
                            started_gen = base.script_fields(rec).get("game_generation")
            pinned_identity[inst] = {"started_generation": started_gen,
                                     "swap_begin": swaps, "hotswap_suspend": suspends}
        report["pinned_process_identity"] = pinned_identity
        if any(v["swap_begin"] or v["hotswap_suspend"] or
               int(v["started_generation"] or 0) != generation
               for v in pinned_identity.values()):
            raise RuntimeError(f"process generation pin audit failed: {pinned_identity}")

        final_op = finalize_operator(run_dir)
        report["operator_final"] = {
            "path": str(run_dir / "evidence" / "operator.json"),
            "md": str(run_dir / "evidence" / "operator.md"),
            "steps": len(final_op.get("steps") or []),
            "evidenced": sum(1 for s in final_op.get("steps") or [] if s.get("verdict") == "evidenced"),
            "packet_steps": len((final_op.get("packet") or {}).get("steps") or []),
        }
        report["completed"] = True
        report["verdict"] = "pass"
    except Exception as error:
        report["error"] = f"{type(error).__name__}: {error}"
        report["verdict"] = "fail"
    finally:
        if run_id and args.stop_on_finish:
            report["stop"] = base.stop_run(run_id)
        report["finished_utc"] = now_utc()
        args.out.parent.mkdir(parents=True, exist_ok=True)
        args.out.write_text(json.dumps(report, indent=2, default=str) + "\n", encoding="utf-8")
        print(json.dumps({k: report.get(k) for k in (
            "verdict", "error", "game_generation", "run_id",
            "gui_server_port", "long_command_bounded_evidence", "completed")}, indent=2))
    return 0 if report.get("verdict") == "pass" else 1


if __name__ == "__main__":
    raise SystemExit(main())
