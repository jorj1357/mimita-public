# Map Editor numbered transform tools

# Task

- Task ID: session-b6702e3012c8
- Session ID: session-b6702e3012c8
- Owner: codex-editor-controls
- Focus: explain editor status and make the Map Editor shortcut requirement exact
- Summary: Traced the 1–4 mode path. The selector currently belongs to the
  Animation Editor open state; the general transform rule lacked explicit
  number bindings. Added the requested focus-scoped 1–4 behavior to that rule
  and linked it to the Map Editor issue. No source/config changed.
- Status: requirement and issue recorded; Map Editor code implementation and
  runtime proof remain open
- Date, time, timezone: 2026-12-08T05:30:00Z
- Related issues: `issue-848a5ba01470`, `issue-f671d8d149fd`
- Context: `ctx-721ac60459c0`

## Decision record

**Problem and evidence.** `R-MAP-EDITOR-TRANSFORM-01` requires direct keyboard
shortcuts but did not assign the keys. Source has a shared gizmo enum and move,
scale, and rotate gesture branches. The four-button toolbar is in the animation
editor panel, and `MapEditor::onKey` handles `1`–`4` only under
`mAnimationOpen && !wantsTextInput()`. The general Map Editor therefore has no
numbered route to those existing transform modes. The preceding written spec
also explicitly deferred editable GLB rotation/scale to a later slice.

**Options considered.** Add new transform implementations (rejected because
the enum and gestures already exist); route the same modes through the main Map
Editor toolbar and focused key handling (chosen); leave the key mapping vague
(rejected because it permits the same animation-only control to be mistaken
for general map editing).

**Chosen behavior.** `1` selects with a cursor/box and hides transform handles;
`2` selects Move; `3` selects Scale; `4` selects Rotate. Exactly one tool's
handles are visible. The main Map Editor consumes these digits only when it
owns focus and no text input/control owns them; the Animation Editor retains
its own focus-scoped controls.

**Falsifiable check.** For a block, GLB node, and weapon pickup, each key shows
only its matching tool; Select click/box selection works; focused text fields
retain typed digits; moving/rotating/scaling previews, saves, undoes, reopens,
and matches the Play Test geometry/collision revision. No such runtime test was
run in this documentation-only activation.

## Files changed

- `docs/specs/entity-editor/entity-editor.md` — exact key mapping, input focus
  ownership, acceptance, and decision rationale.
- `docs/issues/improvement/20261120-map-editor-feature-slices-through-proof-issue-848a5ba01470.md` — appended the source-backed behavior gap and requested mapping.

## Validation

- Source comparison: `mGizmoMode` and gesture handling already exist; the
  numbered toolbar/key handling are animation-editor scoped.
- `python devscripts/spec-lint.py --changed --json`: run before completion;
  report errors/warnings.
- `git diff --check` on changed paths: run before completion.
- `docs/skills/spec-behavior-review-v1.md` review: compared spec, code, and
  runtime availability; no live editor client was running, so visual behavior
  is unknown. No build or source edit was made.
