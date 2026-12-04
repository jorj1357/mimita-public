# Build-wait review: issue-f969930dce43

## Date

2026-12-03

## Agent

`build-wait-reviewer`

## Session

- Wake: `wake-5aef90fb05a5` (queued 2026-12-03T22:17:36.015Z, codex launch
  22:17:38.629Z, opencode fallback launched 22:32:55.177Z)
- Work: bounded review of `issue-f969930dce43` (`game-dll-build` at
  `game_build`, elapsed `60.198s` vs a `60.0s` budget,
  wait_id `game-dll-build:2026-12-03T22:16:35.176Z`)

## Summary

Read-only review: no source edits, no build or test started, no fix or closure
claimed. The wait was a real, actively compiling build, not a detector false
alarm. The real cost was compile work from a header-fanout rebuild plus host
resource starvation; the record defects (stale build identity, late fallback
wake) are already tracked on their owning issues.

- Waited-on attempt `game-dll-20261203T221635256014Z-e623a2` started
  22:16:35.256Z and completed 22:30:05.147Z: total `809.892s`, success,
  generation 1009 (`build/game/current.json` generation 1009 `status=ready`,
  published 22:30:05.132Z). At the 60.198s fire it was compiling, so the
  over-60s wait is true.
- Build cost: compile 779.85s, link 7.041s, object scan 8.325s, publish 0.807s,
  changed_source_preflight 114.506s. Only `src/game/server-runtime-module.cpp`
  changed, but 96 TUs compiled / 570 skipped because 32 TUs were invalidated
  as "missing or invalid dependency file" (npc/network/render/...), consistent
  with the queued `npc.h`/`npc-behavior.h` fanout-rebuild note `36f0858e53a5`
  (header_fanout 101) running beside the P0 note `cb093f2c3af9` (expected 120s).
  Postmortem class `over-5x`: 809.892s vs 120s, overrun 689.892s.
- Resource pressure: mean host CPU 98.32%, peak 100%, minimum available memory
  47.1 MB; per-TU queue_wait max 636.634s, mean 330.029s. Slowest TUs:
  server-runtime-module.cpp 113.204s, server-gamemode.cpp 84.01s,
  weapon-rocket-launcher.cpp 75.642s — worker starvation / concurrent
  build+test contention, not a stuck build.
- Acceptance met: wait_id/stage/reason/elapsed/request_ids/started_utc present;
  readiness `ready` (missing=[]); one reviewer wake queued exactly once.
- Identity defect recurred: `evidence.build_id=2026-12-03T21:14:40.778409Z`
  equals `.dev/state.json latest_successful_build_id` (prior EXE artifact) and
  `evidence.generation=null` while the in-flight attempt was
  `game-dll-20261203T221635256014Z-e623a2` / generation 1009. `reason` was
  readable this time, unlike most prior occurrences.
- Wake dispatch latency: queue-to-usable ~15m19s vs the <=5 min target (codex
  primary exited, opencode fallback drained at 22:32:55Z). Same pattern as
  `issue-84c584957e65`.

## Evidence

- `python devscripts/agent-coord.py issue review issue-f969930dce43 --verdict
  confirmed-real-build;not-a-stall;compile-fanout-and-resource-pressure;acceptance-met;stale-build-id;late-wake-dispatch`
- `python devscripts/agent-coord.py issue context issue-f969930dce43 --build game-dll-20261203T221635256014Z-e623a2`
- Occurrence appended to `issue-6e08d89b55e3` (stale build identity; readable
  reason this time) and `issue-84c584957e65` (late fallback wake dispatch)
- `.dev/build-timings/game-dll-20261203T221635256014Z-e623a2.json` and
  `.resource.json` (attempt id, 809.892s, phase breakdown, queue_wait, resource
  samples, postmortem)
- `logs/2026-12-03/20261203_220224/dev-loop/events.jsonl`
  (`dev-loop.wait.over_budget` 22:17:38.696Z, `dev-loop.wait.reviewer-wake`
  22:17:38.694Z)
- `.dev/agent-wake/events.jsonl` lines 5608-5624 (one wake.queued, codex launch,
  retry, opencode launch)
- `docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-f969930dce43.md`

## Not proven

Build timing is not behavior proof. The stale-identity fix
(`issue-6e08d89b55e3`), the fallback-wake fix (`issue-84c584957e65`), and the
compile/queue-wait reduction (`issue-136d4553ff92`) remain recommendations on
their owning issues only; no runtime behavior is claimed and no code was edited
in this activation. The next discriminating check is a new over-budget wait whose
`evidence.build_id`/`generation` match the in-flight DLL attempt, with a readable
reason and a fallback wake dispatched within the <=5 min target.
