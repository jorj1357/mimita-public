# RockeSim parity loop — handoff (2026-11-30)

## Objective (unchanged)

Make the Rocket League car and ball behave 1:1 with RocketSim, then prove the
wall → ceiling → fall → roof → opposite-wall loop as an acceptance test.
Authority: `docs/specs/vehicles/rocketsim-parity.md` (§2b evidence contract,
§5 model, §9 acceptance) and `external/rocketsim/PARITY-PLAN.md`.
Reference checkout: `C:\mimita-reference\rocketsim` @ `c2baacb8` (do not build).

## What changed this session

1. **Root cause of the "~1 s reset" (the handoff's first failing step) found.**
   It was never a physics reset. `vehicle.pose.accepted` ("server adopted the
   client-owned car pose") teleported the driven server car back to the idle
   client's kickoff pose about once per second, with `displacement_m` growing
   8.5 → 9.8 m before each snap.
   Fix (gen 913, re-linked in 914):
   - `src/vehicles/vehicle-test-driver.{h,cpp}`: new
     `isVehicleTestDriverActive(vehicleId)`.
   - `src/network/vehicle-networking.cpp`: both client-pose adoption paths
     (input-with-pose and `PACKET_VEHICLE_POSE`) refuse the pose while a
     scripted driver owns the car; the packet path also logs
     `vehicle.pose.rejected` reason `scripted_test` (rate-limited).
   - Spec §3 step 2a, §7 failure row, §9.1 acceptance updated.

2. **Scripted driver fixed** (`src/vehicles/vehicle-test-driver.cpp`):
   - The heading controller had the wrong sign (positive feedback). Measured:
     `steer = -1` yaws the car toward **+Y**, so the correction must negate the
     error.
   - Steering only while `up_dot_world_up > 0.5` (yaw is meaningless on a wall).
   - Wheel-drive alignment for 3 s, then **boost only** (no throttle), per §9.4.
   - Long shallow approach: target yaw `+pi/2 - 0.5`, i.e. across the field at
     the +Y wall, ~47 m run-up, ~29° incidence. The previous -Y aim reached the
     -X wall after only 11 m at 13-20 m/s and bounced off.

## Measured result (the loop works)

Run `20261130_000234`, pinned `game_generation 918`, `va_wall_drive 7`,
server journal `logs/2026-11-30/20261130_000234/server-01/events.jsonl`,
armed t=21.70, 83.6 s window:

- **Three consecutive cycles**: 30 `surface_kind` transitions, wall→ceiling at
  t=38.5 and t=51.5, plus the first climb at t≈29.
- 80 `surface_kind=ceiling` samples; **11 ceiling-on-wheels**
  (`up_dot < -0.7` and `grounded_wheels > 0`); 13 inverted non-airborne (roof
  contact); 52 wall-on-wheels samples.
- Peak speed **23.00 m/s** (clamp), zmax **20.45 m**.
- Ownership clean for the whole run (no `pose.accepted` after arming).
- No `vehicle.out_of_world`, no `vehicle.jitter`, no `vehicle.rest.tilted`.

Earlier runs that establish the progression: `20261129_233547` (gen 914,
ownership + steering findings), `20261129_234221` (gen 915, first climb to
z=20.46, ceiling on wheels 6 samples, roof-first boost climb with wheel_mask 0
to z=19.6), `20261129_235255` (gen 917, short run-up → 13 m/s wall bounce).

## Current first failing step (do this next)

**Contact depth, then the terminal corner wedge.** Run `20261130_000234`:

- 75 `vehicle.penetration` (`source=chassis_contact`): 0.15-0.24 m during
  23 m/s wall impacts, and 0.44-0.45 m sustained while the car wedges in the
  arena's rounded top corner at `(48, 33, 16)` from t=65 s. It then sits there
  18 s with boost held, speed 0.3 m/s, `up -0.55`, `wheels 0`, `normal_z 0.10-0.48`.
- 49 `vehicle.contact.dump` with 0.15-0.24 m follow the same impacts.

Diagnosis (corrected after checking the code): the entity island **already**
advances at a fixed 120 Hz (`physical-entity.cpp:666`, `kFixedDt = 1/120`, two
steps per 60 Hz tick, vehicle chassis included), so the contact step is not
60 Hz and no substep change is needed. The measured numbers are:

- 0.15-0.24 m at 23 m/s = the **discrete bound** of a 120 Hz step (23/120 =
  0.19 m);
- 0.44 m in the top corner happens at **0.3 m/s**, so it is a **resolver**
  failure (sustained overlap left unresolved), not a step-rate failure.

Next mechanism (pinned in spec §3a, user consulted 2026-11-30):

1. Swept chassis check for `rocketsimModel` cars: segment sweep along
   `velocity * dt` from the pre-step transform, clamp to the first hit
   (target: impact penetration ≤ 0.05 m).
2. Separate corner-overlap projection so a car resting in the rounded top
   corner does not stay 0.44 m inside geometry.
3. Keep `vehicle.penetration` emitted so both gains are measured.

Separately, the driver needs a **bounded recovery** (release boost and reverse
briefly when speed < 1 m/s for 0.5 s) because the terminal corner wedge is a
realistic stuck attitude, not a physics fault.

## Also still open (from the previous handoff, unchanged)

- `vehicle.bounce` with 0.3 restitution, rebound apex ≤ 0.05 m on a 3 m drop.
- Wheel colliders: sphere is built at `wheel.hub`; must be placed at
  `hub + suspensionAxis * restLength` before enabling in the template.
- Ball: `va_ball_reset` / `va_ball_pass` runtime proof; ghost ball; flip-reset
  VFX; car-ball angular evidence.
- Missing evidence events: `vehicle.surface.transition` and
  `vehicle.loop.phase` are **not emitted anywhere in `src/`** (confirmed by
  `rg`). Legs are currently derived from the 30 Hz `vehicle.state`
  `surface_kind` series. Spec §2b says a missing event means the spec is not
  implemented as written, so this gap must be closed before calling the loop
  acceptance done.
- Ceiling indicator risk: RocketSim's sticky scale on a flat ceiling is
  `0.5 * 6.5 = 3.25 m/s²` against `6.5 m/s²` gravity, so a car cannot *rest* on
  the ceiling; `>=1 s / >=10 samples` (§9.4 indicator) may need a user ruling
  if a clean shallow climb cannot hold it. This run got 80 ceiling samples and
  11 on wheels, so it currently passes, but the mechanism is momentum, not rest.

## Build/run identity

| Generation | Request / attempt | Notes |
|---|---|---|
| 913 | `build-request-9d23599ccb36` / `game-dll-20261129T232841958907Z-6a9875` | 6 TUs, 87.5 s vs 420 s expected; header fanout 4 from `vehicle-test-driver.h` |
| 915 | `build-request-4a9520645017` | steering-sign fix |
| 917 | `build-request-acf855fedc4f` | shallow-angle attempt (short run-up) |
| 918 | `build-request-28c51d702c7f` (status `failed`, codegen check from another agent's packet files) | my driver TU was still compiled and published in gen 918 |

Note: an `agent-build` request can be marked `failed` by a shared codegen check
while the dev-loop's own batch build still publishes the same source. Always
confirm with `build/game/current.json` `changed_sources` / postmortem
`slowest_compiles` instead of the request status.

## Process notes for the next agent

- Isolated test runs are the right tool while peers run their own pairs
  (`--start-test-run --test-profile vehicle-freeplay --test-launch-mode 60
  --test-map rl_arena --test-game-generation <gen>`); shared-loop launches
  delete each other. Two peers' pairs were live the whole session.
- On the freeplay launch mode the client terminal is sometimes not ready at
  tick 0; send `va_wall_drive 7` about 12 s after `status=online`.
- Always read the **server** journal, not the client mirror.

---

## Update 2026-11-30 07:35Z - the loop runs

Generation 939 published; tree consistent.

- **Boost-only loop runs continuously.** Run 20261130_070716 (gen 938): longest
  run under 1.2 m/s = **7 ticks (0.12 s)** (was 318), 49 surface transitions,
  4 wall climbs, 2 ceiling contacts, zmax 20.30 m, 10 samples at z >= 19 m,
  zero penetration/out_of_world/jitter/tilted rest, peak 23.0 m/s.
- **Root cause of every earlier stall: this model has no reverse.**
  updateDrivetrain clamps state.throttle/state.brake to [0,1]
  (vehicle-system.cpp:1638) and octane_rl.json sets brakes.maxTorque 0, so
  throttle=-1 and brake=1 decode to no force. Recovery now levels with air
  control, holds boost toward the field centre and taps jump once a second.
- **Spec evidence events now exist:** vehicle.surface.transition (31 rows) and
  vehicle.loop.phase (421 rows) for rocketsimModel cars. Filter by vehicle_id
  (two RL cars on the server).
- **Hot-swap spawn loss** filed as issue-baec8078b934 with a DLL-local spawn
  stamp fix in the tree (run 20261130_060048 swapped and spawned 0 cars; run
  20261130_000234 did not swap and spawned 2).

Next, in order: make >=2 full loops in 60 s consistent; remove the remaining
0.335 m impact sample; stop the car crossing the +Y wall plane ~0.1 m before
containment (3 corrections in the last run).
