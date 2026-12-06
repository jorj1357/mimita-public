# Performance work-distribution specs + changelog decision-record enforcement

- Task ID: performance-work-distribution
- Session ID: ses_db756b5edffehM7DV0JCT4kS27
- Owner: performance-work-distribution
- Focus: performance/performance.md, performance/magic-wand-computational-architecture.md, performance/server-tick-budget.md, performance/culling-and-work-avoidance.md, simulation/time-and-ordering.md, networking/networking.md, docs/changelog/TEMPLATE.md, devscripts/changelog.py, AGENTS.md, docs/ROUTER.md
- Summary: Spec-only. Encodes the GPU/CPU/thread work-distribution decisions from the live-run analysis, fixes a 4.5 ms vs 4.167 ms budget contradiction, and makes changelogs record reasoning and rejected alternatives.
- Status: complete (spec/tooling only; no code build, no runtime claim)
- Date, time, timezone: 2026-12-06T00:44:53Z, ISO 8601
- Branch: current shared checkout
- Base commit: working tree (uncommitted)
- Final commit: working tree (uncommitted)

# Pre-existing changes

- Exact status output: the shared working tree already contained substantial
  unrelated changes by other agents (vehicles/rocket physics, dev-loop watcher,
  issues, other specs). Those were preserved and are not claimed here.
- Files not created or modified by this session: everything outside the eight
  files listed under "Changed files and reverse steps". In particular
  `src/vehicles/*`, `src/physics/*`, `devscripts/dev-loop-watch.py`,
  `devscripts/dev-loop.py`, and the issue files were already dirty.

# Requested behavior

- The user asked to save the plan as a file and start with the specs, after
  reviewing existing specs for disagreement with the proposed GPU/thread split.
- User also asked that agents record, in changelogs, why each change happened and
  the alternatives that could have happened.

# Decision record (required for every source or config change)

## Change: encode work distribution + enforce changelog reasoning

- Problem and observed evidence (run/issue link): run `20261205_235042` showed
  the client at ~10-16 ms main-thread CPU against a 4.167 ms gate with the GPU
  ~1 ms idle, and the server at 48 Hz median because 24 NPCs consumed ~18 ms of
  a ~20 ms tick. `performance.md` also had per-phase budgets summing to 4.5 ms,
  above its own 4.167 ms gate. Issue `issue-067bf728d818`, `issue-8bfc1ca56222`.
- Options considered:
  1. Create a new standalone work-distribution spec - rejected because
     `magic-wand-computational-architecture.md` already owns "how computation is
     organized" and a second owner would duplicate it.
  2. Amend the existing performance/server/networking/simulation specs and add a
     required changelog Decision record - chosen.
- Why this option: preserves one owner per concept, matches `spec-authoring.md`,
  and turns the user's design direction into durable, testable text plus a
  machine-checked reasoning record.
- Falsifiable check (event or metric that proves it worked): a reader can quote
  the MUST rules and the budget rows sum to <= 4.167 ms; a changelog with a
  source change and no rejected alternative fails
  `python devscripts/changelog.py --validate <file>`.
- Rollback: `git checkout -- <file>` for each changed path (see below).

# Specification alignment

- Current specification paths: the eight files under "Exact implementation
  changes".
- Exact requirements: work is lane-distributed (GPU throughput, CPU workers for
  non-GL work, main thread records commands); GL stays on one thread; network
  receive/send may be off-thread but apply is ordered on the sim thread; NPC
  workers solve immutable snapshots; actor rendering is instanced/batched; the
  Normal per-phase budgets sum to <= 4.167 ms; changelogs carry a Decision
  record with rejected alternatives and a falsifiable check.
- Why the change follows the specification: `spec-authoring.md` requires the
  Decision log, tried/did-not-work, and falsifiable acceptance; this change
  applies those to the performance work.
- Conflicts or decisions: the render-submit thread is explicitly deferred until
  a pinned A/B proves the main lane cannot meet the budget; GPU-driven rendering
  remains a falsifiable claim, not a mandate.

# Exact implementation changes

## File: `docs/specs/performance/magic-wand-computational-architecture.md`
- Old content or behavior: Threads section named a fixed set but did not assign
  GPU vs CPU work or state the GL-thread rule.
- New content or behavior: GL stays on one thread; new "Work distribution — GPU,
  CPU workers, and the main thread" section; Decision log entries.
- Reason: the owner of computation organization must state the split.
- Why unrelated behavior is preserved: no change to the fixed-tick or
  determinism invariants.

## File: `docs/specs/performance/performance.md`
- Old content or behavior: Normal per-phase budgets summed to 4.5 ms.
- New content or behavior: Render 1.5 ms, Presentation 0.75 ms, plus a 0.417 ms
  present/overhead reserve; rows MUST sum to <= 4.167 ms; decision log added.
- Reason: a frame could pass every phase and still miss the gate.
- Why unrelated behavior is preserved: gate, profiles, and VSync rules unchanged.

## File: `docs/specs/performance/culling-and-work-avoidance.md`
- New content or behavior: instancing/batching, 1.0 ms scope targets, prewarm,
  and effect caps promoted from backlog to MUST with evidence gates.
- Reason: these were the largest measured client frame costs.

## File: `docs/specs/performance/server-tick-budget.md`
- New content or behavior: work-distribution boundary: sim thread owns state,
  NPC think and network I/O may be off-thread only as immutable work with
  ordered apply; decision log.
- Reason: NPC phase dominates the 60 Hz miss.

## File: `docs/specs/simulation/time-and-ordering.md`
- New content or behavior: "Determinism across threads" MUST rules and decision
  log.
- Reason: threading must not reorder authoritative events.

## File: `docs/specs/networking/networking.md`
- New content or behavior: "Threading boundary — 2026-12-06" section; receive/send
  off-thread, ordered authoritative apply; decision log.
- Reason: remove socket work from the frame without breaking determinism.

## File: `docs/changelog/TEMPLATE.md`
- New content or behavior: required "Decision record" section with problem,
  options/rejected alternatives, chosen, why, falsifiable check, rollback.
- Reason: make reasoning and alternatives a first-class, repeatable field.

## File: `devscripts/changelog.py`
- New content or behavior: `--validate <path>` checks that a changelog listing a
  `src/`, `config/`, or `devscripts/` path has a Decision record with a rejected
  alternative, a chosen option, a non-empty falsifiable check, and why; it
  rejects remaining template placeholders.
- Reason: enforce the record instead of trusting it.

## File: `AGENTS.md` and `docs/ROUTER.md`
- New content or behavior: one rule requiring the Decision record and
  `changelog.py --validate` before completion.
- Reason: make the contract unavoidable at the workflow level.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/specs/performance/magic-wand-computational-architecture.md` | target arch without work split | work-distribution section + decision log | owner of computation organization | `git checkout -- docs/specs/performance/magic-wand-computational-architecture.md` |
| `docs/specs/performance/performance.md` | budgets summed to 4.5 ms | budgets sum to <= 4.167 ms | fix contradiction | `git checkout -- docs/specs/performance/performance.md` |
| `docs/specs/performance/culling-and-work-avoidance.md` | instancing was backlog | instancing prewarm MUST with gates | biggest client cost | `git checkout -- docs/specs/performance/culling-and-work-avoidance.md` |
| `docs/specs/performance/server-tick-budget.md` | NPC budget only | adds worker/net boundary | NPC dominates 60 Hz miss | `git checkout -- docs/specs/performance/server-tick-budget.md` |
| `docs/specs/simulation/time-and-ordering.md` | no thread rule | determinism-across-threads rules | preserve ordering | `git checkout -- docs/specs/simulation/time-and-ordering.md` |
| `docs/specs/networking/networking.md` | no thread boundary | receive/send off-thread, ordered apply | remove socket work from frame | `git checkout -- docs/specs/networking/networking.md` |
| `docs/changelog/TEMPLATE.md` | Reason only | Decision record section | capture alternatives | `git checkout -- docs/changelog/TEMPLATE.md` |
| `devscripts/changelog.py` | count-only check | `--validate` decision record | enforce reasoning | `git checkout -- devscripts/changelog.py` |
| `AGENTS.md` | changelog rule only | adds Decision record rule | workflow enforcement | `git checkout -- AGENTS.md` |
| `docs/ROUTER.md` | step 12 plain | step 12 includes validate | workflow enforcement | `git checkout -- docs/ROUTER.md` |

- Plan file (outside repo): `C:\Users\guita\.opencode\plan\2026-12-06-performance-work-distribution-plan.md`.

# Contract / ABI changes

- Contract: `changelog.py` gains `--validate`; the changelog template gains a
  required section. No game ABI change.
- Version bump: none.
- Compatibility: `--check` and existing flags unchanged.
- Reverse: see table.

# State / schema changes

- Domain: changelog tooling only.
- Old schema: none.
- New schema: Decision record section.
- Migration: existing changelogs are not rewritten (append-only history).
- Reverse: see table.

# Deleted paths

- None.

# Diagnostics

- Owner/category: none added. (Existing GPU/draw counters remain dead; tracked
  as the next implementation phase, not changed here.)
- Rate limiting: unchanged.

# Validation

- Focused skill paths and results: `docs/specs/dev-loop/spec-authoring.md`
  structure followed (MUST language, Decision log, context ids).
- Tests and exact commands:
  - `python -m py_compile devscripts/changelog.py` -> exit 0.
  - `python devscripts/changelog.py --validate <valid-fixture>` -> exit 0.
  - `python devscripts/changelog.py --validate <placeholder-fixture>` -> exit 1
    with placeholder/falsifiable-check errors.
- Build status: not built (spec/tooling only; no compiler input changed).
- Runtime or hot-reload evidence: none claimed.

# Measured evidence

- Before/after values: none claimed for behavior; this is spec text.
- Timestamps: 2026-12-06T00:44:53Z.
- Tick/frame/network measurements: cited from run `20261205_235042` (client
  ~10-16 ms, GPU ~1 ms; server 48 Hz median, NPC ~18 ms/tick).

# Regression review

- Regression entry appended: no.
- Why this is or is not a confirmed regression: documentation/tooling only.
- Related regression paths: none.

# Human acceptance

- Visual review: not applicable.
- Gameplay review: not applicable.
- Multiplayer review: not applicable.
- Still unverified: whether the spec changes survive team review; whether the
  GPU-offload and render-submit hypotheses pay off (must be A/B measured).

# Agent handoff context

- Owner: next performance implementation owner.
- Focus: Phase 0 evidence (wire GPU/draw counters, fix journal rotation), then
  Phase 1 instanced actors.
- Files to check: `src/perf/perf-frame.cpp` (dead counters),
  `src/engine/engine-tick-render.cpp` (NetworkEntities draw loop),
  `src/entities/player-render.cpp` (per-part uniform+draw),
  `src/debug/structured-log.cpp` (rotation at 100 MB).
- What another agent should not redo: do not create a new work-distribution
  spec; amend the specs listed here.
- Next exact step: file/claim the Phase 0 evidence issue and implement the
  counter wiring before any 240 FPS claim.

# How to reverse

- Uncommitted source file: `git checkout -- <file>` (per table).
- The plan file is outside the repo and can be deleted independently.

# Related feature record

- None yet; link `docs/specs/performance/performance.md` and
  `docs/specs/performance/magic-wand-computational-architecture.md`.
