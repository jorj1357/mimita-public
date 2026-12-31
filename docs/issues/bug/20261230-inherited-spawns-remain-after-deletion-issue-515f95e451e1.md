# issue-515f95e451e1: Inherited spawns remain after deletion

## Human report (verbatim, immutable)

> need to maek it so  the default spawn things  can be total deleted from a creation like cuz righ tnow id have them selected and want to delete but deltee and nothgin happesn it jsut sas [deleted} need tom aek it so the dont even work like deleted total delete its ok to not have them in the project bc u can just add a block and stuff like ur fine withoutht hem


## Attempt

### 2026-12-30T05:42:39.059Z — spawn-delete

Source: build (build-request-a1c0b80acf9e:requested)
Hypothesis: Verify inherited spawn deletion and empty manifest persistence
Result: unknown
Files: src/mapeditor/map-editor.cpp, src/gamemode/map-config.cpp
Build: build-request-a1c0b80acf9e generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-30T05:47:04.077Z — spawn-delete

Generation 1714 built successfully in 111.347 s. Postmortem .dev/build-timings/game-dll-20261230T054250716946Z-2beac0.json records changed-source preflight 82.317 s and link 13.220 s. Preflight dominates; investigate its measured overhead before changing build policy. Live deletion/reload proof pending.

## Agent suggestion

### 2026-12-30T05:47:10.722Z — spawn-delete

Clarification: preflight contains actual compilation. Slowest TU map-editor.cpp 81.892 s, map-config.cpp 49.447 s (parallel); link 13.220 s. Optimize the large editor TU only with measured evidence.

## Agent suggestion

### 2026-12-30T06:03:00.066Z — spawn-delete

Runtime proof: isolated run 20261230_054712, generation 1714, client-01/events.jsonl emitted map-editor.object.deleted for spawn_glb_spawn_blue and spawn_glb_spawn_orange on fork spawn-delete-live-054712. Saved map had complete=true, entries=[]; map-editor.reload.result success=true revision 16. Server spawn selection and human visual acceptance remain unverified. Original tdm-luau was unchanged.

## Agent suggestion

### 2026-12-31T19:23:09.875Z — spawn-diagnosis

Live report investigation, context ctx-1d4a40088b6c. Run 20261231_191530 client journal: map-editor.object.deleted removed spawn_glb_spawn_blue and spawn_glb_spawn_orange in tdm-luau. At Play Test spawn.server-selected chose spawn_player (creator_spawn), authored_count=1, inherited_count=0, manifest_complete=true. client.actor.spawn_packet_applied at 19:18:45.802Z applied position [0,0,-17.053] and velocity [40,0,0]. Working map has spawn_player at [0,0,96.801] and a large block centered at z=-71.632 with height 105.617. Existing standing validation snapped the spawn down to the floor. config/spawnvelocity.json has enabled=true, speed=40, mode=look; player respawn path honors it except free_for_all. Deletion and selection succeeded in this run. Investigate whether creator TDM Play Test should suppress the launch impulse and how to report authored-to-standing displacement. No live project or runtime was modified. Confirm desired policy and replay on an isolated copy before changing shared behavior.
