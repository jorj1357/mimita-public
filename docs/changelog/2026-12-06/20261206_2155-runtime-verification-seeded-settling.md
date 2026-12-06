# Runtime verification: seeded settling and wheel-less controls — 2026-12-06

## Scope

Executed the existing root-dev-loop settling scenarios and compared two same-seed vehicle-fuzz runs. The solver and gameplay dynamics were not changed; probe attempt bookkeeping and evidence fields were changed. Some full journals cited by the earlier runs have since been pruned, while compact sidecars with selected raw event excerpts remain.

## Specification and behavior review

Read `docs/specs/dev-loop/dev-loop.md`, `docs/workflows/runtime-scenario-validation.md`, and `docs/skills/spec-behavior-review-v1.md`.

Finding: `rocket_rigidbody_settle_v1` and `rocket_rigidbody_settle_perturbed_v1` both pass on DLL generation 1087, while `rocket_settle_fuzz_v1` fails twice on DLL generation 1088. This isolates the observed failure to the vehicle/wheel/recovery path relative to the shared wheel-less `PhysicalEntitySystem` control. The EXE is still source generation 5, but the loaded/pinned DLL generation 1088 source snapshot matches the current `vehicle-system.cpp` and `physical-entity.cpp` hashes exactly. Same-seed failure class repeats; complete action trajectories and exact failure states are not deterministic run-to-run.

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

Separate reporting defect: in the initial wheel-less sidecar, `initial_state.observed` came from an unrelated `vehicle.physics.tick`; the exact rigid-body state is in `physics.rigidbody.settle` stage `started`. After a bounded cross-agent ask and no reply, the disjoint fix was applied under a fresh lease. Its first runtime attempt returned null because of an extra `fields.` prefix; the corrected lookup is verified in run `20261206_220438` below.

## Remaining proof

- Re-run the same strict settling cases with an EXE built from the current source generation and matching DLL before claiming source-current behavior.
- Trace the first timeout and side/tilted rest through vehicle recovery, wheel support, and rigid-body state; change only the responsible owner after reviewing the current physics/vehicle specifications.
- Keep the existing seed-7 scenario as the regression reproduction; it is not a passing fix check.
- Human visual/feel acceptance remains a separate claim.

## Scenario contract correction

The code path at `src/vehicles/vehicle-system.cpp` samples kick and spin vectors, then the configured `MIMITA_VEHICLE_FUZZ_STATE` overwrites them before the `vehicle.drop.fuzz` event. The previous scenario text incorrectly promised randomized initial velocity and spin for this controlled-state case. Updated both `description` and `expected_behavior` to say the configured pose/velocities are used and the configured seed selects repeatable recovery controls (air roll, boost, jump and dodge timing). It records the existing 30-tick rest classification, 0.5 m/s and 0.5 rad/s thresholds, and 480-tick timeout. This is a JSON wording correction; it does not change solver behavior or acceptance thresholds. Validation: JSON parse and root dev-loop `--scenario-explain` after edit. Runtime evidence remains runs `20261206_214526` and `20261206_214708`; their first 18 shared control tuples matched and both failed the current strict scenario.

The behavior-owner spec [rocketsim-parity.md](../../specs/vehicles/rocketsim-parity.md) now records the user decision: all-four-wheel or roof rest is acceptable; stable side, edge, or corner rest fails; the shared rigid-body/contact path must settle naturally. Numeric rest thresholds and creator visual/feel acceptance remain separate.

Result-state reporting verification: the initial report fix was proposed to the active `perf-gate` lease owner; after the bounded liveness window passed without a reply, issue `issue-dad84e4e7c50` records why the disjoint edit proceeded. The first runtime attempt, run `20261206_220337`, returned `initial_state.observed=null`: `_field_path` is already rooted at `record.fields`, so passing `fields.initial_state` was incorrect. Corrected the lookup to `initial_state` and reran. Isolated run `20261206_220438` returned `PASS`; both observed bodies equal the exact `initial_state` payload of `physics.rigidbody.settle` stage `started`, `PHYSICS_20`. Eight supporting references have eight embedded event records in a 30,818-byte sidecar. The EXE remains source generation 5/stale; this is result-writer evidence only, not gameplay acceptance.

## Source-current DLL replays and solver control

The approved build request `build-request-4d5f0b030b53` completed as no-op attempt `game-dll-20261206T220946731361Z-72227c`: generation 1088 snapshot hashes match live `src/vehicles/vehicle-system.cpp` (`1a9aca483c7e4a583718397ab0a6654e824186a73a8f579a5feca6407fba1de0`) and `src/physics/physical-entity.cpp` (`5d67d2911862f368967d94f05be23ac4a773e88d8d05d832b512f00264d04f94`). This corrects the earlier hash mismatch suspicion; no source compiled. Postmortem says 7.929 s total, compile/link/publish 0 s, 730 cached skips, no pending paths. Its original `why` was based on the mistaken hash comparison and should not be reused as the build rationale. The EXE remains source generation 5; each scenario pins DLL 1088 SHA-256 `e37bb2e659cd01f931e864330eb7e1cda75af609901a03af5cd2a6435e3a70cf`.

| Test | Run | Result and first divergence | Supporting evidence |
|---|---|---|---|
| `rocket_settle_fuzz_v1`, seed 7 | `20261206_221213` | `FAIL`. First timeout at tick 480, speed 0.938 m/s, supported, up-dot -0.90376, wheel mask 0. Later report first shows side and tilted rest at tick 6432. | Client `PHYSICS_174` bytes 764454–765023; client report `PHYSICS_12782` bytes 40615038–40615887. Sidecar `logs/2026-12-06/20261206_221213/scenario-results/rocket_settle_fuzz_v1-scenario-rocket_settle_fuzz_v1-a52ac400.json` (63,564 bytes). |
| `rocket_settle_fuzz_v1`, seed 7 repeat | `20261206_221400` | `FAIL`. First timeout at tick 480, speed 2.726 m/s, unsupported, up-dot -0.17265, wheel mask 0. Later cumulative report records side=1 and tilted=1. | Client `PHYSICS_185` bytes 843844–844416; final client report `PHYSICS_14782` tick 7393, bytes 47685683–47686530. Sidecar `logs/2026-12-06/20261206_221400/scenario-results/rocket_settle_fuzz_v1-scenario-rocket_settle_fuzz_v1-10fc509d.json` (63,565 bytes). |
| `rocket_rigidbody_settle_v1` | `20261206_221335` | `PASS` on the same EXE and DLL identities as the two fuzz runs. Both wheel-less bodies slept face-supported by tick 90. | Server `PHYSICS_20` bytes 71037–72305 tick 0; `PHYSICS_317` bytes 1092836–1094573 tick 90. Sidecar `logs/2026-12-06/20261206_221335/scenario-results/rocket_rigidbody_settle_v1-scenario-rocket_rigidbody_settle_v1-07415441.json` (30,819 bytes). |

Both seed-7 replays observed the same configured initial position, orientation, linear velocity and angular velocity. Streaming `vehicle.drop.fuzz` records from each run shows the seeded boost choice and jump/dodge offsets match by kick index across the common prefix (including first kick index 2, jump offset 5, dodge offset 15, boost off). Client kick event ticks match through kick 3 (480, 749, 1199), then shift by 60 ticks beginning at kick 4 (1484 versus 1544); sample lengths differ by one kick. First timeout states also differ. The seed deterministically selects the recovery-control sequence, but does not make the full physics trajectory and timeout state tick-for-tick deterministic. Preserve this as a repeatable failure-class regression and keep tick-exact replayability open. The wheel-less PASS on the same DLL narrows the first owner to the vehicle wheel/recovery path relative to this shared rigid-body control; it does not prove general chassis settling or human acceptance.

These isolated runs completed cleanup; the primary Rocket League pair remained untouched. Raw `events.jsonl` journals remain in each run directory. The sidecars provide event references and selected raw excerpts without requiring full-journal reads.

Seed semantics decision is recorded in the dev-loop Decision log at `docs/specs/dev-loop/dev-loop.md`: equal seed and initial state must preserve per-kick action tuples; tick-exact physics determinism is a separate measured claim.

## Existing Rocket League scenario audit

Machine-readable results under `logs/2026-12-06/*/scenario-results/*.json` were summarized without opening run journals. The 44 Rocket League/vehicle scenario sidecars classify as 11 PASS, 21 FAIL, and 12 INCONCLUSIVE; none were BLOCKED in this set. Counts include repeated runs across different build identities, so they describe observed evidence, not a rate for one pinned build.

| Scenario | Results | Audit |
|---|---:|---|
| `rocket_settle_fuzz_v1` | 11 FAIL | Strict settling invariant works as a detector; every recorded run fails. Latest equal-seed runs reproduce failure class, but differ in tick timing and timeout state. |
| `rocket_rigidbody_settle_v1` | 5 PASS, 2 FAIL | Runs that pass prove the configured edge-biased and flat boxes reached face-supported sleep; earlier failures remain in history. |
| `rocket_rigidbody_settle_perturbed_v1` | 2 PASS, 4 FAIL | Mixed behavior across historical build identities; insufficient to call solver consistently verified. |
| `rocket_ball_hit_v1` | 2 PASS, 2 FAIL | Mixed outcomes; inspect pinned run evidence before treating as reliable. |
| `rocket_goal_curve_v1` | 1 PASS, 2 FAIL | Mixed outcomes; no stable acceptance. |
| `demo_flat_side_pose` | 1 PASS | Flat/side pose control assertion passes on its recorded build. |
| `rocket_airroll_dir_v1`, `rocket_ballcam_v1`, `rocket_boost_smooth_v1`, `rocket_dodge_360_v1`, `rocket_dodge_cancel_v1`, `rocket_ground_tilt_v1`, `rocket_input_rotation_v1`, `rocket_jump_airroll_v1`, `rocket_landing_flat_v1`, `rocket_landing_tilted_v1`, `rocket_no_underground_v1`, `rocket_wall_ceiling_v1` | 12 INCONCLUSIVE | These runs did not produce enough valid evidence to decide the expected behavior; do not count them as passing. |

The current 44-result tally differs from the earlier 34-result snapshot because additional sidecars were created during this work. The historical output contains 3 files without a recognized verdict and 2 BLOCKED sidecars, all outside the Rocket League/vehicle scenario subset above.

## Seeded probe bookkeeping correction

The original records exposed two false pre-attempt outcomes: the server classified the already spawned car before the first controlled drop, and the client emitted a timeout at tick 480 before attempt 1. `src/vehicles/vehicle-system.cpp` now makes the first controlled drop attempt 1, suppresses settle/timeout classification until that attempt begins, and increments an independent attempt index. Settled and timeout events now include position, quaternion, linear and angular velocity, speed, angular speed, and the settle class where applicable. The fuzz scenario no longer waits a fixed 55 seconds; it waits for report attempt 18 and fails if any attempt reports a forbidden rest or times out. Its acceptance remains strict: all four wheels or roof only; partial-upright, side, edge, corner, nose, and tail rests fail. User context and rationale are recorded in issue `issue-dad84e4e7c50` and the dev-loop Decision log.

This is diagnostic/probe correctness work and is not a gameplay fix. JSON parsing and root-dev-loop scenario parsing were checked. Build request `build-request-e65eed243026` was auto-approved and sent through the root dev-loop, but failed in `changed_source_preflight` after 17.27 seconds before compiling any translation unit; DLL generation stayed at 1088. The first error was `x86gprintrin.h:63:10: fatal error: external/luau/Common/include/lwpintrin.h: Invalid argument`. The toolchain's own `lwpintrin.h` exists, while the referenced Luau include path does not contain that name; the include resolution issue is not diagnosed. The matching postmortem reports 18 one-second samples, mean/peak host CPU 75.12%/91.54%, and minimum available memory 2.18 MiB. No runtime regression or wheel-less comparison of the modified source was produced. Do not retry until the resource condition is resolved and the include failure is understood.

## Generation 1090 retry and missing first-drop evidence

After host memory recovered, approved retry `build-request-beb276635b50` published DLL generation 1090, SHA-256 `c1eaf6b0080ca8dffd96340fc69fb68853c3cfdb340a26301bc241485bd088b8`; `src/vehicles/vehicle-system.cpp` compiled in 31.345s. The prior include error did not recur, which does not prove memory caused it. Its postmortem had no attached note (`why_missing=true`) because the prior note was consumed by the failed attempt; this friction is recorded in `issue-136d4553ff92` before the next independent compiler-input edit.

Root-dev-loop run `20261206_225247` pinned EXE source generation 5/SHA-256 `932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f` and DLL1090. `game.host.probe.started` records `GENERAL_4` on both server and client explicitly name `build/game/generation-1090/game-g1090.dll`; the result writer incorrectly selected client `game.generation.first_tick` as the DLL-load reference. Both process environments held seed 7 and the configured 13-float initial state. The server emitted `vehicle.profile.applied` for vehicle IDs 1 and 2 (`PHYSICS_9`, `PHYSICS_14`) and the client emitted `vehicle.entered` for vehicle 1 (`PHYSICS_15`), yet the full 180s scenario found no `vehicle.drop.fuzz`, `vehicle.fuzz.report`, or `vehicle.fuzz.timeout`. Compact result verdict: `INCONCLUSIVE`; first divergence assertion 0 expected the first drop and observed count 0. The writer also incorrectly substituted an ordinary client `vehicle.physics.tick` at tick 30 (position approximately `[-39.9619, 0.00017, 0.17017]`) for the configured controlled initial state. Sidecar: `logs/2026-12-06/20261206_225247/scenario-results/rocket_settle_fuzz_v1-scenario-rocket_settle_fuzz_v1-3112f14b.json`.

The incomplete run wrote 407.1 MB, including 324.1 MB of per-tick physics records; its main journal stream reached about 120 MB/min. `issue-3f776ce60511` now records a concrete target to end missing-first-drop diagnosis within 20s and under 40 MB while retaining the selected raw evidence. In response, the existing scenario now waits for a one-time `vehicle.fuzz.gate` and attempt 1 before the long attempt-18 wait. The event is registered in the canonical names list. `devscripts/dev-loop.py` now uses explicit per-process `game.host.probe.started`/`game.generation.activated` references for loaded DLL identity and leaves observed state null when an explicit configured initial state has no matching owner event. Those new edits are not runtime-verified yet; the next approved DLL build and root-dev-loop replay are pending.

Evidence retention correction: the complete journals for `20261206_221213` and `20261206_221400` were pruned after the earlier draft stated they remained. `journal-status.py` now reports only 0.1MB and 0.0MB in those run directories. The referenced PHYSICS records survive as selected raw excerpts in the 63KB sidecars. This evidence loss is recorded in storage issue `issue-3f776ce60511`; do not claim complete trajectory evidence is available.
