# RL physics evidence-driven handoff — natural settling first, then wheels, walls, powerslide, ball, camera

**Date:** 2026-12-06
**Agent:** `rl-physics-handoff`
**Branch / checkout:** `codex/creative-studio`, `C:\mimita-v9`
**Issue:** `issue-9a83c12db29a` (RL freeplay car+ball 1:1 contract); parent `issue-e5a086b0a441`; settling history `issue-a4958b2df5e5`
**Behavior spec:** `docs/specs/vehicles/rl-freeplay-1to1.md`
**Supporting specs:** `docs/specs/vehicles/rocketsim-parity.md`, `docs/specs/vehicles/rocket-league-recovery-plan.md`, `docs/specs/vehicles/bullet-vs-mimita-parity-audit.md`
**Previous handoff:** `docs/handoffs/2026-12-05-rl-physics-wheel-ball-effects-handoff.md`
**Current published build:** EXE artifact `2026-12-06T14:16:35.666221Z:904e74fb...`; game-DLL generation 1065; source generation 28
**Current live run observed:** `20261206_163217_01`, PIDs 26128/26944, `rl_arena`, `vehicle_freeplay`
**Status:** audit + implementation handoff. No physics code was changed by this handoff activation.

## 0. Read this first

Read `AGENTS.md`, `docs/ROUTER.md`, this handoff, and `docs/specs/vehicles/rl-freeplay-1to1.md` before touching physics. Then run:

```powershell
python devscripts/agent-coord.py begin --agent <your-agent> --issue issue-9a83c12db29a
python devscripts/agent-coord.py sync --agent <your-agent>
python devscripts/dev-loop.py --status
python devscripts/evidence-watch.py list --json
```

Do not adopt, stop, or relaunch the live run unless you own it. The live run at the time of this audit is another agent's run.

## 1. Canonical RL test map

**Canonical map for all Rocket League physics work: `rl_arena`.**

Do **not** use `arena1` or `arena2` as proof of Rocket League physics behavior. They remain valid for non-RL vehicle-arena probes only when the scenario explicitly says it is testing generic arena geometry and does not claim RL parity.

The mismatch found in the audit and the cleanup applied in this activation:

- `devscripts/dev-profiles/vehicle-freeplay.json` had `"map": "arena2"`; changed to `rl_arena`.
- `devscripts/dev-launch-modes.json` mode 65 (settling fuzz) had `client_args: ["--map", "arena2"]`, `"map": "arena2"`, `"expect_map": "arena2"`; changed to `rl_arena`.
- `rocket_settle_fuzz_v1.json` had no explicit map and therefore used mode 65's `arena2`; added `"map": "rl_arena"`.
- `rocket_wall_ceiling_v1`, `rocket_goal_curve_v1`, and `rocket_boost_smooth_v1` explicitly launched/expected `arena2`; changed to `rl_arena`.
- `dev-loop.py` now rejects a `rocket_*` scenario whose requested map is not `rl_arena` and forces `desired_map = "rl_arena"` before isolated-run startup.
- Mode 60 (the normal RL freeplay launch) already correctly uses `rl_arena`.

### How to make this stay accurate

Use these layers, not memory:

1. **One normative rule in the authoritative RL spec**
   `docs/specs/vehicles/rl-freeplay-1to1.md`: every RL scenario and proof run uses `rl_arena`; `arena1`/`arena2` results are not RL proof.
2. **One route line in `docs/ROUTER.md`**
   The row for Rocket League physics says the canonical map is `rl_arena` and points to the RL spec. This is the one place every agent is already required to read.
3. **Machine enforcement in the scenario runner**
   For scenario ids beginning `rocket_`, reject a launch whose resolved map is not `rl_arena`; a future reviewed exemption would need an explicit code change, not a stray JSON field. Record the required map in the scenario result. This prevents a future file edit from silently reintroducing `arena2`.
4. **Runtime identity check**
   Scenario start and result must include `run.json` map/mode and must fail `rocket_*` if the actual runtime map is not `rl_arena`, not only if the requested launch map is.

Do not add a second map list. The scenario runner and the RL spec are the owners. `arena2` geometry probes may remain for generic vehicle-arena work, but they must not be named or reported as RL physics proof.

## 2. Audit findings

### 2.1 Runtime evidence volume

The live run was measured read-only:

- 3.2 GB of journals across client/server/dev-loop.
- 1,110,254 events over 2055.6 s: about 540 events/s and 1.6 MB/s.
- `vehicle.physics.tick`: **542,983 events / 2.5 GB / 77.3%** of all journal bytes; about **264/s**.
- Other heavy events: `vehicle.bounce` (127.7 MB), `vehicle.attitude` (92.9 MB), `vehicle.state` (76.7 MB), `vehicle.wheel.contact` (51.9 MB).

This trace is too expensive to leave on by default. A 100 MB journal cannot produce a compact result while 77% is a per-tick trace. Gate `vehicle.physics.tick` behind an explicit trace switch and keep a bounded opt-in trace for deep diagnosis.

**Conflict to resolve before gating:** the 2026-12-06 decision log in
`rl-freeplay-1to1.md` says “journal visibility, not trace reduction” and leaves
`vehicle_physics` trace on by creator choice. Do not silently turn it off.
Either (a) make the trace explicit opt-in while preserving the existing
full-trace path for a named diagnostic run, or (b) get a new creator decision.
The goal to reduce logging overhead does not erase the earlier creator choice.

### 2.2 Existing scenario suite

All 15 `devscripts/scenarios/rocket_*.json` files parse with `dev-loop.py --scenario-file ... --scenario-explain` (exit 0). They do not currently prove the reported behavior.

Observed in the live run:

- `scenario.*` records: 0.
- `vehicle.fuzz.report`: 0.
- `vehicle.rest.edge`: 0.
- `vehicle.side.recovery`: 0.
- `vehicle.landing.edge`: 18.
- `arena.ball.soft_correct`: 257.
- `arena.ball.hard_resync`: 7.
- `vehicle.contact.manifold`: 52.

The suite is not being executed in the current run, and the current run is not a settling/landing proof run.

### 2.3 Test defects that must be fixed before trusting a pass

1. **`rocket_settle_fuzz_v1` uses `arena2`.** It must use `rl_arena`.
2. **The fuzz test does not reset to a known upright state between kicks.** It can repeatedly kick a car that is already on its side, so it measures a stable side face rather than edge/corner-to-wheels settling.
3. **The fuzz test has no per-trial seed/initial state.** `vehicle.fuzz.report` is cumulative. A failed trial cannot be reproduced.
4. **The timeout path is not a failure.** A car that never satisfies the 0.5 m/s settle gate is kicked again by `vehicle.fuzz.timeout`; no failed trial is counted.
5. **`rocket_settle_fuzz_v1` accepts 4 kicks and 2 wheel landings.** That is far too weak for "never rests on an edge/corner/side" and does not require all four wheels.
6. **`rocket_landing_tilted_v1` asserts absence of `vehicle.rest.tilted`.** That event is not emitted in current source. The assertion is vacuous.
7. **A true side rest cannot sleep as a vehicle chassis.** `PhysicalEntitySystem::advanceKinematics` sets `allowSleep = fabs(up.z) >= e.restingUprightDot` (default 0.985). `vehicle.rest.edge` only covers near-upright partial-wheel cases. A side rest stays awake and can be invisible except through `vehicle.state`/fuzz classification.
8. **`dev-loop.py::_evaluate_assertions` treats `event_field_at_least` and `event_field_at_most` as "any" sample.** A range/speed assertion can pass on one good sample while the rest fail. "All" semantics exist only for `event_field_all_*`.
9. **`rocket_landing_flat_v1` asserts every `vehicle.landing` is fully upright with mask 15.** It needs a `where` filter or a per-trial result; otherwise an unrelated wall/partial landing in the same run can fail or pass the wrong population.
10. **`rocket_ball_hit_v1` only checks event presence.** It has no impulse, bounce-height, roll-decay, spin, repeated-hit, or dribble assertion.
11. **`rocket_ballcam_v1` only checks toggles.** It does not measure camera height, collision probe distance, or clipping.
12. **`rocket_wall_ceiling_v1`, `rocket_goal_curve_v1`, and `rocket_boost_smooth_v1` use `arena2`/reused runs.** They are not RL-arena proof.
13. **No scenario records build/generation/seed/initial state/first divergence.** The requested result contract is not implemented.

### 2.4 Source-level facts and hypotheses

These are hypotheses to test, not accepted causes:

- `solveEntityWorldContacts` clusters contacts within **12 cm**, caps at **4 clusters**, averages contact points, uses **8 iterations**, and keys warm-start impulses by body + triangle + 2 cm quantized local point.
- Bullet keeps persistent manifolds and does not collapse all nearby triangle contacts into a 12 cm average. The cluster point average can move a lever arm and remove tipping torque.
- The Octane hitbox is offset **+0.20755 m** above the body origin while COM is local `(0,0,0)`. For a pure side rest, the COM is about **1.4 cm outside** the side support face. That geometry is unstable; a side rest is evidence that contact/suspension/solver behavior is holding it up, not proof that the car should rest there.
- `rlParityWheels` uses three rays per wheel and applies suspension/pushback/friction in compute-then-apply phases. This needs measured comparison at 0–45° landings; it is not proven wrong from source alone.
- `vehicle.stick` has a 7-tick contact-loss grace for wall/ceiling transitions. The grace can hide a missing ray or a normal discontinuity; test it with grace disabled before tuning adhesion.
- `arena-ball` currently sets `maxAngularSpeed = 66.0` and angular damping `0.03`. RocketSim caps ball angular speed at **6 rad/s** (`RLConst.h`) and uses linear drag `0.03`; this is a concrete divergence to test, not a value to change blindly.
- The existing solver already has warm start, per-point lever arms, friction clamp, restitution threshold, and linear+angular sleep. Do not re-add those as if missing; test the actual behavior.

## 3. Test result contract

Extend the existing scenario/result schema; do not create a second runner.

Every trial result must contain:

```json
{
  "test_id": "vehicle.corner_settle",
  "build_id": "...",
  "game_generation": "...",
  "source_revision": "...",
  "run_id": "...",
  "map": "rl_arena",
  "seed": 12345,
  "initial_state": {},
  "input_script": [],
  "expected": {},
  "observed": {},
  "result": "FAIL",
  "first_divergence": {},
  "evidence": [],
  "reproduction": {}
}
```

Rules:

- Missing evidence is `INCONCLUSIVE` or `FAIL`, never `PASS`.
- A scenario with zero matching samples is not a pass.
- Assertions that reference a nonexistent event are rejected at scenario load.
- “At most” means every matching sample.
- The result must identify the first tick and owner of divergence.
- Raw detailed evidence stays in `events.jsonl`; the compact result names the relevant event rows and measurements.

## 4. Execution plan

### Phase 0 — Baseline and isolation

1. Preserve the existing live run.
2. Start one isolated test run pinned to the actual published EXE and game DLL.
3. Execute all 15 existing RCK scenarios on `rl_arena` and persist baseline PASS/FAIL/INCONCLUSIVE/BLOCKED.
4. Record which scenarios cannot detect the target bug. Do not claim a pass as proof.

### Phase 1 — Evidence and test infrastructure first

Do this before physics edits:

- Gate `vehicle.physics.tick` behind an explicit trace switch; no default 2.5 GB trace.
- Add a compact RL preset to `measure-events.py` for landing, wheel, manifold, rest, and ball metrics.
- Fix `_evaluate_assertions` “any” vs “all” semantics and add a range assertion.
- Reject scenarios whose event names do not exist in source.
- Add build/generation/seed/initial-state/first-divergence fields to the scenario result.
- Add a compact per-trial event (`physics.trial.*` or the existing scenario-step schema) so a 100 MB journal yields a small result.
- Enforce `rl_arena` for `rocket_*` scenarios in the runner and in the result map check.

Acceptance: a deliberately broken landing/settling case fails; a known-good case passes; raw journal can be deleted after the compact result is persisted.

### Phase 2 — Generic box settling harness

Use the production `PhysicalEntitySystem` contact solver, not a duplicate.

- Trial: one box, flat surface, explicit position/orientation/velocity, mass/inertia/COM, seed.
- Matrix: 0°, 5°, 10°, 15°, 20°, 30°, 45°, 90°, 135°, 180°; several drop heights and spins; flat floor and a triangle seam.
- Record per tick: contacts, points, normals, penetration, triangle, cluster id, normal/tangent impulse, lever arm, angular velocity, sleep.
- Compare equivalent Bullet 3.24 cases.
- Test one variable at a time: no 12 cm clustering, no point averaging, 8 vs 10 iterations, larger cluster cap, point-only key, no warm start, positional correction on/off.
- Find the first divergence before changing production.

Acceptance: a centered-COM box may rest on a stable face; a car-offset-COM box must not remain on an unstable side/edge. Deterministic seed reproduces the failure. No recovery force makes it pass.

### Phase 3 — Natural vehicle settling

- Add `rocket_settle_natural_v1` with controlled drops and zero input.
- Disable `vehicle.side.recovery`, `vehicle.settle.roll`, and throttle auto-roll for the natural arm.
- Classify sustained rest from state samples: low linear/angular speed for a fixed window, then wheels/roof/side/nose/tail.
- Require wheels or roof; side/edge/corner is a failure.
- Run hundreds of deterministic trials, not a handful.
- Inspect `vehicle.contact.manifold`/`vehicle.contact.torque` at the first tick the car stops tipping.
- Fix the shared contact owner once. Do not add recovery torque to hide the solver.

Acceptance: no artificial recovery events; original seed/initial state fails before the fix and passes after; first divergence names the owner.

### Phase 4 — Wheel contact and angled landings

- `rocket_landing_matrix_v1` at 0°, 5°, 10°, 15°, 20°, 30°, 45°.
- Record first contact (chassis vs wheel), wheel mask, ray hit/distance/normal, suspension length/load, penetration, impact speed, upward rebound.
- Run independent wheel radius/reach/width scale variants and one-ray vs three-ray comparison in the harness.
- Adopt a change only if the first divergence shows the ray/reach/width is the cause.

Acceptance: a physically reasonable wheel contact registers, chassis does not win first, and there is no upward wheel-ground bounce.

### Phase 5 — Wall and ceiling transitions

- Use `rl_arena`.
- Record which wheel loses contact first, its ray result, normal, suspension force, chassis contact, and grace state.
- Test with the 7-tick grace disabled.
- Compare to RocketSim wheel contact/sticky force.
- Fix the first missing contact/normal discontinuity; do not increase adhesion to hide it.

### Phase 6 — Powerslide

- Scripted full-throttle/no-boost 180° turn.
- Measure heading, radius, yaw rate, lateral/longitudinal speed, handbrake ramp, steering angle, and per-wheel impulses.
- Compare to RocketSim; find the first divergence. The current direct drive-delta path vs friction-limited longitudinal path is a candidate, not a proven cause.

### Phase 7 — Ball physics, then networking

Physical first, no networking:

- free fall, bounce height, rolling decay, angular velocity, car-to-ball impulse, repeated hits, dribbling.
- Compare ball 66 rad/s cap and angular damping against RocketSim 6 rad/s and drag-only.
- Then compare client prediction/server authority, contact ownership, duplicate contacts, snapshots, reconciliation, soft corrections, hard resyncs.
- Fix simulation divergence before smoothing corrections.

### Phase 8 — Camera

Separate from physics. Add a configurable vertical camera offset in the existing camera/profile owner. Verify controls, ball cam, collision probe, and clipping are unchanged.

### Phase 9 — Permanent regression and autonomous loop

For every verified fix:

1. Add a pinned scenario/trial with exact seed and initial state.
2. Record expected/observed/first divergence/evidence/reproduction.
3. Run the affected suite, not only the new test.
4. Update issue, proof ledger, regression record, and changelog.
5. Use the root dev-loop build approval protocol; delegate build waiting to a subagent; read the postmortem.

## 5. Immediate next actions, in order

1. **Canonical map cleanup — done in this activation.** Profile, mode 65, the four affected scenarios, the RL spec, and the router now use/require `rl_arena`; the runner rejects a non-`rl_arena` `rocket_*` request. Re-run `--scenario-explain` and validate JSON before the first baseline.
2. **Evidence slice:** resolve the trace decision conflict, fix assertion semantics, add compact result schema and negative control.
3. **Baseline:** run all 15 `rocket_*` scenarios on `rl_arena` in an isolated pinned run; record baseline.
4. **Box probe:** add the production-solver box harness; run the orientation matrix; compare Bullet; identify first divergence.
5. **Vehicle settle:** natural no-input matrix with recovery disabled; fix the shared contact owner; add permanent regression.
6. Then wheels, wall transitions, powerslide, ball, networking, camera.

## 6. Build and run protocol

- Root dev-loop is the only builder.
- Before the first DLL compiler-input save: `build-note.py`.
- File a durable request with `agent-coord.py build request --auto ...`.
- Only an approved request may build: `dev-loop.py --request agent-build --build-request <request>`.
- Do not start a second build while one is approved/queued/building.
- Do not block the main agent on a multi-minute build; use a background subagent and resume on its completion.
- After a build, read `game-generation.ready.postmortem`, append the measured cause to the issue, and act on the largest cause.
- Isolated runs pin the EXE artifact and game-DLL generation; never use another owner's live run for proof.

## 7. File ownership and safety

- This handoff was written by `rl-physics-handoff`; no physics source was changed.
- The next agent should claim the relevant issue/task before editing.
- Do not edit another agent's leased file.
- Do not stop, adopt, or relaunch the current live run unless ownership is proven or the user explicitly asks.
- Do not use `arena1`/`arena2` as RL proof.
- Do not add artificial righting, adhesion, or recovery to make a test pass.
- Do not claim human acceptance from journal events alone.

## 8. Coordination state at handoff

- `agent-coord sync` showed no active leases at the time of the audit.
- The existing live run is another agent's active run; preserve it.
- The current open issue for this work is `issue-9a83c12db29a`; the settling history issue is `issue-a4958b2df5e5`.
- All 15 `rocket_*` scenarios parse, but none are proven on `rl_arena` in this audit.
- No new physics build was requested by this handoff.

## 9. Known limits

- This handoff does not claim any physics fix.
- It does not claim that `rl_arena` scenarios will pass after retargeting; they must be re-baselined.
- It does not prove that the cluster/manifold hypothesis is the cause; the box harness must identify the first divergence.
- It does not establish camera height, powerslide radius, ball parity, or networking reconciliation.
- The current live run's `vehicle.physics.tick` volume is measured, not fixed.
- The canonical map change is a test/evidence policy change, not a physics behavior change.

## 10. Execution state — 2026-12-06 18:05Z

- **Assertion/result contract implemented under `R-RL-SCENARIO-01`.** Explicit `any`/`all`/`last`/
  `between` numeric modes replace the ambiguous `event_field_at_*` aliases in
  `rocket_*` scenarios; legacy use is rejected. Scenario load now rejects an
  unknown event name, a non-`rl_arena` rocket map, an empty assertion list, and
  an unknown assertion type. The compact result file carries the requested
  top-level contract aliases and journal references. Tests:
  `python -m unittest devscripts.quality.test_dev_loop_scenario_contract -v`
  (9/9 pass).
- **Baseline pinned on `rl_arena`, generation 1067.** 15 scenarios were run.
  `rocket_settle_fuzz_v1` FAIL (33 kicks, 14 reports, side/tilted rests,
  19 timeouts); `rocket_rigidbody_settle_v1` FAIL; `rocket_ball_hit_v1` and
  `rocket_goal_curve_v1` FAIL; 11 command-driven scenarios INCONCLUSIVE because
  isolated command delivery timed out. The actual run map is `rl_arena` for all.
- **Box first divergence found.** `rocket_rigidbody_settle_perturbed_v1`
  (47.3°, +0.2 rad/s roll) still falls back to an edge: tick 60 face alignment
  ~0.714, tick 1200 sleeping=false, face_supported=false. The flat control is
  face-supported but sleeping=false. Runs:
  `20261206_174951`, `20261206_180156`.
- **Command delivery is PROVEN on generation 1071.** Run `20261206_185745`
  (isolated, `rl_arena`, mode 60) logged three `dev-loop.command.delivered`
  rows from `executeAgentCommandFile` in
  `src/engine/whole-game-entry.cpp`. The game-owned-frame reader works; the
  `MIMITA_GAME_AGENT_COMMAND_FILE` env path is the one that delivers.
  Build history: the first request died at the stale packet-ledger codegen
  preflight (filed as `issue-209f91471708`); the second died on another
  agent's `music-manager.cpp` `.string()` compile error, repaired minimally;
  generation 1071 then published with both changes. Verify contents with the
  DLL string check or the `dev-loop.command.delivered` event, not
  `current.json.changed_sources` (it listed only the music file).
- **First held-input ball hit measured.** Scenario `rocket_ball_hit_v1` now
  re-issues throttle every 1.5 s because `VehicleSystem::setInput` only holds
  a 2 s override. Run `20261206_190537` PASS (4/4). First hit: car 9.710 m/s,
  ball 0 -> 10.234 m/s with a 26.8 deg-up normal; second: car 9.483 m/s,
  ball 6.092 -> 9.324 m/s. Extract:
  `logs/2026-12-06/20261206_190537/ball-hit-summary.json`. This is a
  measurement, not a parity verdict; the upward normal and 0.33-0.41 m client
  position error still need RocketSim comparison.
- **No physics behavior change** was made by this activation. `src/physics/
  physical-entity.cpp` had concurrent edits during a separate build attempt;
  the 1067 generation is the box-harness candidate that produced this evidence.
  The box edge/sleep divergence and the ball-impulse comparison remain the
  next physics work, and `physical-entity.cpp` is still owned by
  `payload-pose-fix`.
- **Live run preserved.** At 18:05Z the shared live run was
  `20261206_170635` (`mimita-pipes`, `payload`, server PID 24780); it was not
  adopted, stopped, or reused. All RL tests above used isolated runs.

## 10a. Next physics slice — box instrumentation and material-matched friction

Hypothesis (2026-12-06, `rl-physics-evidence`): the box harness's edge body
balances because the scenario uses `friction=0.6`, not because the solver
wrongly kills rotation. For a box on an edge the required static friction is
`tan(atan(horizontal_offset / vertical_offset))`; at 44.4 deg with
half-extents 0.9/0.45/0.25 it is about 0.584, inside `mu=0.6`, so a rigid box
can legitimately rest there. RocketSim's car-world friction is `0.3`
(`RLConst.h:37`), so `mu=0.6` is a material mismatch for a car-edge test.

Plan, in order:

1. Instrument the existing `physics.rigidbody.settle` body rows with
   `sleep_ticks`, `last_contact_penetration_m`, linear/angular speed.
2. Add `physics.rigidbody.settle.contact` for `persistenceId` prefix
   `rigid-settle-`, reusing the solver's existing per-cluster rows
   (contact point, lever arm, normal, normal/tangent impulse, `r x J`,
   delta angular velocity, restitution, friction). Test-only; no solver change.
3. Rerun the perturbed box with `friction=0.3` (RL car-world) and the same
   geometry. Expected: it tips onto a face and, if contact penetration stays
   below the sleep gate, sleeps. If it still balances with `mu=0.3`, the
   contact friction/lever arm is the defect. Implementation status
   2026-12-06T19:33Z: applied under lease `lease-27a831e2d698`; build
   `game-dll-20261206T193056617604Z-b399d6` captured
   `src/physics/physical-entity.cpp` in its changed paths and is compiling.
   The build note `0ce7206491b6` was queued after that capture, so it will
   attach to the next build; this attempt's postmortem `why` comes from the
   other agents' notes.
4. Only then touch the shared solver. No edge-recovery or righting force; the
   target is Coulomb friction and the real contact manifold.

Result 2026-12-06T20:30Z: both box scenarios PASS on generation 1078.
`rocket_rigidbody_settle_perturbed_v1` (run `20261206_202846`) completes at
tick 90 with `both_sleeping=true`, `both_face_supported=true`; the edge body
rests flat at z=0.2525, the control at z=0.25. The fix required two general
solver rules, both now in `physical-entity.cpp`:

1. the per-point manifold plane filter below;
2. `correctionSlop=0` for all dynamic entities. The old 10 mm box slop lifted
   a resting body ~5 mm, let it fall for ~14 fixed steps, and the gravity spike
   reset `sleepTicks` forever (verified on gen 1077, run `20261206_202229`).

Vehicle fuzz on gen 1078 (run `20261206_203006`): 0 side/tilted/nose/tail
rests (baseline 14) and 19 -> 2 timeouts. The 2 timeouts were a probe artifact:
the fuzz kept applying air pitch/yaw/roll after a four-wheel landing, spun the
car to ~3.5 rad/s and launched it to z=2.8 in 0.1 s. The probe now sets
`sFuzzAirTicks=0` on a fresh wheel contact (`vehicle-system.cpp`); probe-only,
no vehicle physics change. Retest pending.

Concrete manifold defect (read-only review): `appendBoxTriangleManifold`
clips the huge floor triangle to the box face and appends every clipped point
with the single SAT minimum penetration `sat.depth`
(`src/physics/physical-entity.cpp:1024-1031`). For a tilted box the projected
floor triangle covers the whole face, so the manifold is a fake 4-point
full-face base even though only one edge touches. General fix (no car/edge
branch): when `sat.axisKind == 3` (triangle-normal axis), compute each clipped
point's signed distance `dot(sat.normal, worldPoint - tri[0])`; skip points
above the plane by more than a small slop, and pass that point's own
penetration `max(0, -distance)` to `appendBoxTriangleContact` instead of
`sat.depth`. Flat faces keep all four points; a tilted face reduces to the real
edge line. Confirm with the new `physics.rigidbody.settle.contact` rows before
changing the solver.

The file `src/physics/physical-entity.cpp` is owned by `payload-pose-fix`
until their pose build publishes; a lease request is pending. Do not edit it
while their build is in flight (that would fail `source_changed_during_build`).

## 11. Decision log

### 2026-12-06 — Canonical RL test map is `rl_arena`

Decision: all Rocket League physics scenarios, proof runs, and baseline measurements use `rl_arena`; `arena1`/`arena2` are not RL proof maps. Generic vehicle-arena probes may use their own maps only when the scenario says it is not an RL parity claim.
Rationale: the current fuzz and several RL scenarios launch on `arena2`; a pass there cannot answer the reported `rl_arena` behavior. The user explicitly requires `rl_arena`.
Enforcement: normative line in `rl-freeplay-1to1.md`, route line in `docs/ROUTER.md`, `rocket_*` scenario runner map guard, and actual `run.json` map check in the result.
Falsifiable check: a `rocket_*` scenario launched on `arena2` is rejected, and every accepted result records `map=rl_arena` from the actual run identity.
Agreed by: user request 2026-12-06; implementation review pending.
