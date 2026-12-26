# Player hybrid boundary (phase 2) and one-TU build latency investigation

- Session ID: work-e53ec10f3b41
- Owner: player-fanout
- Issue: issue-25f5d7eea1d8 (build-latency evidence also appended to issue-136d4553ff92)
- Status: published generation 1610; compiler fan-out measured; 45 focused tests pass; isolated generation-1610 join/snapshot run passed

# Decision record

## Change: Move cold Player-owned vocabulary behind owners/handles

- Problem and observed evidence: the generation-1603 compiler depfile graph (715 sources, 815 depfiles, flags `3f416bac0ae7226a`) showed that `class Player`'s by-value members were the dominant remaining fan-out transmitter: `physics/collision-primitives.h` 300, `map/map-mesh-types.h` 292, `physics/movement/movement-types.h` 282, `vip/vip-appearance.h` 270, `entities/avatar-rig.h` 266, `entities/actor-body.h` 258, `avatar/avatar-cosmetic-types.h` 245, `debug/structured-log.h` 243, `combat/weapon-runtime-types.h` 235, `entities/animation-clip-types.h` 235, `combat/weapon-bounce-mode.h` 233, `gui/hud/chat-state.h` 233, `physics/movement/actor-final-pose-state.h` 233, `physics/physics-body-types.h` 233, and `entities/player.h` 233. Investigation of every Player member that forced a large include found three genuine unneeded header dependencies and a set of cold presentation/configuration members that did not need to be complete inside `player.h`.
- Options considered:
  1. Move the same type definitions into another header while keeping the same by-value members was rejected because the replacement header inherits the same 233-300 dependent fan-out and gives no real compile saving.
  2. Put hot simulation fields (`pos`, `vel`, ground/jump/dash/freeze/contact/input state) behind pointers was rejected because it adds indirection in the 60 Hz loop for little header dependency benefit.
  3. Split wire structs, change packet layouts, or alter object serialization was rejected because network and ABI contracts must remain unchanged.
  4. Chosen option: keep hot simulation state by value; move animation configuration vocabulary to a new owner header; move `PendingPlayerModel` (tinygltf/JSON) to the model loader header; make `mCosmetics` an immutable shared vector behind the existing get/set methods; make `ActorChatState`, `WeaponCollisionRuntimeDebug`, `ActorFinalPoseState`, `ActorBodyState` opaque value handles with deep-copy semantics; store `AvatarRig` and VIP appearance/style behind immutable/shared/opaque handles with accessors. Player copy/move semantics remain value-equivalent and Player construction initializes body state eagerly where its reset depends on live configuration.
- Why this option: it removes complete-type dependencies from `player.h` without changing gameplay, packet IDs, wire sizes, copy semantics, or runtime ownership. Each new header is included only by its real users; the compiler depfiles prove the reductions.
- Falsifiable check: after a published build, compiler depfiles must show lower fan-out for the moved/reduced headers, no diff to `src/host/generated/packet-registry-v1.h`, passing focused tests, and a pinned generation-1610 runtime join with zero missed snapshots. Checked in generation 1610 below.
- Rollback: per-field rollback by restoring the by-value member and its include in `player.h`, removing the wrapper class and its out-of-line definitions, and restoring the affected consumer accessors. Packet and configuration data require no migration.
- Specification decision: `docs/architecture/headers/header-hygiene.md` R-HEADER-USAGE-01, Decision 2026-12-26 (Player hybrid boundary phase 2).

## Change: Investigate one-TU build latency (no build-tooling edits)

- Problem and observed evidence: build `game-dll-20261226T031616359001Z-785185` (generation 1595, changed `src/host/vr-openxr.cpp`) reported 23.528 s total (postmortem wall 24.394 s) while actual compilation was 1.407 s.
- Options considered: changing the build tool was rejected for this session because build-latency work is separately owned and must not be mixed with Player ownership; ignoring the fixed gates was rejected because the packet/network gates are correctness gates for network changes; guessing from the compile time alone was rejected because it does not identify the dominant stages.
- Chosen option: reconstruct the complete attempt from `.dev/build-timings/<attempt>.json/.jsonl`, request lifecycle, and worker metrics, append the evidence to `issue-136d4553ff92`, and keep any build-tooling changes for a separate scoped task.
- Why this option: it produces measured stage attribution without risking the shared build pipeline during a broad Player rebuild.
- Falsifiable check: the sum of measured pre-worker, worker, request, and link/publish stages must account for the reported total and identify which stage dominates. Checked below (pre-worker gates ~12.7 s, worker ~10.6 s, request/queue ~2.5 s; compile 1.4 s).

# Measurements

Baseline generation 1603 compiler graph (`baseline-graph.json` from `build/game/objects/3f416bac0ae7226a`, 815 depfiles/715 sources) versus generation 1610 graph (`post-graph.json`, 861 depfiles/715 sources/718 headers, revision `cced25bf5bbfc0ed8c30041571c39e1d379f08557bdf159048ac95e2858a66a0`, 0 stale):

| Header | Before | After | Delta |
|---|---:|---:|---:|
| `src/avatar/avatar-cosmetic-types.h` | 245 | 41 | -204 |
| `src/gui/hud/chat-state.h` | 233 | 25 | -208 |
| `src/combat/weapon-bounce-mode.h` | 233 | 12 | -221 |
| `src/entities/avatar-rig.h` | 266 | 117 | -149 |
| `src/entities/animation-clip-types.h` | 235 | 36 | -199 |
| `src/vip/vip-appearance.h` | 270 | 157 | -113 |
| `src/entities/actor-body.h` | 258 | 92 | -166 |
| `src/physics/movement/actor-final-pose-state.h` | 233 | 98 | -135 |
| `src/entities/player.h` | 233 | 228 | -5 |
| `src/map/map-mesh-types.h` | 292 | 287 | -5 |
| `src/physics/physics-body-types.h` | 233 | 228 | -5 |
| `src/physics/collision-primitives.h` | 300 | 298 | -2 |
| `src/combat/weapon-runtime-types.h` | 235 | 231 | -4 |
| `src/physics/movement/movement-types.h` | 282 | 280 | -2 |
| `src/entities/player-animation-types.h` (new) | 0 | 34 | +34 |
| `src/combat/weapon-collision-debug.h` (new) | 0 | 9 | +9 |
| `src/entities/player-model-load.h` (new) | 0 | 1 | +1 |
| `src/entities/player-avatar-animations.h` | 28 | 28 | 0 |
| `src/entities/player-animation-config.h` | 4 | 4 | 0 |

`config/header-fanout-allowlist.json` was ratcheted to the measured generation-1610 maxima for the reduced headers above (plus previously added headers now measurably lower). Six pre-existing growth entries were not raised: `pch.h` 697 > 629, `movement-types.h` 280 > 277, `structured-log.h` 244 > 243, `ui-system.h` 133 > 115, `terminal.h` 132 > 114, `game-state.h` 127 > 113.

# Exact ownership changes

- `src/entities/player.h` no longer includes `animation-clip-types.h`, `avatar-cosmetic-types.h`, `chat-state.h`, `weapon-bounce-mode.h`, `avatar-rig.h`, `actor-body.h`, `actor-final-pose-state.h`, `vip-appearance.h`, `tinygltf/tiny_gltf.h`, or `<nlohmann/json.hpp>`. It forward-declares the moved types and stores:
  - `const AvatarAnimationSet* animationSet` (unchanged pointer shape);
  - `std::shared_ptr<PendingPlayerModel> mPendingModel` (now forward-declared);
  - `std::shared_ptr<const std::vector<CosmeticSlot>> mCosmetics` behind existing `getCosmetics()` / `setCosmetics()` plus `clearCosmetics()`;
  - `PlayerChatState chatState` (deep-copy wrapper over forward-declared `ActorChatState`);
  - `PlayerWeaponCollisionDebug weaponCollisionDebug` (deep-copy wrapper over forward-declared `WeaponCollisionRuntimeDebug`);
  - `PlayerFinalPoseState finalPose` (deep-copy wrapper over forward-declared `ActorFinalPoseState`);
  - `PlayerBodyState body` (deep-copy wrapper over forward-declared `ActorBodyState`, constructed eagerly in `Player` construction to preserve configuration-dependent reset timing);
  - `std::shared_ptr<const AvatarRig> mAvatarRig` behind `avatarRig()` / `setAvatarRig()` / `clearAvatarRig()`;
  - `PlayerVipStateHandle m_vip` behind `vipAppearance()` / `vipStyleDetail()` accessors.
- New headers: `src/entities/player-animation-types.h` owns `AvatarStateMap`, `AvatarAnimationSet`, `AxisLock`, `WeaponPoseConfig`, `LayeredAnimConfig`, `PoseOverlayConfig`, `DashPoseConfig`, `FreezePoseConfig`, and `PlayerProceduralConfig`; `src/entities/player-model-load.h` owns `PendingPlayerModel` and its tinygltf/JSON includes; `src/combat/weapon-collision-debug.h` owns `WeaponColliderDebugSphere`, `WeaponColliderDebugCapsule`, `WeaponColliderDebugBox`, and `WeaponCollisionRuntimeDebug`.
- `Player` copy semantics remain deep value copies for body, chat, final-pose, VIP, and weapon-collision-debug state; cosmetics and avatar rig are immutable shared values, so copying a Player shares immutable data and replacing it allocates a new value without mutating other copies.
- `player-animation-config.h` and `player-avatar-animations.h` now include the animation-types/avatar-rig headers instead of `player.h`; `player.h` remains the Player-specific owner only.

# Exact files changed by this session

New headers:
- `src/entities/player-animation-types.h`
- `src/entities/player-model-load.h`
- `src/combat/weapon-collision-debug.h`

Modified core/owner files:
- `src/entities/player.h`, `src/entities/player.cpp`, `src/entities/player-animation.cpp`, `src/entities/player-animation-config.h`, `src/entities/player-avatar-animations.h`, `src/entities/player-loader.cpp`, `src/entities/player-render.cpp`, `src/entities/aim-commands.cpp`
- `src/avatar/avatar.cpp`, `src/avatar/avatar-atlas.cpp`
- `src/combat/weapon-collision-config.cpp`, `src/combat/weapon-system.cpp`, `src/combat/weapon-swordsword.cpp`
- `src/physics/physics-mini.cpp`, `src/physics/movement/physics-gravity.cpp`, `src/physics/movement/actor-triangle-solver.cpp`, `src/physics/movement/physics-collision-glb-body.cpp`, `src/physics/movement/physics-collision-body.cpp`, `src/physics/movement/actor-collision-mesh.cpp`
- `src/network/multiplayer-context.h`, `src/network/multiplayer-reconcile.cpp`, `src/network/multiplayer-tick.cpp`, `src/network/multiplayer-interpolation.cpp`, `src/network/multiplayer-shots.cpp`, `src/network/community-match-client.cpp`
- `src/engine/engine-tick-net.cpp`, `src/engine/engine-tick-combat.cpp`, `src/engine/engine-tick-ui-game-hud.cpp`
- `src/main-systems.cpp`, `src/terminal/terminal-debug-toggles.cpp`, `src/terminal/player-commands.cpp`, `src/terminal/vip-commands.cpp`
- `src/game/gamemode-manager.cpp`, `src/game/main-menu-command-module.cpp`
- `src/debug/debug-visuals-scene.cpp`, `src/render/render-player.cpp`, `src/ragdoll/ragdoll-mode.cpp`, `src/mapeditor/map-editor.cpp`, `src/sim/simulate-tick.cpp`, `src/devtools/scenario-recorder.cpp`
- `src/auth/auth-system.cpp`, `src/gui/hud/chat-bubble.cpp`, `src/gui/hud/player-nameplates.cpp`, `src/gui/menus/menu-avatar-preview.cpp`, `src/duel/duel-queue.cpp`, `src/duel/duel-ui.cpp`
- `config/hot-reload/packet-ledger.json` (line references after edits; `packets=89` unchanged), `config/header-fanout-allowlist.json`, `docs/architecture/headers/header-hygiene.md`
- `docs/issues/tech-debt/20261225-investigate-minimum-achievable-c-header-fanout-a-issue-25f5d7eea1d8.md` (append-only issue update)

# Build evidence

- Failed convergence attempts (shared object cache; each failed on the first direct complete-type error exposed by the new boundaries):
  - `game-dll-20261226T173908209616Z-050300` (request `build-request-b7f7bc8e6f88`): compile failed, 13 compiled/562 skipped/1 failed/216 cancelled, compile 61.359 s, total 101.089 s; `player.cpp` static const `WeaponCollisionRuntimeDebug` needed value-init `{}`.
  - `game-dll-20261226T174235794309Z-825cc7` (request `build-request-f97dbe8825cc`): compile failed, 61/574/1/160, compile 166.119 s, total 184.156 s; `aim-commands.cpp` lost complete `Player` through `player-avatar-animations.h`.
  - `game-dll-20261226T175144683878Z-8228ff` (request `build-request-699cc21e10d3`): compile failed, 7/562/1/226, compile 62.405 s, total 92.789 s; `multiplayer-tick.cpp` stale `rp->second.vipStyleDetail` field.
  - `game-dll-20261226T175619599316Z-b4b6d5` (request `build-request-7f38c4c7e294`): compile failed, 91/562/1/136, compile 242.921 s, total 259.598 s; `main-menu-command-module.cpp` needed complete `ActorChatState` for map clear.
  - `game-dll-20261226T180635588468Z-fce6ae` (request `build-request-94db610e2e29`): compile failed, 22/653/1/116, compile 70.823 s, total 86.272 s; `main-systems.cpp` needed complete `AvatarAnimationSet`.
- Published generation 1610: `game-dll-20261226T181013677916Z-bc19cf` (request `build-request-128375837db2`): compiled 122, skipped 674, failed 0, cancelled 0; total 308.475 s, compile 284.184 s, link 5.410 s, object scan 2.174 s, publish 0.441 s; published `build/game/generation-1610/game-g1610.dll` at `2026-12-26T18:15:21.736Z`, revision `cced25bf5bbfc0ed8c30041571c39e1d379f08557bdf159048ac95e2858a66a0`.
- Postmortems are embedded in `.dev/build-timings/game-dll-20261226T181013677916Z-bc19cf.json` and `logs/2026-12-26/20261226_170150/dev-loop/events.jsonl` (`dev-loop.game-generation.ready`). Build 1610 postmortem: peak host CPU 100%, min free RAM 363.3 MB, slowest TUs `map-editor.cpp` 74.407 s, `server-gamemode.cpp` 63.918 s, `luau-script-host.cpp` 46.337 s.

# Runtime and tests

- `python -m unittest` on `test_packet_registry_codegen.py`, `test_udp_transport_buffer.py`, `test_game_build_snapshot.py`, `test_header_rebuild_cost.py`, `test_dependency_graph_gate.py`: 45 tests passed.
- `python devscripts/packet_registry_codegen.py --check`: `ok packets=89`; generated `src/host/generated/packet-registry-v1.h` unchanged.
- `python devscripts/check-reference-coverage.py` and `check-control-coverage.py`: exit 0, 31 items consumed, 0 known gap/missing/no proof.
- Isolated runtime run `20261226_181713` via root dev-loop, pinned EXE build `2026-12-26T03-38-38.587791Z` (sha256 `5bba56f3...`) and game generation 1610 (`game-g1610.dll`, sha256 `6c1cf889bee40f09cbbae989a8e8b4c90687f2a6125727d78d2ddc68bcf7bd1c`):
  - Server and client both recorded `game.host.probe.started` generation 1610 and loaded `game-g1610.dll`.
  - Client `network.client.join.accepted` assigned player 1; `network.client.snapshot.applied` reached 6752 received snapshots with `snapshots_missed: 0`, `remote_npcs: 9`, `entity_count: 10`, latest `server_tick: 3190`; server snapshot builds/sends had `failed_chunks: 0`.
  - Client terminal command `agent.snapshot player-fanout-check` was delivered and completed at tick 2567.
  - Journals: `logs/2026-12-26/20261226_181713/server-01/events.jsonl` and `.../client-01/events.jsonl`; run manifest `.../run.json`. Own test run stopped with `--stop-test-run 20261226_181713`; PIDs 28388 and 29904 exited; no other run was modified.

# Build latency investigation (separate scope)

Measured from generation-1595 build `game-dll-20261226T031616359001Z-785185` (changed `src/host/vr-openxr.cpp`, 1 TU):
- Request/queue: requested 03:16:14.329Z -> approved +0.364 s -> queued +0.431 s -> building +1.301 s -> attempt start +0.417 s (2.554 s seal-to-start).
- Pre-worker gates before worker launch (03:16:16.883 -> 03:16:29.600): 12.716 s, including manifest/snapshot ~0.2 s, packet_registry_codegen 1.264 s, `network_regression:test_network_trace` 3.302 s, `network_regression:test_packet_registry_codegen` 1.757 s, driver writes ~0.39 s, and Python/inter-stage overhead. The two network regression tests run unconditionally in `devscripts/dev_loop/game_build.py:2126-2129` even for non-network edits.
- Worker: launch to first output ~2.20 s; worker total 10.595 s: toolchain setup 1.459 s, object/dependency scan 2.235 s, compile phase 1.981 s (reported compile 1.407 s; `module-identity-provider.cpp` 1.180 s), LLD link 3.858 s (3.830 s linker for 795 inputs / 733,058,112 bytes), publish 0.467 s, coherence 0.115 s, identity/cache 0.031 s.
- Total 24.394 s postmortem (23.528 s coordinator total). Compilation is ~5.8% of total; fixed pre-worker gates (~12.7 s), monolithic link (~3.9 s), object-cache scan (~2.2 s), worker startup (~2.2 s), and toolchain setup (~1.5 s) dominate. Activation timestamp is not present in this build artifact and was not measured for 785185.
- A second measured sample `game-dll-20261226T035335122377Z-3d2f59` (2 TUs) was 25.021 s total with 10.278 s changed-source preflight and 1.56 s link, confirming the same fixed-overhead pattern.
- Separately scoped improvement candidates recorded in `issue-136d4553ff92`: cache or path-filter the unconditional network regression tests (~5.1 s on non-network single-TU builds), overlap pre-worker gates with snapshot/worker startup, reduce monolithic link inputs, optimize object scan, and record activation timestamp. No build-tooling code was changed in this session.

# Remaining unavoidable dependencies and next ranked opportunities

- Model/geometry by-value cluster: `collision-primitives.h` 298, `map-mesh-types.h` 287, `physics-body-types.h` 228. `Player` still stores `Mesh`, `PhysicalBody` (including `PhysicalBodyPart`), `TransformNode`, `Collider`, `BodyPart`, `Capsule`, and `CollisionTriangle` values because rendering, collision, ragdoll, and model loading access them across ~54 files/1,500 references. Moving this into an existing `PendingPlayerModel`/model-data owner behind a pointer is the largest remaining opportunity but requires an owner-level migration and spec.
- Weapon runtime map/state cluster: `weapon-runtime-types.h` 231, `weapon-definition.h` 161, `weapon-bounce-mode.h` 12. `Player::weaponRuntimes` is accessed in ~29 files/200 sites; moving the map to a dedicated per-player weapon-state owner is the next reduction but is a cross-owner change.
- Movement hot state: `movement-types.h` 280 because `Player` holds `MovementContactSet`, `MovementContactHistory`, `MovementAirDebug`, and `MovementSprintState` by value; splitting state/observation/config and moving per-tick contact state to the movement owner is required, with hot-path measurement.
- VIP residual: `vip-appearance.h` 157 remains in multiplayer-context/ServerPlayer/PlayerInfo/auth/duel/UI packet-data owners after Player stopped including it; further reduction requires separating wire/player-info VIP data from the rendering vocabulary.
- Rig/body/final-pose residuals: `avatar-rig.h` 117 remains in the avatar registry/definition owners, `actor-body.h` 92 in ServerPlayer/Npc owners, `actor-final-pose-state.h` 98 in Npc/final-pose solver owners.
- Player header itself is 228 active dependents; this is the real Player surface (152 direct sources plus headers), so lowering it further needs splitting Player's public API/consumer surface or additional pimpl-style ownership decisions on hot fields, not include cleanup.
