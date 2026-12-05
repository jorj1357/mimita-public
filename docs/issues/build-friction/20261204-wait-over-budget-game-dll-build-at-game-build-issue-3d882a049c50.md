# issue-3d882a049c50: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Context

### 2026-12-04T03:38:23.326Z — build-wait-reviewer

related_build: game-dll-20261204T031241575192Z-b946e0
related_run: 20261204_030120

## Review (confirmed)

### 2026-12-04T03:38:24.519Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake-7b3091d6b2d0), 2026-12-04T03:3xZ. Read-only: no source edit, no build/test started, no fix/close/proof claim.

VERDICT: confirmed true-positive over-budget wait for a real in-flight whole-game DLL build; it is expected output of the flat 60s budget, and three known record/dispatch defects recur. Same class as the prior over-budget game-dll-build issues, not a one-off.

OBSERVED (journal logs/2026-12-04/20261204_030120/dev-loop/events.jsonl):
- Line 72 dev-loop.game-build.started 2026-12-04T03:13:14.417Z: build_attempt_id game-dll-20261204T031241575192Z-b946e0, source_generation 27, revision cb3baf9d634e4dab110a3416a37ed8601ba79abbb495e10fc47eb2ccaeb98d63, queued note 3c1908a8cbab (npc-nav-tile-stitch), expected_seconds 60.
- Line 74 dev-loop.wait.reviewer-wake 03:14:02.615Z and line 75 dev-loop.wait.over_budget 03:14:02.649Z: wait_id game-dll-build:2026-12-04T03:12:41.004Z, kind game-dll-build, stage game_build, elapsed 60.666s, budget 60.0s, build_id 2026-12-03T23:03:43.407242Z, generation null, source_generation 27, request build-request-1dabad36c5a2, created=true, issue-3d882a049c50; exactly one reviewer wake queued for this wait_id.
- The build was real work, not a queue stall: attempt total 546.069s, compile 497.392s, 8 compiled / 657 skipped, ended FAILED at compile (src/npc/recast-navigation.cpp:783, dtNavMesh::getTile is private). Since WAIT_ISSUE_SECONDS is a flat 60s (devscripts/dev-loop.py:114), any genuine whole-game DLL build (minutes) necessarily crosses it, so this issue is expected policy output rather than an anomaly in this build.
- Recurrence: the same run produced a later game-dll-build wait at 2026-12-04T03:28:51.341Z -> issue-4b88c88eba3a (elapsed 60.864s). The class recurs across many earlier wait issues; no duplicate issue created here.

EVIDENCE-QUALITY DEFECTS (recorded, not fixed by this review):
1. Identity imprecise: this issue's evidence.build_id = 2026-12-03T23:03:43.407242Z (EXE artifact id) and generation = null. The actual in-flight attempt is game-dll-20261204T031241575192Z-b946e0 / generation 1018 / source_generation 27 / revision cb3baf9d, recoverable only from inside the truncated reason. Correcting the record with related_build/related_run per the established convention.
2. reason is not triageable: it is the trailing ~240 chars of the last progress JSON (2.594,"build_attempt_id"...","progress_write_ms":13.304,"record_overhead_ms":14.288}), because check_wait_budget passes game_build_detail and dev-loop.py truncates it to the last 240 chars. Same corruption class as prior wait issues.
3. Reviewer wake dispatch was late: wake request wake-7b3091d6b2d0 created 2026-12-04T03:13:43.295Z, claimed/launched 2026-12-04T03:29:54.545Z (~16m11s later; attempts=2, codex primary then opencode fallback). Recurrence of issue-84c584957e65; recording the occurrence there, not duplicating.

EVIDENCE GAPS (unknown, not zero):
- Attempt b946e0 resource sidecar status=captured, 527 samples @1s, mean host CPU 93.556%, peak 100%, minimum available memory 132,673,536 B (~126.5 MiB), but unavailable_fields = matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics (runtime_alignment.status=unavailable, fresh_server_and_client_journal_evidence_not_matched). These are unmeasured, not zero; do not infer that host pressure caused the 546s. Recorded once as gap_key build-resource-sampling:game-dll-20261204T031241575192Z-b946e0 on issue-136d4553ff92, not duplicated onto each per-attempt issue.

READINESS: issue readiness ready=true, missing=[]. wait_id, stage, reason, elapsed, and request/build/run IDs are present after the identity correction; the proof expectation (dev-loop wait event + issue record + one reviewer wake) is satisfied by the two journal events above.

RECOMMENDATION (not claimed here): derive the game_build wait budget from recent real attempt duration / a changed-source estimate instead of a flat 60s, or suppress the reviewer wake for builds whose elapsed is within the normal multi-minute whole-game DLL range, and carry the in-flight build_attempt_id/generation/run/journal paths in the wait evidence. Smallest next check: on the next game-dll-build wait, confirm evidence.build_attempt_id matches the dev-loop.game-build.started attempt id so the identity fix is proven.
