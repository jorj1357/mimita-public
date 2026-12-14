// 2026-12-14 00:20 EST
/* purpose
* add three profile-selectable native vehicle physics experiment treatments (A/B/C)
* prove each treatment against a per-tick oracle, run the baseline/one-factor/combined matrix
* execute the 15 named fault mutations and keep the measured evidence
*/

# Native vehicle physics experiment selectors implemented and measured

## Task

- Owner: physics-parity-impl
- Issue: `issue-9fcd3d35c0bc` (parent), handoff
  `docs/research/physics-parity/native-physics-experiment-handoff.md`
- Status: implemented, one-factor and combined matrix measured, mutation oracles
  executed, one live playable session running with the B+C pair enabled in the
  freeplay profile. Creator feel acceptance is still outstanding.
- Generation: initial build **1218** (`game-g1218.dll`, sha256
  `f666c4bb7f65d5808c2d47d5f4e9afda963e22529b3f6802d6c6a32e866fd1e8`); the
  matrix later spanned 1218-1220 because other agents published generations in
  between. The vehicle physics translation units were not edited after the 1218
  build, so every trial ran the same physics object; the live session runs
  generation 1224.

## What changed

| File | Change |
|---|---|
| `src/vehicles/vehicle-profile.h` | `VehiclePhysicsExperimentProfile` (three `bool`s, all `false`) added to `VehicleProfile`, plus a `uint64_t revision` |
| `src/vehicles/vehicle-profile.cpp` | reads the optional `physicsExperiment` block; computes the profile revision as FNV-1a of the file bytes so client and server can compare a stable identity |
| `src/vehicles/vehicle-system.cpp` | three independent selectors in `rlParityWheels` and five owner diagnostics |
| `config/vehicle-profiles/rl_soccar.json` | `physicsExperiment` block, all `false` (competitive baseline) |
| `config/vehicle-profiles/rl_soccar_freeplay.json` | `physicsExperiment` block, `B` and `C` `true`, `A` `false` |
| `docs/architecture/naming/canonical-names.md` | five `vehicle.physics.*` event names |
| `docs/specs/vehicles/rl-freeplay-1to1.md` | §8a contract, event schema, decision-log entry |
| `devscripts/physics_experiment_oracles.py` | the single oracle implementation (expected values, per-row checks, 15 fault fixtures) |
| `devscripts/physics-experiment-report.py` | journal extraction, oracle verdict, counterfactuals, duplicated report per run, matrix |
| `devscripts/physics-experiment-trial.py` | JSON hot-reload trial driver (selectors, routes, reports, manifest) |
| `devscripts/quality/test_physics_experiment_oracles.py` | 19 permanent tests pinning the handoff's scalar rows and all 15 faults |
| `devscripts/scenarios/rocket_landing_front_wheels_v1.json` | new rear-wheel-landing twin (nose 25° down) |
| `devscripts/scenarios/rocket_powerslide_180_v1.json` | new powered-handbrake 180 route |
| `devscripts/scenarios/rocket_powerslide_180_normal_v1.json` | new matched no-handbrake control route |
| `devscripts/scenarios/suites/rl_gold_baseline_v1.json` | the three new routes added to the gold suite |

Treatment definitions are read-only relative to everything else: A changes only
the suspension relative velocity branch, B only which point supplies the
friction-curve velocity, C only the bilateral denominator lever. The
anti-reversal damping cap, the `12000*dt` impulse cap, the curve tables, the
spring scales, the application point and the inertia are unchanged.

## Evidence

**Build**

- `build-request-5f61332a92e8` auto-approved under the two-ask rule after
  `animation-smoothness-impl` did not answer two recorded asks (their lease
  paths did not overlap mine; no build was active).
- Postmortem: 29 TUs compiled, 712 skipped, compile 283.7 s, link 4.2 s,
  worker total 302.0 s; slowest TU `src/vehicles/vehicle-system.cpp` 42.4 s with
  a 199.1 s queue wait caused by concurrent peer work in the same snapshot.
  Header fan-out 23 (predicted 26). No compile errors.

**Treatment oracle on live per-tick samples (trace on)**

| config | route | rows | flat-ground C rows | failures |
|---|---|---|---|---|
| baseline | rear landing | 2,172 | 354 | 0 |
| baseline | powered 180 | 22,521 | 324 | 0 |
| A | rear landing | 27,553 | 398 | 0 |
| A | powered 180 | 14,235 | 298 | 0 |
| B | rear landing | 14,895 | 588 | 0 |
| B | powered 180 | 37,757 | 432 | 0 |
| C | rear landing | 10,821 | 266 | 0 |
| C | powered 180 | 8,952 | 1,092 | 0 |
| ABC | rear landing | 4,032 | 738 | 0 |
| ABC | powered 180 | 24,108 | 3,270 | 0 |

**167,046 sampled rows, 7,760 flat-ground contact-lever reference rows, zero
oracle failures.** Maximum absolute errors: clip reciprocal `<1e-9`, selected
relative velocity `<1e-6 m/s`, curve input `<1e-6`, bilateral impulse
`1.5e-5 N*s`. The flat-ground rows rebuild the denominator from the logged
contact lever, axle and the documented Octane inertia
`(13.51696796, 75.17679459, 84.21018451) kg*m^2`, which is also the
"do not change the inertia" check.

**Measured treatment magnitude on real states** (within-row counterfactual,
`docs/research/physics-parity/results/EXPERIMENT-SUMMARY.md` §2)

- A: up to `10.86 m/s` of hidden relative velocity on low-dot rows; mean
  damping-impulse difference `3.55 N*s`, worst case `50.4 N*s`.
- B: mean `0.111 m/s` hardpoint-vs-contact side-speed difference (max
  `2.01 m/s`); mean curve-input change `0.018`, max `0.543`.
- C: contact/projected denominator ratio mean `1.28-1.33`, max `1.71`, i.e.
  the lateral impulse falls by roughly 20-24% on flat contact.

**Behaviour matrix** (trace off, gold-suite comparable
`docs/research/physics-parity/results/EXPERIMENT-SUMMARY.md` §3)

All eight configurations pass the rear-wheel landing, front-wheel landing,
powered 180 and normal-steer control routes. **AB and AC fail the wall-climb
route 3/3 each** (wall samples 39-47 but only 4-6 wheel-grounded, versus 13-16
grounded for baseline, A, B, C, BC and ABC). A alone passes 3/3; BC and ABC
pass. The classification is a threshold route owned by `issue-3a955ae11568`, so
this is recorded as a reproduced risk of enabling A together with B or C, not as
a proven causal interaction.

**Fault mutations**

All 15 named mutations are executed against the same assertion code and each is
caught by its owning check: A1 `rel_vel`, A2 boundary, A3 `clip_inv`, A4 sign,
A5 `total_cap`/`damping_cap`, B1-B4 `sample_velocity`/`curve_side`, B5
`curve_input`, C1/C2/C3/C5 `denominator_reference`, C4 `application_point`.
Preserved in `docs/research/physics-parity/results/_mutations.json`; the
unmutated corpus is clean and the scalar reference table
(contact vs projected denominators and impulses) passes.

**Live session**

- Run `20261214_000055`, mode 60, `rl_arena`, server 14444, client 29636.
- Server `vehicle.physics.experiment.config`: `rl_soccar_freeplay`, revision
  `5322050264131799144`, A=false, B=true, C=true. Client resolved the same
  revision and values at tick 508, so the treatment is active on both roles.
- Hot reload without a restart was observed live: the same server moved from
  revision `15665455536173390682` to `5322050264131799144` at tick 10,611 after
  the profile file changed.

# Decision record

Problem: three source-derived formula differences (A suspension threshold,
B friction-curve sampling point, C bilateral effective mass) are confirmed at
the equation level but their gameplay effect is unmeasured, and the reported
symptoms (powerslide, wall grip, landing) are not attributed to any one of them.

Options considered:

1. Import RocketSim/Bullet to obtain the reference behaviour. Rejected because
   importing an engine replaces the owner under test, no measured capability is
   missing, and the handoff forbids it.
2. Apply the three changes directly as new defaults. Rejected because doing so
   removes the baseline, cannot separate the three effects, and makes a
   creator-facing behaviour change without the review gate.
3. Measure them behind one profile block with false defaults, one build, JSON
   hot reload, per-tick owner diagnostics and a written oracle. Chosen.

Why this option: it preserves the baseline exactly (proven by 167k live rows
with zero oracle failures), lets each treatment and every combination be
measured from the same compiled physics, and makes the fault oracles executable
rather than asserted.

Falsifiable check: with all selectors false the live samples satisfy the
baseline equations and the five experiment routes pass at the recorded baseline;
with one selector on only that treatment's oracle equation changes, and each of
the 15 faults makes its owning check fail. All three hold in this record; the
wall route's AB/AC failure is the one measured exception to "no regression" and
is why A is not enabled.

## Enabled state and how to revert

- `rl_soccar.json` (competitive): all three selectors `false`.
- `rl_soccar_freeplay.json` (freeplay, the live session): `B` and `C` `true`,
  `A` `false`.
- Revert to pure baseline by setting
  `"sampleFrictionCurveAtWheelHardpoint": false` and
  `"calculateFrictionEffectiveMassAtContact": false` in
  `config/vehicle-profiles/rl_soccar_freeplay.json`; the running session picks
  it up within one profile poll.

## Non-actions

No engine import. No change to inertia, collision box, wheel geometry, curve
tables, adhesion, damping safeguards, pushback or ball behaviour. No second
dev-loop. The handoff's source research was not restarted. `C`'s lever and
inertia-frame choice is proven by the scalar fixture and the pinned reference
denominators rather than by a single live row, because the per-tick body
orientation is not journaled; the live rows prove the data flow, the impulse
equation, the selected lever label, the projected application point and the
delta-v.

## Remaining work

1. Creator feel review of the live B+C session (powerslide, wall grip, landing).
2. A fixed-tick wall harness to turn the AB/AC window into a measured cause;
   linked to `issue-3a955ae11568`.
3. Record a full gold-suite baseline (only the five experiment routes are
   recorded in `docs/research/physics-parity/results/rl-experiment-baseline.json`).
