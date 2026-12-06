# RL physics wheel/ball/effects handoff — slices 1-4

**Date:** 2026-12-05
**Issue:** `issue-9a83c12db29a`
**Spec:** `docs/specs/vehicles/rl-freeplay-1to1.md`
**Handoff:** `docs/handoffs/2026-12-05-rl-physics-wheel-ball-effects-handoff.md`
**Build request:** `build-request-b1bc798c1703`
**Status:** implemented; build/run proof pending.

## What changed

### Car-ball identity and material

- `src/physics/physical-entity.cpp` identifies the car by
  `vehicleChassis` / `vehicleBallCollisionOwner`, not by a `vehicle-`
  persistence-id prefix. The live client journal
  (`20261205_215401_01`) showed the predicted chassis as
  `runtime-physical-2`, so the old test never took the car-ball path and every
  client contact logged `car_velocity_before=[0,0,0]`.
- Car-ball friction 2.0 / restitution 0 and the RocketSim extra impulse now
  apply to the predicted and authoritative chassis.
- New `arena.ball.pair` event before the impulse and `contact_part` /
  `contact_local_m` on `arena.ball.contact`.

### Wheel geometry and contact order

- `config/vehicles/octane_rl.json`: Octane front wheel corrected to RocketSim
  `radius 0.125 m`, `restLength 0.38755 m`; rear stays `0.15 / 0.37055`.
  Both reach 0.51255 m, so the contact plane is unchanged. `rollingResistance`
  set to 0.
- The handoff's "chassis box is 2.5 cm too large" claim was wrong: the box
  already matched RocketSim `CarConfig`. The box was not shrunk.
- Removed the wheel-support chassis contact suppression; the exact box/wheel
  geometry and manifold now decide contact order. A wheel-supported chassis
  contact still uses zero restitution.
- Removed the swept chassis normal velocity cap. The sweep ray remains as
  `vehicle.sweep.near` evidence; penetration must be fixed in the manifold, not
  by deleting approach speed.

### Ball, roll, and pass

- `ArenaBall::planPass` is the single pass plan used by the server and the
  requesting client. The client sends `va_ball_pass <tick> <pos> <vel>`; the
  server plans from that request-time state and the current ball, applies a
  velocity/spin (no pose teleport), and emits `arena.ball.pass` /
  `arena.ball.pass.ack`. The client emits `arena.ball.pass.predict`.
- `arena.ball.roll` once per second logs `ω·r/v`; the visual sphere already uses
  the physics orientation, so this is a physics/friction measurement.

### Flip/dodge effects and telemetry

- Normal dodge: bright red `(255,1,1)` burst for about one tick at dodge start
  plus the dodge sound.
- Flip-available: dark green `(1,123,1)` one-tick sphere at the base of the car
  between the wheels, refreshed every tick while a flip is available; explodes
  when the flip is used (`vehicle.flip.available` / `.used`).
- Four-wheel ball reset: bright green `(1,255,1)` burst and dedicated
  `vehicle/flip_reset` sound on `vehicle.flip.reset`.
- New events: `vehicle.contact.first`, `vehicle.grounded`,
  `vehicle.wheel.visual`, `physics.summary`, `vehicle.special_case`,
  `arena.ball.pair`, `arena.ball.roll`, pass request/predict/ack.
- New read-only `devscripts/rl-events.py` timeline reader.

## Evidence

- Baseline live journal: `logs/2026-12-05/20261205_215401_01`.
- First approved request `build-request-b1bc798c1703` was orphaned when its
  daemon exited during `source_snapshot` (attempt
  `game-dll-20261205T233238737994Z-01d6c1`); no compiler ran and no generation
  published. Recorded in `issue-2a5c5da53565`.
- Retry `build-request-90a764c43414` failed at
  `src/vehicles/vehicle-system.cpp:3429` with `'spec' was not declared in this
  scope` (attempt `game-dll-20261205T235701725415Z-4a3224`, 76.2 s, no
  generation). The fix declares the vehicle spec at the top of
  `updateArcadeControls` and guards the two effect base-point blocks.
- Compile-fix request `build-request-bacc1198ac74` (attempt
  `game-dll-20261206T000053408387Z-fa44d0`) compiled `vehicle-system.cpp` and
  `vehicle-render.cpp` cleanly, then failed at
  `src/network/server-packet-chat.cpp:903` because the `ack` lambda takes
  `const char*` and received a `std::string`. The pass ack now builds a
  `std::string` and calls `ack(true, passAck.c_str())`.
- Compile-fix 2 request `build-request-b66632ee7276` published **generation
  1051** (attempt `game-dll-20261206T000405324982Z-4ae14d`, 93.3 s, DLL sha
  `801e773d…6fd52`). It compiled `arena-ball.cpp` and `physical-entity.cpp`
  cleanly.
- Pinned isolated test run `20261206_000830` (gen 1051, `rl_arena`,
  `vehicle_freeplay`, server 24284 / client 25632):
  - `arena.ball.pair` and `arena.ball.contact` on the **client predicted car**
    now show `car_velocity_before=[5.833,0,0]` and `[6.647,0,0]`, with
    `contact_part=chassis_corner`; the old zero-velocity mirror rows are gone.
  - `arena.ball.roll` reached `omega_r_over_v=1.000` while rolling.
  - `vehicle.flip.available` fired with `color=[1,123,1]` and
    `sound=vehicle/flip_available`.
  - `physics.summary`, `vehicle.contact.first`, `vehicle.grounded` and
    `vehicle.wheel.visual` produced readable rows.
  - **New visual defect exposed:** `vehicle.wheel.visual` showed
    `visual_clearance_m=0.228` with `suspension_length_m=0.0196` on the local
    car. `vehicle-networking.cpp` was overwriting the local predicted wheel
    contact state from a server snapshot (`suspensionLength = compression`).
    The visual wheel was drawn about 23 cm above its ray contact.
- Visual-truth request `build-request-3462bb26c62b` published **generation
  1052** (attempt `game-dll-20261206T001234554735Z-62dfb3`, 32.7 s, DLL sha
  `90f6c2c1…8f8b84`). It skips the local predicted contact-state overwrite and
  reconstructs remote `suspensionLength = restLength - compression`.
- Pinned isolated test run `20261206_001617` (gen 1052, `rl_arena`):
  - `vehicle.wheel.visual`: `visual_clearance_m=0.000`,
    `visual_contact_distance_m=0.125`, `suspension_length_m=0.248`,
    `collision_radius_m=0.125`. The visual wheel is exactly on the ray contact.
  - **Server-authoritative** `arena.ball.contact`:
    `car_velocity_before=[6.389,0,0]`, `client_predicted=False`,
    `server_simulated=True`, `contact_part=chassis_corner`. The old zero-velocity
    server/mirror row is gone.
  - `arena.ball.roll` `omega_r_over_v=1.000`.
  - Pass: client `vehicle.ballpass.request` and `arena.ball.pass.predict` used
    the request-time pose/velocity; server `arena.ball.pass` logged the same
    request pose/velocity and `arena.ball.pass.ack`; speed 39.559 client vs
    39.589 server.
- Effect build `build-request-b3a1dc857166` published **generation 1053**
  (attempt `game-dll-20261206T001826582264Z-b76936`, 29.9 s, DLL sha
  `aaae1fcc…214d87`). It moves the dark green flip-available `.used` event and
  explosion to the dodge start, so a landing between arm and dodge cannot
  swallow the use evidence.
- Proof ledger on generation 1052/1053:
  - **proven** `rl-car-ball-identity` — server `arena.ball.contact` with
    `car_velocity_before=[6.389,0,0]` (run `20261206_001617`).
  - **proven** `rl-wheel-visual-collider` — `vehicle.wheel.visual`
    `visual_clearance_m=0.000` (run `20261206_001617`).
  - **proven** `rl-request-time-pass` — server `arena.ball.pass.ack` with the
    request-time pose/velocity (run `20261206_001617`).
  - **proven** `rl-flip-available` — `vehicle.flip.available` with
    `source=surface_leave` (run `20261206_001617`).
  - **unproven** `rl-flip-use` — the terminal `vehicle_input` injection did not
    produce a dodge in run `20261206_002143`; `vehicle.flip.used` still needs a
    proper timed dodge or the creator's drive.

## Remaining for creator acceptance

- Creator drives the visible `rl_arena` freeplay and accepts the feel.
- Compare client/server `arena.ball.contact` counts in the creator run; the
  isolated test proved nonzero car velocity on both sides but did not exercise
  a long multiplayer session.
- Confirm the red dodge flash, dark green flip-available sphere/explosion, and
  bright green ball reset visually and by sound.
- Wall/ceiling 2–3-wheel landing leniency and edge/corner fall still need the
  creator's drive; the contact-order changes are in but not yet felt.

## Proof still required

- Zero client `arena.ball.contact` rows with `car_velocity_before=[0,0,0]`.
- Client/server contact counts comparable.
- `vehicle.wheel.visual` clearance near 0 while grounded; no wheel above the car.
- 2-3 wheel wall landing sticks; no edge/corner rest; no penetration.
- `arena.ball.roll` `ω·r/v` near 1.0.
- Pass request/predict/ack with the same request tick and a smooth localhost
  pass.
- Dodge/reset colours and sounds observed in the visible run.
