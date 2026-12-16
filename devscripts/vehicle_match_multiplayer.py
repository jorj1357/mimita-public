#!/usr/bin/env python3
"""VM-31/VM-32 Vehicle Match multiplayer verification (isolated run).

Starts the ordinary Vehicle Match isolated run (server + client-01), adds
client-02 through the canonical dev-loop CLI, verifies both client HUDs agree
with the authoritative goal/phase change, then disconnects client-02 and
verifies the server removes the player, clears the human seat/controller and
leaves no orphaned participant/controller while the run stays alive.
"""
from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def run_cli(args: list[str], timeout: float = 120.0) -> tuple[int, str]:
    proc = subprocess.run(
        [sys.executable, "devscripts/dev-loop.py", *args],
        cwd=ROOT, capture_output=True, text=True, timeout=timeout,
        encoding="utf-8", errors="replace")
    return proc.returncode, (proc.stdout or "") + (proc.stderr or "")


def parse_json(text: str) -> dict | None:
    start = text.find("{")
    if start < 0:
        return None
    decoder = json.JSONDecoder()
    try:
        obj, _ = decoder.raw_decode(text[start:])
        return obj if isinstance(obj, dict) else None
    except json.JSONDecodeError:
        return None


def read_events(path: Path) -> list[dict]:
    rows = []
    if not path.exists():
        return rows
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        try:
            rows.append(json.loads(line))
        except json.JSONDecodeError:
            continue
    return rows


def wait_for(path: Path, predicate, timeout: float, start_index: int = 0) -> dict | None:
    deadline = time.time() + timeout
    while time.time() < deadline:
        rows = read_events(path)
        for row in rows[start_index:]:
            try:
                if predicate(row):
                    return row
            except Exception:
                continue
        time.sleep(0.25)
    return None


def wait_for_count(path: Path, pred, minimum: int, timeout: float) -> list[dict]:
    deadline = time.time() + timeout
    while time.time() < deadline:
        rows = [r for r in read_events(path) if pred(r)]
        if len(rows) >= minimum:
            return rows
        time.sleep(0.25)
    return [r for r in read_events(path) if pred(r)]


def hud_rows(path: Path) -> list[dict]:
    out = []
    for row in read_events(path):
        if row.get("event") == "vehicle.match.client_hud":
            f = dict(row.get("fields") or {})
            f["_wall_time"] = row.get("wall_time")
            f["_tick"] = row.get("tick")
            out.append(f)
    return out


def hud_key(f: dict) -> tuple:
    return (f.get("blue_score"), f.get("orange_score"), f.get("round"),
            f.get("phase"), f.get("epoch"))


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=".dev/vehicle_match_multiplayer.json")
    args = ap.parse_args()
    report: dict = {"checks": {}, "passed": False}
    run_id = None
    try:
        current = json.loads((ROOT / "build" / "game" / "current.json").read_text(encoding="utf-8"))
        generation = int(current.get("generation") or 0)
        code, out = run_cli(["--start-test-run", "--test-profile", "vehicle-match",
                             "--test-launch-mode", "83", "--test-map", "rl_arena",
                             "--test-game-generation", str(generation),
                             "--test-headless", "--json"])
        start = parse_json(out)
        if code != 0 or not start or not start.get("run_id"):
            report["error"] = f"start-test-run failed code={code} out={out[-1200:]}"
            return 1
        run_id = str(start["run_id"])
        server_j = Path(start.get("server_journal_path") or "")
        client1_j = Path(start.get("client_journal_path") or "")
        report["run_id"] = run_id
        report["start_result"] = start
        report["journals"] = {"server": str(server_j), "client-01": str(client1_j)}

        # Wait for the default match to reach active play.
        active = wait_for(server_j, lambda r: r.get("event") == "vehicle.match.phase_changed"
                          and (r.get("fields") or {}).get("to") == "ACTIVE", 120.0)
        if not active:
            report["error"] = "server did not reach ACTIVE"
            return 1

        # Free the authored orange car by removing the default legacy bot so
        # client-02 can auto-seat as the second human.
        code, out = run_cli(["--run-id", run_id, "--command", "vehicle_bots clear"],
                            timeout=20.0)
        report["checks"]["clear_bots_command_completed"] = "completed=True" in out
        wait_for(server_j, lambda r: r.get("event") == "vehicle.controller.released"
                 and (r.get("fields") or {}).get("owner_kind") == "bot", 15.0)

        server_before_second = len(read_events(server_j))
        code, out = run_cli(["--start-test-client", "--run-id", run_id,
                             "--test-client-name", "VM Client 2", "--json"], timeout=150.0)
        second = parse_json(out)
        if code != 0 or not second:
            report["error"] = f"start-test-client failed code={code} out={out[-1200:]}"
            return 1
        client2_j = Path(second.get("client_journal_path") or "")
        report["journals"]["client-02"] = str(client2_j)
        report["second_client"] = second

        connected = wait_for(client2_j, lambda r: r.get("event") == "network.connection-state.changed"
                             and (r.get("fields") or {}).get("to") == "Connected", 45.0)
        mode_active = wait_for(client2_j, lambda r: r.get("event") == "network.mode.active", 30.0)
        report["checks"]["client02_connected"] = connected is not None
        report["checks"]["client02_mode_active"] = mode_active is not None

        code, out = run_cli(["--run-id", run_id, "--client", "client-01",
                             "--command", "vehicle_roster"], timeout=20.0)
        joined_roster = wait_for(server_j, lambda r: r.get("event") == "vehicle.match.roster_report",
                                 10.0, start_index=server_before_second)
        joined_text = str((joined_roster or {}).get("fields", {}).get("report", ""))
        report["roster_after_join"] = joined_text
        report["checks"]["roster_includes_second_client"] = "VM Client 2" in joined_text

        code, out = run_cli(["--run-id", run_id, "--command", "vehicle_match_soak 1"],
                            timeout=20.0)
        report["checks"]["soak_command_completed"] = "completed=True" in out
        goal = wait_for(server_j, lambda r: r.get("event") == "vehicle.goal.accepted", 20.0)
        report["checks"]["server_goal_accepted"] = goal is not None

        # Wait until both clients observed the updated score via replicated HUD.
        hud1 = wait_for_count(client1_j, lambda r: r.get("event") == "vehicle.match.client_hud"
                              and int((r.get("fields") or {}).get("blue_score") or 0) >= 1, 1, 20.0)
        hud2 = wait_for_count(client2_j, lambda r: r.get("event") == "vehicle.match.client_hud"
                              and int((r.get("fields") or {}).get("blue_score") or 0) >= 1, 1, 20.0)
        pairs = []
        h1 = hud_rows(client1_j)
        h2 = hud_rows(client2_j)
        by_key1 = {hud_key(f): f for f in h1 if (f.get("blue_score") or 0) >= 1}
        for f in h2:
            k = hud_key(f)
            if k in by_key1:
                pairs.append({"client01": by_key1[k], "client02": f, "key": list(k)})
        report["hud_samples"] = {
            "client01_events": len(h1), "client02_events": len(h2),
            "matching_authoritative_samples": len(pairs),
            "sample_pair": pairs[-1] if pairs else None,
        }
        report["checks"]["both_clients_hud_agree"] = len(pairs) >= 1

        # VM-32: client-02 leaves explicitly; server must remove the player
        # and clear the human seat/controller without disturbing client-01.
        before = len(read_events(server_j))
        code, out = run_cli(["--run-id", run_id, "--client", "client-02",
                             "--command", "disconnectserver"], timeout=20.0)
        report["checks"]["disconnect_command_completed"] = "completed=True" in out
        removed = wait_for(server_j, lambda r: r.get("event") == "network.server.player.removed"
                           and (r.get("fields") or {}).get("removal_reason") == "client_explicit_disconnect",
                           25.0, start_index=before)
        released = wait_for(server_j, lambda r: r.get("event") == "vehicle.controller.released"
                            and (r.get("fields") or {}).get("owner_kind") == "human",
                            25.0, start_index=before)
        report["checks"]["server_player_removed"] = removed is not None
        report["checks"]["human_controller_released"] = released is not None

        # Remaining client still receives HUD/state after the leave.
        before_leave = len(read_events(client1_j))
        post_hud = wait_for(client1_j, lambda r: r.get("event") == "vehicle.match.client_hud",
                            15.0, start_index=before_leave)
        report["checks"]["remaining_client_alive"] = post_hud is not None

        # Roster report from the remaining client must not contain client-02.
        code, out = run_cli(["--run-id", run_id, "--client", "client-01",
                             "--command", "vehicle_roster"], timeout=20.0)
        roster_row = wait_for(server_j, lambda r: r.get("event") == "vehicle.match.roster_report",
                              10.0, start_index=before)
        report_text = str((roster_row or {}).get("fields", {}).get("report", ""))
        report["roster_after_disconnect"] = report_text
        report["checks"]["roster_excludes_departed_client"] = (
            "VM Client 2" not in report_text and roster_row is not None)

        # Server process must still be alive and ticking.
        report["checks"]["server_alive"] = any(
            r.get("event") in ("performance.server-loop-window",
                               "performance.server-tick-window")
            for r in read_events(server_j)[before:])
        report["passed"] = bool(all(report["checks"].values()))
    except Exception as exc:
        report["error"] = f"{type(exc).__name__}: {exc}"
    finally:
        if run_id:
            code, out = run_cli(["--stop-test-run", run_id, "--json"], timeout=60.0)
            report["stop_result"] = parse_json(out) or out[-600:]
    out_path = ROOT / args.out
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({"passed": report.get("passed"),
                      "run_id": report.get("run_id"),
                      "checks": report.get("checks"),
                      "error": report.get("error")}, indent=2))
    print(f"[MULTIPLAYER] wrote {out_path}")
    return 0 if report.get("passed") else 1


if __name__ == "__main__":
    raise SystemExit(main())
