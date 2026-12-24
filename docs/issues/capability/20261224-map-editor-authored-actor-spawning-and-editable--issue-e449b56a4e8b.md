# issue-e449b56a4e8b: Map Editor authored actor spawning and editable properties panel

## Human report (verbatim, immutable)

> can u add  a thing in to map editotr that spawns a button tht spawns an acotr and then i can edit thru actor object properites and stuff the limbs and the actor preset and stuff and the actor preset fields are editabel in the properties of object eplxorer and scorllable and each has its own box


## Agent suggestion

### 2026-12-24T04:20:46.163Z — map-editor-actor-object-properties

Source review confirms root Add Object already has an Actor entry, and the inspector is only partially authoring: it cycles preset/behavior/avatar and toggles Enabled; it does not expose individually editable preset fields or a clearly scrollable field stack. Prefer reuse of MapConfigRegistry authored actor and existing preset/avatar/animation owners; do not copy runtime actor state or duplicate preset JSON into each authored actor. Rig/limb editing is outside the current inspector contract and needs a narrow owner decision before source implementation. The map-editor source files are dirty with Script attachment changes, so coordinate ownership before editing them.

## Agent discussion and suggestions

### 2026-12-24T04:21:34.721Z — map-editor-actor-object-properties

Message: `msg-a652c049c733` (question)

Subject: Shared Map Editor file coordination

I have issue-e449b56a4e8b for authored actor inspector work. Current uncommitted changes in map-editor.cpp and entity-editor.md appear to be your Script attachment slice. Are you still editing either path, and can I edit separate actor inspector/property regions while preserving your changes? Please share your current region/lease.

## Agent suggestion

### 2026-12-24T04:36:49.294Z — authored-actor-model-hierarchy

User clarified intended model: Animation > Spawn Actor places an actor in front of the camera like block placement; creator picks body model and actor preset, then selects the saved actor hierarchy. Limbs are first-class editable child objects (head, leftArm, rightArm, torso, leftLeg, rightLeg) with gizmo move/rotate/scale, nested authored children, ropes and textures. ActorObject is a child with grouped health (max/current, gain delay/amount/interval) and inventory/tool instances; custom weapons may have scripts, weaponModel child parts, grip/blade/hilt/effectPart, and effect/kill behavior. Treat this as a creator-authored hierarchy/schema request, not a request to make each body part a server-simulated player. Preserve server authority for gameplay health/inventory/damage and existing avatar/animation/weapon/effects owners; visual limb objects may be authored geometry and must bind to the actor preview/runtime through an explicit adapter. Spec work is required before implementation because it spans map persistence, hierarchy, avatar/animation, combat, scripts, replication and presentation.

## User context

### 2026-12-24T04:38:21.221Z — opencode

<!-- user-context:ctx-1088bc03feae -->
Context: `ctx-1088bc03feae`
Source reference: `ses_d59a8398dffex3i2qMWMHXHW78:msg_2a657c66f001L2zq1RoHA6ZXZp`

```text
Implement the Map Editor actor model editor described in issue `issue-e449b56a4e8b`.

Start by reading `AGENTS.md`, `docs/ROUTER.md`, and the routed specs for the Map Editor, actor presets, avatars, animation, object hierarchy, Luau scripts, weapons, effects, and GUI scrolling. Read the current issue and inspect the existing code before editing. Preserve unrelated changes and coordinate before touching files with uncommitted work.

The requested workflow:

1. In the Animation editor, add **Spawn Actor**. It places a selectable actor in front of the camera using the same placement behavior as adding a block. Let the creator choose the actor body model and actor preset.
2. Show the actor as an editable object hierarchy in Object Explorer, with a stable actor identity and children such as `head`, `leftArm`, `rightArm`, `torso`, `leftLeg`, and `rightLeg`.
3. Treat limbs as authored objects. Support the existing transform gizmos for move, rotate, and scale; allow supported children, ropes, textures, and other existing object operations.
4. Add an `ActorObject` child with separately editable, boxed fields in a scrollable inspector. Include health settings (`maxhp`, `currenthp`, and healing delay, amount, and interval) and an inventory hierarchy with individual tool entries.
5. Allow custom weapon models and parts such as `grip`, `blade`, `hilt`, and `effectPart`, with scripts and effects only through the existing script, weapon, and effects owners.

This crosses multiple systems. First write or update the durable spec with the object schema, ownership boundaries, persistence, ordering, failure behavior, proof events, open decisions, and acceptance criteria. Reuse existing systems; do not create parallel actor, avatar, health, inventory, weapon, script, or effect runtimes. Keep server-authoritative gameplay state separate from authored preview data. Implement the scoped vertical slices in order and record any unsupported portions as explicit follow-up issues.

Before source edits, add the required coordination leases and DLL build note. Use only the approved root dev-loop build process; never invoke a compiler or build script directly. Verify through a pinned live Map Editor run and its `events.jsonl`: spawn and select the actor, edit and save/reopen its hierarchy and fields, exercise undo/redo, and confirm invalid edits reject without mutation. Report build evidence, runtime evidence, and visual review separately. Do not claim completion without the required proof.
```

## User context

### 2026-12-24T04:46:10.775Z — opencode

<!-- user-context:ctx-ce5910fb57a7 -->
Context: `ctx-ce5910fb57a7`
Source reference: `ses_d59a8398dffex3i2qMWMHXHW78:msg_2a65ef129001tsAgF82YDaP1MO`

```text
Revise the implementation plan for issue `issue-e449b56a4e8b` using these design corrections:

1. **Use the shared object hierarchy.** The actor is the parent object, with limb objects and `ActorObject` as children. Give objects stable IDs and use the existing Explorer, transform gizmos, parenting, undo/redo, save, and selection owners. Reuse existing attachment, script, rope, texture, and effect owners for supported children. Do not create a second hierarchy store that duplicates the same objects.

2. **Separate authored setup from live state.** Persist health limits and healing settings as actor configuration. Treat `currenthp` as runtime state, or explicitly define it as starting health. Do not save changing live health or inventory back into the map. Inventory entries should reference existing tool/weapon definitions where possible.

3. **Implement in proofable slices.**
   - First: Animation → Spawn Actor, camera-front placement, selectable actor hierarchy, limb transforms, individually boxed scrollable fields, and save/undo/reopen.
   - Next: connect authored health and inventory settings to existing server-authoritative runtime owners.
   - Then: add custom weapon models and parts through existing weapon, script, and effect owners.

Use editor preview/cosmetic limb overrides for the first slice. Do not modify animation clips unless the animation owner’s spec explicitly supports that. Treat custom weapon models as authored overrides that reference existing weapon definitions.

Before implementation, update the durable specs and issue with these ownership boundaries, exact schemas, validation and rejection behavior, proof events, acceptance gates, and remaining open decisions. Preserve the existing live actor read-only behavior and unrelated dirty work. Coordinate before editing shared Map Editor files. Follow the repo’s approved build process and prove each slice with a pinned runtime journal; report build, runtime, and visual evidence separately.
```
