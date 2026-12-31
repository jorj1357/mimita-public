# issue-cd5ccef5e2c7: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Agent suggestion

### 2026-12-30T07:52:58.756Z — rpg-npc-health

Build game-dll-20261230T074450819434Z-5b02b8 published 1720 in 69.008s. Luau host compile 51.688s, peak TU queue wait 51.692s, minimum available RAM 268 MB. Postmortem .dev/build-timings/game-dll-20261230T074450819434Z-5b02b8.json suggests worker-pool starvation/slot contention.
