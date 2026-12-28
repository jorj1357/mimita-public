# Header fan-out batches 6-8 measured results

Master plan: `docs/architecture/headers/header-fanout-master-plan.md`
Issue: `issue-25f5d7eea1d8`

## Final canonical graph

Generation 1687, attempt `game-dll-20261228T042349957222Z-25ba47`,
revision `d6453032c94ccb7a19c26c969340e9454d4d34925e170a4131d6f4fea10c5c10`,
716 sources / 749 headers / 0 stale / 1 missing generated depfile / 0 duplicate
rows.

## Before/after

| Header/change | Before | After | Batch |
|---|---:|---:|---|
| `physics/config.h` | 117 | 0 active | 6+7 |
| `npc.h` | 95 | 77 | 6 |
| `entities/player.h` | 222 | 217 | 6 |
| `entities/player-dimensions.h` | new | 38 | 7 |
| `physics/physics-config.h` | new | 10 | 7 |
| `physics/movement/movement-legacy-tuning.h` | new | 8 | 7 |
| `physics/collision-tuning.h` | new | 16 | 7 |
| `npc/npc-spawn-config.h` | new | 4 | 7 |
| `network/server.h` | 72 | 73 (function API) | 8 |
| `network/server-player.h` | new | 65 | 8 |
| `network/server-npc.h` | new | 60 | 8 |
| `network/server-headless-world.h` | new | 65 | 8 |
| `network/server-listen-state.h` | new | 21 | 8 |
| `network/server-transport-types.h` | new | 78 | 8 |

All new headers are below the 100-TU limit. `physics/config.h` is retained as a
zero-active compatibility umbrella.

## Build evidence

- Batch 6 final: generation 1680, attempt
  `game-dll-20261228T035602253832Z-fd2ac2`, 4 compiled / 793 skipped,
  compile 13.203 s / total 34.89 s (cache-warm after failed retries).
- Batch 7 final: generation 1682, attempt
  `game-dll-20261228T040530969948Z-690d7a`, 6 compiled / 791 skipped,
  compile 16.547 s / total 29.968 s (cache-warm after retry).
- Batch 8 final: generation 1687, attempt
  `game-dll-20261228T042349957222Z-25ba47`, 47 compiled / 750 skipped,
  compile 225.156 s / total 249.093 s; link 7.078 s.

Failed attempts were compile-only and their causes were repaired before final
publish: `playerPtr`/`THE_NPC_SYSTEM`/replay `unique_ptr<Player>` macro readers,
transitive physics constants through `physics-collision-shared.h`, server
concept-header dependency cycles/namespace, and body-template complete type in
`weapon-fire-raycast.cpp`.

## Verification

- `packet_registry_codegen.py --check`: `ok packets=89`.
- `test_dependency_graph_gate`: 7 tests pass.
- reference/control coverage: 31/31 consumed, 0 missing.
- Pinned isolated run `20261228_042918` on generation 1687: server/client loaded
  generation 1687; join accepted/playable; 56 snapshot-apply rows with
  `snapshots_missed=0`; `agent.move 1 0 60` applied 60 ticks; 3 pose samples
  `model_loaded=true`; server `players_avg_ms` median 0.6889 ms / p95 0.9893 ms
  / max 1.2832 ms (58 windows); stopped cleanly, PIDs 22088/20460 exited.
