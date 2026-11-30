# issue-4e4b48de2dc4: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (true-positive-real-build; acceptance met except stale/truncated identity; recurring record defects tracked; no code fix at wait layer)

### 2026-11-30T06:41:19.029Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Verdict: true-positive real over-budget build; acceptance met except stale/truncated identity; recurring record defects tracked on their existing issues; no code fix at the wait layer.

Wait `game-dll-build:2026-11-30T06:31:41.903Z` (60.637s vs flat 60.0s, request `build-request-fbb7e0e29598`, source_generation 95) matched attempt `game-dll-20261130T063141916159Z-d8140e`: started 06:31:41.916Z (13 ms after the wait), completed 06:32:55.957Z, `success=true`, `no_op=false`, generation 935, revision `a7b27b19...`, total 74.041s (worker 72.25s). The budget fired ~1s into a genuine 74s build that then completed, so this is a true over-budget build, not a stalled worker or a detector false alarm.

Phases (`.dev/build-timings/game-dll-20261130T063141916159Z-d8140e.json`): compile 61.421s, link 4.470s, changed_source_preflight 2.204s, object_cache_scan 1.564s, coherence_validation 1.364s, publish 0.588s, toolchain_setup 0.237s. Compile dominates.

Only `src/render/world-shader.cpp` changed for this attempt, yet 28 TUs compiled / 631 skipped. The rebuild was driven by cache invalidation, not the changed source: 5 objects "empty" (render-player, replay-camera-commands, replay-capture-commands, replay-commands-export, replay-commands-playback), 1 "missing or invalid dependency file" (render-world-mesh), and ~19 "dependency newer than object: src/network/multiplayer-context.h" (replay/*, terminal/*, video/*). Slowest TUs: render-player.cpp 25.882s, replay-editor-commands.cpp 22.435s, replay-editor.cpp 22.323s, replay-export-json.cpp 19.340s, replay-commands-export.cpp 18.990s; jobs=7, queue_wait_max 45.632s / mean 19.327s, so the worker pool was also starved.

Build note / why: `notes=[]`, `postmortem.why=""`, `why_missing=true`, `expected_seconds=0.0`; derived 8s budget, class over-5x, overrun 66.041s. Gate-6 friction is systemic (already tracked; not re-filed).

Resource pressure (direct observation, `.dev/build-timings/game-dll-20261130T063141916159Z-d8140e.resource.jsonl`): 74 samples over 74.036s on a 12-logical-CPU host; mean host CPU 70.865% (~5.91% per logical CPU), peak 99.619% (~8.30%/CPU), minimum available memory 9,580,544 B (~9.14 MiB). Runtime alignment unavailable (fresh server/client journals not matched) and process attribution unknown, so build-vs-concurrent-workload causation is inference only, not proven.

Acceptance: wait_id/stage/elapsed/budget/source_generation/request_ids present. Two record defects reproduced: (1) `reason` is a mid-JSON truncated tail (starts "84.939,\"build_attempt_id\":...") rather than a readable stage (tracked on issue-6e08d89b55e3); (2) `build_id` is the prior EXE artifact 2026-11-30T06:28:22.944840Z and `generation`=931 while the attempt published 935, with no run id (tracked on issue-7d3dcfd7433b). Exactly one issue exists for this wait_id and exactly one reviewer wake was queued (`wake-93405e692919`, attempts=2, same id reused via the opencode adapter).

Proof gap: no dev-loop `wait.over_budget`/`wait.reviewer-wake` rows exist for this wait_id — run 20261130_030312's journal ends 05:36:19Z and the next run starts 06:34:39Z, so the 06:31:41 wait falls in the inter-run gap (tracked on issue-6e2d7b91e7d9). Missing journal sample is unknown, not zero. Durable evidence: this issue, the wake request, and the build-timings files.

No source, build, runtime, or gameplay proof is claimed. The wait-detection path matches spec; changing the flat budget or dedupe policy is a separate shared-authority decision.
