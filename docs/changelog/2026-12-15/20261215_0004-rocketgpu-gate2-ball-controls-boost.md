# RocketGPU Gate 2 fixes: ball snapping, control directions, and va_infboost

# Task

- Task ID: work-gate2-followups
- Owner: Atlas
- Summary: Fixed the three human Gate 2 defects on the accepted RocketGPU baseline: client-side duplicate ownership caused visible ball snapping; MiMITA input signs were passed unchanged into RocketGPU's opposite left/up native convention; `va_infboost 1` was never applied to the authoritative RocketGPU booster. Added regression probes and a RocketGPU-specific scenario suite.
- Status: Code and automated runtime regression proof complete on generation 1262. Human watch/drive acceptance of the visible fixes remains open.
- Date, time, timezone: 2026-12-15T00:04:35Z
- Branch: current shared checkout branch

# Requested behavior

Preserve the human-accepted RocketGPU physics baseline (commit `93fe722d176e3d02625029604d01187dc6e363c5`, solver revision `506bb8ab...`). Investigate ball snapping through authoritative solver state, server ball state, snapshots, client prediction, reconciliation, interpolation and transform ownership, identify the first incorrect boundary, and do not change native ball physics to hide networking/rendering defects. Audit controller and KBM mapping for throttle, reverse, steering, pitch, yaw, roll, air roll, jump, boost and handbrake, with independent directional tests. Connect `va_infboost 1` to the authoritative RocketGPU boost configuration and prove boost holds while enabled and drains normally when disabled. Add regression tests for all three fixes.

# Decision record

- Problem and observed evidence:
  1. **Ball snapping:** run `20261214_230719` (generation 1257) logged 47,712 client `arena.ball.soft_correct` events (102 position, 6,865 `snap_divergence`, 40,745 `snap_reset`). At 454.18 s the client's local RocketGPU ball was stationary at `(0,0,0.9145)` while the server authoritative snapshot was moving at `(0.202,-1.976,0.940)` with velocity `(0.438,-3.750,0.696)`. The server solver state and server ball entity matched; snapshots carried the correct server state. The first incorrect boundary was client duplicate RocketGPU ownership: `mpProcessPhysicalEntityStatePacket` wrote snapshot corrections into the MiMITA `PhysicalEntity` transform, then the next client RocketGPU step (`stepAndSyncRocketGpu`/`syncSnapshotBodyToMiMita`) overwrote the same entity from the divergent local solver, alternating every snapshot.
  2. **Flipped controls:** a live `vehicle_input local 1 0 0.5 1 0` test on the old build drove the car toward MiMITA `+Y` (left) while the right-steer key was positive. RocketGPU native `CarControls` use `+pitch` nose-up and `+steer/+yaw/+roll` left, while MiMITA `VehicleInput` uses `+pitch` nose-down (W) and `+steer/+yaw/+roll` right. Newton independently measured the same native sign table from recorded RocketGPU states.
  3. **Infinite boost:** `va_infboost` only set `VehicleState.infiniteBoost`; the authoritative RocketGPU simulation never received it, so `VehicleState` was overwritten each tick by the draining native car boost (`rsState.boost`).
- Options considered:
  1. Feed server snapshots back into a client RocketGPU ball arena while keeping client prediction - rejected because it needs rollback/replay authority not defined for freeplay and still violates R-RL-NET-01's single server-authoritative RocketGPU owner.
  2. Negate signs inside `rl_physics::Controls`/`toCarControls` - rejected because `rl_physics::Controls` is the recorded/replay truth convention; changing it would corrupt recorded input replay and Newton/Chronos truth work. The conversion belongs once at the MiMITA `VehicleInput` -> external backend boundary.
  3. Globally set RocketGPU `boost_used_per_second = 0` for infinite boost - rejected because it alters the accepted solver mutator configuration and affects all cars rather than the single `va_infboost` car.
  4. Smooth or tune native ball physics - rejected because the defect was transform ownership/networking, not solver output.
  5. Make a connected RocketGPU client a server-authoritative snapshot mirror (no local solver), keep the ball `serverDriven` in RocketGPU mode, interpolate authoritative snapshots with measured spans and snap real teleports; negate steer/pitch/yaw/roll once in the MiMITA-to-native conversion; add an explicit `Simulation::setInfiniteBoost` that patches `car_states.boost` to the RocketGPU mutator `boost_max` only while enabled - chosen.
- Why this option: each fix removes the actual incorrect owner/boundary, preserves RocketGPU solver constants and replay/truth semantics, and uses existing server snapshot interpolation and authoritative surfaces.
- Falsifiable check: on a pinned RocketGPU generation, `rl_regression_probe` reports `ok=true` for all mapping and directional solver cases and boost hold/resume cases; the client journal has zero `arena.ball.soft_correct`, zero `vehicle.pose.server_error`, zero ownership conflicts, and server-driven ball state; HUD boost reaches and holds 100 while `va_infboost 1` is active and drops after `va_infboost 0`; existing checkpoint probe remains all-true; native solver library/constants and bit-exact verification inputs are unchanged.
- Rollback: revert the edited paths below; no solver source or constants were modified.

# Exact implementation changes

- `src/rl_physics/rl_simulation.h`: added `CarSnapshot::handbrake` (authoritative `CarStateCompat.handbrakeVal`) and additive virtual `Simulation::setInfiniteBoost(carId, enabled, error)` with default unsupported failure.
- `src/rl_physics/rl_rocketgpu_simulation.cpp`: implemented `setInfiniteBoost` using `GetFullState({"car_states"})`/`SetFullState` to set `car_states.boost` to `GetMutatorConfig().boost_max` only for enabled cars; applies after every step, after enable, and after restore/reset/load; no constants changed.
- `src/vehicles/rocketsim-backend.h/.cpp`: `toSimulationControls` and `captureCarSnapshot` now negate MiMITA steer/pitch/yaw/roll into native RocketGPU/RocketSim signs; `RocketSimBackend::setInfiniteBoost` stores and forwards the override; added `runRocketGpuRegressionProbe()` with 13 mapping checks, 15 real-solver directional checks, and infinite-boost hold/resume checks; added `rocketGpuBackendRequested()`.
- `src/vehicles/rl-physics-owner.h`: declared `rocketGpuBackendRequested()`.
- `src/vehicles/vehicle-system.cpp`: connected RocketGPU clients now stay server-authoritative mirrors (`serverDriven`, `clientPredicted=false`, `serverMirror=true`), log `vehicle.prediction.disabled` and a client mirror selection event, bypass local RocketGPU solver creation, forward input through `sampleLocalInput`, expire mirror input override ticks, and pass `state.infiniteBoost` to the backend each tick.
- `src/network/multiplayer-physical-entities.cpp`: in RocketGPU mode the replicated arena ball remains `serverDriven` instead of `clientPredicted`; the ball soft-correction branch only runs for client-predicted balls; server-driven snapshot interpolation uses a measured 8 ms minimum span and snaps real RocketGPU teleports (goal reset/placement) instead of zipping across the arena.
- `src/network/server-packet-chat.cpp`: server `va_infboost` logs a canonical `vehicle.infboost` event with enabled state and source.
- `src/vehicles/vehicle-commands.cpp`: added terminal command `rl_regression_probe` emitting `vehicle.physics.backend.regression_probe` with per-case results and boost metrics.
- `devscripts/scenarios/rocket_rocketgpu_regressions_v1.json`, `devscripts/scenarios/suites/rl_rocketgpu_regressions_v1.json`, `devscripts/quality/test_rocketgpu_regressions.py`: durable scenario/suite/unit regression contract for all three fixes.
- `docs/specs/vehicles/rocketgpu-backend.md`: appended the Gate 2 decision log entry.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `src/rl_physics/rl_simulation.h` | no handbrake snapshot; no boost override API | handbrake field; additive `setInfiniteBoost` | expose authoritative handbrake and boost override | revert |
| `src/rl_physics/rl_rocketgpu_simulation.cpp` | boost drained; no override | patches native boost field to mutator max while enabled | make `va_infboost` authoritative | revert |
| `src/vehicles/rocketsim-backend.h/.cpp` | direct signed controls; no probe | sign conversion, boost bridge, regression probe | fix flipped controls and prove directions/boost | revert |
| `src/vehicles/rl-physics-owner.h` | ownership guard only | add requested-backend query | client mirror selection | revert |
| `src/vehicles/vehicle-system.cpp` | client ran second RocketGPU solver; boost flag unused | server-authoritative client mirror; boost passed to backend | remove duplicate ownership / connect infboost | revert |
| `src/network/multiplayer-physical-entities.cpp` | ball client-predicted and overwritten; min 20 ms span | ball server-driven mirror; measured span/teleport snap | fix ball snapping root boundary | revert |
| `src/network/server-packet-chat.cpp` | server infboost had no event | logs `vehicle.infboost` on server | evidence for server authority | revert |
| `src/vehicles/vehicle-commands.cpp` | no regression command | `rl_regression_probe` | runtime proof/regression | revert |
| `devscripts/scenarios/rocket_rocketgpu_regressions_v1.json`, `devscripts/scenarios/suites/rl_rocketgpu_regressions_v1.json`, `devscripts/quality/test_rocketgpu_regressions.py` | absent | scenario/suite/unit regression contract | all three fixes require regression tests | delete |
| `docs/specs/vehicles/rocketgpu-backend.md` | prior decisions | Gate 2 decision log appended | durable reasoning | revert |

# Validation

- Source/build:
  - Build request `build-request-a580fcca14a7`, attempt `game-dll-20261214T235106232529Z-058a78`, published generation **1261** (no errors; 202.4 s vs 120 s budget; compile 150.4 s, 10 TUs, queue max 133.1 s; postmortem recorded on issue `issue-0238d76dc3ed`).
  - Build request `build-request-9afc14e38c84`, attempt `game-dll-20261214T235832834316Z-9cfbd3`, published generation **1262** (no errors; 74.95 s vs 120 s budget; compile 41.0 s, 4 TUs, link 4.34 s; postmortem recorded on issue `issue-0238d76dc3ed`).
- Runtime (pinned generation 1262, run `20261215_000113`, `MIMITA_RL_PHYSICS_BACKEND=rocketgpu`):
  - `rl-regression.py --suite devscripts/scenarios/suites/rl_rocketgpu_regressions_v1.json --run --only rocket_rocketgpu_regressions_v1`: **PASS**, 10/10 assertions, result `logs/2026-12-15/20261215_000113/scenario-results/rocket_rocketgpu_regressions_v1-scenario-rocket_rocketgpu_regressions_v1-ce002a47.json`.
  - Client selected `backend=rocketgpu`, `client_role=authoritative_snapshot_mirror`, `local_solver=false`; server selected `backend=rocketgpu`.
  - `rl_regression_probe`: `ok=true`, `mapping_ok=true`, `input_directions_ok=true`, `infinite_boost_ok=true`; 28/28 input cases passed: throttle +1.729 m, reverse -1.729 m, steer right forward.y -0.988 / left +0.988, pitch down forward.z -0.181 / up +0.181, yaw right forward.y -0.132 / left +0.132, roll right up.y -0.426 / left +0.426, air roll right/left ±0.426, jump z +0.321 m, boost+throttle forward and normal drain, handbrake 1.0.
  - Infinite boost probe: min boost while 120 ticks enabled = `100.0` (max observed `100.0`); after disable 60 ticks boost = `83.350`, consumed `16.650` (normal 33.3/s drain resumed). Server/client `vehicle.infboost` events log enabled on/off.
  - Ball mirror: client `arena.ball.state` is `serverDriven=true`; 0 `arena.ball.soft_correct`, 0 `vehicle.pose.server_error`, 0 `vehicle.physics.backend.ownership_conflict`; server ball hit moved and client tracked it smoothly (`client last (15.61,0,0.9315)` vs server `(15.23,0,0.9315)`).
  - Report: `.dev/rl-physics-gate1/rocketgpu-gate2-regressions-20261215_000113.json`.
- Runtime (pinned generation 1262, run `20261215_000205`, `MIMITA_RL_PHYSICS_BACKEND=rocketgpu`):
  - `rl_checkpoint_probe`: `ok=true`; checkpoint/fresh restore/reset/read-only/fallback/step ownership/state digest/full-state load/diagnostics all true; settle `z=0.170123 m`, speed `0.002711 m/s`, `on_ground=true`; accepted CarPhysics baseline unchanged.
  - Controller virtual audit (`gamepad_virtual`) observed `vehicle.input.local`: throttle=1, brake=1, steer right +1/yaw +1, steer left -1/yaw -1, jump/boost/powerslide/handbrake all true, powerslide+steer right -> roll +1/yaw 0, powerslide+steer left -> roll -1/yaw 0. KBM binding config (`rl_soccar_freeplay.json`) and gamepad config (`gamepad.json`) checked for every action; unit test `devscripts/quality/test_rocketgpu_regressions.py` passes all 4 checks.
  - `va_infboost 1` with held boost showed HUD boost 100 while enabled; `va_infboost 0` resumed draining (HUD 94, 78, 67, 51, 34 after off).
  - Report: `.dev/rl-physics-gate1/rocketgpu-gate2-runtime-audit-20261215_000205.json`.
- Native physics preservation: no RocketGPU checkout, solver library, collision mesh, or native physics constants were modified; existing checkpoint determinism probe remains bit-exact and generation 1262 `rl_checkpoint_probe` is all-true.
- Human acceptance: Gate 2 visible watch/drive acceptance of the fixed ball/controls/boost behavior remains open (numerical/scenario proof does not claim human acceptance).
