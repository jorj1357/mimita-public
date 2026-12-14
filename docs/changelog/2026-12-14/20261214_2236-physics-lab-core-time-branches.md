# Physics Lab core — tick time, branches, checkpoints and takeover

# Task

- Task ID: work-a4f52b9807c8
- Owner: Chronos
- Summary: Added the engine-independent Physics Lab core that controls time, authored input branches, native checkpoint selection and takeover over an Atlas-owned simulation session, plus a journaled trace-fixture self-test and the lab child specification.
- Status: Core mechanics implemented and fixture-verified; production simulation adapter, in-game UI and rendered/human Gate 1/2 proof remain.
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
- Durable decision: `docs/specs/tas/rocketgpu-physics-lab.md` Decision log (2026-12-14 entries).

# Exact implementation changes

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

No production physics, solver constants, RocketGPU dependency, existing timeline, Lua or render code was modified.

# Validation

- Source and link validation: generation 1250, DLL SHA-256 `20a09e5857a36ed2aea7a17d1355b8b1defe91ee4caade49fdea0a0e3c73a60a`. Chronos request `build-request-c3e878cd5917` (attempt `game-dll-20261214T222911053125Z-2c7361`) was a successful no-op on the current revision. An earlier Chronos attempt (`game-dll-20261214T221055914918Z-f5390a`, request `build-request-a37a27173d13`) was blocked by the shared `rl_physics::Vec3`/`Controls` header collision in `arena-ball.cpp`; Atlas fixed that in generation 1250 before the no-op confirmation.
- Runtime: isolated headless run `20261214_223202` pinned to generation 1250, terminal command `rl_lab_selftest`, client journal `logs/2026-12-14/20261214_223202/client-01/events.jsonl`. `rl_lab.selftest.result` reported `passed=71, failed=0, result=PASS, fixture=trace-double-not-production-physics`. No `rl_lab.selftest.failed` event. Durable extracted report: `.dev/rl-lab/selftest-20261214_223202-gen1250.json`.
- Evidence scope: this is core/fixture proof only. It does not prove RocketGPU physics, real Newton comparison values, rendering, ghost isolation in the renderer, headless-vs-rendered equality, or human Gate 2.
- Build observation: generation 1247 initial lab compile succeeded with RocketGPU dependency cache hit; postmortem showed compile-heavy cost and nlohmann JSON template overhead in `rl_lab.cpp`, prompting the project serialization split. Shared build failures from Atlas's headers were reported, not edited.

# Remaining blockers

- Atlas needs to publish the proposed additions: step-role acquire/release, authentic recording initial-state loading, per-tick owner state digest, and contact/collision/suspension diagnostics. Without them the lab cannot load d01 segment 49 or fill the Phase 2 overlays without guessing physics.
- Newton's per-field divergence events need an adapter into the lab's per-tick comparison view; events after `comparable_through` must remain suppressed.
- In-game lab mode, recording/segment pickers, actual car/ball rendering from snapshots, ghost render layer, HUD/controls, and overlay drawing are not implemented.
- Shared timeline/video-editor adapter, controller edge-latched per-tick sampling into live branches, runtime `rl_lab.step/seek/takeover/...` events, Lua/AI providers and rendered/human Gate 1/2 proof remain.

# Human acceptance

- Not performed. Gate 2 (watch d01 segment 49, pause, rewind, connect controller, Take Control, drive) is not yet available in-game.
