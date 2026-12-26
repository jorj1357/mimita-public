# Header fanout reduction implementation

- Session ID: ses_d50a81884ffeefN7NLhR3J711q
- Owner: header-fanout-impl
- Issue: issue-25f5d7eea1d8
- Context: ctx-d5280ca3d466
- Status: published generation 1594 and 1595, focused tests passing, isolated runtime proof completed

# Decision record

## Change: Split C++ hubs, vocabulary headers, and the packet umbrella

- Problem and observed evidence: the clean dependency graph for generation 1576 (`build/game/objects/efd78c1734aaf4da`, flags `efd78c1734aaf4da`, 714 active sources, 702 headers) showed broad compile-time fan-out: `packets.h` 176 dependents, `protocol` schema headers 176-180, `config.h` 280, `debug-log.h` 272, `physics-types.h` 308, `weapon-types.h` 289, `weapon-collision-config.h` 250, `actor-final-pose.h` 250, `avatar.h` 262, `chat-bubble.h` 256, `map_common.h` 218, `replay-factory.h` 128, `replay-camera.h` 126, `weapon-viewmodel.h` 128, `duel.h` 102. These counts came from compiler `.d` depfiles, not lexical include scans. Evidence is in `issue-25f5d7eea1d8` and the saved clean graph under the approved temp directory.
- Options considered:
  1. Split wire structs, pack fields differently, or change enum underlying types/layouts to make more by-value members forward-declarable was rejected because changing protocol, ABI, or object-layout contracts for a compile-time metric is unacceptable.
  2. Add duplicate declarations or parallel schema copies per domain was rejected because duplicating owners can drift from the real struct/enum definition.
  3. Move includes by lexical scanner output alone was rejected because lexical scans and name matches cannot prove compiler dependency removal.
  4. Chosen option: remove only unused facade edges, forward-declare legal reference/pointer hub parameters, move vocabulary types into narrow single-owner headers, add direct includes at actual consumers, and migrate packet IDs/structs into `network/schema` domain headers while keeping `packets.h` as an umbrella.
- Why this option: it reduces compiler-observed fan-out without changing runtime behavior, packet IDs, wire sizes, packing, serialization, public function signatures, or object layouts, and every merged edge was validated by a full DLL compile/link.
- Falsifiable check: after publication, compiler depfiles must show the measured fan-out reductions for the split headers while `src/host/generated/packet-registry-v1.h` remains byte-identical (89 packets), `packet_registry_codegen.py --check` passes, focused tests pass, and a pinned runtime join applies snapshots with zero misses. Checked: generation 1594 build `game-dll-20261226T031152568014Z-468149` published; generated packet header had no diff; isolated run `20261226_032041` joined and applied 6934 snapshots with 0 missed; 39 focused Python tests passed.
- Rollback: revert the include changes and the two generated/allowlist files per file list below; no data or schema migration is involved. The packet ledger is regenerated from source.
- Specification decision: `docs/architecture/headers/header-hygiene.md` (R-HEADER-USAGE-01) and `docs/specs/networking/networking.md` (packet layout split implementation note).

# Measurements

Clean compiler graph comparison: generation 1576 baseline (`clean-graph.json`, 714 sources) versus generation 1594 post-change (`post-graph-1594.json`, 715 sources, 809 depfiles, 0 stale). Both counts are active game TUs per compiler depfiles.

| Header | Before | After | Delta | Note |
|---|---:|---:|---:|---|
| `src/physics/physics-types.h` | 308 | 0 | -308 | umbrella now empty of active dependents |
| `src/physics/collision-primitives.h` | 0 | 300 | +300 | new vocabulary header and floor |
| `src/combat/weapon-types.h` | 289 | 0 | -289 | split into definition/runtime headers |
| `src/combat/weapon-runtime-types.h` | 0 | 235 | +235 | new runtime types header |
| `src/combat/weapon-definition.h` | 0 | 161 | +161 | new definition header |
| `src/combat/weapon-bounce-mode.h` | 0 | 233 | +233 | tiny enum split from collision config |
| `src/combat/weapon-collision-config.h` | 250 | 6 | -244 | enum moved out |
| `src/combat/weapon-viewmodel.h` | 128 | 31 | -97 | hub narrowing |
| `src/combat/weapon-system.h` | 99 | 25 | -74 | hub narrowing |
| `src/physics/movement/actor-final-pose.h` | 250 | 7 | -243 | state split |
| `src/physics/movement/actor-final-pose-state.h` | 0 | 233 | +233 | new state header |
| `src/config.h` | 280 | 65 | -215 | debug-log edge removed and stale direct includes cleaned |
| `src/debug/debug-log.h` | 272 | 248 | -24 | facade narrowed |
| `src/debug/structured-log.h` | 245 | 243 | -2 | direct includes migrated |
| `src/avatar/avatar.h` | 262 | 40 | -222 | cosmetic/value state split |
| `src/avatar/avatar-cosmetic-types.h` | 0 | 245 | +245 | new cosmetic vocabulary header |
| `src/gui/hud/chat-bubble.h` | 256 | 23 | -233 | state split and hubs narrowed |
| `src/gui/hud/chat-state.h` | 0 | 233 | +233 | new chat state header |
| `src/map/map_common.h` | 218 | 158 | -60 | mesh edge removed |
| `src/map/map-mesh-types.h` | 305 | 292 | -13 | direct includes added at consumers |
| `src/physics/config.h` | 231 | 117 | -114 | unused hub edges removed |
| `src/physics/chunk-size.h` | 0 | 178 | +178 | new constant header |
| `src/physics/collision-mesh-types.h` | 0 | 164 | +164 | new mesh types header |
| `src/physics/collision-owner-kind.h` | 0 | 164 | +164 | new owner-kind header |
| `src/physics/physics-body-types.h` | 0 | 233 | +233 | new body types header |
| `src/network/packets.h` | 176 | 0 | -176 | umbrella has no active dependents |
| `src/network/schema/packet-ids.h` | 0 | 38 | +38 | packet IDs/tombstones moved here |
| `src/network/schema/packet-header.h` | 180 | 139 | -41 | wire header schema |
| `src/network/schema/packet-common.h` | 180 | 141 | -39 | shared schema enums/limits |
| `src/network/schema/packet-combat.h` | 180 | 136 | -44 | combat schema |
| `src/network/schema/packet-gamemode.h` | 180 | 69 | -111 | prerequisite includes narrowed |
| `src/network/schema/packet-player.h` | 180 | 119 | -61 | player schema including moved structs |
| `src/network/schema/packet-session.h` | 176 | 11 | -165 | session schema including moved structs |
| `src/network/schema/packet-snapshot.h` | 180 | 120 | -60 | snapshot schema |
| `src/network/schema/packet-vehicle.h` | 176 | 2 | -174 | vehicle schema |
| `src/network/schema/packet-physical.h` | 176 | 91 | -85 | physical schema |
| `src/network/schema/packet-luau.h` | 176 | 2 | -174 | luau schema |
| `src/network/schema/packet-input.h` | 176 | 89 | -87 | input schema |
| `src/network/schema/packet-chat.h` | 176 | 75 | -101 | chat schema |
| `src/network/schema/packet-avatar.h` | 176 | 73 | -103 | avatar schema |
| `src/network/multiplayer-context.h` | 130 | 89 | -41 | hub narrowed |
| `src/world/world.h` | 179 | 140 | -39 | hub narrowed |
| `src/camera.h` | 160 | 125 | -35 | hub narrowed |
| `src/replay/replay.h` | 153 | 70 | -83 | hub narrowed |
| `src/replay/replay-factory.h` | 128 | 22 | -106 | hub narrowed |
| `src/replay/replay-camera.h` | 126 | 6 | -120 | hub narrowed |
| `src/game/duel.h` | 102 | 27 | -75 | hub narrowed |
| `src/host/abi/game-host-abi.h` | 170 | 121 | -49 | hub narrowed |
| `src/entities/player.h` | 250 | 233 | -17 | direct includes and forward declarations |
| `src/entities/avatar-rig.h` | 283 | 266 | -17 | transitive cleanup |
| `src/entities/actor-body.h` | 275 | 258 | -17 | transitive cleanup |
| `src/entities/animation-clip-types.h` | 252 | 235 | -17 | transitive cleanup |
| `src/vip/vip-appearance.h` | 287 | 270 | -17 | transitive cleanup |
| `src/physics/movement/movement-types.h` | 298 | 282 | -16 | transitive cleanup |

Remaining top floors (measured, post generation 1594): `pch.h` 697 (forced include), `collision-primitives.h` 300, `map-mesh-types.h` 292, `movement-types.h` 282, `vip-appearance.h` 270, `avatar-rig.h` 266, `actor-body.h` 258, `debug-log.h` 248, `avatar-cosmetic-types.h` 245, `structured-log.h` 243, `weapon-runtime-types.h` 235, `animation-clip-types.h` 235, `weapon-bounce-mode.h` 233, `player.h` 233, `chat-state.h` 233, `physics-body-types.h` 233, `actor-final-pose-state.h` 233, `chunk-size.h` 178, `collision-mesh-types.h` 164, `collision-owner-kind.h` 164, `weapon-definition.h` 161. These are retained real users or by-value state floors, not unused includes. `config/header-fanout-allowlist.json` was ratcheted to the measured gen-1594 values for the touched/reduced headers and records the 12 new headers above the 100-dependent limit. Six pre-existing allowlist growth entries unrelated to this work remain untouched (maxima were not raised): `pch.h` 697>629, `movement-types.h` 282>277, `actor-body.h` 258>257, `ui-system.h` 133>115, `terminal.h` 132>114, `game-state.h` 127>113; gate reports them as `growth`.

# Build evidence

- Baseline generation 1576 (`game-dll-20261225T070724946200Z-7b1430`): 280 compiled, 514 skipped, total 728.014 s, compile 703.747 s, link 5.646 s.
- Failed integration attempts while converging the header split (shared tree and cache, some requests owned by peer agents):
  - `game-dll-20261226T023212790680Z-00be61`: pre-worker packet ledger drift after line shifts.
  - `game-dll-20261226T023349477926Z-c4ad5a`: compile failed on `streamed-world-layer.h` missing `Mesh`/`Vertex`; 373 compiled, 1 failed, compile 579.976 s, total 598.232 s.
  - `game-dll-20261226T024522921638Z-a97d0f`: compile failed on `DebugConfig` in `physics-mini.cpp` (`config.h` include resolved to `src/physics/config.h` instead of `src/config.h`); 86 compiled, 1 failed, compile 189.864 s, total 218.367 s.
  - `game-dll-20261226T025036735757Z-8d104f`: same `physics-mini.cpp` path-shadow failure; 17 compiled, 1 failed, compile 22.751 s, total 46.231 s.
  - `game-dll-20261226T025221666144Z-b2f71b`: same first-cause failure after full-scope rebuild; 651 compiled, 1 failed, compile 840.258 s, total 858.519 s.
  - `game-dll-20261226T030754960181Z-47ca14`: `replay-editor-commands.cpp` needed complete `Player` for `unique_ptr<Player>`; 55 compiled, 1 failed, compile 83.624 s, total 105.723 s.
  - `game-dll-20261226T031003943667Z-e62a35`: `replay-export.cpp` needed complete `Player`; 5 compiled, 1 failed, compile 15.99 s, total 32.794 s.
- Successful generation 1594: `game-dll-20261226T031152568014Z-468149` (request `build-request-b7e8c5e87d6e`), compiled 101, skipped 695, failed 0, total 200.441 s (postmortem wall 202.336 s), compile 168.852 s, link 5.928 s, published `build/game/generation-1594/game-g1594.dll` at `2026-12-26T03:15:15Z`.
- Successful generation 1595: `game-dll-20261226T031616359001Z-785185` (peer request, one TU `src/host/vr-openxr.cpp`), compiled 1, skipped 795, total 23.528 s (postmortem wall 24.394 s), compile 1.407 s, link 3.830 s, published `build/game/generation-1595/game-g1595.dll` at `2026-12-26T03:16:41Z`.
- Postmortems are embedded in `.dev/build-timings/<build-id>.json` and `logs/2026-12-25/20261225_232110_01/dev-loop/events.jsonl`. The main build note for the final integration build was `note_id=b6cff684dc76`; no compile errors remained in the published build.
- Note: generation 1594 compiled only the TUs still dirty after prior failed attempts had populated the object cache. The failed attempts' compile time is part of the migration cost, not a claim of saved runtime wall time. A matched single-header before/after wall-time experiment was not run; fan-out numbers are compiler depfile measurements.

# Runtime evidence

- Isolated test run `20261226_032041` started through the root dev-loop with pinned EXE artifact `2026-12-23T23-23-29.341033Z` (`mimita.exe` SHA-256 `bc65184ee52e7e58465d6947d68aa565752bc515247cfa7e70984de9860ada6b`) and `--test-game-generation 1594`; run manifest pinned game DLL `build/game/generation-1594/game-g1594.dll` (SHA-256 `22393246af183f208865784b840862056d5e3b899b88b3b5ec42d2d9fc7fb42c`).
- Journals: `logs/2026-12-26/20261226_032041/server-01/events.jsonl` and `logs/2026-12-26/20261226_032041/client-01/events.jsonl`; manifest `logs/2026-12-26/20261226_032041/run.json`.
- Evidence: the run entered the published generation 1595 swap (`game.generation.swap_end`, old_generation 1594 -> 1595) and client `network.client.join.accepted` occurred with assigned player 1. `network.client.snapshot.applied` recorded 6934 received snapshots with `snapshots_missed: 0`, latest `server_tick: 3281`, `remote_npcs: 9`, `entity_count: 10`; server `network.server.snapshot.send` 47 events with `failed_chunks: 0`. Terminal command `agent.snapshot fanout-check` was delivered and completed at tick 2928. Existing unrelated map/music missing-asset and nav-plan warnings were present, but no snapshot miss or join/network regression appeared.
- The owned test run was stopped with `--stop-test-run 20261226_032041`; processes 23448 and 26472 exited. The primary dev-loop run was not modified.

# Tests and checks

- `python -m unittest devscripts/quality/test_packet_registry_codegen.py devscripts/quality/test_udp_transport_buffer.py devscripts/quality/test_game_build_snapshot.py devscripts/quality/test_header_rebuild_cost.py`: 39 tests passed.
- `python devscripts/packet_registry_codegen.py --check`: `ok packets=89`; generated `src/host/generated/packet-registry-v1.h` has no diff.
- `python devscripts/check-reference-coverage.py`: exit 0, 31 items, 31 consumed, 0 known gap, 0 missing, 0 no proof.
- `python devscripts/check-control-coverage.py`: exit 0, same coverage summary.
- `python devscripts/dependency_graph.py build/game/objects/3f416bac0ae7226a --gate`: reproduced the post-change graph; only the six pre-existing growth entries above exceed their old maxima (not raised).

# Exact changes

New source headers (14):

- `src/audio/audio-buffer-analysis.h`
- `src/avatar/avatar-cosmetic-types.h`
- `src/combat/weapon-bounce-mode.h`
- `src/combat/weapon-definition.h`
- `src/combat/weapon-runtime-types.h`
- `src/gui/hud/chat-state.h`
- `src/network/schema/packet-ids.h`
- `src/physics/chunk-size.h`
- `src/physics/collision-constants.h`
- `src/physics/collision-mesh-types.h`
- `src/physics/collision-owner-kind.h`
- `src/physics/collision-primitives.h`
- `src/physics/movement/actor-final-pose-state.h`
- `src/physics/physics-body-types.h`

Core headers and source files edited (include/owner changes; some carry concurrent peer edits in the same working tree, noted where relevant):

- `src/debug/debug-log.h`, `src/debug/structured-log.h`, `src/debug/structured-log.cpp`
- `src/map/map_common.h`
- `src/physics/physics-types.h`, `src/physics/config.h`, `src/physics/movement/actor-final-pose.h`
- `src/combat/weapon-types.h`, `src/combat/weapon-runtime.h`, `src/combat/weapon-collision-config.h`, `src/combat/weapon-registry.h` (include line plus concurrent edits)
- `src/entities/player.h`, `src/avatar/avatar.h`, `src/gui/hud/chat-bubble.h`, `src/npc/npc.h`
- `src/terminal/terminal-state.h`, `src/game/resident-state-module.h`
- `src/network/packets.h`, `src/network/schema/packet-header.h`, `src/network/schema/packet-combat.h`, `src/network/schema/packet-player.h`, `src/network/schema/packet-session.h`, `src/network/schema/packet-gamemode.h`, `src/network/schema/packet-vehicle.h`, `src/network/schema/packet-physical.h`
- `src/network/multiplayer-context.h`, `src/network/server.h`, `src/network/server-gamemode.h`, `src/world/world.h`
- `src/ragdoll/ragdoll-mode.h` (one direct include plus concurrent peer edits; coordinated with `arm-presentation`)
- direct include/compile fixes: `src/replay/replay-editor-commands.cpp`, `src/replay/replay-export.cpp`, `src/terminal/replay-commands.cpp`, `src/network/multiplayer-tick.cpp`, `src/terminal/player-commands.cpp`, `src/world/streamed-world-layer.h`, `src/map/map-loader-mesh.h`, `src/map/map_render.h`, `src/map/map_loader.h`, `src/physics/physics-mini.cpp`, and the 13 `src/physics/movement/physics-*.cpp` files' relative `config.h` path fixes
- All 276 include-migration consumer files are listed with exact removed/added includes in `docs/changelog/2026-12-25/20261225-header-fanout-include-migrations.tsv` (includes same-window concurrent peer edits where their include lines overlap).

Tooling, generated data, and documentation:

- `devscripts/packet_registry_codegen.py`: packet ID source path is `src/network/schema/packet-ids.h`.
- `devscripts/protocol_inventory.py`: parse all `src/network/schema/packet-*.h` schemas.
- `devscripts/cpp-source-inventory.py`: network boundary inventory reads `packet-ids.h` and schema headers.
- `devscripts/live.py`: watch `src/network/schema/packet-ids.h`.
- `config/hot-reload/packet-ledger.json`: regenerated line references after moves; 173 lines changed, same 89 packets.
- `config/header-fanout-allowlist.json`: ratcheted measured maxima for reduced headers and added the new headers above the 100-dependent limit.
- `docs/architecture/headers/header-hygiene.md`: recorded the decision, retained floors, measurements, and remaining opportunities under R-HEADER-USAGE-01.
- `docs/specs/networking/networking.md`: append-only implementation note for `packet-ids.h` and the umbrella-only `packets.h`.
- `docs/issues/tech-debt/20261225-investigate-minimum-achievable-c-header-fanout-a-issue-25f5d7eea1d8.md`: append-only implementation report via coordinator issue suggestion.
