# RocketGPU authoritative RL backend

**Status:** ACTIVE — first isolated full-state milestone in progress.
**Issue:** `issue-e5a086b0a441`.
**Upstream:** `https://github.com/thecosmicskye/RocketGPU`
**Pin:** `506bb8ab02909beedaab4cf6e510e1b59254e197` (RocketGPU 1.4.1).
**Companions:** [`rl-physics-gate1.md`](rl-physics-gate1.md),
[`rocketsim-parity.md`](rocketsim-parity.md), [`tas.md`](../tas/tas.md).

## Purpose

Add RocketGPU as an independently selectable authoritative RL vehicle physics
backend. RocketGPU is the engine that produced the full-state reference suite,
so it is the only practical path to bit-exact recorded replay. MiMITA and the
existing RocketSim backend remain independent comparison baselines.

## Upstream and licensing

- RocketGPU `LICENSE` is MIT: Copyright (c) 2022 ZealanL and
  Copyright (c) 2026 Cosmic Skye.
- `NOTICE` says RocketGPU is derived from and intended to stay compatible with
  RocketSim, is not an official RocketSim repository, and remains an unofficial
  derivative/fork candidate unless upstream says otherwise.
- Preserve both files and attribution in dependency metadata and release
  notices. The source checkout remains outside the MiMITA distributable tree;
  no upstream code is copied into game source without a reviewed license
  decision.
- The full-state suite data is separate upstream data; it stays under
  `.dev/references` and is not redistributed with MiMITA.

## Rules

### R-RL-ROCKETGPU-ISOLATION-01 — independent cached CPU dependency

RocketGPU CPU is compiled from the pinned checkout through the root dev-loop
only, into a cache keyed by upstream revision, source hash, LICENSE/NOTICE
hashes, compiler, flags, and driver version. The isolated full-state worker is
a separate cached tool; no game translation unit is rebuilt for dependency or
data changes.

### R-RL-ROCKETGPU-STATE-01 — native full-state ownership

A verification segment restores every `s.*` field supplied by the recording
through RocketGPU's `Arena::SetFullState` in its native layout/units. No unit
conversion, snapping, or partial public-state restart is allowed for the
bit-exact milestone. Tick-0 body fields must equal the restored state exactly.

### R-RL-ROCKETGPU-OWNER-01 — one exclusive physics owner

When selected as the game backend, RocketGPU owns every RL car and ball body,
contact solve, and integration step. MiMITA and RocketSim must not also step,
correct, or snap the same entity in that tick. Switching backends occurs only
at a quiescent checkpoint boundary.

### R-RL-ROCKETGPU-TICK-01 — 120 Hz independent of rendering

The authoritative physics tick is 120 Hz and independent of render frame rate
and the existing network update frequency. One recorded tick maps to exactly
one RocketGPU step.

### R-RL-BACKEND-DEFAULT-01 — normal Rocket League launch selects RocketGPU

A normal dev-loop launch of Rocket League mode (`rl_soccar_freeplay` or
`rl_soccar`, including the `rl_arena` map window before the profile packet is
applied) MUST select RocketGPU by default on both the authoritative server and
the connected client. `MIMITA_RL_PHYSICS_BACKEND` is an explicit debugging
override only: when unset or empty it MUST NOT be required, and when set it
selects the named backend (`mimita`, `rocketsim`, or `rocketgpu`). The
normal-launch selection event records `selection_source=default`,
`explicit_override=false`, and the complete backend identity
(`engine_version`, `reference_revision`, `library_sha256`, `cache_key`,
`geometry_hash`, `arena_manifest_sha256`, `collision_triangle_count`,
`tick_rate_hz`); client and server identity values MUST agree and match the
accepted baseline (`config/reference/rocketgpu-accepted-baseline.json`).

Unknown explicit backend names, RocketGPU initialization/identity validation
failures, and ownership conflicts MUST fail visibly with
`vehicle.physics.backend.failed`/`init_failed`/`ownership_conflict` carrying
`fallback=false`; the affected entities stay frozen and the game MUST NOT
silently fall through to the MiMITA integrator. A retained server that hot
swaps to a new game generation MUST rehydrate its server-local vehicle runtime
(server role, vehicle config/profile registries, fixed-tick callback, authored
vehicles, and arena ball) from the resident server/map state so the new
generation selects the same default backend and runs the same gameplay as a
fresh server.

The normal delivery regression MUST launch through the dashboard
`build-or-launch` path with no backend environment override, confirm the client
loaded the published generation DLL and the server is on the same generation,
verify client/server default selection and accepted hashes, and require the
three Gate 2 fixes (authoritative client mirror, converted controls, infinite
boost) plus zero `arena.ball.soft_correct` and zero backend failure events.

## Milestones

1. Isolated CPU dependency and full-state worker build with verified
   LICENSE/NOTICE.
2. Tick-0 restoration exact for one recorded segment.
3. One recorded segment bit-exact across all stored fields/ticks.
4. Full v3 suite independent run; v5 tick-alignment cross-check.
5. Selectable game backend through the external physics ownership path,
   preserving MiMITA and RocketSim baselines.
6. Native-format checkpoints, Lua state/control/checkpoint/sim-instance APIs,
   TAS input editing, branching, and resimulation.
7. Playable MiMITA freeplay on the same solver.

## Evidence contract

| Evidence | Good | Bad |
|---|---|---|
| Dependency identity | revision/source/LICENSE/NOTICE hashes and compiler identity recorded; cache hit on repeat | unpinned source, dirty checkout, repeated compile |
| Tick-0 restore | every supplied native field restored; body fields exact | public-state approximation, converted units, snapped pose |
| Segment replay | every body field exact for every tick; no restore after tick 0 | per-tick reset, hidden-state omission |
| Discrete state | jump/flip/contact/ground/demo/boost/pad outcomes exact or explicitly unsupported | silent omission |
| Ownership | one backend mutates each car/ball per tick | two writers or post-step correction |
| Checkpoint | native state round-trips exactly to a fresh instance | lossy JSON/float conversion |
| TAS | edited tick replays deterministically and branches independently | wall-clock/render dependence |
| Normal default launch | RL mode selects RocketGPU with `selection_source=default` on client and server; no env override; identities match accepted baseline | RL mode selects MiMITA/RocketSim without explicit env, or requires env override |
| Visible failure | unknown backend or initialization/ownership failure emits `fallback=false` event and freezes entities | silent fallback to MiMITA or missing failure event |
| Retained server hot swap | swapped server rehydrates vehicle runtime, spawns authored cars/ball, selects same backend as fresh server | zero vehicle/ball events after swap or server still on old state |
| Delivery regression | normal dashboard launch proves published generation, default RocketGPU selection, identity match, and all three Gate 2 fixes | test uses env override, special launch path, or only asserts build/log text |

## Current evidence (2026-12-14, Newton verification pass)

- Pinned checkout: `C:\mimita-reference\rocketgpu`, revision
  `506bb8ab02909beedaab4cf6e510e1b59254e197`, clean.
- LICENSE SHA-256 `2f5f8e91...`, NOTICE SHA-256 `a089aa61...`.
- Isolated worker semantics now match upstream `score.py`/`score_batch.py`:
  recorded controls always set; `drv` sets `car_states.driving_disabled` and
  `ball_states.constrained_2d` unless `timer_hold`; per-tick `frac` and
  `start_dt`; per-frame credits keyed by recording row index; mutator and
  calls before `SetFullState`; held/spawn ticks are simulated but unscored.
  Contract: `docs/specs/vehicles/rocketgpu-verification-semantics.md`;
  events: `docs/specs/vehicles/rocketgpu-divergence-events.md`.
- Reference arena: `devscripts/rl-arena-cmf.py` produces 16 world-space Bullet
  `.cmf` slots (8020 triangles, 0 plane duplicates, manifest
  `5741b495…`), with one unused sentinel vertex in goal slots 4–7 to avoid
  RocketGPU's hardcoded 536-vertex official-goal table corrupting derived
  vertex order. Audit `issues=[]` in
  `.dev/rl-physics-gate1/arena-geometry-audit.json`; raycast differences
  against `pitch.obj` remain reported and official equivalence is not claimed.
- Verified exact scored segments against official semantics (`d01`):
  segment 49 airborne 6480/6480, segment 7 grounded driving 6480/6480,
  segment 35 spawn 6426/6426, segment 119 grounded credit/pad 6480/6480,
  segment 0 held/unscored with exact tick-0 restoration.
- Residual: `d01` segment 15 first diverges tick 53 `car1 angvel.x`
  (`5.96e-7`, 5 ULP) at the same recorded frame as a continuous trajectory
  from segment 10; planes-only ablation keeps the divergence at the same
  tick with a different field/error, consistent with derived curved-mesh
  geometry differences rather than missing recording semantics.
- Scenario sample (`scn_*`, segment step 100, max 6/file): 41 scored segments,
  40 exact, 439,423/447,048 exact fields, 24,322/24,836 exact body-ticks,
  max errors pos `0.0331`, vel `0.338`, angvel `0.659`, rotation `0.00968`;
  sole failing segment `scn_back_spin` 30 tick 1 car1 pos.z 1 ULP
  (`.dev/rl-physics-gate1/rocketgpu-suite-scenarios-sample2-v2.json`).
- Full `d01` recording suite (`.dev/rl-physics-gate1/rocketgpu-suite-d01-v5.json`):
  480 candidates, 398 scored, 82 held/unscored, 357 exact segments
  (89.70%), 2,428,246/2,459,970 exact fields (98.71%), 134,236/136,665 exact
  body-ticks (98.22%), within-1-ULP 2,430,529, tick-0 restoration
  25,920/25,920 exact, max errors pos `0.003899`, vel `0.2571`,
  angvel `0.5546`, rotation `0.008735` BT; worst first divergences remain
  small bit-level contact differences.
- Broad v3 sample (segment index 60 per recording; 128 normal recordings,
  16 controls-only skipped): 66 scored segments, 51 exact, 645,928/665,298
  exact fields, 35,531/36,961 exact body-ticks, within-1-ULP 647,522, max
  errors pos `0.000607`, vel `0.0251`, angvel `0.0655`, rotation `0.000719`
  BT; mm tiers <=0.01 mm 660,574 / <=0.1 mm 664,083 / <=1 mm 665,292 /
  <=10 mm 665,294 / >10 mm 4
  (`.dev/rl-physics-gate1/rocketgpu-suite-v3-broad-sample.json`).
- Fault suite 5/5 detected: state-field omission, zeroed controls, skipped
  step, 1-ULP position and swapped orientation
  (`.dev/rl-physics-gate1/rocketgpu-faults-d01-v3.json`).
- v5 alignment: 8/9 API files align all 203,289 frames with v3;
  `ts1_3v3_b` is absent from v3. Finite RLBot car positions are within
  0.01 UU of v3 truth 100%; ball outliers are reported separately.
- Full d01 suite, scenario samples, and continuous long runs are reported
  under `.dev/rl-physics-gate1/`; the complete 144-recording suite and
  controls-only recordings are not yet completed.
- `ROCKETGPU_COLLISION_MESH_DIR` points to the derived reference `.cmf`
  folder under `.dev`; this is not the official game mesh.

## Decision log

### 2026-12-15 — normal dev-loop launch defaults to RocketGPU and restores hot-swapped server runtime

Decision: Rocket League profiles select `rocketgpu` by default when
`MIMITA_RL_PHYSICS_BACKEND` is unset/empty; explicit non-empty values remain
debug overrides. Client mirror selection logs complete backend identity and
fails visibly through `vehicle.physics.backend.init_failed`/`failed` with
`fallback=false`. Retained-server hot swap rehydrates the new generation's
server vehicle runtime (`setServerProcess(true)`, `loadConfig`,
`registerFixedTick`) and respawns authored vehicles and arena ball through
`ArenaBall::spawnFromMap` when the resident map/gamemode state is still active.
Rationale and evidence: human normal launch run `20261215_005000` loaded
published `game-g1263.dll` but selected `backend=mimita` with no env override;
normal launch run `20261215_011108` on gen 1266 selected client
`rocketgpu/default` with full identity but retained server PID 20224 had zero
vehicle events and no `arena.ball.spawned` since its initial 19:23 startup
because each generation swap resets DLL-local `mServerProcess=false` and
`PhysicalEntitySystem`/vehicle/ball state; `serverTickVehicles` returned at
line 1423, skipping config load, fixed-tick registration, authored vehicle
spawn, arena ball restore, and server backend selection. Rejected alternatives:
require an env variable for RocketGPU (violates normal human launch), silently
fall back to MiMITA on failure (hides init errors), keep client prediction and
patch entity pose (two solvers), or tune native physics (breaks accepted
baseline). Chosen option preserves solver/arena/config identity and fixes
delivery plus hot-swap rehydration. Falsifiable check: normal dashboard
`build-or-launch` regression has client and server
`vehicle.physics.backend.selected` with `backend=rocketgpu`,
`selection_source=default`, `explicit_override=false`, matching accepted hashes,
zero failure/fallback events, client `vehicle.prediction.disabled` +
`authoritative_snapshot_mirror`, server `vehicle.server.spawned` and
`arena.ball.spawned`, client ball `serverDriven=true` with zero
`arena.ball.soft_correct`, and `rl_regression_probe` all-true. Contexts:
`ctx-2427430f0a5e`, `ctx-9d4e5c4735bc`; issues `issue-30da01e20757`,
`issue-baec8078b934`.

### 2026-12-15 — Gate 2 downstream fixes: ball mirror, control conversion, infinite boost

Decision: (1) Under `MIMITA_RL_PHYSICS_BACKEND=rocketgpu`, a connected client is a server-authoritative snapshot mirror with no local RocketGPU solver; the server is the sole RocketGPU owner and the client ball is spawned `serverDriven` so authoritative snapshots drive timed interpolation (teleports snap instead of zipping). (2) MiMITA `VehicleInput` signs are converted once in `toSimulationControls`/`captureCarSnapshot`: throttle/reverse stay as-is and steer/pitch/yaw/roll are negated to RocketGPU's RLBot-native convention; `rl_physics::Controls` and recorded replay inputs keep their native convention unchanged. (3) `rl_physics::Simulation::setInfiniteBoost(carId, enabled, error)` patches the native `car_states.boost` field to the RocketGPU mutator `boost_max` after each step only while enabled; `va_infboost 1/0` drives that override on the authoritative server and logs `vehicle.infboost`.

Rationale and evidence: run `20261214_230719` logged 47,712 client `arena.ball.soft_correct` (102 position, 6,865 snap_divergence, 40,745 snap_reset) and at 454.18 s client local ball rested at `(0,0,0.9145)` while the server authoritative ball moved at `(0.202,-1.976,0.940)`; the client RocketGPU step overwrote every network correction on the next tick, so the first incorrect boundary was client duplicate ownership/reconciliation writing only the MiMITA entity instead of a single authoritative owner. Native ball physics and server solver output were not changed. Numeric probe `rocket_rocketgpu_regressions_v1` on generation 1262 passes all 28 mapping/directional cases (throttle, reverse, steer left/right, pitch down/up, yaw left/right, roll left/right, air roll left/right, jump, boost, handbrake), holds boost at 100.0 for 120 ticks while enabled and drains 16.65 after disable, has 0 `arena.ball.soft_correct`, 0 `vehicle.pose.server_error`, 0 ownership conflicts, and checkpoint probe remains all-true with settle `z=0.170123 m`, speed `0.00271 m/s`. Rejected alternatives: feeding snapshots into the client RocketGPU ball arena while keeping a second solver (adds rollback/authority complexity against R-RL-NET-01), negating signs inside `rl_physics::Controls` (would corrupt recorded replay/truth inputs), setting native `boost_used_per_second=0` globally (changes the accepted solver configuration and affects all cars instead of the `va_infboost` car), and smoothing/tuning native ball physics (would conceal a networking defect). Falsifiable check: `rl_regression_probe ok=true` with all directional cases, HUD boost stays 100 while `va_infboost 1` and drains after `va_infboost 0`, client journal has zero ball soft corrections/duplicate-solver errors, and all existing checkpoint/bit-exact probes stay unchanged. Context: `ctx-80b84c87298c`; issues `issue-4db74b9fc9cf`/`issue-0238d76dc3ed`; reports `.dev/rl-physics-gate1/rocketgpu-gate2-regressions-20261215_000113.json` and `rocketgpu-gate2-runtime-audit-20261215_000205.json`.

### 2026-12-15 — Gate 2 downstream integration fixes verified; native solver immutable

Decision: keep the RocketGPU solver, library SHA-256
`d924d66f...`, arena manifest `5741b495...` and physics configuration
unchanged, and fix Gate 2 defects only downstream: (1) a connected RocketGPU
client is a server-authoritative snapshot mirror with no second local solver;
server ball snapshots use timed interpolation, treat >2 m authoritative
resets as real teleports, and never write into a client solver; (2) canonical
MiMITA input signs map to native RocketGPU/RocketBot controls by negating
steer/pitch/yaw/roll at the `toSimulationControls` boundary while recorded
full-state controls stay native; (3) `Simulation::setInfiniteBoost` holds the
selected car's authoritative `car_states.boost` at `boost_max` after each step
while enabled and resumes the unchanged normal drain when disabled.
Rationale and evidence: Gate 2 run `20261214_230719` showed 47,712 client
`arena.ball.soft_correct` events (102 position, 6,865 snap_divergence,
40,745 snap_reset post-goal at 46 Hz; 40,744/40,744 post-goal snap_resets were
followed by the client solver still >1 m away), proving entity-only
reconciliation was overwritten by the second client solver; isolated worker
probes measured all native direction signs and native zero-drain boost
behavior; generation 1262 run `20261215_000113` passed the regression scenario
(0 `arena.ball.soft_correct` events, 0 pose errors, 0 ownership conflicts, all input/boost
probe cases pass); generation 1263 run `20261215_000927` replayed d01 segment
49 through production `loadFullState` and matched the headless worker truth
4719/4719 fields over 121 ticks (0 divergences). Rejected alternatives: tune
native ball/boost/steer constants to mask downstream bugs (breaks accepted
physics and bit-exact baselines), keep client prediction and patch entity
pose only (two writers; corrections never reach the solver), change recorded
control semantics (would break exact replay). Falsifiable check: the accepted
baseline stays bit-exact, the Gate 2 regression scenario passes, and the
in-game production replay equals the isolated worker truth exactly. Contexts:
`ctx-80b84c87298c`, `ctx-5ac27f7be150`; issue `issue-0238d76dc3ed`.

### 2026-12-14 — human-accepted Gate 2 baseline pinned

Decision: pin commit `93fe722d176e3d02625029604d01187dc6e363c5`, RocketGPU
revision `506bb8ab02909beedaab4cf6e510e1b59254e197`, library SHA-256
`d924d66f...`, reference arena manifest `5741b495...`, configuration hashes and
the existing bit-exact reports as the human-accepted regression baseline
(`config/reference/rocketgpu-accepted-baseline.json`,
`docs/specs/vehicles/rocketgpu-accepted-baseline.md`). Rationale/evidence:
human Gate 2 feedback states RocketGPU physics feels 1:1 with Rocket League and
asks to preserve this version (context `ctx-80b84c87298c`, run
`20261214_230719`, generation 1257). Rejected alternatives: treat post-acceptance
source as a new baseline (loses the accepted reference), or allow uncoordinated
solver tuning for reported downstream snap/controls/boost defects (violates the
accepted solver preservation and bit-exact evidence contract). Falsifiable
check: targeted exact segments remain bit-exact and the pinned identity hashes
match `config/reference/rocketgpu-accepted-baseline.json`. Issue:
`issue-0238d76dc3ed`.

### 2026-12-14 — production coordinate, render-interpolation, ownership and checkpoint contract

Decision: RocketGPU compat state uses Unreal units (100 UU/m) and a proper +90 degree Z basis rotation into MiMITA; the bridge advances `previousTransform` before every published external pose; the server rejects client-pose adoption while RocketGPU owns the chassis; production checkpoints/loads use the wrapper plus all `GetFullState` arrays; the public `rl_physics::Simulation` contract exposes step ownership, full-state save/load, state digest, checkpoints, and contact/suspension diagnostics (suspension capability explicitly false where upstream does not expose compression).

Rationale and evidence: the first runtime probe showed wrong 2-units/m scaling ejecting the car to `settle_z=8.50 m` with `on_ground=true`; after switching to 100 UU/m it rests at `0.1701 m` with `0.0027 m/s`. Layer trace run `20261214_230719` generation 1257 shows 186 moving samples with interpolation max error `3.13e-6 m`, entity/converted equality, native-to-MiMITA error `<1e-6 m`, zero server pose acceptance and zero ownership conflicts; probe reports checkpoint/fresh/reset/read-only/fallback/step-ownership/digest/full-state-load/diagnostics all true. Rejected alternatives: smoothing the rendered pose (hides the stale `previousTransform` bug and violates no-blind-smoothing), letting the client pose keep writing the server entity (two writers), and public-state checkpoints (omit wheel runtime/scratch/manifolds). Falsifiable check: the reported layer-trace interpolation error stays below `1e-5 m`, probe `ok=true`, and `vehicle.pose.accepted` stays zero during RocketGPU-owned play. Context: `issue-4db74b9fc9cf`; reports `.dev/rl-physics-gate1/rocketgpu-jitter-diagnosis-20261214_225438.json` and `-20261214_230719.json`.

## Open concerns

- RocketGPU is an unofficial RocketSim derivative; adoption needs a recorded
  upstream/usage decision.
- Official RL collision meshes are not shipped with RocketGPU or MiMITA; the
  first isolated milestone will use an authentic airborne segment with no
  world contact, then a reviewed collision-mesh source for grounded segments.
- The full `s.*` corpus is RocketGPU-native and AGPL-3.0 suite data; keep it
  external and do not copy raw recordings into distributable source.
- The first integration must not tune native MiMITA/RocketSim constants.
