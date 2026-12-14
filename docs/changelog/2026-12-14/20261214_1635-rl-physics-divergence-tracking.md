# RL physics divergence tracking and arena-mesh verification support

# Task

- Task ID: work-40660b26ad2c
- Owner: rl-physics-gate1
- Summary: Fixed the isolated core destructor crash with a non-empty collision mesh, added mesh-aware replay and a batch divergence tracker, and measured the first divergence distribution over 120 segments.
- Status: Tracking operational; strict 0.001 tolerance not yet achieved.
- Date, time, timezone: 2026-12-14T16:35:00+00:00
- Branch: codex/creative-studio

# Pre-existing changes

- Preserved unrelated shared-checkout changes; this session touched only the paths below.

# Requested behavior

User context: continue Gate 1 until numerical results are under tolerance and keep tracking divergences.

# Decision record

- Problem and observed evidence: Generation 1238 verified an airborne segment, but grounded segments fell through an empty arena void. Loading the project `rl_arena.glb` mesh crashed the worker because `Core::~Core()` default destruction freed mesh shapes before the Arena rigid bodies that referenced them.
- Options considered:
  1. Leave the worker as an empty-void airborne verifier - rejected because grounded and contact segments cannot be tracked at all.
  2. Use the project `rl_arena.glb` as reference geometry - rejected because project geometry bounds are only about 60 x 41 m while recorded RL positions extend to about 102 x 82 m.
  3. Add mesh support, fix destruction order, use a clearly labeled synthetic flat floor for diagnostics, and add a persistent per-segment divergence tracker - chosen.
- Why this option: It removes a real crash, separates production mesh input from reference-geometry gaps, and gives a measured histogram for the next physics fixes.
- Falsifiable check: The worker completes segments with `--mesh`, a 120-segment scan writes first-divergence records, and the scan reports the tick/field counts.
- Rollback: Revert the listed files; the game's default `mimita` backend is unchanged.

# Exact implementation changes

## `src/rl_physics/rl_physics_core.cpp`

- `Core::~Core()` now calls `reset()`, destroying the Arena before mesh shapes.
- This is a production lifetime fix; the game adapter also benefits.

## `src/rl_physics/rl_physics_cli.cpp`, `devscripts/rl-arena-mesh.py`

- Worker accepts `--mesh <triangle-binary>` and creates the core with those triangles.
- `rl-arena-mesh.py` converts GLB Y-up triangles to RocketSim Bullet-space triangle binary with source/output SHA-256.

## `devscripts/rl-fullstate-verify.py`, `devscripts/rl-fullstate-suite.py`, `devscripts/rl-fullstate-faults.py`

- Added `--mesh` plumbing.
- Vectorized `compare_segment` for fast batch scans.
- Added batch suite tracker writing per-segment first divergence and histograms.

# Validation

- Tests: `python -m unittest devscripts.quality.test_rl_physics_target devscripts.quality.test_rl_physics_verify -v` - 7 passed.
- Build: generation 1241 published with the destructor and worker changes; core cache reuse observed on the worker-only build.
- `scn_prog_a` 120-segment flat-floor scan: 0/120 segments fully within tolerance; 334154/720000 field checks within tolerance; first-divergence tick histogram `{1:96, 6:1, 7:12, 8:9, 9:1, 11:1}`; field histogram `{vel:47, angvel:40, pos:33}`.
- Report: `.dev/rl-physics-gate1/divergence-suite-scn_prog_a-flatfloor-gen1241.json`.

# Remaining blockers

- Real RL-scale arena collision mesh is not present in the checkout; project mesh is too small for most recorded field positions.
- Air segments first exceed tolerance at ticks 7-11 from small acceleration differences; grounded segments need matching support/contact geometry and solver state.
- Strict 0.001 SI tolerance from public RocketSim state is much stronger than the upstream public-state benchmark; full-state contact/solver mapping is the next investigation.

# Human acceptance

- Not performed; Gate 2 remains later work.
