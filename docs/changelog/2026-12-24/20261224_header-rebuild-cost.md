# Automatic header rebuild cost tracking

- Session ID: work-00330e46ad29
- Owner: header-cost-tracking
- Context: ctx-55335abc0f48
- Status: implemented, focused Python checks passed; next real build provides first measured attribution

# Decision record

- Problem and evidence: generation 1556 rebuilt 298 sources in 1758.641 seconds after a movement header change. Git churn misses uncommitted changes.
- Options considered
  1. Rank Git changes rejected because uncommitted changes and bundled commits obscure build frequency.
  2. Charge each header the full build duration rejected because overlapping changes and parallel work would double count.
  3. Associate measured TU times with the worker's existing dependency scan chosen.
- Why this option: it uses the existing build trace and reports overlap separately without another compiler invocation.
- Falsifiable check: one changed header receives the measured time of its exclusively associated TUs; shared TUs appear in the shared bucket, directly edited sources are excluded, and legacy data remains unknown.
- Specification: docs/specs/dev-loop/build-time-observability.md, R-BUILD-HEADER-COST-01.

# Validation

- 16 focused Python tests passed, including exclusive, shared, direct, unknown and failed-attempt cases.
- The report ran against five existing attempts and correctly reported no measured associations for legacy records.
- No game build was requested. New per-header timing requires the next normal game-DLL build.

# Exact file changes

The unified diffs below quote the previous and new text with line numbers. The new test had no previous text.

## docs/specs/dev-loop/build-time-observability.md

```diff
--- before/docs/specs/dev-loop/build-time-observability.md
+++ after/docs/specs/dev-loop/build-time-observability.md
@@ -10,6 +10,36 @@
 */
 
 # Build time and progress observability
+
+## R-BUILD-HEADER-COST-01 — Header rebuild cost history
+
+For each game-DLL attempt, record changed-header dependencies on terminal
+translation-unit events using the worker's existing dependency scan. Report
+successful compiler invocations and their measured elapsed time, grouped by
+header. Count directly changed sources separately. When several changed headers
+match a source, report its work in a shared bucket and count the source for
+each matching header without assigning its time to any one header. Summed
+translation-unit time is parallel work and can exceed build wall time.
+
+The history report ranks headers by exclusively associated compile work and
+shows shared work and attempt frequency separately. Missing dependency or timing
+evidence stays unknown. Legacy attempts without dependency attribution cannot
+be used to rank measured cost. Failed attempts remain visible in per-attempt
+evidence and are excluded from the successful-build ranking. The source scan
+uses the previous object's dependency list, so associations are estimates of
+rebuild burden, not marginal header parse cost or proof of sole causation.
+
+Good evidence includes matching attempt IDs, per-source changed-header lists,
+durations and a ranked report. Bad evidence includes double-counted shared
+time, invented historical attribution, or reporting summed work as wall time.
+The report must require no extra compiler invocation or dependency scan.
+
+Decision 2026-12-24, `ctx-55335abc0f48`. Use existing worker dependency scan
+and timing events with the existing build report. Git churn alone misses
+uncommitted edits, and attributing whole-build duration to every changed header
+double-counts overlapping work. Check with synthetic timing rows covering
+shared, directly changed, missing, and failed cases, and inspect the next real
+game-DLL attempt for matching event and report totals.
 
 ## Audience and authority
 
```

## devscripts/game_build_worker.py

```diff
--- before/devscripts/game_build_worker.py
+++ after/devscripts/game_build_worker.py
@@ -748,6 +748,8 @@
                  context: dict | None = None, output: NonBlockingOutput | None = None):
         self.out_root = out_root
         self.lock = threading.Lock()
+        self.header_cost_dependencies: dict[str, list[str]] | None = None
+        self.header_cost_changed_sources: set[str] = set()
         self.path = out_root / "progress.json"
         self.log_path = out_root / "progress.log"
         context = context or {}
@@ -1057,6 +1059,12 @@
             }
             if diagnostics is not None:
                 file_event["compiler_timing"] = diagnostics
+            if compile_invoked:
+                file_event["header_cost_dependencies"] = (
+                    self.header_cost_dependencies.get(path, [])
+                    if self.header_cost_dependencies is not None else None)
+                file_event["header_cost_direct_source"] = (
+                    path in self.header_cost_changed_sources)
             self.data["last_completed_path"] = path
             self.data["last_completed_utc"] = ended_utc
             self.data["last_completion_ms"] = round(
@@ -2913,6 +2921,10 @@
         for path in ((change_report.get("changed_headers") or []) +
                      (change_report.get("added_headers") or [])):
             changed_header_paths[_dependency_cache_key(path)] = normalized(path)
+        progress.header_cost_changed_sources = {
+            normalized(path) for path in ((change_report.get("changed") or []) +
+                                           (change_report.get("added") or []))
+            if str(path).endswith(".cpp")}
 
     timing_report_paths = {
         normalized(str(path))
@@ -3762,6 +3774,9 @@
         scan_unique_dependencies = scan["unique_dependencies"]
 
     header_fanout = scan.get("header_fanout", {})
+    # The scan's depfiles describe the previous objects. Preserve all matching
+    # changed headers so the report can separate shared from exclusive work.
+    progress.header_cost_dependencies = scan.get("stale_changed_header_dependencies")
     changed_headers = []
     if change_report:
         changed_headers = [
```

## devscripts/build-report.py

```diff
--- before/devscripts/build-report.py
+++ after/devscripts/build-report.py
@@ -266,6 +266,8 @@
                 row.get("ended_elapsed_ms"), (int, float)) else "legacy_elapsed_ms"
                 if isinstance(row.get("elapsed_ms"), (int, float)) else "unavailable"),
             "compiler_timing": row.get("compiler_timing"),
+            "header_cost_dependencies": row.get("header_cost_dependencies"),
+            "header_cost_direct_source": row.get("header_cost_direct_source"),
         })
     return rows
 
@@ -292,6 +294,80 @@
     }
 
 
+def header_cost_for_attempt(attempt: dict, units: list[dict]) -> dict:
+    """Associate measured TU work with changed headers without splitting overlap."""
+    metrics = attempt.get("worker_metrics") or {}
+    changed = metrics.get("changed_headers", attempt.get("changed_headers", [])) or []
+    headers = {str(path): {"exclusive_ms": 0.0, "shared_ms": 0.0,
+                           "exclusive_sources": 0, "shared_sources": 0}
+               for path in changed}
+    coverage = {"direct_sources": 0, "unattributed_sources": 0,
+                "unknown_sources": 0, "shared_sources": 0,
+                "shared_ms": 0.0}
+    seen = set()
+    for unit in units:
+        path = unit.get("source_path")
+        if not path or path in seen or unit.get("compile_invoked") is not True:
+            continue
+        seen.add(path)
+        duration = unit.get("compile_duration_ms")
+        deps = unit.get("header_cost_dependencies")
+        if unit.get("header_cost_direct_source") is True:
+            coverage["direct_sources"] += 1
+            continue
+        if not isinstance(duration, (int, float)) or not isinstance(deps, list):
+            coverage["unknown_sources"] += 1
+            continue
+        matches = sorted(set(deps))
+        if not matches or any(header not in headers for header in matches):
+            coverage["unattributed_sources"] += 1
+            continue
+        if len(matches) == 1:
+            entry = headers[matches[0]]
+            entry["exclusive_ms"] += duration
+            entry["exclusive_sources"] += 1
+        else:
+            coverage["shared_sources"] += 1
+            coverage["shared_ms"] += duration
+            for header in matches:
+                headers[header]["shared_ms"] += duration
+                headers[header]["shared_sources"] += 1
+    return {"headers": headers, "coverage": coverage}
+
+
+def header_cost_history(attempts: list[dict]) -> dict:
+    """Rank successful attempts by exclusive associated TU time, in parallel ms."""
+    headers = {}
+    coverage = {"successful_attempts": 0, "failed_attempts_excluded": 0,
+                "direct_sources": 0, "unattributed_sources": 0,
+                "unknown_sources": 0, "shared_sources": 0, "shared_ms": 0.0}
+    for attempt in attempts:
+        if not attempt.get("success", True):
+            coverage["failed_attempts_excluded"] += 1
+            continue
+        coverage["successful_attempts"] += 1
+        cost = attempt.get("_header_cost") or {}
+        for key, value in (cost.get("coverage") or {}).items():
+            coverage[key] += value
+        for path, values in (cost.get("headers") or {}).items():
+            entry = headers.setdefault(path, {"path": path, "changed_attempts": 0,
+                "measured_attempts": 0, "exclusive_ms": 0.0, "shared_ms": 0.0,
+                "exclusive_sources": 0, "shared_sources": 0})
+            entry["changed_attempts"] += 1
+            if values["exclusive_sources"] or values["shared_sources"]:
+                entry["measured_attempts"] += 1
+            for key, value in values.items():
+                entry[key] += value
+    ranked = sorted(headers.values(), key=lambda row: (-row["exclusive_ms"],
+                    -row["shared_ms"], row["path"]))
+    for row in ranked:
+        row["exclusive_ms"] = round(row["exclusive_ms"], 3)
+        row["shared_ms"] = round(row["shared_ms"], 3)
+    coverage["shared_ms"] = round(coverage["shared_ms"], 3)
+    return {"ranking_basis": "exclusive_associated_translation_unit_ms",
+            "coverage": coverage, "headers": ranked}
+
+
 def load_attempts(limit: int) -> list[dict]:
     rows = []
     for path in glob.glob(str(TIMINGS / "game-dll-*.json")):
@@ -311,7 +387,9 @@
         events = read_attempt_events(row)
         row["_phase_accounting"] = phase_accounting(events, row["_seconds"] * 1000.0)
         row["_tu_coverage"] = translation_unit_trace_coverage(events)
-        row["_tu_work"] = translation_unit_work_summary(translation_unit_rows(events))
+        units = translation_unit_rows(events)
+        row["_tu_work"] = translation_unit_work_summary(units)
+        row["_header_cost"] = header_cost_for_attempt(row, units)
     return rows
 
 
@@ -322,6 +400,19 @@
     failures = [row for row in rows if not row.get("success", True)]
     successes = [row for row in rows if row.get("success", True)]
     print(f"attempts {len(rows)}  success {len(successes)}  failed {len(failures)}")
+    costs = header_cost_history(rows)
+    print("\nheader rebuild history (successful attempts, summed parallel TU time)")
+    if not any(item["measured_attempts"] for item in costs["headers"]):
+        print("  No measured header associations in this window yet.")
+    else:
+        for item in costs["headers"][:15]:
+            print(f"  {item['exclusive_ms'] / 1000:9.2f}s exclusive  "
+                  f"{item['shared_ms'] / 1000:9.2f}s shared  "
+                  f"{item['measured_attempts']} measured / "
+                  f"{item['changed_attempts']} changed  {item['path']}")
+    print(f"  coverage: {costs['coverage']['unknown_sources']} unknown TUs; "
+          f"{costs['coverage']['direct_sources']} directly edited TUs. "
+          "Shared time may appear under multiple headers.")
     if rows:
         first = rows[0].get("started_utc") or rows[0].get("completed_utc")
         last = rows[-1].get("completed_utc") or rows[-1].get("started_utc")
@@ -445,6 +536,7 @@
     if args.json:
         payload = {
             "generated_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
+            "header_rebuild_cost": header_cost_history(rows),
             "attempts": [
                 {
                     "attempt": row["_path"],
@@ -458,6 +550,7 @@
                     "phase_accounting": row.get("_phase_accounting"),
                     "translation_unit_trace_coverage": row.get("_tu_coverage"),
                     "translation_unit_work": row.get("_tu_work"),
+                    "header_rebuild_cost": row.get("_header_cost"),
                     **({"translation_units": translation_unit_rows(read_attempt_events(row))}
                        if args.include_translation_units else {}),
                     "errors": (row.get("errors") or row.get("worker_errors")
```

## devscripts/quality/test_header_rebuild_cost.py

```diff
--- before/devscripts/quality/test_header_rebuild_cost.py
+++ after/devscripts/quality/test_header_rebuild_cost.py
@@ -0,0 +1,53 @@
+"""Focused checks for R-BUILD-HEADER-COST-01."""
+
+import runpy
+import unittest
+from pathlib import Path
+
+REPORT = runpy.run_path(str(Path(__file__).resolve().parents[1] / "build-report.py"))
+
+
+class HeaderRebuildCostTests(unittest.TestCase):
+    def test_exclusive_shared_direct_and_unknown_work(self):
+        attempt = {"worker_metrics": {"changed_headers": ["a.h", "b.h"]}}
+        events = [
+            {"event": "translation_unit.completed", "path": path,
+             "status": "compiled", "compile_invoked": True,
+             "compile_duration_ms": duration, "header_cost_dependencies": deps,
+             "header_cost_direct_source": direct}
+            for path, duration, deps, direct in [
+                ("one.cpp", 100, ["a.h"], False),
+                ("two.cpp", 200, ["a.h", "b.h"], False),
+                ("three.cpp", 300, ["b.h"], True),
+                ("four.cpp", 400, None, False),
+                ("five.cpp", 500, [], False),
+            ]
+        ]
+        units = REPORT["translation_unit_rows"](events)
+        cost = REPORT["header_cost_for_attempt"](attempt, units)
+        self.assertEqual(cost["headers"]["a.h"]["exclusive_ms"], 100)
+        self.assertEqual(cost["headers"]["b.h"]["exclusive_ms"], 0)
+        self.assertEqual(cost["headers"]["a.h"]["shared_ms"], 200)
+        self.assertEqual(cost["coverage"], {"direct_sources": 1,
+            "unattributed_sources": 1, "unknown_sources": 1,
+            "shared_sources": 1, "shared_ms": 200})
+        history = REPORT["header_cost_history"]([
+            {"success": True, "_header_cost": cost},
+            {"success": False, "_header_cost": cost},
+        ])
+        self.assertEqual(history["headers"][0]["path"], "a.h")
+        self.assertEqual(history["headers"][0]["changed_attempts"], 1)
+        self.assertEqual(history["coverage"]["failed_attempts_excluded"], 1)
+
+    def test_legacy_records_do_not_invent_cost(self):
+        units = REPORT["translation_unit_rows"]([{
+            "event": "translation_unit.completed", "path": "old.cpp",
+            "status": "compiled", "seconds": 10}])
+        cost = REPORT["header_cost_for_attempt"](
+            {"worker_metrics": {"changed_headers": ["old.h"]}}, units)
+        self.assertEqual(cost["coverage"]["unknown_sources"], 1)
+        self.assertEqual(cost["headers"]["old.h"]["exclusive_ms"], 0)
+
+
+if __name__ == "__main__":
+    unittest.main()
```
