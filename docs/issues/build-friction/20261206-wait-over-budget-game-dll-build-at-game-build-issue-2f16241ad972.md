# issue-2f16241ad972: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (wait-confirmed-on-successful-long-build; evidence-quality-gaps; wake-queued-once-delivered-late)

### 2026-12-06T19:14:33.517Z — build-wait-reviewer

Reviewer: build-wait-reviewer

**Independent bounded review - build-wait-reviewer, wake-9d3df447e7c0, 2026-12-06 UTC.**
Read-only: no source edited, no build or run started, no fix claimed, no proof recorded.

**Wait identity and journal evidence**
- wait_id `game-dll-build:2026-12-06T18:45:42.664Z`; kind game-dll-build; stage game_build; elapsed 61.021 s; budget 60.0 s; started_utc 2026-12-06T18:45:42.664Z; request_ids [build-request-f879aa5b4c75].
- Dev-loop journal `logs/2026-12-06/20261206_183901/dev-loop/events.jsonl` lines 178-179 (`dev-loop.wait.reviewer-wake`, `dev-loop.wait.over_budget`), run_id 20261206_183901, wall_time 2026-12-06T18:46:56.985Z. issue created=true, wake queued=true.
- The waited-on build is `game-dll-20261206T184542777284Z-53d5a7` (started 18:45:42.777Z). It succeeded and published generation 1071 at 18:54:56.865Z with total 554.104 s (`.dev/build-timings/game-dll-20261206T184542777284Z-53d5a7.json`; `build/game/.../ready.json`). The wait fired ~61 s into a 554 s successful build: real compile work, not a stall.
- Phase durations: compile 490.374 s of 554.104 s. Slowest TU `src/engine/engine-tick-combat.cpp` took 75.931 s, which alone exceeds the 60 s budget.

**Acceptance check (observed)**
- wait_id, stage, elapsed, budget, started_utc, request_ids and evidence: present.
- "reason": present but not usable. It is the tail of a progress record (`rand scan\",\"raw\":\"tree operand scan...`), because `game_build_detail` is the last output line truncated to 240 chars (devscripts/dev-loop.py:3107-3139).
- "build/run IDs": `build_id` is the latest EXE build `2026-12-06T18:38:57.817489Z`, not the game-DLL attempt. `generation` is null (game_build_generation is assigned only from the terminal result at dev-loop.py:3300). `source_generation` is 1, which matches the attempt summary. The game attempt id `game-dll-20261206T184542777284Z-53d5a7` and generation 1071 are absent from the wait record.
- "reviewer wake queued exactly once": met. One wake.queued for wake-9d3df447e7c0 at 18:46:44.188Z. Delivery was late: attempts=2, codex launched 18:46:56.952Z, retried to opencode 18:58:19.594Z, opencode launched 18:58:24.143Z, so queue-to-final-launch was ~699.955 s. Occurrence appended to issue-84c584957e65.

**Resource evidence (direct observation; no causal claim)**
- `.dev/build-timings/game-dll-20261206T184542777284Z-53d5a7.resource.json`: status captured, 544 samples @1 s over 554.1 s, mean host CPU 94.696 %, peak 100 %, minimum available memory 450,043,904 B (~429 MiB). unavailable_fields: matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics; runtime_alignment unavailable.
- Postmortem `worker_capacity_history` shows capacity repeatedly dropped from 6 to 1-2 for memory_aware_jobs/host_saturated_aggressive_jobs.
- Unmeasured is not zero. The samples show concurrent host saturation, but without a pre-build baseline and process attribution they do not establish that host pressure caused the 554 s duration.

**Recurrence / root cause**
- This is one of ~60 open "Wait over budget: game-dll-build at game_build" issues. The per-occurrence issue explosion and the dedupe proposal are already tracked in issue-7d3dcfd7433b (kind+stage+cause dedupe; target <=2 new/24h vs 17 on 2026-11-29) and the umbrella issue-e044a931c54b. No duplicate issue was created.
- The 60 s flat budget is specified in docs/specs/dev-loop/change-to-evidence-latency.md:122-127, so the mechanism matches the spec. The calibration is the open question already listed in docs/specs/dev-loop/agent-build-queue.md:363: a full game-DLL build measured 554 s here, so every full build crosses 60 s.

**Smallest proposed next checks (need a human decision; not implemented)**
1. Make the game-DLL wait progress-aware: fire only when the build progress record (`active_build_progress.updated_utc`) is stale for N seconds, or use a measured per-stage budget. A compiling build with fresh progress is not a wait in the friction sense.
2. Record a usable reason (stage + last progress summary) and the game attempt id/generation in the wait payload instead of a truncated progress fragment and the EXE build id.
3. Dedupe wait issues by kind+stage+cause per window (already proposed in issue-7d3dcfd7433b) and bound reviewer wakes per cause.

**Contrary evidence**
- The build succeeded; the wait did not indicate failure or a stuck worker. The 60 s budget is explicitly specified, so the existence of the issue is expected behavior, not by itself a code defect.
- The wake was queued exactly once; only delivery latency missed the bounded target.

**Unknowns**
- Whether host memory pressure lengthened the build (no baseline/attribution).
- Whether the codex adapter selected as primary can ever deliver in this environment (issue-84c584957e65 tracks it).

No fix is claimed: dev-loop.py is leased by perf-gate per the 2026-12-06T18:49:42Z coordination message (msg-4cf2712b549e), and a wait-budget change is a shared-authority decision.
