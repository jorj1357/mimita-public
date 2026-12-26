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
