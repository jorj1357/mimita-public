"""Focused tests for single-revision whole-game build queueing."""

from __future__ import annotations

import importlib.util
import sqlite3
import sys
import threading
import unittest
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))
if str(ROOT / "devscripts") not in sys.path:
    sys.path.insert(0, str(ROOT / "devscripts"))


def load_dev_loop():
    spec = importlib.util.spec_from_file_location(
        "mimita_dev_loop_build_coordinator", ROOT / "devscripts" / "dev-loop.py")
    module = importlib.util.module_from_spec(spec)
    assert spec.loader is not None
    spec.loader.exec_module(module)
    return module


class BuildCoordinatorTests(unittest.TestCase):
    def setUp(self) -> None:
        self.module = load_dev_loop()
        self.loop = self.module.DevLoop.__new__(self.module.DevLoop)
        self.loop.lock = threading.Lock()
        self.loop.generation = 5
        self.loop.game_build_worker = None
        self.loop.active_game_build_request_ids = []
        self.loop.pending_game_build_request_ids = []
        self.loop.game_build_requests = {}
        self.loop.game_build_request_meta = {}
        self.loop.game_build_request_revisions = {}
        self.loop.game_build_pending_revision = ""
        self.loop.game_build_active_revision = ""
        self.loop.game_build_desired_revision = ""
        self.loop.game_build_failed_revision = ""
        self.loop.game_build_failed_signature = ""
        self.loop.game_build_retry_counts = {}
        self.loop.game_build_superseded = 0
        self.loop.game_build_detail = ""

    def test_same_revision_requests_coalesce(self) -> None:
        self.assertTrue(self.loop.queue_game_dll_request("a", revision=5))
        self.assertTrue(self.loop.queue_game_dll_request("b", revision=5))
        self.assertEqual(self.loop.pending_game_build_request_ids, ["a", "b"])
        self.assertEqual(self.loop.game_build_pending_revision, "5")

    def test_durable_queue_reconciles_once_without_notification(self) -> None:
        self.loop.game_build_pending_snapshot = ""
        self.loop.game_build_active_snapshot = ""
        self.loop.record_runtime_event = lambda *args: None
        rows = [{"request_id": "approved-request", "kind": "integration",
                 "snapshot_fingerprint": "revision-a", "paths": "[]"}]
        with patch.object(self.module, "_coord_build_requests_by_status", return_value=rows), \
             patch.object(self.module, "read_json_safe", return_value=({}, "")):
            self.loop.reconcile_queued_builds()
            self.loop.reconcile_queued_builds()
        self.assertEqual(self.loop.pending_game_build_request_ids, ["approved-request"])
        self.assertEqual(self.loop.game_build_requests["approved-request"], "queued")

    def test_durable_queue_does_not_supersede_distinct_revisions(self) -> None:
        self.loop.game_build_pending_snapshot = ""
        self.loop.game_build_active_snapshot = ""
        self.loop.record_runtime_event = lambda *args: None
        rows = [{"request_id": "first", "snapshot_fingerprint": "revision-a"},
                {"request_id": "second", "snapshot_fingerprint": "revision-b"}]
        with patch.object(self.module, "_coord_build_requests_by_status", return_value=rows), \
             patch.object(self.module, "read_json_safe", return_value=({}, "")):
            self.loop.reconcile_queued_builds()
        self.assertEqual(self.loop.pending_game_build_request_ids, ["first"])
        self.assertNotIn("second", self.loop.game_build_requests)

    def test_submission_rejects_unapproved_request(self) -> None:
        class Store:
            def __init__(self):
                self.conn = sqlite3.connect(":memory:")
                self.conn.row_factory = sqlite3.Row
                self.conn.execute("CREATE TABLE build_requests (request_id TEXT, status TEXT)")
                self.conn.execute("INSERT INTO build_requests VALUES ('r', 'proposed')")
                self.conn.commit()
            def close(self):
                self.conn.close()
            def require_agent(self, agent):
                pass
        with patch.object(self.module, "_coord_store", return_value=Store()):
            accepted, reason = self.module.persist_agent_build_submission("r", "agent")
        self.assertFalse(accepted)
        self.assertIn("proposed", reason)

    def test_approved_submission_is_durable_and_idempotent(self) -> None:
        connection = sqlite3.connect(":memory:")
        connection.row_factory = sqlite3.Row
        connection.execute(
            "CREATE TABLE build_requests (request_id TEXT, status TEXT, "
            "kind TEXT, wait_reason TEXT, updated_utc TEXT)")
        connection.execute("INSERT INTO build_requests VALUES ('r','approved','integration','','')")
        connection.commit()

        class Store:
            conn = connection
            def require_agent(self, agent):
                pass
            def event(self, *args, **kwargs):
                pass
            def close(self):
                pass

        with patch.object(self.module, "_coord_store", return_value=Store()):
            self.assertTrue(self.module.persist_agent_build_submission("r", "agent")[0])
            self.assertTrue(self.module.persist_agent_build_submission("r", "agent")[0])
        self.assertEqual(connection.execute(
            "SELECT status FROM build_requests WHERE request_id='r'").fetchone()[0], "queued")
        connection.close()

    def test_fresh_heartbeat_prevents_duplicate_daemon_start(self) -> None:
        current = {"daemon_pid": 123, "loop_heartbeat_utc": self.module.utc_now()}
        with patch.object(self.module, "read_current_run", return_value=current), \
             patch.object(self.module, "request_daemon_status", return_value=None), \
             patch.object(self.module, "start_watchdog_detached") as start:
            ready, _ = self.module.ensure_running("test", 60, "headless")
        self.assertIsNone(ready)
        start.assert_not_called()

    def test_watcher_restart_respects_disabled_behavior(self) -> None:
        with patch.object(self.module, "read_current_run", return_value={"run_alive": True}), \
             patch("dev_loop.watcher_behavior.allow_restart_while_game_running", return_value=False), \
             patch.object(self.module, "start_watchdog_detached") as start:
            ok, detail = self.module.restart_verified_watcher("test", 1, "visible")
        self.assertFalse(ok)
        self.assertIn("disabled", detail)
        start.assert_not_called()

    def test_handoff_refuses_unverified_client(self) -> None:
        process = type("Process", (), {"pid": 123, "poll": lambda self: None})()
        self.loop.processes = [process]
        self.loop.client_instances = {
            "client-01": {"pid": 123, "process": process,
                          "executable": str(ROOT / "build" / "game.exe")}}
        self.loop.preserve_clients_on_shutdown = False
        with patch("dev_loop.parallel_test_runs._process_identity", return_value={}), \
             patch("dev_loop.client_handoff.write_handoff") as write:
            ok, _ = self.loop.prepare_client_handoff()
        self.assertFalse(ok)
        self.assertFalse(self.loop.preserve_clients_on_shutdown)
        write.assert_not_called()

    def test_new_revision_supersedes_older_pending_requests(self) -> None:
        self.loop.queue_game_dll_request("old-1", revision=5)
        self.loop.queue_game_dll_request("old-2", revision=5)
        self.loop.queue_game_dll_request("new", revision=6)
        self.assertEqual(self.loop.pending_game_build_request_ids, ["new"])
        self.assertEqual(self.loop.game_build_requests["old-1"], "superseded")
        self.assertEqual(self.loop.game_build_requests["old-2"], "superseded")
        self.assertEqual(self.loop.game_build_superseded, 2)
        self.assertEqual(self.loop.game_build_desired_revision, "6")

    def test_active_revision_attaches_without_new_pending_build(self) -> None:
        self.loop.game_build_worker = object()
        self.loop.game_build_active_revision = "5"
        self.assertTrue(self.loop.queue_game_dll_request("active", revision=5))
        self.assertEqual(self.loop.pending_game_build_request_ids, [])
        self.assertEqual(self.loop.active_game_build_request_ids, ["active"])
        self.assertEqual(self.loop.game_build_requests["active"], "building")

    def test_failed_revision_is_blocked_until_forced(self) -> None:
        self.loop.game_build_failed_revision = "5"
        self.assertFalse(self.loop.queue_game_dll_request("same", revision=5))
        self.assertEqual(self.loop.game_build_requests["same"], "blocked")
        self.assertTrue(self.loop.queue_game_dll_request(
            "retry", revision=5, force=True))
        self.assertEqual(self.loop.pending_game_build_request_ids, ["retry"])

    def test_changed_revision_is_allowed_after_failure(self) -> None:
        self.loop.game_build_failed_revision = "5"
        self.assertTrue(self.loop.queue_game_dll_request("next", revision=6))
        self.assertEqual(self.loop.game_build_pending_revision, "6")

    def test_resource_admission_waits_for_two_healthy_samples(self) -> None:
        release = threading.Event()
        sampled_pressure = threading.Event()

        def sample() -> dict:
            if not release.is_set():
                sampled_pressure.set()
                return {"cpu_percent": 95, "available_ram_mb": 4096}
            return {"cpu_percent": 45, "available_ram_mb": 4096}

        admission = self.module.BuildResourceAdmission(
            sampler=sample, interval_seconds=0.01)
        try:
            admission.start()
            self.assertTrue(sampled_pressure.wait(0.5))
            self.assertFalse(admission.ready)
            release.set()
            self.assertTrue(admission._ready.wait(0.5))
            self.assertTrue(admission.snapshot()["ready"])
            self.assertGreaterEqual(admission.snapshot()["healthy_samples"], 2)
        finally:
            admission.stop()

    def test_resource_queued_state_is_saved_after_releasing_loop_lock(self) -> None:
        class PressuredAdmission:
            ready = False

            @staticmethod
            def snapshot() -> dict:
                return {"cpu_percent": 95.0, "available_ram_mb": 512.0,
                        "reason": "resource_pressure"}

        self.loop.build_resource_admission = PressuredAdmission()
        self.loop.build_worker = None
        self.loop.active_build_generation = None
        self.loop.active_batch = None
        self.loop.game_build_status = "idle"
        self.loop.last_message = ""
        self.loop.pending_game_build_request_ids = ["pressure-request"]
        self.loop.game_build_request_meta["pressure-request"] = {
            "request_id": "pressure-request", "agent": "test-agent"}
        saved_status = []

        def save_state(status: str) -> None:
            self.assertTrue(self.loop.lock.acquire(blocking=False),
                            "state saving must not run under the loop lock")
            self.loop.lock.release()
            saved_status.append(status)

        self.loop.save_state = save_state
        with patch.object(self.module, "_coord_build_update") as update:
            self.loop.start_game_build_worker()

        self.assertEqual(self.loop.game_build_status, "queued")
        self.assertEqual(saved_status, ["game_build_waiting_for_resources"])
        update.assert_called_once()
        self.assertIsNone(self.loop.game_build_worker)

    def test_queued_request_starts_once_after_resource_admission_recovers(self) -> None:
        class Admission:
            ready = False

            @staticmethod
            def snapshot() -> dict:
                return {"cpu_percent": 45.0, "available_ram_mb": 4096.0,
                        "reason": "ready"}

        admission = Admission()
        self.loop.build_resource_admission = admission
        self.loop.build_worker = None
        self.loop.active_build_generation = None
        self.loop.active_batch = None
        self.loop.game_build_status = "idle"
        self.loop.last_message = ""
        self.loop.pending_game_build_request_ids = ["admitted-request"]
        self.loop.game_build_request_meta["admitted-request"] = {
            "request_id": "admitted-request", "agent": "test-agent"}
        started = []
        saved_status = []

        def run_worker(request_ids: list[str], source_generation: int) -> None:
            started.append((request_ids, source_generation))

        def save_state(status: str) -> None:
            self.assertTrue(self.loop.lock.acquire(blocking=False),
                            "state saving must not run under the loop lock")
            self.loop.lock.release()
            saved_status.append(status)

        self.loop._run_game_build_worker = run_worker
        self.loop.save_state = save_state
        with patch.object(self.module, "_coord_build_update") as update:
            self.loop.start_game_build_worker()
            self.assertEqual(self.loop.game_build_status, "queued")
            self.assertIsNone(self.loop.game_build_worker)

            admission.ready = True
            self.loop.start_game_build_worker()
            worker = self.loop.game_build_worker
            self.loop.start_game_build_worker()
            worker.join(timeout=1.0)

        self.assertFalse(worker.is_alive())
        self.assertEqual(started, [(["admitted-request"], 5)])
        self.assertEqual(saved_status, ["game_build_waiting_for_resources",
                                       "game_building"])
        self.assertEqual(self.loop.game_build_status, "building")
        self.assertEqual(update.call_count, 2)


if __name__ == "__main__":
    unittest.main()
