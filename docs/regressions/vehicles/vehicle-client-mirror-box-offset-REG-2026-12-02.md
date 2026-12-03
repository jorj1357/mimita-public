# Vehicle client mirror chassis box lost its collision offset

**Date:** 2026-12-02
**Issue:** `issue-e5a086b0a441`
**Spec:** `docs/specs/vehicles/rocket-league-physics-and-glb.md`
**Status:** FIXED in game generation 982; live runtime evidence recorded. Human
driving acceptance still pending.

## Symptom

In Rocket League freeplay, the visible car sat at about **5 degrees** with all
four wheels grounded, zero wheel compression, and no penetration. Throttle and
landing looked wrong because the chassis rested on a box that did not match the
server car.

## Reproduction

- Visible `vehicle-freeplay` run on `rl_arena`.
- Gen 977 run `20261203_034054`: vehicle 1 grounded tilt median 5.09 deg,
  zero wheel compression, `physics.wheel.pushback` never fired for vehicle 1.
- Gen 980 run `20261203_035501`: server car settled at 0.6 deg with ~21 mm
  compression; client-predicted car stayed at 4.95 deg with zero compression.
- Gen 981 diagnostic run `20261203_040412`: `vehicle.profile.resolved` reported
  server `box_center=(0.138757, 0, 0.20755)` and client
  `box_center=(0, 0, 0)` with identical half extents.

## First incorrect state

The client mirror's `PhysicalEntity::localTriangles` were built by the generic
physical-entity replication path with a box centered at the entity origin. The
server used the authored RocketSim hitbox offset. `applyVehicleEntitySpec`
copied mass, COM, friction, damping, and shape, but did not rebuild the
chassis triangles, so the client kept the centered box.

With the box centered at the origin, its bottom face sits near the wheel contact
plane. On a slight roll a box corner reaches the floor first, supports the car,
and leaves the suspension at full extension. That is the 5 deg rest and zero
compression.

## Fix

`applyVehicleEntitySpec` now rebuilds the chassis collision triangles from
`spec.collisionCenter` and `spec.collisionHalfExtents` (plus any authored wheel
spheres). Server spawn, client mirror, and local prediction therefore share one
collision box.

- File: `src/vehicles/vehicle-system.cpp`
- Function: `applyVehicleEntitySpec`
- Build: game generation 982, attempt
  `game-dll-20261203T040529200460Z-d9a935`

## Evidence after fix

Live visible run `20261203_040622`, game generation 982:

- `vehicle.profile.resolved`: client and server both report
  `box_center=(0.138757, 0, 0.20755)`,
  `box_half=(0.602535, 0.433497, 0.193295)`, mass 180 kg.
- At rest: both report **0.6 deg tilt**, **~21 mm compression** on all four
  wheels, speed 0.05 m/s.
- Throttle: **7.03 m/s at 0.6 deg tilt**.
- Jump/landing: `vehicle.landing` reported `tilt_deg=0.6039`,
  `wheel_mask=15`, `max_penetration_m=0`, `settled_on_wheels=true`.
- Zero `vehicle.penetration` for vehicle 1 in the run.

## Limits

- The creator has not yet driven the fixed build; this is runtime evidence, not
  human acceptance.
- Wall/ceiling, ball contact, hard landing, and the remaining special-rule
  deletion slices are still open.
- The client resolves the default `rl_soccar` profile while the server uses
  `rl_soccar_freeplay`. Both set `rocketsimModel=true`; the profile string
  difference is recorded but did not cause this defect.

## Reverse

Remove the chassis-triangle rebuild block added to `applyVehicleEntitySpec` and
rebuild the game DLL. Do not restore the centered client mirror box.
