# issue-080f9d15a74f: Monster animation export and practical triangle-based map authoring workflow

## Human report (verbatim, immutable)

> Okay, I wanted to talk about some general issues I found with the game. Survive the disasters mode, the fog needs to needs to disappear after the game is done. And I'm not at 60 hertz performance on Survive the Disasters. So if you, if you are in Survive the Disaster then you leave and then you rejoin, like all the stuff needs to be clear, cleared. And then maybe we could spend time like making a nice plan about how to, like because I feel we might be getting to a point where we could just have a general function that we call that just clears anything special that a game mode does, like fog or rain or special skybox effects or just anything strange that a game mode might do that you might, that you probably don't want in another game mode. Also, if you die in Survive the Disasters, it needs to be like you just, you spawn again instantly, but it says you're, for this round you can still play but it won't, it won't count, your points won't count. And also when a disaster starts, don't teleport everybody back to the same spot. Just start the disaster and then just let everybody, just let everybody be at the same spot. Also NPCs with the big body, we need some kind of, we need to work with AI about this to get, I have custom animations for like all the monster avatars in Blender. And if we could find, like if we can just find the file and then like export them with a Python script of some sort because it's just all like using the same somewhat keyframes and stuff. Or if you could be able to investigate that file and then export them and get them into the repo like in a format that like makes sense, that would be awesome. If we can just get that to happen. And then yeah, clear the fog after the game's done. We need like a specific map. We need to, I feel like we should, we should make the map editor better for this because all I really do in Blender is like like putting one block down and then vertex snapping. So if we could do like, like point line plane or point line face, like the smallest face of something is a triangle. And so you just like stack triangles over and over together. Like that's what you collide with, but you might be able to present it like a square or something. Also NPC like client, track the NPC positions because I'm still, they still jitter back and forth. I don't know why
> 
> can u put these in issue tracker
> 
> and need to maek more disasaters and prove the ones working right now are workgin
> 
> and make the first disasters prove that general systems work and work across gamemodes it would be really nice to use thi smode to 
> 
> like gravit gun , phsical entities lek crates
> 
> destructible world
> arbitrary .glb import and use liek a duck, a soda can , more weapon models, etc 
> 
> and for fun genreally


## Agent suggestion

### 2026-12-07T05:59:43.090Z — export-monster-animations

Export scope for ctx-2c8b55b68372: use the latest source C:\\important\\quiet\\blender-projects\\mimita sizing 9.blend, add a source-id option to the existing batch exporter, inventory all source rigs, and emit only clips passing the existing six-part/reference-pose export contract into a separate imported/mimita_sizing_9 directory. Keep review/unsupported entries in its import manifest and do not auto-apply clips to avatar profiles or invent sounds, weapons, or hitboxes from animation poses. Existing spec holds five Boomer rigs for review because of root-basis mismatch; export only after per-rig calibration is verified.

## Agent suggestion

### 2026-12-07T06:07:45.110Z — export-monster-animations

Export evidence for ctx-2c8b55b68372: inventory of C:\important\quiet\blender-projects\mimita sizing 9.blend found 134 rig roots. Selected monster manifest retains all roots and reports 25 ready, 10 review (five Boomer plus five Brute root-basis mismatches), 93 skipped, and 6 unsupported. Blender exported 25 version-2 JSON clips with exit 0 and zero failed. `python devscripts/animation_json_check.py` reports no errors in the new source directory; its four errors are in older shared death/jump and sizing6 dash clips. No avatar profile or runtime binding is claimed; monster rest-pose calibration remains open.

## Agent suggestion

### 2026-12-07T06:28:38.152Z — monster-limb-design

Animation direction from ctx-f1b773a3757b: each monster must have its own avatar-specific idle/locomotion/attack/hurt clip assignments, with no accidental shared human or other-monster attack clip. Use each avatar’s own animations.json include/state mapping to the shared version-2 clip files. Griever is intentionally a rolling sphere; give it roll/idle/attack/hurt behavior appropriate to its ball rig rather than humanoid arm/leg clips. The latest source export created 25 clips for six monsters, while Brute and Boomer clips remain uncalibrated review entries; profile assignment waits for matching-GLB and runtime pose checks.
