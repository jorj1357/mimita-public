# issue-d5ecfe5fe7ec: Convert actor GLB body parts into selectable named editor parts and add Explorer icons

## Human report (verbatim, immutable)

> aactor limbs cuz the bodies are from glb we need like a converter from like 
> actor glb to like ingame parts 
> cuz all the parts ahve the same position and stuff and all are named actorlimb  but wanted them to be like head leftarmrigarm etc 
> 
> can u plan with me abt what  is left to do and whats missing? and then we make it so we give a issue to another agent  abt hwo to fix 
> 
> adn then we are trying to get toward that end goal
> 
> stuck on right nwo that bod aprts fo actors arenttreated like actual parts 
> and still no icons or smbols for things like models etc


## Agent suggestion

### 2026-12-24T21:18:05.464Z — actor-parts-planning

Implementation handoff for issue-d5ecfe5fe7ec. Rule R-MAP-EDITOR-AUTHORED-ACTOR-01. Work in order:

1. Reproduce with abusivegirl3 and an older placed actor. Inspect source GLB node indices/names, mesh bounds, hierarchy, bind transforms and actual editor rows. Trace player-loader -> PhysicalBodyPart -> MapAttachment role -> preview and picker. Establish whether the reported shared positions are origins, transforms or display values.
2. Reuse loader identity and existing attachment owner for stable per-asset part bindings. Match known names where unambiguous, support several nodes per role, expose unmapped parts for manual assignment. Derive or explicitly author pivots in local space and apply parent transforms once. Preserve skinning and source GLB; do not infer left/right from a posed world position.
3. Show named children and their distinct identities in Explorer, with clickable viewport geometry and configurable reveal. Make existing actors bindable through an explicit undoable action preserving saved IDs. Verify transforms against the actual rendered mesh.
4. Add consistent icons with text labels for model, actor, limb and other Explorer kinds, using existing UI assets or drawing primitives. Cover expanded/collapsed and selected states and legibility at normal UI scale.
5. Establish which edits are preview-only and which runtime owners consume them. Specify collision, scaling and replication behavior before enabling unsupported live edits. Verify save/reopen, undo/redo, animation and Play Test with pinned events plus visual inspection. Test duplicate names, shared origins, missing roles, multiple meshes and skinned assets.

Open decisions for user review: automatic pivot fallback for merged meshes; whether arbitrary named parts appear alongside six role shortcuts; scope of runtime transform/collision changes. Do not silently rewrite assets. Leave issue open until runtime and visual proof are recorded.

## User context

### 2026-12-24T21:19:31.536Z — actor-parts-prompt

<!-- user-context:ctx-3c330259b08f -->
Context: `ctx-3c330259b08f`
Source reference: `codex-actor-parts-prompt-20261224`

```text
can u make a prompt for a new agent to  implenent and figugre that out 

and yes acots supoort any number of parts 100%
```

## Agent suggestion

### 2026-12-24T21:20:09.567Z — actor-parts-prompt

Implement and investigate issue-d5ecfe5fe7ec in C:\mimita-v9. Read AGENTS.md, docs/ROUTER.md, the issue and its discussion, and routed specs including R-MAP-EDITOR-AUTHORED-ACTOR-01. The user confirmed actors must support ANY number of parts, including nested custom parts and non-humanoid rigs. Six humanoid roles are optional shortcuts.

First reproduce the reported generic ActorLimb rows and shared positions using abusivegirl3 and an existing placed actor. Trace GLB nodes/meshes and bind transforms through player-loader, PhysicalBodyPart, MapAttachment, preview, selection and Explorer. Identify the first incorrect step with evidence.

Implement stable named part bindings using existing owners. Preserve source GLB, hierarchy, skin weights and saved IDs. Support multiple meshes per part, duplicate names, shared origins and unmapped parts with explicit assignment. Establish local pivots and apply transforms once. Avoid guessing left/right from posed positions.

Make visible parts selectable in the viewport and Explorer, with editable local move/rotate/scale, undo/redo, save/reopen and legacy binding migration. Add recognizable model/actor/part icons with text labels. Specify and prove runtime behavior of supported edits, including collision and replication where applicable. Clearly mark preview-only or unsupported edits.

Follow spec-first and shared checkout coordination/build rules. Use the root dev-loop for approved builds and pinned live proof. Verify a >6-part nested actor, a non-humanoid actor and rigid/skinned assets, plus duplicate names and shared origins. Record run IDs, journals, screenshots, remaining gaps and changelog. Preserve unrelated work. Keep the issue open until runtime and visual proof are recorded.

## User context

### 2026-12-24T21:20:47.416Z — opencode

<!-- user-context:ctx-614dc1401b62 -->
Context: `ctx-614dc1401b62`
Source reference: `ses_d59a8398dffex3i2qMWMHXHW78:msg_2a9ed8b90001Dt5n4wWGWJkB7t`

```text
Implement issue-d5ecfe5fe7ec in C:\mimita-v9.

Read AGENTS.md, docs/ROUTER.md, the issue discussion and relevant specs.

GOAL
Actors must support ANY number of named, editable parts, including
nested parts and non-humanoid rigs. Head, leftArm, rightArm, etc.
are optional shortcuts.

INVESTIGATE
Currently actor limbs appear as generic ActorLimb objects with
apparently identical positions. Trace GLB nodes, transforms,
PhysicalBodyPart, MapAttachment, preview and Explorer.
Reproduce using abusivegirl3 and identify the first incorrect step.

IMPLEMENT
- Bind actual GLB geometry to stable named actor parts.
- Support arbitrary part counts and nested hierarchies.
- Preserve source GLBs, skin weights and animation.
- Give parts correct local transforms and pivots.
- Click visible limbs to select their Explorer rows.
- Support move, rotate and scale with gizmos.
- Add recognizable Explorer icons for models, actors and parts.
- Support legacy actors, undo/redo and save/reopen.
- Clearly distinguish preview-only edits from runtime-supported edits.

VERIFY
Test a humanoid, a non-humanoid and an actor with more than six
nested parts. Test duplicate names and shared origins.
Use the approved root dev-loop build and live runtime proof.
Record run IDs, journals, screenshots and remaining gaps.

Follow shared checkout coordination and spec-first rules.
Preserve other agents' changes. Keep the issue open until proven.
```

## Agent suggestion

### 2026-12-24T21:37:33.993Z — actor-glb-parts

2026-12-24 actor-glb-parts: reproduced; abusivegirl3 GLB has six distinct node translations and no skins; first incorrect step is ensureActorRigChildren/spawnActorModel creating placeholder ActorLimb records with zero transforms and no source node binding. Implementing shared catalog binding from loaded Player nodes/physical/extra parts, ActorPart records with source node/path/rest/pivot, arbitrary/nested parts, picking, icons, legacy migration, preview + runtime position/rotation.

## Attempt

### 2026-12-24T21:41:19.417Z — actor-glb-parts

Source: build (build-request-60f71b1894b4:requested)
Hypothesis: Actor GLB named parts and icons
Result: unknown
Files: src/mapeditor/map-editor.cpp, src/mapeditor/map-editor.h, src/mapeditor/map-editor-commands.cpp, src/entities/player-loader.cpp, src/network/server-npcs.cpp
Build: build-request-60f71b1894b4 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-24T21:41:38.493Z — actor-glb-parts

Decisions recorded in docs/specs/entity-editor/entity-editor.md: ambiguous names left to creator with exact node path preference; default pivot = center of all node mesh bounds, editable via pivot fields (local position compensates so geometry stays put); authored part transforms are absolute rest-space with stored loader rest baseline (identity delta at default preserves animation); runtime supports position and rotation via server NPC skeleton rest transform, scale/collision/skinning explicitly preview-only/follow-up.

## Attempt

### 2026-12-24T21:42:51.989Z — actor-glb-parts

Source: build (build-request-5f5807436b7c:requested)
Hypothesis: Fix actor part helper forward declarations
Result: unknown
Files: src/mapeditor/map-editor.cpp
Build: build-request-5f5807436b7c generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-24T21:44:07.543Z — actor-glb-parts

Source: build (build-request-3388ebda719c:requested)
Hypothesis: Fix actor part helper forward declarations
Result: unknown
Files: src/mapeditor/map-editor.cpp
Build: build-request-3388ebda719c generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-24T21:44:17.643Z — actor-glb-parts

Build in progress: bindActorModelParts catalog from loaded GLB nodes (mesh bounds, rest world/parent chain, node path, duplicate-name suffix, canonical role shortcut only), ActorPart records with source node/rest/pivot and absolute authoring, nested parent links, undoable legacy ActorLimb upgrade preserving IDs, preview nested transforms applied once, picker scans all bound parts mapped to Explorer IDs, Explorer type badge glyphs/text, server Play Test runtime applies authored position/rotation to skeleton rest. Compile fix added forward declarations.

## Attempt

### 2026-12-24T21:46:32.522Z — actor-glb-parts

Source: build (build-request-740c1eb777e2:requested)
Hypothesis: Fix Vertex bounds, remove placeholder spawn limbs, actor part validation/dump
Result: unknown
Files: src/mapeditor/map-editor.cpp, src/mapeditor/map-editor-commands.cpp
Build: build-request-740c1eb777e2 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-24T21:47:45.558Z — actor-glb-parts

Source: build (build-request-d6ddea93e2d8:requested)
Hypothesis: Fix preset field access in actor part binding
Result: unknown
Files: src/mapeditor/map-editor.cpp
Build: build-request-d6ddea93e2d8 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-24T21:49:35.372Z — rpg-editor-diagnosis

<!-- user-context:ctx-00aef481566b -->
Context: `ctx-00aef481566b`
Source reference: `codex-rpg-editor-live-feedback-213856`

```text
&#x20;yes so  liek whats missing in teh code or has no evidence 

If I just like speak it out loud, like what I'm doing. Go map editor, map editor one. Actually, we're gonna restart because I'm gonna reset the generation. We need something that like shows like what generation. We need like version info, but we already have that. But maybe a more like visible version. Like press escape and you can see like build number and stuff. Or like debug. Yeah, go to like options and debug. Yeah, we should start doing that because then it's like it'll be like more of a realistic-ish platform. Maybe. By that I mean like separating just debug logs and stuff and all this information from like prettiness what the end user would see. But okay, we're gonna restart. We're gonna restart it. Launching generation 1560. Launch failed, client not started. Beamita process is still alive after cleanup. So there's just one alive. Stop selected. Wait. Wait. Now there's zero alive. Launch stable Mimita again. Waiting for client readiness. There it's going. It launched. Launched me into fun Counter-Strike mode. We need to, we need to redo this. This is just totally unrelated, but we need, we should redo this in Lua entirely. Because Lua, the NPC behavior in C++ version of it isn't there yet. Okay, fun Counter-Strike is fun. And yes, definitely we need to recreate that. Going into the editor mode for, oh decals from the previous game. Like I was just playing the fun Counter-Strike, like those are persisting and those are in the map editor now when I'm, I'm like I'm looking at, I saw them in the area where I was. Okay, yeah, actor limb. Oh, but they all have their own like, yeah, and the dropdown for actor object still doesn't work. Like I click it and nothing happens. I don't even know where I would start. I'm like scared of the animation editor. I don't know how I would even do that. We need to be, yeah, we need to, yeah, I was just about to say we need to make a new clip. Okay, new one. I'm making a clip. I'm looking for more of like a timeline. Oh, I found it. It's at the bottom. It's just, yeah, the things are just working. It's just like not. That's so interesting. The things work code-wise. It's just like the interface isn't like instantly understandable. Like there's two timelines and like stuff like that. Need to be able to use the gizmos to edit the parts of it. Like we can, oh, I need to also be able to rename the name of the clip. I don't know where to, I don't know how I would rename it. Yeah, I don't know how I would rename it. I'm pressing four for rotate, it doesn't open it. So I'm pressing the button for rotate and I'm rotating the head and the properties are updating, but the actual like visual of the head isn't updating. Also the intention, yeah, because if every, if every part of the actor is treated just like a normal part, then rotating and moving and scaling the parts should make sense for the, so we need to convert the limbs to being parts. We might not, don't even have to call it like an actor limb. Like it would just be like a, just a part. Parts with like relations between them. Yeah, animation, I want to do it like Blender. Like I really feel like if we, we should just look at the code that Blender has and then like make that our code and then like build off of that. Like instead of having to remake the GUI and stuff. Because our GUI, like the function and stuff are working, but I feel I don't know how to work with AI to make like a really good like UI. Like it would almost have to be made like in Python almost or Lua. Yeah, probably Lua really, that's the only reason it's Lua is because I know how to, that's the only reason it's Lua is because I know how to, how to edit it. I don't really know Python that well. But if we, yeah, if we just define, we should define GUIs and stuff through Lua instead of C++. But yeah, I'm trying, I click, yeah, I can click the limb, but in the object explorer it doesn't, it doesn't count as me clicking it. And you have to like go into the, I'm pressing like two and then I'm pressing the in the animation menu like buttons and like scale and rotate stuff and it doesn't, nothing will change the actor position of like any of the anything. Nothing moves it at all. So like why? Like we, I don't know why that even is broken. But like once we figure out why then we need to make it so it doesn't be broken ever again. Or like if we're implementing it wrong, I don't know. What I don't know what the problem is. I'm curious to see, I wonder if like me just speaking this stuff out loud doesn't work maybe. Or I'm not like thinking about this enough. I don't know what the problem is
```

## Agent discussion and suggestions

### 2026-12-24T21:50:02.985Z — rpg-editor-diagnosis

Message: `msg-16df1955c207` (message)

Subject: Live editor selection evidence

Run 20261224_213856 shows viewport part selection events for head/torso/arms, but the animation click branch calls animationSelectPart then returns without selecting the matching Explorer attachment (map-editor.cpp around 12914). Please include synchronization of animation and Explorer selection in your actor-part work, preserving rig identity. User also reports rotation fields changing with no visible pose. The journal has move gesture commits but no rotate commit in the inspected run. Please coordinate before editing shared map-editor.cpp.

## Attempt

### 2026-12-24T21:53:10.314Z — actor-glb-parts

Source: build (build-request-aa72d0e59400:requested)
Hypothesis: Rebuild latest actor parts edits
Result: unknown
Files: src/mapeditor/map-editor.cpp
Build: build-request-aa72d0e59400 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-24T22:02:39.264Z — actor-glb-parts

Source: build (build-request-3bf692369a3e:requested)
Hypothesis: Client runtime actor part transforms and shared owner
Result: unknown
Files: src/entities/actor-part-transforms.h, src/entities/actor-part-transforms.cpp, src/engine/engine-tick-render.cpp, src/network/server-npcs.cpp, src/mapeditor/map-editor.cpp
Build: build-request-3bf692369a3e generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-24T22:03:57.917Z — actor-glb-parts

First isolated scenario 20261224_215541 on gen 1566: bind events show humanoid catalog 6/reparented-to-torso nested 5, griever 19/duplicate_name_parts 18, fixture 10/nested 9/maxdepth 3/duplicate_name_parts 2/shared_origin_parts 1; undo/redo/save/reopen/transform/pivot/name events passed. Failures identified: scenario expected wrong nested counts (loader socket reparents canonical parts under torso), editor project.open cannot switch projects (use worldproject open for legacy), invalid name token split, and Play Test runtime event absent because client remote NPC replicas render from snapshots rather than server body. Added shared ActorParts transform owner used by preview, server check, and client remote-NPC runtime render; rebuilding and rerunning scenario.

## Attempt

### 2026-12-24T22:06:02.529Z — actor-glb-parts

Source: build (build-request-bc3b7bb244d6:requested)
Hypothesis: Add viewport pick probe and rebuild
Result: unknown
Files: src/mapeditor/map-editor.cpp, src/mapeditor/map-editor.h, src/mapeditor/map-editor-commands.cpp
Build: build-request-bc3b7bb244d6 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-24T22:07:21.498Z — actor-glb-parts

Created follow-up issue-95ed539d592d for actor part runtime scale/collision/skinning/visibility. Added deterministic fixture assets/entity/player/test/actor-parts-fixture.glb (derived from mimita-girl-v5 with nested duplicate-name and shared-origin mesh nodes) and assets/avatars/actorparts_fixture/avatar.json; added scenario devscripts/scenarios/map_editor_actor_glb_parts_v1.json.

## Attempt

### 2026-12-24T22:18:43.625Z — actor-glb-parts

Source: build (build-request-d3d3f49cad39:requested)
Hypothesis: Fix runtime replica wire-name match and rebuild
Result: unknown
Files: src/engine/engine-tick-render.cpp
Build: build-request-d3d3f49cad39 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-24T22:23:10.459Z — actor-glb-parts

Source: build (build-request-1c4dd9b963a6:requested)
Hypothesis: Diagnose runtime replica part application
Result: unknown
Files: src/engine/engine-tick-render.cpp
Build: build-request-1c4dd9b963a6 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-24T22:44:44.222Z — actor-glb-parts

Source: build (build-request-4efca6e2360c:requested)
Hypothesis: Legacy migration selection and bind robustness
Result: unknown
Files: src/mapeditor/map-editor.cpp
Build: build-request-4efca6e2360c generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-24T22:46:02.517Z — actor-glb-parts

Runtime proof progressed: gen 1570 scenario 20261224_223007 passed 20/20 with humanoid+griever+fixture runtime applied 3/3 after actor wire-name prefix match and idle behavior/positions on safe floor. Legacy proof now runs in same project: after deleting one bound part, tests explicit ActorLimb placeholder under torso migrated in place by actor_bind preserving ID (legacy_upgrades). Build request build-request-4efca6e2360c queued for resource pressure; no compile started yet.

## Agent suggestion

### 2026-12-24T22:57:44.155Z — actor-glb-parts

FINAL EVIDENCE: isolated scenario run 20261224_225514 passed 21/21 assertions on pinned generation 1571 (game-g1571.dll sha256 17519af2cb42bfd84887279d52077780c0aec57e55a8b2becf70290143504f8d; build attempt game-dll-20261224T224558451363Z-0589a4 revision 3740f98f6da47c8efbb8467aeb5d9523b3a181b1ea27067d727a0c22ba5abea8). Result logs/2026-12-24/20261224_225514/scenario-results/map_editor_actor_glb_parts_v1-scenario-map_editor_actor_glb_parts_v1-f16a5d96.json; client journal logs/2026-12-24/20261224_225514/client-01/events.jsonl. Binding: humanoid 6/nested5, griever 19/dup18, fixture 10/nested9/maxdepth3/dup2/shared1, legacy migrated head preserved ID limb_a94343f2fdec3a907e3f4534d101f8eb with legacy_upgrades1/already_bound5. Pick probe matched exact Explorer ID actor_cfee04c40b9dc994dc102004112e3b24_head. Save/reopen ok; undo/redo 2/2; runtime applied client_runtime 6/19/10, missing 0, position/rotation true, scale/collision false. Screenshot reviewed with Explorer badges and selected ActorPart. Follow-up issue-95ed539d592d for scale/collision/skinning/visibility. Changelog docs/changelog/2026-12-24/20261224_225514-map-editor-actor-glb-parts.md validated.

## Resolution

### 2026-12-24T22:58:23.882Z — actor-glb-parts

Implemented actor GLB parts: arbitrary/nested named ActorPart records bound to loaded GLB nodes, rest-space transforms/pivots, legacy ActorLimb migration preserving IDs, preview/picking/Explorer icons/undo/save/reopen, and client runtime position/rotation transforms. Pinned scenario passed 21/21.

Evidence: Run 20261224_225514 gen 1571 PASS 21/21; result logs/2026-12-24/20261224_225514/scenario-results/map_editor_actor_glb_parts_v1-scenario-map_editor_actor_glb_parts_v1-f16a5d96.json; proof evidence-0932723390f8; changelog docs/changelog/2026-12-24/20261224_225514-map-editor-actor-glb-parts.md; follow-up issue-95ed539d592d for runtime scale/collision/skinning/visibility. (integration, proven)

## Agent suggestion

### 2026-12-25T05:04:47.246Z — creator-parts-spawner

User context ctx-947c979091b7 reiterates that actor body parts should be normal selectable parts with editable colors and textures. Existing per-limb renderer work is tracked in issue-584a0c67d3b3. Preserve stable part identity and authored material overrides.
