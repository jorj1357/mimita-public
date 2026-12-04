# issue-3a31e4d20aec: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Agent suggestion

### 2026-12-04T02:23:23.313Z — rl-freeplay-1to1

Build postmortem for game-dll-20261204T021347107655Z-c3be06 (generation 1016, request build-request-fc6e80614e81, note d761e842475c): published ok, total 425.2 s against a 300 s note budget (over by 125.2 s). Compile 399.2 s dominates; slowest TUs main-systems.cpp 89.1 s, vehicle-commands.cpp 35.1 s, map-editor.cpp 38.8 s, vehicle-system.cpp 26.6 s. Max per-TU queue wait 379.6 s; peak host CPU 100 percent; minimum free RAM 84 MB. The build also overlapped an external dev-loop stop/restart (stop requested by AI, two restart-failed events) while the worker continued. Suggestions unchanged: reduce main-systems/TU fanout or split the slowest TU, move concurrent builds/tests off the critical path, and avoid daemon restart during an active build. This is the largest measured cause to act on before the next build.
