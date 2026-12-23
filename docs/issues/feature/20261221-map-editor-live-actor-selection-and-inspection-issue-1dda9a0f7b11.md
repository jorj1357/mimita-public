# issue-1dda9a0f7b11: Map editor live actor selection and inspection

## Human report (verbatim, immutable)

> actors should be objects in the map eidtor and selectabel and inspectable like a dropdown with their info like what inventory and what name and limbs and health and stuff


## Attempt

### 2026-12-21T21:12:54.916Z — actor-inspector

Source: build (build-request-7e6d64ad39ec:requested)
Hypothesis: R-MAP-EDITOR-ACTOR-01 selectable live actor inspector
Result: unknown
Files: src/mapeditor/map-editor.cpp, src/mapeditor/map-editor.h
Build: build-request-7e6d64ad39ec generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-21T21:17:51.199Z — actor-inspector

Source adds read-only live actor outliner, approximate viewport picking and expandable identity, health, limb and local RPG inventory sections under R-MAP-EDITOR-ACTOR-01. NPC and remote inventory is unavailable without an actor inventory snapshot. Build request build-request-7e6d64ad39ec was approved before final source edits but not started due to sustained host resource pressure. Compile and pinned runtime selection, expansion and despawn proof remain open.

## Attempt

### 2026-12-21T21:23:57.833Z — ffatest-impl

Source: build (build-request-7e6d64ad39ec:superseded)
Hypothesis: build build-request-7e6d64ad39ec reached superseded
Result: blocked
Build: build-request-7e6d64ad39ec generation=0
Run: 
Next: read the build postmortem and fix the first cause

## User context

### 2026-12-22T19:46:20.928Z — opencode

<!-- user-context:ctx-c99464e485d9 -->
Context: `ctx-c99464e485d9`
Source reference: `ses_d60b5a315ffei3G3YXHnrowk0E:msg_29f4a5d02002nWsHo6KTJ5ezw3`

```text
You are a subagent spawned by another session.
Read-only investigation in C:\mimita-v9. Do not edit/start processes. Task Slice 8 (Add Actor, avatar/body/behavior presets, editable origin/limb/cosmetic hierarchy, reusable actor presets, preview body, live vs authored separation; issues issue-1dda9a0f7b11, issue-848a5ba01470). Inspect src/entities/player.*, actor-body, avatar, config/actor-presets/*, src/npc/*, src/mapeditor/map-editor.* visitEditorActors/createAuthoredChild, src/avatar/avatar-editor*, src/worldproject/*. Return existing capabilities, exact gaps, smallest safe implementation steps to add persisted authored actors + preset selection/creation in map editor and preview. No edits.
```

## Agent suggestion

### 2026-12-22T20:30:56.352Z — rpg-creative-cont

Slice 8 authored-actor placement now runtime-proven separately from read-only live actors on gen1504 run 20261222_202801: root Add Actor created persistent actor_a5f5d32ba9d0dffcb958d517dbc7dd85 in map.json authored_actors; reload kept record and mapeditor select selected it; live actor inspector behavior unchanged. Remaining: editable preset/avatar/behavior fields in inspector, preview body, Play Test binding. Evidence also linked in issue-848a5ba01470.

## Agent suggestion

### 2026-12-22T20:39:08.802Z — rpg-creative-cont

Slice 8 authored actor inspector fields proven on gen1505 run 20261222_203557: selecting persisted actor_3cdeeea01551cadb52bd5eea08347b30 exposes preset/behavior/avatar/enabled controls; preset cycle changed slice8_goblin->slice8_guard (resolved role guard_grunt/appearance goblin/animation guard_idle), behavior set elite_squad, avatar set abusiveboy, enabled false; yaw 45 and position [30,20,5] persisted/reloaded; undo restored enabled. Events map-editor.actor.field.changed and map-editor.entity.transform.applied kind authored_actor. Remaining authored actors: preview body, cosmetics, Play Test binding; live actor read-only inspector unchanged.

## Agent suggestion

### 2026-12-22T21:01:17.291Z — rpg-creative-cont

Slice 8 final proof gen1507 run 20261222_205951: authored actor preview body uses shared MenuAvatarPreview/AvatarSystem/renderNetworkPlayer path; preset cycle goblin(cosmetic_count0)->juggernautv1(cosmetic_count6) with model_loaded true part_count6, zero preview.failed; Play Test spawned enabled actor with resolved preset avatar and skipped disabled actor (map-editor.actor.playtest.spawned/skipped). Remaining limitation: per-actor cosmetic overrides and limb hierarchy editor, human visual review.

## Agent suggestion

### 2026-12-22T22:28:16.750Z — rpg-creative-cont

Gen1513 run 20261222_222703 actor preview focus proof: reopened slice8_preview_probe, selected actor_9f9e989303db6884c34313430febe2b9, emitted map-editor.actor.preview.rendered actor juggernautv1 cosmetic_count6 model_loaded true part_count6 animation juggernaut_idle; agent.input key f down/up emitted map-editor.camera.focus center [12.1897,-70.6973,5.0046] radius_m0.5 distance_m1.5 camera_pos [12.1897,-69.2201,4.7441], so camera is 1.5m along -Y facing actor center. Screenshot actor_preview_focus.png showed desktop REAPER window instead of game due dashboard_pending placement, so visual screenshot/human review remains unproven. Origin/cosmetic/limb hierarchy per-actor editing beyond avatar-owned settings still open.
