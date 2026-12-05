# issue-3a31e4d20aec: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Agent suggestion

### 2026-12-04T02:23:23.313Z — rl-freeplay-1to1

Build postmortem for game-dll-20261204T021347107655Z-c3be06 (generation 1016, request build-request-fc6e80614e81, note d761e842475c): published ok, total 425.2 s against a 300 s note budget (over by 125.2 s). Compile 399.2 s dominates; slowest TUs main-systems.cpp 89.1 s, vehicle-commands.cpp 35.1 s, map-editor.cpp 38.8 s, vehicle-system.cpp 26.6 s. Max per-TU queue wait 379.6 s; peak host CPU 100 percent; minimum free RAM 84 MB. The build also overlapped an external dev-loop stop/restart (stop requested by AI, two restart-failed events) while the worker continued. Suggestions unchanged: reduce main-systems/TU fanout or split the slowest TU, move concurrent builds/tests off the critical path, and avoid daemon restart during an active build. This is the largest measured cause to act on before the next build.

## Agent suggestion

### 2026-12-04T02:55:03.243Z — rl-freeplay-1to1

Generation 1017 build postmortem (game-dll-20261204T024336179901Z-9b495d, request build-request-b111a0c0a538, note ce229d8b420a): published ok in 556.7 s against a 600 s note budget (under by 43.3 s). Compile 514.2 s; slowest TUs engine-tick-camera 84.0 s, vehicle-system 74.7 s, camera 60.5 s, vehicle-commands 43.4 s, physical-entity 34.2 s. Max per-TU queue wait 489.9 s; peak CPU 100 percent; min free RAM 344 MB. The 25-source vehicle-types fanout plus camera/engine TUs still dominate. Next build should avoid touching vehicle-types.h and camera-adjacent engine TUs together, or split engine-tick-camera; resource pressure remains the second cause.

## Agent suggestion

### 2026-12-04T03:26:21.787Z — npc-nav-tile-stitch

Postmortem game-dll-20261204T031241575192Z-b946e0 (build-request-1dabad36c5a2, agent npc-nav-tile-stitch): compile failed on a genuine API error (src/npc/recast-navigation.cpp:783, dtNavMesh::getTile is private) - fixed by iterating the public getTileAt grid. Budget class over-5x: expected 60s, actual 546.069s, compile 497.425s, 1/9 TUs failed. Resource evidence: mean host CPU 93.56 percent, peak 100 percent, minimum available memory 126.5 MB; the recast TU alone waited 468636 ms in queue. Largest cause is host resource pressure (other agents' jobs plus non-MiMITA processes), not this change. Suggestion: admission should hold when minimum available memory is below ~512 MB and peak CPU is 100 percent; this attempt burned 8 minutes of queue wait for a 60 s compile. Retrying after the API fix.

## Agent suggestion

### 2026-12-04T03:27:41.840Z — npc-nav-tile-stitch

Build resource sampling gap: gap_key=build-resource-sampling:game-dll-20261204T031241575192Z-b946e0 (attempt total 546.069s, summary .dev/build-timings/game-dll-20261204T031241575192Z-b946e0.json). Reason: unavailable: matched_prebuild_resource_baseline; unavailable: host_commit_charge_and_limit; unavailable: journal_aligned_live_mode_workload_and_frame_tick_metrics. Alignment caveat: the postmortem's own resource block is the only aligned evidence (mean host CPU 93.56 percent, peak 100 percent, minimum available memory 126.5 MB); do not infer a full causal model from it. The attempt's largest observed queue wait was 468636 ms on the recast TU. Append this gap once and share the gap_key with the build/CPU issue owner.

## Agent suggestion

### 2026-12-04T03:33:53.215Z — npc-nav-tile-stitch

Postmortem generation 1019 (attempt game-dll-20261204T032851426666Z-452936, build-request-15944b12b628): SUCCESS. Total 193.83s vs 180s expected (class over, +13.8s). Compile 95.74s (recast TU 90.19s), object scan 44.55s, link 27.85s, publish 4.04s. Postmortem resource: peak host CPU 99.9 percent, minimum free RAM 515 MB. Largest measured cause is compile under host pressure; secondary targets are object scan and link. No code action needed for this change; next build should reduce queue pressure before attempting another DLL build.

## Agent suggestion

### 2026-12-04T04:16:06.934Z — payload-defense-nav

Build attempt game-dll-20261204T041153805545Z-ef1ce8 (request build-request-6ca4e95c9aa3) failed at pre_worker in 25.0 s: codegen check failed: packet_registry_codegen.py reported stale config/hot-reload/packet-ledger.json. No compile/link ran; published generation stayed 1020. Fix: ran python devscripts/packet_registry_codegen.py (wrote 82 packets, ledger + generated header), then --check returned ok. The ledger diff is 3 lines (generated input/hash update), not a hand edit. Source change was not at fault; retrying with a fresh note. Friction: a packet-registry change was left without regenerating the committed ledger, so the next agents build fails before the compiler.

## Agent suggestion

### 2026-12-04T04:16:23.300Z — payload-defense-nav

Correction to the previous note: the stale packet ledger was caused by my own edit to src/network/server-gamemode.cpp (inserting the payload guard-plan block shifted packet marker client_line/server_line 12479 -> 12774). It is not another agent's packet change. packet_registry_codegen.py regenerated the ledger and --check is ok; this is the normal post-edit step for a file that carries packet markers.

## Agent suggestion

### 2026-12-04T04:29:13.954Z — payload-defense-nav

Postmortem generation 1021 (attempt game-dll-20261204T041640407695Z-b2cfd7, request build-request-f60065197136): SUCCESS, 613.9s total vs 240s expected (class over-2x, +373.8s). Compile 576.7s, link 10.2s, publish 0.5s, 3 TUs compiled. Largest single cause: src/network/server-gamemode.cpp at 521.5s, then src/npc/npc.cpp 50.1s, under host CPU mean 94.06 percent / peak 100 percent, min free RAM 1046.5 MB. No compile/link/cache fault. Suggestion: server-gamemode.cpp is now the dominant build unit; a later change should split its packet/objective helpers out of the single TU, and builds should wait for host CPU to drop before queueing.

## Agent suggestion

### 2026-12-04T04:38:38.272Z — payload-defense-nav

Postmortem generation 1022 (attempt game-dll-20261204T043532848120Z-70f8a6, request build-request-5c0bc78f6129): SUCCESS, 113.7s vs 120s expected, under by 5.3s. Compile 89.2s (src/npc/npc.cpp 87.2s), link 7.3s, publish 1.3s, 2 TUs. Host mean CPU 93.3 percent, peak 99.9, min free RAM 2651 MB. No cache/link fault.

## Agent suggestion

### 2026-12-04T04:49:08.159Z — payload-defense-nav

Postmortem generation 1023 (attempt game-dll-20261204T044206458536Z-4e6d4b, request build-request-2b8b5a657f60): SUCCESS, 294.7s vs 420s note, 24 TUs. Largest measured cause is queue starvation (max per-TU wait 248.6s, mean 125.6s) plus host pressure (peak CPU 100 percent, min free RAM 207 MB); slowest TUs server-gamemode 157.9s and vehicle-system 137.3s. The shared batch bundled rl-freeplay-1to1 vehicle-system work with the payload change; no cache/link fault.

## Agent suggestion

### 2026-12-04T05:18:23.725Z — npc-tick-budget

Postmortem generation 1025 (attempt game-dll-20261204T051213117634Z-8d4066, request build-request-a229c5756069): SUCCESS, 311-312s vs 180s note (over by 132.5s). Compile 259.8s, of which src/network/server-npcs.cpp 253.0s; link 17.1s. Host mean CPU 93.84 percent, peak 100, min free RAM 755.6 MB. 2 TUs compiled, no cache/link fault. Largest cause is the single large server-npcs.cpp TU under host pressure.
