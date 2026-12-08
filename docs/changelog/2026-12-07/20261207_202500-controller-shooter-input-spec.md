# Task

- Task ID: controller-shooter-input-spec
- Session ID: session-c79422195a26
- Owner: controller-input-spec
- Focus: input specification
- Summary: Added a draft contract for editable shooter controller controls and a shared normalized input path.
- Status: documentation complete; behavior remains proposed and unverified
- Date, time, timezone: 2026-12-07T20:25:00Z, UTC
- Branch: codex/creative-studio
- Base commit: 85edd64bb811f53c4cd04ce12a2ecf770c0998be
- Final commit: not committed

# Pre-existing changes

- Exact status output: repository had concurrent edits in naming, issue records, creator/editor specs, and other changelogs/handoffs. Those files were preserved.
- Files not created or modified by this session: all files outside `docs/specs/input/input-router.md`, the issue discussion for `issue-22e043046cd0`, and this changelog.

# Requested behavior

Create an editable controller profile for shooter gameplay, with customizable look sensitivity and normalization, and a path toward controller-driven menus, text entry, mobile, and future input sources.

# Decision record

## Change: Draft the shooter controller profile in the shared input-router spec

- Problem and observed evidence (run/issue link): `GamepadInput` currently owns vehicle-focused bindings in `config/input/gamepad.json`; `InputRouter` is the shared input owner. The existing cross-device capability issue is `issue-22e043046cd0`. No runtime controller-shooter behavior was verified.
- Options considered:
  1. Create a second shooter-specific poller — rejected because it duplicates device sampling and conflicts with the existing shared input owner.
  2. Extend the existing router contract with a clearly marked draft profile — chosen because it describes the target and routes later implementation through existing owners without claiming the feature exists.
- Why this option: it preserves the user's proposed layout, makes numeric tuning explicit, and leaves undecided choices open for evidence-based playtesting.
- Falsifiable check (event or metric that proves it worked): a future visible TDM run must show normalized move/look/action events matching the saved bindings, including deadzone, signed sensitivity, ADS scaling, and context isolation. This documentation change alone does not pass that behavior check.
- Rollback: remove the added draft section from `docs/specs/input/input-router.md` and the corresponding issue discussion entry.

# Specification alignment

- Current specification paths: `docs/specs/input/input-router.md`; `docs/specs/binds/binds.md`; `docs/architecture/accessibility/accessibility.md`; `docs/specs/cross-platform/cross-platform-support-program.md`.
- Exact requirements: one normalized input/action owner; backend-neutral device tokens; editable bindings; explicit context routing; staged device support.
- Why the change follows the specification: it reuses InputRouter and GamepadInput and labels unimplemented behavior as draft with an evidence contract.
- Conflicts or decisions: default look curve/ramping, optional double-tap dash, spare bindings, settings persistence scope, and text-entry method remain open.

# Exact implementation changes

## File: `docs/specs/input/input-router.md`

- Lines/functions/headings: added “DRAFT — Shooter controller profile and scalable input normalization” and rule `R-INPUT-GAMEPAD-SHOOTER-01`.
- Old content or behavior: the input spec described shared normalization and current vehicle-oriented gamepad capture/bindings but no shooter profile.
- New content or behavior: proposed shooter map, JSON shape, radial stick normalization, editable signed sensitivity multipliers, menu navigation modes, evidence contract, open decisions, and migration phases.
- Reason: preserve the requested controller design as a reviewable target that future implementations can test.
- Why unrelated behavior is preserved: no source, config, runtime, or existing vehicle profile was changed.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/specs/input/input-router.md` | No shooter controller contract | Draft contract added | Record requested layout and target behavior | Remove the added section |
| `docs/changelog/2026-12-07/20261207_202500-controller-shooter-input-spec.md` | Absent | This session record | Required session history | Remove this changelog if the session is rolled back |

# Contract / ABI changes

- Contract: documentation-only draft; no runtime contract changed.
- Version bump: none.
- Compatibility: no executable or config consumer changed.
- Reverse: remove the draft section.

# State / schema changes

- Domain: controller profile (example only).
- Old schema: existing `config/input/gamepad.json` remains unchanged.
- New schema: illustrative target JSON only; not implemented.
- Migration: future implementation must define a reviewed schema migration before replacing existing gamepad ownership.
- Reverse: discard the example; no persisted data was written.

# Validation

- Focused skill paths and results: applicable repository spec and issue workflows reviewed.
- Tests and exact commands: no tests run; this change only documents a proposed behavior.
- Build status: no build requested or run.
- Runtime or hot-reload evidence: none; controller shooter behavior is unverified.
- Output files: `docs/specs/input/input-router.md`; issue discussion on `issue-22e043046cd0`.

# Measured evidence

- Before values: not measured.
- After values: not measured.
- Timestamps: 2026-12-07 UTC.
- Tick/frame/network measurements: none.

# Regression review

- Regression entry appended: no.
- Why this is or is not a confirmed regression: documentation-only proposal; no regression observed.
- Related regression paths: none identified.

# Human acceptance

- Visual review: not performed.
- Gameplay review: not performed.
- Multiplayer review: not performed.
- Still unverified: all proposed controller behavior and settings UI.

# Agent handoff context

- Owner: `context-bus` owns the existing cross-device capability issue.
- Focus: implementation planning and owner review of the draft.
- Files to check: `docs/specs/input/input-router.md`, `src/input/gamepad-input.cpp`, `src/input/input-router.cpp`, `config/input/gamepad.json`, `config/input/binds.json`.
- What another agent should not redo: the initial mapping and normalization contract are recorded in the input-router spec.
- Next exact step: resolve first-slice open decisions with controller owners, then implement profile schema and prove it through a visible TDM run.

# Automatic evidence

- Branch/base/final: `codex/creative-studio` / `85edd64bb811f53c4cd04ce12a2ecf770c0998be` / uncommitted.
- Git status: concurrent work exists; this session preserved it.
- Diff stat: one spec addition plus this changelog; the issue discussion is recorded in the coordination issue store.
- Build identity: none.
- Generation: none.
- Artifact: none.
- Journal path: none.
- Session ID: `session-c79422195a26`.

# How to reverse

Remove the inserted draft section from `docs/specs/input/input-router.md`; leave unrelated concurrent changes intact.

# Related feature record

- Feature path: `issue-22e043046cd0` (any-device normalized input for gameplay and creator tools).
