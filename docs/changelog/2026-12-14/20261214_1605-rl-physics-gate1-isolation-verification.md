# RL physics Gate 1: isolated production core and fault-proven replay verifier

# Task

- Task ID: work-71190c9356b9
- Owner: rl-physics-gate1
- Summary: Extracted the RocketSim RL physics step into an engine-neutral, separately cached production core; linked that same archive into the game and replay worker; added every-tick reference comparison with first-divergence reporting and five fault mutations.
- Status: Gate 1 loop implemented and measured; real physics divergence remains a finding, not hidden or tuned.
- Date, time, timezone: 2026-12-14T16:05:00+00:00
- Branch: codex/creative-studio

# Pre-existing changes

- Unrelated modified files in the shared checkout were preserved; this session only touched the paths listed below.

# Requested behavior

User context `ctx-687c7095208c`: "ok yes get to gate 1". Gate 1 from the agreed plan: isolated production RL physics target through the root dev-loop, build isolation regression tests, 120 Hz recorded-control replay with no snapping, and five fault mutations per verified behavior.

# Decision record

- Problem and observed evidence: RocketSim/Bullet was already built and cached, but MiMITA's adapter owned arena/state/step logic inside the game TU and included engine headers. A test simulator would duplicate physics; testing only `libRocketSim.a` would skip MiMITA's adapter mapping.
- Options considered:
  1. Build a standalone test simulator - rejected because duplicating physics would let the test simulator drift from the game.
  2. Make a new compiler path - rejected because bypassing the root dev-loop would violate the single-builder rule.
  3. Extract the engine-neutral production core and link one cached archive into both game and replay worker - chosen.
- Why this option: The game and verifier execute the same physics code; engine-only changes do not invalidate the core cache; the worker remains a test-only wrapper.
- Falsifiable check: Game `link.rsp` names the same core archive the worker uses; a worker-only edit reuses the core cache; the verifier detects five single faults; clean replay reports an exact tick/field divergence without truth snapping.
- Rollback: Revert the listed source files and rebuild; the default `mimita` backend was not selected or changed.

# Specification alignment

- Current specification path: `docs/specs/vehicles/rl-physics-gate1.md`
- Requirements: `R-RL-PHYSICS-ISOLATION-01`, `R-RL-PHYSICS-REPLAY-01`, `R-RL-PHYSICS-FAULT-01`.
- Why the change follows the specification: one production core library, one root dev-loop build path, no per-tick reference writeback, test-only fault modes.

# Exact implementation changes

## `src/rl_physics/rl_physics_core.h/.cpp`

- Added engine-neutral `rl_physics::Core` owning the RocketSim arena, cars, ball, triangles and 120 Hz step.
- No MiMITA engine, render, network, config, logging or `glm` includes.

## `src/vehicles/rocketsim-backend.cpp/.h`, `src/vehicles/vehicle-system.cpp`

- Adapter now converts MiMITA entities to/from the core; no RocketSim/Bullet step ownership remains in the adapter.
- Changed the adapter car-state type from `RocketSim::CarState` to `rl_physics::CarState`; preserved `has_flip` via `hasFlipOrJump()`.

## `src/rl_physics/rl_physics_cli.cpp`, `devscripts/rl_physics_target.py`, `devscripts/game_build_worker.py`

- Added cached isolated core archive and replay worker archive. The worker is built as C++20 through the existing approved build runner; game sources remain C++17 and exclude `src/rl_physics/`.
- Added binary stdin/stdout mode for Windows and five test-only fault modes.

## `devscripts/rl-fullstate-verify.py`, `devscripts/rl-fullstate-faults.py`

- Public-state segment seed once, recorded controls each 120 Hz tick, every-field comparison, first divergent tick/body/field report.
- Five mutation run: skip tick-2 step, double-step, +2 mm position, swapped orientation axes, +2 mm/s velocity.

## `devscripts/quality/test_rl_physics_target.py`, `devscripts/quality/test_rl_physics_verify.py`

- Build-cache isolation tests (engine edit no rebuild, CLI-only edit keeps core, core edit changes key) and comparison/fault-report tests.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `src/rl_physics/*` | absent | isolated core + worker | production physics shared by game and verifier | delete directory |
| `src/vehicles/rocketsim-backend.*`, `vehicle-system.cpp` | adapter owned RocketSim calls | adapter delegates to core | one owner | revert files |
| `devscripts/rl_physics_target.py`, `game_build_worker.py` | only RocketSim archive | cached core + worker target wired into build | isolation through dev-loop | revert files |
| `devscripts/rl-fullstate-*.py` | absent | replay + mutation drivers | measured verification | delete files |
| `devscripts/quality/test_rl_physics_*.py` | absent | 7 unit tests | isolation and reporting regressions | delete files |
| `docs/specs/vehicles/rl-physics-gate1.md` | absent | Gate 1 contract and evidence | spec-first record | delete file |

# Validation

- Tests: `python -m unittest devscripts.quality.test_rl_physics_target devscripts.quality.test_rl_physics_verify -v` — 7 passed.
- Build: generation 1238, attempt `game-dll-20261214T155633916864Z-195464`, success; RocketSim cache hit, RL core cache hit (0 s), worker rebuilt (2.589 s) on a worker-only change.
- Game link contains `build/rl-physics/core/08d5b860.../librl_physics_core.a` and RocketSim archive; generation 1238 published.
- Replay: `scn_prog_a.npz` segment 71, 120 ticks, 4 cars + ball, 6000 checks, 4075 within tolerance, first divergence tick 8 car4 `vel.z` actual `-12.168621`, expected `-12.167552`, error `0.001069 m/s` vs `0.001`.
- Faults: 5/5 detected; report `.dev/rl-physics-gate1/faults-scn_prog_a-s71-gen1238.json`.
- Runtime gameplay proof: not claimed; Gate 2 human freeplay/TAS acceptance remains later work.

# Regression review

- Regression entry appended: no. No confirmed regression; default `mimita` backend remains selected by default.

# Human acceptance

- Visual review: not performed.
- Gameplay review: not performed.
- Still unverified: Gate 2 freeplay and TAS editor acceptance; contact-heavy segments and full-state hidden-state mapping.
