# Header fan-out master plan measured results

Master plan: `docs/architecture/headers/header-fanout-master-plan.md`
Issue: `issue-25f5d7eea1d8`

## Canonical before/after counts

Baseline: generation 1664, attempt `game-dll-20261227T192825692617Z-737298`,
716 sources / 736 headers / 0 stale.
Final measured: generation 1672, attempt
`game-dll-20261227T214926989691Z-935647`, 716 sources / 740 headers / 0 stale.

| Header | Before | After | Batch |
|---|---:|---:|---|
| `physics/chunk-size.h` | 117 | 1 | 1 |
| `debug/debug-visuals.h` | 134 | 70 | 1 |
| `input/input-frame.h` | 147 | 86 | 1 |
| `network/local-gameplay-readiness.h` | 89 | 2 | 1 |
| `network/game-transport.h` | 139 | 98 | 1 |
| `network/simulation-constants.h` | 80 | 22 | 1 |
| `combat/weapon-definition.h` | 161 | 119 | 3 |
| `entities/actor-body.h` | 92 | 83 | 3 |
| `combat/pellet-pattern.h` | 86 | 5 | 3 |
| `combat/weapon-execution.h` | 83 | 19 | 3 |
| `combat/weapon-quick-hit.h` | 90 | 2 | 3 |
| `combat/weapon-spyknife.h` | 90 | 2 | 3 |
| `combat/pellet-limits.h` | — | 22 | 3 |
| `combat/weapon-physical-contact.h` | — | 83 | 3 |
| `combat/weapon-quick-hit-state.h` | — | 90 | 3 |
| `combat/weapon-spyknife-state.h` | — | 90 | 3 |
| `entities/avatar-rig.h` | 117 | 117 | 4 reverted |
| `physics/movement/movement-types.h` | 92 | 92 | 4 reverted |

Batch 5 changed JSON header parsing cost only; affected TU counts for
`npc-technique-tuning.h` (97), `player-avatar-animations.h` (28),
`npc-movement-policy.h` (23), `npc-navigation-settings.h` (21),
`weapon-melee-config.h` (15), `motion-policy.h` (13), `ui-scale.h` (15), and
`ui-typography.h` (12) are unchanged by design.

## Build attempts

- Batch 1: generation 1666, attempt `7f4cab`; first attempt `dedf81` failed on
  the missing direct `local-gameplay-readiness.h` include in
  `multiplayer-tick.cpp`, fixed before retry. 129 compiled / 668 skipped;
  555.506 s compile / 588.784 s total.
- Batch 3: generation 1670, attempt `2d03f8`; failed attempts `5fe6`, `6b23`,
  `f5bffd` exposed a namespace-scoped `WeaponDefinition` forward declaration
  and a missing direct `weapon-execution.h` include in
  `server-physical-contact-actors.cpp`. 93 compiled / 704 skipped; 902.329 s
  compile / 937.522 s total.
- Batch 4: generation 1671, attempt `a877d9`; 132 compiled / 665 skipped;
  2083.238 s compile / 2128.666 s total. Reverted because replacement headers
  measured 117 and 92 TUs.
- Batch 5 + revert: generation 1672, attempt `935647`; 203 compiled / 594
  skipped; 1416.935 s compile / 1465.336 s total.

Generated graph gate reports only the nine pre-existing unrelated growth entries
(`pch.h`, `structured-log.h`, `packet-header.h`, `ui-system.h`, `terminal.h`,
`game-state.h`, `camera.h`, and two host ABI headers); no new task header is over
100 TUs and no allowlist maximum was raised.

## Tests and runtime proof

- `packet_registry_codegen.py --check`: `ok packets=89` and unchanged generated
  header after ledger regeneration.
- `python -m unittest devscripts.quality.test_dependency_graph_gate`: 7 tests
  pass.
- Reference/control coverage: 31/31 consumed, 0 missing.
- Pinned isolated run `20261227_221727` on generation 1672: server/client loaded
  generation 1672; join accepted/playable; 68 snapshot-apply rows with
  `snapshots_missed=0`; `agent.move 1 0 60` applied 60 ticks; both snapshots
  logged `model_loaded=true` with 6 parts. Server `players_avg_ms`: median
  0.9948 ms, p95 2.1584 ms, max 4.3383 ms (87 windows). Evidence:
  `docs/evidence/header-fanout/20261227_221727-runtime-proof.md`.
