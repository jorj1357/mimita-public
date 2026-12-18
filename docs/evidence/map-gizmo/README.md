# Map gizmo Gate 1 evidence (generation 1372)

Pinned DLL: `build/game/generation-1372/game-g1372.dll`
SHA-256: `96f12b9ff7334c472e349167bb839580650578e8322cfe9fa1ac8c5947c83c65`

Every scenario below was an isolated visible run launched through
`python devscripts/dev-loop.py --scenario-file ...` with
`"game_generation": 1372`, `"visibility": "visible"`, muted test audio, and
resolution pinned to 1024x768 by the scenario setup step. Each scenario log
loaded generation 1372, had no `game.generation.restored` fallback event, and
had no `process.crash` event.

| Scenario | Run ID | Assertions | Verdict |
|---|---|---|---|
| `gizmo_pilot_v1` | `20261217_230012` | 2/2 | PASS |
| `gizmo_tools_visibility_v1` | `20261217_230038` | 12/12 | PASS |
| `gizmo_input_ownership_v1` | `20261217_230108` | 10/10 | PASS |
| `gizmo_transform_probe_v1` | `20261217_230137` | 3/3 | PASS |
| `gizmo_move_v1` | `20261217_230214` | 10/10 | PASS |
| `gizmo_scale_v1` | `20261217_230243` | 5/5 | PASS |
| `gizmo_rotate_v1` | `20261217_230311` | 7/7 | PASS |
| `gizmo_persistence_v1` | `20261217_230334` | 4/4 | PASS |
| `gizmo_navigation_clipboard_v1` | `20261217_230403` | 6/6 | PASS |
| `gizmo_gate1_final_v1` | `20261217_230429` | 18/18 | PASS |

Total: **77/77 assertions passed across 10 scenarios**.

- `summary.json` contains compact measured observations (commits, preview
  update counts, state snapshots, cursor states, ownership owners, paste and
  save results, and per-scenario generation/fallback/crash checks).
- `results/` contains the scenario-result JSONs produced by the root dev-loop.

Static/mutation contract check:
`python devscripts/quality/test_map_gizmo_contract.py` → PASS.

Source journals for the runs above live under
`logs/2026-12-17/<run_id>/client-01/events.jsonl`.

The implementation report is
`docs/investigations/2026-12-17-map-gizmo-implementation.md`; the capability
matrix is `docs/investigations/2026-12-17-map-gizmo-capability-matrix.json`.
Gate 2 human playtest instructions are in
`config/world-projects/templates/gizmo-playground/README.md`.
