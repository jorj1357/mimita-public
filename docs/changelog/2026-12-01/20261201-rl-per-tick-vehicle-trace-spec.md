# Rocket League per-tick vehicle trace specification

## Changes

- Audited and documented what the current `vehicle.state`, `vehicle.telemetry`,
  `vehicle.bounce`, `vehicle.landing`, `vehicle.contact.dump`,
  `vehicle.camera.follow`, `vehicle.render.local`, and jitter diagnostics
  actually emit and where they are insufficient.
- Corrected the outdated `vehicle.state` 30 Hz claim; the inspected live run
  showed samples about 0.1 seconds apart. Documented that `vehicle.bounce` is
  a periodic chassis/wheel sample, not a bounce detection event.
- Added the opt-in `vehicle_physics` logger category design, default-off
  `debuglogger.json` toggle, and canonical `events.jsonl` destination.
- Specified one `vehicle.physics.tick` row per fixed vehicle physics tick,
  with ordered internal substeps, all four ray queries, contact identities and
  normals, force/impulse stages, velocity before/after response, simulation
  role, and trace completeness fields.
- Required a bounded asynchronous logger queue so per-tick tracing does not
  serialize JSON or wait for disk on the physics thread. Required an explicit
  incomplete marker for any dropped or truncated tick.
- Added separate presentation-frame evidence for wheel/camera visual jitter;
  fixed-rate physics rows alone cannot show every render frame.

## Implementation status and verification

Implemented partial v1: added the default-off `vehicle_physics` configuration
toggle, per-fixed-tick RocketSim vehicle snapshots, and shared chassis/world
and vehicle pair contact records. The logger maps these records into the
`VEHICLE_PHYSICS` event category through its existing `tryWriteEvent()` API;
this avoids changing the shared logger header. Wheel data reports the ray
origin/direction/range and retained hit/contact state. Candidate counts and raw
pre-response ray normals are not currently retained by `VehicleWheelState` and
are not claimed by this implementation. Event sequence gaps can expose dropped
nonblocking writes, but no exact loss marker exists yet.

The first retry compiled all 350 stale translation units and failed at link
because the vehicle gate helper crossed the resident/game module boundary. The
gate was moved into the gameplay translation units and the default-off toggle
is routed through the existing logger API. The approved incremental root
build then published game module generation 952. Two user-authorized owner-sealed cold batch attempts then failed, leaving the
cold target pending. The first failed after 69.5 seconds while the compiler was
at `renderer.cpp` 0/0; sampled CPU peaked at 100% and available memory fell to
636 MiB. The retry failed after 9.4 seconds without a published executable.
The vehicle logger config parsing and event routing are therefore not yet
active in the running server. The dedicated server stayed running and the
client remained closed. No automated tests or gameplay playtest were run.
After the cold build succeeds, a human playtest is still needed to confirm
per-tick samples, losses, ray/contact values, and trace overhead in
`events.jsonl`.
