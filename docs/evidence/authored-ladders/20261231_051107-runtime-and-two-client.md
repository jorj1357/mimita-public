# Authored ladders — shared player runtime and two-client proof

Date: 2026-12-31. Issue: `issue-85972a461f00`. Rule: `R-LADDER-01` in `docs/specs/movement/ladders.md`.

## Identity

- Final generation **1743**: `build/game/generation-1743/game-g1743.dll`, SHA-256 `ad7f20d62df5fde31faee4c2e9331712a1dc9ef1c8d827d45c19cd51a11ca42a`, build request `build-request-590acdf13e48` (note `1cf4dce4396d`).
  Generation 1742 (`build-request-20a946ddf055`, DLL `177f85627f28552742a776e11d18ecd5842e69d3c616203ee1d5059910e4cfea`) added the `agent.remote_players` client diagnostic used to sample the mirrored remote player on client-02.
- Shared movement source: `src/physics/movement/movement-step.cpp` (`applyLadderMovement`), `movement-types.h`, `player-movement-state.h`, `movement-conversion.cpp`, `src/physics/physics-mini.cpp`, `src/network/server-players.cpp`, `src/mapeditor/map-editor.cpp`, `src/editor/creative-authoring.cpp`. No second movement system was added.

## Player Play Test proof (single client, generation 1743)

- Climb/exit/removal scenario `authored_ladder_climb_v1`: **PASS 12/12**, run `20261231_051347`, project `game_authoring_ladder_climb_p`.
  Result: `logs/2026-12-31/20261231_051347/scenario-results/authored_ladder_climb_v1-scenario-authored_ladder_climb_v1-0558a6af.json`.
- Jump-off scenario `authored_ladder_jump_v1`: **PASS 6/6**, run `20261231_051421`, project `game_authoring_ladder_jump_c`.
  Result: `logs/2026-12-31/20261231_051421/scenario-results/authored_ladder_jump_v1-scenario-authored_ladder_jump_v1-471fb118.json`.
- Real Play Test events in each run:
  - `ladder.attach` entry `climb` on `ladder_climb` / `ladder_jump`.
  - `ladder.climb` samples at speed 3.99–4.0 m/s with rising height.
  - `ladder.detach` reasons `top` and `bottom`; removal mid-climb produced `ladder.detach` reason `removed` after `editor.request.completed` `world.delete` of `ladder_climb`.
  - `ladder.jump_off` with `ladder.detach` reason `jump`; snapshot `ladder_jump_off` position `[6.29, -6.25, 6.03]`, velocity `[0, -4.5, -1.4]` after the jump impulse.
  - Pose snapshots: `ladder_top_exit` `[7.72, -0.70, 4.30]`, `ladder_bottom_exit` `[6.74, -13.03, 2.31]`, `ladder_removed` `[5.40, -1.30, 2.31]`.
- Screenshots: `logs/2026-12-31/20261231_051347/client-01/screenshots/3763-authored_ladder_climb_mid.png` (mid-climb before removal) and `logs/2026-12-31/20261231_051421/client-01/screenshots/1777-authored_ladder_jump_mid.png` (attached mid-ladder before jump-off).
- Failure/negative coverage in the same scenarios: bottom-entry guard, removal mid-climb, missing-ladder detach is covered by the removal reason, no `process.crash` event, and scenario assertions fail when any event is absent.

## Two-client proof (generation 1743)

- Isolated test run `20261231_051107` with `server-01`, `client-01`, `client-02` on the shared map fixture `config/maps/authored_ladder_mp_proof.json` + `assets/maps/authored_ladder_mp_proof.glb` (authored ladder `ladder_jump` at `[6, 0, 4.5]`, size `[1.2, 0.3, 8.0]`, anchored, non-solid).
- Journals: `logs/2026-12-31/20261231_051107/server-01/events.jsonl`, `client-01/events.jsonl`, `client-02/events.jsonl`.
- Numeric report: `docs/evidence/authored-ladders/20261231_051107-two-client-measure.json`.
- Server authoritative events: `ladder.attach` tick `1774`; `ladder.climb` height `1.79/3.79/5.79/7.79 m` at speed `4.0 m/s`; `ladder.detach` reason `top` tick `1894`.
- Client-01 local prediction matched server authoritative climb positions on 16 sampled ticks with **max position difference 0.0 m** and speed `3.99999 m/s` vs server `4.0 m/s`.
- Client-02 observed the mirrored remote player via 11 `agent.remote_players` samples during the climb: z rose from **2.356 m to 10.028 m** (Δz `7.672 m`), median vertical rate **3.998 m/s** (mean 3.874 m/s including the first ramp/attach sample), max horizontal deviation from the ladder face `(x 6.0026, y -1.3000)` was **0.0701 m**, and max residual against linear interpolation of server climb samples was **0.266 m** (snapshot latency).
- The client-02 samples were taken while client-01 held forward input for the full 4 s command. After the top `ladder.detach`, the held forward input pulled the actor back into the ladder volume near the top, producing repeated attach/top-detach while falling; the clean single-client jump/removal proofs are the Play Test scenarios above. No crash occurred in the two-client run.

## Known limitations left open

- NPC ladder capability/routing is not implemented yet.
- A client joining mid-climb and explicit ladder state fields (ladder id/serial/attach state on the wire) were not separately tested; the two-client proof observes the shared movement result mirrored through existing player snapshots.
- `teleport` does not clear an attached ladder state; teleporting a climbing player can leave a stale attach/reconciliation oscillation (observed while resetting the two-client test). Removal mid-climb (`world.delete`) does clear it.
- Holding climb input at a ladder top with no landing surface re-attaches near the top instead of latching only after release; a top cooldown or platform check may be needed after the NPC slice.
- Human visual acceptance is separate and not claimed here.
