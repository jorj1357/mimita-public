# Physics Lab core and production RocketGPU runtime

# Task

- Task ID: work-6d4ca0a4b733 (continued from work-7bbb29855033 / work-a4f52b9807c8)
- Owner: Chronos
- Summary: Added the Physics Lab time/branch core, connected it to Atlas's production RocketGPU factory, then consumed Newton's authentic `chronos-d01-s49` recording package for full-state loading, expected ghosts, live 39-field expected/actual comparison, first-divergence notification, auto-pause, rewind and Take Control in a normal visible dev-loop runtime.
- Status: Authentic d01 segment 49 workflow is available through the normal vehicle-freeplay dev-loop runtime and verified at 121 states / 4719 of 4719 exact fields; human physical-controller acceptance remains to be performed.
- Date, time, timezone: 2026-12-14T22:36:00+00:00
- Branch: codex/creative-studio

# Requested behavior

Make RocketGPU simulations watchable, inspectable, controllable and editable inside MiMITA, starting with real rewind-by-restore+resimulation and Take Control at any tick. Use the single production simulation owned by Atlas and numerical comparison results owned by Newton; do not add a physics engine, fake rewind by moving rendered objects, compare a branched future against recorded truth, or change production physics to make the UI work. The first milestone remains opening the lab, loading d01 segment 49, watching, pausing, rewinding, taking controller control and continuing. Context: `ctx-412fb69de7bf`, issue `issue-4db74b9fc9cf`.

# Decision record

- Problem and observed evidence: no lab code existed. The isolated worker already proved the simulation/seed path, Atlas had published a std-only session façade proposal without step-ownership/contact diagnostics/recording loading/state digest, and Newton had published per-field divergence events. The lab therefore needed a solver-independent time/branch core that can be developed and tested while those interfaces settle.
- Options considered:
  1. Call RocketGPU directly from lab UI - rejected because coupling solver headers to UI lets render paths mutate physics.
  2. Build a separate lab physics engine or fixture that pretends to be RocketGPU - rejected because creating a second simulation owner makes proof misleading.
  3. Consume a std-only simulation session, make every state change an owner call, make branches immutable, and use a clearly labelled trace double only in tests - chosen because it keeps solver ownership and proof honest.
  4. Mutate branches in place and invalidate caches manually - rejected because reusing a stale native checkpoint is too easy. Forked branches copy cached states only through the fork tick; later entries are unreachable by construction.
  5. Persist native checkpoint bytes in project files - rejected because persisted bytes are backend/config/build identity-bound and lossy to manage; projects persist recording references, authored branches, input frames and bookmark ticks, then resimulate native checkpoints on demand.
- Why this option: it makes rendering/replay mechanics testable now without a fake backend, makes deterministic rewind and branch isolation structural, and leaves a narrow adapter seam for Atlas and Newton.
- Falsifiable check: with the fixture, rewind/resimulation reproduces every stored tick hash, a scripted fault at tick 25 auto-pauses at tick 25 before tick 26 is requested, an edit at tick 10 leaves no reusable cached checkpoint above tick 10 while the parent still replays, takeover preserves tick-30 hash and the saved live branch replays without post-fork comparison, and 10x/0.01x/pause/resume produce identical states. The executed generation-1250 journal reports 71 passed, 0 failed.
- Rollback: remove `src/rl_lab/`, `src/terminal/rl-lab-commands.*`, unregister `registerRlLabCommands()` from `src/main-systems.cpp`, remove the validation profile and spec; no production physics or data changed.
- Production continuation decision: connect the lab only through Atlas's public `rl_physics::Simulation` factory/contract, using `kLabStepOwner`, the owner state digest, native checkpoints, diagnostics and `loadFullState`; create an independent non-active production instance first rather than modifying the freeplay world stepper. Rejected: driving the freeplay world simulation by reaching into Atlas's private backend (conflicts with its ownership and jitter work); treating the trace-double test as production evidence (invalid); claiming expected-state/auto-pause integration before Newton's feed exists (misleading). Chosen because it delivers real solver states/stepping/rendering/takeover now while keeping one solver owner per instance and leaving a narrow hook for later world sharing. Falsifiable check: real-RocketGPU production selftest passes with `fixture=none`; journal shows tick/digest changes, preserved takeover digest, live branch, and gamepad-driven live state movement; panel states expected comparison as not connected.
- Package integration decision: consume Newton's manifest-verified truth/full-state package directly; load the opaque GMIM container through Atlas `loadFullState`; compare production `StateSnapshot` fields live using Newton's `mimita.rl.divergence.v1` field set and exact/1-ULP rules; render expected truth only as diagnostic wireframe ghosts. Rejected: comparing against the trace double (not production), reusing Newton's offline equivalence report as if it were live state (not the current solver instance), and round-tripping native state through JSON (lossy). Chosen because the lab now runs the authentic initial state and recorded inputs through the production solver and can expose exact/divergent fields at every live tick. Falsifiable check: normal runtime package verify reports 121 states and 4719/4719 exact fields; an in-memory +0.5 fault in `car0.position.x` at tick 5 auto-pauses at tick 5 with expected -10.58414, actual -11.08414, abs 0.5 and ULP 524288.
- Durable decision: `docs/specs/tas/rocketgpu-physics-lab.md` Decision log and evidence sections (2026-12-14 and 2026-12-15 entries).

# Exact implementation changes

## Production integration additions in the same session

- `src/rl_lab/rl_lab_production.{h,cpp}`: adapter over Atlas's public production factory. Sets `options.initialStepOwner = kLabStepOwner`, steps with `stepAs(kLabStepOwner)`, uses `getStateDigest` as owner state hash, translates native `Checkpoint` blobs with identity validation, maps `StateSnapshot`/diagnostics to lab views (orientation quaternion added), and adds an opaque `createProductionRocketGpuSessionFromFullState` seam calling `Simulation::loadFullState` for a future verified d01 initial state.
- `src/rl_lab/rl_lab_runtime_ui.{h,cpp}`: in-game runtime owns a real production RocketGPU session with a 600-tick scripted input sequence (not a recording), draws actual car wireframes and ball in the arena world pass, and draws a fixed lab panel. Panel displays backend identity, tick, time, speed/play state, branch and comparable-through tick, actual car/ball position/velocity/boost/dodge, comparison status, and action buttons Play/Pause, Step, Rewind, Restart, Take Control, Speed -/+. When no verifier is attached it explicitly displays `expected: Newton comparison feed not connected`; after takeover it displays `expected: reference only — live/edited branch is no longer compared`.
- `src/terminal/rl-lab-commands.cpp`: added `rl_lab_open`, `rl_lab_close`, `rl_lab_status`, `rl_lab_play`, `rl_lab_pause`, `rl_lab_step`, `rl_lab_rewind`, `rl_lab_restart`, `rl_lab_take_control`, `rl_lab_speed`, and `rl_lab_production_selftest`. Runtime actions emit `rl_lab.session.opened`, `rl_lab.step`, `rl_lab.rewind.completed`, `rl_lab.restart.completed`, `rl_lab.playback.started/paused`, `rl_lab.takeover`, `rl_lab.session.closed` with owner state digests.
- `src/engine/engine-tick-ui-hud.cpp`: calls lab panel/playback tick once per frame from the HUD pass.
- `src/rl_lab/rl_lab_runtime_ui.cpp`, `src/debug/debug-visuals-lines.cpp`, `src/engine/engine-tick-render.cpp`: draw actual lab world states in the world pass and flush diagnostic lines immediately so the overlay is visible without enabling the general debug-visual master. This adds one small diagnostic flush wrapper; no physics or freeplay stepper behavior changes.
- Live Take Control reads the shared local `VehicleState` control values from the existing input path and queues at most the current frame's needed live ticks; an earlier backlog bug that held stale zero frames ahead of fresh gamepad input was fixed.
- Corrected the production self-test's reference-branch future check to run the untouched recorded branch on an independent real RocketGPU instance before comparing the later live branch.

## Authentic d01 package workflow additions (2026-12-15)

- `src/rl_lab/rl_lab_package.{h,cpp}`: validates every manifest-listed SHA-256 in `.dev/rl-physics-gate1/chronos-d01-s49`, parses the 120 control rows and 121 `mimita.rl.truth.v1` rows, loads `production_fullstate.bin`, and implements `PackageVerifier` for the Newton 13-fields-per-body set (39 fields per tick): exact float-bit equality, absolute error and ordered-float ULP distance; first divergence is the first divergent field in deterministic car/car/ball + position/orientation/velocity/angular-velocity order.
- `src/rl_lab/rl_lab.cpp`: `initialize` now also compares state tick 0 so the full 121-state truth segment (ticks 0..120) is covered, not only stepped ticks 1..120.
- `src/rl_lab/rl_lab_runtime_ui.{h,cpp}`: `rl_lab_open` now requires and loads the authentic package, initializes the production solver from its GMIM full-state container, uses the recorded controls, attaches `PackageVerifier`, displays actual and expected car/ball states, renders expected cars/ball as green wireframe ghosts (toggleable, never physics entities), shows exact/divergence status, and logs `rl_lab.divergence.auto_paused` with tick/entity/field/expected/actual/abs/ULP/bits. Adds `rl_lab_verify_package` for recorded-branch exact-field totals, `rl_lab_ghost on|off`, and dev-only `rl_lab_fault <tick> <entity> <field> <delta>` in-memory truth mutation for divergence proof.
- Panel additions: ghost ON/OFF button, expected-state rows, `compare: EXACT (39 fields, tick N)` or red two-line divergence notification. Package path defaults to `.dev/rl-physics-gate1/chronos-d01-s49` and can be overridden with `MIMITA_RL_LAB_PACKAGE`; it is data, not compiled into the DLL.
- `src/terminal/rl-lab-commands.cpp`: registers `rl_lab_verify_package`, `rl_lab_ghost`, and `rl_lab_fault`.

## `src/rl_lab/rl_lab.h`, `src/rl_lab/rl_lab.cpp`

- Added std-only lab types: exact per-player tick inputs, read-only car/ball/diagnostic views, opaque native checkpoints, owner-computed state hash, `SimulationSession` and `NumericalVerifier` interfaces.
- Added `LabController`: initialize from authoritative tick 0, play/pause, 0.01x–10x speed via wall-clock accumulator, manual single step, rewind-one, seek, restart, save/restore bookmarked checkpoints, and automatic checkpoint interval cache.
- Seeking restores the highest cached checkpoint at or before the target through the session then steps the branch's exact inputs to the target; it never moves rendered poses. Reaching a non-live input end stops playback cleanly.
- Added immutable `Branch` records with parent, fork tick, `comparable_through`, exact input frames and authored checkpoint bookmarks. Edits, paste, undo/redo and live takeover create/select branches.
- Takeover captures a native checkpoint at the current tick, continues the same session without reset, creates a live child whose input prefix ends at the fork tick, disables comparison beyond it, and queues accepted live frames.
- Verifier is called only for state ticks within `comparable_through`. Auto-pause applies during playback at a run's first divergent tick; manual step/seek do not auto-pause. Divergence list and next/previous seek are indexed from verifier results.
- Added cached-checkpoint inspection used to assert descendant invalidation.

## `src/rl_lab/rl_lab_project.cpp`

- Moved authored-project JSON serialization out of the controller translation unit so project-format edits do not recompile time/branch code or physics.
- Saves recording identity, branches, exact float/bool input frames, comparable limits, bookmark ticks, current branch and undo/redo branch stacks; rejects missing parents/branches and out-of-range non-live input counts. Native state bytes are deliberately omitted.

## `src/rl_lab/rl_lab_selftest.*`, `src/terminal/rl-lab-commands.*`, `src/main-systems.cpp`

- Registered terminal command `rl_lab_selftest`. The test uses a clearly labelled deterministic trace double and scripted fault verifier, never a selectable backend. It logs `rl_lab.selftest.result` and any `rl_lab.selftest.failed` into the canonical runtime journal and terminal.
- Checks cover seek/rewind/resimulation equality, auto-pause ordering and divergence fields, previous/next navigation, edit invalidation plus parent preservation, copy/paste, undo/redo, takeover preservation, post-fork comparison suppression, project reload/replay, speed/pause invariance.
- Added `devscripts/dev-profiles/rl-lab-validation.json` (data only) to run the command in an isolated headless run without requiring a seated local driver.

## `docs/specs/tas/rocketgpu-physics-lab.md`

- Added child contract, reuse map, rules `R-RL-LAB-CORE-01`, `TICK-01`, `REWIND-01`, `BRANCH-01`, `COMPARE-01`, `TAKEOVER-01`, `PRESENT-01`, `BUILD-01`, evidence events, decision log and current gaps.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `src/rl_lab/*` | absent | lab core, project serialization, selftest | solver-independent time/branch/checkpoint mechanics | delete directory |
| `src/terminal/rl-lab-commands.*` | absent | `rl_lab_selftest` command + structured result | executable evidence path | delete files |
| `src/main-systems.cpp` | no lab command | registers `registerRlLabCommands()` | command availability | remove include and call |
| `devscripts/dev-profiles/rl-lab-validation.json` | absent | headless validation profile | isolated run without local-driver requirement | delete file |
| `docs/specs/tas/rocketgpu-physics-lab.md` | absent | lab child spec and decisions | durable behavior/evidence contract | delete file |
| `src/rl_lab/rl_lab_production.{h,cpp}` | absent | real RocketGPU session adapter and real-solver self-test | connect lab to production solver | delete files |
| `src/rl_lab/rl_lab_runtime_ui.{h,cpp}` | absent | in-game runtime, world overlay and control/status panel | render and operate real solver states | delete files |
| `src/engine/engine-tick-ui-hud.cpp` | no lab hook | one HUD tick call | panel/playback update | remove include and call |
| `src/engine/engine-tick-render.cpp` | no lab hook | calls lab world overlay before debug block | draw actual states without debug master | remove call |
| `src/debug/debug-visuals-lines.cpp` | no diagnostic flush export | `flushDiagnosticLines` wrapper | flush lab lines in world pass | remove function |
| `src/terminal/rl-lab-commands.cpp/.h` | selftest only | selftest + production selftest + runtime/package/fault/verify commands | game entry points and evidence | remove added commands |
| `src/rl_lab/rl_lab_package.{h,cpp}` | absent | manifest-verified truth/control/full-state loader + live 39-field verifier | consume Newton d01 package | delete files |
| `.dev/rl-physics-gate1/chronos-d01-s49/` | delivered by Newton | untouched external package data | authentic recording/truth | not modified |

No production physics, solver constants, RocketGPU dependency, existing timeline, Lua or freeplay stepper code was modified.

# Validation

- Source and link validation: generation 1250, DLL SHA-256 `20a09e5857a36ed2aea7a17d1355b8b1defe91ee4caade49fdea0a0e3c73a60a`. Chronos request `build-request-c3e878cd5917` (attempt `game-dll-20261214T222911053125Z-2c7361`) was a successful no-op on the current revision. An earlier Chronos attempt (`game-dll-20261214T221055914918Z-f5390a`, request `build-request-a37a27173d13`) was blocked by the shared `rl_physics::Vec3`/`Controls` header collision in `arena-ball.cpp`; Atlas fixed that in generation 1250 before the no-op confirmation.
- Runtime: isolated headless run `20261214_223202` pinned to generation 1250, terminal command `rl_lab_selftest`, client journal `logs/2026-12-14/20261214_223202/client-01/events.jsonl`. `rl_lab.selftest.result` reported `passed=71, failed=0, result=PASS, fixture=trace-double-not-production-physics`. No `rl_lab.selftest.failed` event. Durable extracted report: `.dev/rl-lab/selftest-20261214_223202-gen1250.json`.
- Fixture evidence scope: the 71-check trace-double run proves core time/branch/checkpoint invariants only. It is not used as production RocketGPU proof.
- Real-solver evidence: isolated headless `rl_arena` vehicle-freeplay run `20261214_232838` pinned to generation 1260 (`build/game/generation-1260/game-g1260.dll`, SHA-256 `9499c2dc11414eb141c3ce91fa5c957e93b7c7de26d046564964d9e244c30a93`). `rl_lab.production_selftest.result` in `logs/2026-12-14/20261214_232838/client-01/events.jsonl` reported `passed=18, failed=0, result=PASS, fixture=none, solver=production-rocketgpu-session`. Covered real solver controls moving the car; rewind/resimulation native state digest equality; fresh RocketGPU instance restore from a native checkpoint matching ticks 10..15; takeover at tick 12 preserving digest, suppressing comparison, live branch replay matching; original recorded branch replay unchanged; 10x/0.01x playback digest equality. Durable extracted report: `.dev/rl-lab/production-run-20261214_232838-gen1260.json`.
- Runtime evidence (same run): `rl_lab.session.opened` recorded backend `rocketgpu 1.4.1 rev 506bb8ab0290`, 120 Hz and owner state digest; `rl_lab.step` at ticks 1,2; `rl_lab.takeover` at tick 2 with `preserved=true` and `comparable_through=2`; virtual gamepad throttle `input.gamepad.virtual`; live branch ticks 3..8 stepped; final panel at tick 8 showed live branch, actual car0 position `(39.936, 0.000, 0.182)` and velocity `(1.68, 0.00, -0.34)` moving from spawn, while expected area stated reference-only because comparison ended at takeover.
- Visual evidence: generation 1259 run `20261214_231811` screenshots show panel, readable buttons, world cyan car wireframe/ball overlay and tick/time/branch/actual states: `logs/2026-12-14/20261214_231811/client-01/screenshots/5056-lab_prod_tick2.png` (recorded tick 2 paused) and `10727-lab_prod_live.png` (live branch tick 648, `expected: reference only`). Generation 1260 run screenshot `logs/2026-12-14/20261214_232838/client-01/screenshots/32542-lab_prod_control.png` shows live car moving after virtual gamepad throttle. Visual human review of motion/jitter is not claimed.
- Build evidence: generation 1256 compiled the production adapter and passed 17/18 before the test-reference bug fix; generation 1258 built visible panel/overlay and passed the real-solver selftest 18/18; generation 1259 fixed world overlay flush and passed; generation 1260 fixed live input queue and passed. Build outputs and postmortems are under `.dev/build-timings/` and `logs/2026-12-14/20261214_192338/dev-loop/events.jsonl`.
- Authentic package evidence (generation 1265, isolated run `20261215_010911`): manifest hashes verified; `rl_lab.session.opened` recorded `recording=d01_1v1_rain_mirror.npz`, `segment=49`, recording hash `dcedec67...`, `tick0_diverged=false`, comparison source `newton-package-live-field-comparison`. Playback to tick 120 ended with panel `compare: EXACT (39 fields, tick 120)` and actual values equal to expected for both cars and ball (screenshot `logs/2026-12-15/20261215_010911/client-01/screenshots/4552-lab_d01_end.png`). Injecting +0.5 into in-memory expected `car0.position.x` at tick 5 produced `rl_lab.divergence.auto_paused` at tick 5 with expected -10.58414, actual -11.08414, abs 0.5, ULP 524288, and screenshot `.../8884-lab_d01_fault_pause.png`; playback stopped before tick 6.
- Normal user-facing launch evidence (generation 1267, `game-g1267.dll` SHA-256 `3a1305757e13b1f7cd17bf1f8e6cea95524458e3e5c237f1d086fc6ea7874dc8`): visible dev-loop runtime `lab-human` launched with profile `vehicle-freeplay`, launch mode 60, map `rl_arena`; run `20261215_011315_lab-human`. In its client journal `logs/2026-12-15/20261215_011315_lab-human/client-01/events.jsonl`, `rl_lab.package_verify.result` reported `result=PASS, states=121, exact_fields=4719, total_fields=4719, divergence_ticks=0`. After restart and five recorded steps, `rl_lab.takeover` at tick 5 recorded `preserved=true, comparable_through=5`; virtual gamepad throttle/boost then drove live ticks 6..13 with actual diverging from expected and panel showing `compare: reference only`; screenshot `logs/2026-12-15/20261215_011315_lab-human/client-01/screenshots/11517-lab_human_takeover.png`. The runtime was returned to tick 0 paused with ghost ON for human use.
- Build evidence since generation 1260: generation 1265 consumed the package (fixed shared SHA-256 namespace); generation 1267 added package verify and built cleanly. Earlier package attempts are documented under `.dev/build-timings/` and `logs/2026-12-14/20261214_192338/dev-loop/events.jsonl`.
- Not proven: headless-vs-rendered bit equality, shared freeplay-world ownership, and human Gate 2 acceptance. Live comparison is calculated by the lab consumer against Newton's package truth using the published schema; Newton did not deliver a separate in-process comparator API. Ghosts are render-only wireframes with no game entity or physics registration.

# Remaining blockers

- The lab drives an independent non-active production RocketGPU instance loaded from the authentic package; it does not pause/step or share the freeplay world simulation and its entity render path. Atlas backend-selection coordination was sent; an Atlas-owned hook is still needed for world takeover/shared rendering.
- Live sampling reads VehicleState once per frame; edge-latched tap capture is not implemented. Physical-controller human acceptance, contact/suspension/collision-shape overlays, shared timeline/video-editor integration and Lua/AI providers remain.

# Human acceptance

- Not performed by a human yet. The visible `lab-human` runtime is left running at d01 segment 49 tick 0, paused, ghost ON, normal vehicle-freeplay profile on generation 1267. A human needs to watch/pause/rewind, use a physical controller, press Take Control and drive, and confirm the felt interaction. Automated normal-runtime virtual-gamepad takeover and screenshots prove the code path, not human acceptance.
