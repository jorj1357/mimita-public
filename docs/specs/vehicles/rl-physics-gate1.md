# RL physics isolation and verification — Gate 1

**Status:** ACTIVE — Gate 1 implementation.
**Owner:** vehicle physics, build, verification.
**Issue:** `issue-e5a086b0a441`.
**Companions:** [`rocketsim-backend-integration.md`](rocketsim-backend-integration.md),
[`rocketsim-parity.md`](rocketsim-parity.md), [`tas.md`](../tas/tas.md).

## Purpose

Create one engine-neutral production RL physics library that the game and the
replay verifier both use, and prove the verifier detects real physics faults.
Gate 1 covers the 120 Hz physics step of the existing RocketSim backend. It
does not change tuning constants, gameplay defaults, or the 60 Hz world tick.

## Rules

### R-RL-PHYSICS-ISOLATION-01 — one production physics library

`src/rl_physics/rl_physics_core.cpp` owns the RocketSim arena, cars, ball,
static collision mesh and 120 Hz step. The game adapter
`src/vehicles/rocketsim-backend.cpp` only converts MiMITA types to and from the
core. The verification worker links the same `librl_physics_core.a`.

Good evidence: the target builds without any MiMITA engine include; the game
and verifier report the same core archive SHA-256; changing only engine sources
does not rebuild the core archive.

Bad evidence: the verifier contains its own stepping rules, a core source
includes `world/`, `vehicles/`, `physics/`, `glm`, or render/network headers,
or the game rebuilds the core because an unrelated engine file changed.

### R-RL-PHYSICS-REPLAY-01 — 120 Hz tick comparison, no snapping

The verifier starts a segment once from its mapped public state, applies each
recorded control, calls the core step once per recorded 120 Hz tick, and
compares position, velocity, angular velocity and orientation every tick.
It never rewrites simulated state from reference truth after the initial seed.

Good evidence: every scored tick has expected and actual values; the report
names the first divergent tick, body, field, expected and actual values.
Bad evidence: a per-tick state reset, interpolation toward truth, skipped
mismatch, or a comparison that omits a mapped body.

Tolerances from `rocketsim-parity.md` §2d: position 0.001 m, linear velocity
0.001 m/s, angular velocity 0.001 rad/s, orientation geodesic 0.001 rad.
Discrete outcomes must match exactly.

### R-RL-PHYSICS-FAULT-01 — five mutations per verified behavior

For each verified behavior, at least five single faults applied to the real
physics path must make the verifier fail at the expected first tick/field.
Faults live only in the verification worker, never in the shipped game path.

Good evidence: a mutation report lists all five failures with their first
divergent tick and field and a clean run with zero mutations.
Bad evidence: a mutation that still passes, or a mutation compiled into the
production core.

## Initial behavior slice

Gate 1's first verified behavior is free-flight body integration at 120 Hz
from a recorded airborne segment: gravity, body orientation and velocity are
compared every tick with the public truth. Contact-heavy segments follow only
after the arena mesh conversion has its own comparison proof. Unsupported
state fields are reported, never silently accepted.

## Current evidence (2026-12-14)

- Game build `game-dll-20261214T155633916864Z-195464`, generation 1238,
  links `build/rl-physics/core/08d5b860.../librl_physics_core.a`
  (SHA-256 `4e78b2ac...`) as the same archive used by worker
  `144a5d6b...` (SHA-256 `90c4cc3e...`).
- That build reported RocketSim cache hit, RL core cache hit with 0 s build
  time, and rebuilt only the worker (2.589 s) after a worker-only edit.
- `scn_prog_a.npz` segment 71 at 120 Hz, 4 cars plus ball, 6000 field checks:
  4075 within tolerance; first divergence tick 8, body `car4`, field `vel.z`,
  actual `-12.168621`, expected `-12.167552`, error `0.001069 m/s` against
  `0.001 m/s`. No per-tick truth snapping is used.
- Five single-fault mutations were all detected: skip tick-2 step, double-step
  every tick, +2 mm position offset, swapped orientation forward/right axes,
  and +2 mm/s velocity offset. Reports are under `.dev/rl-physics-gate1/`.
- Unit tests: `test_rl_physics_target` (3) and `test_rl_physics_verify` (4)
  pass.

The tick-8 numerical divergence is a measured finding, not tuned away in this
slice.

### Divergence tracking follow-up (2026-12-14, generation 1241)

- Fixed an isolated-core destruction-order bug: the Arena must be destroyed
  before its custom Bvh mesh shapes. The worker now completes segments with a
  non-empty triangle mesh.
- Added `devscripts/rl-arena-mesh.py` (GLB to triangle binary),
  `devscripts/rl-fullstate-suite.py` (per-segment batch tracker), and
  `--mesh` support in the worker and verifiers.
- `scn_prog_a` 120-segment scan with a synthetic flat floor, generation 1241:
  0/120 segments entirely within tolerance; 334154/720000 checks within
  tolerance. First-divergence ticks: tick 1 = 96 segments, tick 7 = 12,
  tick 8 = 9, remainder 6/9/11. Fields: vel 47, angvel 40, pos 33. Report:
  `.dev/rl-physics-gate1/divergence-suite-scn_prog_a-flatfloor-gen1241.json`.
- The project `rl_arena.glb` collision mesh is about 60 x 41 m, while the
  recorded RL field reaches about 102 x 82 m; it cannot serve as the reference
  arena for most recordings. The flat floor is a diagnostic only, not claimed
  as reference geometry. A real RL arena collision mesh is a blocker for
  wall/ceiling/contact-heavy reference replay.
- Segments 0-5 fail at tick 1 because cars rest on the floor and the floor-only
  test does not reproduce the recorded support/contact state; air segments
  first exceed the 0.001 m/s tolerance around ticks 7-11 from small acceleration
  differences (for example tick 8 `vel.z` drift 0.001069 m/s), not from a large
  state-mapping bug. Mutator physics values are identical across the v3
  non-controls-only segments except `countdown_on_frame_start`, so mutator
  mapping is not the next cause.
- All 7 unit tests still pass.

### Zero tolerance and arena2 validation (2026-12-14)

- `rl-fullstate-verify.py` now compares all 18 mapped fields per body-tick
  with exact equality (`==`), no epsilon and no orientation tolerance. NaN
  fails; the report includes raw float bits for the first unequal field.
- `assets/maps/rl/arena2.glb` has 20 root nodes with an extra 2x scale
  transform. MiMITA's GLB loaders apply node scale. `rl-arena-normalize.py`
  writes `assets/maps/rl/arena2_normalized.glb` (source and output SHA-256 in
  `.dev/rl-physics-gate1/arena2-normalization.json`), producing physical
  dimensions width 81.92 m, field length 102.40 m, ceiling 20.44 m,
  goal-to-goal 120 m. The worker converts physical metres to RocketSim Bullet
  space by 2x with the length/width axis swap (`rl-arena-mesh.py`).
- Geometry audit: `arena2.glb` also contains four `Cube.*` box nodes
  (48 triangles) covering floor, ceiling, and flat side walls. Exact duplicate
  faces = 0, but the flat side-wall boxes overlap the curved shell. Authored
  maps `rl_arena.json` (`rl_floor`, `rl_ceiling`) and `arena2.json` (52 blocks)
  would duplicate a full-arena GLB if combined. No implicit engine-generated
  floor/wall/ceiling collision triangles were found in the map/GLB loaders.
- Comparison against `assets/maps/rl/pitch.obj` (4380 welded vertices, 8028
  triangles): candidate-to-reference vertex distance p99 0.011 mm, max
  1.000 m; 4382 vertices below 1 mm, 0 yellow, 16 red (all outer box corners).
  Reference-to-candidate max 0.431 mm. Normals: 8030 aligned, 16 flipped
  (outer box faces). Wheel rays: 736 rays, 724 both-hit; floor max 0.0027 mm,
  ceiling max 0.0057 mm, end-wall max 0.0134 mm, side-wall max 544.2 mm
  (two rays at x=0, z=1 where the flat box wall occludes the curved shell).
  Colored outputs: `.dev/rl-physics-gate1/arena2_error.png` and `.ply`;
  metrics: `.dev/rl-physics-gate1/arena2-compare.json`.
- 120-segment rerun, generation 1241 worker, exact zero tolerance:
  - old 0.001 m/s check on 10 fields: 334154/720000 checks, 0/120 segments.
  - same worker + flat diagnostic floor, exact 18-field check:
    280433/1296000 checks, 0/120 segments.
  - same worker + normalized arena2 rocketsim mesh, exact check:
    277652/1296000 checks, 0/120 segments.
  - per-segment change vs flat floor: 10 improved, 39 worsened, 71 equal.
    All 120 first divergences are tick 1 position fields (`pos.x` 104,
    `pos.y` 16); median first error 0.0000916 m. Report:
    `.dev/rl-physics-gate1/arena2-rerun-comparison.json`.
- No vehicle physics constants or solver code changed; only geometry
  normalization, zero-tolerance measurement, and tracking.

### RocketGPU OfficialPlanes arena experiment (2026-12-14, generation 1242)

- Inspected RocketGPU 1.4.1 commit
  `506bb8ab02909beedaab4cf6e510e1b59254e197`,
  `ArenaLayout::OfficialPlanes()` in `src/rocketgpu.cpp` and constants in
  `include/rocketgpu/detail/constants.hpp`. Exact recorded planes are in
  `config/reference/rocketgpu-official-planes.json`; worker Bullet-space
  values (UU/50, X width, Y length, Z up) are:
  - floor: point `(0,0,0)`, normal `(0,0,1)`
  - ceiling: point `(0,0,40.96)`, normal `(0,0,-1)`
  - -X side wall: point `(-81.92,0,0)`, normal `(1,0,0)`
  - +X side wall: point `(81.92,0,0)`, normal `(-1,0,0)`
- `ArenaPlane` carries no per-plane material; Bullet shapes are
  `btStaticPlaneShape(normal, 0)` translated to the point, collision margin
  0, broadphase proxy slab 0 / contact threshold 0.02 bt, shared world
  friction 0.30 and restitution 0.30. Official vector order and contact-order
  rank order are floor, ceiling, -X wall, +X wall; Bullet static ids 100-103
  map to ranks 0-3; contact order key is 1000 + rank.
- Collision experiment (`config/reference/arena2-collision-policy.json`):
  keep all 20 normalized GLB nodes for visuals; collision triangles use only
  curved/corner/goal nodes 0-15; exclude `Cube.008`-`Cube.011`; add the four
  official planes through the isolated core's new `btStaticPlaneShape` path.
  Map configs must not combine these with authored floor/ceiling/wall collision
  blocks (`rl_arena.json`: `rl_floor`, `rl_ceiling`, `block_2`, `block_3`;
  `arena2.json`: 52 authored arena blocks).
- The worker mesh conversion was corrected to RocketGPU coordinates:
  physical metres × 2 uniformly, X width, Y length, Z up (no X/Y swap).
- Wheel-ray comparison vs `pitch.obj` for curved nodes + official planes:
  1198 rays, 1107 both-hit. Floor 441/441 (max 0.577 m at 2 rays), ceiling
  273/273 (265 over 1 cm, 40.0 mm due OfficialPlanes ceiling 20.48 vs mesh
  20.44), side wall 294/294 (8 over 1 cm, max 1.526 m), end wall 150/150
  (max 0.013 mm). Report: `.dev/rl-physics-gate1/arena2-official-planes-raycasts.json`.
- 120 `scn_prog_a` exact zero-tolerance rerun:
  - gen 1241 worker + flat floor: exact 280433/1296000, 1-ULP 288281/1296000;
    mean abs error pos 0.3589 m, vel 1.1155 m/s, angvel 0.2870 rad/s,
    rotation 0.0454; max pos 21.96 m, vel 42.70 m/s, rotation 2.000.
  - gen 1242 worker + curved nodes 0-15 + official planes: exact
    280824/1296000 (+391), 1-ULP 289356/1296000 (+1075); mean abs error
    pos 0.0365 m, vel 0.1581 m/s, angvel 0.1509 rad/s, rotation 0.0139;
    max pos 7.83 m, vel 25.85 m/s, angvel 26.13 rad/s, rotation 1.998.
  - Per-segment exact counts vs gen 1241 baseline: 41 improved, 17 worsened,
    62 equal; 0/120 exact segments both. Reports:
    `.dev/rl-physics-gate1/official-planes-rerun-comparison.json` and
    `divergence-suite-scn_prog_a-official-planes-zero-gen1242.json`.

## Decision log

### 2026-12-14 — isolate the real backend instead of writing a test simulator

Decision: extract the existing RocketSim-backed production adapter into an
engine-neutral core library and make the replay verifier a CLI linked against
the same core archive.

Alternatives rejected: a standalone test simulator (duplicates physics and can
drift from the game), testing only `libRocketSim.a` (skips MiMITA's adapter
mapping and ownership), and building a second compiler path (violates root
dev-loop build authority).

Falsifiable check: the core archive hash is identical for the game link and
the verifier link; a verifier mutation causes a first-divergence failure; an
engine-only edit leaves the core cache key and archive unchanged.

User context: `ctx-687c7095208c` ("ok yes get to gate 1").
