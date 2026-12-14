# RocketGPU verification semantics, divergence events and reference-arena audit

# Task

- Task ID: work-ae1febebcb51
- Owner: Newton
- Summary: Implemented official full-state recording semantics in the isolated RocketGPU worker, published the stable divergence event contract and verification semantics specs, added suite/long-run/fault/geometry/v5 verification tooling, fixed reference goal-mesh origin handling, and proved exact agreement on grounded, airborne, spawn and credit-bearing recorded segments plus sampled scenarios.
- Status: Verification tooling and semantics implemented; complete 144-recording run and controls-only scoring remain; derived-mesh contact residuals documented.
- Date, time, timezone: 2026-12-14T22:50:00+00:00
- Branch: codex/creative-studio

# Requested behavior

Verify complete recording semantics (`drv`, holds, boost credit gain, `frac`, `start_dt`, mutator, boost pad state, visit order, segment calls), inspect first divergence before changes, validate reference arena geometry (slot mapping, goal origin, winding, planes, duplicates, raycast), distinguish geometry from state/input/solver arithmetic, verify grounded segment 0 and expanded behavior classes, run supported v3 suite, cross-check v5, run continuous trajectories, add fault mutations, report exact/ULP/tier/mean/p95/p99/max/raw-bit metrics with solver revision/arena hash/build generation, publish a stable divergence event contract for Chronos, and keep Atlas/Chronos unblocked without tuning constants or snapping.

# Decision record

- Problem and observed evidence: The prior worker ignored `drv`, `held`, mutator, calls, boost credits, `frac`/`start_dt`, and treated a held pre-match segment as grounded exactness; reference goal meshes also collided with RocketGPU's hardcoded 536-vertex goal table. Upstream suite semantics were verified against the published README and scorer source; residual mismatches on some grounded segments persisted after semantics were matched.
- Options considered:
  1. Guess semantics from observed diffs - rejected because upstream suite defines exact restore/input/frame/credit/scoring semantics and guessing can silently drop fields.
  2. Keep the previous held-skip and stale-control behavior - rejected because it inflated held-segment exactness and contradicted official scoring.
  3. Implement official `score.py` semantics in the isolated worker, add explicit event/report contracts, ablate geometry vs semantics, and report residuals honestly - chosen because it gives reproducible numerical evidence without tuning constants or claiming official mesh equivalence.
- Why this option: It aligns the verifier with the authoritative reference scoring rules, exposes the real remaining geometry gap, and provides Chronos/Atlas machine-readable events.
- Falsifiable check: After applying official semantics, `d01` segments 7, 35, 49 and 119 match every scored body field bit-for-bit; `d01` scaling suite, scenario samples, faults and v5 alignment are persisted; residual segments report first divergence raw bits and remain attributable to derived mesh geometry, not hidden semantics.
- Rollback: Revert worker/driver/suite/tooling changes and docs; generated `.dev` reports are disposable.

# Exact implementation changes

## `devscripts/rocketgpu_fullstate_worker.cpp`

- Added recording setup parsing: mutator allow-list fields, calls (`set_car_visit_order`, `set_boost_pad_states`, `set_respawn_slot_override`, `set_kickoff_spawn_override`), `timer_hold`.
- Per-tick official semantics: always apply recorded controls; when not `timer_hold`, set `car_states.driving_disabled` and `ball_states.constrained_2d` from `drv` via full-state byte writes; set mutator `boost_pad_frame_frac`/`frame_start_dt` from `frac`/`start_dt`; step once every tick; apply row-indexed boost credits to `car_states.boost` after the step using non-demoed live slots.

## `devscripts/rocketgpu-fullstate-verify.py`

- Full report schema: tick-0 restoration, scored/skipped held/spawn ticks, exact fields, exact body-ticks, exact segments, within 1 ULP, absolute-error tiers, mean/p50/p95/p99/max, first divergence with raw bits, ULP error, solver revision, arena hash, build generation.
- Optional `--events` JSONL stream implementing `mimita.rl.divergence.v1`.
- Scoring mirrors upstream `score.py`: held and spawn-first ticks simulated but excluded from scored denominators.

## `devscripts/rocketgpu-suite.py`

- Batch v3 recording runner with preloaded NPZ arrays, official restore/scoring semantics, per-segment results, aggregate summary, first-divergence list, absolute-error stats, arena/revision/generation metadata, `--segment-start/--segment-end/--segment-step/--max-segments` sampling.

## `devscripts/rocketgpu-fullstate-faults.py`

- Six-case fault runner: omitted state restore field, zeroed recorded controls, skipped step, 1-ULP position, swapped forward/right orientation; all detected at expected tick/field with raw bits.

## `devscripts/rocketgpu-longrun.py`

- Continuous trajectory runner starting from every Nth segment with no intermediate state restore, stopping on missing frame/held/spawn, comparing every tick.

## `devscripts/rl-arena-cmf.py`, `devscripts/rocketgpu-geometry-audit.py`, `devscripts/rocketgpu-v5-align.py`

- Reference `.cmf` exporter now adds one unused sentinel vertex when a goal-centered slot has exactly 536 vertices, avoiding RocketGPU's hardcoded official-Y table while keeping generic origin shift; manifest `5741b495…`.
- Geometry audit checks slot hashes/bounds/winding/plane duplicates/goal handling and folds raycast differences; no official equivalence claim.
- v5 alignment checks frame arrays and RLBot position alignment against v3.

## Documentation

- `docs/specs/vehicles/rocketgpu-divergence-events.md`: published `mimita.rl.divergence.v1` contract.
- `docs/specs/vehicles/rocketgpu-verification-semantics.md`: published restore/input/frame/credit/held/calls rules.
- Updated `docs/specs/gamemodes/rocket-league-mode.md` and `docs/specs/vehicles/rocketgpu-backend.md` with semantics, contracts, evidence and blockers.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `devscripts/rocketgpu_fullstate_worker.cpp` | ignored mutator/calls/drv/frame/credits/held semantics | official scoring semantics with full-state driving/constrained/credit writes | recording fidelity | revert |
| `devscripts/rocketgpu-fullstate-verify.py` | basic exact/1-ULP report | scored/skipped/tick0/event/error-tier/mm-tier/generation report | measurement and event contract | revert |
| `devscripts/rocketgpu-suite.py` | absent | batch v3 suite runner | corpus verification | delete |
| `devscripts/rocketgpu-fullstate-faults.py` | absent | 5 mutation fault runner | verifier negative control | delete |
| `devscripts/rocketgpu-longrun.py` | absent | continuous no-restore runner | long-horizon verification | delete |
| `devscripts/rl-arena-cmf.py` | raw .cmf exporter | sentinel goal-origin workaround + manifest checks | correct goal geometry handling | revert |
| `devscripts/rocketgpu-geometry-audit.py` | absent | geometry audit report | reference arena validation | delete |
| `devscripts/rocketgpu-v5-align.py` | absent | v5/v3 frame and position alignment report | v5 cross-check | delete |
| `docs/specs/vehicles/rocketgpu-divergence-events.md` | absent | stable divergence event contract | Chronos/Atlas contract | delete |
| `docs/specs/vehicles/rocketgpu-verification-semantics.md` | absent | recording semantics rules | durable contract | delete |
| `docs/specs/gamemodes/rocket-league-mode.md` | stale verifier evidence | updated requirements/evidence/status | parent spec current | revert |
| `docs/specs/vehicles/rocketgpu-backend.md` | gen1244 evidence only | current verification evidence | backend record | revert |

# Validation

- Worker built via root dev-loop as isolated cached dependency; shared whole-game build failures during the pass were in unrelated agent-modified game sources, not the worker.
- Exact scored evidence: `d01` s49 airborne 6480/6480; s7 grounded driving 6480/6480; s35 spawn 6426/6426; s119 credit/pad 6480/6480; s0 held/unscored tick-0 restoration exact.
- Residual: `d01` s15 tick 53 car1 `angvel.x` error `5.960464477539063e-07` (5 ULP), same frame as continuous run from s10; planes-only ablation keeps same tick with different field/error → derived curved-mesh contact difference.
- Scenario sample (`scn_*`, step 100): 45 candidates, 4 unscored, 41 scored, 40 exact, 439,423/447,048 exact fields (98.29%), 24,322/24,836 exact body-ticks, within-1-ULP 439,872; max errors pos 0.0331, vel 0.338, angvel 0.659, rotation 0.00968; sole failure `scn_back_spin` s30 tick1 car1 pos.z 1 ULP.
- Full `d01` recording (`rocketgpu-suite-d01-v5.json`): 480 candidates, 398 scored segments, 82 unscored (held), 357 exact segments (89.70%), 2,428,246/2,459,970 exact fields (98.71%), 134,236/136,665 exact body-ticks (98.22%), within-1-ULP 2,430,529, tick-0 restoration 25,920/25,920 fields exact, skipped held ticks 11,048, skipped spawn ticks 21; max errors pos 0.003899 BT / vel 0.2571 / angvel 0.5546 / rotation 0.008735; mean of segment means 3.0e-6; worst segment p95 0.0004005, p99 0.01497. Tiers in native BT: <=1e-6 2,434,859; <=1e-5 2,445,482; <=1e-4 2,453,592; <=1e-3 2,459,428; <=1e-2 2,459,895; >1e-2 75 (BT to mm: 1 BT = 500 mm).
- Broad v3 sample (segment index 60 per recording, 144 files/128 normal/16 controls-only skipped): 73 candidates, 7 unscored, 66 scored, 51 exact segments (77.27%), 645,928/665,298 exact fields (97.09%), 35,531/36,961 exact body-ticks, within-1-ULP 647,522, max errors pos 0.000607/vel 0.0251/angvel 0.0655/rotation 0.000719 BT; mm tiers <=0.01 mm 660,574 / <=0.1 mm 664,083 / <=1 mm 665,292 / <=10 mm 665,294 / >10 mm 4.
- Fault mutations 5/5 detected (`.dev/rl-physics-gate1/rocketgpu-faults-d01-v3.json`).
- Geometry audit issues=[]; v5 8/9 files align all 203,289 frames (`ts1_3v3_b` missing in v3); finite RLBot car positions within 0.01 UU 100%, ball outliers reported.
- Suite/scenario/long-run numerical summaries: see `.dev/rl-physics-gate1/rocketgpu-suite-d01-v5.json`, `rocketgpu-suite-scenarios-sample2-v2.json`, `rocketgpu-suite-v3-broad-sample.json`, `rocketgpu-longrun-d01-sample.json`.

# Human acceptance

- Not performed.
