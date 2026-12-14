# RocketGPU production integration, jitter diagnosis, and simulation interface

# Task

- Task ID: work-66a80529252b
- Owner: Atlas
- Summary: Integrated RocketGPU as a selectable authoritative RL backend in MiMITA, diagnosed and fixed the visible tick jitter, and published/implemented the production simulation interface Chronos uses for step ownership, full-state load, digest, checkpoints, and diagnostics.
- Status: Gate 1 passed for the measured runtime path; Gate 2 visible human driving acceptance remains open.
- Date, time, timezone: 2026-12-14T23:09:29Z
- Branch: current shared checkout branch

# Requested behavior

Make RocketGPU a selectable authoritative physics backend with 120 Hz car/ball simulation, runtime reference arena loading, spawning/reset, snapshots, input, dodge availability, camera integration, exclusive ownership, full-state checkpoints, and runtime identity. Diagnose the reported up/down render jitter by tracing native solver, converted, entity, render, wheel, and camera transforms with independent physics tick and render frame. Do not blindly add smoothing. Publish the real simulation interface for Chronos, including step ownership, full-state loading, state digest, save/restore, and contact/suspension diagnostics.

# Decision record

- Problem and observed evidence:
  1. RocketGPU compat state is in Unreal units (100 UU/m), not 2 units/m. Probe run `20261214_224106` showed a car starting at `z=0.20 m` ejected to `final_z=6.57 m` and settling at `settle_z=8.5016 m` with `on_ground=true`; the 2x conversion placed the chassis ~16 UU below floor rest.
  2. External-owned entities skip the entity fixed-tick loop, so the bridge never advanced `previousTransform`. `physicalEntityRenderTransform` interpolated from a stale spawn transform to the current pose with a sawtooth `renderAlpha`.
  3. The server network pose path adopted the client-predicted pose while RocketGPU owned the chassis (`vehicle.pose.accepted`), creating an alternating second writer.
  4. A client could run its first vehicle tick before the networked ball entity existed, causing an ownership-conflict freeze instead of waiting.
- Options considered:
  1. Add visual smoothing to hide jitter - rejected because it hides stale interpolation and violates the no-blind-smoothing instruction.
  2. Keep client pose adoption on the server - rejected because it creates two writers for the same authoritative car.
  3. Fix the unit/basis conversion, advance `previousTransform` in the external-physics bridge, reject server pose adoption while RocketGPU owns the chassis, and wait for the ball entity before creating the client simulation - chosen.
  4. Use public-state-only checkpoints - rejected because hidden wheel runtime, solver scratch, and retained manifolds would be lost; wrapper + full native arrays are stored instead.
- Why this option: it fixes the actual data path (solver -> conversion -> entity -> render -> wheels/camera), keeps one authoritative writer, and preserves deterministic full-state restoration.
- Falsifiable check: layer trace interpolation error stays below `1e-5 m`; entity equals converted snapshot; probe reports `ok=true` for checkpoint/fresh/reset/read-only/fallback/step-ownership/digest/full-state-load/diagnostics; zero `vehicle.pose.accepted` and ownership conflicts during RocketGPU play.
- Rollback: revert `src/rl_physics/rl_simulation.h`, `rl_rocketgpu_simulation.*`, adapter/bridge edits, `vehicle-system.cpp`, `vehicle-render.cpp`, network ownership guard, build target scripts, and generated arena assets; existing `mimita` and `rocketsim` selectors remain unchanged.

# Exact implementation changes

## `src/rl_physics/rl_simulation.h`, `rl_simulation.cpp`, `rl_simulation_internal.h`

- Published stable engine-neutral `rl_physics::Simulation` contract: `step`/`stepAs`, `setStepOwner`/`stepOwner`, `getState`, `setControls`, `saveCheckpoint`/`restoreCheckpoint`, `reset`, `getTick`, `getBackendIdentity`, `saveFullState`/`loadFullState`, `getStateDigest`, and `getDiagnostics`.
- Snapshots carry MiMITA metres/quaternion plus native backend values for tracing; diagnostics report capability flags and contacts, with suspension explicitly unavailable where upstream does not expose compression.
- Reused shared `Vec3`/`Controls` types by making `rl_physics_core.h` include `rl_simulation.h`.

## `src/rl_physics/rl_rocketgpu_simulation.h/.cpp`, stub

- RocketGPU `SOCCAR` 120 Hz arena creation, Octane config, car/ball seeding, input staging, full-state wrapper+all-`GetFullState` arrays save/load, checkpoint identity validation, deterministic reset/restore, digest, diagnostics, and step ownership.
- Proper +90 degree Z coordinate conversion (`100 UU/m`) between RocketGPU and MiMITA; runtime arena manifest SHA-256 verification with fail-closed explicit roots.
- Stub implementation for builds without the pinned RocketGPU checkout.

## `src/vehicles/rocketsim-backend.*`, `rl-physics-owner.h`, `vehicle-system.cpp`

- Selectable `rocketgpu` alongside preserved `rocketsim` and `mimita`; live backend identity events carry revision, library hash, cache key, arena manifest hash, triangle count, and 120 Hz.
- Bridge updates `previousTransform` before publishing each external pose; waits for ball state on client start; freeplay auto-step yields when another owner holds step ownership.
- Narrow ownership query for networking.

## `src/vehicles/vehicle-render.cpp`, `vehicle-commands.cpp`, `src/network/vehicle-networking.cpp`

- Bounded `vehicle.render.layer_trace` (opt-in with `MIMITA_RL_LAYER_TRACE`) records backend, physics tick, entity tick, render frame, render alpha, native/converted/entity/previous/render/camera positions, and wheel transforms.
- `rl_checkpoint_probe` verifies checkpoint determinism, fresh restore, reset, read-only snapshots, explicit fallback failure, step ownership, digest, full-state load, diagnostics, and settle behavior.
- Server rejects client pose adoption while RocketGPU owns the chassis.

## `devscripts/rl_physics_target.py`, `game_build_worker.py`, `rocketgpu_dependency.py`; `assets/maps/rl/rocketgpu/`

- Added cached dev-loop-owned RocketGPU simulation archive built against the cached `libRocketGPU.a` and linked into the game; gnu++17 matching upstream.
- Added runtime reference collision manifest and 16 verified `.cmf` slots derived from `arena2_normalized.glb`.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `src/rl_physics/rl_simulation*.{h,cpp}`, `rl_rocketgpu_simulation*` | absent | public interface + RocketGPU producer | production integration | delete with build target |
| `src/vehicles/rocketsim-backend.*`, `vehicle-system.cpp`, `vehicle-commands.cpp` | RocketSim/MiMITA only | selectable generalized external backend + probe | playable RocketGPU | revert |
| `src/vehicles/vehicle-render.cpp` | no layer trace | bounded opt-in layer trace | jitter diagnosis | revert |
| `src/vehicles/rl-physics-owner.h`, `src/network/vehicle-networking.cpp` | client pose accepted | reject while RocketGPU owns chassis | exclusive owner | revert |
| `devscripts/rl_physics_target.py`, `game_build_worker.py`, `rocketgpu_dependency.py` | RocketSim archive only | cached RocketGPU simulation archive link | dev-loop build | revert |
| `assets/maps/rl/rocketgpu/` | absent | runtime manifest + 16 cmf files | runtime arena | delete |
| `docs/specs/vehicles/rocketgpu-backend.md` | no decision log | decision record | durable reasoning | revert |

# Validation

- Source/build: generation 1257 published from build attempt `game-dll-20261214T230514486315Z-426067`; first successful integration build 1250; all compiles through root dev-loop. Remaining postmortem note: slow TUs and host resource pressure, not physics failures.
- Runtime (pinned generation 1257, run `20261214_230719`, `MIMITA_RL_PHYSICS_BACKEND=rocketgpu`):
  - Backend selected event: `rocketgpu`, 120 Hz, revision `506bb8ab...`, arena manifest `5741b495...`, 8020 triangles.
  - `rl_checkpoint_probe`: `ok=true`; checkpoint/fresh restore/reset/read-only/fallback/step-ownership/state-digest/full-state-load/diagnostics all true; settle `z=0.170123 m`, speed `0.00271 m/s`, `on_ground=true`.
  - Layer trace: 1076 samples, 186 moving samples; render interpolation max error `3.13e-6 m` (mean `6.08e-7 m`); entity==converted exact; native UU -> MiMITA max error `9.16e-7 m`; physics tick `1905`, entity tick `2139`, render frame `2325` recorded independently; wheels use the same render transform.
  - Exclusive ownership: zero `vehicle.pose.accepted`, zero ownership conflicts.
  - Idle jitter probe: `matches=true`, vehicle accel `8e-6 m`, raw lag `4e-6 m`, camera angular accel `0`.
  - Driving jitter probe window was flagged (`accel_max=0.1477`) during a window with host frame hitches (`client.frame.hitch`; CPU 100% software render); layer trace shows exact interpolation and no alternating writers. Report `.dev/rl-physics-gate1/rocketgpu-jitter-diagnosis-20261214_230719.json`.
- Additional earlier report: `.dev/rl-physics-gate1/rocketgpu-jitter-diagnosis-20261214_225438.json`.
- Human acceptance: Gate 2 open. Visible isolated freeplay run `20261214_230719` (generation 1257, rl_arena, RocketGPU) was left open at the spawn for human watch/drive validation.
