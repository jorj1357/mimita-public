# RockeSim 1:1 parity — handoff (2026-11-29)

## Objective

Make the Rocket League car and ball behave 1:1 with RocketSim (which is RL's
model on Bullet), then run the wall → ceiling → fall → roof → opposite-wall
loop as an acceptance test. Plan and full inventory:

- `external/rocketsim/PARITY-PLAN.md` (tracked)
- `external/rocketsim/README.mimita.md` (pin, license, location)

Reference checkout (outside the shared tree, do not build):
`C:\mimita-reference\rocketsim` @ `c2baacb8f4b441dd8505e63c2aeb5a1679b60b02`.

## State at handoff

**Published generation:** 894. **Pending build:** 896
(`game-dll-20261129T193910864941Z-e78db5`), a shared batch containing other
agents' network/RPG changes plus this pass's map files. Verify before relying
on it:

```
Get-Content build\game\current.json | ConvertFrom-Json   # generation, changed_sources
```

**Pass 0 (arena visibility) implemented but not yet runtime-verified:**

- `src/map/map-loader-gltf-prims.cpp`: `generateBoxUVs` for GLB primitives with
  no `TEXCOORD_0`; no-material primitives use a visible fallback texture.
- `src/map/map_loader.{h,cpp}`, `map-loader-gltf-{nodes,mesh}.{cpp,h}`,
  `world-gltf-loader.cpp`: thread a `fallbackMaterial`/`fallbackTexture` from
  `loadWorldFromGLB` (`"wallv2"`) down to the primitive; `map.surface.materials`
  event with `untextured_batches`, `default_material_batches`, `materials`.
- Root cause: `rl_arena.glb` has 16 meshes with POSITION+indices only (no
  material, normals, UVs) and `assets/textures/default.png` is pure black.

**Pass 1b implemented (gen 902, run `20261129_205412`):**

- `profile.rocketsimModel` is parsed and enabled in `rl_soccar.json` and
  `rl_soccar_freeplay.json`.
- `rlParityWheels` in `src/vehicles/vehicle-system.cpp`: four raycast wheels,
  BTVehicle suspension, critical/over-damped force, compression-impulse clamp,
  COM-height lateral friction, per-wheel tangent drive, sticky without the
  speed gate. The legacy drive/attitude/settle/assist paths are gated off.
- Exact Octane template in `config/vehicles/octane_rl.json`.
- 120 Hz wheel substep (two evaluations per 60 Hz tick).
- Measured: server rests at z 0.19 asleep (no pogo); wall climb to the ceiling
  z 20.46 with 49 ceiling samples and 0 penetration/out_of_world, no assist;
  2.92 m drop lands with no bounce; roof boost moves the car.
- Still open: server-authoritative wall/loop proof, roof-to-wall leg, ceiling
  fall/land cycle, contact pair matrix, ball parity.
- `va_wall_drive [off] [seed]` added (client forwards to the server handler,
  which starts `setVehicleWallRun` on the seated server car and fills boost).
  Use it with `va_wall_drive 7`, then read the server journal for
  `vehicle.wall_drive.server`, zmax, ceiling samples and climb speed.
- The 120 Hz substep is documented as an approved exception in
  `docs/architecture/collision/collision.md`.
- Build 903 (the command + doc) was blocked behind a shared 657-source,
  1-job rebuild with 633 MB free RAM. If 903 did not publish, re-request after
  the host frees memory.
- Also queued (build 904): `va_ball_reset` (server calls `ArenaBall::reset`),
  predictive `va_ball_pass` (0.45 s lead, speed from distance + car speed), and
  the RocketSim once-per-two-ticks guard on the car-to-ball extra impulse.
- After 904: run `va_ball_reset` and a moving `va_ball_pass` (drive forward,
  press the pass) and check `arena.ball.reset` / `arena.ball.pass` fields.

**Pass 1 earlier staging notes:**

- `src/vehicles/rl-constants.h` added: exact RocketSim SI constants, Octane
  `CarConfig`, BTVehicle suspension, boost, jump/flip, air torque, sticky,
  auto-roll/flip, pair matrix, curves, provenance tags. Not consumed yet.

**Reference tree lesson:** do not place the RocketSim/Bullet checkout under
`external/`. The build source scanner enumerated every `.cpp` there and a
shared build tried to compile 657 TUs and timed out at 1080 s. The checkout is
now `C:\mimita-reference\rocketsim`; only the two docs are in the repo.

## Next steps (in order)

1. **Verify Pass 0** on `rl_arena` (mode 60): `map.surface.materials` should
   report `untextured_batches = 0` and the walls should be visible. If not,
   check `wallv2` texture load and the batch merge path.
2. **Pass 1a — safe parity rules** (small, one build):
   - Boost implies throttle: in `updateArcadeControls`, if
     `boostInput > 0 && boostCharge > 0 && drive <= 0.05`, use `drive = 1` and
     skip the coasting branch (`CAR::realThrottle = 1`). This is the "boost
     alone reaches max speed" fix.
   - Supersonic state: 22 m/s enter, 21 m/s maintain for 1 s, 23 m/s clamp;
     emit `vehicle.supersonic` and expose it in `vehicle.state`.
   - FOV: `engine-tick-camera.cpp` applies the vehicle FOV at ~1375 then the
     unconditional aim-FOV block at ~1603 overwrites it with `CamConfig.fov`.
     Skip the aim-FOV override while a local vehicle driver is seated.
   - Dodge-cancel latch: the user wants the cancel to be one-way. Latch
     `flipCancelLogged` for the rest of the flip (reset on a new flip/landing).
   - km/h HUD: on by default for `vehicle_arena`/`vehicle_freeplay`.
3. **Pass 1b — the model port** (the big one; follow `PARITY-PLAN.md`
   §3–§7):
   - Replace the Octane template with the exact RocketSim `CarConfig`
     (`rl-constants.h`): hitbox `1.20507 × 0.866994 × 0.386591`, offset
     `(0.138757, 0, 0.20755)`, COM `(0,0,0)`, front/rear wheels, deadzone 0.5.
   - Port the raycast wheel model: ray length `rest + travel + radius - 0.05`,
     suspension `(rest - length)*500*clipInvDot - damping`, force scales
     `35.75/54.265`, apply at the contact point; friction at the **COM height**
     projected point; `>=3` wheels grounded; drive force `/4` below 3 wheels.
   - Delete the EXTRA rules: wall adhesion/assist/feed-forward, attitude lock,
     scripted settle-roll, velocity-target drive path.
   - 120 Hz car substep (user approved): car force/contact integration twice per
     60 Hz world tick; ball substep only if the parity harness shows contact
     inconsistency.
   - Contact pair matrix (car-world 0.3/0.3, car-ball 2.0/0, ball-world
     0.35/0.6, car-car 0.09/0.1).
4. **Pass 2** — `va_wall_loop` on `rl_arena`: 5 cycles + roof/ceiling holds;
   change the wall test to an approach at speed (RL redirects velocity up the
   wall; spawning 20 m away and boosting is not RL behaviour).
5. **Parity harness** — canonical scenarios compared to recorded RocketSim
   values. Agents cannot compile RocketSim outside the root dev-loop; use
   recorded reference values or a human-provided binary.

## Open conflicts (do not guess)

- Ball spin cap: RocketSim `6 rad/s`; our code `66 rad/s`; a 30 m/s rolling ball
  needs ~33. Verify before choosing.
- Car angular clamp: RocketSim `5.5 rad/s`; our 360° dodge needs ~9.7 rad/s.
- No side rest (user) vs RocketSim allowing it at zero input.
- Dodge cancel latch (user) is a deliberate deviation.
- Roof-first opposite wall: measure emergent before adding a rule.

## Build/friction notes

- Pass 0 build note `93d40f63c18f`; request `build-request-b605adad30f9`
  (superseded/stale plumbing; the batch ran via `--request game-dll`).
- The first Pass 0 attempt compiled the reference tree and failed at 1080 s.
  Do not keep third-party source in `external/`.
- While this session was in progress another agent committed the shared dirty
  tree as `64d53b22`. That commit already contains the Pass 0 map/render edits
  and `src/vehicles/rl-constants.h`; do not revert that commit for these files.
- At handoff the shared build was still `stop_requested`/building and the
  published generation was 894, so generation 896 is unverified.
- Peers active during the build: `payload-contest-tech`,
  `rpg-data-saving-implementation`; asks were sent.
- Live runs at handoff: `20261129_190732`, `20261129_193819` (Goblin Test).
  Not owned by this task; preserve.
