# issue-d2ae350aee21: Wait over budget: exe-build at compiling

## Human report (verbatim, immutable)

> exe-build wait at compiling exceeded the wait budget

## Recovery follow-up — 2026-12-01

- The cold retry at 19:36Z failed on a real compile error in
  `src/debug/structured-log.cpp`: it called `vehiclePhysicsTraceEnabled()`, a
  `static` helper defined only in other translation units. The caller now reads
  the logger's own atomic trace toggle.
- The 19:46Z cold retry then published successfully (build
  `2026-12-01T19:46:35.199929Z`, source generation 15): 1 TU compiled, 86
  skipped, 18.72 s total. The build progress showed live capacity changing
  4→3→4 as available RAM moved 2741.6→2335.5→2733.9 MiB. This verifies that
  live admission resized during this build; it does not establish a general
  speedup.
- Runtime launch was verified on that build in Vehicle Arena free play
  (`rl_arena`, run `20261201_194744`). A follow-up runtime check found the
  `vehicle_physics` trace category still emitted no `vehicle.physics.*` rows
  after hot reload: `loadConfig()` applied the category override after copying
  into `mConfig`. That ordering is being corrected before the next cold build.
- The follow-up cold build completed at 19:54Z (source generation 16), again
  with 1 TU compiled and 86 reused. Its live capacity changed 5→4→5 as free
  RAM moved 2729.1→3130.0 MiB. The new visible Vehicle Arena free-play run is
  `20261201_195442`, on build
  `2026-12-01T19:54:37.684615Z:003584bfe8421bd1c630ccb69e11a723aa135661dc7410c363a2c0971e2bae18`.
- The trace config ordering fix is runtime-visible: both `server-01` and
  `client-01` recorded `vehicle.physics.trace.started` and `vehicle.physics.tick`
  rows. The sampled tick includes world-space pose and velocity, orientation,
  input, wheel ray hit/distance/normal/contact point, grounded wheel count,
  powertrain and fixed dt. This verifies event collection and payload shape;
  it is not yet evidence that landing or driving behavior is correct.

