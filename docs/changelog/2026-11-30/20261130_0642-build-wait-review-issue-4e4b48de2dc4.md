# Build-wait review: game-dll-build wait at game_build (issue-4e4b48de2dc4)

- Timestamp: `2026-11-30T06:42Z`
- Agent: `build-wait-reviewer`
- Wake: `wake-93405e692919` (created 2026-11-30T06:32:42.894Z, adapter opencode, attempts=2, same id reused; request file `.dev/agent-wake/requests/wake-93405e692919.json`)
- Issue: `issue-4e4b48de2dc4`
- Result: reviewed the over-budget wait, verified it is a true-positive real build, appended one evidence-backed review, and recorded four recurring defects as occurrences on their existing tracking issues. No source edit, no build, no test run, no process started or stopped.

The wait `game-dll-build:2026-11-30T06:31:41.903Z` (60.637s vs flat 60.0s, request `build-request-fbb7e0e29598`, source_generation 95) matched attempt `game-dll-20261130T063141916159Z-d8140e`, which SUCCEEDED (`success=true`, `no_op=false`) in 74.041s (worker 72.25s) as generation 935, revision `a7b27b19...`. The attempt started 06:31:41.916Z (13 ms after the wait) and completed 06:32:55.957Z, so the budget fired ~1s into a genuine 74s build that then finished. This is a true over-budget build, not a stalled worker or detector false alarm.

Phases (`.dev/build-timings/game-dll-20261130T063141916159Z-d8140e.json`): compile 61.421s, link 4.470s, changed_source_preflight 2.204s, object_cache_scan 1.564s, coherence_validation 1.364s, publish 0.588s, toolchain_setup 0.237s. Compile dominates. Only `src/render/world-shader.cpp` changed, yet 28 TUs compiled / 631 skipped: the rebuild was cache-invalidation driven — 5 empty objects, 1 missing dependency file, and ~19 `dependency newer than object: src/network/multiplayer-context.h` (replay/*, terminal/*, video/*). Slowest TUs: render-player.cpp 25.882s, replay-editor-commands.cpp 22.435s, replay-editor.cpp 22.323s; jobs=7, queue_wait_max 45.632s / mean 19.327s.

Build note / why: `notes=[]`, `postmortem.why=""`, `why_missing=true`, `expected_seconds=0.0`; derived 8s budget, class over-5x, overrun 66.041s (gate-6 friction is systemic and already tracked; not re-filed).

Resource sidecar (`...d8140e.resource.jsonl`): 74 samples over 74.036s on a 12-logical-CPU host; mean host CPU 70.865% (5.91% per logical CPU), peak 99.619% (8.30%/CPU), minimum available memory 9,580,544 B (~9.14 MiB). Runtime alignment unavailable and per-process attribution unknown, so build-vs-concurrent-workload causation is inference only.

Acceptance: wait_id/stage/elapsed/budget/source_generation/request_ids present; exactly one issue exists for this wait_id; exactly one reviewer wake was queued (`wake-93405e692919`). Record defects reproduced: raw truncated `reason` (issue-6e08d89b55e3), stale pre-attempt `build_id`/`generation` 931 vs published 935 and no run id (issue-7d3dcfd7433b). Proof gap: no dev-loop `wait.over_budget`/`wait.reviewer-wake` rows for this wait_id — run 20261130_030312's journal ends 05:36:19.970Z and the next run starts 06:34:45.016Z, so the wait falls in the inter-run gap (issue-6e2d7b91e7d9); missing sample is unknown, not zero.

Occurrences recorded on existing trackers (no duplicates filed): `issue-6e08d89b55e3` (truncated reason), `issue-7d3dcfd7433b` (stale identity), `issue-136d4553ff92` (build stage/resource evidence), `issue-6e2d7b91e7d9` (missing journal rows). No source, build, runtime, or gameplay proof is claimed; the wait-detection path matches spec, and changing the flat budget or dedupe policy is a separate shared-authority decision.
