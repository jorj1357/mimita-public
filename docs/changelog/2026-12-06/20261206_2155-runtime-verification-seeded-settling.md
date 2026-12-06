# Runtime verification: seeded settling and wheel-less controls — 2026-12-06

## Scope

Executed the existing root-dev-loop settling scenarios and compared two same-seed vehicle-fuzz runs. No gameplay physics code was changed. Detailed run journals and compact sidecars remain under their owning run directories.

## Specification and behavior review

Read `docs/specs/dev-loop/dev-loop.md`, `docs/workflows/runtime-scenario-validation.md`, and `docs/skills/spec-behavior-review-v1.md`.

Finding: `rocket_rigidbody_settle_v1` and `rocket_rigidbody_settle_perturbed_v1` both pass on DLL generation 1087, while `rocket_settle_fuzz_v1` fails twice on DLL generation 1088. This isolates the observed failure to the vehicle/wheel/recovery path relative to the shared wheel-less `PhysicalEntitySystem` control; it does not establish a source-current result because both runs use an EXE at source generation 5 while the current source is newer. The same-seed action sequence is reproducible, while exact failure ticks differ.

Human acceptance decision recorded verbatim in the spec and issue `issue-dad84e4e7c50`: only a settled pose on all four wheels or the roof passes. A settled side, edge, or corner fails. Use normal physics behavior with minimal probe-specific special cases. This states acceptance criteria; it does not mean a human has accepted observed gameplay or that the bug is fixed.

## Runtime evidence

| Test | Run | Build identity | Result | Evidence |
|---|---|---|---|---|
| `rocket_rigidbody_settle_v1` | `20261206_214215` | EXE SHA-256 `932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f`, source generation 5; DLL 1087 SHA-256 `fa07447bda9bffd4b50ac8bb13c72f458fbfe0db53067c44fafc88a61547e579` | `PASS` | Server `PHYSICS_20` bytes 71599–72867 tick 0 records the two controlled bodies; `PHYSICS_317` bytes 1095328–1097065 tick 90 reports both sleeping and face-supported. Eight selected event snapshots in the 36,177-byte sidecar. |
| `rocket_rigidbody_settle_perturbed_v1` | `20261206_214301` | Same EXE; DLL 1087 | `PASS` | Server `PHYSICS_20` bytes 70913–72179 tick 0; `PHYSICS_317` bytes 1093780–1095514 tick 90. Eight selected event snapshots. |
| `rocket_settle_fuzz_v1`, seed 7 | `20261206_214526` | Same EXE; DLL 1088 SHA-256 `e37bb2e659cd01f931e864330eb7e1cda75af609901a03af5cd2a6435e3a70cf` | `FAIL` | First divergence: server `vehicle.fuzz.timeout`, `PHYSICS_11837`, tick 3377, bytes 39544466–39545042; speed 2.075 m/s, unsupported, up-dot -0.99957, wheel mask 0. Server cumulative side/tilted report `PHYSICS_21168` tick 6015 records both counts at 1. Seventeen selected event snapshots in the 63,273-byte sidecar. |
| `rocket_settle_fuzz_v1`, seed 7 repeat | `20261206_214708` | Same EXE; DLL 1088 | `FAIL` | First divergence: server `vehicle.fuzz.timeout`, `PHYSICS_2594`, tick 749, bytes 8714517–8715087. Client cumulative side/tilted report `PHYSICS_23048` tick 6496 records both counts at 1. Seventeen selected event snapshots. |

The two generation-1088 seed-7 runs matched exactly for the shared 18-action control prefix (boost choice and jump/dodge offsets). Both failed the no-timeout and no-side/tilted-rest assertions; their first timeout ticks and later rest-report ticks differed. This is repeatable failure-class evidence, not tick-for-tick simulation determinism. Each isolated run completed normal cleanup; the primary Rocket League server remained untouched.

Build identity caveat: EXE source generation 5 is stale. DLL generations and hashes are recorded exactly; do not treat these runs as source-current acceptance. Scenario inputs: `devscripts/scenarios/rocket_rigidbody_settle_v1.json`, `devscripts/scenarios/rocket_rigidbody_settle_perturbed_v1.json`, and `devscripts/scenarios/rocket_settle_fuzz_v1.json`.

## Decision record

Problem: the corner/side settling failure must remain observable without a probe-specific pose correction, and results must show the tested body's actual starting state. Options considered: relax the side-rest assertion (rejected because the user explicitly says side/edge/corner rest fails); use a vehicle-specific forced upright/pose result (rejected because the user asked for natural settling with minimal special cases); keep the wheel-less controls and seeded vehicle scenario as separate live checks, with the seed and full controlled state carried into the pinned run (chosen because this preserves a negative vehicle case and positive shared-solver controls). Falsifiable check: repeat the same seed and initial state on the same build to compare generated controls and exact first divergence; once behavior is changed, the same strict scenario must show roof or four-wheel support and no forbidden stable rest.

Separate reporting defect found: in the wheel-less sidecar `initial_state.observed` came from an unrelated `vehicle.physics.tick`; the exact rigid-body state is in `physics.rigidbody.settle` stage `started`. A disjoint patch was proposed to the active `perf-gate` lease owner through coordinator proposal `proposal-7c1cadb4ff50`; it has not been applied or validated yet.

## Remaining proof

- Re-run the same strict settling cases with an EXE built from the current source generation and matching DLL before claiming source-current behavior.
- Trace the first timeout and side/tilted rest through vehicle recovery, wheel support, and rigid-body state; change only the responsible owner after reviewing the current physics/vehicle specifications.
- Keep the existing seed-7 scenario as the regression reproduction; it is not a passing fix check.
- Human visual/feel acceptance remains a separate claim.
