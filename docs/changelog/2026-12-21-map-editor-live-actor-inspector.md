# Task

- Session ID: actor-inspector-20261221
- Owner: actor-inspector
- Issue: issue-1dda9a0f7b11
- Status: source implemented, build and runtime proof pending

# Changes

- `src/mapeditor/map-editor.h` and `src/mapeditor/map-editor.cpp` add live actor references to the object list and viewport picking.
- The inspector exposes identity, health, body parts and local RPG inventory. Other actors show inventory as unavailable when no inventory snapshot is available.
- Selection resolves identities each time, removes missing actors and prevents dragging, copying or deleting live actors.
- Selection and section changes emit actor inspection journal events.
- `docs/specs/entity-editor/entity-editor.md` records R-MAP-EDITOR-ACTOR-01.

# Decision record

Problem and evidence. The existing object list contains authored map objects and excludes runtime actors. The user requested selectable actors with expandable details.

- Persist live actors as map objects was rejected because their lifetimes belong to simulation and saving them would capture transient state.
- A separate actor editor was rejected because it duplicates selection and inspection UI.

Chosen option. Add read-only actor views to the existing map editor.

Why this option. It reuses current actor state and editor selection while keeping map saves independent.

Falsifiable check. In a pinned runtime select an NPC and player, expand each section, compare health and limbs to their live state, then despawn an NPC and confirm selection clears without saving a runtime actor.

# Validation

- `git diff --check` passed for the changed paths.
- Build request `build-request-7e6d64ad39ec` was approved before the final source edits. No build was started because the host reported sustained resource pressure.
- Compilation, runtime interaction and human acceptance remain unverified. Inventory for remote actors and NPCs is unavailable in this implementation.
