# Task

- Task ID: rl-live-proof
- Session ID: session-b73c5b89d53f
- Owner: rl-live-proof
- Focus: Prove Rocket League handling live; fix the client chassis mirror and wheel damping.
- Summary: Live gen 977/980/981 showed the server settling at 0.6 deg while the client-predicted car stayed at 5 deg with zero wheel compression. The diagnostic proved the client mirror chassis box was centered at (0,0,0) instead of the authored RocketSim offset. `applyVehicleEntitySpec` now rebuilds the chassis triangles from `spec.collisionCenter`. Gen 982 client and server both settle at 0.6 deg with ~21 mm compression; throttle and jump/landing are clean.
- Status: Runtime proof recorded. Human driving acceptance pending. Visible run left running for the creator.
- Date, time, timezone: 2026-12-03T04:10:00Z, ISO 8601
- Branch: `checkpoint/one-checkout-condensation-20261111`
- Base commit: `f0dc4f7d`
- Final commit: (not committed; working tree)

# Pre-existing changes

- The working tree already contained many unrelated modifications from other
  agents: `config/accounts/default.json`, `config/analytics.json`,
  `devscripts/blender-ai`, `devscripts/dev_loop/gui.py`,
  `docs/issues/README.md`, several issue documents, and dashboard specs.
- `src/physics/physical-entity.cpp` already contained the real box/triangle
  narrowphase from the prior `rl-box-contact` session and game generation 977.
  This session exercised it live but did not edit it.
- `src/vehicles/rl-constants.h` already contained the pushback constants from
  the prior session; this session did not edit it.

# Requested behavior

The creator asked to stop using scenarios/headless proof and test Rocket League
handling live: make the car drive, land flat, support its wheels, and stop
resting at a visible tilt.

# Specification alignment

- `docs/specs/vehicles/rocket-league-physics-and-glb.md`
- `docs/specs/vehicles/rocketsim-parity.md` §1a/§1b
- `docs/specs/moving-physical-objects/moving-physical-objects.md`
- The fix keeps one chassis collision owner and does not add a vehicle-specific
  force or a second solver.

# Exact implementation changes

## File: `src/vehicles/vehicle-system.cpp`

- `rlParityWheels`: replaced the port's `2.5x critical` damping with RocketSim
  BTVehicle compression 25 / relaxation 40, scaled by the same front/rear force
  scale as the spring. The old damping held the chassis at full suspension
  extension, so the spring never carried the car.
- Added one bounded `vehicle.profile.resolved` event per vehicle/profile change:
  resolved profile, `rocketsim_model`, client/server role, mass, COM, chassis
  box center/half extents, and triangle count.
- `applyVehicleEntitySpec`: rebuild the chassis collision triangles from
  `spec.collisionCenter`/`spec.collisionHalfExtents` and any authored wheel
  spheres. The client mirror had been created by generic entity replication
  with a centered box; this makes server spawn, client mirror, and local
  prediction share one collision box.

## File: `docs/specs/moving-physical-objects/gravity-gun-and-materials.md`

- Added the future gravity gun, material presets, mass/edge impact damage, and
  camera hit-flinch spec. This is spec-only and separate from the RL proof.

## File: `docs/specs/moving-physical-objects/moving-physical-objects.md`

- Linked the future gravity-gun/materials spec.

## File: `docs/specs/vehicles/rocket-league-physics-and-glb.md`

- Recorded the live gen 977 checkpoint and the gen 980-982 client-mirror box
  follow-up, including the exact run IDs and measured values.

## File: `docs/regressions/vehicles/vehicle-client-mirror-box-offset-REG-2026-12-02.md`

- Added the confirmed regression record for the client mirror box offset.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `src/vehicles/vehicle-system.cpp` | 2.5x critical damping; no chassis rebuild; no resolution event | RocketSim damping; chassis rebuild; bounded resolve event | Fix full-extension hover and client box offset | Revert the three blocks |
| `docs/specs/moving-physical-objects/gravity-gun-and-materials.md` | absent | future spec | Creator requested durable future spec | delete |
| `docs/specs/moving-physical-objects/moving-physical-objects.md` | no link | link | discovery | remove bullet |
| `docs/specs/vehicles/rocket-league-physics-and-glb.md` | gen 977 checkpoint only | gen 980-982 evidence | durable proof | remove added sections |
| `docs/regressions/vehicles/vehicle-client-mirror-box-offset-REG-2026-12-02.md` | absent | regression record | confirmed defect | delete |

# Contract / ABI changes

- None. No public ABI or packet change.
- A new bounded physics event name is added: `vehicle.profile.resolved`.

# State / schema changes

- None.

# Deleted paths

None.

# Diagnostics

- Owner/category: Physics/Network.
- Input: live visible RL freeplay run, vehicle 1.
- Decision: compare client and server `vehicle.profile.resolved` and
  `vehicle.state`.
- Output: `vehicle.profile.resolved`, existing `vehicle.attitude`,
  `vehicle.state`, `vehicle.landing`, `vehicle.penetration`.
- Failure or rejection reason: the client mirror box center was (0,0,0).
- Rate limiting: one `vehicle.profile.resolved` per vehicle/profile change.

# Validation

- Builds through the root dev-loop:
  - gen 977 `game-dll-20261203T030116176580Z-b59406` (prior box/pushback)
  - gen 980 `game-dll-20261203T035359601302Z-8e6a96` (damping, success 37 s)
  - gen 981 `game-dll-20261203T040318127721Z-8b443f` (diagnostic, success)
  - gen 982 `game-dll-20261203T040529200460Z-d9a935` (chassis rebuild, success 21 s)
- Live visible runs:
  - `20261203_034054` gen 977
  - `20261203_035501` gen 980
  - `20261203_040412` gen 981
  - `20261203_040622` gen 982 (left running for creator driving)
- No scenarios and no headless run were used for this proof.

# Measured evidence

- Gen 977: vehicle 1 throttle ~13.0-13.5 m/s; jump/landing clean; grounded tilt
  median 5.09 deg, p90 6.95 deg, max 8.64 deg; wheel compression 0; no
  `vehicle.penetration`.
- Gen 980: server 0.6 deg / ~21 mm compression; client 4.95 deg / 0 compression.
- Gen 981: server `box_center=(0.138757, 0, 0.20755)`; client
  `box_center=(0, 0, 0)`; both half extents `(0.602535, 0.433497, 0.193295)`.
- Gen 982: client and server both 0.6 deg, ~21 mm compression, speed 0.05 at
  rest; throttle 7.03 m/s at 0.6 deg; landing `tilt_deg=0.6039`,
  `wheel_mask=15`, `max_penetration_m=0`, `settled_on_wheels=true`; zero
  `vehicle.penetration` for vehicle 1.

# Regression review

- Regression entry appended: yes,
  `docs/regressions/vehicles/vehicle-client-mirror-box-offset-REG-2026-12-02.md`.
- Why this is a confirmed regression: live gen 981 proved the client box center
  differed from the server; gen 982 removed the difference and both settled
  identically.

# Human acceptance

- Visual review: the gen 982 visible run is running; creator driving pending.
- Gameplay review: not yet recorded.
- Multiplayer review: not performed.
- Still unverified: wall/ceiling, ball contact, hard landing, roof recovery,
  and the remaining special-rule deletion.

# Agent handoff context

- Owner: rl-live-proof.
- Focus: RL chassis contact and live proof.
- Files to check: `src/vehicles/vehicle-system.cpp`,
  `src/physics/physical-entity.cpp`, the two vehicle specs.
- What another agent should not redo: do not re-add a centered client chassis
  box; do not replace the RocketSim damping with critical damping.
- Next exact step: creator drives visible run `20261203_040622`; then test
  wall/ceiling and ball, and delete the chassis contact filter/teleport one at
  a time.

# Automatic evidence

- Branch/base/final: `checkpoint/one-checkout-condensation-20261111` / `f0dc4f7d` / not committed.
- Git status: source and docs changes uncommitted; unrelated pre-existing
  modifications remain.
- Build identity: EXE `2026-12-02T11:50:21.385428Z:2ebde...`; game generations
  977, 980, 981, 982.
- Artifact: `build/game/generation-982/game-g982.dll`.
- Journal: `logs/2026-12-03/20261203_040622/{server-01,client-01}/events.jsonl`.
- Session ID: session-b73c5b89d53f.

# How to reverse

- Revert the three `src/vehicles/vehicle-system.cpp` blocks with `git checkout`
  only if the tree is otherwise clean; preserve other agents' edits.
- Restore the previous game generation if needed; do not restore the centered
  client mirror box.

# Related feature record

- Issue: `issue-e5a086b0a441`
- Spec: `docs/specs/vehicles/rocket-league-physics-and-glb.md`
- Regression: `docs/regressions/vehicles/vehicle-client-mirror-box-offset-REG-2026-12-02.md`
