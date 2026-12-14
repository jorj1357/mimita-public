# Native vehicle physics experiments: read/write handoff

Status: implementation plan ready for a build-capable agent; **no physics implementation has been changed or run**. This document is source-derived planning for existing RL vehicle issue `issue-9fcd3d35c0bc`; it does not claim the source differences are runtime defects or creator-accepted behavior.

## Assignment and pinned inputs

MiMITA source revision: `3ebf8a1745a7c9bdfd9872d571c3329c98fe92d8`.
RocketSim: `c2baacb8f4b441dd8505e63c2aeb5a1679b60b02`.
CatSim: `9496c6f23892ead69f1cb78013b99ec187ee703b`.
Bullet: RocketSim-pinned vendored `libsrc/bullet3-3.24`.

The source and numerical basis is in [`source-differential-2026-12-13.md`](source-differential-2026-12-13.md), with full deterministic source reductions and outputs in `experiments/physics_differential.py` and `results/scalar-sweep.json`.

## Runtime-selectable experiment design

MiMITA already parses JSON vehicle profiles, publishes immutable profile snapshots, and polls profile changes: `src/vehicles/vehicle-profile.cpp:131-160,502-589`; `src/vehicles/vehicle-system.cpp:859-882`; `src/engine/engine-tick-setup.cpp:166-168`; the server also polls every 60 server ticks in `src/network/vehicle-networking.cpp:1420-1434`. Therefore add these selectors to the existing RL profile data path once, compile that implementation once, and compare trials by hot-reloading JSON. Do not rebuild for every parameter combination.

Proposed selectors (exact names are implementation proposal; baseline values must be false):

```json
"physicsExperiment": {
  "alignSuspensionRelativeVelocityThreshold": false,
  "sampleFrictionCurveAtWheelHardpoint": false,
  "calculateFrictionEffectiveMassAtContact": false
}
```

Each selector changes only its named operation. The three values are independent, allowing baseline, three one-factor treatments, pairwise treatments and all-on without source edits. Keep existing behavior when the block is absent or any selector is false. Preserve compression anti-reversal and `12000*dt` impulse cap in every mode. Preserve friction impulse application at COM-height projected position even when its effective mass is computed at contact.

The single C++ build needed to add selectors/events follows existing approved dev-loop build authority. Once that generation is published, all A/B configurations use profile hot reload. Include an experiment/profile revision stamp in each diagnostic row. For a trial, pin the same RL map, initial vehicle state, input sequence, fixed 120 Hz step, 60 Hz network tick, generation and run. If client/server profile revisions differ, reject the trial as invalid.

## Source-derived Octane geometry and inertia

Inputs and owners: `config/vehicles/octane_rl.json:18-35,93-165`; parser `src/vehicles/vehicle-config.cpp:396-422`; collision setup `src/vehicles/vehicle-system.cpp:972-1014`; generic mass refresh `src/physics/physical-entity.cpp:142-178`.

| Quantity | Current source-derived value |
|---|---:|
| Mass / COM | 180 kg / `(0,0,0)` m |
| `halfExtents` dimensions used by inertia refresh | `(2.20507, 0.866994, 0.386591)` m |
| Chassis collision box dimensions | `(1.20507, 0.866994, 0.386591)` m |
| Collision box center in chassis coordinates | `(0.138757, 0, 0.20755)` m |
| Chassis box local AABB | min `(-0.463778,-0.433497,0.0142545)` m; max `(0.741292,0.433497,0.4008455)` m |
| Current `refreshMassProperties` inertia | `(13.51696796,75.17679459,84.21018451)` kg·m² |
| Current local inverse inertia | `(0.073981088,0.013301977,0.011875048)` kg⁻¹·m⁻² |
| Wheel collision spheres | None: all four `collisionRadius=0.0`; wheel contact is ray based |

The current inertia formula uses `e.halfExtents`, not `collisionHalfExtents`, and does not use `collisionCenter` in its box inertia calculation. The separate textbook box inertia from the collision dimensions, `(13.51696796,24.024695,33.058085)` kg·m², is included only as a geometry comparison; it is not declared the correct target. The research harness uses the exact current MiMITA value to isolate the friction operator difference. The future implementation agent must preserve this baseline and must not “fix” the inertia as part of these three changes.

Four unsteered flat-ground contacts are modeled at zero suspension compression using each profile hub, radius and effective rest (`configuredRest-0.12 m`). The experiment records each contact point and its COM-height projection in JSON. The assumed zero-compression support pose is a source-normalized analytical state, not a measured live pose.

## Three independently testable changes

### A. Suspension relative-velocity threshold

Owners: MiMITA `vehicle-system.cpp:3547-3590`; RocketSim/Bullet `btVehicleRL.cpp:164-179,270-302`; CatSim `engine/core/src/bt/vehicle.rs:227-331`.

Candidate operation: retain `clipInv = denom > 0.1 ? 1/denom : 10`. Set `relVel = dot(vAt,normal)*clipInv` only above `0.1`; set it to zero at/below `0.1`. Do not alter damping rates, contact-count wheel mass, no-reversal damping cap, spring scale, or total impulse cap.

For `denom=.05`, `vn=-4 m/s`, compression `.04 m`, front scale `35.75`, `dt=1/120 s`, each contact count 1, 2, 3, and 4 has these outputs:

| Output | Baseline MiMITA | Reference / threshold treatment |
|---|---:|---:|
| `clipInv` | 10 | 10 |
| `relVel` | -40 m/s | 0 m/s |
| suspension force | 12,000 N (global cap) | 7,150 N |
| wheel impulse | 100 N·s | 59.5833333333 N·s |
| MiMITA wheel mass by contact count | 180 / 90 / 60 / 45 kg | unchanged; damping is zero in this fallback branch |

The Python corpus now sweeps all **3,456 executed** combinations: 864 unique geometric/velocity/force-scale base states × 4 real contact counts, with CatSim implemented independently from RocketSim.

### B. Friction curve velocity sampled at the reference wheel hardpoint

Owners: MiMITA `vehicle-system.cpp:3629-3666`; RocketSim `Car.cpp:420-479`; curve constants `RLConst.h:455-489` and `rl-constants.h:184-210`.

Candidate operation: when selected, evaluate the curve input using wheel-hardpoint velocity `vCOM + ω×(hardpoint-COM)`; keep the contact point for the actual bilateral solve and impulse application. Do not change steering, curve points, handbrake ramp, wheel solver, or thresholds.

Actual-Octane front-left example: contact lateral speed `1 m/s`, forward speed `8 m/s`, angular rate about forward `-2 rad/s`, hardpoint-contact separation `.39255 m`, handbrake `1`. RocketSim hardpoint side speed is `1.7851 m/s`, `curveInput=.1824285656`, lateral factor `.0854057148`. MiMITA baseline contact-point side speed is `1.0 m/s`, `curveInput=.1111098766`, lateral factor `.0911112099`. This is an exact scalar curve output for the named input, not proof of a better full turn.

### C. Friction effective mass evaluated at actual contact point

Owners: MiMITA `vehicle-system.cpp:3668-3690,3754-3762`; RocketSim `btVehicleRL.cpp:306-381,383-395`; vendored Bullet `btContactConstraint.cpp:108-154`.

Candidate operation: use contact-point lever arm in the bilateral Jacobian/effective-mass denominator, as Bullet/RocketSim do. Continue applying the resulting impulse at MiMITA's existing point projected to COM height, matching `btVehicleRL::applyFrictionImpulses`. Do not change `0.2`, `mass/3`, lateral friction factor, timestep, or application point.

Use current MiMITA inertia, mass 180 kg, flat unsteered contact, side speed 2 m/s, matched lateral factor `.8`, and `dt=1/120 s`. Exact harness outputs:

| Wheel pair | Reference contact denominator | MiMITA projected denominator | RocketSim/Bullet target impulse | MiMITA baseline impulse | Contact-denominator treatment |
|---|---:|---:|---:|---:|---:|
| Front | `.0112066139308` | `.00867461118423` | `-14.2772831283 N·s` | `-18.4446307278 N·s` | `-14.2772831283 N·s` |
| Rear | `.00966391932213` | `.00690819776454` | `-16.5564296086 N·s` | `-23.1608887663 N·s` | `-16.5564296086 N·s` |

The values are a source-equation comparison over the actual local MiMITA inertia and profile geometry. Vehicle-level effects remain to be observed.

## Required scenario matrix

Use `rl_arena`, deterministic 120 Hz scenario inputs, and the existing §14 cases in `docs/specs/vehicles/rl-freeplay-1to1.md`. Capture baseline plus A-only, B-only and C-only first. Add pairwise/all-on only after independent effects are understood. At minimum:

1. **Front-wheel-first landing** and **rear-wheel-first landing**, matched drop height/orientation/speed. Record first wheel and chassis contact, per-wheel load, impulse, wheel mask, penetration, rebound, time to stable support and final tilt. Compare treatment to baseline; existing acceptance remains `vehicle.landing` (four wheels, tilt ≤1°, zero penetration, no bounce event within 10 ticks) and separately review the visible landing.
2. **Wall drive / release:** full-throttle moderate-speed climb, transition to wall/curve, maintain continuous primary wheel contact; jump off; zero contact must immediately mean zero sticky impulse. Keep existing `vehicle.stick` scale=`scale×6.5`, source=`wheel`, contact count≥1. Compare contact gaps, velocity and adhesion tick by tick. Do not change adhesion in these treatments.
3. **Powered 180-degree powerslide** at 10, 15 and 20 m/s with normal-steer control route and matched powered handbrake route. Existing contract requires a tighter turn than normal steering and yaw-rate tolerance `0.1 rad/s`; also record turn time, radius, lateral slip, speed, wheel curve inputs and per-wheel impulses. Creator feel review is a separate gate.

Existing §14 numerical checks remain authoritative where applicable: car state compares at 1 cm / 0.01 m/s / 0.1°; powerslide yaw 0.1 rad/s and lateral speed 0.05 m/s; powered 180° at 10/15/20 m/s is tighter than normal with yaw 0.1 rad/s; landing rebound is zero and penetration is zero. Do not invent a rear-vs-front settle-time threshold: collect baseline distributions first and ask for creator review only if the existing contract leaves a material behavior choice unresolved.

## Required runtime evidence

Add or extend bounded owner-level diagnostics, and add their canonical names to `docs/architecture/naming/canonical-names.md` before use. Proposed exact samples:

- `vehicle.physics.experiment.config`: profile id, immutable profile revision, all three selector values, run/generation/map, server/client role, simulation tick.
- `vehicle.physics.suspension`: vehicle/wheel id, contact count, ray/contact kind, normal/up dot, point normal velocity, `clipInv`, selected `relVel`, compression, damping branch/rate, spring force, damping impulse, reversal cap, total cap, final impulse, pre/post linear and angular velocity.
- `vehicle.physics.friction.curve`: vehicle/wheel id, selected sample point (`contact` or `wheel_hardpoint`), COM/hardpoint/contact positions, linear/angular velocity, point velocity, along/side speeds, threshold and curve input/output, handbrake, resulting side and longitudinal factors.
- `vehicle.physics.friction.mass`: vehicle/wheel id, contact/projected positions and both lever arms, axle, local/world inverse inertia, inverse-mass term, angular Jacobian term, selected denominator/effective mass, side speed, lateral factor, impulse, application point, resulting Δv/Δω.

Record samples every fixed tick for the selected test vehicle and all four wheels during test runs; keep ordinary play logs bounded. Pair them with existing `vehicle.landing`, `vehicle.stick`, `vehicle.powerslide`, `vehicle.wheel.contact`, and `physics.wheel.pushback` evidence. Each event must be causally tied by run id, generation, profile revision, vehicle id, wheel id and simulation tick. A build or a scalar-only pass is not runtime proof.

## Acceptance and regression criteria

- Every selector defaults to baseline/false when absent; with all false, outputs match the current source baseline for the same input corpus and live trace.
- A-only changes only threshold-derived suspension relative velocity and its downstream damping/impulse; at `denom<=.1`, `clipInv=10`, `relVel=0`; above threshold `relVel=vn/denom`. Preserve existing compression no-reversal and `12000*dt` caps in every setting.
- B-only changes only curve sample velocity. Per wheel, the hardpoint point-velocity and curve input/output match the RocketSim equations within `1e-6` in scalar diagnostics; actual solve/application contact remains unchanged.
- C-only changes only the Jacobian denominator to the actual contact lever. The impulse matches the reference equation within `1e-6 N·s` for the numerical rows above; application offset stays projected and resulting torque is logged.
- 1-factor live runs pass applicable §14 landing, wall-support and powerslide checks; FPS/server tick budgets are measured under identical workloads. Numeric source parity is not creator feel acceptance.
- Repeat each route with baseline after treatments to detect stale config/profile revision and carryover; restore all selectors false at completion.
- No change to body collision dimensions, wheel geometry, inertia refresh, adhesion, contact solver, damping safeguards, pushback or ball behavior is allowed in these three code slices.

## Five fault mutations per treatment

Use a test-only mutation mechanism or scalar mutation fixtures; do not leave deliberate faults in production profile options. Each mutation must make its owning diagnostic/assertion fail, and the restored treatment must pass. If a test-only runtime injection path would leak into user-facing controls, keep the mutation fixture isolated and document that it proves the oracle rather than runtime wiring.

**A. Suspension threshold mutations**

1. Restore unconditional `relVel=vn*clipInv` below threshold (current baseline fault).
2. Change `>` to `>=` and probe exactly `0.1`.
3. Replace fallback `clipInv=10` with `1`.
4. Use `abs(dot)` or reversed normal sign so wall/ceiling normals select the wrong branch.
5. Remove the compression no-reversal cap or total `12000*dt` cap; safeguard bound assertion must fail.

**B. Hardpoint-velocity mutations**

1. Keep contact-point velocity (baseline fault).
2. Omit `ω×r` and use COM linear velocity only.
3. Reverse the cross-product sign.
4. Convert the hardpoint/contact arm in centimeters while velocities remain SI.
5. Apply the `0.05 m/s` threshold as `5 m/s` or omit it; threshold-edge oracle must fail.

**C. Contact effective-mass mutations**

1. Reuse the projected lever arm in the denominator (baseline fault).
2. Use the wheel hardpoint rather than the actual contact point.
3. Omit angular Jacobian contribution, leaving inverse mass only.
4. Apply the friction impulse at contact instead of the still-required projected point.
5. Use the wrong local/world inertia frame or swap principal axes; rotated-body and front/rear assertions must fail.

## Read/write agent next actions

1. Re-read the issue cold, the three required physics specs, this handoff, and current uncommitted source/config changes. Keep the work in the existing checkout; claim the issue through coordination.
2. Before C++ changes, amend the normative RL implementation spec with the experiment selectors, baseline default, event schema and decision record; keep the treatments explicitly experimental until live evidence and creator review.
3. Add typed profile fields with safe false defaults, JSON loading/hot reload, one config-revision event and the three owner diagnostics. Restrict code changes to `vehicle-profile.*` and `vehicle-system.cpp` plus required naming/spec/tests. Do not edit `physical-entity.cpp` or inertia/config values for these experiments.
4. Capture a baseline run and its exact generation/config profile revision. Make one approved dev-loop build for all three code paths, then switch only JSON selectors between scenario trials. Preserve baseline artifacts and logs.
5. Run the matrix and mutations above; record measured outputs, build/run identities, FPS/60 Hz server tick, regressions and creator acceptance separately. Restore baseline selectors before handoff.

No engine import is justified by these formula deltas. The first next check is runtime attribution, especially whether the source-derived contact-point friction differences materially affect front/rear landing, wall continuity, or powered turn feel.
