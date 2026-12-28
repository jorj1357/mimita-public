# Header fan-out batches 6-8: unused include pruning, physics config split, server ownership split

- Agent: `header-fanout-b6-8`
- Issue: `issue-25f5d7eea1d8`
- Status: generations 1680, 1682, 1687 verified; Batch 9 deferred pending
  cold-ABI authorization.

## Decision record

Problem and observed evidence: generation 1672 left `physics/config.h` at 117
TUs with 49 unrelated globals, `npc.h` at 95, `player.h` at 222, and `server.h`
at 72 with 61 direct sources. Canonical attempt graph plus lexical symbol/source
audit showed 58 removable direct `physics/config.h` includes, 26 unused direct
`npc.h` includes, 16 candidate `player.h` includes, and separable server
ownership types (`ServerPlayer`, `ServerNpc`, `HeadlessWorld`, listen state,
transport types).

Options considered:
1. Keep monolithic headers and only rename/split declarations into umbrella
   headers. Rejected: replacement headers would inherit the same fanout.
2. Remove includes from all token-zero files without compile validation.
   Rejected after compile attempts exposed macro/inferred readers:
   `playerPtr()->...`, `THE_NPC_SYSTEM`, `REPLAY_ACTOR_MODELS.clear()`, the
   `ListenServerState` unique_ptr destructor, and `standardPlayerBodyTemplate()`
   consumers. All such readers received direct owner includes.
3. Split physics constants by concept while preserving exact inline values and
   names, keeping `physics/config.h` only as a zero-active compatibility
   umbrella. Chosen: measured active fanout dropped from 117 to 0 with new
   owners all below 100 TUs.
4. Split `server.h` ownership types into player, NPC, headless-world,
   listen-state, and transport headers without changing layouts or wire data.
   Chosen: concept edits no longer rebuild the full former aggregate; the
   remaining server function-API header is recorded as a floor.
5. Change Player/Npc/MultiplayerContext ownership or cold logging ABI here.
   Rejected/deferred: requires architectural/hot-reload or cold-ABI decisions
   outside the authorized batches.

Chosen option and rationale: implement Batches 6-8 in order, validate every
batch with a root dev-loop build and canonical attempt graph, restore every
compile-discovered direct dependency, and document all remaining new-header
fanouts. Falsifiable check: predicted reductions, no new header above 100 TUs,
unchanged packet IDs/wire/layout, and pinned runtime proof. Results below pass;
`server.h` remains a 73-TU function-API floor rather than a claimed reduction.

## Measurements

Canonical final graph: generation 1687 attempt
`game-dll-20261228T042349957222Z-25ba47`, revision
`d6453032c94ccb7a19c26c969340e9454d4d34925e170a4131d6f4fea10c5c10`, 716
sources / 749 headers / 0 stale / 1 missing generated depfile / 0 duplicate
rows.

| Header | Before | After |
|---|---:|---:|
| `physics/config.h` | 117 | 0 active |
| `npc.h` | 95 | 77 |
| `entities/player.h` | 222 | 217 |
| `entities/player-dimensions.h` | new | 38 |
| `physics/physics-config.h` | new | 10 |
| `physics/movement/movement-legacy-tuning.h` | new | 8 |
| `physics/collision-tuning.h` | new | 16 |
| `npc/npc-spawn-config.h` | new | 4 |
| `network/server.h` | 72 | 73 (function API floor) |
| `network/server-player.h` | new | 65 |
| `network/server-npc.h` | new | 60 |
| `network/server-headless-world.h` | new | 65 |
| `network/server-listen-state.h` | new | 21 |
| `network/server-transport-types.h` | new | 78 |

Build evidence:
- Batch 6: generation 1680, attempt `fd2ac2`; 4 compiled / 793 skipped;
  13.203 s compile / 34.89 s total after cache-warm retries.
- Batch 7: generation 1682, attempt `690d7a`; 6 compiled / 791 skipped;
  16.547 s compile / 29.968 s total after retry.
- Batch 8: generation 1687, attempt `25ba47`; 47 compiled / 750 skipped;
  225.156 s compile / 249.093 s total; link 7.078 s.
- Failed attempts were compile-only and resolved by restoring direct macro/
  inferred-type includes, adding transitive physics constants at actual users,
  fixing concept-header namespace/cycle/dependency edges, and adding the
  `server-npc.h` template owner include.

## Exact changes

- Batch 6 removed 100 unused direct include lines across physics/config.h,
  npc.h, and player.h candidates, then restored direct includes for 16
  macro/inferred player/npc/world readers exposed by build attempts.
- Batch 7 added `entities/player-dimensions.h`, `physics/physics-config.h`,
  `physics/movement/movement-legacy-tuning.h`, `physics/collision-tuning.h`,
  and `npc/npc-spawn-config.h`; reduced `physics/config.h` to a compatibility
  umbrella; deleted 20 unused constants and unused `PlayerCapsule`; migrated 46
  direct owner TUs plus three transitive constant users.
- Batch 8 added `network/server-player.h`, `network/server-npc.h`,
  `network/server-headless-world.h`, `network/server-listen-state.h`, and
  `network/server-transport-types.h`; removed moved definitions from
  `server.h`; added forward declarations; updated 77 consumers; removed the
  one unnecessary `server.h` include (`engine-tick-ui-hud.cpp`).
- Updated `docs/architecture/headers/header-fanout-master-plan.md`,
  `docs/architecture/headers/header-hygiene.md`,
  `docs/evidence/header-fanout/20261228-master-inventory-gen1687.md`,
  `docs/evidence/header-fanout/20261228-batches6-8-results.md`, and
  `docs/evidence/header-fanout/20261228_042918-runtime-proof.md`.

## Verification

- `packet_registry_codegen.py --check`: `ok packets=89`.
- `test_dependency_graph_gate`: 7 tests pass.
- reference/control coverage: 31/31 consumed, 0 missing.
- All new headers below 100 TUs; existing allowlist growth entries are from
  concurrent unrelated game changes and no maximum was raised.
- Pinned isolated run `20261228_042918` on generation 1687
  (`game-g1687.dll`, SHA-256
  `3027b8329daecaa226d6461e949c03a9ce601a1573d834326308d6104c15a8f0`):
  server/client loaded generation 1687; join accepted/playable; 56 snapshot
  rows with `snapshots_missed=0`; `agent.move 1 0 60` applied 60 ticks; 3 pose
  samples `model_loaded=true`; server `players_avg_ms` median 0.6889 ms / p95
  0.9893 ms / max 1.2832 ms (58 windows); stopped cleanly, PIDs 22088/20460
  exited.

## Remaining work

Batch 9 cold JSON logging boundary remains deferred until cold-ABI approval.
The server function-API header (`server.h`, 73) and documented shared floors
remain; no further speculative split was made.
