# Build-wait review: issue-72db4738859c

## Date

2026-12-03

## Agent

`build-wait-reviewer`

## Session

- Wake: `wake-c0f8568f8ba0` (queued 2026-12-03T22:47:00.401Z, codex launch
  22:47:24.795Z, opencode fallback launched 22:57:02.456Z)
- Work: bounded read-only review of `issue-72db4738859c` (`game-dll-build` at
  `game_build`, elapsed `60.659s` vs a `60.0s` budget,
  wait_id `game-dll-build:2026-12-03T22:45:59.226Z`)

## Summary

No source edits, no build or test started, no fix or closure claimed. The wait
was a real, actively compiling build, not a detector false alarm. The real cost
was three large changed TUs plus host resource starvation; the record defects
(stale build identity, late fallback wake) are already tracked on their owning
issues.

- Waited-on attempt `game-dll-20261203T224559292523Z-559735` (request
  `build-request-f54e78dc3a5c`, agent `npc-tuning-proof`, generation 1011)
  started 22:45:59 and completed 22:50:25: total `266.6s`, success. At the
  60.659s fire no TU had completed yet (first at 22:49:42.229Z, ~212s in), so
  the over-60s wait is true, not a hang.
- Build cost: compile 245.54s, link 5.566s, publish 2.029s, object scan 0.165s.
  changed_sources = `src/interaction/interaction-system.cpp`,
  `src/network/vehicle-networking.cpp`, `src/npc/npc.cpp`; compiled=4 /
  skipped=662; no header fanout. Slowest TUs: npc.cpp 243.059s,
  vehicle-networking.cpp 238.934s, interaction-system.cpp 211.724s — each
  single TU alone exceeds the 60s budget.
- Build-note expected 300s, so the postmortem class is `under` (overrun
  `-33.424s`). Only the 60s wait budget was exceeded.
- Resource context: mean host CPU 99.433%, peak 100%, minimum available memory
  ~1020 MB; worker capacity oscillated 8 -> 3 -> 2 -> 1
  (`host_saturated_aggressive_jobs`, jobs_final 1). Context only, not an
  established root cause.
- Acceptance met: wait_id/stage/reason/elapsed/request_ids/started_utc present;
  readiness `ready` (missing=[]); `reason` readable this time; exactly one
  issue for this wait_id; exactly one reviewer wake queued
  (`wake-c0f8568f8ba0`), with both `dev-loop.wait.reviewer-wake` and
  `dev-loop.wait.over_budget` rows for this wait_id.
- Identity defect recurred: `evidence.build_id=2026-12-03T21:14:40.778409Z`
  (stale `latest_successful_build_id`) and `evidence.generation=null` while the
  in-flight attempt was `game-dll-20261203T224559292523Z-559735` / generation
  1011. Occurrence appended to `issue-6e08d89b55e3`; related_build on this issue
  corrected to the real attempt.
- Wake dispatch latency: queue-to-usable ~10m02s vs the <=5 min target (codex
  primary exited, opencode fallback drained at 22:57:02Z). Same pattern as
  `issue-84c584957e65`; occurrence appended there.
- Systemic: five `game-dll-build` wait issues were created in this hour
  (`issue-18452729c0e8`, `issue-f969930dce43`, `issue-094c136175d6`, this one,
  `issue-b0bbb290e71f`) — the flat 60s budget sits below a single large-TU
  compile, so any build touching npc.cpp is guaranteed to file its own issue.

## Evidence

- `python devscripts/agent-coord.py issue review issue-72db4738859c --verdict
  confirmed-real-wait;proof-complete;stale-build-id;systemic-flat-60s-budget;not-a-stall`
- `python devscripts/agent-coord.py issue context issue-72db4738859c --build
  game-dll-20261203T224559292523Z-559735`
- Occurrence appended to `issue-6e08d89b55e3` (stale build identity) and
  `issue-84c584957e65` (late fallback wake dispatch)
- `.dev/build-timings/game-dll-20261203T224559292523Z-559735.json` and
  `.resource.json` (attempt id, 266.6s, phase breakdown, worker capacity,
  resource samples, postmortem class `under`)
- `logs/2026-12-03/20261203_220224/dev-loop/events.jsonl`
  (`dev-loop.wait.over_budget` and `dev-loop.wait.reviewer-wake` for
  `game-dll-build:2026-12-03T22:45:59.226Z`, plus
  `dev-loop.game-generation.ready` 22:50:25.805Z)
- `.dev/agent-wake/events.jsonl` (one `wake.queued` for `wake-c0f8568f8ba0`,
  codex launch, retry, opencode launch)
- `docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-72db4738859c.md`

## Not proven

Build timing is not behavior proof. The stale-identity fix
(`issue-6e08d89b55e3`), the fallback-wake fix (`issue-84c584957e65`), and the
compile/queue-wait reduction (`issue-136d4553ff92`) remain recommendations on
their owning issues only; no runtime behavior is claimed and no code was edited
in this activation. The next discriminating check is a new over-budget wait
whose `evidence.build_id`/`generation` match the in-flight DLL attempt, with a
fallback wake dispatched within the <=5 min target.
