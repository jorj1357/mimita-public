"""Focused tests for checkout daemon identity and watcher health decisions."""

from __future__ import annotations

import importlib.util
import json
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))
if str(ROOT / "devscripts") not in sys.path:
    sys.path.insert(0, str(ROOT / "devscripts"))


def load_watch():
    spec = importlib.util.spec_from_file_location(
        "mimita_dev_loop_watch_health", ROOT / "devscripts" / "dev-loop-watch.py")
    module = importlib.util.module_from_spec(spec)
    assert spec.loader is not None
    spec.loader.exec_module(module)
    return module


class DevLoopWatchTests(unittest.TestCase):
    def setUp(self) -> None:
        self.watch = load_watch()

    def test_watcher_behavior_defaults_and_persists(self):
        from dev_loop.watcher_behavior import (
            allow_restart_while_game_running, set_allow_restart_while_game_running)
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "behavior.json"
            self.assertTrue(allow_restart_while_game_running(path))
            set_allow_restart_while_game_running(False, path)
            self.assertFalse(allow_restart_while_game_running(path))
            set_allow_restart_while_game_running(True, path)
            self.assertTrue(allow_restart_while_game_running(path))

    def test_client_handoff_requires_matching_identity(self):
        from dev_loop.client_handoff import identity_matches
        record = {"executable": str(ROOT / "build" / "game.exe"),
                  "process_started_utc": "2026-12-20T10:00:00.000Z"}
        self.assertTrue(identity_matches(record, record))
        self.assertFalse(identity_matches(record, dict(record, process_started_utc="other")))
        self.assertFalse(identity_matches(record, dict(record, executable="other.exe")))

    def test_running_game_defers_when_policy_off_or_legacy(self):
        run = {"run_alive": True, "client_handoff_supported": True}
        with mock.patch.object(self.watch, "read_json", return_value=run), \
             mock.patch.object(self.watch, "allow_restart_while_game_running", return_value=False), \
             mock.patch.object(self.watch, "append_journal_event"), \
             mock.patch.object(self.watch, "log"), \
             mock.patch.object(self.watch, "request_stop") as stop:
            self.assertFalse(self.watch.do_restart("test", "1", "visible", "source", 1, "old", False))
        stop.assert_not_called()
        run["client_handoff_supported"] = False
        with mock.patch.object(self.watch, "read_json", return_value=run), \
             mock.patch.object(self.watch, "allow_restart_while_game_running", return_value=True), \
             mock.patch.object(self.watch, "append_journal_event"), \
             mock.patch.object(self.watch, "log"):
            self.assertFalse(self.watch.do_restart("test", "1", "visible", "source", 1, "old", False))

    def test_running_game_requests_preserving_shutdown(self):
        run = {"run_alive": True, "client_handoff_supported": True,
               "control_port": 123, "control_token": "test"}
        with mock.patch.object(self.watch, "read_json", return_value=run), \
             mock.patch.object(self.watch, "allow_restart_while_game_running", return_value=True), \
             mock.patch.object(self.watch, "lock_pid", return_value=1), \
             mock.patch.object(self.watch, "pid_alive", return_value=True), \
             mock.patch.object(self.watch, "request_stop", side_effect=RuntimeError("stop")) as stop:
            with self.assertRaisesRegex(RuntimeError, "stop"):
                self.watch.do_restart("test", "1", "visible", "source", 1, "old", False)
        stop.assert_called_once_with(123, "test", preserve_clients=True)

    def test_authenticated_status_probe_requires_matching_daemon_pid(self) -> None:
        response = {"accepted": True, "state": {"daemon_pid": 123}}
        connection = mock.MagicMock()
        connection.__enter__.return_value = connection
        connection.recv.return_value = (json.dumps(response) + "\n").encode()
        with mock.patch.object(self.watch.socket, "create_connection",
                               return_value=connection) as connect:
            self.assertTrue(self.watch._status_matches_pid(
                {"control_port": 48000, "control_token": "secret"}, 123))
            self.assertFalse(self.watch._status_matches_pid(
                {"control_port": 48000, "control_token": "secret"}, 124))
        self.assertEqual(connect.call_count, 2)

    def test_failed_status_probe_is_unhealthy(self) -> None:
        with mock.patch.object(self.watch.socket, "create_connection",
                               side_effect=OSError("connection refused")):
            self.assertFalse(self.watch._status_matches_pid(
                {"control_port": 48000, "control_token": "secret"}, 123))

    def test_watch_log_rotates_without_deleting_prior_diagnostics(self) -> None:
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "watch.log"
            path.write_text("x" * 20, encoding="utf-8")
            with (mock.patch.object(self.watch, "WATCH_LOG_PATH", path),
                  mock.patch.object(self.watch, "WATCH_LOG_MAX_BYTES", 10)):
                self.watch._rotate_watch_log_if_needed()
            self.assertFalse(path.exists())
            rotated = list(Path(temp).glob("watch.*.log"))
            self.assertEqual(len(rotated), 1)
            self.assertEqual(rotated[0].stat().st_size, 20)

    def test_watch_log_uses_fresh_file_when_old_file_is_locked(self) -> None:
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "watch.log"
            path.write_text("x" * 20, encoding="utf-8")
            fresh = Path(temp) / f"dev-loop-watch-{__import__('os').getpid()}.log"
            with (mock.patch.object(self.watch, "WATCH_LOG_PATH", path),
                  mock.patch.object(self.watch, "WATCH_LOG_MAX_BYTES", 10),
                  mock.patch.object(self.watch.os, "replace",
                                    side_effect=PermissionError("file is open")),
                  mock.patch.object(self.watch, "DEV_ROOT", Path(temp))):
                self.watch._rotate_watch_log_if_needed()
                self.assertEqual(self.watch.WATCH_LOG_PATH, fresh)
                self.assertEqual(path.read_text(encoding="utf-8"), "x" * 20)

    def test_live_reused_lock_pid_is_cleared_and_daemon_restarted(self) -> None:
        with (mock.patch.object(self.watch, "lock_pid", return_value=123),
              mock.patch.object(self.watch, "pid_alive", return_value=True),
              mock.patch.object(self.watch, "checkout_dev_loop_processes",
                                return_value=[]),
              mock.patch.object(self.watch, "_clear_lock_for_reused_pid",
                                return_value=True),
              mock.patch.object(self.watch, "read_json", return_value={}),
              mock.patch.object(self.watch, "_write_health_state"),
              mock.patch.object(self.watch, "do_restart") as restart):
            failures = self.watch._reconcile_daemon(
                "npc-navigation", "60", "headless", {}, "", 0, 0)
        self.assertEqual(failures, (0, 0))
        restart.assert_called_once()

    def test_active_game_or_build_blocks_automatic_termination(self) -> None:
        self.assertTrue(self.watch._active_run_or_build({"run_alive": True}))
        self.assertTrue(self.watch._active_run_or_build({
            "game_build": {"status": "building"}}))
        self.assertTrue(self.watch._active_run_or_build({
            "active_build_generation": 7}))
        self.assertTrue(self.watch._active_run_or_build({
            "post_build_verification": {"status": "running"}}))
        self.assertFalse(self.watch._active_run_or_build({
            "run_alive": False,
            "game_build": {"status": "queued"},
            "active_build_generation": None,
            "instances": []}))

    @unittest.skipUnless(sys.platform == "win32", "native daemon inventory is Windows-only")
    def test_daemon_discovery_requires_exact_checkout_and_daemon_role(self) -> None:
        from devscripts import process_identity
        script = str((ROOT / "devscripts" / "dev-loop.py").resolve())
        python_dir = Path(sys.executable).resolve().parent
        good = {"pid": 123, "name": "python.exe", "executable": sys.executable,
                "command_line": f'"{sys.executable}" "{script}" --daemon'}
        wrong_role = {**good, "pid": 124,
                      "command_line": f'"{sys.executable}" "{script}" --status'}
        other_script = str(ROOT / "elsewhere.py")
        wrong_checkout = {**good, "pid": 125,
                          "command_line": f'"{sys.executable}" "{other_script}" --daemon'}
        with mock.patch.object(process_identity, "windows_process_inventory",
                               return_value=[good, wrong_role, wrong_checkout]):
            found = process_identity.checkout_dev_loop_processes(ROOT, python_dir)
        self.assertEqual([item["pid"] for item in found], [123])

    def test_unresponsive_daemon_is_preserved_during_active_work(self) -> None:
        with mock.patch.object(self.watch, "terminate_verified_dev_loop") as terminate:
            repaired, reason = self.watch._replace_unresponsive_daemon(
                123, {"pid": 123}, [{"pid": 123}], {"run_alive": True},
                "npc-navigation", "60", "headless", "")
        self.assertFalse(repaired)
        self.assertIn("preserved", reason)
        terminate.assert_not_called()

    def test_ambiguous_daemon_identity_is_never_terminated(self) -> None:
        candidates = [
            {"pid": 123, "command_line": "verified checkout daemon"},
            {"pid": 124, "command_line": "second matching daemon"},
        ]
        with (mock.patch.object(self.watch, "lock_pid", return_value=123),
              mock.patch.object(self.watch, "pid_alive", return_value=True),
              mock.patch.object(self.watch, "checkout_dev_loop_processes",
                                return_value=candidates),
              mock.patch.object(self.watch, "_status_matches_pid",
                                return_value=False),
              mock.patch.object(self.watch, "_write_health_state") as write_state,
              mock.patch.object(self.watch, "_build_unresponsive_diagnostic",
                                return_value={"diagnostic_path": "test"}),
              mock.patch.object(self.watch, "terminate_verified_dev_loop") as terminate,
              mock.patch.object(self.watch, "do_restart") as restart):
            failures = self.watch._reconcile_daemon(
                "npc-navigation", "60", "headless", {}, "", 123, 2)

        self.assertEqual(failures, (123, 3))
        terminate.assert_not_called()
        restart.assert_not_called()
        self.assertEqual(write_state.call_args.args[:3], ("blocked", 123, 3))
        self.assertIn("ambiguous", write_state.call_args.args[3])

    def test_missing_lock_adopts_one_responsive_checkout_daemon(self) -> None:
        candidate = {"pid": 123, "command_line": "verified checkout daemon"}
        with (mock.patch.object(self.watch, "lock_pid", return_value=0),
              mock.patch.object(self.watch, "pid_alive", return_value=True),
              mock.patch.object(self.watch, "checkout_dev_loop_processes",
                                return_value=[candidate]),
              mock.patch.object(self.watch, "_status_matches_pid",
                                return_value=True),
              mock.patch.object(self.watch, "_adopt_daemon_lock",
                                return_value=True) as adopt,
              mock.patch.object(self.watch, "do_restart") as restart,
              mock.patch.object(self.watch, "_write_health_state") as write_state):
            failures = self.watch._reconcile_daemon(
                "npc-navigation", "60", "headless", {}, "", 0, 0)
        self.assertEqual(failures, (0, 0))
        adopt.assert_called_once_with(123)
        restart.assert_not_called()
        write_state.assert_called_once()

    def test_three_bad_probes_repair_only_without_active_work(self) -> None:
        candidate = {"pid": 123}
        with (mock.patch.object(self.watch, "lock_pid", return_value=123),
              mock.patch.object(self.watch, "pid_alive", return_value=True),
              mock.patch.object(self.watch, "_status_matches_pid",
                                return_value=False),
              mock.patch.object(self.watch, "checkout_dev_loop_processes",
                                return_value=[candidate]),
              mock.patch.object(self.watch, "_replace_unresponsive_daemon",
                                return_value=(True, "replaced")) as recover,
              mock.patch.object(self.watch, "_build_unresponsive_diagnostic",
                                return_value={"diagnostic_path": "test"}),
              mock.patch.object(self.watch, "_write_health_state")):
            failures = self.watch._reconcile_daemon(
                "npc-navigation", "60", "headless", {}, "", 123, 2)
        self.assertEqual(failures, (0, 0))
        recover.assert_called_once()


if __name__ == "__main__":
    unittest.main()
