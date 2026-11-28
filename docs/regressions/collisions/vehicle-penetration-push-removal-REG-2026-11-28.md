# Removing the vehicle penetration push exposed residual chassis penetration

- Recorded: 2026-11-28T21:35:00Z
- Issue: `issue-e5a086b0a441`
- Status: FIXED IN SESSION (generation 833/834 runtime evidence)
- Owners: `src/physics/physical-entity.cpp`, `src/vehicles/vehicle-system.cpp`
- Related: `docs/specs/gamemodes/vehicle-arena.md` §5 and §11.1

## Symptoms

Generation 831 (the first build after the per-vehicle
`lastContactPenetration` transform push was deleted from `VehicleSystem::update`)
logged **87** `vehicle.penetration` samples in run `20261128_210744`, with
`max_penetration_m` between 0.088 and 0.191 while the car was slow on the arena
wall/ceiling transition. Rendered from the same build, the local car stayed on
the ceiling at `chassis_z 19.68`, `normal_z -1.0`, `up_dot_world_up 0.24`.

Prior runs with the push (`20261128_084634`, `20261128_081709`) logged **0**
`vehicle.penetration` events.

## Root cause

The per-vehicle push was the only code that removed the solver's residual
chassis overlap. `solveBatchedCorrection`/`solveEntityWorldContacts` report the
deepest contact and leave the body at the solver's correction target; on the
curved arena wall/ceiling the car could hold 8-19 cm while slow, and the wheel
suspension/adhesion re-applied the load each tick. Deleting the push without a
replacement removed the correction, not the duplication.

## Fix

The residual lift moved into the shared entity contact owner:
`PhysicalEntitySystem::advanceKinematics` applies it after `updateSettling` for
a vehicle chassis (server `persistenceId` prefix `vehicle-`, or the local
`clientPredicted` car), along `lastContactNormal`, and clamps
`lastContactPenetration` to 0.01 m. Vehicle code no longer pushes the transform.
There is one correction implementation; `containArenaVehicle` remains only as
the out-of-world failsafe.

## Evidence

- Generation 834, isolated run `20261128_212813`: `vehicle.penetration 0`,
  `vehicle.out_of_world 0`, `pad_small_0` collected, client pad state index 6
  with 4.00 s remaining, 25 `vehicle.render.local` samples with
  `third_person true` and 2.49 m camera distance.
- Generation 833, run `20261128_211911`: two pad pickups, `vehicle.penetration
  0`, two landings with `wheel_mask 15`, `up_dot 1.0`, `max_penetration 0`.
- The regression build and the fix build are recorded in
  `docs/changelog/2026-11-28/20261128_2135-rl-pads-timer-car-single-contact.md`.
