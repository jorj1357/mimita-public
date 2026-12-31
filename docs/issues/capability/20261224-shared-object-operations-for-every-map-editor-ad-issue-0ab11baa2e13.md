# issue-0ab11baa2e13: Shared object operations for every Map Editor Add Object kind

## Human report (verbatim, immutable)

> how do we do that  thing so thats how it works but for like everthing 
> 
> likea general set of object operations 
> i want to do that  how come its not liek that right now 


## Agent suggestion

### 2026-12-24T21:57:51.923Z — object-operations-plan

Implementation order for R-MAP-EDITOR-OBJECT-OPERATIONS-01:
1. Inventory the actual Add Object registry and existing owners. Define supported operation and relationship capabilities per kind. Cover attachments, ropes/constraints, GUI nodes, scripts, values, folders and other authored objects. Keep stable kind/ID references.
2. Put validation and dispatch in one shared operation path used by GUI, commands and Luau. Reuse existing storage and runtime owners. Validate cycles, parent kinds, missing IDs and transforms before mutation. Preserve world transforms with inverse parent matrices; reject unrepresentable transforms.
3. Route Explorer drops to the same operation, with clear spatial-parent, folder-membership and root actions. Define rope hierarchy separately from its two endpoint references and prove runtime constraints. Preserve undo/redo and save/reopen.
4. Run the declared operation matrix against every kind. Independently compare resulting world transforms, references, serialized state and runtime outcomes. Exercise actual GUI drag/drop plus command/Luau parity; negative controls must fail if mutation is bypassed. Record bounded events from actual owners, pinned journals and visual acceptance.
Preserve active actor-part work and coordinate shared map-editor.cpp edits. Keep unproven kinds open.

## User context

### 2026-12-24T22:00:31.267Z — object-ops-clarification

<!-- user-context:ctx-fb6b07479338 -->
Context: `ctx-fb6b07479338`
Source reference: `codex-object-hierarchy-clarification-20261224`

```text
and then this will make it so 

actor limb = part
rope = parent like any other object
rod = paretn even tho i vnever tested it 
attachment = parent like any other objcet
drag and drop any object into any other thing bc infintie child/parent 
etc

or whatm issing to do that
```

## Agent suggestion

### 2026-12-24T22:00:54.469Z — object-ops-clarification

User clarification codex-object-hierarchy-clarification-20261224: actor limbs should be general editable parts, and Rope, Rod and Attachment should all be hierarchy parents and children. Explorer must allow dropping any authored object on any other authored object with arbitrary nesting. Reject cycles and invalid transforms. Preserve rig bindings, stable IDs and independent constraint endpoints. Folder organization remains separate. Implement mixed-kind nesting, inherited frames for non-spatial parents, undo/save/reload and GUI/command/Luau parity. Verify Rope and Rod runtime behavior under parent-frame edits and endpoint movement. This extends the existing handoff; it remains unimplemented.

## Research finding (test)

### 2026-12-31T00:40:09.226Z — game-authoring-plan

Finding: `finding-c124568161a1` (pass)

Generation 1722 run 20261231_003920: editor.request world.group_model and world.set_primary now execute through MapEditor; PASS 11/11 scenario game_authoring_shape_request_v1. Remaining shared-op gaps (universal parenting, Explorer model rows/arrow, copy/paste, reparent rotation/scale) remain.

Data: {
  "collected_utc": "2026-12-31T00:40:09.078Z",
  "commit": "6cf2756ca031fc8001464703d0a2de12dcecc983",
  "dirty": true,
  "file_sha256": "b2a0e0db35958a1f98fe0fbb1139de33acfb8c1c33cff1e0e3d4b47e4aba5fce",
  "generation": 1722,
  "path": "devscripts/scenarios/game_authoring_shape_request_v1.json",
  "run_id": "20261231_003920"
}
