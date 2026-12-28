# Canonical header fan-out measurements — 2026-12-27

Agent `header-fanout-v2`, issue `issue-25f5d7eea1d8`, context `ctx-4d53a8e0b158`.

Baseline attempt: `game-dll-20261227T173415235054Z-742858` (generation 1654;
canonical attempt depfiles, 716 game sources / 731 headers / 0 stale).
Post-build attempt: `game-dll-20261227T182851260194Z-4bc9c9` (generation 1662;
canonical attempt depfiles, 716 game sources / 736 headers / 0 stale).
Measured with `python devscripts/dependency_graph.py --attempt <attempt> --affected <header>`.

| Header | Before | After |
|---|---:|---:|
| `src/physics/movement/movement-types.h` | 193 | 92 |
| `src/physics/movement/movement-contact-types.h` | new | 97 |
| `src/physics/movement/movement-lifecycle.h` | new | 98 |
| `src/physics/movement/collision-movement-contact.h` | new | 7 |
| `src/network/movement-validation.h` | 130 | 2 |
| `src/network/movement-validation-types.h` | new | 73 |
| `src/physics/movement/physics-collision.h` | 100 | 100 |
| `src/physics/movement/physics-collision-shared.h` | 30 | 30 |
| `src/physics/collision-primitives.h` | 209 | 198 |
| `src/entities/player.h` | 228 | 222 |
| `src/world/world.h` | 135 | 119 |
| `src/map/map-mesh-types.h` | 152 | 148 |
| `src/physics/spring-state.h` | 125 | 125 |
| `src/physics/movement/player-movement-state.h` | 14 | 14 |
| `src/network/server.h` | 72 | 72 |
| `src/network/multiplayer-context.h` | 89 | 89 |
| `src/combat/weapon-fire.h` | 16 | 16 |
| `src/map/map_loader.h` | 19 | 19 |

All new headers are below the 100-TU budget. `spring-state.h` remains at 125
as the real two-owner by-value floor (physics body parts + multiplayer
interpolation entities). `player.h`/`world.h` remaining counts are dominated
by real by-value owners and direct implementation users; the next large
reduction requires moving `Player` out of `Npc::body` and the multiplayer
context maps behind handles, which is an ownership/performance change.

Header fan-out gate on the post-build graph reports only 9 pre-existing,
unrelated growth entries (`pch.h`, `structured-log.h`, `packet-header.h`,
`ui-system.h`, `terminal.h`, `game-state.h`, `camera.h`, and the two host ABI
headers); none were raised. Task headers were ratcheted to the measured maxima
in `config/header-fanout-allowlist.json`.
