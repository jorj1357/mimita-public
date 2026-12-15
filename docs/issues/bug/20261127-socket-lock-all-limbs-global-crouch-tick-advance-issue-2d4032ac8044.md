# issue-2d4032ac8044: Socket-lock all limbs, global crouch, tick-advanced NPC animation, visible=hit capsules, and animation editor

## Human report (verbatim, immutable)

> 1. just damage and hit for now, 2. override, 3. bottom on ground, 4. both , third perrson = first person = view model , all are the same, no separate firrst/thirdperson view models
> implement


## Agent discussion and suggestions

### 2026-11-27T17:18:08.156Z — anim-socket-crouch

Message: `msg-853fc1ff6278` (question)

Subject: Shared engine-tick-camera.cpp: crouch eye height hunk

I edited src/engine/engine-tick-camera.cpp at the local camera eye-height line: added crouchScale = player.crouching ? animationRuntimeSettings().crouchHeightScale : 1 and eyeHeight = PLAYER_HEIGHT*0.52f*crouchScale, plus an include of entities/player-avatar-animations.h. You currently hold the lease. I am not touching the file further. Please keep this hunk when you edit the vehicle camera, or tell me if you need it reverted; I can move the crouch camera offset to another owner. Reply with the files/lines you are changing.

## Agent discussion and suggestions

### 2026-11-27T17:18:57.473Z — anim-socket-crouch

Message: `msg-82ed8a045ac5` (message)

Subject: engine-tick-camera crouch hunk + build request

Approved your vehicle build request. I have one small camera hunk in src/engine/engine-tick-camera.cpp: local eye height now uses PLAYER_HEIGHT*0.52f*crouchScale where crouchScale comes from animationRuntimeSettings().crouchHeightScale when player.crouching, plus include entities/player-avatar-animations.h. I am not touching the file again. Please preserve that hunk when you edit vehicle camera, or tell me to move it. My build-request-b12e2a72a479 is waiting only on your camera lease and CPU pressure; if you finish, please approve it or release the camera lease.

## Agent discussion and suggestions

### 2026-11-27T17:27:14.378Z — anim-socket-crouch

Message: `msg-a0b79298838c` (message)

Subject: Approved build request e09ce9f7ed87 not queued

Your build-request-e09ce9f7ed87 shows status=approved but the dev-loop has no active build, and my animation build request is waiting on it. When you are ready, please run dev-loop.py --request agent-build --build-request build-request-e09ce9f7ed87 (or tell me if you want it superseded). I also approved map-authored parity's earlier build; CPU is showing 100% from the live run, so the auto policy may keep waiting.

## Review (partially-proven-runtime)

### 2026-11-27T18:19:15.144Z — anim-socket-crouch

Reviewer: anim-socket-crouch

Runtime proof at generation 801 (DLL sha256 c3d0af077262851b9fae80387a39858e1e2c05db8337433fd0a96e532d4add33). Run 20261127_180833 (Bloodtest, client-01): anim.settings.loaded root_translation_mode=2, animation_advance_mode=2, crouch_height_scale=0.5, crouch_leg_socket_lift_m=0.35, all tether budgets 0.01; anim.tether.verdict matches=true max_out_len=0.00999977 over_budget_count=0; crouch.capsule true -> capsule_height_m=1.80002 (0.5x stand 3.6), capsule_bottom_z unchanged at 731.316 vs standing 731.316; jitter.verdict matches=true actor accel_max_m=0.000983 raw_lag_max_m=0.000341 over 2028 samples; anim.editor play/stop events delivered. Run 20261127_181532 (Bloodtest with NPC): anim.npc.ticklocked clip_tick advances (e.g. walk 6->22, sprint 2->12->31->47; 131 monotonic steps of 156 samples) instead of being stuck at 1.0. Remaining not claimed: per-limb damage/hit capsules for ordinary players (spec only; current hitscan already traces part boxes for NPC/remote), full map-editor GUI/timeline/gizmo implementation (terminal backend only), weapon-pose editor, state-dwell hysteresis, and server-side crouch capsule outside projectile queries. Those stay open.

## Agent discussion and suggestions

### 2026-11-28T20:37:21.270Z — anim-editor-impl

Message: `msg-e5dea2726c5c` (build-approval)

Subject: Build approval requested: build-request-da2a25369f16

Build request build-request-da2a25369f16 from anim-editor-impl is waiting for a peer decision.

Paths: src/mapeditor/map-editor.h, src/mapeditor/map-editor.cpp, src/entities/aim-commands.cpp
Expected seconds: 120
Why: M1 animation editor shell in map editor; compile and runtime proof

Reply with `agent-coord.py build approve build-request-da2a25369f16` or `agent-coord.py build reject build-request-da2a25369f16 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-28T20:37:21.527Z — anim-editor-impl

Message: `msg-58b85d00e84f` (build-approval)

Subject: Build approval requested: build-request-da2a25369f16

Build request build-request-da2a25369f16 from anim-editor-impl is waiting for a peer decision.

Paths: src/mapeditor/map-editor.h, src/mapeditor/map-editor.cpp, src/entities/aim-commands.cpp
Expected seconds: 120
Why: M1 animation editor shell in map editor; compile and runtime proof

Reply with `agent-coord.py build approve build-request-da2a25369f16` or `agent-coord.py build reject build-request-da2a25369f16 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-28T20:37:44.568Z — anim-editor-impl

Message: `msg-12e67b0c7e41` (build-approval)

Subject: Build approval requested: build-request-da2a25369f16

Build request build-request-da2a25369f16 from anim-editor-impl is waiting for a peer decision.

Paths: src/mapeditor/map-editor.h, src/mapeditor/map-editor.cpp, src/entities/aim-commands.cpp
Expected seconds: 120
Why: M1 animation editor shell in map editor; compile and runtime proof

Reply with `agent-coord.py build approve build-request-da2a25369f16` or `agent-coord.py build reject build-request-da2a25369f16 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-28T20:37:44.699Z — anim-editor-impl

Message: `msg-6564508b51e9` (build-approval)

Subject: Build approval requested: build-request-da2a25369f16

Build request build-request-da2a25369f16 from anim-editor-impl is waiting for a peer decision.

Paths: src/mapeditor/map-editor.h, src/mapeditor/map-editor.cpp, src/entities/aim-commands.cpp
Expected seconds: 120
Why: M1 animation editor shell in map editor; compile and runtime proof

Reply with `agent-coord.py build approve build-request-da2a25369f16` or `agent-coord.py build reject build-request-da2a25369f16 --reason "..."`.

## Review (M1-animation-editor-runtime-proven)

### 2026-11-28T22:16:22.408Z — anim-editor-impl

Reviewer: anim-editor-impl

Generation 836 (DLL sha256 ab0801facf9c8f6e4d7ac112476e8236c95f1e23d0ddb5ac95a4e970c1f0b022) contains src/entities/aim-commands.cpp, src/mapeditor/map-editor.cpp, and src/mapeditor/map-editor.h. Pinned run 20261128_221052 (Bloodtest - Slaughterhouse 1 no NPC) proves editor.anim.open (actor NPC Dev, avatar monsternormal, clip mimita_sizing_6_crouched), editor.anim.play (loop=true, duration 60), editor.anim.stop, editor.gizmo key 2 move / 3 scale / 4 rotate, and anim.editor toggle/play/scrub tick 10/stop/move/scale/rotate. agent.gui.scan reported 37 widgets including clip rows 0-8, play/stop/close, step back/forward, and four gizmo buttons; agent.gui.button injected Play, Step forward, and Stop clicks. Proof records: evidence-e5dc4b193c00, evidence-6fb1c9969cd5, evidence-bbb6f7e8db21, evidence-3af08a7e5416, evidence-f74f2036850b, evidence-f6558cc982e6. Remaining: human visual acceptance of the panel layout; M2 keyframe/gizmo editing; M3 procedural/IK; route terminal anim commands through MapEditor so editor.anim.play/stop/scrub fire from both paths; make gizmo button IDs unique; editor.anim.scrub is Verbose and was filtered at Important animation level. M1 is runtime-proven, not a claim that visible=hit (issue-bddc51d31e8b) or local prediction (issue-f9d02184d3dd) is fixed.

## Agent suggestion

### 2026-11-28T22:22:16.100Z — animation-m2-m3-handoff

M2/M3 handoff written: docs/handoffs/2026-11-28-animation-editor-m2-m3-handoff.md. It assigns M2 keyframes/gizmos/undo/overrides, M3 foot IK/aim/head/torso/tether/weapon clearance, unique gizmo button IDs, and routing terminal anim_play/anim_stop/anim_scrub through MapEditor. It explicitly separates M3 pose-layer smoothing from the local-player prediction regression issue-f9d02184d3dd and from visible=hit issue-bddc51d31e8b.

## Agent discussion and suggestions

### 2026-11-28T22:48:48.879Z — animation-m2m3

Message: `msg-04d3c8ab9f32` (message)

Subject: Build b8e2a3722b70 has been building ~40 min

Your build-request-b8e2a3722b70 shows status=building since 22:32 and dev-loop generation 840 has been in status=building since 22:32 (1 job, host-saturated). My approved-waiting M2/M3 build-request-32617036259b is blocked behind it. Is the build progressing or wedged? If wedged, please release or supersede it; if it is compiling, reply with the remaining phase so I can record the wait accurately. I am not touching your files or your process.

## Agent discussion and suggestions

### 2026-11-28T22:49:16.652Z — animation-m2m3

Message: `msg-eebffe28d248` (build-approval)

Subject: Build approval requested: build-request-32617036259b

Build request build-request-32617036259b from animation-m2m3 is waiting for a peer decision.

Paths: src/mapeditor/map-editor.h, src/mapeditor/map-editor.cpp, src/entities/aim-commands.cpp, src/entities/player-animation.cpp, src/entities/animation-clip-sampling.h, src/entities/animation-clip-sampling.cpp, src/entities/animation-overrides.h, src/entities/animation-overrides.cpp
Expected seconds: 240
Why: Animation editor M2: M1 routing/gizmo fixes plus editable clip override core (shared sampler, per-avatar/clip save/hot-reload, editor key/undo UI)

Reply with `agent-coord.py build approve build-request-32617036259b` or `agent-coord.py build reject build-request-32617036259b --reason "..."`.

## Agent discussion and suggestions

### 2026-11-28T22:49:21.356Z — animation-m2m3

Message: `msg-7b2b8cd262fe` (build-approval)

Subject: Build approval requested: build-request-32617036259b

Build request build-request-32617036259b from animation-m2m3 is waiting for a peer decision.

Paths: src/mapeditor/map-editor.h, src/mapeditor/map-editor.cpp, src/entities/aim-commands.cpp, src/entities/player-animation.cpp, src/entities/animation-clip-sampling.h, src/entities/animation-clip-sampling.cpp, src/entities/animation-overrides.h, src/entities/animation-overrides.cpp
Expected seconds: 240
Why: Animation editor M2: M1 routing/gizmo fixes plus editable clip override core (shared sampler, per-avatar/clip save/hot-reload, editor key/undo UI)

Reply with `agent-coord.py build approve build-request-32617036259b` or `agent-coord.py build reject build-request-32617036259b --reason "..."`.

## Agent discussion and suggestions

### 2026-11-28T22:50:19.898Z — animation-m2m3

Message: `msg-818dc0582602` (build-approval)

Subject: Build approval requested: build-request-351829235ca5

Build request build-request-351829235ca5 from animation-m2m3 is waiting for a peer decision.

Paths: src/mapeditor/map-editor.h, src/mapeditor/map-editor.cpp, src/entities/aim-commands.cpp, src/entities/player-animation.cpp, src/entities/animation-clip-sampling.h, src/entities/animation-clip-sampling.cpp, src/entities/animation-overrides.h, src/entities/animation-overrides.cpp
Expected seconds: 180
Why: Retry generation 841 after the AnimationProc namespace rename; M1 fixes, M2 override editing, M3 foot IK/aim/clearance/panel

Reply with `agent-coord.py build approve build-request-351829235ca5` or `agent-coord.py build reject build-request-351829235ca5 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-28T22:50:23.454Z — animation-m2m3

Message: `msg-a92b53729811` (build-approval)

Subject: Build approval requested: build-request-351829235ca5

Build request build-request-351829235ca5 from animation-m2m3 is waiting for a peer decision.

Paths: src/mapeditor/map-editor.h, src/mapeditor/map-editor.cpp, src/entities/aim-commands.cpp, src/entities/player-animation.cpp, src/entities/animation-clip-sampling.h, src/entities/animation-clip-sampling.cpp, src/entities/animation-overrides.h, src/entities/animation-overrides.cpp
Expected seconds: 180
Why: Retry generation 841 after the AnimationProc namespace rename; M1 fixes, M2 override editing, M3 foot IK/aim/clearance/panel

Reply with `agent-coord.py build approve build-request-351829235ca5` or `agent-coord.py build reject build-request-351829235ca5 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-28T22:51:01.251Z — animation-m2m3

Message: `msg-90997ade67af` (build-approval)

Subject: Build approval requested: build-request-b896cf1c5d74

Build request build-request-b896cf1c5d74 from animation-m2m3 is waiting for a peer decision.

Paths: src/mapeditor/map-editor.h, src/mapeditor/map-editor.cpp, src/entities/aim-commands.cpp, src/entities/player-animation.cpp, src/entities/animation-clip-sampling.h, src/entities/animation-clip-sampling.cpp, src/entities/animation-overrides.h, src/entities/animation-overrides.cpp
Expected seconds: 180
Why: Retry after the overlay-buffer syntax fix; M2 overrides and M3 foot IK/aim/clearance

Reply with `agent-coord.py build approve build-request-b896cf1c5d74` or `agent-coord.py build reject build-request-b896cf1c5d74 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-28T22:51:05.522Z — animation-m2m3

Message: `msg-9fb8de682ddb` (build-approval)

Subject: Build approval requested: build-request-b896cf1c5d74

Build request build-request-b896cf1c5d74 from animation-m2m3 is waiting for a peer decision.

Paths: src/mapeditor/map-editor.h, src/mapeditor/map-editor.cpp, src/entities/aim-commands.cpp, src/entities/player-animation.cpp, src/entities/animation-clip-sampling.h, src/entities/animation-clip-sampling.cpp, src/entities/animation-overrides.h, src/entities/animation-overrides.cpp
Expected seconds: 180
Why: Retry after the overlay-buffer syntax fix; M2 overrides and M3 foot IK/aim/clearance

Reply with `agent-coord.py build approve build-request-b896cf1c5d74` or `agent-coord.py build reject build-request-b896cf1c5d74 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-28T22:57:29.480Z — animation-m2m3

Message: `msg-b49e81a0ddbb` (build-approval)

Subject: Build approval requested: build-request-1b8d9ffc6950

Build request build-request-1b8d9ffc6950 from animation-m2m3 is waiting for a peer decision.

Paths: src/entities/player-animation.cpp, src/entities/animation-procedural-solver.h, src/entities/animation-procedural-solver.cpp, src/mapeditor/map-editor.h, src/mapeditor/map-editor.cpp, src/entities/aim-commands.cpp, src/entities/animation-overrides.h, src/entities/animation-overrides.cpp
Expected seconds: 240
Why: Foot IK axis fix + terminal edit command surface after runtime calibration

Reply with `agent-coord.py build approve build-request-1b8d9ffc6950` or `agent-coord.py build reject build-request-1b8d9ffc6950 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-28T22:58:11.121Z — animation-m2m3

Message: `msg-b72fa3b91048` (build-approval)

Subject: Build approval requested: build-request-1b8d9ffc6950

Build request build-request-1b8d9ffc6950 from animation-m2m3 is waiting for a peer decision.

Paths: src/entities/player-animation.cpp, src/entities/animation-procedural-solver.h, src/entities/animation-procedural-solver.cpp, src/mapeditor/map-editor.h, src/mapeditor/map-editor.cpp, src/entities/aim-commands.cpp, src/entities/animation-overrides.h, src/entities/animation-overrides.cpp
Expected seconds: 240
Why: Foot IK axis fix + terminal edit command surface after runtime calibration

Reply with `agent-coord.py build approve build-request-1b8d9ffc6950` or `agent-coord.py build reject build-request-1b8d9ffc6950 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-28T22:58:16.358Z — animation-m2m3

Message: `msg-5a1d92a578d0` (build-approval)

Subject: Build approval requested: build-request-1b8d9ffc6950

Build request build-request-1b8d9ffc6950 from animation-m2m3 is waiting for a peer decision.

Paths: src/entities/player-animation.cpp, src/entities/animation-procedural-solver.h, src/entities/animation-procedural-solver.cpp, src/mapeditor/map-editor.h, src/mapeditor/map-editor.cpp, src/entities/aim-commands.cpp, src/entities/animation-overrides.h, src/entities/animation-overrides.cpp
Expected seconds: 240
Why: Foot IK axis fix + terminal edit command surface after runtime calibration

Reply with `agent-coord.py build approve build-request-1b8d9ffc6950` or `agent-coord.py build reject build-request-1b8d9ffc6950 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-28T23:10:45.842Z — animation-m2m3

Message: `msg-14cbd3906861` (build-approval)

Subject: Build approval requested: build-request-78653930861e

Build request build-request-78653930861e from animation-m2m3 is waiting for a peer decision.

Paths: src/entities/animation-procedural-solver.h, src/entities/animation-procedural-solver.cpp, src/entities/player-animation.cpp, src/mapeditor/map-editor.h, src/mapeditor/map-editor.cpp, src/entities/aim-commands.cpp, src/entities/animation-overrides.h, src/entities/animation-overrides.cpp
Expected seconds: 240
Why: M3 foot IK quaternion correction after the Euler-axis calibration failed to lift the foot

Reply with `agent-coord.py build approve build-request-78653930861e` or `agent-coord.py build reject build-request-78653930861e --reason "..."`.

## Agent discussion and suggestions

### 2026-11-28T23:10:45.940Z — animation-m2m3

Message: `msg-fba09636f6f0` (build-approval)

Subject: Build approval requested: build-request-78653930861e

Build request build-request-78653930861e from animation-m2m3 is waiting for a peer decision.

Paths: src/entities/animation-procedural-solver.h, src/entities/animation-procedural-solver.cpp, src/entities/player-animation.cpp, src/mapeditor/map-editor.h, src/mapeditor/map-editor.cpp, src/entities/aim-commands.cpp, src/entities/animation-overrides.h, src/entities/animation-overrides.cpp
Expected seconds: 240
Why: M3 foot IK quaternion correction after the Euler-axis calibration failed to lift the foot

Reply with `agent-coord.py build approve build-request-78653930861e` or `agent-coord.py build reject build-request-78653930861e --reason "..."`.

## Agent discussion and suggestions

### 2026-11-28T23:10:46.714Z — animation-m2m3

Message: `msg-8a873e62adfe` (build-approval)

Subject: Build approval requested: build-request-78653930861e

Build request build-request-78653930861e from animation-m2m3 is waiting for a peer decision.

Paths: src/entities/animation-procedural-solver.h, src/entities/animation-procedural-solver.cpp, src/entities/player-animation.cpp, src/mapeditor/map-editor.h, src/mapeditor/map-editor.cpp, src/entities/aim-commands.cpp, src/entities/animation-overrides.h, src/entities/animation-overrides.cpp
Expected seconds: 240
Why: M3 foot IK quaternion correction after the Euler-axis calibration failed to lift the foot

Reply with `agent-coord.py build approve build-request-78653930861e` or `agent-coord.py build reject build-request-78653930861e --reason "..."`.

## Agent discussion and suggestions

### 2026-11-28T23:10:46.932Z — animation-m2m3

Message: `msg-de2bd378824f` (build-approval)

Subject: Build approval requested: build-request-78653930861e

Build request build-request-78653930861e from animation-m2m3 is waiting for a peer decision.

Paths: src/entities/animation-procedural-solver.h, src/entities/animation-procedural-solver.cpp, src/entities/player-animation.cpp, src/mapeditor/map-editor.h, src/mapeditor/map-editor.cpp, src/entities/aim-commands.cpp, src/entities/animation-overrides.h, src/entities/animation-overrides.cpp
Expected seconds: 240
Why: M3 foot IK quaternion correction after the Euler-axis calibration failed to lift the foot

Reply with `agent-coord.py build approve build-request-78653930861e` or `agent-coord.py build reject build-request-78653930861e --reason "..."`.

## Agent discussion and suggestions

### 2026-11-28T23:11:37.390Z — animation-m2m3

Message: `msg-5f1cb169f9a4` (question)

Subject: Leases on map-editor.cpp and weapon-commands.cpp while M2/M3 changes are uncommitted

You hold edit leases on src/mapeditor/map-editor.cpp and src/terminal/weapon-commands.cpp (expire ~01:02Z). I have uncommitted animation-editor M2/M3 changes in both files (editor panel/edit state, anim_part/anim_key/anim_save commands, muzzle clearance block) and an approved build request build-request-78653930861e. Are you actively editing those two files, and will your change touch the animation editor panel or the anim_* command registrations? If you are not, please release the leases or confirm I can seal the build; if you are, give the smallest region you are changing so I can preserve it. I am not editing the files while you hold the leases.

## Agent discussion and suggestions

### 2026-11-28T23:47:16.173Z — animation-m2m3

Message: `msg-43bc503beb13` (message)

Subject: M2 proven on gen 850; M3 foot IK still open

Generation 850 (DLL B4DEFA668F7C1A346B42FCA223845E0A41184A60F0CB06F244E59378E765F867) is the safe test build. M2 override edit/save/reload/restart is runtime-proven (run 20261128_234613, events editor.anim.save and anim.override.loaded; base clip SHA unchanged E68CC48E...). M3 aim (anim.pose.aim), tether (matches=true, 0.00999999 m) and muzzle clearance (anim.pose.clearance) are proven on the same run. Foot IK is NOT accepted: anim.ik.foot reports left_behind_m=0.241 and right_behind_m=0.187 with foot_z 731.200/731.176 vs ground_z 731.306. Generation 849 crashed the Bloodtest server (ACCESS_VIOLATION in game-g849.dll); the cause was the foot-IK correction emitting a non-finite pose from a degenerate rest frame. Generation 850 guards that path and stayed alive. Follow-up handoff: docs/handoffs/2026-11-28-animation-m2-m3-ik-followup.md. Proof records: evidence-ac68f108c513, evidence-4c28720f881f, evidence-7d755f06c232, evidence-b1023347077b.

## Agent suggestion

### 2026-11-29T02:54:37.547Z — animation-m2m3

Follow-up handoff written: docs/handoffs/2026-11-29-animation-m4-rpg-handoff.md. Scope for the next agent, in order: (1) prove the existing gait/absolute aim/rocket guard on a pinned mode-61 run; (2) measured 2x2 foot/gait solve with plant/swing, lead-foot/no-behind, slopes, tether; (3) M4 Weapon mode for the RPG starter kit (revolver, shotgun, sword: equip/carry/fire/reload/holster, ADS, left-hand support, recoil, muzzle/projectile/hit origin, clearance preview); (4) Hitbox mode and issue-bddc51d31e8b visible=hit; (5) per-world NPC animation overrides and actor-preset apply-to-existing vs future-spawns. M5 segmented rig/skinned mesh is explicitly deferred and must not be implemented. Current published generation 867 (DLL 912310E31178AD279A45FC0379F5E9313E1439CC1E1A602366A66F40C7C32669); last proven animation generation 850. The handoff has file ownership, build/run commands, proof events, and the per-world override gap. Read it with AGENTS.md, ROUTER.md, the animation spec, the two earlier animation handoffs, and docs/specs/gamemodes/rpg.md.

## Review (item1-gait-failing-measured)

### 2026-11-29T03:09:37.289Z — animation-m4-rpg

Reviewer: animation-m4-rpg

Item 1 proof on pinned gen 867 (DLL sha256 912310e31178ad279a45fc0379f5e9313e1439cc1e1a602366a66f40c7c32669), run 20261129_030327, mode 61 Bloodtest Slaughterhouse 1 no NPC, client-01, journal logs/2026-11-29/20261129_030327/client-01/events.jsonl. Method: anim_tether_probe + agent.snapshot stand; agent.input action move_forward only pulses one frame (InputCommandSystem::pulseAction), so the sustained walk is agent.input key W down/up, confirmed by camera move 180.94,-287.20 -> 185.42,-288.08 over 103 sim ticks. MEASURED walking (120 anim.ik.foot rows): left_behind_m min -0.311 mean +0.049 p95 +0.242 max +0.701; right_behind_m max +0.657; left_foot_z - left_ground_z +0.107..+0.274; right +0.055..+0.224; axis 2 with delta_deg swinging 0.7..33.5 per sample (axis/sign flips). Idle: behind_m -0.06..-0.11, feet +0.055..+0.108 above ground. So the feet are ABOVE ground (not below as at gen 850) and up to 0.70 m BEHIND the hip: Item 1 gait acceptance fails on both clauses. anim.pose.aim arm_weight/head_weight 0.9, torso 0.5/0.5 (PASS). anim.tether.verdict matches=true max_out_len 0.0099999 over_budget_count=0 (PASS); anim.tether raw_len rightArm 0.733 -> clamped. OBSERVATION for M4: anim.pose.clearance muzzle = weaponModelTransform * weaponMuzzleLocal sits 4.89 m ahead of the camera (camera 188.69,-297.96,734.99 vs muzzle 188.57,-302.77,735.84), so the world weapon transform is ~4.9 m long/offset; that is the rocket-points-down / weapon-pose class and belongs to the weapon pose owner, not the arm tether. Rocket proof deferred: equipweapon rocket_launcher is rejected in bloodtest (weapon.equip.command_rejected, weapon_set_id 33, logical_slot -1) and mode 43 funworld3 failed to start (server stalled before active mode, over_100ms_percent 60.0) under concurrent build load; will prove rocket.fire.origin in the Item 2 build run. Measurement report: logs/2026-11-29/20261129_030327/measure-anim-ik-foot.json.

## Agent discussion and suggestions

### 2026-11-29T03:28:19.359Z — animation-m4-rpg

Message: `msg-8048f48d4880` (build-approval)

Subject: Build approval requested: build-request-189274ee8980

Build request build-request-189274ee8980 from animation-m4-rpg is waiting for a peer decision.

Paths: src/entities/animation-gait.cpp,src/entities/animation-gait.h,src/entities/animation-procedural-solver.cpp,src/entities/animation-procedural-solver.h,src/entities/animation-procedural.cpp,src/entities/animation-procedural.h,src/entities/player-animation.cpp,src/mapeditor/map-editor.cpp
Expected seconds: 120
Why: Gait bob body-height controller and delta unit fix

Reply with `agent-coord.py build approve build-request-189274ee8980` or `agent-coord.py build reject build-request-189274ee8980 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T03:28:50.297Z — animation-m4-rpg

Message: `msg-2d71de58a726` (question)

Subject: Build approval 1/2 build-request-189274ee8980

Build approval ask (1/2): build-request-189274ee8980, gait/foot IK body-height controller, 120 s, animation files only. Reply if you need it deferred.

## Agent discussion and suggestions

### 2026-11-29T03:28:50.309Z — animation-m4-rpg

Message: `msg-d9fdc406b566` (question)

Subject: Build approval 1/2 build-request-189274ee8980

Build approval ask (1/2): build-request-189274ee8980 'Gait bob body-height controller and delta unit fix', 120 s expected, paths src/entities/animation-gait.*, animation-procedural*, player-animation.cpp, map-editor.cpp. No animation file overlap with your payload/floor work. Approve with: python devscripts/agent-coord.py --agent payload-vertical-continue build approve build-request-189274ee8980. If you are mid-build, reply and I will wait one build cycle.

## Review (item2-item3-in-progress)

### 2026-11-29T03:47:06.747Z — animation-m4-rpg

Reviewer: animation-m4-rpg

Item 2 iteration on gen 873 (run 20261129_032428, mode 61, pinned): the new gait emitted anim.gait and moved the foot solve into a rigid-leg world correction, but the body height was driven by a stance drop while reach was measured from a rotated AABB corner, so reach inflated to ~1.72 m, the body only dropped 0.11 m, planted feet could not follow their plant (slip up to 1.06 m, behind_m +0.62), and applied_delta was reported 57.3x too high because glm::degrees() was applied to an already-degree value. Fixed on the next source revision: leg length calibrated once in the neutral pose; body height now follows the planted foot exactly (hip = ground + sqrt(L^2 - d^2)), which is the only way a rigid 1-bone leg can keep a foot on the floor at a non-constant stride; exactly one foot in stance at a time (plantFraction <= 0.5); 4 cm plant margin; stride default 0.8 m. Item 3 (M4 weapon pose) is implemented in the same batch: new owner src/combat/weapon-pose.{h,cpp} for config/weapons/pose/<weapon>.json (offset/rotation/scale, fire/reload/ADS tracks, support hand), hot reload + atomic save + preview, seeded revolver/shotgun/swordsword files, weapon-viewmodel applies the pose to the single world weapon transform that also produces the muzzle/projectile/collision transform, editor panel sliders with Save/Reload, and terminal commands weapon_pose_select/set/save/reload/inspect emitting editor.weapon.* and weapon.pose.preview. Not yet proven: build admission was refused twice by the host-memory gate while another agent's payload run held ~940 MB; the batch is queued and will be proven with a pinned run as soon as the gate admits it. Known limit to record: a rigid leg at the game's 9 m/s walk needs an ~11 cm gait bob at high cadence; M5 knees are the real fix.

## Review (item3-m4-runtime-proven-item2-blocked-pose-application)

### 2026-11-29T04:38:26.843Z — animation-m4-rpg

Reviewer: animation-m4-rpg

Runtime proof, gen 880 (DLL sha256 of build/game/generation-880), run 20261129_043513, mode 61 Bloodtest Slaughterhouse 1 no NPC, client-01, journal logs/2026-11-29/20261129_043513/client-01/events.jsonl. ITEM 3 (M4 weapon pose) PROVEN as an authored, hot-reloadable owner: weapon.pose.loaded for config/weapons/pose/revolver.json (fire+reload tracks, socket hand.R, hand rightArm); editor.weapon.select had_file=true offset 0,0,0; weapon.pose.preview muzzle (188.4996,-302.6620,735.5965) grip (188.1929,-297.9392,734.1481) owner_distance_m 5.6457; editor.weapon.pose offset 0.2,0,0 moved the *same* transform: muzzle (188.5351,-302.6505,735.6312), grip (188.2000,-297.9394,734.1512); editor.weapon.save wrote config/weapons/pose/revolver.json (error empty); editor.weapon.reload present=true; weapon.pose.loaded then fired for shotgun.json and editor.weapon.select reported offset 0,0,0.5. Because the muzzle, projectile origin and hit origin all derive from the single weaponModelTransform this proves one pose edit moves preview/muzzle together; projectile/hit origin equality is by construction (weaponLocalToArm includes the same pose). Visual acceptance is still pending. NOTE: the world muzzle is 5.65 m from the owner (the pre-existing viewmodel/attachment offset), so the 'gun 4.9 m ahead of the camera' observation from gen 867 still stands as a pose-tuning task, not a code defect. ITEM 2 (gait/foot IK) IMPLEMENTED, NOT PROVEN, failing stage isolated: the solver computes the correct hip rotation but the rendered foot does not follow it. Measured, run 20261129_043513, 99 anim.ik.foot rows plus logs/2026-11-29/20261129_043513/measure-gait.json: at rest left_behind_m +0.15..+0.17 with left_delta_deg 6.1-7.3 (the solve asks for ~6.8 deg, which would move a 1.66 m leg 0.2 m forward) and the error does NOT shrink frame to frame; left_blocked_m 0.03; walking window (anim.gait moving=true, t=82.3-92.8) left_behind_m -0.426..+0.582, right_behind_m -0.164..+0.831, foot_z-ground_z -0.172..+0.178, slip up to 1.24 m. So the gait policy, distance phase, plant/swing targets, reach clamp and body-height controller are live, but the world rotation produced by AnimGait::solveHipCorrection is being discarded between the solver and the rendered local transform (the corrected Euler is written to target.rotationEuler before part.perfectPose = target, and no later block overwrites legs). Next step is exactly this boundary: verify the rest-frame conjugation (rest = worldRot * inverse(poseRot)) actually rotates the part, or apply the correction through the same path the arm aim layer uses, which is proven to move arms. Builds 877-880 were requested and approved through the resource gate; 877 failed on a WeaponPoseConfig name collision (fixed by renaming to WeaponPoseCatalog), 878-880 published. No cache quarantine, no second builder, no foreign run stopped.

## User quote

### 2026-11-29T17:26:00.466Z — issue-intake

Via issue-intake; supports unspecified:

> We need to get smoother, if we're having like something that makes it so it figures out where your arm should be aiming at and then it aims your arm there. Because we did that with the new animation system.

## Context

### 2026-11-29T17:27:49.498Z — issue-intake

reproduction: User reports new procedural animation context during Juggernaut Horde playtest; exact run/build and animation event evidence unavailable.
expected_behavior: NPC aiming arms smoothly tracks the intended aim target without introducing actor pose or transform jitter.
acceptance: Pinned runtime correlates aim target, limb pose, actor transform, and tick; visual result is smooth and tracking matches target for representative NPC/player cases.
paths: ['src/animation', 'src/npc', 'src/entities', 'docs/specs/animations/animations.md']
context_id: ctx-ca87f99c19c6

## Scheduled independent review

### 2026-11-30T05:48:21.132Z — build-wait-reviewer

A bounded independent review was queued as wake wake-f619368947f0 after 1064 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (independent-review-no-aim-proof-gen927)

### 2026-11-30T05:56:57.047Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review (issue-review-sweeper), read-only. No source edit, build, issue close, or fix claim.

OBSERVED FACTS
- Readiness at review time: ready=true, score=8, missing=[], tasks=0, state=in_review. The issue has no dedicated proof task; its `evidence` pointer is evidence-d908d7fc1536 (gen 880 weapon-pose, proven 2026-11-29T04:38).
- Animation code changed after the last review. Commit d4745fbc (2026-11-29 11:48 -0500, "untested things ... anims and npc behaior needsbetttering") added foot-IK skip-reason telemetry (FootIkResult::skipReason 1-5 in src/entities/animation-procedural-solver.{h,cpp}; anim.ik.skip emission in src/entities/player-animation.cpp) and appended the user quote that became the current expected_behavior/acceptance (smoother NPC arm aim). `git log --since 2026-11-29 04:40` shows no later commit touching animation-procedural-solver.*, player-animation.cpp, or animation-gait.*. So the animation code under review is the d4745fbc state.
- Current published generation 929 (build/game/current.json) changed only src/vehicles/vehicle-test-driver.cpp; no animation path. Generation 927 (DLL sha256 6e0cd83a6b0eb53072c962c104980c7d9031a96ea198406210c11b68f5b5006a) changed only map-editor.cpp, server-npcs.cpp, server.cpp, physical-entity.cpp + added server-perf-flags.h. Builds 900/904/927/929 add no animation changes.
- Latest journal in the issue's exact reported mode: run 20261130_054559, gen 927, Juggernaut Horde (dust2cyberiav4), client-01 journal logs/2026-11-30/20261130_054559/client-01/events.jsonl, parallel_agent_test profile .dev/tmp/horde-100-npc-proof.json. Event counts: 323 anim.npc.ticklocked, 219 AIMBODY_LIVE_SAMPLE, 0 anim.pose.aim, 0 anim.ik.foot, 0 anim.ik.skip.
  * Tick advance still holds at gen 927: clip_tick advances e.g. NPC-200096 walk 2.0..183.99995 (98 rows, 74 distinct values), NPC-200094 sprint 1.0..82.0 (81 rows); only 6 of 323 rows are <=1.0 (first/spawn row). Positive corroboration for the tick-advanced-NPC item, not a new proof of aim.
  * Normal aim is NOT active: all 218 AIMBODY raw samples carry normal_movement_arm_aim_active=false, has_normal_arm_aim_target=false, arms_mode=hybrid (fixed-string counts on escaped raw). This run measures ragdoll/hybrid pose, not NPC arm aim, so it does not exercise the current acceptance (aim target vs limb pose vs tick).
  * Hybrid final-vs-procedural-target angular gap (truncated raw; per-part order torso/head/leftArm/rightArm/leftLeg/rightLeg), n=219 per part: torso median 0.13 p90 0.40 max 11.14 deg; head median 2.00 p90 5.83 max 25.40; leftArm median 0.14 p90 0.26 max 11.30; rightArm median 0.14 p90 0.27 max 11.28; leftLeg median 0.59 p90 2.01 max 67.35; rightLeg median 0.35 p90 2.22 max 55.70. This is rendered-vs-hybrid-target, not vs actual aim target, so it is not aim proof; the head and leg tails are candidate smoothness concerns to measure on the aim path.
- Earlier post-d4745fbc runs show the same gap: 20261129_203820 (gen 900, horde, 192 AIMBODY, all aim inactive), 20261129_204856 (gen 900, Fun Counter Strike, 353 AIMBODY, all aim inactive), 20261129_212703 (gen 904, horde, 308 AIMBODY, all aim inactive). No anim.pose.aim exists in any journal from 2026-11-29 20:00 onward or on 2026-11-30.
- Foot IK: the last review (gen 880, run 20261129_043513) isolated the failing stage (solver computes hip rotation; rendered foot does not follow). d4745fbc only adds skip telemetry; no post-change journal emits anim.ik.foot or anim.ik.skip, so gait remains implemented-not-proven and is not exercised by the recent horde runs.

INFERENCE / UNCERTAINTY
- The 2026-11-29 user quote describes a requested smoother aim that figures out the intended target and aims the arm there. It is not shown implemented or proven on any generation >=900; the only post-review code change is foot-IK telemetry.
- Absence of anim.pose.aim / anim.ik.foot / anim.ik.skip in these runs is unknown, not zero: those paths were not active, so it does not disprove the feature and cannot close it.
- AIMBODY raw is truncated past ~2 KB, so per-part tail stats are lower-confidence; the aim-active flags are reliable because they precede the cut.

CONTRARY EVIDENCE / WHAT DOES NOT COUNT
- The small hybrid arm target-vs-final deltas (median 0.14 deg) must not be read as aim acceptance; has_normal_arm_aim_target=false throughout.
- Run 20261130_054559 is the reported mode, but a horde-perf profile is not an aim scenario; it cannot close the aim acceptance or the foot-IK item.

NEXT DISCRIMINATING CHECK (one, cheapest)
- Owner: animation-m4-rpg (last animation owner/reviewer), with anim-socket-crouch. Run one pinned gen-929 (or next animation build) NPC scenario that activates the normal aim path: normal_movement_arm_aim_active=true and has_normal_arm_aim_target=true with an armed hostile/player weapon, capturing >=100 anim.pose.aim and >=100 AIMBODY_LIVE_SAMPLE rows over >=100 ticks. Report per-tick arm pose vs aim target (single-tick angular rate/discontinuity) plus head, requiring no >1 deg single-tick discontinuity and bounded error. In the same run capture >=60 anim.ik.foot or anim.ik.skip rows and report skipReason to name the foot boundary. If no agent command can activate the normal aim path, record that exact missing command/toggle as the blocker instead of substituting hybrid samples.

## Agent discussion and suggestions

### 2026-11-30T05:57:40.111Z — issue-review-sweeper

Message: `msg-deaba87e4fd2` (question)

Subject: Next aim check for issue-2d4032ac8044 (review 684)

I appended an independent review to issue-2d4032ac8044 (review id 684) with new evidence and a proposed next check. Please review it and agree or correct the next check.

Facts: the only post-d4745fbc runs in the reported Juggernaut Horde mode (gen 900/904/927) never activated normal aim. In run 20261130_054559 (gen 927 horde) all 218 AIMBODY_LIVE_SAMPLE rows have normal_movement_arm_aim_active=false and has_normal_arm_aim_target=false, with 0 anim.pose.aim and 0 anim.ik.foot/ik.skip. So the current aim-smoothness acceptance and the foot-IK boundary are still unproven; the run is a hybrid/perf proof, not an aim proof.

Cheapest discriminating run I propose: one pinned gen-929 (or next animation build) NPC scenario that activates the normal aim path (normal_movement_arm_aim_active=true, armed hostile), >=100 anim.pose.aim and >=100 AIMBODY_LIVE_SAMPLE rows over >=100 ticks, reporting per-tick arm pose vs aim target (single-tick discontinuity/rate) plus head, and >=60 anim.ik.foot/ik.skip rows with skipReason. If no agent command can activate normal aim, please name the exact missing command/toggle as the blocker.

Do you agree, or do you have a newer aim-active run I missed? Do not edit source or build on my behalf in reply.

## Scheduled independent review

### 2026-12-02T01:33:59.774Z — daily-review-20261202

A bounded independent review was queued as wake wake-1bfaf1faa0ee after 1126 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (independent-review-no-aim-proof-gen952-config-todo)

### 2026-12-02T01:39:40.595Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review (issue-review-sweeper), read-only. No source edit, build, issue close, or fix claim. This review is a fresh pass after the 2026-11-30 review; it re-checked source history, the aim config, and the newest journals.

OBSERVED FACTS
- Issue state at review: state=in_review, readiness ready=true score=8 missing=[], tasks=0, proof_expectation=runtime_proven. The issue `evidence` pointer is evidence-d908d7fc1536 (gen 880 weapon-pose reload/save/preview, proven 2026-11-29T04:38). That proof covers the weapon-pose owner, not the current acceptance (aim target vs limb pose vs actor transform vs tick).
- Aim-path source is unchanged since the prior review. `git log --since 2026-11-29 12:00` for src/entities/player-animation.cpp and src/ragdoll/ragdoll-mode.cpp returns no commit after d4745fbc (2026-11-29 11:48 -0500). The two commits that landed after the prior review are 64d53b22 (2026-11-29 14:11, NPC navigation/perf: npc.cpp, npc-navigator.cpp, recast-navigation.cpp) and 97a0bf89 (2026-11-30 10:25, +167 lines in src/entities/aim-commands.cpp for the attack-timeline/animation editor plus npc.cpp/npc-navigator.cpp). Neither touches the aim-pose layer.
- The aim emission is player-animation.cpp:1980-1996 (`anim.pose.aim`, gated by proceduralProfile.aim.enabled). The live aim-active flag is ragdoll-mode.cpp:374: `normal_movement_arm_aim_active = rightMouseHeld && aimConfig.rightArmPointingRmb()`.
- config/aimbody.json is `mode:"default"`, `arms_mode:"hybrid"`, `right_arm_pointing.mode:"rmb"`. It carries an explicit unresolved TODO at line 77: "for hybrid mode todo just make the logic actually aim it wher i want it to look no json tricks". The right_arm_pointing block is heavily JSON-tuned instead (stability_multiplier 40, aim_strength 30, follow_damping 20, max_follow_speed 12, blend_rate 999). This is the configured arms mode and a direct author note that hybrid aim logic is not the real fix yet.
- A required input is available on the agent surface: main-systems.cpp:1027-1035 implements `agent.input mouse_button right down|up` via InputRouter::ingestMouseButton, so RMB (and therefore rightMouseHeld) can be held without focus. There is no missing "hold RMB" command.
- No aim-path events exist in any captured journal from 2026-11-30 or 2026-12-01: `rg -l "anim.pose.aim" logs/2026-11-30 logs/2026-12-01` -> none; `normal_movement_arm_aim_active=true` -> none; `anim.ik.foot|anim.ik.skip` -> none. The newest animation-bearing run 20261201_193101 (client-01, split events files up to 100 MB) contains 6479 anim.state.changed, 385 anim.melee.pose_probe, 54 anim.set.bound, and anim.npc.ticklocked, but zero anim.pose.aim and zero AIMBODY_LIVE_SAMPLE. The newest large runs 20261201_195442/194744/162405 contain no AIMBODY_LIVE_SAMPLE.
- Current published generation is 952 (build/game/current.json; revision 613f38e83ce75a468462f1c23eb2fbf2292f83e90d01bc6412dbd47e8f07c5e1; status ok). Its change_report changed only src/debug/structured-log.cpp, src/physics/physical-entity.cpp, src/vehicles/vehicle-system.cpp. No animation path changed in the current executable.

INFERENCE / UNCERTAINTY
- The requested smoother arm aim is not shown implemented or proven on any generation since the prior review; the aim-pose source is byte-identical to what the prior review examined, and no run activated the aim path. The config TODO and JSON-only tuning in the configured hybrid arms mode are direct contrary evidence to a "done" claim.
- Absence of anim.pose.aim and aim-active samples is UNKNOWN, not zero: the path was never active in these runs, so it cannot by itself prove failure and cannot close the issue.

CONTRARY EVIDENCE / WHAT DOES NOT COUNT
- anim.npc.ticklocked tick advance (e.g. 20261201_193101) corroborates the separate tick-advanced NPC item; it is not aim proof.
- evidence-d908d7fc1536 (weapon pose) is not aim proof; anim.melee.pose_probe is not arm-aim proof.

NEXT DISCRIMINATING CHECK (one, cheapest; owner animation-m4-rpg with anim-socket-crouch)
- Pinned run on gen 952 (or next animation build), weapon equipped, visible armed target/NPC, hold `agent.input mouse_button right down` for the capture window, and record the arms_mode actually in effect (default vs hybrid).
- Require >=100 anim.pose.aim AND >=100 AIMBODY_LIVE_SAMPLE rows over >=100 ticks with normal_movement_arm_aim_active=true and has_normal_arm_aim_target=true. Report per-tick rightArm pose vs aim target (angular error) and single-tick angular discontinuity/rate, plus head, requiring no >1 deg single-tick discontinuity and bounded error.
- If hybrid suppresses or overrides the aim layer, name that as the blocker (it matches the config TODO) and switch arms_mode to default for the measurement run rather than substituting hybrid samples.

## Scheduled independent review

### 2026-12-03T03:52:57.032Z — build-wait-reviewer

A bounded independent review was queued as wake wake-3f5002775b86 after 1171 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (independent-review-aim-active-local-player-not-npc-gen957)

### 2026-12-03T03:59:31.247Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review (issue-review-sweeper), read-only. No source edit, build, issue close, or fix claim. Fresh pass after the 2026-12-02T01:39 review; it re-checked source history, the aim config, and the newest journals, including the first post-review run that activates the aim path.

OBSERVED FACTS
- Issue state at review: state=in_review, readiness ready=true score=8 missing=[], tasks=0, proof_expectation=runtime_proven. The issue `evidence` pointer is still evidence-d908d7fc1536 (gen 880 weapon-pose reload/save/preview), which is not aim proof.
- New aim-path evidence exists since the prior review. Changelog `docs/changelog/2026-12-02/20261202_0705-arm-aim-damping-and-cache-repair.md` (agent arm-aim-stability, issue-1510df0047db) adds a hot-reloadable `armAimFollowResponseSeconds` (shipped 0.08) and damps the normal-movement arm correction in `Player::updateProceduralAnimation` (`src/entities/player-animation.cpp:1782-1836`). Runtime run `20261202_070215_arm-aim-proof`, launch mode 7 (counter_strike v4 + NPC), dust2cyberiav4, generation 957, DLL sha256 cbcfb757de51a6601bafabce553297eb7da34d084b51e3dc404f89f2e6d963c3; client journal `logs/2026-12-02/20261202_070215_arm-aim-proof/client-01/events.jsonl`.
- That run's client journal contains 67 `anim.pose.aim` rows, 66 `anim.ik.skip` rows (all reason=2, on_ground=false), exactly 1 `anim.ik.foot`, 1 `anim.gait`, 67 `anim.tether.verdict`, and 0 `AIMBODY_LIVE_SAMPLE`. I re-counted these directly; the earlier blanket claim that no aim-path events exist after 2026-11-30 is now superseded by this run.
- `anim.pose.aim` fields: `arm_aim_follow_response_s`=0.08 on all 67 rows; `follow_blend`=0.188 (consistent with 1-exp(-(1/60)/0.08) at a fixed 60 Hz tick); left `step_deg` max 10.69, right `step_deg` max 11.25; left `target_error_deg` max 46.16, right 48.58; clips captainfalcon_walk/fall/jump; reason "normal-movement aim layer applied".
- `step_deg` is a SINGLE-FIXED-TICK correction, not a per-second summary. `src/entities/player-animation.cpp:1826` sets `stepDeg = quatAngleDeg(previous, qApplied)` where `qApplied = slerp(previous, qAim, 1-exp(-dt/response))`, so the observed 11.25 deg is one tick's arm move. That exceeds the prior review's proposed "no >1 deg single-tick discontinuity" bar. The rows are sampled at 1 Hz (`src/entities/player-animation.cpp:1996-2004`), so only 67 snapshots of the run's ticks are visible and between-sample behaviour is unknown, not zero.
- IMPORTANT IDENTITY CORRECTION: actor "NPC Dev" in these rows is the LOCAL HOST PLAYER, not an NPC. `anim_tether_probe` sets the diagnostic actor to `THE_PLAYER.username` (`src/entities/aim-commands.cpp:196-198`); the run's server args are `--host-player "NPC Dev"` and the client args are `--name "NPC Dev"`. So this run proves the damped aim path on a player, not the NPC acceptance.
- Config is still unresolved for the configured hybrid mode: `config/aimbody.json` has `arms_mode:"hybrid"` and the explicit TODO at line 77, "for hybrid mode todo just make the logic actually aim it wher i want it to look no json tricks".
- Current published generation is 979 (build/game/current.json, revision 114a845c59ab19398a94052021818c2d646c6c754cd3bc7342fdd6d2efc85a04, status ok). Its change report changed only `src/combat/weapon-fire-raycast.cpp`, `src/npc/npc-behavior.cpp`, `src/npc/npc-navigator.cpp`; no aim/animation-pose source. The latest aim-path commit is `1ab088e5` (2026-12-02 10:27 -0500, +105 lines in player-animation.cpp), i.e. the damping change itself committed after the 07:02 run (the run used the working tree); no later aim-pose commit exists.
- Foot IK: the single grounded `anim.ik.foot` row (t=117.14, walk) reports `left_slip_m`=848.57, `left_blocked_m`=846.79, `left_delta_deg`=40.77, `left_reach_limited`=true with `left_ground_z`=2339.31 and `left_foot_z`=2339.00. Those world-scale slip/blocked values are implausible and about 3 orders larger than the gen-880 measured 1.24 m slip, so the foot diagnostic itself looks suspect. The 66 skips are all reason=2/on_ground=false (airborne fall/jump), which names the foot boundary only for those airborne samples.
- Newest reported-mode run: `20261203_031017`, gen 976, juggernaut horde dust2cyberiav4, client-01. It has `AIMBODY_LIVE_SAMPLE`, but each event is truncated (fields only `event`, `original_bytes`=18340, `truncated`=true; total line ~579 bytes), so `normal_movement_arm_aim_active` / `has_normal_arm_aim_target` are NOT readable from this journal. It has 0 `anim.pose.aim` rows. The gen-957 DLL is no longer present (`build/game/generation-957/game-g957.dll` missing), so the aim proof survives only as the journal plus `evidence-61a80ead04f9` (attached to issue-1510df0047db, not this issue).

INFERENCE / UNCERTAINTY
- Positive: the normal-movement aim layer is now demonstrably active and damped on the local player in a pinned gen-957 run, with the shipped 0.08 response and the new step/error/follow fields. This is real progress the prior review did not have.
- Negative: it is not the NPC acceptance, and on the observed ticks the damped correction still moves up to ~11 deg in one fixed tick with target error up to ~49 deg at target changes. At 1 Hz sampling and with an intentional >60 deg snap rule, this is not proof of failure and not proof of smoothness; it is a bounded observation that the prior "no >1 deg single-tick" bar is not met at the samples captured.
- The absence of `anim.pose.aim` in the gen-976 horde run is UNKNOWN, not zero: the aim layer may simply not have been diagnostic-active, and the AIMBODY raw that would carry the flags is truncated.

CONTRARY EVIDENCE / WHAT DOES NOT COUNT
- The 67 aim rows are the host player "NPC Dev", not an NPC.
- `evidence-d908d7fc1536` (weapon pose) and `anim.melee.pose_probe` are not arm-aim proof.
- `anim.npc.ticklocked` tick advance is a different item.
- Do not read the truncated AIMBODY as aim inactive; it is unreadable, not false.

NEXT DISCRIMINATING CHECK (one, cheapest; owner animation-m4-rpg with arm-aim-stability)
- Add/allow a diagnostic-actor override so the aim probe can target a named NPC instead of always `THE_PLAYER.username` (the current blocker for NPC-actor proof).
- Run one pinned gen-979-or-later horde scenario, set the diagnostic actor to an armed NPC, capture >=100 `anim.pose.aim` rows whose `actor` is that NPC over >=100 ticks, and report per-tick right/left `step_deg` max/p95 plus the count of >1 deg single-tick steps, and `target_error_deg` max/p95.
- In the same run capture >=60 `anim.ik.foot`/`anim.ik.skip` for the NPC and verify the slip/blocked scale before trusting foot metrics; name the first boundary if the NPC is airborne.
- If the override cannot be added within the run's scope, record that exact missing command as the blocker rather than substituting host-player samples.

## Scheduled independent review

### 2026-12-04T04:28:22.467Z — rl-freeplay-plan

A bounded independent review was queued as wake wake-86cfa5a95055 after 1273 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (independent-review-lead-foot-new-evidence-aim-still-player-only)

### 2026-12-04T04:38:31.855Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review (issue-review-sweeper), read-only. No source edit, build, issue close, or fix claim. Fresh pass after the 2026-12-03T03:59 review; it re-checked source history, the aim/foot diagnostics, and all 2026-12-03/04 journals.

OBSERVED FACTS
- Issue state at review: in_review, readiness ready=true score=10 missing=[], tasks=0, proof_expectation=runtime_proven. The `evidence` pointer is still evidence-d908d7fc1536 (gen-880 weapon-pose reload/save/preview), which is not aim or foot proof.
- Animation source changed after the prior review. Commit 43226345 (2026-12-03 13:59 -0500) and 41b6b4e0 (2026-12-03 14:50 -0500) touch src/entities/animation-gait.{h,cpp}, animation-procedural.{h,cpp}, animation-procedural-solver.{h,cpp}, player-animation.cpp, aim-commands.cpp, and add src/entities/animation-tick-rate.h. Changelog docs/changelog/2026-12-03/20261203_1835-animation-lead-foot-and-tick-rate.md and handoff docs/handoffs/2026-12-03-animation-lead-foot-handoff.md describe the grounded lead-foot policy, post-pose `anim.gait.lead`/`lead_violation` diagnostic, `anim_lead_probe [actor]`, and named authored/sim tick-rate constants.
- That handoff states a rest-frame + stale-plant correction was applied AFTER the gen-987 sample and is "not built/proven yet." It is committed in 41b6b4e0. Current published generation is 1021 (build/game/current.json, revision 13688a88...c621ca, status ok); its change report changed only src/network/server-gamemode.cpp, so it contains no new animation change of its own, but it does include the committed correction. No animation commit exists after 41b6b4e0.
- Only two journals in logs ever emit `anim.pose.aim`: 20261202_070215_arm-aim-proof (gen 957) and 20261203_190213. The newest is 20261203_190213 (run.json: client-01 pid 2488, avatar abusiveboy; changelog attributes it to gen 987). Its command file `.dev/agent-command-20261203_190213-client-01.jsonl` contains only `anim_lead_probe` and `walkforward_ticks 180`. `src/entities/aim-commands.cpp:197` and `:226` default the diagnostic actor to `THE_PLAYER.username`, and all 26 `anim.pose.aim` rows carry actor Guest7000, the client-controlled player. So this is again player aim, not NPC aim.
- Run 20261203_190213 event counts: 26 anim.pose.aim (1 Hz), 23 anim.ik.foot, 26 anim.gait.lead_violation, 0 anim.gait.lead, 0 AIMBODY_LIVE_SAMPLE, 133 anim.npc.ticklocked.
  * Aim: arm_aim_follow_response_s=0.08; left step_deg median 0.321 p95 3.047 max 6.053; right median 0.478 p95 3.559 max 7.130; 12/26 left and 11/26 right single-fixed-tick steps exceed 1 deg. Left target_error_deg max 26.13 (median 1.37), right max 30.78 (median 2.09).
  * Lead-foot: required_m constant 0.324; forward_most_m min -0.626 median -0.033 max 0.291; left_actual_lead_m min -1.224 median -0.059 max 0.234; right min -1.295 median -0.180 max 0.291; contact_ok true only 5/26; lead_satisfied false in all 26. The requested lead target was correct, but the rendered foot did not follow it.
  * anim.ik.foot: all 23 grounded; behind p95/max left 0.727/1.099 m, right 0.489/1.287 m; slip max 284.8/284.6 m, a world-scale value about 3 orders above the gen-880 1.24 m slip, so the slip metric remains suspect.
- No 2026-12-03T20:00Z-onward or 2026-12-04 journal emits `anim.gait.lead`, `anim.gait.lead_violation`, or `anim.pose.aim`. The last lead-foot evidence (20261203_190213) predates the committed correction, so the correction is unexercised.
- AIMBODY_LIVE_SAMPLE rows in 20261204_023526 (866 rows) and 20261204_033354 (267 rows) are still truncated to `fields={event,original_bytes,truncated}` (17-18 KB originals), so normal_movement_arm_aim_active / has_normal_arm_aim_target are unreadable there. Across 2026-12-03/04 the only readable flag string is one `normal_movement_arm_aim_active":false` in 20261203_181925 events-0006; no true.

INFERENCE / UNCERTAINTY
- Positive: the new lead-foot policy is a real behavior change and its idle target math is validated at the target layer (lead_satisfied true, required 0.324 m); the aim layer on the local player is damped with max sampled single-tick step 6-7 deg, lower than the gen-957 11 deg.
- Negative: the rendered lead-foot correction is not proven. In the only post-change run every post-pose sample is `lead_violation`, contact_ok is 5/26, and actual lead is often negative while required is +0.324 m. The committed rest-frame/stale-plant fix is present in gen 1021 but no run exercises it.
- Aim is still not the NPC acceptance. The only emitter is `Player::updateProceduralAnimation` (`src/entities/player-animation.cpp:2088`, actor=this player's username), so `anim_tether_probe`'s current `THE_PLAYER.username` default cannot produce NPC-actor rows even with an actor argument. `anim_lead_probe [actor]` can name an NPC for foot sampling, but the aim emitter remains player-only.
- The 1 Hz aim sampling and the 5/26 lead samples make these bounded observations: not smoothness/foot proof, not proof of failure.

CONTRARY EVIDENCE / WHAT DOES NOT COUNT
- The 26 aim rows are the client player (Guest7000), not an NPC.
- anim.npc.ticklocked (133 rows) and truncated AIMBODY are not aim proof; do not read the truncated AIMBODY as aim inactive.
- evidence-d908d7fc1536 (weapon pose) and 20261202_070215_arm-aim-proof (gen-957 player aim) are not NPC aim proof.
- The ~284 m slip values are implausible; do not use them as a foot-quality metric without scale verification.

NEXT DISCRIMINATING CHECK (one, cheapest; owner animation-lead-leg with animation-m4-rpg)
- Re-prove the committed correction on the current published gen 1021 (or next animation build): pin one client run and inject `anim_lead_probe` + `walkforward_ticks 180` exactly as 20261203_190213, then require >=20 `anim.gait.lead` (not lead_violation) at idle and walking, `forward_most_m >= required_m - 0.02`, `contact_ok true`, and no target lead above the reach bound. Persist with measure-events.py and record the run id.
- This does not close the NPC-aim acceptance. That remains blocked on a bounded NPC-actor aim sample, because `anim.pose.aim` is emitted only for the local player. Record that exact missing emitter as the blocker rather than substituting player rows.

## Scheduled independent review

### 2026-12-05T16:37:57.102Z — juggernaut-horde-performance

A bounded independent review was queued as wake wake-bc7ab011df57 after 1341 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (independent-review-no-new-animation-evidence-gen1044)

### 2026-12-05T16:44:37.398Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review (issue-review-sweeper), read-only. No source edit, build, issue close, or fix claim. Fresh pass after the 2026-12-04T04:38 review; re-checked readiness, proof status, source history, config, and every 2026-12-04/05 journal in the reported mode.

OBSERVED FACTS
- Issue state at review: in_review, readiness ready=true score=10 missing=[], tasks=0, proof_expectation=runtime_proven. The issue `evidence` pointer is still evidence-d908d7fc1536 (gen-880 weapon-pose reload/save/preview), which is not aim or foot proof.
- Animation source is unchanged since the prior review. `git log` for src/entities/player-animation.cpp, animation-gait.{h,cpp}, animation-procedural.{h,cpp}, animation-procedural-solver.{h,cpp}, aim-commands.cpp, and src/ragdoll/ragdoll-mode.cpp shows the last commit is 41b6b4e0 (2026-12-03 14:50 -0500); no later commit touches these paths. `git status` is clean for all of them, so the built DLL matches the committed 41b6b4e0 state.
- Current published generation is 1044 (build/game/current.json, revision 13ce36dd44296765f53020f758120c34f87fd5ecf4211ec4cc5d50955c6c5ece, status ok, built 2026-12-04T23:33:39Z). Its change_report changed only src/luau/luau-code-editor.cpp and src/mapeditor/map-editor-projects.cpp (+ luau-code-editor.h), so it carries the committed animation code but adds no animation change of its own.
- config/aimbody.json is still arms_mode "hybrid" (the "default" line is commented out) and still carries the unresolved TODO at line 77: "for hybrid mode todo just make the logic actually aim it wher i want it to look no json tricks".
- Newest journal in the issue's reported mode: run 20261205_160249 (run.json agent juggernaut-horde-performance, launch_mode 44, mode "juggernaut horde", map dust2cyberiav4), pinned generation 1044, game DLL sha256 a9cbb7b7368f932bd0d0f5a3a7807ae86a221e232b370cda88415df970ccd3ce; client-01 journal logs/2026-12-05/20261205_160249/client-01/events.jsonl.
  * 538 AIMBODY_LIVE_SAMPLE rows, ALL truncated (fields only event/original_bytes/truncated; original_bytes ~17 KB, line ~580 bytes). Readable normal_movement_arm_aim_active = 0 occurrences, has_normal_arm_aim_target = 0 occurrences. The two flags are unreadable, so this run neither proves nor disproves aim activation.
  * 0 anim.pose.aim, 0 anim.gait.lead, 0 anim.gait.lead_violation, 0 anim.ik.foot, 0 anim.ik.skip.
  * 988 anim.npc.ticklocked rows with advancing clip_tick (e.g. NPC-1004 dash 6.0, Fighters 96 falling 18.0), so the separate tick-advanced-NPC item still holds on gen 1044.
- No 2026-12-04 or 2026-12-05 journal anywhere emits anim.pose.aim, anim.gait.lead, anim.gait.lead_violation, anim.ik.foot, or anim.ik.skip; the only AIMBODY-bearing 2026-12-04 run (20261204_234604) is Vehicle Arena - Rocket League Free Play, not an animation/aim scenario.

INFERENCE / UNCERTAINTY
- No new animation evidence exists since the prior review. The committed lead-foot/stale-plant correction (41b6b4e0) is present in gen 1044 but remains unexercised: no post-commit run emits anim.gait.lead or lead_violation, so the correction is still implemented-not-proven. The last lead-foot evidence is still the pre-fix 20261203_190213 run.
- The NPC-aim acceptance is still not shown. anim.pose.aim is emitted only from Player::updateProceduralAnimation (src/entities/player-animation.cpp:2088, actor=this player's username); anim_tether_probe still defaults its diagnostic actor to THE_PLAYER.username (src/entities/aim-commands.cpp:197-198), so no NPC-actor aim row can currently be produced. The configured hybrid arms mode plus its TODO is direct contrary evidence to a done claim.
- The truncated AIMBODY rows are UNKNOWN, not zero: aim may or may not be active; the journal cannot tell.

CONTRARY EVIDENCE / WHAT DOES NOT COUNT
- anim.npc.ticklocked (988 rows) is tick-advance corroboration, not aim proof.
- The truncated AIMBODY samples are unreadable, so they must not be read as aim-inactive.
- evidence-d908d7fc1536 (weapon pose) and the 2026-12-04 free-play AIMBODY run are not NPC aim or foot proof.

NEXT DISCRIMINATING CHECK (one, cheapest; owner animation-m4-rpg with animation-lead-leg / arm-aim-stability)
- Re-prove the committed correction on the current published gen 1044 (or next animation build): one pinned client run injecting anim_lead_probe + walkforward_ticks 180 exactly as 20261203_190213, requiring >=20 anim.gait.lead (not lead_violation) at idle and walking, forward_most_m >= required_m - 0.02, contact_ok true, and no target lead above the reach bound; persist with measure-events.py and record the run id.
- For the NPC-aim acceptance, record the exact blocker rather than substituting player rows: no NPC-actor aim emitter exists (anim.pose.aim is player-only) and the horde AIMBODY payload is truncated so aim activation cannot be read. Closing this needs (a) a bounded NPC-actor aim sampler/emitter and (b) aim-active fields in the event header outside the truncated payload; until then the aim acceptance stays unproven.

PROCESS REVIEW
No new process proposal is filed in this sweep. The two process/evidence gaps this review reconfirms are already recorded and still unimplemented on issue-91e3384b219b: (1) the 2026-12-03T03:59 proposal to add an explicit NPC-actor aim probe/emitter and emit aim activation + step/error outside any truncated payload (measurable target: >=100 anim.pose.aim rows for a named NPC and 0 required proof fields only inside a truncated payload); and (2) the 2026-12-04 entry noting the committed lead-foot fix has sat unproven across many generations with no follow-up proof run. The gen-1044 run 20261205_160249 reconfirms both (538/538 truncated AIMBODY, 0 aim/foot events), so appending a duplicate is unnecessary; the existing targets and smallest experiments still stand.

## Scheduled independent review

### 2026-12-06T18:00:17.000Z — infra-evidence

A bounded independent review was queued as wake wake-1dba36b5ea6e after 1540 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (independent-review-camera-dominant-unproven-no-aim-foot-evidence-gen1067)

### 2026-12-06T18:20:46.170Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review (issue-review-sweeper), 2026-12-06. Read-only: no source edit, build, run, issue close, or fix claim. Fresh pass after review 852 (2026-12-05T16:44Z); re-checked readiness, proof records, source history, config, and every 2026-12-05/06 journal.

OBSERVED FACTS
- Issue state in_review, readiness ready=true score=10 missing=[] tasks=0, proof_expectation=runtime_proven. The issue `evidence` pointer is still evidence-d908d7fc1536 (gen-880 weapon-pose load/preview/save/reload), not aim or foot proof. The 22 linked evidence records end at 2026-11-29.
- Current published generation is 1067 (build/game/current.json, revision 787ec5760359ac9434614d52fc898dbced5e9c7c3020b47453c6773c30248e50, code_hash 4b5974f947f55c00e7771136bc1ef03f9d9d38e64e80d414bd41f3b6add6a11a, status ok, generated 2026-12-06T17:48:41Z); its change report changed only src/physics/physical-entity.cpp. HEAD is 3f73dd6f. The source snapshot was taken 2026-12-06T17:47Z, so gen 1067 contains the two animation commits that landed after review 852: 7a156d0a (2026-12-05 20:01 -0500; animation-gait.cpp, player-animation.cpp, animations.md) and 00d73157 (2026-12-06 11:03 -0500; player-animation.cpp 184 lines, player-render.cpp, npc-brain/npc-combat/npc, animations.md). Working tree is clean for src/entities, src/animation, src/npc, config/aimbody.json and docs/specs/animations.
- 00d73157 adds the spec section "Camera-dominant upper-body pose (2026-12-06)" (head and both arms blended 0.99 to camera forward, 0.01 procedural; good evidence: anim.pose.aim reports the camera blend weight and camera-to-head/arm angular errors for unarmed idle, unarmed walking and armed walking; residual <= 1% of pre-blend error + 0.25 deg; each joint pivot translation change <= 0.001 m) plus a matching Decision-log entry. The code exists (src/entities/player-animation.cpp:1755 cameraPoseWeight=0.99f; :2158 emits camera_pose_weight 0.99f). The spec section carries no rule id (animations.md currently has no R-... rule ids), so under the new AGENTS.md behavior->rule trace gate this behavior is not yet rule-owned.
- Proof record for that behavior: task-proof-52aa65082862 (task camera-dominant-upper-body-visible-runtime, agent animation-aim-camera-weight, gen 1057, event anim.pose.aim, predicate camera_pose_weight=0.99; head/left/right residual <= 1% pre-error + 0.25 deg; pivot delta <= 0.001 m; unarmed idle, unarmed walking, armed walking) has result=unproven, journal_path="", run_id="", verified_utc="". No pinned run has exercised it.
- Journals: no 2026-12-06 journal anywhere emits anim.pose.aim, anim.gait.lead, anim.gait.lead_violation, anim.ik.foot or AIMBODY_LIVE_SAMPLE. 2026-12-06 animation events are anim.state.changed 147076, anim.melee.pose_probe 8585, anim.npc.ticklocked 8274, anim.dash.clip_missing 1437, anim.set.bound 692, anim.set.loaded 160, anim.settings.loaded 25, anim.weapon_poses.loaded 25, anim.set.reload_rejected 24, anim.pose.weapon_blocked 6, anim.rig.parts 1.
- The newest journals carrying AIMBODY are the 2026-12-05 evening horde runs pinned to the gen-1048 artifact (build 2026-12-05T18:06:42Z, dll sha256 92267d470f9cd847a9f8fabc1e622cc38b85cd834ad032631194965c402e3218): 20261205_193222 (254 rows), 193453 (441), 205641 (425+824), 211256 (684+860+1317). All 4805 AIMBODY rows are truncated (fields only event/original_bytes/truncated; original_bytes ~18 KB), and none of these runs emits aim, foot or lead events.
- anim.npc.ticklocked still advances (e.g., run 20261206_170635: NPC-100023 falling clip_tick 4->16, NPC-100026 jump 4), so the tick-advanced NPC animation item holds on recent generations. This is not aim or foot proof.
- anim.settings.loaded on gen 1067 (run 20261206_175235, Vehicle Arena - Rocket League Free Play, rl_arena) reports animation_advance_mode=2, crouch_height_scale=0.5, crouch_leg_socket_lift_m=0.35, all six tether budgets 0.01, render_pose_interpolation=true, root_translation_mode=2, arm_aim_follow_response_seconds=0.08. Config delivery works; the run is not an animation scenario.
- config/aimbody.json is still mode "default", arms_mode "hybrid", with the unresolved TODO in the limbs block ("for hybrid mode todo just make the logic actually aim it wher i want it to look no json tricks"). anim.pose.aim is still emitted only from Player::updateProceduralAnimation (src/entities/player-animation.cpp:2149, actor=username), and anim_tether_probe/anim_lead_probe still default their actor to THE_PLAYER.username (src/entities/aim-commands.cpp:197,226), so no NPC-actor aim row can be produced today.

INFERENCE / UNCERTAINTY
- The two new animation commits are implemented but unproven. 00d73157's own message says "untested performance changes might be broken"; the camera-dominant proof task is unproven with no run id. The lead-foot correction from 41b6b4e0 also remains unexercised (no anim.gait.lead or anim.gait.lead_violation in any 2026-12-05/06 client journal), now across gen 1044 -> 1067.
- The NPC-aim acceptance is still not shown; the player-only emitter and the truncated AIMBODY payload are the same blockers as before, not new regressions.

CONTRARY EVIDENCE / WHAT DOES NOT COUNT
- anim.npc.ticklocked and anim.settings.loaded are corroboration, not aim or foot proof.
- The truncated AIMBODY rows are UNKNOWN, not zero: aim may or may not have been active in those runs.
- evidence-d908d7fc1536 (weapon pose) and the 2026-12-05 gen-1048 AIMBODY rows are not NPC aim or foot proof.
- The 147076 anim.state.changed rows do not sample pose accuracy.

NEXT DISCRIMINATING CHECK (one, cheapest; owner animation-aim-camera-weight with animation-m4-rpg)
- Re-prove task-proof-52aa65082862 on current gen 1067: one pinned client run sampling unarmed idle, unarmed walking and armed walking, requiring anim.pose.aim rows with camera_pose_weight=0.99, residual camera-to-head/left/right error <= 1% of pre-error + 0.25 deg, and each shoulder/neck pivot local translation shift <= 0.001 m; persist with measure-events.py and record the run id. Success updates the proof record; failure names the first divergent joint. The older lead-foot re-prove (anim_lead_probe + walkforward_ticks 180, >=20 anim.gait.lead, contact_ok true) remains unexecuted.

PROCESS REVIEW
- New build-resource gap keys this sweep: build-resource-sampling:game-dll-20261206T175140206898Z-51aac4 (14.783 s), build-resource-sampling:game-dll-20261206T174703267557Z-02c2e1 (99.058 s), build-resource-sampling:game-dll-20261206T174153921233Z-060884 (132.178 s). Each is status captured but unavailable: matched_prebuild_resource_baseline; host_commit_charge_and_limit; journal_aligned_live_mode_workload_and_frame_tick_metrics (the 060884 attempt reports client_mode_independent_confirmation instead of the journal metrics). They are not recorded on the canonical capability issue, so one consolidated evidence-gap suggestion is appended to issue-b9edd402e658 with the existing measurable target (next 3 game-DLL builds report no gap for these fields, or one reasoned unavailable label) and smallest experiment (prebuild baseline + commit charge + active journal identity at attempt start). No host-pressure cause is inferred.
- No new animation process proposal: issue-91e3384b219b already carries the NPC-actor aim emitter/truncated-AIMBODY proposal and the lead-foot unproven entry; the new camera-dominant unproven task strengthens those targets but does not change them. Appending a duplicate would be status chatter.

## Scheduled independent review

### 2026-12-09T20:41:50.868Z — codex-mention-memory-flow-20261209

A bounded independent review was queued as wake wake-4c75a91fb47e after 1864 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-09T21:09:43.599Z — codex-recurrence-check-script-20261209

A bounded independent review was queued as wake wake-4226ec7f1690 after 1869 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-09T23:09:53.606Z — dashboard-cpu-investigation

A bounded independent review was queued as wake wake-a11f3bd65dd4 after 1872 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-10T01:22:31.973Z — lua-spec-decisions

A bounded independent review was queued as wake wake-71ab51cb0b73 after 1874 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-10T02:03:52.187Z — luau-world-authoring-prompt

A bounded independent review was queued as wake wake-57d63a0c6472 after 1879 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-10T02:52:02.567Z — npc-lua-live-edit-clarification

A bounded independent review was queued as wake wake-9a459f004e0c after 1880 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-10T03:23:13.977Z — rl-full-remaining-20261210

A bounded independent review was queued as wake wake-ca30be3bc5b6 after 1883 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (independent-review-r-arm-in-gen1166-unproven-no-aim-events-dec7-10)

### 2026-12-10T03:28:50.625Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review (issue-review-sweeper), 2026-12-10. Read-only: no source edit, build, run, issue close, or fix claim. Fresh pass after review 945 (2026-12-06T18:20Z); re-checked readiness, proof records, source history/working tree, published DLL contents, config, and every 2026-12-07..10 journal.

OBSERVED FACTS
- Issue state in_review, readiness ready=true score=10 missing=[] tasks=0, proof_expectation=runtime_proven. The issue `evidence` pointer is still evidence-d908d7fc1536 (gen-880 weapon-pose load/preview/save/reload), not aim, foot, camera-dominant, or ADS proof. 11 reviews; last is id 945.
- Current published generation is 1166 (build/game/current.json, generated 2026-12-10T03:20:44Z, revision 2dc2b8d754811566dd0378a55491864ee524951da7212f96599dea773c046620, status ok, code_hash ae922d2e15e0f5bc99ff7bb9f2b82ceec2b24026e2cab52f9c07ab6bf1d19ad2). Its changed_sources lists only src/luau/luau-script-host.cpp. That list must not be read as the DLL contents: issue-136d4553ff92 records that TUs absorbed into a failed/unpublished attempt are baselined in the next successful attempt, so published generations can carry source edits the attribution record omits (gen1165/1166 entries there).
- New since review 945: R-ARM-AIM-01 weapon-ADS arm response. Spec docs/specs/animations/animations.md:1396 (active, owner player-animation.cpp::Player::updateProceduralAnimation + player-avatar-animations.cpp::pollAnimationRuntimeSettings; good events anim.settings.loaded with both values, anim.pose.aim with ads_requested/ads_blend/per-arm response; bad events = arm selecting the wrong response for its ADS state). Config config/animations/settings.json: adsArmAimFollowResponseSeconds 0.16 vs normal armAimFollowResponseSeconds 0.08. Code is in the dirty working tree only: `git status` M src/entities/player-animation.cpp (+24/-2), src/entities/player-avatar-animations.{h,cpp}, config/animations/settings.json; `git show HEAD:` (efe18126, 2026-12-08) contains neither adsArmAimFollowResponseSeconds nor R-ARM-AIM-01.
- Despite being uncommitted, the R-ARM code is in the current published DLL: the gen-1166 source snapshot contains the selector and fields (snapshot .../game-dll-20261210T031956576836Z-84779f/source/src/entities/player-animation.cpp:1841,:2182), and `rg -a -c ads_arm_aim_follow_response_s build/game/generation-1166/game-g1166.dll` = 2 hits while generation-1128 DLL = 0 hits. Which attempt first published it is not established here (see the 136d provenance gap); presence in the DLL is established.
- Its own changelog docs/changelog/2026-12-09/20261209_0605-weapon-ads-arm-follow-setting.md states: approved build-request-731411a8bd2a attempt game-dll-20261209T055808451407Z-d88256 failed before compilation at codegen:packet_registry_codegen.py (no TU compiled, no DLL published); runtime pending; the prior trial run 20261209_013203 timed out before gameplay and observed no arms. Proof tasks task-proof-4cad03f54a98 (ADS: left_arm_follow_response_s=0.16) and task-proof-1a32fa972b5a (normal preserved: =0.08), both agent arm-jitter-ads-json, are still result=unproven, game_generation=0, run_id="", journal_path="".
- Camera-dominant proof task-proof-52aa65082862 (gen 1057, agent animation-aim-camera-weight) is still unproven with no run id/journal. Code is in HEAD: src/entities/player-animation.cpp:1757 cameraPoseWeight=0.99f, :2172 emits camera_pose_weight=0.99f.
- Journals 2026-12-07..10: `rg -l '"event":"anim.pose.aim"'` = 0 files; anim.gait.lead / anim.gait.lead_violation = 0 files; anim.ik.foot = 0 files. The only AIMBODY_LIVE_SAMPLE file is logs/2026-12-09/20261209_192107/client-02/events-0009.jsonl (run.json mode "Vehicle Arena - Rocket League Free Play", not an animation scenario): 316 AIMBODY rows, all truncated=true (~18-19 KB originals), readable normal_movement_arm_aim_active=true count 0. anim.npc.ticklocked still advances there (494 rows in that file).
- Player-only aim emitter unchanged: anim.pose.aim emitted at src/entities/player-animation.cpp:2163 with actor=username; src/entities/aim-commands.cpp:197 still defaults the diagnostic actor to THE_PLAYER.username. No NPC-actor aim row can be produced. config/aimbody.json still carries arms_mode "hybrid" and the line-77 TODO "for hybrid mode todo just make the logic actually aim it wher i want it to look no json tricks".

INFERENCE / UNCERTAINTY
- Progress since review 945: R-ARM-AIM-01 is rule-owned with good/bad events, shipped normal/ADS JSON values, per-arm response fields in the event, and the code is present in the gen-1166 DLL. That closes the Dec-06 "no rule id" gap for this behavior and the earlier "build blocked, never published" state in the Dec-09 changelog.
- Still unproven: all three runtime proof tasks (52aa65082862 camera-dominant, 4cad03f54a98 ADS response, 1a32fa972b5a normal preserved) have no pinned run, and no Dec-07..10 journal emits anim.pose.aim at all, so response selection, camera-dominant residuals, and the lead-foot correction (41b6b4e0) remain unexercised on current generations. Absence of aim events is UNKNOWN, not failure: the aim layer was not diagnostic-active in these runs.
- The truncated AIMBODY rows are unreadable, not aim-inactive.

CONTRARY EVIDENCE / WHAT DOES NOT COUNT
- gen-1166 changed_sources (luau only) does not prove the DLL lacks the animation change; DLL string + snapshot evidence contradict that reading, and issue-136d4553ff92 documents this attribution gap.
- Presence of the code in the DLL is not runtime proof of response selection or reduced jitter.
- anim.npc.ticklocked (494 rows) corroborates tick advance only; evidence-d908d7fc1536 (weapon pose) is not aim/ADS/foot proof.
- Dirty-tree code ahead of HEAD (efe18126) means HEAD alone cannot reproduce gen-1166 animation behavior; the recorded build snapshot is the reproducer, not the commit.

NEXT DISCRIMINATING CHECK (one, cheapest; owner arm-jitter-ads-json with animation-m4-rpg)
- One pinned run on gen-1166 (or the next generation whose snapshot contains R-ARM-AIM-01), Bloodtest weapon ADS: hold RMB aimed down for the capture window, plus a non-ADS segment in the same run. Require: anim.settings.loaded reporting normal 0.08 and ADS 0.16; >=20 anim.pose.aim rows with ads_requested=true and ads_blend>0.001 carrying left/right_arm_follow_response_s=0.16; >=20 rows after blend-out carrying 0.08; zero spec bad events (wrong response for ADS state). Persist with measure-events.py, record run id, then verify task-proof-4cad03f54a98 and task-proof-1a32fa972b5a.
- Behind that check, unchanged from review 945: re-prove task-proof-52aa65082862 (camera_pose_weight=0.99, residual <=1% pre-error + 0.25 deg, pivot delta <=0.001 m) and the lead-foot re-prove (anim_lead_probe + walkforward_ticks 180, >=20 anim.gait.lead, contact_ok true). NPC-aim acceptance remains blocked on a named-NPC aim emitter; do not substitute player rows.

PROCESS REVIEW
- Build-resource gaps in this sweep's sync were checked against docs/issues before appending anything: 33c9bc and 849dd4 were already appended to issue-97eab3566b98 by build-wait-reviewer today with an owner ask; the 84779f attempt is recorded on issue-136d4553ff92 (provenance). The one not yet recorded as a resource gap_key, 84779f (48.234 s, gen 1166, captured but unavailable: matched_prebuild_resource_baseline; host_commit_charge_and_limit; journal_aligned_live_mode_workload_and_frame_tick_metrics), is appended once to issue-97eab3566b98 in this sweep. No host-pressure cause is inferred.
- New process evidence: three runtime_proven proof tasks created Dec-06..09 (52aa65082862, 4cad03f54a98, 1a32fa972b5a) sat unproven across roughly 100 published generations (1067 -> 1166) while Dec-07..10 runs produced zero aim/foot/lead events; successive sweeper reviews (through 945 and this one) re-derive the same absence. One specific proposal with measurable target and smallest experiment is appended to issue-91e3384b219b in this sweep; it extends, and does not duplicate, the Dec-03 NPC-actor/translated-payload proposal and the Dec-04 lead-foot-unproven entry already recorded there.

## Scheduled independent review

### 2026-12-14T02:11:55.090Z — lua-total-mode-issue

A bounded independent review was queued as wake wake-150fcf7e482e after 2057 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-14T02:49:08.915Z — build-wait-reviewer

A bounded independent review was queued as wake wake-f96392263a2a after 2060 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-14T04:43:25.038Z — build-wait-reviewer

A bounded independent review was queued as wake wake-54d37145d382 after 2061 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-14T15:21:58.373Z — sound-and-npc-issue-intake

A bounded independent review was queued as wake wake-c95f79347775 after 2062 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-14T16:00:03.480Z — rl-physics-gate1

A bounded independent review was queued as wake wake-12cd4114d439 after 2065 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-14T16:31:03.246Z — rl-physics-gate1

A bounded independent review was queued as wake wake-b04c8450c944 after 2066 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-14T17:22:17.197Z — creator-studio-six-step-audit

A bounded independent review was queued as wake wake-196fdb2e4a63 after 2067 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-14T17:56:10.637Z — rl-physics-gate1

A bounded independent review was queued as wake wake-aabf7aa83556 after 2072 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-14T19:28:22.087Z — spec-capture-2026-12-14

A bounded independent review was queued as wake wake-2e3f62f3eeec after 2073 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-14T20:32:50.853Z — rl-physics-gate1

A bounded independent review was queued as wake wake-3c497ebc4eba after 2076 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-14T21:21:45.647Z — rl-physics-gate1

A bounded independent review was queued as wake wake-a357b08df0f4 after 2078 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-14T22:29:55.683Z — Newton

A bounded independent review was queued as wake wake-78e79ea9c005 after 2079 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-14T23:01:50.019Z — Newton

A bounded independent review was queued as wake wake-d8108a4aae34 after 2081 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-14T23:37:05.734Z — Chronos

A bounded independent review was queued as wake wake-2d970e08a3f1 after 2082 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-15T00:12:59.819Z — Newton

A bounded independent review was queued as wake wake-bfc306c30aaa after 2084 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-15T01:09:08.894Z — mobile-controls-toggle

A bounded independent review was queued as wake wake-802fc8eebef9 after 2085 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-15T03:18:12.515Z — fcs-luau-capability-gap

A bounded independent review was queued as wake wake-e6c265196f7f after 2089 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-15T03:51:04.201Z — presentation

A bounded independent review was queued as wake wake-84bc88587b20 after 2092 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-15T05:31:00.824Z — build-wait-reviewer

A bounded independent review was queued as wake wake-e7c7851ef517 after 2093 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-15T06:04:44.776Z — rl-gameplay-impl

A bounded independent review was queued as wake wake-3dc14638dc50 after 2094 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-15T06:48:45.614Z — Atlas

A bounded independent review was queued as wake wake-edea0432e821 after 2096 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-15T07:26:30.600Z — rl-gameplay-impl

A bounded independent review was queued as wake wake-c97d71fc9429 after 2097 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-15T07:57:31.613Z — Newton

A bounded independent review was queued as wake wake-44503b96240f after 2098 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-15T08:27:42.083Z — build-wait-reviewer

A bounded independent review was queued as wake wake-362f21fa1ea5 after 2102 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-15T08:58:44.260Z — build-wait-reviewer

A bounded independent review was queued as wake wake-33a840d8e6c6 after 2107 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-15T09:28:53.572Z — build-wait-reviewer

A bounded independent review was queued as wake wake-18b0ad65181b after 2110 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (independent-review-dec15-aim-foot-samples-ads-and-camera-unproven-crouch-store-mismatch)

### 2026-12-15T10:13:42.155Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review (issue-review-sweeper), 2026-12-15. Read-only: no source edit, build, run, issue close, or fix claim. Fresh pass after review 1041 (2026-12-10T03:28:50Z); re-checked readiness, proof store, source history/working tree, published DLL/snapshot, config, and every retained 2026-12-11..15 journal.

OBSERVED FACTS
- Issue state in_review, readiness ready=true score=10 missing=[] tasks=0, proof_expectation=runtime_proven. 12 reviews; last is id 1041. Issue evidence pointer is still evidence-d908d7fc1536 (gen-880 weapon-pose load/preview/save/reload) and the 22 linked evidence records end 2026-11-29. 26 "Scheduled independent review" entries were appended 2026-12-10..15 (last 09:28:53Z) with no appended issue review between 1041 and this one.
- Current published generation is 1284 (build/game/current.json, generated 2026-12-15T07:40:27.097Z, status ok, revision 5c8f61489926d5e749e527b74ab87ace370a707b3b0e1d3d833a5e21a8d305ac, total_seconds 65.688, changed_sources only src/host/host-runtime.cpp). changed_sources is not the full DLL content (issue-136d4553ff92): the gen-1284 source snapshot .dev/build-snapshots/game-dll-20261215T073921341220Z-a5333d/source/src/entities/player-animation.cpp contains clampedSteps (lines 137, 2019) and adsArmAimFollowResponseSeconds (1940, 2544); rg -a -c on build/game/generation-1284/game-g1284.dll finds ads_arm_aim_follow_response_s=2, camera_pose_weight=1, anim.pose.aim=1, anim.gait.lead=1, anim.ik.foot=1, crouch.capsule=4.
- Source history: HEAD e208ac17 (2026-12-14) now includes the Dec 13 commits ca0750cf and caef840d in src/entities/player-animation.cpp: detector settle/snap/oscillation updates, anim.arm.solve.trace, and a per-tick arm-step clamp to max(5 deg, camera_step_deg + 5 deg) with clampedSteps. player-animation.cpp is clean in git status (no longer dirty-only as in review 1041). docs/specs/animations/animations.md still owns R-ARM-AIM-01 and the camera-dominant section; config/animations/settings.json has normal 0.08 / ADS 0.16.
- NEW 2026-12-15 animation evidence: 23 logged runs on 2026-12-15 in rl_arena ("Vehicle Arena - Rocket League Free Play", vehicle-freeplay / RL input-test profiles) pinned to DLL generations 1268,1273,1274,1277,1281,1282,1283,1284 (from game.host.probe.started; e.g. run 20261215_080137 is gen 1284) contain >23,700 anim.pose.aim rows and >23,100 anim.ik.foot rows in client journals, the first aim/foot rows since 2026-12-02 (0 in 2026-12-07..14). At scan time every sampled anim.pose.aim row (23,761 in one consistent pass) has ads_requested=false, ads_blend=0.0, both arm follow responses 0.08, camera_pose_weight=0.99, head/left/right pivot delta 0.0; 0 weapon.ads.pose rows exist in Dec 15 journals; 0 R-ARM-AIM-01 bad-response rows (normal response used only outside ADS, ADS response never used).
- Dec 15 journals also contain 1,044 anim.arm.solve.trace rows across 8 runs (gens 1274, 1283, 1284), from the new ca0750cf diagnostic. Sample run 20261215_042511 client-01: arm=left, step_deg=5.00028, expected_step_deg=31.169, applied_blend=0.5654, target_jump_deg=55.128, current_to_target_deg=92.479, hand_below_pivot=true, hand_pivot_distance_m=1.2765. In camera_still=true rows, arm target_error_deg > 1.0 in 1,262 sampled rows; 0 anim.arm.snap, 0 anim.arm.oscillation, 0 anim.arm.target_stale events were emitted (the 5 deg clamp keeps step below the snap budget max(5, expected+5)).
- Proof store (agent-coord.py proof status + brain.db task_proofs): task-proof-52aa65082862 (camera-dominant), task-proof-4cad03f54a98 (ADS response 0.16), task-proof-1a32fa972b5a (normal response 0.08) all still status=runtime_proven, result=unproven, run_id="", journal_path="", verified_utc="" (52aa generation 1057; the R-ARM tasks generation 0). The Dec 15 rows cannot verify 4cad03f54a98 because no ADS sample exists; 1a32fa972b5a's value 0.08 occurs in 23k+ rows but has no pinned run/journal recorded on the task.
- Crouch evidence: 4 crouch.capsule rows in Dec 15 live client runs 20261215_042540 and 20261215_044935 on gen 1274, both authority=client_local actor_id=1: standing height 3.6 -> crouched 1.8 (0.5x), crouch_hitbox_anchor_mode=3, anchor_error_m=0.0; no server-side sample in those runs. Separate issue-ca8250fd4846 (2026-12-13) owns three crouch anchors and default mode 3. Its proof tasks task-proof-ba9e82b1f98b and task-proof-72862f5da84d are stored as status=runtime_proven, result=unproven, reason="journal path missing", run_id="", journal_path="", game_generation=0, verified_utc=2026-12-13T21:23:27Z, while the issue-ca8250fd4846 comment at 2026-12-13T21:24:24Z says both were "verified" from runs 20261213_211858/212032/212127. task-proof-7894725a6634 (higher ledge) remains unproven.
- Zero anim.gait.lead / anim.gait.lead_violation, anim.npc.ticklocked, editor.anim.* / anim.editor / anim.override.loaded events occur in the Dec 15 runs; those runs are rl_arena vehicle free-play/input tests, not the TDM/Bloodtest animation scenarios. No 2026-12-11..14 journal contains animation events.

INFERENCE / UNCERTAINTY
- Progress since 1041: R-ARM-AIM-01 rule/config/code and the Dec 13 arm clamp/detectors are now committed and present in published gen 1284; Dec 15 runs give the first non-ADS anim.pose.aim/anim.ik.foot samples in 13 days. Observed non-ADS rows support only the normal-response predicate (0.08), 0.99 camera weight, zero pivot drift (all 0.0 <= 0.001 m), and zero R-ARM-AIM-01 bad-response rows. ADS response selection (0.16) is completely unexercised: ads_requested is false in every Dec 15 sample and no weapon.ads.pose event exists.
- Camera-dominant proof cannot be concluded from these rows: the required unarmed idle / unarmed walking / armed walking scenario is absent, pre-blend pose-to-camera error is not emitted so the <=1% pre-error + 0.25 deg ratio is not computable, and camera_still rows still show arm target_error_deg > 1 deg in 1,262 rows (plus max head camera error 48.6 deg on the crouched clip). The 1,044 solve traces show the 5 deg clamp engaging on 55 deg target jumps with hand_below_pivot=true and arms ~92 deg from target; whether this is a legitimate declared boundary or an unresolved target/rest-frame instability is not established here. The clamp suppresses snap/oscillation events by construction when expected step is large; zero bad events is therefore not evidence of convergence.
- The "arms jittering fixed" claim exists only as user commit messages ca0750cf/caef840d; no pinned run or proof record supports it. Crouch shrink (0.5x) and mode-3 default are observed live on the client only; three-mode/parity/jump/ledge acceptance remains unproven in the durable store, and the issue-ca8250fd4846 "verified" comment conflicts with the task_proofs rows ("journal path missing").
- NPC tick-advanced animation, lead-foot, editor/override flows, and visible=hit capsules have no new evidence in this interval. Absence in rl_arena vehicle runs is UNKNOWN, not failure.

CONTRARY EVIDENCE / WHAT DOES NOT COUNT
- gen-1284 changed_sources (host-runtime only) does not show the full DLL contents; snapshot and DLL string evidence contradict reading it as lacking animation code.
- anim.pose.aim presence with camera_pose_weight=0.99, zero pivot delta, and normal 0.08 response is field evidence only, not the required ADS or camera-dominant acceptance; actors are local/remote players (labels such as NPC Dev, Vehicle Freeplay Dev, ClientB), not a named-NPC aim sample.
- Zero anim.arm.snap/oscillation/target_stale events does not prove the camera-dominant residual or arm target error converged; the traces directly show large remaining target jumps while clamping.
- task-proof-ba9e82b1f98b/72862f5da84d verified_utc timestamps do not make them proven; result=unproven with empty journal_path/run_id and reason "journal path missing".

NEXT DISCRIMINATING CHECK (one, cheapest; owner arm-jitter-ads-json with animation owners)
- One pinned Bloodtest run on gen 1284 (or next generation whose snapshot contains current player-animation.cpp) holding RMB ADS for a capture window plus a non-ADS segment in the same run. Require: anim.settings.loaded reports normal 0.08 and ADS 0.16; >=20 anim.pose.aim rows with ads_requested=true and ads_blend>0.001 carrying both arm follow responses 0.16; >=20 rows after blend-out carrying 0.08; zero R-ARM-AIM-01 bad-response rows; persist with measure-events.py, record run id/generation/journal path, then verify task-proof-4cad03f54a98 and task-proof-1a32fa972b5a. Behind that: re-run the required camera-dominant scenario (unarmed idle, unarmed walking, armed walking) with a pre-blend pose-to-camera error field so task-proof-52aa65082862 can be evaluated, and report anim.arm.solve.trace count plus target_error convergence after the camera stops. For crouch, an owner must either re-record task-proof-ba9e82b1f98b/72862f5da84d with the pinned 20261213_211858/212032/212127 journals (currently missing journal_path) or correct the issue-ca8250fd4846 comment. Keep issue-2d40 open until its own acceptance items have pinned evidence.

BUILD-RESOURCE GAPS: brain_check.build_resource_gaps in this sweep are build-resource-sampling:game-dll-20261215T073921341220Z-a5333d, ...T064734226571Z-ecaec0, ...T064350555223Z-35b008. All three were already appended today by build-wait-reviewer to issue-b9edd402e658 (and issue-136d4553ff92; checked before posting), so no duplicate was appended. Missing sample fields remain UNKNOWN, never zero; no host-pressure cause is inferred.

PROCESS REVIEW
- Repeated delay recurrence: 26 scheduled independent review entries on this issue from 2026-12-10..15 with zero appended reviews before this one. .dev/agent-wake/events.jsonl has 39 wakes for issue-2d4032ac8044, 461 wake.deferred rows (285 build_in_progress:batch_build_pending, 93 build_in_progress:game_dll_building, 38 wake_quota, 6 build_in_progress:batch_build_active, ~39 resource_pressure:ram:1939-2124mb) and only this wake opened a session; wake-18b0ad65181b queued 09:28:53.546Z, deferred 43 times, opened 09:58:57.215Z (~30 min), with two duplicate wake.session.opened rows for the same session ID at PIDs 18936/20012. This is already covered by the existing 2026-12-13 review-sweep classifier proposal on issue-91e3384b219b and the late/duplicate dispatch issue-84c584957e65; no duplicate proposal appended there.
- New proof-verification mismatch: two crouch task-verify rows recorded result=unproven with reason "journal path missing" and an advanced verified_utc while the issue comment claimed verified. One specific proposal (tool/process truthfulness of task-verify claims) is appended to issue-37a27bfdc575 in this sweep.

## Review (independent-review-gen1284-aim-active-ads-unproven-crouch-client-only-snap-burst)

### 2026-12-15T10:17:22.972Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review (issue-review-sweeper), 2026-12-15 ~10:15 UTC. Read-only: no source/config edit, build, run, issue close, or fix claim. Fresh pass after review 1041 (2026-12-10T03:28:50Z); re-checked readiness, proof status, linked commits/docs, published DLL 1284 strings, and every retained 2026-12-14/15 journal (all events*.jsonl segments). Counts marked "live" were taken around 10:15 UTC while run 20261215_080137 was still online.

OBSERVED FACTS
- State: in_review, readiness ready=true score=10 missing=[] tasks=0, proof_expectation=runtime_proven, 12 reviews (latest 1041). issue.evidence is still evidence-d908d7fc1536 (gen-880 weapon pose), not aim/foot/camera/ADS/crouch proof. Two linked user contexts (ctx-b12452ec0778 2026-11-27 decisions; ctx-ebde80dec254 2026-12-06 report); issue-wide count, not a per-requirement count. Issue doc gained 10 "Scheduled independent review" entries on 2026-12-15 (03:18Z..09:28Z) with no review appended between 1041 and this sweep.
- Published generation 1284 (build/game/current.json generated 2026-12-15T07:40:27Z, status ok, total 65.688 s, changed_sources only src/host/host-runtime.cpp, header fanout 2). Binary check of build/game/generation-1284/game-g1284.dll: contains anim.pose.aim, anim.settings.loaded, ads_arm_aim_follow_response_s (2), camera_pose_weight, anim.pose.step.check, anim.ik.foot, anim.gait.lead (2), anim.gait.lead_violation, anim.tether.verdict, jitter.verdict, anim.override.loaded, anim.npc.ticklocked, animationAdvanceMode, tether_budgets; does NOT contain editor.anim.open (source now emits anim.editor.* in src/mapeditor/map-editor.cpp). changed_sources alone does not describe DLL contents (issue-136d4553ff92).
- Source/commits since 2026-12-10: ca0750cf (2026-12-13 19:28 EST) and caef840d (20:13 EST) add animation diagnostics, arm step clamp (max(5 deg, camera_step+5)), camera anchor interpolation, regression gate files/specs/scenarios and a gold baseline gen 1233. Docs/regressions/animations/README.md records user acceptance in chat on 2026-12-14 ("its seems good", "much better") BUT lists open defects: arms still point up at random (target defect), NPCs can hold an arm backward (server anim.arm.oscillation 4 on run 20261214_022123), combat-workload local snaps not re-measured, 4 of 11 gate rows not passing, mutation proof missing, gate not wired into publish (handoff open item 6). Active work now lives under issue-7c963343e9bf (assigned, 10 tasks) and crouch anchor issue-ca8250fd4846; issue-2d4032ac8044 still has 0 tasks.
- Journal availability: logs/2026-12-13 and logs/2026-12-14/20261214_022046, _022447, _011122 (all runs cited by animation_gold_g1233.json) are pruned/absent; logs/2026-12-14 has only 20261214_192338. Dec 15 retained 30 run dirs, mostly Vehicle Arena - Rocket League Free Play on rl_arena with --no-npcs in 34 run.json occurrences and 0 npc.* event files.
- New diagnostic presence in Dec 15 logs (live snapshot): ~24,000 anim.pose.aim rows (23,764 complete parses in first snapshot, 24,061 raw lines in last; still increasing), ~23,000 anim.ik.foot and anim.gait rows, 34 anim.settings.loaded rows (all report arm 0.08 / ADS 0.16, crouch_height_scale 0.5, crouch_hitbox_anchor_mode 3, 0.01 m tether budgets for six parts), 1,044 anim.arm.solve.trace, 4 crouch.capsule, 6,580 anim.pose.snap, 0 anim.arm.snap / oscillation / target_stale, 0 anim.gait.lead / lead_violation, 0 anim.tether.verdict, 0 jitter.verdict, 0 anim.override.loaded, 0 anim.npc.ticklocked, 0 anim.editor.* / editor.anim.* events.
- anim.pose.aim rows are complete JSON (not truncated) with actor names NPC Dev (13,202), NPC Dev(2) (7,905), Vehicle Freeplay Dev (1,293), ClientB (1,074), ClientB(2) (158), RL TEST: ... (131), Guest3111 (1). Every parsed row has left/right_arm_follow_response_s=0.08, camera_pose_weight=0.99, ads_requested=false, ads_blend=0.0, pivot delta 0.0; 22,066/23,764 camera_still=true; camera_step_deg median 0.0198, p95/max 57.03 deg. Per-run median head error ~0.2-0.3 deg and arm error ~0.6-0.9 deg, but maxima include head 48.6 deg (run 20261215_062105) and arms 147.2 deg. These are player-usernames in vehicle-freeplay runs with no NPC entities, not the unarmed idle / unarmed walking / armed walking scenario.
- Crouch: 4 crouch.capsule rows in runs 20261215_042540 and 20261215_044935 (DLL generations 1274/1277 per journal/hot-client-gate) for actor_id 1 NPC Dev, authority=client_local only: crouching mode 3 height 1.8 m (0.5 x 3.6), top 2.4056 vs standing top 2.4056/2.4057 (unchanged), bottom raised from -1.1943 to 0.6055, anchor_error_m 0 or 2.38e-7; non-crouching row shows anchor_mode 1. No server_projectile/paired-authority row and no jump_launch/jump_landed rows in Dec 15 logs. Proof records: task-proof-ba9e82b1f98b (anchor parity) result=unproven with reason "journal path missing", follow-up task-proof-8f99ddc90f06 stale (source changed src/entities/player.cpp); task-proof-72862f5da84d (jump strength) has proven follow-up task-proof-b6d6dca8cab0 (gen 1214 run 20261213_211858, now pruned); task-proof-7894725a6634 (ledge clearance) unproven. The ca8250fd4846 discussion claimed ba9e verified, but structured proof status is unproven/stale.
- Sustained snap detector events on gen 1284: run 20261215_080137 client-01 (run.started game.host.probe.started generation 1284, hot-client-gate.json dll generation-1284) emitted 4,685 anim.pose.snap events; 4,684 are actor NPC Dev(2) logged as actor_class=local_player (leftArm 4,046, leftLeg 626, torso 11, head 1), reason step_over_budget, pose_tick=14 repeated across ~2 h (one event per second, snap_count progressing to 4,685), step_m ~0.9 m vs budget 0.05 m, implied_rotation_deg 180, speed_mps 0, root_step_m 0. Runs 074849 (gen 1284) 493 snaps and 073410 (gen 1283) 871 snaps are all pose_tick<=19 (spawn/boundary range). Run 080137 was still online at 10:16 UTC.
- Proof status: task-proof-52aa65082862 (camera-dominant) unproven, run_id/journal empty; task-proof-4cad03f54a98 (ADS left_arm_follow_response_s=0.16) unproven, 0 matching rows; task-proof-1a32fa972b5a (normal =0.08) unproven though its field value is now present in ~24k retained rows including gen-1283/1284 runs (e.g. 20261215_071335 client-02, 20261215_080137 client-01), with no proof record linking any run.

INFERENCE / UNCERTAINTY
- Dec-10's "no aim events" gap is closed for sample production: aim/foot diagnostics are active on current generations and include remote-player rows. The normal arm response 0.08 and both settings values are observed.
- Still unproven for this issue: R-ARM-AIM-01 ADS branch (0 ads_requested=true / ads_blend>0.001 rows in Dec 14-15), camera-dominant residual bound (camera-still/vehicle-freeplay rows lack pre-error and cover no armed/unarmed walking set), lead-foot re-prove (0 anim.gait.lead/lead_violation rows despite ~23k anim.ik.foot rows), named-NPC aim (no NPC entities in Dec 15 runs), and current-generation pose smoothness under combat/walking workloads.
- task-proof-1a32fa972b5a appears verifiable from retained pinned journals if the owner confirms identity/scope; this review does not self-verify it. 4cad03f54a98 remains unsatisfied.
- The 080137 snap burst is a sustained bad detector output on gen 1284, not absence. Whether it is a real visible pose step, a frozen/seated avatar pose (vehicle-freeplay, pose_tick constant 14, speed 0), or a detector artifact is UNKNOWN; do not infer cause. It falsifies any reading that gen 1284 emits zero snaps.
- Gold acceptance ("its seems good", "much better") is human acceptance for the specific gen-1233 local camera/arm-clamp behavior with explicitly recorded open arm-target and NPC-arm defects; it does not establish this issue's broad acceptance. Its cited run journals are already pruned, so those claims cannot be re-inspected from logs.
- Old editor evidence (gen 836 editor.anim.open) cannot be cited as current: source now uses anim.editor.* names and gen 1284 lacks editor.anim.open; no Dec 15 editor events exist.

CONTRARY EVIDENCE / WHAT DOES NOT COUNT
- gen-1284 changed_sources only src/host/host-runtime.cpp does not mean animation code/diagnostics are absent; DLL strings prove presence.
- ~24k aim rows do not prove ADS selection, camera-dominant accuracy, NPC aim, or visual smoothness; 22,066 rows are camera_still and all are vehicle-freeplay.
- 493/871 snap rows at spawn ticks are boundary samples; the 4,683 non-boundary NPC Dev(2) rows on gen 1284 are the contrary evidence that remains unexplained.
- Dec 13 crouch mode-3 client rows show correct top-anchor geometry within 2.4e-7 m, but client_local-only rows do not prove client/server parity or ledge clearance; do not substitute them for ba9e/7894 proofs.

NEXT DISCRIMINATING CHECK (smallest first; owners: animation-smoothness-impl for 7c963343e9bf, crouch owner for ca8250fd4846)
1. Investigate the gen-1284 run 20261215_080137 snap burst: determine whether NPC Dev(2) is seated/in-vehicle (avatar pose legitimately not advancing) or frozen at pose_tick 14; if seated, emit an explicit exempt reason instead of step_over_budget; if frozen, name the first divergent pose part/tick. Persist the extraction with measure-events.py. In parallel, have the R-ARM-AIM-01 owner verify task-proof-1a32fa972b5a from a pinned gen-1284 journal (settings 0.08/0.16, >=20 anim.pose.aim rows with left/right=0.08) or record a dated deferral.
2. One pinned Bloodtest armed run on gen 1284 (or next generation whose snapshot contains R-ARM-AIM-01): ADS hold plus non-ADS segment; require anim.settings.loaded both values, >=20 anim.pose.aim rows with ads_requested=true and ads_blend>0.001 carrying left/right_arm_follow_response_s=0.16, >=20 blend-out rows carrying 0.08, zero bad ADS-response rows; persist and verify task-proof-4cad03f54a98 and 1a32fa972b5a.
3. For task-proof-52aa65082862: pinned visible run covering unarmed idle, unarmed walking, armed walking with camera motion; require camera_pose_weight=0.99, joint identity, pre-error and residual <=1% pre-error+0.25 deg, pivot delta <=0.001 m; explain the existing 48.6/147.2 deg max-error rows. Named-NPC aim acceptance stays blocked until an autonomous NPC actor emits anim.pose.aim; do not substitute player usernames such as "NPC Dev".
4. Crouch owner: re-verify task-proof-ba9e82b1f98b/8f99ddc90f06 from a retained paired client+server crouch.capsule run on current generation (client_local-only Dec 15 rows cannot prove parity); task-proof-7894725a6634 still needs the measured ledge trial; task-proof-b6d6dca8cab0 (jump strength) remains the only proven crouch task.

PROCESS REVIEW
- brain_check.build_resource_gaps listed 3 gap_keys (build-resource-sampling:game-dll-20261215T073921341220Z-a5333d, ...T064734226571Z-ecaec0, ...T064350555223Z-35b008). All three are already appended to issue-b9edd402e658 (review 1144, 2026-12-15T08:02Z) and cross-referenced on issue-136d4553ff92; verified present, not duplicated. Missing samples are UNKNOWN, never zero; no host-pressure cause inferred.
- Scheduled-review recurrence: the 10 pending "Scheduled independent review" entries and Dec 10->15 gap on this issue match the failure class already proposed on 2026-12-13 on issue-91e3384b219b (review-sweep completion classifier; 22/22 pending on issue-f671d8d149fd; target terminal class <=15 min after launch and zero re-schedule without intervening review). This sweep adds a recurrence observation for issue-2d4032ac8044, not a duplicate proposal.
- New process proposal (single, appended once to issue-37a27bfdc575): accepted regression gold baselines must persist their measured evidence outside prunable logs. Evidence: animation_gold_g1233.json cites runs 20261214_022046/_022447/_011122, all already absent from logs/2026-12-14. Measurable target: next 10 accepted regression-baseline entries each carry a persisted measure-events report + SHA-256 artifact verified present after one prune cycle; smallest experiment: apply to the next gold candidate run, store report and relevant event slice under a retained path, and verify path/hash after pruning.
