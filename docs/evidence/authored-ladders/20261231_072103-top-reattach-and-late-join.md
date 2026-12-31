# Authored ladders — top reattachment fix and late-join wire state

Date: 2026-12-31. Issue: `issue-85972a461f00`. Rule: `R-LADDER-01`.

## Identity

- Final published generation **1752**: `build/game/generation-1752/game-g1752.dll`, SHA-256 `34616635ee0dd367e90a0e2055fbd23512bcefaea8d8529a933c2ee60690964b`, build request `build-request-4a5a5cf97f64`, attempt `game-dll-20261231T074408925251Z-ea51cc`.
- Resident EXE artifact rebuilt for the matching ServerPlayer layout: `2026-12-31T07-40-12.041170Z` (`exe-build-20261231T023924-4be4f2e7`, SHA-256 `D0284707DD94B823377769DCF112C5EB173DE01B7491EBBFB2BC5F740DD4556C`).
- Shared movement kernel source: `src/physics/movement/movement-step.cpp` (attach requires positive face approach `approach > 0.15`; negative approach is only valid for descending while already attached; fresh wrong-side input emits `ladder.attach_rejected` reason `wrong_side`). Wire state: `src/network/schema/packet-snapshot.h` (`ladderIdHash`, 8-bit attach serial, state byte; compact entity 187->193 bytes, 6-entity chunk 1190 bytes), `src/network/multiplayer-interpolation.cpp` (`ladder.client.attach` / `ladder.client.detach`), `src/network/server-players.cpp` and `src/physics/physics-mini.cpp` (event emission including rejection).

## Play Test top reattachment proof (generation 1752)

- Scenario `authored_ladder_top_reattach_v1`: **PASS 6/6**, run `20261231_080316`, project `game_authoring_ladder_top_e`.
  Result: `logs/2026-12-31/20261231_080316/scenario-results/authored_ladder_top_reattach_v1-scenario-authored_ladder_top_reattach_v1-032e2536.json`.
- Assertions: `A-ATTACH` count 1 (source-filtered to `src/physics/physics-mini.cpp`), `A-NO-REATTACH` count 1 / maximum 1, `A-TOP-EXIT` passed, `A-ATTACH-REJECTED` count 1, `A-RETURNED` count 1, `A-NO-CRASH` count 0.
- Journal (`logs/2026-12-31/20261231_080316/client-01/events.jsonl`): `ladder.attach` on `ladder_top` entry `climb`; `ladder.detach` reason `top`; `ladder.attach_rejected` reason `wrong_side`; no reattachment while forward input remained held at the unlanded top.
- Screenshot: `logs/2026-12-31/20261231_080316/client-01/screenshots/1771-ladder_top_exit.png`.
- Earlier generation-1750 run `20261231_071542` also passed 6/6 with the same behavior; the generation-1752 run is the final pinned evidence.

## Two-client late-join ladder proof (generation 1752)

- Isolated run `20261231_080347` with `server-01`, `client-01`, `client-02` on `config/maps/authored_ladder_latejoin_mp_proof.json` (60 m authored ladder `ladder_jump` at `[6, 0, 30.5]`, size `[1.2, 0.3, 60.0]`, anchored, non-solid). Client-02 joined after client-01 attached mid-climb.
- Journals: `logs/2026-12-31/20261231_080347/server-01/events.jsonl`, `client-01/events.jsonl`, `client-02/events.jsonl`. Harness result: `C:\Users\guita\AppData\Local\Temp\opencode\ladder_latejoin_result.json` (`errors: []`).
- Server authoritative: `ladder.attach` tick 172; `ladder.climb` at 4.0 m/s; one attach total; `ladder.detach` reason `top` tick 1071.
- Client-02 late-join state: `ladder.client.attach` tick 654 with `joined_mid_climb=true`, `actor_id=1`, `ladder=ladder_jump`, `ladder_id_hash=1903695930`, `attach_serial=1`, `climb_velocity_z=4.0`, position `[5.9939, -1.3000, 19.0370]`, source `late_join_snapshot`; `ladder.client.detach` tick 1300 reason `top`, position `[5.9939, -1.2554, 62.1558]`.
- Client-02 remote-player samples: `late_join_mid_climb_1` attached serial 1 z 23.004; `late_join_mid_climb_2` attached serial 1 z 25.106; `late_join_after_detach` detached serial 1 z 29.669, `ladder_detach_reason=2` (top).
- Both client journals have **0** `network.reliable.session-mismatch` events after the cold EXE/DLL realignment.
- Screenshot: `logs/2026-12-31/20261231_080347/client-02/screenshots/225-ladder_late_join_client02.png`.
- Earlier generation-1750 run `20261231_072103` produced the same late-join attach/detach behavior (`joined_mid_climb=true`, serial 1); generation 1752 is the final pinned evidence.

## Limitations

- Human visual acceptance is separate and not claimed.
- The late-join fixture uses a dedicated server map fixture, not an in-editor listen-server remote join.
