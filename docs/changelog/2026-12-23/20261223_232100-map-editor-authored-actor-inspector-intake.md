# Map Editor authored actor inspector intake

- Task ID: work-9ae65ddfaee3
- Session ID: session-1471aa5da09b
- Owner: map-editor-actor-object-properties
- Issue: issue-e449b56a4e8b
- Context: ctx-aaae833ff252
- Date: 2026-12-23

# Decision record

## Change: Capture the authored actor editor request

- Problem and evidence: The Map Editor already creates an authored actor through root Add Object → Actor. Its inspector has preset, behavior and avatar cycling buttons, an Enabled toggle and an Animate rig button. It does not expose the preset's supported fields as individually editable controls in a scrollable property stack. The authored actor preview and preset references already have specification owners.
- Options considered:
  1. Add a parallel actor or preset data model. Rejected because it would duplicate `MapConfigRegistry`, actor preset, avatar and animation ownership.
  2. Change the existing authored actor and inspector path. Chosen as the implementation direction, subject to a durable spec update and file coordination.
  3. Treat the existing Add Object entry and cycle buttons as complete. Rejected because they do not meet the requested editable-field and scrollable-box behavior.
- Why this option: It keeps map actor identity and preset/avatar/animation data in their existing owners while expanding the current authoring UI.
- Falsifiable check: A pinned Map Editor run must create one actor from Add Actor; each supported field must edit and validate independently; the property stack must scroll; save/reopen and undo/redo must preserve and restore values; the actor preview must reflect supported body edits.
- Rollback: Revert only the future actor inspector and spec changes associated with `issue-e449b56a4e8b`.

## Current state

Created `docs/issues/capability/20261224-map-editor-authored-actor-spawning-and-editable--issue-e449b56a4e8b.md` and linked user context `ctx-aaae833ff252`. No source or spec implementation changes were made in this intake. `evidence-watch.py list --json` found no visible checkout runtime. Existing uncommitted Script attachment changes touch `src/mapeditor/map-editor.cpp` and `docs/specs/entity-editor/entity-editor.md`; a coordination question was sent to `codex-map-script-editor` before editing either path. Clarification was requested about limb editing (body part/model/cosmetic vs pose/animation) and whether the existing Add Object → Actor location should be made obvious or a separate always-visible button is wanted.

No build, runtime proof, visual review or human acceptance is claimed.
