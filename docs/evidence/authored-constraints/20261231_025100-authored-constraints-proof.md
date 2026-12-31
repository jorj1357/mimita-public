# Authored physical constraints — Play Test proof

Date: 2026-12-31. Issue: `issue-eb696e143a41`.
Rule: `R-MAP-EDITOR-CONSTRAINT-01` in `docs/specs/entity-editor/entity-editor.md`.

## Identity

- Final isolated run: `20261231_025100`, scenario `authored_constraints_playtest_v1`, verdict **PASS 40/40**.
- Build request: `build-request-4ff4280e8e7e`; generation **1732**; attempt `game-dll-20261231T024557406720Z-21ff49`.
- DLL: `build/game/generation-1732/game-g1732.dll`, SHA-256 `f6692467844145cf5a2ee8d04447fcd35db5a1fb6f2d5e916a2d5469b547f0d7`.
- Project: `game_authoring_constraints_e2e_v7`; saved version `0542f5f43942bbcf8cf67664cce008aa4368f06f77b9b483300d230afb57c31e`; map hash `891ee696beb15297ee6b713c118b70d16faa105bb6aa6a5c4c80f9e29d3f7834`; 22 blocks.
- Journals: `logs/2026-12-31/20261231_025100/client-01/events.jsonl`, `logs/2026-12-31/20261231_025100/server-01/events.jsonl`, `logs/2026-12-31/20261231_025100/dev-loop/events.jsonl`.
- Scenario result: `logs/2026-12-31/20261231_025100/scenario-results/authored_constraints_playtest_v1-scenario-authored_constraints_playtest_v1-b6e5c999.json`.
- Numeric report: `docs/evidence/authored-constraints/20261231_025100-measure.json`.

## What the run did

1. Created `game_authoring_constraints_e2e_v7` from `gizmo-playground`.
2. Selected two authored attachment endpoints and created **Point `point1` through real Map Editor pointer input**: real right-click opened the world context menu, real `agent.gui_button` clicks selected `mapeditor_context_add_object` and `mapeditor_add_object_Point`. The created event and editor screenshot contain the Point row and properties.
3. Used the shared `editor` command / `editor.request` handler (the same handler Luau `mimita.editor.request` calls) to create Rod `rod1`, Spring `spring1`, Hinge `hinge1`, Motor `motor1`, Weld `weld1`, and legacy Rope `rope1` through `world.constraint_create`/`world.connect`.
4. Verified update/delete: created temporary `temp_edit`, changed its `rest_length` to 6.0, deleted it, and confirmed `world.inspect` returned not found.
5. Verified negative cases: missing endpoint, self endpoint, constraint loop, negative spring stiffness, zero hinge axis, zero motor max force, invalid update of `spring1`, and inspect-after-delete all rejected with unchanged records. No rejected id appeared in the saved map; runtime still had exactly 7 constraints.
6. Saved, reopened the same project, inspected all seven constraints with matching types/parameters, then entered actual Play Test.
7. After `map-editor.playtest.started` and runtime generation with `constraint_count=7`, teleported the player to the spectator platform, applied a real look input, and captured early and late Play Test screenshots:
   - `logs/2026-12-31/20261231_025100/client-01/screenshots/1783-authored_point_editor_created.png`
   - `logs/2026-12-31/20261231_025100/client-01/screenshots/947-authored_constraints_playtest_early.png`
   - `logs/2026-12-31/20261231_025100/client-01/screenshots/3310-authored_constraints_playtest_late.png`
8. Sampled 148 Play Test samples per constraint (`playtest_active=true`, `simulation_paused=false`), ticks 0–882. Return/reset sample excluded from the settled window. No non-finite values and no crash.

## Measured results

`settled` = final quarter of Play Test samples before return reset. Full-run maxima are shown separately.

| Constraint | Measured result | Spec check |
|---|---|---|
| Point | settled anchor error 0.0 m; full-run peak 0.02295 m; pendulum moved 1.67 m and damping reduced late angular speed to 0.019 rad/s mean | PASS |
| Rod | distance 5.0–5.03695 m, max error 0.03695 m over all samples; body swept 9.99 m | PASS (≤0.05 m) |
| Spring | distance reversed direction 48 times; late-window distance range 0.03703 m around the gravity equilibrium 8.5 m (rest 5 + mg/k with gravity 70); settled position stable | PASS (position settling ≤0.05 m) |
| Hinge | anchor error 0.0 m and axis error 0.0°; body swung through 1.98 m of motion | PASS |
| Motor | anchor error 0.0 m, axis error 0.0°; settled mean relative angular speed 2.0 rad/s against target 2.0 rad/s | PASS |
| Weld | settled anchor drift 0.00174 m and orientation error 0.0°; transient max 0.02111 m / 0.532° during fall/landing with full recovery | PASS |
| Rope (regression) | max endpoint distance 20.09424 m for 20 m limit; within 0.25 m tolerance for all samples | PASS |

## Fixes made from earlier runs

- Run `20261231_022649` (gen 1728): rod/weld/rope passed; Point/Hinge/Motor exceeded anchor tolerance because velocity-level Baumgarte bias left steady gravity-step error. A first iteration increase alone did not fix it.
- Run `20261231_024251` (gen 1731): heavier motor rig collided with its anchor and motor torque was below the gravity torque. Scenario rig geometry and mass were adjusted; this was test-rig configuration, not a solver weakening.
- Run `20261231_024713` (gen 1732): Point/Hinge velocity solve switched to zero Baumgarte bias plus direct translational anchor projection after the velocity solve. This removed the gravity-step anchor error and velocity jitter without injecting kinetic energy. Fixed/Weld keeps its bounded reference-frame correction and passes.
- Invalid-parameter negative cases were initially rejected as cycles because they reused connected endpoint pairs; the scenario was corrected to use unconnected pairs, exercising the intended parameter validation.

## Remaining limitations

- **Remote two-client agreement is not yet proven.** This run is a single isolated visible client plus its local server process; the server journal had no authored physics samples because the project is client-local. Closing `issue-eb696e143a41` still requires a real remote-client run showing the replicated constrained bodies agree.
- Manual property-entry editing in the inspector and real UI deletion were not separately exercised; creation was via real Map Editor controls, while update/delete and all parameter edits were via the shared `editor` command / `editor.request` handler (the same handler Luau `mimita.editor.request` calls). A separate user-authored Luau script invocation of `mimita.editor.request` was not run in this scenario.
- Break force/torque limits are not exposed for point/hinge/motor/rod/weld; only Spring retains its existing break-force path.
- Closed constraint loops are rejected in this initial two-body scope.
- Human visual acceptance (Gate 2) is still open.
