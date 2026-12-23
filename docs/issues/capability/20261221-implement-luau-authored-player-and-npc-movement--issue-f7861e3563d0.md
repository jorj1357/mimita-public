# issue-f7861e3563d0: Implement Luau-authored player and NPC movement and animation

## Human report (verbatim, immutable)

> can u make  aprompt for another agnt to implenent all that into the issue and then make ahandoff after hte issue is ready to give to another agnet so it makes movement and aniamtiosns for players and npcs controlled thru lua


## Plan ready

### 2026-12-21T23:38:26.729Z — lua-motion-handoff

Packet: docs/workflows/luau-player-npc-motion-handoff.md
Estimate hours: 0.00
Next check: Claim lua-motion-audit and trace current native consumers before implementation.

## Agent suggestion

### 2026-12-21T23:38:42.546Z — lua-motion-handoff

Implementation handoff is ready at docs/workflows/luau-player-npc-motion-handoff.md. Start with lua-motion-audit, then follow the dependency order. The spec is docs/specs/movement/luau-player-npc-motion.md. Reuse R-ANIM-LUA-01 and coordinate with issue-aba1be512746. ffatest is the live integration proof.

## User context

### 2026-12-21T23:39:21.257Z — opencode

<!-- user-context:ctx-f812f3767089 -->
Context: `ctx-f812f3767089`
Source reference: `ses_d6506ad8effeKykIDkvIk2MCJq:msg_29af9526f001Lym05tbvCzGicy`

```text
Implement issue-f7861e3563d0 fully.

Read docs/workflows/luau-player-npc-motion-handoff.md
and follow its instructions.

Make movement and animation authorable through Luau for both
players and NPCs. Prove live editing works in My Creations > ffatest.
```

## Attempt

### 2026-12-21T23:49:05.813Z — lua-motion-impl

Source: build (build-request-c57d187bb790:requested)
Hypothesis: Implement shared Luau motion policy and ffatest migration for issue-f7861e3563d0
Result: unknown
Files: src/motion/motion-policy.h, src/motion/motion-policy.cpp, src/luau/luau-script-host.cpp, src/network/server-gamemode.cpp, src/network/multiplayer-tick.cpp, src/network/community-match-client.cpp, src/network/server-players.cpp, src/physics/movement/movement-conversion.cpp, src/physics/movement/movement-step.cpp, src/physics/physics-mini.cpp, src/engine/engine-tick-camera.cpp, src/entities/player-animation.cpp, config/world-projects/templates/ffatest/scripts/main.luau, config/world-projects/templates/ffatest/template.json, config/world-projects/templates/ffatest/mode.json, config/actor-presets/ffatest.json, config/luau/capabilities.json, config/luau/mimita-api.luau
Build: build-request-c57d187bb790 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-21T23:49:14.601Z — opencode

<!-- user-context:ctx-94b685f87c53 -->
Context: `ctx-94b685f87c53`
Source reference: `ses_d64fd9ee6ffeS5Vjtx9LX8oxBw:msg_29b0261a2001eTSYKvXBWX5LNd`

```text
You are a subagent spawned by another session.
Monitor the root dev-loop build for build-request-c57d187bb790 (agent lua-motion-impl, issue-f7861e3563d0) in C:\mimita-v9 until it reaches a terminal state (published/failed). Do not edit any files, do not start another build, and do not stop any shared processes. You may inspect `python devscripts/dev-loop.py --status`, `agent-coord.py build list`, `.dev/build-timings/` and `build/game/current.json`. Wait using reasonable intervals only inside your own subagent task (e.g. poll every 15-20 seconds) until the build attempt for this request is terminal. Return exactly: build attempt id, generation, final status, first compile error if failed, and postmortem path if available.
```

## Agent suggestion

### 2026-12-21T23:50:34.562Z — lua-motion-impl

Capability matrix (source audit, 2026-12-21, lua-motion-impl): R-LUA-MOTION-01 movement: supported in source (motion.set_policy -> LuauMotionPolicy::applyMovementOverlay -> shared MovementConfig consumers: movement-conversion.cpp makeCurrentRuntimeMovementConfig, physics-mini.cpp client/NPC, server-players.cpp server player; crouch cap in movement-step.cpp applySprintToMovementConfig), runtime unverified. R-LUA-MOTION-02 camera: supported in source (motion-policy.cpp snapshot -> server-gamemode.cpp PACKET_LUAU_SNAPSHOT kind 4 -> multiplayer-tick.cpp -> engine-tick-camera.cpp effective FOV/aim/restore; CamConfig not mutated; ffatest actor preset/mode JSON FOV decisions removed), runtime unverified. R-LUA-MOTION-03 animation: supported in source (motion-policy.cpp parse/validate -> Player::updateProceduralAnimation player-animation.cpp same AnimOverlayBuffer/final pose owner; state clips, actor-space part-mask layers, transition blend from last composed pose, bounded anim.script.* events), runtime unverified. R-LUA-MOTION-04 lifecycle: supported in source (validation retains prior revision, compile rollback in luau-script-host.cpp, failScript/closeRuntime clear, CommunityMatchClient reset clears client, snapshot kind 4 replication; script-save+external poll reload), runtime unverified. Review of R-ANIM-LUA-01 and issue-aba1be512746: no prior script pose writer existed; implementation uses existing pose owner and does not add a second writer. Exact paths/symbols: src/motion/motion-policy.{h,cpp}, src/luau/luau-script-host.cpp api_motion_set_policy/api_motion_clear_policy, src/network/server-gamemode.cpp serverTickLuauSnapshots, src/network/multiplayer-tick.cpp applyCompletedLuauSnapshot, src/engine/engine-tick-camera.cpp, src/entities/player-animation.cpp, src/entities/player-avatar-animations.cpp AvatarAnimationRegistry, config/world-projects/templates/ffatest/{scripts/main.luau,template.json,mode.json}, config/actor-presets/ffatest.json, config/luau/capabilities.json. Build/run proof pending.

## Agent suggestion

### 2026-12-21T23:51:05.126Z — lua-motion-impl

Build build-request-c57d187bb790 failed at preflight before compile: packet_registry_codegen.py reported stale config/hot-reload/packet-ledger.json because my multiplayer-tick.cpp edit shifted line numbers. Action: regenerated packet-ledger.json with packet_registry_codegen.py (--check passes now) and queued a fresh build note/request. Postmortem: .dev/build-timings/game-dll-20261221T234910641643Z-3d031f.json.

## Attempt

### 2026-12-21T23:51:09.940Z — lua-motion-impl

Source: build (build-request-ac93fbc5826f:requested)
Hypothesis: Implement shared Luau motion policy and ffatest migration for issue-f7861e3563d0 (after ledger refresh)
Result: unknown
Files: src/motion/motion-policy.h, src/motion/motion-policy.cpp, src/luau/luau-script-host.cpp, src/network/server-gamemode.cpp, src/network/multiplayer-tick.cpp, src/network/community-match-client.cpp, src/network/server-players.cpp, src/physics/movement/movement-conversion.cpp, src/physics/movement/movement-step.cpp, src/physics/physics-mini.cpp, src/engine/engine-tick-camera.cpp, src/entities/player-animation.cpp, config/world-projects/templates/ffatest/scripts/main.luau, config/world-projects/templates/ffatest/template.json, config/world-projects/templates/ffatest/mode.json, config/actor-presets/ffatest.json, config/luau/capabilities.json, config/luau/mimita-api.luau, config/hot-reload/packet-ledger.json
Build: build-request-ac93fbc5826f generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-21T23:51:18.382Z — opencode

<!-- user-context:ctx-c7ddac554532 -->
Context: `ctx-c7ddac554532`
Source reference: `ses_d64fbbc73fferHUXvxiCA75sJn:msg_29b044427001HnxmEzBB1j6eoc`

```text
You are a subagent spawned by another session.
Monitor the root dev-loop build for build-request-ac93fbc5826f (agent lua-motion-impl, issue-f7861e3563d0) in C:\mimita-v9 until it reaches a terminal state (published/failed). Do not edit any files, do not start another build, and do not stop any shared processes. Poll `python devscripts/dev-loop.py --status`, `agent-coord.py build list`, and `.dev/build-timings/` / `build/game/current.json` every ~20 seconds until the attempt for this request is terminal. Return exactly: build attempt id, generation, final status, first compile error (the full compiler diagnostic if any), and postmortem path if available.
```

## Agent suggestion

### 2026-12-21T23:54:35.326Z — lua-motion-impl

Build build-request-ac93fbc5826f failed at compile in src/motion/motion-policy.cpp:857 (const char[3] + const char* concatenation in maybeEmitMovementSample key); all other changed translation units produced no reported error in the batch. Fixed with std::string(...) and also moved crouch_speed cap into applyPostCollisionMovementInternal so client/server/NPC shared kernel all use it, plus dead state maps to script dead. Next build requested. Postmortem: .dev/build-timings/game-dll-20261221T235115020747Z-d2faf0.json.

## Attempt

### 2026-12-21T23:54:39.925Z — lua-motion-impl

Source: build (build-request-5b520285cd19:requested)
Hypothesis: Implement shared Luau motion policy and ffatest migration for issue-f7861e3563d0 (compile fix and crouch kernel follow-up)
Result: unknown
Files: src/motion/motion-policy.h, src/motion/motion-policy.cpp, src/luau/luau-script-host.cpp, src/network/server-gamemode.cpp, src/network/multiplayer-tick.cpp, src/network/community-match-client.cpp, src/network/server-players.cpp, src/physics/movement/movement-conversion.cpp, src/physics/movement/movement-step.cpp, src/physics/physics-mini.cpp, src/engine/engine-tick-camera.cpp, src/entities/player-animation.cpp, config/world-projects/templates/ffatest/scripts/main.luau, config/world-projects/templates/ffatest/template.json, config/world-projects/templates/ffatest/mode.json, config/actor-presets/ffatest.json, config/luau/capabilities.json, config/luau/mimita-api.luau, config/hot-reload/packet-ledger.json
Build: build-request-5b520285cd19 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-21T23:54:51.866Z — opencode

<!-- user-context:ctx-655057339398 -->
Context: `ctx-655057339398`
Source reference: `ses_d64f878ceffeMMhzGqd0A5Dcl7:msg_29b078739001sXSsM0nIJ17LUp`

```text
You are a subagent spawned by another session.
Monitor the root dev-loop build for build-request-5b520285cd19 (agent lua-motion-impl, issue-f7861e3563d0) in C:\mimita-v9 until terminal (published/failed). Do not edit files, start builds, or stop processes. Poll dev-loop status / agent-coord build list / .dev/build-timings every ~20 seconds until terminal. Return exactly: build attempt id, generation, final status, first compile/link error full diagnostic if any, postmortem path. If published include DLL SHA-256 and generation path.
```

## Agent suggestion

### 2026-12-21T23:57:45.039Z — lua-motion-impl

Runtime proof attempt run 20261221_235626 on generation 1461: initial server_lua policy activated (rev1 ground_speed 6.5 base_fov 95, animation layers=1, states=10), anim.script.pose_applied emitted across actors/avatars and server player/NPC motion.movement.sample emitted. Failure found: client snapshot dispatcher rejected PACKET_LUAU_SNAPSHOT kind 4 with 'invalid luau snapshot fragment' (multiplayer-tick.cpp processLuauSnapshotPacket allowlist lacked kind 4), so client slot never received policy, camera.policy.applied and client prediction samples absent, scenario ended INCONCLUSIVE at await_camera. Fix: add kind 4 to the allowlist and rebuild; rerun scenario.

## Attempt

### 2026-12-21T23:57:50.512Z — lua-motion-impl

Source: build (build-request-8479474cbb0d:requested)
Hypothesis: Accept kind 4 Luau motion snapshot on client for issue-f7861e3563d0 proof
Result: unknown
Files: src/network/multiplayer-tick.cpp, config/hot-reload/packet-ledger.json
Build: build-request-8479474cbb0d generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-21T23:57:58.813Z — opencode

<!-- user-context:ctx-20c935321e78 -->
Context: `ctx-20c935321e78`
Source reference: `ses_d64f59f3bffey4lNMYxdXCjP0v:msg_29b0a6162001HMLS4OG7OSB8XK`

```text
You are a subagent spawned by another session.
Monitor the root dev-loop build for build-request-8479474cbb0d (agent lua-motion-impl, issue-f7861e3563d0) in C:\mimita-v9 until terminal (published/failed). Do not edit files, start builds, or stop processes. Poll dev-loop status / agent-coord build list / .dev/build-timings every ~15 seconds until terminal. Return exactly: build attempt id, generation, final status, first compile/link error full diagnostic if any, postmortem path, DLL SHA-256 and generation path if published.
```

## Agent suggestion

### 2026-12-21T23:59:04.347Z — lua-motion-impl

Build build-request-8479474cbb0d published generation 1462 (attempt game-dll-20261221T235755455148Z-a5515d, DLL SHA-256 11631d6deed3666c1b92025fca82077c26f3b93bebb12ca47e1ed0e10c19b0db). Postmortem: generated after ~6s compile for one TU; no compile/link error; CPU/memory resource note remains (front-loaded previous attempt). Next: rerun ffatest_luau_motion_v1 on gen 1462.

## Agent suggestion

### 2026-12-22T00:00:55.064Z — lua-motion-impl

Runtime proof attempt run 20261221_235910 on generation 1462: client now accepted kind 4 snapshot and emitted replicated motion.policy.activated rev1 (ground 6.5, fov 95); client/server player and NPC motion.movement.sample present; NPC jump velocity sample exactly 7.5 m/s confirming policy applied; pose states covered idle/walk/strafe/fall/land/jump on boy/girl rigs. Failure found: camera.policy.applied absent because it logged under StructuredCategory::Camera whose config/debuglogger.json level is off (filtered). Fix: emit camera.policy.applied/restored under enabled World category; rebuild gen and rerun scenario.

## Attempt

### 2026-12-22T00:01:12.531Z — lua-motion-impl

Source: build (build-request-d8abbbd65431:requested)
Hypothesis: Emit camera policy events under enabled category for issue-f7861e3563d0 proof
Result: unknown
Files: src/engine/engine-tick-camera.cpp
Build: build-request-d8abbbd65431 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-22T00:01:20.324Z — opencode

<!-- user-context:ctx-c22ca636d87b -->
Context: `ctx-c22ca636d87b`
Source reference: `ses_d64f28b63ffe8Ix36J53fWLpDe:msg_29b0d74f5001cmMFE6pJUV2fZJ`

```text
You are a subagent spawned by another session.
Monitor the root dev-loop build for build-request-d8abbbd65431 (agent lua-motion-impl, issue-f7861e3563d0) in C:\mimita-v9 until terminal (published/failed). Do not edit files, start builds, or stop processes. Poll dev-loop status / agent-coord build list / .dev/build-timings every ~15 seconds until terminal. Return exactly: build attempt id, generation, final status, first compile/link error full diagnostic if any, postmortem path, DLL SHA-256 and generation path if published.
```

## Agent suggestion

### 2026-12-22T00:04:24.928Z — lua-motion-impl

Runtime proof run 20261222_000228 on generation 1463: 15/16 assertions passed. Live script-save changed running policy rev1(6.5 m/s FOV95) -> rev2(12.0 m/s FOV110, idle_005, walk20261018) -> invalid compile rejected retaining rev2 -> restored template rev3(6.5/95); server and client replicated activations, pose states idle/walk/strafe_left/strafe_right/crouch_walk/jump/fall/land, camera transitions and movement samples captured. Only failed assertion: camera.policy.restored absent because map editor becomes active on Play Test exit and skips the presentation block. Fix: track policy state outside presentation gate and emit restored event; rebuild and rerun for 16/16.

## Attempt

### 2026-12-22T00:04:25.198Z — lua-motion-impl

Source: build (build-request-9ab680d7b90b:requested)
Hypothesis: Emit camera.policy.restored on Play Test exit for issue-f7861e3563d0 proof
Result: unknown
Files: src/engine/engine-tick-camera.cpp
Build: build-request-9ab680d7b90b generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-22T00:04:33.076Z — opencode

<!-- user-context:ctx-1fa63f2cc714 -->
Context: `ctx-1fa63f2cc714`
Source reference: `ses_d64ef9aadffea3rD0SJ6WfERyF:msg_29b1065c5001hK4tHepHmYVu35`

```text
You are a subagent spawned by another session.
Monitor the root dev-loop build for build-request-9ab680d7b90b (agent lua-motion-impl, issue-f7861e3563d0) in C:\mimita-v9 until terminal (published/failed). Do not edit files, start builds, or stop processes. Poll dev-loop status / agent-coord build list / .dev/build-timings every ~15 seconds until terminal. Return exactly: build attempt id, generation, final status, first compile/link error full diagnostic if any, postmortem path, DLL SHA-256 and generation path if published.
```

## Agent suggestion

### 2026-12-22T00:08:56.983Z — lua-motion-impl

Runtime proof run 20261222_000542 on generation 1464 PASSED 17/17 including semantic invalid policy rejection retaining rev2 and camera.policy.restored. Measured policy speeds: client player max 6.525 m/s at rev1 B/95 and 12.000 m/s at rev2 A/110; server player 6.384/11.760; jump/air behavior observed; both boy/girl rigs and NPCs pose states idle/walk/run/strafe_left/strafe_right/crouch_walk/jump/fall/land. Additional finding while measuring crouch: server authority applied policy crouch cap (~3.47-3.86 m/s during revert) but client prediction stayed 6.5 because simulate-tick inputStateFromFrame omitted frame.crouchHeld. Fix: copy crouchHeld into InputState; rebuild and rerun to verify prediction agreement and crouch speed.

## Attempt

### 2026-12-22T00:08:57.246Z — lua-motion-impl

Source: build (build-request-1255babb296d:requested)
Hypothesis: Fix local crouch input propagation for issue-f7861e3563d0 prediction/crouch proof
Result: unknown
Files: src/sim/simulate-tick.cpp
Build: build-request-1255babb296d generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-22T00:09:05.289Z — opencode

<!-- user-context:ctx-21d4c904eb0c -->
Context: `ctx-21d4c904eb0c`
Source reference: `ses_d64eb7331ffebD43FAN0PEnup5:msg_29b148d340025kRLl8HK9O2Xf0`

```text
You are a subagent spawned by another session.
Monitor the root dev-loop build for build-request-1255babb296d (agent lua-motion-impl, issue-f7861e3563d0) in C:\mimita-v9 until terminal (published/failed). Do not edit files, start builds, or stop processes. Poll dev-loop status / agent-coord build list / .dev/build-timings every ~15 seconds until terminal. Return exactly: build attempt id, generation, final status, first compile/link error full diagnostic if any, postmortem path, DLL SHA-256 and generation path if published.
```

## Attempt

### 2026-12-22T00:15:46.006Z — lua-motion-impl

Source: proof (task-proof-7e0d3aa1f975)
Hypothesis: verify proof task-proof-7e0d3aa1f975 for lua-motion-policy
Result: fail
Build:  generation=1465
Run: 20261222_000958
First error: journal event predicate not found
Evidence: logs/2026-12-22/20261222_000958/client-01/events.jsonl
Next: run the missing event and re-verify

## Attempt

### 2026-12-22T00:15:46.803Z — lua-motion-impl

Source: proof (task-proof-39560dd244c2)
Hypothesis: verify proof task-proof-39560dd244c2 for lua-motion-camera
Result: fail
Build:  generation=1465
Run: 20261222_000958
First error: journal event predicate not found
Evidence: logs/2026-12-22/20261222_000958/client-01/events.jsonl
Next: run the missing event and re-verify

## Attempt

### 2026-12-22T00:15:47.572Z — lua-motion-impl

Source: proof (task-proof-fcd2c7c29af7)
Hypothesis: verify proof task-proof-fcd2c7c29af7 for lua-motion-animation
Result: fail
Build:  generation=1465
Run: 20261222_000958
First error: journal event predicate not found
Evidence: logs/2026-12-22/20261222_000958/client-01/events.jsonl
Next: run the missing event and re-verify

## Attempt

### 2026-12-22T00:15:48.368Z — lua-motion-impl

Source: proof (task-proof-a6ff80431e60)
Hypothesis: verify proof task-proof-a6ff80431e60 for lua-motion-creation
Result: fail
Build:  generation=1465
Run: 20261222_000958
First error: journal event predicate not found
Evidence: logs/2026-12-22/20261222_000958/client-01/events.jsonl
Next: run the missing event and re-verify

## Attempt

### 2026-12-22T00:15:49.174Z — lua-motion-impl

Source: proof (task-proof-8f320aca287a)
Hypothesis: verify proof task-proof-8f320aca287a for lua-motion-proof
Result: fail
Build:  generation=1465
Run: 20261222_000958
First error: journal event predicate not found
Evidence: logs/2026-12-22/20261222_000958/client-01/events.jsonl
Next: run the missing event and re-verify

## Attempt

### 2026-12-22T00:16:01.308Z — lua-motion-impl

Source: proof (task-proof-32f6233b997d)
Hypothesis: verify proof task-proof-32f6233b997d for lua-motion-policy
Result: pass
Build: game-dll-20261222T000901883904Z-a9952b generation=1465
Run: 20261222_000958
Evidence: logs/2026-12-22/20261222_000958/client-01/events.jsonl
Next: close the task with this proof

## Attempt

### 2026-12-22T00:16:02.258Z — lua-motion-impl

Source: proof (task-proof-c1caa5f8aa60)
Hypothesis: verify proof task-proof-c1caa5f8aa60 for lua-motion-camera
Result: pass
Build: game-dll-20261222T000901883904Z-a9952b generation=1465
Run: 20261222_000958
Evidence: logs/2026-12-22/20261222_000958/client-01/events.jsonl
Next: close the task with this proof

## Attempt

### 2026-12-22T00:16:02.791Z — lua-motion-impl

Source: proof (task-proof-a34e3d60097c)
Hypothesis: verify proof task-proof-a34e3d60097c for lua-motion-animation
Result: pass
Build: game-dll-20261222T000901883904Z-a9952b generation=1465
Run: 20261222_000958
Evidence: logs/2026-12-22/20261222_000958/client-01/events.jsonl
Next: close the task with this proof

## Attempt

### 2026-12-22T00:16:03.494Z — lua-motion-impl

Source: proof (task-proof-5f6d22aecb62)
Hypothesis: verify proof task-proof-5f6d22aecb62 for lua-motion-creation
Result: pass
Build: game-dll-20261222T000901883904Z-a9952b generation=1465
Run: 20261222_000958
Evidence: logs/2026-12-22/20261222_000958/client-01/events.jsonl
Next: close the task with this proof

## Attempt

### 2026-12-22T00:16:04.370Z — lua-motion-impl

Source: proof (task-proof-b0da77cc9a80)
Hypothesis: verify proof task-proof-b0da77cc9a80 for lua-motion-proof
Result: pass
Build: game-dll-20261222T000901883904Z-a9952b generation=1465
Run: 20261222_000958
Evidence: logs/2026-12-22/20261222_000958/client-01/events.jsonl
Next: close the task with this proof

## Agent suggestion

### 2026-12-22T00:17:13.612Z — lua-motion-impl

Final runtime proof recorded on generation 1465 (attempt game-dll-20261222T000901883904Z-a9952b, build-request-1255babb296d, DLL SHA-256 a23bc518a80970dd18234fcd2808c0b79517e008896d86d90457dfc1c0a6894a). Scenario ffatest_luau_motion_v1 PASS 17/17 on run 20261222_000958 (client/server journals logs/2026-12-22/20261222_000958/{client-01,server-01}/events.jsonl; screenshots in client-01/screenshots). Second-mode scenario ffatest_luau_motion_default_mode_v1 PASS 7/7 on run 20261222_001116 with zero motion/camera/anim policy events and zero crashes. Evidence evidence-83784260e84e; task proofs verified for policy, camera, animation, creation, proof; audit exempted. Clean post-teleport prediction: 36 one-second local.reconcile windows with corrections=0 and max error 0.000 m; only 3 teleport-boundary windows had soft corrections (max 6.895 m at spawn/teleport), 0 hard corrections overall. Speed: client player 6.507 m/s rev1 and 12.019 m/s rev2; server 6.411/11.767; crouch settled client 3.000/server 2.870 under crouch_speed=3.0. Pose: 3251 pose events across 16 actors on boy (abusiveboy) and girl GLB rigs (girllargev2/v3, demongirlv2), zero non-finite poses, 2186 transitions; demongirlv2 skips defend layer via layer_clip_missing; 10 clip_missing_on_rig fallbacks for non-ffatest avatars (monsterbrute/remote/empty). PlayerAnimation avg 0.054 ms/call, max 4.97 ms; client avg frame ~2.05 ms. Spec docs/specs/movement/luau-player-npc-motion.md updated with full ledger; headshot-ffa-luau.md updated. Working ffatest script restored to template hash 5efb2c8a0e799656277b2e9d0287eb6e01860629beb9cbac607350bab9670554. Gate 2 human visual review remains pending and is not claimed; exploratory local-avatar switch run 20261222_001417 was inconclusive because ffatest local role forces abusiveboy (no code change).

## Attempt

### 2026-12-22T00:17:39.987Z — lua-motion-impl

Source: proof (task-proof-05273cc15747)
Hypothesis: verify proof task-proof-05273cc15747 for lua-motion-proof
Result: pass
Build: game-dll-20261222T000901883904Z-a9952b generation=1465
Run: 20261222_000958
Evidence: logs/2026-12-22/20261222_000958/client-01/events.jsonl
Next: close the task with this proof

## Attempt

### 2026-12-22T00:17:55.860Z — lua-motion-impl

Source: proof (task-proof-f9d6be680928)
Hypothesis: verify proof task-proof-f9d6be680928 for lua-motion-proof
Result: pass
Build: game-dll-20261222T000901883904Z-a9952b generation=1465
Run: 20261222_000958
Evidence: logs/2026-12-22/20261222_000958/client-01/events.jsonl
Next: close the task with this proof

## Agent suggestion

### 2026-12-22T00:18:09.975Z — lua-motion-impl

Documentation and changelog finalized: docs/specs/movement/luau-player-npc-motion.md has the pinned runtime-proof ledger; docs/specs/gamemodes/headshot-ffa-luau.md records the ffatest runtime proof; changelog docs/changelog/2026-12-22/20261222_0020-luau-player-npc-motion-runtime-proof.md validated with changelog.py --validate. All six issue tasks are marked done with verified task proofs (audit exempted). Gate 2 human visual review remains pending; issue should stay open for that review.

## Agent suggestion

### 2026-12-22T00:43:35.878Z — lua-pose-clarify

User clarification ctx-36253025853a requests full Lua pose authoring and neutral standing with no default animation in ffatest. Track the shared animation capability under issue-aba1be512746 and R-LUA-MOTION-05 in docs/specs/movement/luau-player-npc-motion.md. Jason is a tentative mode-specific avatar choice.

## Agent suggestion

### 2026-12-22T01:00:49.934Z — procedural-animation-issue

Related procedural animation issue issue-00cc93774728. Expand ffatest with Luau-authored look tracking, planted-foot stepping and look-driven ragdoll motion. Reuse R-ANIM-LUA-01 and R-LUA-MOTION-05. Prior generation 1465 proves clip policy, not full procedural pose authoring. C++ raycasts and physics primitives are acceptable; model creation is deferred. See new issue for tasks and proof requirements.
