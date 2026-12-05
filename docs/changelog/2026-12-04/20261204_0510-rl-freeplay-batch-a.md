# RL freeplay batch A — air cap, actual rotation, cancel damping, roof righting, goal containment

Date: 2026-12-04
Agent: `rl-freeplay-1to1`
Issue: `issue-9a83c12db29a`
Spec: `docs/specs/vehicles/rl-freeplay-1to1.md` (§2, §4, §10, §12d, §14, §15)

## Source

- `config/vehicle-profiles/rl_soccar.json`, `rl_soccar_freeplay.json`:
  `airControl.maxAngularVelocity` restored to **5.5**. The 9.5 full-flip cap
  remains on `flip.maxAngularVelocity`.
- `src/vehicles/vehicle-system.cpp`:
  - actual rotation now accumulates the chassis quaternion delta from flip start
    through touchdown, and `vehicle.landing` logs
    `flip_actual_rotation_deg_total`, `flip_reported_rotation_deg_total`, and
    `flip_cancelled`;
  - cancel applies exponential residual-spin damping about the flip axis while
    the opposing stick scales the dodge torque;
  - stick air control is gated on **no wheel contact** instead of `supported`,
    so a roof/chassis-supported car can right itself;
  - `containArenaVehicle` clamps to the nearest valid region (field or goal
    recess) and logs `region`, `correction_m`, and the last contact normal.
- `src/vehicles/vehicle-system.h`, `src/vehicles/vehicle-commands.cpp`:
  `vehicle_cancel [rate|off]` live override (default 20/s, 0 disables).
- Spec and `rocketsim-parity.md` decision log updated. The obsolete 240 Hz
  double `rlParityWheels` wording was corrected: the current tree makes one
  call at `dt = 1/120`; only the two-pass split remains.

## Build

- Request `build-request-ad48c6190f41`, attempt
  `game-dll-20261204T045159958856Z-aa9249`, note `49691d7b6dc5`.
- Published generation **1024**, 181.4 s, under the 240 s budget.
- DLL `build/game/generation-1024/game-g1024.dll`, SHA-256
  `4e46f280698ebd3fe12a3211e32e72be8c4ac75f4b45dd92796040e5ce25b727`.
- Snapshot hashes equal live:
  `vehicle-system.cpp` `127e61a3e12ed2e6f7c84a70a13a48171a256d46fbacec3a1c5343a9efed16de`,
  `vehicle-commands.cpp` `62f467ba43311192d2b4bc20d0ce9db768314d47253b5da1c799ea87eb0c46da`.
- `vehicle_cancel` is present three times in the built DLL.
- Gen 1023 was built from pre-final hard-link snapshots and omitted the final
  edits; recorded as `issue-df4cf4a36f14`. Gen 1024 is the first valid batch A
  artifact.

## Runtime evidence (run `20261204_045715`, pinned gen 1024)

- **Air cap:** two clean forward dodges (tick 38573 and tick 72662) log
  `applied_limit 9.5`, `air_limit 5.5`; `vehicle.state` angular speed is 9.5
  during the flip and clamps to 5.5 immediately after the torque window.
- **Actual vs reported rotation:** tick 72662 actual `348.414886°` versus
  reported `414.296997°`; tick 38573 actual `348.455780°` versus reported
  `414.297028°`. The reported metric overstates by ~66°; actual is truth.
- **Goal containment:** teleports to the two reported bad poses
  `(57.8, 8.517, 0.757)` and `(-59.58, -0.658, 1.626)` produced **zero**
  `vehicle.out_of_world` events. Teleport to `(55, 9.0, 0.5)` produced one
  `goal_recess` correction of **0.49244976 m** (`y 9.0 -> 8.5075502`,
  last contact normal `[0.4773, 0, 0.8787]`), not a 7–9 m snap.
- **Cancel command:** `vehicle_cancel` completed on gen 1024; the default
  `damping_rate 20.0` is present on `vehicle.flip`, and
  `vehicle.flip.cancel` records `damping_rate`/`spin_after`.
- Not measured cleanly: the cancel spin-decay trace and roof/chassis stick
  righting. The host agent-command queue ignored `not_before_ms` and applied a
  19-step schedule in one frame, so the timed probe was invalid. Recorded as
  `issue-f8446e81cf00`.

## Tooling findings

- `issue-df4cf4a36f14`: a build can publish a generation compiled from
  pre-final hard-link snapshot bytes and omit the saved file.
- `issue-f8446e81cf00`: the host-owned agent command queue dispatches
  `not_before_ms` commands immediately instead of scheduling them.
- `issue-338a41a6453b`: two different `vehicle.flip` events (dodge finished and
  up-vector threshold) share one event name.

## Next

1. Creator drives run `20261204_045715` (gen 1024, `rl_arena` freeplay) and
   accepts/changes dodge, cancel, roof/side righting, and goal-post feel.
2. Fix the host command queue timing (`issue-f8446e81cf00`) before any further
   scripted timing proof; then record a clean cancel spin-decay trace and a
   roof-supported stick-righting trace.
3. Remaining spec work: edge recovery while rocking, wall per-wheel ray
   diagnostics/grace, contact-torque event, `rlParityWheels` two-pass split,
   and the ball replay/velocity-preserving reconciliation.

No human acceptance or ball-reconciliation claim is made here.
