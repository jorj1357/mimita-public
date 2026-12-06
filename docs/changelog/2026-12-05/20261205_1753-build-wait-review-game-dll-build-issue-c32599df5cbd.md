# Build-wait review: game-dll-build over-budget wait at game_build (issue-c32599df5cbd)

## Changes

- Reviewed over-budget build/test wait `issue-c32599df5cbd`
  (`wait_id game-dll-build:2026-12-05T17:14:13.700Z`, elapsed 60.052s, budget
  60.0s). Appended a review id 855, verdict `confirmed`, to the issue; it moved
  to `in_review`.
- Confirmed the occurrence from the dev-loop journal and recorded that it is the
  same systemic policy-noise defect already analyzed at `issue-ce4c245a8a70`
  (2026-11-22). Did not re-litigate or implement a fix.
- No source or shared-policy file edited and no file claimed. The fix set is a
  shared build-policy change (AGENTS.md gate 0e) requiring spec/human decision,
  so it was left unowned and cross-referenced to the canonical issue.

## Review findings

- Occurrence confirmed: `dev-loop.wait.over_budget`
  `DEV_RUNTIME_67666be349fb48ba9859b8edf9757cf7` at 17:15:22.414Z and
  `dev-loop.wait.reviewer-wake` `DEV_RUNTIME_a20d7b749ca14c39bdcd70f52dec4125`
  (wake-a74c27a3e05b). Acceptance (one visible issue + one reviewer wake) is met
  for this occurrence.
- Budget-below-cost (unchanged): attempt
  `game-dll-20261205T171413828505Z-b7b7f5` (request
  `build-request-9ddf7237be42`) ran 596.594s total, compile 526.125s, 46 TUs,
  with a 600s build-note expectation. The 60s wait tripped ~9.8 min before the
  attempt finished, i.e. on a normal long build, not a stall. That attempt then
  genuinely failed at `src/physics/physical-entity.cpp:330` (`world` not
  declared); that is the owner's compile defect, unrelated to the wait.
- Reason defect (unchanged): recorded reason is a machine header
  `[GAME BUILD] revision=... sources=729 jobs=1 ...`, not a human-readable
  reason (`dev-loop.py check_wait_budget` uses `game_build_detail`).
- Provenance defect (new): the auto-issue `evidence.build_id` is
  `state.latest_build` (2026-12-04T23:02:41.343781Z), not the in-flight attempt
  id; `request_ids` does carry the correct request. Reviewer had to recover the
  real attempt from `.dev/build-timings/`.
- Duplicate scale (risk realized): 370+ `game-dll-build at game_build`
  build-friction issues exist for 2026-11-20..2026-12-05 (one per attempt),
  coordination `open_issues=741`. This is per-wait-id dedup working as designed,
  i.e. a policy/rollup choice rather than a dedup bug.

## Recommendations (re-affirmed, not implemented)

1. Stage-aware or raised `WAIT_ISSUE_SECONDS` above normal build cost (>=120s for
   game-dll-build); keep 60s for genuinely stalled stages.
2. Derive a readable reason from the parsed build event.
3. One reviewer session per wake_id (no double launch on retry).
4. Roll up routine game-dll-build over-budget waits into one tracking issue, or
   suppress while the attempt is provably progressing.
5. Record the in-flight `build_attempt_id` as the wait `build_id`.

## Gate status

- Source: no source edited; issue review appended only.
- Build: none requested or performed.
- Runtime: no test run started.
- Proof: process/evidence review only; no runtime behavior proof claimed. The
  wait-policy fix remains open and unowned under `issue-ce4c245a8a70`.
