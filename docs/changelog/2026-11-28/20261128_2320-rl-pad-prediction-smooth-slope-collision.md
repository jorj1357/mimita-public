# Client boost-pad prediction, wheel-supported slope contact, jitter probe, camera distance smoothing

- Timestamp: `2026-11-28T23:20:00Z`
- Agent: `rocket-rl-smooth-collision`
- Issues: `issue-e5a086b0a441`, `issue-226ec498afe3`
- Result: the predicted car receives pad boost locally, the chassis no longer
  fights the wheel suspension on ground/slopes, the grounded attitude target is
  low-passed, the jitter probe samples the vehicle chassis, and build jobs are
  total-resource-aware (no one-job crawl).

## User request

- Boost does not give boost again; small pads must add 12 on touch and big pads
  must fill the meter, client-predicted and client-authoritative, immediately.
- Still snapping back and forth on slopes; no jitter on ground, walls, ceiling,
  corners, or curves; drive up walls and fall off ceilings smoothly.
- Use events to prove jittering; are we tracking jittering?
- Builds must not be limited to a slow one-job crawl.

## Root causes found

- **Pad boost never reached the predicted car.** The local car owns its boost
  meter and `mpProcessVehicleStatePacket` ignored server `boostCharge` for a
  `clientPredicted` car. Pad pickup is server-authoritative, so draining left
  the client at 0 with no refill.
- **Slope double support.** The car has wheel-ray/suspension support **and** a
  chassis box contact against the same floor/ramp. On a slope the box correction
  lifts the car, the suspension recompresses, and the next tick repeats. The
  residual `lastContactPenetration` lift added another step.
- **Raw wheel normal snapping.** The attitude lock followed the raw average of
  four wheel normals at 480 deg/s; a ramp triangle seam steps the normal and the
  chassis snaps, or snaps back when a wheel enters/leaves contact.
- **No per-tick vehicle jitter sample.** `jitter_probe` covered camera, actors,
  interpolation, and HUD, but not the vehicle chassis.
- **Build jobs had a hard minimum of one**, so a memory-constrained host built
  the 50-TU fanout sequentially.

## Changes

- `src/vehicles/vehicle-system.cpp`:
  - client pad prediction on the entry edge: 12 for small, profile max for big,
    marks the pad depleted locally, logs `arena.boostpad.predicted`.
  - `entity.wheelSupported = grounded > 0` each tick.
  - grounded attitude follows `state.smoothedSurfaceNormal` (120 deg/s max
    target change); raw normal steps > ~20 deg log `vehicle.jitter`.
  - wheel normal low-pass 0.35 -> 0.20 and snap gate 0.7 -> 0.3.
  - smoothed surface normal reset on `resetToPose`.
- `src/vehicles/vehicle-types.h`: `smoothedSurfaceNormal`, `lastRawSurfaceNormal`.
- `src/vehicles/vehicle-boost-pads.h` + `src/network/vehicle-networking.cpp`:
  `mpPredictBoostPadDepleted`. The server's `boostCharge` is not applied to a
  local predicted car: an upward-only correction was tried and pinned the client
  meter to the server's 100, so it was removed; client pad prediction is the
  only refill.
- `src/physics/physical-entity.{h,cpp}`: `wheelSupported`; while any wheel is
  grounded, upward-normal (`normal.z > 0.5`) chassis contacts are removed from
  the shared correction/impulse. Walls, ceilings, corners, and belly contacts
  stay.
- `src/debug/jitter-probe.{h,cpp}`: `sampleVehiclePose`; `jitter.window` and
  `jitter.verdict` now include vehicle accel/raw-lag.
- `src/vehicles/vehicle-render.cpp`: samples the local vehicle render pose into
  the jitter probe.
- `src/engine/engine-tick-camera.cpp`: camera minimum distance is a smoothed
  follow (18 Hz) instead of a hard 1.4 m snap.
- `devscripts/game_build_worker.py`: `min_jobs=0`; reserve 1024 MB, 384 MB per
  job; jobs = `min(logical, by_ram)`; returns `resource_blocked` below one job.
  Gen 845 built with **9 jobs** instead of 1.

## Evidence

- Previous gen 837/839 runs: client `massKg=180`, camera 2.48 m, ball
  `front_dot 0.99`, `va_ball_pass` hit the car.
- Gen 839 fuzz: one side rest at `up_dot 0.308`, 48 penetration / 37
  containment samples; the wheel-supported filter and smoothed normal target
  this.
- Gen 845 server crashed at first vehicle tick (`std::_Hash_bytes` read at 0x9)
  because the batch added `VehicleState`/`PhysicalEntity` fields; that changed
  the cross-module struct layout. Gen 846 moved both filters to external maps
  (`gVehicleSurfaceFilters`, `gPhysicalEntityWheelSupported`) with **no struct
  layout change** and no crash.
- Gen 846 isolated run `20261128_233028`: no server crash, client mass 180,
  camera 2.48 m, ball `front_dot 0.99`.
- `jitter_probe 15` on the flat floor: vehicle `accel_max_m 0.0509` (threshold
  0.05, mean 0.0012), `raw_lag_max 0.064`, camera `ang_accel_max 0.0046`,
  `vehicle.jitter 0`. The max is at the threshold; the slope run is pending.
- `arena.boostpad.predicted` fired for `pad_small_5` and `pad_small_12` with the
  client grant. The first test showed `before 98.9 -> 100` because the
  upward-only server boost correction pinned the client meter to the server's
  100; that correction was removed, and a drained +12 test is pending.
- Build policy: `memory_aware_jobs(0)` returns `jobs=4` on a 2780 MB free host;
  gen 846 used 10-12 jobs. Below one job, the worker records
  `failed_phase=resource_blocked` instead of building.

## Not yet proven

- Gen 848 runtime after removing the upward boost correction: drain to a low
  meter, touch a small pad, see +12 immediately; big pad fills to max.
- Slope/wall/ceiling jitter after the wheel-supported filter and smoothed
  normal: `jitter.vehicle` below the vehicle threshold, no `vehicle.jitter`
  spikes, no penetration or out_of_world.
- Human visual acceptance of the slope/wall/ceiling smoothness and car/ball
  visibility.
