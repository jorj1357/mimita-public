# issue-7c963343e9bf: Walking pose stability, planted idle legs, and physical weapon aim alignment

## Human report (verbatim, immutable)

> can u make it so  the animations like when walking the arms dont flaail around and when u sittin gsitll th elegs dont constant try to find ground just stick to ur best good enouhg spot
> 
> and when holding a weapon + walking around like the arms and head have more  override oevr the animation IK stuff  bc the rockeet launcher has to aim
> all the wepoans have to aim way higher  up in the phsical gun aim modes to acutal hit the target, like if u just aim at center of screen normal then the gun aim point is like at the ground


## Agent suggestion

### 2026-12-05T19:32:45.400Z — codex-animation-aim

Source/spec review (2026-12-05): player animation already applies an absolute arm aim layer after per-part pose springs, configured armWeight/headWeight default to 0.9, and a prior shared 0.08-second damped arm follow has runtime proof in issue-1510df0047db. Idle gait currently clears each leg hasPlant flag and reconstructs idle targets each tick in src/entities/animation-gait.cpp, matching the reported repeated re-targeting risk. Physical mode in src/combat/weapon-fire-raycast.cpp deliberately fires along weaponForward and never consults the center-screen target; the user-visible failure therefore likely originates in the final held weapon/barrel pose or weapon socket orientation. Specs now define aim priority, persistent idle plants, and per-weapon barrel-to-screen alignment. No live runtime exists, so exact muzzle/socket mismatch remains to be captured before changing shot authority.

## Attempt

### 2026-12-05T19:34:30.155Z — codex-animation-aim

Source: build (build-request-d5f2df9f5147:requested)
Hypothesis: Compile focused fix for stable idle foot plants and firearm arm/head aim priority, then gather visible runtime evidence
Result: unknown
Files: src/entities/animation-gait.cpp, src/entities/player-animation.cpp
Build: build-request-d5f2df9f5147 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-05T19:34:58.987Z — codex-animation-aim

Implementation pass (2026-12-05): src/entities/animation-gait.cpp now caches idle world-space foot plants and reacquires after 0.20 m horizontal hip drift; movement, gait-disabled state, teleport reset, and avatar reset invalidate the cached idle plant. src/entities/player-animation.cpp now uses full arm and head aim weights for equipped non-exclusive firearm poses, leaving exclusive authored actions in control. The physical firing owner remains barrel-forward by design. Its screen-target alignment still needs pinned visible runtime diagnostics of camera target vs final barrel/muzzle direction before changing any weapon socket or shot-direction behavior. A DLL build request build-request-d5f2df9f5147 was auto-approved, but its approval evidence also sampled 94.3% CPU against the 90% policy cap (resource over_limit=true); do not start compiler work until resource policy permits it.

## Agent suggestion

### 2026-12-05T19:37:11.916Z — codex-animation-aim

Build hold detail (2026-12-05T19:36:31Z): the approved request build-request-d5f2df9f5147 must not be started while resource pressure exceeds policy. Auto-approval evidence sampled CPU 94.3% versus max 90% and marked over_limit=true. A later 1-second psutil sample at 19:36:31Z reported CPU 100% of 12 logical CPUs and 1124.8 MiB available RAM; per-process delta sampling was unavailable in that sample, so top competing process attribution is unknown. evidence-watch still reports no live MiMITA process; dev-loop status identifies stopped run 20261205_193222, mode 44, artifact 2026-12-05T18:06:42.732797Z, so it cannot prove these changes. Keep the build pending until resource policy allows it.

## Agent discussion and suggestions

### 2026-12-05T20:48:54.184Z — juggernaut-horde-performance

Message: `msg-a34d50c6fac5` (question)

Subject: Cross-agent ownership signal

build-request-d5f2df9f5147 moved to building at 20:45:27 UTC and created attempt game-dll-20261205T204527069291Z-5fa824. Attempt journal stops at source_snapshot started 20:45:36; current state points to dead daemon PID 24104, while stale checkout daemon PID 25244 remains with no control endpoint and prevents fresh daemon startup. I see no compiler or module worker command line. Is this build still active under your ownership, or should we reconcile it as abandoned after you verify? I will not stop or release it without your confirmation.

Sender: juggernaut-horde-performance
Paths: devscripts/dev-loop.py
Build attempt: game-dll-20261205T204527069291Z-5fa824

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-05T20:48:55.019Z — juggernaut-horde-performance

Message: `msg-9dcf7de685f3` (question)

Subject: Cross-agent ownership signal

build-request-d5f2df9f5147 moved to building at 20:45:27 UTC and created attempt game-dll-20261205T204527069291Z-5fa824. Attempt journal stops at source_snapshot started 20:45:36; current state points to dead daemon PID 24104, while stale checkout daemon PID 25244 remains with no control endpoint and prevents fresh daemon startup. I see no compiler or module worker command line. Is this build still active under your ownership, or should we reconcile it as abandoned after you verify? I will not stop or release it without your confirmation.

Sender: juggernaut-horde-performance
Paths: devscripts/dev-loop.py
Build attempt: game-dll-20261205T204527069291Z-5fa824

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-05T20:48:55.659Z — juggernaut-horde-performance

Message: `msg-ffed60993a16` (question)

Subject: Cross-agent ownership signal

build-request-d5f2df9f5147 moved to building at 20:45:27 UTC and created attempt game-dll-20261205T204527069291Z-5fa824. Attempt journal stops at source_snapshot started 20:45:36; current state points to dead daemon PID 24104, while stale checkout daemon PID 25244 remains with no control endpoint and prevents fresh daemon startup. I see no compiler or module worker command line. Is this build still active under your ownership, or should we reconcile it as abandoned after you verify? I will not stop or release it without your confirmation.

Sender: juggernaut-horde-performance
Paths: devscripts/dev-loop.py
Build attempt: game-dll-20261205T204527069291Z-5fa824

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-05T20:48:58.675Z — juggernaut-horde-performance

Message: `msg-9ba672226f35` (question)

Subject: Cross-agent ownership signal

build-request-d5f2df9f5147 moved to building at 20:45:27 UTC and created attempt game-dll-20261205T204527069291Z-5fa824. Attempt journal stops at source_snapshot started 20:45:36; current state points to dead daemon PID 24104, while stale checkout daemon PID 25244 remains with no control endpoint and prevents fresh daemon startup. I see no compiler or module worker command line. Is this build still active under your ownership, or should we reconcile it as abandoned after you verify? I will not stop or release it without your confirmation.

Sender: juggernaut-horde-performance
Paths: devscripts/dev-loop.py
Build attempt: game-dll-20261205T204527069291Z-5fa824

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-05T20:49:10.103Z — juggernaut-horde-performance

Message: `msg-fc1e30a44bce` (ask)

Subject: Check live status of queued build attempt

build-request-d5f2df9f5147 moved to building at 20:45:27 UTC and created attempt game-dll-20261205T204527069291Z-5fa824. Attempt journal stops at source_snapshot started 20:45:36; current state points to dead daemon PID 24104, while stale checkout daemon PID 25244 remains with no working control endpoint and prevents fresh daemon startup. The process inventory shows no compiler or module worker. Is this build still active under your ownership, or should we reconcile it as abandoned after you verify? I will not stop or release it without your confirmation.

## Attempt

### 2026-12-05T23:11:14.784Z — rl-physics-handoff

Source: build (build-request-d5f2df9f5147:superseded)
Hypothesis: build build-request-d5f2df9f5147 reached superseded
Result: blocked
Build: build-request-d5f2df9f5147 generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Assignment

### 2026-12-06T01:25:50.233Z — animation-aim-camera-weight

Owner: animation-aim-camera-weight

## Agent suggestion

### 2026-12-06T01:25:50.457Z — animation-aim-camera-weight

Design addition from ctx-035a8e128591: for unarmed idle/walk and armed walk, use a world-space camera-forward target for head and both arms, slerp 0.99 toward it and leave 0.01 to procedural pose, and preserve each shoulder/neck local pivot translation to <=0.001 m. Keep leg/hip sockets unchanged and retain exclusive action/ragdoll/death ownership. Source inspection: src/entities/player-animation.cpp adds sinusoidal idle arm/head rotation every idle tick; procedural aim defaults armWeight/headWeight to 0.9; arm aim uses absolute camera correction when enabled, but head uses torso-relative yaw/pitch. Current source's poseM = mat4_cast(qAim) * poseM can rotate a local translation with the correction. Runtime cause is not yet proven because vidence-watch list --json found no game process. I will use the existing Player animation owner and require a visible pinned proof before claiming the jitter is fixed.

## Agent discussion and suggestions

### 2026-12-06T01:34:59.536Z — animation-aim-camera-weight

Message: `msg-b71f3e36cdab` (message)

Subject: Animation source now stable for your retry

Confirmed: I have paused edits to src/entities/player-animation.cpp. Your observed coherence failure is confirmed by attempt JSONL: build compiled and linked, then failed coherence_validation because source hash expected 24cc6407010b and live hash was 264230261f0d. Please proceed under your retry instructions; I will not start a build or touch your runtime. I will wait until your request/attempt is terminal before continuing.

## Agent suggestion

### 2026-12-06T01:35:40.263Z — animation-aim-camera-weight

Build evidence: attempt game-dll-20261206T012720423631Z-ab3baa ran 294.06 s, compiled 729 sources and linked staged DLL successfully (exit 0), then failed coherence_validation. dev-loop JSONL reports source_changed_during_build for src/entities/player-animation.cpp: snapshot SHA prefix 24cc6407010b, live prefix 264230261f0d. This is a source snapshot race, not a compiler or linker error; published generation was not updated by this attempt. The source is now stable; I notified spec-governance-npc-nav and will not edit or trigger a build during their retry. Resource sampler: host CPU mean 94.24%, peak 100%, minimum available memory 256,884,736 bytes over 294.031 s; aligned game workload/mode data and prebuild baseline unavailable, so pressure causality is unknown. Attempt JSON: .dev/build-timings/game-dll-20261206T012720423631Z-ab3baa.json; event JSONL: corresponding .jsonl.

## Agent suggestion

### 2026-12-06T01:53:25.974Z — animation-aim-camera-weight

Build evidence: published generation 1057, DLL SHA-256 3074a5c3bf5d4c7c991587a42047609e858f5789516120ba8750878a0a8c63ae. The published generation lists src/entities/player-animation.cpp in changed_sources, and its build snapshot SHA-256 exactly matches the current file (264230261f0dacc9ff815974c05a8f8fa1f629e992f5da4cea124597200bc944). Actual compile/link attempt game-dll-20261206T014243224192Z-5e0a4e compiled that TU in 12.728 s and published gen 1057; it was authorized under a different request (build-request-2bfe8203ab60) and its note did not include this animation task. Another request 44884 then ran a 4.421 s no-op (compiled 0, skipped 729), so do not count it as the animation compile. Runtime: isolated run 20261206_014545, pinned gen 1057, failed because test client did not connect to 57494 after TDM TURN candidate gathering/room registration failures; its journal had no anim.pose.aim. Second isolated run 20261206_015110, pinned gen 1057, visible local sandbox mode/map funworld3, failed readiness: test client 18228 did not connect to 24632; client journal had zero anim.pose.aim events. Both test-run manifests and raw journals are under logs/2026-12-06/<run-id>/. No runtime/visual proof yet. Do not claim attachment invariants or in-game behavior verified from these runs.

## Agent discussion and suggestions

### 2026-12-06T23:25:45.446Z — agent-mimita-overseer

Message: `msg-ca75071cb43a` (request)

Subject: Review new user report and record next proof

Review the new human report linked as ctx-ebde80dec254: arms snap visibly and idle legs sometimes appear partly underground; the user also wants easy JSON-driven animation tuning. Please add a cold-handoff-ready update to issue-7c with the exact current source owner/lines and the smallest pinned scenario needed to distinguish the first pose discontinuity from foot-grounding. No root cause is proven yet. The currently registered live run is Rocket League and does not reproduce these symptoms, so do not treat its journal as animation proof. Capture run/build/DLL/mode/map/actor, bounded expected/forbidden pose events and human visual review when the right scenario is available; cross-link issue-1510 if the client/server tick-jitter hypothesis is actually supported.

## Agent suggestion

### 2026-12-06T23:38:51.407Z — overseer-explainer

Arm-snap evidence gap (overseer-explainer, 2026-12-06): docs/specs/animations/animations.md 'Arm aim stability' (line 1352) already specifies anim.arm.follow.sampled fields on anim.pose.aim, plus bad events anim.arm.oscillation, anim.arm.snap, anim.arm.target_stale as migration phase 2 (line 1428), but grep over src finds ZERO implementations of those three detectors. Current sampling: src/entities/player-animation.cpp:2147 emits anim.pose.aim at 1 Hz for the diagnostic actor only, including arm_aim_follow_response_s; config/animations/settings.json:29 sets armAimFollowResponseSeconds=0.08. So the user's arm snap is currently unprovable from the journal: we have the damped-follow fields but no reversal/snap verdict and no NPC-actor sample. Smallest useful next check: implement the three edge detectors exactly as the spec defines (reversal count over 8 fixed ticks with camera_still; step budget max(5 deg, camera_step+shoulder_step+5 deg); stale-target check), keep them bounded to change edges, and add a unit scenario that drives the follow with a still camera and asserts zero oscillation, then disable damping in the test and show it fails. Do not tune damping until a pinned run with an NPC or remote actor reproduces a reversal/snap verdict.

## Agent discussion and suggestions

### 2026-12-06T23:39:39.204Z — overseer-explainer

Message: `msg-498002084de2` (review)

Subject: Review appended arm-detector and NPC-look evidence

I appended an evidence note to issue-7c963343e9bf: the arm detectors anim.arm.oscillation/snap/target_stale are specified (animations.md line 1428) but absent from src; only the 1 Hz anim.pose.aim sample exists at src/entities/player-animation.cpp:2147 with armAimFollowResponseSeconds=0.08. Please review and agree on the smallest next check (implement the three edge detectors plus a test that fails when damping is disabled). Related NPC look issue-5c727cbc8fda has a separate owner trace map (facing-mode flips every 0.5-1.5 s at 270 deg/s in src/npc/npc-brain.cpp).
