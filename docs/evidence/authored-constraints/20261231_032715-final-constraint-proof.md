# Authored constraints — final acceptance gaps

Date: 2026-12-31. Issue: `issue-eb696e143a41`. Rule: `R-MAP-EDITOR-CONSTRAINT-01`.

This record closes the gaps left by the earlier single-client proof: two-client agreement, real inspector endpoint edit, real UI deletion, and a user-authored Luau script calling `mimita.editor.request`.

## Final single-client proof

- Run: `20261231_032715`; generation **1734**; DLL `build/game/generation-1734/game-g1734.dll`, SHA-256 `0ab06bd9938295045941a989db451ac197a6a26c34bff08d024474fef77adfd9`; build request `build-request-fee91c758a46`.
- Scenario `authored_constraints_playtest_v1`: **PASS 46/46**. Project `game_authoring_constraints_e2e_v10`.
- Journals: `logs/2026-12-31/20261231_032715/client-01/events.jsonl`, `server-01/events.jsonl`, `dev-loop/events.jsonl`.
- Scenario result: `logs/2026-12-31/20261231_032715/scenario-results/authored_constraints_playtest_v1-scenario-authored_constraints_playtest_v1-f94ca6c9.json`.
- Numeric report: `docs/evidence/authored-constraints/20261231_032715-measure.json`.
- Screenshots: `logs/2026-12-31/20261231_032715/client-01/screenshots/1832-authored_point_editor_created.png`, `2452-authored_point_inspector_edit.png`, `905-authored_constraints_playtest_early.png`, `3209-authored_constraints_playtest_late.png`.

### Newly proven interactions

- **Real inspector endpoint edit:** selected `point1` plus two endpoints via editor selection, then used real `agent.gui_button` on `mapeditor_rope_use_selected`. Events: `map-editor.constraint.updated` `point1` `pt_swing_att → pt_anchor_att`, then restored `pt_anchor_att → pt_swing_att` through a second real click.
- **User-authored Luau script:** saved `scripts/constraint_luau.luau` with `-- @context client` and capabilities `editor.request, creative.submit, log.event`. The script called `mimita.editor.request({op='world.constraint_create', ...})`, creating `luau_temp` and emitting `luau.script.event` `constraint.luau.created`. `world.inspect luau_temp` returned Rod `rest_length=4.0`.
- **Real UI deletion:** selected `luau_temp` and sent real `agent.input key DELETE tap`; event `map-editor.object.deleted` kind `rod` id `luau_temp`; subsequent inspect rejected `not_found`. The proof script was replaced with a no-op before save so reopen did not recreate it.
- Save/reopen and all previous negative/update/delete checks remain in the 46 assertions.

### Numeric Play Test result (148 samples per constraint)

- Point: settled and full-run anchor max **0.01853 m**; fixed from the 0.64 m tumbling transient by full inverse-mass/inertia position projection.
- Rod: max distance error **0.0 m** (distance range 5.0–5.0), body rotates freely.
- Spring: 50 direction reversals; settled distance range **0.02336 m**.
- Hinge: anchor **0.0 m**, axis error **0.01978°**.
- Motor: anchor/axis **0.0**, settled mean relative angular speed **2.0 rad/s** against target **2.0**.
- Weld: full-run anchor max **0.01457 m**, settled **0.00603 m**, orientation max **0.26393°**.
- Rope: within 20 m + 0.25 m tolerance for all samples; settled range 0.00489 m.
- No non-finite samples, no crash.

## Two-client agreement

- Run: `20261231_031205`, isolated test run with server-01, client-01, and client-02; generation **1733**, DLL SHA-256 `eedbf9af098aae2ad5cb7b2b36bd4e434079422483bb5efc1879e7143fae8cf5`.
- Map fixture: `config/maps/authored_constraints_proof.json` and `assets/maps/authored_constraints_proof.glb`, generated from the saved authored constraint project so the server and both clients load the same authored constraint data.
- Journals: `logs/2026-12-31/20261231_031205/server-01/events.jsonl`, `client-01/events.jsonl`, `client-02/events.jsonl`.
- Both clients reported `remote_players=1` and received physical entity mirrors. Server `editor.constraint.sample` events show the authoritative constraints (for example motor relative angular speed 2.0 rad/s with zero anchor and axis error over the run).
- `physical_entity.list` events were queued to both clients at `03:17:36.209Z` and `03:17:36.395Z` (186 ms command processing offset):
  - All eight non-motor mirrored bodies matched between clients to ≤ **0.0081 m** (point, rod, spring, hinge, both weld parts, rope, ball; exact 0.0 m for most).
  - Motor body: both clients measured orbit radius **1.000 m** around the authored pivot and angular velocity **[0, -2.0, 0] rad/s**, matching the server's 2.0 rad/s hinge motor target. Position phase differed only by the 186 ms sampling offset, so the two clients are tracking the same orbit with the same speed.
- Cleanup: the isolated run was stopped through root dev-loop (`--stop-test-run 20261231_031205`), no failures.

## Remaining limitations

- The two-client server map run is a dedicated fixture loaded by server and clients; editor Play Test with a remote client joining the listen-server room was not separately scripted.
- The server fixture's spring body slept at the initial distance, so the spring oscillation proof remains the single-client Play Test run above.
- Break force/torque limits for impulse constraints, closed constraint loops, and human Gate 2 acceptance remain open.
