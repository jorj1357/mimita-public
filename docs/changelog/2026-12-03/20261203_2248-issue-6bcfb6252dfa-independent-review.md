# Independent review: issue-6bcfb6252dfa

## Date

2026-12-03

## Agent

`issue-review-sweeper`

## Session

- Wake: `wake-91e62a20dfe2` (scheduled independent review of
  `issue-6bcfb6252dfa`, trigger=sync after 1237 completed sessions)
- Work: one bounded, read-only review of the `game-dll-build` at `game_build`
  over-budget wait `game-dll-build:2026-11-22T03:17:28.859Z` (60.933s vs 60.0s)

## Summary

No source edits, no build or test started, no fix or closure claimed. The
original wait was a real build in progress and the per-wait dedupe/reviewer-wake
path still works; the recurring defect is the flat 60s total-elapsed policy,
which is unchanged and still mints one issue plus one reviewer wake for a large
fraction of healthy game-DLL builds.

- Readiness ready (score 8/8, missing=[]); the wait record carries wait_id,
  stage, elapsed, build id, generation, source_generation, and request id, and
  exactly one reviewer wake exists for this wait.
- Current code still uses `WAIT_ISSUE_SECONDS = max(10.0, env or 60)`
  (`devscripts/dev-loop.py:112-115`) and trips `game-dll-build` on total elapsed
  only (`dev-loop.py:3907-3923`), with no per-kind budget or forward-progress
  gate.
- Recurrence today (run `20261203_220224`): three new game-dll-build over-budget
  issues in ~25 minutes (`issue-18452729c0e8`, `issue-f969930dce43`,
  `issue-094c136175d6`), each `created=true` with one reviewer wake; a separate
  exe-build wait created `issue-4f93d5ae58e2`.
- Duplicate volume: 437 build-friction rows; 358 share the title
  "Wait over budget: game-dll-build at game_build" (332 in_review, 25 new,
  1 assigned).
- Recent 80 game-DLL summaries: 48 successful non-noop attempts, median 52.9s,
  p95 775.5s, max 809.9s; 21/48 (43.8%) over 60s. The 22:31 attempt
  `game-dll-20261203T223152013523Z-fff722` succeeded at 779.183s.
- Contrary to the prior review's "every healthy build trips", 27/48 recent
  successes were <=60s; ~44% is the accurate recurrence rate and is still
  enough to produce 358 duplicates. The wait path itself is not broken.
- Next check: join each new same-title wait to its attempt for the last 24h and
  classify success/no_op, forward progress at 60s, and total_seconds; if >90%
  are healthy and below p95, confirm the flat threshold as the dominant cause
  before an owner-approved per-kind/stall-gate experiment.

## Evidence

- `python devscripts/agent-coord.py issue review issue-6bcfb6252dfa --verdict
  confirmed-recurring-policy-miscalibration` (review id 785)
- `python devscripts/agent-coord.py issue suggest issue-91e3384b219b ...`
  (scheduler-side duplicate-review proposal, measurable target and dry-run
  experiment; no source change)
- `logs/2026-12-03/20261203_220224/dev-loop/events.jsonl`
  (`dev-loop.wait.over_budget` and `dev-loop.wait.reviewer-wake` at 22:08:09,
  22:17:38, 22:32:55)
- `.dev/build-timings/game-dll-20261203T223152013523Z-fff722.json`
  (success, generation 1010, total_seconds 779.183)
- `issue list --kind build-friction --limit 500` (437 rows; 358 same-title)
- `docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-6bcfb6252dfa.md`

## Not proven

No behavior or fix claim. The wait-policy change (per-kind budget or
forward-progress gate) remains a recommendation for the owner on
`issue-9a4503f6ed68` / `issue-136d4553ff92`; the scheduler-side review dedupe is
only proposed on `issue-91e3384b219b`. Build timing is not runtime behavior
proof.
