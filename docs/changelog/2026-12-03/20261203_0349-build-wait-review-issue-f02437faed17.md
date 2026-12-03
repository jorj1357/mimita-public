# Build-wait review: issue-f02437faed17

## Date

2026-12-03

## Agent

`build-wait-reviewer`

## Session

- Wake: `wake-ad1c4e96c7d9` (queued 2026-12-03T03:02:17.196Z, launched 03:44:23.598Z)
- Work: bounded review of `issue-f02437faed17` (`game-dll-build` at `game_build`, elapsed `60.651s` vs a `60.0s` budget)

## Summary

Read-only review: no source edits, no builds started, no fix claimed, no proof
recorded. The wait was a true positive, not a detector false alarm.

- Actual build for this wait: attempt `game-dll-20261203T030116176580Z-b59406`,
  generation 977, status `ok`, total `94.651s`, compile `71.814s`, link
  `6.262s`, object scan `3.283s`, publish `0.9s`, worker total `85.11s`,
  `queue_wait_max 36.409s`, compiled 3 / skipped 657. Published
  `2026-12-03T03:02:52Z`, so the build genuinely ran ~95s against a 60s budget.
- Slow-build cause from the postmortem: `physical-entity.cpp` 36.39s then
  `vehicle-system.cpp` 30.04s (queue wait 36.409s); worker capacity flapped
  2->1->2->1 with `host_saturated_aggressive_jobs`; mean/peak host CPU
  67.91%/93.28%, minimum free memory 652.3 MB; both TUs recompiled because
  dependency files were "missing or invalid".
- Verified exactly one issue and exactly one reviewer wake for this `wait_id`:
  one `dev-loop.wait.over_budget` (`created=true`, 03:02:18.074Z) and one
  `dev-loop.wait.reviewer-wake` (`queued=true`) in run `20261203_024226`.
  Acceptance "wake queued exactly once" holds.
- Recurrence is real: sibling waits `issue-36529f2e6f53` (03:19:12, 60.147s,
  gen 978) and `issue-9e1ea8eac698` (03:43:13, 60.974s, gen 979) crossed the
  same budget within ~42 min, each with its own reviewer wake.
- Record-quality gaps are pre-existing and were cross-linked, not re-filed:
  - `reason` raw truncated worker JSON -> appended this occurrence to
    `issue-6e08d89b55e3` (root: `dev-loop.py:3129-3161` -> `reason` at
    `dev-loop.py:3915`).
  - Wake dispatch delay -> appended this occurrence to `issue-84c584957e65`
    (queued 03:02:17.196Z, codex launched 03:02:18.030Z then exited, retry
    03:20:30.984Z, opencode launched 03:44:23.600Z; ~42m queued-to-launch).
  - Host pressure -> appended this occurrence to `issue-2a5c5da53565`.
  - Wait-stage accounting + build-identity gap (`generation=null`,
    `build_id` = prior EXE artifact id) -> appended this occurrence to
    `issue-7d3dcfd7433b`.
- Corrected this occurrence's identity by setting `related_build` /
  `related_run` on `issue-f02437faed17`, and recorded the review
  (verdict `confirmed-true-positive-with-evidence-defects`, state `in_review`).

## Evidence

- `python devscripts/agent-coord.py issue review issue-f02437faed17 --verdict confirmed-true-positive-with-evidence-defects`
- `python devscripts/agent-coord.py issue context issue-f02437faed17 --build game-dll-20261203T030116176580Z-b59406 --run 20261203_024226`
- `python devscripts/agent-coord.py issue suggest issue-6e08d89b55e3 | issue-84c584957e65 | issue-2a5c5da53565 | issue-7d3dcfd7433b`
- `logs/2026-12-03/20261203_024226/dev-loop/events.jsonl` (`dev-loop.wait.over_budget`, `dev-loop.wait.reviewer-wake`, `dev-loop.game-build.result`, `dev-loop.game-generation.ready`)
- `.dev/agent-wake/events.jsonl` and `.dev/agent-wake/requests/wake-ad1c4e96c7d9.json` (attempts=2)
- `docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-f02437faed17.md`

## Not proven

Build success is not behavior proof. The reason-quality, identity-field,
wake-dispatch, stage-accounting, duplicate-issue-policy, and pressure fixes are
recommendations or already-tracked issues only; no runtime behavior is claimed
and no code was edited in this activation. The next discriminating check is to
re-run the same two-TU edit on an idle host and compare `compile_seconds`,
`queue_wait_max`, and total against the 60s budget.
