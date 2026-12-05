# issue-067bf728d818: Investigate Payload server rate below 60 Hz

## Human report (verbatim, immutable)

> also, issue on payload  servr hz, its not 60hz, need to invesitgate what is making it so slow


## Deferred

### 2026-11-21T15:28:44.471Z — payload-arcade-collision-fix

Reason: Queued follow-up after the active Payload Arcade collision repairs and runtime proof attempt; retain as a claimable issue for subsequent work.
Until: (not set)

## Attempt

### 2026-12-04T05:12:04.561Z — npc-tick-budget

Source: build (build-request-a229c5756069:requested)
Hypothesis: NPC think budget + deferred decide queue to keep movement/damage at 60 Hz and cap the tick at 10 ms
Result: unknown
Files: src/network/server-npcs.cpp, docs/specs/performance/server-tick-budget.md
Build: build-request-a229c5756069 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-04T05:20:54.031Z — npc-tick-budget

NPC think budget stage 1 (generation 1025, run 20261204_051824, mimita-pipes, 24 NPCs): npc.budget.window shows pool 6 ms, per-NPC credit 0.25 ms, ~5.4 thinks/tick, ~18.6 skipped, ~3.9 deferred, spent 7.5-8.25 ms/tick, max single think 11-28 ms. Decision work is now deferred, but performance.server-tick-window still measured total_avg p50 49.6 ms / p95 86.4 ms and npc_avg p50 45.7 ms before the server exited at t~108 (no dump). Base per-NPC movement/collision/physics remains the bottleneck; host was at 98-100 percent with another build. 10 ms p99 not achieved; needs LOD/base-cost work and a quiet-host rerun.
