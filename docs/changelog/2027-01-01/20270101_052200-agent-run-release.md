# Release agent-owned test runs when work ends

## Summary

Bind new isolated test runs to the active work session. When that session ends,
request the existing identity-checked dev-loop stop for each unretained run.
Preserve journals and report failures. Legacy or unbound runs remain untouched.

## Decision record

- Problem and evidence. Coordination work completion previously did not call the
  isolated run stop path. The user reported manually killing unused AI processes.
- Alternatives. Killing by executable name or age risks stopping human or active
  work. Asking agents to remember a manual stop leaves the original failure mode.
- Decision. Bind runs to work-session IDs and reuse the verified stop command.
  Explicit retention keeps a run alive until manually stopped.
- Falsifiable check. Ending a session selects only its bound, unretained runs.
  Wrong process identities must remain untouched and failures must be reported.
- Durable decision. [Process lifecycle](../../specs/dev-loop/process-lifecycle-and-release-events.md).

## Evidence

Four focused ownership and routing tests passed. Python compilation passed.
No live game was started or stopped for verification because the host was under
CPU pressure. Real process exit and abrupt host-session termination remain
unverified. Existing runs without a session binding are not automatically killed.

## Exact source changes

The following unified diff records verbatim before and after text with line
numbers in each hunk. Added lines have no prior text.
 
```diff
diff --git a/devscripts/agent_coord.py b/devscripts/agent_coord.py
index 3f33e58da..d94b3b160 100644
--- a/devscripts/agent_coord.py
+++ b/devscripts/agent_coord.py
@@ -6080,0 +6081 @@ class CoordStore:
+            result["run_cleanup"] = self._release_session_runs(agent, session_id)
@@ -6084,0 +6086,27 @@ class CoordStore:
+    def _release_session_runs(self, agent: str, session_id: str) -> list[dict]:
+        """R-AGENT-RUN-RELEASE-01: release only runs bound to this work session."""
+        if self.root != (ROOT / ".dev" / "agent-coord").resolve():
+            return []
+        from devscripts.dev_loop.parallel_test_runs import session_run_ids
+
+        results = []
+        for run_id in session_run_ids(agent, session_id):
+            try:
+                completed = subprocess.run(
+                    [sys.executable, str(ROOT / "devscripts" / "dev-loop.py"),
+                     "--stop-test-run", run_id, "--stop-test-run-session", session_id,
+                     "--json"], cwd=ROOT, capture_output=True, text=True,
+                    timeout=120, **hidden_subprocess_kwargs())
+                try:
+                    detail = json.loads(completed.stdout)
+                except json.JSONDecodeError:
+                    detail = {"error": (completed.stderr or completed.stdout)[-1000:]}
+                results.append({"run_id": run_id, "exit_code": completed.returncode,
+                                "detail": detail})
+            except (OSError, subprocess.TimeoutExpired) as error:
+                results.append({"run_id": run_id, "error": str(error)})
+        if results:
+            self.event("coord.work.run_cleanup", agent, session=session_id,
+                       results=results)
+        return results
+
diff --git a/devscripts/dev-loop.py b/devscripts/dev-loop.py
index f8212431a..81248d58c 100644
--- a/devscripts/dev-loop.py
+++ b/devscripts/dev-loop.py
@@ -12759,0 +12760 @@ def main() -> int:
+                    retain_until_stopped=bool(args.test_retain_until_stopped),
@@ -12787,0 +12789 @@ def main() -> int:
+                # R-AGENT-RUN-RELEASE-01 checks the releasing session.
@@ -12791 +12793,2 @@ def main() -> int:
-                        pid, fresh=True, timeout_seconds=10.0))
+                        pid, fresh=True, timeout_seconds=10.0),
+                    owner_session=args.stop_test_run_session)
diff --git a/devscripts/dev_loop/cli.py b/devscripts/dev_loop/cli.py
index cef05eb16..dae559618 100644
--- a/devscripts/dev_loop/cli.py
+++ b/devscripts/dev_loop/cli.py
@@ -54,0 +55,2 @@ def create_parser() -> argparse.ArgumentParser:
+    parser.add_argument("--test-retain-until-stopped", action="store_true",
+                        help="keep an isolated run after its owning work session ends")
@@ -74,0 +77,2 @@ def create_parser() -> argparse.ArgumentParser:
+    parser.add_argument("--stop-test-run-session", default="",
+                        help="require this owner session and reject retained runs")
diff --git a/devscripts/dev_loop/parallel_test_runs.py b/devscripts/dev_loop/parallel_test_runs.py
index 4617a948b..f463bac37 100644
--- a/devscripts/dev_loop/parallel_test_runs.py
+++ b/devscripts/dev_loop/parallel_test_runs.py
@@ -7,0 +8,2 @@ never builds and never starts another dev-loop daemon.
+# R-AGENT-RUN-RELEASE-01 binds and releases session-owned runs.
+
@@ -17,0 +20 @@ import shutil
+import sqlite3
@@ -22,0 +26 @@ from collections import deque
+from contextlib import closing
@@ -46,0 +51,37 @@ _PROCESS_OUTPUT_SECRET = re.compile(
+def active_owner_session(agent: str) -> str:
+    """Read the active work session without opening or modifying the brain."""
+    if not agent:
+        return ""
+    root = Path(os.environ.get("MIMITA_COORD_ROOT") or DEV_ROOT / "agent-coord")
+    database = root / "brain.db"
+    if not database.is_file():
+        return ""
+    try:
+        with closing(sqlite3.connect(database.resolve().as_uri() + "?mode=ro",
+                                     uri=True, timeout=2.0)) as connection:
+            row = connection.execute(
+                "SELECT session_id FROM work_sessions WHERE agent=? AND state='active' "
+                "ORDER BY started_utc DESC LIMIT 1", (agent,)).fetchone()
+            return str(row[0]) if row else ""
+    except sqlite3.Error:
+        return ""
+
+
+def session_run_ids(agent: str, session_id: str) -> list[str]:
+    """Find only managed runs explicitly bound to this completed session."""
+    if not agent or not session_id:
+        return []
+    result = []
+    for path in (ROOT / "logs").glob("*/*/run.json"):
+        manifest = _read_json(path)
+        if (manifest.get("test_run_kind") == "parallel_agent_test"
+                and manifest.get("checkout_root") == str(ROOT)
+                and manifest.get("agent") == agent
+                and manifest.get("owner_session") == session_id
+                and not manifest.get("retain_until_stopped", False)
+                and manifest.get("status") in ("starting", "online", "stop_partial")
+                and manifest.get("run_id") == path.parent.name):
+            result.append(str(manifest["run_id"]))
+    return sorted(result)
+
+
@@ -739,0 +781 @@ def start_parallel_run(profile_name: str, launch_mode_id: str,
+                       retain_until_stopped: bool = False,
@@ -843,0 +886,2 @@ def start_parallel_run(profile_name: str, launch_mode_id: str,
+        "owner_session": active_owner_session(agent),
+        "retain_until_stopped": bool(retain_until_stopped),
@@ -1369 +1413 @@ def queue_parallel_command(run_id: str, client_id: str, command: str) -> dict:
-def stop_parallel_run(run_id: str, process_identity) -> dict:
+def stop_parallel_run(run_id: str, process_identity, *, owner_session: str = "") -> dict:
@@ -1371,0 +1416,3 @@ def stop_parallel_run(run_id: str, process_identity) -> dict:
+    if owner_session and (manifest.get("owner_session") != owner_session
+                          or manifest.get("retain_until_stopped", False)):
+        raise RuntimeError("test run is not released by this owner session")
@@ -1412 +1459,3 @@ def stop_parallel_run(run_id: str, process_identity) -> dict:
-                  {"stopped_pids": stopped, "failures": failures},
+                  {"stopped_pids": stopped, "failures": failures,
+                   "owner_session": owner_session},
+                  "owner work session ended" if owner_session else
diff --git a/docs/specs/dev-loop/process-lifecycle-and-release-events.md b/docs/specs/dev-loop/process-lifecycle-and-release-events.md
index 4ecbb2b5b..11d6c2802 100644
--- a/docs/specs/dev-loop/process-lifecycle-and-release-events.md
+++ b/docs/specs/dev-loop/process-lifecycle-and-release-events.md
@@ -13,0 +14,10 @@
+## Decision log
+
+- 2027-01-01, issue-8bb6ec2c4ad6, context ctx-f692d1a346f3. Automatically
+  stop managed test runs when their owning work session ends. The user reports
+  manually killing unneeded AI processes in Task Manager due to resource
+  pressure. Bind new runs to the active work session and reuse the dev-loop's
+  identity-checked stop. Age alone cannot establish disuse. Runs without a
+  verified session binding remain untouched. Verify that ending one session
+  stops only its bound runs and records failures for identity mismatches.
+
@@ -79,0 +90,15 @@ when checkout, run ID, PID, executable, and start time match.
+For isolated dev-loop test runs, bind the manifest to the active coordination
+work-session ID at launch. A completed work session requests stop for its
+bound runs through the existing dev-loop stop command. An explicit retain
+option exempts a run until explicitly stopped. A missing binding, a different
+session, or an unverifiable process identity must never authorize termination.
+Record the release reason and any stop failures in the run journal and report
+failures to the caller. A session that disappears without a recorded release
+requires review until an owner can establish its end.
+
+Rule R-AGENT-RUN-RELEASE-01 owns this binding and release. Good evidence is
+`dev-loop.parallel-run.stopped` with the owner session and verified stopped
+PIDs. A stop failure or identity mismatch must be reported and preserved for
+review. The target is zero live verified, non-retained runs after a successful
+session release.
+

--- /dev/null
+++ b/devscripts/quality/test_agent_run_release.py
@@ -0,0 +1,85 @@
+"""Ownership and release selection checks for R-AGENT-RUN-RELEASE-01."""
+
+import json
+import os
+import sqlite3
+import sys
+import tempfile
+import unittest
+from pathlib import Path
+from contextlib import closing
+from types import SimpleNamespace
+from unittest.mock import patch
+
+ROOT = Path(__file__).resolve().parents[2]
+for path in (ROOT, ROOT / "devscripts"):
+    if str(path) not in sys.path:
+        sys.path.insert(0, str(path))
+
+from devscripts.dev_loop import parallel_test_runs as runs
+
+
+class AgentRunReleaseTests(unittest.TestCase):
+    def test_active_session_is_bound_to_exact_agent(self):
+        with tempfile.TemporaryDirectory() as directory:
+            root = Path(directory)
+            with closing(sqlite3.connect(root / "brain.db")) as db, db:
+                db.execute("CREATE TABLE work_sessions "
+                           "(agent, session_id, state, started_utc)")
+                db.executemany("INSERT INTO work_sessions VALUES (?,?,?,?)", [
+                    ("a", "old", "done", "1"), ("a", "new", "active", "2"),
+                    ("b", "other", "active", "3")])
+            with patch.dict(os.environ, {"MIMITA_COORD_ROOT": directory}):
+                self.assertEqual(runs.active_owner_session("a"), "new")
+                self.assertEqual(runs.active_owner_session("missing"), "")
+
+    def test_release_selects_only_matching_unretained_runs(self):
+        with tempfile.TemporaryDirectory() as directory:
+            root = Path(directory)
+            base = {"test_run_kind": "parallel_agent_test", "checkout_root": str(root),
+                    "agent": "a", "owner_session": "s", "status": "online"}
+            for name, changes in {
+                "own": {}, "retained": {"retain_until_stopped": True},
+                "other": {"agent": "b"}, "old": {"owner_session": "old"},
+                "foreign": {"checkout_root": "elsewhere"},
+                "human": {"owner_session": ""}, "stopped": {"status": "stopped"},
+            }.items():
+                path = root / "logs" / "date" / name / "run.json"
+                path.parent.mkdir(parents=True)
+                path.write_text(json.dumps({**base, **changes, "run_id": name}),
+                                encoding="utf-8")
+            with patch.object(runs, "ROOT", root):
+                self.assertEqual(runs.session_run_ids("a", "s"), ["own"])
+                self.assertEqual(runs.session_run_ids("a", ""), [])
+
+    def test_stop_rejects_wrong_or_retained_session_before_process_inspection(self):
+        with patch.object(runs, "_run_layout"), patch.object(
+                runs, "read_run_manifest",
+                return_value={"owner_session": "s", "retain_until_stopped": True}):
+            with self.assertRaisesRegex(RuntimeError, "not released"):
+                runs.stop_parallel_run("run", lambda _: self.fail("inspected PID"),
+                                       owner_session="s")
+        with patch.object(runs, "_run_layout"), patch.object(
+                runs, "read_run_manifest", return_value={"owner_session": "other"}):
+            with self.assertRaisesRegex(RuntimeError, "not released"):
+                runs.stop_parallel_run("run", lambda _: self.fail("inspected PID"),
+                                       owner_session="s")
+
+    def test_coordinator_requests_verified_stop_for_each_released_run(self):
+        from devscripts.agent_coord import CoordStore
+
+        store = SimpleNamespace(root=(runs.ROOT / ".dev" / "agent-coord").resolve(),
+                                event=lambda *args, **kwargs: None)
+        completed = SimpleNamespace(stdout='{"status":"stopped"}', stderr="", returncode=0)
+        with patch.object(runs, "session_run_ids", return_value=["run-a"]), patch(
+                "devscripts.agent_coord.subprocess.run", return_value=completed) as invoke:
+            result = CoordStore._release_session_runs(store, "a", "session-a")
+        command = invoke.call_args.args[0]
+        self.assertIn("--stop-test-run", command)
+        self.assertIn("--stop-test-run-session", command)
+        self.assertIn("session-a", command)
+        self.assertEqual(result[0]["detail"]["status"], "stopped")
+
+
+if __name__ == "__main__":
+    unittest.main()
```
