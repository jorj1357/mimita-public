// 2026-12-03 19:13 EST
/* purpose
* restore partial failed DLL build measurements from attempt-scoped timing rows
* show reconstructed values and unknown stages accurately in build history
* preserve evidence and target misses without changing build behavior
* this file DOES NOT request, trigger, or tune a build
* this file DOES NOT claim a runtime behavior change
*/

# Task

- Task ID: issue-136d4553ff92
- Session ID: work-013df8288c5f
- Owner: Codex
- Focus: Build telemetry completeness and passive DLL latency observation
- Summary: Added exact-attempt JSONL fallback for failed DLL summaries whose shared progress belongs to another attempt. The dashboard identifies partial reconstruction and distinguishes a failed attempt from the last published generation. No build was started or build setting changed.
- Status: IN_PROGRESS
- Date, time, timezone: 2026-12-04T00:13:40Z, UTC
- Branch: checkpoint/one-checkout-condensation-20261111
- Base commit: 5803d2b7393b25a00df5ad488db1d2aac06cdbcf
- Final commit: 5803d2b7393b25a00df5ad488db1d2aac06cdbcf (uncommitted)

# Pre-existing changes

The shared checkout already contained broad changes from concurrent tasks. This session preserved those changes and added only the attempt-timeline fallback, the generation-history presentation, and this record. No C++ compiler input changed.

# Requested behavior

Explain each natural DLL build from request through terminal state; preserve scan/cache/per-file queue and compile/resource evidence; improve only missing typed telemetry; show it in the dashboard; compare the next matching build. Targets remain no-op under 1 second and warm single-.cpp/no-header under 10 seconds.

# Evidence and implementation

- `devscripts/dev_loop/game_build.py::_attempt_timeline_metrics` reads only rows whose `build_attempt_id` exactly matches the summary. It recovers scan, completed phase durations, completed and reused counts, per-file compile and queue times, cache invalidations, and slowest TUs. Pending work is derived only when source, scan, started, and completed-unit accounting reconciles; its source is labeled `attempt_timeline_accounting`. Unsupported and unfinished stages remain null.
- `devscripts/dev_loop/gui.py` labels reconstructed history as partial and shows a failed attempt separately from the last published generation. Unrun stages display `?`.
- Read-only replay against `.dev/build-timings/game-dll-20261203T232456303034Z-e250cd.jsonl` returned: source_count 666, compiled 53, reused 570, pending 43, scan 58.07s, compile 1011.317s; link and publish unknown. The immutable historical summary remains unchanged.
- AST parsing passed for both Python files. `git diff --check` passed for them. No test suite or game build was run.

# Build evidence and target status

- Natural no-op `1c38e3`: 5.963s request-to-result, above the 1s target.
- Historical successful source-only samples: 47.890s and 50.016s, above the 10s target.
- Header attempt `fff722`: 779.183s. Header attempt `4ad877`: 162.311s, four TUs compiled, 662 reused, measured fanout 94.
- Timeout `e250cd`: 1086.645s total; its sidecar sampled mean host CPU 97.843%, peak 100%, and minimum available RAM about 237 MiB. Matched pre-build baseline and some host counters were unavailable, so this does not prove pressure caused the timeout.
- No observed build type reached under 1 second. No cold/full build exceeding 500 compiled TUs was captured. A new natural attempt is still needed to confirm the updated summary and dashboard live.

# Specification status

Disjoint proposals were submitted to the active lease holder for attempt metric provenance, null semantics, and dashboard labeling: `proposal-d8d1182e3112`, `proposal-22365f00ab2a`, and `proposal-cd9b70c0980a`. This session did not directly edit those leased specs.
