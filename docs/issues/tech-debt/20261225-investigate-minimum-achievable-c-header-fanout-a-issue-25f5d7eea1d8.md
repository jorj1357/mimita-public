# issue-25f5d7eea1d8: Investigate minimum achievable C++ header fanout and produce an evidence-ranked refactor plan

## Human report (verbatim, immutable)

> can  u make an issue about header fanout and make it so liek  the issue 
> the agnet will trace and reserach super duper hard so that it knows exactl waht to move where to get header fanout to be as  little as possible like it will research adn 
> the lowest possible number and everrhign still works like
> if u can get 0 good
> or liek 1 
> but u make initial issue and promtp for another agent to expadn it thru looking thru the repo and getting as muhc info as posible like super duper resrarch


## Agent suggestion

### 2026-12-25T08:02:51.216Z — header-fanout-research

Research handoff for the next agent — expand this issue before implementation.

Goal
Find the minimum justified compile-time dependency footprint for each important C++ header. Aim for zero unnecessary transitive dependencies and, where the design permits, zero or one affected translation unit per header edit. Real consumers of shared declarations may require more. Establish and explain the lower bound for each header instead of promising zero or changing the public contract to hit a number.

Scope and authority
Read AGENTS.md, docs/ROUTER.md, docs/architecture/headers/header-hygiene.md (R-HEADER-USAGE-01), the live issue and issue-196c3045b4cb, the previous changelog docs/changelog/2026-12-25/20261225-header-fanout-reduction.md, and routed build, ABI and networking specs. Work on the shared checkout. This pass is research and issue expansion only. Do not edit C++ or start builds. If a proposed change crosses owners, identify the required spec update and seek the established review before implementation. Preserve other agents' work.

1. Establish the baseline
Record UTC, branch, source revision and dirty-state limitations, published generation, flags/config identity, depfile paths and build attempt/postmortem. Use python devscripts/dependency_graph.py --affected <header>, --usage <header> --usage-json and --usage-top 0. Capture reproducible commands and persisted results. Start with src/debug/structured-log.h, src/network/packets.h and src/physics/physics-types.h; then inventory the highest-impact project headers, including those with frequent edits. Check actual current compiler depfiles for stale/missing/duplicate TU records and mixed configurations. Report coverage and uncertainty. Separate direct includers, transitive affected TUs, header-to-header fan-in and actual compiled TUs. Do not treat lexical usage as compiler proof.

2. Trace every candidate deeply
For each high-impact header, trace include chains from representative affected .cpp files to the header, then enumerate all remaining paths for each proposed removal. Map exact symbols and file:line locations to their canonical definition and actual consumers. Check by-value members, base classes, sizeof, enums, templates and inline/constexpr bodies, macros, conditional includes, generated code, PCH, include order, namespaces and platform-specific paths. Check whether a declaration can legally be forward-declared and where complete types are required. Examine alternate paths and include cycles. Search all consumers before concluding a header is unused. Note when the compiler dependency cannot be justified from text alone.

3. Design the smallest safe moves
Compare specific alternatives for each candidate: remove an unused include, include the narrow owner at actual users, forward-declare legal reference/pointer types, move non-template implementation into an existing .cpp, or split stable declarations from implementation only if justified. Avoid duplicate types or parallel owners. State exactly which declarations/functions/includes move from which file to which file, which files must gain direct includes, and why. Examine public interfaces, layout/packing, alignment, packet IDs and serialization, DLL/hot-reload boundaries and ownership/lifetime. Preserve behavior and ABI. Record rejected options and reasons. Do not split wire structs or add wrapper layers merely to improve a metric.

4. Rank and quantify
For each proposal give current affected TU set/count, predicted removed and retained TU sets/counts, alternative include paths, expected residual minimum and confidence. Where possible calculate the union of TUs saved across proposals to avoid double counting. Use measured TU durations and recent header-change/build history to rank expected benefit, clearly distinguish summed parallel TU time from wall time, and report unknown edit frequency. Estimate one-time migration cost and risk. Compare incremental compile savings with link, publish and activation time. The one-second goal requires end-to-end evidence and may need separate architecture work.

5. Expand this issue with the research
Append evidence and a prioritized sequence of small implementation tranches. Each tranche needs exact file/symbol changes, dependencies on earlier tranches, expected TU-set delta, retained edges and their justification, risks, validation commands, relevant tests and a falsifiable acceptance check. Include a per-header table of observed count, predicted lower bound, confidence and evidence links. Record unknowns and next checks. Persist the full inventory in an appropriately linked durable report if it is too large for the issue. Explain any candidates where zero or one is impossible without a product/API decision.

6. Plan proof and stop at the research boundary
For future implementation, use the approved shared root dev-loop and build-note/approval gates. Compare matching before/after depfiles and actual compiled source sets with pinned generation/flags; record build postmortem phase times and resource pressure. Plan protocol/layout checks and relevant live runtime evidence where behavior can be affected. Never claim an unbuilt prediction as a measured saving. Do not start a build in this research pass. Leave implementation unclaimed until the evidence-ranked plan is ready for review.

## User context

### 2026-12-25T22:35:03.896Z — opencode

<!-- user-context:ctx-d5280ca3d466 -->
Context: `ctx-d5280ca3d466`
Source reference: `ses_d50a81884ffeefN7NLhR3J711q:msg_2af57e776001YvFarMcJZ4iSNJ`

```text
Claim issue-25f5d7eea1d8. Follow its research handoff thoroughly. Trace actual compiler dependencies and symbol ownership across the repository. Expand the issue with exact proposed file changes, predicted dependency reductions, unavoidable dependencies, risks and validation steps. Research deeply before implementation.
```

## Assignment

### 2026-12-25T22:36:36.023Z — header-fanout-plan

Owner: header-fanout-plan

## Agent suggestion

### 2026-12-25T23:00:55.503Z — header-fanout-plan

### 2026-12-25T23:20Z — header-fanout-plan — Baseline, compiler-depfile coverage, and provenance

Pass type: research and issue expansion only. No source edit, header move, compiler invocation, or build occurred in this pass. Worked on the shared checkout at branch `codex/creative-studio`, HEAD `c24bc7c6c6cd6816bf3321683ef17c6cb9e2d27a`, dirty working tree (36 `src` paths plus config/docs/devscripts modified by concurrent agents). The `src` tree is byte-identical to the generation-1576 build snapshot (`.dev/build-snapshots/game-dll-20261225T070724946200Z-7b1430/source`) except the generated `src/pch.h.gch`, so the generation-1576 depfiles describe current `src` content; non-`src` dirty files are outside this measurement.

Pinned artifact/baseline:
- generation `1576`, attempt `game-dll-20261225T070724946200Z-7b1430`, manifest revision `f7db917127cf5fe1e7fd85da0596a17ab59df7f2cb743a94765ae56de9b41ffa`, flags identity `efd78c1734aaf4da`, DLL `build/game/generation-1576/game-g1576.dll`.
- Postmortem: `.dev/build-timings/game-dll-20261225T070724946200Z-7b1430.json` (total 728.014 s; worker 727.161 s; compile 703.747 s, 280 compiled; skipped 514; link 5.646 s; publish 0.427 s; source_count 793). Slowest TUs: `src/mapeditor/map-editor.cpp` 122.887 s, `src/network/server-gamemode.cpp` 84.905 s, `src/creative/creative-video.cpp` 67.976 s, `src/gamemode/map-config.cpp` 65.126 s, `src/network/server-npcs.cpp` 55.720 s, `src/entities/player-loader.cpp` 53.112 s, `src/vehicles/vehicle-system.cpp` 51.102 s, `src/npc/npc.cpp` 47.691 s. Gen-1573 (`...87a246`) took 681.587 s for 135 compiled TUs; gen-1549 map-config.h edit (fanout 85) took 1028.551 s. Fan-out counts alone understate wall time: TUs that affect these slow sources dominate edit cost.
- Game-DLL source set: `build/source-manifest.json` has 1428 sources; `select_game_sources` selects 793 game-owned TUs (794 manifest game sources minus the excluded probe `src/game/probe/npc-target-probe-module.cpp`; 80 of the manifest game sources are external/luau or recast and are outside the `src/` project-header graph). The active internal game TU set used below is 713 TUs.

Measured commands and results (all reproduced from repo root; JSON captures were written only under the approved temp directory and are summarized durably here):
- `python devscripts/dependency_graph.py --top 60 --json <tmp>/baseline-graph.json` (default discovery): 2340 `.d` files = 1656 under `build/game/objects/efd78c1734aaf4da` + 684 under `build/obj-debug`; 783 parsed sources; 726 headers; 24 stale records. The 24 stale records are all old `build/obj-debug` entries no longer in `build/source-manifest.json` (legacy/test/probe sources such as `src/game/game-objects.cpp`, `src/network/client.cpp`, `src/world/world-query.cpp`, `src/__manifest_probe__.cpp`, selftests). This default scan is mixed-configuration and inflates counts slightly (e.g. +23 TUs on physics-types.h). Do not use default discovery for before/after proof.
- `python devscripts/dependency_graph.py build/game/objects/efd78c1734aaf4da --top 80 --json <tmp>/clean-graph.json`: 1656 depfiles, 714 parsed sources (713 active internal game TUs + out-of-build `src/rl_physics/rl_physics_cli.cpp`), 702 headers, stale_sources=1 (`rl_physics_cli`). The object cache contains multiple retained `.d`/`.o` variants per source (up to 68 per source; cache keyed by header signature); the tool selects the newest `.d` by mtime. Exact linked-object-to-source cross-check was not done in this pass; treat the chosen newest-depfile set as the compiler graph with that known limitation.
- Per-header probes: `python devscripts/dependency_graph.py build/game/objects/efd78c1734aaf4da --affected <header>` and `... --usage <header> --usage-json`. Results for the three named headers: structured-log.h affected 245 (direct sources 244 active / 255 lexical all-src; direct headers 2); packets.h affected 176 (direct active sources 30 / lexical 36; direct headers 6); physics-types.h affected 308 (direct active sources 22; direct headers 28). `--usage-top 0 --usage-json` scanned all headers in the graph. `--usage` counts are lexical direct-include hints only (it counts e.g. StructuredLogger in 252 direct cpp files including resident/bootstrap/probe); compiler affected counts are fewer. `--affected` counts are the authoritative TU set for a header edit.

What is observed vs inferred vs unknown:
- Observed: compiler `.d` coverage above; build identity/timings; lexical include edges and declaration mentions across `src`; snapshot equals current `src`.
- Inferred (hypotheses to compile): all predicted TU deltas below come from the clean compiler graph plus lexical reachability with the stated include edges removed/added; they are not built savings.
- Unknown / next checks: exact linked object mapping per generation (newest `.d` assumption); whether every lexical declaration mention needs the complete definition (compiler build confirms); hidden macro/typedef/transitive relies-on-include edges; future cross-agent edits in the dirty tree.

## Agent suggestion

### 2026-12-25T23:01:17.082Z — header-fanout-plan

### 2026-12-25T23:00Z — header-fanout-plan — Ranked inventory (observed clean compiler fan-out; top 60 project headers, >=98 affected TUs)

Legend: fan = active game TUs whose current generation-1576 depfile lists the header (the rebuild set for an edit anywhere in that header); ds/dh = active game direct `.cpp` / `.h` lexical includers. "target" is a hypothesis from include-edge/symbol analysis below; "floor" states why lower is not possible without changing ownership/API. `pch.h` is excluded (696, forced include; keep third-party only). All 52 remaining headers with 50-97 affected TUs were also scanned; none had a safe unused include edge beyond the patterns below. Full sorted list is reproducible with the clean command above.

| header | fan | ds/dh | target / floor |
|---|---:|---:|---|
| src/physics/physics-types.h | 308 | 22/28 | split: constants<=3, collision-mesh ~200, body ~250, owner-kind ~285; primitives remain ~308 (94 TUs name them; Player/World by-value) |
| src/map/map-mesh-types.h | 305 | 5/7 | 305->275 by removing map_common edge; floor ~250 via Player Mesh/PhysicalBody by value; mesh handle split per spec |
| src/physics/movement/movement-types.h | 298 | 0/12 | split config (25 name users + passive) vs state/observation; state/observation remain ~250-298 (Player/movement-validation by value) |
| src/combat/weapon-types.h | 289 | 29/11 | split definition (~73 name users) vs runtime (Player has WeaponRuntime map; ~250+ until weapon state detached) |
| src/vip/vip-appearance.h | 287 | 2/8 | ~116 TUs depend only via Player fields; move VIP cosmetic state out of Player (ARCH) -> ~171; otherwise floor ~287 |
| src/entities/avatar-rig.h | 283 | 0/4 | floor ~250 while Player holds AvatarRig value + server.h holds AvatarMovementCap value; opaque rig handle per hot-modules spec |
| src/config.h | 280 | 55/1 | 280->~64 via debug-log.h edge removal + stale direct cleanup; split domain flags later to approach <=30 |
| src/entities/actor-body.h | 275 | 8/3 | floor ~188+ while Player holds ActorBodyState by value; opaque body handle (spec) needed for <50 |
| src/debug/debug-log.h | 272 | 266/1 | 272->248 by removing 24 no-use direct includes; floor ~248 (real Debug::* callers); thin facade already |
| src/avatar/avatar-autosave.h | 262 | 2/1 | 262->~40 by removing Player->avatar.h edge (cosmetic type split) |
| src/avatar/avatar.h | 262 | 37/1 | 262->~40 by Player->avatar-cosmetic-types.h + forward AvatarInstance; 3 lost TUs need direct avatar.h |
| src/gui/hud/chat-bubble.h | 256 | 18/3 | 256->~18 combined: Player includes chat-state.h + terminal/resident forward-decl cleanup |
| src/entities/animation-clip-types.h | 252 | 0/2 | floor ~247 while Player holds AnimClip/AnimKeyframePart maps/fields; cold animation state -> pointer per rule 7 |
| src/combat/weapon-collision-config.h | 250 | 6/1 | 250->~6 by moving enum WeaponBounceMode (46-50) to tiny weapon-bounce-mode.h; Player only needs the enum |
| src/entities/player.h | 250 | 137/10 | 0/1 impossible: 137 direct + 10 headers; hybrid split (cold render/cosmetic/animation/debug fields behind pointers) is only lever |
| src/physics/movement/actor-final-pose.h | 250 | 7/2 | split ActorFinalPoseState -> tiny state header (floor ~250 via Player/NPC value); solver/result edits drop to ~7-20 |
| src/debug/structured-log.h | 245 | 244/2 | 245->~243 by dropping 2 stale direct includes and isolating audio analysis; logger API floor ~242 (242 active users) |
| src/physics/config.h | 231 | 47/3 | 231->~117 immediate: remove world.h CHUNK_SIZE and unused server.h edges + 57 lost direct includes; split constant groups later |
| src/map/map_common.h | 218 | 14/6 | 218->~190 if AuthoredGLBBase moves to world-owned header (world 179 + direct users); own edit 218->14 |
| src/input/input-frame.h | 196 | 11/4 | floor ~196: Replay/Player/NPC hold InputFrame by value; PIMPL/input-state split needed to lower |
| src/physics/movement/collision-aabb-tree.h | 181 | 6/1 | floor ~175 via World member; leaf owner interface |
| src/network/schema/packet-combat.h | 180 | 0/2 | 180->174 after packet narrowing; residual multiplayer-context/server by-value queues |
| src/network/schema/packet-common.h | 180 | 0/13 | 180->179; shared enums/schema prerequisites; split by enum concept only if schema deps allow |
| src/network/schema/packet-gamemode.h | 180 | 2/2 | 180->41 (multiplayer-context forward-decl; duel/gamemode direct users remain) |
| src/network/schema/packet-header.h | 180 | 0/13 | 180->178; PacketHeader embedded by every wire struct (layout edit legitimately affects all packet TUs) |
| src/network/schema/packet-player.h | 180 | 0/2 | 180->135 (multiplayer-context by-value optional<PlayerRespawnedPacket>; foreword others) |
| src/network/schema/packet-snapshot.h | 180 | 0/2 | 180->136 (multiplayer-context by-value chunk map; server can forward declare SnapshotEntity) |
| src/world/world.h | 179 | 106/8 | ~179->132 via terminal-state/resident-state forward-decl cleanup; owner interface floor |
| src/network/game-transport.h | 178 | 0/6 | ~178-><=~25 by forward-declaring IGameTransport in multiplayer-context/server + out-of-line dtor; small header |
| src/network/net_common.h | 176 | 15/3 | terminal/resident cleanup only minor; mostly real socket/network users |
| src/network/packets.h | 176 | 30/6 | 176->0 active after 42 direct includers migrate to packet-ids + domain schemas (spec section 2026-11-14) |
| src/network/schema/packet-avatar.h | 176 | 0/1 | 176->72; residual server.h vector<AvatarAssetChunkPacket> by value |
| src/network/schema/packet-chat.h | 176 | 0/1 | 176->75; residual server.h cachedChatEvent by value |
| src/network/schema/packet-input.h | 176 | 0/1 | 176->130; residual multiplayer-context vector<InputCommandRedundancySlot> by value |
| src/network/schema/packet-luau.h | 176 | 0/1 | 176->2 (only multiplayer-tick + direct users) |
| src/network/schema/packet-physical.h | 176 | 1/1 | 176->131; residual multiplayer-context HoldStateEntry array by value |
| src/network/schema/packet-session.h | 176 | 0/1 | 176->6 (server can forward declare/only packet fields moved) |
| src/network/schema/packet-vehicle.h | 176 | 0/1 | 176->1 (multiplayer-context only pointers -> forward declare) |
| src/ragdoll/ragdoll-replication.h | 172 | 1/3 | ~172->? mostly real ragdoll + server/multiplayer-context by-value RagdollReplicationState; terminal cleanup small |
| src/host/abi/effects-capability.h | 170 | 1/1 | 170->120 via resident-state-module forward decl of HostServicesV1; cold ABI floor needs EXE review |
| src/host/abi/game-host-abi.h | 170 | 14/38 | 170->120 same; cold ABI; no signature/layout changes permitted here |
| src/network/movement-validation.h | 169 | 2/2 | 169; included by server.h + multiplayer-context.h; header declarations in .cpp owner? terminal cleanup small |
| src/replay/replay-scene.h | 163 | 2/5 | 163->? via replay.h terminal/state cleanup; mostly real replay TUs |
| src/camera.h | 160 | 96/4 | 160->~121 by terminal-state forward declare Camera (not 0/1: 96 direct sources) |
| src/replay/replay.h | 153 | 59/3 | 153->~68 via terminal-state/resident-state forward declarations |
| src/replay/replay-camera.h | 126 | 6/2 | 126->~6 via terminal/resident forward declares (near-zero; real manager users stay) |
| src/combat/weapon-quick-hit.h | 149 | 1/2 | ~149->? weapon-system.h aggregate; split per-weapon headers if needed |
| src/combat/weapon-spyknife.h | 149 | 1/2 | same pattern as weapon-quick-hit.h |
| src/debug/debug-visuals.h | 134 | 69/1 | 134; 69 direct real consumers; recent 133-fanout edit cost 681s (slow TUs); no safe edge removal found |
| src/combat/weapon-swordsword.h | 133 | 2/2 | mostly via multiplayer-context/weapon-system; keep with weapon owner |
| src/gui/ui-system.h | 133 | 89/10 | floor ~133; 89 direct UI consumers |
| src/devtools/terminal.h | 131 | 131/0 | floor 131; 131 direct command-registration sources (real consumers) |
| src/network/connection-state.h | 131 | 0/2 | floor ~131 while MultiplayerContext holds ConnectionState/RemoteConnectionState by value; PIMPL needed |
| src/network/projectile-terminal-dedupe.h | 131 | 1/1 | floor ~130 while MultiplayerContext holds ProjectileTerminalDedupe value |
| src/network/local-gameplay-readiness.h | 130 | 0/1 | 130->~19 by moving inline localLifecycleId call out of multiplayer-context.h include (terminal/resident cleanup) |
| src/network/multiplayer-context.h | 130 | 79/3 | 130->~? forward-decl cleanup removes terminal-state 47; own member layout still pulls schemas/player/weapon |
| src/network/remote-entity-lifecycle.h | 130 | 3/1 | floor ~127 while MultiplayerContext holds MissingEntityTracker value |
| src/combat/weapon-viewmodel.h | 128 | 3/3 | 128->~28 via terminal/resident forward declarations (real viewmodel users remain) |
| src/replay/replay-factory.h | 128 | 20/2 | 128->~22 via terminal/resident forward declarations |
| src/game/game-state.h | 127 | 20/3 | 127->~35 via terminal/resident forward declarations |
| src/combat/weapon-system.h | 99 | 22/2 | 99->~25 via terminal-state forward declarations |

Evidence links: each row was computed from `build/game/objects/efd78c1734aaf4da` `.d` files and current `src` lexical includes; detailed file/line changes follow. Predicted counts assume no missing direct includes; compile validation is required.

## Agent suggestion

### 2026-12-25T23:01:31.860Z — header-fanout-plan

### 2026-12-25T23:00Z — header-fanout-plan — Tranche A (lowest risk, largest structural win): forward-declare hub headers `terminal-state.h` and `resident-state-module.h`

Observed defect: `src/terminal/terminal-state.h` is a global accessor declaration header (extern pointers, macros, and pointer-returning function declarations), but lines 8-10 and 15-24 include 13 complete owner headers: `entities/player.h`, `camera.h`, `world/world.h`, `combat/weapon-system.h`, `replay/replay.h`, `replay/replay-factory.h`, `replay/replay-camera.h`, `network/multiplayer-context.h`, `game/duel.h`, `game/game-state.h`, `gui/hud/chat-bubble.h`, `gui/hud/chat-history.h`, `combat/weapon-viewmodel.h`. Its own declarations need only the type names (the file already forward-declares `NpcSystem` at line 13 with a comment that it was done to cut NPC fan-out). `src/game/resident-state-module.h` has the same pattern at lines 8, 15, 20-24 (`host/abi/game-host-abi.h`, `game/game-state.h`, `combat/weapon-viewmodel.h`, `gui/hud/chat-bubble.h`, `replay/replay-camera.h`, `replay/replay-factory.h`, `replay/replay.h`), although it only returns pointers/references and takes `const mimita::host::HostServicesV1*`.

Proposed exact changes (header-only, no layout/signature change):
1. `src/terminal/terminal-state.h`: remove the 13 `#include` lines above; add forward declarations matching the definitions in each owner (`class Player; struct Camera;` wait camera.h line 15 is `class Camera`; `struct World; class WeaponSystem; class ReplayRingBuffer; class ReplayPlayer; class ReplayFactory; class ReplayBrowser; class ReplayTimeline; class ReplayCameraMgr; struct DuelConfig; struct MimitaNet::MultiplayerContext;` (namespace declaration), `class GameState;` verify exact, `class ChatHistory; struct ActorChatState; struct WeaponViewModel;`). Keep `<string>`, `<vector>`, `<unordered_map>`, `<memory>`.
2. `src/game/resident-state-module.h`: remove the 7 project `#include` lines; keep standard headers and `glm` (used by `glm::vec3& deathPositionRef()`); add the same forward declarations plus `namespace mimita::host { struct HostServicesV1; }` (game-host-abi.h:170 declares it in namespace `mimita::host`). The `std::unordered_map<std::string, std::unique_ptr<Player>>*` and `std::unordered_map<std::string, WeaponViewModel>*` externs are pointer-only; compile validation is required for template completeness. Fallback if the compiler rejects incomplete value types in those template arguments: move those two extern aliases into a small `terminal/replay-actor-models.h` included only by their real users.
3. Add direct includes to the TUs that actually dereference/use each complete type. Token scans of the 94 TUs affected by `terminal-state.h` (`THE_PLAYER`/`gpPlayer`, `THE_CAMERA`, `THE_WORLD`, `THE_WEAPONS`, `MP_CONTEXT`, `GAME_STATE`, `gChatHistory`, `DUEL_CONFIG`, `REPLAY_*` etc) give these estimates of how many of the lost TUs need a new direct include: camera 13, world 14, player 9, weapon-system 3, weapon-viewmodel 5, duel 3, game-state 7, chat-bubble 2, chat-history 1, multiplayer-context 6, replay.h 2, replay-factory 2, replay-camera 0, host ABI 0. The rest drop the dependency. Derive the exact file list after the header edit with `rg -l "THE_CAMERA|gpCamera" src` etc. and let the compiler name any missed macro expansion user.

Predicted affected-TU change (hypothesis from clean compiler graph + lexical edge removal; excludes required new direct includes already counted):
| header | now | lost via hub | added back | predicted | retained users |
|---|---:|---:|---:|---:|---|
| src/camera.h | 160 | 52 | 13 | ~121 | 96 direct sources |
| src/world/world.h | 179 | 61 | 14 | ~132 | 106 direct sources |
| src/entities/player.h | 250 | 29 | 9 | ~230 | 137 direct sources |
| src/combat/weapon-system.h | 99 | 77 | 3 | ~25 | weapon owners |
| src/combat/weapon-viewmodel.h | 128 | 105 | 5 | ~28 | 3 direct sources |
| src/game/duel.h | 102 | 77 | 3 | ~28 | duel owners |
| src/game/game-state.h | 127 | 99 | 7 | ~35 | 20 direct sources |
| src/gui/hud/chat-bubble.h | 256 | 34 | 2 | ~224 | 18 direct sources (combined with Chat split below => ~18) |
| src/gui/hud/chat-history.h | 97 | 88 | 1 | ~10 | HUD/chat owners |
| src/network/multiplayer-context.h | 130 | 47 | 6 | ~89 | 79 direct sources |
| src/replay/replay.h | 153 | 87 | 2 | ~68 | 59 direct sources |
| src/replay/replay-factory.h | 128 | 108 | 2 | ~22 | 20 direct sources |
| src/replay/replay-camera.h | 126 | 120 | 0 | ~6 | 6 direct sources |
| src/host/abi/game-host-abi.h | 170 | 50 | 0 | ~120 | 14 direct sources + 38 bridge headers |

Second-order effect not double counted above: dropping `world.h`/`player.h`/`multiplayer-context.h` from the hub closures also removes their transitive includes (map_common, physics-types, map-mesh-types, movement-types, packet schemas, etc.) from TUs that had no direct owner include; actual build diffs must report the union, not sum of rows. Confidence: high for decl-only changes; medium for exact residual because macro users may touch complete members without naming type tokens. Risks: missing direct includes (compile failures surface immediately), incomplete-type template instantiation, and an inline use in a file that relied on transitive includes; all behavior-neutral. Do this tranche first: it is one batch of include edits and unlocks clean residuals for every later split.

## Agent suggestion

### 2026-12-25T23:02:02.623Z — header-fanout-plan

### 2026-12-25T23:00Z — header-fanout-plan — Correction to Tranche A forward-declaration list + Tranche B quick wins (config/debug-log)

Correction/clarification to the Tranche A declaration list (append-only; earlier shorthand should be read as this exact list): definitions are `class Player` (player.h:510), `class Camera` (camera.h:15), `struct World` (world.h:152), `class WeaponSystem` (weapon-system.h:31), `class ReplayRingBuffer`/`class ReplayPlayer` (replay.h:229/265), `class ReplayBrowser`/`class ReplayTimeline`/`class ReplayFactory` (replay-factory.h:117/143/163), `class ReplayCameraMgr` (replay-camera.h:18), `struct DuelConfig` (duel.h:46), `struct MimitaNet::MultiplayerContext` (multiplayer-context.h:344), `class ChatHistory` (chat-history.h:41), `struct ActorChatState` (chat-bubble.h:17), `struct WeaponViewModel` (weapon-viewmodel.h:16). Special case: `GameState` in `src/game/game-state.h:17` is a plain unscoped enum with no fixed underlying type, so it cannot be opaque-declared. Either (a) keep the tiny `game/game-state.h` include in the two hub headers (no game-state reduction; 127 stays) or (b) change line 17 to `enum GameState : int` (same values and representation; no wire/layout change) and forward-declare `enum GameState : int;` in the hub; option (b) is the basis of the game-state 127->~35 estimate and requires compile/behavior review. All other predicted rows in Tranche A stand.

Tranche B1 — `debug-log.h` no longer drags `config.h`; remove stale config/debug includes:
1. `src/debug/debug-log.h`: delete line 4 `#include "../config.h"`. Its own 40-line API uses no config symbol; `src/debug/debug-log.cpp` also contains no `DebugConfig`/`DevOverrides`/`CursorConfig`/`ResetAll` token (verified lexical scan). Do not change any function signature.
2. Add direct `#include "config.h"` to the 25 active TUs that currently get config symbols only through debug-log.h: `src/combat/weapon-fire-effects.cpp`, `src/combat/weapon-fire-hit.cpp`, `src/combat/weapon-grenade-launcher.cpp`, `src/combat/weapon-hit.cpp`, `src/engine/engine-tick-camera.cpp`, `src/engine/engine-tick-ui-game-hud.cpp`, `src/entities/player.cpp`, `src/gui/ui-system.cpp`, `src/map/map-loader-gltf-accessors.cpp`, `src/map/map-loader-gltf-nodes.cpp`, `src/map/map-loader-gltf.cpp`, `src/map/map_loader.cpp`, `src/network/server-packet-chat.cpp`, `src/network/server-players.cpp`, `src/npc/npc.cpp`, `src/physics/movement/physics-dash.cpp`, `src/physics/movement/physics-friction.cpp`, `src/physics/movement/physics-gravity.cpp`, `src/physics/movement/physics-ground-return.cpp`, `src/physics/movement/physics-jump.cpp`, `src/physics/movement/physics-walk.cpp`, `src/terminal/debug-commands.cpp`, `src/terminal/terminal-debug-toggles.cpp`, `src/terminal/weapon-commands.cpp`, `src/world/texture-store.cpp`.
3. Remove unused direct `#include "config.h"` from 16 active TUs (file:line): `src/combat/death-system-bodies.cpp:6`, `src/combat/weapon-rocket-launcher.cpp:21`, `src/devtools/terminal.cpp:21`, `src/effects/effect-part-debris.cpp:13`, `src/effects/effect-part-particles.cpp:14`, `src/effects/effect-part-system.cpp:10`, `src/effects/effect-part.cpp:103`, `src/entities/player-render-mesh.cpp:17`, `src/game/bomb-tag-state.cpp:24`, `src/npc/npc-combat.cpp:20`, `src/npc/npc-state-machine.cpp:8`, `src/perf/perf-frame.cpp:10`, `src/ragdoll/ragdoll-commands.cpp:7`, `src/sim/simulate-tick.cpp:34`, `src/terminal/map-entity-commands.cpp:11`, `src/vehicles/vehicle-commands.cpp:16`. The remaining 39 direct active config includes keep `config.h`.
4. Remove direct `#include "debug/debug-log.h"` from 24 active TUs that have no `Debug::Category|enabled|startupReport|log|logOnce|logThrottled|warn|error|logAuto` token and no other lexical path to debug-log.h (file:line): `src/terminal/weapon-bench-commands.cpp:18`, `src/npc/recast-navigation.cpp:30`, `src/devtools/terminal-builtins.cpp:3`, `src/entities/player-config.cpp:10`, `src/sim/simulate-tick.cpp:35`, `src/physics/movement/physics-collision-stress.cpp:14`, `src/combat/weapon-godball-physics.cpp:17`, `src/gui/gui-editor-commands.cpp:8`, `src/terminal/terminal-debug-toggles.cpp:2`, `src/debug/validate-assets.cpp:3`, `src/mapeditor/map-editor.cpp:61`, `src/game/bomb-tag-state.cpp:20`, `src/combat/weapon-fire.cpp:14`, `src/entities/animation-overrides.cpp:15`, `src/npc/npc-state-machine.cpp:9`, `src/gui/gui-element-render.cpp:7`, `src/debug/debug-visuals.cpp:20`, `src/gui/ui-system-buttons.cpp:18`, `src/replay/replay-recording-commands.cpp:24`, `src/debug/debug-visuals-scene.cpp:19`, `src/combat/death-system-bodies.cpp:7`, `src/effects/hit-effects-render.cpp:10`, `src/gamemode/disaster-primitives.cpp:17`, `src/effects/effect-part-debris.cpp:12`. Six of these need `config.h` per step 2; the others drop both. Check `Debug::` indirect use through tests before removing each line; build compile verifies.

Predicted (hypothesis): config.h 280 -> 55 - 16 + 25 = ~64 affected TUs (77% cut); debug-log.h 272 -> ~248 affected TUs. Real lower bounds after this: config.h ~64 direct debug-flag consumers; debug-log.h ~248 actual `Debug::*` caller TUs (not 0/1 without replacing every Debug call). Risks: low; missing include surfaces as compile error; no ABI/layout/signature change; config.h inline variables remain same. Validate with full DLL compile + sorted before/after `--affected src/config.h` and `--affected src/debug/debug-log.h` from the new object directory; no runtime behavior change expected.

## Agent suggestion

### 2026-12-25T23:02:19.066Z — header-fanout-plan

### 2026-12-25T23:00Z — header-fanout-plan — Tranche B2 quick wins: map_common, WeaponBounceMode, Avatar cosmetic types, Chat state

1. `src/map/map_common.h` -> `src/map/map-mesh-types.h` (unused edge):
   - Observed: map_common.h is 20 lines containing only `AuthoredGLBBase` (lines 13-19) and includes `map/map-mesh-types.h` at line 8; its own declarations use no Mesh/Vertex/Face/MapGLBObject symbol. It reaches 218 TUs only because `world/world.h` includes it (`auto...` wait exact: world.h:191 `std::unordered_map<std::string, AuthoredGLBBase> authoredGLBBases;`).
   - Change: delete `#include "map/map-mesh-types.h"` at map_common.h:8. Add `#include "map/map-mesh-types.h"` to the 14 TUs that lose map-mesh types and actually name Mesh/Vertex/Face/MapGLBObject: `src/map/map-loader-gltf-prims.cpp`, `src/map/map-loader-collision.cpp`, `src/map/map-loader-gltf-nodes.cpp`, `src/render/render-world-sky.cpp`, `src/map/map-loader-gltf-extract.cpp`, `src/map/map-authored-geometry.cpp`, `src/render/render-world-shadow.cpp`, `src/impact/destructible-render.cpp`, `src/map/map-loader-gltf-mesh.cpp`, `src/render/render-world-mesh.cpp`, `src/world/world.cpp`, `src/map/map_loader.cpp`, `src/map/map-loader-mesh.cpp`, `src/world/streamed-world-layer.cpp` (many already include map-mesh-types transitively via map_common only; check existing includes before adding).
   - Predicted: map-mesh-types.h 305 -> 275 (30 TUs drop; 305-44+14). map_common.h own edit remains 218; optional later move `AuthoredGLBBase` (lines 13-19) to a world-owned header or `world.h`, reducing map_common.h edits to ~14 but moving its edit fanout to ~179 (world.h) + 14; not recommended for a 39-TU gain alone.

2. `src/combat/weapon-collision-config.h` -> tiny enum header:
   - Observed: 250 affected TUs, but only 6 active direct sources include it (one is player.h, direct header). Player.h uses exactly one symbol from it: `WeaponBounceMode bounceMode` at player.h:95 inside `WeaponCollisionRuntimeDebug` (line 82-98). The rest of weapon-collision-config.h (`WeaponCollisionSphereConfig`, `WeaponCollisionCapsuleConfig`, `WeaponCollisionBoxConfig`, `WeaponCollisionGeneratedSpheresConfig`, `WeaponCollisionEntry`, `WeaponCollisionJsonConfig`) is used only by the 6 direct sources/lexical 8 users.
   - Change: create `src/combat/weapon-bounce-mode.h` containing lines 46-50 (`enum class WeaponBounceMode { InheritActor, Custom, None };`). Include it from weapon-collision-config.h (replacing nothing; declaration stays visible there). Replace player.h:30 `#include "combat/weapon-collision-config.h"` with `#include "combat/weapon-bounce-mode.h"`.
   - Predicted: weapon-collision-config.h 250 -> 6 active TUs (the 6 direct sources); new weapon-bounce-mode.h? Every TU including Player sees `WeaponBounceMode` as a field type (sizeof/layout of `WeaponCollisionRuntimeDebug`), so weapon-bounce-mode.h fanout is ~Player closure (~250) — the edit isolation is only useful if enum changes are rare vs config changes; alternatively move `weaponCollisionDebug` (player.h:884) behind a pointer later. The full config header edit drops by 244 TUs. Enum values/layout unchanged; no ABI/wire change.

3. `src/avatar/avatar.h` / `avatar-autosave.h` split (cosmetic types):
   - Observed: avatar.h (262) includes `avatar-autosave.h` and `<nlohmann/json.hpp>`, `<filesystem>`, `<thread>`, `<mutex>`, etc. Player.h includes avatar.h at line 29 only for two uses: `std::vector<CosmeticSlot> mCosmetics` (player.h:910-912) and `struct AvatarInstance* avatarInstance` (player.h:859, pointer only). Of 225 TUs that lose avatar.h when the Player edge is cut, only 3 name avatar declarations (`src/entities/player-loader.cpp`, `src/gui/menus/menu-avatar-preview.cpp`, `src/render/render-player.cpp`).
   - Change: create `src/avatar/avatar-cosmetic-types.h` containing `CosmeticTexture` (avatar.h:70-80) and `CosmeticSlot` (avatar.h:82-99), with `<string>` and `<glm/glm.hpp>`. Include it from avatar.h (replace lines 70-99 with include or keep definitions in new header). In player.h: replace line 29 `#include "avatar/avatar.h"` with `#include "avatar/avatar-cosmetic-types.h"` and add forward declaration `struct AvatarInstance;` (and keep elaborated `struct AvatarInstance*` use; verify no Player inline method uses avatar types). Add direct `#include "avatar/avatar.h"` to the 3 lost TUs above if they use AvatarSystem/AvatarInstance/CosmeticSlot functions/fields; let compile confirm any more.
   - Predicted: avatar.h 262 -> ~40 (37 remaining + 3 direct); avatar-autosave.h 262 -> ~40 (anything that needs autosave still reaches via avatar.h; no lost TU uses autosave). Removes nlohmann/filesystem/thread/autosave parse cost from ~225 Player TUs (compile-time win not counted in fanout). No avatar behavior/layout change; CosmeticSlot layout unchanged.

4. `src/gui/hud/chat-bubble.h` split state from rendering:
   - Observed: Player.h:25 includes chat-bubble.h only for `ActorChatState chatState` at player.h:894. `ChatMessage` (chat-bubble.h:10-15) and `ActorChatState` (17-24) depend only on `<string>/<deque>`; the rest is HUD config/rendering (`TypingIndicatorConfig`, `ChatBubbleConfig`, render/update/sound declarations). Combined with Tranche A cleanup, chat-bubble.h drops to its direct sources.
   - Change: create `src/gui/hud/chat-state.h` with `ChatMessage` (10-15) and `ActorChatState` (17-24), includes `<string>`, `<deque>`. Include it from chat-bubble.h for compatibility. Change player.h:25 to `#include "gui/hud/chat-state.h"`. Add direct includes to the 2 macro users found in Tranche A if needed (compile check).
   - Predicted (after Tranche A + this change): chat-bubble.h 256 -> ~18 active TUs (18 direct active sources; 34 lost via terminal/resident + 129 via Player overlap; simulation of all three edges gives 18). New chat-state.h has ~250 affected TUs because Player embeds `ActorChatState` by value; edits inside chat-state are still broad until Player cosmetic/cold state moves behind a pointer (architecture tranche). No change to runtime chat behavior.

Validation for this group: header-only compile; run full approved DLL build after the combined tranche; compare `--affected` sets against baseline; behavior-neutral except enum/type relocation; no ABI/wire/layout changes.

## Agent suggestion

### 2026-12-25T23:02:48.930Z — header-fanout-plan

### 2026-12-25T23:00Z — header-fanout-plan — Tranche C: packets.h / domain schemas (aligned with existing networking spec), predictions and required owner/tool updates

Authoritative spec already present: `docs/specs/networking/networking.md` §"2026-11-14 — Packet schema split and live evolution" (lines 5683-5757), §"Packet layout split" (5888-5911), and §"Packet registry codegen (2026-11-16)" (5782-5808). It says `packets.h` is an umbrella only, domain headers own packet structs, IDs are tombstones never changed, and packet IDs remain in the umbrella until the generated `packet-ids.h` migration lands. This tranche is that migration; do not invent a second ID owner or rename IDs. No struct field, packing (`#pragma pack(1)`), size, numeric ID, or wire layout may change. `packet-rpg-profile.h` is already outside the umbrella and stays untouched (only 3 affected TUs; direct users `terminal/rpg-profile-commands.cpp`, `network/multiplayer-tick.cpp`, `network/server-packets.cpp`).

Exact move plan:
1. Create `src/network/schema/packet-ids.h` containing the `enum PacketType : uint8_t` block currently at `src/network/packets.h:33-197` (all 91 enum names/values unchanged; do not reuse reserved numbers). `packets.h` keeps `#include "network/schema/packet-ids.h"` while it remains as a compatibility umbrella. Update the single codegen authority `devscripts/packet_registry_codegen.py` (`DEFAULT_PACKETS` currently `"src/network/packets.h"` at line 28, plus its header comments) to read `src/network/schema/packet-ids.h`; update `devscripts/protocol_inventory.py` (`PACKETS_H` line 21) and `devscripts/cpp-source-inventory.py` (lines 569-603 packet_type_header) and `devscripts/live.py` line 64 if they must follow moved definitions; keep `config/hot-reload/packet-ledger.json` regenerated by codegen. Run `python devscripts/packet_registry_codegen.py --check` and focused `devscripts/quality/test_packet_registry_codegen.py`. If the generated migration is required to own the ID list rather than a hand move, generate `packet-ids.h` from the same existing source list and keep one authority; do not duplicate the enum.
2. Move the still-unmoved structs out of `packets.h`: `VipStyleEventPacket` + `MAX_VIP_STYLE_COLORS` (lines 199-220) to `packet-player.h` (player identity/style owner; total 3 TUs use it); `NpcDamageRequestPacket` (222-245), `NpcDamageEventPacket` (247-279), `KillEventPacket` (284-308) to `packet-combat.h`; `ServerCommandPacket` (310-314) and `ServerCommandResultPacket` (316-321) to `packet-session.h`; move `validHeader` declaration (line 325) to `packet-header.h` (only `network/packets.cpp:15` defines it; no other user). Keep namespace, pragma pack, defaults, static_asserts identical. Ensure destination schema includes `packet-common.h`/`packet-header.h` prerequisites; preserve the known `packet-player.h` before `packet-gamemode.h` assertion order from prior attempts (header-hygiene doc lines 30-37).
3. Replace `#include "network/packets.h"` in every direct consumer with only the domain header(s) and `packet-ids.h` it actually uses; mapping is in the next append. Forward-declare pointer/reference-only schema types in `multiplayer-context.h` and `server.h` (see below). Keep `packets.h` as a compatibility umbrella including `packet-ids.h` + all schema headers; do not delete it until repository-wide users (including probe/tools at `src/game/probe/npc-target-probe-module.cpp`, `src/network/ice/ice-server.cpp`, `src/host/host-*-adapter.cpp`, `src/network/udp-echo.cpp` if kept) migrate.
4. Decouple `multiplayer-context.h`: it only needs complete types for by-value fields: `PacketHeader`/enums from packet-common; `PelletBlastEventPacket`, `ClaimedHitPacket`, `ReloadResultPacket`, `AttackResultPacket`, `ProjectileFireResultPacket`/`DisagreementPacket`/pointer params? (complete for by-value fields; pointer/ref-only can be forward-declared) -> include `packet-common.h`, `packet-combat.h`, `packet-input.h`, `packet-physical.h`, `packet-player.h`, `packet-snapshot.h`; forward declare `AvatarManifestChunkPacket`, `AvatarAssetChunkPacket`, `ChatPacket`, `RpgShopResultPacket`, `VehicleSpawnEventPacket`, `VehicleDespawnEventPacket`, `VehicleStatePacket`, `VehiclePosePacket`, `BoostPadStatePacket`, `VehicleSeatEventPacket` in `namespace MimitaNet` (only refs/pointers in lines 1187, 1102-1105, 1166-1176, 1134). Do not change field types/layout.
5. Decouple `server.h`: by-value fields are `std::unordered_map<std::string, std::vector<AvatarAssetChunkPacket>>` (line 351), `ChatMessageEventPacket cachedChatEvent` (458), `AttackRequestPacket` (487), `DisagreementPacket` inside `PendingDisagreement` (1304) -> include `packet-avatar.h`, `packet-chat.h`, `packet-combat.h`, `packet-common.h`; `SnapshotEntity` appears only in return/ref declarations (1165, 1168, 1403, 1650) so forward-declare it (or keep packet-snapshot.h if compile requires complete return type at declaration; standard allows incomplete return in declaration). If keeping packet-snapshot in server.h, add its 72 affected TUs to packet-snapshot residual (~136+).

Predicted affected TUs after all 42 direct include replacements + forward declarations (clean compiler graph, active 713 TUs; lexical simulation; hypotheses requiring compile/build):
| header | now | predicted | removed |
|---|---:|---:|---:|
| network/packets.h | 176 | 0 active | 176 |
| schema/packet-ids.h (new) | 0 | 21 | (new) |
| packet-session.h | 176 | 6 | 170 |
| packet-vehicle.h | 176 | 1 | 175 |
| packet-luau.h | 176 | 2 | 174 |
| packet-gamemode.h | 180 | 41 | 139 |
| packet-avatar.h | 176 | 72 | 104 |
| packet-chat.h | 176 | 75 | 101 |
| packet-combat.h | 180 | 174 | 6 |
| packet-common.h | 180 | 179 | 1 |
| packet-header.h | 180 | 178 | 2 |
| packet-input.h | 176 | 130 | 46 |
| packet-physical.h | 176 | 131 | 45 |
| packet-player.h | 180 | 135 | 45 |
| packet-snapshot.h | 180 | 136 | 44 |
| packet-rpg-profile.h | 3 | 3 | 0 |

Unavoidable residuals: `packet-common.h` and `packet-header.h` are included by every schema (envelope/env enums) and `packet-combat.h` stays on ~174 because `MultiplayerContext` and `Server` store combat packet/result fields by value; getting below these requires PIMPL/opaque fields in those owners, not packet split. `packet-common.h` could later split enums by domain only with schema prerequisite review. Risks: build break from missing enum/value prerequisites, codegen drift, inventory scanners missing moved structs, assumptions about `struct` vs `class`/namespace for forward declarations; mitigate with codegen --check, all packet tests, and full approved DLL build + isolated network client join.

## Agent suggestion

### 2026-12-25T23:02:58.039Z — header-fanout-plan

### 2026-12-25T23:00Z — header-fanout-plan — Tranche C appendix: exact direct-consumer include replacement hypotheses (codes = packet-common, ids, combat, session, snapshot, chat, avatar, input, player, gamemode, physical, vehicle, header, rpg-profile, luau, game)

These are lexical symbol-use hypotheses from the current `src` tree; compile the approved build and fix any missed include. `packets.h` itself stays as the compatibility umbrella, including `packet-ids.h` + all 13 schema headers (no domain logic in it). `multiplayer-tick.cpp` is the one intentional consumer of nearly all domains; `multiplayer-context.h` and `server.h` use the narrowed/forward-declared overrides in the prior append. `src/network/packets.cpp` keeps only `packet-header.h` (validHeader definition); `src/game/probe/npc-target-probe-module.cpp` is excluded from whole-game DLL builds but update it consistently.

- `src/combat/melee-client.cpp`: combat, common, ids
- `src/combat/weapon-spyknife.cpp`: combat, ids
- `src/combat/weapon-system.cpp`: common
- `src/combat/weapon-viewmodel.cpp`: common
- `src/duel/duel-queue.h`: gamemode
- `src/engine/engine-tick-camera.cpp`: gamemode
- `src/gamemode/disaster-environment.cpp`: gamemode
- `src/gamemode/disaster-primitives.cpp`: common, gamemode, ids
- `src/game/server-command-dispatch-module.cpp`: chat, combat, header, ids, player, session
- `src/game/transport-bridge-module.cpp`: header, ids, session
- `src/gui/hud/chat-window.cpp`: chat, ids
- `src/host/host-server-session-events.cpp`: header
- `src/host/host-server-transport-adapter.cpp`, `src/host/host-transport-adapter.cpp`: drop (no packet symbol named)
- `src/luau/luau-script-host.cpp`: common, gamemode, ids, physical
- `src/network/badconn/badconn.cpp`: combat, header, ids
- `src/network/confirmed-damage-presentation.h`: combat
- `src/network/disagreement-visuals.h`: drop
- `src/network/ice/ice-server.cpp`: combat, common, header, ids, input, player, session, snapshot
- `src/network/multiplayer-chat.cpp`: chat
- `src/network/multiplayer-context.cpp`: drop (context header owns what it needs)
- `src/network/multiplayer-packets.cpp`: combat, common, header, ids, player, session, snapshot
- `src/network/multiplayer-physical-entities.cpp`: physical
- `src/network/multiplayer-shop.cpp`: gamemode, ids
- `src/network/multiplayer-shots.cpp`: combat, common, ids
- `src/network/multiplayer-tick.cpp`: avatar, chat, combat, common, gamemode, header, ids, input, luau, physical, player, rpg-profile, session, snapshot, vehicle
- `src/network/network-weapons.cpp`: common
- `src/network/packets.cpp`: header
- `src/network/pending-victim-damage.cpp`: combat
- `src/network/physical-entity-replication.cpp`: ids, physical
- `src/network/server-attack.cpp`: combat, common, ids
- `src/network/server-browser.cpp`: ids, session
- `src/network/server-gamemode.cpp`: combat, common, gamemode, ids, luau, session
- `src/network/server-npcs.cpp`: combat, common, gamemode, ids, snapshot
- `src/network/server-physical-contact-actors.cpp`: combat, common, ids
- `src/network/server-rpg-shop.cpp`: gamemode, ids
- `src/network/snapshot-chunks.h`: snapshot
- `src/network/udp-echo.cpp`: drop
- `src/terminal/player-commands.cpp`: chat, ids
- `src/network/multiplayer-context.h`: override {common, combat, input, physical, player, snapshot}; forward declare avatar/chat/gamemode/vehicle ref/pointer types
- `src/network/server.h`: override {avatar, chat, combat, common}; forward declare SnapshotEntity

Erratum for prior append: `map_common.h` is 20 lines (not a typo in count), contains `AuthoredGLBBase` at lines 13-19, and includes `map/map-mesh-types.h` at line 8; parenthetical "auto..." text in the prior append was drafting noise and is replaced by: `world/world.h:191 std::unordered_map<std::string, AuthoredGLBBase> authoredGLBBases;`.

## Agent suggestion

### 2026-12-25T23:03:20.765Z — header-fanout-plan

### 2026-12-25T23:00Z — header-fanout-plan — Tranche D: structured-log.h and physics-types.h deep traces / splits

A. `src/debug/structured-log.h` (compiler affected 245; direct active sources 244; direct headers 2; `/usage` lexical direct all-src 255, because it includes resident/bootstrap/probe):
- `debug/structured-log.h` lines 18-19 include `glm/glm.hpp` and `glm/gtc/quaternion.hpp`; the header contains no `glm::` token (verified by lexical scan). Remove both lines (compile-cost/parse win for 244 active TUs; does not change fan-out count).
- Lines 356-388 declare `AudioBufferAnalysis` + both `analyzeAudioBuffer` overloads; lines 390-393 declare `logAudioAnalysis`; line 396 `structuredLogRotationSelfTest`. Only 2 active TUs use the audio declarations: `src/game/audio-analysis-bridge-module.cpp` (uses AudioBufferAnalysis/analyzeAudioBuffer/logAudioAnalysis, implements them at lines 17-91) and `src/replay/replay-export-ffmpeg.cpp` (lines 190-237). Create `src/audio/audio-buffer-analysis.h` with `AudioBufferAnalysis` + `analyzeAudioBuffer` declarations (only `<cstdint>`, `<vector>`, `<string>` as needed); keep `logAudioAnalysis` in `structured-log.h` because it uses `StructuredCategory/Level`; include the new audio header in those 2 TUs (and any non-game tool that uses it; repo grep found only these active sources). `structured-log.h` should not include the audio header, or the isolation is lost.
- Remove stale direct `#include "debug/structured-log.h"` from `src/game/server-command-dispatch-module.cpp:28` and `src/replay/replay-export-json.cpp:43` (neither mentions a structured-log symbol). Predicted: 245 -> 243; the remaining 242 active logger API users (token scan: StructuredLogger/StructuredCategory/StructuredLevel/logStructured/DBG) keep it.
- Unavoidable: `StructuredLogConfig` (lines 43-109) has only 1 direct consumer and `StructuredLogger` holds it by value (line 297); `StructuredLogger` class/enum API is used by ~242 active TUs. Moving config/inline bodies to `.cpp`, PIMPL, or hiding logger behind a new tiny facade changes class layout/inline linkage and requires ABI/cold-EXE review because `src/debug/structured-log.cpp` is owner `resident` (hotreload spec: resident/cold change is not a live hot fix). `MIMITA_LOG` macro has 0 active users; `DBG` 16 files; `MIMITA_ASSERT_NEAR` 1. Keep signatures and runtime logger behavior; recommended only unused-include removal + audio declaration move here. Confidence high on counts; behaviour-neutral.

B. `src/physics/physics-types.h` (compiler affected 308; direct active sources 22; direct headers 28; 94 TUs name geometry symbols; 209 passive TUs inherit via headers/fields):
Exact concept partition (preserve all definitions/values/layout; move text, no reinterpretation):
- `src/physics/collision-constants.h`: lines 29-50 (`kMaxWorldExtent`, `kMaxWorldAABBSize`, `kRemovedCollisionSolidId`, `kUnionCollisionSolidId`, `kBooleanExactSolidIdBase`, `isBooleanExactSolidId`, `makeBooleanExactSolidId`).
- `src/physics/collision-primitives.h`: `Capsule` (52-57), `CollisionTriangle` (75-81), `SweepHit` (83-93), `Contact` (95-101), `AABB` (144-147), `CollisionTriangleOBB` (149-160), `CollisionSmoothEdge` (162-170), `CollisionSmoothVertex` (172-176); includes glm/cstdint/string/limits as needed.
- `src/physics/collision-owner-kind.h`: `CollisionOwnerKind` + `collisionOwnerKindName` (178-207).
- `src/physics/collision-mesh-types.h`: `CollisionTriangleOwner` (209-219), `CollisionTriangleOwnerInfo` (221-235), `CollisionMeshCache` (237-373); includes primitives + owner-kind.
- `src/physics/physics-body-types.h`: `TransformNode` (59-66), `Force` (68-73), `Collider` (103-110), `SpringState` (112-116), `ProceduralPose` (118-123), `BodyPart` (125-133), `PhysicsBody` (135-142); includes primitives (Collider embeds CollisionTriangle).
- `src/physics/physics-types.h` remains a compatibility umbrella including the five new headers; no duplicate type/definition. Update direct parents (22 sources + 28 headers) to the headers they need; examples verified: `entities/player.h` uses body+geometry -> includes collision-primitives + physics-body-types; `world/world.h` names only `CollisionMeshCache` -> collision-mesh-types; `physics/movement/actor-final-pose.h:34` uses `CollisionOwnerKind` -> collision-owner-kind (and `ActorFinalPoseState` itself stays in actor-final-pose); `physics/movement/*` geometry users (physics-collision, actor-pair-collision, crouch-capsule, collision-aabb-tree, physics-collision-subgrid, physics-collision-shared, physics-scratch, ray-utils, mesh-mass-properties) -> primitives (+ mesh-types/owner-kind only where names used); map/npc/world/map-loader-collision/etc -> corresponding concepts. `server.h` uses AABB/CollisionTriangle -> collision-primitives.
Predicted affected TUs (lexical simulation after replacing all direct physics-types includes; hypotheses):
| header | predicted | why |
|---|---:|---|
| physics-types.h (umbrella) | 0 active after all migrate | compatibility only |
| collision-primitives.h | 308 | all Player/World/body/mesh headers include it transitively; 94 name geometry |
| physics-body-types.h | 250 | Player embeds TransformNode/Collider/ProceduralPose/SpringState/BodyPart |
| collision-mesh-types.h | 200 | world.h (179) + map-loader-collision/physics-collision-shared/physical-entity/client-collision 
| collision-owner-kind.h | 285 | actor-final-pose.h field ownerKind (line 34) propagates to Player/NPC; can later forward-declare opaque fixed enum `enum class CollisionOwnerKind : uint32_t;` and remove the default enumerator initializer at actor-final-pose.h:34 (value 0 == Unknown unchanged) to cut to ~200; compile-check required |
| collision-constants.h | 3 | only direct constant users (`spawn-utils.cpp`, `authored-block-rebuild.cpp`, `map-loader-collision.cpp`; validate) |
Unavoidable/floor: collision-primitives remains ~308 while Player/World embed Collider/CollisionTriangle/Capsule/PhysicalBody/Mesh data and World embeds CollisionMeshCache; 94 TUs name geometry types. 0/1 is impossible without moving hot collision/geometry data out of Player/World (contradicts header-hygiene rule 7 hot state stays by value). Split is worth it because edits to mesh/owner/body/constants stop rebuilding all 308; umbrella removal is optional migration.

## Agent suggestion

### 2026-12-25T23:03:39.431Z — header-fanout-plan

### 2026-12-25T23:00Z — header-fanout-plan — Tranche E: physics/config, weapon-types, actor-final-pose, movement-types, and frequent-edit headers

1. `src/physics/config.h` (231 affected; 47 active direct sources):
   - It defines `PhysicsConfig PHYS` (line 38), `PlayerCapsule` (49), and ~60 mutable `inline` tuning globals (`CHUNK_SIZE` line 58, `PLAYER_*`, `DASH_*`, `DAMPING`, etc). No direct `physics/config.h` include in `src/network/server.h:22` uses any of its names (lexical scan matched only server.h's own shadowing `PLAYER_RADIUS/PLAYER_HEIGHT` at 112-113 and a member named `gravity` at 1003; verify compile). `src/world/world.h:153` uses `float chunkSize = CHUNK_SIZE;` as the only symbol from physics/config.h.
   - Exact immediate change: delete `#include "physics/config.h"` from `server.h:22` and from `world.h` (world.h currently includes it via line 20? capture current line before edit: `rg -n "physics/config" src/world/world.h` shows the include; replace world default initializer by either (a) a new tiny `src/physics/chunk-size.h` containing `CHUNK_SIZE`, included by physics/config.h and world.h (all users of CHUNK_SIZE update; keeps single source), or (b) `World::World()` out-of-line in `src/world/world.cpp` setting `chunkSize = CHUNK_SIZE;` (verify no aggregate/constexpr World initialization). (a) preserves default-init behavior without constructor changes; it leaves world TUs dependent on chunk-size.h (~179) but not on the rest of physics/config.h.
   - Add direct `#include "physics/config.h"` to the 57 lost TUs that actually mention another physics/config symbol; names include `debug/debug-diag.cpp`, `terminal/weapon-bench-commands.cpp`, `render/render-world.cpp`, `vehicles/vehicle-system.cpp`, `luau/luau-script-host.cpp`, `network/server-physical-contact.cpp`, `effects/effect-part-particles.cpp`, `pobjects/persistent-physics.cpp`, `render/render-world-sky.cpp`, `network/server-gamemode.cpp`, `gui/gui-main.cpp`, `combat/weapon-viewmodel.cpp`, `gui/menus/online-menu.cpp`, `network/server-attack.cpp`, `network/server-body-template.cpp`, `npc/npc-nav-graph.cpp`, `engine/engine-tick-render.cpp`, `game/server-command-dispatch-module.cpp`, `combat/weapon-system.cpp`, `engine/engine-tick-ui-game-hud.cpp`, `network/server-contact.cpp`, `npc/npc-navigator.cpp`, `debug/entity-visibility.cpp`, `map/map-authored-geometry.cpp`, `input/input-poll.cpp`, `mapeditor/map-editor.cpp`, `render/render-world-shadow.cpp`, `combat/weapon-grenade-launcher.cpp`, `network/server-melee-actions.cpp`, `engine/engine-tick.cpp`, `render/render-world-mesh.cpp`, `game/server-policy-module.cpp`, `replay/replay-frame-provider.cpp`, `terminal/weapon-commands.cpp`, `debug/debug-diag-commands.cpp`, `npc/npc-navigation.cpp`, `network/server-packet-handlers.cpp`, `mapeditor/map-editor-commands.cpp`, `vehicles/rocketsim-backend.cpp`, `combat/weapon-quick-hit.cpp`, `map/map_loader.cpp`, `effects/effect-part-blood.cpp`, `main-systems.cpp`, `replay/replay-world.cpp`, `network/server-players.cpp`, `replay/replay-export.cpp`, `combat/weapon-rocket-launcher.cpp`, `world/streamed-world-layer.cpp`, `network/vehicle-networking.cpp`, `map/map-static-union.cpp`, `network/multiplayer-projectiles.cpp`, `combat/weapon-spyknife.cpp`, `gamemode/disaster-primitives.cpp`, `render/render-player.cpp`, `effects/effect-part-debris.cpp`, `combat/weapon-fire-raycast.cpp`, `npc/npc-combat.cpp`. (If a TU uses only CHUNK_SIZE, include chunk-size.h instead.)
   - Predicted: 231 -> ~117 active TUs (231 - 171 lost via world/server edges + 57 restored direct includes); optional later concept split by constant domain (movement/physics/collision/dash/render tuning) can lower per-edit counts; note policy: 60 mutable globals in one header are a design smell; splitting by owning config headers should preserve all values and is spec-first if behavior changes.

2. `src/combat/weapon-types.h` (289 affected; 29 active direct sources, 11 direct headers; Player.h line 31 includes it only for `WeaponRuntime` at player.h:860):
   - Split identity/definition from runtime/result: create `src/combat/weapon-definition.h` containing `WeaponBehaviorType`/`WeaponExecutionType`/`WeaponNetworkMode`/`WeaponFireMode` (25-77), `WeaponRecoilDefinition` (79-102), `MeleeContactConfig` (104-124), `ArmRagdollConfig` (126-156), `WeaponGrenadeAreaKind`/`WeaponGrenadeEffect` (158-199), `WeaponDefinition` (201-376), helpers `weaponGrenadeTimingConfigured`/`weaponGrenadeFuseSeconds` (381-391); move runtime/result section into `src/combat/weapon-runtime-types.h`: `WeaponRuntime` (393-423), `DamageContext` (427-437), `AudioEventType` (439-446), `WeaponFireBlockReason` (448-453), `ShotClaim`/`MAX_SHOT_CLAIMS` (458-466), `RevolverShotResult` (468-end? copy exact lines to end of file). `weapon-runtime.h` (existing wrapper at src/combat/weapon-runtime.h) should include `weapon-runtime-types.h` and forward-declare `WeaponDefinition` instead of including `weapon-types.h`; `weapon-types.h` stays as compatibility umbrella including both new headers; update `src/entities/player.h` line 31 to `#include "combat/weapon-runtime-types.h"`; update direct consumers (29 sources/11 headers) to the narrow header(s) they name.
   - Predicted (hypothesis, lexical): definition/enums edits 289 -> ~73 TUs that name definition symbols (plus any by-value holders not yet measured); runtime/result edits remain ~250-289 because Player holds `std::unordered_map<std::string, WeaponRuntime>` at player.h:860; full isolation needs Player weapon-state opacity later. No field/enum value changes; wire unaffected.

3. `src/physics/movement/actor-final-pose.h` (250 affected; 7 active direct sources, 2 direct headers; Player.h:33 includes it for `ActorFinalPoseState finalPose` at player.h:637; NPC also likely):
   - Create `src/physics/movement/actor-final-pose-state.h` containing `ActorFinalPoseState` (lines 36-43; includes cstdint/glm). Keep `ActorFinalPoseContact` (21-33), `ActorFinalPoseResult` (45-60), and function declarations (62-129) in actor-final-pose.h, which includes state header. Replace Player.h include line 33 (and npc.h equivalent) with state header. Result/contact/function declaration edits then affect only solver users (~7 function-name TUs + ~5 result/contact TUs + direct headers; estimate ~10-20); `ActorFinalPoseState` edits remain ~250 because Player/NPC embed it by value (hot fallback state). If actor-final-pose's `CollisionOwnerKind` field line 34 moves/forwards per physics split, include owner-kind header only in solver header; Player state header need not include physics-types at all, removing physics-types from Player TUs that only need final-pose state.

4. `src/physics/movement/movement-types.h` (298 affected; 0 active direct sources, 12 direct headers; it is 886 lines):
   - Concept split per `docs/specs/dev-loop/hot-modules-and-header-boundaries.md` "movement state vs movement config": `src/physics/movement/movement-command.h` (MovementLifecycleIdentity/Direction/Command/helpers lines 21-112), `movement-contact.h` (contact enums/Contact/ContactSet/History/ConsumeResult lines 219-477), `movement-config.h` (Walk/Jump/Speed/Camera/Friction modes + `MovementConfig` lines 537-755), `movement-state.h` (`MovementState` + substates/StepEvents/StepResult/VelocityView lines 114-218, 498-535, 757-886); include dependencies among them (state uses contact/observation). Update direct headers: `player.h` only needs the observation subset (`MovementContactSet/History/AirDebug/SprintState`), `movement-validation.h` embeds `MovementState` by value (line 182), `physics/movement/physics-collision.h` uses contact enums, config users are `match-roles.h`, `community-match-client.h`, `npc-difficulty-config.h`, `motion-policy.h`, `config/movement-config.h` plus direct sources.
   - Predicted (hypothesis): config-isolated edits ~25 direct naming TUs + passive users of those config headers (expected ~40-80, measure after include rewrite); state/observation remain ~250-298 because Player/NPC embed contact/air/sprint fields and movement-validation embeds MovementState; 0/1 impossible without opaque movement state/accessor migration. This is lower priority than quick wins because most TUs inherit state by value.

5. Frequent-edit/high-cost headers with no safe immediate edge removal: `src/gamemode/map-config.h` (92 affected; 49 active direct sources, 10 headers; 4 recorded edits, recent fanout 85; includes 337 declarations and `MapConfigRegistry` class lines 656-850; split registry/data only after measuring which map/mapeditor TUs need each domain; data edits still touch all 92 until concept split), `src/debug/debug-visuals.h` (134; 69 direct sources; physics-types already removed by prior tranche; recent 133-fanout edit cost 681.6 s build - fanout count plus slow TU set), `src/mapeditor/map-editor.h` (20 active; 5 recorded edits; below 50 budget but frequently edited), `src/network/community-match-client.h` (28 active; 3 edits; already narrowed to 4 schemas). `map-config.h` and `movement-types.h` are the highest-value frequent edits remaining after Tranches A-C.

## Agent suggestion

### 2026-12-25T23:03:57.103Z — header-fanout-plan

### 2026-12-25T23:00Z — header-fanout-plan — Achievable floors, 0/1 impossibility, and the Player hybrid architecture tranche

Existing budget spec `docs/specs/dev-loop/hot-modules-and-header-boundaries.md` (lines 101-138) sets budgets: stable ABI <=40, core type <=50, subsystem <=30, feature <=10, leaf <=3, and explicitly lists required splits (structured-log API+impl, physics per-concept, movement state vs config, map-mesh handle vs data, weapon identity vs runtime, config owning headers, avatar-rig opaque handle+accessors, actor-body opaque body handle). `docs/architecture/headers/header-hygiene.md` rule 7 says hot simulation fields stay by value, cold animation/network/render/cosmetic state may move behind pointers or separate headers (hybrid boundary). The current graph shows that most remaining fan-out above the budgets is not unused includes: it is the transitive closure of `class Player` (`src/entities/player.h`, 867 lines, 250 affected TUs; 137 direct active sources + 10 headers) embedding broad by-value fields. These rows cannot reach 0 or 1 without changing ownership/API; the honest lower bounds are:

| candidate | observed | why 0/1 is impossible / floor | what would be required |
|---|---:|---|---|
| src/debug/structured-log.h | 245 | ~242 active TUs call StructuredLogger/enums/macros; logger is resident ABI | cold EXE/ABI review: split stable logging facade/macros, PIMPL/out-of-line class, or replace direct calls; not a header-only change |
| src/debug/debug-log.h | 272 | ~248 TUs call Debug::*; 40-line thin facade | keeping facade; removing more requires replacing logging call sites/API |
| src/physics/physics-types.h | 308 | 94 TUs name geometry types; Player/World/Collider hold them by value | move weapon-collision/model/physics debug data out of Player/World (rule 7 cold fields) or opaque handles; hot collision stays by value |
| src/entities/player.h | 250 | 137 direct sources + 10 headers include Player to use its public fields/methods | split Player API into subsystem interfaces/opaque components; update all call sites; product/architecture decision |
| src/entities/avatar-rig.h | 283 | Player holds `AvatarRig rig` (player.h:703) and server.h holds `AvatarMovementCap movementCap` (server.h:416) by value | spec-required opaque rig handle + accessors; changes Player layout/internal API |
| src/entities/actor-body.h | 275 | Player holds `ActorBodyState body` (player.h:688) by value | spec-required opaque body handle + part query; changes Player layout/internal API |
| src/map/map-mesh-types.h | 305 | Player holds `Mesh renderMesh` (674), `PhysicalBody` (685), `PhysicalBodyPart` layerMeshes (158), `bodyPartMeshes` (680); World/Map/WeaponViewmodel hold meshes | spec-required mesh handle vs mesh data split; render data behind pointers/IDs |
| src/physics/movement/movement-types.h | 298 | Player embeds MovementContactSet/History/AirDebug/Sprint (615-625,683); movement-validation embeds MovementState (result line 182) | hot state stays by value per rule 7; only config subset can drop; opaque movement handle would be architecture decision |
| src/entities/animation-clip-types.h | 252 | Player animation structs embed `unordered_map<string, AnimClip>`, `AnimKeyframePart` fields (250-262) | cold animation state per rule 7 may move behind pointer/separate owner; update Player copy/serialization carefully (Player is copied into remote maps) |
| src/vip/vip-appearance.h | 287 | Player embeds VipAppearance/VipStyleDetail (520-521); 116 TUs only reach via Player | cold cosmetic state may move behind pointer/per-player cosmetic record; changes field access/API |
| src/physics/movement/actor-final-pose.h | 250 | Player/NPC hold ActorFinalPoseState by value (637) | keep hot state; only solver/result/contact split gives low fan-out for non-state edits |
| src/input/input-frame.h | 196 | Replay/Player/NPC hold InputFrame by value | player/replay state layout or opaque input snapshot |
| src/network/game-transport.h / connection-state.h / local-gameplay-readiness.h / projectile-terminal-dedupe.h / remote-entity-lifecycle.h | 130-178 | MultiplayerContext (130 TUs) holds IGameTransport unique_ptr, ConnectionState, RemoteConnectionState, ProjectileTerminalDedupe, MissingEntityTracker by value; server pulls game-transport | PIMPL/opaque `MultiplayerContext` (also isolates packet schemas from its 130 TUs) or tiny out-of-line accessors; interface/state redesign |
| src/network/schema/packet-common.h + packet-header.h | 180/180 | every packet struct embeds PacketHeader and common enums; all schema headers include common/header | split common enums per domain only if schema ownership/prerequisites allow; PacketHeader layout edit legitimately affects all packet TUs |
| src/devtools/terminal.h / gui/ui-system.h / camera.h | 131/133/160 | 131/89/96 direct source consumers respectively | real owner interfaces; budget reduction needs interface split, not include cleanup |

Player hybrid split candidate (architecture, spec-first; rule 7 permits cold state out of line): in `src/entities/player.h`, cold/render/cosmetic/animation fields that drive the transitive closure are:
- Render/model data: `PhysicalBodyPart` (144-165), `PhysicalBody` (167-175), `PendingPlayerModel` (177-201), Player `Mesh renderMesh` (674), `nodes`/`bodyColliders`/`bodyParts`/`bodyPartMeshes` (676-680), `PhysicalBody physicalBody` (685), `Mesh`/`TransformNode`/`Collider`/`BodyPart` types, `weaponColliderMesh`/`weaponCollisionCapsule(s)`/`WeaponCollisionRuntimeDebug` debug fields (869-884), `PendingPlayerModel` shared_ptr (829, already pointer but type complete in header).
- Cold cosmetic/animation: `VipAppearance` (520-521), `ActorChatState` (894), `CosmeticSlot` vector (910-912), animation config structs/maps (250-262) and `AvatarAnimationSet*`/`AvatarRig` (701-703; rig may be hot movement capability), `MiniGLTF` include line 34 and `nlohmann` via it (model loading only), `tinygltf::Image` in PendingPlayerModel.
- Hot simulation fields to keep by value per rule 7: `ActorBodyState body` (688), `ActorFinalPoseState finalPose` (637), movement contact/air/sprint fields (615-625,683), `glm` pose/vector fields, weapon runtime map (860) unless weapon state gets its own owner.
Options compared:
1. Split headers only (no Player layout change) — rejected for lowering Player closure because Player definitions still require complete types; helps edits to non-Player consumers only.
2. Move cold fields behind `std::unique_ptr`/ID handles owned by Player (per-rule-7 hybrid) — chosen candidate for spec review; needs copy/move audit because Player is copied into `std::unordered_map<uint32_t, Player> remotePlayers/remoteNpcs` (multiplayer-context.h:386-387) and maps in replay; define explicit copy/deep-clone or shared immutable state; update call sites; measure.
3. Convert hot types to opaque handles (`AvatarRig`, `ActorBodyState`) — only with spec/product acceptance; affects hot-path performance/cache locality; defer until after include hygiene.
4. Merge more types into aggregates / add wrapper headers — rejected (violates one-concept owner, increases fanout).

No source changes for this tranche in this research pass; require spec Decision log entries in header-hygiene/hot-modules + affected owner specs (networking.md for packet split, debug-logging.md for logging, movement/animations specs for state split) before implementation.

## Agent suggestion

### 2026-12-25T23:04:26.811Z — header-fanout-plan

### 2026-12-25T23:00Z — header-fanout-plan — Validation plan, execution order, and falsifiable acceptance checks

Line-number corrections/confirmations for prior appends: `src/world/world.h:31` is `#include "physics/config.h"` (also line 29 map_common.h, 32 physics-types.h, 33 collision-aabb-tree.h); `src/network/server.h:22` is the unused physics/config include; `src/debug/debug-log.h:4` is `#include "../config.h"`; `src/map/map_common.h:8` is `#include "map/map-mesh-types.h"`; `src/physics/movement/actor-final-pose.h:16` is `#include "physics/physics-types.h"` and line 34 is `CollisionOwnerKind ownerKind = CollisionOwnerKind::Unknown;`; `src/entities/player.h` includes are lines 22-35 as listed; `src/world/world.h:153` is `float chunkSize = CHUNK_SIZE;`; `src/network/server.h:112-113,1003` match only server's own names, not physics/config symbols.

Recommended execution order (each numbered item is one behavior-neutral approved build; do not mix gameplay edits; split if compile errors span owners):
1. Tranche A: hub forward declarations (`terminal-state.h` lines 8-10/15-24; `resident-state-module.h` lines 8,15,20-24; exact forward list; optional `enum GameState : int`). Highest cross-cutting reduction; no layout/signature changes. Check `git diff` only includes/forwards/direct-include additions.
2. Tranche B1: include-edge cleanup (`debug-log.h:4`, config direct adds/removals, `map_common.h:8`, struct includes for map-mesh-types, structured-log unused glm lines 18-19 and audio header move, stale structured-log direct includes). Cheap compile verification.
3. Tranche B2: type relocations (`weapon-bounce-mode.h` from weapon-collision-config.h:46-50; `avatar-cosmetic-types.h` from avatar.h:70-99; `chat-state.h` from chat-bubble.h:10-24). Keep compatibility includes in old headers.
4. Tranche C: packet-ids.h + moved packet structs + direct-consumer domain includes + narrowed multiplayer-context/server headers; update packet_registry_codegen.py/protocol_inventory.py/cpp-source-inventory.py/live.py references. Requires codegen checks and runtime join proof.
5. Tranche D: physics-types concept headers + direct-parent migration; actor-final-pose state header; weapon-types definition/runtime split; movement-config split; each can be its own build if diff/fanout review requests it.
6. Tranche E (architecture/spec-first): physics/config constant split; map-config data/registry split; Player hybrid cold-state split / opaque avatar-rig/actor-body handles. Do not start until specs/Decision log and owner review exist.

Build/evidence procedure for any implementation agent (per AGENTS.md gates):
- Before first compiler-input save: run `python devscripts/dependency_graph.py build/game/objects/efd78c1734aaf4da --affected <header>` for each changed header and record it; queue `python devscripts/build-note.py --changes "<short>" --why "<why>" --files <paths> --header-fanout <n> --expected-seconds <s>`; request approval `python devscripts/agent-coord.py build request --auto --kind integration --why <why> --expected-seconds <n> --paths <changed paths> --issue issue-25f5d7eea1d8`; only after approved `state` start root dev-loop `python devscripts/dev-loop.py --request agent-build --build-request <request-id>`; never call build.py/build_agent.py/compiler/ccache; never start a second build; delegate waiting to a background subagent/notification rather than polling; read `.dev/build-timings/<attempt>.postmortem` and append cause to issue after every build. Use edit leases (`agent-coord.py edit begin/commit`) for shared files; preserve concurrent dirty edits; do not edit another agent's lease without dialogue; use `begin --issue`/`sync`/`activity set` and end cleanly.
- After publication: inspect `build/game/current.json` generation/status/changed_headers/changed_sources, run dependency graph on the new object directory, save before/after `--affected` sets, verify exact diff against predictions (removed/retained TUs), confirm 0 stale active records (or document stale list), compare postmortem compile sum/wall and slowest TUs, confirm link succeeded and no new warnings/errors. Do not treat a build as behavior proof.
- Focused checks for all tranches: `python devscripts/cold_change_guard.py` on changed header paths (header ownership/ABI classification); `python devscripts/packet_registry_codegen.py --check`; `python -m unittest devscripts/quality/test_packet_registry_codegen.py devscripts/quality/test_udp_transport_buffer.py devscripts/quality/test_game_build_snapshot.py` (plus other related focused tests); `python devscripts/check-reference-coverage.py` and `python devscripts/check-control-coverage.py` for moved/renamed symbols/includes; `python devscripts/protocol_inventory.py` before/after to confirm wire structs unchanged; `rg` positive-control searches for moved declarations (e.g. `rg -n "WeaponRuntime|WeaponDefinition" src`).
- Runtime proof if behavior can be touched: only packets/schema codegen and enum-forwarding/GameState options have any wire/ABI-adjacent risk; for packets run an isolated root dev-loop client+server join against the published generation, verify `packet.route`/join/snapshot-applied events and pinned run/journal IDs as the prior changelog did (run 20261225_072542), then stop only the owned run. Pure include/forward/split header moves are compile/link/behavior-neutral; record that as a proof exemption with reason and still run focused Python/compile checks. Any structured-log resident `.cpp`/ABI change requires cold EXE/host build and ABI review, not a game-DLL train.

Falsifiable acceptance predicates (add measured values to this issue/changelog after build):
- Tranche A: `dependency_graph.py <new-object-dir> --focus src/terminal/terminal-state.h`/`--focus resident-state-module.h` shows only std/glm/possibly game-state includes; `--affected` for every table header matches or beats predicted (camera <=~121, world <=~132, player <=~230, weapon-system <=~25, weapon-viewmodel <=~28, duel <=~28, game-state <=~35, chat-history <=~10, multiplayer-context <=~89, replay.h <=~68, replay-factory <=~22, replay-camera <=~6, host ABI <=~120); compiler depfiles for added direct includes present.
- Tranche B: `--affected src/config.h` <=~64 and `src/debug/debug-log.h` <=~248; `src/map/map-mesh-types.h` <=~275; `src/combat/weapon-collision-config.h` <=~8; `src/avatar/avatar.h` and `avatar-autosave.h` <=~40; `src/gui/hud/chat-bubble.h` <=~18 combined with Tranche A; `src/debug/structured-log.h` <=~243; new headers' own affected counts reported honestly (chat-state ~250, weapon-bounce-mode ~250).
- Tranche C: active `--affected src/network/packets.h` == 0 (or documented residual direct users only); schema counts meet/beat table; `packet_registry_codegen.py --check` passes; `protocol_inventory.py` shows identical struct names/sizes/offsets and unchanged PACKET_* numeric IDs; isolated join/snapshot journal events prove wire behavior.
- Tranche D/E: concept counts captured; `physics-types.h` umbrella 0 active after migration; no duplicate type declarations (`rg` check); `sizeof`/layout tests pass; for Player hybrid, behavior tests + pinned runtime run prove no regression and measured fanout drops match expected floor.

## Agent suggestion

### 2026-12-25T23:04:43.317Z — header-fanout-plan

### 2026-12-25T23:00Z — header-fanout-plan — Risks, unknowns, do-not-retry list, and reproduction pointers

Risks (all proposal risk; no source was edited in this pass):
- ABI/wire: never change packet IDs, pragma pack, struct field order/size, or host ABI signatures/layouts. `packet-ids.h` move keeps values, but moving `validHeader`/struct definitions can break source/MOC? (C++ only, no MOC) and codegen/inventory scanners. `enum GameState : int` keeps representation but is a declaration change; verify ABI/source before adopting option (b) in Tranche A. `structured-log.h` is included across the resident/game-dll boundary; do not change class layout/inline linkage or edit `src/debug/structured-log.cpp` without cold EXE/ABI review.
- Compile break from missing transitive includes: many TUs rely on current umbrella headers for complete types; after each removal add the exact direct include (token lists in this issue are hypotheses; compiler errors are expected to reveal misses). Watch template types with incomplete `Player`/`WeaponViewModel`/`ActorChatState` in `std::unordered_map`/`std::unique_ptr` aliases in hub headers; fallback is to move extern aliases to a narrow header included only by real users.
- Macro/typedef/conditional includes: lexical scans strip comments/strings and do not evaluate macros, platform `#ifdef`s, PCH `-include pch.h`, or generated headers. `--usage` is a hint, not proof; `dump`/`.d` from an actual approved build is proof. `structured-log.h` MIMITA_LOG macro has 0 measured users but do not delete APIs casually; unused macros/inline bodies may still be referenced by tests/tools outside the active game graph.
- Measurement validity: default `dependency_graph.py` mix includes 684 `build/obj-debug` `.d` (24 stale/unmanifested TUs) and duplicate cache variants (up to 68 per source); use explicit `build/game/objects/<flags_identity>` and report the active graph. Newest `.d` per source is the tool's rule, not verified against `link.rsp` object hashes. Rebuilds may change `flags_identity`/object dir; capture exact dir in before/after. Concurrent agents are actively modifying unrelated files; use leases and do not revert their changes; verify snapshot/source equality before proof.
- Build cost/queue: a whole-game build is ~700 s and resource-heavy (postmortem shows host RAM pressure, capacity oscillation); one shared build at a time; queue batch/tranche notes before saving; do not treat header fanout reduction as wall-time proof (sum parallel TU seconds != wall; slow TUs in map-editor/server-gamemode/creative-video dominate recent builds). Do not mix gameplay edits in header-only builds (header-hygiene rule 8).
- Codegen/tooling drift: moving PacketType or packet structs touches `devscripts/packet_registry_codegen.py`, `protocol_inventory.py`, `cpp-source-inventory.py`, `live.py`, `config/header-fanout-allowlist.json`, generated `src/host/generated/packet-registry-v1.h` and `config/hot-reload/packet-ledger.json`; run `packet_registry_codegen.py --check` and related tests. Update allowlist maxima only after measured build; do not raise existing maxima.

Do-not-retry / rejected options:
- Do not split wire structs or pack fields differently to improve metrics; do not add parallel duplicate type definitions or wrapper layers just to lower fan-out (spec header-hygiene rules 1-5; networking.md packet layout split).
- Do not automatically remove an include solely because lexical usage lacks a declaration name (macros, aliases, transitive type completion, ABI; header-hygiene R-HEADER-USAGE-01). `--usage` counts are only candidates.
- Do not modify `src/debug/structured-log.cpp` or host cold ABI headers without EXE/ABI review; do not call a header split a behavior proof.
- Do not use `--request build`/`batch-build`/second dev-loop/compiler directly; do not delete old `.o`/cache/object directories; do not use `MIMITA_BUILD_OVERRIDE=1`.
- Do not change packet IDs/tombstones or remove `packet-rpg-profile.h`; do not create a second packet registry or hand-maintained ID list.

Explicit unknowns / next checks:
1. Compiler-verify every forward-declared template alias in Tranche A; if incomplete-type failure occurs, split the extern into a narrow header and re-measure.
2. Verify `GameState` option (b) source/ABI equivalence or keep game-state.h include (accept 127-row residual).
3. Confirm `newest .d` object mapping for generation 1576 (e.g. map `build/game/generation-1576/link.rsp` object hashes back to sources) and check whether any skipped source's chosen `.d` predates a dependency-affecting header change; record result before relying on exact deltas.
4. Re-run clean dependency graph after next approved build to check stale/missing coverage; confirm no new stale object records and compare full sorted TU-set diffs, not just counts.
5. Check hidden non-game consumers of `structured-log.h` audio declarations and of `packets.h` in tools/tests (`tools/network_smoke_build.py`, `devscripts/audit_triage.py`, `docs/specs/networking/networking.md` references) before removing includes.
6. Measure actual before/after wall time and resource postmortem for one tranche; compare summed TU seconds separately from wall time and record host resource issue if pressure appears.
7. For map-config.h (92 frequent edit) and debug-visuals.h (134; recent edit build 681.6 s), gather per-TU compile durations from a real build to rank whether splitting data/registry or slow-TU-specific forward declarations gives more wall-time benefit before investing in those splits.

Reproduction quick block:
- Clean baseline: `python devscripts/dependency_graph.py build/game/objects/efd78c1734aaf4da --top 80 --json <tmp>/clean.json`
- Per header: `python devscripts/dependency_graph.py build/game/objects/efd78c1734aaf4da --affected <header>`; `... --usage <header> --usage-json`; `... --usage-top 0 --usage-json`
- Identity/coverage: `build/game/current.json`, `.dev/build-timings/game-dll-20261225T070724946200Z-7b1430.json`, `build/source-manifest.json`, `.dev/build-snapshots/game-dll-20261225T070724946200Z-7b1430/source/src` vs `src`
- Build gate commands listed in validation append; no build/run was started in this research pass.

Status: research and issue expansion complete for this pass; no implementation claimed; plan is ready for owner/human review of the ranked tranches and the spec-first architecture items.

## User context

### 2026-12-26T01:44:22.416Z — opencode

<!-- user-context:ctx-6da704809613 -->
Context: `ctx-6da704809613`
Source reference: `ses_d50a81884ffeefN7NLhR3J711q:msg_2b00538210012RMwfP4XlyRJKr`

```text
Work in C:\mimita-v9 on the current checked-out branch.

Implement the research plan in issue-25f5d7eea1d8.

Goal
Reduce C++ header fanout as far as safely possible. Small edits should rebuild as few translation units as possible. Aim for 0 or 1 unnecessary dependent TUs wherever feasible.

Read the complete issue, including all research appendices. Treat its predictions as hypotheses to verify against current code.

Implementation order
1. Clean up terminal-state.h and resident-state-module.h forward declarations.
2. Remove the unnecessary debug-log.h → config.h dependency and fix actual consumers.
3. Apply the small type splits, starting with weapon-collision-config.h, chat-bubble.h and avatar.h.
4. Migrate packet umbrella consumers to their proper domain headers.
5. Split physics, movement, weapon and other type ownership where the evidence supports it.
6. Evaluate larger architectural changes separately through the required spec-first process.

For every tranche
- Trace actual symbols and include paths before editing.
- Remove unnecessary includes.
- Forward-declare types wherever legal.
- Move implementation into existing .cpp files when appropriate.
- Prefer deleting code and dependencies over introducing new layers.
- Preserve public interfaces, behavior, object layouts, packet IDs, serialization and ABI.
- Measure the actual affected TU sets using compiler .d files.
- Compare predicted reductions against measured reductions.
- Investigate unexpected dependencies instead of stopping at the first improvement.

Build authority
Follow AGENTS.md and the router. Use the existing shared root dev-loop exclusively. Follow coordination, build-note and build-approval gates. Batch compatible edits to avoid repeatedly rebuilding the whole DLL. Never invoke a compiler or a separate build worker directly.

Verification
- Run relevant existing tests through the approved workflow.
- Inspect build postmortems and published generation identity.
- Verify network/layout compatibility for packet changes.
- Obtain relevant runtime evidence where behavior could be affected.
- Measure before/after fanout and actual rebuild wall time.
- Distinguish compilation savings from linking and publishing time.

Continue autonomously through safe, approved tranches. If a proposed change cannot reach its predicted target, document the exact dependency that prevents it and pursue the next safe improvement.

For larger architectural changes, update the appropriate spec and follow its review requirements before implementation. Escalate only decisions that materially change product behavior, public contracts or shared authority.

Deliver
- Exact files changed.
- Before/after fanout per header.
- Actual compiled TU counts.
- Before/after build timings with build IDs.
- Tests and runtime proof.
- Remaining unavoidable dependencies and why.
- Remaining opportunities ranked by expected benefit.
- Update the issue and create the required final changelog.

Do not claim success from source inspection alone. The objective is the lowest justified dependency footprint that still works correctly.
```

## Assignment

### 2026-12-26T01:46:03.235Z — header-fanout-impl

Owner: header-fanout-impl v2

## Attempt

### 2026-12-26T01:50:08.118Z — header-fanout-impl

Source: build (build-request-04412db6a8d8:requested)
Hypothesis: Implement issue-25f5d7eea1d8 tranches A/B1/B2 and physics/config include cleanup
Result: unknown
Files: src/terminal/terminal-state.h, src/game/resident-state-module.h, src/debug/debug-log.h, src/map/map_common.h, src/combat/weapon-collision-config.h, src/combat/weapon-bounce-mode.h, src/entities/player.h, src/avatar/avatar.h, src/avatar/avatar-cosmetic-types.h, src/gui/hud/chat-bubble.h, src/gui/hud/chat-state.h, src/debug/structured-log.h, src/audio/audio-buffer-analysis.h, src/world/world.h, src/network/server.h, src/physics/config.h, src/physics/chunk-size.h
Build: build-request-04412db6a8d8 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-26T01:55:35.214Z — header-fanout-impl

Source: build (build-request-c61679132483:requested)
Hypothesis: Implement issue-25f5d7eea1d8 header fanout tranches A/B/C incl packet schema migration
Result: unknown
Files: src/terminal/terminal-state.h, src/game/resident-state-module.h, src/debug/debug-log.h, src/debug/structured-log.h, src/map/map_common.h, src/entities/player.h, src/avatar/avatar.h, src/avatar/avatar-cosmetic-types.h, src/gui/hud/chat-bubble.h, src/gui/hud/chat-state.h, src/combat/weapon-collision-config.h, src/combat/weapon-bounce-mode.h, src/network/packets.h, src/network/schema/packet-ids.h, src/network/schema/packet-player.h, src/network/schema/packet-combat.h, src/network/schema/packet-session.h, src/network/schema/packet-header.h, src/network/schema/packet-gamemode.h, src/network/multiplayer-context.h, src/network/server.h, src/world/world.h, src/physics/config.h, src/physics/chunk-size.h, devscripts/packet_registry_codegen.py, devscripts/protocol_inventory.py, devscripts/cpp-source-inventory.py, devscripts/live.py, config/hot-reload/packet-ledger.json
Build: build-request-c61679132483 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-26T02:03:01.405Z — header-fanout-impl

Source: build (build-request-2aa7cffbd92b:requested)
Hypothesis: Implement issue-25f5d7eea1d8 tranches A/B/C + physics/actor-pose/weapon header splits
Result: unknown
Files: src/game/resident-state-module.h, src/physics/physics-types.h, src/physics/collision-constants.h, src/physics/collision-primitives.h, src/physics/collision-owner-kind.h, src/physics/collision-mesh-types.h, src/physics/physics-body-types.h, src/physics/movement/actor-final-pose.h, src/physics/movement/actor-final-pose-state.h, src/combat/weapon-types.h, src/combat/weapon-definition.h, src/combat/weapon-runtime-types.h, src/combat/weapon-runtime.h, src/network/packets.h, src/network/schema/packet-ids.h, src/network/schema/packet-gamemode.h, src/network/multiplayer-context.h, src/network/server.h, src/entities/player.h, src/terminal/terminal-state.h, src/debug/debug-log.h, src/debug/structured-log.h, config/hot-reload/packet-ledger.json, devscripts/packet_registry_codegen.py, devscripts/protocol_inventory.py, devscripts/cpp-source-inventory.py, devscripts/live.py
Build: build-request-2aa7cffbd92b generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-26T02:03:48.388Z — header-fanout-impl

Source: build (build-request-d1c4b7e1903d:requested)
Hypothesis: Implement issue-25f5d7eea1d8 header fanout and packet schema migration
Result: unknown
Files: src/network/schema/packet-ids.h, config/hot-reload/packet-ledger.json, src/physics/physics-types.h, src/physics/collision-primitives.h, src/physics/collision-mesh-types.h, src/physics/physics-body-types.h, src/physics/collision-owner-kind.h, src/physics/collision-constants.h, src/physics/movement/actor-final-pose.h, src/physics/movement/actor-final-pose-state.h, src/combat/weapon-types.h, src/combat/weapon-definition.h, src/combat/weapon-runtime-types.h, src/combat/weapon-runtime.h, src/game/resident-state-module.h, src/terminal/terminal-state.h, src/debug/debug-log.h, src/debug/structured-log.h, src/entities/player.h
Build: build-request-d1c4b7e1903d generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-26T02:05:22.799Z — header-fanout-impl

Source: build (build-request-91fc8de8ce8a:requested)
Hypothesis: Retry issue-25f5d7eea1d8 header fanout build after rl_physics isolation fix
Result: unknown
Files: src/rl_physics/rl_physics_cli.cpp, src/rl_physics/rl_physics_core.cpp, src/rl_physics/rl_rocketgpu_simulation.cpp, src/network/schema/packet-ids.h, config/hot-reload/packet-ledger.json, src/physics/physics-types.h, src/combat/weapon-types.h, src/game/resident-state-module.h
Build: build-request-91fc8de8ce8a generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-26T02:06:51.349Z — header-fanout-impl

### 2026-12-26T02:06Z — header-fanout-impl — Implementation status (tranches A/B/C and first D splits)

Started implementation on shared checkout `codex/creative-studio`; working tree has concurrent agent edits and was preserved. Saved header-only/behavior-neutral changes for:
- Tranche A: forward declarations and direct-include migration for `src/terminal/terminal-state.h` and `src/game/resident-state-module.h`; kept `game/game-state.h` (unscoped enum cannot opaque-declare without changing enum declaration). Added direct owner includes to lost TUs per token scan.
- Tranche B: removed `debug-log.h` `config.h` edge; added/removed direct config/debug includes per plan; removed unused `map_common.h` map-mesh edge; split `WeaponBounceMode` to `weapon-bounce-mode.h`; `CosmeticTexture`/`CosmeticSlot` to `avatar-cosmetic-types.h`; `ChatMessage`/`ActorChatState` to `chat-state.h`; moved `AudioBufferAnalysis`/`analyzeAudioBuffer` declarations to `audio-buffer-analysis.h`, removed unused GLM includes from `structured-log.h`; moved `CHUNK_SIZE` to `physics/chunk-size.h` and removed unused `physics/config.h` edges from `world.h`/`server.h`.
- Tranche C: created `network/schema/packet-ids.h` from `packets.h` PacketType; moved top-level VIP/NPC-damage/kill/server-command structs to packet-player/combat/session; moved `validHeader` declaration to packet-header; migrated direct packet consumers to domain headers; narrowed `multiplayer-context.h`/`server.h` schemas with forward declarations; updated packet codegen/inventory paths and regenerated `config/hot-reload/packet-ledger.json`; `packet_registry_codegen.py --check` passes (`packets=89`).
- Tranche D partial: split `physics-types.h` into `collision-constants.h`, `collision-primitives.h`, `collision-owner-kind.h`, `collision-mesh-types.h`, `physics-body-types.h` (compat umbrella kept) and migrated direct includers; split `ActorFinalPoseState` to `actor-final-pose-state.h`; split `weapon-types.h` into `weapon-definition.h` and `weapon-runtime-types.h` with `weapon-runtime.h` updated.

Build attempts (all failed before compile success; no new generation published; generation remains 1576):
- `game-dll-20261226T015023438064Z-2404e0` / `build-request-04412db6a8d8`: failed pre-worker codegen (`packet_registry_codegen.py` stale ledger; packet edits raced snapshot).
- `game-dll-20261226T015200736221Z-3923eb` / `build-request-8c96802c5838` (arm-presentation peer): failed same codegen gate due shared snapshot state.
- `game-dll-20261226T015614381025Z-14269a` / `build-request-c61679132483`: compiled 2/failed 1/cancelled 475, compile-failed at `resident-state-module.h:50-51` missing forward declarations `ReplayBrowser`/`ReplayTimeline`; fixed by adding both forwards.
- `game-dll-20261226T020311116600Z-995832` / `build-request-2aa7cffbd92b`: failed pre-worker codegen again because later source include insertions shifted PACKET_* source line references; regenerated ledger and `packet_registry_codegen.py --check` passes.
- `game-dll-20261226T020359318139Z-6011a9` / `build-request-d1c4b7e1903d`: failed toolchain `rl_physics_target` because migration scanner accidentally added `physics/collision-mesh-types.h`/`combat/weapon-runtime-types.h` to isolated `src/rl_physics/*.cpp` (forbidden glm include); reverted those five include lines; `packet_registry_codegen.py --check` passes again.
- Current attempt `game-dll-20261226T020528786934Z-1b9d08` / `build-request-91fc8de8ce8a`: started 02:05Z, currently building; will measure new depfiles and run focused tests/runtime proof after terminal. No behavior proof claimed yet.

## Attempt

### 2026-12-26T02:13:38.246Z — header-fanout-impl

Source: build (build-request-107f7ba0f88c:requested)
Hypothesis: Fix ragdoll-mode/packet-vehicle includes and continue issue-25f5d7eea1d8 build
Result: unknown
Files: src/ragdoll/ragdoll-mode.h, src/network/schema/packet-vehicle.h, src/entities/player.h, src/network/packet-ids.h
Build: build-request-107f7ba0f88c generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-26T02:13:39.122Z — header-fanout-impl

Message: `msg-3c9a87b44848` (build-approval)

Subject: Build approval requested: build-request-107f7ba0f88c

Build request build-request-107f7ba0f88c from header-fanout-impl is waiting for a peer decision.

Paths: src/ragdoll/ragdoll-mode.h, src/network/schema/packet-vehicle.h, src/entities/player.h, src/network/packet-ids.h
Expected seconds: 900
Why: Fix ragdoll-mode/packet-vehicle includes and continue issue-25f5d7eea1d8 build

Reply with `agent-coord.py build approve build-request-107f7ba0f88c` or `agent-coord.py build reject build-request-107f7ba0f88c --reason "..."`.

## Agent discussion and suggestions

### 2026-12-26T02:14:02.746Z — header-fanout-impl

Message: `msg-4555a59df9c9` (message)

Subject: Shared ragdoll-mode/weapon-definition include fix

Build 29e2fc failed because player.h no longer transitively includes weapon-types.h, leaving ArmRagdollConfig undeclared in src/ragdoll/ragdoll-mode.h. I added #include "combat/weapon-definition.h" to ragdoll-mode.h (minimal compile fix; signatures/layout unchanged) and added packet-physical prerequisite include to packet-vehicle.h. My build request build-request-107f7ba0f88c is proposed awaiting your approval or your next shared build. If you have already fixed ragdoll-mode.h, please keep the include and approve/proceed; thank you.

## Agent discussion and suggestions

### 2026-12-26T02:32:46.530Z — header-fanout-impl

Message: `msg-6c99d7b19105` (message)

Subject: Packet ledger refreshed; replay include fixes in tree

I regenerated config/hot-reload/packet-ledger.json after source-line shifts from include cleanup; packet_registry_codegen.py --check passes again. Added replay/replay.h to multiplayer-tick.cpp and player-commands.cpp for ReplayEffectEvent/captureReplayEffect. Please request/approve the next shared build when ready; I will not edit compiler inputs during its snapshot.

## Attempt

### 2026-12-26T02:32:47.058Z — header-fanout-impl

Source: build (build-request-6383139d73a2:requested)
Hypothesis: Continue issue-25f5d7eea1d8 header fanout implementation after codegen refresh and replay include fix
Result: unknown
Files: src/network/multiplayer-tick.cpp, src/terminal/player-commands.cpp, config/hot-reload/packet-ledger.json, src/physics/physics-types.h, src/combat/weapon-types.h, src/entities/player.h, src/ragdoll/ragdoll-mode.h, src/network/schema/packet-vehicle.h
Build: build-request-6383139d73a2 generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-26T02:32:47.923Z — header-fanout-impl

Message: `msg-96004454f46a` (build-approval)

Subject: Build approval requested: build-request-6383139d73a2

Build request build-request-6383139d73a2 from header-fanout-impl is waiting for a peer decision.

Paths: src/network/multiplayer-tick.cpp, src/terminal/player-commands.cpp, config/hot-reload/packet-ledger.json, src/physics/physics-types.h, src/combat/weapon-types.h, src/entities/player.h, src/ragdoll/ragdoll-mode.h, src/network/schema/packet-vehicle.h
Expected seconds: 900
Why: Continue issue-25f5d7eea1d8 header fanout implementation after codegen refresh and replay include fix

Reply with `agent-coord.py build approve build-request-6383139d73a2` or `agent-coord.py build reject build-request-6383139d73a2 --reason "..."`.

## Attempt

### 2026-12-26T02:33:36.651Z — header-fanout-impl

Source: build (build-request-6383139d73a2:rejected)
Hypothesis: build build-request-6383139d73a2 reached rejected
Result: fail
Build: build-request-6383139d73a2 generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Attempt

### 2026-12-26T02:33:42.669Z — header-fanout-impl

Source: build (build-request-b51f2d262583:requested)
Hypothesis: Continue issue-25f5d7eea1d8 after codegen refresh/replay fix; ragdoll-mode include already approved in 107f7ba0f88c
Result: unknown
Files: src/network/multiplayer-tick.cpp, src/terminal/player-commands.cpp, config/hot-reload/packet-ledger.json, src/physics/physics-types.h, src/combat/weapon-types.h, src/entities/player.h, src/network/schema/packet-vehicle.h, src/network/schema/packet-gamemode.h, src/network/schema/packet-physical.h
Build: build-request-b51f2d262583 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-26T02:45:34.610Z — header-fanout-impl

Source: build (build-request-180179ada01a:requested)
Hypothesis: Fix map headers missing map-mesh-types after map_common narrowing and continue issue-25f5d7eea1d8 build
Result: unknown
Files: src/world/streamed-world-layer.h, src/map/map-loader-mesh.h, src/map/map_render.h, config/hot-reload/packet-ledger.json
Build: build-request-180179ada01a generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-26T03:11:44.218Z — header-fanout-impl

Source: build (build-request-b7e8c5e87d6e:requested)
Hypothesis: Continue issue-25f5d7eea1d8 after replay player.h/config-path compile fixes
Result: unknown
Files: src/replay/replay-editor-commands.cpp, src/replay/replay-export.cpp, src/terminal/replay-commands.cpp, src/physics/physics-mini.cpp, config/hot-reload/packet-ledger.json
Build: build-request-b7e8c5e87d6e generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-26T03:30:12.977Z — header-fanout-impl

### 2026-12-26T03:35Z — header-fanout-impl — Implementation result: safe splits published in generation 1594/1595

Implemented the issue's safe tranches on the shared checkout (branch `codex/creative-studio`, HEAD `c24bc7c6c6cd6816bf3321683ef17c6cb9e2d27a`, concurrent peer edits preserved).

Chosen changes (preserve runtime behavior, packet IDs/wire sizes/layouts, function signatures, object layouts):
- Removed unused edges: `debug-log.h` -> `config.h` (plus 25 direct config includes, 16 stale config and 24 stale debug-log includes removed) and `map_common.h` -> `map-mesh-types.h` (14 direct mesh includes added).
- Hub forward declarations + direct consumer includes for `terminal-state.h`, `resident-state-module.h`, `player.h` (direct nlohmann/json), `multiplayer-context.h`, `server.h`, `world.h`, `camera.h`, replay/duel/weapon leaders; `engine-tick-net.cpp` etc. got complete types directly.
- New vocabulary headers: `collision-constants.h`, `collision-primitives.h`, `collision-owner-kind.h`, `collision-mesh-types.h`, `physics-body-types.h`, `physics/chunk-size.h`, `movement/actor-final-pose-state.h`, `combat/weapon-definition.h`, `combat/weapon-runtime-types.h`, `combat/weapon-bounce-mode.h`, `avatar/avatar-cosmetic-types.h`, `gui/hud/chat-state.h`, `audio/audio-buffer-analysis.h`.
- Packet migration: new `network/schema/packet-ids.h`; moved top-level structs into `packet-player.h`, `packet-combat.h`, `packet-session.h`; `validHeader` into `packet-header.h`; fixed prerequisites in `packet-gamemode.h`, `packet-vehicle.h`; `packets.h` is now umbrella only; all active consumers migrated per-file.
- Tooling/records: updated `devscripts/packet_registry_codegen.py`, `protocol_inventory.py`, `cpp-source-inventory.py`, `live.py`; regenerated `config/hot-reload/packet-ledger.json`; ratcheted `config/header-fanout-allowlist.json` to measured maxima for reduced headers and recorded 12 new headers above the 100-dependent limit; added decision in `docs/architecture/headers/header-hygiene.md` and append-only note in `docs/specs/networking/networking.md`.
- Exact changed files: 14 new headers, core header edits, direct include fixes and 276 include-migration consumers are enumerated in `docs/changelog/2026-12-25/20261225-header-fanout-implementation.md` and `docs/changelog/2026-12-25/20261225-header-fanout-include-migrations.tsv`.

Measured compiler depfile fan-out (generation 1576 baseline 714 sources vs generation 1594 post-graph 715 sources/809 depfiles/0 stale):
- `physics-types.h` 308 -> 0 (new `collision-primitives.h` floor 300); `weapon-types.h` 289 -> 0 (new `weapon-runtime-types.h` 235, `weapon-definition.h` 161, `weapon-bounce-mode.h` 233); `weapon-collision-config.h` 250 -> 6; `actor-final-pose.h` 250 -> 7 (new state header 233).
- `config.h` 280 -> 65; `debug-log.h` 272 -> 248; `structured-log.h` 245 -> 243; `avatar.h` 262 -> 40 (`avatar-cosmetic-types.h` 245); `chat-bubble.h` 256 -> 23 (`chat-state.h` 233); `map_common.h` 218 -> 158; `map-mesh-types.h` 305 -> 292; `physics/config.h` 231 -> 117; `chunk-size.h` 178 new.
- `packets.h` 176 -> 0; `packet-session.h` 176 -> 11; `packet-luau.h` -> 2; `packet-vehicle.h` -> 2; `packet-gamemode.h` 180 -> 69; `packet-avatar.h` 176 -> 73; `packet-chat.h` -> 75; `packet-player.h` 180 -> 119; `packet-snapshot.h` 180 -> 120; `packet-combat.h` 180 -> 136; `packet-common.h` 180 -> 141; `packet-header.h` 180 -> 139; `packet-physical.h` 176 -> 91; `packet-ids.h` 38 new.
- `replay-factory.h` 128 -> 22; `replay-camera.h` 126 -> 6; `replay.h` 153 -> 70; `weapon-viewmodel.h` 128 -> 31; `weapon-system.h` 99 -> 25; `duel.h` 102 -> 27; `game-host-abi.h` 170 -> 121; `world.h` 179 -> 140; `camera.h` 160 -> 125; `player.h` 250 -> 233; `avatar-rig.h` 283 -> 266; `actor-body.h` 275 -> 258; `movement-types.h` 298 -> 282; `vip-appearance.h` 287 -> 270.
- Retained floors are real by-value/API users (top: pch 697 forced, collision-primitives 300, map-mesh-types 292, movement-types 282, vip-appearance 270, avatar-rig 266, actor-body 258, debug-log 248, avatar-cosmetic-types 245, structured-log 243).
- Allowlist gate still reports 6 pre-existing growth entries whose maxima were not raised (pch 697>629, movement-types 282>277, actor-body 258>257, ui-system 133>115, terminal 132>114, game-state 127>113).

Build evidence:
- Failed convergence attempts (shared tree/cache): `00be61` pre-worker ledger drift; `c4ad5a` compile failed 373/1 (streamed-world-layer Mesh/Vertex; 579.976 s compile, 598.232 s total); `a97d0f` compile failed 86/1 (DebugConfig config.h shadow; 189.864 s compile, 218.367 s total); `8d104f` 17/1 same (22.751 s, 46.231 s); `b2f71b` 651/1 same (840.258 s compile, 858.519 s total); `47ca14` 55/1 replay-editor-commands unique_ptr<Player> (83.624 s, 105.723 s); `e62a35` 5/1 replay-export unique_ptr<Player> (15.99 s, 32.794 s). All failures fixed by direct complete-type/config-path includes.
- Published generation 1594: build `game-dll-20261226T031152568014Z-468149` (request `build-request-b7e8c5e87d6e`), compiled 101, skipped 695, failed 0, total 200.441 s (postmortem wall 202.336 s), compile 168.852 s, link 5.928 s; `game-g1594.dll`.
- Published generation 1595: build `game-dll-20261226T031616359001Z-785185` (peer one-TU fix `src/host/vr-openxr.cpp`), compiled 1, skipped 795, total 23.528 s (wall 24.394 s), compile 1.407 s, link 3.830 s; `game-g1595.dll`.
- Postmortems are embedded in `.dev/build-timings/<build-id>.json` and `logs/2026-12-25/20261225_232110_01/dev-loop/events.jsonl`. No matched single-header before/after wall-time experiment was run; saved compile times reflect cache state after failed attempts.

Verification/runtime proof:
- `packet_registry_codegen.py --check` passes (`ok packets=89`); generated `src/host/generated/packet-registry-v1.h` has no diff -> no packet ID/wire schema changes.
- 39 focused Python tests pass; reference/control coverage checks exit 0 (31 items, 31 consumed, 0 missing).
- Isolated run `20261226_032041` (pinned EXE artifact `2026-12-23T23-23-29.341033Z`, sha256 `bc65184e...0ada6b`; game gen 1594, sha256 `22393246...fb42c`, hot-swapped to 1595): `network.client.join.accepted` (player 1); `network.client.snapshot.applied` 6934 received, 0 missed (latest server_tick 3281, remote_npcs 9, entity_count 10); server snapshot sends 47, failed_chunks 0; `agent.snapshot fanout-check` completed at tick 2928. Journals `logs/2026-12-26/20261226_032041/{server-01,client-01}/events.jsonl`; own test run stopped (PIDs 23448/26472 exited); primary run untouched.

Remaining unavoidable floors and ranked opportunities:
1. Cold/by-value state inside Player keeps the 233-300 cluster: VIP appearance (270), AvatarRig (266), ActorBody (258), animation clips (235), movement config (282), input frame (147), weapon runtime types (235). Moving these to handles/pointers/opaque state is the only route below ~200 but changes layout, so requires a separate spec/owner decision.
2. Split `collision-primitives.h` (300) by value-embedded types vs reference-only helpers; real by-value embedders (`Player`, `World`) remain the floor until opportunity 1.
3. Packet schema residual floors (`packet-common` 141, `packet-header` 139, `packet-combat` 136, `packet-snapshot` 120, `packet-player` 119) survive because `multiplayer-context.h`/`server.h` hold queues by value; pimpl queue holders plus splitting shared enums/limits by domain could lower further.
4. `debug-log.h` 248 and `structured-log.h` 243 are near the true caller floor; fresh reduction needs a logging API split or removing log includes from headers, not more include churn.
5. `map-mesh-types.h` 292 / `map_common.h` 158; mesh handle split or GLB authored base move to a world-owned header could lower these, with layout/owner review.
6. Re-run the allowlist ratchet baseline review for the 6 pre-existing entries when their owners are ready; do not raise maxima.

No push/commit was made; changes remain in the shared working tree. Final changelog `docs/changelog/2026-12-25/20261225-header-fanout-implementation.md` validates.

## User context

### 2026-12-26T17:20:55.634Z — opencode

<!-- user-context:ctx-32443d58ef8a -->
Context: `ctx-32443d58ef8a`
Source reference: `ses_d50a81884ffeefN7NLhR3J711q:msg_2b35ea98b001zOgSk5ZvGzujGL`

```text
Work in C:\mimita-v9 on the current branch.

Goal
Continue reducing C++ header fanout after issue-25f5d7eea1d8.
Focus on the remaining Player dependency cluster.

Read the full implementation report and current header-hygiene spec.

Phase 1 — Deep investigation
Trace every by-value member of Player that pulls in large headers.

For each member, identify
- Exact type, declaration and definition.
- Every reader and writer across the repository.
- Whether it needs to exist directly inside Player.
- Whether it can move into an existing owner.
- Whether forward declarations or a private implementation would help.
- Copy/move, lifetime, serialization, networking, hot-reload and performance implications.
- Actual compiler-depfile fanout and predicted savings.

Investigate avatar, animation, physics, movement, weapons, cosmetics and chat state.

Phase 2 — Design
Find the smallest safe ownership changes that minimize fanout.
Prefer existing owners and simple code.

Write or update the required specs before changing ownership.
Preserve gameplay behavior and network contracts.

Do not assume moving a type into another header eliminates its dependencies. Trace all remaining paths.

Phase 3 — Implementation
Implement the safe, justified changes in batches.
Use the existing root dev-loop and mandatory build approval workflow.

Measure actual before/after dependency sets and build timings.
Run relevant tests and live multiplayer validation where applicable.

Phase 4 — Build latency
Investigate why the one-TU follow-up took 23.528 seconds despite only 1.407 seconds of compilation.

Break down detection, queueing, compilation, linking, publishing and activation using measured evidence.

Keep build-latency improvements separately scoped from Player ownership.

Deliver
- Exact ownership and file changes.
- Before/after fanout for each affected header.
- Actual compiled TU counts and wall times.
- Remaining unavoidable dependencies.
- Test and runtime evidence.
- Updated issue and changelog.

Continue through safe changes autonomously.
Escalate decisions that materially change public contracts or gameplay.
```

## Attempt

### 2026-12-26T17:38:43.242Z — player-fanout

Source: build (build-request-b7f7bc8e6f88:requested)
Hypothesis: issue-25f5d7eea1d8: Player hybrid boundary phase 2 (animation/model-load/cosmetic/chat/weapon-debug/rig ownership) compile and verify
Result: unknown
Files: src/entities/player.h, src/entities/player.cpp, src/entities/player-animation.cpp, src/entities/player-animation-config.h, src/entities/player-avatar-animations.h, src/entities/player-loader.cpp, src/entities/player-animation-types.h, src/entities/player-model-load.h, src/combat/weapon-collision-debug.h, src/combat/weapon-collision-config.cpp, src/combat/weapon-system.cpp, src/combat/weapon-swordsword.cpp, src/debug/debug-visuals-scene.cpp, src/physics/physics-mini.cpp, src/physics/movement/physics-gravity.cpp, src/physics/movement/actor-triangle-solver.cpp, src/physics/movement/physics-collision-glb-body.cpp, src/physics/movement/physics-collision-body.cpp, src/physics/movement/actor-collision-mesh.cpp, src/network/multiplayer-reconcile.cpp, src/network/multiplayer-tick.cpp, src/engine/engine-tick-net.cpp, src/engine/engine-tick-combat.cpp, src/engine/engine-tick-ui-game-hud.cpp, src/main-systems.cpp, src/terminal/terminal-debug-toggles.cpp, src/terminal/player-commands.cpp, src/game/gamemode-manager.cpp, src/avatar/avatar.cpp, src/avatar/avatar-atlas.cpp, config/hot-reload/packet-ledger.json, docs/architecture/headers/header-hygiene.md
Build: build-request-b7f7bc8e6f88 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-26T17:39:05.934Z — opencode

<!-- user-context:ctx-be74b233d805 -->
Context: `ctx-be74b233d805`
Source reference: `ses_d4c90b3d1ffe5MpJWdd0lgx6nW:msg_2b36f4cea002qxRzhQ83KRNcsc`

```text
You are a subagent spawned by another session.
Read-only monitor in C:\mimita-v9. Watch build request `build-request-b7f7bc8e6f88` (agent player-fanout, issue-25f5d7eea1d8) until it reaches a terminal state and its build attempt completes. Check `python devscripts/agent-coord.py --agent player-fanout build list` to get its build_attempt_id, then monitor `python devscripts/dev-loop.py --status`, `build/game/progress.json`, `.dev/build-timings/<attempt>.json` and `.jsonl`, and the current dev-loop journal (`logs/<date>/<run>/dev-loop/events.jsonl`). Do not edit files, start/stop builds, or invoke compilers. Poll every 15-30 seconds. Report: request status, build_attempt_id, final status, published generation, compiled/skipped/failed counts, total/compile/link seconds, postmortem path, failure phase, and ALL compile errors with exact file:line and error text grouped by cause. Be concise but complete.
```

## Attempt

### 2026-12-26T17:42:21.248Z — player-fanout

Source: build (build-request-f97dbe8825cc:requested)
Hypothesis: issue-25f5d7eea1d8: retry Player hybrid boundary phase 2 after emptyWeaponCollisionDebug value-init fix
Result: unknown
Files: src/entities/player.h, src/entities/player.cpp, src/entities/player-animation.cpp, src/entities/player-animation-config.h, src/entities/player-avatar-animations.h, src/entities/player-loader.cpp, src/entities/player-animation-types.h, src/entities/player-model-load.h, src/combat/weapon-collision-debug.h, src/combat/weapon-collision-config.cpp, src/combat/weapon-system.cpp, src/combat/weapon-swordsword.cpp, src/debug/debug-visuals-scene.cpp, src/physics/physics-mini.cpp, src/physics/movement/physics-gravity.cpp, src/physics/movement/actor-triangle-solver.cpp, src/physics/movement/physics-collision-glb-body.cpp, src/physics/movement/physics-collision-body.cpp, src/physics/movement/actor-collision-mesh.cpp, src/network/multiplayer-reconcile.cpp, src/network/multiplayer-tick.cpp, src/engine/engine-tick-net.cpp, src/engine/engine-tick-combat.cpp, src/engine/engine-tick-ui-game-hud.cpp, src/main-systems.cpp, src/terminal/terminal-debug-toggles.cpp, src/terminal/player-commands.cpp, src/game/gamemode-manager.cpp, src/avatar/avatar.cpp, src/avatar/avatar-atlas.cpp, config/hot-reload/packet-ledger.json, docs/architecture/headers/header-hygiene.md
Build: build-request-f97dbe8825cc generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-26T17:42:37.886Z — opencode

<!-- user-context:ctx-7a34e65f18d5 -->
Context: `ctx-7a34e65f18d5`
Source reference: `ses_d4c8d7834ffe4RPrLJuT6Nygi2:msg_2b372888e001aTn3e7Q1UQ4K5A`

```text
You are a subagent spawned by another session.
Read-only monitor in C:\mimita-v9. Watch build request `build-request-f97dbe8825cc` (agent player-fanout, issue-25f5d7eea1d8) until terminal. Check `python devscripts/agent-coord.py --agent player-fanout build list` to get its build_attempt_id and status; watch `python devscripts/dev-loop.py --status`, `build/game/progress.json`, `.dev/build-timings/<attempt>.json`/`.jsonl`, and journal. Do not edit, start/stop builds, or invoke compilers. Poll every 15-30s. Report final request status, build attempt id, published generation, compiled/skipped/failed/cancelled counts, total/compile/link/object_scan seconds, failure phase, postmortem path, and ALL compile errors with exact file:line and error text grouped by cause. Be concise but complete.
```

## Attempt

### 2026-12-26T17:51:33.894Z — player-fanout

Source: build (build-request-699cc21e10d3:requested)
Hypothesis: issue-25f5d7eea1d8: Player hybrid boundary phase 2b + aim-commands fix build/verify
Result: unknown
Files: src/entities/player.h, src/entities/player.cpp, src/entities/player-animation.cpp, src/entities/player-animation-config.h, src/entities/player-avatar-animations.h, src/entities/player-loader.cpp, src/entities/player-animation-types.h, src/entities/player-model-load.h, src/combat/weapon-collision-debug.h, src/combat/weapon-collision-config.cpp, src/combat/weapon-system.cpp, src/combat/weapon-swordsword.cpp, src/debug/debug-visuals-scene.cpp, src/physics/physics-mini.cpp, src/physics/movement/physics-gravity.cpp, src/physics/movement/actor-triangle-solver.cpp, src/physics/movement/physics-collision-glb-body.cpp, src/physics/movement/physics-collision-body.cpp, src/physics/movement/actor-collision-mesh.cpp, src/network/multiplayer-context.h, src/network/multiplayer-reconcile.cpp, src/network/multiplayer-tick.cpp, src/network/multiplayer-interpolation.cpp, src/network/multiplayer-shots.cpp, src/engine/engine-tick-net.cpp, src/engine/engine-tick-combat.cpp, src/engine/engine-tick-ui-game-hud.cpp, src/main-systems.cpp, src/terminal/terminal-debug-toggles.cpp, src/terminal/player-commands.cpp, src/terminal/vip-commands.cpp, src/game/gamemode-manager.cpp, src/avatar/avatar.cpp, src/avatar/avatar-atlas.cpp, src/entities/aim-commands.cpp, src/entities/player-render.cpp, src/render/render-player.cpp, src/ragdoll/ragdoll-mode.cpp, src/mapeditor/map-editor.cpp, src/sim/simulate-tick.cpp, src/devtools/scenario-recorder.cpp, src/auth/auth-system.cpp, src/gui/hud/chat-bubble.cpp, src/gui/hud/player-nameplates.cpp, src/gui/menus/menu-avatar-preview.cpp, config/hot-reload/packet-ledger.json, docs/architecture/headers/header-hygiene.md
Build: build-request-699cc21e10d3 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-26T17:51:49.154Z — opencode

<!-- user-context:ctx-178636203ffa -->
Context: `ctx-178636203ffa`
Source reference: `ses_d4c850eebffeH3XzcB9Z9D26ui:msg_2b37af22b0012UFFP1NMF3pyqh`

```text
You are a subagent spawned by another session.
Read-only monitor in C:\mimita-v9. Watch build request `build-request-699cc21e10d3` (agent player-fanout, issue-25f5d7eea1d8) until terminal. Check `python devscripts/agent-coord.py --agent player-fanout build list` to get its build_attempt_id and status; watch `python devscripts/dev-loop.py --status`, `build/game/progress.json`, `.dev/build-timings/<attempt>.json`/`.jsonl`, and journal. Do not edit, start/stop builds, or invoke compilers. Poll every 15-30s. Report final request status, build attempt id, published generation, compiled/skipped/failed/cancelled counts, total/compile/link/object_scan seconds, failure phase, postmortem path, and ALL compile errors with exact file:line and error text grouped by cause. Be concise but complete.
```

## Attempt

### 2026-12-26T17:56:09.199Z — player-fanout

Source: build (build-request-7f38c4c7e294:requested)
Hypothesis: issue-25f5d7eea1d8: retry Player hybrid boundary after remaining VIP accessor and PlayerBodyState ctor fixes
Result: unknown
Files: src/entities/player.h, src/entities/player.cpp, src/entities/player-animation.cpp, src/entities/player-animation-config.h, src/entities/player-avatar-animations.h, src/entities/player-loader.cpp, src/entities/player-animation-types.h, src/entities/player-model-load.h, src/combat/weapon-collision-debug.h, src/combat/weapon-collision-config.cpp, src/combat/weapon-system.cpp, src/combat/weapon-swordsword.cpp, src/debug/debug-visuals-scene.cpp, src/physics/physics-mini.cpp, src/physics/movement/physics-gravity.cpp, src/physics/movement/actor-triangle-solver.cpp, src/physics/movement/physics-collision-glb-body.cpp, src/physics/movement/physics-collision-body.cpp, src/physics/movement/actor-collision-mesh.cpp, src/network/multiplayer-context.h, src/network/multiplayer-reconcile.cpp, src/network/multiplayer-tick.cpp, src/network/multiplayer-interpolation.cpp, src/network/multiplayer-shots.cpp, src/engine/engine-tick-net.cpp, src/engine/engine-tick-combat.cpp, src/engine/engine-tick-ui-game-hud.cpp, src/main-systems.cpp, src/terminal/terminal-debug-toggles.cpp, src/terminal/player-commands.cpp, src/terminal/vip-commands.cpp, src/game/gamemode-manager.cpp, src/avatar/avatar.cpp, src/avatar/avatar-atlas.cpp, src/entities/aim-commands.cpp, src/entities/player-render.cpp, src/render/render-player.cpp, src/ragdoll/ragdoll-mode.cpp, src/mapeditor/map-editor.cpp, src/sim/simulate-tick.cpp, src/devtools/scenario-recorder.cpp, src/auth/auth-system.cpp, src/gui/hud/chat-bubble.cpp, src/gui/hud/player-nameplates.cpp, src/gui/menus/menu-avatar-preview.cpp, src/duel/duel-queue.cpp, src/duel/duel-ui.cpp, src/network/community-match-client.cpp, config/hot-reload/packet-ledger.json, docs/architecture/headers/header-hygiene.md
Build: build-request-7f38c4c7e294 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-26T17:56:24.029Z — opencode

<!-- user-context:ctx-32d7290a7482 -->
Context: `ctx-32d7290a7482`
Source reference: `ses_d4c80dc02ffeiclTZ2Jb7n4CZW:msg_2b37f2406002RfCsDP4wEpxzat`

```text
You are a subagent spawned by another session.
Read-only monitor in C:\mimita-v9. Watch build request `build-request-7f38c4c7e294` (agent player-fanout, issue-25f5d7eea1d8) until terminal. Check `python devscripts/agent-coord.py --agent player-fanout build list` to get its build_attempt_id and status; watch `python devscripts/dev-loop.py --status`, `build/game/progress.json`, `.dev/build-timings/<attempt>.json`/`.jsonl`, and journal. Do not edit, start/stop builds, or invoke compilers. Poll every 15-30s. Report final request status, build attempt id, published generation, compiled/skipped/failed/cancelled counts, total/compile/link/object_scan seconds, failure phase, postmortem path, and ALL compile errors with exact file:line and error text grouped by cause. Be concise but complete.
```

## Attempt

### 2026-12-26T18:02:58.424Z — player-fanout

Source: build (build-request-cc76010e86f8:requested)
Hypothesis: issue-25f5d7eea1d8: retry Player hybrid boundary after main-menu ActorChatState complete-type include
Result: unknown
Files: src/entities/player.h, src/entities/player.cpp, src/entities/player-animation.cpp, src/entities/player-animation-config.h, src/entities/player-avatar-animations.h, src/entities/player-loader.cpp, src/entities/player-animation-types.h, src/entities/player-model-load.h, src/combat/weapon-collision-debug.h, src/combat/weapon-collision-config.cpp, src/combat/weapon-system.cpp, src/combat/weapon-swordsword.cpp, src/debug/debug-visuals-scene.cpp, src/physics/physics-mini.cpp, src/physics/movement/physics-gravity.cpp, src/physics/movement/actor-triangle-solver.cpp, src/physics/movement/physics-collision-glb-body.cpp, src/physics/movement/physics-collision-body.cpp, src/physics/movement/actor-collision-mesh.cpp, src/network/multiplayer-context.h, src/network/multiplayer-reconcile.cpp, src/network/multiplayer-tick.cpp, src/network/multiplayer-interpolation.cpp, src/network/multiplayer-shots.cpp, src/engine/engine-tick-net.cpp, src/engine/engine-tick-combat.cpp, src/engine/engine-tick-ui-game-hud.cpp, src/main-systems.cpp, src/terminal/terminal-debug-toggles.cpp, src/terminal/player-commands.cpp, src/terminal/vip-commands.cpp, src/game/gamemode-manager.cpp, src/avatar/avatar.cpp, src/avatar/avatar-atlas.cpp, src/entities/aim-commands.cpp, src/entities/player-render.cpp, src/render/render-player.cpp, src/ragdoll/ragdoll-mode.cpp, src/mapeditor/map-editor.cpp, src/sim/simulate-tick.cpp, src/devtools/scenario-recorder.cpp, src/auth/auth-system.cpp, src/gui/hud/chat-bubble.cpp, src/gui/hud/player-nameplates.cpp, src/gui/menus/menu-avatar-preview.cpp, src/duel/duel-queue.cpp, src/duel/duel-ui.cpp, src/network/community-match-client.cpp, src/game/main-menu-command-module.cpp, config/hot-reload/packet-ledger.json, docs/architecture/headers/header-hygiene.md
Build: build-request-cc76010e86f8 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-26T18:03:22.320Z — opencode

<!-- user-context:ctx-ece5ad258337 -->
Context: `ctx-ece5ad258337`
Source reference: `ses_d4c7a7c8dffeLyQ8aP4o5wZwPh:msg_2b3858383001S56fqOTHAe45Tz`

```text
You are a subagent spawned by another session.
Read-only monitor in C:\mimita-v9. Watch build request `build-request-cc76010e86f8` (agent player-fanout, issue-25f5d7eea1d8) until terminal. Check `python devscripts/agent-coord.py --agent player-fanout build list` to get its build_attempt_id and status; watch `python devscripts/dev-loop.py --status`, `build/game/progress.json`, `.dev/build-timings/<attempt>.json`/`.jsonl`, and journal. Do not edit, start/stop builds, or invoke compilers. Poll every 15-30s. Report final request status, build attempt id, published generation, compiled/skipped/failed/cancelled counts, total/compile/link/object_scan seconds, failure phase, postmortem path, and ALL compile errors with exact file:line and error text grouped by cause. Be concise but complete.
```

## Attempt

### 2026-12-26T18:06:24.656Z — player-fanout

Source: build (build-request-94db610e2e29:requested)
Hypothesis: issue-25f5d7eea1d8: retry Player hybrid boundary after player-animation rig scope fix
Result: unknown
Files: src/entities/player.h, src/entities/player.cpp, src/entities/player-animation.cpp, src/entities/player-animation-config.h, src/entities/player-avatar-animations.h, src/entities/player-loader.cpp, src/entities/player-animation-types.h, src/entities/player-model-load.h, src/combat/weapon-collision-debug.h, src/combat/weapon-collision-config.cpp, src/combat/weapon-system.cpp, src/combat/weapon-swordsword.cpp, src/debug/debug-visuals-scene.cpp, src/physics/physics-mini.cpp, src/physics/movement/physics-gravity.cpp, src/physics/movement/actor-triangle-solver.cpp, src/physics/movement/physics-collision-glb-body.cpp, src/physics/movement/physics-collision-body.cpp, src/physics/movement/actor-collision-mesh.cpp, src/network/multiplayer-context.h, src/network/multiplayer-reconcile.cpp, src/network/multiplayer-tick.cpp, src/network/multiplayer-interpolation.cpp, src/network/multiplayer-shots.cpp, src/engine/engine-tick-net.cpp, src/engine/engine-tick-combat.cpp, src/engine/engine-tick-ui-game-hud.cpp, src/main-systems.cpp, src/terminal/terminal-debug-toggles.cpp, src/terminal/player-commands.cpp, src/terminal/vip-commands.cpp, src/game/gamemode-manager.cpp, src/avatar/avatar.cpp, src/avatar/avatar-atlas.cpp, src/entities/aim-commands.cpp, src/entities/player-render.cpp, src/render/render-player.cpp, src/ragdoll/ragdoll-mode.cpp, src/mapeditor/map-editor.cpp, src/sim/simulate-tick.cpp, src/devtools/scenario-recorder.cpp, src/auth/auth-system.cpp, src/gui/hud/chat-bubble.cpp, src/gui/hud/player-nameplates.cpp, src/gui/menus/menu-avatar-preview.cpp, src/duel/duel-queue.cpp, src/duel/duel-ui.cpp, src/network/community-match-client.cpp, src/game/main-menu-command-module.cpp, config/hot-reload/packet-ledger.json, docs/architecture/headers/header-hygiene.md
Build: build-request-94db610e2e29 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-26T18:06:40.162Z — opencode

<!-- user-context:ctx-4faf298052ea -->
Context: `ctx-4faf298052ea`
Source reference: `ses_d4c777572ffeDMm5viryCQbolL:msg_2b3888a9c0019uLtWv07hTmPoc`

```text
You are a subagent spawned by another session.
Read-only monitor in C:\mimita-v9. Watch build request `build-request-94db610e2e29` (agent player-fanout, issue-25f5d7eea1d8) until terminal. Check `python devscripts/agent-coord.py --agent player-fanout build list` to get its build_attempt_id and status; watch `python devscripts/dev-loop.py --status`, `build/game/progress.json`, `.dev/build-timings/<attempt>.json`/`.jsonl`, and journal. Do not edit, start/stop builds, or invoke compilers. Poll every 15-30s. Report final request status, build attempt id, published generation, compiled/skipped/failed/cancelled counts, total/compile/link/object_scan seconds, failure phase, postmortem path, and ALL compile errors with exact file:line and error text grouped by cause. Be concise but complete.
```

## Attempt

### 2026-12-26T18:10:07.165Z — player-fanout

Source: build (build-request-128375837db2:requested)
Hypothesis: issue-25f5d7eea1d8: retry Player hybrid boundary after main-systems animation types include
Result: unknown
Files: src/entities/player.h, src/entities/player.cpp, src/entities/player-animation.cpp, src/entities/player-animation-config.h, src/entities/player-avatar-animations.h, src/entities/player-loader.cpp, src/entities/player-animation-types.h, src/entities/player-model-load.h, src/combat/weapon-collision-debug.h, src/combat/weapon-collision-config.cpp, src/combat/weapon-system.cpp, src/combat/weapon-swordsword.cpp, src/debug/debug-visuals-scene.cpp, src/physics/physics-mini.cpp, src/physics/movement/physics-gravity.cpp, src/physics/movement/actor-triangle-solver.cpp, src/physics/movement/physics-collision-glb-body.cpp, src/physics/movement/physics-collision-body.cpp, src/physics/movement/actor-collision-mesh.cpp, src/network/multiplayer-context.h, src/network/multiplayer-reconcile.cpp, src/network/multiplayer-tick.cpp, src/network/multiplayer-interpolation.cpp, src/network/multiplayer-shots.cpp, src/engine/engine-tick-net.cpp, src/engine/engine-tick-combat.cpp, src/engine/engine-tick-ui-game-hud.cpp, src/main-systems.cpp, src/terminal/terminal-debug-toggles.cpp, src/terminal/player-commands.cpp, src/terminal/vip-commands.cpp, src/game/gamemode-manager.cpp, src/avatar/avatar.cpp, src/avatar/avatar-atlas.cpp, src/entities/aim-commands.cpp, src/entities/player-render.cpp, src/render/render-player.cpp, src/ragdoll/ragdoll-mode.cpp, src/mapeditor/map-editor.cpp, src/sim/simulate-tick.cpp, src/devtools/scenario-recorder.cpp, src/auth/auth-system.cpp, src/gui/hud/chat-bubble.cpp, src/gui/hud/player-nameplates.cpp, src/gui/menus/menu-avatar-preview.cpp, src/duel/duel-queue.cpp, src/duel/duel-ui.cpp, src/network/community-match-client.cpp, src/game/main-menu-command-module.cpp, config/hot-reload/packet-ledger.json, docs/architecture/headers/header-hygiene.md
Build: build-request-128375837db2 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-26T18:10:18.117Z — opencode

<!-- user-context:ctx-0cbd7f031ab9 -->
Context: `ctx-0cbd7f031ab9`
Source reference: `ses_d4c7421e4ffeuy4j1y3MI7ugr5:msg_2b38bde25002r1inbs3d29r2B0`

```text
You are a subagent spawned by another session.
Read-only monitor in C:\mimita-v9. Watch build request `build-request-128375837db2` (agent player-fanout, issue-25f5d7eea1d8) until terminal. Check `python devscripts/agent-coord.py --agent player-fanout build list` to get its build_attempt_id and status; watch `python devscripts/dev-loop.py --status`, `build/game/progress.json`, `.dev/build-timings/<attempt>.json`/`.jsonl`, and journal. Do not edit, start/stop builds, or invoke compilers. Poll every 15-30s. Report final request status, build attempt id, published generation, compiled/skipped/failed/cancelled counts, total/compile/link/object_scan seconds, failure phase, postmortem path, and ALL compile errors with exact file:line and error text grouped by cause. Be concise but complete.
```

## Agent suggestion

### 2026-12-26T18:21:02.273Z — player-fanout

### 2026-12-26T18:22Z — player-fanout — Player hybrid boundary phase 2 implementation + one-TU latency investigation

Implemented and published generation 1610 (`game-dll-20261226T181013677916Z-bc19cf`, revision `cced25bf5bbfc0ed8c30041571c39e1d379f08557bdf159048ac95e2858a66a0`). Updated `docs/architecture/headers/header-hygiene.md` R-HEADER-USAGE-01 before editing; changelog `docs/changelog/2026-12-26/20261226-player-hybrid-boundary-and-build-latency.md`.

Phase 1-3 findings (by-value Player members that pulled large headers):
- `PendingPlayerModel` (tinygltf + nlohmann/json + Mesh/TransformNode/Collider/BodyPart/PhysicalBody): `shared_ptr` field; only `player-loader.cpp` constructs/reads fields, `avatar-atlas.cpp` only tests bool. Moved definition to `entities/player-model-load.h`; `player.h` now forward-declares it and includes neither tinygltf nor nlohmann/json (verified all other TUs already get json transitively).
- Animation configuration (`AvatarStateMap`, `AvatarAnimationSet`, `AxisLock`, `WeaponPoseConfig`, `LayeredAnimConfig`, `PoseOverlayConfig`, `DashPoseConfig`, `FreezePoseConfig`, `PlayerProceduralConfig`): Player only stores `const AvatarAnimationSet*` and `extern PlayerProceduralConfig`; moved definitions to `entities/player-animation-types.h`. `player-animation-config.h` and `player-avatar-animations.h` now include the owner headers instead of `player.h`; consumers use the new header/headers directly.
- `mCosmetics` (`vector<CosmeticSlot>`): only get/set methods used across ~10 sites; stored as `shared_ptr<const vector<CosmeticSlot>>`, `setCosmetics` replaces an immutable allocation, added `clearCosmetics`, removed `avatar-cosmetic-types.h` from `player.h` (call sites that passed `{}` now call `clearCosmetics`).
- `ActorChatState chatState`: 8 call sites in 5 files (`addChatMessage`/`updateChatBubbles`/`renderChatBubbles`); wrapped in `PlayerChatState` (lazy deep-copy `unique_ptr`, `.get()` accessor), removed `chat-state.h` from `player.h`; replay chat maps still own `ActorChatState` and include `chat-state.h` where complete type is needed (`main-menu-command-module.cpp` etc.).
- `WeaponCollisionRuntimeDebug weaponCollisionDebug`: 49 refs in 8 files; moved struct definitions to `combat/weapon-collision-debug.h`; stored as `PlayerWeaponCollisionDebug` deep-copy handle with `operator->`/`*`/`reset`, removed `weapon-bounce-mode.h` from `player.h`.
- `ActorFinalPoseState finalPose`: 4 Player access sites (`player.cpp` reset, `simulate-tick.cpp`, `engine-tick-combat.cpp`, `scenario-recorder.cpp`) plus Npc's own field; wrapped as `PlayerFinalPoseState` deep-copy handle; `player.h` no longer includes `actor-final-pose-state.h`.
- `ActorBodyState body`: Player-specific accesses in `render-player.cpp`, `player-render.cpp`, `multiplayer-reconcile.cpp`, `multiplayer-tick.cpp`, `ragdoll-mode.cpp`, `map-editor.cpp` (ServerPlayer/ServerNpc keep their own by-value ActorBodyState); wrapped as `PlayerBodyState` deep-copy handle whose constructor eagerly allocates ActorBodyState so config-dependent `reset()` timing matches the prior construction path; `player.h` only forward-declares `ActorBodyPart`/`ActorBodyState`.
- `AvatarRig rig`: ~125 Player refs in player.cpp/player-animation.cpp/physics/multiplayer/main; bound from registry/avatar definition; stored as `shared_ptr<const AvatarRig>` (immutable, same lifetime model as `animationSet`) behind `avatarRig()/setAvatarRig()/clearAvatarRig()`; removed `avatar-rig.h` from `player.h`; physics/network/main use accessors.
- `MimitaVip::VipAppearance`/`VipStyleDetail`: ~24 Player sites (auth, HUD/nameplates/chat/menu preview, terminal VIP/chat, multiplayer interpolation, remotePlayers users); wrapped in opaque `PlayerVipStateHandle` with `vipAppearance()`/`vipStyleDetail()` accessors and deep-copy semantics; removed `vip-appearance.h` from `player.h`; remotePlayers/servers keep their own fields.
- Remaining by-value heavy clusters not changed in this safe phase: model geometry (`PhysicalBody`, Mesh arrays, nodes/bodyPartMeshes, perfectPoseSkeleton, weapon collider mesh/capsules: `map-mesh-types.h` 287, `collision-primitives.h` 298, `physics-body-types.h` 228), movement transient state (`MovementContactSet/History`, `MovementAirDebug`, `MovementSprintState`: `movement-types.h` 280), weapon runtime map (`weaponRuntimes`: `weapon-runtime-types.h` 231), plus remaining direct owners of VIP/rig/body/final-pose.
- Copy/lifetime/network: Player copy remains deep for body/chat/final-pose/VIP/weapon-debug; cosmetics and rig are immutable shared data; no packet/layout/serialization changes; all removed wrappers use out-of-line destructors/copy/move with incomplete types in `player.h`. Player remains copyable/movable; no raw Player sizeof/memcpy/serialization found.

Actual compiler depfile fan-out (generation 1603 baseline `baseline-graph.json` 815 depfiles/715 sources -> generation 1610 `post-graph.json` 861 depfiles/715 sources/718 headers/0 stale):
- avatar-cosmetic-types.h 245 -> 41 (-204)
- chat-state.h 233 -> 25 (-208)
- weapon-bounce-mode.h 233 -> 12 (-221)
- avatar-rig.h 266 -> 117 (-149)
- animation-clip-types.h 235 -> 36 (-199)
- vip-appearance.h 270 -> 157 (-113)
- actor-body.h 258 -> 92 (-166)
- actor-final-pose-state.h 233 -> 98 (-135)
- player.h 233 -> 228 (-5)
- map-mesh-types.h 292 -> 287 (-5); physics-body-types.h 233 -> 228 (-5); collision-primitives.h 300 -> 298 (-2); weapon-runtime-types.h 235 -> 231 (-4); movement-types.h 282 -> 280 (-2)
- new: player-animation-types.h 34, weapon-collision-debug.h 9, player-model-load.h 1; player-avatar-animations.h 28 and player-animation-config.h 4 unchanged (but no longer include player.h)
- allowlist ratcheted to measured gen-1610 maxima for reduced headers; 6 pre-existing growth violations remain unraised: pch 697>629, movement-types 280>277, structured-log 244>243, ui-system 133>115, terminal 132>114, game-state 127>113.

Builds (shared cache):
- Failed convergence attempts on direct complete-type errors: 050300 (13 compiled/562 skipped/1 failed/216 cancelled, compile 61.359s, total 101.089s; player.cpp aggregate value-init), 825cc7 (61/574/1/160, 166.119s, 184.156s; aim-commands incomplete Player), 8228ff (7/562/1/226, 62.405s, 92.789s; multiplayer-tick VIP accessor), b4b6d5 (91/562/1/136, 242.921s, 259.598s; main-menu-command incomplete ActorChatState), fce6ae (22/653/1/116, 70.823s, 86.272s; main-systems incomplete AvatarAnimationSet).
- Published 1610 bc19cf: compiled 122, skipped 674, failed 0, cancelled 0; total 308.475s, compile 284.184s, link 5.410s, object scan 2.174s, publish 0.441s; `build/game/generation-1610/game-g1610.dll`; postmortem embedded in `.dev/build-timings/game-dll-20261226T181013677916Z-bc19cf.json` and dev-loop journal.

Tests/runtime:
- 45 Python tests pass (`test_packet_registry_codegen`, `test_udp_transport_buffer`, `test_game_build_snapshot`, `test_header_rebuild_cost`, `test_dependency_graph_gate`).
- `packet_registry_codegen.py --check` ok packets=89; generated `src/host/generated/packet-registry-v1.h` unchanged (no packet ID/wire schema change).
- reference/control coverage checks exit 0 (31 items consumed).
- Isolated run `20261226_181713` pinned EXE artifact `2026-12-26T03-38-38.587791Z` (sha256 5bba56f3...) and game generation 1610 (game-g1610.dll sha256 6c1cf889bee40f09cbbae989a8e8b4c90687f2a6125727d78d2ddc68bcf7bd1c): both server and client `game.host.probe.started` show generation 1610/dll; client join accepted player 1; `network.client.snapshot.applied` 6752 received / 0 missed / 9 remote NPCs / entity_count 10; server sends failed_chunks 0; `agent.snapshot player-fanout-check` completed at tick 2567. Test run stopped; PIDs 28388/29904 exited; journals logs/2026-12-26/20261226_181713/{server-01,client-01}/events.jsonl. Proof evidence `evidence-3595a8e41dc1` recorded.

Phase 4 build latency (separate scope; no build-tooling edits):
- Analyzed one-TU build `game-dll-20261226T031616359001Z-785185` (23.528s coordinator total / 24.394s postmortem wall; compile 1.407s): request lifecycle ~2.554s seal-to-start; pre-worker gates 12.716s (packet_registry_codegen 1.264s + unconditional network_regression test_network_trace 3.302s + test_packet_registry_codegen 1.757s + manifest/snapshot/driver overhead); worker launch ~1.30-2.20s; worker 10.595s (toolchain_setup 1.459, object scan 2.235, compile phase 1.981/actual 1.407, LLD link 3.858 over 795 inputs/733MB, publish 0.467, coherence 0.115). Compilation ~5.8% of total; fixed gates/link/scan/startup dominate. Activation timestamp unavailable in 785185 artifacts. Second sample 3d2f59 (2 TUs) 25.021s total with 10.278s changed-source preflight and 1.562s link. Evidence and separately scoped recommendations (cache/path-filter unconditional network regressions ~5.1s potential, overlap pre-worker gates, reduce monolithic link/scan, record activation) appended to issue-136d4553ff92.

Remaining unavoidable dependencies / ranked next opportunities:
1. Move Player model/collision geometry state (`PhysicalBody`/Mesh/TransformNode/Collider/BodyPart/perfectPoseSkeleton/weapon collider mesh/capsules) into an existing model-data/PendingPlayerModel owner behind a handle; ~54 files/1500 refs — biggest remaining fan-out (map-mesh 287, collision-primitives 298, physics-body 228) but requires owner migration/spec.
2. Move `weaponRuntimes` map into a per-player weapon-state owner (29 files/200 refs; weapon-runtime-types 231).
3. Split movement state from movement-types.h and move transient contact/air-debug/sprint state to movement owner (movement-types 280; hot path needs measurement).
4. Residual VIP (157), avatar rig (117), actor body (92), actor final pose (98) now live in their true owners/multiplayer packet data/Npc; further cuts need packet-data split or opaque handles in those owners.
5. Player header surface 228 (152 direct active sources) is the true Player API floor; further reduction requires public-surface split or hot-field pimpl decisions, not include cleanup.

## User context

### 2026-12-26T18:45:58.818Z — opencode

<!-- user-context:ctx-f8d55c1547e3 -->
Context: `ctx-f8d55c1547e3`
Source reference: `ses_d50a81884ffeefN7NLhR3J711q:msg_2b3ac883d001BE6eeAr5dGtXMR`

```text
Work in C:\mimita-v9 on the current checked-out branch.

Your task is to prepare a complete handoff for another agent.

Read the full generation 1610 report, issue-25f5d7eea1d8, issue-136d4553ff92, the header-hygiene spec, build observability specs, AGENTS.md and docs/ROUTER.md.

GOAL

Get as close as technically possible to instant C++ edit-to-running-game feedback.

There are two remaining problems.

1. Header changes still cause broad recompilation.
2. Even a single-TU build takes approximately 24 seconds.

We want the next agent to investigate both deeply, reuse existing infrastructure and produce an implementation-ready issue with exact proposed changes.

YOUR JOB

Create a durable handoff document under docs/handoffs/ and prepare a prompt for the next agent.

The handoff must explain the following.

A. Current evidence

Record the published generation, build IDs, measured header fanout, tests, runtime proof and remaining uncertainties.

Include the generation 1610 improvements.

Include the one-TU build evidence:
- Total approximately 24 seconds.
- Compilation 1.407s.
- Pre-worker gates 12.716s.
- Link 3.858s.
- Object scan 2.235s.
- Toolchain setup 1.459s.
- Other measured phases and unmeasured activation time.

Check the actual timing artifacts before treating these numbers as a complete breakdown.

B. Build overhead investigation

Instruct the next agent to trace the complete path from saving a file to the new code running.

Investigate:
- Change detection and batching.
- Approval and queue latency.
- Snapshot creation.
- Pre-build checks.
- Packet code generation checks.
- Unconditional network regression tests.
- Object and dependency scanning.
- Worker startup.
- Toolchain discovery and setup.
- Compilation.
- Monolithic DLL linking.
- Publishing.
- Hot-reload activation.
- Runtime readiness.

For every expensive stage identify:
- Exact owner file and function.
- Why it runs.
- Whether it runs for every change.
- Which inputs actually invalidate its result.
- Whether an existing cache or incremental mechanism can be reused.
- Whether it can safely be skipped, cached, moved or overlapped.
- Expected time saved and confidence.
- What correctness checks must remain.

Investigate safe content-based caching and change-based test selection.
Preserve full validation for changes that actually require it.
Account for transitive inputs, tooling versions, flags and generated files.

Investigate linking separately.
Determine why a one-TU change links approximately 795 inputs / 733 MB.
Research existing supported linker options, incremental linking feasibility,
object layout and module boundaries using the actual toolchain.
Record compatibility with hot reload and the existing DLL interface.

Avoid promising a one-second build without evidence.

C. Remaining header fanout

Investigate the residual Player, World, physics, weapon and movement ownership.

Start with:
- collision-primitives.h
- map-mesh-types.h
- physics-body-types.h
- weapon-runtime-types.h
- movement-types.h
- player.h
- packet-common.h and packet-header.h
- debug-log.h and structured-log.h

Trace the actual compiler dependency graph and exact symbol ownership.

For Player geometry, investigate PhysicalBody, Mesh, TransformNode,
Collider, BodyPart, perfectPoseSkeleton and weapon-collider state.

Identify:
- Which fields are embedded by value.
- Which files read and write them.
- Existing owners that can be reused.
- Exact proposed moves and access paths.
- Copy/move, lifetime, memory, hot-path and serialization implications.
- Network, ABI and hot-reload constraints.
- Expected remaining TU sets after each change.
- Dependencies that cannot safely be eliminated.

Aim for zero unnecessary dependencies and 0–1 affected TUs for private
implementation headers where feasible.

Do not assume moving declarations alone reduces fanout.
Trace remaining transitive paths.

D. Issue quality and reuse

Read the repository's issue intake, coordination, proof, measurement and
spec-first instructions.

Reuse existing issues where appropriate, especially:
- issue-25f5d7eea1d8
- issue-136d4553ff92
- Other existing issues that already own these problems.

Avoid duplicate issues.

The next agent should expand the appropriate issue with:
- Reproducible baseline and artifact paths.
- Exact source and symbol ownership.
- Measured bottlenecks.
- Alternative solutions and rejected options.
- Ranked implementation tranches.
- Exact files and functions to change.
- Dependencies between tranches.
- Predicted savings and confidence.
- Risks and rollback considerations.
- Falsifiable acceptance criteria.
- Build and runtime proof requirements.
- Remaining unknowns and specific research actions.

Separate observed facts, hypotheses and architectural decisions.

E. Implementation boundaries

This handoff is research preparation.
Do not modify C++ or build tooling or start a build merely to write it.

The next agent must investigate and produce the detailed issue first.

If a proposed change crosses subsystem ownership, follow the spec-first
process and record decisions in the relevant spec.

Use the shared root dev-loop for any later builds.
Respect build notes, approvals and coordination.
Preserve other agents' edits and running processes.

F. Success criteria for eventual implementation

Measure:
- Save → detection.
- Detection → build start.
- Preflight.
- Worker startup.
- Dependency scan.
- Actual compiled TUs.
- Compile wall time.
- Link.
- Publish.
- Activation.
- Save → verified running code.

Compare matched workloads:
1. Small .cpp edit.
2. Private header edit.
3. Widely shared header edit.
4. No-op build.

Record build IDs, generation IDs, flags, cache state, source sets,
resource pressure and journal paths.

The objective is to reduce unnecessary work while preserving correctness.

DELIVERABLES

1. A complete handoff document with links to existing evidence and issues.
2. A ready-to-copy prompt for the next agent.
3. Clear instructions for the next agent to investigate deeply and expand
   the implementation issue using actual repository evidence.
4. A list of decisions requiring human input, only if genuinely necessary.
5. The required session changelog and coordination updates.

Do not claim the proposed performance improvements have been achieved.
```

## Agent suggestion

### 2026-12-26T18:58:06.335Z — instant-feedback-handoff

### 2026-12-26 — instant-feedback-handoff — Handoff for residual header fanout and build overhead

Durable handoff: `docs/handoffs/2026-12-26-instant-cpp-feedback-handoff.md` (ready-to-copy prompt included; read-only research, no source/build-tooling edits or build started).

Generation-1610 residual starting map recorded from pinned post-graph (861 depfiles/715 src sources): `collision-primitives.h` 298, `map-mesh-types.h` 287, `movement-types.h` 280, `weapon-runtime-types.h` 231, `player.h` 228, `physics-body-types.h` 228, `debug-log.h` 248, `structured-log.h` 244, `world.h` 140, `packet-common.h` 141, `packet-header.h` 139. Key overlap facts: `physics-body-types.h` 228/228 dependents are inside Player's dependent set; `weapon-runtime-types.h` 228/231 overlap Player (only 1 outside Player∪World); `player.h` still includes collision-primitives, map-mesh-types, physics-body-types, weapon-runtime-types, movement-types. Geometry-field lexical scan finds ~65 cpp files touching Player geometry fields; those readers remain unavoidable while the remaining Player consumers can drop the geometry headers. World (140), physics primitives, weapon runtime, movement, packet and logging paths and transitive includers are listed for deeper trace.

Measurement caveat: post-graph counts disagree with build-1610 artifact/worker `header_fanout_top` (e.g. player.h 228 vs 219; collision-primitives 298 vs 286) and live shared cache now has drifted (1546 depfiles/23 stale). Next agent must reconcile using a pinned manifest/object map before using counts. Next step is to expand this issue with exact ownership/move design, expected remaining TU sets, constraints and ranked tranches, per the handoff; no header reduction is claimed beyond generation 1610.

## Research finding (current_code)

### 2026-12-26T19:47:04.373Z — plan-instant-feedback

Finding: `finding-32e9a77d351e` (observed)

OBSERVED (2026-12-26, read-only) canonical graph reconciliation for generation 1610 and the current shared cache.

Method (reproducible):
1. For pinned attempt .dev/build-timings/game-dll-20261226T181013677916Z-bc19cf.jsonl, read every translation_unit.completed row; row.object_path gives the exact .o and row.path.with_suffix('.d') the exact depfile used for that TU. There are 796 rows: 795 game-source depfiles plus generated module-identity-provider.cpp (which has no .d). This is the manifest/object mapping the worker actually used.
2. Parse each .d make rule, join continuations, drop phony ':' targets and pch.h.gch, normalize snapshot paths (/source/...) and absolute C:/mimita-v9 paths to repo-relative lowercase src headers, then reverse-map header -> set of TUs.
3. Count per header; compare with the attempt's pre-build worker header_fanout_top and with raw dependency_graph.py (which scans every .d under build/game/objects/<flags>, including orphaned object keys from earlier source hashes).
The same reconstruction on 580361 matches the worker counts to within the one missing TU; the 1610 canonical counts match the generation-report/post-graph numbers.

Canonical 1610 post-build counts (TUs affected):
collision-primitives.h 298; map-mesh-types.h 287; movement-types.h 280; debug-log.h 244; structured-log.h 240-241; weapon-runtime-types.h 231; player.h 227-228 (one normalized-path edge differs from the report's 228); world.h 140; physics-body-types.h 228; actor-body.h 92; avatar-rig.h 117; vip-appearance.h 157; animation-clip-types.h 36; avatar-cosmetic-types.h 41; chat-state.h 25; weapon-bounce-mode.h 12; actor-final-pose-state.h 98; packet-common.h 141; packet-header.h 139; collision-mesh-types.h 164; collision-aabb-tree.h 142.

Why the earlier discrepancy exists (now explained):
- The worker header_fanout_top is computed during the pre-compile object scan from the depfiles of objects that are about to be recompiled. In 1610, 120 TUs were stale at scan time and still held pre-Player-split depfiles. That both omitted new post-split dependencies and retained old dependencies: worker reported collision-primitives 286 vs canonical 298 (12 missing), map-mesh 278 vs 287, movement 268 vs 280, player 219 vs 228, while reporting vip-appearance 209 vs 157 (+52), avatar-rig 186 vs 117 (+69), actor-body 168 vs 92 (+76), actor-final-pose 164 vs 98 (+66), avatar-cosmetic 137 vs 41 (+96) because those stale depfiles still listed the removed Player hub includes. After the 120 stale TUs compiled, their depfiles match the canonical post-build counts. Do not treat the worker pre-scan top list as the final graph.
- dependency_graph.py walks all .d files under an object cache. game_build_worker.object_key (1415-1423) includes source sha256 in the object filename, so every edited source leaves old .o/.d files in the same cache. Current cache build/game/objects/3f416bac0ae7226a has 872 .d files for 796 unique source paths (some sources have 2-7 historical depfiles), while a pinned 1610 snapshot had 861 .d files for 715 src TUs; raw tool counts therefore change with shared-tree history and can show duplicate dependents/stale sources. The handoff's live drift (1546 depfiles/23 stale) is this effect plus concurrent edits, not the 1610 graph.
- Action for tooling: make dependency_graph.py accept an attempt JSONL/manifest object map (or filter each source to its current manifest object_key) and report the mapping used; have worker publish post-build header_fanout separately or label its current value as pre-scan/inferred. Planning/acceptance must use canonical post-build depfiles pinned to the attempt/revision. Also fix orphan-object cleanup separately (object hygiene) without deleting cache objects outside policy.

Implication for plan: counts in this issue's plan were simulated with a lexical include graph first validated to match canonical 1610 compiler closure exactly (0 differences across 715 src TUs for collision-primitives/map-mesh/physics-body/weapon-runtime/movement/player/world/debug-log/structured-log/packet-common/packet-header), then applying proposed include-edge removals and adding edges only for actual reader sets. Those predicted residuals are INFERRED until a compiler build confirms them; label them so.

Data: {
  "collected_utc": "2026-12-26T19:47:04.292Z",
  "commit": "4f04f81a4bf5f797a9b998c0992c434fdf8ae728",
  "dirty": false,
  "file_sha256": "76a4fa5b523cfcd444bbe2881a9a2b94ec9905c49fd15e871dd7a7e044257cae",
  "function": "scan_entries (pre-compile header_counts)",
  "line": 3167,
  "line_sha256": "06316c50acf48d624ca943d154c8048d572547012cefdc086295aeca8b7ba625",
  "line_text": "prepass_started = time.perf_counter()",
  "path": "devscripts/game_build_worker.py",
  "purpose": "Explain worker pre-scan vs canonical post-build fanout and orphan depfile contamination",
  "related_paths": [
    "devscripts/dependency_graph.py",
    "devscripts/game_build_worker.py:1415",
    ".dev/build-timings/game-dll-20261226T181013677916Z-bc19cf.jsonl"
  ]
}

## Research finding (current_code)

### 2026-12-26T19:47:04.781Z — plan-instant-feedback

Finding: `finding-59f818a44f40` (observed)

OBSERVED Player residual ownership (current src/entities/player.h; line numbers current 2026-12-26):
By-value heavy members and their owning headers:
- Collision/physics/map includes: player.h lines 12-14 and 25-27 pull weapon-runtime-types.h, physics-body-types.h, collision-primitives.h, map-mesh-types.h, movement-types.h into every Player consumer.
- Model/render geometry: renderMesh (556), modelLoaded (557), nodes/restLocalTransforms/bodyColliders/bodyParts/bodyPartMeshes (558-562), PlayerOrigin origin (563), MovementCapsule movementCapsule (564), PerfectPoseSkeleton perfectPoseSkeleton (566), PhysicalBody physicalBody (567); struct definitions at 176-235 (OBB, PlayerOrigin, MovementCapsule, PerfectPoseSkeleton, PhysicalBodyPart, PhysicalBody). Mesh/TransformNode/Collider/BodyPart/CollisionTriangle/Capsule types come from the five heavy headers.
- Weapon geometry: weaponLocalToArm/weaponCollisionWorld/weaponGripLocal/weaponMuzzleLocal/weaponRadiusLocal (731-735), weaponRuntimes map (746, unordered_map<string,WeaponRuntime>), weaponColliderMesh/weaponColliderMeshPath/previousWeaponModelTransform/weaponCollisionCapsule(s)/prevWeaponCollisionCapsule/weaponCollisionName/weaponModelTransform (751-762), recoil/ADS (763-767), existing weaponCollisionDebug handle (770). WeaponRuntime/DamageContext/AudioEventType/WeaponFireBlockReason/ShotClaim/RevolverShotResult are owned by combat/weapon-runtime-types.h.
- Movement residual: MovementContactSet movementContacts (497), MovementContactHistory movementContactHistory (498), MovementAirDebug airDebug (507), MovementSprintState sprint (565); types owned by physics/movement/movement-types.h (372-537).
- Cold handles already extracted (pattern to reuse): PlayerChatState, PlayerWeaponCollisionDebug, PlayerFinalPoseState, PlayerBodyState, PlayerVipStateHandle (56-158), cosmetics/rig shared immutable (742, 799), PendingPlayerModel shared_ptr (714).

Exact reader/writer evidence (lexical member scan is not symbol-resolved; use as candidate list, verify with build):
- Geometry aggregate: ~67 src TUs mention unambiguous geometry fields/types. Top writers/readers: src/entities/player-loader.cpp (46 physicalBody refs; loadModel/loadModelColliders/finalizeModelIfReady/buildBodyPartCollidersFromModel/buildPlayerPartLayerMeshes/syncPoseSkeletonFromRestLocal), src/render/render-player.cpp (31), src/mapeditor/map-editor.cpp (18), src/avatar/avatar-atlas.cpp (15), src/combat/weapon-fire-raycast.cpp (15), src/ragdoll/ragdoll-mode.cpp (13), src/entities/player-render-mesh.cpp (10), src/physics/movement/actor-final-pose.cpp (9), src/avatar/avatar.cpp (7), src/combat/melee-client.cpp (6), src/physics/movement/actor-collision-mesh.cpp (6), src/entities/player-render.cpp, src/entities/player.cpp, src/physics/movement/actor-triangle-solver.cpp, src/physics/movement/physics-collision-*.cpp, src/network/server-npcs.cpp, src/network/multiplayer-*.cpp, src/npc/npc*.cpp, src/combat/weapon-*.cpp, src/game/gamemode-manager.cpp, src/sim/simulate-tick.cpp, src/replay/replay-recorder.cpp, src/debug/debug-visuals-*.cpp. Counts by field include physicalBody 50 files/259 refs, perfectPoseSkeleton 14/149, bodyParts (includes non-Player replay uses; verify) 22/129, nodes (ambiguous with other owners) 33/411, restLocalTransforms 8/98, weaponModelTransform 12/31, weaponCollisionCapsule 10/24, weaponColliderMesh 5/19, movementCapsule 5/12, bodyPartMeshes 4/13, bodyColliders 3/10.
- weaponRuntimes: 26 files/197 refs lexical, but NOT all are Player::weaponRuntimes. NPC owns Player body (src/npc/npc.h:75 'Player body;'), so npc.cpp/npc-spawn.cpp/npc-combat.cpp/npc-traversal.cpp references are Player's map through npc.body. ServerPlayer has a separate unordered_map<string,ServerWeaponRuntime> in src/network/server.h:499/539; do not migrate or conflate it. Player-side files include src/actor/player-ai.cpp, src/combat/weapon-system.cpp, weapon-viewmodel.cpp, weapon-runtime.cpp, weapon-manager.cpp, weapon-system-equip.cpp, weapon-spyknife.cpp, weapon-quick-hit.cpp, src/network/multiplayer-projectiles.cpp, multiplayer-interpolation.cpp, weapon-runtime-reconciliation.cpp, server-attack.cpp, server-players.cpp, server-gamemode.cpp, server-packets.cpp, server-projectiles.cpp, src/engine/engine-tick-net.cpp, engine-tick-replay.cpp, src/luau/luau-script-host.cpp, src/combat/melee-client.cpp. Callers take WeaponRuntime* and retain pointers across local use (e.g. weapon-system.cpp:152, 1422), so any handle must keep reference/iterator validity for a map element until mutation.
- Movement fields: movementContacts 7 files/27 refs (devtools/scenario-recorder.cpp, physics/physics-mini.cpp, npc/npc.cpp, npc/npc-navigator.cpp, physics-collision-core/glb-body); movementContactHistory 1 file/2 refs (movement-conversion.cpp); airDebug 4 files/45 refs (movement-step.cpp 39); sprint 8 files/22 refs (engine-tick-ui-game-hud.cpp, npc.cpp, movement-conversion.cpp, simulate-tick.cpp, luau-script-host.cpp, multiplayer-reconcile.cpp, server-players.cpp, movement-step.cpp).

Existing owners to reuse (do not create a parallel model/geometry cache):
- src/entities/player-loader.cpp:440-508 CachedPlayerModel + playerModelCache() stores immutable pristine renderMesh/nodes/restLocalTransforms/bodyColliders/bodyParts/bodyPartMeshes/extraParts/extraPartMeshes/perfectPose; copyCachedModelIntoPlayer copies into Player and rebuilds physicalBody with fresh colliders so mutable per-player pose/springs are never shared. src/entities/player-model-load.h:17-41 PendingPlayerModel is the async load payload (tinygltf/images/bodypart overrides) and is included only by player-loader.cpp (fanout 1). Any geometry state split should either live inside this existing model-state ownership boundary or explicitly layer per-player mutable transforms over this immutable cache; do not add another loader cache.
- combat/weapon-runtime-types.h owns WeaponRuntime; combat/weapon-runtime.h/weapon-runtime.cpp own reset/init/update helpers; combat/weapon-collision-debug.h owns debug shapes. Movement owns movement-conversion.*, movement-step.*; physics owns Collider/TransformNode/ProceduralPose/SpringState in physics-body-types.h.

Copy/move/lifetime/ABI constraints to preserve:
- Player is stored by value in std::unordered_map<uint32_t, Player> remotePlayers/remoteNpcs (network/multiplayer-context.h) and as Npc::body (npc.h:75), and copied in replay/snapshot paths; existing opaque handles implement explicit deep copy. A PlayerGeometryState/PlayerWeaponRuntimeState/PlayerMovementState handle must deep-copy on Player copy, move cheaply, and never share mutable transforms/maps with another Player copy; immutable model data may be shared only if mutation paths are impossible or clearly separated.
- Hot fixed-60 Hz paths read physicalBody/perfectPoseSkeleton/movement contacts every tick (actor-triangle-solver, actor-final-pose, physics-collision-*, actor-collision-mesh, movement-step). Moving a large contiguous state behind one pointer adds one dereference per owner call, not per field if callers cache a reference; keep the state contiguous and measure tick/frame cost before accepting. Do not split hot fields into many tiny heap allocations.
- Background loader thread: requestModelLoad builds PendingPlayerModel off-thread; finalizeModelIfReady moves data on main thread (player-loader.cpp:2815-2945). Preserve worker-thread write isolation and GL upload on main thread; geometry state changes must happen at finalize, not while rendering.
- No raw sizeof(Player)/memcpy/serialization of Player was found in prior research; still verify with rg before layout changes. Packet IDs/wire layouts and hot-reload DLL ABI (GameModuleV1 entry) must not change. Player public methods (loadModel, getCapsule/getOBB, render*, animation, reset) keep behavior; getCapsule returns Capsule by value, which only needs a forward declaration in player.h if callers include the definition where they use the value.
- Model cache lifetime: clearPlayerModelCache() is called on avatar asset reload (avatar.cpp); per-player handles must not hold raw pointers into CachedPlayerModel across cache clears unless invalidated; current copy semantics avoid that. Shared-immutable optimization is a later step, not required for header fanout.

Conclusion: Player.h can drop all five heavy includes without moving hot scalar movement fields, but only by moving the geometry, weapon-runtime and movement-contact members out of the Player definition behind narrow owner headers/handles. Keeping by-value members and merely relocating declarations does not reduce fan-out.

Data: {
  "collected_utc": "2026-12-26T19:47:04.714Z",
  "commit": "4f04f81a4bf5f797a9b998c0992c434fdf8ae728",
  "dirty": false,
  "file_sha256": "82e0fb24089c66430cb3c8dbc307883be8e70e50fbb61c658295ea4c17c609b3",
  "function": "Player geometry/weapon/movement members",
  "line": 556,
  "line_sha256": "4b32027edd08b39b9d1d63f1406e4330f42adf73c63b47fb8f522503cd73b3f0",
  "line_text": "Mesh renderMesh;",
  "path": "src/entities/player.h",
  "purpose": "Player residual by-value ownership, readers/writers, existing owners, copy/hot-path constraints",
  "related_paths": [
    "src/entities/player-loader.cpp:440",
    "src/entities/player-model-load.h:17",
    "src/npc/npc.h:75",
    "src/network/server.h:499",
    "src/combat/weapon-runtime-types.h",
    "src/physics/movement/movement-types.h"
  ]
}

## Research finding (current_code)

### 2026-12-26T19:47:40.372Z — plan-instant-feedback

Finding: `finding-76b0a50eba6e` (observed)

OBSERVED World and remaining header ownership (current src/world/world.h, 22-210):
World includes collision-mesh-types.h, map_common.h, map-mesh-types.h, chunk-size.h and collision-aabb-tree.h (lines 24-34) and embeds all aspects by value:
- block/sphere/chunk data: chunkSize (154), blocks (156), spheres (157), chunks (158); Block/Sphere/Chunk/CollisionSubGrid/Plane/SpawnPoint definitions 67-147.
- render/authored data: Mesh mesh (160), Mesh skyMesh (161), mapAssetPath (162), renderRevision (185), authoredGeometryApplied (189), authoredObjects (190), authoredGLBBases (192), authoredBaseVertexCount/BatchCount (193-194); MapGLBObject/Mesh/Vertex/Face come from map-mesh-types.h; AuthoredGLBBase from map_common.h.
- collision data: CollisionMeshCache collisionMesh (164), collisionChunkSize (165), collisionChunks (166), collisionLargeTriangles (167), collisionSubGrids (168), collisionLargeChunks (174), AabbTree collisionTree (180), AabbTree streamedCollisionTree (181); types from collision-mesh-types/collision-aabb-tree/collision-primitives.
- spawn/interaction: spawnPoints (183), selectedSpawnIndex (184), planes (207); SpawnPoint is inline in world.h.
Reader scale (lexical, includes non-World lookalikes where named generically): world.h dependents 140 TUs; collisionMesh 53 files/483 refs (map-loader-collision 92, physics-collision 43, server-npcs 37, world-gltf-loader 27, actor-triangle-solver 24, physical-entity 23, recast-navigation 21, map-authored-geometry 15, physics-collision-glb-sweep-slide 13, etc); collisionChunks 14 files; collisionTree 8 files; streamedCollisionTree 4; spawnPoints 20 files/156 refs (map-editor 28, server-gamemode 21, disaster-primitives 13, host-server-spawn 12, map-authored-geometry 12, creative-authoring 11, duel 9, spawn-utils 9, server-players 9); render fields: world.mesh is referenced by map-authored-geometry (94 refs, many world.mesh), map-loader-collision (32), world-gltf-loader (20), map-editor (16), map-loader-gltf-nodes (9), render-world/render-world-mesh/render-world-shadow, debug/entity-visibility, procedural-world-client, engine-tick-state, replay-recording-commands, etc; renderRevision 11 files; blocks/chunks/spheres used heavily by map-editor/map-config/map-authored-geometry (generic word matches outside World were excluded from this count where possible).
Existing owners to reuse: CollisionMeshCache (physics/collision-mesh-types.h) already owns triangle/owner/AABB/smooth metadata; AabbTree (physics/movement/collision-aabb-tree.h) owns broadphase; StreamedWorldLayer (world/streamed-world-layer.h) owns streamed chunks; HeadlessWorld (network/server.h:207+) mirrors server collision data and must remain separate (server vs client/runtime); map loader/render/authored geometry functions take World& today. World::clear/rebuildChunks/getNearby/pickSpawnPoint/finalize are implemented in src/world/world.cpp; world-gltf-loader.cpp moves World values (world = std::move(candidate), world = std::move(outTemplate)), so any aspect handles need out-of-line ctor/dtor and move support (audit copy uses before choosing unique_ptr vs shared/value handle).

Remaining floors and concepts outside World:
- collision-primitives.h 298 TUs: core PODs Capsule/CollisionTriangle/AABB and result/debug types SweepHit/Contact/CollisionTriangleOBB/CollisionSmoothEdge/Vertex. After Player+World aspect split simulation predicts ~209 (inferred); actual remaining users are physics/weapon/map/collision owners. Splitting by concept (pure geometry vs result structs with string/debug metadata) is useful only for concepts actually included by different owners; do not split wire/layout or duplicate.
- map-mesh-types.h 287: after Player+World split simulation predicts ~161-170 (inferred; actual Mesh users in geometry/render/map/weapon); Mesh owns Vertex/Face/Batch/MapGLBObject by value, so merely moving MapGLBObject to another header while Mesh still embeds vector<MapGLBObject> won't remove Mesh's need; true split requires separating render mesh data from authored-object metadata or handle, larger design. Do not add MapGLBObject to a common header.
- movement-types.h 280: Player removal alone predicts ~208 because network/movement-validation.h (130), physics-collision.h (100), physics-collision-shared.h (30), community-match-client.h (28), match-roles.h (19), movement-step.h (18), npc-difficulty-config.h (17), movement-config.h (15), motion-policy.h (13), movement-conversion.h (9) include it. After Player handle, split MovementCommand/State/Config/Contact/Debug concepts into narrow headers and update those consumers; target <50 for each concept header, not one umbrella replacement.
- physics-body-types.h 228: all dependents overlap Player (handoff); after geometry handle true users ~67 (simulated) plus any NPC/physics owners that include it directly.
- weapon-runtime-types.h 231: mostly Player; after Player weapon handle simulation ~68 (actual weapon/network/NPC users); keep WeaponRuntime/DamageContext/ShotClaim definitions and wire layouts unchanged. ServerWeaponRuntime is separate in server.h.
- packet-common.h 141 / packet-header.h 139: tiny wire vocabulary included by packet schemas and multiplayer-context; wire layout/IDs/packing must not change. Narrowing packet schema includes is possible only with packet ownership/schema spec and codegen tests; treat as low-priority structural floor, not a header-only deletion.
- debug-log.h 248 (39-line thin facade; ~direct call sites) and structured-log.h 244 (includes nlohmann/json and public writeEvent(const nlohmann::json&), ~240 direct call sites): edits are rare and API changes touch hundreds of call sites; do not split for metric alone. A later facade/ABI review could move JSON/Entry implementation out of structured-log.h, but that is a logging spec/ABI/behavior task with proof; debug-log.h is already minimal.

Private-header target: existing private implementation headers prove the pattern (entities/player-model-load.h 1 TU; entities/player-animation-types.h 34 because it is a shared vocabulary; combat/weapon-collision-debug.h 9). Any new private helper/implementation header must be included only by its owner .cpp or narrow detail header (0-1 TUs) and must never be included from player.h/world.h/npc.h/multiplayer-context.h/physics-types.h/packet schemas/pch.h. Public owner headers will have their true reader sets (geometry ~67, world collision ~54, etc.), not 0-1; accept only unavoidable floors.

Data: {
  "collected_utc": "2026-12-26T19:47:40.309Z",
  "commit": "4f04f81a4bf5f797a9b998c0992c434fdf8ae728",
  "dirty": false,
  "file_sha256": "f057d25d508b5c005a1ed86761128372906eb55f664bf3231d99381c24a4ec36",
  "function": "struct World",
  "line": 153,
  "line_sha256": "0a86d0cc83ce555b0f4039d3ded948cd486504e00a61ad4b886081f1054224ca",
  "line_text": "struct World {",
  "path": "src/world/world.h",
  "purpose": "World aspect ownership, readers, existing owners, and remaining header floors",
  "related_paths": [
    "src/world/world-gltf-loader.cpp:138",
    "src/world/world.cpp:56",
    "src/physics/collision-mesh-types.h:41",
    "src/physics/movement/collision-aabb-tree.h:22",
    "src/network/server.h:207",
    "src/debug/structured-log.h:20"
  ]
}

## Research finding (alternative)

### 2026-12-26T19:47:40.635Z — plan-instant-feedback

Finding: `finding-c0ecb2637460` (disproved)

Alternatives considered for residual header fan-out (with rejection reasons):
1. Move type declarations to another header while keeping Player/World members by value: rejected. The new header simply inherits the same 228-298 dependents and the old header keeps paying storage; only changing where the by-value owner stores the state (opaque handle/accessor or split interface) removes transitive fan-out.
2. Forward-declare a type in a header when a member is by value or a function returns/uses it by value in callers: rejected; compilation fails for complete-type/vector/unique_ptr needs. Only reference/pointer parameters can use forward declarations, and consumers that construct/read the value must include the definition. Validate with compiler depfiles, not lexical guesses.
3. Duplicate declarations, parallel owner structs, or a new generic "types" umbrella header: rejected (one concept/one owner; drift; umbrella just relocates fan-out).
4. Add project headers to src/pch.h to speed recompiles: rejected by AGENTS/header-hygiene rules (PCH is third-party/system only; any PCH edit still invalidates all TUs and hides dependencies).
5. Split packet-common.h/packet-header.h fields/enums or change packing/underlying types to lower counts: rejected; wire compatibility is a hard contract and PACKET IDs/layouts may not change for a compile metric. Only consumer include narrowing/schema ownership with protocol proof is eligible later.
6. Split structured-log/debug-log APIs in this tranche: rejected as first choice because 240+ direct call sites pass nlohmann::json/format macros, logger is resident ABI/logging behavior, and header edits are infrequent relative to Player/World geometry. Needs logging spec/ABI review with runtime event proof; measure edit frequency x fanout before funding it.
7. Global pimpl for Player or World with all members moved behind many pointers: rejected as unnecessary first step and hot-path risk; use a few contiguous aspect owners and keep hot 60 Hz state contiguous. Do not scatter hot fields into per-field heap allocations or shared mutables.
8. One giant mechanical rewrite mixing behavior changes with header moves: rejected. Header moves are behavior-neutral and must be separate approved builds from gameplay/network changes; each tranche must have a falsifiable before/after depfile and pinned runtime check.
9. Removing Player/World heavy includes without adding direct includes to actual readers: rejected; gen-1610 convergence already showed the resulting incomplete-type failures (player-loader/aim/multiplayer/etc). Implement by include-what-you-use migration per reader set, compile in small owner groups, and use root dev-loop convergence rather than assuming one pass.
10. Using raw dependency_graph.py on the shared object cache for acceptance: rejected; orphaned object keys inflate/duplicate counts (see graph finding). Acceptance must use the attempt object map/manifest mapping and pinned post-build depfiles.

Decisions genuinely needing owner/human input before implementation (none blocks this research):
- Movement: whether MovementContactSet/History/AirDebug/Sprint move behind a Player movement-state handle (rule 7 says hot simulation fields stay by value; this is hot 60 Hz state). Needs measured tick/frame impact, spec Decision log in header-hygiene/movement, and fallback plan (keep contact/history by value if profiling shows regression).
- Player geometry/weapon handle copy/shared-immutable semantics: whether geometry state deep-copies all model vectors as today or shares immutable CachedPlayerModel data plus mutable per-player transforms. Deep-copy preserves current behavior; shared immutable changes lifetime/cache-clear rules and touches Player copy paths; requires Player/NPC/network owner agreement and pinned multiplayer runtime proof.
- World API split: changing direct world.mesh/world.collisionMesh/world.spawnPoints access to aspect accessors is a broad owner-interface change across map/editor/render/physics/server; require spec update (header-hygiene/world ownership), audit of World move/copy uses, and owner review. Not an ABI wire change but crosses many owners.
- Any logging header/ABI or packet schema refactor: separate spec/protocol review; not authorized here.
- Fast build profile/module boundaries belong to issue-136d4553ff92, not this issue; do not mix with header changes.

Data: {
  "human_decision_needed": [
    "movement hot handle",
    "Player shared immutable model semantics",
    "World aspect API refactor",
    "logging/packet structural work"
  ],
  "rejected": [
    "relocated declarations with by-value member",
    "blind forward declarations",
    "duplicate/parallel owners",
    "project headers in pch",
    "packet layout/enum changes for fanout",
    "logging API split first",
    "global pimpl/many pointers",
    "mixed behavior refactor",
    "include removal without reader migration",
    "raw cache graph for acceptance"
  ],
  "topic": "header-fanout-alternatives"
}

## Research finding (implementation)

### 2026-12-26T19:48:59.155Z — plan-instant-feedback

Finding: `finding-717cf2dd09ed` (observed)

Ranked implementation plan with exact changes, dependencies and predicted residuals. All predictions are INFERRED from a lexical include graph first validated against the canonical 1610 compiler depfiles (0 differences across 715 src TUs on the audited headers), simulating removal of the include edges and addition of edges only for the reader sets below. Reader sets are lexical candidates (not symbol-resolved); regenerate/verify with compiler depfiles after each build. Do not claim a reduction until the post-build canonical graph confirms it.

Baseline (canonical 1610): collision-primitives 298, map-mesh-types 287, physics-body-types 228, weapon-runtime-types 231, movement-types 280, collision-mesh-types 164, collision-aabb-tree 142, player.h 228, world.h 140.
Simulated residual TU counts:
- Player geometry/weapon/movement split alone: collision-primitives ~234, map-mesh-types ~205, physics-body-types ~67, weapon-runtime-types ~68, movement-types ~208; world/collision-mesh/aabb unchanged.
- World aspect split alone: collision-mesh-types ~97, collision-aabb-tree ~6, collision-primitives ~287, map-mesh-types ~276; physics/weapon/movement unchanged.
- Both combined: collision-primitives ~209, map-mesh-types ~161, physics-body-types ~67, weapon-runtime-types ~68, movement-types ~208, collision-mesh-types ~97, collision-aabb-tree ~6. Example reason collision-primitives remains high: physics-collision.h/shared, weapons, map and actual geometry users still need collision primitives; reduce further only with concept splits (T5). map-mesh remains high because Mesh is genuinely embedded in geometry/render/map/weapon owners; movement remains ~208 because network validation/physics headers include movement-types independently of Player.

T1 - Player geometry aspect (largest single win; behavior-neutral; do first).
Owners/files: src/entities/player.h (fields 556-567, type defs 176-235, methods 644-725, 787-816), src/entities/player.cpp (Player ctor/reset/copy/handle definitions 286-382, sync/update 387-526, getCapsule/getOBB 787-806), src/entities/player-loader.cpp (CachedPlayerModel 447-508, loadModel 2400, loadModelColliders 2500, finalizeModelIfReady 2815-2945, build functions), src/entities/player-render.cpp, player-render-mesh.cpp, player-animation.cpp, player-animation.cpp helpers, and candidate readers listed below.
Exact design: add src/entities/player-geometry.h defining PlayerGeometryState (or reuse/extend the existing model-state ownership name) with the model/render/collision fields: renderMesh, nodes, restLocalTransforms, bodyColliders, bodyParts, bodyPartMeshes, origin, movementCapsule, perfectPoseSkeleton, physicalBody; move definitions of PlayerOrigin, MovementCapsule, PerfectPoseSkeleton, PhysicalBodyPart, PhysicalBody there (OBB can stay with Player or move if no dependency). player-geometry.h includes physics/physics-body-types.h, physics/collision-primitives.h, map/map-mesh-types.h (and glm); no other interface header includes it. In Player, replace the by-value block with an opaque deep-copy handle (following existing PlayerBodyState/PlayerFinalPoseState pattern or std::unique_ptr<PlayerGeometryState> with out-of-line ctor/dtor/copy/move in player.cpp) and a single accessor `PlayerGeometryState& geometry(); const PlayerGeometryState& geometry() const;`. Keep hot state contiguous: one allocation per Player, not per field. Player copy deep-copies geometry state (preserve current value semantics; copies happen in remote player maps/replay/NPC paths); move steals; reset/load/finalize write through geometry(). Keep Player methods loadModel/loadModelColliders/getCapsule/getOBB/render*/animation behavior; getCapsule return type needs only a forward-declared Capsule in player.h if callers include collision-primitives where they use the value. Reuse the existing CachedPlayerModel/playerModelCache (do not add another model cache); copyCachedModelIntoPlayer/finalizeModelIfReady should populate geometry() with the same fresh-collider semantics. Update every real geometry reader to include entities/player-geometry.h and replace member access with geometry().field (or pass a cached geometry reference inside loops); remove the five heavy includes from player.h only after all readers compile. Candidate lexical reader set (67, verify compiler; includes types/fields and getCapsule/getOBB; some may only need a narrower primitive include): avatar/avatar-atlas.cpp, avatar/avatar-commands.cpp, avatar/avatar.cpp, avatar/cosmetic-system.cpp, combat/death-system.cpp, combat/melee-client.cpp, combat/revolver-system.cpp, combat/weapon-attachment.cpp, combat/weapon-collision-config.cpp, combat/weapon-fire-raycast.cpp, combat/weapon-godball-movement.cpp, combat/weapon-godball.cpp, combat/weapon-hafs.cpp, combat/weapon-quick-hit.cpp, combat/weapon-rocket-launcher.cpp, combat/weapon-spyknife.cpp, combat/weapon-swordsword.cpp, combat/weapon-system-equip.cpp, combat/weapon-system.cpp, combat/weapon-viewmodel.cpp, debug/debug-visuals-lines.cpp, debug/debug-visuals-scene.cpp, devtools/scenario-recorder.cpp, devtools/scenario-server-recorder.cpp, engine/engine-tick-net.cpp, engine/engine-tick-render.cpp, entities/actor-part-transforms.cpp, entities/animation-procedural-solver.cpp, entities/player-animation.cpp, entities/player-loader.cpp, entities/player-render-mesh.cpp, entities/player-render.cpp, entities/player.cpp, game/gamemode-manager.cpp, game/server-policy-module.cpp, gui/hud/player-nameplates.cpp, main-systems.cpp, mapeditor/map-editor.cpp, network/multiplayer-interpolation.cpp, network/multiplayer-projectiles.cpp, network/multiplayer-tick.cpp, network/server-gamemode.cpp, network/server-npcs.cpp, network/server-physical-contact-actors.cpp, npc/npc-combat.cpp, npc/npc-navigation.cpp, npc/npc-navigator.cpp, npc/npc.cpp, physics/movement/actor-collision-mesh.cpp, actor-final-pose.cpp, actor-triangle-solver.cpp, physics-collision-body.cpp, physics-collision-core.cpp, physics-collision-dispatch.cpp, physics-collision-glb-body.cpp, physics-collision-glb-main.cpp, physics-collision-glb-safety.cpp, physics-collision-glb-sweep-slide.cpp, physics-collision-stress.cpp, physics/physical-entity.cpp, physics/physics-mini.cpp, ragdoll/ragdoll-mode.cpp, render/render-player.cpp, replay/replay-recorder.cpp, shadow/shadow-commands.cpp, sim/simulate-tick.cpp, terminal/weapon-commands.cpp (all under src/).
Predicted: physics-body-types 228 -> ~67; collision-primitives 298 -> ~234; map-mesh-types 287 -> ~205; player.h itself remains ~228 (its consumers still need Player; that is a separate API/aggregate problem). Risks: Player layout/copy changes across NPC/network/replay; hot-path pointer deref; background loader writes; missing direct includes exposed by convergence. Mitigate with focused copy/reset tests, 60 Hz tick/frame measurement, pinned multiplayer join/snapshot run, and small build convergence commits.

T2 - Player weapon runtime + weapon collision aspect (second win; independent of T1 files except player.h/accessor migrate).
Add src/combat/player-weapon-runtime.h defining the handle/state around unordered_map<string,WeaponRuntime> (includes combat/weapon-runtime-types.h); Player keeps a deep-copying handle/accessor `weaponRuntimes()` (or accessor returning map reference) and no weapon-runtime-types.h include. Update Player-side readers: actor/player-ai.cpp, combat/melee-client.cpp, weapon-manager.cpp, weapon-quick-hit.cpp, weapon-runtime.cpp, weapon-spyknife.cpp, weapon-system-equip.cpp, weapon-system.cpp, weapon-viewmodel.cpp, engine/engine-tick-net.cpp, engine-tick-replay.cpp, engine-tick-ui-game-hud.cpp, luau/luau-script-host.cpp, network/multiplayer-interpolation.cpp, multiplayer-projectiles.cpp, server-attack.cpp, server-gamemode.cpp, server-npcs.cpp, server-packets.cpp, server-projectiles.cpp, weapon-runtime-reconciliation.cpp, npc/npc-combat.cpp, npc-spawn.cpp, npc-traversal.cpp, npc.cpp (all under src/; these include npc.body which is Player). DO NOT touch ServerPlayer's separate map in network/server.h:499/539. Preserve unordered_map reference/iterator stability and deep copy; keep WeaponRuntime wire/storage unchanged. Optionally put the weapon geometry fields (player.h 731-762) in a separate combat/player-weapon-collision-state.h including only collision-primitives.h + glm, with an accessor and deep copy, migrating the combat/physics/render users; this further reduces collision-primitives dependencies without pulling geometry. Predicted weapon-runtime-types 231 -> ~68 (remaining weapon/network/NPC headers that need WeaponRuntime directly).

T3 - Player movement state + movement concept split (architecture/hot-path gated).
Add src/physics/movement/player-movement-state.h defining the per-player movement contact/diagnostic state (movementContacts, movementContactHistory, airDebug, sprint) and move movement-types.h include there; Player stores a deep-copy handle/accessor movementState() and drops movement-types.h from player.h. Update 14 candidate readers: debug/debug-visuals-scene.cpp, devtools/scenario-recorder.cpp, scenario-server-recorder.cpp, engine/engine-tick-ui-game-hud.cpp, luau/luau-script-host.cpp, network/multiplayer-reconcile.cpp, npc/npc-navigator.cpp, npc/npc.cpp, physics/movement/movement-conversion.cpp, physics-collision-core.cpp, physics-collision-glb-body.cpp, physics/physics-mini.cpp, sim/simulate-tick.cpp, terminal/movement-commands.cpp (all under src/). Keep movementContacts/history contiguous and cache one reference per fixed-tick operation; measure movement-step/physics tick cost; if the handle indirection regresses materially, keep contact/history by value and accept movement-types floor or ship only the cold airDebug/sprint handle. This is a spec Decision log item (header-hygiene rule 7 + movement spec), not a blind move. Predicted movement-types 280 -> ~208 after Player split; then split movement-types.h by concept: movement-command/state (MovementLifecycleIdentity, MovementDirectionTransition, MovementCommand, Ground/Jump/Dash/DownDash/Freeze/GroundReturn/AirDebug/Momentum/State/StepEvents/Result/VelocityView), movement-contact (enums, MovementContact, Set, History, reset/consume results), movement-config (config + mode enums/tunables; check existing runtime movement-config.* owner to avoid name/owner duplication), and keep movement-types.h as compatibility umbrella with updated direct readers (network/movement-validation.h, physics-collision.h/shared, community-match-client.h, match-roles.h, movement-step.h, npc-difficulty-config.h, movement-config.h, motion-policy.h, movement-conversion.h, etc.). Target concept headers below 50-100; predicted core header from 280 to ~50-100 only after those consumers narrow (verify).

T4 - World aspect split (behavior-neutral ownership; cross-owner API change).
Add src/world/world-render.h (WorldRenderState: render mesh/skyMesh/mapAssetPath/renderRevision/authoredObjects/authoredGLBBases/authoredBase counts/applied flag; includes map_common.h + map/map-mesh-types.h), src/world/world-collision.h (WorldCollisionState: collisionMesh, collisionChunkSize, collisionChunks, collisionLargeTriangles, collisionSubGrids, collisionLargeChunks, collisionTree, streamedCollisionTree; includes collision-mesh-types.h, collision-aabb-tree.h, collision-primitives.h, chunk-size.h), and src/world/world-spawns.h (SpawnPoint, spawnPoints, selectedSpawnIndex, planes if kept there). World keeps blocks/spheres/chunks/chunkSize and owns the three aspects through accessors render()/collision()/spawns() (deep-copy/move handles; add out-of-line ctor/dtor/move because world-gltf-loader uses World moves/assignments; audit copy uses). Update candidate readers to replace direct world.mesh/world.collisionMesh/etc with the aspect accessor and include only needed aspect headers: collision 54 candidate files (sample: map-loader-collision.cpp, physics-collision.cpp, server-npcs.cpp, actor-triangle-solver.cpp, physical-entity.cpp, recast-navigation.cpp, map-authored-geometry.cpp, physics-collision-glb-sweep-slide.cpp, npc-navigation.cpp, physics-collision-stress.cpp, authored-block-rebuild.cpp, actor-final-pose.cpp, physics-collision-mesh.cpp, map-editor.cpp, server-world.cpp, server-packets.cpp, server-projectiles.cpp, server-world-destruction.cpp, server-gamemode.cpp, server-infinite-collision.cpp, npc-nav-graph.cpp, world-gltf-loader.cpp, streamed-world-layer.cpp, vehicle-system.cpp, vehicle-networking.cpp, rocketsim-backend.cpp, etc; verify actual World vs HeadlessWorld/other variable types); render 24 candidate files (map-authored-geometry.cpp, map-loader-collision.cpp, world-gltf-loader.cpp, map-editor.cpp, render-world*.cpp, entity-visibility.cpp, procedural-world-client.cpp, engine-tick-state.cpp, creative-authoring.cpp, replay-recording-commands.cpp, etc; verify `mesh` is World, not local Mesh); spawns 13 candidate files (server-gamemode.cpp, map-editor.cpp, spawn-utils.cpp, duel.cpp, host/game/network spawn users, etc). Keep HeadlessWorld separate; reuse CollisionMeshCache/AabbTree/StreamedWorldLayer. Predicted: collision-mesh-types 164 -> ~97, collision-aabb-tree 142 -> ~6, map-mesh-types 287 -> ~276 alone and ~161 with T1; collision-primitives ~209 combined; world.h remains ~140 (public owner) until consumers stop taking World itself. Risk: broad mechanical edit across map/editor/render/server; use compile convergence and keep one build per aspect if needed. Roll back per aspect by restoring direct fields/includes.

T5 - Concept splits after T1/T4 measurements.
collision-primitives.h: split hot POD primitives (Capsule, AABB, CollisionTriangle, and collision-mesh-only OBB/smooth topology as appropriate) from cold/result types (SweepHit with string, Contact, debug metadata), with old header as compatibility umbrella only if needed; update actual consumers (weapon collision/physics/map/world) to narrow headers. map-mesh-types.h: only split MapGLBObject/Vertex/Face if actual readers permit without moving Mesh's embedded ownership; otherwise record Mesh by-value floor. movement-types concept split as T3. Do not split wire types or duplicate definitions.

T6 - Deferred floors (do not implement as fanout-only): packet-common/header (141/139; tiny wire vocabulary, protocol freeze); debug-log (248; thin direct call-site facade); structured-log (244; JSON API/logger ABI, high call-site/observability risk). Measure edit frequency x fanout; any future split requires its own logging/protocol spec and proof.

Ordering: T1 -> T2/T3 (T3 gated on hot-path measurement/spec) -> T4 (can run after T1/T2/T3 or in parallel on separate files with leases) -> T5 after residuals measured -> T6 deferred. Every numbered tranche is one behavior-neutral approved root-dev-loop build (or small convergence series), never mixed with gameplay/network edits. Before each build run canonical affected header counts, cold_change_guard, build-note --why with fanout, approved request, then post-build canonical graph, packet check, focused tests, pinned isolated runtime proof (or explicit reasoned exemption where behavior-neutral, but Player/World layout changes should get a join/snapshot run), and update allowlist only after measured reduction; do not raise existing maxima for unrelated growth.

Data: {
  "method": "lexical include closure validated against canonical 1610 compiler depfiles; labels inferred until build",
  "order": [
    "T1 Player geometry",
    "T2 Player weapon runtime",
    "T3 Player movement state+concept split",
    "T4 World aspect split",
    "T5 collision/map/movement concept splits",
    "T6 deferred packet/logging"
  ],
  "simulated_residuals": {
    "baseline": {
      "collision-aabb-tree": 142,
      "collision-mesh-types": 164,
      "collision-primitives": 298,
      "map-mesh-types": 287,
      "movement-types": 280,
      "physics-body-types": 228,
      "weapon-runtime-types": 231
    },
    "combined": {
      "collision-aabb-tree": 6,
      "collision-mesh-types": 97,
      "collision-primitives": 209,
      "map-mesh-types": 161,
      "movement-types": 208,
      "physics-body-types": 67,
      "weapon-runtime-types": 68
    },
    "player_split": {
      "collision-primitives": 234,
      "map-mesh-types": 205,
      "movement-types": 208,
      "physics-body-types": 67,
      "weapon-runtime-types": 68
    },
    "world_split": {
      "collision-aabb-tree": 6,
      "collision-mesh-types": 97,
      "collision-primitives": 287,
      "map-mesh-types": 276
    }
  }
}

## Research finding (test)

### 2026-12-26T19:49:25.685Z — plan-instant-feedback

Finding: `finding-a46c84322242` (hypothesized)

Validation, proof and next checks (per tranche; do not claim achieved before matched build/runtime evidence):
1. Before implementing a tranche: run a canonical graph tool on the last published attempt object map (fix dependency_graph.py to accept app.jsonl/manifest object mapping first, or use the ad-hoc JSONL object_path -> .d method) and record exact baseline/expected affected sets and edit frequencies. Record the actual affected count in build-note --why/--files for every changed header (header-hygiene.md budget: >100 needs human/root review; 51-100 needs short plan). Use cold_change_guard.py on changed headers; update header-hygiene Decision log and owning specs before implementation (Player geometry/weapon/movement crohandle copy semantics, World aspect API, movement hot handle).
2. After each approved root-dev-loop build: inspect build/game/current.json generation/status/revision/changed_headers/changed_sources/object_cache; read attempt JSON/JSONL and postmortem (compile/skipped/failed, slowest TUs, header_fanout; remember postmortem header_fanout_top is pre-compile scan data, so compute canonical post-build counts from attempt JSONL object_path depfiles); compare actual residual sets with the INFERRED predictions in the implementation finding and record differences; ensure no stale active depfiles (document any orphan/duplicate object-key count separately). Re-run dependency_graph.py with the attempt mapping and record exact commands/results. Do not use raw shared-cache counts as acceptance.
3. Focused correctness checks for every header-only tranche: python devscripts/packet_registry_codegen.py --check (must remain ok packets=89, generated src/host/generated/packet-registry-v1.h and config/hot-reload/packet-ledger.json byte-identical unless a separate protocol task approves otherwise); python -m unittest devscripts/quality/test_packet_registry_codegen.py devscripts/quality/test_udp_transport_buffer.py devscripts/quality/test_game_build_snapshot.py devscripts/quality/test_header_rebuild_cost.py devscripts/quality/test_dependency_graph_gate.py; check-reference-coverage.py and check-control-coverage.py; rg positive-controls for moved types/includes (e.g. PhysicalBodyPart, PlayerGeometryState, WorldCollisionState) and ensure no duplicate declarations/owners. For Player/World layout changes, add/keep a focused test or runtime command proving copy/reset/pickSpawnPoint/loadModel/multiplayer replica paths still behave (existing gameplay commands and snapshot checks; no new synthetic harness as first response).
4. Runtime proof: header moves are behavior-neutral in intent, but Player/World storage/lifetime and movement hot path can change runtime behavior. Run a pinned isolated root-dev-loop server+client run against the published generation (EXE artifact and DLL generation/SHA pinned in run record), verify game.host.probe.started with the target generation/DLL, accepted client join, applied snapshots with zero missed, completed agent.snapshot/owner command, and an owner event demonstrating the intended unchanged behavior; compare server tick/client FPS continuous samples before/after for movement/geometry tranches (60 Hz fixed tick must not regress materially). If a tranche is strictly include-only with no layout/behavior change, record an explicit proof exemption with reason and still run focused compile/packet/coverage checks. Build success alone is not runtime proof.
5. Falsifiable acceptance predicates (use actual post-build canonical counts, report p50 over at least repeated matched attempts where wall time is claimed):
- T1: player.h no longer includes collision-primitives.h/physics-body-types.h/map-mesh-types.h/weapon-runtime-types.h/movement-types.h; physics-body-types dependents <=~67 (true geometry owners), collision-primitives <=~234, map-mesh-types <=~205; no Player copy/move/lifetime test regression; pinned join/snapshot run passes; tick/FPS within agreed noise.
- T2: weapon-runtime-types dependents <=~68 (actual weapon/network/NPC users), ServerWeaponRuntime map untouched, weapon fire/equip/reload/network reconciliation behavior unchanged; packet registry/wire bytes unchanged.
- T3: if handle accepted, movement-types dependents <=~208 before concept split and concept headers each below their agreed target (<=50-100) after migration; fixed-tick movement/contact behavior and hot-path timing pass; if hot-path regression exceeds threshold, fallback keeps contact/history by value and records the measured floor (do not ship a regression).
- T4: collision-mesh-types <=~97, collision-aabb-tree <=~6, map-mesh-types <=~161 with T1; World move/assignment/load/clear/pickSpawnPoint and editor/streaming/render paths pass pinned runtime proof; HeadlessWorld untouched.
- T5: actual concept header counts recorded; no wire/layout changes; no duplicate type definitions; residual floors explained by real readers.
- Private headers: any new helper header has 0-1 affected TUs and is included only by its owner implementation; public owner headers have measured true reader sets, never hidden behind an aggregate/pch.
6. Remaining unknowns / next discriminating actions: (i) regenerate current canonical graph after concurrent edits and confirm exact reader sets/symbol-resolved uses (especially generic `mesh`, `nodes`, `bodyParts`, `sprint`; use compiler errors/build after migration); (ii) prove whether PlayerGeometryState pointer indirection changes 60 Hz tick or render frame time on a representative connected run; (iii) decide movement handle vs by-value via measurement/spec; (iv) audit World copy/move uses and background loader interactions; (v) measure actual build wall saving per header edit (not just TU count) using matched root builds (a 67-TU geometry change vs 228-TU change; compile wall depends on TU cost/cache); (vi) verify object cache hygiene/cleanup for orphaned object-key depfiles without deleting protected history; (vii) decide whether structured-log/packet floors are worth any future API work using edit-frequency data. No code or build policy was changed in this research pass.

Data: {
  "collected_utc": "2026-12-26T19:49:25.619Z",
  "commit": "4f04f81a4bf5f797a9b998c0992c434fdf8ae728",
  "dirty": false,
  "file_sha256": "fc0bbd1182ea20b19e4954b2e6949ffd0b458d8eb81f637b47be61526a9ec5d3",
  "line": 1,
  "line_sha256": "d2b873ebb29105eb44f72f505ac2bd13ab6ffcba4794fe6df2034785cff8a625",
  "line_text": "\"\"\"Focused checks for R-BUILD-HEADER-COST-01.\"\"\"",
  "missing_observability": [
    "exact symbol-resolved field uses",
    "matched build wall delta per header",
    "hot-path performance delta for movement handle"
  ],
  "path": "devscripts/quality/test_header_rebuild_cost.py",
  "planned": [
    "canonical attempt mapping tests",
    "moved-header reader/include checks",
    "Player copy/handle tests",
    "pinned join/snapshot and tick proof"
  ]
}

## Research finding (related_issue)

### 2026-12-26T19:49:25.962Z — plan-instant-feedback

Finding: `finding-771e879a8a65` (observed)

Related issues and ownership links:
- issue-196c3045b4cb is the broad earlier header fan-out/NPC tranche and owns any shared header policy; keep this issue focused on residual Player/World/physics/weapon/movement ownership and link back, do not duplicate.
- issue-136d4553ff92 owns build-stage latency; T3 change-report/source-only marker and build measurements intersect header work, but land build-tooling changes separately from header-only C++ builds.
- issue-7d3dcfd7433b owns dev-loop wait measurement; canonical post-build graph/timing evidence should be reported there when measuring header-edit build latency.
- issue-8358938e06c8 / issue-1bdac0adb9cf own preflight/admission; header builds must still obey build notes, fail-fast, and full validation.
- issue-a1ae485b0002 owns linker/idle after incremental compile; header fan-out reduces link input only via compile count, not monolithic link; coordinate any link measurement there.
- No duplicate header issue is created. This issue is the residual ownership design and per-header implementation plan after generations 1594/1610; its findings supersede the handoff's unresolved graph-count caveat.

Data: {
  "issues": [
    "issue-196c3045b4cb",
    "issue-136d4553ff92",
    "issue-7d3dcfd7433b",
    "issue-8358938e06c8",
    "issue-1bdac0adb9cf",
    "issue-a1ae485b0002"
  ]
}

## Research check

### 2026-12-26T19:49:35.916Z — plan-instant-feedback

Checked 4 source finding(s): valid=4, stale=0, missing=0, moved=0.

## Agent suggestion

### 2026-12-26T19:49:59.719Z — plan-instant-feedback

### 2026-12-26 — plan-instant-feedback — Residual header plan ready: canonical graph reconciled, Player/World ownership ranked

Expanded structured findings in this issue (current_code x3, alternative, implementation, test, related_issue) contain the implementation-ready packet. Key results, read-only:

1. Graph discrepancy resolved. dependency_graph.py scans all .d in the object cache, but worker object_key includes source sha256, so old object keys leave duplicate stale depfiles (current cache 872 .d for 796 source paths; 1610 snapshot 861 for 715). Canonical planning graph is the attempt JSONL translation_unit.completed.object_path -> that .d mapping (795 source TUs + missing generated identity). Canonical 1610 post-build counts match the generation report: collision-primitives 298, map-mesh 287, movement 280, debug-log 244, weapon-runtime 231, player 227-228, world 140, physics-body 228, actor-body 92, avatar-rig 117, vip 157, animation-clip 36, cosmetic 41, chat 25, bounce 12, final-pose 98, packet-common 141, packet-header 139. Worker header_fanout_top is pre-compile scan data (120 stale TUs still had pre-split depfiles), so it both omitted new deps and retained removed ones (e.g. collision 286 vs 298, vip 209 vs 157). Fix dependency_graph.py/worker reporting to use the attempt object map; do not plan from raw cache counts.
2. Ranked plan: T1 Player geometry handle (player-geometry.h, 67 real reader TUs; predicted physics-body 228->~67, collision-primitives 298->~234, map-mesh 287->~205; reuse CachedPlayerModel/playerModelCache, deep-copy handle, keep compressed hot state contiguous); T2 Player weapon runtime handle (weapon-runtime-types 231->~68; do not touch ServerPlayer's separate map); T3 Player movement state + movement concept split (movement 280->~208 first, then narrow concept headers; hot-state handle needs tick measurement/spec decision); T4 World aspect split render/collision/spawns (collision-mesh 164->~97, collision-aabb-tree 142->~6, map-mesh combined ~161; world.h itself stays ~140 as public owner); T5 collision/map/movement concept splits; T6 defer packet/logging floors (wire/API risk, rare edits). Combined simulated residuals: collision-primitives ~209, map-mesh ~161, physics-body ~67, weapon-runtime ~68, movement ~208, collision-mesh ~97, aabb-tree ~6 (inferred; verify compiler).
3. Guarantees: Player copy/move deep-copy semantics preserved; hot 60 Hz state stays contiguous and measured; background loader/PendingPlayerModel unchanged; packet IDs/wire layouts/ABI untouched; private helper headers 0-1 TUs; public owner headers keep true reader sets. Decisions needing owner/human input: movement hot handle vs by-value fallback, Player shared-immutable model semantics, World aspect API split, any logging/packet structural work.
4. Validation: canonical post-build depfiles, packet registry check (packets=89 and generated bytes unchanged), focused Python tests, coverage scripts, cold_change_guard, pinned isolated join/snapshot/owner-event runtime proof (or reasoned exemption for strictly include-only changes), and 60 Hz tick/FPS comparison for Player/World/movement tranches.

No source/C++ or build policy was changed and no build was started. Next action: implement T1 in its own behavior-neutral approved root-dev-loop build after spec Decision log entries and canonical baseline capture.

## Research complete

### 2026-12-26T19:50:08.330Z — plan-instant-feedback

Summary: Canonical 1610 depfile graph reconciled; worker pre-scan vs post-build counts explained; Player geometry/weapon/movement and World aspect ownership traced with exact files/readers, copy/lifetime constraints, ranked implementation tranches, predicted residual TU sets, validation and human-decision items. Read-only; no build started.

Structured findings: 7

## Attempt

### 2026-12-26T21:47:16.224Z — build-latency-impl

Source: build (build-request-16025241959f:requested)
Hypothesis: issue-25f5d7eea1d8 T1/T2 Player geometry/weapon runtime header ownership handle migration
Result: unknown
Files: src/actor/player-ai.cpp,src/avatar/avatar-atlas.cpp,src/avatar/avatar-commands.cpp,src/avatar/avatar.cpp,src/avatar/cosmetic-system.cpp,src/combat/client-collision-world-view.cpp,src/combat/death-system.cpp,src/combat/melee-client.cpp,src/combat/projectile-simulation.cpp,src/combat/revolver-system.cpp,src/combat/weapon-audio.h,src/combat/weapon-collision-config.cpp,src/combat/weapon-execution.h,src/combat/weapon-fire-hit.cpp,src/combat/weapon-fire-raycast.cpp,src/combat/weapon-fire.cpp,src/combat/weapon-godball-movement.cpp,src/combat/weapon-godball.cpp,src/combat/weapon-godball.h,src/combat/weapon-grenade-launcher.h,src/combat/weapon-hafs.cpp,src/combat/weapon-hafs.h,src/combat/weapon-hit.cpp,src/combat/weapon-manager.cpp,src/combat/weapon-manager.h,src/combat/weapon-model-cache.cpp,src/combat/weapon-quick-hit.cpp,src/combat/weapon-quick-hit.h,src/combat/weapon-rocket-launcher.cpp,src/combat/weapon-rocket-launcher.h,src/combat/weapon-runtime-types.h,src/combat/weapon-runtime.cpp,src/combat/weapon-spyknife.cpp,src/combat/weapon-spyknife.h,src/combat/weapon-swordsword.cpp,src/combat/weapon-swordsword.h,src/combat/weapon-system-equip.cpp,src/combat/weapon-system.cpp,src/combat/weapon-types.h,src/combat/weapon-viewmodel.cpp,src/debug/debug-visuals-lines.cpp,src/debug/debug-visuals-scene.cpp,src/debug/debug-visuals.h,src/devtools/scenario-recorder.cpp,src/devtools/scenario-server-recorder.cpp,src/editor/creative-authoring.cpp,src/effects/effect-part-blood.cpp,src/effects/zombie-tower-effects.cpp,src/engine/engine-tick-camera.cpp,src/engine/engine-tick-combat.cpp,src/engine/engine-tick-net.cpp,src/engine/engine-tick-render.cpp,src/engine/engine-tick-replay.cpp,src/engine/engine-tick-ui-game-hud.cpp,src/entities/actor-part-transforms.cpp,src/entities/animation-procedural-solver.cpp,src/entities/player-animation.cpp,src/entities/player-loader.cpp,src/entities/player-model-load.h,src/entities/player-render-mesh.cpp,src/entities/player-render.cpp,src/entities/player.cpp,src/entities/player.h,src/entities/rig-skin-binding.h,src/game/gamemode-manager.cpp,src/game/server-policy-module.cpp,src/game/vr-input-adapter.cpp,src/gamemode/arena-ball.cpp,src/gamemode/disaster-primitives.cpp,src/gui/hud/player-nameplates.cpp,src/gui/ui-system-render.cpp,src/host/abi/render-types.h,src/host/host-server-spawn.cpp,src/host/host-server-world-adapter.cpp,src/host/vr-openxr.cpp,src/impact/boolean-mesh.h,src/impact/destructible-geometry.cpp,src/impact/destructible-mesh-loader.cpp,src/impact/impact-system.cpp,src/luau/luau-script-host.cpp,src/main-systems.cpp,src/map/map-authored-geometry.cpp,src/map/map-boolean-geometry.cpp,src/map/map-mesh-types.h,src/map/map-static-union.cpp,src/mapeditor/map-editor.cpp,src/mapeditor/map-editor.h,src/network/movement-validation.cpp,src/network/multiplayer-context.h,src/network/multiplayer-interpolation.cpp,src/network/multiplayer-physical-entities.cpp,src/network/multiplayer-projectiles.cpp,src/network/multiplayer-tick.cpp,src/network/server-authored-rebuild.h,src/network/server-body-template.cpp,src/network/server-gamemode.cpp,src/network/server-infinite-collision.cpp,src/network/server-npcs.cpp,src/network/server-packet-handlers.cpp,src/network/server-packets.cpp,src/network/server-physical-contact-actors.cpp,src/network/server-physical-contact.cpp,src/network/server-players.cpp,src/network/server-projectiles.cpp,src/network/server-world-destruction.cpp,src/network/server-world.cpp,src/network/vehicle-networking.cpp,src/network/weapon-runtime-reconciliation.cpp,src/npc/npc-combat.cpp,src/npc/npc-spawn.cpp,src/npc/npc-traversal.cpp,src/npc/npc.cpp,src/physics/collision-primitives.h,src/physics/constraints/constraint-commands.cpp,src/physics/mesh-mass-properties.cpp,src/physics/movement/actor-collision-mesh.cpp,src/physics/movement/actor-final-pose.cpp,src/physics/movement/actor-pair-collision.cpp,src/physics/movement/actor-triangle-solver.cpp,src/physics/movement/actor-triangle-spike.cpp,src/physics/movement/movement-types.h,src/physics/movement/physics-collision-block.cpp,src/physics/movement/physics-collision-body.cpp,src/physics/movement/physics-collision-core.cpp,src/physics/movement/physics-collision-dispatch.cpp,src/physics/movement/physics-collision-glb-body.cpp,src/physics/movement/physics-collision-glb-contact.cpp,src/physics/movement/physics-collision-glb-main.cpp,src/physics/movement/physics-collision-glb-safety.cpp,src/physics/movement/physics-collision-glb-setup.cpp,src/physics/movement/physics-collision-glb-sweep-slide.cpp,src/physics/movement/physics-collision-glb-sweep.cpp,src/physics/movement/physics-collision-glb-sweep.h,src/physics/movement/physics-collision-stress.cpp,src/physics/movement/physics-collision.cpp,src/physics/physical-body.cpp,src/physics/physical-entity.cpp,src/physics/physics-body-types.h,src/physics/physics-mini.cpp,src/physics/physics-types.h,src/physics/ray-utils.cpp,src/pobjects/persistent-physics.h,src/procedural/procedural-world-client.cpp,src/procedural/procedural-world.cpp,src/ragdoll/ragdoll-mode.cpp,src/render/render-gl-mapping.h,src/render/render-player.cpp,src/render/render-world.cpp,src/render/shader-program.cpp,src/replay/replay-recorder.cpp,src/replay/replay-recording-commands.cpp,src/shadow/shadow-commands.cpp,src/sim/simulate-tick.cpp,src/terminal/object-commands.cpp,src/terminal/weapon-commands.cpp,src/vehicles/vehicle-system.cpp,src/world/streamed-world-layer.cpp,src/world/world-gltf-loader.cpp,src/entities/player-geometry.h,src/combat/player-weapon-collision-state.h,src/combat/player-weapon-runtime.h,docs/architecture/headers/header-hygiene.md,config/hot-reload/packet-ledger.json
Build: build-request-16025241959f generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-26T21:48:03.403Z — build-latency-impl

Message: `msg-f5abfea77765` (message)

Subject: Header migration touched your leased files

Heads-up/conflict: my Player geometry/weapon header migration mechanically updated src/entities/player-animation.cpp, src/entities/player-render.cpp, and src/luau/luau-script-host.cpp (geometry()/weaponRuntimeState() accessors and direct includes). Your leases on those paths are still active. I preserved current tree content and did not revert your edits; please confirm whether your current changes are coherent for approved build-request-16025241959f. If you are mid-edit, reply with which files are unsafe and I will wait/amend.

## Attempt

### 2026-12-26T21:56:14.741Z — luau-anim-authoring

Source: build (build-request-16025241959f:superseded)
Hypothesis: build build-request-16025241959f reached superseded
Result: blocked
Build: build-request-16025241959f generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Agent discussion and suggestions

### 2026-12-26T22:01:19.410Z — build-latency-impl

Message: `msg-80689d88b919` (message)

Subject: Starting approved build shortly

Thanks. I preserved your saved edits and am finishing a static include audit; I will start build-request-16025241959f shortly. Please hold further edits until it finishes.

## Agent discussion and suggestions

### 2026-12-26T22:18:18.841Z — build-latency-impl

Message: `msg-0acf31d3afb3` (message)

Subject: Approved request 6567 blocks next integration build

Your approved build-request-6567c0bb45b3 currently blocks the next shared integration compile. I fixed the remaining Player geometry compile error in map-editor.cpp (body->geometry().nodes); luau-anim-authoring fixed engine-tick-render.cpp after the failed attempt 5238f0. Are you starting your build now? If it is only an EXE/Vr build or you are not starting immediately, please release/supersede it so we can run a game-DLL integration build and return compile results.

## Agent discussion and suggestions

### 2026-12-26T22:18:22.424Z — build-latency-impl

Message: `msg-f1276e627ce3` (message)

Subject: Next compile fixes ready; coordinate after 6567 clears

I fixed the remaining Player geometry access I found in map-editor.cpp (10 body->nodes -> body->geometry().nodes). Your engine-tick-render.cpp fix is in the tree. build-request-6567c0bb45b3 (quest-vr) is currently the approved gate; I messaged them to start or release. Once it clears, let us ensure one fresh integration request compiles all latest source and we share the result.

## Attempt

### 2026-12-26T22:22:14.405Z — build-latency-impl

Source: build (build-request-fe3e3495c113:requested)
Hypothesis: issue-25f5d7eea1d8 T1/T2 Player geometry and weapon runtime header fanout: complete compile convergence after attempt 5238f0 (map-editor/engine-tick-render accessors, direct include audit, SpringState split, resident handle destructors)
Result: unknown
Files: src/actor/player-ai.cpp,src/avatar/avatar-atlas.cpp,src/avatar/avatar-commands.cpp,src/avatar/avatar.cpp,src/avatar/cosmetic-system.cpp,src/combat/client-collision-world-view.cpp,src/combat/death-system.cpp,src/combat/melee-client.cpp,src/combat/projectile-simulation.cpp,src/combat/revolver-system.cpp,src/combat/weapon-attachment.cpp,src/combat/weapon-audio.h,src/combat/weapon-collision-config.cpp,src/combat/weapon-fire-hit.cpp,src/combat/weapon-fire-raycast.cpp,src/combat/weapon-fire.cpp,src/combat/weapon-godball-movement.cpp,src/combat/weapon-godball.cpp,src/combat/weapon-hafs.cpp,src/combat/weapon-hit.cpp,src/combat/weapon-manager.cpp,src/combat/weapon-manager.h,src/combat/weapon-model-cache.cpp,src/combat/weapon-quick-hit.cpp,src/combat/weapon-rocket-launcher.cpp,src/combat/weapon-runtime.cpp,src/combat/weapon-spyknife.cpp,src/combat/weapon-swordsword.cpp,src/combat/weapon-system-equip.cpp,src/combat/weapon-system.cpp,src/combat/weapon-types.h,src/combat/weapon-viewmodel.cpp,src/debug/debug-visuals-lines.cpp,src/debug/debug-visuals-scene.cpp,src/devtools/scenario-recorder.cpp,src/devtools/scenario-server-recorder.cpp,src/editor/creative-authoring.cpp,src/effects/effect-part-blood.cpp,src/effects/zombie-tower-effects.cpp,src/engine/engine-tick-camera.cpp,src/engine/engine-tick-combat.cpp,src/engine/engine-tick-net.cpp,src/engine/engine-tick-render.cpp,src/engine/engine-tick-replay.cpp,src/engine/engine-tick-ui-game-hud.cpp,src/entities/actor-part-transforms.cpp,src/entities/animation-procedural-solver.cpp,src/entities/player-loader.cpp,src/entities/player-model-load.h,src/entities/player-render-mesh.cpp,src/entities/player.cpp,src/entities/player.h,src/game/gamemode-manager.cpp,src/game/server-policy-module.cpp,src/gamemode/arena-ball.cpp,src/gamemode/disaster-primitives.cpp,src/gui/hud/player-nameplates.cpp,src/host/host-server-spawn.cpp,src/host/host-server-world-adapter.cpp,src/impact/destructible-geometry.cpp,src/impact/impact-system.cpp,src/main-systems.cpp,src/map/map-authored-geometry.cpp,src/map/map-boolean-geometry.cpp,src/map/map-static-union.cpp,src/mapeditor/map-editor.cpp,src/network/movement-validation.cpp,src/network/multiplayer-context.h,src/network/multiplayer-interpolation.cpp,src/network/multiplayer-physical-entities.cpp,src/network/multiplayer-projectiles.cpp,src/network/multiplayer-tick.cpp,src/network/server-authored-rebuild.h,src/network/server-gamemode.cpp,src/network/server-infinite-collision.cpp,src/network/server-npcs.cpp,src/network/server-packet-handlers.cpp,src/network/server-packets.cpp,src/network/server-physical-contact-actors.cpp,src/network/server-players.cpp,src/network/server-projectiles.cpp,src/network/server-world-destruction.cpp,src/network/server-world.cpp,src/network/vehicle-networking.cpp,src/network/weapon-runtime-reconciliation.cpp,src/npc/npc-combat.cpp,src/npc/npc-spawn.cpp,src/npc/npc-traversal.cpp,src/npc/npc.cpp,src/physics/constraints/constraint-commands.cpp,src/physics/mesh-mass-properties.cpp,src/physics/movement/actor-collision-mesh.cpp,src/physics/movement/actor-final-pose.cpp,src/physics/movement/actor-pair-collision.cpp,src/physics/movement/actor-triangle-solver.cpp,src/physics/movement/actor-triangle-spike.cpp,src/physics/movement/physics-collision-block.cpp,src/physics/movement/physics-collision-body.cpp,src/physics/movement/physics-collision-core.cpp,src/physics/movement/physics-collision-dispatch.cpp,src/physics/movement/physics-collision-glb-body.cpp,src/physics/movement/physics-collision-glb-contact.cpp,src/physics/movement/physics-collision-glb-main.cpp,src/physics/movement/physics-collision-glb-safety.cpp,src/physics/movement/physics-collision-glb-setup.cpp,src/physics/movement/physics-collision-glb-sweep-slide.cpp,src/physics/movement/physics-collision-glb-sweep.cpp,src/physics/movement/physics-collision-stress.cpp,src/physics/movement/physics-collision.cpp,src/physics/physical-body.cpp,src/physics/physical-entity.cpp,src/physics/physics-body-types.h,src/physics/physics-mini.cpp,src/physics/physics-types.h,src/physics/ray-utils.cpp,src/procedural/procedural-world-client.cpp,src/procedural/procedural-world.cpp,src/ragdoll/ragdoll-mode.cpp,src/render/render-player.cpp,src/render/render-world.cpp,src/replay/replay-recorder.cpp,src/replay/replay-recording-commands.cpp,src/shadow/shadow-commands.cpp,src/sim/simulate-tick.cpp,src/terminal/object-commands.cpp,src/terminal/weapon-commands.cpp,src/vehicles/vehicle-system.cpp,src/world/streamed-world-layer.cpp,src/world/world-gltf-loader.cpp,src/entities/player-geometry.h,src/combat/player-weapon-collision-state.h,src/combat/player-weapon-runtime.h,src/physics/spring-state.h,src/host/player-state-destructors.cpp,docs/architecture/headers/header-hygiene.md,config/hot-reload/packet-ledger.json
Build: build-request-fe3e3495c113 generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-26T22:22:52.580Z — build-latency-impl

Message: `msg-67afc8a545b0` (message)

Subject: Queued integration build blocked by running game CPU 99%

The next shared game-DLL integration build (build-request-75940fb3cf65) is queued and waiting for resource pressure to clear because run 20261226_221823_01 is still running at ~99% CPU. If you no longer need your runtime for VR/HMD testing (blocked on USB2), please stop your owned run through the root dev-loop so the build can start. If the game must stay running for the user, let me know and we will coordinate an explicit resource decision.

## Agent discussion and suggestions

### 2026-12-26T22:49:36.090Z — build-latency-impl

Message: `msg-232ae9443390` (message)

Subject: Approved 1251 blocks next game-DLL build

Your build-request-1e63a090c98b is approved but I see your EXE artifact 2026-12-26T22:46:23.598368Z already published. The next integration game-DLL build is waiting on this gate; if 1251 is satisfied please release/supersede it now, otherwise tell me if you are about to start it. I will proceed with a fresh integration request shortly so shared compile results unblock both our issues.

## Attempt

### 2026-12-26T23:01:26.297Z — build-latency-impl

Source: build (build-request-3a92781f0978:requested)
Hypothesis: issue-25f5d7eea1d8 T1/T2 Player geometry and weapon runtime header fanout compile after packet ledger refresh (includes current map-editor, engine-tick-render, Luau host fixes and SpringState split)
Result: unknown
Files: src/actor/player-ai.cpp,src/avatar/avatar-atlas.cpp,src/avatar/avatar-commands.cpp,src/avatar/avatar.cpp,src/avatar/cosmetic-system.cpp,src/combat/client-collision-world-view.cpp,src/combat/death-system.cpp,src/combat/melee-client.cpp,src/combat/projectile-simulation.cpp,src/combat/revolver-system.cpp,src/combat/weapon-attachment.cpp,src/combat/weapon-audio.h,src/combat/weapon-collision-config.cpp,src/combat/weapon-fire-hit.cpp,src/combat/weapon-fire-raycast.cpp,src/combat/weapon-fire.cpp,src/combat/weapon-godball-movement.cpp,src/combat/weapon-godball.cpp,src/combat/weapon-hafs.cpp,src/combat/weapon-hit.cpp,src/combat/weapon-manager.cpp,src/combat/weapon-manager.h,src/combat/weapon-model-cache.cpp,src/combat/weapon-quick-hit.cpp,src/combat/weapon-rocket-launcher.cpp,src/combat/weapon-runtime.cpp,src/combat/weapon-spyknife.cpp,src/combat/weapon-swordsword.cpp,src/combat/weapon-system-equip.cpp,src/combat/weapon-system.cpp,src/combat/weapon-types.h,src/combat/weapon-viewmodel.cpp,src/debug/debug-visuals-lines.cpp,src/debug/debug-visuals-scene.cpp,src/devtools/scenario-recorder.cpp,src/devtools/scenario-server-recorder.cpp,src/editor/creative-authoring.cpp,src/effects/effect-part-blood.cpp,src/effects/zombie-tower-effects.cpp,src/engine/engine-tick-camera.cpp,src/engine/engine-tick-combat.cpp,src/engine/engine-tick-net.cpp,src/engine/engine-tick-render.cpp,src/engine/engine-tick-replay.cpp,src/engine/engine-tick-ui-game-hud.cpp,src/entities/actor-part-transforms.cpp,src/entities/animation-procedural-solver.cpp,src/entities/player-loader.cpp,src/entities/player-model-load.h,src/entities/player-render-mesh.cpp,src/entities/player.cpp,src/entities/player.h,src/game/gamemode-manager.cpp,src/game/server-policy-module.cpp,src/gamemode/arena-ball.cpp,src/gamemode/disaster-primitives.cpp,src/gui/hud/player-nameplates.cpp,src/host/host-server-spawn.cpp,src/host/host-server-world-adapter.cpp,src/impact/destructible-geometry.cpp,src/impact/impact-system.cpp,src/main-systems.cpp,src/map/map-authored-geometry.cpp,src/map/map-boolean-geometry.cpp,src/map/map-static-union.cpp,src/mapeditor/map-editor.cpp,src/network/movement-validation.cpp,src/network/multiplayer-context.h,src/network/multiplayer-interpolation.cpp,src/network/multiplayer-physical-entities.cpp,src/network/multiplayer-projectiles.cpp,src/network/multiplayer-tick.cpp,src/network/server-authored-rebuild.h,src/network/server-gamemode.cpp,src/network/server-infinite-collision.cpp,src/network/server-npcs.cpp,src/network/server-packet-handlers.cpp,src/network/server-packets.cpp,src/network/server-physical-contact-actors.cpp,src/network/server-players.cpp,src/network/server-projectiles.cpp,src/network/server-world-destruction.cpp,src/network/server-world.cpp,src/network/vehicle-networking.cpp,src/network/weapon-runtime-reconciliation.cpp,src/npc/npc-combat.cpp,src/npc/npc-spawn.cpp,src/npc/npc-traversal.cpp,src/npc/npc.cpp,src/physics/constraints/constraint-commands.cpp,src/physics/mesh-mass-properties.cpp,src/physics/movement/actor-collision-mesh.cpp,src/physics/movement/actor-final-pose.cpp,src/physics/movement/actor-pair-collision.cpp,src/physics/movement/actor-triangle-solver.cpp,src/physics/movement/actor-triangle-spike.cpp,src/physics/movement/physics-collision-block.cpp,src/physics/movement/physics-collision-body.cpp,src/physics/movement/physics-collision-core.cpp,src/physics/movement/physics-collision-dispatch.cpp,src/physics/movement/physics-collision-glb-body.cpp,src/physics/movement/physics-collision-glb-contact.cpp,src/physics/movement/physics-collision-glb-main.cpp,src/physics/movement/physics-collision-glb-safety.cpp,src/physics/movement/physics-collision-glb-setup.cpp,src/physics/movement/physics-collision-glb-sweep-slide.cpp,src/physics/movement/physics-collision-glb-sweep.cpp,src/physics/movement/physics-collision-stress.cpp,src/physics/movement/physics-collision.cpp,src/physics/physical-body.cpp,src/physics/physical-entity.cpp,src/physics/physics-body-types.h,src/physics/physics-mini.cpp,src/physics/physics-types.h,src/physics/ray-utils.cpp,src/procedural/procedural-world-client.cpp,src/procedural/procedural-world.cpp,src/ragdoll/ragdoll-mode.cpp,src/render/render-player.cpp,src/render/render-world.cpp,src/replay/replay-recorder.cpp,src/replay/replay-recording-commands.cpp,src/shadow/shadow-commands.cpp,src/sim/simulate-tick.cpp,src/terminal/object-commands.cpp,src/terminal/weapon-commands.cpp,src/vehicles/vehicle-system.cpp,src/world/streamed-world-layer.cpp,src/world/world-gltf-loader.cpp,src/entities/player-geometry.h,src/combat/player-weapon-collision-state.h,src/combat/player-weapon-runtime.h,src/physics/spring-state.h,src/host/player-state-destructors.cpp,docs/architecture/headers/header-hygiene.md,config/hot-reload/packet-ledger.json
Build: build-request-3a92781f0978 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-26T23:26:11.942Z — build-latency-impl

### 2026-12-26 - build-latency-impl - Player geometry/weapon runtime handles published in generation 1618

Result: published generation 1618, attempt game-dll-20261226T230150723587Z-4fef84, request build-request-3a92781f0978, revision 9b091dda0cd49d426f0e0f15fbcc5d469206c06657db864ce6706d390bc11d03, DLL build/game/generation-1618/game-g1618.dll, SHA-256 78e7f4c2d6d18db09bcb090776a66b7b2d542f9631efc676446f1ad88d928f56. Compiled 126, skipped 671, failed 0, cancelled 0; total 1054.919 s, compile 1005.624 s, link 6.268 s, object scan 13.718 s, publish 0.501 s.

Changes: added src/entities/player-geometry.h (PlayerGeometryState owns renderMesh/nodes/restLocalTransforms/bodyColliders/bodyParts/bodyPartMeshes/origin/movementCapsule/perfectPoseSkeleton/physicalBody), src/combat/player-weapon-collision-state.h, src/combat/player-weapon-runtime.h, and src/physics/spring-state.h (SpringState split for multiplayer interpolation). Player keeps deep-copying handles and geometry()/weaponCollisionState()/weaponRuntimeState() accessors; CachedPlayerModel/playerModelCache, hot movement fields, packet/wire layouts, and ServerPlayer::weaponRuntimes stay unchanged. Added minimal resident destructor definitions in src/host/player-state-destructors.cpp so the resident EXE remains linkable. Migrated direct readers, removed false-positive includes, fixed map-editor.cpp body->geometry().nodes, engine-tick-render.cpp kv.second.geometry().nodes, and minimal luau-script-host.cpp ServerPlayer/Npc compile fixes.

Canonical generation-1618 compiler depfiles (716 source TUs from attempt JSONL object_path -> .d): collision-primitives.h 298 -> 235; map-mesh-types.h 287 -> 205; physics-body-types.h 228 -> 56; weapon-runtime-types.h 231 -> 68; player.h 228 -> 227; movement-types.h 280 -> 280 (unchanged hot ownership); player-geometry.h 56; player-weapon-collision-state.h 19; player-weapon-runtime.h 23; spring-state.h 125. config/header-fanout-allowlist.json ratcheted to measured maxima and records spring-state.h.

Validation: packet registry check ok packets=89 with generated header bytes unchanged; 45 focused Python tests pass; check-reference-coverage and check-control-coverage pass (31 items consumed, 0 gaps). Pinned isolated run 20261226_232223 (EXE artifact 2026-12-26T22:53:04.443557Z:df77e534..., generation 1618): server and client game.host.probe.started logged generation 1618/game-g1618.dll; client network.client.join.accepted player 1; game.generation.first_snapshot applied; agent.snapshot player-header-fanout-check completed at tick 1070; avatar.pose.sample had model_loaded=true and 6 parts; 4347 complete snapshots applied with 0 tick gaps, but snapshots_missed ended at 48 under concurrent host CPU saturation (visible run 20261226_221823_01 plus other isolated runs), so this run is not a zero-miss proof. Own test run stopped cleanly; journals logs/2026-12-26/20261226_232223/{server-01,client-01}/events.jsonl.

Wall time caveat: attempt included concurrent Luau animation/VR shared-tree changes and host pressure (peak CPU 100%, min free RAM 711 MB, max per-TU queue wait 986.401 s), so 1054.919 s is not a clean header-only cost; no matched uncontended wall comparison is claimed. Convergence failures were 5238f0 (stale nodes), d609f9/e8317f (luau-script-host ServerPlayer::weaponRuntimes/Npc::name), and 6deaf7/1f48cb (stale packet ledger after line shifts). Remaining opportunities: movement 280, World aspects, Player header surface 227, and spring-state 125; no gameplay ownership or wire change was made.

## Agent suggestion

### 2026-12-27T01:31:25.893Z — instant-cpp-feedback

### 2026-12-27 — instant-cpp-feedback — residual header fanout measured; remaining work gated on ownership/ABI decisions

Read-only canonical depfile measurement from generation-1622 attempt `game-dll-20261226T234404136301Z-3303bc` (716 active source TUs, object_path -> .d, 0 missing; generation-1618 Player geometry/weapon handles already landed in the prior session):

| Header | Affected TUs | Direct lexical includers | Dominant remaining path / blocker |
|---|---:|---:|---|
| `src/physics/movement/movement-types.h` | 280 | 12 | `entities/player.h` by value: `MovementContactSet`, `MovementContactHistory`, `MovementAirDebug`, `MovementSprintState`, and MovementState conversion; splitting config/policy concepts leaves ~250 state TUs. |
| `src/entities/player.h` | 227 | 176 | Geometry/weapon collision/weapon runtime now opaque handles (`player-geometry.h` 56, `player-weapon-collision-state.h` 19, `player-weapon-runtime.h` 23); remaining direct includes only `movement-types.h` plus thin project headers. Residual fanout is mostly 176 real direct includers; reducing further needs hot movement/avatar/chat/vip/body field ownership decisions, not include edits. |
| `src/world/world.h` | 140 | 150 | Includes `collision-mesh-types.h`, `map-mesh-types.h`, `map_common.h`, `collision-aabb-tree.h`; render vs collision vs spawn/editor aspects need World API/ABI design. |
| `src/physics/spring-state.h` | 125 | 2 | 2-vec3 leaf struct; 125 dependents mostly via `network/multiplayer-context.h` (`renderSpring` by value) plus `physics-body-types.h`/`player-geometry.h`. Removing it from multiplayer-context would require moving two value fields into an owner handle or duplicate private fields; edit frequency is low, so this is not a justified first tranche without a design decision. |
| `src/physics/collision-primitives.h` | 235 | - | Stable POD geometry vocabulary; real physics/world/weapon consumers. |
| `src/map/map-mesh-types.h` | 205 | - | Remaining via World/render/weapon/map owners. |
| `src/physics/physics-body-types.h` | 56 | - | Down from 228 after Player geometry handle; remaining real body-part consumers. |
| `src/combat/weapon-runtime-types.h` | 68 | - | Down from 231 after Player weapon runtime handle; ServerPlayer/Npc separate maps retain real consumers. |
| `src/debug/structured-log.h` / `debug-log.h` | 241 / 244 | 244 / 266 | Call-site logging floors; structural facade split is high risk for observability and not justified by edit frequency. |
| `src/network/schema/packet-common.h` / `packet-header.h` | 141 / 139 | 15 / 13 | Wire vocabulary/packed header; layout and IDs must not change. |

No additional header ownership change was made this pass. The decision is that remaining reductions in movement-types.h, Player, World and spring-state.h are cross-owner hot-path/ABI changes requiring a spec Decision log entry and 60 Hz/behavior/rollback proof; include-only edits would not lower affected TU counts. Next evidence-ranked actions: (1) design movement hot-state ownership split (state/contact/history/air-debug handle vs config/command headers) with 60 Hz tick/copy/lifetime proof; (2) World render/collision/spawn aspect interfaces using existing `HeadlessWorld`/`CollisionMeshCache` owners; (3) only then spring-state isolation if edit-frequency data shows it matters.

## User context

### 2026-12-27T05:15:40.004Z — opencode

<!-- user-context:ctx-7184ceaf779a -->
Context: `ctx-7184ceaf779a`
Source reference: `ses_d4a12fb7cffebc9OxlMSWXXsh2:msg_2b5ed047e001Ozb5CNDhgbjTMG`

```text
Work in C:\mimita-v9 on the current branch.

GOAL
Focus entirely on eliminating unnecessary C++ header fanout.

Make ordinary gameplay edits rebuild 1 translation unit whenever possible.
Aim for zero unnecessary header dependencies across the whole project.

Read:
- AGENTS.md and docs/ROUTER.md
- issue-25f5d7eea1d8
- docs/architecture/headers/header-hygiene.md
- Previous Player geometry/weapon implementation reports

INVESTIGATE

Start with:
- movement-types.h
- collision-primitives.h
- player.h
- map-mesh-types.h
- spring-state.h
- World aspect headers

Use canonical compiler depfiles from the published build.
Reconcile stale and duplicate dependency records.

For EVERY high-fanout header:
1. Find every affected translation unit.
2. Trace all include paths to that header.
3. Identify the exact symbols each consumer needs.
4. Determine which dependencies are genuinely necessary.
5. Identify what can move into an existing .cpp.
6. Identify legal forward declarations.
7. Identify opportunities for narrow type headers or opaque handles.
8. Reuse existing owners and interfaces.
9. Predict the smallest achievable dependency set.
10. Rank changes by actual rebuild cost and edit frequency.

IMPLEMENT

Implement the highest-value safe changes in batches.

Preserve behavior, public contracts, networking, ABI,
copy/move semantics, hot reload and runtime performance.

For hot movement state, measure performance and follow
the spec-first process before changing ownership.

Do not introduce costly indirection just to improve a count.

MEASURE

After each meaningful batch:
- Measure actual compiler dependency sets.
- Record before/after affected TU counts.
- Record actual compiled TU counts.
- Measure matched incremental rebuild times.
- Explain every major remaining dependency.
- Investigate unexpected transitive paths.

Keep going through safe improvements.

A renamed or relocated dependency alone does not count as
eliminated. Track the new owner's fanout too.

SUCCESS

- Ordinary .cpp behavior edits rebuild only the required TU.
- Private implementation headers ideally affect 1 TU.
- Shared headers contain only genuinely shared contracts.
- Remaining high-fanout headers have documented reasons.
- All relevant tests and runtime checks pass.

Use the root dev-loop and mandatory build approval workflow.
Follow spec-first and coordination rules.

Update issue-25f5d7eea1d8 with measured results,
exact file changes and remaining opportunities.
```

## Attempt

### 2026-12-27T15:41:00.126Z — header-fanout-next

Source: build (build-request-076886ac23a5:requested)
Hypothesis: Issue issue-25f5d7eea1d8 batch 1: canonical attempt measurement and reference-only world/mesh header include pruning
Result: unknown
Files: devscripts/dependency_graph.py, devscripts/quality/test_dependency_graph_gate.py, src/world/world-loader.h, src/world/world-mesh.h, src/world/world-gltf-loader.h, src/procedural/procedural-world-client.h, src/map/map-loader-mesh.h, src/procedural/procedural-world-client.cpp, src/procedural/procedural-world.cpp, src/engine/engine-tick-state.cpp, docs/architecture/headers/header-hygiene.md
Build: build-request-076886ac23a5 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-27T15:41:18.404Z — opencode

<!-- user-context:ctx-d53b33bb1bd2 -->
Context: `ctx-d53b33bb1bd2`
Source reference: `ses_d47d62f70ffeaX09mdcinBufln:msg_2b829d15600157MKx5txAGhzRI`

```text
You are a subagent spawned by another session.
In C:\mimita-v9, observe build request `build-request-076886ac23a5` (agent header-fanout-next, issue-25f5d7eea1d8) through the root dev-loop/agent-coord until it reaches a terminal state (published/failed/rejected/superseded). Do not edit any files, do not start/approve builds, do not stop processes. Use read-only commands such as `python devscripts/dev-loop.py --status`, `python devscripts/agent-coord.py --json build list`, or `agent-coord.py build wait` if available. When terminal, return: request id, build attempt id, game generation if published, terminal status, first compile error if failed, compiled/skipped counts, compile_seconds if available, and the exact `.dev/build-timings/<attempt>.json` postmortem path. Keep output concise.
```

## Attempt

### 2026-12-27T15:46:54.584Z — header-fanout-next

Source: build (build-request-4513765dd05e:requested)
Hypothesis: Issue issue-25f5d7eea1d8 batch 1 retry: canonical measurement and reference-only header pruning; adds direct World include to loader cpp after charge 126e32
Result: unknown
Files: devscripts/dependency_graph.py, devscripts/quality/test_dependency_graph_gate.py, src/world/world-loader.h, src/world/world-mesh.h, src/world/world-gltf-loader.h, src/world/world-gltf-loader.cpp, src/procedural/procedural-world-client.h, src/map/map-loader-mesh.h, src/procedural/procedural-world-client.cpp, src/procedural/procedural-world.cpp, src/engine/engine-tick-state.cpp, docs/architecture/headers/header-hygiene.md
Build: build-request-4513765dd05e generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-27T15:47:08.873Z — opencode

<!-- user-context:ctx-8d85e4f0fc07 -->
Context: `ctx-8d85e4f0fc07`
Source reference: `ses_d47d0d653ffeAThMUw2BR3YF03:msg_2b82f2a59001xWAmUfdxBUtLIB`

```text
You are a subagent spawned by another session.
In C:\mimita-v9, observe build request `build-request-4513765dd05e` (agent header-fanout-next, issue-25f5d7eea1d8) through the root dev-loop/agent-coord until it reaches a terminal state (published/failed/rejected/superseded). Do not edit files, approve/start builds, or stop processes. Use read-only status/wait commands. When terminal, return: request id, build attempt id, game generation if published, terminal status, first compile error if failed, compiled/skipped counts, compile_seconds if available, and the exact `.dev/build-timings/<attempt>.json` postmortem path. Keep output concise.
```

## Research finding (implementation)

### 2026-12-27T15:50:53.330Z — header-fanout-next

Finding: `finding-b13761d70b05` (observed)

2026-12-27 batch 1 (canonical measurement + reference-only World/Mesh include pruning), agent header-fanout-next.

Tooling: added `dependency_graph.py --attempt <JSONL|attempt-id|latest>` to resolve the exact `translation_unit.completed.object_path -> .d` mapping, report missing/duplicate/unmapped rows, and ignore orphan shared-cache depfiles. Focused tests: `python -m unittest devscripts.quality.test_dependency_graph_gate` 7 pass. Canonical baseline (pre-batch): 716 game TUs, 725 headers, 0 stale records; pch.h 698, movement-types.h 280, collision-primitives.h 235, player.h 228, map-mesh-types.h 205, world.h 140, collision-mesh-types.h 164, collision-aabb-tree.h 142, chunk-size.h 178, spring-state.h 125.

Changes: forward-declared World in world-loader.h, world-mesh.h, world-gltf-loader.h, procedural-world-client.h; direct World include added to procedural-world-client.cpp, procedural-world.cpp, engine-tick-state.cpp, and world-gltf-loader.cpp (first attempt 126e32 failed only on missing complete World there; fixed before retry); forward-declared Mesh/Vertex in map-loader-mesh.h. Decision recorded in header-hygiene.md.

Measured after published attempt game-dll-20261227T154704226836Z-16c56d (generation 1642, revision 7b5e78ab...; canonical post-build depfiles 716 sources/725 headers/0 stale): world.h 140 -> 135, map-mesh-types.h 205 -> 204, collision-primitives.h 235 -> 233, collision-mesh-types.h 164 -> 161, collision-aabb-tree.h 142 -> 137, chunk-size.h 178 -> 175, map_common.h 158 -> 153. First failed attempt compiled 20 TUs in 182.906s; retry published compiled 10 TUs, skipped 787, compile 88.547s, link 6.375s, total 108.0s; total affected TUs 30. Host peak CPU 100%, min free RAM 909 MB, max queue wait 73.282s; wall time is contended, TU counts are canonical. No behavior/layout/packet changes; no runtime proof claimed for this include-only batch.

## Attempt

### 2026-12-27T15:53:29.257Z — header-fanout-next

Source: build (build-request-5593a82d2892:requested)
Hypothesis: Issue issue-25f5d7eea1d8 batch 2: extract MovementConfig and SweepHit/Contact owners; forward-declare collision shapes in physics-collision.h
Result: unknown
Files: src/physics/movement/movement-types.h, src/physics/movement/movement-config-types.h, src/config/movement-config.h, src/motion/motion-policy.h, src/motion/motion-policy.cpp, src/physics/physics-mini.h, src/physics/physics-mini.cpp, src/network/community-match-client.h, src/npc/npc-difficulty-config.h, src/gamemode/match-roles.h, src/network/movement-validation.h, src/network/movement-validation.cpp, src/physics/movement/movement-step.h, src/physics/movement/movement-conversion.h, src/physics/collision-primitives.h, src/physics/collision-sweep-hit.h, src/physics/collision-contact.h, src/physics/physics-types.h, src/physics/physical-body.cpp, src/physics/movement/physics-collision.h, src/physics/movement/physics-collision-shared.h, src/physics/movement/physics-scratch.h, src/physics/movement/physics-collision-core.cpp, src/physics/movement/physics-collision-glb-sweep-slide.cpp, src/physics/movement/physics-collision-glb-sweep.cpp, src/physics/movement/physics-collision-stress.cpp, src/physics/movement/physics-collision-glb-contact.cpp, docs/architecture/headers/header-hygiene.md
Build: build-request-5593a82d2892 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-27T15:53:48.036Z — opencode

<!-- user-context:ctx-0b571cc5a3c7 -->
Context: `ctx-0b571cc5a3c7`
Source reference: `ses_d47cabf01ffe294jkRxHYWTGhv:msg_2b83541a40020ZfUPby2tLARGo`

```text
You are a subagent spawned by another session.
In C:\mimita-v9, observe build request `build-request-5593a82d2892` (agent header-fanout-next, issue-25f5d7eea1d8) through root dev-loop/agent-coord until terminal. Do not edit files, approve/start builds, or stop processes. Use read-only status/wait. Return: request id, attempt id, generation if published, terminal status, first compile error if failed, compiled/skipped counts, compile_seconds, and `.dev/build-timings/<attempt>.json` path. Concise.
```

## Agent suggestion

### 2026-12-27T16:02:35.768Z — editor-luau-auto-reload

Resource evidence for build-request-5593a82d2892: at 2026-12-27T16:02:01.726Z a 6.687s process sample on 12 logical CPUs measured CPU per logical CPU / whole machine. PID 21536 MiMITA client 68.7% / 5.72%, PID 2204 other MiMITA server 47.7% / 3.97%, PID 6936 Defender 60.8% / 5.06%, PID 2428 dev-loop GUI 57.0% / 4.75%, PID 31908 agent-coord 56.8% / 4.73%, PID 10916 ChatGPT 44.6% / 3.72%, PID 4252 dev-loop 25.9% / 2.16%. Runtime journal reports sandbox funworld3, players 0, NPCs 0 for run 20261227_152954. Server PID 7208 journal path logs/2026-12-27/20261227_061700/server-01/events.jsonl; client journal logs/2026-12-27/20261227_152954/client-01/events.jsonl. build/game/progress.json at 16:01:47Z reported compile 56/797 for game-dll-20261227T155408217824Z-04cfc3. No compiler was among the top sampled processes; causal impact on build time is unknown. Earlier dev-loop status reported host-saturated-aggressive-jobs, 78% CPU and 2018.2 MiB build jobs. The build policy wait prevented a duplicate build.

## Research finding (implementation)

### 2026-12-27T16:11:24.947Z — header-fanout-next

Finding: `finding-fe1744a5a7be` (observed)

2026-12-27 batch 2 (narrow movement/collision vocabulary), agent header-fanout-next.

Changes: extracted MovementConfig and tuning enums from physics/movement/movement-types.h into physics/movement/movement-config-types.h; updated config/movement-config.h, community-match-client.h, npc-difficulty-config.h, match-roles.h to include the new owner; forward-declared MovementConfig in motion-policy.h, physics-mini.h, and movement-validation.h with direct cpp includes; extracted SweepHit/Contact into physics/collision-sweep-hit.h and physics/collision-contact.h; updated physics-collision.h to forward-declare AABB/CollisionTriangle/SweepHit instead of including collision-primitives.h; updated direct cpp consumers and physics-types umbrella.

Measured after published attempt game-dll-20261227T155408217824Z-04cfc3 (generation 1643, canonical 716 sources/728 headers/0 stale): movement-types.h 280 -> 270, collision-primitives.h 233 -> 232; new owners movement-config-types.h 76, collision-contact.h 30, collision-sweep-hit.h 7; movement-validation.h 130, physics-collision.h 100, player.h 228, world.h 135, map-mesh-types.h 204. The modest hub drop is because most TUs still include the hub through another owner; the new owners are under the 100-TU budget and isolate future edits. Build compiled 310 TUs, skipped 487, compile 955.641s, link 3.437s, total 980.328s; peak host CPU 100%, min free RAM 312 MB, max queue wait 939.6s. Concurrent luau-code-editor and map-editor edits were also in the snapshot; wall time is contended. Header-only split, no layout/wire/behavior change; no runtime proof claimed.

## Attempt

### 2026-12-27T16:16:24.579Z — header-fanout-next

Source: build (build-request-bfb8e7782200:requested)
Hypothesis: Issue issue-25f5d7eea1d8 batch 3: World render/collision aspect handles and consumer accessor migration
Result: unknown
Files: docs/architecture/headers/header-hygiene.md, src/actor/player-ai.cpp, src/audio/audio-acoustics.cpp, src/combat/revolver-system.cpp, src/combat/weapon-rocket-launcher.cpp, src/combat/weapon-swordsword.cpp, src/combat/weapon-system.cpp, src/debug/debug-visuals-labels.cpp, src/debug/debug-visuals-scene.cpp, src/debug/entity-visibility.cpp, src/devtools/dev-overlay-commands.cpp, src/editor/creative-authoring.cpp, src/effects/effect-part-blood.cpp, src/engine/engine-tick-setup.cpp, src/engine/engine-tick-state.cpp, src/game/server-policy-module.cpp, src/game/spawn-utils.cpp, src/map/authored-block-rebuild.cpp, src/map/map-authored-geometry.cpp, src/map/map-loader-collision.cpp, src/map/map-static-union.cpp, src/mapeditor/map-editor.cpp, src/network/multiplayer-context.cpp, src/network/multiplayer-interpolation.cpp, src/network/multiplayer-projectiles.cpp, src/network/server-gamemode.cpp, src/network/server-infinite-collision.cpp, src/network/server-npcs.cpp, src/network/vehicle-networking.cpp, src/npc/npc-combat.cpp, src/npc/npc-nav-graph.cpp, src/npc/npc-navigation.cpp, src/npc/npc-navigator.cpp, src/npc/npc.cpp, src/npc/recast-navigation.cpp, src/physics/movement/actor-final-pose.cpp, src/physics/movement/actor-triangle-solver.cpp, src/physics/movement/physics-collision-body.cpp, src/physics/movement/physics-collision-core.cpp, src/physics/movement/physics-collision-dispatch.cpp, src/physics/movement/physics-collision-glb-contact.cpp, src/physics/movement/physics-collision-glb-main.cpp, src/physics/movement/physics-collision-glb-safety.cpp, src/physics/movement/physics-collision-glb-setup.cpp, src/physics/movement/physics-collision-glb-sweep-slide.cpp, src/physics/movement/physics-collision-mesh.cpp, src/physics/movement/physics-collision-stress.cpp, src/physics/movement/physics-collision-subgrid.h, src/physics/movement/physics-collision.cpp, src/physics/physical-body.cpp, src/physics/physical-entity.cpp, src/physics/ray-utils.cpp, src/pobjects/persistent-physics.cpp, src/procedural/procedural-world-client.cpp, src/ragdoll/ragdoll-mode.cpp, src/render/render-world-mesh.cpp, src/render/render-world-shadow.cpp, src/render/render-world-sky.cpp, src/render/render-world.cpp, src/replay/replay-recording-commands.cpp, src/terminal/editor-commands.cpp, src/terminal/player-commands.cpp, src/vehicles/rocketsim-backend.cpp, src/vehicles/vehicle-system.cpp, src/world/streamed-world-layer.cpp, src/world/world-collision.h, src/world/world-gltf-loader.cpp, src/world/world-render.h, src/world/world.cpp, src/world/world.h
Build: build-request-bfb8e7782200 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-27T16:16:41.273Z — opencode

<!-- user-context:ctx-b47f72b844e3 -->
Context: `ctx-b47f72b844e3`
Source reference: `ses_d47b5cb51ffewigetOHY9dE1HZ:msg_2b84a357e001fQSyxVwHGbJr7S`

```text
You are a subagent spawned by another session.
In C:\mimita-v9, observe build request `build-request-bfb8e7782200` (agent header-fanout-next, issue-25f5d7eea1d8) through root dev-loop/agent-coord until terminal. Do not edit files, approve/start builds, or stop processes. Use read-only status/wait. Return request id, attempt id, generation if published, terminal status, first compile errors if failed (up to 5 with file paths), compiled/skipped, compile_seconds, and `.dev/build-timings/<attempt>.json` path. Concise.
```

## Agent suggestion

### 2026-12-27T16:18:33.766Z — editor-luau-auto-reload

Build game-dll-20261227T161635978795Z-3d9d1a failed at packet codegen check. Current --check reports stale config/hot-reload/packet-ledger.json. A temporary regeneration differs only client_line/server_line 14466 -> 14467 for server-gamemode.cpp and source_sha256. Ledger is leased by header-fanout-next; please regenerate via packet_registry_codegen.py and verify --check before retry.

## Research finding (implementation)

### 2026-12-27T16:32:41.893Z — header-fanout-next

Finding: `finding-c23b2552b538` (observed)

2026-12-27 batch 3 (World render/collision aspect split), agent header-fanout-next.

Changes: added src/world/world-render.h (WorldRenderState) and src/world/world-collision.h (WorldCollisionState + CollisionSubGrid). world.h now keeps block/sphere/chunk and lightweight spawn vocabulary by value and owns render/collision aspects through contiguous deep-copying handles with render()/collision() accessors. Migrated 65 source files plus world.cpp and direct includes; HeadlessWorld accesses were left unchanged. First attempt game-dll-20261227T161635978795Z-3d9d1a failed pre-worker on stale config/hot-reload/packet-ledger.json line references; regenerated ledger with packet_registry_codegen.py and verified ok packets=89. Retry attempt game-dll-20261227T161913887866Z-7ee81c published generation 1645 (revision 3615a503...), compiled 137, skipped 660, compile 513.418s, link 3.484s, total 538.291s; host peak CPU 100%, min free RAM 879 MB, max queue wait 504.2s. Concurrent luau-commands.cpp also in snapshot.

Measured canonical post-build depfiles (716 sources, 730 headers): map_common.h 153 -> 45, collision-mesh-types.h 161 -> 98, collision-aabb-tree.h 137 -> 57, map-mesh-types.h 204 -> 152, collision-primitives.h 232 -> 209, world.h 135 (facade count unchanged; heavy includes removed), new world-render.h 21, new world-collision.h 54. World-file accessor migration is behavior-neutral in intent; pinned runtime/perf check remains pending because this snapshot also carried concurrent changes.

## Attempt

### 2026-12-27T16:34:57.935Z — header-fanout-next

Source: build (build-request-026d0674e82d:requested)
Hypothesis: Issue issue-25f5d7eea1d8 batch 4: PlayerMovementState handle and inline World aspect accessors
Result: unknown
Files: src/debug/debug-visuals-scene.cpp, src/devtools/scenario-recorder.cpp, src/devtools/scenario-server-recorder.cpp, src/engine/engine-tick-ui-game-hud.cpp, src/entities/player.cpp, src/entities/player.h, src/host/player-state-destructors.cpp, src/network/multiplayer-reconcile.cpp, src/npc/npc-navigator.cpp, src/npc/npc.cpp, src/physics/movement/movement-conversion.cpp, src/physics/movement/physics-collision-core.cpp, src/physics/movement/physics-collision-glb-body.cpp, src/physics/movement/player-movement-state.h, src/physics/physics-mini.cpp, src/sim/simulate-tick.cpp, src/terminal/movement-commands.cpp, src/world/world.cpp, src/world/world.h
Build: build-request-026d0674e82d generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-27T16:36:30.293Z — header-fanout-next

Source: build (build-request-ef1d43aec8c5:requested)
Hypothesis: Issue issue-25f5d7eea1d8 batch 4 retry: PlayerMovementState handle and inline World aspect accessors after const getter fix
Result: unknown
Files: src/debug/debug-visuals-scene.cpp, src/devtools/scenario-recorder.cpp, src/devtools/scenario-server-recorder.cpp, src/engine/engine-tick-ui-game-hud.cpp, src/entities/player.cpp, src/entities/player.h, src/host/player-state-destructors.cpp, src/network/multiplayer-reconcile.cpp, src/npc/npc-navigator.cpp, src/npc/npc.cpp, src/physics/movement/movement-conversion.cpp, src/physics/movement/physics-collision-core.cpp, src/physics/movement/physics-collision-glb-body.cpp, src/physics/movement/player-movement-state.h, src/physics/physics-mini.cpp, src/sim/simulate-tick.cpp, src/terminal/movement-commands.cpp, src/world/world.cpp, src/world/world.h
Build: build-request-ef1d43aec8c5 generation=0
Run: 
Next: wait for build approval and publish

## Research finding (implementation)

### 2026-12-27T16:55:47.620Z — header-fanout-next

Finding: `finding-eb055e70e13b` (observed)

2026-12-27 batch 4 (PlayerMovementState handle + hot World inline accessors), agent header-fanout-next.

Changes: added src/physics/movement/player-movement-state.h with contiguous PlayerMovementState (MovementContactSet, MovementContactHistory, MovementAirDebug, MovementSprintState); added deep-copying PlayerMovementHandle in player.h/player.cpp with inline const-correct get fast paths and out-of-line destructor shim in src/host/player-state-destructors.cpp; removed movement-types.h include from player.h; migrated 13 actual readers to movementState().field plus direct new-header includes; inlined World::render()/collision() and aspect get fast paths.

Measured after published attempt game-dll-20261227T163635584201Z-a66b06 (generation 1648, canonical 716 sources/731 headers): movement-types.h 270 -> 193, player-movement-state.h 14, player.h 228 (same facade count, movement-types transitive edge gone), world.h 135, world-collision.h 54, world-render.h 21. First attempt b4d0d6 failed compile on a const-getter conditional type mismatch in PlayerMovementHandle; fixed with explicit const reference casts in Player and World aspect handles. Retry compiled 260 TUs, skipped 537, compile 803.078s, link 5.092s, total 822.301s; host peak CPU 92.1%, min free RAM 221 MB, max queue wait 793s. Packet registry check ok packets=89; 46 focused Python tests pass; reference/control coverage 31/31 consumed.

Runtime proof: isolated root-dev-loop run 20261227_165126 pinned generation 1648 (DLL game-g1648.dll, server/client loaded it), client join accepted, first snapshot tick 77, terminal snapshots at ticks 1404 and 1959 completed, agent.move 1 0 60 applied 60 ticks with displacement and follow-up avatar.pose.sample model_loaded=true. Server performance.server-tick-window across 67 windows: players_avg_ms median 0.5903 / p95 0.8979 / max 1.1489 ms; server.tick.rate median 59.964 Hz; client performance.fps median 178.3. Caveat: 5 snapshot-starvation gaps and 588 cumulative missed snapshots under concurrent host load; no clean matched before/after timing baseline, but behavior and raw timing sample are recorded. Run stopped with --stop-test-run 20261227_165126.

Allowlist ratcheted: movement-types 193, world 135, map_common 45, map-mesh-types 152, collision-primitives 209, collision-mesh-types 98, collision-aabb-tree 57. Existing unrelated gate growth entries (pch, structured-log, player.h max 227 vs 228, ui-system, terminal, game-state, camera, host ABI) predate this batch and were not raised.

## Attempt

### 2026-12-27T16:56:53.952Z — header-fanout-next

Source: build (build-request-9ec96a304966:requested)
Hypothesis: Issue issue-25f5d7eea1d8 batch 5: remove chunk-size.h transmission from world.h via out-of-line World constructor
Result: unknown
Files: src/world/world.h, src/world/world.cpp
Build: build-request-9ec96a304966 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-27T17:07:41.523Z — header-fanout-next

Source: build (build-request-d34ea6d242de:requested)
Hypothesis: Issue issue-25f5d7eea1d8 batch 5 retry: chunk-size.h World header decoupling after stale-snapshot link failure
Result: unknown
Files: src/world/world.h, src/world/world.cpp
Build: build-request-d34ea6d242de generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-27T17:15:31.662Z — header-fanout-next

Source: build (build-request-dc4b630d31b4:requested)
Hypothesis: Issue issue-25f5d7eea1d8 batch 5 retry: chunk-size.h World header decoupling after packet ledger refresh
Result: unknown
Files: src/world/world.h, src/world/world.cpp
Build: build-request-dc4b630d31b4 generation=0
Run: 
Next: wait for build approval and publish

## Research finding (implementation)

### 2026-12-27T17:34:37.791Z — header-fanout-next

Finding: `finding-495d48a10afd` (observed)

2026-12-27 batch 5 (World constructor removes chunk-size.h transmission), agent header-fanout-next.

Changes: world.h no longer includes physics/chunk-size.h; World declares an out-of-line default constructor and world.cpp includes chunk-size.h and initializes chunkSize from CHUNK_SIZE. First attempt bb9fff compiled successfully but link failed on an unrelated stale-snapshot UpdateClient::setMainMenuSafe mismatch (snapshot had old update-client.cpp/engine-tick.cpp with new header); subsequent retries were coalesced behind concurrent updater/network builds and failed on peer compile issues. The change published in coalesced generation 1653, attempt game-dll-20261227T171957309775Z-df5f8d (shared snapshot also included concurrent updater/network/launcher changes), compiled 92, skipped 705, compile 448.865s, total 473.852s.

Measured canonical post-build depfiles (716 sources, 731 headers): chunk-size.h 175 -> 117 (remaining floor is physics/config.h 117-TU consumer set); world.h 135 unchanged; collision-primitives.h 209, movement-types.h 193, player.h 228, map-map-mesh-types.h 152, spring-state.h 125. Allowlist ratcheted chunk-size.h to 117. No runtime change to default chunk size; behavior-neutral constructor ownership change.

## Research finding (implementation)

### 2026-12-27T17:35:26.444Z — header-fanout-next

Finding: `finding-ae7544afa277` (observed)

Final header-fanout summary for this session (agent header-fanout-next): canonical `--attempt` measurement added; World render/collision aspects split; MovementConfig/SweepHit/Contact owners extracted; Player movement state moved behind contiguous deep-copying handle; chunk-size.h removed from world.h. Final canonical counts on gen-1653 attempt df5f8d: movement-types 193, player-movement-state 14, collision-primitives 209, player.h 228, world.h 135, world-render 21, world-collision 54, map-mesh-types 152, map_common 45, collision-mesh-types 98, collision-aabb-tree 57, chunk-size 117, spring-state 125. Packet check ok packets=89; 46 focused tests pass; reference/control coverage 31/31; isolated run 20261227_165126 gen-1648 proved join/snapshot/move and logged movement-state timing sample. Changelog: docs/changelog/2026-12-27/20261227_1234-header-fanout-world-movement.md. Remaining opportunities: Player aggregate facade 228 (field-edit extraction only where readers are narrow); collision-primitives core shapes 209 (split by concept after World/Player readers no longer exceed 100); movement-types 193 (validation/physics broad consumers; split validation state first); map-mesh-types 152 (Mesh by-value owners: PlayerGeometryState render/physics split, cosmetics/weapon meshes); spring-state 125 retained as tiny glm-only by-value hot floor; logging/packet/network schemas remain documented structural floors requiring separate spec/ABI protocol work. Pre-existing allowlist gate growth entries unrelated to this session were left untouched.

## User context

### 2026-12-27T17:37:13.306Z — opencode

<!-- user-context:ctx-4d53a8e0b158 -->
Context: `ctx-4d53a8e0b158`
Source reference: `ses_d476c105dffehL9ozWdItwLsBX:msg_2b893efa0001iyyFI6hj4SNq6p`

```text
Work in C:\mimita-v9 on the current checked-out branch.

GOAL

Continue eliminating unnecessary C++ header fanout.

I want ordinary gameplay edits to rebuild only the code that actually changed. Aim for zero unnecessary dependencies and 1 affected TU for private implementation headers wherever possible.

Focus entirely on header fanout in this task.

READ FIRST

- AGENTS.md
- docs/ROUTER.md
- issue-25f5d7eea1d8, including findings 65–88
- docs/architecture/headers/header-hygiene.md
- docs/specs/movement/movement.md
- docs/changelog/2026-12-27/20261227_1234-header-fanout-world-movement.md

BASELINE

Latest reported results:

- movement-types.h: 193 affected TUs
- collision-primitives.h: 209
- player.h: 228
- map-mesh-types.h: 152
- world.h: 135
- spring-state.h: 125
- player-movement-state.h: 14

Verify the current published generation using canonical compiler
depfiles with dependency_graph.py --attempt.

PHASE 1 — TRACE THE REMAINING DEPENDENCIES

For each major header:

1. Enumerate actual affected translation units.
2. Trace direct and transitive include paths.
3. Identify the exact symbols that require the header.
4. Determine whether each consumer needs the full definition.
5. Check whether forward declarations, narrow interfaces,
   out-of-line implementations or existing state owners can help.
6. Find which headers change most frequently in Git history
   and build records.
7. Rank opportunities by actual rebuild cost and edit frequency.

Track all alternate include paths. Removing one include is
insufficient if another path still pulls in the same header.

PHASE 2 — TARGET THE BEST REMAINING WORK

Investigate:

A. movement-types.h
- Separate genuinely independent config, contact, state,
  command and event concepts where useful.
- Preserve hot movement performance.
- Avoid creating replacement headers with the same fanout.

B. collision-primitives.h
- Separate independently used geometry concepts where justified.
- Trace by-value layout requirements and real consumers.
- Aim to isolate frequently changed algorithms in .cpp files.

C. player.h
- Find consumers that only need identity, references or
  small operations.
- Reuse narrow interfaces and existing owners.
- Investigate remaining by-value dependencies carefully.

D. map-mesh-types.h and world.h
- Continue separating independently used render, mesh,
  collision and world responsibilities where justified.
- Preserve ownership, copy/move behavior and lifetimes.

E. spring-state.h
- Verify the documented floor.
- Leave it alone if its small shared definition is genuinely
  needed and splitting provides no meaningful benefit.

PHASE 3 — IMPLEMENT SAFE IMPROVEMENTS

Prefer:
- Removing unnecessary includes.
- Forward declarations where legal.
- Moving implementation into existing .cpp files.
- Small headers with genuinely independent responsibilities.
- Reusing existing owners instead of duplicating types.

Follow spec-first rules for ownership changes.

Preserve gameplay, networking, ABI, hot reload, serialization,
copy/move semantics and runtime performance.

Do not introduce costly indirection just to lower a count.

PHASE 4 — MEASURE EVERY BATCH

Use the approved root dev-loop build workflow.

For each batch record:
- Canonical before/after affected TU sets.
- New-header fanout.
- Actual compiled and skipped TU counts.
- Matched incremental rebuild times where practical.
- Build IDs, generation IDs and resource pressure.
- Relevant tests and runtime proof.
- Remaining dependencies and why they are necessary.

Measure the actual compiler graph. A renamed or relocated
dependency does not count as eliminated.

Use pinned live gameplay proof for ownership changes.
Measure movement/server tick performance for hot-path changes.

PHASE 5 — KEEP GOING

Continue through safe, high-value improvements.

If a shared type genuinely requires many consumers, document
the reason and identify the smallest achievable dependency set.

Aim for 1 TU for private headers and the fewest justified TUs
for shared contracts.

Do not endlessly split rarely changed headers with unavoidable
dependencies.

BUILD AND COORDINATION

Follow AGENTS.md, build-note, edit coordination and approved
build-request gates.

Use only the existing root dev-loop for builds and tests.
Preserve other agents' edits and running processes.

Update issue-25f5d7eea1d8 with evidence and decisions.
Create and validate the required changelog.

FINAL DELIVERABLE

Report:
1. Which headers became smaller.
2. Before/after actual fanout.
3. Which edits now rebuild fewer TUs.
4. Measured rebuild time improvements.
5. Tests and live runtime evidence.
6. Remaining unavoidable dependencies.
7. The next highest-value opportunity.

Success means ordinary gameplay edits rebuild as little code
as possible while everything continues working correctly.
```

## Attempt

### 2026-12-27T17:47:58.438Z — header-fanout-v2

Source: build (build-request-9b4eb8dd8997:requested)
Hypothesis: Header fanout batch 1: split movement lifecycle/contact/validation vocabulary and prune unused includes
Result: unknown
Files: src/physics/movement/movement-lifecycle.h, src/physics/movement/movement-contact-types.h, src/network/movement-validation-types.h, src/physics/movement/movement-types.h, src/network/movement-validation.h, src/network/multiplayer-context.h, src/network/server.h, src/physics/movement/physics-collision.h, src/physics/movement/physics-collision-shared.h, src/map/map_loader.h, src/combat/weapon-fire.h, src/entities/player-model-load.h
Build: build-request-9b4eb8dd8997 generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-27T17:47:59.723Z — header-fanout-v2

Message: `msg-35436a98e02e` (build-approval)

Subject: Build approval requested: build-request-9b4eb8dd8997

Build request build-request-9b4eb8dd8997 from header-fanout-v2 is waiting for a peer decision.

Paths: src/physics/movement/movement-lifecycle.h, src/physics/movement/movement-contact-types.h, src/network/movement-validation-types.h, src/physics/movement/movement-types.h, src/network/movement-validation.h, src/network/multiplayer-context.h, src/network/server.h, src/physics/movement/physics-collision.h
Expected seconds: 400
Why: Header fanout batch 1: split movement lifecycle/contact/validation vocabulary and prune unused includes

Reply with `agent-coord.py build approve build-request-9b4eb8dd8997` or `agent-coord.py build reject build-request-9b4eb8dd8997 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-27T17:48:36.214Z — header-fanout-v2

Message: `msg-c704b7fdcfc4` (build-approval)

Subject: Build approval requested: build-request-9b4eb8dd8997

Build request build-request-9b4eb8dd8997 from header-fanout-v2 is waiting for a peer decision.

Paths: src/physics/movement/movement-lifecycle.h, src/physics/movement/movement-contact-types.h, src/network/movement-validation-types.h, src/physics/movement/movement-types.h, src/network/movement-validation.h, src/network/multiplayer-context.h, src/network/server.h, src/physics/movement/physics-collision.h
Expected seconds: 400
Why: Header fanout batch 1: split movement lifecycle/contact/validation vocabulary and prune unused includes

Reply with `agent-coord.py build approve build-request-9b4eb8dd8997` or `agent-coord.py build reject build-request-9b4eb8dd8997 --reason "..."`.

## User context

### 2026-12-27T17:48:54.154Z — opencode

<!-- user-context:ctx-36b5d1ea54b2 -->
Context: `ctx-36b5d1ea54b2`
Source reference: `ses_d47615e38ffecFSiSIzV7TRYCe:msg_2b89ea2c7001Q4WvyrgjX3xsrf`

```text
You are a subagent spawned by another session.
In C:\mimita-v9, observe build request `build-request-9b4eb8dd8997` (agent header-fanout-v2, issue-25f5d7eea1d8) through the root dev-loop/agent-coord until it reaches a terminal state (published/failed/rejected/superseded). Do not edit any files, do not start/approve builds, do not stop processes. Use read-only commands (`python devscripts/dev-loop.py --status`, `python devscripts/agent-coord.py --json build list`, `python devscripts/agent-coord.py build wait build-request-9b4eb8dd8997 --reason observe`, postmortem JSONL files) and return when terminal, including: request id, build attempt id, game generation if published, terminal status, status/compile error first lines with file:line (up to 5), compiled/skipped counts, compile_seconds, total_seconds, resource pressure fields if present, and the exact `.dev/build-timings/<attempt>.json` postmortem path. Be concise. If build is not yet active, wait using the coord build wait/status commands rather than editing anything.
```

## Attempt

### 2026-12-27T17:51:44.963Z — header-fanout-v2

Source: build (build-request-40cdc913940f:requested)
Hypothesis: Header fanout batch 1 retry: split movement lifecycle/contact/validation vocabulary and prune unused includes; server.h direct movement include fix
Result: unknown
Files: src/network/server.h, src/physics/movement/movement-types.h, src/network/movement-validation.h, src/network/movement-validation-types.h, src/physics/movement/physics-collision.h, src/physics/movement/physics-collision-shared.h, src/physics/movement/movement-lifecycle.h, src/physics/movement/movement-contact-types.h
Build: build-request-40cdc913940f generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-27T17:51:55.105Z — opencode

<!-- user-context:ctx-6f97e67d983c -->
Context: `ctx-6f97e67d983c`
Source reference: `ses_d475e9b93ffeGzQfycBzYqhSqp:msg_2b8a16523001LayyqnTxB6tkSR`

```text
You are a subagent spawned by another session.
In C:\mimita-v9, observe build request `build-request-40cdc913940f` (agent header-fanout-v2, issue-25f5d7eea1d8) through the root dev-loop/agent-coord until terminal (published/failed/rejected/superseded). Read-only only: do not edit files, approve/start builds, or stop processes. Use read-only status/build list/build wait commands. Return concise: request id, attempt id, generation if published, terminal status, first compile/link errors with file:line (up to 8), compiled/skipped counts, compile_seconds, total_seconds, resource pressure summary, and exact `.dev/build-timings/<attempt>.json` path.
```

## Attempt

### 2026-12-27T17:53:44.962Z — header-fanout-v2

Source: build (build-request-6274688e1bf4:requested)
Hypothesis: Header fanout batch 1 retry 2: movement vocabulary split and include pruning; restore world.h for ListenServerState dtor
Result: unknown
Files: src/network/server.h, src/physics/movement/movement-types.h, src/network/movement-validation.h, src/network/movement-validation-types.h, src/physics/movement/physics-collision.h, src/physics/movement/physics-collision-shared.h, src/physics/movement/movement-lifecycle.h, src/physics/movement/movement-contact-types.h, src/game/transport-session-bridge-module.cpp
Build: build-request-6274688e1bf4 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-27T17:53:53.983Z — opencode

<!-- user-context:ctx-530eda0acbf9 -->
Context: `ctx-530eda0acbf9`
Source reference: `ses_d475cca89ffeirgArgPD2fBd5D:msg_2b8a3364a002riEFY4DMKpLHpH`

```text
You are a subagent spawned by another session.
In C:\mimita-v9, observe build request `build-request-6274688e1bf4` (agent header-fanout-v2, issue-25f5d7eea1d8) through the root dev-loop/agent-coord until terminal (published/failed/rejected/superseded). Read-only only: do not edit files, approve/start builds, or stop processes. Use read-only status/build list/build wait commands. Return concise: request id, attempt id, generation if published, terminal status, first compile/link errors with file:line (up to 8), compiled/skipped counts, compile_seconds, total_seconds, resource pressure summary, and exact `.dev/build-timings/<attempt>.json` path.
```

## Attempt

### 2026-12-27T17:58:48.390Z — header-fanout-v2

Source: build (build-request-36c89c3ad666:requested)
Hypothesis: Header fanout batch 1 retry 3: movement vocabulary split and include pruning; restore player.h for replay-editor-commands complete Player
Result: unknown
Files: src/network/server.h, src/physics/movement/movement-types.h, src/network/movement-validation.h, src/network/movement-validation-types.h, src/physics/movement/physics-collision.h, src/physics/movement/physics-collision-shared.h, src/physics/movement/movement-lifecycle.h, src/physics/movement/movement-contact-types.h, src/game/transport-session-bridge-module.cpp, src/replay/replay-editor-commands.cpp
Build: build-request-36c89c3ad666 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-27T17:58:57.670Z — opencode

<!-- user-context:ctx-62935479087a -->
Context: `ctx-62935479087a`
Source reference: `ses_d475829c4ffenBilNpLeaYYmdt:msg_2b8a7d7b9001giKbrp0760UE90`

```text
You are a subagent spawned by another session.
In C:\mimita-v9, observe build request `build-request-36c89c3ad666` (agent header-fanout-v2, issue-25f5d7eea1d8) through the root dev-loop/agent-coord until terminal (published/failed/rejected/superseded). Read-only only: do not edit files, approve/start builds, or stop processes. Use read-only status/build list/build wait commands. Return concise: request id, attempt id, generation if published, terminal status, first compile/link errors with file:line (up to 8), compiled/skipped counts, compile_seconds, total_seconds, resource pressure summary, and exact `.dev/build-timings/<attempt>.json` path.
```

## Attempt

### 2026-12-27T18:01:00.559Z — header-fanout-v2

Source: build (build-request-6f85582ef192:requested)
Hypothesis: Header fanout batch 1 retry 4: movement vocabulary split and include pruning; refreshed packet ledger after include-line shifts
Result: unknown
Files: src/network/server.h, src/physics/movement/movement-types.h, src/network/movement-validation.h, src/network/movement-validation-types.h, src/physics/movement/physics-collision.h, src/physics/movement/physics-collision-shared.h, src/physics/movement/movement-lifecycle.h, src/physics/movement/movement-contact-types.h, src/game/transport-session-bridge-module.cpp, src/replay/replay-editor-commands.cpp, src/replay/replay-export.cpp, config/hot-reload/packet-ledger.json
Build: build-request-6f85582ef192 generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-27T18:01:06.760Z — header-fanout-v2

Message: `msg-930bcf76ea55` (build-approval)

Subject: Build approval requested: build-request-6f85582ef192

Build request build-request-6f85582ef192 from header-fanout-v2 is waiting for a peer decision.

Paths: src/network/server.h, src/physics/movement/movement-types.h, src/network/movement-validation.h, src/network/movement-validation-types.h, src/physics/movement/physics-collision.h, src/physics/movement/physics-collision-shared.h, src/physics/movement/movement-lifecycle.h, src/physics/movement/movement-contact-types.h
Expected seconds: 400
Why: Header fanout batch 1 retry 4: movement vocabulary split and include pruning; refreshed packet ledger after include-line shifts

Reply with `agent-coord.py build approve build-request-6f85582ef192` or `agent-coord.py build reject build-request-6f85582ef192 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-27T18:01:12.433Z — header-fanout-v2

Message: `msg-1d195dc9885c` (build-approval)

Subject: Build approval requested: build-request-6f85582ef192

Build request build-request-6f85582ef192 from header-fanout-v2 is waiting for a peer decision.

Paths: src/network/server.h, src/physics/movement/movement-types.h, src/network/movement-validation.h, src/network/movement-validation-types.h, src/physics/movement/physics-collision.h, src/physics/movement/physics-collision-shared.h, src/physics/movement/movement-lifecycle.h, src/physics/movement/movement-contact-types.h
Expected seconds: 400
Why: Header fanout batch 1 retry 4: movement vocabulary split and include pruning; refreshed packet ledger after include-line shifts

Reply with `agent-coord.py build approve build-request-6f85582ef192` or `agent-coord.py build reject build-request-6f85582ef192 --reason "..."`.

## User context

### 2026-12-27T18:01:21.472Z — opencode

<!-- user-context:ctx-6065e11df8ab -->
Context: `ctx-6065e11df8ab`
Source reference: `ses_d4755f615ffe8LJ7UkpmOdjkU3:msg_2b8aa09f30012z0gFZ0EV7dkdH`

```text
You are a subagent spawned by another session.
In C:\mimita-v9, observe build request `build-request-6f85582ef192` (agent header-fanout-v2, issue-25f5d7eea1d8) through the root dev-loop/agent-coord until terminal (published/failed/rejected/superseded). Read-only only: do not edit files, approve/start builds, or stop processes. Use read-only status/build list/build wait commands. Return concise: request id, attempt id, generation if published, terminal status, first compile/link errors with file:line (up to 8), compiled/skipped counts, compile_seconds, total_seconds, resource pressure summary, and exact `.dev/build-timings/<attempt>.json` path.
```

## Attempt

### 2026-12-27T18:27:42.162Z — header-fanout-v2

Source: build (build-request-90f546d42bf3:requested)
Hypothesis: Header fanout batch 2: split collision movement-contact adapters and prune reference-only player/collision/mesh includes (bundled with batch1 verification)
Result: unknown
Files: src/physics/movement/collision-movement-contact.h, src/physics/movement/physics-collision-shared.h, src/combat/death-system.h, src/void-death/void-death.h, src/physics/movement/physics-freeze.h, src/map/map_render.h, src/map/map-boolean-geometry.h, src/map/map-static-union.h, src/npc/npc-navigation.h, src/physics/mesh-mass-properties.h, src/physics/ray-utils.h, src/physics/physical-body.h, src/physics/movement/actor-pair-collision.h, src/pobjects/persistent-physics.h, src/combat/client-collision-world-view.h
Build: build-request-90f546d42bf3 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-27T18:27:57.719Z — opencode

<!-- user-context:ctx-bdc441c7706c -->
Context: `ctx-bdc441c7706c`
Source reference: `ses_d473d9e50ffe7SRFbMSHBT6X49:msg_2b8c261ce001Fh5uHjFNSpjoZ3`

```text
You are a subagent spawned by another session.
In C:\mimita-v9, observe build request `build-request-90f546d42bf3` (agent header-fanout-v2, issue-25f5d7eea1d8) through the root dev-loop/agent-coord until terminal (published/failed/rejected/superseded). Read-only only: do not edit files, approve/start builds, or stop processes. Use read-only status/build list/build wait commands. Return concise: request id, attempt id, generation if published, terminal status, first compile/link errors with file:line (up to 8), compiled/skipped counts, compile_seconds, total_seconds, resource pressure summary, and exact `.dev/build-timings/<attempt>.json` path.
```

## Research finding (implementation)

### 2026-12-27T18:58:59.018Z — header-fanout-v2

Finding: `finding-6fe861468cc0` (observed)

2026-12-27 header-fanout-v2 batch 1+2 (context ctx-4d53a8e0b158). Canonical attempt depfiles baseline gen1654 attempt 742858 -> post-build gen1662 attempt 4bc9c9 (716 sources/736 headers/0 stale): movement-types.h 193->92; movement-validation.h 130->2; collision-primitives.h 209->198; player.h 228->222; world.h 135->119; map-mesh-types.h 152->148; spring-state.h 125 unchanged (verified by-value floor); player-movement-state.h 14 unchanged; physics-collision.h 100 unchanged facade but no-longer transmits movement-types; new movement-lifecycle.h 98, movement-contact-types.h 97, movement-validation-types.h 73, collision-movement-contact.h 7 (all <100). Changes: split movement lifecycle/contact types; split validation types from MovementValidationResult; moved collision contact adapters out of physics-collision-shared.h; removed movement-validation include from multiplayer-context.h; server.h uses narrow validation types + direct movement-types for by-value fields; forward-declared Player/CollisionTriangle/Capsule/Mesh in reference-only headers; pruned verified unused player/world includes. Decisions recorded in docs/architecture/headers/header-hygiene.md and docs/specs/movement/movement.md. Build gen1662 attempt 4bc9c9 compiled 103/skipped 694 compile 1189.865s link 8.168s (host saturated peak CPU 100%, min RAM 708MB; concurrent trees, not clean timing). Allowlist ratcheted movement-types 92, validation.h 2, collision-primitives 198, player.h 222, world.h 119, map-mesh 148; remaining 9 gate growth violations are pre-existing unrelated. Packet check ok packets=89; test_dependency_graph_gate 7 pass; reference/control coverage exit 0. Runtime proof isolated run 20261227_185514 pinned gen1663 (game-g1663.dll sha256 05aafc90880a76b44ffb047c1aa83208800d7789359bb74499ec2b0cc6c8484b; 1663 only recompiled multiplayer-tick.cpp over our 1662 build): server/client probe generation 1663, no swap, join accepted/playable, 9596 snapshots received / 21 missed, 104 apply rows, agent.move 1 0 60 applied 60 ticks with displacement, avatar.pose.sample model_loaded=true 6 parts; players_avg_ms median 1.7064 ms over 107 windows (contended sample, no clean perf baseline). Evidence: docs/evidence/header-fanout/20261227-canonical-fanout.md and 20261227_185514-runtime-proof.md; changelog docs/changelog/2026-12-27/20261227_1358-header-fanout-movement-validation-collision.md. Remaining floors: player.h 222 (by-value Npc::body + MultiplayerContext maps next), collision-primitives 198 (by-value mesh/collider floor; simulated Capsule/AABB/Triangle splits would be 160/150/192 so deferred), map-mesh 148 (Mesh by-value owners), spring-state 125 (tiny shared value), world.h 119 (direct users), movement-types 92 (state/step/server). Next highest value: move Player out of Npc::body and MultiplayerContext remote maps behind deep-copy handles.

## Research finding (test)

### 2026-12-27T18:59:42.618Z — header-fanout-v2

Finding: `finding-c8f9ffd5a2d4` (observed)

Validation for header-fanout-v2 batch 1+2 (2026-12-27): packet_registry_codegen.py --check -> ok packets=89 with generated header unchanged; test_dependency_graph_gate 7 tests OK; reference/control coverage exit 0; dependency_graph --attempt 4bc9c9 --gate -> only 9 pre-existing unrelated growth violations, all task headers at/under ratcheted maxima. Pinned isolated run 20261227_185514 on generation 1663 (game-g1663.dll sha256 05aafc90880a76b44ffb047c1aa83208800d7789359bb74499ec2b0cc6c8484b; server PID 1872, client PID 32776): both game.host.probe.started log generation 1663, no swap; join accepted/playable local_player_id=1; 104 snapshot apply rows, 9596 received, 21 missed, latest snapshot_tick 4643; two agent.snapshot rows model_loaded=true 6 parts; agent.move 1 0 60 applied_ticks=60 duration_ticks=60 at movement_simulation_tick 3598 with displacement. Server players_avg_ms over 107 windows median 1.7064 ms / p95 4.0769 ms / max 7.5011 ms; actual Hz median 45.41 and client FPS median 46.79 under concurrent host saturation (9 NPCs); raw sample, not clean matched performance baseline. Reports: docs/evidence/header-fanout/20261227_185514-{server-tick,frame}.md, 20261227_185514-runtime-proof.md, 20261227-canonical-fanout.md. Run stopped cleanly; PIDs exited. Changelog validated exit 0.

Data: {
  "collected_utc": "2026-12-27T18:59:41.973Z",
  "commit": "4e84b8ba980a697fd483ac3066a75c03533032d0",
  "dirty": true,
  "file_sha256": "a8b3d01e20d9ed3b06628a67c5e5f55c649eef5eea129bfbf98d9c724bd3a209",
  "path": "docs/evidence/header-fanout/20261227_185514-runtime-proof.md"
}

## User context

### 2026-12-27T19:07:07.929Z — opencode

<!-- user-context:ctx-e55aa44726f7 -->
Context: `ctx-e55aa44726f7`
Source reference: `ses_d4719c03dffeye5VMfnx6UvsL5:msg_2b8e63fbf001mcgj998DGwHkR2`

```text
Work in C:\mimita-v9 on the current checked-out branch.

GOAL

Create and execute ONE comprehensive master plan for minimizing
C++ header fanout across the entire repository.

I want ordinary gameplay changes to rebuild as close to
1 translation unit as possible.

Aim for zero unnecessary dependencies.

Research the entire dependency graph, identify the remaining
opportunities, write the durable plan, and then execute its safe
implementation batches autonomously.

Do not require me to keep requesting another plan after every batch.

READ FIRST

- AGENTS.md
- docs/ROUTER.md
- issue-25f5d7eea1d8 and its complete findings
- docs/architecture/headers/header-hygiene.md
- Latest header-fanout changelogs and evidence reports
- Relevant movement, networking, physics and architecture specs

PART 1 — BUILD THE COMPLETE INVENTORY

Use canonical compiler dependencies:

python devscripts/dependency_graph.py --attempt <attempt>

Verify the latest published generation and its exact object mapping.

For every project header, record:

- Actual affected translation units
- Direct includers
- Transitive dependencies
- Recent edit frequency
- Measured compilation cost
- Which symbols require the header
- Whether complete definitions are necessary
- Whether the dependency is removable
- Lowest justified achievable fanout
- Confidence and supporting evidence

Account for stale depfiles, duplicate cached objects and PCH.

Rank opportunities using actual rebuild cost and edit frequency.

PART 2 — TRACE EVERY REMAINING LARGE DEPENDENCY

Start with the latest reported residuals:

- player.h: 222
- collision-primitives.h: 198
- map-mesh-types.h: 148
- spring-state.h: 125
- world.h: 119
- movement-types.h: 92

Investigate the proposed Player ownership through:
- Npc::body
- MultiplayerContext remote actor maps

For each candidate, trace all include paths and actual symbol usage.

Determine the exact changes needed.

Consider:
- Removing unnecessary includes
- Forward declarations
- Moving implementation into existing .cpp files
- Narrow independent type headers
- Existing handles and ownership patterns
- Separating independently edited concepts
- Opaque state where performance and ownership justify it

Avoid simply moving high fanout into another header.

Check complete-type requirements, templates, inline functions,
copy/move behavior, lifetimes, networking, ABI and hot reload.

PART 3 — WRITE THE MASTER PLAN

Create one durable master plan document under docs/architecture/
or the repository's appropriate existing documentation location.

Link it from issue-25f5d7eea1d8.

The plan must include an inventory and ordered implementation batches.

For EVERY batch record:

1. Problem and measured baseline
2. Exact files and symbols
3. Exact proposed moves
4. Existing owners to reuse
5. Dependencies on previous batches
6. Predicted affected TU sets
7. Predicted remaining fanout
8. Runtime and compatibility risks
9. Tests and live proof required
10. Acceptance criteria
11. Rollback strategy
12. Status and evidence links

Separate:
- Safe include cleanup
- Type ownership splits
- Architectural changes requiring spec decisions
- Genuine unavoidable dependencies

Include a stopping condition for every remaining high-fanout header.

Do not set an arbitrary target that requires breaking useful shared types.

PART 4 — EXECUTE THE MASTER PLAN

Follow the batches in dependency order.

For each batch:

1. Check current ownership and shared edits.
2. Follow required spec-first and coordination rules.
3. Make the smallest justified changes.
4. Use the approved root dev-loop build workflow.
5. Measure canonical compiler dependencies.
6. Run relevant tests.
7. Run live proof for behavior-sensitive changes.
8. Update the plan with actual results.
9. Continue to the next safe batch.

Batch compatible changes to avoid unnecessary whole-DLL builds.

If a prediction is wrong, investigate and update the plan.

Do not stop after the first successful batch.

Escalate only decisions that genuinely require human authorization
or materially change gameplay, public contracts, or shared policy.

PART 5 — PROTECT PERFORMANCE AND CORRECTNESS

Preserve:
- Gameplay
- Network packet IDs and wire layouts
- Public contracts
- Copy/move semantics
- Ownership and lifetimes
- Hot reload
- Server tick performance
- Client frame performance

Measure hot-path performance when introducing handles or changing
Player, NPC, World, movement or collision ownership.

Avoid expensive indirection solely to reduce header counts.

Use existing runtime proof and focused tests.

PART 6 — FINAL DEPENDENCY AUDIT

After completing safe batches, regenerate the canonical graph.

For every remaining high-fanout header, classify it as:

- Removable dependency
- Further safe split available
- Architectural decision required
- Genuine shared contract
- Forced PCH dependency

For genuine floors, explain exactly which consumers require them.

Track the fanout of newly introduced headers.

Check that frequently edited implementation code does not require
large shared-header rebuilds.

Measure matched incremental builds for representative edits.

PART 7 — MAINTAIN THE PLAN

The master plan remains the single source of truth.

Update it after every batch with:
- Completed work
- Actual measurements
- Failed approaches
- Remaining work
- Next executable batch

If new opportunities are discovered, add them to the plan.

If context runs low, leave a durable continuation point according
to AGENTS.md so another agent can resume without repeating research.

BUILD AUTHORITY

Follow AGENTS.md.

Use only the shared root dev-loop for builds and tests.
Follow build notes, approval and edit coordination.

Preserve unrelated work and user-owned processes.

Update the existing issue and create the required validated changelog.

SUCCESS

- Every major remaining header has an evidence-backed classification.
- All safe, worthwhile reductions are implemented and verified.
- Private implementation headers ideally affect 1 TU.
- Common gameplay edits rebuild only the code genuinely needed.
- Shared types have the smallest justified dependency footprint.
- No fake reductions from renaming or relocating dependencies.
- Remaining expensive dependencies have documented reasons.
- Tests and required runtime proof pass.

Report the final before/after graph, actual rebuild measurements,
remaining architectural decisions and master-plan location.
```

## User context

### 2026-12-27T19:31:57.768Z — opencode

<!-- user-context:ctx-65055a813bc1 -->
Context: `ctx-65055a813bc1`
Source reference: `ses_d4719c03dffeye5VMfnx6UvsL5:msg_2b8fcf831001Ez4nbUB4gw5Lze`

```text
Proceed in Build mode.

Use your completed research as the master plan.

Write it to:
docs/architecture/headers/header-fanout-master-plan.md

Link it to issue-25f5d7eea1d8.

Execute batches 0–5 in the proposed order where safe.

Measure actual compiler dependencies after each batch.
Preserve behavior, ABI, networking and hot-reload correctness.

For batch 6+, follow the required spec and ownership decisions.
Do not force architectural changes solely to lower counts.

Continue automatically through all safe batches.
Update the master plan with measured results and remaining work.

Follow AGENTS.md and the existing root dev-loop build workflow.
```

## Agent suggestion

### 2026-12-27T19:36:37.715Z — header-fanout-master

Master plan and baseline inventory are recorded at docs/architecture/headers/header-fanout-master-plan.md and docs/evidence/header-fanout/20261227-master-inventory-baseline.md (generation 1664, attempt 737298, 716 sources/736 headers/0 stale). Plan covers batches 0-5 safe work and classifies all high-fanout headers; Player/NPC/MultiplayerContext ownership is deferred to a spec decision, not forced for counts.

## Agent discussion and suggestions

### 2026-12-27T19:38:51.798Z — header-fanout-master

Message: `msg-4f155650c0ea` (question)

Subject: Direct include needed in leased multiplayer-tick.cpp

Batch 1 header fanout removes network/local-gameplay-readiness.h from network/multiplayer-context.h. multiplayer-tick.cpp defines mpLocalGameplaySimulationReady and uses localGameplaySimulationReady, so it needs one direct include: #include "network/local-gameplay-readiness.h" after #include "network/multiplayer-context.h". I filed edit propose with the one-line patch and will apply it when your lease releases or you confirm; no other change is needed from me.

## Agent discussion and suggestions

### 2026-12-27T19:41:24.312Z — header-fanout-master

Message: `msg-467b0b529756` (message)

Subject: URGENT active build dedf81: multiplayer-tick.cpp missing local-gameplay-readiness include

Active build attempt game-dll-20261227T193957242499Z-dedf81 snapshots our batch1 change where network/multiplayer-context.h no longer includes network/local-gameplay-readiness.h. Current multiplayer-tick.cpp has no direct include, and line 1678 uses localGameplaySimulationReady. Please add #include "network/local-gameplay-readiness.h" after #include "network/multiplayer-context.h" immediately (edit propose proposal-af012739354c) or the build will fail on compile. I will restore the old include in multiplayer-context.h now as a stopgap unless you confirm the direct include is already in your next save.

## Attempt

### 2026-12-27T20:19:59.047Z — header-fanout-master

Source: build (build-request-63e03a680e1e:requested)
Hypothesis: Header fanout master plan batch 3: weapon interface isolation and narrow state headers
Result: unknown
Files: src/combat/pellet-limits.h, src/combat/weapon-physical-contact.h, src/combat/weapon-quick-hit-state.h, src/combat/weapon-spyknife-state.h, src/combat/pellet-pattern.h, src/combat/weapon-definition.h, src/combat/weapon-execution.h, src/combat/weapon-execution.cpp, src/combat/weapon-quick-hit.h, src/combat/weapon-spyknife.h, src/combat/weapon-system.h, src/combat/weapon-system.cpp, src/network/server.h
Build: build-request-63e03a680e1e generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-27T21:08:41.112Z — header-fanout-master

Source: build (build-request-74aaef7567d4:requested)
Hypothesis: Header fanout master plan batch 4: avatar movement cap and movement observation splits
Result: unknown
Files: src/entities/avatar-movement-cap.h, src/physics/movement/movement-player-observation.h, src/entities/avatar-rig.h, src/network/server.h, src/physics/movement/movement-types.h, src/physics/movement/player-movement-state.h
Build: build-request-74aaef7567d4 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-27T21:49:15.624Z — header-fanout-master

Source: build (build-request-3945d6508eb7:requested)
Hypothesis: Header fanout master plan batch 5 JSON forward declarations and Batch 4 revert
Result: unknown
Files: src/npc/npc-technique-tuning.h, src/entities/player-avatar-animations.h, src/npc/npc-movement-policy.h, src/npc/npc-navigation-settings.h, src/combat/weapon-melee-config.h, src/motion/motion-policy.h, src/gui/ui-scale.h, src/gui/ui-typography.h, src/npc/npc-movement-policy.cpp, src/npc/npc-navigation-settings.cpp, src/combat/weapon-melee-config.cpp, src/motion/motion-policy.cpp, src/gui/ui-scale.cpp, src/gui/ui-typography.cpp, src/main-init.cpp, src/main-systems.cpp, src/combat/weapon-viewmodel.cpp, src/engine/engine-tick-render.cpp, src/engine/engine-tick-ui.cpp, src/entities/aim-commands.cpp, src/entities/player-animation.cpp, src/entities/player-render.cpp, src/entities/player.cpp, src/game/game-cli.cpp, src/gui/ui-system-buttons.cpp, src/gui/ui-system-render.cpp, src/luau/luau-app-ui.cpp, src/network/multiplayer-interpolation.cpp, src/network/server-attack.cpp, src/network/server-gamemode.cpp, src/network/server-npcs.cpp, src/network/server-packet-handlers.cpp, src/network/server-physical-contact-actors.cpp, src/network/server-players.cpp, src/network/server-projectiles.cpp, src/npc/npc-navigator.cpp, src/npc/npc.cpp, src/sim/simulate-tick.cpp, src/entities/avatar-rig.h, src/physics/movement/movement-types.h, src/physics/movement/player-movement-state.h, src/network/server.h, config/hot-reload/packet-ledger.json
Build: build-request-3945d6508eb7 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-27T22:20:50.473Z — header-fanout-master

Completed master plan batches 0-5 where safe. Final generation 1672 attempt game-dll-20261227T214926989691Z-935647 (716 sources/740 headers/0 stale): chunk-size 117->1; debug-visuals 134->70; input-frame 147->86; local-gameplay-readiness 89->2; game-transport 139->98; simulation-constants 80->22; weapon-definition 161->119; actor-body 92->83; pellet-pattern 86->5; weapon-execution 83->19; quick-hit/spyknife 90->2 with new state headers 90, pellet-limits 22, physical-contact 83. Batch 2 deferred for resident hot-reload safety; Batch 4 avatar-cap/observation split measured 117/92-TU replacement headers and was reverted. Plan: docs/architecture/headers/header-fanout-master-plan.md; results: docs/evidence/header-fanout/20261227-master-plan-results.md; runtime proof run 20261227_221727 pinned gen1672 join accepted/playable, 0 missed snapshots, move 60 ticks, model_loaded=true 6 parts; packet ok packets=89; dependency gate tests 7 pass; reference/control coverage 31/31. Changelog docs/changelog/2026-12-27/20261227_2225-header-fanout-master-plan.md validated.

## User context

### 2026-12-28T02:55:41.674Z — opencode

<!-- user-context:ctx-2682f53f82a9 -->
Context: `ctx-2682f53f82a9`
Source reference: `ses_d45702044ffe5nk6WoHfQxXv1Z:msg_2ba933b2700126ucDF07n2zZID`

```text
Work in C:\mimita-v9 on the current checked-out branch.

GOAL

Get C++ header fanout as close to zero unnecessary dependencies
as reasonably possible while preserving gameplay performance.

We have completed the initial master plan. Continue from its
architectural backlog.

I want ordinary gameplay edits to rebuild one or very few files.
Investigate deeper ownership changes where they can meaningfully
reduce rebuilds.

READ FIRST

- AGENTS.md
- docs/ROUTER.md
- docs/architecture/headers/header-fanout-master-plan.md
- docs/architecture/headers/header-hygiene.md
- issue-25f5d7eea1d8
- docs/evidence/header-fanout/20261227-master-plan-results.md
- Relevant architecture, networking, movement and hot-reload specs

PHASE 1 — DEEP ARCHITECTURAL INVESTIGATION

Investigate these remaining candidates:

1. Player / NPC ownership
   - player.h: 222 TUs
   - npc.h and NPC subheaders: 95–98 TUs
   - Npc::body
   - Determine whether NPCs genuinely need full Player ownership.
   - Investigate existing shared actor/state owners before
     introducing any new abstraction.

2. Multiplayer / server ownership
   - multiplayer-context.h: 89 TUs
   - server.h: 72 TUs
   - Trace resident objects, remote actor maps, cold state,
     serialization and DLL-generation boundaries.
   - Previous work deferred opaque ownership because
     MultiplayerContext crosses hot-reload boundaries.
   - Determine whether a safe design exists that respects this.

3. Physics configuration
   - physics/config.h: 117 TUs
   - Trace each constant and actual consumer.
   - Separate independently edited tuning concepts if doing so
     reduces real rebuild sets.
   - Preserve hot-path constant evaluation.

4. Logging
   - structured-log.h: 245 TUs
   - debug-log.h: 248 TUs
   - Investigate nlohmann JSON parsing and resident ABI costs.
   - Determine whether cold JSON work can move behind existing
     logging boundaries.
   - Preserve resident ABI, logging behavior and useful diagnostics.

5. Map and effects configuration
   - map-config.h
   - effect-part.h
   - Find independently edited concepts with genuinely separate
     consumers.

6. Remaining structural floors
   - collision-primitives.h: 198 TUs
   - map-mesh-types.h: 148 TUs
   - world.h: 119 TUs
   - spring-state.h: 125 TUs
   - movement-types.h: 92 TUs

   Recheck previous conclusions only where new evidence or a
   worthwhile ownership change makes another reduction possible.

PHASE 2 — PROVE WHICH CHANGES ARE WORTH DOING

For each candidate:

- Use canonical published-attempt compiler depfiles.
- Trace exact symbols, include paths and actual readers/writers.
- Identify complete-type and by-value requirements.
- Check existing owners and reuse opportunities.
- Measure edit frequency from available history/build records.
- Estimate affected TU sets before and after.
- Track the new owner's fanout too.
- Estimate compile work saved using actual TU timings.
- Evaluate runtime cost, allocations, cache locality, copy/move
  semantics, lifetime, ABI and hot reload.
- Explain alternatives and rejected approaches.

Be especially careful with Player, NPC, networking and
server tick hot paths.

Avoid expensive indirection just to make the fanout table look good.

PHASE 3 — UPDATE THE EXISTING MASTER PLAN

Extend header-fanout-master-plan.md with the next ordered batches.

For each batch include:
- Exact files and symbols.
- Proposed ownership and include changes.
- Existing owners to reuse.
- Predicted fanout reduction.
- Expected rebuild benefit.
- Runtime and compatibility risks.
- Required spec decisions.
- Acceptance tests and rollback.
- Dependencies on earlier batches.

Classify each candidate as:
- Implement safely.
- Needs spec-first architectural work.
- Needs a genuine human/product decision.
- Keep as a justified dependency floor.

Do not create a competing master plan.

PHASE 4 — IMPLEMENT THE WORTHWHILE SAFE BATCHES

Continue autonomously through justified changes.

Prefer:
1. Removing unnecessary includes.
2. Moving implementation into existing .cpp files.
3. Narrow independent contracts.
4. Reusing existing state owners.
5. Opaque handles only where ownership and measured benefit
   justify them.

Follow the repository's spec-first process for architectural changes.

Do not stop after one successful batch if other safe, worthwhile
batches remain.

Escalate only actual product, public-contract, ABI or shared-policy
decisions requiring authorization.

PHASE 5 — VERIFY

Use the approved root dev-loop workflow.

For each batch measure:
- Canonical before/after affected TU counts.
- New-header fanout.
- Actual compiled/skipped TUs.
- Matched incremental rebuild time where practical.
- Runtime performance for hot-path changes.
- Relevant tests and live runtime evidence.

For NPC, Player, World or networking changes, verify:
- Join and snapshots.
- NPC/player movement.
- Copy/move and reset behavior.
- Hot-reload ownership/lifetimes.
- Server tick and client frame cost.

Preserve packet IDs, wire layouts and public contracts.

PHASE 6 — FINISH WITH A REAL STOPPING POINT

Regenerate the canonical header inventory.

For every remaining high-fanout header, document:
- Current affected TUs.
- Why those TUs still need it.
- Whether further reduction is practical.
- What architectural decision would be needed otherwise.

Identify which common gameplay edits now rebuild only one or a few
translation units.

Do not keep splitting genuine shared contracts when the work merely
moves fanout into another header.

Update issue-25f5d7eea1d8, the master plan, relevant specs and the
validated changelog.

BUILD SAFETY

Follow AGENTS.md coordination, build notes and approval gates.
Use only the existing root dev-loop for builds and test runs.
Preserve other agents' edits and user-owned processes.

FINAL REPORT

Show:
1. What changed.
2. Before/after fanout.
3. Actual rebuild timing improvements.
4. Runtime performance evidence.
5. Remaining unavoidable dependencies.
6. Any decisions that genuinely require my input.

Success means the smallest justified dependency footprint,
with gameplay performance and correctness preserved.
```

## User context

### 2026-12-28T02:56:01.603Z — opencode

<!-- user-context:ctx-e8553c8e9c5d -->
Context: `ctx-e8553c8e9c5d`
Source reference: `ses_d4719c03dffeye5VMfnx6UvsL5:msg_2ba9387a8001YGRz9DRUmmws7m`

```text
Work in C:\mimita-v9 on the current checked-out branch.

GOAL

Get C++ header fanout as close to zero unnecessary dependencies
as reasonably possible while preserving gameplay performance.

We have completed the initial master plan. Continue from its
architectural backlog.

I want ordinary gameplay edits to rebuild one or very few files.
Investigate deeper ownership changes where they can meaningfully
reduce rebuilds.

READ FIRST

- AGENTS.md
- docs/ROUTER.md
- docs/architecture/headers/header-fanout-master-plan.md
- docs/architecture/headers/header-hygiene.md
- issue-25f5d7eea1d8
- docs/evidence/header-fanout/20261227-master-plan-results.md
- Relevant architecture, networking, movement and hot-reload specs

PHASE 1 — DEEP ARCHITECTURAL INVESTIGATION

Investigate these remaining candidates:

1. Player / NPC ownership
   - player.h: 222 TUs
   - npc.h and NPC subheaders: 95–98 TUs
   - Npc::body
   - Determine whether NPCs genuinely need full Player ownership.
   - Investigate existing shared actor/state owners before
     introducing any new abstraction.

2. Multiplayer / server ownership
   - multiplayer-context.h: 89 TUs
   - server.h: 72 TUs
   - Trace resident objects, remote actor maps, cold state,
     serialization and DLL-generation boundaries.
   - Previous work deferred opaque ownership because
     MultiplayerContext crosses hot-reload boundaries.
   - Determine whether a safe design exists that respects this.

3. Physics configuration
   - physics/config.h: 117 TUs
   - Trace each constant and actual consumer.
   - Separate independently edited tuning concepts if doing so
     reduces real rebuild sets.
   - Preserve hot-path constant evaluation.

4. Logging
   - structured-log.h: 245 TUs
   - debug-log.h: 248 TUs
   - Investigate nlohmann JSON parsing and resident ABI costs.
   - Determine whether cold JSON work can move behind existing
     logging boundaries.
   - Preserve resident ABI, logging behavior and useful diagnostics.

5. Map and effects configuration
   - map-config.h
   - effect-part.h
   - Find independently edited concepts with genuinely separate
     consumers.

6. Remaining structural floors
   - collision-primitives.h: 198 TUs
   - map-mesh-types.h: 148 TUs
   - world.h: 119 TUs
   - spring-state.h: 125 TUs
   - movement-types.h: 92 TUs

   Recheck previous conclusions only where new evidence or a
   worthwhile ownership change makes another reduction possible.

PHASE 2 — PROVE WHICH CHANGES ARE WORTH DOING

For each candidate:

- Use canonical published-attempt compiler depfiles.
- Trace exact symbols, include paths and actual readers/writers.
- Identify complete-type and by-value requirements.
- Check existing owners and reuse opportunities.
- Measure edit frequency from available history/build records.
- Estimate affected TU sets before and after.
- Track the new owner's fanout too.
- Estimate compile work saved using actual TU timings.
- Evaluate runtime cost, allocations, cache locality, copy/move
  semantics, lifetime, ABI and hot reload.
- Explain alternatives and rejected approaches.

Be especially careful with Player, NPC, networking and
server tick hot paths.

Avoid expensive indirection just to make the fanout table look good.

PHASE 3 — UPDATE THE EXISTING MASTER PLAN

Extend header-fanout-master-plan.md with the next ordered batches.

For each batch include:
- Exact files and symbols.
- Proposed ownership and include changes.
- Existing owners to reuse.
- Predicted fanout reduction.
- Expected rebuild benefit.
- Runtime and compatibility risks.
- Required spec decisions.
- Acceptance tests and rollback.
- Dependencies on earlier batches.

Classify each candidate as:
- Implement safely.
- Needs spec-first architectural work.
- Needs a genuine human/product decision.
- Keep as a justified dependency floor.

Do not create a competing master plan.

PHASE 4 — IMPLEMENT THE WORTHWHILE SAFE BATCHES

Continue autonomously through justified changes.

Prefer:
1. Removing unnecessary includes.
2. Moving implementation into existing .cpp files.
3. Narrow independent contracts.
4. Reusing existing state owners.
5. Opaque handles only where ownership and measured benefit
   justify them.

Follow the repository's spec-first process for architectural changes.

Do not stop after one successful batch if other safe, worthwhile
batches remain.

Escalate only actual product, public-contract, ABI or shared-policy
decisions requiring authorization.

PHASE 5 — VERIFY

Use the approved root dev-loop workflow.

For each batch measure:
- Canonical before/after affected TU counts.
- New-header fanout.
- Actual compiled/skipped TUs.
- Matched incremental rebuild time where practical.
- Runtime performance for hot-path changes.
- Relevant tests and live runtime evidence.

For NPC, Player, World or networking changes, verify:
- Join and snapshots.
- NPC/player movement.
- Copy/move and reset behavior.
- Hot-reload ownership/lifetimes.
- Server tick and client frame cost.

Preserve packet IDs, wire layouts and public contracts.

PHASE 6 — FINISH WITH A REAL STOPPING POINT

Regenerate the canonical header inventory.

For every remaining high-fanout header, document:
- Current affected TUs.
- Why those TUs still need it.
- Whether further reduction is practical.
- What architectural decision would be needed otherwise.

Identify which common gameplay edits now rebuild only one or a few
translation units.

Do not keep splitting genuine shared contracts when the work merely
moves fanout into another header.

Update issue-25f5d7eea1d8, the master plan, relevant specs and the
validated changelog.

BUILD SAFETY

Follow AGENTS.md coordination, build notes and approval gates.
Use only the existing root dev-loop for builds and test runs.
Preserve other agents' edits and user-owned processes.

FINAL REPORT

Show:
1. What changed.
2. Before/after fanout.
3. Actual rebuild timing improvements.
4. Runtime performance evidence.
5. Remaining unavoidable dependencies.
6. Any decisions that genuinely require my input.

Success means the smallest justified dependency footprint,
with gameplay performance and correctness preserved.
```

## User context

### 2026-12-28T03:19:46.756Z — opencode

<!-- user-context:ctx-92c65346b066 -->
Context: `ctx-92c65346b066`
Source reference: `ses_d4719c03dffeye5VMfnx6UvsL5:msg_2baa94479001gzhnvTajskF5L6`

```text
Switch to implementation mode.

Execute Batches 6, 7 and 8 from your completed research plan.

First update the existing master plan:
docs/architecture/headers/header-fanout-master-plan.md

Then implement the batches in order:
1. Remove verified unused includes.
2. Split physics configuration by independent concepts.
3. Split server.h into narrow ownership headers.

Verify actual compiler dependency counts after each batch.
Track new headers so fanout isn't simply relocated.

Follow AGENTS.md, build approval and root dev-loop rules.
Preserve gameplay, ABI, networking and hot reload.

Leave Batch 9 deferred until the cold-ABI decision is authorized.
Leave genuine shared dependency floors documented.

Update the master plan and issue-25f5d7eea1d8 with results.
Continue through all safe batches without asking for routine decisions.
```

## Attempt

### 2026-12-28T03:24:24.713Z — header-fanout-b6-8

Source: build (build-request-6893e416fbfb:requested)
Hypothesis: Header fanout batch 6: verified unused include pruning
Result: unknown
Files: src/actor/player-ai.cpp, src/auth/auth-system.cpp, src/camera/camera-commands.cpp, src/combat/death-system-bodies.cpp, src/combat/melee-client.cpp, src/combat/revolver-system.cpp, src/combat/weapon-fire-raycast.cpp, src/combat/weapon-godball-physics.cpp, src/combat/weapon-grenade-launcher.cpp, src/combat/weapon-quick-hit.cpp, src/combat/weapon-rocket-launcher.cpp, src/combat/weapon-spyknife.cpp, src/combat/weapon-system.cpp, src/combat/weapon-viewmodel.cpp, src/debug/debug-diag-commands.cpp, src/debug/debug-diag.cpp, src/debug/debug-visuals-lines.cpp, src/debug/debug-visuals.cpp, src/debug/entity-visibility.cpp, src/devtools/dev-teleport.cpp, src/duel/duel-queue.cpp, src/effects/effect-part-blood.cpp, src/effects/effect-part-debris.cpp, src/effects/effect-part-particles.cpp, src/effects/hitfx-commands.cpp, src/engine/engine-tick-net.cpp, src/engine/engine-tick-render.cpp, src/engine/engine-tick-setup.cpp, src/engine/engine-tick-ui-hud.cpp, src/engine/engine-tick-ui-replay-hud.cpp, src/engine/engine-tick.cpp, src/entities/player-render.cpp, src/game/game-cli.cpp, src/game/main-menu-command-module.cpp, src/game/server-command-dispatch-module.cpp, src/game/server-policy-module.cpp, src/game/transport-session-bridge-module.cpp, src/gamemode/disaster-primitives.cpp, src/gui/gui-main.cpp, src/gui/menus/online-menu.cpp, src/input/input-poll.cpp, src/killfeed/killfeed.cpp, src/luau/luau-script-host.cpp, src/map/map-authored-geometry.cpp, src/map/map-static-union.cpp, src/map/map_loader.cpp, src/mapeditor/map-editor-commands.cpp, src/mapeditor/map-editor.cpp, src/network/community-match-client.cpp, src/network/confirmed-damage-presentation.cpp, src/network/multiplayer-interpolation.cpp, src/network/multiplayer-projectiles.cpp, src/network/multiplayer-shots.cpp, src/network/multiplayer-tick.cpp, src/network/server-body-template.cpp, src/network/server.cpp, src/network/vehicle-networking.cpp, src/npc/npc-combat.cpp, src/npc/npc-nav-graph.cpp, src/npc/npc-navigation.cpp, src/npc/npc-navigator.cpp, src/physics/physics-mini.cpp, src/pobjects/persistent-physics.cpp, src/render/render-player.cpp, src/render/render-world-mesh.cpp, src/render/render-world-shadow.cpp, src/render/render-world-sky.cpp, src/render/render-world.cpp, src/replay/replay-editor-commands.cpp, src/replay/replay-export.cpp, src/replay/replay-frame-provider.cpp, src/replay/replay-player-load.cpp, src/replay/replay-player.cpp, src/replay/replay-world.cpp, src/shadow/shadow-commands.cpp, src/terminal/auth-commands.cpp, src/terminal/crate-commands.cpp, src/terminal/duel-commands.cpp, src/terminal/map-entity-commands.cpp, src/terminal/network-commands.cpp, src/terminal/npc-commands.cpp, src/terminal/replay-commands.cpp, src/terminal/vip-commands.cpp, src/terminal/weapon-bench-commands.cpp, src/terminal/weapon-commands.cpp, src/vehicles/rocketsim-backend.cpp, src/vehicles/vehicle-system.cpp, src/world/streamed-world-layer.cpp, src/world/world.cpp, config/hot-reload/packet-ledger.json
Build: build-request-6893e416fbfb generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-28T03:29:05.673Z — header-fanout-b6-8

Source: build (build-request-9f26fb0ef611:requested)
Hypothesis: Header fanout batch 6 retry: verified unused include pruning after playerPtr include repair
Result: unknown
Files: src/actor/player-ai.cpp, src/auth/auth-system.cpp, src/camera/camera-commands.cpp, src/combat/death-system-bodies.cpp, src/combat/melee-client.cpp, src/combat/revolver-system.cpp, src/combat/weapon-fire-raycast.cpp, src/combat/weapon-godball-physics.cpp, src/combat/weapon-grenade-launcher.cpp, src/combat/weapon-quick-hit.cpp, src/combat/weapon-rocket-launcher.cpp, src/combat/weapon-spyknife.cpp, src/combat/weapon-system.cpp, src/combat/weapon-viewmodel.cpp, src/debug/debug-diag-commands.cpp, src/debug/debug-diag.cpp, src/debug/debug-visuals-lines.cpp, src/debug/debug-visuals.cpp, src/debug/entity-visibility.cpp, src/devtools/dev-teleport.cpp, src/duel/duel-queue.cpp, src/effects/effect-part-blood.cpp, src/effects/effect-part-debris.cpp, src/effects/effect-part-particles.cpp, src/effects/hitfx-commands.cpp, src/engine/engine-tick-net.cpp, src/engine/engine-tick-render.cpp, src/engine/engine-tick-setup.cpp, src/engine/engine-tick-ui-hud.cpp, src/engine/engine-tick-ui-replay-hud.cpp, src/engine/engine-tick.cpp, src/entities/player-render.cpp, src/game/game-cli.cpp, src/game/main-menu-command-module.cpp, src/game/server-command-dispatch-module.cpp, src/game/server-policy-module.cpp, src/game/transport-session-bridge-module.cpp, src/gamemode/disaster-primitives.cpp, src/gui/gui-main.cpp, src/gui/menus/online-menu.cpp, src/input/input-poll.cpp, src/killfeed/killfeed.cpp, src/luau/luau-script-host.cpp, src/map/map-authored-geometry.cpp, src/map/map-static-union.cpp, src/map/map_loader.cpp, src/mapeditor/map-editor-commands.cpp, src/mapeditor/map-editor.cpp, src/network/community-match-client.cpp, src/network/confirmed-damage-presentation.cpp, src/network/multiplayer-interpolation.cpp, src/network/multiplayer-projectiles.cpp, src/network/multiplayer-shots.cpp, src/network/multiplayer-tick.cpp, src/network/server-body-template.cpp, src/network/server.cpp, src/network/vehicle-networking.cpp, src/npc/npc-combat.cpp, src/npc/npc-nav-graph.cpp, src/npc/npc-navigation.cpp, src/npc/npc-navigator.cpp, src/physics/physics-mini.cpp, src/pobjects/persistent-physics.cpp, src/render/render-player.cpp, src/render/render-world-mesh.cpp, src/render/render-world-shadow.cpp, src/render/render-world-sky.cpp, src/render/render-world.cpp, src/replay/replay-editor-commands.cpp, src/replay/replay-export.cpp, src/replay/replay-frame-provider.cpp, src/replay/replay-player-load.cpp, src/replay/replay-player.cpp, src/replay/replay-world.cpp, src/shadow/shadow-commands.cpp, src/terminal/auth-commands.cpp, src/terminal/crate-commands.cpp, src/terminal/duel-commands.cpp, src/terminal/map-entity-commands.cpp, src/terminal/network-commands.cpp, src/terminal/npc-commands.cpp, src/terminal/replay-commands.cpp, src/terminal/vip-commands.cpp, src/terminal/weapon-bench-commands.cpp, src/terminal/weapon-commands.cpp, src/vehicles/rocketsim-backend.cpp, src/vehicles/vehicle-system.cpp, src/world/streamed-world-layer.cpp, src/world/world.cpp, config/hot-reload/packet-ledger.json
Build: build-request-9f26fb0ef611 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-28T03:33:15.283Z — header-fanout-b6-8

Source: build (build-request-a8715bced090:requested)
Hypothesis: Header fanout batch 6 retry 2: unused include pruning after NpcSystem macro include repair
Result: unknown
Files: src/actor/player-ai.cpp, src/auth/auth-system.cpp, src/camera/camera-commands.cpp, src/combat/death-system-bodies.cpp, src/combat/melee-client.cpp, src/combat/revolver-system.cpp, src/combat/weapon-fire-raycast.cpp, src/combat/weapon-godball-physics.cpp, src/combat/weapon-grenade-launcher.cpp, src/combat/weapon-quick-hit.cpp, src/combat/weapon-rocket-launcher.cpp, src/combat/weapon-spyknife.cpp, src/combat/weapon-system.cpp, src/combat/weapon-viewmodel.cpp, src/debug/debug-diag-commands.cpp, src/debug/debug-diag.cpp, src/debug/debug-visuals-lines.cpp, src/debug/debug-visuals.cpp, src/debug/entity-visibility.cpp, src/devtools/dev-teleport.cpp, src/duel/duel-queue.cpp, src/effects/effect-part-blood.cpp, src/effects/effect-part-debris.cpp, src/effects/effect-part-particles.cpp, src/effects/hitfx-commands.cpp, src/engine/engine-tick-net.cpp, src/engine/engine-tick-render.cpp, src/engine/engine-tick-setup.cpp, src/engine/engine-tick-ui-hud.cpp, src/engine/engine-tick-ui-replay-hud.cpp, src/engine/engine-tick.cpp, src/entities/player-render.cpp, src/game/game-cli.cpp, src/game/main-menu-command-module.cpp, src/game/server-command-dispatch-module.cpp, src/game/server-policy-module.cpp, src/game/transport-session-bridge-module.cpp, src/gamemode/disaster-primitives.cpp, src/gui/gui-main.cpp, src/gui/menus/online-menu.cpp, src/input/input-poll.cpp, src/killfeed/killfeed.cpp, src/luau/luau-script-host.cpp, src/map/map-authored-geometry.cpp, src/map/map-static-union.cpp, src/map/map_loader.cpp, src/mapeditor/map-editor-commands.cpp, src/mapeditor/map-editor.cpp, src/network/community-match-client.cpp, src/network/confirmed-damage-presentation.cpp, src/network/multiplayer-interpolation.cpp, src/network/multiplayer-projectiles.cpp, src/network/multiplayer-shots.cpp, src/network/multiplayer-tick.cpp, src/network/server-body-template.cpp, src/network/server.cpp, src/network/vehicle-networking.cpp, src/npc/npc-combat.cpp, src/npc/npc-nav-graph.cpp, src/npc/npc-navigation.cpp, src/npc/npc-navigator.cpp, src/physics/physics-mini.cpp, src/pobjects/persistent-physics.cpp, src/render/render-player.cpp, src/render/render-world-mesh.cpp, src/render/render-world-shadow.cpp, src/render/render-world-sky.cpp, src/render/render-world.cpp, src/replay/replay-editor-commands.cpp, src/replay/replay-export.cpp, src/replay/replay-frame-provider.cpp, src/replay/replay-player-load.cpp, src/replay/replay-player.cpp, src/replay/replay-world.cpp, src/shadow/shadow-commands.cpp, src/terminal/auth-commands.cpp, src/terminal/crate-commands.cpp, src/terminal/duel-commands.cpp, src/terminal/map-entity-commands.cpp, src/terminal/network-commands.cpp, src/terminal/npc-commands.cpp, src/terminal/replay-commands.cpp, src/terminal/vip-commands.cpp, src/terminal/weapon-bench-commands.cpp, src/terminal/weapon-commands.cpp, src/vehicles/rocketsim-backend.cpp, src/vehicles/vehicle-system.cpp, src/world/streamed-world-layer.cpp, src/world/world.cpp, config/hot-reload/packet-ledger.json
Build: build-request-a8715bced090 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-28T03:49:03.031Z — header-fanout-b6-8

Source: build (build-request-3b9490f797a3:requested)
Hypothesis: Header fanout batch 6 retry 3: unused include pruning after replay unique_ptr include repair
Result: unknown
Files: src/actor/player-ai.cpp, src/auth/auth-system.cpp, src/camera/camera-commands.cpp, src/combat/death-system-bodies.cpp, src/combat/melee-client.cpp, src/combat/revolver-system.cpp, src/combat/weapon-fire-raycast.cpp, src/combat/weapon-godball-physics.cpp, src/combat/weapon-grenade-launcher.cpp, src/combat/weapon-quick-hit.cpp, src/combat/weapon-rocket-launcher.cpp, src/combat/weapon-spyknife.cpp, src/combat/weapon-system.cpp, src/combat/weapon-viewmodel.cpp, src/debug/debug-diag-commands.cpp, src/debug/debug-diag.cpp, src/debug/debug-visuals-lines.cpp, src/debug/debug-visuals.cpp, src/debug/entity-visibility.cpp, src/devtools/dev-teleport.cpp, src/duel/duel-queue.cpp, src/effects/effect-part-blood.cpp, src/effects/effect-part-debris.cpp, src/effects/effect-part-particles.cpp, src/effects/hitfx-commands.cpp, src/engine/engine-tick-net.cpp, src/engine/engine-tick-render.cpp, src/engine/engine-tick-setup.cpp, src/engine/engine-tick-ui-hud.cpp, src/engine/engine-tick-ui-replay-hud.cpp, src/engine/engine-tick.cpp, src/entities/player-render.cpp, src/game/game-cli.cpp, src/game/main-menu-command-module.cpp, src/game/server-command-dispatch-module.cpp, src/game/server-policy-module.cpp, src/game/transport-session-bridge-module.cpp, src/gamemode/disaster-primitives.cpp, src/gui/gui-main.cpp, src/gui/menus/online-menu.cpp, src/input/input-poll.cpp, src/killfeed/killfeed.cpp, src/luau/luau-script-host.cpp, src/map/map-authored-geometry.cpp, src/map/map-static-union.cpp, src/map/map_loader.cpp, src/mapeditor/map-editor-commands.cpp, src/mapeditor/map-editor.cpp, src/network/community-match-client.cpp, src/network/confirmed-damage-presentation.cpp, src/network/multiplayer-interpolation.cpp, src/network/multiplayer-projectiles.cpp, src/network/multiplayer-shots.cpp, src/network/multiplayer-tick.cpp, src/network/server-body-template.cpp, src/network/server.cpp, src/network/vehicle-networking.cpp, src/npc/npc-combat.cpp, src/npc/npc-nav-graph.cpp, src/npc/npc-navigation.cpp, src/npc/npc-navigator.cpp, src/physics/physics-mini.cpp, src/pobjects/persistent-physics.cpp, src/render/render-player.cpp, src/render/render-world-mesh.cpp, src/render/render-world-shadow.cpp, src/render/render-world-sky.cpp, src/render/render-world.cpp, src/replay/replay-editor-commands.cpp, src/replay/replay-export.cpp, src/replay/replay-frame-provider.cpp, src/replay/replay-player-load.cpp, src/replay/replay-player.cpp, src/replay/replay-world.cpp, src/shadow/shadow-commands.cpp, src/terminal/auth-commands.cpp, src/terminal/crate-commands.cpp, src/terminal/duel-commands.cpp, src/terminal/map-entity-commands.cpp, src/terminal/network-commands.cpp, src/terminal/npc-commands.cpp, src/terminal/replay-commands.cpp, src/terminal/vip-commands.cpp, src/terminal/weapon-bench-commands.cpp, src/terminal/weapon-commands.cpp, src/vehicles/rocketsim-backend.cpp, src/vehicles/vehicle-system.cpp, src/world/streamed-world-layer.cpp, src/world/world.cpp, config/hot-reload/packet-ledger.json
Build: build-request-3b9490f797a3 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-28T03:52:32.133Z — header-fanout-b6-8

Source: build (build-request-4fcd76b85744:requested)
Hypothesis: Header fanout batch 6 retry 4: unused include pruning with direct Player/World consumer repair
Result: unknown
Files: src/actor/player-ai.cpp, src/auth/auth-system.cpp, src/camera/camera-commands.cpp, src/combat/death-system-bodies.cpp, src/combat/melee-client.cpp, src/combat/revolver-system.cpp, src/combat/weapon-fire-raycast.cpp, src/combat/weapon-godball-physics.cpp, src/combat/weapon-grenade-launcher.cpp, src/combat/weapon-quick-hit.cpp, src/combat/weapon-rocket-launcher.cpp, src/combat/weapon-spyknife.cpp, src/combat/weapon-system.cpp, src/combat/weapon-viewmodel.cpp, src/debug/debug-diag-commands.cpp, src/debug/debug-diag.cpp, src/debug/debug-visuals-lines.cpp, src/debug/debug-visuals.cpp, src/debug/entity-visibility.cpp, src/devtools/dev-teleport.cpp, src/duel/duel-queue.cpp, src/effects/effect-part-blood.cpp, src/effects/effect-part-debris.cpp, src/effects/effect-part-particles.cpp, src/effects/hitfx-commands.cpp, src/engine/engine-tick-net.cpp, src/engine/engine-tick-render.cpp, src/engine/engine-tick-setup.cpp, src/engine/engine-tick-ui-hud.cpp, src/engine/engine-tick-ui-replay-hud.cpp, src/engine/engine-tick.cpp, src/entities/player-render.cpp, src/game/game-cli.cpp, src/game/main-menu-command-module.cpp, src/game/server-command-dispatch-module.cpp, src/game/server-policy-module.cpp, src/game/transport-session-bridge-module.cpp, src/gamemode/disaster-primitives.cpp, src/gui/gui-main.cpp, src/gui/menus/online-menu.cpp, src/input/input-poll.cpp, src/killfeed/killfeed.cpp, src/luau/luau-script-host.cpp, src/map/map-authored-geometry.cpp, src/map/map-static-union.cpp, src/map/map_loader.cpp, src/mapeditor/map-editor-commands.cpp, src/mapeditor/map-editor.cpp, src/network/community-match-client.cpp, src/network/confirmed-damage-presentation.cpp, src/network/multiplayer-interpolation.cpp, src/network/multiplayer-projectiles.cpp, src/network/multiplayer-shots.cpp, src/network/multiplayer-tick.cpp, src/network/server-body-template.cpp, src/network/server.cpp, src/network/vehicle-networking.cpp, src/npc/npc-combat.cpp, src/npc/npc-nav-graph.cpp, src/npc/npc-navigation.cpp, src/npc/npc-navigator.cpp, src/physics/physics-mini.cpp, src/pobjects/persistent-physics.cpp, src/render/render-player.cpp, src/render/render-world-mesh.cpp, src/render/render-world-shadow.cpp, src/render/render-world-sky.cpp, src/render/render-world.cpp, src/replay/replay-editor-commands.cpp, src/replay/replay-export.cpp, src/replay/replay-frame-provider.cpp, src/replay/replay-player-load.cpp, src/replay/replay-player.cpp, src/replay/replay-world.cpp, src/shadow/shadow-commands.cpp, src/terminal/auth-commands.cpp, src/terminal/crate-commands.cpp, src/terminal/duel-commands.cpp, src/terminal/map-entity-commands.cpp, src/terminal/network-commands.cpp, src/terminal/npc-commands.cpp, src/terminal/replay-commands.cpp, src/terminal/vip-commands.cpp, src/terminal/weapon-bench-commands.cpp, src/terminal/weapon-commands.cpp, src/vehicles/rocketsim-backend.cpp, src/vehicles/vehicle-system.cpp, src/world/streamed-world-layer.cpp, src/world/world.cpp, config/hot-reload/packet-ledger.json
Build: build-request-4fcd76b85744 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-28T03:55:54.513Z — header-fanout-b6-8

Source: build (build-request-3fcda5d1a6ff:requested)
Hypothesis: Header fanout batch 6 retry 5: unused include pruning after transport bridge NpcSystem destructor repair
Result: unknown
Files: src/actor/player-ai.cpp, src/auth/auth-system.cpp, src/camera/camera-commands.cpp, src/combat/death-system-bodies.cpp, src/combat/melee-client.cpp, src/combat/revolver-system.cpp, src/combat/weapon-fire-raycast.cpp, src/combat/weapon-godball-physics.cpp, src/combat/weapon-grenade-launcher.cpp, src/combat/weapon-quick-hit.cpp, src/combat/weapon-rocket-launcher.cpp, src/combat/weapon-spyknife.cpp, src/combat/weapon-system.cpp, src/combat/weapon-viewmodel.cpp, src/debug/debug-diag-commands.cpp, src/debug/debug-diag.cpp, src/debug/debug-visuals-lines.cpp, src/debug/debug-visuals.cpp, src/debug/entity-visibility.cpp, src/devtools/dev-teleport.cpp, src/duel/duel-queue.cpp, src/effects/effect-part-blood.cpp, src/effects/effect-part-debris.cpp, src/effects/effect-part-particles.cpp, src/effects/hitfx-commands.cpp, src/engine/engine-tick-net.cpp, src/engine/engine-tick-render.cpp, src/engine/engine-tick-setup.cpp, src/engine/engine-tick-ui-hud.cpp, src/engine/engine-tick-ui-replay-hud.cpp, src/engine/engine-tick.cpp, src/entities/player-render.cpp, src/game/game-cli.cpp, src/game/main-menu-command-module.cpp, src/game/server-command-dispatch-module.cpp, src/game/server-policy-module.cpp, src/game/transport-session-bridge-module.cpp, src/gamemode/disaster-primitives.cpp, src/gui/gui-main.cpp, src/gui/menus/online-menu.cpp, src/input/input-poll.cpp, src/killfeed/killfeed.cpp, src/luau/luau-script-host.cpp, src/map/map-authored-geometry.cpp, src/map/map-static-union.cpp, src/map/map_loader.cpp, src/mapeditor/map-editor-commands.cpp, src/mapeditor/map-editor.cpp, src/network/community-match-client.cpp, src/network/confirmed-damage-presentation.cpp, src/network/multiplayer-interpolation.cpp, src/network/multiplayer-projectiles.cpp, src/network/multiplayer-shots.cpp, src/network/multiplayer-tick.cpp, src/network/server-body-template.cpp, src/network/server.cpp, src/network/vehicle-networking.cpp, src/npc/npc-combat.cpp, src/npc/npc-nav-graph.cpp, src/npc/npc-navigation.cpp, src/npc/npc-navigator.cpp, src/physics/physics-mini.cpp, src/pobjects/persistent-physics.cpp, src/render/render-player.cpp, src/render/render-world-mesh.cpp, src/render/render-world-shadow.cpp, src/render/render-world-sky.cpp, src/render/render-world.cpp, src/replay/replay-editor-commands.cpp, src/replay/replay-export.cpp, src/replay/replay-frame-provider.cpp, src/replay/replay-player-load.cpp, src/replay/replay-player.cpp, src/replay/replay-world.cpp, src/shadow/shadow-commands.cpp, src/terminal/auth-commands.cpp, src/terminal/crate-commands.cpp, src/terminal/duel-commands.cpp, src/terminal/map-entity-commands.cpp, src/terminal/network-commands.cpp, src/terminal/npc-commands.cpp, src/terminal/replay-commands.cpp, src/terminal/vip-commands.cpp, src/terminal/weapon-bench-commands.cpp, src/terminal/weapon-commands.cpp, src/vehicles/rocketsim-backend.cpp, src/vehicles/vehicle-system.cpp, src/world/streamed-world-layer.cpp, src/world/world.cpp, config/hot-reload/packet-ledger.json
Build: build-request-3fcda5d1a6ff generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-28T04:00:48.019Z — header-fanout-b6-8

Source: build (build-request-efc029368f7d:requested)
Hypothesis: Header fanout batch 7: physics config concept split and dead constant removal
Result: unknown
Files: src/actor/player-ai.cpp, src/combat/death-system.cpp, src/combat/weapon-swordsword.cpp, src/config/collision-config.cpp, src/config/movement-config.cpp, src/debug/debug-visuals-scene.cpp, src/devtools/terminal.cpp, src/engine/engine-tick-camera.cpp, src/engine/engine-tick-ui-game-hud.cpp, src/entities/player-animation.cpp, src/entities/player-loader.cpp, src/entities/player-render-mesh.cpp, src/entities/player.cpp, src/gui/hud/player-nameplates.cpp, src/main-systems.cpp, src/network/server-attack.cpp, src/network/server-contact.cpp, src/network/server-gamemode.cpp, src/network/server-melee-actions.cpp, src/network/server-packet-handlers.cpp, src/network/server-physical-contact.cpp, src/network/server-players.cpp, src/npc/npc-spawn.cpp, src/npc/npc.cpp, src/physics/movement/actor-triangle-solver.cpp, src/physics/movement/movement-step.cpp, src/physics/movement/physics-collision-block.cpp, src/physics/movement/physics-collision-body.cpp, src/physics/movement/physics-collision-core.cpp, src/physics/movement/physics-collision-dispatch.cpp, src/physics/movement/physics-collision-glb-body.cpp, src/physics/movement/physics-collision-glb-main.cpp, src/physics/movement/physics-collision-glb-safety.cpp, src/physics/movement/physics-collision-glb-setup.cpp, src/physics/movement/physics-collision-glb-sweep-slide.cpp, src/physics/movement/physics-collision-mesh.cpp, src/physics/movement/physics-collision-stress.cpp, src/physics/movement/physics-collision.cpp, src/physics/movement/physics-friction.cpp, src/physics/movement/physics-gravity.cpp, src/physics/movement/physics-ground-return.cpp, src/physics/movement/physics-jump.cpp, src/physics/movement/physics-walk.cpp, src/physics/physical-entity.cpp, src/physics/physics-mini.cpp, src/physics/movement/physics-collision-shared.h, src/physics/config.h, src/entities/player-dimensions.h, src/physics/physics-config.h, src/physics/movement/movement-legacy-tuning.h, src/physics/collision-tuning.h, src/npc/npc-spawn-config.h, config/hot-reload/packet-ledger.json
Build: build-request-efc029368f7d generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-28T04:05:23.334Z — header-fanout-b6-8

Source: build (build-request-e951041febe4:requested)
Hypothesis: Header fanout batch 7 retry: physics config concept split after direct owner include repair
Result: unknown
Files: src/actor/player-ai.cpp, src/combat/death-system.cpp, src/combat/weapon-swordsword.cpp, src/config/collision-config.cpp, src/config/movement-config.cpp, src/debug/debug-visuals-scene.cpp, src/devtools/terminal.cpp, src/engine/engine-tick-camera.cpp, src/engine/engine-tick-ui-game-hud.cpp, src/entities/player-animation.cpp, src/entities/player-loader.cpp, src/entities/player-render-mesh.cpp, src/entities/player.cpp, src/gui/hud/player-nameplates.cpp, src/main-systems.cpp, src/network/server-attack.cpp, src/network/server-contact.cpp, src/network/server-gamemode.cpp, src/network/server-melee-actions.cpp, src/network/server-packet-handlers.cpp, src/network/server-physical-contact.cpp, src/network/server-players.cpp, src/npc/npc-spawn.cpp, src/npc/npc.cpp, src/physics/movement/actor-triangle-solver.cpp, src/physics/movement/movement-step.cpp, src/physics/movement/physics-collision-block.cpp, src/physics/movement/physics-collision-body.cpp, src/physics/movement/physics-collision-core.cpp, src/physics/movement/physics-collision-dispatch.cpp, src/physics/movement/physics-collision-glb-body.cpp, src/physics/movement/physics-collision-glb-main.cpp, src/physics/movement/physics-collision-glb-safety.cpp, src/physics/movement/physics-collision-glb-setup.cpp, src/physics/movement/physics-collision-glb-sweep-slide.cpp, src/physics/movement/physics-collision-mesh.cpp, src/physics/movement/physics-collision-stress.cpp, src/physics/movement/physics-collision.cpp, src/physics/movement/physics-friction.cpp, src/physics/movement/physics-gravity.cpp, src/physics/movement/physics-ground-return.cpp, src/physics/movement/physics-jump.cpp, src/physics/movement/physics-walk.cpp, src/physics/physical-entity.cpp, src/physics/physics-mini.cpp, src/physics/movement/physics-collision-shared.h, src/physics/config.h, src/entities/player-dimensions.h, src/physics/physics-config.h, src/physics/movement/movement-legacy-tuning.h, src/physics/collision-tuning.h, src/npc/npc-spawn-config.h, src/host/host-server-spawn.cpp, src/physics/movement/physics-collision-glb-sweep.cpp, src/sim/simulate-tick.cpp, config/hot-reload/packet-ledger.json
Build: build-request-e951041febe4 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-28T04:13:03.911Z — header-fanout-b6-8

Source: build (build-request-2580e64bb7f3:requested)
Hypothesis: Header fanout batch 8: server.h concept ownership split
Result: unknown
Files: src/network/server.h, src/network/server-player.h, src/network/server-npc.h, src/network/server-headless-world.h, src/network/server-listen-state.h, src/engine/engine-tick-ui-hud.cpp, config/hot-reload/packet-ledger.json, src/combat/weapon-contact-local.cpp, src/devtools/scenario-server-playback.cpp, src/devtools/scenario-server-playback.h, src/devtools/scenario-server-recorder.cpp, src/devtools/scenario-server-recorder.h, src/ecs/components.h, src/engine/engine-tick-state.cpp, src/engine/engine-tick.cpp, src/game/server-policy-module.cpp, src/game/server-runtime-module.cpp, src/game/transport-bridge-module.cpp, src/game/transport-session-bridge-module.cpp, src/game/transport-session-bridge-module.h, src/gamemode/disaster-primitives.cpp, src/gamemode/disaster-primitives.h, src/gui/gui-main.cpp, src/gui/gui-main.h, src/host/host-runtime.cpp, src/host/host-server-entity-adapter.cpp, src/host/host-server-entity-adapter.h, src/host/host-server-ice-fallback.cpp, src/host/host-server-session-events.cpp, src/host/host-server-session-events.h, src/host/host-server-spawn.cpp, src/host/host-server-spawn.h, src/host/host-server-transport-adapter.cpp, src/host/host-server-transport-adapter.h, src/host/host-server-world-adapter.cpp, src/host/host-server-world-adapter.h, src/luau/luau-script-host.cpp, src/map/authored-block-rebuild.cpp, src/map/authored-block-rebuild.h, src/map/map-authored-geometry.cpp, src/map/map-authored-geometry.h, src/mapeditor/map-editor.cpp, src/network/movement-validation-types.h, src/network/movement-validation.cpp, src/network/movement-validation.h, src/network/net_mode.h, src/network/physical-entity-replication.cpp, src/network/reliable-gameplay-events.cpp, src/network/server-attack.cpp, src/network/server-authored-rebuild.cpp, src/network/server-authored-rebuild.h, src/network/server-avatar-network.cpp, src/network/server-body-contact.cpp, src/network/server-body-template.cpp, src/network/server-contact.cpp, src/network/server-contact.h, src/network/server-damage.cpp, src/network/server-gamemode.cpp, src/network/server-gamemode.h, src/network/server-ice.cpp, src/network/server-melee-actions.cpp, src/network/server-npc-admission.h, src/network/server-npcs.cpp, src/network/server-packet-chat.cpp, src/network/server-packet-handlers.cpp, src/network/server-packets.cpp, src/network/server-physical-contact-actors.cpp, src/network/server-physical-contact.cpp, src/network/server-players.cpp, src/network/server-projectiles.cpp, src/network/server-rpg-drops.cpp, src/network/server-rpg-shop.cpp, src/network/server-world-destruction.cpp, src/network/server-world.cpp, src/network/server.cpp, src/network/vehicle-networking.cpp, src/persistence/persistence-emit.cpp, src/persistence/persistence-emit.h, src/procedural/procedural-world.cpp, src/terminal/debug-commands.cpp, src/terminal/network-commands.cpp, src/vehicles/vehicle-script-capabilities.cpp, src/physics/movement/movement-conversion.cpp, src/physics/movement/movement-conversion.h
Build: build-request-2580e64bb7f3 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-28T04:15:18.438Z — header-fanout-b6-8

Source: build (build-request-f439896db664:requested)
Hypothesis: Header fanout batch 8 retry: server.h concept ownership split
Result: unknown
Files: src/network/server.h, src/network/server-player.h, src/network/server-npc.h, src/network/server-headless-world.h, src/network/server-listen-state.h, src/network/server-transport-types.h, src/engine/engine-tick-ui-hud.cpp, config/hot-reload/packet-ledger.json, src/combat/weapon-contact-local.cpp, src/devtools/scenario-server-playback.cpp, src/devtools/scenario-server-playback.h, src/devtools/scenario-server-recorder.cpp, src/devtools/scenario-server-recorder.h, src/ecs/components.h, src/engine/engine-tick-state.cpp, src/engine/engine-tick.cpp, src/game/server-policy-module.cpp, src/game/server-runtime-module.cpp, src/game/transport-bridge-module.cpp, src/game/transport-session-bridge-module.cpp, src/game/transport-session-bridge-module.h, src/gamemode/disaster-primitives.cpp, src/gamemode/disaster-primitives.h, src/gui/gui-main.cpp, src/gui/gui-main.h, src/host/host-runtime.cpp, src/host/host-server-entity-adapter.cpp, src/host/host-server-entity-adapter.h, src/host/host-server-ice-fallback.cpp, src/host/host-server-session-events.cpp, src/host/host-server-session-events.h, src/host/host-server-spawn.cpp, src/host/host-server-spawn.h, src/host/host-server-transport-adapter.cpp, src/host/host-server-transport-adapter.h, src/host/host-server-world-adapter.cpp, src/host/host-server-world-adapter.h, src/luau/luau-script-host.cpp, src/map/authored-block-rebuild.cpp, src/map/authored-block-rebuild.h, src/map/map-authored-geometry.cpp, src/map/map-authored-geometry.h, src/mapeditor/map-editor.cpp, src/network/movement-validation-types.h, src/network/movement-validation.cpp, src/network/movement-validation.h, src/network/net_mode.h, src/network/physical-entity-replication.cpp, src/network/reliable-gameplay-events.cpp, src/network/server-attack.cpp, src/network/server-authored-rebuild.cpp, src/network/server-authored-rebuild.h, src/network/server-avatar-network.cpp, src/network/server-body-contact.cpp, src/network/server-body-template.cpp, src/network/server-contact.cpp, src/network/server-contact.h, src/network/server-damage.cpp, src/network/server-gamemode.cpp, src/network/server-gamemode.h, src/network/server-ice.cpp, src/network/server-melee-actions.cpp, src/network/server-npc-admission.h, src/network/server-npcs.cpp, src/network/server-packet-chat.cpp, src/network/server-packet-handlers.cpp, src/network/server-packets.cpp, src/network/server-physical-contact-actors.cpp, src/network/server-physical-contact.cpp, src/network/server-players.cpp, src/network/server-projectiles.cpp, src/network/server-rpg-drops.cpp, src/network/server-rpg-shop.cpp, src/network/server-world-destruction.cpp, src/network/server-world.cpp, src/network/server.cpp, src/network/vehicle-networking.cpp, src/persistence/persistence-emit.cpp, src/persistence/persistence-emit.h, src/procedural/procedural-world.cpp, src/terminal/debug-commands.cpp, src/terminal/network-commands.cpp, src/vehicles/vehicle-script-capabilities.cpp, src/physics/movement/movement-conversion.cpp, src/physics/movement/movement-conversion.h
Build: build-request-f439896db664 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-28T04:17:20.615Z — header-fanout-b6-8

Source: build (build-request-d3087a5984be:requested)
Hypothesis: Header fanout batch 8 retry 2: server.h concept ownership split
Result: unknown
Files: src/network/server.h, src/network/server-player.h, src/network/server-npc.h, src/network/server-headless-world.h, src/network/server-listen-state.h, src/network/server-transport-types.h, src/network/movement-validation-types.h, src/engine/engine-tick-ui-hud.cpp, config/hot-reload/packet-ledger.json, src/combat/weapon-contact-local.cpp, src/devtools/scenario-server-playback.cpp, src/devtools/scenario-server-playback.h, src/devtools/scenario-server-recorder.cpp, src/devtools/scenario-server-recorder.h, src/ecs/components.h, src/engine/engine-tick-state.cpp, src/engine/engine-tick.cpp, src/game/server-policy-module.cpp, src/game/server-runtime-module.cpp, src/game/transport-bridge-module.cpp, src/game/transport-session-bridge-module.cpp, src/game/transport-session-bridge-module.h, src/gamemode/disaster-primitives.cpp, src/gamemode/disaster-primitives.h, src/gui/gui-main.cpp, src/gui/gui-main.h, src/host/host-runtime.cpp, src/host/host-server-entity-adapter.cpp, src/host/host-server-entity-adapter.h, src/host/host-server-ice-fallback.cpp, src/host/host-server-session-events.cpp, src/host/host-server-session-events.h, src/host/host-server-spawn.cpp, src/host/host-server-spawn.h, src/host/host-server-transport-adapter.cpp, src/host/host-server-transport-adapter.h, src/host/host-server-world-adapter.cpp, src/host/host-server-world-adapter.h, src/luau/luau-script-host.cpp, src/map/authored-block-rebuild.cpp, src/map/authored-block-rebuild.h, src/map/map-authored-geometry.cpp, src/map/map-authored-geometry.h, src/mapeditor/map-editor.cpp, src/network/movement-validation.cpp, src/network/movement-validation.h, src/network/net_mode.h, src/network/physical-entity-replication.cpp, src/network/reliable-gameplay-events.cpp, src/network/server-attack.cpp, src/network/server-authored-rebuild.cpp, src/network/server-authored-rebuild.h, src/network/server-avatar-network.cpp, src/network/server-body-contact.cpp, src/network/server-body-template.cpp, src/network/server-contact.cpp, src/network/server-contact.h, src/network/server-damage.cpp, src/network/server-gamemode.cpp, src/network/server-gamemode.h, src/network/server-ice.cpp, src/network/server-melee-actions.cpp, src/network/server-npc-admission.h, src/network/server-npcs.cpp, src/network/server-packet-chat.cpp, src/network/server-packet-handlers.cpp, src/network/server-packets.cpp, src/network/server-physical-contact-actors.cpp, src/network/server-physical-contact.cpp, src/network/server-players.cpp, src/network/server-projectiles.cpp, src/network/server-rpg-drops.cpp, src/network/server-rpg-shop.cpp, src/network/server-world-destruction.cpp, src/network/server-world.cpp, src/network/server.cpp, src/network/vehicle-networking.cpp, src/persistence/persistence-emit.cpp, src/persistence/persistence-emit.h, src/procedural/procedural-world.cpp, src/terminal/debug-commands.cpp, src/terminal/network-commands.cpp, src/vehicles/vehicle-script-capabilities.cpp, src/physics/movement/movement-conversion.cpp, src/physics/movement/movement-conversion.h
Build: build-request-d3087a5984be generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-28T04:19:06.551Z — header-fanout-b6-8

Source: build (build-request-0a7b89fb8ebe:requested)
Hypothesis: Header fanout batch 8 retry 3: server.h concept ownership split
Result: unknown
Files: src/network/server.h, src/network/server-player.h, src/network/server-npc.h, src/network/server-headless-world.h, src/network/server-listen-state.h, src/network/server-transport-types.h, src/network/movement-validation-types.h, src/engine/engine-tick-ui-hud.cpp, config/hot-reload/packet-ledger.json, src/combat/weapon-contact-local.cpp, src/devtools/scenario-server-playback.cpp, src/devtools/scenario-server-playback.h, src/devtools/scenario-server-recorder.cpp, src/devtools/scenario-server-recorder.h, src/ecs/components.h, src/engine/engine-tick-state.cpp, src/engine/engine-tick.cpp, src/game/server-policy-module.cpp, src/game/server-runtime-module.cpp, src/game/transport-bridge-module.cpp, src/game/transport-session-bridge-module.cpp, src/game/transport-session-bridge-module.h, src/gamemode/disaster-primitives.cpp, src/gamemode/disaster-primitives.h, src/gui/gui-main.cpp, src/gui/gui-main.h, src/host/host-runtime.cpp, src/host/host-server-entity-adapter.cpp, src/host/host-server-entity-adapter.h, src/host/host-server-ice-fallback.cpp, src/host/host-server-session-events.cpp, src/host/host-server-session-events.h, src/host/host-server-spawn.cpp, src/host/host-server-spawn.h, src/host/host-server-transport-adapter.cpp, src/host/host-server-transport-adapter.h, src/host/host-server-world-adapter.cpp, src/host/host-server-world-adapter.h, src/luau/luau-script-host.cpp, src/map/authored-block-rebuild.cpp, src/map/authored-block-rebuild.h, src/map/map-authored-geometry.cpp, src/map/map-authored-geometry.h, src/mapeditor/map-editor.cpp, src/network/movement-validation.cpp, src/network/movement-validation.h, src/network/net_mode.h, src/network/physical-entity-replication.cpp, src/network/reliable-gameplay-events.cpp, src/network/server-attack.cpp, src/network/server-authored-rebuild.cpp, src/network/server-authored-rebuild.h, src/network/server-avatar-network.cpp, src/network/server-body-contact.cpp, src/network/server-body-template.cpp, src/network/server-contact.cpp, src/network/server-contact.h, src/network/server-damage.cpp, src/network/server-gamemode.cpp, src/network/server-gamemode.h, src/network/server-ice.cpp, src/network/server-melee-actions.cpp, src/network/server-npc-admission.h, src/network/server-npcs.cpp, src/network/server-packet-chat.cpp, src/network/server-packet-handlers.cpp, src/network/server-packets.cpp, src/network/server-physical-contact-actors.cpp, src/network/server-physical-contact.cpp, src/network/server-players.cpp, src/network/server-projectiles.cpp, src/network/server-rpg-drops.cpp, src/network/server-rpg-shop.cpp, src/network/server-world-destruction.cpp, src/network/server-world.cpp, src/network/server.cpp, src/network/vehicle-networking.cpp, src/persistence/persistence-emit.cpp, src/persistence/persistence-emit.h, src/procedural/procedural-world.cpp, src/terminal/debug-commands.cpp, src/terminal/network-commands.cpp, src/vehicles/vehicle-script-capabilities.cpp, src/physics/movement/movement-conversion.cpp, src/physics/movement/movement-conversion.h
Build: build-request-0a7b89fb8ebe generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-28T04:23:40.588Z — header-fanout-b6-8

Source: build (build-request-407ab69b1788:requested)
Hypothesis: Header fanout batch 8 retry 4: server.h concept ownership split
Result: unknown
Files: src/network/server.h, src/network/server-player.h, src/network/server-npc.h, src/network/server-headless-world.h, src/network/server-listen-state.h, src/network/server-transport-types.h, src/network/movement-validation-types.h, src/engine/engine-tick-ui-hud.cpp, src/combat/weapon-fire-raycast.cpp, config/hot-reload/packet-ledger.json, src/combat/weapon-contact-local.cpp, src/devtools/scenario-server-playback.cpp, src/devtools/scenario-server-playback.h, src/devtools/scenario-server-recorder.cpp, src/devtools/scenario-server-recorder.h, src/ecs/components.h, src/engine/engine-tick-state.cpp, src/engine/engine-tick.cpp, src/game/server-policy-module.cpp, src/game/server-runtime-module.cpp, src/game/transport-bridge-module.cpp, src/game/transport-session-bridge-module.cpp, src/game/transport-session-bridge-module.h, src/gamemode/disaster-primitives.cpp, src/gamemode/disaster-primitives.h, src/gui/gui-main.cpp, src/gui/gui-main.h, src/host/host-runtime.cpp, src/host/host-server-entity-adapter.cpp, src/host/host-server-entity-adapter.h, src/host/host-server-ice-fallback.cpp, src/host/host-server-session-events.cpp, src/host/host-server-session-events.h, src/host/host-server-spawn.cpp, src/host/host-server-spawn.h, src/host/host-server-transport-adapter.cpp, src/host/host-server-transport-adapter.h, src/host/host-server-world-adapter.cpp, src/host/host-server-world-adapter.h, src/luau/luau-script-host.cpp, src/map/authored-block-rebuild.cpp, src/map/authored-block-rebuild.h, src/map/map-authored-geometry.cpp, src/map/map-authored-geometry.h, src/mapeditor/map-editor.cpp, src/network/movement-validation.cpp, src/network/movement-validation.h, src/network/net_mode.h, src/network/physical-entity-replication.cpp, src/network/reliable-gameplay-events.cpp, src/network/server-attack.cpp, src/network/server-authored-rebuild.cpp, src/network/server-authored-rebuild.h, src/network/server-avatar-network.cpp, src/network/server-body-contact.cpp, src/network/server-body-template.cpp, src/network/server-contact.cpp, src/network/server-contact.h, src/network/server-damage.cpp, src/network/server-gamemode.cpp, src/network/server-gamemode.h, src/network/server-ice.cpp, src/network/server-melee-actions.cpp, src/network/server-npc-admission.h, src/network/server-npcs.cpp, src/network/server-packet-chat.cpp, src/network/server-packet-handlers.cpp, src/network/server-packets.cpp, src/network/server-physical-contact-actors.cpp, src/network/server-physical-contact.cpp, src/network/server-players.cpp, src/network/server-projectiles.cpp, src/network/server-rpg-drops.cpp, src/network/server-rpg-shop.cpp, src/network/server-world-destruction.cpp, src/network/server-world.cpp, src/network/server.cpp, src/network/vehicle-networking.cpp, src/persistence/persistence-emit.cpp, src/persistence/persistence-emit.h, src/procedural/procedural-world.cpp, src/terminal/debug-commands.cpp, src/terminal/network-commands.cpp, src/vehicles/vehicle-script-capabilities.cpp, src/physics/movement/movement-conversion.cpp, src/physics/movement/movement-conversion.h
Build: build-request-407ab69b1788 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-28T04:32:12.619Z — header-fanout-b6-8

Executed master plan Batches 6-8. Batch 6 unused include pruning published gen1680 attempt fd2ac2: physics/config.h 117->59, npc.h 95->77, player.h 222->217. Batch 7 physics config split published gen1682 attempt 690d7a: physics/config.h 0 active; player-dimensions 38, physics-config 10, movement-legacy-tuning 8, collision-tuning 16, npc-spawn-config 4; 20 dead constants removed. Batch 8 server.h ownership split published gen1687 attempt 25ba47: server-player 65, server-npc 60, server-headless-world 65, server-listen-state 21, server-transport-types 78; server.h 73 remains function-API floor. All new headers <100. Packet ok packets=89; dependency tests 7 pass; runtime run 20261228_042918 pinned gen1687 join/playable, 56 snapshot rows 0 missed, move 60 ticks, model_loaded true, server players_avg_ms median 0.6889 ms; stopped cleanly. Plan/evidence: docs/architecture/headers/header-fanout-master-plan.md, docs/evidence/header-fanout/20261228-batches6-8-results.md, docs/evidence/header-fanout/20260228_042918-runtime-proof.md (actual path 20261228_042918-runtime-proof.md). Batch 9 cold logging deferred pending cold-ABI authorization. Changelog validated.
