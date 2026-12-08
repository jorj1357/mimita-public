# Task

- Task ID: controller-regression-plan
- Session ID: session-99ae6c7fb233
- Owner: controller-regression-plan
- Focus: controller regression and proof plan
- Summary: Expanded the input spec with a reusable cross-device conformance suite and mandatory regression routing.
- Status: proposed test contract documented; implementation and runtime proof remain open
- Date, time, timezone: 2026-12-07T21:14:00Z, UTC
- Branch: codex/creative-studio
- Base commit: 85edd64bb811f53c4cd04ce12a2ecf770c0998be
- Final commit: not committed

# Pre-existing changes

- Exact status output: shared checkout contained other agents' ongoing edits; those were preserved.
- Files not created or modified by this session: source and config files; no controller implementation was changed.

# Requested behavior

Define how the proposed controller bindings can be implemented, tested, proven, and protected by reusable regression tests across input devices.

# Decision record

## Change: Add shared conformance and proof gates to the input spec

- Problem and observed evidence (run/issue link): `issue-22e043046cd0` tracks normalized input. `GamepadInput::setVirtualState` and the `gamepad_virtual` command currently use vehicle-shaped values; scenario recording/replay is an existing path but does not by itself prove physical controller mapping or feel.
- Options considered:
  1. Create separate gameplay test logic for every controller/device — rejected because it can let action meaning drift across adapters.
  2. Use one versioned conformance suite for shared action semantics, layered with physical adapter and visible integration proof — chosen because the same cases can guard every adapter while preserving device-specific hardware checks.
- Why this option: it separates what pure math/schema tests can prove from adapter mapping, live gameplay, and human usability evidence.
- Falsifiable check (event or metric that proves it worked): future implementation must pass the mapped suite for its changed area, show no related bad events, and provide a pinned visible TDM run plus a physical-controller review for the first shooter slice.
- Rollback: remove the regression-system sections added to `docs/specs/input/input-router.md` and its linked issue proposal.

# Specification alignment

- Current specification paths: `docs/specs/input/input-router.md`; `docs/specs/dev-loop/scenario-input-recording.md`; `docs/specs/dev-loop/quality-gates.md`; `docs/specs/dev-loop/search-and-reference-coverage.md`.
- Exact requirements: shared normalized actions, fixed-tick action edges, visible runtime proof for user-facing behavior, and no device-specific duplicate gameplay semantics.
- Why the change follows the specification: it defines reusable checks and keeps each evidence tier explicit; the proposed checks are not reported as passing.
- Conflicts or decisions: implementation artifacts, adapter injection, and event additions remain proposed and require the implementation issue/owners to resolve.

# Exact implementation changes

## File: `docs/specs/input/input-router.md`

- Lines/functions/headings: added “Regression system: prove the shared contract once, then every adapter,” “Mandatory regression routing,” and “Regression artifact and status ledger.”
- Old content or behavior: the draft described controller controls and broad acceptance phases but did not specify reusable conformance coverage or path-based mandatory regression selection.
- New content or behavior: shared case families, radial deadzone reference behavior, layered proof tiers, minimum regression routing by changed area, evidence pinning, artifact proposal, and evidence-status vocabulary.
- Reason: prevent later input adapters and controller changes from silently breaking established actions.
- Why unrelated behavior is preserved: no runtime/source/config behavior changed.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/specs/input/input-router.md` | No shared controller conformance contract | Regression and proof plan added | Make future input work regression-safe | Remove the added subsections |
| `docs/changelog/2026-12-07/20261207_211400-controller-input-regression-contract.md` | Absent | This session record | Required session history | Remove only if rolling back this session |

# Contract / ABI changes

- Contract: documentation-only proposal; no runtime contract changed.
- Version bump: none.
- Compatibility: no executable/config consumer changed.
- Reverse: remove the added proposal.

# State / schema changes

- Domain: proposed controller conformance suite and result record.
- Old schema: no such artifacts implemented.
- New schema: example paths and fields are proposed only.
- Migration: implementation issue must define the concrete suite schema before adding it to a mandatory gate.
- Reverse: remove the proposed paths and requirements.

# Validation

- Focused skill paths and results: existing scenario replay and quality-gate contracts reviewed; current input adapter and virtual-gamepad owners inspected.
- Tests and exact commands: no tests run; this change defines future tests.
- Build status: no build requested or run.
- Runtime or hot-reload evidence: none; controller shooter behavior remains unverified.
- Output files: `docs/specs/input/input-router.md`; coordination discussion on `issue-22e043046cd0`.

# Measured evidence

- Before values: not measured.
- After values: not measured.
- Timestamps: 2026-12-07 UTC.
- Tick/frame/network measurements: none.

# Regression review

- Regression entry appended: no.
- Why this is or is not a confirmed regression: this records a proposed prevention system; no controller regression was reproduced.
- Related regression paths: input-related history is linked through `issue-22e043046cd0`.

# Human acceptance

- Visual review: not performed.
- Gameplay review: not performed.
- Multiplayer review: not performed.
- Still unverified: all controller profile behavior and all proposed conformance checks.

# Agent handoff context

- Owner: `context-bus` owns the existing cross-device issue.
- Focus: agree and implement the first controller profile/schema slice, then establish the conformance suite.
- Files to check: `docs/specs/input/input-router.md`, `src/input/gamepad-input.cpp`, `src/input/input-router.cpp`, `src/input/input-frame.h`, `devscripts/scenarios/`, `config/input/gamepad.json`.
- What another agent should not redo: the proposed conformance case families and proof tiers are written in the input spec.
- Next exact step: agree the first profile schema and concrete adapter test seam; do not treat the current vehicle virtual-input command as shooter proof.

# Automatic evidence

- Branch/base/final: `codex/creative-studio` / `85edd64bb811f53c4cd04ce12a2ecf770c0998be` / uncommitted.
- Git status: concurrent checkout work exists and was preserved.
- Diff stat: spec additions, issue discussion update, and this changelog.
- Build identity: none.
- Generation: none.
- Artifact: none.
- Journal path: none.
- Session ID: `session-99ae6c7fb233`.

# How to reverse

Remove the new regression-system sections from `docs/specs/input/input-router.md`; preserve other agents' concurrent changes.

# Related feature record

- Feature path: `issue-22e043046cd0`.
