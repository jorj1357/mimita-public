# Vehicle physics trace: finish, role fix, client hot reload, live proof

## Changes

- Confirmed the committed `structured-log.cpp` fix (atomic trace gate, config
  assignment after the `vehicle_physics` override) and that the published cold
  EXE `2026-12-01T19:54:37Z` carries it: run `20261201_195442` emitted
  `vehicle.physics.trace.started` and per-tick rows in the live server.
- Captured the first live trace and found the client labelled its
  locally driven car `server_authoritative`, because the role ternary tested
  `serverAuthoritative` before `clientPredicted`/`serverMirror`. A predicted
  solve was therefore indistinguishable from a second authoritative one, which
  the RocketSim parity spec forbids.
  - `src/vehicles/vehicle-system.cpp`: emit the specified `simulation_role`
    field and resolve prediction/mirror state before the inherited server flag.
  - Published in game-module generation 953 (build
    `game-dll-20261202T053531719969Z-931dd8`, 59.3 s, 2 TUs).
- Captured a client trace and found the toggle could not be turned off on a
  client. `engineTickRenderFrame()` is compiled into the game module, where
  `StructuredLogger::pollConfig()` is an empty bridge stub
  (`host-log-bridge-module.cpp`), so a client never reloaded
  `config/debuglogger.json`; only the server (EXE-side `server.cpp`) polled.
  - `src/host/host-runtime.cpp`: `hostShouldLog()` refreshes the resident
    config before answering module gating.
  - `src/debug/structured-log.cpp`: `pollConfig()` serialises concurrent
    pollers with an atomic flag, and no longer caches a revision whose parse
    failed (a poll that caught a half-written file pinned the old config until
    the next edit).
  - Published in EXE `2026-12-02T05:43:34Z` (cold batch 40.0 s).

## Verification

Runtime evidence only; no human playtest and no visual acceptance.

- Run `20261202_053724` (EXE `2026-12-01T19:54:37Z`, generation 953), one
  wall-run car on `rl_arena`:
  - server: 2781 `vehicle.physics.tick` rows, 99.5% adjacent ticks, 251
    `chassis_contacts`, 13 `dynamic_contacts` (car/ball, 15 manifold
    candidates, `simulation_role=server_authoritative`);
  - client: 4696 rows, 100% adjacent, 1031 `chassis_contacts`, role
    `client_predicted`;
  - grounded wheel row carries ray origin/direction/range, hit distance and
    point, hit/response normal, triangle ID 4, load 2325 N, suspension and
    slip; four wheels on every row.
- Run `20261202_054347` (EXE `2026-12-02T05:43:34Z`, generation 953):
  - server 2543 rows (99.5% adjacent), 341 chassis contacts,
    `server_authoritative`;
  - client 4168 rows (99.9% adjacent), 910 chassis contacts,
    `client_predicted`;
  - setting `vehicle_physics` to `off` stopped the server and client within
    20 ms (`trace.stopped` 05:44:32.109Z / .129Z) with zero tick rows after
    either marker.
- Cost: 4.2 KB mean tick row, client journal 32.5 MB in 44 s (about 0.7 MB/s
  per traced car); a 100 MB segment fills in roughly 40 s.
- Persisted summary: `.dev/measurements/2026-12-02-vehicle-trace-proof.json`.

## Known gaps (documented, not fixed)

- A sleeping chassis returns early before the trace block, so a parked car
  emits no rows; gaps while parked are not lost writes.
- All vehicle trace and contact rows share one event-id sequence, so a gap is
  ambiguous between a dropped write and another vehicle row.
- `vehicle.physics.trace.stopped` is a single nonblocking write and was
  dropped by journal pressure in run `20261202_053724`.
- No duration/vehicle filter, no `vehicle.physics.trace.incomplete`, no
  per-tick worker queue, and no presentation-frame trace.
- `config/debuglogger.json` is committed with `vehicle_physics: trace` (a
  capture setting), not the specified default `off`.

## Builds and resources

- Game module 953: 59.3 s, 2 TUs, note `c0837cbfa7d2`; postmortem recorded
  minimum available memory 75 MB and peak CPU 73.8% during the build.
- EXE `2026-12-02T05:43:34Z`: 40.0 s wall; `--why` recorded in the
  coordination request.
- The isolated runs were stopped after capture; no processes were left running.
