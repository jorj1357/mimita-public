"""Regression tests for durable build request tracking and orphan recovery."""

from __future__ import annotations

import importlib.util
import json
import os
import sqlite3
import subprocess
import sys
import tempfile
import threading
import time
import unittest
from pathlib import Path
from queue import Queue
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))
if str(ROOT / "devscripts") not in sys.path:
    sys.path.insert(0, str(ROOT / "devscripts"))


def load_dev_loop():
    spec = importlib.util.spec_from_file_location(
        "mimita_dev_loop_request_recovery", ROOT / "devscripts" / "dev-loop.py")
    module = importlib.util.module_from_spec(spec)
    assert spec.loader is not None
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    return module


def make_loop(module):
    loop = module.DevLoop.__new__(module.DevLoop)
    loop.lock = threading.Lock()
    loop.generation = 5
    loop.game_build_worker = None
    loop.active_game_build_request_ids = []
    loop.pending_game_build_request_ids = []
    loop.game_build_requests = {}
    loop.game_build_request_meta = {}
    loop.game_build_request_revisions = {}
    loop.game_build_request_snapshots = {}
    loop.game_build_pending_revision = ""
    loop.game_build_active_revision = ""
    loop.game_build_pending_snapshot = ""
    loop.game_build_active_snapshot = ""
    loop.game_build_desired_revision = ""
    loop.game_build_failed_revision = ""
    loop.game_build_failed_signature = ""
    loop.game_build_retry_counts = {}
    loop.game_build_superseded = 0
    loop.game_build_detail = ""
    loop.game_build_status = "idle"
    loop.game_build_started_utc = None
    loop.game_build_source_generation = None
    loop.game_build_generation = None
    loop.last_game_build_result = ""
    loop.last_game_build_duration_seconds = None
    loop.game_build_completions = Queue()
    loop.game_build_request_details = {}
    loop.game_build_active_attempt_id = ""
    loop.adopted_game_build_attempts = {}
    loop.durable_storage_unavailable = False
    loop.state_write_failures = 0
    loop.state_write_last_error = ""
    loop._storage_blocked_reported = False
    loop._last_state_write_error_event = 0.0
    loop.active_batch = None
    loop.build_worker = None
    loop.active_build_generation = None
    loop.build_resource_admission = None
    loop.events_path = ""
    loop.last_message = ""
    loop.record_runtime_event = lambda *args, **kwargs: None
    return loop


class OrphanRecoveryTests(unittest.TestCase):
    def setUp(self) -> None:
        self.module = load_dev_loop()
        self.loop = make_loop(self.module)
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        (self.root / ".dev" / "build-timings").mkdir(parents=True)
        (self.root / "build" / "game" / "agents").mkdir(parents=True)
        self.base_progress = self.root / "build" / "game" / "progress.json"
        self.current = self.root / "build" / "game" / "current.json"
        self.last_attempt = self.root / "build" / "game" / "last-attempt.json"
        self.rows = {}
        self.updates = []

        def update_request(request, status, **fields):
            request_id = str(request.get("request_id") or "")
            row = self.rows.setdefault(request_id, {"request_id": request_id})
            row["status"] = status
            row["wait_reason"] = str(fields.get("wait_reason") or "")
            if fields.get("build_attempt_id"):
                row["build_attempt_id"] = str(fields["build_attempt_id"])
            if fields.get("generation"):
                row["generation"] = int(fields["generation"])
            self.updates.append((request_id, status, dict(fields)))
            return True

        self.update_request = update_request

    def tearDown(self) -> None:
        self.temp.cleanup()

    def write_attempt_progress(self, attempt_id: str, request_ids: list[str],
                               *, status: str = "running",
                               heartbeat_age_s: float = 0.0) -> dict:
        from datetime import datetime, timezone, timedelta
        started = "2026-12-20T00:00:00.000000Z"
        heartbeat = (datetime.now(timezone.utc) -
                     timedelta(seconds=heartbeat_age_s)).isoformat(
                         timespec="milliseconds").replace("+00:00", "Z")
        progress = {
            "status": status,
            "phase": "compile",
            "build_attempt_id": attempt_id,
            "request_ids": request_ids,
            "revision": "revision-a",
            "worker_pid": 4242,
            "worker_executable": sys.executable,
            "worker_process_started_utc": started,
            "heartbeat_utc": heartbeat,
            "updated_utc": heartbeat,
            "elapsed_s": 10.0,
            "compiled": 1,
            "completed": 1,
            "total": 10,
        }
        self.base_progress.write_text(json.dumps(progress), encoding="utf-8")
        context = self.root / ".dev" / "build-timings" / (
            f"{attempt_id}.context.json")
        context.write_text(json.dumps({
            "build_attempt_id": attempt_id,
            "request_ids": request_ids,
            "revision": "revision-a",
        }), encoding="utf-8")
        return progress

    def process_row(self, attempt_id: str, *, started: str = "2026-12-20T00:00:00.000000Z"):
        script = str((self.root / "devscripts" / "game_build_worker.py").resolve())
        return {
            "pid": 4242,
            "executable": sys.executable,
            "command_line": f'"{sys.executable}" "{script}" '
                            f'--attempt-context "{attempt_id}.context.json"',
            "process_started_utc": started,
        }

    def reconcile(self, process_rows):
        with mock.patch.object(self.module, "ROOT", self.root), \
             mock.patch.object(self.module, "_coord_build_requests_by_status",
                               side_effect=lambda status, strict=False: (
                                   list(self.rows.values())
                                   if status == "building" else [])), \
             mock.patch.object(self.module, "_coord_build_request",
                               side_effect=lambda rid: dict(self.rows.get(rid) or {})), \
             mock.patch.object(self.module, "_coord_build_update",
                               side_effect=self.update_request), \
             mock.patch.object(self.module, "_publish_agent_pointers"), \
             mock.patch("devscripts.process_identity.windows_process_inventory",
                        return_value=process_rows):
            self.loop.reconcile_queued_builds()

    def poll(self, process_rows):
        with mock.patch.object(self.module, "ROOT", self.root), \
             mock.patch.object(self.module, "_coord_build_request",
                               side_effect=lambda rid: dict(self.rows.get(rid) or {})), \
             mock.patch.object(self.module, "_coord_build_update",
                               side_effect=self.update_request), \
             mock.patch.object(self.module, "_publish_agent_pointers"), \
             mock.patch("devscripts.process_identity.windows_process_inventory",
                        return_value=process_rows):
            self.loop.poll_adopted_game_attempts()

    def test_verified_fresh_orphan_is_adopted_without_duplicate_build(self) -> None:
        attempt_id = "game-dll-20261220T200000000000Z-abc123"
        self.rows["request-1"] = {
            "request_id": "request-1", "agent": "agent-a",
            "status": "building", "build_attempt_id": attempt_id,
            "kind": "integration", "wait_reason": "",
        }
        self.write_attempt_progress(attempt_id, ["request-1"])
        self.reconcile([self.process_row(attempt_id)])
        record = self.loop.adopted_game_build_attempts.get(attempt_id)
        self.assertIsNotNone(record)
        self.assertEqual(record["status"], "adopted")
        self.assertEqual(record["pid"], 4242)
        self.assertEqual(self.rows["request-1"]["status"], "building")
        self.assertEqual(self.rows["request-1"]["wait_reason"],
                         "recovering_adopted_worker")
        self.assertEqual(self.rows["request-1"]["build_attempt_id"], attempt_id)
        self.loop.pending_game_build_request_ids = ["request-2"]
        self.loop.game_build_request_meta["request-2"] = {
            "request_id": "request-2", "agent": "agent-b"}
        with mock.patch.object(self.module, "ROOT", self.root), \
             mock.patch.object(self.module, "_coord_build_update"), \
             mock.patch.object(self.module, "_coord_build_request", return_value={}):
            self.loop.start_game_build_worker()
        self.assertIsNone(self.loop.game_build_worker)
        self.assertEqual(self.loop.pending_game_build_request_ids, ["request-2"])

    def test_identity_mismatch_is_preserved_and_never_stopped_or_adopted(self) -> None:
        attempt_id = "game-dll-20261220T200000000000Z-mismatch"
        self.rows["request-1"] = {
            "request_id": "request-1", "agent": "agent-a",
            "status": "building", "build_attempt_id": attempt_id,
        }
        self.write_attempt_progress(attempt_id, ["request-1"], heartbeat_age_s=500)
        self.reconcile([self.process_row(
            attempt_id, started="2026-12-20T00:00:01.000000Z")])
        record = self.loop.adopted_game_build_attempts.get(attempt_id)
        self.assertIsNotNone(record)
        self.assertEqual(record["status"], "identity_unverified")
        self.assertIn("worker_creation_time_mismatch", record["reason"])
        self.assertIn("worker_creation_time_mismatch",
                      self.rows["request-1"]["wait_reason"])
        with mock.patch.object(self.loop, "_stop_verified_recovered_worker") as stop:
            self.poll([self.process_row(
                attempt_id, started="2026-12-20T00:00:01.000000Z")])
        stop.assert_not_called()

    def test_dead_orphan_with_published_terminal_result_links_request(self) -> None:
        attempt_id = "game-dll-20261220T200000000000Z-published"
        self.rows["request-1"] = {
            "request_id": "request-1", "agent": "agent-a",
            "status": "building", "build_attempt_id": attempt_id,
        }
        self.write_attempt_progress(attempt_id, ["request-1"])
        self.last_attempt.write_text(json.dumps({
            "build_attempt_id": attempt_id,
            "status": "ok",
            "no_op": False,
            "generation": 777,
            "revision": "revision-a",
            "dll": "build/game/generation-777/game-g777.dll",
            "code_hash": "abc123",
        }), encoding="utf-8")
        self.reconcile([])
        self.assertEqual(self.rows["request-1"]["status"], "published")
        self.assertEqual(self.rows["request-1"]["generation"], 777)
        self.assertEqual(self.rows["request-1"]["build_attempt_id"], attempt_id)
        self.assertNotIn(attempt_id, self.loop.adopted_game_build_attempts)

    def test_dead_orphan_without_terminal_result_fails_with_attempt_id(self) -> None:
        attempt_id = "game-dll-20261220T200000000000Z-dead"
        self.rows["request-1"] = {
            "request_id": "request-1", "agent": "agent-a",
            "status": "building", "build_attempt_id": attempt_id,
        }
        self.write_attempt_progress(attempt_id, ["request-1"])
        self.reconcile([])
        self.assertEqual(self.rows["request-1"]["status"], "failed")
        self.assertEqual(self.rows["request-1"]["build_attempt_id"], attempt_id)
        self.assertIn("orphaned build worker exited",
                      self.rows["request-1"]["wait_reason"])

    def test_stale_verified_worker_is_stopped_only_after_verification(self) -> None:
        attempt_id = "game-dll-20261220T200000000000Z-stale"
        self.rows["request-1"] = {
            "request_id": "request-1", "agent": "agent-a",
            "status": "building", "build_attempt_id": attempt_id,
        }
        self.write_attempt_progress(attempt_id, ["request-1"],
                                    heartbeat_age_s=500)
        self.reconcile([self.process_row(attempt_id)])
        self.assertEqual(
            self.loop.adopted_game_build_attempts[attempt_id]["status"],
            "adopted_stale")
        with mock.patch.object(self.loop, "_stop_verified_recovered_worker",
                               return_value=(True, "stopped")) as stop:
            self.poll([self.process_row(attempt_id)])
        stop.assert_called_once_with(attempt_id)

    def test_controlled_test_daemon_killed_mid_build_adopts_live_worker(self) -> None:
        attempt_id = "game-dll-20261220T210000000000Z-testdaemon"
        daemon_script = r'''
import json, subprocess, sys, time
from datetime import datetime, timezone
from devscripts.process_identity import windows_process_inventory
python, script_path, attempt_id, progress_path, ready_path = sys.argv[1:6]
worker = subprocess.Popen([
    python, "-c",
    "import time\ntime.sleep(60)\n",
    script_path, attempt_id,
])
rows = windows_process_inventory(pids={worker.pid})
row = next(item for item in rows if int(item.get("pid") or 0) == worker.pid)
now = datetime.now(timezone.utc).isoformat(timespec="milliseconds").replace("+00:00", "Z")
progress = {
    "status": "running", "phase": "compile",
    "build_attempt_id": attempt_id, "request_ids": ["request-1"],
    "revision": "revision-a", "worker_pid": worker.pid,
    "worker_executable": row["executable"],
    "worker_process_started_utc": row["process_started_utc"],
    "heartbeat_utc": now, "updated_utc": now,
    "elapsed_s": 1.0, "compiled": 0, "completed": 0, "total": 1,
}
open(progress_path, "w", encoding="utf-8").write(json.dumps(progress))
open(ready_path, "w", encoding="utf-8").write("ready")
time.sleep(60)
'''
        script = self.root / "devscripts" / "game_build_worker.py"
        script.parent.mkdir(parents=True)
        daemon = subprocess.Popen(
            [sys.executable, "-c", daemon_script, sys.executable,
             str(script.resolve()), attempt_id, str(self.base_progress),
             str(self.root / "daemon-ready")],
            cwd=str(ROOT), env={**os.environ, "PYTHONPATH": str(ROOT)})
        worker_pid = 0
        try:
            deadline = time.monotonic() + 10.0
            ready = self.root / "daemon-ready"
            while time.monotonic() < deadline and not ready.exists():
                time.sleep(0.05)
            self.assertTrue(ready.exists(), "test daemon did not start worker")
            progress = json.loads(self.base_progress.read_text(encoding="utf-8"))
            worker_pid = int(progress["worker_pid"])
            self.rows["request-1"] = {
                "request_id": "request-1", "agent": "agent-a",
                "status": "building", "build_attempt_id": attempt_id,
            }
            daemon.kill()
            daemon.wait(timeout=5.0)
            self.reconcile("__real_inventory__")
            record = self.loop.adopted_game_build_attempts.get(attempt_id)
            self.assertIsNotNone(record, "live orphan worker was not adopted")
            self.assertEqual(record["status"], "adopted")
            self.assertEqual(record["pid"], worker_pid)
            self.assertEqual(
                len([value for value in
                     self.loop.adopted_game_build_attempts.values()
                     if value.get("status") == "adopted"]), 1)
            subprocess.run(["taskkill", "/F", "/PID", str(worker_pid)],
                           capture_output=True, text=True, timeout=5.0,
                           creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
            deadline = time.monotonic() + 5.0
            while time.monotonic() < deadline:
                self.poll("__real_inventory__")
                if not self.loop.adopted_game_build_attempts:
                    break
                time.sleep(0.05)
            self.assertEqual(self.rows["request-1"]["status"], "failed")
            self.assertEqual(self.rows["request-1"]["build_attempt_id"], attempt_id)
        finally:
            if daemon.poll() is None:
                daemon.kill()
                daemon.wait(timeout=5.0)
            if worker_pid:
                subprocess.run(["taskkill", "/F", "/PID", str(worker_pid)],
                               capture_output=True, text=True, timeout=5.0,
                               creationflags=getattr(
                                   subprocess, "CREATE_NO_WINDOW", 0))

    # Override wrappers to optionally use the real process inventory.
    def _real_process_rows(self, value):
        return value

    def run(self, result=None):
        original_reconcile = self.reconcile
        original_poll = self.poll

        def reconcile_wrapper(process_rows):
            if process_rows == "__real_inventory__":
                with mock.patch.object(self.module, "ROOT", self.root), \
                     mock.patch.object(self.module, "_coord_build_requests_by_status",
                                       side_effect=lambda status, strict=False: (
                                           list(self.rows.values())
                                           if status == "building" else [])), \
                     mock.patch.object(self.module, "_coord_build_request",
                                       side_effect=lambda rid: dict(
                                           self.rows.get(rid) or {})), \
                     mock.patch.object(self.module, "_coord_build_update",
                                       side_effect=self.update_request), \
                     mock.patch.object(self.module, "_publish_agent_pointers"):
                    self.loop.reconcile_queued_builds()
            else:
                original_reconcile(process_rows)

        def poll_wrapper(process_rows):
            if process_rows == "__real_inventory__":
                with mock.patch.object(self.module, "ROOT", self.root), \
                     mock.patch.object(self.module, "_coord_build_request",
                                       side_effect=lambda rid: dict(
                                           self.rows.get(rid) or {})), \
                     mock.patch.object(self.module, "_coord_build_update",
                                       side_effect=self.update_request), \
                     mock.patch.object(self.module, "_publish_agent_pointers"):
                    self.loop.poll_adopted_game_attempts()
            else:
                original_poll(process_rows)

        self.reconcile = reconcile_wrapper
        self.poll = poll_wrapper
        try:
            return super().run(result)
        finally:
            self.reconcile = original_reconcile
            self.poll = original_poll


class RequestStorageAndAttemptTests(unittest.TestCase):
    def setUp(self) -> None:
        self.module = load_dev_loop()
        self.loop = make_loop(self.module)

    def test_state_write_failures_report_and_block_new_admission(self) -> None:
        with mock.patch.object(self.module, "write_json",
                               side_effect=PermissionError("locked")) as write:
            for _ in range(3):
                self.loop.save_state("test", snapshot={"status": "test"})
        self.assertEqual(write.call_count, 3)
        self.assertEqual(self.loop.state_write_failures, 3)
        self.assertTrue(self.loop.durable_storage_unavailable)
        self.assertIn("PermissionError", self.loop.state_write_last_error)
        self.loop.pending_game_build_request_ids = ["request-1"]
        self.loop.game_build_request_meta["request-1"] = {
            "request_id": "request-1", "agent": "agent-a"}
        with mock.patch.object(self.loop, "_coord_update_request") as update, \
             mock.patch.object(self.loop, "save_state"):
            self.loop.start_game_build_worker()
        self.assertIsNone(self.loop.game_build_worker)
        self.assertEqual(self.loop.game_build_status, "blocked_storage")
        update.assert_called_once()
        self.assertIn("durable_state_unavailable",
                      str(update.call_args.kwargs))

    def test_successful_state_write_recovers_admission(self) -> None:
        self.loop.durable_storage_unavailable = True
        self.loop.state_write_failures = 3
        self.loop.state_write_last_error = "PermissionError: locked"
        with mock.patch.object(self.module, "write_json"), \
             mock.patch.object(self.loop, "_write_manifest"):
            self.loop.save_state("ok", snapshot={"status": "ok"})
        self.assertFalse(self.loop.durable_storage_unavailable)
        self.assertEqual(self.loop.state_write_failures, 0)

        class ReadyAdmission:
            ready = True

            @staticmethod
            def snapshot():
                return {"cpu_percent": 10, "available_ram_mb": 4096,
                        "reason": "ready"}

        self.loop.build_resource_admission = ReadyAdmission()
        self.loop.pending_game_build_request_ids = ["request-1"]
        self.loop.game_build_request_meta["request-1"] = {
            "request_id": "request-1", "agent": "agent-a"}
        self.loop._run_game_build_worker = lambda *args: None
        with mock.patch.object(self.module, "new_game_build_attempt_id",
                               return_value="attempt-admitted"), \
             mock.patch.object(self.loop, "save_state"), \
             mock.patch.object(self.loop, "_coord_update_request") as update:
            self.loop.start_game_build_worker()
            thread = self.loop.game_build_worker
            self.assertIsNotNone(thread)
            thread.join(timeout=1.0)
        self.assertEqual(self.loop.game_build_active_attempt_id, "attempt-admitted")
        update.assert_called_once()
        self.assertEqual(update.call_args.kwargs.get("build_attempt_id"),
                         "attempt-admitted")

    def test_resource_wait_budget_admits_single_degraded_job(self) -> None:
        class PressuredAdmission:
            ready = False

            @staticmethod
            def snapshot() -> dict:
                return {"cpu_percent": 95.0, "available_ram_mb": 1400.0,
                        "paging_pressure": False, "reason": "resource_pressure"}

        loop = self.loop
        loop.build_resource_admission = PressuredAdmission()
        loop.pending_game_build_request_ids = ["request-1"]
        loop.game_build_request_meta["request-1"] = {
            "request_id": "request-1", "agent": "agent-a"}
        loop._resource_wait_started_monotonic = time.monotonic() - 61.0
        loop._run_game_build_worker = lambda *args: None
        events = []
        loop.record_runtime_event = lambda event, fields, reason: events.append(
            (event, fields, reason))
        with mock.patch.object(self.module, "new_game_build_attempt_id",
                               return_value="attempt-degraded"), \
             mock.patch.object(loop, "save_state"), \
             mock.patch.object(loop, "_coord_update_request") as update:
            loop.start_game_build_worker()
            thread = loop.game_build_worker
            self.assertIsNotNone(thread)
            thread.join(timeout=1.0)
        self.assertEqual(loop.game_build_active_attempt_id, "attempt-degraded")
        update.assert_called_once()
        self.assertEqual(update.call_args.kwargs.get("build_attempt_id"),
                         "attempt-degraded")
        event_names = [name for name, _fields, _reason in events]
        self.assertIn("dev-loop.build.resource-wait-expired", event_names)
        expired = next(fields for name, fields, _reason in events
                       if name == "dev-loop.build.resource-wait-expired")
        self.assertEqual(expired.get("admission"), "single_job_degraded")

    def test_failed_attempt_propagates_to_late_attached_request(self) -> None:
        loop = self.loop
        loop.active_game_build_request_ids = ["late-request"]
        loop.game_build_active_revision = "5"
        loop.game_build_active_snapshot = ""
        loop.game_build_worker = object()
        loop.game_build_active_attempt_id = "attempt-failed"
        loop.finish_batch_target = lambda *args, **kwargs: None
        loop._retry_transient_game_build = lambda *args, **kwargs: None
        loop.save_state = lambda *args, **kwargs: None
        loop.record_runtime_event = lambda *args, **kwargs: None
        brains = {
            "initial-request": {"request_id": "initial-request",
                                "agent": "agent-a", "status": "building"},
            "late-request": {"request_id": "late-request",
                             "agent": "agent-b", "status": "building"},
        }
        calls = []
        with mock.patch.object(self.module, "_coord_build_request",
                               side_effect=lambda rid: dict(brains.get(rid) or {})), \
             mock.patch.object(self.module, "_coord_build_update",
                               side_effect=lambda request, status, **fields: calls.append(
                                   (request["request_id"], status, fields)) or True):
            loop.game_build_completions.put({
                "success": False, "error": "compile failed",
                "build_attempt_id": "attempt-failed",
                "request_ids": ["initial-request"],
                "source_generation": 5,
            })
            loop.drain_game_build_completions()
        by_id = {request_id: (status, fields) for request_id, status, fields
                 in calls}
        for request_id in ("initial-request", "late-request"):
            status, fields = by_id[request_id]
            self.assertEqual(status, "failed")
            self.assertEqual(fields.get("build_attempt_id"), "attempt-failed")
            self.assertIn("compile failed", fields.get("wait_reason", ""))

    def test_persist_submission_uses_request_owner_not_caller_identity(self) -> None:
        connection = sqlite3.connect(":memory:")
        connection.row_factory = sqlite3.Row
        connection.execute(
            "CREATE TABLE build_requests (request_id TEXT, agent TEXT, status TEXT, "
            "kind TEXT, overlay_paths TEXT, base_generation INTEGER, "
            "build_attempt_id TEXT, updated_utc TEXT, wait_reason TEXT)")
        connection.execute(
            "INSERT INTO build_requests VALUES ('r1','owner-a','approved',"
            "'integration','[]',0,'','','')")
        connection.commit()

        class Store:
            conn = connection

            def __init__(self):
                self.require_agent = mock.Mock()
                self.event = mock.Mock()

            def close(self):
                pass

        store = Store()
        with mock.patch.object(self.module, "_coord_store", return_value=store):
            accepted, reason = self.module.persist_agent_build_submission(
                "r1", "agent-b")
        self.assertTrue(accepted)
        self.assertIn("durably queued", reason)
        store.require_agent.assert_called_once_with("owner-a")
        self.assertEqual(connection.execute(
            "SELECT status FROM build_requests WHERE request_id='r1'"
        ).fetchone()[0], "queued")
        connection.execute(
            "UPDATE build_requests SET status='building' WHERE request_id='r1'")
        connection.commit()
        store2 = Store()
        store2.conn = connection
        with mock.patch.object(self.module, "_coord_store", return_value=store2):
            accepted, reason = self.module.persist_agent_build_submission(
                "r1", "agent-c")
        self.assertTrue(accepted)
        self.assertIn("already building", reason)
        connection.close()

    def test_coord_store_persists_build_attempt_id(self) -> None:
        from devscripts.agent_coord import CoordStore
        with tempfile.TemporaryDirectory(dir=ROOT / ".dev",
                                         prefix="test-build-store-") as temp:
            store = CoordStore(root=Path(temp), publish_docs=False)
            try:
                store.begin("agent-a", task="test")
                created = store.build_request("agent-a", paths=["AGENTS.md"])
                store.build_update("agent-a", created["request"], "building",
                                   build_attempt_id="attempt-linked")
                rows = store.build_list()
                self.assertEqual(rows[0]["build_attempt_id"], "attempt-linked")
                lifecycle = store.build_request_lifecycle([created["request"]])
                self.assertEqual(lifecycle[0]["build_attempt_id"],
                                 "attempt-linked")
                event = store.conn.execute(
                    "SELECT fields FROM events WHERE event='coord.build.updated' "
                    "ORDER BY rowid DESC LIMIT 1").fetchone()
                self.assertEqual(json.loads(event[0]).get("build_attempt_id"),
                                 "attempt-linked")
            finally:
                store.close()

    def test_lost_notification_is_recovered_once_and_two_agents_coalesce(self) -> None:
        from devscripts.agent_coord import CoordStore
        with tempfile.TemporaryDirectory(dir=ROOT / ".dev",
                                         prefix="test-lost-notify-") as temp:
            store_root = Path(temp)
            store = CoordStore(root=store_root, publish_docs=False,
                               repo_root=ROOT)
            try:
                store.begin("agent-a", task="request build")
                store.begin("agent-b", task="request same build")
                first = store.build_request(
                    "agent-a", paths=["devscripts/dev-loop.py"],
                    snapshot_fingerprint="revision-shared",
                    snapshot_source="test")
                approval = store.build_auto_approve(
                    "agent-a", first["request"], max_cpu=100.0,
                    min_ram_mb=0.0)
                self.assertTrue(approval["applied"])
                duplicate = store.build_request(
                    "agent-b", paths=["devscripts/dev-loop.py"],
                    snapshot_fingerprint="revision-shared",
                    snapshot_source="test")
                self.assertTrue(duplicate.get("duplicate"))
                self.assertEqual(duplicate["request"], first["request"])
                self.assertEqual(len(store.build_list()), 1)
            finally:
                store.close()

            with tempfile.TemporaryDirectory() as checkout_temp:
                checkout = Path(checkout_temp)
                (checkout / "build" / "game").mkdir(parents=True)
                (checkout / "build" / "game" / "current.json").write_text(
                    "{}", encoding="utf-8")
                loop = make_loop(self.module)
                with mock.patch.object(self.module, "ROOT", checkout), \
                     mock.patch.object(
                         self.module, "_coord_store",
                         side_effect=lambda: CoordStore(
                             root=store_root, publish_docs=False,
                             repo_root=ROOT)):
                    accepted, reason = self.module.persist_agent_build_submission(
                        first["request"], "agent-b")
                    self.assertTrue(accepted, reason)
                    loop.reconcile_queued_builds()
                    loop.reconcile_queued_builds()
                self.assertEqual(loop.pending_game_build_request_ids,
                                 [first["request"]])
                self.assertEqual(
                    loop.game_build_requests.get(first["request"]), "queued")

    def test_stale_building_request_is_not_silently_superseded(self) -> None:
        from devscripts.agent_coord import CoordStore
        with tempfile.TemporaryDirectory(dir=ROOT / ".dev",
                                         prefix="test-building-stale-") as temp:
            store = CoordStore(root=Path(temp), publish_docs=False,
                               repo_root=ROOT)
            try:
                store.begin("agent-a", task="build")
                store.begin("agent-b", task="build")
                first = store.build_request(
                    "agent-a", paths=["AGENTS.md"],
                    snapshot_fingerprint="revision-a",
                    snapshot_source="test")
                store.build_auto_approve(
                    "agent-a", first["request"], max_cpu=100.0,
                    min_ram_mb=0.0)
                store.build_update(
                    "agent-a", first["request"], "building",
                    build_attempt_id="attempt-live")
                with store.conn:
                    store.conn.execute(
                        "UPDATE build_requests SET updated_utc=? WHERE request_id=?",
                        ("2026-01-01T00:00:00Z", first["request"]))
                second = store.build_request(
                    "agent-b", paths=["docs/specs/dev-loop/dashboard.md"],
                    snapshot_fingerprint="revision-b",
                    snapshot_source="test")
                policy = store.build_policy(
                    "agent-b", second["request"], max_cpu=100.0,
                    min_ram_mb=0.0, stale_minutes=30, reap_stale=True)
                self.assertEqual(policy["decision"], "wait")
                self.assertEqual(policy["reason"], "build_in_progress")
                row = next(item for item in store.build_list()
                           if item["request_id"] == first["request"])
                self.assertEqual(row["status"], "building")
                self.assertEqual(row["build_attempt_id"], "attempt-live")
            finally:
                store.close()


if __name__ == "__main__":
    unittest.main()
