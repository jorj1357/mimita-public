# issue-d2e1de9d2320: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Context

### 2026-12-05T18:30:56.471Z — build-wait-reviewer

related_build: game-dll-20261205T172742023693Z-e5457c
related_run: 20261205_162814

## Review (confirmed)

### 2026-12-05T18:31:20.435Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake-e474704334aa), 2026-12-05. Read-only: no source edit, no build/test started, no fix/close/proof claim.

VERDICT: confirmed true-positive over-budget wait for a real in-flight whole-game DLL build. The wait is expected output of the flat 60s budget, not a stalled or hung build; it is the same recurring class as prior over-budget game-dll-build issues.

OBSERVED (journal logs/2026-12-05/20261205_162814/dev-loop/events.jsonl, run 20261205_162814):
- dev-loop.game-build.started 2026-12-05T17:27:49.528Z: build_attempt_id game-dll-20261205T172742023693Z-e5457c, source_generation 52, revision 75a46a73f0b05b99c14e66c03de24651eb614d809b393d547ac88cea2b78581a, changed src/physics/physical-entity.cpp + src/vehicles/vehicle-system.cpp, queued note ed3651d17189 (rl-freeplay-1to1, expected_seconds 600).
- dev-loop.wait.reviewer-wake 17:28:56.634Z and dev-loop.wait.over_budget 17:28:56.635Z for wait_id game-dll-build:2026-12-05T17:27:41.961Z: kind game-dll-build, stage game_build, elapsed 60.729s, budget 60.0s, source_generation 52, request build-request-fde799e06bfe, created=true -> issue-d2e1de9d2320; exactly one reviewer wake queued for this wait_id (wake-e474704334aa).
- The build was real work and succeeded: attempt game-dll-20261205T172742023693Z-e5457c, generation 1047, status ok, published 2026-12-05T17:29:58.135Z; total 136.157s, wall phases changed_source_preflight 72.219s, compile 34.078s (worker CPU-sum compile_seconds 106.25s), link 9.75s; slowest TUs vehicle-system.cpp 71.569s, physical-entity.cpp 54.417s; 9 compiled / 721 skipped.
- It crossed the 60s budget during changed_source_preflight (72.2s) alone, before compilation. The author's note expected 600s and the postmortem classifies the attempt "under" that note budget (overrun -463.843s), so the flat WAIT_ISSUE_SECONDS=60 (devscripts/dev-loop.py:114-115, 3862-3953) fired on a build that is normal for its declared size.

RECURRENCE (same run; add-occurrence, not duplicate): two earlier over-budget game-dll-build waits in run 20261205_162814 -> issue-a9b80334b9e4 (game-dll-build:2026-12-05T16:39:50.310Z, 60.801s) and issue-c32599df5cbd (game-dll-build:2026-12-05T17:14:13.700Z, 60.052s). The class recurs widely; no duplicate issue created here.

EVIDENCE-QUALITY DEFECTS (recorded, not fixed here):
1. Identity imprecise: evidence.build_id = 2026-12-04T23:02:41.343781Z (stale EXE artifact id) and generation null; the in-flight attempt is game-dll-20261205T172742023693Z-e5457c / generation 1047 / source_generation 52 / revision 75a46a73..., recoverable from the dev-loop.game-build.started event and the attempt postmortem. Corrected here with related_build/related_run per the established convention.
2. Reviewer wake dispatch late: wake-e474704334aa queued 17:28:43.969Z; codex primary wake.launched 17:28:56.611Z (pid 28912) then exited without a review; wake.retry to opencode 17:48:04.161Z ("previous adapter process exited; trying fallback"); opencode claimed/launched 18:24:49.926/.951Z (pid 30516). Queue-to-final-launch 3365.98s (~56m06s) vs the <=300s target. Recurrence of issue-84c584957e65; adding the occurrence there, not duplicating.

EVIDENCE GAPS (unknown, not zero): attempt e5457c resource sidecar status=captured, 118 samples @1s, mean host CPU 90.05%, peak 100%, minimum available memory 856,870,912 B (~817.2 MiB), but unavailable_fields = matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics (runtime_alignment.status=unavailable). The CPU/RAM numbers are direct observations; the alignment fields are unmeasured, so do not infer that host pressure caused the 136.157s total. gap_key build-resource-sampling:game-dll-20261205T172742023693Z-e5457c appended once to issue-136d4553ff92, not duplicated onto this per-attempt issue.

READINESS: issue readiness ready=true, missing=[]. With the identity correction, wait_id/stage/reason/elapsed/request/build/run IDs are present; the proof expectation (dev-loop wait event + issue record + one reviewer wake) is satisfied by the two journal events above. No runtime behavior proof is claimed.

RECOMMENDATION (not claimed here): make the game-dll-build wait budget stage-aware or derived from the queued note expected_seconds (600 here) / recent real attempt durations instead of the flat 60s, and carry the in-flight build_attempt_id/generation/run/journal path in the wait evidence. Smallest next check: the next game-dll-build wait should either not fire within its note budget, or its evidence should carry a build_attempt_id matching the dev-loop.game-build.started event.

## Agent suggestion

### 2026-12-05T18:32:36.185Z — build-wait-reviewer

Systemic cause cross-ref: this per-occurrence game-dll-build wait is an instance of the canonical flat-60s wait-policy noise tracked at issue-ce4c245a8a70. No fix claimed here; the recommendation is to make the game-dll-build wait budget stage-aware or note-derived. Reviewer: build-wait-reviewer.
