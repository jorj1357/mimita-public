# Zero-tolerance RL verification and arena2 normalization/comparison

# Task

- Task ID: work-40660b26ad2c
- Owner: rl-physics-gate1
- Summary: Switched RL replay comparison to exact zero tolerance, normalized arena2.glb to physical Soccar dimensions, compared it against pitch.obj with a colored error map, audited duplicate surfaces, and reran the 120 scn_prog_a segments.
- Status: Measurement complete; exact equality still fails at tick 1 (reported, not hidden).
- Date, time, timezone: 2026-12-14T16:40:00+00:00
- Branch: codex/creative-studio

# Requested behavior

User requested zero tolerance instead of a small tolerance, use of `assets/maps/rl/arena2.glb`, dimension normalization, runtime duplicate checks, reference geometry comparison, colored error visualization, loading arena2 into the isolated worker, and rerunning the same 120 segments without changing vehicle physics or rebuilding unrelated systems.

# Decision record

- Problem and observed evidence: the prior 0.001 tolerance could hide small field differences. `arena2.glb` source had effective 2x node scale; MiMITA loaders apply node scale, so raw accessor dimensions were misleading. The project already contained `assets/maps/rl/pitch.obj` as a measured standard Soccar reference.
- Options considered:
  1. Keep a small tolerance and tune physics - rejected because tolerances hide first divergence and the user required exact equality.
  2. Restore `rl_arena.glb` and ignore arena2 - rejected because existing geometry and scale were already known not to match the reference recording coordinates.
  3. Use exact `==`, bake a normalized physical-metre arena2 GLB, convert physical metres to RocketSim Bullet units only in the worker, and compare surfaces with exact geometry metrics plus a colored threshold map - chosen.
- Why this option: It removes tolerance and scale ambiguity while preserving vehicle physics; geometry remains data-only and requires no engine compile.
- Falsifiable check: `arena2_normalized.glb` effective bounds match physical Soccar dimensions; compare report has bounds/distances/normals/raycasts/topology and green/yellow/red counts; 120-segment zero-tolerance rerun produces a pinned baseline/candidate report.
- Rollback: revert the listed scripts and delete the derived normalized GLB.

# Exact implementation changes

## `devscripts/rl-fullstate-verify.py`, `devscripts/quality/test_rl_physics_verify.py`

- Exact `==` over all 18 fields (position, velocity, angular velocity, rotation matrix components).
- NaN always fails; first divergence records actual/expected float values and raw IEEE bits; no snapping.

## `devscripts/rl_arena_geometry.py`, `devscripts/rl-arena-normalize.py`, `devscripts/rl-arena-mesh.py`

- Shared node-transform-aware GLB/OBJ loader.
- Normalizes arena2 node translation/scale by 0.5 into `assets/maps/rl/arena2_normalized.glb`.
- Worker mesh conversion maps physical canonical (x width, y length, z up) to RocketSim Bullet space (X length, Y width, Z up, 2x scale) with winding correction.

## `devscripts/rl-arena-compare.py`, `devscripts/rl-arena-audit.py`

- Bidirectional vertex-to-surface distance, normals, wheel-ray grid, bounds, topology/seam checks, PLY/PNG visualization with green <1 mm, yellow 1 mm-1 cm, red >1 cm.
- Duplicate collision audit for GLB box nodes and authored map blocks.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `devscripts/rl-fullstate-verify.py` | 0.001 tolerance | exact zero tolerance, 18 fields | user request | revert |
| `devscripts/quality/test_rl_physics_verify.py` | 4 tests | 5 tests including 1 ULP failure | guard exact comparison | revert |
| `devscripts/rl_arena_geometry.py` | absent | shared GLB/OBJ helpers | normalization/compare | delete |
| `devscripts/rl-arena-normalize.py` | absent | writes normalized GLB | scale normalization | delete |
| `devscripts/rl-arena-mesh.py` | raw accessor extraction | node-aware RocketSim conversion | worker geometry | revert |
| `devscripts/rl-arena-compare.py` | absent | metrics + colored PLY/PNG | geometry proof | delete |
| `devscripts/rl-arena-audit.py` | absent | duplicate audit | task 3 | delete |
| `assets/maps/rl/arena2_normalized.glb` | absent | normalized physical arena | worker/game candidate | delete |

# Validation

- `python -m unittest devscripts.quality.test_rl_physics_verify -v`: 5 passed.
- Normalization: source SHA `ee2807ff...`, normalized SHA `10bff520...`; effective normalized size 83.92 outer width (81.92 interior), 120 goal-to-goal, 20.44 interior ceiling.
- Geometry compare: candidate->reference p99 0.011 mm, max 1.0 m; 4382 green, 0 yellow, 16 red outer box corners; 4380 reference vertices to candidate max 0.431 mm; 8030 normals aligned, 16 flipped; wheel ray side-wall max gap 544.2 mm at two x=0,z=1 rays.
- 120-segment rerun (gen 1241 worker, no rebuild): flat-floor exact 280433/1296000 checks; normalized arena2 exact 277652/1296000; 10 improved, 39 worsened, 71 equal; 0/120 exact segments in either.
- Reports: `.dev/rl-physics-gate1/arena2-compare.json`, `arena2-rerun-comparison.json`, `arena2_error.png`, `arena2_error.ply`, `arena-duplicate-audit.json`.

# Human acceptance

- Not performed; Gate 2 remains later work.
