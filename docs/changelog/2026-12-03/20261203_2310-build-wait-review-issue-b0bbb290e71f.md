# Build-wait review: issue-b0bbb290e71f

## Date

2026-12-03

## Agent

`build-wait-reviewer`

## Session

- Wake: `wake-6d611d092f87` (created 2026-12-03T22:55:43.072Z, claimed
  23:03:20.907Z, attempts=2)
- Work: bounded read-only review of `issue-b0bbb290e71f` (`game-dll-build` at
  `game_build`, elapsed `61.018s` vs a `60.0s` budget,
  wait_id `game-dll-build:2026-12-03T22:54:41.477Z`)

## Summary

No source edits, no build or test started, no fix or closure claimed. The wait
was a real, actively compiling whole-game DLL build, not a hang: the flat 60s
`game_build` budget never has a chance against a normal multi-minute build.

- Waited-on attempt `game-dll-20261203T225441531716Z-be77f9` (request
  `build-request-3ec7e3edc087`, agent `survive-core`, generation 1012,
  source_generation 12) started 22:54:41.531Z and published at 23:02:01.878Z:
  total `440.351s`, success. compile 419.71s, link 7.43s, object scan 4.813s,
  publish 0.604s; compiled=32 / skipped=634; jobs=5.
- Over-budget is expected policy output: the 60s wait fired ~62.6s in while the
  first compile wave was still running (earliest TUs completed 22:55:39-40),
  then the build continued for another ~6 minutes.
- Dominant measured cost is build-slot starvation, not raw compile CPU:
  queue_wait_max `360.436s`, queue_wait_mean `169.287s`; mean host CPU
  `98.36%`, peak `100%`, minimum free memory `165.3 MB`; the dev-loop showed
  2 concurrent build jobs. Slowest TUs were server-gamemode.cpp 62.184s,
  infinite-world-runtime.cpp 59.732s, vehicle-system.cpp 52.708s,
  map-editor.cpp 52.615s, server-npcs.cpp 51.009s, but most wall time was queue.
- Acceptance met: wait_id/stage/reason/elapsed/build_id/generation/
  source_generation/request_ids/started_utc present; readiness `ready`
  (missing=[]); exactly one issue for this wait_id; exactly one reviewer wake
  queued (`dev-loop.wait.reviewer-wake` + `dev-loop.wait.over_budget`, both
  `queued=true`/`created=true`).
- Two record defects recurred (appended to their owning issues, no duplicates):
  - `changed_paths=[]` and `notes=[]` in `dev-loop.game-build.started` although
    32 TUs rebuilt on cache reason "dependency newer than object:
    src/network/server-gamemode.h", because the source snapshot was reused
    (`strategy=reused_snapshot_revision` from the prior attempt's snapshot).
    The postmortem then derived budget `8.0s` from `changed_sources=0` and
    classed the real header-fanout rebuild `over-5x` (overrun 432.351s).
    Appended to `issue-136d4553ff92`.
  - Stale wait identity + raw reason tail: `evidence.build_id=
    2026-12-03T21:14:40.778409Z` (latest successful EXE) and
    `evidence.generation=1011` (last publish) while the in-flight attempt was
    `be77f9` / generation 1012; `evidence.reason` is a mid-JSON tail of the
    scenario-server-playback TU row. Appended to `issue-6e08d89b55e3`.
- Wake dispatch latency: creation-to-claim ~7m38s (codex primary, opencode
  adapter launched), above the <=5 min target; occurrence appended to
  `issue-84c584957e65`.

## Evidence

- `python devscripts/agent-coord.py issue review issue-b0bbb290e71f --verdict
  confirmed-observability-recurrence` (review id 797)
- `python devscripts/agent-coord.py issue context issue-b0bbb290e71f --build
  game-dll-20261203T225441531716Z-be77f9`
- Suggestions appended to `issue-136d4553ff92` (changed_paths/notes carry on
  reused snapshot + postmortem budget), `issue-6e08d89b55e3` (stale identity /
  reason tail), `issue-84c584957e65` (wake dispatch latency)
- `.dev/build-timings/game-dll-20261203T225441531716Z-be77f9.json` and
  `.resource.json` (attempt id, 440.351s, phase breakdown, 32 compiled,
  queue_wait 360.436s, host CPU/memory, postmortem budget over-5x)
- `logs/2026-12-03/20261203_220224/dev-loop/events.jsonl`
  (`dev-loop.wait.over_budget` and `dev-loop.wait.reviewer-wake` for
  `game-dll-build:2026-12-03T22:54:41.477Z`; `dev-loop.game-build.started`
  notes/changed_paths empty; `dev-loop.game-generation.ready` 23:02:02)
- `.dev/agent-wake/requests/wake-6d611d092f87.json` (created/claimed window)
- `docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-b0bbb290e71f.md`

## Not proven

Build timing is not behavior proof. The reduced-budget/noise fix, the
changed_paths carry fix, the stale-identity fix, the reason-tail fix, and the
wake-dispatch fix remain recommendations on their owning issues; no runtime
behavior is claimed and no code was edited in this activation.
