# Authored ladders — final player, NPC and two-client proof

Date: 2026-12-31. Issue: `issue-85972a461f00`. Rules: `R-LADDER-01` and `R-NPC-NAV-01`.

## Identity

- Final generation **1747**: `build/game/generation-1747/game-g1747.dll`, SHA-256 `1dd40c6974c5fa40c5d4a3335132af3aa4d4d2cbd7c1e6010ae5c6bd97cfc37e`, build request `build-request-9bc140599919`.
- Shared movement source: `src/physics/movement/movement-step.cpp` (`applyLadderMovement`), `movement-types.h`, `player-movement-state.h`, `movement-conversion.cpp`, `src/physics/physics-mini.cpp`, `src/network/server-players.cpp`, `src/mapeditor/map-editor.cpp`, `src/editor/creative-authoring.cpp`, `src/terminal/player-commands.cpp`.
- NPC source: `src/npc/npc-surface.*` (`NavCapability::Ladder`), `src/npc/npc-navigation-settings.*` (`allow_ladders`), `src/npc/npc-navigator.cpp` (local planner ladder links, climb waypoint, `ladder.npc.route`, `ladder.npc.unsupported`), `src/npc/npc-traversal.*` (`TraversalType::Ladder`), `src/npc/npc.cpp` (ladder steering guards), `config/actor-presets/counter_strike.json` (`allow_ladders: true`).
- No second movement system was added; NPC climb execution uses the same shared movement kernel and `MovementLadderState` as players.

## Player Play Test proof (generation 1747)

- Climb/exit/removal scenario `authored_ladder_climb_v1`: **PASS 12/12**, run `20261231_060200`, project `game_authoring_ladder_climb_q`.
  Result: `logs/2026-12-31/20261231_060200/scenario-results/authored_ladder_climb_v1-scenario-authored_ladder_climb_v1-4f8f5076.json`.
- Jump-off scenario `authored_ladder_jump_v1`: **PASS 6/6**, run `20261231_060254`, project `game_authoring_ladder_jump_d`.
  Result: `logs/2026-12-31/20261231_060254/scenario-results/authored_ladder_jump_v1-scenario-authored_ladder_jump_v1-046515d6.json`.
- Events in the Play Test runs: `ladder.attach` entry `climb`; `ladder.climb` samples at speed 3.99–4.0 m/s with rising height; `ladder.detach` reasons `top` and `bottom`; removal mid-climb produced `ladder.detach` reason `removed` after `editor.request.completed` `world.delete` of `ladder_climb`; `ladder.jump_off` with `ladder.detach` reason `jump`; no `process.crash`.
- Pose snapshots: `ladder_top_exit` `[19.08, 22.33, 2.31]`, `ladder_bottom_exit` `[6.75, -13.17, 2.31]`, `ladder_removed` `[5.40, -1.30, 2.31]`; jump snapshot `ladder_jump_off` `[6.29, -5.77, 5.90]`, velocity `[0, -4.5, 5.6]`.
- Screenshots: `logs/2026-12-31/20261231_060200/client-01/screenshots/3678-authored_ladder_climb_mid.png` and `logs/2026-12-31/20261231_060254/client-01/screenshots/1767-authored_ladder_jump_mid.png`.
- Top exit now mounts across the ladder plane to the inward side (thickness/2 + face offset + 0.85 m) so an actor lands on a platform behind the ladder rather than falling back down the approach side; `teleport` clears any attached ladder state.

## NPC ladder Play Test proof (generation 1747)

- Scenario `authored_ladder_npc_v1`: **PASS 13/13**, run `20261231_060108`, project `game_authoring_ladder_npc_g`.
  Result: `logs/2026-12-31/20261231_060108/scenario-results/authored_ladder_npc_v1-scenario-authored_ladder_npc_v1-09e6d133.json`.
- Fixture authored in Play Test: solid platform `npc_ladder_platform` `[12, -7.4, 3.0]` size `[4.4, 5.2, 5.0]` (top `z=5.5`) and non-solid authored ladder `npc_ladder` `[12, -10.0, 3.0]` size `[1.2, 0.3, 5.0]`.
- Server-context project script (`scripts/npc_ladder.luau`, `@capabilities actor.spawn, actor.remove, npc.request_goal, log.event`) spawns `npc_climber` with role `counter_terrorist` (`actor_preset=counter_strike`, `allow_ladders=true`) and `npc_noladder` with role `bloodtest_npc` (no actor preset, `allow_ladders` default false), gives both a `nothing` loadout to remove combat perturbation, and requests the same top-platform goal `[12, -7.0, 7.25]`.
- Supported NPC events:
  - `ladder.npc.route` ladder `npc_ladder`, actor `104`, route nodes `2` (later replans `3`).
  - `ladder.attach` actor `npc_climber`, ladder `npc_ladder`, tick `212`; no `left_volume` detach (air-strafe suppression fix).
  - `ladder.climb` speed `3.97 m/s`, height `1.91 m` (tick 240) and `3.90 m` (tick 270), position `[12.14, -11.30, 6.21]`.
  - `ladder.detach` reason `top` tick `286`; `npc.goal.outcome` `reached` at `[11.98, -8.14, 7.31]` with distance `1.137 m` (tolerance `1.2`).
- Unsupported NPC events:
  - `ladder.npc.unsupported` actor `105`, ladder `npc_ladder`, reason `capability_disabled`, `allow_ladders=false`, at `[9.5, -13.0, 2.31]`.
  - No `ladder.attach` or `ladder.climb` for `npc_noladder` (assertion `A-NOLADDER-NO-ATTACH`); goal never reached.
- Screenshots: `logs/2026-12-31/20261231_060108/client-01/screenshots/3004-npc_ladder_climb.png` and `3904-npc_ladder_platform.png` show the NPCs at the authored ladder/platform.
- The NPC's local planner adds `NavCapability::Ladder` edges only when `allow_ladders` is enabled; the climb waypoint is placed on the ladder center/top-exit height and held until the body reaches top-exit height; traversal uses `TraversalType::Ladder`, progress is measured vertically, and ledge/wall/jump/air-strafe guards are suppressed on the ladder route.

## Two-client proof (generation 1747)

- Isolated test run `20261231_061029` with `server-01`, `client-01`, `client-02` on map fixture `config/maps/authored_ladder_mp_proof.json` + `assets/maps/authored_ladder_mp_proof.glb` (authored ladder `ladder_jump` `[6, 0, 4.5]`, size `[1.2, 0.3, 8.0]`, anchored, non-solid).
- Journals: `logs/2026-12-31/20261231_061029/server-01/events.jsonl`, `client-01/events.jsonl`, `client-02/events.jsonl`.
- Numeric report: `docs/evidence/authored-ladders/20261231_061029-two-client-measure.json`.
- Server authoritative: `ladder.attach` tick `1246`; `ladder.climb` height `0.99/2.99/6.99 m` at speed `4.0 m/s`; `ladder.detach` reason `top` tick `1365`.
- Client-01 prediction matched server climb positions on 18 sampled ticks with **max position difference 0.0 m**, speed `3.99999` vs `4.0 m/s`.
- Client-02 `agent.remote_players` snapshots during the climb (s03–s15, 13 samples) show z rising from `2.770 m` to `9.568 m` (later top-exit sample `10.079 m`, peak `10.209 m`), mean vertical rate **3.978 m/s** / median **4.007 m/s**, max horizontal deviation from the ladder face **0.1131 m**, max residual against server climb interpolation **0.437 m**. After top exit the actor crossed to the inward side (`+y`) and fell because the MP fixture has no top platform; held forward input re-attached on the inward side, producing a reverse climb. Clean jump/removal behavior is covered by the single-client Play Test scenarios.
- The second client joined a dedicated server run whose server was already active; the dev-loop `start_second_client` readiness gate waited for a late `network.mode.active` event that is not re-sent to late joiners, so the test harness bypassed that gate after verifying `client-02` received snapshots and remote player state. This is a test-harness gap, not a game behavior claim.

## Remaining limitations

- Human visual acceptance is separate and not claimed.
- Editor Play Test with a remote client joining the listen-server room was not scripted; two-client proof uses the dedicated server map fixture.
- The unsupported NPC still emits `ladder.npc.unsupported` repeatedly while its goal remains active (bounded by a 120-tick per-actor/ladder rate limit); it does not attach or complete the ladder route.
- The two-client MP fixture has no top platform, so post-top landing is proven by the NPC Play Test platform rather than the dedicated fixture.
- Explicit ladder wire state (ladder id/serial on the network protocol) and mid-climb join were not added; replication continues through existing player movement/snapshot state.
