#!/usr/bin/env python3
"""VM-UI-10 nametag color update proof with a second observing client.

Starts a 2v2 Vehicle Match isolated run, attaches client-02 as an observing
spectator (all authored cars are occupied by the human and bots), aims its
spectator camera at client-01's blue vehicle, verifies client-02 actually
renders client-01's blue human nametag, switches client-01 to the internal
orange team (presented red), then verifies client-02 sees the same label
re-rendered red while client-01's own HUD updates to RED. Stops only its own
test run.
"""
from __future__ import annotations

import argparse
import json
import subprocess
import sys
import time
from pathlib import Path
from typing import Callable

ROOT = Path(__file__).resolve().parents[1]


def run_cli(args: list[str], timeout: float = 120.0) -> tuple[int, str]:
    proc = subprocess.run(
        [sys.executable, "devscripts/dev-loop.py", *args], cwd=ROOT,
        capture_output=True, text=True, timeout=timeout,
        encoding="utf-8", errors="replace")
    return proc.returncode, (proc.stdout or "") + (proc.stderr or "")


def parse_json(text: str) -> dict | None:
    start = text.find("{")
    if start < 0:
        return None
    try:
        obj, _ = json.JSONDecoder().raw_decode(text[start:])
        return obj if isinstance(obj, dict) else None
    except json.JSONDecodeError:
        return None


def fields(row: dict | None) -> dict:
    return dict((row or {}).get("fields") or {})


class EventTail:
    """Incrementally read JSONL rows across journal rotations with buffering.

    Rows read in one batch remain buffered so a later wait() never loses an
    event that arrived together with the previously matched event.
    """

    def __init__(self, journal_path: Path) -> None:
        self.directory = journal_path.parent
        self.offsets: dict[str, int] = {}
        self.pending: dict[str, bytes] = {}
        self.buffer: list[dict] = []

    def _fill(self) -> None:
        if not self.directory.is_dir():
            return
        for path in sorted(self.directory.glob("events*.jsonl")):
            try:
                size = path.stat().st_size
            except OSError:
                continue
            offset = self.offsets.get(path.name, 0)
            pending = self.pending.get(path.name, b"")
            if size < offset:
                offset = 0
                pending = b""
            if size == offset and not pending:
                continue
            try:
                with path.open("rb") as handle:
                    handle.seek(offset)
                    data = pending + handle.read()
            except OSError:
                continue
            lines = data.split(b"\n")
            complete = lines[:-1]
            remainder = lines[-1]
            consumed = sum(len(line) + 1 for line in complete)
            self.offsets[path.name] = offset + consumed
            self.pending[path.name] = remainder
            for raw in complete:
                if not raw.strip():
                    continue
                try:
                    obj = json.loads(raw.decode("utf-8", errors="replace"))
                except json.JSONDecodeError:
                    continue
                if isinstance(obj, dict):
                    self.buffer.append(obj)

    def poll(self) -> list[dict]:
        self._fill()
        return list(self.buffer)

    def drain(self) -> None:
        self._fill()
        self.buffer.clear()

    def wait(self, predicate: Callable[[dict], bool],
             timeout: float) -> dict | None:
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            self._fill()
            for index, row in enumerate(self.buffer):
                try:
                    matched = predicate(row)
                except Exception:
                    matched = False
                if matched:
                    self.buffer = self.buffer[index + 1:]
                    return row
            time.sleep(0.2)
        return None


def scan_events(journal_path: Path,
                predicate: Callable[[dict], bool]) -> dict | None:
    directory = journal_path.parent
    if not directory.is_dir():
        return None
    for path in sorted(directory.glob("events*.jsonl")):
        try:
            lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
        except OSError:
            continue
        for line in lines:
            if not line.strip():
                continue
            try:
                obj = json.loads(line)
            except json.JSONDecodeError:
                continue
            try:
                if isinstance(obj, dict) and predicate(obj):
                    return obj
            except Exception:
                continue
    return None


def is_onscreen_tag(prefix: str) -> Callable[[dict], bool]:
    def predicate(row: dict) -> bool:
        if row.get("event") != "world.label.render":
            return False
        f = fields(row)
        if f.get("hide_for_actor_id") != 1 or f.get("rendered") is not True:
            return False
        if not str(f.get("tag", "")).startswith(prefix):
            return False
        x = float(f.get("screen_x") or -1.0)
        y = float(f.get("screen_y") or -1.0)
        return 0.0 <= x <= 1024.0 and 0.0 <= y <= 768.0
    return predicate


def aim_and_wait(run_id: str, client2_tail: EventTail,
                 targets: list[tuple[float, float, float]],
                 predicate: Callable[[dict], bool], timeout: float = 60.0,
                 per_attempt: float = 6.0) -> tuple[dict | None, list[dict]]:
    attempts = []
    deadline = time.monotonic() + timeout
    index = 0
    while time.monotonic() < deadline:
        target = targets[index % len(targets)]
        index += 1
        client2_tail.drain()
        code, out = run_cli([
            "--run-id", run_id, "--client", "client-02",
            "--command", f"agent.aim {target[0]:.3f} {target[1]:.3f} {target[2]:.3f}",
        ], timeout=25.0)
        completed = "completed=True" in out
        remaining = max(0.5, min(per_attempt, deadline - time.monotonic()))
        row = client2_tail.wait(predicate, remaining)
        attempts.append({"target": list(target), "completed": completed,
                         "matched": row is not None})
        if row is not None:
            return row, attempts
        time.sleep(0.3)
    return None, attempts


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=".dev/vehicle_match_ui_multiclient.json")
    args = ap.parse_args()
    report: dict = {"checks": {}, "passed": False}
    run_id = ""
    try:
        current = json.loads(
            (ROOT / "build" / "game" / "current.json").read_text(encoding="utf-8"))
        generation = int(current.get("generation") or 0)
        # Pin the verified UI generation when available (same as scenarios).
        generation = 1349 if (ROOT / "build" / "game" / "generation-1349").is_dir() else generation
        code, out = run_cli([
            "--start-test-run", "--test-profile", "vehicle-match-2v2",
            "--test-launch-mode", "84", "--test-map", "rl_arena",
            "--test-game-generation", str(generation), "--test-headless",
            "--json",
        ], timeout=180.0)
        start = parse_json(out)
        if code != 0 or not start or not start.get("run_id"):
            report["error"] = (
                f"start-test-run failed code={code} out={out[-1200:]}")
            return 1
        run_id = str(start["run_id"])
        server_j = Path(start.get("server_journal_path") or "")
        client1_j = Path(start.get("client_journal_path") or "")
        report["run_id"] = run_id
        report["generation"] = generation
        report["journals"] = {"server": str(server_j),
                              "client-01": str(client1_j)}
        server_tail = EventTail(server_j)
        client1_tail = EventTail(client1_j)

        active = server_tail.wait(
            lambda r: r.get("event") == "vehicle.match.phase_changed"
            and fields(r).get("to") == "ACTIVE", 120.0)
        if not active:
            report["error"] = "server did not reach ACTIVE"
            return 1
        report["checks"]["server_active"] = True

        # Free the authored cars so client-02 can auto-seat as second human
        # (dev-loop requires the second client to enter a local vehicle).
        code, out = run_cli([
            "--run-id", run_id, "--command", "vehicle_bots clear"], timeout=30.0)
        report["checks"]["clear_bots_command_completed"] = "completed=True" in out
        before_join_tail = EventTail(server_j)
        code, out = run_cli([
            "--start-test-client", "--run-id", run_id,
            "--test-client-name", "VM UI Client 2", "--json",
        ], timeout=180.0)
        second = parse_json(out)
        if code != 0 or not second:
            report["error"] = (
                f"start-test-client failed code={code} out={out[-1200:]}")
            return 1
        client2_j = Path(second.get("client_journal_path") or "")
        report["journals"]["client-02"] = str(client2_j)
        client2_tail = EventTail(client2_j)

        connected = client2_tail.wait(
            lambda r: r.get("event") == "network.connection-state.changed"
            and fields(r).get("to") == "Connected", 60.0)
        mode_active = client2_tail.wait(
            lambda r: r.get("event") == "network.mode.active", 45.0)
        auto_seat2 = before_join_tail.wait(
            lambda r: r.get("event") == "vehicle.auto_seat"
            and fields(r).get("player_id") == 2, 30.0)
        report["checks"]["client02_connected"] = connected is not None
        report["checks"]["client02_mode_active"] = mode_active is not None
        report["checks"]["client02_auto_seated"] = auto_seat2 is not None

        # Leave the car after the dev-loop seat requirement is satisfied so
        # client-02 becomes a free-camera observer that agent.aim can steer.
        client2_tail.drain()
        code, out = run_cli([
            "--run-id", run_id, "--client", "client-02",
            "--command", "vehicle_exit",
        ], timeout=30.0)
        report["checks"]["client02_exit_command_completed"] = "completed=True" in out
        exited = client2_tail.wait(
            lambda r: r.get("event") == "vehicle.exited", 10.0)
        if exited is None:
            time.sleep(1.0)
        report["checks"]["client02_observer_exited"] = exited is not None

        # Client-01's blue vehicle starts at the rl_arena blue-side spawn; aim
        # client-02's free camera at its nametag anchor.
        blue_targets = [(-39.998, 0.0, 2.02), (-40.0, 0.0, 2.0)]
        blue_row, blue_aims = aim_and_wait(
            run_id, client2_tail, blue_targets, is_onscreen_tag("blue|"),
            timeout=60.0)
        report["blue_aim_attempts"] = blue_aims
        blue_f = fields(blue_row)
        report["human_blue_render"] = blue_f
        report["checks"]["client02_renders_blue_human_tag"] = blue_row is not None
        report["checks"]["human_blue_tag_outlined"] = (
            blue_row is not None and blue_f.get("outline") is True
            and float(blue_f.get("color_b") or 0.0) >= 0.8
            and float(blue_f.get("color_r") or 1.0) <= 0.5)

        # Drain pre-switch rows before sending the authoritative team update.
        server_tail.drain()
        client1_tail.drain()
        client2_tail.drain()
        code, out = run_cli([
            "--run-id", run_id, "--client", "client-01",
            "--command", "vehicle_team orange",
        ], timeout=30.0)
        report["checks"]["switch_command_completed"] = "completed=True" in out
        changed = server_tail.wait(
            lambda r: (
                (r.get("event") == "vehicle.match.team_changed"
                 and fields(r).get("controller_type") == "human"
                 and fields(r).get("to") == "orange")
                or (r.get("event") == "vehicle.match.roster_changed"
                    and fields(r).get("team") == "orange"
                    and str(fields(r).get("actor_or_bot")) in ("1", "vehicle:1"))),
            45.0)
        report["checks"]["server_team_changed_orange"] = changed is not None
        if changed:
            report["server_team_change_event"] = {
                "event": changed.get("event"), "fields": fields(changed)}

        # Mid-round team switches can relocate the human car to the orange
        # side; aim at the observed orange spawn and the original blue spawn.
        red_targets = [(40.0, 0.0, 2.2), (-40.0, 0.0, 2.0)]
        red_row, red_aims = aim_and_wait(
            run_id, client2_tail, red_targets, is_onscreen_tag("orange|"),
            timeout=75.0)
        report["red_aim_attempts"] = red_aims
        red_f = fields(red_row)
        report["human_red_render"] = red_f
        report["checks"]["client02_renders_red_human_tag"] = red_row is not None
        report["checks"]["human_red_tag_outlined"] = (
            red_row is not None and red_f.get("outline") is True
            and float(red_f.get("color_r") or 0.0) >= 0.9
            and float(red_f.get("color_g") or 1.0) <= 0.35
            and float(red_f.get("color_b") or 1.0) <= 0.35)

        hud_red = client1_tail.wait(
            lambda r: r.get("event") == "vehicle.match.client_hud"
            and fields(r).get("local_team") == 1
            and fields(r).get("local_team_label") == "RED", 45.0)
        report["checks"]["client01_hud_local_team_red"] = hud_red is not None
        if hud_red:
            report["client01_hud_red"] = fields(hud_red)

        cull_local = scan_events(
            client1_j,
            lambda r: r.get("event") == "world.label.cull"
            and fields(r).get("reason") == "local_player")
        report["checks"]["client01_own_tag_hidden"] = cull_local is not None
        if cull_local:
            report["client01_local_cull"] = fields(cull_local)

        checks = report["checks"]
        required = [
            "server_active", "client02_connected", "client02_mode_active",
            "client02_renders_blue_human_tag", "human_blue_tag_outlined",
            "server_team_changed_orange", "client02_renders_red_human_tag",
            "human_red_tag_outlined", "client01_hud_local_team_red",
        ]
        report["passed"] = all(bool(checks.get(key)) for key in required)
        return 0 if report["passed"] else 1
    except Exception as exc:  # noqa: BLE001 - reported in JSON
        report["error"] = f"{type(exc).__name__}: {exc}"
        return 1
    finally:
        if run_id:
            try:
                stop_code, stop_out = run_cli(
                    ["--stop-test-run", run_id], timeout=90.0)
                report["stop"] = {
                    "code": stop_code, "output": stop_out.strip()[-400:]}
            except Exception as exc:  # noqa: BLE001
                report["stop"] = {"error": f"{type(exc).__name__}: {exc}"}
        out_path = ROOT / args.out
        out_path.parent.mkdir(parents=True, exist_ok=True)
        out_path.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
        print(f"[VM-UI-MULTICLIENT] passed={report.get('passed')} "
              f"checks={report.get('checks')} out={args.out}")


if __name__ == "__main__":
    raise SystemExit(main())
