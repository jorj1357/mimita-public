# Header fan-out master plan: safe include cleanup, weapon isolation, and evidence-backed floors

- Agent: `header-fanout-master`
- Issue: `issue-25f5d7eea1d8`
- Status: generations 1666, 1670, 1672 verified; Batch 4 measured and reverted;
  final generation 1672 runtime proof passed.

## Decision record

Problem and observed evidence: the canonical generation-1664 graph (attempt
`game-dll-20261227T192825692617Z-737298`, 716 sources / 736 headers / 0 stale)
showed removable transmission through unused/overbroad includes and wide weapon
interfaces: `chunk-size.h` 117, `debug-visuals.h` 134, `input-frame.h` 147,
`local-gameplay-readiness.h` 89, `game-transport.h` 139,
`simulation-constants.h` 80, `weapon-definition.h` 161, `actor-body.h` 92,
`pellet-pattern.h` 86, `weapon-execution.h` 83, and quick-hit/spyknife headers
90. Player/NPC/MultiplayerContext ownership and collision/mesh/spring/world
counts were traced against actual symbol and complete-type use; those
dependencies are mostly genuine shared contracts or require architectural
decisions.

Options considered:
1. Force Player out of `Npc::body` and remote actor maps with opaque handles.
   Rejected: removing the two include edges alone would drop at most 58 TUs,
   many remaining consumers still dereference complete Player state, and the
   change risks hot-path indirection, copy/move, and hot-reload behavior.
2. Move wide types into replacement headers (Batch 4 avatar capability and
   movement observation). Rejected after measurement: the new
   `avatar-movement-cap.h` reached 117 TUs (above the 100-TU rule) and
   `movement-player-observation.h` reached 92 TUs because `MovementState`
   embeds observation fields by value; both splits were reverted.
3. Forward-declare `IGameTransport` inside the resident `MultiplayerContext`.
   Deferred: `MultiplayerContext` is a placement-new resident state object whose
   lifetime crosses game-DLL generations; changing special members solely for
   header count needs a hot-reload ownership decision.
4. Remove unused/narrow includes, forward-declare reference-only types, move a
   small inline helper out of line, split independently used weapon vocabulary
   and state, and forward-declare `nlohmann::json` only where no by-value member
   needs completeness. Chosen because measurements validate real reductions
   without changing gameplay, wire layouts, object layouts, or hot-path
   ownership.

Chosen option and rationale: implement Batches 0-1, 3, and 5, skip Batch 2 for
resident-lifecycle safety, measure and revert Batch 4, and document all
remaining floors/architectural decisions in the master plan. New headers remain
below the 100-TU budget. `structured-log.h` remains unchanged as resident ABI.

Falsifiable check: canonical attempt depfiles must show the predicted
reductions, no new header above 100 TUs, unchanged packet registry
(`packets=89`), no layout/behavior change, and a pinned runtime join/snapshot/
move proof. Measured results satisfy these checks; Batch 4 predictions were
falsified and the batch was reverted.

## Measurements

Final canonical graph: generation 1672 attempt
`game-dll-20261227T214926989691Z-935647`, 716 sources / 740 headers / 0 stale,
1 missing generated depfile, 0 duplicate rows.

| Header | Before | After |
|---|---:|---:|
| `physics/chunk-size.h` | 117 | 1 |
| `debug/debug-visuals.h` | 134 | 70 |
| `input/input-frame.h` | 147 | 86 |
| `network/local-gameplay-readiness.h` | 89 | 2 |
| `network/game-transport.h` | 139 | 98 |
| `network/simulation-constants.h` | 80 | 22 |
| `combat/weapon-definition.h` | 161 | 119 |
| `entities/actor-body.h` | 92 | 83 |
| `combat/pellet-pattern.h` | 86 | 5 |
| `combat/weapon-execution.h` | 83 | 19 |
| `combat/weapon-quick-hit.h` | 90 | 2 |
| `combat/weapon-spyknife.h` | 90 | 2 |
| `combat/pellet-limits.h` | new | 22 |
| `combat/weapon-physical-contact.h` | new | 83 |
| `combat/weapon-quick-hit-state.h` | new | 90 |
| `combat/weapon-spyknife-state.h` | new | 90 |

Batch 4 attempted headers `avatar-movement-cap.h` (117) and
`movement-player-observation.h` (92) were deleted; `avatar-rig.h` and
`movement-types.h` returned to 117 and 92. Batch 5 JSON forward declarations
changed include cost only; affected counts were unchanged by design.

Build attempts:
- Generation 1666 (`7f4cab`, Batch 1): 129 compiled / 668 skipped; compile
  555.506 s / total 588.784 s. First attempt `dedf81` failed on missing direct
  `local-gameplay-readiness.h` in `multiplayer-tick.cpp`, fixed before retry.
- Generation 1670 (`2d03f8`, Batch 3): 93 compiled / 704 skipped; compile
  902.329 s / total 937.522 s. Earlier attempts exposed a namespace-scoped
  `WeaponDefinition` forward declaration and a missing direct
  `weapon-execution.h` include in `server-physical-contact-actors.cpp`.
- Generation 1671 (`a877d9`, Batch 4): 132 compiled / 665 skipped; compile
  2083.238 s / total 2128.666 s; measured then reverted.
- Generation 1672 (`935647`, Batch 5 + Batch 4 revert): 203 compiled / 594
  skipped; compile 1416.935 s / total 1465.336 s.

## Exact changes

- Added `docs/architecture/headers/header-fanout-master-plan.md`,
  `docs/evidence/header-fanout/20261227-master-inventory-baseline.md`,
  `docs/evidence/header-fanout/20261227-master-inventory-final.md`,
  `docs/evidence/header-fanout/20261227-master-plan-results.md`, and
  `docs/evidence/header-fanout/20261227_221727-runtime-proof.md`; linked the
  plan from the issue and appended the decision to
  `docs/architecture/headers/header-hygiene.md`.
- Batch 1 removed unused/overbroad include edges in `physics/config.h`,
  `npc.h`/`npc.cpp`, `multiplayer-context.h`/`.cpp`, `server.h`,
  `simulation-constants.h`, and 13 server TUs, with the direct
  `local-gameplay-readiness.h` include added to `multiplayer-tick.cpp`.
- Batch 3 added `combat/pellet-limits.h`, `combat/weapon-physical-contact.h`,
  `combat/weapon-quick-hit-state.h`, and `combat/weapon-spyknife-state.h`;
  narrowed `weapon-execution.h`, `pellet-pattern.h`, quick-hit/spyknife
  headers, `weapon-system.h`, and `server.h`; added direct includes to
  `weapon-execution.cpp` and `server-physical-contact-actors.cpp`.
- Batch 5 replaced full JSON includes with `nlohmann/json_fwd.hpp` in
  `npc-technique-tuning.h`, `player-avatar-animations.h`,
  `npc-movement-policy.h`, `npc-navigation-settings.h`,
  `weapon-melee-config.h`, `motion-policy.h`, `ui-scale.h`, and
  `ui-typography.h`, adding full JSON includes to implementation/consumer TUs;
  regenerated `config/hot-reload/packet-ledger.json` after include-line shifts.
- Batch 4 split files were removed and `avatar-rig.h`, `movement-types.h`,
  `player-movement-state.h`, and `server.h` restored to the pre-Batch-4 state.
- `config/header-fanout-allowlist.json` maxima were ratcheted to the measured
  generation-1666/1670 counts for the nine improved allowlisted headers; no
  maximum was raised.

## Verification

- `python devscripts/packet_registry_codegen.py --check`: `ok packets=89`.
- `python -m unittest devscripts.quality.test_dependency_graph_gate`: 7 tests
  pass.
- `python devscripts/check-reference-coverage.py` and
  `check-control-coverage.py`: 31/31 consumed, 0 missing.
- Graph gate reports only the nine pre-existing unrelated growth entries; no
  allowlist max was raised; all new headers are below 100 TUs.
- Pinned isolated run `20261227_221727` on generation 1672 (`game-g1672.dll`,
  SHA-256 `a9a9dde4a33619fbefecdef12d31219bf47748166c509e4113df8a30bb4523da`):
  server/client loaded generation 1672; join accepted/playable; 68
  snapshot-apply rows with `snapshots_missed=0`; `agent.move 1 0 60` applied 60
  ticks; both `agent.snapshot` rows reported `model_loaded=true` with 6 parts.
  Server `players_avg_ms` across 87 windows: median 0.9948 ms, p95 2.1584 ms,
  max 4.3383 ms. Run stopped cleanly; PIDs 28064 and 24604 exited.

## Remaining work

Architectural decisions remain for Player/Npc/MultiplayerContext ownership,
NPC aggregate headers, `physics/config.h` tuning split, `map-config.h`,
`effect-part.h`, `structured-log.h` JSON/cold-ABI isolation, and the resident
`IGameTransport` special-member question. Genuine floors and stopping
conditions for every remaining high-fanout header are in the master plan.
