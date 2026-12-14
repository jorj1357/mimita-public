# Rocket League Physics Laboratory specification and reference arena pipeline

# Task

- Task ID: work-13eada3d70bf
- Owner: rl-physics-gate1
- Summary: Added the Interactive Rocket League Physics Laboratory capability to the canonical Rocket League mode specification, created canonical lab issue `issue-4db74b9fc9cf`, accepted `arena2_normalized.glb` as reference arena geometry, added a validated GLB-to-RocketGPU `.cmf` exporter, fixed `drv=0` control semantics in the worker, and improved grounded `d01` segment 0 agreement.
- Status: Specification and reference-geometry pipeline implemented; lab UI/game integration remains planned and feature-first.
- Date, time, timezone: 2026-12-14T21:30:00+00:00
- Branch: codex/creative-studio

# Requested behavior

Update `docs/specs/gamemodes/rocket-league-mode.md` with the Interactive Rocket League Physics Laboratory (verification/freeplay/TAS/Lua on one production solver, 120 Hz, truth ghosts, per-tick divergence, pause/step/rewind, diagnostics, speed 0.01x–10x, controller/KBM, Take Control, branch saving, zero-compilation data/timeline/bindings/map/Lua changes, isolation and exactness verification, TAS/video reuse, first playable milestone not gated on full-suite exactness). Treat `arena2.glb`/`arena2_normalized.glb` as sufficient reference geometry instead of blocking on an official `.cmf` dump, and validate the RocketGPU collision export/slots/goal handling.

# Decision record

- Problem and observed evidence: (1) The RL mode spec stopped at the earlier priority list and did not capture the in-game Physics Lab. (2) The so-called official collision-geometry blocker was invalidated by the user's Blender check: `arena2_normalized.glb` matches TheApex_Blacktop. (3) Grounded `d01` segment 0 had `drv=0` while the worker applied stale recorded controls, causing position error; honoring `drv=0` made positions bit-exact. (4) RocketGPU's `.cmf` loader expects 16 world-space Bullet meshes and applies special goal-origin handling when mesh Y center exceeds ±102.4 BT; slots 4–7 match that condition.
- Options considered:
  1. Keep waiting for an official RL `.cmf` dump - rejected because `arena2_normalized.glb` is sufficient and the loader requirements can be validated directly.
  2. Keep the raw GLB node dump as `.cmf` - rejected because `rl-arena-cmf.py` needed slot mapping, winding, goal-origin and plane-duplicate checks.
  3. Add a validated reference exporter plus honest partial grounded evidence and build the feature-first lab spec - chosen because it removes the artificial blocker while preserving reproducible hash/audit evidence.
- Why this option: It removes the artificial blocker, preserves reproducible hashes/audit, and lets lab/visualization work proceed in parallel with residual exactness work.
- Falsifiable check: exporter report lists all 16 slots, hashes, bounds, inward-normal fractions, zero plane duplicates and goal-origin flags; airborne segment 49 stays 6534/6534; grounded segment 0 position error becomes 0 and exact checks rise from 2243 to 4374.
- Rollback: revert `devscripts/rl-arena-cmf.py`, worker control patch and spec/changelog edits; generated `.dev` evidence is disposable.

# Exact implementation changes

## `docs/specs/gamemodes/rocket-league-mode.md`

- Added `R-RL-LAB-01`..`20` (recording load, 120 Hz, render solver, truth ghosts without collision, per-tick compare, divergence UI, auto-pause, pause/resume/step/rewind, contact/force/normal overlays, 0.01x–10x speed, controller/KBM, Take Control, branch save, Lua controls/checkpoints, TAS/video reuse, zero-compilation build rules, rendering-never-mutates-physics/no-snap/no-duplicate-owner, headless-vs-rendered bit identity, exact rewind/resimulate, fault-mutation divergence tests).
- Added the feature-first first playable milestone and parallelization note; linked existing issues and new lab issue instead of duplicating systems.
- Replaced `R-RL-REF-01` official-`.cmf` blocker with the accepted `arena2_normalized.glb` + official planes reference contract; updated grounded/suite/status records.

## `devscripts/rl-arena-cmf.py`

- Reads `arena2_normalized.glb`, maps `mesh_0..15` nodes to RocketGPU slots, applies node transforms, converts physical metres to Bullet (x2), drops degenerate/plane-coincident triangles (0 plane duplicates found), writes `.cmf` files, and emits `.dev/rl-physics-gate1/arena-reference-geometry.json` with source/hash/planes/slot hashes, bounds, inward-normal fractions and RocketGPU goal-origin flags.
- Generated `.dev/rocketgpu-collision-meshes-reference/soccar/mesh_0..15.cmf` (8020 triangles, 0 plane duplicates, goal-origin slots 4–7).

## `devscripts/rocketgpu_fullstate_worker.cpp`

- When the recording's `drv` byte is 0, applies neutral controls rather than stale recorded control slots. `drv=1` behavior unchanged.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/specs/gamemodes/rocket-league-mode.md` | no lab requirements; official `.cmf` blocker | lab section `R-RL-LAB-01..20`, feature-first milestone, reference arena contract | parent contract update | revert |
| `devscripts/rl-arena-cmf.py` | absent | validated GLB→`.cmf` exporter | repeatable reference collision geometry | delete |
| `devscripts/rocketgpu_fullstate_worker.cpp` | ignored `drv` | neutral controls when `drv=0` | remove stale-control error | revert |
| `.dev/rocketgpu-collision-meshes-reference/`, `.dev/rl-physics-gate1/arena-reference-geometry.json`, `.dev/rl-physics-gate1/rocketgpu-d01-s0-*.json` | prior experiments | regenerated evidence | durable reports | disposable |

# Validation

- Build generation 1245 published via root dev-loop (agent request `build-request-65188dee75df`); only the isolated worker source changed, no game TUs recompiled.
- Airborne `d01` segment 49 with reference mesh: exact 6534/6534, exact_segment true, max error 0.
- Grounded `d01` segment 0 with reference mesh: tick 0 exact, position max error 0 across all 120 ticks, exact 4374/6534 (up from 2243/6534 before the `drv` fix), first residual divergence tick 1 car1 vx `actual 0.00012716` vs `expected -6.115e-6` (error `1.33e-4`), max vel error `1.33e-4`.
- Reference exporter: 16 slots, 8020 triangles, 0 plane-duplicate triangles, 8 degenerate triangles dropped, min inward-normal fraction 0.9898, manifest SHA-256 `333cd1ba…`.
- Root dev-loop remained sole builder; no native MiMITA or RocketSim constants changed.

# Remaining blockers

- Grounded exact velocity bits require applying recording mutator/calls (`set_car_visit_order`, `set_boost_pad_states`), credit gain, holds/start_dt semantics, and validating goal-origin handling for slots 4–7.
- Interactive lab in-game, selectable RocketGPU backend, rendering, input takeover/branching, Lua checkpoints, TAS/video integration, and public-distribution license review remain pending.
- Public distribution of RocketGPU requires resolving the recorded usage concerns; suite data stays external under `.dev/references`.

# Human acceptance

- Not performed.
