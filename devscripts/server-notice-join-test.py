#!/usr/bin/env python3
"""Repeatable real-client server-notice -> K/click -> playable proof.

Uses only the root dev-loop isolated runner (--start-test-run), a local
coordinator process, and pinned published artifacts. Never touches the primary
user/agent dev-loop runtime or a production coordinator/webhook.
"""
from __future__ import annotations

import argparse
import json
import os
import socket
import subprocess
import sys
import time
from datetime import datetime, timezone
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DEV_LOOP = ROOT / "devscripts" / "dev-loop.py"
COORDINATOR = ROOT / "coordinator-server" / "server.js"


class _EarlySuccess(Exception):
    pass


def free_port() -> int:
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return int(s.getsockname()[1])


def wall_ms(value: str) -> float:
    text = value.strip()
    if text.endswith("Z"):
        text = text[:-1] + "+00:00"
    return datetime.fromisoformat(text).astimezone(timezone.utc).timestamp() * 1000.0


def read_events(path: Path) -> list[dict]:
    rows: list[dict] = []
    try:
        with path.open("r", encoding="utf-8", errors="replace") as handle:
            for line in handle:
                line = line.strip()
                if not line:
                    continue
                try:
                    rows.append(json.loads(line))
                except Exception:
                    continue
    except FileNotFoundError:
        pass
    return rows


def find_events(path: Path, name: str) -> list[dict]:
    return [row for row in read_events(path) if row.get("event") == name]


def fields(row: dict) -> dict:
    value = row.get("fields")
    return value if isinstance(value, dict) else {}


def wait_for(path: Path, name: str, predicate=None, timeout: float = 25.0,
             start_index: int = 0) -> dict:
    end = time.time() + timeout
    while time.time() < end:
        rows = find_events(path, name)
        for row in rows[start_index:]:
            if predicate is None or predicate(row):
                return row
        time.sleep(0.1)
    raise TimeoutError(f"timed out waiting for {name} in {path}")


def run_json(args: list[str], env: dict, timeout: float = 180.0) -> dict:
    result = subprocess.run([sys.executable] + args, cwd=str(ROOT), env=env,
                            capture_output=True, text=True, timeout=timeout)
    text = (result.stdout or "").strip()
    start = text.find("{")
    if result.returncode != 0 or start < 0:
        raise RuntimeError((result.stderr or text or "command failed")[-1200:])
    return json.loads(text[start:])


def wait_coordinator(base: str, timeout: float = 15.0):
    import urllib.request
    end = time.time() + timeout
    while time.time() < end:
        try:
            req = urllib.request.Request(base + "/api/coordinator/list", data=b"{}",
                                         headers={"Content-Type": "application/json"},
                                         method="POST")
            with urllib.request.urlopen(req, timeout=1.0) as response:
                response.read()
                return
        except Exception:
            time.sleep(0.1)
    raise RuntimeError("local coordinator did not start")


def coordinator_list(base: str) -> list[dict]:
    import urllib.request
    req = urllib.request.Request(base + "/api/coordinator/list", data=b"{}",
                                 headers={"Content-Type": "application/json"},
                                 method="POST")
    with urllib.request.urlopen(req, timeout=2.0) as response:
        payload = json.loads(response.read().decode("utf-8"))
    return list(payload.get("servers") or [])


def send_command(env: dict, run_id: str, command: str, timeout: float = 40.0) -> str:
    result = subprocess.run(
        [sys.executable, str(DEV_LOOP), "--run-id", run_id, "--client", "client-01",
         "--command", command],
        cwd=str(ROOT), env=env, capture_output=True, text=True, timeout=timeout)
    return (result.stdout or "") + (result.stderr or "")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--mode", choices=["key", "click", "browser"], default="key")
    parser.add_argument("--mutation", default=os.environ.get("MIMITA_TEST_MUTATION", ""))
    parser.add_argument("--watcher-profile", default="rpg-grasslands")
    parser.add_argument("--watcher-launch-mode", default="82")
    parser.add_argument("--watcher-map", default="grasslands")
    parser.add_argument("--target-profile", default="server-join-regression")
    parser.add_argument("--target-launch-mode", default="83")
    parser.add_argument("--target-map", default="rl_arena")
    parser.add_argument("--build-id", default="")
    parser.add_argument("--game-generation", default="")
    parser.add_argument("--post-blackout", action="store_true")
    parser.add_argument("--observe-seconds", type=float, default=0.0)
    parser.add_argument("--coordinator-outage", action="store_true")
    parser.add_argument("--out", default="")
    parser.add_argument("--keep", action="store_true")
    parser.add_argument("--visible", action="store_true")
    parser.add_argument("--leave-open-before-join", action="store_true")
    parser.add_argument("--timeout", type=float, default=120.0)
    args = parser.parse_args()

    env = dict(os.environ)
    env["MIMITA_AGENT_ID"] = env.get("MIMITA_AGENT_ID", "notice-join-test")
    env.pop("MIMITA_TEST_COORDINATOR_MUTATION", None)
    if args.mutation:
        env["MIMITA_TEST_MUTATION"] = args.mutation
    else:
        env.pop("MIMITA_TEST_MUTATION", None)

    coord_port = free_port()
    coord_env = dict(env)
    coord_env["COORDINATOR_PORT"] = str(coord_port)
    coord_env.pop("MIMITA_DISCORD_WEBHOOK_URL", None)
    coord_env.pop("MIMITA_DISCORD_SERVER_ROLE_ID", None)
    coord_env["COORDINATOR_PORT"] = str(coord_port)
    if args.coordinator_outage:
        coord_env["MIMITA_TEST_BEGIN_JOIN_DELAY_MS"] = "4000"
    coordinator = subprocess.Popen(["node", str(COORDINATOR)], cwd=str(ROOT),
                                    env=coord_env, stdout=subprocess.DEVNULL,
                                    stderr=subprocess.STDOUT)
    base = f"http://127.0.0.1:{coord_port}"
    env["MIMITA_COORDINATOR_URL"] = base
    watcher_run = ""
    target_run = ""
    result = {"ok": False, "mode": args.mode, "mutation": args.mutation}
    try:
        wait_coordinator(base)
        pin_args = []
        if args.build_id:
            pin_args += ["--test-build-id", args.build_id]
        if args.game_generation:
            pin_args += ["--test-game-generation", str(args.game_generation)]
        visibility_args = [] if args.visible else ["--test-headless"]
        watcher = run_json([
            str(DEV_LOOP), "--start-test-run", "--json",
            "--test-profile", args.watcher_profile,
            "--test-launch-mode", args.watcher_launch_mode,
            "--test-map", args.watcher_map,
        ] + visibility_args + pin_args, env)
        watcher_run = watcher["run_id"]
        watcher_journal = Path(watcher["client_journal_path"])
        result["watcher_run"] = watcher_run
        result["watcher_journal"] = str(watcher_journal)
        wait_for(watcher_journal, "network.server-browser.snapshot",
                 lambda r: fields(r).get("initial") is True, timeout=25)
        wait_for(watcher_journal, "network.client.join.playable", timeout=30)

        target = run_json([
            str(DEV_LOOP), "--start-test-run", "--json",
            "--test-profile", args.target_profile,
            "--test-launch-mode", args.target_launch_mode,
            "--test-map", args.target_map,
        ] + visibility_args + pin_args, env)
        target_run = target["run_id"]
        target_journal = Path(target["server_journal_path"])
        result["target_run"] = target_run
        result["target_journal"] = str(target_journal)
        registered_room = wait_for(
            target_journal, "network.room.registered",
            lambda r: bool(fields(r).get("room_code")), timeout=35)
        target_room = str(fields(registered_room).get("room_code") or "")
        result["target_room"] = target_room
        if not target_room:
            raise AssertionError("target server registration has no room_code")
        joinable = None
        try:
            joinable = wait_for(target_journal, "network.server.joinable",
                                lambda r: fields(r).get("room_code") == target_room and
                                fields(r).get("ready") is True, timeout=2)
        except TimeoutError:
            joinable = None
        result["server_joinable_event_present"] = joinable is not None
        listed_at_ms = None
        end = time.time() + 8.0
        while time.time() < end:
            if any(str(row.get("code") or "") == target_room for row in coordinator_list(base)):
                listed_at_ms = time.time() * 1000.0
                break
            time.sleep(0.1)
        if listed_at_ms is None:
            raise AssertionError("target room never appeared in coordinator /list after ready/registration")
        result["coordinator_room_listed"] = True
        joinable_ms = wall_ms(joinable["wall_time"]) if joinable else wall_ms(registered_room["wall_time"])
        result["readiness_evidence"] = "network.server.joinable" if joinable else \
            "network.room.registered+coordinator_list_observed"

        queued = wait_for(
            watcher_journal, "network.server-announcement.queued",
            lambda r: fields(r).get("room_code") == target_room, timeout=12)
        notice_id = str(fields(queued).get("notice_id") or "")
        result["notice_id"] = notice_id
        if not notice_id:
            raise AssertionError("announcement queued without notice_id")
        if len([r for r in find_events(watcher_journal, "network.server-announcement.queued")
                if fields(r).get("notice_id") == notice_id]) != 1:
            raise AssertionError("duplicate announcement queued for one notice_id")

        displayed = wait_for(
            watcher_journal, "ui.server-notice.displayed",
            lambda r: fields(r).get("notice_id") == notice_id and
            fields(r).get("action_id") == "join_server", timeout=8)
        result["displayed_widget_id"] = fields(displayed).get("widget_id", "")
        result["displayed_journal"] = str(watcher_journal)
        queued_ms = wall_ms(queued["wall_time"])
        displayed_ms = wall_ms(displayed["wall_time"])
        result["discovery_latency_ms"] = round(displayed_ms - joinable_ms, 1)
        result["discovery_to_queued_ms"] = round(queued_ms - joinable_ms, 1)
        result["notice_display_delay_ms"] = round(displayed_ms - queued_ms, 1)

        if args.leave_open_before_join:
            result["ok"] = True
            result["left_open"] = True
            result["coordinator_url"] = base
            result["target_server_journal"] = str(target_journal)
            result["first_failing_stage"] = ""
            raise _EarlySuccess()

        activated = None
        selection_event = None
        if args.mode == "key":
            send_command(env, watcher_run, "agent.input key k tap")
            activated = wait_for(
                watcher_journal, "ui.server-notice.activated",
                lambda r: fields(r).get("notice_id") == notice_id and
                fields(r).get("input_source") == "key", timeout=8)
            selection_event = activated
            result["activated_room"] = fields(activated).get("room_code", "")
            if result["activated_room"] != target_room:
                raise AssertionError("activation selected wrong room")
        elif args.mode == "click":
            widget_id = str(fields(displayed).get("widget_id") or "")
            for attempt in range(3):
                send_command(env, watcher_run, f"agent.gui_button {widget_id} click")
                try:
                    activated = wait_for(
                        watcher_journal, "ui.server-notice.activated",
                        lambda r: fields(r).get("notice_id") == notice_id and
                        fields(r).get("input_source") == "click", timeout=3)
                    break
                except TimeoutError:
                    send_command(env, watcher_run, f"agent.gui_button {widget_id} up")
                    time.sleep(0.3)
            if activated is None:
                raise TimeoutError("click did not activate the displayed JOIN action after 3 attempts")
            selection_event = activated
            result["activated_room"] = fields(activated).get("room_code", "")
            if result["activated_room"] != target_room:
                raise AssertionError("activation selected wrong room")
        else:
            # Normal browser path: pause -> confirm leave -> online browser row JOIN.
            send_command(env, watcher_run, "agent.input menu_toggle")
            time.sleep(0.5)
            send_command(env, watcher_run, "agent.gui_button leaveButton click")
            time.sleep(0.5)
            send_command(env, watcher_run, "agent.gui_button confirmYes click")
            time.sleep(0.8)
            row_id = "serverbrowser_join_" + target_room
            browser_clicked = False
            for attempt in range(8):
                send_command(env, watcher_run, f"agent.gui_button {row_id} click")
                time.sleep(0.4)
                hits = [r for r in find_events(watcher_journal, "ui.button_input")
                        if fields(r).get("element_id") == row_id and
                        fields(r).get("clicked") is True]
                if hits:
                    browser_clicked = True
                    break
            if not browser_clicked:
                raise TimeoutError(f"browser JOIN row {row_id} was not clickable")
            selection_event = wait_for(
                watcher_journal, "network.client.join.queued",
                lambda r: fields(r).get("source") == "browser" and
                fields(r).get("room_code") == target_room, timeout=8)
            result["activated_room"] = fields(selection_event).get("room_code", "")
        if args.mode != "browser":
            displayed_events = [r for r in find_events(watcher_journal, "ui.server-notice.displayed")
                                if fields(r).get("notice_id") == notice_id and
                                fields(r).get("action_id") == "join_server"]
            if len(displayed_events) != 1:
                raise AssertionError(f"duplicate displayed notice count={len(displayed_events)}")

        if args.mode == "browser":
            connect = wait_for(
                watcher_journal, "network.client.connect.requested",
                lambda r: fields(r).get("room_code") == target_room and
                fields(r).get("join_request_id") not in (None, ""), timeout=5)
        else:
            connect = wait_for(
                watcher_journal, "network.client.connect.requested",
                lambda r: fields(r).get("notice_id") == notice_id, timeout=5)
        if fields(connect).get("join_request_id") in (None, ""):
            raise AssertionError("connect.requested has no join_request_id")
        join_request_id = str(fields(connect).get("join_request_id"))
        result["join_request_id"] = join_request_id
        selection_ms = wall_ms(selection_event["wall_time"])
        connect_ms = wall_ms(connect["wall_time"])
        result["k_to_connect_ms"] = round(connect_ms - selection_ms, 1)
        result["selection_to_connect_ms"] = result["k_to_connect_ms"]
        if result["k_to_connect_ms"] > 50.0:
            raise AssertionError(f"connection did not begin immediately: {result['k_to_connect_ms']} ms")
        connect_events = [r for r in find_events(watcher_journal, "network.client.connect.requested")
                          if fields(r).get("join_request_id") == join_request_id]
        if len(connect_events) != 1:
            raise AssertionError("duplicate connect.requested for join_request_id")

        if args.coordinator_outage:
            coordinator.terminate()
            try:
                coordinator.wait(timeout=3)
            except Exception:
                coordinator.kill()
            failed = wait_for(
                watcher_journal, "network.client.join.failed",
                lambda r: fields(r).get("notice_id") == notice_id, timeout=75)
            reason = str(fields(failed).get("reason_code") or "")
            if reason != "coordinator_unreachable":
                raise AssertionError(f"expected coordinator_unreachable, got {reason}")
            if "Coordinator" not in str(fields(failed).get("user_message") or ""):
                raise AssertionError("coordinator failure lacks actionable message")
            result["failure_reason_code"] = reason
            result["failure_message"] = fields(failed).get("user_message")
            result["failure_journal"] = str(watcher_journal)
            result["ok"] = True
            result["first_failing_stage"] = ""
            raise _EarlySuccess()

        preload = None
        for row in find_events(watcher_journal, "network.client.requested-map-loaded"):
            if fields(row).get("join_request_id") == join_request_id:
                preload = row
                break
        if preload:
            result["pre_connect_map_load_ms"] = fields(preload).get(
                "map_load_ms", fields(preload).get("duration_ms", 0))
            result["pre_connect_map_fetch_ms"] = fields(preload).get("map_fetch_ms", 0)

        accepted = wait_for(
            watcher_journal, "network.client.join.accepted",
            lambda r: fields(r).get("join_request_id") == join_request_id, timeout=25)
        assigned = fields(accepted).get("assigned_player_id")
        result["assigned_player_id"] = assigned
        result["accepted_journal"] = str(watcher_journal)
        registered = wait_for(
            target_journal, "network.server.player.registered",
            lambda r: fields(r).get("room_code") == target_room and
            fields(r).get("player_id") == assigned, timeout=10)
        result["registered_journal"] = str(target_journal)
        result["registered_player_id"] = fields(registered).get("player_id")
        fp_client = fields(accepted).get("join_token_fingerprint", "")
        fp_server = fields(registered).get("join_token_fingerprint", "")
        if not fp_client or fp_client != fp_server:
            raise AssertionError(f"join token fingerprint mismatch client={fp_client} server={fp_server}")

        playable = wait_for(
            watcher_journal, "network.client.join.playable",
            lambda r: fields(r).get("join_request_id") == join_request_id, timeout=30)
        result["playable_journal"] = str(watcher_journal)
        playable_ms = wall_ms(playable["wall_time"])
        result["k_to_playable_ms"] = round(playable_ms - selection_ms, 1)
        result["selection_to_playable_ms"] = result["k_to_playable_ms"]
        result["timings_ms"] = fields(playable).get("timings_ms", {})
        connection_total = int(result["timings_ms"].get("connection_ms", 0) or 0)
        pre_map = int(result.get("pre_connect_map_load_ms", 0) or 0)
        result["connection_handshake_ms_excluding_preconnect_map"] = max(0, connection_total - pre_map)
        result["map"] = fields(playable).get("required_map_id", "")
        map_loaded = None
        if args.target_map not in ("grasslands", ""):
            try:
                map_loaded = wait_for(
                    watcher_journal, "network.client.map.loaded",
                    lambda r: fields(r).get("join_request_id") == join_request_id,
                    timeout=3)
            except TimeoutError:
                map_loaded = None
        if map_loaded:
            result["map_load_ms"] = fields(map_loaded).get("map_load_ms",
                                                          fields(map_loaded).get("duration_ms", 0))
            result["map_fetch_ms"] = fields(map_loaded).get("map_fetch_ms", 0)

        if args.observe_seconds > 0:
            time.sleep(args.observe_seconds)
            health_events = find_events(watcher_journal, "network.session.health")
            result["observed_health_transitions"] = [
                {"from": fields(r).get("from"), "to": fields(r).get("to"),
                 "trigger": fields(r).get("trigger"), "wall_time": r.get("wall_time")}
                for r in health_events if wall_ms(r["wall_time"]) > playable_ms]
            result["observed_reconnect_accepted"] = len([
                r for r in find_events(watcher_journal, "network.client.reconnect.accepted")
                if wall_ms(r["wall_time"]) > playable_ms])
        if args.post_blackout:
            health_before = len(find_events(watcher_journal, "network.session.health"))
            send_command(env, watcher_run, "badconn 10")
            wait_for(watcher_journal, "network.client.reconnect.accepted",
                     timeout=35, start_index=0)
            recovered = wait_for(
                watcher_journal, "network.session.health",
                lambda r: fields(r).get("to") == "Connected" and
                wall_ms(r["wall_time"]) > wall_ms(playable["wall_time"]),
                timeout=35)
            result["reconnect_recovered"] = True
            result["reconnect_journal"] = str(watcher_journal)
            result["reconnect_health_from"] = fields(recovered).get("from")

        # Remaining duplicates after settle (browser mode has ui.button_input, not notice activation).
        time.sleep(0.3)
        if args.mode != "browser" and len([
                r for r in find_events(watcher_journal, "ui.server-notice.activated")
                if fields(r).get("notice_id") == notice_id]) != 1:
            raise AssertionError("duplicate activation for one notice")
        result["ok"] = True
        result["first_failing_stage"] = ""
    except _EarlySuccess:
        pass
    except Exception as error:
        result["ok"] = False
        result["first_failing_stage"] = type(error).__name__
        result["error"] = str(error)
    finally:
        if not args.leave_open_before_join:
            if not args.keep:
                for run_id in [target_run, watcher_run]:
                    if not run_id:
                        continue
                    try:
                        subprocess.run([sys.executable, str(DEV_LOOP), "--stop-test-run", run_id],
                                       cwd=str(ROOT), env=env, capture_output=True,
                                       text=True, timeout=40)
                    except Exception:
                        pass
            coordinator.terminate()
            try:
                coordinator.wait(timeout=3)
            except Exception:
                coordinator.kill()

    text = json.dumps(result, indent=2)
    if args.out:
        Path(args.out).parent.mkdir(parents=True, exist_ok=True)
        Path(args.out).write_text(text + "\n", encoding="utf-8")
    print(text)
    return 0 if result["ok"] else 1


if __name__ == "__main__":
    sys.exit(main())
