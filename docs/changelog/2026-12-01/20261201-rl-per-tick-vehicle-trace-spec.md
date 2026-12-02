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

## Follow-up 2026-12-02

The compile blocker was resolved in the committed source (`structured-log.cpp`
now reads `gVehiclePhysicsTraceEnabled.load()` and assigns `mConfig` after the
`vehicle_physics` override), and cold build `2026-12-01T19:54:37Z` published the
resident logger. The trace was then observed live, which exposed two further
defects:

- `vehicle.physics.tick` labelled a client's locally driven car
  `server_authoritative`, because the role check tested the inherited server
  flag first. `vehicle-system.cpp` now emits the spec's `simulation_role`
  (prediction and mirror state before the server flag). Published in game
  generation 953.
- A client never hot-reloaded `config/debuglogger.json`: `pollConfig()` is an
  empty bridge stub inside the game module, so `engineTickRenderFrame()`'s poll
  was a no-op. Module log gating now refreshes the resident config through
  `hostShouldLog()`, and a poll that catches a half-written file retries the
  same revision instead of caching the mtime. Published in EXE
  `2026-12-02T05:43:34Z`.

Evidence is in run `20261202_054347` (EXE 05:43:34, generation 953): server 2543
tick rows, 99.5% adjacent ticks, 341 chassis contacts, role
`server_authoritative`; client 4168 rows, 99.9% adjacent, 910 chassis contacts,
role `client_predicted`; toggle `off` stopped both processes within 20 ms with
zero ticks after each `trace.stopped`. Run `20261202_053724` supplies the
car/ball dynamic contact row (13 rows, 15 manifold candidates). Remaining gaps
are listed in the vehicle and debug-logging specs.
