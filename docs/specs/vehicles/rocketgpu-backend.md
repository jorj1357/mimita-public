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
