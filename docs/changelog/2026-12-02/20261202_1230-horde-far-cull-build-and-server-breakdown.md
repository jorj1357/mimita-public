# 2026-12-02T12:30Z — horde far-cull built + server breakdown

Agent: horde-perf-next (wake-0c86506a6a62)
Issue: issue-8bfc1ca56222
Handoff: docs/handoffs/2026-12-02-horde-60hz-240fps-continuation-handoff.md

## What changed

- Finished the unbuilt 150 m remote-actor far-cull (LOD tier 4) plus the already
  present 1 Hz `client.actors.budget` in `src/engine/engine-tick-render.cpp`.
  No new source edit was needed; the change was already in the working tree from
  `horde-60hz`. Cleared the stale approved `build-request-24a214b4dde3`, then
  approved and built `build-request-d66bb5ded2bf`.
- Build: game generation **965** published `build/game/generation-965/game-g965.dll`
  (compiled engine-tick-render.cpp 28.9 s, link 7.9 s, total 47.9 s). Postmortem:
  peak host CPU 100 %, min free 1713 MB → resource-pressure suggestion.
- Updated handoff §2/§4/§5 with the gen-965 result and the measured server
  per-tick breakdown.

## Evidence

- Pinned visible horde run `20261202_122704` (networking-validation, mode 44,
  dust2cyberiav4, exe `2026-12-02T11:50:21`, gen 965, focused 127 s).
- perf-watch: fps p50 29.2 vs gen-964 baseline `20261202_120725` 31.8; whole-run
  compare confounded (npcs_drawn 62.4/99 vs 44.0/99). Matched band drawn 55–72:
  p50_frame_ms 37.6 → 32.5 (~14 % better, below 20 % keep bar, no regression).
  Far-cull kept.
- Server (same run, 99 NPCs): tick_avg 33.5 ms, actual_hz 29.5, overruns 29/30.
  Per second: collision 189 ms, physics 242, decision 172, navigator 62,
  sense 29, untimed_tail 46. The 60 Hz miss is real compute (physics+collision
  ~14 ms/tick), not stalls.

## Not done / next

- Server bisect (structured-log.cpp likely leased by rl-event-trace-impl).
- Physics/collision candidate-reduction (needs spec, AGENTS 0e).
- Client per-actor batching / animation stride / shadow scope (needs visual proof).
