# RL freeplay batch B — wall diagnostics, edge recovery, torque evidence, ball reconciliation, wheel split

Date: 2026-12-04
Agent: `rl-freeplay-1to1`
Issue: `issue-9a83c12db29a`
Spec: `docs/specs/vehicles/rl-freeplay-1to1.md` (§10, §12a, §12b, §13, §14, §15)
Build issue: `issue-df4cf4a36f14`

## Source

### Wall / edge / contact

- `src/vehicles/vehicle-types.h`: `VehicleWheelState` carries the exact
  `rayOrigin`/`rayDirection`; `VehicleState` carries
  `sideRecoveryCooldownUntilTick`.
- `src/vehicles/vehicle-system.cpp`:
  - `wheelContactRecords` now emits per-wheel ray origin, direction,
    distance/max distance, contact point/normal, hit triangle, suspension
    length, suspension force, and world centre.
  - `vehicle.stick` and its contact-loss grace carry that wheel array plus
    `chassis_contact`; the grace is **7 ticks** (58 ms at 120 Hz).
  - Edge recovery fires while rocking (speed < 2.5 m/s, angular < 3.0 rad/s),
    after 24 ticks, with a **240-tick cooldown** and a **nearest stable face**
    target (wheels or roof). `vehicle.side.recovery` records
    `target_roof`/`wheels_dot`/`roof_dot`/`cooldown_until_tick`.
  - `rlParityWheels` is now compute-then-apply: every wheel's raycast,
    suspension, friction and drive delta is computed from the same pre-force
    chassis state, then one apply phase runs. Fixed-size scratch arrays; no
    per-tick heap allocation.
- `src/physics/physical-entity.cpp`: `vehicle.contact.torque` every 30 ticks for
  chassis contacts, with per-cluster `r`, `J`, `r × J`, the resulting Δω, and
  the triangle id.

### Ball

- `src/physics/physical-entity.cpp`: `arena.ball.contact` now carries
  `network_tick`, ball/car position, car orientation, ball angular before/after,
  and `server_simulated`/`client_predicted`; the legacy
  `velocity_before`/`velocity_after` fields remain.
- `src/network/multiplayer-physical-entities.cpp`: the `arena-ball` correction
  adds a bounded position-error velocity (`serverVelocity + error * 2.5/s`,
  cap 10 m/s, blend 0.20), then blends angular velocity. Hard snap only for a
  detected server reset pose (near centre, server speed < 1 m/s) or a >25 m
  safety divergence; `arena.ball.hard_resync` records `reason`. `soft_correct`
  records error vector, correction velocity, and local/server positions.

### Build correctness (`issue-df4cf4a36f14`)

- `devscripts/game_build_worker.py`: new `verify_live_sources` compares every
  live source and header to the manifest the build compiled. A mismatch fails
  the attempt with `source_changed_during_build: <path> (expected … got …)` and
  does not publish. The check runs in `coherence_validation`, after link.
  Fast path uses size+mtime; it hashes only when the stat differs.
- `devscripts/quality/test_game_build_snapshot.py`: three focused tests
  (matching live source, changed live source with both hashes, missing live
  source). All 23 tests pass.
- `docs/specs/dev-loop/agent-build-queue.md`: integration builds are fail-closed
  on snapshot/live coherence.

## Build

- Request `build-request-1181566dd724`, attempt
  `game-dll-20261204T052350069991Z-513643`, note `c0540dce2e13`.
- Published generation **1026**, 291.2 s (under 480 s).
- DLL `build/game/generation-1026/game-g1026.dll`, SHA-256
  `a7adc4d2f037d57b7b19d1025ccb06ea72910889df6313db91321b11411c1e51`.
- `changed_sources`: `multiplayer-physical-entities.cpp`,
  `physical-entity.cpp`, `vehicle-system.cpp`; `changed_headers`:
  `vehicle-types.h` (fanout 22). 26 TUs compiled, 640 skipped; no compile/link
  errors.
- Snapshot bytes were identical to live for all four changed C++ files.
- New coherence check ran and passed: `initial_source_coherence` 0.496 s
  (666 sources), `coherence_validation` 27.7 s, no
  `source_changed_during_build` event. The check is proven on the passing path;
  the controlled save-during-build failure path is still to be exercised.

## Runtime

Run `20261204_053022` is online, pinned to generation 1026
(`rl_arena` freeplay, client-01/server-01, client-02 not started). No runtime
claim is made. Creator test focus:

- `vehicle.stick` shows the per-wheel ray data and no zero-contact drop inside
  the 7-tick grace on wall/ceiling seams.
- `vehicle.side.recovery` has a cooldown and ends on wheels or roof; no edge
  spam.
- `vehicle.contact.torque` shows `r`, `J`, and `r × J` at edge/goal contacts.
- `arena.ball.contact` rows carry the new pose/tick fields; `soft_correct`
  converges without an 8–9 m hard snap.
- Wheel feel after the compute/apply split (no wheel-order feedback).

## Known tooling limits

- `issue-f8446e81cf00`: the host agent command queue ignores `not_before_ms`,
  so scripted timed inputs (cancel/roof traces) are not yet reliable.
- `issue-338a41a6453b`: two different `vehicle.flip` events share a name.
- `issue-df4cf4a36f14`: the live-source guard is implemented; the controlled
  failure-path proof is still open.
