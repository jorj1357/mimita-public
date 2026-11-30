# RocketSim parity: boost-only loop now runs, and the spec evidence events exist

- Timestamp: `2026-11-30T07:35:00Z`
- Agent: `rocketsim-parity`
- Issue: `issue-e5a086b0a441`, `issue-baec8078b934` (hot-swap spawn loss)
- Spec: `docs/specs/vehicles/rocketsim-parity.md` (§2b events, §9.4, §10b history)

## Source

- `src/vehicles/vehicle-test-driver.cpp` — recovery reworked: level with air
  control, then hold **boost** toward the field centre and tap jump once per
  second. Replaces the previous reverse stage.
- `src/vehicles/vehicle-system.cpp` — new `vehicle.surface.transition`
  (change-edge, normal/part/point/speed/boost) and `vehicle.loop.phase`
  (segment row: phase, duration, min_speed, max_penetration), gated to
  `profile.rocketsimModel`.
- `src/network/vehicle-networking.cpp` — DLL-local spawn stamp so authored
  vehicles respawn after a game-generation hot swap (host-owned
  `mapInitialized` survives the swap; the new DLL has no cars).

## The finding that unblocked the loop

Reverse does not exist in this model:
`VehicleSystem::updateDrivetrain` clamps `state.throttle` and `state.brake` to
`[0,1]` (`vehicle-system.cpp:1638`) and `config/vehicles/octane_rl.json` sets
`brakes.maxTorque: 0`. Every earlier recovery used `throttle = -1` or
`brake = 1`, which decoded to zero force — the car was a sleeping-looking
statue with four wheels grounded (run `20261130_064531`: 318 ticks at
0.04 m/s). Boost is the only force that works in every attitude, so the
recovery boosts and jumps.

## Runtime proof

Run `20261130_070716` (gen 938, server journal, 83.6 s armed window):

- longest run under 1.2 m/s: **7 ticks (0.12 s)** — previously 318;
- 49 surface transitions, 4 wall climbs, 2 ceiling contacts, zmax **20.30 m**,
  10 samples at z ≥ 19 m;
- **zero** `vehicle.penetration`, `vehicle.out_of_world`, `vehicle.jitter`,
  `vehicle.rest.tilted`; peak **23.0 m/s**; continuous motion throughout.

Run `20261130_071109` (gen 939) proves the new events: 31
`vehicle.surface.transition`, 421 `vehicle.loop.phase`, one 1.08 s ceiling
segment, 2 wall→ceiling transitions countable from the journal.

## Not yet claimed

- ≥2 *full* loops in 60 s with period ≤20 s is not yet consistent run to run.
- One 0.335 m wall-impact penetration sample remains.
- 3 containment corrections at the +Y wall (`y` 40.66-41.06 clamped to 40.59);
  the car crosses the wall plane ~0.1 m before containment fires.
- Phase rows must be filtered by `vehicle_id` (two RL cars on the server).

## Separate finding filed

`issue-baec8078b934`: a generation hot swap at startup leaves the server with
`mapInitialized=true` and no vehicles, so no car spawns. Control pair:
`20261130_060048` (swapped, 0 spawns) vs `20261130_000234` (no swap, 2 spawns).
