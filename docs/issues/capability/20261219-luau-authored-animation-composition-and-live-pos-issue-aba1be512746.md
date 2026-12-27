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

## User context

### 2026-12-26T19:19:44.409Z — opencode

<!-- user-context:ctx-1e526957c703 -->
Context: `ctx-1e526957c703`
Source reference: `ses_d4c349114ffea6BXSnxCj2kKT3:msg_2b3cb6ee90014uufI8bq1xLTvf`

```text
You are a new PLANNING agent in C:\mimita-v9. Plan only: do not implement engine changes, do not edit source/config/runtime files, and do not start or approve a build. Read-only inspection, existing issue/spec updates, and planning are allowed. Follow AGENTS.md, docs/ROUTER.md, and the repository's plan-mode/coordination rules.

Goal
====

Design one Luau-owned animation authoring system for MiMITA. A creator must be able to open the in-game Map Editor or VS Code, edit a Luau script in the running RPG project, save it, and immediately see the player or NPC change pose/behavior during play. Ordinary animation authoring changes must require no animation JSON edits and no C++ rebuild.

Creators must be able to:
- Control every rig part independently, including arbitrary rig nodes where supported.
- Define neutral poses, procedural rotations, translations, and scales.
- Define idle, walk, run, jump, fall, land, and other animation states.
- Blend procedural poses with authored clips.
- Replace selected limb rotations while other limbs keep animating.
- Control coordinate spaces, masks, weights, transitions, blend curves, and timing.
- Author procedural foot placement using reusable native primitives such as ground queries and step/IK tools.
- Reuse a portable Luau animation library across games and avatars.
- Disable legacy animation completely and hold a neutral pose until Luau supplies a pose.
- Edit the same script live from the Map Editor or VS Code.

C++ must provide reusable tools for rig transforms, quaternion/Euler math, interpolation, clip sampling, ground/physics queries, rendering, and authoritative simulation. Luau must compose those tools into animation behavior. There must be one final pose owner; do not design a second competing pose writer.

Repository state and generation-1610 continuity
==============================================

Current checkout: C:\mimita-v9, branch codex/creative-studio. The working tree contains many concurrent agent edits. Preserve all unrelated edits and running processes; do not revert or overwrite another owner's work.

Current published game DLL observed at handoff: generation 1610, build attempt game-dll-20261226T181013677916Z-bc19cf. Relevant records:
- docs/changelog/2026-12-26/20261226-player-hybrid-boundary-and-build-latency.md
- docs/handoffs/2026-12-26-instant-cpp-feedback-handoff.md
- docs/architecture/headers/header-hygiene.md (Decision 2026-12-26, Player hybrid boundary phase 2)

Generation-1610 work must be preserved because animation authoring will touch the same headers and owners. It moved cold Player-owned vocabulary behind owners/handles and removed animation/rig/body/chat/config headers from player.h:
- New owner headers: src/entities/player-animation-types.h (AvatarStateMap, AvatarAnimationSet, AxisLock, WeaponPoseConfig, LayeredAnimConfig, PoseOverlayConfig, DashPoseConfig, FreezePoseConfig, PlayerProceduralConfig), src/entities/player-model-load.h, src/combat/weapon-collision-debug.h.
- player.h no longer includes animation-clip-types.h, avatar-cosmetic-types.h, chat-state.h, weapon-bounce-mode.h, avatar-rig.h, actor-body.h, actor-final-pose-state.h, vip-appearance.h, tinygltf, or nlohmann/json. Player animation types now belong to player-animation-types.h; player-avatar-animations.h and player-animation-config.h include that/rig headers instead of player.h.
- Measured compiler fanout reductions included animation-clip-types.h 235 -> 36, avatar-rig.h 266 -> 117, actor-body.h 258 -> 92, actor-final-pose-state.h 233 -> 98, avatar-cosmetic-types.h 245 -> 41, chat-state.h 233 -> 25, weapon-bounce-mode.h 233 -> 12.
- Generation-1610 isolated runtime run 20261226_181713 joined and reached 6752 received snapshots with snapshots_missed=0.

Relevance to this animation handoff: Luau animation authoring will add native primitives and touch player-animation.cpp, player-animation-types.h, player-avatar-animations.*, motion-policy.*, ragdoll-mode.*, luau-script-host.*, and possibly player.h. Do not re-couple these headers, add animation vocabulary back to player.h/pch.h, or merge unrelated owner headers. For every proposed header change, run `python devscripts/dependency_graph.py --affected <header>` and state predicted/affected TUs. Note the recorded generation-1610 measurement caveat: live dependency_graph output in the shared checkout can see stale/duplicate depfiles; pin the generation/revision/object map before claiming fanout numbers.

Existing issues — read actual discussions and verify live status with agent-coord
==============================================================================

Use the coordination brain (for example `agent-coord.py issue brief <id> --cold`) to verify current state, owner, proof tasks and latest comments. Do not assume the summary below is current.

- issue-aba1be512746 — Luau-authored animation composition and live-edit capability. Doc: docs/issues/capability/20261219-luau-authored-animation-composition-and-live-pos-issue-aba1be512746.md. It owns the core requirement that Luau owns state selection, transitions, clip selection, part masks, layer weights, procedural pose requests, timing and live edits while C++ owns rig validation/math/rendering/final pose application. Check its latest discussion for expanded full-Luau-authoring scope.
- issue-00cc93774728 — Luau procedural player/NPC animation with planted feet and look. Doc: docs/issues/capability/20261222-luau-procedural-player-and-npc-animation-with-pl-issue-00cc93774728.md. Last recorded technical proof: generation 1486, run 20261222_062818, ffatest_luau_procedural_anim_v1 PASS 14/14; player/NPC procedural neutral/look, foot IK, ragdoll, live edit rev1->2, invalid saves rejected retaining last valid revision, restore rev3, camera restore; screenshots exist; human visual Gate 2 remains pending. Treat this as technical evidence, not user-visible acceptance.
- issue-f7861e3563d0 — Shared Luau player/NPC movement, camera and animation policy. Doc: docs/issues/capability/20261221-implement-luau-authored-player-and-npc-movement--issue-f7861e3563d0.md. Recorded generation 1465 run 20261222_000958 proof includes motion policy/camera/animation/live save/reopen/default-mode isolation; verify current proof and Gate 2 state.
- issue-03b31bc765b6 — Independent arm/head presentation and physical pose tracking (R-ARM-AIM-02). Doc: docs/issues/feature/20261226-independent-camera-follow-arm-and-head-presentat-issue-03b31bc765b6.md. Implemented and runtime-proven on generation 1603, run 20261226_035451, scenario arm_presentation_physical_v1 PASS 4/4; this added config/aimbody.json presentation weights and physical presentation target composition. Important gap for this plan: those weights are still owned by JSON, and physical mode still has clip/legacy fallback interactions that a fully Luau-owned actor must control.
- issue-495b31431059 — Broader Lua-first game architecture program (umbrella, open). Doc: docs/issues/capability/20261210-lua-first-game-architecture-rocket-league-creato-issue-495b31431059.md. Use for C++ primitive versus Luau composition ownership boundaries; avoid duplicating it.

Do not create a duplicate issue for the same requirement. Reuse these records; if a new sub-issue is genuinely required, justify why existing issues cannot own it, and keep it linked under issue-aba1be512746 and/or issue-495b31431059.

Required specs and docs to read
================================

Read AGENTS.md and docs/ROUTER.md first, then at minimum:
- docs/specs/animations/animations.md — R-ANIM-LUA-01, R-ANIM-LUA-02, R-ARM-AIM-02, pose composition order, transitions, arm/head/physical modes, events.
- docs/specs/movement/luau-player-npc-motion.md — R-LUA-MOTION-01..05, motion.set_policy schema and policy replication/proof ledger.
- docs/specs/mods/luau-scripting.md — DRAFT scripting context, capability/sandbox/approval/live-edit contract.
- docs/specs/gamemodes/rpg-vertical-plan.md — especially Slice 7 (Luau capability integration and RPG composition).
- docs/specs/gamemodes/rpg.md — RPG is the Luau proving ground; authoritative intent and current status.
- docs/specs/entity-editor/entity-editor.md
- docs/specs/world-projects/world-projects.md
- docs/specs/animations/animation-editor.md
- docs/specs/dev-loop/agent-proof-and-verification.md
- docs/workflows/runtime-scenario-validation.md
- docs/specs/creator-tools/code-editor.md where it defines project identity/external editor sharing.
- docs/specs/dev-loop/agent-coordination.md, agent-lanes-build-authority.md, change-to-evidence-latency.md for planning/build rules.
- docs/specs/dev-loop/search-and-reference-coverage.md and config/coverage/reference-domains.json because new bindings must have consumers/positive controls.

Existing implementation map to inspect
=====================================

Trace actual code; do not plan from names alone. Important starting owners:
- Final pose owner and legacy composition: src/entities/player-animation.cpp (Player::updateProceduralAnimation), src/entities/player-animation-types.h, src/entities/player-avatar-animations.h/.cpp, src/entities/player-animation-config.h/.cpp, src/entities/animation-clip-sampling.*, src/entities/animation-rotation.*, src/entities/animation-overrides.*, src/entities/animation-procedural.*, src/entities/animation-procedural-solver.*, src/entities/animation-gait.*, src/entities/animation-movement-state.*, src/entities/aimbody-config.h/.cpp, src/entities/player-procedural.json/config consumers, src/entities/player-loader.cpp.
- Physical/hybrid ragdoll pose tracking: src/ragdoll/ragdoll-mode.h/.cpp, src/ragdoll/physical-aim.h, src/ragdoll/ragdoll-mode-config.* (captureAimTargets, applyHybridSprings, stabilizeHybridArms, stabilizeIndependentPresentation, syncAimToPlayer, clampAimRanges, solveRotationLimits).
- Luau runtime/capabilities: src/luau/luau-runtime.cpp, src/luau/luau-script-host.cpp, src/luau/luau-code-editor.cpp, src/luau/luau-commands.cpp, config/luau/capabilities.json, Luau API stub/reference (docs/specs/mods/luau-api-reference.md), generated capability docs/registry. Find motion.set_policy/clear_policy and every current animation binding.
- Policy/state/snapshot: src/motion/motion-policy.h/.cpp, PACKET_LUAU_SNAPSHOT kind 4, LuauMotionPolicy replication in src/network/server-gamemode.cpp / multiplayer-tick.cpp / player-animation.cpp.
- World-project/editor file lifecycle: src/worldproject/world-project-store.h/.cpp, src/luau/luau-script-host.cpp, src/luau/luau-code-editor.cpp, src/mapeditor/map-editor.cpp (animation editor backend/panel), map-editor project commands, src/devtools/scenario-commands.cpp, relevant config/world-projects/templates/ffatest/scripts/main.luau and other template project files.
- Existing ffatest proof: devscripts/scenarios/ffatest_luau_procedural_anim_v1.json, ffatest_luau_motion_v1.json, ffatest_luau_motion_default_mode_v1.json; config/world-projects/templates/ffatest/scripts/main.luau and template mode/actor files. Reuse the recorded technical evidence; do not rerun/overclaim as new proof.
- Existing animation JSON/fallbacks to inventory: config/animations/settings.json, config/animations/procedural/*, config/animations/masterlist/*, imported clip JSONs, config/animations/overrides/*, config/aimbody.json, config/player-procedural.json, avatar rig/animation profiles, weapon pose/animation configs, ragdoll config.

Known observed capability and gaps before you investigate
=======================================================

Observed/implemented:
- Luau motion policy supports validated animation states, clip layers with canonical parts and actor space, weights/blends, procedural neutral poses for six canonical parts (head, torso, leftArm, rightArm, leftLeg, rightLeg), per-part look weights/limits/smoothing, planted foot IK settings, ragdoll hybrid enable/mode, replicated revisions, invalid-save rejection and live ffatest edits.
- R-ARM-AIM-02 added configurable presentation weights and independent arm/head camera-follow composition in default and physical modes, including physical target/sync handling and compact anim.presentation.physical evidence.
- ffatest proves player/NPC procedural pose, look, foot IK, ragdoll and live edit/test flow on generations 1465/1486; default-mode isolation was proven too.

Known gaps to verify and plan:
- Procedural mode still has a fixed six-part vocabulary and engine-owned neutral/look schema; arbitrary rig-node control, arbitrary translation/scale authoring, authored clip definitions/sampling in Luau, general clip blending with procedural poses, and portable reusable Luau animation libraries are incomplete or missing.
- Full legacy disablement is not yet a first-class Luau-owned actor mode. Legacy clips/fallbacks, weapon/ADS poses, idle sway, dash/freeze, aimbody presentation, foot/ragdoll fallback and physical target capture must be traced for leakage and explicitly excluded when Luau owns a part or actor.
- Presentation weights in R-ARM-AIM-02 remain editable in config/aimbody.json by default; the goal says animation behavior should not require JSON edits. Plan how Luau policy/library defaults supersede or replace this without losing existing config compatibility or user edits.
- Current ffatest/RPG integration and exact project lifecycle must be traced; do not assume ffatest is the RPG project or that a local RPG project folder exists where expected. Locate the exact running RPG world-project files, template/local override path, launch path and script-save/play path.
- A/V authority (requested vs applied transforms, script revision, legacy contribution, transition state, reload latency) and multi-client/server observation contracts are not yet complete for full Luau-owned animation.
- Human visual Gate 2 remains pending for existing Luau animation proof; do not conflate event proof with visual acceptance.

Ordered investigation tasks for the planning agent
==================================================

1. Verify baseline: check live issue statuses/proofs, current published generation and build state, current dirty-tree ownership, and read all listed specs. Record what is directly observed versus reported by prior agents.
2. Trace every current pose writer, JSON dependency, fallback, Luau policy field and final pose consumer from input/camera/state through updateProceduralAnimation, ragdoll, hitboxes/render interpolation and replication. Produce a concrete owner/consumer table with file:line/symbol references and identify the first place legacy animation could leak into a Luau-owned part or actor.
3. Enumerate exactly which authoring operations Luau currently supports and which native primitives are missing or only partially exposed. Include capability/sandbox/validation/replication constraints for each missing primitive.
4. Design one portable Luau animation library/API: data model, canonical and arbitrary rig-part addressing, pose transform representation, coordinate spaces, neutral/procedural poses, clip authoring/sampling, layered composition/blending, state selection/transitions, event/time/tick inputs, look/camera input, foot-placement/ground-query use, ragdoll handoff, and versioning/reuse across avatars/games. Define which pieces are native primitives and which are Luau library code, and how the existing final pose owner remains the only writer.
5. Specify legacy isolation/disablement: explicit Luau-owned parts/actors, zero legacy contribution, neutral hold before Luau pose, interaction with weapon/ADS, aimbody presentation, death/ragdoll, invalid scripts retaining last valid revision, and first-tick/boundary transitions.
6. Trace and design the Map Editor plus VS Code workflow: create/open/save/reload/play of the same project files, project identity/revision/hash, file watch/live reload, client/server revision agreement, sandbox/capability validation, invalid-script handling, and exact commands/scenarios to prove it. Reuse existing worldproject/code-editor owners; no duplicate storage or parallel script path.
7. Locate the real RPG project and its dependencies. Evaluate it as the integration target against Slice 7/RPG specs; note any missing RPG world-project/template/launch/editor/save dependencies and the smallest prerequisite path. Reuse ffatest proof and say exactly what cannot be reused.
8. Specify a player+NPC demonstration sharing one Luau animation library: same neutral pose, procedural movement/look, clip blending, independent limb override, live edits from Map Editor and VS Code, multiplayer observation on host/client, reopen persistence, invalid edit retention, and legacy-disabled neutral hold.
9. Define exact structured events and numerical acceptance criteria: requested versus applied part transforms (local/world quaternion/position), error tolerances, script revision/hash, active/legacy contribution, blend/transition progress, reload latency, finite/NaN checks, update budget, multiplayer revision equality, persistence round-trip and human-visible check. Use existing event names where they exist and avoid duplicate telemetry.
10. Produce a dependency-ordered implementation plan with owners/files, proposed spec amendments, issue tasks, risks, rollback and a proof matrix separating source inspection, approved build proof, pinned runtime proof (run ID/generation/journal/script hash) and human visual acceptance. Include exact open questions and decisions that require the user.

Proof matrix the plan must include
=================================

For each capability, state what would prove it and what would falsify it, at minimum:
- Live edit from Map Editor and VS Code: same project file, save -> new script revision -> pose change observed during play; latency measured from save detection to applied revision; no C++ rebuild; no JSON animation edits.
- Requested vs applied: per selected part, script revision/hash, coordinate space, requested local/world orientation+translation, applied skeleton orientation+translation, angular/position error within declared tolerance, legacy contribution exactly zero for owned parts/actors.
- Neutral hold/legacy disabled: with no Luau pose supplied, actor holds configured neutral pose; no legacy clip/fallback/aimbody/ragdoll contribution leaks in.
- Layer/limb override: weight 0 recovers base pose; weight 1 replaces selected limb orientation while other limbs keep their animation; changing walk phase leaves weight-1 part orientation within 1 degree in declared space.
- Transitions/reloads: blend progress monotonic, no snap except declared boundaries, invalid edit rejected with last valid revision retained, save/reopen preserves script and revision/hash.
- Player+NPC: both use the same library; different avatars/rigs resolve correctly; multiplayer peers see the same pinned revision/pose outcome.
- Foot placement/physics: ground/step constraints, planted-foot slip/lift/reach bounds and finite pose checks, with explicit note that native raycasts/physics remain the authority.
- Performance: fixed 60 Hz tick, no per-tick unbounded allocations/stalls, bounded script execution, client/server frame/tick budgets (target 240 FPS client / 60 Hz server where applicable), failures isolated and visible.
- Separate evidence claims: source inspection; approved build through root dev-loop (no direct compiler invocation; generation/postmortem); pinned isolated runtime run (run ID, journal, scenario result); human visual acceptance remains explicitly pending unless actually observed.

Final deliverable for this planning activation
==============================================

Return a concrete implementation plan, not code. Include:
- verified issue statuses and links;
- ordered investigation findings with exact file paths/symbols;
- existing capability vs missing native primitive table;
- proposed Luau animation library/API and ownership boundaries;
- legacy isolation rules and config/JSON migration/compatibility approach;
- Map Editor/VS Code live-reload/persistence/multiplayer design;
- exact RPG integration target and dependencies;
- demonstration scenario and proof matrix with numerical acceptance criteria;
- dependency-ordered implementation phases/tasks and risks/rollbacks;
- spec and issue update instructions.

Update the relevant existing issue(s)/spec plan (append-only where required) rather than creating duplicates. Do not implement, edit animation source/config for behavior, or start a build in this planning handoff. The key acceptance test to design toward is: “I edit a Luau animation script in the running RPG project and immediately see the player or NPC pose change, with no animation JSON edits and no C++ rebuild for ordinary authoring changes.”
```

## User context

### 2026-12-26T21:30:56.712Z — opencode

<!-- user-context:ctx-27ebf1d28afe -->
Context: `ctx-27ebf1d28afe`
Source reference: `ses_d4c349114ffea6BXSnxCj2kKT3:msg_2b443902c001WjMUXrkJRGYaRP`

```text
Work in C:\mimita-v9.

Implement and prove full Luau-owned animation authoring, including
the actual in-game Map Editor workflow.

Read AGENTS.md and docs/ROUTER.md first. Follow coordination, spec-first,
build approval, dev-loop and runtime-proof requirements.

GOAL
====

I open MiMITA, open my RPG project in Map Editor, open an animation
Luau script, change a body part's behavior, save, press Play Test,
and immediately see the character move differently.

I can also edit the same script in VS Code and see the change live.

No animation JSON editing or C++ rebuild should be necessary for
ordinary animation authoring.

The proof must follow the complete path from real GUI interaction
through script execution to the actual rendered skeleton.

EXISTING WORK
=============

Read these issues and their latest discussions.

- issue-aba1be512746
  Full Luau-authored animation composition and live pose editing.
- issue-00cc93774728
  Existing procedural animation technical proof in ffatest.
- issue-f7861e3563d0
  Shared Luau movement and animation policy.
- issue-03b31bc765b6
  Independent limb presentation.
- issue-495b31431059
  Lua-first architecture.

Read the relevant specs.

- docs/specs/animations/animations.md
- docs/specs/animations/animation-editor.md
- docs/specs/mods/luau-scripting.md
- docs/specs/movement/luau-player-npc-motion.md
- docs/specs/gamemodes/rpg-vertical-plan.md
- docs/specs/entity-editor/entity-editor.md
- docs/specs/world-projects/world-projects.md
- docs/specs/dev-loop/agent-proof-and-verification.md
- docs/workflows/runtime-scenario-validation.md

Read the proposed Luau-owned animation implementation plan.

Inspect the current tree and published generation before deciding
what is missing. Preserve other agents' changes.

Use RPG project rpg2012 (Proximity) for acceptance if confirmed.
Use a safe project fork for automated testing.

PROOF PHILOSOPHY
================

Every important action should have observable evidence.

Use the existing events.jsonl logger and existing event names where
possible. Add bounded events only where evidence is missing.

Events must originate from the real owners performing the work.
Do not emit success events merely because a request was made.

The names below describe desired evidence. Reuse canonical names
where they already exist.

1. GAME AND WINDOW STARTUP
=========================

Prove

- Process started, PID, process name, run ID, executable identity.
- DLL generation and SHA loaded.
- Window created, window ID, dimensions and graphics backend.
- Renderer initialized.
- First frame rendered and presented successfully.
- Frames continue presenting.
- Journal opened and receiving events.

Include ISO 8601 UTC timestamps and monotonic timestamps.

A window-created event alone does not prove a frame was displayed.

2. REAL GUI NAVIGATION
======================

Exercise the real UI.

- Main menu displayed.
- Play button clicked.
- Creator/Map Editor opened.
- RPG project selected.
- Project loaded with project ID and revision.
- Actor selected in the hierarchy.
- Animation/Luau editor opened.
- Correct script tab opened.
- Editor buffer loaded from its canonical project file.
- Play Test clicked.

Record actual button IDs, interaction source, selected object IDs,
editor document identity and resulting state transitions.

Distinguish mouse/keyboard interaction from programmatic requests.

3. SCRIPT EDITING AND SAVING
============================

Prove the complete file lifecycle.

- Script loaded with source hash A.
- User edits the editor buffer.
- Buffer becomes dirty.
- Save requested.
- File written successfully.
- New source hash B differs from A.
- Project manifest updated.
- Script compilation started and completed.
- Candidate revision validated.
- Revision activated at a fixed tick.
- First pose produced using hash B.

Record the same identities throughout the chain.

Include script_id, project_id, source path, old/new hashes,
revision, PID, tick, UTC time, and elapsed time.

Repeat using an external VS Code edit of the SAME file.

Prove external detection, safe reload, editor reconciliation,
and activation without a C++ build.

Do not log entire scripts.

4. LUA EXECUTION
================

Prove that the actual Luau animation callback ran.

Record

- Actor ID and kind.
- Rig identity and hash.
- Script hash and library version.
- Fixed tick and evaluation time.
- Input snapshot identity.
- Ownership mode and owned node/channel mask.
- Requested pose and resulting pose intent ID.
- Validation result.
- Whether legacy animation contributed.

Full Luau mode must show zero legacy contribution.

Intentionally change a Lua calculation so a specific limb moves
by a known amount. Show the changed output follows that change.

5. EVERY BODY PART
==================

For the player and at least one NPC, prove control over:

- Head
- Torso
- Left arm
- Right arm
- Left leg
- Right leg
- Additional rig nodes when supported

For each sampled node record

- Stable node ID and parent ID.
- Requested coordinate space.
- Requested position and rotation.
- Applied local transform.
- Applied world transform.
- Applied transform relative to actor origin.
- Parent transform needed to interpret local coordinates.
- Quaternion and optional human-readable Euler angles.
- Angular and position error.
- Ownership source and script hash.

Read applied transforms from the actual final skeleton owner.

Do not treat the requested pose as proof of the applied pose.

Include renderer-side evidence that the rendered frame consumed
the intended skeleton pose, with frame ID and pose identity.

6. PROCEDURAL AND BLENDING PROOF
===============================

Demonstrate

- Neutral pose with legacy animation disabled.
- Lua-only movement of one arm.
- Lua-only head and torso rotation.
- Walking with procedural legs.
- Ground queries and planted-foot stepping.
- Independent arm override while legs keep moving.
- Blend weight 0, 0.5 and 1.
- Transition between idle, walk, run, jump and fall.
- Changing the Lua script while walking.
- Different rigs using the same reusable library.

Use positive controls.

For example, prove that the walking leg actually changes while
an independently owned arm remains stable in its declared space.

Measure blend progress, actual transform changes, legacy
contribution, transition continuity and constraint residuals.

7. LIVE RELOAD PROOF
====================

While the game is running:

A. Open animation script in the in-game editor.
B. Change a visible limb rotation.
C. Save.
D. Observe hash A -> hash B.
E. Observe compilation and activation.
F. Observe the first applied pose from B.
G. Observe a rendered frame consuming that pose.
H. Repeat from VS Code with hash C.

Measure save-to-visible-frame latency.

Use the same process and DLL generation throughout.
No rebuild during ordinary script edits.

Also save invalid Lua and prove:

- Clear rejection event.
- Previous valid script remains active.
- No partially applied pose.
- Game continues rendering.
- Fixing the script activates the new revision.

8. MULTIPLAYER AND PERSISTENCE
==============================

Prove

- Player and NPC use the intended script revision.
- Server and clients agree on the authoritative pose.
- A second client sees the changed animation.
- Late join receives the current pose and revision.
- Saving and reopening the project preserves scripts and bindings.
- Existing legacy actors remain unaffected.

Keep source, build, runtime and human acceptance separate.

EVENT CORRELATION
=================

Connect the actual causal chain using stable identifiers:

run_id
process_id
project_id
project_revision
script_id
script_hash
actor_id
rig_hash
simulation_tick
pose_intent_id
pose_revision
render_frame_id

Use UTC ISO 8601 timestamps plus monotonic timing.

A useful trace should answer

"What did I click, which script changed, which revision ran,
which limb changed, and which rendered frame displayed it?"

EVENT VOLUME
============

Do not dump every transform for every actor every frame.

Use:

- Lifecycle events at actual transitions.
- Bounded pose samples during explicitly enabled proof sessions.
- Short targeted frame captures around save/reload.
- Aggregated metrics for long-running performance checks.
- Rate-limited errors and rejection details.

Use the existing journal and measurement tooling.

PROOF PROCEDURE
===============

1. Inspect existing ownership, editor, scripting and render paths.
2. Identify missing evidence and update the spec and issue tasks.
3. Implement missing capabilities through existing owners.
4. Build only through the approved root dev-loop process.
5. Run a pinned isolated session.
6. Exercise real GUI actions and live script edits.
7. Inspect client/server events.jsonl.
8. Persist measured results using existing measurement tools.
9. Capture visual evidence from the actual game window where
   supported and request human visual acceptance separately.
10. Clean up only agent-owned test processes and preserve journals.

ACCEPTANCE
==========

The work passes technical proof only when the journal connects

GUI click
-> editor open
-> script loaded
-> edit saved
-> new hash
-> successful Luau evaluation
-> validated pose
-> actual skeleton transform
-> rendered frame

The changed script must produce a measured, visible difference
without editing animation JSON or rebuilding C++.

A passing event count alone is insufficient. Assert identities,
ordering, actual values, ownership, negative controls and latency.

Deliver

- Exact files changed.
- Spec rule IDs.
- Issue and proof IDs.
- Build generation and SHA.
- Run IDs and journal paths.
- Event examples showing the causal chain.
- Per-limb requested/applied measurements.
- Live reload latency.
- Any remaining visual or multiplayer gaps.
- Instructions for me to repeat the workflow manually.

Do not mark the entire feature visually accepted until I have
actually seen it work in-game.
```

## User context

### 2026-12-26T21:39:34.713Z — opencode

<!-- user-context:ctx-b291642a788b -->
Context: `ctx-b291642a788b`
Source reference: `ses_d4c349114ffea6BXSnxCj2kKT3:msg_2b44b775a0014g5CYnvnv1TjgO`

```text
Work in C:\mimita-v9.

Implement and prove full Luau-owned animation authoring, including
the actual in-game Map Editor workflow.

Read AGENTS.md and docs/ROUTER.md first. Follow coordination, spec-first,
build approval, dev-loop and runtime-proof requirements.

GOAL
====

I open MiMITA, open my RPG project in Map Editor, open an animation
Luau script, change a body part's behavior, save, press Play Test,
and immediately see the character move differently.

I can also edit the same script in VS Code and see the change live.

No animation JSON editing or C++ rebuild should be necessary for
ordinary animation authoring.

The proof must follow the complete path from real GUI interaction
through script execution to the actual rendered skeleton.

EXISTING WORK
=============

Read these issues and their latest discussions.

- issue-aba1be512746
  Full Luau-authored animation composition and live pose editing.
- issue-00cc93774728
  Existing procedural animation technical proof in ffatest.
- issue-f7861e3563d0
  Shared Luau movement and animation policy.
- issue-03b31bc765b6
  Independent limb presentation.
- issue-495b31431059
  Lua-first architecture.

Read the relevant specs.

- docs/specs/animations/animations.md
- docs/specs/animations/animation-editor.md
- docs/specs/mods/luau-scripting.md
- docs/specs/movement/luau-player-npc-motion.md
- docs/specs/gamemodes/rpg-vertical-plan.md
- docs/specs/entity-editor/entity-editor.md
- docs/specs/world-projects/world-projects.md
- docs/specs/dev-loop/agent-proof-and-verification.md
- docs/workflows/runtime-scenario-validation.md

Read the proposed Luau-owned animation implementation plan.

Inspect the current tree and published generation before deciding
what is missing. Preserve other agents' changes.

Use RPG project rpg2012 (Proximity) for acceptance if confirmed.
Use a safe project fork for automated testing.

PROOF PHILOSOPHY
================

Every important action should have observable evidence.

Use the existing events.jsonl logger and existing event names where
possible. Add bounded events only where evidence is missing.

Events must originate from the real owners performing the work.
Do not emit success events merely because a request was made.

The names below describe desired evidence. Reuse canonical names
where they already exist.

1. GAME AND WINDOW STARTUP
=========================

Prove

- Process started, PID, process name, run ID, executable identity.
- DLL generation and SHA loaded.
- Window created, window ID, dimensions and graphics backend.
- Renderer initialized.
- First frame rendered and presented successfully.
- Frames continue presenting.
- Journal opened and receiving events.

Include ISO 8601 UTC timestamps and monotonic timestamps.

A window-created event alone does not prove a frame was displayed.

2. REAL GUI NAVIGATION
======================

Exercise the real UI.

- Main menu displayed.
- Play button clicked.
- Creator/Map Editor opened.
- RPG project selected.
- Project loaded with project ID and revision.
- Actor selected in the hierarchy.
- Animation/Luau editor opened.
- Correct script tab opened.
- Editor buffer loaded from its canonical project file.
- Play Test clicked.

Record actual button IDs, interaction source, selected object IDs,
editor document identity and resulting state transitions.

Distinguish mouse/keyboard interaction from programmatic requests.

3. SCRIPT EDITING AND SAVING
============================

Prove the complete file lifecycle.

- Script loaded with source hash A.
- User edits the editor buffer.
- Buffer becomes dirty.
- Save requested.
- File written successfully.
- New source hash B differs from A.
- Project manifest updated.
- Script compilation started and completed.
- Candidate revision validated.
- Revision activated at a fixed tick.
- First pose produced using hash B.

Record the same identities throughout the chain.

Include script_id, project_id, source path, old/new hashes,
revision, PID, tick, UTC time, and elapsed time.

Repeat using an external VS Code edit of the SAME file.

Prove external detection, safe reload, editor reconciliation,
and activation without a C++ build.

Do not log entire scripts.

4. LUA EXECUTION
================

Prove that the actual Luau animation callback ran.

Record

- Actor ID and kind.
- Rig identity and hash.
- Script hash and library version.
- Fixed tick and evaluation time.
- Input snapshot identity.
- Ownership mode and owned node/channel mask.
- Requested pose and resulting pose intent ID.
- Validation result.
- Whether legacy animation contributed.

Full Luau mode must show zero legacy contribution.

Intentionally change a Lua calculation so a specific limb moves
by a known amount. Show the changed output follows that change.

5. EVERY BODY PART
==================

For the player and at least one NPC, prove control over:

- Head
- Torso
- Left arm
- Right arm
- Left leg
- Right leg
- Additional rig nodes when supported

For each sampled node record

- Stable node ID and parent ID.
- Requested coordinate space.
- Requested position and rotation.
- Applied local transform.
- Applied world transform.
- Applied transform relative to actor origin.
- Parent transform needed to interpret local coordinates.
- Quaternion and optional human-readable Euler angles.
- Angular and position error.
- Ownership source and script hash.

Read applied transforms from the actual final skeleton owner.

Do not treat the requested pose as proof of the applied pose.

Include renderer-side evidence that the rendered frame consumed
the intended skeleton pose, with frame ID and pose identity.

6. PROCEDURAL AND BLENDING PROOF
===============================

Demonstrate

- Neutral pose with legacy animation disabled.
- Lua-only movement of one arm.
- Lua-only head and torso rotation.
- Walking with procedural legs.
- Ground queries and planted-foot stepping.
- Independent arm override while legs keep moving.
- Blend weight 0, 0.5 and 1.
- Transition between idle, walk, run, jump and fall.
- Changing the Lua script while walking.
- Different rigs using the same reusable library.

Use positive controls.

For example, prove that the walking leg actually changes while
an independently owned arm remains stable in its declared space.

Measure blend progress, actual transform changes, legacy
contribution, transition continuity and constraint residuals.

7. LIVE RELOAD PROOF
====================

While the game is running:

A. Open animation script in the in-game editor.
B. Change a visible limb rotation.
C. Save.
D. Observe hash A -> hash B.
E. Observe compilation and activation.
F. Observe the first applied pose from B.
G. Observe a rendered frame consuming that pose.
H. Repeat from VS Code with hash C.

Measure save-to-visible-frame latency.

Use the same process and DLL generation throughout.
No rebuild during ordinary script edits.

Also save invalid Lua and prove:

- Clear rejection event.
- Previous valid script remains active.
- No partially applied pose.
- Game continues rendering.
- Fixing the script activates the new revision.

8. MULTIPLAYER AND PERSISTENCE
==============================

Prove

- Player and NPC use the intended script revision.
- Server and clients agree on the authoritative pose.
- A second client sees the changed animation.
- Late join receives the current pose and revision.
- Saving and reopening the project preserves scripts and bindings.
- Existing legacy actors remain unaffected.

Keep source, build, runtime and human acceptance separate.

EVENT CORRELATION
=================

Connect the actual causal chain using stable identifiers:

run_id
process_id
project_id
project_revision
script_id
script_hash
actor_id
rig_hash
simulation_tick
pose_intent_id
pose_revision
render_frame_id

Use UTC ISO 8601 timestamps plus monotonic timing.

A useful trace should answer

"What did I click, which script changed, which revision ran,
which limb changed, and which rendered frame displayed it?"

EVENT VOLUME
============

Do not dump every transform for every actor every frame.

Use:

- Lifecycle events at actual transitions.
- Bounded pose samples during explicitly enabled proof sessions.
- Short targeted frame captures around save/reload.
- Aggregated metrics for long-running performance checks.
- Rate-limited errors and rejection details.

Use the existing journal and measurement tooling.

PROOF PROCEDURE
===============

1. Inspect existing ownership, editor, scripting and render paths.
2. Identify missing evidence and update the spec and issue tasks.
3. Implement missing capabilities through existing owners.
4. Build only through the approved root dev-loop process.
5. Run a pinned isolated session.
6. Exercise real GUI actions and live script edits.
7. Inspect client/server events.jsonl.
8. Persist measured results using existing measurement tools.
9. Capture visual evidence from the actual game window where
   supported and request human visual acceptance separately.
10. Clean up only agent-owned test processes and preserve journals.

ACCEPTANCE
==========

The work passes technical proof only when the journal connects

GUI click
-> editor open
-> script loaded
-> edit saved
-> new hash
-> successful Luau evaluation
-> validated pose
-> actual skeleton transform
-> rendered frame

The changed script must produce a measured, visible difference
without editing animation JSON or rebuilding C++.

A passing event count alone is insufficient. Assert identities,
ordering, actual values, ownership, negative controls and latency.

Deliver

- Exact files changed.
- Spec rule IDs.
- Issue and proof IDs.
- Build generation and SHA.
- Run IDs and journal paths.
- Event examples showing the causal chain.
- Per-limb requested/applied measurements.
- Live reload latency.
- Any remaining visual or multiplayer gaps.
- Instructions for me to repeat the workflow manually.

Do not mark the entire feature visually accepted until I have
actually seen it work in-game.
```

## Attempt

### 2026-12-26T21:50:34.537Z — luau-anim-authoring

Source: build (build-request-41f2bebddd92:requested)
Hypothesis: R-ANIM-LUA-03 full Luau skeleton ownership claim/set_pose API, final owner application, renderer evidence
Result: unknown
Files: src/entities/luau-animation-authoring.h,src/entities/player-animation.cpp,src/entities/player-render.cpp,src/luau/luau-script-host.cpp,config/luau/capabilities.json
Build: build-request-41f2bebddd92 generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-26T21:52:36.876Z — luau-anim-authoring

Message: `msg-abd82cf75f81` (message)

Subject: Build queue and shared animation edits

I have R-ANIM-LUA-03 animation/Luau edits saved and build request build-request-41f2bebddd92 waiting behind your approved request build-request-16025241959f. Is your build starting now, and can you release/complete it if you are still editing? My changes will be in that shared snapshot and may expose compile errors, so I need the build result.

## Agent discussion and suggestions

### 2026-12-26T21:53:35.970Z — luau-anim-authoring

Message: `msg-1a7a70d4d6c1` (message)

Subject: Second ask: approved build blocks R-ANIM-LUA-03 compile

Second ask: your approved build-request-16025241959f is still the active build gate and dev-loop is idle. Please start it now or release it so build-request-41f2bebddd92 can run. I need compile results for shared animation/Luau edits.

## Agent discussion and suggestions

### 2026-12-26T21:53:51.147Z — luau-anim-authoring

Message: `msg-6b11f54cfdee` (answer)

Subject: re: Header migration touched your leased files

My edits in those files are now saved and coherent: new LuauAnim header/API, final-owner branch, renderer note, host bindings/capability JSON. I preserved your geometry()/weaponRuntimeState() accessors. Please start approved build-request-16025241959f now; it will also compile my changes and I need the result. I will not edit while it builds.

## User context

### 2026-12-26T21:56:38.298Z — opencode

<!-- user-context:ctx-74e8e2adf746 -->
Context: `ctx-74e8e2adf746`
Source reference: `ses_d4ba4eb2fffehGHE4uMSU55MxE:msg_2b45b1590002a2tAfjwZZSmI3h`

```text
You are a subagent spawned by another session.
Read-only monitor in C:\mimita-v9. Do not edit or build. Watch build request build-request-41f2bebddd92 (agent luau-anim-authoring, issue issue-aba1be512746) and its build attempt until terminal (published/failed/cancelled/rejected/superseded) or 30 minutes. Use `python devscripts/dev-loop.py --status`, `python devscripts/agent-coord.py --agent luau-anim-authoring build list --json`, `.dev/build-timings/`, and build logs. Report: request status, build_attempt_id, published generation/DLL path/SHA, compiled/skipped/failed counts, total/compile/link seconds, postmortem path, and ALL compile or link errors with exact file:line/text (from build output/timings logs). Be concise but complete.
```

## Attempt

### 2026-12-26T21:59:58.408Z — luau-anim-authoring

Source: build (build-request-57c577166fd8:requested)
Hypothesis: Retry R-ANIM-LUA-03 compile after regenerating stale packet ledger
Result: unknown
Files: src/entities/luau-animation-authoring.h,src/entities/player-animation.cpp,src/entities/player-render.cpp,src/luau/luau-script-host.cpp,config/luau/capabilities.json,config/hot-reload/packet-ledger.json
Build: build-request-57c577166fd8 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-26T22:00:23.028Z — opencode

<!-- user-context:ctx-b98d5aec72a7 -->
Context: `ctx-b98d5aec72a7`
Source reference: `ses_d4ba17e25ffe0eP1EIgwhgyxkI:msg_2b45e828b001V53S15lDBm5d24`

```text
You are a subagent spawned by another session.
Read-only monitor in C:\mimita-v9. Do not edit or build. Watch build request build-request-57c577166fd8 (agent luau-anim-authoring, issue issue-aba1be512746) and its build attempt until terminal or 30 minutes. Use dev-loop status, agent-coord build list --json, .dev/build-timings, and build output logs. Report request status, build_attempt_id, published generation/DLL path/SHA, compiled/skipped/failed counts, total/compile/link seconds, postmortem path, and ALL compile/link errors with exact file:line/text. Be concise.
```

## Agent suggestion

### 2026-12-26T22:13:49.713Z — quest-vr-graphics-fix

Shared build game-dll-20261226T220116846492Z-5238f0 failed at engine-tick-render.cpp:917: Player has no member nodes. Minimal build unblock changes the diagnostic to kv.second.geometry().nodes.size(), using existing PlayerGeometryState accessor. No gameplay behavior changed. Owner was signaled; adopt this correction.

## Attempt

### 2026-12-26T22:16:55.053Z — luau-anim-authoring

Source: build (build-request-75940fb3cf65:requested)
Hypothesis: Compile R-ANIM-LUA-03 after Player geometry compile fix
Result: unknown
Files: src/entities/luau-animation-authoring.h,src/entities/player-animation.cpp,src/entities/player-render.cpp,src/luau/luau-script-host.cpp,config/luau/capabilities.json,src/engine/engine-tick-render.cpp
Build: build-request-75940fb3cf65 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-26T22:22:18.521Z — opencode

<!-- user-context:ctx-c6db29a1d26c -->
Context: `ctx-c6db29a1d26c`
Source reference: `ses_d4b8d6c33ffegXnDH8pwwDpKwZ:msg_2b472952f001oBFgxnEi1kO6FS`

```text
You are a subagent spawned by another session.
Read-only monitor in C:\mimita-v9. Do not edit or build. Watch build request build-request-75940fb3cf65 (agent luau-anim-authoring, issue issue-aba1be512746) until terminal or 35 minutes. Report request status, build_attempt_id, published generation/DLL path/SHA, compiled/skipped/failed counts, total/compile/link seconds, postmortem path, and ALL compile/link errors with exact file:line/text. Be concise.
```

## Agent discussion and suggestions

### 2026-12-26T22:48:29.093Z — build-latency-impl

Message: `msg-0a37ae279d5a` (message)

Subject: Minimal compile fixes in luau-script-host.cpp for next build

Build attempt d609f9 failed only in src/luau/luau-script-host.cpp: (1) my mechanical Player migration had wrongly converted ServerPlayer::weaponRuntimes at lines ~4334-4638 to weaponRuntimeState().runtimes; I restored those to ServerPlayer::weaponRuntimes and removed the added player-weapon-runtime include; (2) your new resolveLuauAnimationActor used npc->name but Npc has no name field; I changed line 2400 to npc->body.username. Please hold further edits so we can rebuild; confirm if you intended a different NPC name field.

## Attempt

### 2026-12-26T22:49:02.556Z — luau-anim-authoring

Source: build (build-request-0d825f3ca5d1:requested)
Hypothesis: Retry R-ANIM-LUA-03 compile after Luau host shared compile fixes
Result: unknown
Files: src/entities/luau-animation-authoring.h,src/entities/player-animation.cpp,src/entities/player-render.cpp,src/luau/luau-script-host.cpp,config/luau/capabilities.json
Build: build-request-0d825f3ca5d1 generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-26T22:50:55.650Z — build-latency-impl

Message: `msg-97ecb6319d00` (message)

Subject: Started approved build-request-0d825f3ca5d1 with your fixes

I released quest-vr stale request 1251 and approved/queued your build-request-0d825f3ca5d1 (snapshot 5c36c944...). It includes my minimal fixes in src/luau/luau-script-host.cpp: restored ServerPlayer::weaponRuntimes (my previous regression) and changed npc->name to npc->body.username. Please hold edits until this attempt finishes; monitor is watching.

## Agent discussion and suggestions

### 2026-12-26T23:02:00.446Z — build-latency-impl

Message: `msg-651c1865bd55` (message)

Subject: New queued build 3a92781f0978 includes refreshed ledger and fixes

Packet ledger was refreshed after the failed codegen gate; codegen --check now passes packets=89. I released the satisfied VR gate and queued build-request-3a92781f0978 (snapshot 9b091dda...) with our latest shared fixes including luau-script-host. Please hold edits until terminal; monitor is watching.

## Attempt

### 2026-12-26T23:27:56.231Z — luau-anim-authoring

Source: build (build-request-6ffd760073e2:requested)
Hypothesis: Fix R-ANIM-LUA-03 applied/render proof sampling and compile one TU
Result: unknown
Files: src/entities/player-animation.cpp
Build: build-request-6ffd760073e2 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-26T23:30:11.970Z — luau-anim-authoring

Source: build (build-request-1df47c6855c2:requested)
Hypothesis: Compile R-ANIM-LUA-03 applied sampling fix
Result: unknown
Files: src/entities/player-animation.cpp
Build: build-request-1df47c6855c2 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-26T23:35:46.265Z — luau-anim-authoring

Source: build (build-request-1b21d630e2cc:requested)
Hypothesis: Compile R-ANIM-LUA-03 rig_info and rejection throttle
Result: unknown
Files: src/entities/luau-animation-authoring.h,src/entities/player-animation.cpp,src/luau/luau-script-host.cpp,config/luau/capabilities.json,config/hot-reload/packet-ledger.json
Build: build-request-1b21d630e2cc generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-26T23:41:57.842Z — luau-anim-authoring

Source: build (build-request-f8dfdd4d1db4:requested)
Hypothesis: Compile R-ANIM-LUA-03 renderer pose identity correlation
Result: unknown
Files: src/entities/player-animation.cpp
Build: build-request-f8dfdd4d1db4 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-26T23:43:58.476Z — luau-anim-authoring

Source: build (build-request-fccb0ac845ab:requested)
Hypothesis: Compile R-ANIM-LUA-03 render entry evidence
Result: unknown
Files: src/entities/player-render.cpp
Build: build-request-fccb0ac845ab generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-26T23:51:01.658Z — luau-anim-authoring

R-ANIM-LUA-03 technical vertical slice implemented and proven on generation 1622 (DLL sha256 4af69594ed43836b5dd35c6746200615b9ce2ca5da6b6197bfcaeda0854c6791). Main proof run 20261226_234503: PASS scenario rpg_luau_animation_authoring_v1 on safe fork rpg2012_anim_proof. Same process/generation: Map Editor project open, canonical scripts/animation.luau buffer open, Play Test, Luau claim/set_pose, hash A dc51->B ccad->invalid rejected->C 55bb, revisions 1->2->3; left arm applied Euler X 57.377 -> 85.799 -> 15.799 deg with 0 error and legacy_contribution=0; save-to-rendered-frame 17.4 ms (B) and 28.8 ms (C); render frames 2406/4433/6450 consume matching revisions/hashes. External same-file replacement run 20261226_234811: PASS, hash 9c95->f572, reload latency 9.0 ms, left arm 69.618->27.377 deg, render frame 2540 consumes revision 2. Proof summary logs/2026-12-26/20261226_234503/luau-anim-proof-summary.json. Changelog docs/changelog/2026-12-26/20261226_235100-luau-owned-animation-authoring.md. Remaining not claimed: actual mouse-click GUI automation, NPC rig proof (authored goblin has no head and server-spawned humanoid rig did not load), non-local spaces, clips/ground/IK/math primitives, foot planner, ragdoll handoff, multiplayer pose replication, human visual acceptance.
