# Build-wait review: issue-36529f2e6f53

## Date

2026-12-03

## Agent

`build-wait-reviewer`

## Session

- Wake: `wake-fb81c4f590fe` (queued 2026-12-03T03:20:13.554Z; codex launched
  03:20:31.120Z then exited; opencode launched 03:52:57.358Z)
- Work: bounded review of `issue-36529f2e6f53` (`game-dll-build` at `game_build`,
  elapsed `60.147s` vs a `60.0s` budget, wait
  `game-dll-build:2026-12-03T03:19:12.187Z`)

## Summary

Read-only review: no source edits, no builds started, no fix claimed, no runtime
proof recorded. The wait was a true positive, not a detector false alarm.

- The waited-on attempt `game-dll-20261203T031912248483Z-c8b3c2` did not merely
  run 60s: it started 03:19:12.248Z and **timed out** at 03:37:15.046Z
  (`failed_phase=attempt_timeout`, `total_seconds=1082.798`,
  "whole DLL build attempt exceeded 1080s") and never published. Generation 979
  came from the next attempt `game-dll-20261203T034313557380Z-926bbe`
  (total `405.994s`, compiled 95, status `ok`, published 03:49:59.977Z).
- Cause is queue starvation under resource pressure, not a wedged build stage:
  `src/npc/npc-behavior.h` changed (fanout 100; note expected 300s) forcing a
  near-full rebuild; the worker ran `jobs=1` (`sources=659 ... cpu=99.36
  ram_mb=941.5`). Postmortem: mean host CPU 85.42%, peak 100%, minimum free
  memory 271.3 MB, `queue_wait_max 1015.242s`, `queue_wait_mean 605.555s`.
- Acceptance "wake queued exactly once" holds: one `dev-loop.wait.over_budget`
  and one `dev-loop.wait.reviewer-wake` in run `20261203_024203_01`, and one
  `wake.queued` for `wake-fb81c4f590fe`. The `reviewer-wake` event correctly
  embeds this wake/issue (no misattribution).
- Pre-existing record-quality gaps were cross-linked, not re-filed:
  - `reason` is a raw truncated worker JSON tail -> occurrence appended to
    `issue-6e08d89b55e3` (root: `dev-loop.py` `_record_game_build_output`
    `detail = line.rstrip()[-240:]` copied by `check_wait_budget`).
  - Late reviewer dispatch -> occurrence appended to `issue-84c584957e65`
    (queue 03:20:13.554Z -> final opencode launch 03:52:57.358Z = 1963.804s,
    ~32m44s vs <=5 min target).
- Filled the build/run identity gap by setting `related_build` /
  `related_run` on the issue, and recorded the review (verdict `confirmed`,
  state `in_review`).

## Evidence

- `python devscripts/agent-coord.py issue review issue-36529f2e6f53 --verdict confirmed`
- `python devscripts/agent-coord.py issue context issue-36529f2e6f53 --build game-dll-20261203T031912248483Z-c8b3c2 --run 20261203_024203_01`
- Occurrences appended to `issue-84c584957e65` and `issue-6e08d89b55e3`.
- `logs/2026-12-03/20261203_024203_01/dev-loop/events.jsonl`
  (`dev-loop.wait.over_budget` 03:20:31.201Z, `dev-loop.wait.reviewer-wake`
  03:20:31.200Z)
- `.dev/build-timings/game-dll-20261203T031912248483Z-c8b3c2.json` and `.jsonl`
  (failure, `failed_phase=attempt_timeout`, `total_seconds=1082.798`, postmortem)
- `.dev/agent-wake/events.jsonl` lines 5379/5382/5383/5391/5400/5401
  (`wake-fb81c4f590fe`)

## Not proven

Build success is not behavior proof. The reason-quality, build-identity,
wake-dispatch, and jobs=1/pressure fixes are recommendations or already-tracked
issues only; no runtime behavior is claimed and no code was edited in this
activation.
