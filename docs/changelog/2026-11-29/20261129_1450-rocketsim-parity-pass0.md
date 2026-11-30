# RockeSim parity — reference, constants, Pass 0 visibility

## Why

The Rocket League mode still needs special rules (wall assist, attitude lock,
settle-roll) because the car model is not RL's. The decision was to work from
RocketSim as the 1:1 behavioural reference. This session pinned the reference,
wrote the parity plan and have/don't-have inventory, added the exact constants,
and fixed the black arena that blocks visual review.

## Reference

- RocketSim `c2baacb8f4b441dd8505e63c2aeb5a1679b60b02` (MIT), Bullet 3.24 (zlib).
- Checkout: `C:\mimita-reference\rocketsim` (outside the shared tree).
- Tracked docs: `external/rocketsim/PARITY-PLAN.md`,
  `external/rocketsim/README.mimita.md`.
- Plan/inventory: `external/rocketsim/PARITY-PLAN.md`.

## Changes

### Pass 0 — arena visibility

`rl_arena.glb` has 16 meshes with POSITION + indices only: no material, no
normals, no UVs. `assets/textures/default.png` is 64×64 pure black, so every
untextured GLB batch sampled black.

- `src/map/map-loader-gltf-prims.cpp`: generate box-projected world-space UVs
  when `TEXCOORD_0` is absent; use a fallback texture for primitives with no
  material texture; 4 m tile.
- `src/map/map_loader.{h,cpp}`, `map-loader-mesh.h`,
  `map-loader-gltf-{nodes,mesh}.cpp`, `world-gltf-loader.cpp`: thread a
  `fallbackMaterial` (`wallv2`) from `loadWorldFromGLB` to the primitive.
- `world-gltf-loader.cpp`: `map.surface.materials` event with batch count,
  `untextured_batches`, `default_material_batches`, per-material counts.

### Pass 1 staging

- `src/vehicles/rl-constants.h`: exact RocketSim SI constants and Octane
  `CarConfig`, BTVehicle suspension, boost, jump/flip, air torque, sticky,
  auto-roll/flip, collision pair matrix, curves, with provenance tags. Not yet
  consumed by the runtime.

## Build and evidence state

- Pass 0 build note `93d40f63c18f`; request `build-request-b605adad30f9`.
- The first attempt included the RocketSim checkout under `external/`; the build
  scanner enumerated ~657 third-party TUs and the attempt exceeded 1080 s.
  The checkout was moved out; a clean batch (generation 896) then compiled
  project sources only.
- While this session was in progress another agent committed the shared dirty
  tree as `64d53b22` ("NPC JUGGERNAUTH HORDE..."). That commit already contains
  these map/render edits and `src/vehicles/rl-constants.h`. Do not revert that
  commit for these files; the content is intended.
- Generation 896 published. Verified on `rl_arena`, run `20261129_195302`,
  mode 60, full client:
  - `map.surface.materials`: `untextured_batches: 0`, materials
    `default 1, grass 1, wallv2 1`;
  - `map.load-success`: 8,020 render triangles, 6,452 collision triangles,
    2 cars, 1 entered.
  So the wall/ceiling shell now has a real texture instead of the black
  default.
- Pass 1a (gen 897, run `20261129_200029`):
  - boost implies full throttle and skips the coasting brake;
  - a cancelled dodge latches for the rest of the flip;
  - the combat aim-FOV no longer overwrites the vehicle camera FOV.
  - Real-stadium wall run: zmax 20.0, 55 ceiling samples, 12/19 climbing
    samples >= 10 m/s (9.69-12.43). The jitter verdict camera spike (8.69 deg)
    is a run-end impact, not a seam; it is the next evidence item to tag as
    `impact=true` so it cannot be confused with jitter.
## Pass 1b — RocketSim car model (gen 902)

The RL profiles now run `profile.rocketsimModel`: four raycast wheels with the
BTVehicle suspension, lateral friction at COM height, per-wheel tangent drive,
no speed-gated sticky, no attitude lock and no scripted settle-roll. The Octane
template uses the exact RocketSim `CarConfig` (hitbox 1.20507 x 0.866994 x
0.386591 m, offset (0.138757, 0, 0.20755), COM 0, front/rear wheels).

Three measured failures were fixed in the same pass:

1. the first model ejected the car on spawn (z 0.35 -> 1.36) because the ray
   rest length was 0.12 m too long; RocketSim subtracts MAX_SUSPENSION_TRAVEL;
2. the 60 Hz single step still pogoed z 0.17 <-> 0.31; fixed with a 120 Hz
   wheel substep, over-damped suspension, and a compression-damping impulse
   clamp that cannot reverse the approach in one tick;
3. `rl_soccar_freeplay` was a separate profile and did not have the flag; both
   RL profiles now enable it.

Verified on gen 902, run `20261129_205412`, `rl_arena`:

- server car rests at **z 0.19, 4 wheels, asleep=true**, stable for 11+ s
  (no pogo);
- client wall test without any wall assist: **zmax 20.46 m, 49 ceiling
  samples, 108 transition, 143 airborne**, climbing wall speed 2.57-16.3 m/s
  (12/15 samples >= 10), **0 out_of_world, 0 penetration**;
- 2.92 m drop: z 2.92 -> 0.16, speed 5.64 -> 0.06, **no bounce**, 4 wheels;
- roof boost: car on its roof (`up -1`) moved x 10 -> 27.7 under boost alone.

Still open (handoff): a server-authoritative wall/loop run, the roof-to-wall
leg, the ceiling fall/land cycle, the contact pair matrix, and ball parity.

Follow-up in this session (pending build 903):

- `va_wall_drive` client command forwards to a server handler that starts the
  scripted wall runner on the seated server car (`vehicle.wall_drive.server`),
  plus infinite boost. This makes the wall/ceiling evidence server-authoritative
  instead of client prediction.
- `docs/architecture/collision/collision.md` records the approved 120 Hz
  vehicle substep exception: the world stays 60 Hz, the car force layers run
  twice per tick, the shared broadphase/contact solve stays 60 Hz.
- Build 903 was queued behind a shared **657-source, 1-job** rebuild (host RAM
  633 MB); the command/doc are built but not yet runtime-tested.

### Ball commands and parity guard (pending build 904)

- `va_ball_reset`: server handler finds the arena ball and calls the existing
  `ArenaBall::reset`, restoring the authored spawn with zero velocity/spin and
  logging `arena.ball.reset`. Client command forwards to the server.
- `va_ball_pass` now leads the car by 0.45 s of its current velocity; speed is
  `8 + distance*1.6 + carSpeed*0.5` (10-45 m/s), so a faster or farther car
  gets a harder pass.
- The car-to-ball extra impulse is limited to once every two ticks, matching
  RocketSim (`tickCountWhenExtraImpulseApplied + 1`).
- Both builds are queued behind the shared full rebuild; runtime proof pending.

### Final state of this activation

- Gen 904 proved the server test command reaches the server and the ball
  commands compile; gen 905 contains the steering curve and car-ball pair.
- The server wall drive still drove straight: the scripted driver set
  `pendingInput` after the force layers, so the network write erased it before
  the next decode. `tickVehicleWallRun` now runs before input decode. The fix
  is in the tree; the publish was blocked by repeated shared full rebuilds
  (657 sources) and one transient `multiplayer-tick.cpp` duplicate `copyName`
  owned by another agent (renamed to `copyTickName`).
- `docs/specs/vehicles/rocketsim-parity.md` now carries the complete evidence
  contract (good/bad events, accuracy indicators), ordering, failure modes,
  budgets, acceptance, history, review checklist, migration phases and the
  user's Decision log, satisfying the spec-first, chat-is-not-record and
  events gates.
- Runtime proof for steering, the server wall climb, ball reset/pass and the
  loop remains for the next activation.

### Spec update from the user's rulings (2026-11-29)

- `docs/specs/vehicles/rocketsim-parity.md` now has a **Base and Fun Tweaks**
  section (RocketSim base; wheel colliders, steering response, 0.3 restitution
  damping, random-turn driver, 120 Hz substep listed as deviations).
- The loop acceptance is now the user's contract: **boost only, no throttle**,
  ±10° random heading every 300-900 ticks, ≥2 full loops in 60 s with loop
  period ≤20 s, supersonic on straights, roof-first boost climb that **must
  emerge with no rule**, 0.3 restitution with a ≤5 cm rebound bound, and no
  jitter/out-of-world/random collisions.
- The evidence contract now includes `vehicle.loop.phase`, `vehicle.contact`
  (part), `vehicle.supersonic`, `vehicle.bounce`, `vehicle.reconcile` and the
  ball events.
- `config/vehicles/octane_rl.json` `bodyRestitution` changed 0.0 -> 0.3; the
  no-visible-bounce bound is owned by landing damping and the `vehicle.bounce`
  event, not by restitution.
- Wheel colliders are a required Fun Tweak but are **not yet enabled** in the
  template; they need a measured placement test because the chassis box bottom
  sits above the wheel contact plane.
- `vehicle-arena.md` gained a mode-level boost-only loop summary pointing to the
  parity spec.
- Runtime proof is still pending the next successful build (gen 910 was a full
  shared rebuild at the time of writing).

### Gen 910 server loop attempt (run `20261129_230828`)

- The input-order fix worked: the server car now receives `steer_input=1` and
  yaws (velocity y went 0 -> -14 m/s), so the steering model is alive.
- The scripted driver targeted **+Y** while the template's `directionSign=-1`
  turns positive steer toward **-Y**, so it circled instead of settling on a
  wall. The driver target is now -Y in both phases.
- The server state showed the same short trajectory repeating about once per
  second and returning to the kickoff without a logged reset event. This is the
  current first failing step of the 60 s loop and needs a focused
  journal/instance check (possible duplicate records or a server pose overwrite).
- No wall/ceiling/roof samples in this run; `out_of_world`, `penetration` and
  `jitter` were all 0.
- Body restitution is now 0.3; the landing bound is still to be measured with
  `vehicle.bounce`.
- Gen 911 published the driver target fix (-Y). The 911 runtime attempt
  (`20261129_231300`) lost its client/server around t=20 s while another
  agent's payload run started; the commands were never delivered and the car
  stayed asleep. Concurrent shared-loop runs are stopping each other; the 60 s
  loop needs a quiet window.
- Specs and config are current: RocketSim base + Fun Tweaks, 0.3 restitution,
  physical ball spin, wheel colliders required (not yet enabled), roof-first
  climb must emerge with no rule, 60 s / >=2-loop proof, ±10 deg / 300-900 tick
  turn.

### Server wall drive and the first loop failure (gen 904, run `20261129_213657`)

- `va_wall_drive 7` reached the server (`vehicle.wall_drive.server enabled=true
  seed=7`), but the car never left the floor: zmax 0.24, 349 floor state
  samples, 0 wall samples. It then drove to x -34.4 at 12.5 m/s and reset.
- First failing step: **steering**. The legacy yaw-rate block lives inside
  `if (profile.ground.attitudeLock && ...)`, and the RocketSim profile disables
  attitude lock, so the scripted driver could not turn toward the +Y wall.
- Fix under build 905/906: front wheels take RocketSim's speed-scaled steer
  angle (`STEER_ANGLE_FROM_SPEED_CURVE`) and the yaw comes from the COM-height
  lateral friction; the template owns the sign (`spec.steering.directionSign`).
- Also in 905/906: car-ball pair friction 2.0 / restitution 0 (no more 0.6
  chassis bounce off the ball) and `arena.ball.contact` now carries car
  velocity and angular velocity before/after, so a ball hit can prove the car's
  angular reaction.
- Spec-first gate 0e (added mid-task): the multi-pass RocketSim work now has
  `docs/specs/vehicles/rocketsim-parity.md` with the ordering contract, data
  shape, constants, budgets, failure modes, open decisions and acceptance.
  `vehicles.md` and `vehicle-arena.md` point to it and name the sections it
  supersedes for `rocketsimModel` profiles; `docs/ROUTER.md` routes to it.
- Chat-is-not-the-record gate: the user's 2026-11-29 decisions (RocketSim
  reference, 120 Hz substep, boost-only max speed, no landing bounce,
  two-wheel tilt while moving, no side rest, dodge-cancel latch, FOV 110, the
  wall/ceiling/roof loop, ball weight, ghost ball, ball reset/pass, flip-reset
  and HUD presentation, visible arena, fewer special rules) are promoted into
  the spec's Decision log with rationale and issue references.
- Ball spin/rest constants: kept the physical values. RocketSim's 6 rad/s cap
  is inconsistent with a rolling ball at 30 m/s (~33 rad/s), and 0.9315 m rest
  includes a mesh margin our 0.9025 m floor does not; both remain a documented
  conflict rather than a guessed change.

- Reference/constants are source-level; no full model parity proof exists.

## Handoff

`docs/handoffs/2026-11-29-rocketsim-parity-handoff.md` contains the next steps:
safe parity rules (boost implies throttle, supersonic, FOV, dodge latch, km/h),
then the model port (exact Octane config, raycast wheels, friction at COM
height, delete the EXTRA rules, 120 Hz substep), then the loop acceptance.

## Risks

- Third-party source under `external/` pollutes the shared build; keep it out.
- The current Octane template is not RocketSim's (hitbox, COM, wheel geometry,
  suspension); do not claim parity until the model port is measured.
- Ball spin cap, car angular clamp, side rest and the dodge latch are open
  conflicts (plan §11).
