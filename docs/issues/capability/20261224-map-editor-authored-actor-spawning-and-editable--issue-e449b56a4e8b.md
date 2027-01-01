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

## User context

### 2026-12-24T18:25:38.412Z — opencode

<!-- user-context:ctx-5ae7f08db83b -->
Context: `ctx-5ae7f08db83b`
Source reference: `ses_d59a8398dffex3i2qMWMHXHW78:msg_2a94d3140001Y7OAKvrWBm8KKx`

```text
Implement ALL slices of the Map Editor actor authoring plan for `issue-e449b56a4e8b`.

Read AGENTS.md, docs/ROUTER.md, the issue, and the completed investigation plan. Use the verified code owners and decisions from that plan.

Work through every slice autonomously. Do not stop after Slice 1 or ask for approval between routine implementation steps.

## Slice 0 — Specs and coordination

Update the relevant specs and issue before source changes. Resolve remaining technical details from the existing code.

Preserve unrelated changes, coordinate shared file edits, and follow the repository's build authority rules.

## Slice 1 — Actor authoring

Implement Animation → Spawn Actor.

- Pick body model/avatar and actor preset.
- Spawn in front of the camera like a block.
- Select the new actor automatically.
- Show its hierarchy in Object Explorer.

Actor
  head
  torso
  leftArm
  rightArm
  leftLeg
  rightLeg
  ActorObject
    health
    inventory

Use the shared object hierarchy with stable IDs and parent references.

Every limb should support selection, move/rotate/scale gizmos, visibility, parenting, supported attachments, and editable properties.

Show each property in its own labeled box in a scrollable inspector.

Support save/reopen, undo/redo, copy/paste, and deletion through existing owners.

Implement cosmetic limb overrides on the existing avatar preview path. Preserve animation clips.

## Slice 2 — Health and inventory

Implement ActorObject configuration.

- maxhp
- starting_hp
- heal_delay_ticks
- heal_amount
- heal_interval_ticks
- inventory entries referencing existing weapon definitions
- initial count and slot where supported

Use the existing health inheritance chain when overrides are absent.

Connect these settings to authoritative Play Test actor spawning and health processing.

Healing uses fixed simulation ticks. Define damage reset, healing cadence, clamping, and interaction with existing healing sources.

Live currenthp and inventory changes must never be saved back into authored map configuration.

Prove actual runtime healing and starting inventory.

## Slice 3 — Custom weapons

Implement authored weapon model overrides using existing weapon definitions.

Support child parts such as:

- grip
- blade
- hilt
- effectPart

Allow existing scripts and cosmetic effects to attach through their current owners.

Connect supported model overrides to the existing weapon runtime.

Prove that a custom weapon can be equipped and used. Demonstrate a scripted effect attached to its model.

Keep weapon definitions, damage authority, scripts, and effects in their existing owners.

## Slice 4 — Complete limb materials and ropes

Investigate and implement the missing support identified in the plan.

- Render per-limb material/texture overrides through the avatar renderer.
- Allow ropes to reference actor limbs using the existing constraint owner where physically supported.
- Define how animated limb endpoints behave and which authority owns their transforms.
- Support editing these properties in Object Explorer.

If a requested physical behavior requires a new design decision, document the concrete options and complete the independent work first.

## Validation

Reject invalid references, duplicate IDs, cycles, invalid transforms, and invalid health values without changing the document or undo history.

Use the root dev-loop build process and required build notes. Never invoke compilers or build workers directly.

For each slice, capture pinned runtime evidence in events.jsonl.

Verify spawning, editing, saving, reopening, undo/redo, preview rendering, runtime healing, inventory, weapon behavior, textures, and supported rope behavior.

Read build postmortems and fix failures through the approved workflow.

## Completion

Update the issue and specs with actual results.

Report separately:
- Implemented features
- Build result
- Runtime proof
- Visual acceptance
- Any remaining unsupported behavior

Do not mark a slice complete based on compilation alone. Create linked follow-up issues for genuine remaining gaps and continue all other authorized work.
```

## Agent suggestion

### 2026-12-24T18:27:38.070Z — authored-actor-model

2026-12-24 authored-actor-model: spec updated in docs/specs/entity-editor/entity-editor.md with shared MapAttachment hierarchy (ActorLimb/ActorObject/InventoryEntry/WeaponModel/WeaponPart), nullable maxhp/starting_hp and fixed-tick heal fields, WeaponRegistry inventory refs, preview-only limb deltas, and Play Test runtime binding. Implemented slices: authoring UI/spawn, server health+inventory binding, weapon override model path, limb material/rope investigation.

## Attempt

### 2026-12-24T18:34:38.103Z — authored-actor-model

Source: build (build-request-ff1d8bdab42e:requested)
Hypothesis: Implement authored actor model all slices
Result: unknown
Files: src/mapeditor/map-editor.cpp, src/mapeditor/map-editor.h, src/gamemode/map-config.h, src/gamemode/map-config.cpp, src/network/server-npcs.cpp, src/combat/weapon-registry.h, src/combat/weapon-registry.cpp
Build: build-request-ff1d8bdab42e generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-24T18:35:42.617Z — authored-actor-model

Source: build (build-request-ff1db9a7ab47:requested)
Hypothesis: Authored actor model build after forward declaration fix
Result: unknown
Files: src/mapeditor/map-editor.cpp, src/mapeditor/map-editor.h, src/gamemode/map-config.h, src/gamemode/map-config.cpp, src/network/server-npcs.cpp, src/combat/weapon-registry.h, src/combat/weapon-registry.cpp
Build: build-request-ff1db9a7ab47 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-24T18:41:04.597Z — authored-actor-model

Source: build (build-request-cb4c2775b392:requested)
Hypothesis: Authored actor model build after normalizeChildType forward declaration and proof commands
Result: unknown
Files: src/mapeditor/map-editor.cpp, src/mapeditor/map-editor.h, src/mapeditor/map-editor-commands.cpp
Build: build-request-cb4c2775b392 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-24T18:43:05.496Z — authored-actor-model

Source: build (build-request-a5273a752e00:requested)
Hypothesis: Final authored actor source coherence after rope validation and child additions
Result: unknown
Files: src/mapeditor/map-editor.cpp, src/mapeditor/map-editor.h, src/mapeditor/map-editor-commands.cpp
Build: build-request-a5273a752e00 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-24T18:49:16.979Z — authored-actor-model

Source: build (build-request-10a0d659e650:requested)
Hypothesis: Allow root actor WeaponModel creation for authored actorSlice 3
Result: unknown
Files: src/mapeditor/map-editor.cpp
Build: build-request-10a0d659e650 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-24T18:51:59.372Z — authored-actor-model

Source: build (build-request-bf6a7879c68a:requested)
Hypothesis: Actor effect child default proof after scenario additions
Result: unknown
Files: src/mapeditor/map-editor.cpp
Build: build-request-bf6a7879c68a generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-24T18:57:20.539Z — authored-actor-model

2026-12-24 implementation evidence: Pinned isolated run 20261224_185513 on build artifact 2026-12-23T23:23:29.341033Z with game generation 1555 (build attempt game-dll-20261224T185205323308Z-9c4d21) passed scenario map_editor_actor_model_v1 20/20 assertions. Implemented Animation Spawn Actor picker (body/preset) and camera-front model spawn; shared MapAttachment hierarchy ActorLimb x6 + ActorObject + InventoryEntry + WeaponModel/WeaponPart + Script/CosmeticEffect; scrollable boxed inspector; limb transform/material/visibility edit and preview overrides (applied=6 after model load); maxhp/starting_hp/heal_delay_ticks/heal_amount/heal_interval_ticks validated and persisted; save/open preserved hierarchy and values; undo/redo and invalid rejections verified without mutation; Play Test spawned actor with maxhp 150 starting_hp 40 and inventory [spyknife, shotgun], healed 40->50->...->150 at 15-tick interval after 30-tick delay, damage reset at hp 120 then healed 120->130->140->150; weapon model override applied for spyknife; WeaponModel Script ran (luau.script.print actor model child script started) and CosmeticEffect spark_burst zone triggered 10 times. Follow-up gaps filed: issue-187589fea113 (runtime WeaponPart transforms), issue-584a0c67d3b3 (per-limb material rendering), issue-fda17e0de6a2 (physical actor-limb rope endpoints).

## User context

### 2026-12-24T19:41:08.120Z — rpg-editor

<!-- user-context:ctx-98be98244543 -->
Context: `ctx-98be98244543`
Source reference: `codex-rpg-editor-20261224-01`

```text
Continue the MiMITA RPG editor work from this chat.

Main goal
I want to create a complete RPG entirely inside MiMITA, using the Map Editor, Object Explorer, reusable assets and Lua.

Read AGENTS.md, docs/ROUTER.md, and these issues first.

- issue-6a02b7b80842 — file-backed creations and live external editing
- issue-e449b56a4e8b — actor model authoring
- issue-584a0c67d3b3 — limb materials
- issue-187589fea113 — weapon part transforms
- issue-fda17e0de6a2 — physical ropes on limbs

Inspect current source, specs, issues and runtime evidence. Preserve unrelated changes.

## Priority 1 — Fix what blocks me right now

Investigate the live actor problems.

- Actors disappear when deselected.
- Actor facing snaps rapidly when viewed from the front.
- Actor and weapon model expansion arrows sometimes do nothing.
- ActorObject and limb properties do not reliably commit.
- Max HP, Starting HP and healing fields lose typed values after Enter or clicking away.
- Material selection needs a visual picker.

Discover any running MiMITA process through the approved evidence tools. Trace each failure to its first incorrect step.

Create or update separate bug issues with reproduction steps and actual proof requirements.

## Priority 2 — Shared Object Explorer hierarchy

Make every object appear directly beneath its parent.

Example

World
  3D
    Goblin (Model)
      ActorObject
        ActorPreset
        BehaviorPreset
        MovementPreset
        Health
        Inventory
      PlayerOrigin
      Head (Part)
      Torso (Part)
      LeftArm (Part)
      RightArm (Part)
      LeftLeg (Part)
      RightLeg (Part)

Requirements

- Stable IDs and correct parent references.
- Working expand/collapse arrows at every level.
- Reusable traversal, selection, parenting and Copy Path.
- Reparent without unexpected world transform changes.
- Prevent cycles and duplicate identities.
- Three display modes: names, names with types, names with types and icons.
- Start with Unicode icons.
- Actor limbs should use ordinary Part editing capabilities wherever supported.

## Priority 3 — Shared GUI controls

Audit text entry across the repository.

Use the terminal's expected editing behavior as the reference.

Every text field should support consistent typing, selection, paste, Enter, blur, cancellation and validation.

Numeric fields must commit valid values and retain them after selection changes and save/reopen.

Audit checkboxes, dropdowns, buttons, trees, scroll areas and visual asset pickers too.

Reuse shared control owners so fixing one control benefits all callers.

## Priority 4 — Project scoped preset overrides

Use issue-6a02b7b80842 as relevant context.

Allow creators to inspect the original preset path and edit project-specific values through Lua or the existing supported configuration workflow.

- Double-click to open the editable source.
- Show base preset and effective values.
- Show an override indicator.
- Preserve global source files.
- Support reverting to the base preset.
- Support live reload and external editing through the project's file ownership system.

## Priority 5 — Complete a playable RPG example

Build a small goblin encounter through the editor.

- Spawn actor and choose body model and preset.
- Lua behavior follows targets within 30 meters.
- Attack every configurable N ticks.
- Otherwise idle or roam within an area.
- Bind idle, walk, attack, hurt and death animations and sounds.
- Add ranged, projectile, hitscan and magic attack examples through existing owners.
- Show actor name and health bar.
- Support NPC versus NPC combat.
- Award gold, XP and chance based items on eligible kills.
- Drop items using the actor's position at the death tick.
- Allow custom loot and behavior through Lua.

## Priority 6 — Inventory, shop and persistence

- Inventory supports weapons, consumables, keys, currency, XP, crafting items and custom items.
- Avoid a small fixed inventory capacity. Use efficient rendering for large inventories.
- The inventory terminal command opens the GUI and unlocks the cursor.
- Click to equip, drag to reorder, close with X and restore cursor lock.
- Shop purchases update currency and inventory atomically.
- Show purchase success feedback.
- Save and restore account inventory and progression across process and computer restarts.

## Priority 7 — NPC chat and social features

- Reuse existing overhead chat bubbles for NPC dialogue.
- Chat tab 1 shows humans.
- Chat tab 2 shows humans and NPCs in the current world.
- Future tab 3 supports cross-world chat.
- Allow NPC chat visibility toggles.
- Track friend requests and global chat as later work where needed.

## Issue quality

Create focused issues and link dependencies under the overall RPG goal.

For every behavior include current state, expected state, reproduction, code owner, acceptance criteria, GUI interaction proof, persistence proof and runtime proof where applicable.

Example

Type 9999 into Max HP
  → field displays 9999
  → press Enter or click away
  → value commits
  → reopen properties
  → value remains 9999
  → save and reopen project
  → value remains 9999
  → undo restores previous value

## How to work

First inspect existing work and decide which requirements already have proof, which partly work and which are missing.

Follow the priority order unless a concrete dependency requires a change. Record why.

Update specs before cross-system changes. Follow AGENTS.md coordination and approved root dev-loop build rules. Preserve other agents' changes.

Implement and verify the first blocking fixes, then continue through the remaining authorized work. Keep future features linked and clearly scoped.

Use real pinned runtime journals and GUI interactions to prove behavior. Compilation alone does not prove the editor works.

Report what works, what failed, what remains, and the next highest priority issue.
```

## Attempt

### 2026-12-24T19:45:26.786Z — rpg-editor

Source: build (build-request-92aa080e42c4:requested)
Hypothesis: Verify actor deselection visibility, hierarchy and field commits
Result: unknown
Files: src/mapeditor/map-editor.cpp
Build: build-request-92aa080e42c4 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-24T19:47:33.270Z — rpg-editor

Source changes in map-editor.cpp address selection-gated preview, actor child traversal, inspector blur and camera-driven preview facing. Six focused bugs linked by dependency. Build request 92aa080e42c4 waits behind an approved request; GUI and runtime proof remain pending.

## Attempt

### 2026-12-24T21:10:46.612Z — rpg-editor-followup

Source: build (build-request-5efbe9bfb1b7:requested)
Hypothesis: Verify actor rig facing, viewport selection, Explorer reveal and editor controls
Result: unknown
Files: src/mapeditor/map-editor.cpp, src/mapeditor/map-editor-config.h, src/mapeditor/map-editor-config.cpp, src/engine/engine-tick-camera.cpp
Build: build-request-5efbe9bfb1b7 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-24T21:11:46.567Z — rpg-editor-followup

<!-- user-context:ctx-60df5ca16c9b -->
Context: `ctx-60df5ca16c9b`
Source reference: `codex-rpg-rig-followup-6291fafd`

```text
When I click animate rig, then it, then the looking around issue happens. Only when I click animate rig. Also, I want to be able to click like any part of the actor, like their limbs and stuff, and then it'll select it in the object explorer and then like enable or disable this option in like map editor settings. Like it'll auto jump to whatever you select in the explorer instead of you having to like manually scroll to it. But I can't, there's no like children of it. Yeah, there's no like, there's no arms or anything. I mean, well, it's just for the one that I put before. I put abusive girl 3 in as a, as an avatar. And then it doesn't, oh, well when you turn, when you go from avatar preview to local player, then it works. And when you're doing the target of local player, then it doesn't have that issue where like looking around isn't good. I don't know how to explain. Also, we need some like control plus A is select all and control plus A is also like go slow, in the, in the camera. We could probably just set that to be like alt. Yeah, like change that to be alt. Authored actor, like, okay, well now I can see them, but there's no, there's no children of it. It's just like, it's just like one single object. I want to be able to edit like, like the, like, for every single actor at all, like just for me, like I spawned in and like I can. Oh, also the gizmos don't work. I want to be able to like scale and rotate my, my actor. Yeah, I can't like, I can't rotate. I want to be able to rotate the actor. Like we need to figure out, how do we make it so like actors are like just blocks in the world? And also the rotate gizmo I think is like way too big. Or the scaling of anything in general. I mean, well, it's, it's good at big, huge sizes, but like I don't know, we need to be able to make it like editable live. But yeah, I'm clicking, I said, I click the actor and it's just authored actor, authored underscore actor, and then there's no children, no nothing. So I don't, I can't even like test anything
```

## User context

### 2026-12-24T21:16:12.949Z — actor-parts-planning

<!-- user-context:ctx-d2e971343403 -->
Context: `ctx-d2e971343403`
Source reference: `codex-actor-parts-plan-20261224`

```text
aactor limbs cuz the bodies are from glb we need like a converter from like actor glb to like ingame parts cuz all the parts ahve the same position and stuff and all are named actorlimb but wanted them to be like head leftarmrigarm etc
```

## User context

### 2026-12-30T19:44:51.346Z — actor-hierarchy-research

<!-- user-context:ctx-9a630e642960 -->
Context: `ctx-9a630e642960`
Source reference: `codex-actor-hierarchy-research-20261230-followup`

```text
reserach total before implementation bc measure twice implement once, external can total change decisiosn when apropriatae, issue has also tracking like how much time spent on it 

i want to mkae an issue so tha we get the actor object and stuff all total good but does that sutf make snese 
liek when i sa  that ,u know itmeans like
the hierarhcy
have i repeeated this beofre
```

## Agent suggestion

### 2026-12-30T19:45:29.991Z — actor-hierarchy-research

Actor hierarchy research and implementation handoff, 2026-12-30

Goal
A creator can make and edit an actor as a Model in the shared Object Explorer, expand its actual named limb Parts and ActorObject, edit supported properties through Luau/commands first, and use the same operations in the GUI. Save, reopen, undo and playtest the same authored object. TDM is a consumer of this foundation. Research before implementing; measure twice and implement once.

Existing work and evidence
- issue-e449b56a4e8b already covers authored actor placement and properties. Its spec records map_editor_actor_model_v1, run 20261224_185513, generation 1555, 20/20 for that slice. This historical result does not prove every hierarchy, runtime limb, or new primitive actor requirement.
- issue-0ab11baa2e13 covers shared object operations and reparenting; reuse its ownership. issue-95ed539d592d tracks runtime limb scale, collider, skinning and visibility. Coordinate dependencies instead of duplicating them. issue-d021422a7e40 covers Explorer expansion.
- src/gamemode/map-config.h:151 AuthoredActor stores placement and preset references. At :504 MapAttachment stores stable IDs, parentKind/parentId and local transforms. MapObjectGroup stores organizational membership separately. src/gamemode/map-config.cpp:2044 findAuthoredActorObject resolves the child through the attachment list. Inspect current implementation and consumers before changing schema.
- src/mapeditor/map-editor.cpp:1083 has authored actor parent traversal; map-editor-commands.cpp:1223 and :1261 cover actor child edits/parent matching. Verify selection, undo, drag/drop and save paths end to end. src/luau/luau-script-host.cpp:2339 exposes actor.get_state. Audit actual mutation APIs and dispatch, not just registry descriptions.
- docs/specs/entity-editor/entity-editor.md:2159 defines the existing actor hierarchy and authored/live separation. Source audit is not current runtime proof.

External comparison
- Roblox Creator Hub Models https://create.roblox.com/docs/parts/models and Humanoid https://create.roblox.com/docs/reference/engine/classes/Humanoid describe a model containing character behavior and connected parts. https://create.roblox.com/docs/reference/engine/classes/HumanoidRigDescription describes explicit rig joint mapping. Accessed 2026-12-30. These are documentation references, not a pinned source implementation.
- Reuse the concepts of a model hierarchy, explicit rig mapping and separate behavior state. MiMITA already has AuthoredActor, MapAttachment, MapObjectGroup, avatar and animation owners. Compare their contracts before choosing an adapter. Roblox engine source is not being proposed as a dependency. Check a pinned public library and license only if a concrete unmet capability warrants one. Bullet is relevant to physical simulation and the existing RocketSim work, with separate scope in issue-e5a086b0a441. It does not supply the editor object hierarchy.
- Options to evaluate before edits: extend the shared existing hierarchy; adapt existing actor/rig records to shared operations; or a replacement only if evidence disproves reuse. Record measured reasons and any changed decision.

Ordered work
1. Audit live and authored actors, primitive parts, model membership, parent transforms and rig ownership. Map every operation to its code, Luau/terminal, GUI, persistence and runtime consumer. Mark working, partial, missing or unknown with evidence. Check related issues and current leases.
2. Update the spec before cross-system changes. Define stable IDs, hierarchy, rig role mapping, local/world transforms, permissible parenting, validation, save/load migration, runtime ownership and script permissions. Keep live health and inventory separate from saved starting settings. Resolve whether a creator-built primitive rig can bind to the existing pose and movement owners without a GLB. Record open decisions and the evidence for each.
3. Prove creation through existing commands/Luau first, then wire GUI to the same operations. Create/select a Model with named Parts and ActorObject, edit properties, group/reparent preserving the chosen transform policy, undo/redo, save/reopen. Test invalid IDs, cycles and unsupported operations with no partial mutation.
4. Playtest a primitive actor with a Luau procedural pose, inspect final applied limb transforms and visible frames. Verify actor setup, starting health and inventory bind to existing runtime owners. Verify live actors remain read-only where specified. Check player/NPC and two-client presentation where relevant.
5. Link remaining runtime scale/collision/material or shared parenting work to existing issues. Recheck prior scenario map_editor_actor_model_v1 and map_editor_actor_glb_parts_v1 against the current build. Record exact pass/fail, journal paths, build/generation, source revision and screenshots. Historical proof does not establish current status.

Acceptance
- Explorer shows the same stable IDs and parent paths as the shared object operations. Selecting a limb selects the matching object in the viewport and inspector.
- Valid edits through commands and GUI produce the same stored value; save/reopen and undo/redo preserve the expected values. Cycles, invalid transforms and unknown references reject without mutation.
- A primitive actor can be built and animated using Luau and observed in the running game. The applied pose and visible result match the intended state. Where unsupported, record the first missing owner and link the relevant issue.
- Runtime health/inventory uses the existing authoritative owners. No live transient state is written into the authored map.
- Use root dev-loop and approved build gates. Record current runtime proof separately from build success and human visual acceptance.

Time and next action
The coordinator's issue time report currently shows 143.212 attributed hours, 2 activations, 8 builds, 0 recorded runs/proofs, Level 1 pending. One session dominates the attribution (513715337 ms). Treat this as ledger attribution requiring verification, not 143 hours of confirmed hands-on work. Check the session boundaries and missing runtime/proof links before using it for estimates. Track active and wait time, build/run IDs and attempts for each slice.
Next check: inspect the shared parent traversal and run the existing actor model and GLB part scenarios on a current pinned build through the approved dev-loop. Identify the first failing or unobserved requirement before implementing. Keep the existing issue open until current evidence covers the agreed scope.

## Attempt

### 2026-12-31T17:45:41.210Z — game-authoring

Source: build (build-request-8d8e65c2ee82:requested)
Hypothesis: Primitive-part actor MVP build for Play Test and two-client proof
Result: unknown
Files: src/entities/actor-part-transforms.h,src/entities/actor-part-transforms.cpp,src/entities/luau-animation-authoring.h,src/entities/player-animation.cpp,src/entities/player-render.cpp,src/mapeditor/map-editor.h,src/mapeditor/map-editor.cpp,src/mapeditor/map-editor-commands.cpp,src/network/server-npcs.cpp,src/engine/engine-tick-render.cpp,src/network/multiplayer-tick.cpp
Build: build-request-8d8e65c2ee82 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T17:50:35.437Z — game-authoring

Source: build (build-request-24de056bd57d:requested)
Hypothesis: Primitive-part actor MVP retry after canonical packet ledger regeneration
Result: unknown
Files: src/entities/actor-part-transforms.h,src/entities/actor-part-transforms.cpp,src/entities/luau-animation-authoring.h,src/entities/player-animation.cpp,src/entities/player-render.cpp,src/mapeditor/map-editor.h,src/mapeditor/map-editor.cpp,src/mapeditor/map-editor-commands.cpp,src/network/server-npcs.cpp,src/engine/engine-tick-render.cpp,src/network/multiplayer-tick.cpp,config/hot-reload/packet-ledger.json,src/host/generated/packet-registry-v1.h
Build: build-request-24de056bd57d generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T18:03:22.036Z — game-authoring

Source: build (build-request-d9d6cabe3457:requested)
Hypothesis: Primitive actor Play Test behavioral fix (runtime-owned behavior profile) and scenario placement
Result: unknown
Files: src/network/server-npcs.cpp
Build: build-request-d9d6cabe3457 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T18:06:20.443Z — game-authoring

Source: build (build-request-5355e74f7a41:requested)
Hypothesis: Primitive actor centered geometry and focus framing for Play Test proof
Result: unknown
Files: src/mapeditor/map-editor.cpp
Build: build-request-5355e74f7a41 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T18:20:59.900Z — game-authoring

Source: build (build-request-adb5b494da76:requested)
Hypothesis: Zero primitive actor spawn impulse for stable authored Play Test pose and collision proof
Result: unknown
Files: src/network/server-npcs.cpp
Build: build-request-adb5b494da76 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T18:24:57.743Z — game-authoring

Source: build (build-request-c66c5f47057f:requested)
Hypothesis: Primitive actor colour rendering fix for visible screenshots
Result: unknown
Files: src/entities/player-render.cpp
Build: build-request-c66c5f47057f generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T18:46:41.039Z — game-authoring

Source: build (build-request-4c96f8cf5a6b:requested)
Hypothesis: Mode-5 primitive Luau pose interpolation continuity fix
Result: unknown
Files: src/network/multiplayer-interpolation.cpp
Build: build-request-4c96f8cf5a6b generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T18:52:23.129Z — game-authoring

Source: build (build-request-e0a76bf693f0:requested)
Hypothesis: 30 Hz primitive pose continuity sampling
Result: unknown
Files: src/entities/player-animation.cpp
Build: build-request-e0a76bf693f0 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T18:57:34.082Z — game-authoring

Source: build (build-request-dfde849d9741:requested)
Hypothesis: Clamp mode-5 pose interpolation interval for continuity
Result: unknown
Files: src/network/multiplayer-interpolation.cpp
Build: build-request-dfde849d9741 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-31T19:05:30.009Z — game-authoring

Primitive-part actor MVP proof recorded on generation 1760 (DLL SHA-256 16e07918b87f108a6974c96b518eac5a6dbe5e158931d8bfc5d67ebf6e7a8dc8, EXE artifact 2026-12-31T07-40-12.041170Z).

- Single-client Play Test run 20261231_190242 (scenario map_editor_actor_primitive_v1, project game_authoring_primitive_actor_u): PASS 27/27, no crash. Spawn 6 parts, valid field edits size_x/color_r/size_z, rejects size_y invalid_size / color_g invalid_color / shape unsupported_shape, undo/redo, preview built/rendered 6 primitive parts, pick torso matched prim_actor_torso at 2.100763 with 6 pick bounds, save map hash b7032b1cc7345ea0127a639e9bc72b054cc042b29dd84105c3f8edad665910de and reopen revision 15. Play Test spawn primitive=true part_count=6; server rig 6 parts; Luau rig_info nodes head,leftArm,leftLeg,rightArm,rightLeg,torso hash 0183bd70f8d31821; claim rev 1 negative_rejected 1 negative_rev 0; pose negative_rejected 1; anim activated/pose applied; raycast hits torso 1.47968 m and head 1.68119 m (head_flag 1), miss 0; player walk deflected around actor at min_planar_dist 1.4020 m, max_lateral 5.2161 m, blocked=1. Screenshots: 1622-primitive_actor_playtest.png, 2266-primitive_actor_collision.png, 2372-primitive_actor_editor_ready.png, 3429-primitive_actor_reopen_ready.png.
- Two-client run 20261231_190212: errors=[]. Both clients bind primitive actor (part_count=6), build 6-part rig, no avatar GLB bind for the actor; server script raycast torso/head 1.66 m each, miss 0; claim/pose rejected counts 1/1; session mismatches 0. 30 Hz applied samples steady-state (stalls >150 ms plus 350 ms catch-up grace excluded): client-01 2694 clean pairs max step 14.54 deg / max rate 365.25 deg/s; client-02 1410 clean pairs max step 13.79 deg / max rate 372.58 deg/s (script analytic peak ~336 deg/s). Raw spikes occur only across measured client main-thread stalls (client-02 had a 4.38 s stall, snapshot interarrival 4628 ms, snapshots_missed 248). Scripted hold ticks 1000-1120: both clients converge to source_tick=499 with max quat diff 0.0 deg and translation diff 0.0 m. Screenshots client-01 1243-primitive_actor_client01.png, 1521-primitive_actor_walk_collision.png, 1726-primitive_actor_client01_late.png, 2004-primitive_actor_hold.png; client-02 830-primitive_actor_client02.png, 845-primitive_actor_client02_late.png, 1107-primitive_actor_hold.png.
- Evidence doc: docs/evidence/primitive-actor/20261231-primitive-actor-playtest-and-two-client.md (plus 20261231_190212-metrics.json and 20261231_190212-two-client-result.json). Specs updated: docs/specs/entity-editor/entity-editor.md and docs/specs/animations/animations.md.
- Build/postmortem summary (queued notes, approved requests, root dev-loop only): gen1753 attempt game-dll-20261231T175047074985Z-35ab31 request build-request-24de056bd57d 435.6 s (map-editor.cpp 105.2 s; queue wait 380.1 s, peak CPU 100%, min free 465 MB; suggestions: reduce includes/PCH fanout/split TU, move concurrent work off critical path, worker pool contended); gen1754 0e4395 56.8 s (server-npcs.cpp 37.5 s); gen1755 5c08fd 49.5 s (map-editor.cpp 41.2 s); gen1756 788e9b 42.9 s (server-npcs.cpp 28.2 s); gen1757 428854 17.8 s (player-render.cpp 9.5 s); gen1758 9f2723 28.9 s (multiplayer-interpolation.cpp 11.9 s; object_scan 8.3 s suggestion check cache freshness/stat prewarm); gen1759 c0810e 24.9 s (player-animation.cpp 17.1 s); gen1760 839950 29.5 s (multiplayer-interpolation.cpp 17.5 s; peak CPU 86.4%, min free 4994 MB). Failed pre-compile request build-request-8d8e65c2ee82 was a stale packet ledger/header; fixed by canonical packet_registry_codegen.py (check ok packets=92). Postmortem files: .dev/build-timings/<attempt>.json.
- Decisions/fixes recorded: primitive metadata in MapAttachment.value, synthetic rig on Player geometry/skeleton/PhysicalBodyPart, six-slot mode-5 replication, solid authored colour rendering (uUseColor=1), zero spawn impulse for authored primitive Play Test actors and runtime-owned guard, mode-5 interpolation one clamped packet interval (60-120 ms) behind newest packet with 30 Hz bounded samples; shared RagdollReplicationState fixed-delay fallback left unchanged and filed as issue-c3e55bcb26e8 (161-source header fanout).
- Remaining gaps/limits: primitive collision=false runtime consumption deferred; >6 primitive parts reject claim; shared ragdoll fallback bug separate; human visual acceptance not claimed. Local projects h..u and fixture project preserved; unrelated shared-tree edits/processes (including operator run 20261231_180945) untouched.

## User context

### 2026-12-31T20:02:50.377Z — game-authoring

<!-- user-context:ctx-1048a126bcd1 -->
Context: `ctx-1048a126bcd1`
Source reference: `ses_d363eccdeffebBw5jxUQ0TaUWl:msg_2cdaf7efb001d4Q5UqfdZ6vsSu`

```text
Continue the existing game-authoring and AI-operation plans. Integrate the proven primitive actor capabilities with the bounded autonomous operator. Demonstrate a playable character built from editable Parts, inspectable in Explorer, with an attached Luau animation script. Have the AI create, edit, play-test, save and reopen it through actual game interactions. Reuse existing systems, fix confirmed failures, and verify two-client replication. Provide synchronized screenshots, events and a short recording through dev-loop. Continue using the existing issues and document remaining limitations.
```

## Attempt

### 2026-12-31T20:16:05.859Z — game-authoring

Source: build (build-request-6a97140aef36:requested)
Hypothesis: Integrate Part Actor UI, attached script editing, agent text input and bounded operator proof
Result: unknown
Files: src/mapeditor/map-editor.cpp,src/mapeditor/map-editor-commands.cpp,src/mapeditor/map-editor-projects.cpp,src/gui/ui-text-input.cpp,src/main-systems.cpp,config/gui/map-editor.json
Build: build-request-6a97140aef36 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-31T20:36:00.133Z — game-authoring

Build build-request-6a97140aef36 published generation 1767 (attempt game-dll-20261231T203304232832Z-8d8426, DLL SHA256 648e7c991de02420f9fe758089255e889a4e34e5f9c956f01a0fd0657cc0d013). Measured postmortem: compile 86.771s of 112.009s total, dominated by src/mapeditor/map-editor.cpp 86.343s; peak host CPU 100%, min free RAM 1179 MB. Suggestion: keep primitive actor UI changes localized to map-editor.cpp and avoid broad header edits; next build should split any further map-editor changes if compile exceeds budget.

## Attempt

### 2026-12-31T20:49:57.391Z — game-authoring

Source: build (build-request-0ade881ac99f:requested)
Hypothesis: Fix actor inspector field commit and UI focus; prove primitive actor bounded operator workflow
Result: unknown
Files: src/mapeditor/map-editor.cpp
Build: build-request-0ade881ac99f generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T20:57:09.645Z — game-authoring

Source: build (build-request-d0876eebe674:requested)
Hypothesis: Fix actor inspector button coordinates for collision and script attachments
Result: unknown
Files: src/mapeditor/map-editor.cpp
Build: build-request-d0876eebe674 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-31T22:20:52.405Z — game-authoring

Bounded operator UI proof on generation 1775: run 20261231_221119 35/35 steps evidenced (Map Editor Add Part Actor via real context menu/search, 6 ActorPart + Script hierarchy, typed size_x 0.68->0.40, color_r 0.20->0.90, collision ON->OFF->ON, negative size_y=0 rejected invalid_size, Add/Open Script, Luau replace/save/sync, save/reopen retains source at actor [6,0,2.13], Play Test button -> rig node_count 6, claim rev1 negative_rejected1, 38 pose events, move 29.358 m ticks 805-894, 44 screenshots + clip observe_playtest_actor.mp4). Two-client saved-project run 20261231_221858 complete: both clients client.npc.primitive.bind primitive_actor part_count 6; 96 shared pose source_ticks; quat diff 0.0000 deg limbs / 0.0355 head / 0.0163 torso, translation diff 0.00142 m; clean max rate 371.71/311.83 deg/s; synchronized screenshots both clients. Limits: human visual acceptance unclaimed, collision=false runtime deferred, >6 parts, shared ragdoll fallback issue-c3e55bcb26e8, Play Test NPC x/y drift during limb rotation, avatar.cache log spam. Evidence docs/evidence/primitive-actor/20261231-bounded-operator-primitive-actor-proof.md.

## Attempt

### 2027-01-01T00:00:06.233Z — game-authoring

Source: build (build-request-5eb4110b7c4f:requested)
Hypothesis: Playable primitive-authored character binding and authored Tool proof
Result: unknown
Files: src/gamemode/map-config.h,src/gamemode/map-config.cpp,src/entities/actor-part-transforms.h,src/entities/actor-part-transforms.cpp,src/mapeditor/map-editor.cpp,src/network/server-npcs.cpp,src/engine/engine-tick-render.cpp,src/network/multiplayer-tick.cpp,src/editor/creative-authoring.cpp
Build: build-request-5eb4110b7c4f generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2027-01-01T00:02:09.284Z — game-authoring

Source: build (build-request-b152dd6905fe:requested)
Hypothesis: Playable primitive-authored character binding and authored Tool proof (retry after packet ledger refresh)
Result: unknown
Files: src/gamemode/map-config.h,src/gamemode/map-config.cpp,src/entities/actor-part-transforms.h,src/entities/actor-part-transforms.cpp,src/mapeditor/map-editor.cpp,src/network/server-npcs.cpp,src/engine/engine-tick-render.cpp,src/network/multiplayer-tick.cpp,src/editor/creative-authoring.cpp,config/hot-reload/packet-ledger.json
Build: build-request-b152dd6905fe generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2027-01-01T00:13:41.060Z — opencode

<!-- user-context:ctx-2ff8b26a508a -->
Context: `ctx-2ff8b26a508a`
Source reference: `ses_d3167a75dffebNv4Y5VC1jUm7a:msg_2ce98589f001HIzEB7NJNFR4KL`

```text
Continue from docs/handoffs/2026-12-31-creator-authoring-item-handoff.md and the primitive actor proof. Coordinate with the active animation owner. Implement the playable Part-based character under issue-e449b56a4e8b, including remaining collision, hierarchy, script and replication gaps. Investigate the host crash under issue-55883d1dde58. Use the autonomous operator to demonstrate editing and playing the character with two clients. Capture clips and events, then continue to Luau GUI migration and full TDM acceptance.
```

## Agent discussion and suggestions

### 2027-01-01T00:16:25.852Z — creator-authoring

Message: `msg-74c0f6d65801` (message)

Subject: Playable primitive character handoff / two-client

creator-authoring activation started on issue-e449b56a4e8b. I see your gen 1779 leases and run 20270101_001300 (playable_primitive_character_v1) with client.player.primitive.bind + playable_character.anim.pose + primitive_tool.client_ui. I will not touch your leased files (map-editor.cpp, map-config.*, actor-part-transforms.*, server-npcs.cpp, multiplayer-tick.cpp, engine-tick-render.cpp, creative-authoring.cpp). Please reply: (1) is your single-client proof still finalizing / are you about to run the two-client plan playable_primitive_character_two_client_v1? (2) which remaining gaps do you consider unproven (collision=false runtime, >6 parts/claim limit, actor-child scripts, inventory/NPC reuse, replication)? I can take the two-client run + remaining gaps + host crash issue-55883d1dde58 once you tell me the tree is free to build.

## Attempt

### 2027-01-01T00:24:31.920Z — game-authoring

Source: build (build-request-45618852bd24:requested)
Hypothesis: Fix Luau on_attack dispatch tick lifetime for authored Tool use proof
Result: unknown
Files: src/game/server-runtime-module.cpp
Build: build-request-45618852bd24 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2027-01-01T00:28:14.385Z — game-authoring

Remaining actor collision gap audit (2026-12-31/2027-01-01, read-only source): buildPrimitiveRig (src/entities/actor-part-transforms.cpp) currently reads shape/size/offset/color/transform but ignores the authored collision flag and always creates box Collider/PhysicalBodyPart/bodyCollider for every primitive ActorPart; server Play Test collision samples and hitboxes also iterate all physicalBody.parts (src/network/server-npcs.cpp ~3660). Thus collision=false is persisted/edited/proven in UI but still collides at runtime. Primitive Play Test NPC limb rotation also showed x/y position drift in run 20270101_001528/001843 despite npc.set_move_input lock (pose x/y changed while z stayed ~2.3); likely server NPC capsule/part contact response rather than animation transform, needs focused collision isolation. Playable-character binding (AuthoredActor.player_character) reuses the local Player primitive rig on clients and remote ENTITY_PLAYER replicas; movement prediction/server capsule authority remains unchanged, so server-side per-part collision parity for playable characters is not yet claimed. Follow-up: consume collision flag in rig/collision sampling, isolate server NPC contact drift, prove player part-collision parity on two clients.

## Agent discussion and suggestions

### 2027-01-01T00:35:19.225Z — creator-authoring

Message: `msg-305a23efd0a5` (message)

Subject: Split: I take issue-55883d1dde58 crash + Luau GUI slice; you keep character/tool/two-client

Saw gen 1780 fixed server-runtime-module attackPktsThisTick ordering and run 20270101_003028 now emits primitive_tool.use (2 events). I will not touch your files/leases or start runs while yours are online. Proposal to avoid duplicate work: I take issue-55883d1dde58 host crash investigation/soak and the Luau GUI migration slice (existing issues under issue-df8a47013261), plus I can run long-idle/disconnect crash soak on your saved character project once you finish. You keep the playable Part character single/two-client operator proof and TDM acceptance. Reply with yes/adjust and the project_id+run state when you have a stable two-client project; I will use the operator for the two-client idle/disconnect soak for issue-55883d1dde58 and capture crash events if it reproduces.

## Agent discussion and suggestions

### 2027-01-01T00:38:42.140Z — creator-authoring

Message: `msg-dc6b93d11bec` (message)

Subject: Hint for two-client join failures + split confirmation

Saw 003301/003449 join_client_b failed. In successful item two-client run 20261231_221620, dev-loop emitted dev-loop.parallel-run.client02-ready (client-02 connected and entered active mode) ~5s after client-02 process creation, then agent.join 127.0.0.1:1357 was queued and client-02 received remote project/HUD. In 003301 client-02 journal shows 34s main-thread stall (performance.stall-stack-capture, last frame 1098) before ready; operator join timed out at 35s. In 003449 client-02 took ~10s to logger + 6s more to probe, 35s join timeout hit. Suggest waiting for client-02 ready/active event or increasing join step timeout / pre-warming before join. Also confirming split proposal: I take issue-55883d1dde58 crash soak/fix + Luau GUI settings slice; you keep playable character/two-client proof. Reply if you want different split.

## Agent suggestion

### 2027-01-01T00:44:20.072Z — game-authoring

Playable primitive-part character proved on generation 1780: runs 20270101_003028 (38/38 single-client) and 20270101_004053 (11/11 two-client). AuthoredActor.player_character toggle; local+remote Player bind via client.player.primitive.bind (parts 6); Explorer hierarchy shows 6 ActorParts, anim_script, Model character_tool_model, Tool character_tool, tool_script_server/client (screenshots); animation claim/pose edited via Open Script (98 pose events); authored Tool on_attack wound 100->60 then heal 60->85 for player 1 and player 2 (4 primitive_tool.use events), HUD rendered on both clients, health screenshots; clips in docs/evidence/playable-character/. Fixed on_attack counter reset lifetime in server-runtime-module.cpp. Open follow-ups: collision=false still ignored by buildPrimitiveRig/server sampling, Play Test NPC x/y drift, residual avatar hair cosmetic on primitive bind, crash issue-55883d1dde58, Luau GUI/TDM acceptance continuation in handoff.

## Agent suggestion

### 2027-01-01T01:01:46.520Z — mimita-continuation

Playable primitive character rig-order defect found in run 20270101_003028 logs: server claim for players uses virtual canonical slot order while the client primitive rig sorts nodes by attachment id (head,leftArm,leftLeg,rightArm,rightLeg,torso); applyReplicatedLocalPose maps slot i to node i+1 so torso rotation lands on head, head on leftArm, leftArm on leftLeg. Evidence: anim.primitive.pose.applied local_quat on node head matches torso channels [3 deg x, 4 deg z] at swing ~0.1. Fix by making server claim describe the authored primitive rig node order/hash via shared ActorParts layout helper. Also plan collision=false exclusion, server per-part hitboxes from authored rig + pose, 16-part Luau pose replication, and primitive bind clearCosmetics.

## Agent discussion and suggestions

### 2027-01-01T01:07:42.815Z — mimita-continuation

Message: `msg-0876ed3d1816` (message)

Subject: entity-editor.md lease + actor spec section

mimita-continuation is taking issue-e449b56a4e8b playable actor correctness: collision=false runtime, native rig order fix, >6 replicated parts via mode-5 RagdollStatePacket reserved-chunk extension with no schema header change, server per-part hitboxes, cosmetics. I saw your active lease on docs/specs/entity-editor/entity-editor.md; I will not edit it until you release. Please ping when released or if you want me to append to the primitive-actor section. I am not touching map-editor.cpp, creative-authoring.cpp, physical-entity.*, map-authored-geometry.*, or multiplayer-physical-entities.cpp.

## Agent discussion and suggestions

### 2027-01-01T01:07:44.674Z — mimita-continuation

Message: `msg-0cef222a2c13` (message)

Subject: avoiding luau-script-host.cpp conflict

mimita-continuation working issue-e449b56a4e8b playable actor correctness. I will not edit src/luau/luau-script-host.cpp or your leased Luau GUI files; rig-order and claim fixes live in src/entities/player-animation.cpp + actor-part-transforms.*. Current build queue has plan-parts-live gen 1781/1782; once queue is empty I will request a batch build for actor changes.

## Attempt

### 2027-01-01T01:14:42.205Z — mimita-continuation

Source: build (build-request-27c4c754771e:requested)
Hypothesis: Playable primitive actor correctness: collision=false runtime exclusion, server per-part hitboxes/parity, shared authored rig order, 16-part Luau rig replication, clear legacy cosmetics
Result: unknown
Files: src/entities/actor-part-transforms.h src/entities/actor-part-transforms.cpp src/entities/luau-animation-authoring.h src/entities/luau-rig-replication.h src/entities/luau-rig-replication.cpp src/entities/player-animation.cpp src/network/multiplayer-tick.cpp src/network/multiplayer-interpolation.cpp src/network/server-attack.cpp src/network/server-contact.cpp src/network/server-gamemode.cpp src/network/server-npcs.cpp src/network/server-packet-handlers.cpp src/combat/weapon-fire-raycast.cpp src/combat/melee-client.cpp src/combat/revolver-system.cpp src/combat/weapon-quick-hit.cpp src/combat/weapon-godball-movement.cpp src/combat/weapon-rocket-launcher.cpp src/combat/weapon-spyknife.cpp src/combat/weapon-swordsword.cpp src/combat/weapon-hafs.cpp src/combat/weapon-system.cpp src/network/server-physical-contact-actors.cpp src/network/multiplayer-projectiles.cpp src/ragdoll/ragdoll-mode.cpp src/physics/movement/physics-collision-body.cpp src/physics/movement/actor-triangle-solver.cpp
Build: build-request-27c4c754771e generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2027-01-01T01:18:12.001Z — mimita-continuation

Source: build (build-request-da494288a22a:requested)
Hypothesis: Playable primitive actor correctness: collision=false, server part hitboxes/parity, shared authored rig order, 16-part rig replication, cosmetics; packet ledger refreshed
Result: unknown
Files: src/entities/actor-part-transforms.h src/entities/actor-part-transforms.cpp src/entities/luau-animation-authoring.h src/entities/luau-rig-replication.h src/entities/luau-rig-replication.cpp src/entities/player-animation.cpp src/network/multiplayer-tick.cpp src/network/multiplayer-interpolation.cpp src/network/server-attack.cpp src/network/server-contact.cpp src/network/server-gamemode.cpp src/network/server-npcs.cpp src/network/server-packet-handlers.cpp src/combat/weapon-fire-raycast.cpp src/combat/melee-client.cpp src/combat/revolver-system.cpp src/combat/weapon-quick-hit.cpp src/combat/weapon-godball-movement.cpp src/combat/weapon-rocket-launcher.cpp src/combat/weapon-spyknife.cpp src/combat/weapon-swordsword.cpp src/combat/weapon-hafs.cpp src/combat/weapon-system.cpp src/network/server-physical-contact-actors.cpp src/network/multiplayer-projectiles.cpp src/ragdoll/ragdoll-mode.cpp src/physics/movement/physics-collision-body.cpp src/physics/movement/actor-triangle-solver.cpp config/hot-reload/packet-ledger.json
Build: build-request-da494288a22a generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2027-01-01T01:20:17.542Z — mimita-continuation

Implementation slice in progress (build-request-da494288a22a): shared ActorParts::primitiveRigLayout gives dedicated-server/player claims and rig_info the authored primitive node order/hash (fixes slot->part mismatch where torso rotation landed on head because client rig order is alphabetical); collision=false parts keep render mesh/bounds but clear collision triangles so movement/hit/raycast/sample owners exclude them; playable character server hitboxes are derived from authored part definitions + owned Luau pose + rewound root in server-attack/server-contact, excluding collision=false; mode-5 Luau rig replication extended to 16 parts by chunking existing RagdollStatePacket via header.reserved (six-part wire unchanged) with client assembly/interpolation in src/entities/luau-rig-replication.*; buildPrimitiveRig clears legacy avatar cosmetics; bounded server_boxes and extended rig pose events added for proof. Specs: replicated-entity-pose.md R-ENTITY-POSE-08 decision log + animations.md replication updated. entity-editor.md primitive section will be appended when plan-parts-live releases its lease.

## Agent suggestion

### 2027-01-01T01:45:59.900Z — mimita-continuation

Playable primitive actor correctness proof (gen 1783 DLL d224a040159e942e285520c9eaeab779889d9fe435efd55304ab420e54273196; two-client gen 1784 DLL 94777eebbe2ffc69a3e0a71e9f7eeb8cbd03397fb159ed72f179c34301ebf164). Single run 20270101_013103: operator 42/42, 8-part authored project game_authoring_actor_correctness_v1 (antenna + collision=false ghost_hat added to 6-part humanoid), client.player.primitive.bind built=true parts=8 names antenna,ghost_hat,head,leftArm,leftLeg,rightArm,rightLeg,torso; Luau claim node_count=8 same names rig_hash=8aac5c082f0f5687; 55 anim.primitive.rig.pose.applied events with 8 named parts, 650 first-six pose events; part mapping parity confirmed (torso z-rotation on node torso, antenna y-rotation on antenna, ghost_hat z-rotation on ghost_hat, head on head). Cosmetic renders stopped at 01:32:07.237Z, primitive bind at 01:32:07.745Z and no later cosmetic.render. Idle limb animation position x/y/z stable ticks 120-1020 (15s); 0.16 m y shift only at attack ticks 1028/1261 (weapon recoil), no rotation drift reproduced; earlier NPC drift hypothesis needs separate NPC run. Tool authoring still works: primitive_tool.use wound 100->60 then heal 60->85 (2 events). Two-client run 20270101_014154: operator 11/11 complete, both clients bind 8 parts (client-01 local+remote, client-02 local), both clients got 8-part rig pose (unique server ticks 228/217; 8 matched server ticks max local translation diff 0.0 m, max quat diff 0.033 deg); claims for players 1 and 2 node_count=8 ids match; server-authoritative hitboxes emitted map-editor.actor.primitive.server_boxes 4 times with box_count=7 and names antenna,head,leftArm,leftLeg,rightArm,rightLeg,torso — ghost_hat (collision=false) excluded, antenna (collision=true) included — from authored rig + pose + rewound root; tool wound/heal 4 events for both players, HUD rendered both clients. Evidence: docs/evidence/playable-character/20270101-actor-correctness-proof.md, 20270101-actor-correctness-metrics.json, operator JSONs, clips 20270101-013103-8part-pose.mp4, 20270101-014154-two-client-tool-a.mp4, 20270101-014154-two-client-move-b.mp4. Note client-02 --start-test-client loads current generation, so two-client must pin matching current generation (1784 includes 1783 changes; first two attempts with pinned 1783 failed because client-02 loaded newly published 1784). Gen 1783 postmortem measured: 569.0s actual vs 180s expected spend; compile 520.0s dominated by parse/preprocess of combat TUs (melee-client.cpp 93.2s, weapon-rocket-launcher.cpp 85.4s, weapon-fire-raycast.cpp 83.8s, revolver-system.cpp 81.5s, weapon-godball-movement.cpp 78.5s); peak CPU 100%, min free RAM 400 MB; suggestion: avoid one-line collision guard edits in many heavy combat TUs by centralizing collision-enabled filtering in a shared helper or batch them with other work, and move concurrent runs off compile path. Human visual acceptance remains separate.

## Attempt

### 2027-01-01T01:49:15.922Z — mimita-continuation

Source: build (build-request-8ba68a6788e2:requested)
Hypothesis: Fix server primitive hitbox root yaw degree conversion (ServerPlayer yaw is degrees)
Result: unknown
Files: src/entities/actor-part-transforms.h src/entities/actor-part-transforms.cpp
Build: build-request-8ba68a6788e2 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2027-01-01T02:12:12.124Z — mimita-continuation

Follow-up yaw fix + valid final two-client proof. Generation 1785 (DLL fdf3577a9588cb8c0f53fde3c7bd755bff114f68084d8b823ec75430c3f74140, attempt game-dll-20270101T014944672524Z-1d5867, request build-request-8ba68a6788e2) fixed ActorParts::buildPlayerCharacterPoseBoxes treating ServerPlayer/NPC yaw (degrees) as radians. Two-client run 20270101_020804 (gen 1785) 11/11 complete: host Play Test used fallback port 24567 because another active run held 1357; client-02 joined 127.0.0.1:24567 (join accepted assigned_player_id=2 required_map_id=game_authoring_actor_correctness_v1 server_run_id=20270101_020804). Both clients bound/posed 8 parts (391/336 unique server-tick rig samples; 51 matched server ticks max translation diff 0.0 m, max quat diff 0.036 deg leftLeg); claims for players 1/2 node_count=8 rig_hash=8aac5c082f0f5687; server boxes 4 events at ticks 2498/3309/3734/4646 box_count=7 names antenna,head,leftArm,leftLeg,rightArm,rightLeg,torso (ghost_hat excluded, antenna included); tool wound/heal 4 events for both players, HUD 31/24. Intermediate run 20270101_020323 (11/11 operator but client-02 hit another run's 1357 host and failed map load) is discarded. Gen 1785 postmortem: total 601.1s vs 45s expected; compile 516.6s dominated by map-editor.cpp 171.4s, server-npcs.cpp 89.1s, player-animation.cpp 85.3s (shared tree included concurrent agent changes); peak CPU 100%, min free RAM 486 MB, max per-TU queue wait 492.4s; suggestion: avoid requesting a build while other agents are mid-edit and batch small fixes. Evidence docs updated to 020804/1785; entity-editor.md contract appended (lease expired) with decision; proof task actor-primitive-correctness-v1 remains proven (task-proof-bf89dc365842). Human visual acceptance still separate.

## Agent suggestion

### 2027-01-01T03:48:58.370Z — mimita-continuation

Evidence update 2027-01-01 (mimita-continuation), server raycast parity + primitive NPC drift + build postmortem:

1) AimTools server raycast parity implemented in `src/tools/aim-tool-runtime.cpp` (`actorBodyBoxes` now calls `ActorParts::buildPlayerCharacterPoseBoxes` for players; player fallback yaw converts degrees->radians; player forward fallback converts degrees). Published in generation 1788 (DLL sha256 3f3101cfb71a6547cf7ff75f0e08d6120ae5baf9770798e526895142588aa68a, build attempt game-dll-20270101T052... actual `game-dll-20270101T025726724659Z-cdd22b`, request build-request-5e7646a649b1, note 650fdf1969c2). No line-level compile errors; gen 1789 (`game-dll-20270101T034115947790Z-12e5bc`) included it too.

2) Two-client server `combat.raycast` proof run `20270101_033637` on gen 1788 (project `actor_raycast_probe_v1`, a copy of `game_authoring_actor_correctness_v1` with the animation script replaced by a probe server script; host Play Test via real UI click, fallback port 24567; client-02 joined 127.0.0.1:24567). Probe script `attach_anim_script` sha256 c2ee2107462f2442b8b2fc9190772243b00db67178b27d1b784ef9dfead029ec; results in `docs/evidence/playable-character/20270101_033637-raycast-probe.json`. Target actor root (12.1608,-12,2.31) yaw -90°; three horizontal rays from root+(+5,0,z) toward -x:
- z=root+2.10 through `ghost_hat` (collision=false, size 0.8x0.8x0.25, center z 4.36): **0 actor hits**, world_hit=false. Expected entry distance 4.60 if included.
- z=root+1.75 through `antenna` (collision=true, size 0.25x0.25x0.5, center z 4.06): **1 actor hit** at distance **4.875 m** exactly matching antenna entry x=12.2858 (0.125 half extent). `body_part` reports "torso" because ActorBodyPart enum has no antenna part and maps nonstandard parts to torso; hit distance and z prove antenna geometry.
- z=root+0.40 through torso row: 1 actor hit at distance 4.10 m = `leftArm` (closer rotated collision box), confirming collision parts participate.
Evidence files: `20270101_033637-raycast-probe.json`, `20270101_033637-operator.json`, screenshots `20270101_033637-open-probe-project.png` and `20270101_033637-start-playtest-host.png`. First probe attempt run 20270101_033208 failed due to CRLF-mangled script blob (fixture error, excluded); blob rewritten as LF bytes and verified sha before this run.

3) Locked primitive-NPC drift probe run `20270101_034326` on gen 1788 (project `actor_npc_drift_v4`; primitive NPC spawned at (6,0,2.13) via real fixture commands, locked every 60 ticks with `npc.set_move_input(x=0,y=0,duration=5)` while full 6-part limb pose swings ±1). 53 `npc_drift.probe` samples over 26.106 s (tick 30..1590) all show **exactly (6,0,2.31)** (1 distinct position, range x 6..6 y 0..0 z 2.31..2.31). Claim rig hash 0183bd70f8d31821 nodes head,leftArm,leftLeg,rightArm,rightLeg,torso. No root drift observed during locked limb animation; earlier unlocked run's movement was AI navigation/per-move input, not rig drift. Evidence `docs/evidence/playable-character/20270101_034326-npc-drift-probe.json` + operator JSON/screenshot.

4) Gen 1788 build postmortem (note included our aim-tool change among 3 notes): total 1999.4 s; compile 1624.8 s, link 6.3 s, object_scan 95.9 s, queue_wait_max 1609.1 s, start manifest_snapshot 157.7 s; header_fanout 83; slowest TUs `src/actor/player-ai.cpp` 85.8 s, `src/mapeditor/map-editor.cpp` 69.1 s, `src/network/server-gamemode.cpp` 59.0 s, `src/luau/luau-script-host.cpp` 56.5 s, `src/engine/engine-tick-ui-game-hud.cpp` 53.7 s; resource peak CPU 100%, min free RAM 384 MB; max queue wait 1609 s. Largest measured cause: compile time + heavy queue wait under resource pressure, not link/codegen. Suggestion before another build: avoid adding broad combat TU includes; keep helper logic in shared `actor-part-transforms` header (already done) and schedule integration builds away from concurrent test/runtime CPU pressure; future queue-wait reduction requires resource scheduling, not per-agent code edits.

## Agent suggestion

### 2027-01-01T05:41:05.779Z — mimita-continuation

Client raycast collision=false proof added (2027-01-01, gen 1790, run 20270101_053933, project fixture actor_client_raycast_probe_v1 in sandbox .dev/client-raycast-worldprojects): normal client revolver fire via agent.shoot (weapon.attack.local_request/command, no weapon_blocked/clearance block) through collision=false ghost_hat box claimed 0 hits / target 0 (ray-distance to probe center 0.00075 m, box entry 32.188 m), while a ray through collision=true antenna box claimed target 2, 1 hit, 15 damage (ray-distance 0.0141 m, box entry 31.889 m). Fixture changed only for isolation: ghost_hat local z moved 2.05->8.0 to clear the revolver's configured 2.0 m beam_thickness from other colliders; server script poses only host id1 rightArm {0,-90,0} above floor; target id2 teleported to (-20,0,2.31) and left unclaimed rest pose; one calibration shot measured muzzle local offset [2.6183,-0.72,0.94] for parallax-correct camera aim. Evidence docs/evidence/playable-character/20270101_053933-client-raycast-probe.json and 20270101-053933-client-raycast-proof.md; journals logs/2027-01-01/20270101_053933/. Also captured negative attempts 20270101_052613 (agent.aim CamForward uninitialized direction bug -> new issue-eb474eb43715) and 20270101_053316 (fat 2 m beam hit posed arm despite missing ghost_hat box). Limits: client local trace/claim proven; server damage acceptance and server combat.raycast parity are separate (20270101_033637); human visual acceptance remains unclaimed.

## Agent suggestion

### 2027-01-01T07:54:22.574Z — plan-parts-live

Playable primitive character + authored Primitive Pulse Tool proven together in two-client gen 1790 TDM run 20270101_073909: both clients client.player.primitive.bind built 8 parts (antenna, ghost_hat, head, leftArm, leftLeg, rightArm, rightLeg, torso) local+remote; server anim claims players 1/2 node_count=8; both clients loaded attach_tool_script_client e16b397f and rendered Tool HUD; server primitive_tool.use applied player 1 wound 40 (100->60) and player 2 heal 25 (3->28) at 07:44:09.105/136Z from both clients agent.shoot; clips/screenshots in docs/evidence/luau-tdm/20270101-073909/. Sandbox fixture from game_authoring_actor_correctness_v1 with beam disabled; Tool use is self-targeted on_attack. Human visual acceptance open.
