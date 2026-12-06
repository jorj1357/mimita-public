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

## Agent suggestion

### 2026-12-05T23:55:43.596Z — payload-npc-tick-planning

Planning direction from user (2026-12-05; contexts codex-workmode-payload-npc-plan-20261205-1 and -2): treat sustained authoritative tick rate and Payload NPC behavior as one measured scenario, but separate acceptance claims. Existing evidence in this issue shows generation 1025 / run 20261204_051824: 24 NPCs on mimita-pipes, NPC phase p50 45.7 ms and total p50/p95 49.6/86.4 ms; decision deferral did not recover 60 Hz because movement/collision/physics remained expensive. Plan must first establish clean-host matched baseline and stage timings, then keep all authoritative movement/collision/damage each tick while reducing measured base NPC cost; do not increase expensive full-think cadence as a proxy for aggression. User wants attackers and defenders to engage continuously and attack each other more often, with cart approach goals checked in full XYZ. Runtime goal should use the existing 60 Hz fixed tick contract and server-tick-budget 10 ms p99 target, with exact run/build/generation, NPC count and host pressure.

## Agent suggestion

### 2026-12-06T00:53:59.326Z — spec-governance-npc-nav

Measured baseline 2026-12-06 from run 20261205_235042 (mimita-pipes payload, 24 NPCs, source revision e424ba): steady-state performance.server-tick-window total_avg_ms p50 26.131, p95 50.136; within-window total_p95_ms p50 46.117, p95 131.950; 90-97% of ticks over 16.67ms. Inside the NPC/world phase: npc_sim 8.82ms/tick, projectiles 7.47ms/tick, physical_contact 2.82ms/tick, melee 0.15ms/tick, impacts 0.14ms/tick. npc.server-phase-window ai_ms 8.52ms/tick, total 9.16ms/tick; npc.budget.window shows the think pool deferring many thinks. The 4.29s first-tick Recast query is a startup stall, not steady state. Direction: keep movement/collision/damage on every fixed tick; instrument per-tick world sub-phase maxima; remove pathological stalls and blocked/partial-route replans first, then attack the largest remaining owner (currently projectiles, then contact). The historical 50ms median is not this build; 26ms median / 50ms p95 is the current baseline.
