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
