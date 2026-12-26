# issue-aba1be512746: Luau-authored animation composition and live pose editing

## Human report (verbatim, immutable)

> we should move it from  c++ and json to being lua totally 
> 
> i wish we coudl mvoe whole project from  c++ to  lua or 
> idk
> just contniue to stretch lua sa much as we can  
> i want to make th animations defined thru lua and how they behave 
> 
> not thru  json or cpp
> cpp  defines like the functions  cpp liek teh tools and hammers 
> json  idk if we use that  thatmight eb fore liek settings and stuff  
> lua is for the combination of the actuall toosl that cpp exposes


## Agent suggestion

### 2026-12-19T19:28:47.044Z — animation-lua

Implement R-ANIM-LUA-01 in order: register validated presentation operations on the existing pose owner; add sandboxed evaluation and safe reload; migrate walk plus independent arm layer; prove runtime pose and reload; migrate remaining authored state policies incrementally.

## Agent suggestion

### 2026-12-21T23:38:30.336Z — lua-motion-handoff

Related integration handoff issue-f7861e3563d0 covers shared movement and camera plus ffatest proof. Reuse R-ANIM-LUA-01 and coordinate animation ownership here.

## User context

### 2026-12-22T00:42:22.817Z — lua-pose-clarify

<!-- user-context:ctx-36253025853a -->
Context: `ctx-36253025853a`
Source reference: `chat-neutral-lua-poses-jason-20261221`

```text
animations i menat like total remove all animations and the movement is total controlled trhu lua 

likewhen u are wlaking just 0 animtaons like we could define them in lua even, like 
or idk
when walking or moving or doing antthing ur model just default animation just standing there normal pose liek no animation 

and need different default avatr r for this mode prob make it like jason avatar 

but yes animts need to be total editable in lua
are htey esditable in lua?
```

## Agent suggestion

### 2026-12-22T00:43:35.466Z — lua-pose-clarify

Clarification ctx-36253025853a: user wants full Luau-authored poses and movement policy. With an active explicit neutral policy, moving players/NPCs hold a normal standing pose until Lua supplies motion. Current gen 1465 selects existing clips and native locomotion states; missing clips can fall back to legacy. Reuse R-ANIM-LUA-01, expose keyframes/state selection and prevent legacy procedural leakage under the opt-in policy. Proposed contract R-LUA-MOTION-05 in docs/specs/movement/luau-player-npc-motion.md. Jason is a tentative ffatest avatar candidate; verify rig and neutral pose coverage.

## User context

### 2026-12-22T00:52:12.520Z — procedural-animation-issue

<!-- user-context:ctx-592a1f17f6f4 -->
Context: `ctx-592a1f17f6f4`
Source reference: `chat:procedural-animation-issue:1`

```text
are  u doing the issue thign  like the pthon for issue ceration to fill it full out 

can u path to  the isue

the animations important most like  need to be able to do animatiois  full defined trhu lua

i want to create like procedural animation  like
lookign up = torso bends back about hip and head up and arms up a little, loko down = bend about hip and head
but just torso and arms adn head, 
the legs are total procedrual ik contrlled where the legs are like 
just if ur moving then its like it wants both legs to be on the ground until a certain distance then theyll lift smooth and go to the next safest avaiablle point 

and make new wepaon model inthe game matbe i need to do that 

but animations important to do like this
```

## Agent suggestion

### 2026-12-22T01:00:49.651Z — procedural-animation-issue

Related procedural animation issue issue-00cc93774728. Expand ffatest with Luau-authored look tracking, planted-foot stepping and look-driven ragdoll motion. Reuse R-ANIM-LUA-01 and R-LUA-MOTION-05. Prior generation 1465 proves clip policy, not full procedural pose authoring. C++ raycasts and physics primitives are acceptable; model creation is deferred. See new issue for tasks and proof requirements.

## User context

### 2026-12-22T19:27:21.160Z — opencode

<!-- user-context:ctx-bb1680ac92c8 -->
Context: `ctx-bb1680ac92c8`
Source reference: `ses_d60c70b21ffeDja6TjmsgQCHai:msg_29f38f5dd001oYXKslNKQHqTD7`

```text
You are a subagent spawned by another session.
Read-only investigation in C:\mimita-v9. Do not edit or start processes. Task: assess Animation Editor Slices 9-10 (clip lifecycle/transport/assignment/Luau playback; timeline ruler/keys/easing/auto-key/markers/arbitrary targets/live preview/undo), issues issue-aba1be512746, issue-00cc93774728, issue-f671d8d149fd, specs docs/specs/animations/animations.md and animation-editor.md if present, existing code in src/mapeditor/map-editor.* (animation panel/edit state), src/entities/animation-* , src/animations*, src/creative/*, src/luau/luau-script-host.cpp, config/animations or project assets. Find what already works vs missing, exact owners/functions/lines, how animations are stored/reloaded per project, how Luau can play animations, and smallest implementation plan to begin slices 9-10 now. Return concise report with paths/lines and suggested tasks. No edits.
```

## Attempt

### 2026-12-22T21:05:29.464Z — rpg-creative-cont

Source: build (build-request-7eb164297a1f:requested)
Hypothesis: Slice 9 standalone authored animation clip create/save/reopen/assign/play
Result: unknown
Files: src/entities/animation-overrides.h, src/entities/animation-overrides.cpp, src/entities/player-avatar-animations.cpp, src/mapeditor/map-editor.h, src/mapeditor/map-editor.cpp, src/entities/aim-commands.cpp, src/network/server-npcs.cpp
Build: build-request-7eb164297a1f generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-22T21:07:29.159Z — rpg-creative-cont

Gate 6 failed attempt game-dll-20261222T210534264290Z-261215 (request build-request-7eb164297a1f): compile failed 22.321s at src/mapeditor/map-editor.cpp:7646/7647/7654/7671 because animationAssignClip reject lambda took non-const EditorObjectRef* while ref is const; fixed to const EditorObjectRef*. Other Slice 9 TUs (animation-overrides.cpp, player-avatar-animations.cpp, aim-commands.cpp, server-npcs.cpp) compiled in that attempt; retry requested after fix.

## Attempt

### 2026-12-22T21:07:34.533Z — rpg-creative-cont

Source: build (build-request-d8b2a29d7d1e:requested)
Hypothesis: Slice 9 standalone animation clip retry after const lambda fix
Result: unknown
Files: src/entities/animation-overrides.h, src/entities/animation-overrides.cpp, src/entities/player-avatar-animations.cpp, src/mapeditor/map-editor.h, src/mapeditor/map-editor.cpp, src/entities/aim-commands.cpp, src/network/server-npcs.cpp
Build: build-request-d8b2a29d7d1e generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-22T21:11:40.446Z — rpg-creative-cont

Gate 6 + Slice 9 proof on gen1509 (request build-request-d8b2a29d7d1e attempt game-dll-20261222T210739105460Z-d37715 published 93.5s: compile74.825s link4.683s, 22 compiled/770 skipped, no errors; postmortem compile dominates, slowest player-animation.cpp25.895s, engine-tick-camera24.781s, server-npcs24.092s, map-editor23.743s; peak CPU100 min free RAM63.8MB; DLL build/game/generation-1509/game-g1509.dll SHA-256 7fc1f0c5ab68060309a0232eb2e73208e674505177da20e44b108d52670ff443). Pinned run 20261222_210926 (PID? stopped cleanly): local avatar abusivegirl3. anim_new slice9_wave 30 1 emitted anim.editor.clip.created standalone=true duration_ticks=30 loop=true parts=6 content_hash e05f46e1...; file config/animations/overrides/abusivegirl3/slice9_wave.json had standalone=true duration_ticks=30 loop=true tracks head/leftArm/leftLeg/rightArm/rightLeg/torso; anim_part leftArm, anim_scrub10, anim_nudge rotation z45 added leftArm tick10 quat rotation; anim_save emitted anim.editor.override.saved standalone=true duration_ticks=30 loop=true; anim_reload emitted anim.editor.reloaded found=true standalone=true; anim_list/anim.set.reloaded reported clip_count46 standalone_clips=1 valid=true; anim_target preview + anim_play slice9_wave 1 emitted preview.started duration_ticks30 and anim.override.applied clip=slice9_wave clip_tick0 and clip_tick10 parts6; anim_scrub10 emitted anim.editor.scrubbed tick10. Assignment: npc_template create slice9_preset guard_grunt abusivegirl3 slice9_wave; root Add Object Actor bound actor_e3959d352b0eb7a8b553a01991a1b949; npc_template set slice9_preset animation goblin_idle rev2 then anim_assign slice9_wave emitted anim.editor.clip.assigned before=goblin_idle after=slice9_wave preset_revision=3 revision7; saved map.json has npc_presets slice9_preset appearance abusivegirl3 animation slice9_wave rev3; Play Test emitted map-editor.actor.playtest.spawned npc_id100 preset_animation=slice9_wave and npc.template.spawned animation=slice9_wave. Remaining Slice 9 limit: client live remote NPC playback of the assigned template animation still needs a replicated clip field/consumer (playback proven in shared preview player via preview target; assignment/preset binding propagated).

## Agent suggestion

### 2026-12-22T21:12:44.902Z — rpg-creative-cont

Slice 9 reopen proof on new process run 20261222_211141 (gen1509, stopped cleanly): anim.set.loaded avatar=abusivegirl3 clip_count=46 standalone_clips=1 valid=true loaded config/animations/overrides/abusivegirl3/slice9_wave.json; after local target ready anim_play slice9_wave 1 emitted preview.started clip=slice9_wave duration_ticks=30 loop=true, anim_scrub 10 emitted anim.editor.scrubbed tick=10, and anim.override.applied logged clip=slice9_wave clip_tick=10.0 parts=6. Minor defect observed: triggering anim_target preview before preview player avatar was populated called getAnimationSet('') and logged anim.set.reload_rejected for empty avatar; guard/fix queued with Slice 10 build.

## Attempt

### 2026-12-22T21:13:25.638Z — rpg-creative-cont

Source: build (build-request-d6bec5288a32:requested)
Hypothesis: Slice 10 timeline key/playhead drag, easing event, empty-avatar guard
Result: unknown
Files: src/mapeditor/map-editor.cpp, src/entities/aim-commands.cpp
Build: build-request-d6bec5288a32 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-22T21:18:26.150Z — rpg-creative-cont

Gate 6 + Slice 10 runtime proof gen1510 run 20261222_211430 (PID 31644, stopped cleanly): gen1510 request build-request-d6bec5288a32 attempt game-dll-20261222T211330967078Z-d99cd2 published 45.341s (compile33.744s link2.096s, 3 compiled/789 skipped, no errors; slowest map-editor.cpp24.057s aim-commands.cpp8.699s; peak CPU82.18 mean53.98 min free RAM4006.2MB; DLL build/game/generation-1510/game-g1510.dll SHA-256 88ce5a9498a81bf3e24a3e72624e35da6380520c1b5819011703c67ee60e81ee). Loaded standalone clip slice9_wave (46 clips, standalone_clips1). Animation panel scrolled to timeline design content; mouse click at screen(300,300) emitted anim.editor.timeline.scrub tick17 duration30 phase press+release source timeline and anim.editor.scrubbed clip slice9_wave part head tick17. Mouse down at key marker tick0 screen(25,300), move to screen(182,300), release emitted anim.editor.key.moved clip slice9_wave part head from_tick0 tick10 channels3 dirty true; anim.editor.scrubbed ticks 0 then10; anim_save persisted head rotation/scale/translation key ticks [10] only. Easing UI interp button click emitted anim.editor.key.interp clip slice9_wave part head tick10 interp1 smooth key_updated true; saved JSON head channels interp=smooth. Selected arbitrary limb anim_part leftArm, scrub20, anim_key added key tick20, anim_nudge translation y0.25 emitted live anim.override.applied clip_tick20.0 parts6 (repeated) and saved leftArm translation tick20 offset [0,0.25,0]; then anim_autokey 0 + anim_nudge rotation x10 emitted anim.editor.key.rejected reason=auto_key_off part leftArm tick20 (no change); restored autokey 1. No anim.set.reload_rejected occurred after empty-avatar guard. Test artifact config/animations/overrides/abusivegirl3/slice9_wave.json hash <computed> was deleted after proof; config/animations/overrides clean.

## Agent suggestion

### 2026-12-22T21:18:52.125Z — rpg-creative-cont

Correction/update for Slice 10 gen1510 run 20261222_211430: final saved standalone test clip hash was 049c4b2d15438a05b089addbe33f2dc01993fcd731f07c2667a1bc112625badd (my prior note contained literal <computed>); test artifact config/animations/overrides/abusivegirl3/slice9_wave.json was removed after proof and config/animations/overrides contains only abusiveboy, monsternormal, README.md. Slice 10 proven: timeline ruler click scrub tick17 (anim.editor.timeline.scrub press/release + anim.editor.scrubbed), key marker drag head 0->10 (anim.editor.key.moved channels3; saved head channels ticks [10]), UI interp easing click -> smooth (anim.editor.key.interp key_updated true; saved head interp smooth), arbitrary limb leftArm keyed @20 with translation y0.25 persisted, live anim.override.applied clip_tick20 parts6, auto-key OFF nudge emitted anim.editor.key.rejected auto_key_off. Remaining Slice 10: timeline markers/retime, per-key selection/dense track, gizmo handle drag persistence.

## Agent suggestion

### 2026-12-22T21:18:52.155Z — rpg-creative-cont

Gate 6 gen1510 request build-request-d6bec5288a32 attempt game-dll-20261222T211330967078Z-d99cd2 published 45.341s: compile33.744s link2.096s, 3 compiled/789 skipped, no errors; slowest map-editor.cpp24.057s aim-commands.cpp8.699s; peak CPU82.18% mean53.98%, min free RAM4006.2MB; DLL build/game/generation-1510/game-g1510.dll SHA-256 88ce5a9498a81bf3e24a3e72624e35da6380520c1b5819011703c67ee60e81ee. Empty-avatar guard removed the stray reload_rejected in run 20261222_211430 (no anim.set.reload_rejected events).

## Agent suggestion

### 2026-12-22T22:28:16.693Z — rpg-creative-cont

Gen1513 run 20261222_222427 closes Slice 9 remaining live remote playback gap for new authored animations: remote_probe_wave standalone clip created/saved/reloaded in engine and assigned via temp preset; server replicated NPC preset index (reserved snapshot byte) with high actor id 1073741824; both client-01 and client-02 emitted anim.state.changed assigned_clip remote_probe_wave + anim.override.applied clip remote_probe_wave parts6 with advancing/sampled ticks (c1 6.0..1.0, c2 2.0/1.0) for RemoteAnimProbe avatar abusivegirl3. Dedicated server now syncs map npc_presets into MimitaNpcTemplate once per map session (npc.template.registry-synced) and authored actors avoid mode roster ID collisions. Remaining Animation Editor gaps unchanged: timelines markers/retime, per-key selection, custom rig/joint authoring, general property keyframes, visual screenshot/human acceptance (screenshots capture desktop not game window).

## User context

### 2026-12-26T18:56:26.310Z — opencode

<!-- user-context:ctx-0afec8e83a0a -->
Context: `ctx-0afec8e83a0a`
Source reference: `ses_d50a766b7ffeICSHnMY9lhs1jM:msg_2b3b61b320014WYJGpyeDhf8j8`

```text
Please prepare a self-contained prompt for a new agent to PLAN
Luau-owned animation authoring in MiMITA.

Use the current checkout C:\mimita-v9. Your generation 1610 work
addressed header dependencies. Preserve that work and explain its
relevance to the animation handoff.

My goal
=======

I want all authored animation behavior controlled through Luau.

A creator should be able to open the in-game Map Editor or VS Code,
edit a Luau script, save it, and immediately see the actor change
behavior during play.

No animation behavior should require editing JSON or C++.

Creators should be able to:
- Control every rig part independently.
- Define neutral poses and procedural rotations/translations.
- Define walking, idle, running, jumping and other animation states.
- Blend procedural poses with authored clips.
- Replace selected limb rotations while other limbs keep animating.
- Control coordinate spaces, weights, transitions and timing.
- Author procedural foot placement using reusable engine primitives.
- Reuse a portable Luau animation library across games and avatars.
- Disable legacy animation completely and hold a neutral pose until
  Luau supplies a pose.
- Live-edit the same script from the Map Editor or VS Code.

C++ should provide reusable tools for rig transforms, interpolation,
physics, ground queries, rendering and authoritative simulation.
Luau should compose those tools into animation behavior.

Relevant existing issues
========================

Read the actual issue discussions and current proof state:

- issue-aba1be512746
  docs/issues/capability/20261219-luau-authored-animation-composition-and-live-pos-issue-aba1be512746.md

- issue-00cc93774728
  docs/issues/capability/20261222-luau-procedural-player-and-npc-animation-with-pl-issue-00cc93774728.md

- issue-f7861e3563d0
  Shared Luau player/NPC movement, camera and animation policy.

- issue-03b31bc765b6
  Independent arm/head presentation and physical pose tracking.

- issue-495b31431059
  Broader Lua-first game architecture program.

Verify their current statuses in the coordination brain.

Relevant specs
==============

Read:
- docs/specs/animations/animations.md
  R-ANIM-LUA-01, R-ANIM-LUA-02, R-ARM-AIM-02
- docs/specs/movement/luau-player-npc-motion.md
- docs/specs/mods/luau-scripting.md
- docs/specs/gamemodes/rpg-vertical-plan.md
  Especially Slice 7
- docs/specs/gamemodes/rpg.md
- docs/specs/entity-editor/entity-editor.md
- docs/specs/world-projects/world-projects.md
- docs/specs/animations/animation-editor.md
- docs/specs/dev-loop/agent-proof-and-verification.md
- docs/workflows/runtime-scenario-validation.md
- AGENTS.md and docs/ROUTER.md

What the new agent must plan
============================

1. Trace every current pose writer, JSON dependency, fallback,
   Luau policy and final pose consumer.

2. Identify exactly which operations Luau already supports and
   which general native primitives are missing.

3. Design one reusable Luau animation library that controls all
   selected rig parts and composes poses through the existing
   final pose owner.

4. Explain how to prevent legacy animation from leaking into
   Luau-owned parts or fully Luau-owned actors.

5. Define how the in-game Map Editor creates, opens, saves,
   reloads and plays these scripts. Ensure VS Code edits use
   the same project files and live reload path.

6. Evaluate the existing RPG project as the real integration
   proof. Reuse ffatest's existing technical evidence. Identify
   the exact RPG project and any missing dependencies.

7. Plan a demonstration with a player and NPC sharing the same
   library, neutral pose, procedural movement, clip blending,
   independent limb control, and live script edits.

8. Define multiplayer observation, persistence across reopening,
   invalid-script handling, and bounded runtime diagnostics.

9. Specify exact events and numerical acceptance criteria for
   requested versus applied part transforms, script revision,
   legacy contribution, transitions and live reload.

10. Separate source inspection, build proof, runtime proof and
    human visual acceptance.

Deliverable
===========

Return a copy-paste-ready prompt for a new planning agent.

Include the issue IDs, relevant file paths, existing evidence,
known gaps, ordered investigation tasks, expected proof matrix,
and instructions to update the relevant spec/issue plan.

The new agent should produce a concrete implementation plan
with dependencies and acceptance criteria. Do not implement or
start a build in this handoff.

Use existing issue records where possible. Avoid creating a
duplicate issue for the same requirement.

The key acceptance test is that I can edit a Luau animation
script in the running RPG project and immediately see the
player or NPC pose change, with no animation JSON edits and no
C++ rebuild for ordinary authoring changes.
```
