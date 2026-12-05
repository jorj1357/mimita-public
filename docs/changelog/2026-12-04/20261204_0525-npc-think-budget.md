# NPC think budget and deferred decide queue (stage 1)

- Date: 2026-12-04
- Agent: `npc-tick-budget`
- Build: game DLL generation **1025** (attempt
  `game-dll-20261204T051213117634Z-8d4066`, request
  `build-request-a229c5756069`, note `de6431728d65`).
- Run: `20261204_051824` (`mimita-pipes`, payload, 24 NPCs, generation 1025),
  stopped after the server exited at t≈108.

## Problem

The payload server spent 48–89 ms/tick in NPC AI for 24 NPCs and ran at roughly
10–30 Hz instead of 60. One actor alone reached 34–44 ms (`navigator_ms`
33.8 ms), so the fixed tick could not fit the 16.67 ms frame.

## Change

Spec: `docs/specs/performance/server-tick-budget.md` section 7 and decision
log — 10 ms tick target, 4 ms non-NPC reserve, **6 ms NPC think pool**, per-NPC
credit `pool / living`, **0.1 ms minimum**, 2× credit cap, forced
target-invalidation thinks never deferred.

Implementation in `src/network/server-npcs.cpp`:

- per-tick credit top-up for every living NPC;
- forced (target invalid / no scan snapshot) think always allowed;
- scheduled or pending think allowed only while `spent_ms < pool`; otherwise the
  actor is marked `pending` and keeps its last decision;
- movement, collision, physics, damage, and position still run every tick;
- 1 Hz `npc.budget.window` with pool, per-NPC credit, think/skip/defer counts,
  spent/max think, queue depth;
- bounded `npc.think-queue` event on deferral;
- dead-actor budget cleanup.

## Measured result

`npc.budget.window` (run 20261204_051824):

- living 24, pool 6 ms, per-NPC 0.25 ms
- think ~5.4/tick, skipped ~18.6/tick, deferred ~3.9/tick
- spent 7.5–8.25 ms/tick, max single think 11.2–28.1 ms
- queue depth 0–5

The budget is enforced and decisions are deferred, but the tick target was
**not** met:

- `performance.server-tick-window`: total_avg p50 49.6 ms, p95 86.4 ms,
  total_max 174 ms; npc_avg p50 45.7 ms.
- `npc.phase-window`: collision 55 ms/s, physics 65 ms/s, decision 96 ms/s,
  sense 15 ms/s over the window.
- Host was at 98–100 % CPU with another build job active, so the run is not a
  quiet-host acceptance measurement.
- The server exited at t≈108 with no crash dump; the run is partial.

## Root cause of the remaining gap

The budget caps **decision** work, but the base per-NPC update (movement,
collision, physics, sense, pose) is still ~45 ms for 24 NPCs. Capping decisions
cannot reach 10 ms until that base cost is reduced or distant actors update on
a cheaper cadence.

## Not claimed

- 60 Hz / 10 ms p99 is **not** achieved by this stage.
- No worker-pool solver was added; stage 1 is the main-thread deferred queue.
  The spec keeps the worker-pool stage for the next change because the heavy
  path touches shared NPC/nav state.

## Next steps

1. Quiet-host rerun: no builds, no Roblox/Blender/Edge, confirm the base cost.
2. LOD the base update for far/idle actors (cheaper movement/collision or
   interpolated position), while players/contacts remain every tick.
3. Off-tick worker for path solving plus a per-NPC hard slice.
4. Re-prove `performance.server-tick-window` p99 ≤ 10 ms.
