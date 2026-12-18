"""Regression tests for dev-loop delivery reliability (issue-4192009048e0)."""

from __future__ import annotations

import importlib.util
import json
import os
import socket
import sys
import tempfile
import threading
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))
if str(ROOT / "devscripts") not in sys.path:
    sys.path.insert(0, str(ROOT / "devscripts"))

from devscripts.agent_coord import CoordStore  # noqa: E402
from devscripts.dev_loop import hotswap, post_build_verify  # noqa: E402
from devscripts.dev_loop import source_snapshot, state as dev_state  # noqa: E402
from devscripts.dev_loop.state import (  # noqa: E402
    read_json_safe,
    write_termination_intent,
)


def load_module(name: str, relative: str):
    spec = importlib.util.spec_from_file_location(name, ROOT / relative)
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


def write_json(path: Path, value) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(value), encoding="utf-8")


def make_journal(path: Path, rows: list[dict]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", encoding="utf-8", newline="\n") as handle:
        for index, row in enumerate(rows):
            record = dict(row)
            record.setdefault("wall_time",
                              f"2026-12-15T07:00:{index:02d}.000Z")
            fields = record.get("fields")
            record.setdefault("fields", fields if isinstance(fields, dict) else {})
            handle.write(json.dumps(record) + "\n")


class StatusResilienceTests(unittest.TestCase):
    def test_safe_read_retries_transient_permission_error(self) -> None:
        calls = []

        def flaky(path):
            calls.append(path)
            if len(calls) == 1:
                raise PermissionError("busy")
            return {"jobs": 2}

        with mock.patch.object(dev_state, "load_jsonc", side_effect=flaky), \
                mock.patch.object(dev_state.time, "sleep"):
            value, error = read_json_safe(Path("progress.json"), {}, retries=4)
        self.assertEqual(value, {"jobs": 2})
        self.assertIsNone(error)
        self.assertEqual(len(calls), 2)

    def test_safe_read_returns_default_and_bounded_diagnostic(self) -> None:
        with mock.patch.object(dev_state, "load_jsonc",
                               side_effect=PermissionError("locked")), \
                mock.patch.object(dev_state.time, "sleep"):
            value, error = read_json_safe(Path("progress.json"), {"default": 1},
                                          retries=4)
        self.assertEqual(value, {"default": 1})
        self.assertEqual(error["error_type"], "PermissionError")
        self.assertEqual(error["attempts"], 4)
        self.assertEqual(error["path"], "progress.json")

    def test_status_lines_survive_locked_progress_json(self) -> None:
        dev_loop = load_module("mimita_dev_loop_reliability_status",
                               "devscripts/dev-loop.py")
        loop = dev_loop.DevLoop.__new__(dev_loop.DevLoop)
        loop.launch_mode = {"name": "Test Mode"}
        loop._status_progress_error = ""
        loop._status_progress_error_logged_monotonic = 0.0
        loop._status_progress_cache = {"jobs": 3}
        loop.last_status_read_error = ""
        events = []
        loop.record_runtime_event = lambda event, fields, reason: events.append(
            (event, fields, reason))
        locked = ({"jobs": 1, "resource": {"cpu_percent": 55}},
                  {"path": "progress.json", "error_type": "PermissionError",
                   "error": "locked", "attempts": 4})
        with mock.patch.object(dev_loop, "read_json_safe", return_value=locked):
            lines = loop._status_lines({
                "launch_mode": "60", "run_alive": True,
                "client_pids": [10], "server_pid": 20,
            })
        self.assertTrue(any("BUILD JOBS" in line for line in lines))
        self.assertIn("PermissionError", loop.last_status_read_error)
        self.assertTrue(any(event == "dev-loop.status.progress-read-failed"
                            for event, _, _ in events))

    def test_health_state_is_constant_time_and_has_required_fields(self) -> None:
        dev_loop = load_module("mimita_dev_loop_reliability_health",
                               "devscripts/dev-loop.py")
        loop = dev_loop.DevLoop.__new__(dev_loop.DevLoop)
        loop.lock = threading.Lock()
        loop.control_requests = __import__("queue").Queue()
        loop.processes = []
        loop.server_pid = None
        loop.server_process = None
        loop.server_adopted = False
        loop.build_status = "published_current"
        loop.game_build_status = "building"
        loop.active_build_generation = 7
        loop.active_build_phase = "compile"
        loop.game_build_generation = 12
        loop.post_build_verification_status = "running"
        loop.loop_heartbeat_monotonic = __import__("time").monotonic()
        loop.loop_heartbeat_utc = "2026-12-15T07:00:00.000Z"
        loop.last_status_read_error = ""
        loop.daemon_script_hash = "abc"
        health = loop.health_state()
        for key in ("ok", "daemon_pid", "loop_heartbeat_utc",
                    "heartbeat_age_ms", "pending_control_count",
                    "build_status", "active_build_phase",
                    "game_build_status", "last_status_read_error"):
            self.assertIn(key, health)
        self.assertTrue(health["ok"])
        self.assertEqual(health["active_build_generation"], 7)
        self.assertLess(health["heartbeat_age_ms"], 1000.0)

    def test_control_health_is_served_while_slow_status_is_running(self) -> None:
        import socket
        import time
        dev_loop = load_module("mimita_dev_loop_reliability_control",
                               "devscripts/dev-loop.py")
        loop = dev_loop.DevLoop.__new__(dev_loop.DevLoop)
        loop.control_token = "token"
        loop.last_status_value = "idle"
        loop.control_requests = __import__("queue").Queue()
        loop.record_control_event = lambda *args, **kwargs: None
        loop.health_state = lambda: {"ok": True, "daemon_pid": 123,
                                     "heartbeat_age_ms": 5.0}
        loop.state = lambda status: (time.sleep(0.6) or {"status": status})

        def exchange(payload: dict) -> tuple[dict, float]:
            client, server = socket.socketpair()
            thread = threading.Thread(
                target=loop._serve_control_connection, args=(server,))
            thread.start()
            started = time.monotonic()
            try:
                client.sendall((json.dumps(payload) + "\n").encode("utf-8"))
                raw = client.recv(65536)
                elapsed = time.monotonic() - started
                return json.loads(raw.decode("utf-8")), elapsed
            finally:
                thread.join(timeout=2.0)
                client.close()
                server.close()

        slow_result = {}

        def slow_status() -> None:
            slow_result["value"], slow_result["elapsed"] = exchange({
                "token": "token", "action": "status",
                "request_id": "status-1"})

        thread = threading.Thread(target=slow_status)
        thread.start()
        time.sleep(0.1)
        health, elapsed = exchange({
            "token": "token", "action": "health",
            "request_id": "health-1"})
        thread.join(timeout=2.0)
        self.assertTrue(health.get("accepted"))
        self.assertTrue(health["health"]["ok"])
        self.assertLess(elapsed, 0.4)
        self.assertGreater(slow_result["elapsed"], 0.4)

    def test_daemon_exception_writes_self_describing_report(self) -> None:
        dev_loop = load_module("mimita_dev_loop_reliability_report",
                               "devscripts/dev-loop.py")
        loop = dev_loop.DevLoop.__new__(dev_loop.DevLoop)
        loop.daemon_script_hash = "hash"
        loop.events_path = ""
        loop.server_journal_path = ""
        loop.client_instances = {}
        loop.client_journal_path = ""
        loop.profile = {"name": "npc-navigation"}
        loop.launch_mode_id = "60"
        loop.run_id = "run-1"
        loop.last_control = {"action": "status"}
        loop._active_generation_identity = lambda: (1277, "build/game/g.dll")
        with tempfile.TemporaryDirectory() as temp:
            temp_root = Path(temp)
            with mock.patch.object(dev_loop, "DEV_ROOT", temp_root):
                report = loop.publish_daemon_exit_report(
                    PermissionError("locked progress.json"), "Traceback: boom")
            self.assertEqual(report["role"], "dev-loop-daemon")
            self.assertEqual(report["exit_code"], 1)
            self.assertIn("PermissionError", report["exit_reason"])
            self.assertEqual(report["active_generation"], 1277)
            self.assertEqual(report["active_dll"], "build/game/g.dll")
            self.assertIn("Traceback: boom", report["traceback"])
            self.assertTrue(Path(report["report_path"]).is_file())
            self.assertTrue((temp_root / "last-dev-loop-exit.json").is_file())


class WatcherReliabilityTests(unittest.TestCase):
    def setUp(self) -> None:
        self.watch = load_module("mimita_dev_loop_watch_reliability",
                                 "devscripts/dev-loop-watch.py")

    def test_health_probe_reports_phase_and_success_fields(self) -> None:
        response = {
            "accepted": True,
            "health": {
                "ok": True, "daemon_pid": 123, "loop_heartbeat_utc":
                "2026-12-15T07:00:00.000Z", "heartbeat_age_ms": 120.0,
            },
        }
        connection = mock.MagicMock()
        connection.__enter__.return_value = connection
        connection.recv.return_value = json.dumps(response).encode()
        with mock.patch.object(self.watch.socket, "create_connection",
                               return_value=connection):
            result = self.watch.probe_daemon_health(
                {"control_port": 48000, "control_token": "secret"})
        self.assertTrue(result["ok"])
        self.assertEqual(result["phase"], "complete")
        self.assertEqual(result["daemon_pid"], 123)
        self.assertGreaterEqual(result["elapsed_ms"], 0.0)
        self.assertGreater(result["response_bytes"], 0)

    def test_health_probe_timeout_names_phase_and_error(self) -> None:
        with mock.patch.object(self.watch.socket, "create_connection",
                               side_effect=socket.timeout("timed out")):
            result = self.watch.probe_daemon_health(
                {"control_port": 48000, "control_token": "secret"})
        self.assertFalse(result["ok"])
        self.assertEqual(result["phase"], "connect")
        self.assertIn("timeout", result["error"].lower())
        self.assertGreaterEqual(result["elapsed_ms"], 0.0)

    def test_unresponsive_writes_actionable_diagnostic_and_event(self) -> None:
        with tempfile.TemporaryDirectory() as temp:
            temp_root = Path(temp)
            events = []
            diag_path = temp_root / "last-dev-loop-unresponsive.json"
            watch_state = temp_root / "watch.json"
            current_path = temp_root / "state.json"
            write_json(current_path, {
                "profile": "npc-navigation", "launch_mode": "60",
                "build_status": "building", "active_build_phase": "compile",
                "run_id": "run-1", "daemon_script_hash": "abc",
            })
            probe = {
                "ok": False, "phase": "receive", "elapsed_ms": 2001.5,
                "error": "socket timeout: timed out", "response_bytes": 0,
                "daemon_pid": 0, "expected_pid": 123,
                "checked_utc": self.watch.utc_now(),
                "health": {"heartbeat_age_ms": 180.0,
                           "loop_heartbeat_utc": "2026-12-15T07:00:00.000Z",
                           "build_status": "building"},
            }
            with (mock.patch.object(self.watch, "UNRESPONSIVE_DIAGNOSTIC_PATH",
                                    diag_path),
                  mock.patch.object(self.watch, "WATCH_STATE_PATH", watch_state),
                  mock.patch.object(self.watch, "CURRENT_RUN_PATH", current_path),
                  mock.patch.object(self.watch, "DAEMON_LOG_PATH",
                                    temp_root / "console.log"),
                  mock.patch.object(self.watch, "WATCH_LOG_PATH",
                                    temp_root / "watch.log"),
                  mock.patch.object(self.watch, "lock_pid", return_value=123),
                  mock.patch.object(self.watch, "pid_alive", return_value=True),
                  mock.patch.object(self.watch, "checkout_dev_loop_processes",
                                    return_value=[{"pid": 123}]),
                  mock.patch.object(self.watch, "_status_matches_pid",
                                    return_value=False),
                  mock.patch.object(self.watch, "append_journal_event",
                                    side_effect=lambda *args: events.append(args)),
                  mock.patch.object(self.watch, "log")):
                self.watch._LAST_HEALTH_PROBE.clear()
                self.watch._LAST_HEALTH_PROBE.update(probe)
                failures = self.watch._reconcile_daemon(
                    "npc-navigation", "60", "visible", {"events_path": ""},
                    "", 123, 0)
            self.assertEqual(failures, (123, 1))
            self.assertTrue(diag_path.is_file())
            diagnostic = json.loads(diag_path.read_text(encoding="utf-8"))
            self.assertEqual(diagnostic["probe_phase"], "receive")
            self.assertEqual(diagnostic["elapsed_ms"], 2001.5)
            self.assertEqual(diagnostic["consecutive_failures"], 1)
            self.assertEqual(diagnostic["heartbeat"]["heartbeat_age_ms"], 180.0)
            self.assertIn("daemon_console", diagnostic["logs"])
            self.assertEqual(diagnostic["diagnostic_path"], str(diag_path))
            unresponsive = [args for args in events
                            if args[1] == "dev-loop.watcher.unresponsive"]
            self.assertTrue(unresponsive)
            fields = unresponsive[-1][2]
            self.assertEqual(fields["probe_phase"], "receive")
            self.assertEqual(fields["diagnostic_path"], str(diag_path))
            self.assertIn("error", fields)
            self.assertIn("elapsed_ms", fields)

    def test_client_exit_report_has_full_fields_and_termination_intent(self) -> None:
        with tempfile.TemporaryDirectory() as temp:
            temp_root = Path(temp)
            journal = temp_root / "client-events.jsonl"
            make_journal(journal, [
                {"event": "logger.started", "fields": {}},
                {"event": "game.generation.old_shutdown",
                 "fields": {"old_generation": 1276, "generation": 1277}},
            ])
            intent_dir = temp_root / "intents"
            write_termination_intent(
                intent_dir, pid=31736, role="client", instance_id="client-01",
                reason="unhandled_exception:PermissionError",
                requested_by="dev-loop-daemon", daemon_pid=24464,
                generation=1276, dll="build/game/gen1276.dll", run_id="run-31736")
            events = []
            with (mock.patch.object(self.watch, "EXIT_REPORTS_DIR",
                                    temp_root / "exit-reports"),
                  mock.patch.object(self.watch, "LAST_GAME_CLIENT_EXIT_PATH",
                                    temp_root / "last-client-exit.json"),
                  mock.patch.object(self.watch, "TERMINATION_INTENT_DIR",
                                    intent_dir),
                  mock.patch.object(self.watch, "append_journal_event",
                                    side_effect=lambda *args: events.append(args)),
                  mock.patch.object(self.watch, "log"),
                  mock.patch.object(self.watch, "_crash_artifacts",
                                    return_value=[])):
                self.watch._publish_client_exit(
                    {"run_id": "run-31736", "events_path": ""},
                    {"instance_id": "client-01", "pid": 31736,
                     "executable": "mimita.exe", "journal_path": str(journal),
                     "build_id": "build-1"},
                    1, "watchdog")
            report = json.loads(
                (temp_root / "last-client-exit.json").read_text(encoding="utf-8"))
            self.assertEqual(report["exit_kind"], "terminated")
            self.assertEqual(report["cause_status"], "observed")
            self.assertEqual(report["exit_reason"],
                             "terminated_by_daemon:unhandled_exception:PermissionError")
            self.assertEqual(report["crash_artifacts"], [])
            self.assertEqual(report["active_generation"], 1276)
            self.assertEqual(report["last_lifecycle_event"]["event"],
                             "game.generation.old_shutdown")
            self.assertEqual(report["last_event"]["event"],
                             "game.generation.old_shutdown")
            self.assertEqual(report["process_identity"]["pid"], 31736)
            self.assertIn("client_journal", report["log_paths"])
            self.assertIn("daemon_console", report["log_paths"])
            self.assertTrue(Path(report["report_path"]).is_file())
            self.assertTrue(Path(report["report_path"]).parent.name == "exit-reports")
            self.assertTrue(events and events[-1][1] == "dev-loop.instance.exited")

    def test_two_exits_are_retained_as_separate_reports(self) -> None:
        with tempfile.TemporaryDirectory() as temp:
            temp_root = Path(temp)
            journal = temp_root / "client-events.jsonl"
            make_journal(journal, [{"event": "logger.started", "fields": {}}])
            with (mock.patch.object(self.watch, "EXIT_REPORTS_DIR",
                                    temp_root / "exit-reports"),
                  mock.patch.object(self.watch, "LAST_GAME_CLIENT_EXIT_PATH",
                                    temp_root / "last-client-exit.json"),
                  mock.patch.object(self.watch, "TERMINATION_INTENT_DIR",
                                    temp_root / "intents"),
                  mock.patch.object(self.watch, "append_journal_event"),
                  mock.patch.object(self.watch, "log"),
                  mock.patch.object(self.watch, "_crash_artifacts",
                                    return_value=[])):
                for pid in (100, 101):
                    self.watch._publish_client_exit(
                        {"run_id": "run", "events_path": ""},
                        {"instance_id": f"client-{pid}", "pid": pid,
                         "executable": "mimita.exe",
                         "journal_path": str(journal)}, 0, "watchdog")
            reports = list((temp_root / "exit-reports").glob("client-*.json"))
            self.assertEqual(len(reports), 2)

    def test_daemon_exit_merges_daemon_traceback_report(self) -> None:
        with tempfile.TemporaryDirectory() as temp:
            temp_root = Path(temp)
            events = []
            crash_report = temp_root / "exit-reports" / "daemon-crash-999-1.json"
            write_json(crash_report, {
                "schema_version": 1, "role": "dev-loop-daemon", "pid": 999,
                "observed_by": "dev-loop-daemon", "exit_code": 1,
                "classification": "daemon unhandled exception: PermissionError",
                "exit_kind": "daemon_exception", "cause_status": "observed",
                "exit_reason": "unhandled_exception:PermissionError: locked",
                "traceback": "Traceback: PermissionError: progress.json",
                "active_generation": 1277,
                "active_dll": "build/game/gen1277.dll",
                "crash_artifacts": [],
            })
            write_json(temp_root / "last-daemon-exit.json",
                       json.loads(crash_report.read_text(encoding="utf-8")))
            with (mock.patch.object(self.watch, "EXIT_REPORTS_DIR",
                                    temp_root / "exit-reports"),
                  mock.patch.object(self.watch, "LAST_DEV_LOOP_EXIT_PATH",
                                    temp_root / "last-daemon-exit.json"),
                  mock.patch.object(self.watch, "WATCH_STATE_PATH",
                                    temp_root / "watch.json"),
                  mock.patch.object(self.watch, "append_journal_event",
                                    side_effect=lambda *args: events.append(args)),
                  mock.patch.object(self.watch, "log")):
                with mock.patch.object(self.watch, "read_json",
                                       side_effect=lambda path: (
                                           {"last_daemon_pid": 999}
                                           if path == self.watch.WATCH_STATE_PATH
                                           else json.loads(path.read_text(encoding="utf-8"))
                                           if path.is_file() else None)):
                    self.watch._emit_daemon_exit_report(
                        {"run_id": "run", "events_path": ""}, 999, None,
                        "watchdog-reconcile", disappeared=True)
            report = json.loads(
                (temp_root / "last-daemon-exit.json").read_text(encoding="utf-8"))
            self.assertEqual(report["cause_status"], "observed")
            self.assertNotIn("cause unknown", report["classification"])
            self.assertIn("PermissionError", report["exit_reason"])
            self.assertIn("progress.json", report["daemon_traceback"])
            self.assertEqual(report["active_generation"], 1277)
            self.assertIn("daemon_console_tail", report)
            self.assertIn("log_paths", report)
            self.assertTrue(Path(report["report_path"]).is_file())


class BuildDedupeTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory(
            prefix="dev-loop-reliability-", dir=ROOT / ".dev" / "tmp")
        self.root = Path(self.temp.name)
        self.repo = self.root / "repo"
        self.repo.mkdir(parents=True)
        self.store = CoordStore(self.root / "coord", publish_docs=False,
                                repo_root=self.repo)
        self.store.begin("solo", "solo task")
        self.store.begin("peer", "peer task")

    def tearDown(self) -> None:
        self.store.close()
        self.temp.cleanup()

    def test_same_snapshot_in_flight_is_coalesced(self) -> None:
        first = self.store.build_request(
            "solo", paths=["src/a.cpp"], snapshot_fingerprint="snap-1")
        second = self.store.build_request(
            "peer", paths=["src/a.cpp"], snapshot_fingerprint="snap-1")
        self.assertTrue(first.get("request"))
        self.assertTrue(second.get("coalesced"))
        self.assertEqual(second["existing_request_id"], first["request"])
        self.assertEqual(second["reason"], "same_snapshot_in_flight")
        rows = self.store.build_list()
        self.assertEqual(len(rows), 1)
        events = [json.loads(line) for line in
                  (self.store.root / "events.jsonl").read_text(
                      encoding="utf-8").splitlines() if line.strip()]
        self.assertTrue(any(event["event"] == "coord.build.duplicate"
                            and event["fields"].get("reason")
                            == "same_snapshot_in_flight"
                            for event in events))

    def test_snapshot_already_published_is_rejected(self) -> None:
        write_json(self.repo / "build" / "game" / "current.json", {
            "generation": 42, "revision": "snap-published",
            "dll": "build/game/gen42.dll"})
        response = self.store.build_request(
            "solo", paths=["src/a.cpp"],
            snapshot_fingerprint="snap-published")
        self.assertTrue(response.get("rejected"))
        self.assertEqual(response["reason"], "snapshot_already_published")
        self.assertEqual(response["existing_generation"], 42)
        self.assertEqual(self.store.build_list(), [])
        allowed = self.store.build_request(
            "solo", paths=["src/a.cpp"],
            snapshot_fingerprint="snap-published", allow_redundant=True)
        self.assertTrue(allowed.get("request"))
        self.assertEqual(len(self.store.build_list()), 1)

    def test_source_snapshot_fingerprint_is_stable_and_changes_with_source(self) -> None:
        repo = self.root / "source-repo"
        (repo / "src").mkdir(parents=True)
        (repo / "config").mkdir(parents=True)
        (repo / "src" / "a.cpp").write_text("int a = 1;\n", encoding="utf-8")
        (repo / "config" / "c.json").write_text("{}", encoding="utf-8")
        first = source_snapshot.source_snapshot_fingerprint(repo)
        second = source_snapshot.source_snapshot_fingerprint(repo)
        self.assertTrue(first["fingerprint"])
        self.assertEqual(first["fingerprint"], second["fingerprint"])
        (repo / "src" / "a.cpp").write_text("int a = 2;\n", encoding="utf-8")
        changed = source_snapshot.source_snapshot_fingerprint(repo)
        self.assertNotEqual(first["fingerprint"], changed["fingerprint"])


class HotswapStateTests(unittest.TestCase):
    def test_failed_swap_preserves_last_known_good_and_restores_ready(self) -> None:
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            for generation in (1, 2):
                dll = root / "build" / "game" / f"generation-{generation}" / \
                    f"game-g{generation}.dll"
                dll.parent.mkdir(parents=True, exist_ok=True)
                dll.write_bytes(b"dll")
            write_json(root / "build" / "game" / "current.json", {
                "generation": 2,
                "revision": "rev-2",
                "dll": "build/game/generation-2/game-g2.dll"})
            write_json(root / "build" / "game" / "ready.json", {
                "status": "ready", "generation": 2,
                "dll": "build/game/generation-2/game-g2.dll"})
            hotswap.record_good_generation(
                root, generation=1,
                dll="build/game/generation-1/game-g1.dll",
                revision="rev-1", source="test", client_pid=10,
                server_generation=1)
            failed = hotswap.write_hotswap_failed(
                root, failed_generation=2,
                failed_dll="build/game/generation-2/game-g2.dll",
                last_known_good_generation=1,
                last_known_good_dll="build/game/generation-1/game-g1.dll",
                reason="candidate_first_tick_failed", source="test")
            self.assertEqual(failed["failed_generation"], 2)
            self.assertEqual(failed["last_known_good_generation"], 1)
            lkg = hotswap.read_last_known_good(root)
            self.assertEqual(lkg["generation"], 1)
            self.assertNotEqual(lkg["generation"], 2)
            resolved = hotswap.resolve_launch_generation(root)
            self.assertTrue(resolved["restored_from_failed"])
            self.assertEqual(resolved["generation"], 1)
            self.assertIn("game-g1.dll", resolved["dll"])
            ready = json.loads((root / "build" / "game" / "ready.json").read_text(
                encoding="utf-8"))
            self.assertEqual(ready["generation"], 1)
            self.assertEqual(ready["restored_from_failed_generation"], 2)

    def test_failed_candidate_is_never_recorded_as_last_known_good(self) -> None:
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            for generation in (5, 6):
                dll = root / "build" / "game" / f"generation-{generation}" / \
                    f"game-g{generation}.dll"
                dll.parent.mkdir(parents=True, exist_ok=True)
                dll.write_bytes(b"dll")
            write_json(root / "build" / "game" / "current.json", {
                "generation": 6, "dll": "build/game/generation-6/game-g6.dll"})
            marker = hotswap.write_hotswap_failed(
                root, failed_generation=6,
                failed_dll="build/game/generation-6/game-g6.dll",
                last_known_good_generation=5,
                last_known_good_dll="build/game/generation-5/game-g5.dll",
                reason="candidate_rejected", source="test")
            self.assertEqual(marker["last_known_good_generation"], 5)
            self.assertEqual(hotswap.read_last_known_good(root)["generation"], 5)
            resolved = hotswap.resolve_launch_generation(root)
            self.assertEqual(resolved["generation"], 5)


class PostBuildVerificationTests(unittest.TestCase):
    def test_verified_candidate_retires_only_matching_failure(self) -> None:
        with tempfile.TemporaryDirectory(dir=ROOT / ".dev" / "tmp") as temp:
            root = Path(temp)
            dll = root / "build" / "game" / "generation-2" / "game-g2.dll"
            dll.parent.mkdir(parents=True)
            dll.write_bytes(b"dll")
            hotswap.write_hotswap_failed(root, failed_generation=3,
                failed_dll="build/game/generation-3/game-g3.dll", reason="other")
            hotswap.record_good_generation(root, generation=2, dll=str(dll))
            self.assertEqual(hotswap.read_hotswap_failed(root)["failed_generation"], 3)
            hotswap.write_hotswap_failed(root, failed_generation=2,
                failed_dll=str(dll), reason="previous failure")
            good = hotswap.record_good_generation(root, generation=2, dll=str(dll))
            self.assertEqual(hotswap.read_hotswap_failed(root), {})
            self.assertEqual(good["resolved_failed_swap"]["reason"], "previous failure")

    def test_multiple_clients_require_their_own_evidence(self) -> None:
        with tempfile.TemporaryDirectory(dir=ROOT / ".dev" / "tmp") as temp:
            root = Path(temp)
            paths = [root / f"client-{pid}" / "events.jsonl" for pid in (10, 11)]
            for pid, path in zip((10, 11), paths):
                rows = self._client_rows()
                if pid == 11:
                    rows = rows[:3]
                make_journal(path, [dict(row, pid=pid) for row in rows])
            server = root / "server" / "events.jsonl"
            make_journal(server, self._server_rows())
            state = {"run_id": "run-1", "daemon_pid": 30, "server_pid": 20,
                     "client_pids": [10, 11], "server_journal_path": str(server),
                     "instances": [{"role": "client", "pid": pid,
                                    "journal_path": str(path)}
                                   for pid, path in zip((10, 11), paths)]}
            result = post_build_verify.verify_hot_reload(
                root, state, generation=2, attempt_id="multi", timeout=0.1,
                alive_fn=lambda pid: True, sleep_fn=lambda _: None)
            self.assertFalse(result["passed"])
            self.assertTrue(any("pid=11" in item for item in result["failures"]))

    def test_scoped_stop_is_allowed_but_unexpected_exit_fails(self) -> None:
        with tempfile.TemporaryDirectory(dir=ROOT / ".dev" / "tmp") as temp:
            root = Path(temp)
            dll = root / "build" / "game" / "generation-2" / "game-g2.dll"
            dll.parent.mkdir(parents=True)
            dll.write_bytes(b"dll")
            write_json(root / "build" / "game" / "current.json", {
                "generation": 2, "dll": str(dll)})
            client = root / "client" / "events.jsonl"
            server = root / "server" / "events.jsonl"
            make_journal(client, [dict(row, pid=10) for row in self._client_rows()])
            make_journal(server, self._server_rows())
            state = {"run_id": "run-1", "daemon_pid": 30, "server_pid": 20,
                     "client_pids": [10, 11], "server_journal_path": str(server),
                     "instances": [{"role": "client", "pid": 10,
                                    "journal_path": str(client)}]}
            def alive(pid):
                if pid == 11:
                    write_termination_intent(
                        root / ".dev" / "termination-intents", pid=11, role="client",
                        instance_id="client-02", reason="stop_client_instance",
                        requested_by="dev-loop-daemon", daemon_pid=30, run_id="run-1")
                    return False
                return True
            failed = post_build_verify.verify_hot_reload(
                root, state, generation=2, attempt_id="unexpected", timeout=0.1,
                alive_fn=lambda pid: pid != 11)
            self.assertFalse(failed["passed"])
            passed = post_build_verify.verify_hot_reload(
                root, state, generation=2, attempt_id="stopped", timeout=0.1,
                alive_fn=alive)
            self.assertTrue(passed["passed"], passed["failures"])
            self.assertEqual(passed["explicitly_stopped_client_pids"], [11])

    def _client_rows(self, generation: int = 2) -> list[dict]:
        return [
            {"event": "game.generation.swap_begin",
             "fields": {"old_generation": 1, "generation": generation}},
            {"event": "game.generation.old_shutdown",
             "fields": {"old_generation": 1, "generation": generation}},
            {"event": "game.generation.activated",
             "fields": {"old_generation": 1, "generation": generation,
                        "dll": "g.dll"}},
            {"event": "game.generation.first_tick", "fields": {}},
            {"event": "game.generation.first_snapshot", "fields": {}},
            {"event": "network.client.snapshot.applied", "fields": {}},
            {"event": "arena.ball.state", "fields": {"serverDriven": True}},
        ]

    def _server_rows(self, generation: int = 2) -> list[dict]:
        return [{"event": "game.generation.activated",
                 "fields": {"generation": generation}}]

    def evaluate(self, client_rows=None, server_rows=None, **overrides) -> dict:
        kwargs = {
            "generation": 2,
            "initial_client_pids": [10],
            "current_client_pids": [10],
            "client_alive": True,
            "server_alive": True,
            "server_generation": 2,
        }
        kwargs.update(overrides)
        return post_build_verify.evaluate_hot_reload(
            self._client_rows() if client_rows is None else client_rows,
            self._server_rows() if server_rows is None else server_rows,
            **kwargs)

    def test_complete_hot_reload_evidence_passes(self) -> None:
        result = self.evaluate()
        self.assertTrue(result["passed"], result["failures"])
        self.assertTrue(result["same_pid"])
        self.assertEqual(result["gameplay_events"], 2)
        self.assertEqual(result["server_generation"], 2)

    def test_changed_client_pid_fails(self) -> None:
        result = self.evaluate(initial_client_pids=[10],
                               current_client_pids=[11])
        self.assertFalse(result["passed"])
        self.assertTrue(any("PID changed" in item for item in result["failures"]))

    def test_missing_activation_fails(self) -> None:
        rows = [row for row in self._client_rows()
                if row["event"] != "game.generation.activated"]
        result = self.evaluate(client_rows=rows)
        self.assertFalse(result["passed"])
        self.assertTrue(any("did not activate" in item for item in result["failures"]))

    def test_old_generation_activation_fails(self) -> None:
        rows = self._client_rows()
        for row in rows:
            if row["event"] == "game.generation.activated":
                row["fields"]["generation"] = 1
        result = self.evaluate(client_rows=rows)
        self.assertFalse(result["passed"])

    def test_missing_first_tick_fails(self) -> None:
        rows = [row for row in self._client_rows()
                if row["event"] != "game.generation.first_tick"]
        result = self.evaluate(client_rows=rows)
        self.assertFalse(result["passed"])
        self.assertTrue(any("first_tick" in item for item in result["failures"]))

    def test_missing_first_snapshot_fails(self) -> None:
        rows = [row for row in self._client_rows()
                if row["event"] != "game.generation.first_snapshot"]
        result = self.evaluate(client_rows=rows)
        self.assertFalse(result["passed"])
        self.assertTrue(any("first_snapshot" in item for item in result["failures"]))

    def test_zero_gameplay_events_after_activation_fails(self) -> None:
        rows = self._client_rows()[:5]
        result = self.evaluate(client_rows=rows)
        self.assertFalse(result["passed"])
        self.assertTrue(any("no gameplay" in item for item in result["failures"]))

    def test_client_exit_and_server_mismatch_fail(self) -> None:
        result = self.evaluate(client_alive=False, server_generation=1)
        self.assertFalse(result["passed"])
        self.assertTrue(any("client process is not alive" in item
                            for item in result["failures"]))
        self.assertTrue(any("server generation" in item
                            for item in result["failures"]))

    def test_verify_hot_reload_writes_report_events_and_lkg(self) -> None:
        with tempfile.TemporaryDirectory(
                prefix="dev-loop-verify-", dir=ROOT / ".dev" / "tmp") as temp:
            root = Path(temp)
            dll = root / "build" / "game" / "generation-2" / "game-g2.dll"
            dll.parent.mkdir(parents=True, exist_ok=True)
            dll.write_bytes(b"dll")
            write_json(root / "build" / "game" / "current.json", {
                "generation": 2, "revision": "rev-2",
                "code_hash": "hash-2", "dll": str(dll)})
            client_journal = root / "logs" / "client" / "events.jsonl"
            server_journal = root / "logs" / "server" / "events.jsonl"
            make_journal(client_journal, self._client_rows())
            make_journal(server_journal, self._server_rows())
            state = {
                "run_id": "run-1", "server_pid": 20, "server_alive": True,
                "client_pids": [10], "instances": [
                    {"role": "client", "journal_path": str(client_journal)},
                    {"role": "server", "journal_path": str(server_journal)},
                ],
            }
            emitted = []
            result = post_build_verify.verify_hot_reload(
                root, state, generation=2, attempt_id="attempt-1",
                emit=lambda event, fields, reason: emitted.append(
                    (event, fields, reason)),
                timeout=0.5, alive_fn=lambda pid: True,
                sleep_fn=lambda _: None)
            self.assertTrue(result["passed"], result["failures"])
            self.assertTrue(Path(result["report_path"]).is_file())
            self.assertTrue((root / "build" / "game" /
                             "last-known-good.json").is_file())
            self.assertEqual(hotswap.read_last_known_good(root)["generation"], 2)
            names = [event for event, _, _ in emitted]
            self.assertIn("dev-loop.post-build-verification.started", names)
            self.assertIn("dev-loop.post-build-verification.passed", names)

    def test_failed_hot_reload_records_rollback_state(self) -> None:
        with tempfile.TemporaryDirectory(
                prefix="dev-loop-verify-fail-", dir=ROOT / ".dev" / "tmp") as temp:
            root = Path(temp)
            dll1 = root / "build" / "game" / "generation-1" / "game-g1.dll"
            dll2 = root / "build" / "game" / "generation-2" / "game-g2.dll"
            for dll in (dll1, dll2):
                dll.parent.mkdir(parents=True, exist_ok=True)
                dll.write_bytes(b"dll")
            write_json(root / "build" / "game" / "current.json", {
                "generation": 2, "revision": "rev-2",
                "code_hash": "hash-2", "dll": str(dll2)})
            write_json(root / "build" / "game" / "ready.json", {
                "status": "ready", "generation": 2, "dll": str(dll2)})
            hotswap.record_good_generation(
                root, generation=1, dll=str(dll1), source="test")
            write_json(root / ".dev" / "hotswap-active.json", {
                "old_generation": 1, "old_dll": str(dll1),
                "candidate_generation": 2, "candidate_dll": str(dll2)})
            client_journal = root / "logs" / "client" / "events.jsonl"
            server_journal = root / "logs" / "server" / "events.jsonl"
            make_journal(client_journal, [
                {"event": "game.generation.swap_begin",
                 "fields": {"old_generation": 1, "generation": 2}},
                {"event": "game.generation.old_shutdown",
                 "fields": {"old_generation": 1, "generation": 2}},
            ])
            make_journal(server_journal, self._server_rows())
            state = {
                "run_id": "run-1", "server_pid": 20, "server_alive": True,
                "client_pids": [10], "instances": [
                    {"role": "client", "journal_path": str(client_journal)},
                    {"role": "server", "journal_path": str(server_journal)},
                ],
            }
            emitted = []
            result = post_build_verify.verify_hot_reload(
                root, state, generation=2, attempt_id="attempt-fail",
                emit=lambda event, fields, reason: emitted.append(
                    (event, fields, reason)),
                timeout=0.2, alive_fn=lambda pid: True,
                sleep_fn=lambda _: None)
            self.assertFalse(result["passed"])
            self.assertTrue(result["restore_requested"])
            failed = hotswap.read_hotswap_failed(root)
            self.assertEqual(failed["failed_generation"], 2)
            self.assertEqual(failed["last_known_good_generation"], 1)
            self.assertEqual(hotswap.read_last_known_good(root)["generation"], 1)
            names = [event for event, _, _ in emitted]
            self.assertIn("dev-loop.post-build-verification.failed", names)
            self.assertIn("dev-loop.hotswap.failed", names)

    def test_normal_launch_fallback_strips_override_and_records_lkg(self) -> None:
        with tempfile.TemporaryDirectory(
                prefix="dev-loop-verify-launch-", dir=ROOT / ".dev" / "tmp") as temp:
            root = Path(temp)
            dll = root / "build" / "game" / "generation-3" / "game-g3.dll"
            dll.parent.mkdir(parents=True, exist_ok=True)
            dll.write_bytes(b"dll")
            write_json(root / "build" / "game" / "current.json", {
                "generation": 3, "revision": "rev-3",
                "code_hash": "hash-3", "dll": str(dll)})
            write_json(root / ".dev" / "state.json", {
                "instances": [], "launch_mode": "60"})
            summary = {
                "passed": True, "result": "succeeded",
                "client_alive": True, "server_alive": True,
                "window_visible": True, "snapshots": 4,
                "launch_id": "launch-3", "report_path": "reports/launch-3",
                "client_pid": 70, "client_journal": "client/events.jsonl",
                "physics": {
                    "required": True, "published_generation": 3,
                    "client_loaded_generation": 3, "server_generation": 3,
                    "client_selection_source": "default",
                    "server_selection_source": "default",
                    "gameplay_probe_ok": True,
                },
            }
            seen = {}

            def runner(command, **kwargs):
                seen["command"] = command
                seen["env"] = kwargs.get("env") or {}
                return SimpleNamespace(
                    returncode=0, stdout=json.dumps(summary), stderr="")

            emitted = []
            with mock.patch.dict(os.environ,
                                 {"MIMITA_RL_PHYSICS_BACKEND": "mimita"}):
                result = post_build_verify.verify_normal_launch(
                    root, generation=3, attempt_id="attempt-launch",
                    emit=lambda event, fields, reason: emitted.append(
                        (event, fields, reason)),
                    timeout=5.0, runner=runner)
            self.assertTrue(result["passed"], result["failures"])
            self.assertNotIn("MIMITA_RL_PHYSICS_BACKEND", seen["env"])
            self.assertTrue(result["backend_override_removed"])
            self.assertTrue(Path(result["report_path"]).is_file())
            self.assertEqual(hotswap.read_last_known_good(root)["generation"], 3)
            names = [event for event, _, _ in emitted]
            self.assertIn("dev-loop.post-build-verification.passed", names)

    def test_normal_launch_fallback_fails_on_old_generation(self) -> None:
        with tempfile.TemporaryDirectory(
                prefix="dev-loop-verify-old-", dir=ROOT / ".dev" / "tmp") as temp:
            root = Path(temp)
            write_json(root / "build" / "game" / "current.json", {
                "generation": 4, "revision": "rev-4",
                "dll": "build/game/generation-4/game-g4.dll"})
            summary = {
                "passed": False, "result": "failed",
                "failures": ["old generation"], "client_alive": True,
                "server_alive": True, "window_visible": True,
                "snapshots": 1, "physics": {
                    "required": True, "published_generation": 4,
                    "client_loaded_generation": 3,
                    "server_generation": 3,
                    "client_selection_source": "default",
                    "server_selection_source": "default",
                    "gameplay_probe_ok": True}}
            runner = lambda *args, **kwargs: SimpleNamespace(
                returncode=1, stdout=json.dumps(summary), stderr="")
            emitted = []
            result = post_build_verify.verify_normal_launch(
                root, generation=4, attempt_id="attempt-bad",
                emit=lambda event, fields, reason: emitted.append(
                    (event, fields, reason)),
                timeout=5.0, runner=runner)
            self.assertFalse(result["passed"])
            self.assertTrue(any("generation" in item
                                for item in result["failures"]))
            self.assertFalse((root / "build" / "game" /
                              "last-known-good.json").exists())
            names = [event for event, _, _ in emitted]
            self.assertIn("dev-loop.post-build-verification.failed", names)

    def test_has_live_mode60_pair_selects_hot_reload_path(self) -> None:
        self.assertTrue(post_build_verify.has_live_mode60_pair({
            "launch_mode": "60", "server_alive": True, "client_pids": [10]}))
        self.assertFalse(post_build_verify.has_live_mode60_pair({
            "launch_mode": "1", "server_alive": True, "client_pids": [10]}))
        self.assertFalse(post_build_verify.has_live_mode60_pair({
            "launch_mode": "60", "server_alive": False, "client_pids": [10]}))
        self.assertFalse(post_build_verify.has_live_mode60_pair({
            "launch_mode": "60", "server_alive": True, "client_pids": []}))


if __name__ == "__main__":
    unittest.main()
