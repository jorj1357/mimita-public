# RPG editor actor blocker investigation

- Session: rpg-editor
- Issue: issue-e449b56a4e8b
- Status: source changes made; build and live GUI proof pending.
- Rule: R-MAP-EDITOR-AUTHORED-ACTOR-01

## Decision record

Problem: source gated placed-actor rendering on selection, omitted actor children from the recursive Explorer, and omitted blur commits in the actor inspector. Preview animation received camera facing.

Options: retain the current selection gate and require reselection, which leaves the reported visibility defect. Add a separate actor tree or input system, which duplicates existing owners. Use the existing registry, Explorer traversal, input state and preview owner.

Chosen: reuse the existing owners and authored yaw. This keeps the patch local to the editor. Falsifiable check: after spawning an actor, deselect it and orbit the front, expand its children, edit health via Enter and blur, undo, save and reopen. Compare journal events and screenshots.

## Changes

- src/mapeditor/map-editor.cpp now traverses authored actor children under the actor, handles its expansion arrow, previews enabled actors regardless of selection, passes authored facing to preview animation, and commits inspector blur before selection changes.

## Evidence and limits

- Source inspection and git diff --check passed.
- Prior generation 1555 scenario 20261224_185513 reported 20/20 assertions. It did not prove these reported GUI failures fixed.
- Build request build-request-92aa080e42c4 waited for an existing approved request. No new build or runtime proof was obtained.
- Material picker and shared control audit remain open. Human visual acceptance remains open.
- Review: docs/skills/spec-behavior-review-v1.md identified missing selection-independent rendering, actor child traversal and blur commit. Runtime review remains required.

## Source excerpts

src/mapeditor/map-editor.cpp:5487–5493
Before: actor children were emitted by the root attachment loop.
After: `appendChildren(appendChildren, "authored_actor", actor.id);`

src/mapeditor/map-editor.cpp:16625–16631
Before: `preview.update(1.0f / 60.0f, camera.front);`
After: `preview.update(1.0f / 60.0f, facing);`

src/mapeditor/map-editor.cpp:17809–17813
Before: `st.focused = uiTextInputRenderScreen(`
After: `if (wasFocused && !st.focused)` followed by
`commitActorFieldInput("actorfield:" + key);`

New bug records: issue-874ff6b0ea52, issue-97d543e55714,
issue-d021422a7e40, issue-02f89e125e0b, issue-6763a6b7e630,
issue-005dff40e832. Each records reproduction and proof requirements.
