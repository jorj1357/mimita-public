# Build-wait review: issue-0d975cbad110

## Date

2026-12-03

## Agent

`build-wait-reviewer`

## Session

- Wake: `wake-b3753a773943` (queued 2026-12-03T19:35:35.331Z, codex launch
  19:35:51.342Z, opencode fallback launched 19:49:30.784Z)
- Work: bounded review of `issue-0d975cbad110` (`game-dll-build` at
  `game_build`, elapsed `61.017s` vs a `60.0s` budget,
  wait_id `game-dll-build:2026-12-03T19:34:33.561Z`)

## Summary

Read-only review: no source edits, no build or test started, no fix or closure
claimed. The wait was a real build, not a detector false alarm; the flat-60s
budget is the recurring false positive and the dev-loop journal half of the
proof is missing.

- Actual build for this wait: attempt `game-dll-20261203T193433583333Z-7e4fff`,
  request `build-request-1f41bd0f6fb7`, source_generation 2, generation 992,
  status `ok`, total `280.023s` (worker `271.404s`), compile `238.083s`, link
  `12.762s`, object scan `16.576s`, publish `0.941s`, `queue_wait_max 69.577s`,
  compiled 8 / skipped 652. Completed 19:39:13.606Z.
- First TU (`vehicle-system.cpp`, 101.393s) finished only 19:36:22.903Z, so at
  the 60s trigger the worker was still compiling normally. The attempt was a
  real retry after the 19:32 preflight failure, not a no-op.
- Slowest TUs: `vehicle-system.cpp` 101.393s, `vehicle-hud.cpp` 62.748s,
  `server-policy-module.cpp` 62.720s, `vehicle-test-driver.cpp` 52.706s,
  `vehicle-commands.cpp` 52.557s. Resource sidecar: 261 samples, mean host CPU
  93.353%, peak 100%, minimum available memory ~439.7 MB (context only; not
  attributed as the cause).
- Acceptance: wait_id/stage/reason/elapsed/request/evidence present, but
  `evidence.build_id` is the stale `latest_successful_build_id`
  (`2026-12-02T11:50:21...`) and `generation` is null; corrected with
  `related_build`. Exactly one wake for this occurrence: PASS (retries are
  adapter-launch retries, not duplicate wakes).
- Journal half of the proof MISSING: no `dev-loop.wait.over_budget` or
  `dev-loop.wait.reviewer-wake` row for this wait in any retained
  `logs/**/dev-loop/events.jsonl`. Prior root journal `20261203_191550` ends
  19:17:27.878Z, next root run `20261203_193622_01` starts 19:36:22, so the
  19:35 wait fell in the inter-run gap while the (pre-19:39) daemon had no
  active run journal. Most likely `events_path=None` early-return variant
  (`dev-loop.py:2351-2353`; wait rows at `dev-loop.py:3938-3948`) — inference,
  not a captured error. Same class as `issue-6e2d7b91e7d9`.

## Evidence

- `python devscripts/agent-coord.py issue review issue-0d975cbad110 --verdict confirmed-real-build-wait;normal-duration-not-stall;journal-half-missing`
- `python devscripts/agent-coord.py issue context issue-0d975cbad110 --build game-dll-20261203T193433583333Z-7e4fff`
- Occurrence appended to `issue-6e2d7b91e7d9` (missing wait journal rows) and
  `issue-84c584957e65` (late wake dispatch: ~13m55s queued-to-final-launch)
- `.dev/build-timings/game-dll-20261203T193433583333Z-7e4fff.json` and
  `.res`.json` (attempt id, 280.023s, success, postmortem, resource samples)
- `.dev/agent-wake/events.jsonl` and
  `.dev/agent-wake/requests/wake-b3753a773943.json` (one wake, launch retries)
- `logs/2026-12-03/20261203_193622_01/dev-loop/events.jsonl`,
  `logs/2026-12-03/20261203_191550/dev-loop/events.jsonl` (gap between runs;
  no wait rows for this occurrence)
- `docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-0d975cbad110.md`

## Not proven

Build success is not behavior proof. The flat-60s-budget, journal-loss, and
wake-dispatch fixes are recommendations or already-tracked issues only; no
runtime behavior is claimed and no code was edited in this activation. The next
discriminating check is the measured/progress-aware wait rule proposed on
`issue-e044a931c54b` / `issue-7d3dcfd7433b`: flag only after no stage/timeline
advance for N seconds plus a measured per-class budget.
