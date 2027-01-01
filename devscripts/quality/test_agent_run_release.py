"""Ownership and release selection checks for R-AGENT-RUN-RELEASE-01."""

import json
import os
import sqlite3
import sys
import tempfile
import unittest
from pathlib import Path
from contextlib import closing
from types import SimpleNamespace
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
for path in (ROOT, ROOT / "devscripts"):
    if str(path) not in sys.path:
        sys.path.insert(0, str(path))

from devscripts.dev_loop import parallel_test_runs as runs


class AgentRunReleaseTests(unittest.TestCase):
    def test_active_session_is_bound_to_exact_agent(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            with closing(sqlite3.connect(root / "brain.db")) as db, db:
                db.execute("CREATE TABLE work_sessions "
                           "(agent, session_id, state, started_utc)")
                db.executemany("INSERT INTO work_sessions VALUES (?,?,?,?)", [
                    ("a", "old", "done", "1"), ("a", "new", "active", "2"),
                    ("b", "other", "active", "3")])
            with patch.dict(os.environ, {"MIMITA_COORD_ROOT": directory}):
                self.assertEqual(runs.active_owner_session("a"), "new")
                self.assertEqual(runs.active_owner_session("missing"), "")

    def test_release_selects_only_matching_unretained_runs(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            base = {"test_run_kind": "parallel_agent_test", "checkout_root": str(root),
                    "agent": "a", "owner_session": "s", "status": "online"}
            for name, changes in {
                "own": {}, "retained": {"retain_until_stopped": True},
                "other": {"agent": "b"}, "old": {"owner_session": "old"},
                "foreign": {"checkout_root": "elsewhere"},
                "human": {"owner_session": ""}, "stopped": {"status": "stopped"},
            }.items():
                path = root / "logs" / "date" / name / "run.json"
                path.parent.mkdir(parents=True)
                path.write_text(json.dumps({**base, **changes, "run_id": name}),
                                encoding="utf-8")
            with patch.object(runs, "ROOT", root):
                self.assertEqual(runs.session_run_ids("a", "s"), ["own"])
                self.assertEqual(runs.session_run_ids("a", ""), [])

    def test_stop_rejects_wrong_or_retained_session_before_process_inspection(self):
        with patch.object(runs, "_run_layout"), patch.object(
                runs, "read_run_manifest",
                return_value={"owner_session": "s", "retain_until_stopped": True}):
            with self.assertRaisesRegex(RuntimeError, "not released"):
                runs.stop_parallel_run("run", lambda _: self.fail("inspected PID"),
                                       owner_session="s")
        with patch.object(runs, "_run_layout"), patch.object(
                runs, "read_run_manifest", return_value={"owner_session": "other"}):
            with self.assertRaisesRegex(RuntimeError, "not released"):
                runs.stop_parallel_run("run", lambda _: self.fail("inspected PID"),
                                       owner_session="s")

    def test_coordinator_requests_verified_stop_for_each_released_run(self):
        from devscripts.agent_coord import CoordStore

        store = SimpleNamespace(root=(runs.ROOT / ".dev" / "agent-coord").resolve(),
                                event=lambda *args, **kwargs: None)
        completed = SimpleNamespace(stdout='{"status":"stopped"}', stderr="", returncode=0)
        with patch.object(runs, "session_run_ids", return_value=["run-a"]), patch(
                "devscripts.agent_coord.subprocess.run", return_value=completed) as invoke:
            result = CoordStore._release_session_runs(store, "a", "session-a")
        command = invoke.call_args.args[0]
        self.assertIn("--stop-test-run", command)
        self.assertIn("--stop-test-run-session", command)
        self.assertIn("session-a", command)
        self.assertEqual(result[0]["detail"]["status"], "stopped")


if __name__ == "__main__":
    unittest.main()
