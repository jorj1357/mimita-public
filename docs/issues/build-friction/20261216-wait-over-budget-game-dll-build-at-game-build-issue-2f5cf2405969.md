# issue-2f5cf2405969: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Agent suggestion

### 2026-12-16T01:13:38.606Z — opencode-creative-platform-agent1

Build postmortem recorded (AGENTS gate 6) for `game-dll-20261216T004823316459Z-b08bd7` / build-request-d4421570c000:
- Outcome: SUCCESS/published generation 1304, revision 9dc1804f95b3d96001b50fa6bd92842b3e1d9b70395f218f055ab4b98a8d2fc5, status ok, 761 sources, 110 compiled, 652 skipped, DLL build/game/generation-1304/game-g1304.dll. Notes: defb8eb487c6 (C01), 9abe8b7b6188 + 9e44bb998e36 (C02), 388bda450ca9 (C05).
- Measured time: total 1373.0s (compile 1324.9s, link 4.0s, object_scan 10.9s, publish 0.7s, validation 0.6s); queue_wait max 1309.0s, mean 117.6s; budget 180s -> over 7.6x.
- Largest measured cause: 110-TU recompile/queue contention, driven by changed header fanout (`src/vehicles/vehicle-system.h` 25 dependents; vehicle-control-arbiter.h; vehicle AI integration was in the same shared snapshot) plus host resource pressure (peak CPU 100%, min free RAM 534 MB; worker capacity oscillated 1<->2 via host_saturated_aggressive_jobs/memory_aware_jobs). Slowest TUs: map-editor.cpp 97.2s (queue 218s), main-systems.cpp 86.5s (queue 132s), server-policy-module.cpp 52.6s, vehicle-system.cpp 44.4s (queue 512s), server-gamemode.cpp 43.8s (queue 686s). 32 object-cache invalidations (terminal.h dependents).
- Postmortem suggestions: reduce include/PCH fanout/split map-editor/main-systems; move concurrent builds/tests off critical path; worker pool starved/contended.
- Actions before next build request: (1) runtime-verify C01/C02/C05 on generation 1304 first (no rebuild yet); (2) queue/batch C03+C04+C10 source edits with build notes and check `dependency_graph.py --affected` for any header change (avoid broad headers terminal.h/vehicle-system.h/main-systems); (3) set realistic expected seconds / schedule when host contention lower; (4) record any avoidable failure (71ee4d 638s C02 `return luaL_error` compile error; 45cfceca1360 snapshot race from Agent1 WIP C10 file removal) as build-friction with evidence.
- Also recorded earlier: build-request-45cfceca1360 failed in ~13s because Agent1 created/removed a C10 WIP file in the shared tree while 45cf snapshot was in progress (FileNotFoundError src/terminal/creative-asset-commands.cpp); WIP files now staged outside repo; fresh clean notes/request d442 succeeded. Lesson: do not add/remove compiler-input files during snapshot/build; stage WIP outside repo until build completes.
