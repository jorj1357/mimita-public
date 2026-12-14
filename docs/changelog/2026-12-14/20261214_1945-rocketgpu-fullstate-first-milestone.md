# RocketGPU CPU dependency and first bit-exact full-state segment

# Task

- Task ID: work-40660b26ad2c
- Owner: rl-physics-gate1
- Summary: Pinned and verified RocketGPU 1.4.1, added a cached CPU dependency and isolated full-state worker through the root dev-loop, and proved one authentic recorded segment bit-exact with exact tick-0 restoration.
- Status: First milestone reached. Grounded/full-suite and playable integration remain blocked on the official RL collision-mesh dump and the remaining backend/TAS work.
- Date, time, timezone: 2026-12-14T19:45:00+00:00
- Branch: codex/creative-studio

# Requested behavior

Adopt RocketGPU as an independently selectable authoritative vehicle physics backend; pin/verify license; build CPU-only as a cached dependency through the coordinator; prove full-state tick-0/one-tick/one-segment/full-suite behavior; preserve ownership and native checkpoints; add 120 Hz, Lua and TAS capabilities; do not tune native physics constants.

# Decision record

- Problem and observed evidence: RocketGPU is the engine that produced the recorded full-state suite. A public-state RocketSim replay cannot be bit-exact because it lacks broadphase, contacts, timers, wheel runtime and solver scratch. RocketGPU's own `set_full_state` accepts the native `s.*` fields.
- Options considered:
  1. Continue public-state RocketSim tuning - rejected because missing hidden state makes bit-exact replay impossible by construction.
  2. Use RocketGPU only as an external scorer - rejected because MiMITA must own the production physics and the user asked for a selectable backend.
  3. Build a pinned RocketGPU CPU archive and isolated full-state worker first, prove one authentic segment, then integrate - chosen.
- Why this option: It establishes engine identity and exact state restoration before any gameplay integration or tuning.
- Falsifiable check: pinned revision/license hashes recorded; library cache hit on repeat; one segment reports exact 6534/6534 and exact tick-0 restoration.
- Rollback: revert the dependency/worker scripts and remove the pinned external checkout/reference metadata.

# Exact implementation changes

## `devscripts/rocketgpu_dependency.py`, `devscripts/game_build_worker.py`

- Compiles the seven pinned RocketGPU CPU sources into a cached `libRocketGPU.a`; cache key includes revision, source tree, LICENSE/NOTICE, compiler, flags and driver version.
- Builds a separate cached `rocketgpu_fullstate_worker.exe`; no game TU is linked to RocketGPU yet.
- Root dev-loop remains the only builder.

## `devscripts/rocketgpu_fullstate_worker.cpp`

- Reads car configs, all native `s.*` full-state fields, controls and 120 ticks.
- Creates a SOCCAR RocketGPU arena, adds cars, calls `Arena::SetFullState`, emits exact tick 0, steps one tick per recorded tick and emits native body fields.

## `devscripts/rocketgpu-fullstate-verify.py`

- Builds the binary request from the v3 NPZ, restores all `s.*` fields, compares tick 0 and every tick by raw float bits/ULP/absolute values, with no trajectory snapping.

## `config/reference/rocketgpu-upstream.json`, `config/reference/rocketgpu-official-planes.json`, `docs/specs/vehicles/rocketgpu-backend.md`

- Pin, license/notice hashes, usage concerns, official-plane provenance and backend contract.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `devscripts/rocketgpu_dependency.py` | absent | cached CPU archive + worker | independent dependency | delete |
| `devscripts/rocketgpu_fullstate_worker.cpp` | absent | isolated full-state worker | first milestone | delete |
| `devscripts/rocketgpu-fullstate-verify.py` | absent | native full-state driver | proof | delete |
| `devscripts/game_build_worker.py` | external RocketSim dependency only | adds cached RocketGPU dependency | coordinator build | revert |
| `config/source-owners.json` | no worker owner | tool owner for worker | manifest validation | revert |
| `config/reference/rocketgpu-*.json`, spec | absent | pin/license/plane records | attribution/contract | delete |

# Validation

- Revision `506bb8ab02909beedaab4cf6e510e1b59254e197`; LICENSE `2f5f8e91...`, NOTICE `a089aa61...`.
- Build generation 1244: cached library SHA `d924d66f...`; worker SHA `ed77ac78...`; changed game sources only `devscripts/rocketgpu_fullstate_worker.cpp` (zero unrelated TUs).
- `d01_1v1_rain_mirror` segment 49, all airborne, 2 cars + ball, 120 ticks:
  exact 6534/6534, within 1 ULP 6534/6534, exact_segment true, max error 0; tick-0 restoration exact.
  Report `.dev/rl-physics-gate1/rocketgpu-d01-s49-soccar-bit-exact.json`.
- Grounded `d01` segment 0 with available derived arena2 `.cmf` folder: tick 0 exact; first step position error `0.0025139`; exact segment false. Official RL collision `.cmf` dump is missing.
- Full v3 suite and playable MiMITA freeplay are not claimed.

# Human acceptance

- Not performed.
