# RocketGPU OfficialPlanes arena collision experiment

# Task

- Task ID: work-40660b26ad2c
- Owner: rl-physics-gate1
- Summary: Extracted RocketGPU 1.4.1 ArenaLayout::OfficialPlanes(), added isolated-core static plane support, disabled collision for arena2 Cube.008-Cube.011 while keeping visuals, replaced them with the four official planes plus curved/goal mesh nodes, checked duplicate map surfaces and wheel raycasts, and reran the 120 scn_prog_a segments with exact/1-ULP/absolute error reporting.
- Status: Experiment complete; exact equality still fails at tick 1, absolute errors reduced substantially.
- Date, time, timezone: 2026-12-14T17:55:00+00:00
- Branch: codex/creative-studio

# Requested behavior

User requested reproducing RocketGPU's arena collision architecture while keeping arena2_normalized.glb as visual geometry: inspect official_planes(), extract exact planes/normals/materials/margins/ordering, disable Cube.008-011 collision, add mathematical planes, preserve curved/goal meshes, prevent duplicate map-config collision, compare wheel raycasts, rerun same segments, report exact/1-ULP/absolute errors, and do not modify vehicle physics.

# Decision record

- Problem and observed evidence: RocketGPU's official arena combines Bullet static planes for floor/ceiling/side walls with mesh pieces for curved/corner/goal surfaces. Arena2 had the same surfaces as box nodes, whose flat faces conflicted with curved shells. RocketGPU source at commit 506bb8ab02909beedaab4cf6e510e1b59254e197 exposes ArenaLayout::OfficialPlanes() with four planes and constants ArenaExtentX=4096 UU, ArenaHeight=2048 UU.
- Options considered:
  1. Keep the Cube.008-011 box collision meshes - rejected because overlapping flat faces conflicted with the curved shell and wheel raycasts by up to 1.5 m.
  2. Use only curved mesh triangles without planes - rejected because missing central floor/ceiling coverage caused raycast misses.
  3. Exclude Cube.* from collision, add the four exact RocketGPU static planes via Bullet btStaticPlaneShape, keep all nodes visual, and audit map config blocks for duplicates - chosen.
- Why this option: It matches RocketGPU's plane-plus-mesh architecture, avoids duplicate authored map collision, preserves visuals, and requires only isolated-core arena geometry changes, not vehicle physics.
- Falsifiable check: core/worker accepts exact plane points/normals; raycast report lists plane-vs-reference gaps; 120-segment report reports exact/1-ULP/absolute errors and per-segment change versus gen 1241.
- Rollback: revert core/cli/scripts and config references; no vehicle physics constants changed.

# Exact implementation changes

## `src/rl_physics/rl_physics_core.h/.cpp`, `src/rl_physics/rl_physics_cli.cpp`

- Added `Core::addPlane(point, normal)` creating `btStaticPlaneShape(normal, 0)` attached through RocketSim's static collision path (arena owns shape).
- Worker accepts `--planes` file; lines are point xyz and normal xyz in Bullet space.

## `devscripts/rl-arena-mesh.py`, `devscripts/rl-fullstate-*.py`

- Corrected RocketSim conversion to uniform 2x physical metres in RocketGPU coordinates (X width, Y length, Z up), and added `--exclude-name-prefix`.
- Verify/suite/faults accept `--planes` and `--mesh`; added `within_1ulp_checks` and `absolute_error` summaries to comparison.

## `config/reference/rocketgpu-official-planes.json`, `config/reference/arena2-collision-policy.json`, `devscripts/rl-arena-raycast-check.py`

- Exact plane spec, material/margin/order provenance, duplicate-collision policy, and raycast comparison tool.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `src/rl_physics/rl_physics_core.*`, `rl_physics_cli.cpp` | triangle mesh only | adds btStaticPlaneShape and --planes | official planes | revert |
| `devscripts/rl-arena-mesh.py` | swapped X/Y | uniform 2x, X width/Y length | RocketGPU coords | revert |
| `devscripts/rl-fullstate-*.py` | mesh only | mesh + planes and ULP/abs metrics | rerun/report | revert |
| `config/reference/rocketgpu-official-planes.json` | absent | exact plane provenance | source extraction | delete |
| `config/reference/arena2-collision-policy.json` | absent | visual/collision/duplicate policy | task 3/6 | delete |
| `devscripts/rl-arena-raycast-check.py` | absent | curved+planes ray comparison | task 7 | delete |

# Validation

- Build generation 1242 published; changed game sources only core.cpp + cli.cpp; no vehicle physics changed. Worker ff793a64... SHA 5eed92ca...
- Exact 120 segments, zero tolerance, 18 fields/tick: gen1242 curved+planes 280824/1296000 exact, 289356/1296000 within 1 ULP; gen1241 flat-floor baseline 280433 exact, 288281 within 1 ULP. 41 segments improved, 17 worsened, 62 equal.
- Mean absolute error improved: pos 0.3589 -> 0.0365 m; vel 1.1155 -> 0.1581 m/s; angvel 0.2870 -> 0.1509 rad/s; rotation 0.0454 -> 0.0139. Max errors also reduced (pos 21.96 -> 7.83 m; vel 42.70 -> 25.85 m/s).
- Raycasts vs pitch.obj: floor and end walls mostly sub-mm; ceiling 40 mm plane/mesh gap; side walls 8 rays over 1 cm.
- Reports: `.dev/rl-physics-gate1/official-planes-rerun-comparison.json`, `arena2-official-planes-raycasts.json`, `divergence-suite-scn_prog_a-official-planes-zero-gen1242.json`.

# Human acceptance

- Not performed; Gate 2 remains later work.
