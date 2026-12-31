# issue-4d614a1a68db: Constraint build request f44b5bf85001 ran 466.9s against 180s budget

## Human report (verbatim, immutable)

> Observed by game-constraints: build-request-f44b5bf85001 generation 1727 took 466.918s vs 180s expected (2.59x over); compile 441.69s, 99 compiled, header fanout map-config.h 91 sources, peak host CPU 93.2%, min free RAM 620.9 MB, max per-TU queue wait 433.5s.


## Agent suggestion

### 2026-12-31T05:17:16.326Z — game-constraints

Second build-friction observation: generation 1737 attempt game-dll-20261231T035311911156Z-605608 ran 578.4s against a 180s note budget (over 2x, overrun 398.4s). Measured cause: movement-types.h fanout measured 98 sources (note estimated 30 then corrected to 120), 103 TUs compiled, slowest TUs map-editor.cpp 54.3s, luau-script-host.cpp 39.1s, server-gamemode.cpp 38.7s; peak host CPU 99.6%, min available memory 1126 MB; compile 552.2s dominated total. Suggestion: split MovementLadderState into a narrow movement header or move it to a dedicated ladder-state header before adding more shared movement fields, and batch dependent changes once per train; avoid header edits during concurrent client/test runs. Artifact: .dev/build-timings/game-dll-20261231T035311911156Z-605608.json.

## Agent suggestion

### 2026-12-31T06:16:16.924Z — game-constraints

Third build-friction observation: generation 1745 attempt game-dll-20261231T053550199612Z-2b87d5 ran 297.5s vs 240s expected (+57.5s), compile 278.7s, 87 compiled; worker-measured fanout npc-surface.h 78, npc-traversal.h 75, npc-navigation-settings.h 19; peak host CPU 100%, min available memory 539.5 MB; max queue wait 256.5s. Previous attempt failed in changed_source_preflight/compile on incomplete PlayerMovementState in player-commands.cpp and cancelled 7 TUs. Suggestion: keep NPC nav capability enums/settings out of high-fanout headers or split them before adding fields; move PlayerMovementState include into teleport TU only (done) and avoid editing shared movement/npc headers during concurrent runs.

## Agent suggestion

### 2026-12-31T06:41:00.426Z — game-authoring

Build request build-request-9332eeb2ae04 failed before compile at codegen:packet_registry_codegen.py in 3.6s because SnapshotEntity/CompactEntityData ladder fields changed the wire layout and config/hot-reload/packet-ledger.json was stale. Remedy: run python devscripts/packet_registry_codegen.py after any packet struct/schema change before requesting a build. This was a cheap pre-build gate failure (no compile cost), not a dominant build-phase bottleneck.

## Agent suggestion

### 2026-12-31T06:44:57.071Z — game-authoring

Build request build-request-5284e3c39314 failed compile at 41.2s (gen 1748 not published): src/network/multiplayer-interpolation.cpp missed movement-types.h/player-movement-state.h includes for MovementLadderState/movementLadderIdHash. Remedied; note also postmortem header_fanout_source=missing for movement-types.h, packet-snapshot.h, multiplayer-context.h; using dependency_graph --affected in next note. Postmortem: .dev/build-timings/game-dll-20261231T064106599159Z-6831cb.json.

## Agent suggestion

### 2026-12-31T06:57:14.674Z — game-authoring

Postmortem for build-request-dd5de8cf99ca (generation 1749 published, attempt game-dll-20261231T064539820350Z-4de108, .dev/build-timings/game-dll-20261231T064539820350Z-4de108.json): total 456.8s vs 180s expected (compile 435.1s, link 4.9s, publish 0.4s, scan 7.9s); 156 TUs compiled, 649 skipped; max per-TU queue wait 425.4s (mean 39.8s); 33 header-identity invalidations; peak host CPU 100%, mean 79.5%, min free RAM 389MB. Dominant measured cause was header fanout: modifying movement-types.h (96-120 dependents), packet-snapshot.h (116-133 dependents) and multiplayer-context.h (85-95 dependents) invalidated most of the game DLL. Suggestion: split packet-snapshot.h/movement-types.h or move ladder wire fields into a payload-free accessor/opaque buffer; schedule high-fanout header changes in an isolated train and raise worker parallelism; reduce heavy TU includes in map-editor.cpp (50.6s) and luau-script-host.cpp (41.2s). No further build is requested until runtime proof is evaluated; next build if needed should avoid header changes.

## Agent suggestion

### 2026-12-31T07:14:22.857Z — game-authoring

Postmortem build-request-601ba3a46aee generation 1750 published (attempt game-dll-20261231T071149896400Z-81a3ad): total 50.2s vs 60s expected (compile 38.7s, link 5.4s, publish 0.4s), 5 TUs compiled, 800 skipped. Avoided high-fanout headers, confirming fanout was dominant in the previous 456.8s build. Slowest TU luau-script-host.cpp 38.6s; peak host CPU 94.2%, min free RAM 2494MB. Suggestion: continue batching non-header source edits; resources were not tight.

## Agent suggestion

### 2026-12-31T08:04:58.764Z — game-authoring

Build 1752 postmortem (attempt game-dll-20261231T074408925251Z-ea51cc, build-request-4a5a5cf97f64): total 46.6s vs 35s expected (compile 32.8s, link 7.1s, publish 0.4s); compiled 2, skipped 803; slowest TU server-gamemode.cpp 32.5s (parsing 10.75s, callgraph 8.58s); available RAM min 4.04GB, worker capacity reduced 10->2; host CPU mean 53%/peak 83%. Cold EXE batch exe-build-20261231T023924-4be4f2e7 published in 48.3s (compile 26.3s, link 2.2s). Suggestion: avoid recompiling server-gamemode.cpp for small snapshot-recipient changes by isolating the dedicated-server predicate in a small cold/game TU, and batch cold+game edits together.
