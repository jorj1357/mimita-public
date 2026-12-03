# Task

- Task ID: spec-rl-physics
- Session ID: session-b151fbef9708
- Owner: spec-rl-physics
- Focus: Write the Rocket League physics / PhysicalEntity solidity / arbitrary-GLB spec and link it from the recovery playbook.
- Summary: Added `docs/specs/vehicles/rocket-league-physics-and-glb.md` with the evidence contract, current source facts, numbered pass history, exact code map, proof gates, reference-tree layout, and arbitrary-GLB shape policy. Added one link in `rocket-league-recovery-plan.md`.
- Status: Documentation complete. No code, config, build, or runtime change.
- Date, time, timezone: 2026-12-03T02:49:20Z, ISO 8601
- Branch: `checkpoint/one-checkout-condensation-20261111`
- Base commit: `f0dc4f7d`
- Final commit: (not committed; documentation-only working tree change)

# Pre-existing changes

- Exact status output (first rows):
  - `M config/accounts/default.json`
  - `M config/analytics.json`
  - `M devscripts/blender-ai`
  - `M devscripts/dev_loop/gui.py`
  - `M docs/issues/README.md`
  - `M docs/issues/bug/20261121-payload-arcade-npcs-fall-through-the-world-issue-1d1b9c62ac08.md`
  - `M docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md`
  - `M docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md`
  - `M docs/specs/dev-loop/dashboard.md`
- Files not created or modified by this session: all rows above except
  `docs/specs/vehicles/rocket-league-recovery-plan.md` and the new spec/changelog.
  The issue file change is the earlier plan-mode coordination suggestion, not a
  behavior edit from this session.

# Requested behavior

The creator asked for a durable spec describing:

- what is wrong with Rocket League mode now;
- what we think the problem is;
- what each numbered pass tried and what the result was;
- the exact code to change and how to know it works;
- putting the RocketSim/Bullet reference inside `mimita-v9` but ignored;
- making `PhysicalEntity` work for arbitrary `.glb` models with point/line/face
  contact and authorable mass/COM, without delaying the Rocket League proof.

# Specification alignment

- Current specification paths:
  - `docs/specs/vehicles/rocketsim-parity.md` (behavior authority)
  - `docs/specs/vehicles/rocket-league-recovery-plan.md` (process)
  - `docs/specs/moving-physical-objects/moving-physical-objects.md`
  - `docs/architecture/collision/collision.md`
  - `docs/specs/README.md` (required spec sections and event contract)
- Exact requirements: the new spec follows the standard's required sections and
  puts the evidence contract before the design. It explicitly subordinates
  behavior values to `rocketsim-parity.md` §1a.
- Why the change follows the specification: it records durable decisions and
  measurable events rather than chat-only plans; it separates source facts,
  hypotheses, passes, and acceptance.
- Conflicts or decisions: unresolved items are kept in §13 (grounded rule,
  angular clamp, ball spin cap, side rest, dodge latch, scale, Bullet trigger,
  old gitlink). They are not silently resolved.

# Exact implementation changes

## File: `docs/specs/vehicles/rocket-league-physics-and-glb.md`

- Lines/functions/headings: new file, 16 sections.
- Old content or behavior: none.
- New content or behavior: evidence contract (good/bad/accuracy), current source
  facts, terms, shape/solver/GLB design, exact code map by slice, ordering and
  ownership, failure modes, performance budgets, acceptance gates, pass history,
  open decisions, review checklist, migration phases, decision log.
- Reason: give one durable entry point for the investigation and the eventual
  implementation, including the reference-tree layout and arbitrary-GLB policy.
- Why unrelated behavior is preserved: no code, config, or runtime touched.

## File: `docs/specs/vehicles/rocket-league-recovery-plan.md`

- Lines/functions/headings: `## Review checklist`, one added bullet.
- Old content or behavior: checklist linked the parity spec but not the new
  pass-log/implementation spec.
- New content or behavior: added `rocket-league-physics-and-glb.md` as the pass
  log, code map, proof gates, and arbitrary-GLB policy companion.
- Reason: discovery from the playbook the router already selects first.
- Why unrelated behavior is preserved: link only.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/specs/vehicles/rocket-league-physics-and-glb.md` | absent | new spec | durable plan/evidence contract | delete the file |
| `docs/specs/vehicles/rocket-league-recovery-plan.md` | 1 spec link | 2 spec links | discovery | remove the added bullet |

# Contract / ABI changes

- Contract: none. Documentation only.
- Version bump: none.
- Compatibility: none.
- Reverse: see table.

# State / schema changes

- Domain: none.
- Old schema: none.
- New schema: none.
- Migration: none.
- Reverse: none.

# Deleted paths

None.

# Diagnostics

- Owner/category: none added.
- Input: source inspection and existing journals.
- Decision: proposed events are marked `[new]`; they are implementation work.
- Output: spec only.
- Failure or rejection reason: not applicable.
- Rate limiting: proposed events are bounded (change-edge, <=10 Hz sample, 1 Hz
  aggregate).

# Validation

- Focused skill paths and results: none; documentation-only change.
- Tests and exact commands: none run.
- Build status: not run; no compiler input changed.
- Runtime or hot-reload evidence: not run; no runtime change.
- Output files: spec and this changelog.

# Measured evidence

- Before values: none (no behavior change).
- After values: none.
- Timestamps: 2026-12-03T02:49:20Z.
- Tick/frame/network measurements: none; performance gates are defined in the
  spec, not measured.

# Regression review

- Regression entry appended: no.
- Why this is or is not a confirmed regression: documentation only.
- Related regression paths: none confirmed. The 2026-11-30 penetration sample is
  cited as evidence in the spec, not as a confirmed regression.

# Human acceptance

- Visual review: not applicable.
- Gameplay review: not performed.
- Multiplayer review: not performed.
- Still unverified: every behavior claim in the spec; it is DRAFT and no
  implementation has run.

# Agent handoff context

- Owner: spec-rl-physics.
- Focus: spec and pass log.
- Files to check: `docs/specs/vehicles/rocket-league-physics-and-glb.md`,
  `docs/specs/vehicles/rocket-league-recovery-plan.md`.
- What another agent should not redo: do not create another RL physics pass-log
  spec; amend this one. Do not treat proposed events as existing.
- Next exact step: Phase 1 baseline on a pinned build, using the four existing
  scenarios in `devscripts/scenarios/`.

# Automatic evidence

- Branch/base/final: `checkpoint/one-checkout-condensation-20261111` / `f0dc4f7d` / not committed.
- Git status: new spec and changelog untracked; recovery plan modified; unrelated
  pre-existing modifications remain.
- Diff stat: recovery plan +3 lines; new spec.
- Build identity: none.
- Generation: none.
- Artifact: none.
- Journal path: none.
- Session ID: session-b151fbef9708.

# How to reverse

- Uncommitted source file: remove the added bullet in
  `docs/specs/vehicles/rocket-league-recovery-plan.md`.
- Deleted file: none.
- Committed change: `git revert <commit>` if later committed.
- Generated file: none.
- ABI/state/schema change: none.
- Reverse only files touched by this session. Preserve pre-existing changes.

# Related feature record

- Feature path: `docs/specs/vehicles/rocket-league-physics-and-glb.md`
- Issue: `issue-e5a086b0a441`
