# Task

- Task ID: `touch-remote-pointer-toggle`
- Session ID: `session-d3780a5dd1fa`
- Owner: `mobile-controls-toggle`
- Focus: Define the first on-screen controls slice for remote-desktop play.
- Summary: Recorded a pointer-operable toggle/movement/look target in a draft input spec and linked the user's exact report to the existing mobile-controls issue.
- Status: Spec and issue updated; implementation, build, runtime proof, and human acceptance remain pending.
- Date, time, timezone: 2026-12-08T16:26:00Z, UTC
- Branch: `codex/creative-studio`
- Base commit: Not captured; shared checkout had unrelated active edits.
- Final commit: Not committed.

# Pre-existing changes

- Exact status output: `git -c diff.ignoreSubmodules=all status --short` showed a heavily modified shared checkout across config, dev-loop, scenario, spec, source, issue, and changelog paths before this work was finished. `git status` without `-c diff.ignoreSubmodules=all` could not enter `external/libjuice` due permission denied. Unrelated edits were left untouched.
- Files not created or modified by this session: all pre-existing changed paths except the appended/updated mobile-controls issue content and new spec/changelog described below.

# Requested behavior

> we should make a on screen htton that you can press that enables or disables mobile controls bc I'm on remote desktop and can't move or aim or anything so we can start there

# Decision record

## Change: Specify remote-desktop virtual controls as the first usable path

- Problem and observed evidence: User cannot move or aim while using remote desktop. `python devscripts/evidence-watch.py list --json` returned no live MiMITA process. Repository inspection found no implemented virtual touch controls; `InputCommandSystem` currently exposes keyboard actions and a keyboard-derived move vector, while `InputRouter` owns cursor look. Existing canonical capability issue: `issue-3fa886e967d7`.
- Options considered:
  1. Add only a visible toggle - rejected because there are no controls to show, so it would not restore movement or aiming.
  2. Specify a pointer-operable movement/look surface and visible toggle through existing shared owners - chosen.
  3. Treat the request as native Android/iOS touch implementation - rejected for the first slice because the stated immediate use is remote desktop on the current Windows build; pointer proof must remain distinct from native-touch proof.
- Why this option: It addresses the stated immediate barrier while keeping a single input/action owner and preserving native touch/mobile as a separate platform and proof claim.
- Falsifiable check: A visible pinned Windows client must show toggle transitions, movement/action normalization, correct-direction look deltas, and release cleanup in its exact runtime journal; 100 samples must meet the spec's p95 input latency targets. No such run was performed in this session.
- Rollback: Revert only the new draft spec. Issue history and context are append-only; any correction must be appended as a superseding decision.

# Specification alignment

- Current specification paths: `docs/specs/input/input-router.md`, `docs/specs/input/host-window-capability.md`, `docs/specs/gui/guiv2.md`, `docs/architecture/accessibility/accessibility.md`.
- Exact requirements: GUI presentation is JSON-defined; named actions are shared; input adapters normalize rather than own gameplay; camera look remains with `InputRouter`.
- Why the change follows the specification: New draft `docs/specs/input/touch-controls.md` identifies the existing owners, proposes one shared movement/look/action path, and separates remote pointer evidence from native touch evidence.
- Conflicts or decisions: The existing input/action path does not yet expose all required non-keyboard actions or analog movement/look. A separate active task is editing `docs/specs/input/input-router.md`; that file was not edited. GUI/input owner review and open decisions remain pending.

# Exact implementation changes

## File: `docs/specs/input/touch-controls.md`

- Lines/functions/headings: New draft; evidence contract, owner map, desired behavior, rule `R-INPUT-VIRTUAL-CONTROLS-01`, acceptance, open decisions, and decision log.
- Old content or behavior: No dedicated virtual-controls spec existed.
- New content or behavior: Defines a state-labeled on-screen toggle, click-drag pointer movement and look, context-aware named actions, interruption cleanup, JSON presentation, and separate native-touch acceptance.
- Reason: Preserve the user's remote-desktop use case as a concrete first path without asserting mobile support.

## File: `docs/issues/capability/20261204-add-usable-touchscreen-controls-for-mobile-gamep-issue-3fa886e967d7.md`

- Lines/functions/headings: Append-only exact user quote and suggestion; issue context updated with Windows remote-pointer first stage, native-touch second stage, evidence, risks, and proof expectations; added task `touch-remote-pointer-toggle`.
- Old content or behavior: Issue held a broad touch-first goal with the initial platform and gameplay mode open.
- New content or behavior: The issue now tracks remote-pointer usability separately from native touch and mobile platform proof.
- Reason: Reuse the canonical issue and preserve the exact report.

# Validation

- Focused review: `docs/skills/spec-behavior-review-v1.md`; reviewed input-router, host-window capability, GUI v2, accessibility, and current input owner declarations.
- Tests and exact commands: No tests run. `python devscripts/spec-lint.py --changed --json` returned no errors or warnings; the new draft rule reports pending config/events under `issue-3fa886e967d7` as expected.
- Build status: No build requested; no source or config inputs changed.
- Runtime or hot-reload evidence: None. Live process discovery returned an empty process list.
- Output files: `docs/specs/input/touch-controls.md`; `docs/issues/capability/20261204-add-usable-touchscreen-controls-for-mobile-gamep-issue-3fa886e967d7.md`.

# Human acceptance

- Visual review: Not performed; no live game was running.
- Gameplay review: Not performed.
- Multiplayer review: Not applicable to this draft-only step.
- Still unverified: Actual button/control implementation, exact GUI action API, input-owner agreement, build, runtime behavior, remote-desktop usability, and native device support.

# Agent handoff context

- Owner: `mobile-controls-toggle`
- Focus: Continue `issue-3fa886e967d7` with the on-screen remote-pointer slice.
- Files to check: `docs/specs/input/touch-controls.md`, `docs/specs/input/input-router.md`, `docs/specs/gui/guiv2.md`, `src/input`, `src/gui`, `config/gui`.
- What another agent should not redo: User quote and evidence are already linked to the canonical issue; do not create a duplicate mobile-controls issue or implement a parallel input path.
- Next exact step: Get GUI/input owner review for the action API and pointer-capture contract, resolve first mode/action mapping, then implement one independently buildable pointer-control slice using the approved root dev-loop build process.
