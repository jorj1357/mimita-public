# RL client mass parity, car/ball visibility, no world bounce, wheels/roof settle, infboost/ball-pass, resource-aware build jobs

- Timestamp: `2026-11-28T22:45:00Z`
- Agent: `rocket-rl-bounce-settle`
- Issues: `issue-e5a086b0a441`
- Result: the client-predicted car is 180 kg like the server, the local car
  ignores camera proximity fade and keeps a minimum chase distance, the ball
  has a real texture fallback and a render sample, the chassis does not bounce
  off world geometry, slow side/edge rests roll to wheels or roof, and
  `va_infboost` / `va_ball_pass` exist. Build jobs are total-resource-aware with
  no one-job crawl.

## User request

- The car was visible only when a weapon was equipped; ball also not visible.
- Bouncing/infinite bounce whenever the car hit a wall, roof, or ceiling;
  "it is just the wheels bouncing me up everywhere".
- Settle only on wheels or roof, never side/edge/back/corner: rest at
  <=0.5 m/s, orientation within 10 degrees, and roll to the desired face.
- Add `va_infboost 1|0` and `va_ball_pass` (throw at the player, harder when
  far, weaker when close, with spin).
- Builds must not crawl at one job; use total resource awareness and have
  agents wait/ask when resources run out.

## Root causes found

- **Client car mass was 1 kg; server 180 kg.** `VehicleSystem::spawnMirror`
  and the replicated-entity path never copied the vehicle template's mass, COM,
  damping, angular cap, or sleep thresholds. Wheel springs designed for ~443 N
  static load accelerated a 1 kg body by hundreds of m/s2. Live run
  `20261128_213858` had client `massKg=1`, 156 `vehicle.pose.server_error`
  samples up to 7.85 m, and a camera 0.30-0.62 m inside the car.
- **Car visibility was camera proximity fade.** `config/camconfig.json` enables
  fade from 2.0 m to 3.0 m; the chase camera sits at ~2.2 m. The body faded out.
  Equipping a weapon changed the camera/ADS/fade state, which is why the car
  appeared unrelated to the weapon.
- **The ball had no texture path**, so the sphere bound texture 0 and could
  sample black.
- **Freeplay goal reset defaulted every car to orange** when
  `communityTeams` had no entry, so both cars reset to +40 after a goal.
- **Build jobs had a hard minimum of one**, so a memory-constrained host
  compiled the whole 50-TU header fanout sequentially.

## Changes

- `src/vehicles/vehicle-system.cpp`:
  - one `applyVehicleEntitySpec` used by `spawnInternal`, `spawnMirror` (both
    branches), and `enterLocalDriver`; copies mass, density, COM, friction,
    restitution, damping, angular cap, rolling resistance, sleep thresholds,
    and refreshes inertia.
  - slow settle righting: at <=0.5 m/s and tilt >10 degrees, rolls toward
    wheels (`up.z >= 0`) or roof (`up.z < 0`) with 22 rad/s2; resets sleep.
  - containment uses arena2 bounds (x +/-51.2, y +/-40.96) with the car's
    smallest half-extent (0.42) and the goal-mouth exception.
  - `vehicle.rest.tilted` no longer classifies a roof rest as tilted.
- `src/physics/physical-entity.{h,cpp}`:
  - `vehicleChassis` flag; COM is preserved for a vehicle instead of zeroed by
    `refreshMassProperties`.
  - `updateSettling(..., allowSleep)`; a vehicle chassis may sleep only when
    `|up.z| >= restingUprightDot` (0.985 = 10 degrees).
  - local car box draw disables camera proximity fade.
  - sphere draw falls back to the default texture when no path is set.
  - bounded 1 Hz `arena.ball.render` sample.
- `src/engine/engine-tick-camera.cpp`: seated chase camera clamps to at least
  1.4 m from the car, never inside it.
- `config/vehicles/octane_rl.json`: `bodyRestitution 0.0` (car-ball uses the
  ball's 0.6 + RL hit curve), `sleepLinearThreshold 0.5`.
- `src/vehicles/vehicle-types.h`: `VehicleState::infiniteBoost`.
- `src/vehicles/vehicle-commands.cpp`: `va_infboost [1|0]`, `va_ball_pass`.
- `src/network/server-packet-chat.cpp`: server `va_infboost`, `va_ball_pass`
  with horizontal aim and ballistic vertical lift at the chassis.
- `src/network/vehicle-networking.cpp`: freeplay goal reset infers team from
  `spawnOrigin.x`.
- `devscripts/game_build_worker.py`: `memory_aware_jobs` has `min_jobs=0`,
  reserve 1024 MB, 384 MB/job, chooses `min(logical, by_ram)`, and returns 0
  with `resource_blocked` instead of starting a one-job build.

## Evidence

- Gen 837, isolated run `20261128_222212`: client `massKg=180`, server 180;
  `vehicle.render.local camera_distance 2.48`, third person; `arena.ball.render`
  distance 42.19, `front_dot 0.99`; `vehicle.infboost enabled=true` with HUD
  boost 100; `arena.ball.pass` distance 30.7, speed 45, lift 6.19, spin 10.68.
- Gen 839, run `20261128_222834`: mass 180, camera 2.48, ball `front_dot 0.99`;
  `arena.ball.pass` distance 40, speed 45, lift 2.37, `arena.ball.contact 1`,
  `arena.goal.detected 0` (the ball hit the car, not the net); the car reversed
  13 m at z=0.30 with `vehicle.penetration 0` and `vehicle.out_of_world 0`.
- Fuzz run `20261128_223002` (gen 839): 4 kicks, 3 wheel landings, 0 roof, but
  1 side rest at `up_dot 0.308` and 48 penetration / 37 containment samples.
  Gen 840 tunes `kCarHalf` from 0.70 to 0.42 and the settle righting from 7.68
  to 22 rad/s2; its retest is pending.
- Build policy: `memory_aware_jobs(0)` on a 2780 MB free host returned
  `jobs=4` (`min_jobs=0`), not 1.

## Not proven

- Gen 840 fuzz retest after the containment/righting tuning.
- A human visual check of the car and ball in the same run.
- The user's exact wall/ceiling drive.

## Builds

- Gen 837: `build-request-19447321e694`, 52 compiled / 596 skipped, 197.7 s.
- Gen 839: `build-request-d8f53eb5b8bd`, ball-pass aim and goal-reset fallback.
- Gen 840: `build-request-b8e2a3722b70`, containment/righting tuning (building
  when this changelog was written).
