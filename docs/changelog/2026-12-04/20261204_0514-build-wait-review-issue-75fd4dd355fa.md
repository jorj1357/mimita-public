# issue-75fd4dd355fa Build Wait Review

# Task

- Task ID: bounded build-wait review issue-75fd4dd355fa (wake-2a398894f3c3)
- Owner: build-wait-reviewer
- Focus: `Wait over budget: game-dll-build at game_build`, wait_id `game-dll-build:2026-12-04T04:51:59.872Z`, elapsed 60.529s.
- Summary: Verified the wait record and the single reviewer wake, identified the real in-flight build (attempt `game-dll-20261204T045159958856Z-aa9249`, generation 1024, success 180.637s), corrected the issue's related build/run identity, and appended one review. Recorded the recurring stale-identity defect on issue-6e08d89b55e3 and the late-wake dispatch on issue-84c584957e65. No source, build, test, or runtime was started; nothing was closed and no fix was claimed.
- Status: REVIEW_RECORDED_OPEN
- Date, time, timezone: 2026-12-04T05:14Z

# Pre-existing changes

- The shared checkout contains many other agents' uncommitted edits. This session edited no source and reverted nothing.
- Files written by this session: this changelog and append-only issue records via `issue review` / `issue context` / `issue_occurrence`. Temporary review/occurrence scripts were written under `C:\Users\guita\AppData\Local\Temp\opencode`, outside the repo.

# Requested behavior

- Review the over-budget build wait issue, inspect the issue and dev-loop journal, complete missing fields, append the review and evidence, and avoid duplicate issues. Do not edit source, build, or claim another agent's files.

# Findings

- Wait proof present in `logs/2026-12-04/20261204_030120/dev-loop/events.jsonl`: line 308 `dev-loop.wait.reviewer-wake` at 2026-12-04T04:53:02.759Z (queued=true, adapter=codex, wake-2a398894f3c3) and line 309 `dev-loop.wait.over_budget` at 04:53:02.761Z (created=true, issue-75fd4dd355fa). Both halves of the wait proof exist; issue created 04:53:00.477Z (~1.1s after the crossing).
- The waited-on build was real work, not a stall: attempt `game-dll-20261204T045159958856Z-aa9249` started 04:51:59.872Z; manifest/snapshot/codegen finished 04:52:05-04:52:10.84; worker started 04:52:12.598Z; `dev-loop.game-build.result` status=ok generation 1024 (total 180.637s, compile 155.303s, link 3.325s, compiled 3, skipped 663); `dev-loop.game-generation.ready` published 04:55:01.321Z. At the 60s crossing the two changed TUs were still compiling and completed normally (vehicle-commands.cpp 131.502s, vehicle-system.cpp 152.883s).
- Budget context: the build note (49691d7b6dc5, agent rl-freeplay-1to1) declared `expected_seconds=240`; the actual 180.637s was 58.6s under that declared expectation. A flat 60s wait budget is below the declared/normal duration of this workload and fires on healthy builds.
- Resource context: mean host CPU 93.93%, peak 100%, minimum available memory 492 MB; worker capacity downscaled 3->2->1 and back (reason `host_saturated_aggressive_jobs`). This is direct observation. Inference only: host saturation likely inflated TU compile time; `build_resource_gaps` for `build-resource-sampling:game-dll-20261204T045159958856Z-aa9249` reports matched prebuild baseline, host commit charge, and journal-aligned live mode/workload metrics unavailable, so host pressure is not claimed as the cause.
- Identity defect recurred: issue evidence had `build_id=2026-12-03T23:03:43.407242Z` and `generation=1023` (last successful build at wait time), not the in-flight attempt id / generation 1024. Root: `dev-loop.check_wait_budget` records `self.latest_build` and `self.game_build_generation`, which are assigned only on completion. Set `related_build`/`related_run` to the real attempt/run; occurrence appended to issue-6e08d89b55e3.
- Wake dispatch was late: one `wake.queued` 04:53:01.374Z; codex claimed/launched 04:53:02.505/.562Z (pid 28648); `wake.retry` to opencode 05:04:02.122Z ("stale launched request recovered by scheduler"); opencode claimed/launched 05:04:04.032/.078Z (pid 27636). Queue-to-usable 662.70s (~11m02.7s) vs the <=300s target, and ~543s after the build was already ready at 04:55:01.321Z. Exactly-once queue held; one-launch/bounded-time target did not. Occurrence appended to issue-84c584957e65.
- The `dev-loop.wait.reviewer-wake` `launch_result` string embedded the prior wake wake-a01f71716365 / issue-1b993fc06b5b and its 2026-12-04T04-36-34 log; that field alone does not identify this wait's wake. The `.dev/agent-wake/events.jsonl` records do.
- Systemic noise: `docs/issues/build-friction` now holds 369 identical-title `Wait over budget: game-dll-build at game_build` files (8 created on 2026-12-04), because `record_wait_incident` dedupes only by per-attempt wait_id. Already tracked with a measurable target on issue-9a4503f6ed68 (2026-12-04T00:24:36Z proposal); not duplicated and no new issue created.

# Specification alignment

- Followed AGENTS.md gates 0b/0c/4, `docs/specs/dev-loop/agent-build-queue.md` (Waiting policy: over-budget wait -> build-friction; repeated waits must propose a change and metric), and `docs/specs/dev-loop/build-time-observability.md` (build-friction triggers). Kept build evidence separate from runtime proof, made no source/build change, did not close the issue, and used existing generic wait-issue/wake owners.

# Exact implementation changes

- None. Append-only issue review/context/occurrence and this changelog only.

# Validation

- Build status: no build requested; no compiler, worker, dev-loop build request, or second loop invoked.
- Commands used: `agent-coord.py begin/sync/observe/issue context`, `issue_review` / `issue_occurrence` via the coordinator store, `activity set`, plus read-only inspection of `logs/2026-12-04/20261204_030120/dev-loop/events.jsonl`, `.dev/build-timings/game-dll-20261204T045159958856Z-aa9249.json`, `.dev/agent-wake/events.jsonl`, and `.dev/agent-wake/requests/wake-2a398894f3c3.json`.
- Review artifact: issue-75fd4dd355fa review id 817 (verdict `confirmed-genuine-wait;not-stall;budget-below-declared-expectation;stale-identity;late-wake;duplicate-wait-class`); related_build `game-dll-20261204T045159958856Z-aa9249`, related_run `20261204_030120`.
- Occurrences: issue-6e08d89b55e3 seq 35383; issue-84c584957e65 seq 35384.

# Measured evidence

- Wait elapsed 60.529s vs 60.0s budget; in-flight attempt total 180.637s, compile 155.303s, link 3.325s, worker 168.257s, compiled 3 / skipped 663.
- Slowest TUs: `src/vehicles/vehicle-system.cpp` 152.883s, `src/vehicles/vehicle-commands.cpp` 131.502s; build note expected 240s (58.6s under).
- Resource: mean host CPU 93.93%, peak 100%, minimum available memory 492 MB (attempt postmortem); worker capacity 3->2->1->2->1.
- Wake dispatch delta 662.70s (one queued; codex primary then opencode fallback recovered at 05:04Z).
- Recurrence baseline: 369 identical-title wait issue files; 8 created on 2026-12-04.

# Regression review

- Regression entry appended: no. No behavior or code change was made.

# Human acceptance

- Visual review: not performed.
- Gameplay review: not applicable.
- Still unverified: whether the flat 60s game-dll-build wait budget should be recalibrated or made progress-based; whether the identity and wake-dispatch fixes are proven on a later wait.

# Agent handoff context

- Related recurring issues: issue-6e08d89b55e3 (stale wait identity), issue-84c584957e65 (late reviewer wake dispatch), issue-9a4503f6ed68 (60s wait hook / duplicate-wait policy), issue-136d4553ff92 (build observability/resource gaps).
- Next discriminating check: on the next game-dll-build wait, confirm the evidence carries the in-flight build_attempt_id/generation and run_id, and that one reviewer wake launches to a usable adapter within <=300s.
- Do not redo: this review's evidence collection. Do not close as fixed without owner/human review.
