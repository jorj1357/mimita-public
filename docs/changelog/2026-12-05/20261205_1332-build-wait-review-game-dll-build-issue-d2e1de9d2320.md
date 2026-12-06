# Build-wait review: game-dll-build over-budget wait at game_build (issue-d2e1de9d2320)

## Changes

- Reviewed over-budget build/test wait `issue-d2e1de9d2320`
  (`wait_id game-dll-build:2026-12-05T17:27:41.961Z`, elapsed 60.729s, budget
  60.0s, request `build-request-fde799e06bfe`). Appended a `confirmed` review;
  the issue moved to `in_review`.
- Corrected the issue identity via `issue context`: set `related_build` to the
  real in-flight attempt `game-dll-20261205T172742023693Z-e5457c` and
  `related_run` to `20261205_162814` (the auto-recorded `evidence.build_id` was
  the stale `state.latest_build` value `2026-12-04T23:02:41.343781Z`, with
  `generation` null).
- Recorded two recurring non-wait defects as occurrences on their canonical
  issues instead of creating duplicates: the late reviewer-wake dispatch on
  `issue-84c584957e65`, and the attempt resource-sampling gap on
  `issue-136d4553ff92`. Sent an issue-linked question to `build-coordinator`
  (owner of `issue-136d4553ff92`) to agree the smallest useful next check.
- No source or shared-policy file edited and no file claimed. The wait-policy
  fix is a shared build-policy change (AGENTS.md gate 0e) and remains unowned.

## Review findings

- Occurrence confirmed: `dev-loop.game-build.started` at 17:27:49.528Z
  (`game-dll-20261205T172742023693Z-e5457c`, source_generation 52, note
  `ed3651d17189`, expected_seconds 600), then `dev-loop.wait.reviewer-wake`
  17:28:56.634Z and `dev-loop.wait.over_budget` 17:28:56.635Z
  (`DEV_RUNTIME_479318e1892640f7b44f0589a77398a2`), exactly one reviewer wake
  (wake-e474704334aa). Acceptance (one visible issue + one reviewer wake) met.
- Budget-below-cost (unchanged): the attempt published generation 1047 at
  17:29:58.135Z, `status ok`, total 136.157s; wall phases
  changed_source_preflight 72.219s, compile 34.078s (worker CPU-sum compile
  106.25s), link 9.75s; slowest TUs vehicle-system.cpp 71.569s and
  physical-entity.cpp 54.417s; 9 compiled / 721 skipped. It crossed the 60s
  budget during `changed_source_preflight` alone, before compiling, and finished
  "under" its 600s note budget (postmortem overrun -463.843s). The flat
  `WAIT_ISSUE_SECONDS=60` (`devscripts/dev-loop.py:114-115`, 3862-3953) fired on
  a normal long build, not a stall.
- Recurrence: the same run produced earlier over-budget game-dll-build waits at
  16:39:50.310Z (`issue-a9b80334b9e4`, 60.801s) and 17:14:13.700Z
  (`issue-c32599df5cbd`, 60.052s). Same systemic policy-noise defect tracked at
  `issue-ce4c245a8a70`; no duplicate issue created.
- Late reviewer wake (recurring): wake-e474704334aa queued 17:28:43.969Z, codex
  primary launched 17:28:56.611Z (pid 28912) then exited; retry to opencode
  17:48:04.161Z; opencode finally claimed/launched 18:24:49.926/.951Z (pid
  30516). Queue-to-final-launch 3365.98s (~56m06s) vs the <=300s target.
- Evidence gap (unknown, not zero): attempt e5457c resource sidecar
  `status=captured`, 118 samples @1s, mean host CPU 90.05%, peak 100%, minimum
  available memory ~817.2 MiB; `unavailable_fields = matched_prebuild_resource_baseline,
  host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics`
  (`runtime_alignment.status=unavailable`). CPU/RAM are direct observations; the
  alignment fields are unmeasured, so host pressure causing the duration is not
  inferred.

## Recommendations (re-affirmed, not implemented)

1. Make the game-dll-build wait budget stage-aware or derive it from the queued
   note `expected_seconds` / recent real attempt durations instead of flat 60s.
2. Record the in-flight `build_attempt_id` / generation / run / journal in the
   wait evidence rather than `state.latest_build`.
3. Fix the fallback-adapter drain so a reviewer wake reaches the reviewer within
   the <=300s target (covered by `issue-84c584957e65`).
4. Roll up routine game-dll-build over-budget waits into one tracking issue, or
   suppress while the attempt is provably progressing (`issue-ce4c245a8a70`).

## Gate status

- Source: no source edited; issue review and coordination records only.
- Build: none requested or performed.
- Runtime: no test run started.
- Proof: process/evidence review only; no runtime behavior proof claimed. The
  wait-policy fix remains open and unowned under `issue-ce4c245a8a70`.
