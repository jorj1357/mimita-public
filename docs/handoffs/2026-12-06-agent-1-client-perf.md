# Agent 1 — `client-perf` handoff

Read first: `AGENTS.md`, `docs/ROUTER.md`, `docs/handoffs/2026-12-06-performance-program-master.md`, this file.

## Mission
Build the measurement harness (client controlled by the shared NPC brain, third-person player camera), then make client rendering and hitches cheap, with runtime proof on the representative Payload scene.

## Locked behavior
- Follow objective = the **group objective (payload cart)**.
- Client actor = **full participant** (can die/respawn).
- Camera = **third-person player**.
- Mode is **generalized for normal play**, not test-only.

## Current state
- Phase 0 instrumentation is live (gen 1054/1057; new EXE). `client.frame.gate` has cpu/page-fault/swap/hitch; draw counters are real; `client.frame.hitch` fires.
- Outline for all-skin actors now uses the combined body mesh (gen 1059), built and runs; matched-scene proof pending.
- The test camera currently draws only 5 of 24 NPCs, so perf numbers are not representative.

## Owned files
`src/actor/player-ai.*`, `src/camera*`, `src/render/**`, `src/entities/player-render*`, `src/effects/**`, `shaders/**`, `src/engine/engine-tick-render.cpp`, `src/perf/perf-frame.cpp`.
Do not edit `src/npc/**` (Agent 2), `src/network/server-*` (Agent 2), or `devscripts/**` (Agent 3).

## Steps
1. **Measurement harness** (after Agent 2 publishes `src/npc/npc-brain.h`):
   - `PlayerAiController` calls `NpcBrain::decide` with the cart objective; converts `ActorIntent` to the existing `InputFrame` (same physics/weapons/network).
   - Add `player ai brain follow` (terminal) and a dev-loop test flag; add third-person player camera; record the mode in run identity.
   - Emit `actor.brain.decide` (actor, controller=npc-brain, objective, target, distance, produced intent).
2. **Representative run**: `mimita-pipes`, Payload, 24 NPCs; require `client.actors.budget` `npcs_drawn > 0` (ideally most of the group). Persist baseline numbers.
3. **Render slices** (one build each): effects batching/GPU particles (`EffectParts`), base frame (world/HUD/setup), remaining actor instancing. Targets: `NetworkEntities`/`PlayerBody`/`PlayerOutline`/`EffectParts` <= 1.0 ms each at 25 visible actors.
4. **Hitches/memory**: async asset streaming + PBO, shader precompile, no hot-frame readback/realloc; fix the client commit growth (1.19 -> 3.5 GB).
5. **Proof**: `client.frame.gate` p50/p95/p99/p99.99/max, per-scope before/after on the same camera/workload; 0 frames > 2x budget; stable commit.

## Baseline (for comparison)
- Real Payload 24-NPC run `20261205_235042`: p50 ~10.5 ms, 100% over 4.167 ms.
- Gen 1057 TDM `dust2cyberiav4` (`20261206_014524`): `NetworkEntities` 0.485, `PlayerBody` 0.109, `PlayerOutline` 0.135, `Swap` 0.828 ms/frame; ~597 draws/frame. (Not the target scene.)

## Build/run
- Build: note + `agent-coord build request --auto` + approve + `dev-loop --request agent-build`; delegate the wait. One build at a time.
- Run: `dev-loop --start-test-run --test-build-id <exe> --test-game-generation <gen> ... --visible`; stop only your own run.
- The isolated profile default map `atdm` is missing; pass `--test-map mimita-pipes`.

## Cautions
- Don't touch the human-owned live run `20261206_002739`.
- The combined body path does not punch per-part damage holes (pre-existing); note it if relevant.
- Code without a representative-scene runtime event is "code only"; don't mark it done.

## First action
Wait for Agent 2's `npc-brain.h`, then implement step 1 and produce the representative baseline run.
