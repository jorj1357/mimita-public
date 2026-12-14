# Rocket League mode — canonical parent specification

**Status:** ACTIVE — parent contract for Rocket League physics, verification,
rendering, input, gameplay, networking, Lua, TAS, and cinematic export.
**Issue:** `issue-e5a086b0a441`.
**Owner:** Rocket League mode (vehicle physics, gameplay, tools, verification).
**Last reviewed:** 2026-12-14.

## Purpose

Rocket League mode is one product with a layered dependency chain:

```text
reference collision geometry + recorded full state
        -> isolated production physics (selectable backend)
        -> verification (bit-exact / ULP / absolute / discrete)
        -> solver state rendered inside MiMITA
        -> controller and KBM input
        -> playable freeplay
        -> authoritative gameplay effects
        -> multiplayer
        -> Lua vehicle controls + independent simulation instances
        -> TAS editor + timeline branching/resimulation
        -> cinematic export
```

The parent defines requirement ownership, dependencies, acceptance, and
current status. Child specifications own detailed mechanics; this document
links them rather than copying their rules. Existing issues are linked to
requirements; new issues are opened only for uncovered gaps.

Physics research and visualization/input integration may proceed in parallel
where their dependencies permit. Visualization and input work MUST NOT be
blocked on achieving 100% exactness across the entire reference dataset.

## Child specifications and reuse map

| Concern | Authoritative child spec/owner |
|---|---|
| RocketGPU pin, license, full-state worker, backend | `docs/specs/vehicles/rocketgpu-backend.md` |
| Isolated physics core and replay verification | `docs/specs/vehicles/rl-physics-gate1.md` |
| RocketGPU recording semantics and scoring rules | `docs/specs/vehicles/rocketgpu-verification-semantics.md` |
| Machine-readable divergence events | `docs/specs/vehicles/rocketgpu-divergence-events.md` |
| RocketSim parity/behavior baseline | `docs/specs/vehicles/rocketsim-parity.md` |
| Selectable RocketSim backend | `docs/specs/vehicles/rocketsim-backend-integration.md` |
| Freeplay 1:1 contract | `docs/specs/vehicles/rl-freeplay-1to1.md` |
| Physics/GLB and arena conversion | `docs/specs/vehicles/rocket-league-physics-and-glb.md` |
| RL recovery/playbook | `docs/specs/vehicles/rocket-league-recovery-plan.md` |
| Authoritative vehicle/gameplay ownership | `docs/specs/vehicles/vehicles.md`, `docs/specs/movement/movement.md`, `docs/specs/networking/contact-authority.md` |
| Detailed collision rules | `docs/architecture/collision/collision.md`, `docs/specs/networking/replicated-entity-pose.md` |
| Replay/checkpoint/TAS | `docs/specs/tas/tas.md`, `docs/specs/simulation/session-snapshot.md`, `docs/specs/dev-loop/scenario-input-recording.md` |
| Lua authoring/architecture | `docs/specs/mods/luau-scripting.md`, `docs/specs/hotreload/hotreload.md` |
| Dev-loop build/test authority | `docs/specs/dev-loop/dev-loop.md`, `docs/specs/dev-loop/agent-lanes-build-authority.md` |
| Cinematic/replay/video export | `docs/specs/replay/replay.md`, `docs/specs/creator-tools/video-editor.md` |

## Status and evidence vocabulary

- **implemented** — code exists and has current pinned evidence.
- **partial** — some implementation/evidence exists; completion criteria remain.
- **planned** — spec/issue exists; implementation has not started.
- **blocked** — a concrete external dependency or unresolved decision prevents progress.

Evidence paths use the checkout-relative path. Runtime evidence must identify
the run, executable/DLL, generation, journal, and scenario. Build evidence is
separate from runtime proof. External suite data remains under `.dev/references`.

## Requirement catalog

### R-RL-REF-01 — Reference arena collision geometry

- **Desired behavior:** The verification and production RocketGPU solver use `arena2_normalized.glb` (with `arena2.glb` as the 2x export reference) as the canonical arena source: curved/corner/goal pieces exported as 16 RocketGPU-layout collision meshes in world-space Bullet coordinates plus the four mathematical planes from `rocketgpu-official-planes.json`; exactly one visual copy and one collision surface per location (no z-fighting, no doubled floor/ceiling/wall collision).
- **Current implementation:** `arena2.glb` and `arena2_normalized.glb` exist and were checked against TheApex_Blacktop StaticMesh in Blender. `devscripts/rl-arena-cmf.py` exports 16 world-space Bullet `.cmf` slots with hashes, winding checks and plane-duplicate filtering, adding one unused sentinel vertex to goal slots 4–7 (which otherwise have exactly 536 vertices) so RocketGPU uses its generic origin path instead of overwriting Y with its hardcoded official-goal table. `devscripts/rocketgpu-geometry-audit.py` records slot/bounds/winding/duplicate/raycast audit. Derived meshes are not claimed equivalent to official RL collision meshes; raycast residuals vs `pitch.obj` remain reported.
- **Dependencies:** R-RL-REF-02, R-RL-SIM-03.
- **Acceptance criteria:** A pinned, documented collision-mesh manifest derives all 16 pieces from `arena2_normalized.glb`; per-slot bounds match RocketGPU's expected layout; normals point toward the playable interior; no triangle duplicates the plane surfaces; RocketGPU goal-origin handling is either matched intentionally or bypassed; raycast comparison against GLB + planes is within the declared tiers; only one arena copy is rendered.
- **Automated verification:** Hash/manifest check, per-slot bounds/normal/duplicate-plane audit, GLB-vs-collision raycast comparison, grounded full-state segment exactness.
- **Evidence paths:** `docs/specs/vehicles/rocket-league-physics-and-glb.md`, `docs/specs/vehicles/rl-physics-gate1.md`, `config/reference/arena2-collision-policy.json`, `config/reference/rocketgpu-official-planes.json`, `.dev/rl-physics-gate1/arena-reference-geometry.json`, `.dev/rl-physics-gate1/arena-geometry-audit.json`, `.dev/rl-physics-gate1/arena2-official-planes-raycasts.json`, `.dev/rocketgpu-collision-meshes-reference/`.
- **Current status:** **partial** — validated reference export (manifest `5741b495…`, 8020 triangles, 0 plane duplicates, audit `issues=[]`) and honest raycast differences recorded. Not blocked on an official `.cmf` dump; exactness residuals near curved meshes remain attributable to derived-vs-official geometry difference.
- **Remaining blockers:** Visual duplicate removal in game map; residual curved-mesh contact differences cannot be resolved by claiming equivalence—only by an authentic official mesh source or documented geometry delta.
- **Linked issues:** `issue-e5a086b0a441`, `issue-9a83c12db29a`, `issue-4db74b9fc9cf`.

### R-RL-REF-02 — Reference dataset integrity and indexing

- **Desired behavior:** v3 is the replay corpus; v5 is the nine-recording alignment/wheel-contact correction overlay; schemas, hashes, units, segments, body counts, controls, and behavior tags are indexed and reproducible.
- **Current implementation:** v3 (144 recordings, ~878 MB) and v5 (9 `.api.npz` files, ~55 MB) were inspected; field mapping, units, multi-schema variants, and full-state `s.*` arrays were identified. Index/report is in `.dev` work.
- **Dependencies:** none.
- **Acceptance criteria:** Every recording and segment has a stable identity, schema, behavior tags, and split; v5 overlay is applied only to matching v3 rows; no recording is silently skipped.
- **Automated verification:** Deterministic index regeneration from NPZ metadata; schema-variant checks; hash verification.
- **Evidence paths:** `.dev/references/rocketgpu/fullstate-suite-v3`, `.dev/references/rocketgpu/fullstate-suite-v5`, `docs/specs/vehicles/rocketgpu-backend.md`.
- **Current status:** **partial** — decoded and verified for selected recordings; full 144-recording manifest/index not yet persisted.
- **Remaining blockers:** Full manifest hash verification and durable index artifact.
- **Linked issues:** `issue-e5a086b0a441`, `issue-9a83c12db29a`.

### R-RL-LIC-01 — Upstream attribution, license, and distribution gate

- **Desired behavior:** RocketGPU remains pinned at `506bb8ab02909beedaab4cf6e510e1b59254e197`; MIT LICENSE and NOTICE attribution are preserved and upstream usage concerns are recorded before public distribution.
- **Current implementation:** `config/reference/rocketgpu-upstream.json` records pin, license/notice hashes, attribution, and unofficial-derivative concern; dependency cache identity includes hashes. Full-state suite data stays external under `.dev/references`.
- **Dependencies:** R-RL-REF-02.
- **Acceptance criteria:** Build metadata proves revision/source/license/notice identity; release review records how RocketGPU attribution and AGPL suite-data separation are handled; no upstream recordings or scorer are redistributed without review.
- **Automated verification:** Dependency cache identity check; LICENSE/NOTICE hash check; release checklist review.
- **Evidence paths:** `config/reference/rocketgpu-upstream.json`, `docs/specs/vehicles/rocketgpu-backend.md`, `C:\mimita-reference\rocketgpu\LICENSE`, `C:\mimita-reference\rocketgpu\NOTICE`.
- **Current status:** **partial** — technical pin/attribution implemented; public-distribution decision still needs review.
- **Remaining blockers:** Legal/release review of RocketGPU MIT usage and AGPL suite-data boundary.
- **Linked issues:** `issue-e5a086b0a441`.

### R-RL-BUILD-01 — Isolated cached builds and zero unrelated rebuilds

- **Desired behavior:** RocketGPU CPU, isolated physics core, and worker build through the root dev-loop only; dependencies are cached by source/toolchain identity; edits to data, Lua, or TAS do not recompile engine TUs; no second worker/compiler path exists.
- **Current implementation:** `devscripts/rocketgpu_dependency.py`, `devscripts/rl_physics_target.py`, and `devscripts/game_build_worker.py` build/cache the archive and worker; generation 1244 showed zero game TU rebuild and library cache hit.
- **Dependencies:** R-RL-LIC-01.
- **Acceptance criteria:** Repeat build with unchanged inputs compiles nothing; data/Lua/TAS-only edits compile zero C++ TUs; unrelated game edit does not invalidate RocketGPU/core cache; build postmortem records cache identities.
- **Automated verification:** Focused cache tests, build postmortem inspection, `changed_sources` and dependency cache assertions.
- **Evidence paths:** `devscripts/rocketgpu_dependency.py`, `devscripts/rl_physics_target.py`, `devscripts/quality/test_rl_physics_target.py`, `build/dependencies/rocketgpu/`, `docs/changelog/2026-12-14/20261214_1945-rocketgpu-first-milestone.md`.
- **Current status:** **partial** — RocketGPU dependency and isolated worker cache proven; Lua/TAS changes are not implemented yet.
- **Remaining blockers:** Add cache/build regression coverage for future Lua/TAS data edits.
- **Linked issues:** `issue-9b0d1593fdd1`, `issue-1d8c82e7b1ee`, `issue-e5a086b0a441`.

### R-RL-SIM-01 — Selectable RocketGPU authoritative backend

- **Desired behavior:** `MIMITA_RL_PHYSICS_BACKEND` (or reviewed equivalent) selects `mimita`, `rocketsim`, or `rocketgpu`; each RL car/ball has exactly one authoritative backend per tick; selection and identity are recorded.
- **Current implementation:** Isolated RocketGPU CPU library and full-state worker exist; game selection still supports MiMITA and RocketSim only.
- **Dependencies:** R-RL-REF-01, R-RL-SIM-02, R-RL-BUILD-01.
- **Acceptance criteria:** Selecting RocketGPU creates/owns its arena, steps at 120 Hz, mirrors native state into MiMITA entities, suppresses MiMITA/RocketSim integration for owned entities, and emits backend/ownership events; switching occurs only at a complete checkpoint boundary.
- **Automated verification:** Backend selection/ownership scenario, duplicate-owner event negation, pinned runs for each backend.
- **Evidence paths:** `docs/specs/vehicles/rocketsim-backend-integration.md`, `docs/specs/vehicles/rocketgpu-backend.md`, `src/vehicles/vehicle-system.cpp` (ownership path).
- **Current status:** **planned** — isolated worker only; game adapter not implemented.
- **Remaining blockers:** Need native RocketGPU game bridge, collision source, state mapping, and backend lifecycle integration.
- **Linked issues:** `issue-e5a086b0a441`, `issue-9a83c12db29a`, `issue-76c1a6c2ff82`.

### R-RL-SIM-02 — Exclusive vehicle/ball ownership and preserved baselines

- **Desired behavior:** When RocketGPU is selected, MiMITA and RocketSim do not integrate, correct, or snap the same RL car/ball; MiMITA and RocketSim remain independently selectable comparison baselines.
- **Current implementation:** MiMITA and RocketSim backends coexist; RocketGPU isolate uses native full-state stepping only.
- **Dependencies:** R-RL-SIM-01.
- **Acceptance criteria:** Per-tick ownership events show one writer for each car/ball and zero duplicate owners; disabling RocketGPU restores baseline selection without state leakage; comparison runs remain possible.
- **Automated verification:** Ownership/duplicate-owner fault tests, per-backend replay/scenario runs, state transition checkpoints.
- **Evidence paths:** `docs/specs/vehicles/rocketsim-backend-integration.md`, `docs/specs/vehicles/rocketgpu-backend.md`.
- **Current status:** **partial** — existing baselines preserved; RocketGPU game ownership not wired.
- **Remaining blockers:** R-RL-SIM-01 adapter.
- **Linked issues:** `issue-e5a086b0a441`, `issue-9a83c12db29a`.

### R-RL-SIM-03 — Native full-state restoration and checkpoints

- **Desired behavior:** Restore/checkpoint every required RocketGPU hidden field (bodies, broadphase, manifolds, timers, solver scratch, wheel runtime, pads, env state) in native solver format without lossy unit conversion; tick-0 state is exact.
- **Current implementation:** Isolated worker calls `Arena::SetFullState` with all `s.*` fields for a segment; `d01` segment 49 proves tick-0 exact and 6534/6534 exact checks over 120 ticks. Game native checkpoints are not yet exposed.
- **Dependencies:** R-RL-REF-02, R-RL-BUILD-01.
- **Acceptance criteria:** Tick-0 restoration exact for all supplied native fields; checkpoint restored into a fresh process is bit-identical every tick; unsupported fields are explicit errors, never dropped.
- **Automated verification:** Tick-0 exact check, fresh-process checkpoint round-trip, fault mutation of missing fields, native save/restore tests.
- **Evidence paths:** `devscripts/rocketgpu_fullstate_worker.cpp`, `devscripts/rocketgpu-fullstate-verify.py`, `.dev/rl-physics-gate1/rocketgpu-d01-s49-soccar-bit-exact.json`, `docs/specs/simulation/session-snapshot.md`.
- **Current status:** **partial** — isolated worker full-state restore proven; game/Lua/TAS checkpoints not implemented.
- **Remaining blockers:** Native game-level checkpoint API and persistence format.
- **Linked issues:** `issue-e5a086b0a441`, `issue-9a83c12db29a`.

### R-RL-SIM-04 — 120 Hz physics independent of rendering/network rate

- **Desired behavior:** RL physics steps at 120 Hz independently of render frame rate and existing network update frequency; one recorded tick maps to one physics step; TAS/checkpoints preserve the tick domain.
- **Current implementation:** Isolated RocketGPU arena is created at 120 Hz and steps once per recorded tick; MiMITA world fixed tick remains 60 Hz with existing vehicle substeps.
- **Dependencies:** R-RL-SIM-01.
- **Acceptance criteria:** Pinned runs at different render FPS produce identical tick-indexed physics trajectories; network snapshot cadence does not alter physics; slow-motion/pause changes only playback, not simulation results.
- **Automated verification:** Cross-frame-rate replay comparison, slow-motion/pause replay, tick-count/state-hash assertions.
- **Evidence paths:** `docs/specs/vehicles/rocketgpu-backend.md`, `docs/specs/tas/tas.md`, `docs/specs/simulation/time-and-ordering.md`.
- **Current status:** **partial** — isolated worker 120 Hz proven; game/rendering/TAS integration pending.
- **Remaining blockers:** R-RL-SIM-01, R-RL-TAS-01.
- **Linked issues:** `issue-e5a086b0a441`, `issue-f7be57b463a0`.

### R-RL-VER-01 — Measurement tiers, no snapping, and first-divergence reporting

- **Desired behavior:** Compare every tick against recorded truth without snapping; report bit-exact, 1 ULP, 0.01 mm, 0.1 mm, 1 mm, and 1 cm tiers, absolute errors, discrete state mismatches, and first divergent tick/body/field with raw bits.
- **Current implementation:** `rocketgpu-fullstate-verify.py` reports tick-0 restoration, scored/skipped held/spawn ticks, exact fields/body-ticks/segments, within 1 ULP, absolute-error tiers, mean/p50/p95/p99/max, first divergence with raw bits, solver revision, arena hash and build generation, and optionally emits the stable `mimita.rl.divergence.v1` JSONL stream. Verification semantics match upstream `score.py`: recorded controls always set, `drv` via `driving_disabled`/`constrained_2d`, `timer_hold`, per-tick `frac`/`start_dt`, row-index credits, held/spawn unscored. Discrete per-tick truth is unavailable and declared explicitly.
- **Dependencies:** R-RL-REF-02, R-RL-SIM-03.
- **Acceptance criteria:** Every verification report contains tier counts/denominators, first divergence, discrete mismatch list, and no per-tick truth writeback; 1-ULP failures catch single-bit differences.
- **Automated verification:** Unit tests for exact/1-ULP/orientation/no-snap; fault mutations 5/5 detected (`omit_state_restore`, `zero_recorded_controls`, `skip_step`, `one_ulp`, `swap_orientation`); event-contract schema.
- **Evidence paths:** `devscripts/rocketgpu-fullstate-verify.py`, `devscripts/rocketgpu-fullstate-faults.py`, `docs/specs/vehicles/rocketgpu-divergence-events.md`, `docs/specs/vehicles/rocketgpu-verification-semantics.md`, `.dev/rl-physics-gate1/rocketgpu-faults-d01-v2.json`, `.dev/rl-physics-gate1/events-d01-s15.jsonl`.
- **Current status:** **implemented** for isolated verifier with published event contract; game/Lua/TAS consumers not connected yet.
- **Remaining blockers:** Wire divergence events into production/Chronos; no per-tick discrete truth in v3.
- **Linked issues:** `issue-e5a086b0a441`, `issue-9a83c12db29a`.

### R-RL-VER-02 — Grounded full-state exactness

- **Desired behavior:** Grounded and contact-heavy recorded segments pass bit-exact full-state replay through the production RocketGPU solver with no trajectory snapping.
- **Current implementation:** With official recording semantics in the isolated worker: airborne `d01` segment 49 exact 6480/6480 scored checks; grounded driving segment 7 exact 6480/6480; spawn segment 35 exact 6426/6426 scored; grounded segment 119 exact 6480/6480 after row-index credit semantics; d01 segment 0 is a held (unscored) segment tick-0 exact. Residual `d01` segment 15 first diverges tick 53 `car1 angvel.x` (error `5.96e-7`, 5 ULP) at the same frame as a continuous run from segment 10; planes-only ablation moves the first divergence but keeps it at the same tick, consistent with derived curved-mesh geometry difference rather than missing input semantics.
- **Dependencies:** R-RL-REF-01, R-RL-SIM-03, R-RL-VER-01.
- **Acceptance criteria:** At least the selected grounded segments and then all grounded v3 segments match bit-for-bit on every body-tick; any mismatch has a pinned first-divergence report and no hidden-state omission.
- **Automated verification:** Full-state grounded segment runner; suite runner; continuous long-run runner; fault mutations.
- **Evidence paths:** `.dev/rl-physics-gate1/rocketgpu-d01-s7-semantics.json`, `.dev/rl-physics-gate1/rocketgpu-d01-s35-semantics.json`, `.dev/rl-physics-gate1/rocketgpu-d01-s119-dummymesh.json`, `.dev/rl-physics-gate1/rocketgpu-d01-s15-reference-mesh.json`, `.dev/rl-physics-gate1/arena-reference-geometry.json`, `.dev/rl-physics-gate1/arena-geometry-audit.json`, `docs/specs/vehicles/rocketgpu-verification-semantics.md`.
- **Current status:** **partial** — selected grounded/airborne segments exact; residual curved-mesh contact differences remain and are reported.
- **Remaining blockers:** Authentic official collision geometry or documented geometry delta for curved/goal surfaces; cannot claim official equivalence from derived mesh similarity.
- **Linked issues:** `issue-e5a086b0a441`, `issue-9a83c12db29a`, `issue-9fcd3d35c0bc`.

### R-RL-VER-03 — Expanded RocketGPU full-suite verification

- **Desired behavior:** Run the independent full-state suite (v3 corpus with v5 alignment overlay) through the isolated production RocketGPU worker and report exact/ULP/absolute/discrete rates by split and recording.
- **Current implementation:** `rocketgpu-suite.py` runs v3 recordings with official scoring/restore semantics; `rocketgpu-longrun.py` runs continuous trajectories without state restore; `rocketgpu-v5-align.py` cross-checks v5. Full `d01` recording: 480 candidates, 398 scored, 82 held/unscored, 357 exact segments (89.70%), 2,428,246/2,459,970 exact fields (98.71%), 134,236/136,665 exact body-ticks (98.22%), within-1-ULP 2,430,529, tick-0 restoration 25,920/25,920 fields exact, skipped held 11,048 ticks / spawn 21 ticks, max errors pos 0.003899/vel 0.2571/angvel 0.5546/rotation 0.008735 BT; worst segment p95 0.0004005, p99 0.01497. Scenario sample (`scn_*`, step 100): 45 candidates, 4 unscored, 41 scored, 40 exact segments, 439,423/447,048 exact checks (98.29%), 24,322/24,836 exact body-ticks, within-1-ULP 439,872, max errors pos 0.0331/vel 0.338/angvel 0.659/rotation 0.00968; sole failure `scn_back_spin` seg 30 tick 1 `car1 pos.z` 1 ULP. Broad v3 sample (one segment index 60 per recording; 128 normal/16 controls-only skipped): 73 candidates, 7 unscored, 66 scored, 51 exact segments (77.3%), 645,928/665,298 exact fields (97.09%), 35,531/36,961 exact body-ticks, within-1-ULP 647,522, mm tiers <=0.01 mm 660,574 / <=0.1 mm 664,083 / <=1 mm 665,292 / <=10 mm 665,294 / >10 mm 4, max errors pos 0.000607/vel 0.0251/angvel 0.0655/rotation 0.000719 BT. v5 alignment report: 8/9 files align all 203,289 frames to v3; `ts1_3v3_b` is missing from v3; finite RLBot car positions within 0.01 UU of v3 truth 100%, ball outliers reported separately. Continuous sample: 3 no-restore runs (5,334 scored ticks, 16,002 body-ticks), 1 exact run; other two first diverge at contact events already seen in segment verification (tick 340 ball 1 ULP; tick 653 car1 angvel.x 5 ULP).
- **Dependencies:** R-RL-REF-01, R-RL-REF-02, R-RL-VER-02.
- **Acceptance criteria:** Full v3 suite report with raw numerators/denominators, per-split and per-recording outcomes, v5 tick-alignment checks, first divergence lists, and zero unsupported mappings without declaration.
- **Automated verification:** Batch worker run, deterministic report regeneration, hash-pinned inputs.
- **Evidence paths:** `.dev/references/rocketgpu/fullstate-suite-v3`, `.dev/references/rocketgpu/fullstate-suite-v5`, `.dev/rl-physics-gate1/rocketgpu-suite-d01-v5.json`, `.dev/rl-physics-gate1/rocketgpu-suite-scenarios-sample2-v2.json`, `.dev/rl-physics-gate1/rocketgpu-suite-v3-broad-sample.json`, `.dev/rl-physics-gate1/rocketgpu-v5-alignment.json`, `.dev/rl-physics-gate1/rocketgpu-longrun-d01-sample.json`.
- **Current status:** **partial** — full d01 recording complete (398 scored, 357 exact, 98.71% exact fields, tick-0 restoration 100%), scenario and broad v3 samples plus 3 continuous long runs done; full 144-recording corpus and controls-only scoring pending due per-segment worker process cost.
- **Remaining blockers:** Derived-mesh contact residuals; complete 144-recording run; controls-only recordings (`uneven/pads/tick1`) need separate scorer path not yet implemented.
- **Linked issues:** `issue-e5a086b0a441`, `issue-9a83c12db29a`.

### R-RL-VER-04 — Deterministic checkpoints, regressions, and fault mutations

- **Desired behavior:** Every verified behavior has deterministic checkpoint restore, no-snap verification, regression coverage, and fault mutations that make the verifier fail at the expected first tick/field.
- **Current implementation:** RocketGPU fault suite `rocketgpu-fullstate-faults.py` detects all 5 mutations (omitted state field, zeroed controls, skipped step, 1-ULP position, swapped orientation) at expected ticks/fields with raw bits. Existing RL physics verifier unit tests still pass. Game/Lua/TAS checkpoints remain absent.
- **Dependencies:** R-RL-VER-01, R-RL-SIM-03.
- **Acceptance criteria:** Restore-to-fresh-instance is bit-identical; five targeted faults per behavior are caught; regressions are append-only and linked to failing evidence.
- **Automated verification:** Fault-injection runs, checkpoint round-trip, regression suite, mutation report.
- **Evidence paths:** `devscripts/rocketgpu-fullstate-faults.py`, `devscripts/rl-fullstate-faults.py`, `devscripts/quality/test_rl_physics_verify.py`, `.dev/rl-physics-gate1/rocketgpu-faults-d01-v2.json`, `docs/regressions/README.md`.
- **Current status:** **partial** — isolated RocketGPU fault suite 5/5 detected; game checkpoint round-trip pending.
- **Remaining blockers:** R-RL-SIM-03 game checkpoint API; expand fault suite across behavior classes after mesh convergence.
- **Linked issues:** `issue-e5a086b0a441`, `issue-9a83c12db29a`.

### R-RL-MAP-01 — Visual arena, collision split, and duplicate-surface prevention

- **Desired behavior:** `arena2_normalized.glb` remains visual geometry; collision uses curved ramps/corners/goal meshes plus official mathematical planes; Cube.008–Cube.011 remain visual-only; map configs do not add duplicate floor/ceiling/wall collision.
- **Current implementation:** Normalized GLB, official-plane JSON, collision policy, GLB node exclusion/mesh binary generation, and duplicate audit exist; worker uses curved nodes 0–15 + planes in the isolated experiment.
- **Dependencies:** R-RL-REF-01, R-RL-BUILD-01.
- **Acceptance criteria:** Visual importer still shows full arena; collision inventory has exactly one floor/ceiling/side-wall source; authored blocks are disabled where the GLB/planes supply surfaces; raycast comparison meets declared geometry thresholds.
- **Automated verification:** `rl-arena-normalize.py`, `rl-arena-mesh.py`, `rl-arena-compare.py`, `rl-arena-audit.py`, `rl-arena-raycast-check.py`.
- **Evidence paths:** `assets/maps/rl/arena2_normalized.glb`, `config/reference/rocketgpu-official-planes.json`, `config/reference/arena2-collision-policy.json`, `.dev/rl-physics-gate1/arena2-*.json`.
- **Current status:** **partial** — isolated worker/audit implemented; game map loader still uses existing `rl_arena` configuration.
- **Remaining blockers:** Wire reviewed arena policy into MiMITA map config without duplicate blocks; resolve official mesh source.
- **Linked issues:** `issue-e5a086b0a441`, `issue-00edfecda488`, `issue-bb52a3604035`.

### R-RL-VIS-01 — Render the running production solver inside MiMITA

- **Desired behavior:** The visible MiMITA game renders the authoritative RocketGPU-owned car/ball state and arena visuals at render rate, with presentation interpolation from 120 Hz physics and camera/effects decoupled from physics writes.
- **Current implementation:** Existing MiMITA/RocketSim vehicle rendering, vehicle camera, arena visuals, and `arena2_normalized` visual asset exist; RocketGPU backend is not yet rendered through MiMITA.
- **Dependencies:** R-RL-SIM-01, R-RL-MAP-01.
- **Acceptance criteria:** Visible freeplay shows RocketGPU-driven car/ball motion with no renderer-owned correction or duplicate physics; camera and visual pose follow the authoritative state; render FPS does not change physics.
- **Automated verification:** Visible run pinned to backend, state/tick identity, render-state comparison against solver state, no-snap/no-duplicate-owner events.
- **Evidence paths:** `src/vehicles/vehicle-render.cpp`, `src/camera.cpp`, `config/cameras/vehicle-camera.json`, `docs/specs/vehicles/rocket-league-physics-and-glb.md`.
- **Current status:** **planned** — can proceed after adapter; does not need full-dataset exactness.
- **Remaining blockers:** R-RL-SIM-01 game bridge; map/arena integration.
- **Linked issues:** `issue-e5a086b0a441`, `issue-00edfecda488`, `issue-bb52a3604035`.

### R-RL-IN-01 — Controller and KBM input to the shared vehicle controls

- **Design/behavior:** Controller and keyboard/mouse input map to the canonical RL throttle/steer/pitch/yaw/roll/jump/boost/handbrake controls, dead zones, bindings, and local-driver ownership.
- **Current implementation:** Existing configurable controller/KBM vehicle input and bindings exist in MiMITA (`VehicleInput` path); they are not yet routed/tested through RocketGPU backend.
- **Dependencies:** R-RL-SIM-01.
- **Acceptance criteria:** Both input sources produce identical semantic control values for the same user intent; dead zones/powerslide/air roll bindings work; no device-specific physics branch exists.
- **Automated verification:** Input-to-control trace tests, controller and KBM replay runs, dead-zone control tests.
- **Evidence paths:** `src/input/`, `src/vehicles/vehicle-commands.cpp`, `docs/specs/vehicles/rocketsim-parity.md`, `docs/specs/input/input-router.md`.
- **Current status:** **partial** — input surface exists; new backend integration pending.
- **Remaining blockers:** R-RL-SIM-01; verify bindings on visible play session.
- **Linked issues:** `issue-326334491b04`, `issue-dbff2cfc9a6c`, `issue-e5a086b0a441`.

### R-RL-PLAY-01 — Playable Rocket League freeplay

- **Desired behavior:** A human can launch `rl_arena` freeplay, select the production solver, drive/jump/boost/air-roll/hit the ball, and accept handling without manual correction layers.
- **Current implementation:** MiMITA/RocketSim freeplay paths and arenas exist; RocketGPU backend is not selectable in-game yet. Isolated full-state replay has one exact airborne segment.
- **Dependencies:** R-RL-SIM-01, R-RL-VIS-01, R-RL-IN-01, R-RL-REF-01.
- **Acceptance criteria:** Visible freeplay with RocketGPU authoritative and exclusive; controls, camera, arena, ball, boost, jump/flip, landing/contact, and rest behavior are usable; pinned human run accepted; automated scenarios cover the same route after acceptance.
- **Automated verification:** Pinned freeplay scenarios, state/ownership events, runtime journal, and human acceptance record.
- **Evidence paths:** `docs/specs/vehicles/rl-freeplay-1to1.md`, `devscripts/scenarios/suites/rl_gold_baseline_v1.json`, `devscripts/scenarios/rocket_landing_rear_wheels_v1.json`.
- **Current status:** **planned** — second milestone; not playable on RocketGPU yet.
- **Remaining blockers:** R-RL-SIM-01, R-RL-VIS-01, R-RL-IN-01, R-RL-REF-01.
- **Linked issues:** `issue-e5a086b0a441`, `issue-9a83c12db29a`, `issue-52c98d955e08`, `issue-9fcd3d35c0bc`.

### R-RL-GAME-01 — Authoritative gameplay effects

- **Desired behavior:** Goals, ball touch/hit, boost pads, demos/respawns, car-car contacts, scoring, and match state are owned by one authoritative RocketGPU-backed gameplay path and emitted as canonical events.
- **Current implementation:** Existing MiMITA gameplay/effect owners and events exist; RocketGPU adapter does not yet feed authoritative effects or scoring.
- **Dependencies:** R-RL-SIM-01, R-RL-PLAY-01.
- **Acceptance criteria:** Every authoritative effect is derived from one solver state and observed in the canonical journal; no duplicate contact/scoring owner; discrete outcomes match recorded truth where applicable.
- **Automated verification:** Scenario assertions for goals/touches/pads/demos; discrete state comparison; duplicate-event rejection.
- **Evidence paths:** `src/gamemode/arena-ball.cpp`, `docs/specs/gamemodes/vehicle-arena.md`, `docs/specs/networking/contact-authority.md`, `docs/specs/debug-logging/debug-logging.md`.
- **Current status:** **planned** — existing effects remain on existing backends.
- **Remaining blockers:** R-RL-SIM-01; map/arena and event integration.
- **Linked issues:** `issue-e5a086b0a441`, `issue-2beb0d13af90`, `issue-9a83c12db29a`.

### R-RL-NET-01 — Multiplayer authority and replication

- **Desired behavior:** Server is the sole authoritative RocketGPU simulation owner; clients receive/render snapshots and may predict only through one explicitly defined owner; no client correction writes the authoritative solver.
- **Current implementation:** Existing server/client vehicle/ball networking, contact authority, interpolation and snapshot path exist for MiMITA/RocketSim; RocketGPU multiplayer is not implemented.
- **Dependencies:** R-RL-SIM-01, R-RL-GAME-01, R-RL-PLAY-01.
- **Acceptance criteria:** One server simulation per match; replicated states match server tick history; client prediction/reconciliation is bounded and does not duplicate solver; disconnect/rejoin leaves no orphan state.
- **Automated verification:** Multi-client isolated runs, server/client journal correlation, duplicate-owner/snapshot checks, deterministic replay hashes.
- **Evidence paths:** `docs/specs/networking/networking.md`, `docs/specs/networking/contact-authority.md`, `docs/specs/networking/replicated-entity-pose.md`, `docs/operations/multi-client-dev-testing.md`.
- **Current status:** **planned**.
- **Remaining blockers:** R-RL-SIM-01, R-RL-GAME-01.
- **Linked issues:** `issue-e5a086b0a441`, `issue-9a83c12db29a`, `issue-2beb0d13af90`.

### R-RL-LUA-01 — Lua vehicle controls, state, checkpoints, and simulation instances

- **Desired behavior:** Luau scripts can read authoritative vehicle/ball simulation state, submit controls through the shared command surface, create/restore checkpoints, and run independent simulation instances without owning a duplicate solver.
- **Current implementation:** Luau script host and capability manifest exist for gameplay/content; no RocketGPU/Lua simulation-state/checkpoint/instance API yet. Detailed architecture is tracked by the Lua-first issue.
- **Dependencies:** R-RL-SIM-01, R-RL-SIM-03, R-RL-VER-04.
- **Acceptance criteria:** Lua API exposes typed state/controls/checkpoint/instance handles; invalid/stale handles fail loudly; scripted controls produce the same results as direct runtime controls; independent instances cannot mutate shared state implicitly.
- **Automated verification:** Luau API capability/coverage check, deterministic control/replay tests, checkpoint round-trip and instance-isolation tests.
- **Evidence paths:** `src/luau/luau-script-host.cpp`, `config/luau/capabilities.json`, `docs/specs/mods/luau-scripting.md`, `docs/specs/hotreload/hotreload.md`.
- **Current status:** **planned**.
- **Remaining blockers:** R-RL-SIM-01, R-RL-SIM-03; capability design and live-editing path.
- **Linked issues:** `issue-495b31431059`, `issue-e5a086b0a441`.

### R-RL-INST-01 — Independent simulation instances

- **Desired behavior:** Callers can create isolated RocketGPU simulation instances from a native checkpoint, step them independently, and compare outcomes without changing the main game/world simulation.
- **Current implementation:** RocketGPU native `BatchSim`/Arena instances are usable in isolated worker experiments; no Lua/game/TAS-facing instance manager.
- **Dependencies:** R-RL-SIM-03, R-RL-LUA-01.
- **Acceptance criteria:** Fresh instance restored from a checkpoint matches main simulation bit-exactly for N ticks; stepping/faulting an instance does not mutate another instance or live game state; instance lifecycle is bounded/cleaned up.
- **Automated verification:** Multi-instance checkpoint/step isolation tests, deterministic hashes, lifecycle cleanup tests.
- **Evidence paths:** `include/rocketgpu/rocketgpu.h`, `devscripts/rocketgpu_fullstate_worker.cpp`, `docs/specs/simulation/session-snapshot.md`.
- **Current status:** **planned** — isolated worker has single-instance stepping only.
- **Remaining blockers:** R-RL-SIM-03, R-RL-LUA-01; instance/checkpoint ABI.
- **Linked issues:** `issue-e5a086b0a441`, `issue-495b31431059`.

### R-RL-TAS-01 — TAS input editing, timeline branching, and resimulation

- **Desired behavior:** TAS records exact 120 Hz inputs, pauses/steps/resets to checkpoints, edits a single tick, and branches/resimulates descendants deterministically while preserving the parent timeline; existing journals/events are reused.
- **Current implementation:** `docs/specs/tas/tas.md` and scenario/checkpoint specs define the direction; existing TAS/checkpoint code is not wired to RocketGPU. No dedicated TAS implementation issue found in the inspected issue set.
- **Dependencies:** R-RL-SIM-03, R-RL-SIM-04, R-RL-LUA-01, R-RL-INST-01, R-RL-VER-04.
- **Acceptance criteria:** One tick edit changes only descendants of that tick; same checkpoint/input branch reproduces bit-exact states; reset/checkpoint restore is deterministic; render FPS/wall-clock speed does not change results; no separate journal.
- **Automated verification:** Branch-isolation replay, checkpoint restore, input-edit first-divergence tests, pause/slow-motion invariants.
- **Evidence paths:** `docs/specs/tas/tas.md`, `docs/specs/simulation/session-snapshot.md`, `docs/specs/dev-loop/scenario-input-recording.md`.
- **Current status:** **planned**.
- **Remaining blockers:** R-RL-SIM-03/04, Lua/instance API; create dedicated TAS child issue during implementation triage.
- **Linked issues:** `issue-e5a086b0a441`, `issue-495b31431059` (no dedicated TAS issue yet).

### R-RL-CINE-01 — Cinematic export of solver trajectories

- **Desired behavior:** Export recorded/checkpointed RocketGPU trajectories and camera/visual metadata for cinematic/replay renderers without altering physics or requiring real-time rendering.
- **Current implementation:** Existing replay/video editor/replay specs and render assets exist; no RocketGPU trajectory export pipeline.
- **Dependencies:** R-RL-VIS-01, R-RL-TAS-01, R-RL-LUA-01.
- **Acceptance criteria:** Export is deterministic from pinned state/inputs/build; rendered camera path consumes trajectory read-only; re-import does not mutate simulation state; output metadata includes tick/generation/hash identity.
- **Automated verification:** Export/reimport hash check, no-state-mutation test, render sample/visual proof.
- **Evidence paths:** `docs/specs/replay/replay.md`, `docs/specs/creator-tools/video-editor.md`, `docs/specs/dev-loop/scenario-input-recording.md`.
- **Current status:** **planned**.
- **Remaining blockers:** R-RL-VIS-01, R-RL-TAS-01; export schema/format.
- **Linked issues:** `issue-e5a086b0a441`, `issue-89efbbc86535`, `issue-00edfecda488`.

### R-RL-PERF-01 — 240 FPS / 60 Hz performance and diagnostics

- **Desired behavior:** RocketGPU integration preserves the established render/server budgets and emits bounded canonical diagnostics for physics/ownership/tick health.
- **Current implementation:** Existing MiMITA performance gates, structured logging, bounded trace support, and vehicle diagnostics exist; RocketGPU performance/events are not measured in-game.
- **Dependencies:** R-RL-SIM-01, R-RL-VIS-01, R-RL-IN-01.
- **Acceptance criteria:** Matched pinned runs record frame/tick budgets, CPU/RAM, backend identity, and no regression against the declared baseline; diagnostics are rate-limited and owner-produced.
- **Automated verification:** Pinned benchmark runs, journal event checks, performance issue evidence.
- **Evidence paths:** `docs/specs/dev-loop/build-performance-budget.md`, `docs/specs/debug-logging/debug-logging.md`, `issue-80aeccab948a`, `issue-e69d9b2c3837`.
- **Current status:** **partial** — existing gates exist; RocketGPU integration measured only in isolated worker.
- **Remaining blockers:** R-RL-SIM-01 and visible backend run.
- **Linked issues:** `issue-80aeccab948a`, `issue-6ca30bce98b9`, `issue-e69d9b2c3837`, `issue-f7be57b463a0`, `issue-7228e75c9652`.

## Interactive Rocket League Physics Laboratory

**Issue:** `issue-4db74b9fc9cf` (lab capability), parent `issue-e5a086b0a441`.

The laboratory makes the existing RocketGPU verification system watchable,
inspectable and playable inside MiMITA. It is the shared in-game surface for
verification, freeplay, TAS and Lua NPCs, and uses **one authoritative
production physics solver** for all of them. Recording data, timelines,
bindings, map geometry and Lua behavior are data; they never add a second
physics owner or duplicate a TAS/video system.

### First playable milestone (feature-first, not gated on full-suite exactness)

1. Open MiMITA.
2. Select **RocketGPU Physics Lab**.
3. Load `d01_1v1_rain_mirror` segment 49.
4. Watch the simulation.
5. Pause at a selected tick.
6. Connect controller.
7. Press **Take Control**.
8. Continue driving the car.

This milestone MUST be pursued without waiting for 100% exactness across the
entire reference dataset. Physics research/verification proceeds in parallel.

### Laboratory requirements

| ID | Requirement | Depends on | Linked issues |
|---|---|---|---|
| `R-RL-LAB-01` | Load an authentic full-state recording in-game (segment, bodies, controls, state fields, frame index, hashes). | `R-RL-REF-02`, `R-RL-SIM-03` | `issue-4db74b9fc9cf`, `issue-e5a086b0a441` |
| `R-RL-LAB-02` | Run the production solver at 120 Hz independently of render/network rate. | `R-RL-SIM-01`, `R-RL-SIM-04` | `issue-4db74b9fc9cf`, `issue-f7be57b463a0` |
| `R-RL-LAB-03` | Render simulated cars and ball from authoritative solver state with presentation interpolation only. | `R-RL-VIS-01`, `R-RL-SIM-01` | `issue-4db74b9fc9cf`, `issue-00edfecda488` |
| `R-RL-LAB-04` | Render recorded truth as optional ghost models with no collision and no physics involvement. | `R-RL-LAB-01`, `R-RL-LAB-03`, `R-RL-VER-01` | `issue-4db74b9fc9cf` |
| `R-RL-LAB-05` | Compare expected and actual state every tick using the existing verification tiers (exact/ULP/absolute/discrete). | `R-RL-VER-01`, `R-RL-LAB-02` | `issue-4db74b9fc9cf`, `issue-e5a086b0a441` |
| `R-RL-LAB-06` | Display divergence notifications with tick, entity, field, expected and actual value. | `R-RL-LAB-05` | `issue-4db74b9fc9cf` |
| `R-RL-LAB-07` | Support automatic pause on first divergence, with an explicit toggle and state retained. | `R-RL-LAB-05`, `R-RL-LAB-08` | `issue-4db74b9fc9cf` |
| `R-RL-LAB-08` | Support pause, resume, single-step and rewind to a checkpoint/tick without mutating recorded truth. | `R-RL-SIM-03`, `R-RL-TAS-01` | `issue-4db74b9fc9cf` |
| `R-RL-LAB-09` | Display wheel contacts, collision triangles, normals, forces and velocity vectors from owner diagnostics. | `R-RL-LAB-03`, `R-RL-LAB-05` | `issue-4db74b9fc9cf` |
| `R-RL-LAB-10` | Support playback speed from 0.01x to 10x without changing tick-indexed physics results. | `R-RL-LAB-02`, `R-RL-SIM-04` | `issue-4db74b9fc9cf` |
| `R-RL-LAB-11` | Connect controller and keyboard/mouse input to the shared vehicle control surface. | `R-RL-IN-01` | `issue-4db74b9fc9cf`, `issue-326334491b04`, `issue-dbff2cfc9a6c` |
| `R-RL-LAB-12` | Allow taking control at any simulation tick, branching from the restored checkpoint and replacing recorded input from that tick forward. | `R-RL-LAB-08`, `R-RL-LAB-11`, `R-RL-SIM-03` | `issue-4db74b9fc9cf` |
| `R-RL-LAB-13` | Save the resulting input sequence as a new branch preserving the parent timeline and tick identity. | `R-RL-LAB-12`, `R-RL-TAS-01` | `issue-4db74b9fc9cf`, `issue-e5a086b0a441` |
| `R-RL-LAB-14` | Expose simulation controls, state, checkpoints and branching to Lua through the shared API. | `R-RL-LUA-01`, `R-RL-INST-01` | `issue-4db74b9fc9cf`, `issue-495b31431059` |
| `R-RL-LAB-15` | Reuse existing TAS timeline/branching and video-editor/replay architecture; do not fork a parallel timeline or journal. | `R-RL-TAS-01`, `R-RL-CINE-01` | `issue-4db74b9fc9cf`, `issue-e5a086b0a441` |
| `R-RL-LAB-16` | Build agility: recording changes require zero compilation; timeline edits require zero compilation; controller binding changes require zero compilation; map geometry changes require zero compilation; Lua behavior changes require zero compilation; physics changes rebuild only the relevant module; root dev-loop ownership is preserved. | `R-RL-BUILD-01` | `issue-4db74b9fc9cf`, `issue-9b0d1593fdd1`, `issue-e5a086b0a441` |
| `R-RL-LAB-17` | Rendering must never modify physics; ghost entities must have no collision; no trajectory snapping; no duplicate physics integration. | `R-RL-LAB-03`, `R-RL-LAB-04`, `R-RL-VER-01` | `issue-4db74b9fc9cf`, `issue-e5a086b0a441` |
| `R-RL-LAB-18` | Headless and rendered runs must produce identical state bits for identical inputs and initial state. | `R-RL-LAB-02`, `R-RL-LAB-17` | `issue-4db74b9fc9cf` |
| `R-RL-LAB-19` | Rewinding and resimulating must reproduce the original state exactly (bit-identical checkpoint restore). | `R-RL-LAB-08`, `R-RL-SIM-03`, `R-RL-VER-04` | `issue-4db74b9fc9cf`, `issue-e5a086b0a441` |
| `R-RL-LAB-20` | Divergence detection must be tested with intentional fault mutations that fail at the expected first tick/entity/field. | `R-RL-LAB-05`, `R-RL-VER-04` | `issue-4db74b9fc9cf`, `issue-e5a086b0a441` |

Per-requirement fields for the laboratory requirements `R-RL-LAB-01`..`20`:

- **Desired behavior:** the row's requirement text above, applied to verification, freeplay, TAS and Lua NPCs through one production solver.
- **Current implementation:** none in-game yet; the isolated RocketGPU full-state worker, verifier and Python comparison driver exist, and the first airborne segment is bit-exact (6534/6534). Existing TAS/video/replay/Lua/input systems exist but are not connected to RocketGPU.
- **Dependencies:** as listed in the table.
- **Acceptance criteria:** the behavior is observable in an in-game Rocket Lab run pinned to backend, generation and recording hash; each listed requirement has a falsifiable check as defined below.
- **Automated verification:** per-tick comparator and fault-mutation suite (`R-RL-LAB-05/06/07/20`); headless-vs-rendered state hash equality (`R-RL-LAB-18`); checkpoint rewind/resimulate hash equality (`R-RL-LAB-19`); zero-compilation build postmortem and `changed_sources` assertions (`R-RL-LAB-16`); owner/no-collision/ghost and rendering-never-mutates-physics assertions plus no-snap/no-duplicate-owner events (`R-RL-LAB-17`); pinned input takeover and branch replay runs (`R-RL-LAB-11/12/13/14`).
- **Evidence paths:** `docs/specs/gamemodes/rocket-league-mode.md`, `docs/specs/tas/tas.md`, `docs/specs/creator-tools/video-editor.md`, `docs/specs/vehicles/rocketgpu-backend.md`, `devscripts/rocketgpu_fullstate_worker.cpp`, `devscripts/rocketgpu-fullstate-verify.py`, `.dev/rl-physics-gate1/`.
- **Current status:** **planned** — feature-first milestone to be built on the runner bridge; not blocked on full-suite exactness.
- **Remaining blockers:** selectable RocketGPU game backend (`R-RL-SIM-01`), in-game checkpoint/rewind, Lua/instance API, input takeover/branch persistence, and lab UI.
- **Linked issues:** `issue-4db74b9fc9cf` (lab), `issue-e5a086b0a441` (parent), `issue-9a83c12db29a` (freeplay contract), `issue-495b31431059` (Lua-first architecture), `issue-326334491b04`/`issue-dbff2cfc9a6c` (input), `issue-00edfecda488` (render), `issue-f7be57b463a0` (120 Hz/perf).

## Priority and parallelization

| Priority | Requirement IDs | Can proceed now? |
|---:|---|---|
| 1 | R-RL-REF-01 | Reference GLB accepted; validated mesh export/audit available now |
| 2 | R-RL-VER-02 | Grounded tick-0 and position exact; residual semantics/mutator work |
| 3 | R-RL-VER-03 | Batch runner can be built now; not blocked on an official `.cmf` dump |
| 0 (feature-first) | R-RL-LAB-01..20 | Parallel feature-first milestone; do not wait for full-suite exactness |
| 4 | R-RL-VIS-01 | Can proceed with the lab/renderer; no full-suite exactness gate |
| 5 | R-RL-IN-01 | Existing input surface; can proceed with the lab |
| 6 | R-RL-PLAY-01 | Depends on adapter/lab/render/input; reference geometry source ready |
| 7 | R-RL-GAME-01 | Depends on playable backend and effect owners |
| 8 | R-RL-NET-01 | Depends on gameplay/ownership; existing networking baseline preserved |
| 9 | R-RL-LUA-01 | Depends on native state/checkpoint API |
| 10 | R-RL-INST-01 | Depends on checkpoints and Lua/instance manager |
| 11 | R-RL-TAS-01 | Depends on instances/checkpoints and 120 Hz invariance |
| 12 | R-RL-CINE-01 | Depends on rendered solver and TAS/video export |

The **Interactive Rocket League Physics Laboratory** (`R-RL-LAB-01..20`) is
the shared spine for priorities 4–12; its first playable milestone is
explicitly feature-first and may proceed while verification converges.

## Issue linkage

Existing canonical issues are linked above; do not create duplicate threads.
The parent issue `issue-e5a086b0a441` owns overall RL mode progress,
`issue-9a83c12db29a` owns the freeplay 1:1 physics contract, and
`issue-4db74b9fc9cf` owns the Interactive Rocket League Physics Laboratory
(`R-RL-LAB-01..20`). Duplicate child issues are not created for the
laboratory requirements; they link to those three canonical threads and to
the existing input, render, Lua, TAS and performance issues listed above.
Uncovered follow-ups (full-suite batch runner, dedicated TAS child, cinematic
export) stay linked to the parent thread until an implementation task is
claimed.

## Current status summary (2026-12-14)

- **Working:** RocketGPU 1.4.1 pinned/cached CPU build; isolated full-state worker with official scoring semantics; exact airborne/grounded/spawn/credit segments (`d01` s49, s7, s35, s119); fault mutations 5/5 detected; stable divergence event contract and verification semantics specs published; MiMITA/RocketSim existing backends preserved.
- **Reference arena:** `arena2_normalized.glb` accepted as canonical geometry (checked against TheApex_Blacktop in Blender); validated 16-slot Bullet-space `.cmf` export manifest in `.dev/rl-physics-gate1/arena-reference-geometry.json` (8020 triangles, 0 plane duplicates, goal slots 4–7 use 537-vertex generic-origin path; manifest `5741b495…`); geometry audit `issues=[]`. Not blocked on an official `.cmf` dump; official equivalence is not claimed.
- **Residual numerical gap:** derived curved-mesh contacts still produce small bit-level differences (e.g., `d01` s15 tick 53 angvel.x 5 ULP; continuous trajectories diverge at the same frame). Missing recording semantics (`drv`, `timer_hold`, `frac`, `start_dt`, mutator, pads, visit order, calls, credits) have been implemented and eliminated the earlier drift.
- **Verification scope:** full `d01` recording (398 scored, 357 exact, 98.71% exact fields, 98.22% exact body-ticks, tick-0 restoration 100%), scenario sample (41 scored/40 exact), broad v3 sample (66 scored/51 exact, 97.09% exact fields) and 3 continuous no-restore runs are persisted; complete 144-recording suite, full long-run set and 16 controls-only recordings remain.
- **Not yet integrated:** Interactive Rocket League Physics Laboratory UI/run controls, selectable RocketGPU game backend, render/input/freeplay, gameplay effects, multiplayer, Lua, independent instances, TAS, cinematic export, and public-distribution license review.
- **No physics constants were tuned** during RocketGPU integration; no trajectory snapping or hidden field dropping.
