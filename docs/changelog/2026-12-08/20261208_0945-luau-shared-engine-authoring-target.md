# Task

- Task ID: issue-5534074d9309
- Session ID: session-41324b1ecfe4
- Work session: work-7dcb7041dbaf
- Owner: luau-editor-spec
- Focus: Record the user's code-editor and Luau game-authoring decisions
- Summary: Updated the editor and scripting target contracts; recorded unresolved C++ extension and collaboration decisions.
- Status: Spec updated; implementation and runtime acceptance not performed.
- Date, time, timezone: 2026-12-08T09:45:55-05:00, America/New_York
- Branch: codex/creative-studio
- Base commit: b10ab757e193525c8c6cd9db005939e8d58847dc
- Final commit: not committed

# Pre-existing changes

- The shared checkout already contained extensive unrelated edits in config,
  source, docs, and issues. They were preserved.
- `docs/specs/mods/luau-scripting.md` already contained unrelated changes to
  `R-LUAU-EDIT-01`, the API table, the implementation decision section, the
  migration section, and RPG authoring outcome. Those edits were not authored
  or changed by this task.
- The task added edits only to the code-editor and Luau specifications, the
  canonical event-domain row for the new mismatch diagnostic, and this
  changelog.
- The shared issue `issue-5534074d9309` received a design proposal linked to
  user context `ctx-24f4ce201a71`.

# Requested behavior

Use the user's answers to define a reusable code editor and a powerful Luau
game-authoring engine. The editor should work inside MiMITA and external tools
against the same on-disk source. Luau should compose common engine capabilities
for complete games, with normalized inputs, live safe-boundary updates,
observable failures, and visible/forkable engine source. The user also directed
that implementation status and operational limits belong in issues/evidence,
and that authored gameplay numbers are not silently clamped.

# Decision record

## Change: Define code editing as one reusable shared creator surface

- Problem and observed evidence: The previous editor target emphasized an
  in-game workspace and a bounded sample place. User context
  `ctx-24f4ce201a71` calls for a shared surface embedded by multiple editors,
  files that external tools and AI can edit, and Luau authoring for complete
  games.
- Options considered:
  1. Keep a separate script editor in each creator tool — rejected because it
     duplicates document, command, and preview behavior.
  2. Keep the code editor as an isolated scratchpad — rejected because the user
     wants project source on disk and one source identity across tools.
  3. Use one project-backed document/command surface and common engine event
     and action APIs — chosen.
- Why this option: It makes editor buttons, terminal commands, and AI actions
  call the same owners while preserving the user's ability to edit or fork the
  source.
- Falsifiable check: Open one project script in-game and externally, save an
  edit from each path, and verify the same source hash/revision and safe-boundary
  activation. Verify collaboration hash mismatch is surfaced before overwrite.
- Rollback: Revert the added target sections and decision entries in the two
  spec files; preserve unrelated pre-existing edits.

# Specification alignment

- Current specification paths:
  `docs/specs/creator-tools/code-editor.md`,
  `docs/specs/mods/luau-scripting.md`, plus the linked world-project, input,
  networking, replay, distribution, Creator Studio, hot-reload, and performance
  contracts.
- Exact requirements: shared on-disk files; embedded/external editing; blank
  project creation; terminal-first commands reused by GUI actions; full-game
  composition; common touch/event/action semantics; normalized input; tick-aware
  waits; automatic live reload at a safe boundary; visible diagnostics; public
  script provenance; hash-aware collaboration; visible/forkable C++ sources;
  no silent clamps for authored gameplay/physics values.
- Why the change follows the specification: it records the user's new product
  decisions in the editor and Luau decision logs and links implementation status
  to the issue/evidence system.
- Conflicts or decisions: The safe, reviewable mechanism for extending C++ and
  publishing `lua.expose` remains open. Live collaboration voting/merge
  authority also remains open. Existing runtime resource budgets and the
  machine-safety boundary need reconciliation with the user's “spec has no
  limits” principle before the specs can be called agreed.

# Exact implementation changes

## File: `docs/specs/creator-tools/code-editor.md`

- Added reusable embedded editor, disk-backed source, external/AI editing,
  terminal-first shared command semantics, API/source visibility, script
  provenance, and collaboration hash/recovery behavior.
- Added whole-game composition, common event/action, physics, normalized-input,
  safe reload, and loud-error target behavior.
- Added a collaboration hash-mismatch bad event and open decisions for the C++
  extension model and collaboration authority.
- Changed the status label to describe the target contract without saying which
  implementation behaviors are pending.

## File: `docs/specs/mods/luau-scripting.md`

- Reframed Luau as the readable composition surface for complete games over a
  visible/forkable engine.
- Added common event/action authoring, normalized input, event-driven updates,
  shared diagnostics/docs, provenance, and collaboration targets.
- Recorded that authored gameplay/physics values are not silently clamped.
- Changed the status label to the target contract and routed implementation
  state/operating evidence to issues and evidence records.

## File: `docs/architecture/naming/canonical-names.md`

- Added `code_editor.collaboration.hash_mismatch` to the canonical code-editor
  event domain because the editor spec uses it to prove visible conflict
  detection.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/specs/creator-tools/code-editor.md` | DRAFT editor and project authoring contract | Expanded shared engine-authoring target | Record user decisions | Revert this task's added sections and decision entry only |
| `docs/specs/mods/luau-scripting.md` | DRAFT scripting contract | Expanded full-game composition target | Record user decisions | Revert this task's added sections and decision entry only |
| `docs/architecture/naming/canonical-names.md` | Code editor event families | Includes collaboration hash mismatch | Keep event naming canonical | Remove only the added event name |
| `docs/changelog/2026-12-08/20261208_0945-luau-shared-engine-authoring-target.md` | absent | this record | Required session trace | Remove this changelog only if reverting the complete session |

# Contract / ABI changes

- Contract: specification-only target changes; no code, ABI, or runtime changes.
- Version bump: none.
- Compatibility: C++ extension and collaborative merge semantics remain open.
- Reverse: revert only this task's specification additions.

# Validation

- Focused skill paths and results: read
  `docs/skills/spec-behavior-review-v1.md`,
  `docs/skills/documentation-checker-v1.md`,
  `docs/workflows/spec-first.md`, and `docs/specs/README.md`; reviewed the
  linked owner specs for projects, input, networking, replay, distribution,
  Creator Studio, hot reload, and performance.
- Tests and exact commands: no tests added or run.
- Spec validation: `python devscripts/spec-lint.py --changed --json` reported
  pre-existing missing event references for draft `R-LUAU-EDIT-01`, a
  pre-existing missing falsifier/config/events in `R-COORD-BUILD-WINDOW-01`,
  and pre-existing missing map-editor event references. No code/runtime
  validation was performed.
- Build status: no build requested or run.
- Runtime or hot-reload evidence: none; this change defines desired behavior.
- Human acceptance: design choices remain for the user, especially C++
  extension registration and whether operational/resource limits belong only
  in issues/evidence.

# Measured evidence

- Before values: not measured for this design task.
- After values: not measured for this design task.
- Timestamps, tick/frame/network measurements: none.

# Regression review

- Regression entry appended: no.
- Why this is or is not a confirmed regression: no runtime behavior changed.
- Related regression paths: none.

# Human acceptance

- Visual review: not performed.
- Gameplay review: not performed.
- Multiplayer review: not performed.
- Still unverified: the user must resolve the open C++ extension and safety
  boundary choices before these target specs can be marked agreed.

# Agent handoff context

- Owner: user/design review, then code-editor, Luau, world-project, input,
  networking, and distribution owners for their sections.
- Focus: resolve the open extension and collaboration model, then reconcile
  resource/safety limits with the spec-versus-issue separation.
- Files to check: the two updated specs and linked owner specs.
- What another agent should not redo: restate this user's settled product
  decisions or overwrite unrelated Luau spec changes.
- Next exact step: ask the user to choose the C++ exposure model and clarify
  which runtime safety/resource bounds remain normative in specs.

# Automatic evidence

- Branch/base/final: `codex/creative-studio` / `b10ab757e193525c8c6cd9db005939e8d58847dc` / uncommitted.
- Git status: shared checkout contains many unrelated dirty paths; submodule
  `external/libjuice` status was inaccessible from this sandbox. All unrelated
  changes were left intact.
- Session ID: `session-41324b1ecfe4`; work session `work-7dcb7041dbaf`.
- Build identity, generation, artifact, journal: none; no build or runtime run.

# How to reverse

Revert only the sections and Decision log entries added by this task in the
two specs, plus the new event-domain entry in canonical names. Preserve the
existing unrelated spec edits and the shared issue's append-only design
discussion.
