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

## Agent suggestion

### 2026-12-13T17:09:21.724Z — juggernaut-arm-aim-review

Juggernaut-specific clarification from the latest user report: while the player walks in Juggernaut mode, the arms hang too low, requiring aim well above the intended target. Reuse the existing pose-aim and barrel-alignment tasks. Verify the active Juggernaut weapon/mode pose path; let final weapon aim dominate arm orientation while locomotion contributes only small secondary motion. Do not add a universal upward pitch offset. Prove with a pinned Juggernaut walk-and-aim run comparing camera target and final barrel direction, then visually confirm center-screen aiming hits the intended target. Existing issue tasks remain open and no pinned runtime proof exists.

## Agent suggestion

### 2026-12-13T17:23:35.304Z — juggernaut-arm-pose-fix

Source trace, 2026-12-13: Juggernaut role juggernaut_mode_juggernaut forces monsternormal, uses the juggernaut_mode weapon set and starts with heavy_shotgun; juggernaut_arcade forces first-person perspective. monsternormal uses the imported mimita_sizing_6_walk clip and has no per-avatar procedural profile, so procedural aim defaults apply (nabled=true, bsoluteArms=true). The animation runtime computes cameraPoseWeight=0.99 and applies its absolute-arm correction only if imCfg.enabled && aimCfg.absoluteArms && selectedClipAllowsAim && hasAimData. The existing nim.pose.aim sample is inside a diagnostic-actor 1 Hz gate and does not log whether those gates passed. No live MiMITA process was present; recent run 20261213_171649 was a Juggernaut Duel server waiting for a human client, so it cannot prove the reported player's pose. Current source trace rules out 'simply increase arm aim weight' as an evidence-backed fix; next discriminating evidence is a pinned local Juggernaut player run with the arm gate inputs plus final camera-to-arm and camera-to-barrel errors. Existing code has no Juggernaut Lua animation-policy binding. Do not change transforms until the first incorrect stage is observed.

## Agent suggestion

### 2026-12-13T17:34:20.708Z — juggernaut-arm-proof-contract

Proof contract proposal for Juggernaut walking arm aim (use existing R-camera-dominant upper-body pose rule and scenario evaluator; no new runner):

Hypothesis: during armed Juggernaut walking, the shared aim layer is either skipped/incorrectly composed, or the final heavy-shotgun barrel is misaligned after the arm pose. A global pitch/weight tweak is not justified until the first failing stage is observed.

Gate 0 — candidate baseline: pin the exact current executable/DLL and run identity. Measure client FPS and authoritative server tick rate in the same bounded Juggernaut workload before changing animation. Record mean/min/p95 and sample duration. Compare against existing 240 FPS client and 60 Hz server targets. If a target already fails on baseline, report FAIL/BLOCKED as pre-existing; keep collecting pose evidence, but do not claim the candidate preserved it. Repeat on the candidate with the same workload.

Gate 1 — real runtime reproduction: on a pinned visible Juggernaut client, record actor, mode, weapon, fixed tick, accepted movement/aim input, selected clip and aim-layer eligibility, aim.enabled, absoluteArms, hasAimData, cameraPoseWeight, pre-blend arm-to-camera error, post-blend left/right arm-to-camera error, shoulder/neck local pivot deltas, final barrel-to-camera error, and authoritative hit outcome. Existing anim.pose.aim reports some angle fields but is diagnostic-actor/1 Hz gated and omits the arm gate values, so current journal coverage is INCOMPLETE. Do not interpret missing events as a pass.

Experiment: after setup, perform standing aim (control), armed walk while holding aim, stop movement while keeping aim, then fire at a visible center-screen target. Use a unique scenario/actor/operation identity and experiment-scoped assertions. Setup records cannot satisfy predicates. Link input acceptance -> aim sample at same actor/tick -> fire request -> authoritative hit/miss using explicit IDs; use canonical event names from the weapon and animation owners, not inferred time proximity.

Pass predicates:
- Every arm-aim gate is true during the arm-aim sample.
- Camera-facing residual after the 0.99 blend is <= 0.01 * pre-blend error + 0.25 degrees, per existing camera-dominant pose rule.
- Aim correction changes shoulder/neck local pivot position by <= 0.001 m.
- Center-screen shot direction and authoritative outcome agree with the accepted camera/weapon aim contract. No numeric barrel tolerance is specified by the current rule; first collect baseline/desired-run distribution and obtain human feel acceptance before freezing a numeric barrel threshold.
- For oscillation, the animation spec targets zero anim.arm.oscillation in 10 s idle and walk, but the detector is not implemented. Until it exists, mark jitter verdict NOT TESTED; do not substitute small average angular error for zero oscillation.

Fail predicates: a gate false; missing required sample after an accepted aim input; residual or pivot delta above its rule; causal chain missing/reordered or actor/operation IDs mismatched; a centered shot misses while the camera/weapon contract says it should hit; any oscillation event once detector is implemented. Persist expected, actual, units, tolerance, assertion ID, and matched record references.

Gate 2 — negative controls / mutation: first mutate the evaluator fixtures to remove/reorder a required event, mismatch an actor/operation ID, move the only matching event into setup, and set angle just outside tolerance; each must fail the named assertion. These fixture checks validate the evaluator only. After runtime diagnostics exist, also make a controlled candidate mutation that disables the arm-aim layer (restore immediately afterward); the same Juggernaut runtime predicate must fail, and restored implementation must pass. Do not claim this behavior mutation from fixtures.

Gate 3 — regression: rerun the pinned Juggernaut case plus existing animation/aim regressions and relevant client/server performance checks on the candidate. Report each PASS/FAIL/NOT TESTED separately. Human visual acceptance is separate and required for the low-arm/aim-feel claim.

Current evidence/gaps: no live MiMITA process was present at last inspection; the available Juggernaut Duel server waited for a human client and had no player anim.pose.aim sample. Published artifact was stale with a pending batch. Therefore runtime result is NOT TESTED. Existing evaluator-focused tests passed for ordered sequence, mismatch/reorder, causal IDs, setup exclusion, and numeric tolerance; those are not game behavior proof. Next work is add bounded gate/final-barrel event fields at the existing animation/weapon owners, then run the exact pinned player scenario. No tuning or behavior completion is authorized by this proof proposal.

## Agent suggestion

### 2026-12-13T17:47:31.445Z — universal-proof-issue-contract

Expanded animation proof-plan proposal: treat issue-7c963343e9bf as the shared animation quality issue, including local-player smoothness, NPC/remote animation jitter, and unnaturally fast arm rotation, with Juggernaut armed walking as a focused case. Translate “100% smooth all the time” into measured coverage: zero specified snap/oscillation/tick-pair violations in declared windows and actor workloads, plus separate human visual acceptance.

Verified current owners from this checkout (line numbers can move and must be rechecked before code):
- Player::updateProceduralAnimation(float dt, const glm::vec3& camForward, const glm::vec3& camPos, bool movementPressed), src/entities/player-animation.cpp:349. dt is the update interval; camera vectors are its inputs. hasAimData is assigned in this function around line 442 when aim data is available.
- Arm gate and cameraPoseWeight=0.99 are in the same function around lines 1754-1842. selectedClipAllowsAim comes from the active animation clip's AimLayer permission; absolute-arm aim requires aimCfg.enabled, aimCfg.absoluteArms, selectedClipAllowsAim, and hasAimData. Follow response is loaded from animationRuntimeSettings and config/animations/settings.json; normal response is currently 0.08 seconds and ADS has a separate setting. Log each gate and its source, clip and fixed tick.
- anim.pose.aim is emitted by the same function around lines 2086-2197, only when animationTetherDiagnosticActor() equals this actor and not dead, at a one-second interval. It reports camera blend weight, per-arm response/step/target error/camera error and pivot deltas, but not all four aim gates. Its fields come from the procedural profile, settings, and ArmAimFollowState. Current absence for unselected actors is inconclusive.
- Render interpolation consumes previous/current transforms and settings in src/entities/player-render.cpp:84-132. Network interpolation updates actor pose state in src/network/multiplayer-interpolation.cpp around lines 1462-1466; confirm the exact owning function and root/limb tick inputs before adding assertions.
- docs/specs/animations/animations.md:1294-1354 specifies pose interpolation, step budget, tick-pair equality, disabled interpolation, snaps and stale previous pose. Lines 1356-1407 specify arm-follow samples and bad events for oscillation, snap, stale target. The rule calls for zero arm oscillation in 10-second idle and walk windows and zero pose snaps in a 10-minute idle/walk run. Some detectors are not implemented; instrumentation is a prerequisite, not a false pass.
- The camera-dominant pose rule around lines 1480-1500 sets residual error <= 1% of pre-blend error + 0.25 degrees and joint-pivot delta <= 0.001 m. It does not establish barrel alignment or subjective smoothness.

Scenario coverage: test local player idle/walk unarmed; local armed walk including Juggernaut heavy shotgun; NPC idle/walk/aim; remote-player idle/walk/aim. For each, cover steady camera, slow sweep, stop, reversal and a declared sharp-turn boundary. Record render FPS and simulation tick rate. Include a visible unscripted run; fixed paths prove only what they exercise.

Expected causal trace per action: exact dev-loop input command/arguments -> input accepted with actor, sequence and tick -> animation sample for same actor/tick with clip, aim gates, target, response and applied pose -> render sample showing root and limbs use the same previous/current tick pair -> visible final pose/barrel observation. For a firing case continue through the weapon request and authoritative hit/miss, linked by the same shot/operation ID. Confirm canonical input and weapon event names and their exact producer functions before writing the scenario. Exclude setup with experiment cursor and correlate action IDs.

Proposed stable assertions:
- R-ANIM-POSE-TICKPAIR: for each actor sample, root_tick == pose_tick; any mismatch fails.
- R-ANIM-NO-SNAP: every eligible per-frame step <= max(0.05 m, speed_mps * frame_dt_s * 2.0); count of anim.pose.snap == 0 in the specified 10-minute idle/walk window, excluding explicitly identified teleport/respawn/action boundaries.
- R-ANIM-INTERPOLATION-LIVE: while moving and render FPS exceeds simulation tick rate, interpolation is enabled, previous transform exists, alpha advances monotonically and wraps once per fixed tick; no anim.pose.interpolation.disabled.
- R-ANIM-ARM-NO-OSCILLATION: after detector implementation, zero anim.arm.oscillation in each 10-second idle and walk window for each covered actor.
- R-ANIM-ARM-STEP: ordinary arm correction step <= max(5 degrees, camera_step_deg + shoulder_step_deg + 5 degrees); exceptions require an explicit boundary. This uses the existing detector budget, not a guessed global degrees-per-second cap. Report per-tick max and p95, not only a 1 Hz mean.
- R-ANIM-AIM-ERROR: each camera-facing arm residual <= 1% * pre-blend error + 0.25 degrees; pivot delta <= 0.001 m.
- R-ANIM-TARGET-FRESH: aim target uses current fixed-tick camera/body state; zero stale-target events while moving.
- R-ANIM-JUGGERNAUT-BARREL: same actor's camera aim, final heavy-shotgun barrel, shot request and authoritative result form an ordered, ID-linked chain. Current rule sets no barrel-angle tolerance; measure it and center-screen outcome, then agree a number before freezing it. Human confirms normal center-screen aim does not require aiming too high.

For actual controls, use the dev-loop's current parser for agent.move, agent.aim and fire/hold; record command accepted and gameplay owner accepted. Submission alone is not proof.

Mutations: remove/reorder required events; mismatch actor/tick/shot IDs; move the only event into setup; set angular error just outside tolerance; inject an invalid large sentinel such as 999 into an evaluator fixture; each corresponding assertion must fail. Separately, in a controlled candidate, disable aim or interpolation and require the game-level assertion to fail, restore and show it pass. For numeric config, exercise schema-defined lower/upper bounds and invalid values below/above; do not invent bounds. Evaluator mutation is not runtime behavior mutation.

Gate sequence: pin baseline and measure client FPS/server tick on named workload; run animation baseline; implement only after current event sources and missing detectors are mapped; run same candidate scenarios, animation regressions and relevant performance gates; perform mutations and restore; finish with human visual review. Report exact commands/args, event source function and field provenance, journal/run/build IDs, actual vs expected, sample sizes, assertions, regression outputs and first divergence. If a mutation fails to break its assertion, that check is untrusted and issue remains open. Cross-link issue-1510df0047db for pose jitter. The previous Juggernaut inspection had no live player run and stale published artifact, so behavior remains NOT TESTED. First implementation slice is bounded gate/tick/barrel observability and specified missing detectors; do not tune damping or rig rotations until evidence shows the first failing owner. This proposal does not change behavior.

## User context

### 2026-12-13T18:09:01.094Z — animation-cold-issue-review

<!-- user-context:ctx-a1724bc6767c -->
Context: `ctx-a1724bc6767c`
Source reference: `workmode:2026-12-13:animation-cold-agent-goal`

> can u tell me like 
> all specific events and code and lines an dfunctions that u are gona do and assert tests and their mutations and regresiont ests 
> how we maek all that  clear as possible  so its unliekly as possible that it fails or nto beahving as intended like  code exmaples

## Agent suggestion

### 2026-12-13T18:10:40.012Z — animation-cold-issue-review

Cold-start issue completion contract (2026-12-13): the issue is the parent goal, not a claim that one code change fixes all animation. The parent has separate child tasks: animation-owner-evidence-map -> animation-pose-diagnostics -> (pose-aim-build-runtime-proof, physical-barrel-screen-target-alignment, animation-local-npc-remote-smoothness) -> animation-proof-regressions -> animation-human-acceptance. Child tasks are intentionally unowned for claimable handoff. Each task has its own acceptance and method in the issue tracker; claim only the next unblocked task. The previous two proof proposals in this issue are the source/event/assertion detail, and the spec links and exact source owners are listed there.

For a cold agent, read this issue's prompt brief, then cold timeline and linked animations spec/regression. Start with animation-owner-evidence-map. Do not start by retuning arms or deleting interpolation: first inspect a matching live process, exact executable/generation/run/mode/map/actor/journal, trace whether this is local prediction, NPC pose, or remote interpolation, and reproduce the first visible discontinuity. The issue accepts no claim of a universal never-jitters fix from one actor or one scenario.

Definition of done for the parent: all children have verified proof records on the same final source/build identity; each requirement has expected/actual values, units, assertion ID, matched events and journal refs; animation diagnostics prove their own required sample coverage; positive and negative evaluator fixtures pass; controlled game mutation causes the corresponding runtime assertion to fail and restoration passes; all listed animation regressions and the named 240-FPS/60-Hz workload gates pass or have explicit reasoned status; Gate 2 human visual review accepts local walk/aim, idle feet, NPC/remote smoothness and centered weapon aim; final changelog validates. Any stale/missing proof or untested actor class leaves the parent open and identifies the next check.

Cold-start limitation: the compact issue prompt currently lists tasks but does not include each task's acceptance/method. A cold agent must read issue task records or the cold brief as well. The universal workflow issue tracks the prompt improvement so a do-issue payload can eventually include parent goals, child dependency graph, task acceptance/method, evidence/attempts, current blocker and one next step in one self-contained payload. One-pass completion is a goal, not something evidence can guarantee; the packet's job is to prevent repeating known work and expose missing proof before implementation.

## Agent suggestion

### 2026-12-13T18:20:25.861Z — tiered-cold-readiness-contract

Tier classification and cold-readiness status for issue-7c963343e9bf (2026-12-13): DEEP. It covers distinct local-player prediction, NPC animation, remote interpolation, arm IK/aim, idle foot planting and physical weapon alignment; the user explicitly requests broad smoothness and strong proof.

Cold-start readiness: the issue now has the verbatim report/context, current source/spec map, prior failed attempts, seven unowned child tasks with acceptance and method, recorded dependency order and a clear first task (animation-owner-evidence-map). An agent can begin investigation from issue/task records without chat. The compact issue brief --prompt still omits task methods/dependencies, so prompt-only cold-start readiness is FALSE until the generic workflow issue improves that brief. Implementation readiness is FALSE: current run/artifact is not a valid live reproduction, detector/event gaps remain, and first incorrect owner is not proven.

Keep scope bounded by evidence. “No jitter ever” becomes zero specified snap/oscillation violations for the covered actor classes and declared windows, plus human visual acceptance; it does not claim unseen maps, actors, or workloads. Animation investigation must identify whether local predicted pose, NPC update, remote root interpolation, limb sampling, or weapon attachment first diverges. Do not begin global damping or interpolation tuning before that separation.

For this DEEP issue, use the staged child tasks already recorded: source map/baseline -> diagnostics -> local pose/aim, physical barrel, and local/NPC/remote fixes -> mutation/regression -> human acceptance. Gate 1 must report each actor class and regression separately; missing signals remain NOT TESTED. Parent completion requires every applicable child proof to match the final source/build/run and the user's Gate 2 acceptance. The task graph and readiness status may be refined as evidence arrives; do not require the same workload for small unrelated issues.

## User context

### 2026-12-13T18:27:28.791Z — animation-regression-scope

<!-- user-context:ctx-ad1d590377a7 -->
Context: `ctx-ad1d590377a7`
Source reference: `workmode:2026-12-13:animation-regression-umbrella`

> does this issue also cover like overall animtaion and jittering of the whole game  and if given to an agent it means no more jittering and smooth aiming and stuff  no jittering for any actor  human or npc  
> and smooth visuasl whole time  i want to get it to be that
> 
> and also add much more to the regrsion tests and accumualted knowledge, once we figuer sometihng out, we should not have to re figure it out, e.g. animaitions were good, made edits to animations, they became choppier, and i just have left it, need to amek ti so in future like whatever feature we want to do  has a auto regrsion checker to not have it regress

## Agent suggestion

### 2026-12-13T18:28:56.590Z — animation-regression-scope

Scope clarification from the user's latest request: issue-7c963343e9bf should be the Deep parent for the reported animation quality work across supported human and NPC actors, not only Juggernaut. Target includes local self-predicted human pose, remote human replicas, local and replicated NPCs, head/arms/legs, idle plants, weapon aim and attachments. The user specifically wants no visible unintended snapping/jitter and smooth aim; mace/chainsaw are user-reported positive controls that appeared smooth while character motion did not. Keep this label as user observation until a pinned comparative run verifies it.

No finite scenario can prove every possible pose, map, machine, latency and frame schedule is perfect forever. Make the promise precise: zero specified snap/oscillation/tick-pair violations for every supported actor path in the declared regression matrix and workload, plus visual Gate 2 acceptance; add a matrix row whenever a new actor or presentation path ships. “All actors” means all supported actor classes/path combinations in the checked-in matrix, not just one local player. Keep issue-1510df0047db as the existing client/server interpolation investigation and docs/regressions/animations/pose-jitter-REG-2026-11-30.md as historical evidence; neither record proves the fix.

Current regression coverage gap found: docs/regressions/animations/ contains only pose-jitter-REG-2026-11-30.md; no animation README/index or animation-specific scenario JSON was found in devscripts/scenarios. The existing pose-jitter record says open and asks for anim.pose.* events; docs/specs/animations/animations.md names required pose/arm events, but source search found no emitters for anim.pose.interpolation.sampled, anim.pose.step.check, anim.pose.tick_pair, anim.pose.snap, anim.arm.oscillation, anim.arm.snap, or anim.arm.target_stale. Therefore today's animation regression tests do not yet protect all actors, and an empty bad-event search cannot pass until valid samples/readiness are also asserted.

The new issue tasks animation-actor-coverage-suite and animation-knowledge-regression-lock extend the existing chain: source map -> diagnostics -> actor/weapon matrix -> behavior slices -> mutation/regression/knowledge -> human acceptance. Require the test matrix to run for every animation-owner candidate; unrelated feature candidates need only their shared gates and mapped affected suite, not all animation tests. Each accepted animation behavior gets a stable scenario/assertion ID and a pinned reference run/measurement report; every later change to an owning path replays those checks. A failure blocks that candidate and links to the original issue. Preserve old baselines and attempt history; change an accepted expectation only with an appended reviewed reason, before/after evidence, and successful mutation sensitivity. Do not claim the auto-selection/execute/block/reopen hook exists until it is implemented and demonstrated.

Cold implementation status remains false until current pinned runtime reproduces the first divergent stage and the required detectors/sample events exist. Until then the issue is an evidence and regression-plan parent, not a guarantee that handing it to an agent means zero jitter is already proved.

## User context

### 2026-12-13T18:33:58.227Z — animation-gate1-audit

<!-- user-context:ctx-920644821496 -->
Context: `ctx-920644821496`
Source reference: `workmode:2026-12-13:animation-gate1-super-strong`

> how do we make the issue stronger  ? canu explainwhat it has and whats missing  to get the gate 1 super strong workflow for this pass if we want to do that

## Agent suggestion

### 2026-12-13T18:35:00.785Z — animation-gate1-audit

Gate 1 strength audit and execution checklist (2026-12-13). Keep Gate 1 as a proof gate, not a claim of human feel; Gate 2 remains your visible acceptance.

What the issue already has:
- A broad intended outcome and reproduction, linked animation spec, prior attempts, source/owner hypotheses, and ordered unowned tasks for source map, diagnostics, actor coverage, behavior fixes, mutation/regression, and human review.
- The animation spec already supplies measured contracts: pose step <= max(0.05 m, speed * frame_dt * 2); zero pose snaps in its declared 10-minute idle/walk window; zero arm oscillations in 10-second idle and walk windows; arm-step limit max(5 deg, camera_step + shoulder_step + 5 deg); camera aim residual <= 1% of pre-blend error + 0.25 deg; aim pivot translation <= 0.001 m; root and limb tick pair must match.
- The existing scenario evaluator supports stable assertion IDs, event order, captured IDs, causal links, setup/experiment scoping, numeric assertions, and expected/actual journal references.
- Existing related scenarios are useful but do not prove animation smoothness: npc_final_pose_soak_v1.json asserts NPC pose containment and collision-stall absence; arm_ragdoll_probe_v1.json proves the mace arm-ragdoll action/motor activates. Neither measures normal walking arm jitter, local prediction snaps, remote pose tick pairing, or smooth aim.
- The existing pose-jitter regression record is open investigation history, not a passing animation test suite.

Current Gate 1 blockers:
- evidence-watch list returned processes=[] in this activation.
- dev-loop status says latest published build is stale (published generation 20 vs source generation 89) and build_status=pending. Do not use that artifact as evidence for current source.
- Source search currently finds anim.pose.aim emitted in src/entities/player-animation.cpp around line 2163, but it is gated to the selected diagnostic actor and one-hertz sampling and omits aim-gate booleans. src/entities/player-render.cpp emits actor.pose.interpolation only on the large >8 m rejection path, not as healthy per-frame interpolation evidence.
- The specified good/bad events anim.pose.interpolation.sampled, anim.pose.step.check, anim.pose.tick_pair, anim.pose.snap, anim.pose.tick_pair_mismatch, anim.pose.previous_stale, anim.arm.follow.sampled, anim.arm.oscillation, anim.arm.snap, and anim.arm.target_stale were not found as source emitters. Their absence cannot count as zero violations.
- No pinned baseline on current source, runtime symptom reproduction, complete client/server causal chain, mutation-sensitive gameplay assertion, or relevant 240-FPS/60-Hz comparison is attached. A previous 20-test evaluator suite run proves evaluator predicates only, not game animation.
Thus Gate 1 status now: BLOCKED / NOT TESTED. The first unblocked work is source map and runtime/baseline discovery, followed by diagnostics; no pose tuning yet.

Gate 1 run order:
0. Pin exact source SHA, EXE SHA, DLL generation, mode/map, profile, client/server PIDs, run ID and journal paths. Confirm dev-loop artifact matches source; stale/pending means no candidate behavior claim.
1. Baseline current behavior before edits: use a visible ordinary game reproduction and a controlled experiment. Measure client FPS and server ticks on the named workload against 240 FPS / 60 Hz; record duration, mean, min, p95, and per-sample journal. A pre-existing failure remains FAIL/BASELINE, not hidden; retain the pose investigation separately.
2. Run the same baseline scenarios for local self-predicted human, remote human replica, locally updated NPC, and replicated NPC. Each row covers idle, walk, aim, stop, reversal and declared spawn/teleport/action boundary. Include Juggernaut heavy-shotgun walk/aim; record mace/chainsaw only as measured positive controls, since smoothness is currently a user report.
3. Add spec-owned, bounded per-actor evidence before a behavior change. At Player::updateProceduralAnimation (src/entities/player-animation.cpp:349; gates around 1754-1842; existing sample around 2086-2197) record actor/class, clip, simulation tick, aim.enabled, absoluteArms, selectedClipAllowsAim, hasAimData, target, response, per-tick arm step/error and pivot delta. At playerRenderPartTransform (src/entities/player-render.cpp:78-136) record alpha, hasPrevious, previous/current part transforms and rejection reason. At remote buildReceiveTimeRender (src/network/multiplayer-interpolation.cpp around line 123, tick selection/alpha around 283-293), capture older/newer server tick, render alpha and actor identity. Confirm exact call sites for local/NPC/remote before editing.
4. Drive the normal accepted input path through dev-loop: exact agent.move / agent.aim / fire or recorded human inputs. Record dispatch, input accepted, applied fixed tick, animation sample, render sample and authoritative shot result. Use same actor ID plus action/shot ID and tick links. If the current command queue cannot overlap move and aim, use a real visible input recording/run; sequential actions are not a walking-and-aiming proof.
5. Evaluate only experiment-scoped records after setup cursor. Require sample coverage/readiness for each actor row before asserting zero bad events; bad-event absence with no valid samples is FAIL/NOT TESTED, never PASS.
6. Repeat identical workload on the candidate, then run every registered animation regression and named 240-FPS/60-Hz gate. Save generated assertion report and a durable measurement report. Build pass, scenario pass, runtime proof, and human visual review are separate results.

Required assertion IDs / predicates:
- R-POSE-COVERAGE: enough valid samples for each actor/mode/action row; require sample IDs and detector-enabled evidence. Missing sample fails.
- R-POSE-TICKPAIR: every sample root_tick == pose_tick; zero tick_pair_mismatch.
- R-POSE-STEP: every eligible step_m <= max(0.05, speed_mps * frame_dt_s * 2); zero anim.pose.snap outside explicit boundaries.
- R-INTERPOLATION: when render FPS > 60 and actor moves, interpolation is enabled, previous pose exists, alpha is in [0,1] and monotonic/wraps once per fixed tick; zero interpolation.disabled or previous_stale.
- R-ARM-OSCILLATION: zero arm reversals event in each spec 10-second idle and walk window per declared actor.
- R-ARM-STEP: every ordinary per-tick step <= max(5 deg, camera_step + shoulder_step + 5 deg), with explicit boundary IDs; report max and p95, never only 1-Hz average.
- R-AIM-RESIDUAL: each arm residual <= 0.01 * pre_blend_error_deg + 0.25 deg; each aim pivot delta <= 0.001 m. Current evaluator lacks a field-to-field formula predicate, so add it to the existing evaluator or otherwise prove the formula independently and persist raw operands/expected/actual; do not hide the math in an unverified flag.
- R-AIM-GATES: all four aim gates true in the same actor/tick sample while armed walking; absence of the sample fails R-POSE-COVERAGE.
- R-JUGGERNAUT-BARREL: correlate camera target, final barrel forward, fire request and authoritative hit/miss by actor/shot ID. Current animation rule has no barrel-angle threshold; record the distribution and get visual/aim-target acceptance before adopting a numeric tolerance.
- R-IDLE-PLANT: no ground-target alternation while stationary on the declared flat surface; use existing foot events and define a numeric threshold from the accepted baseline/spec before coding.

Example supported assertion using an existing emitted field:
{"id":"R-AIM-PIVOT-L","type":"event_field_all_at_most","event":"anim.pose.aim","field":"left_arm_pivot_delta_m","value":0.001,"scope":"experiment"}
This single assertion alone is insufficient because anim.pose.aim is gated; pair it with required-sample coverage and actor/tick scope.

Mutation table:
- Evaluator fixture: missing/reordered event, wrong actor/tick/shot ID, setup-only matching event, angle at exact boundary and just outside, no valid samples. Expected: corresponding stable assertion fails and records actual/expected/tolerance/source refs.
- Numeric relation fixture: residual at computed limit passes; limit + epsilon fails; negative or extreme sentinel fails only when domain/range contract says so. Preserve the exact numeric values.
- Controlled game mutation in an isolated candidate: disable arm aim gate or interpolation, prove the same runtime assertion fails, restore, rebuild/pin, and pass. Fixture mutation alone is not gameplay proof.

Regression/history lock:
- Before any fix, retain baseline artifact/run/journals and a persisted metric report.
- For every attempt append hypothesis, source/function/line, exact diff, build/run/generation, expected vs actual, failed/successful result, first divergence, lesson and next check. Do not overwrite prior failed attempts.
- Convert each human-accepted behavior into a stable scenario/assertion and add it to the animation suite. Every later animation-owner candidate reruns the suite; a failure blocks the candidate and links the original issue/regression.
- Gate 1 passes only if every required actor row is covered, every assertion passes on the final pinned candidate, evaluator and behavior mutations fail as designed before restore, relevant regressions and performance results pass, and no required row is NOT TESTED. Gate 2 visual acceptance is still required before issue closure.
Do not claim automatic suite dispatch, candidate blocking or reopen-on-regression until those mechanisms are implemented and demonstrated.

## Agent suggestion

### 2026-12-13T18:40:46.971Z — animation-diagnostics-intake

Gate 1 follow-up — diagnostics/measurements are the first implementation subtask (2026-12-13).\n\nThe issue's measurement blockers are now explicit:\n- Healthy per-frame local pose/interpolation samples are not emitted, so interpolation behavior and alpha progression cannot be measured.\n- Root/pose fixed-tick pairing, stale previous pose, snap/step budget, and interpolation-disabled conditions lack complete runtime emitters. No bad event observed without valid samples must never count as zero violations.\n- Arm follow/oscillation/snap/stale-target detection is missing. The existing anim.pose.aim is selected-actor and ~1 Hz gated, and does not report every gate needed to explain why aim did or did not apply.\n- Existing scenarios test NPC pose containment/collision or a mace ragdoll action, not continuous walking-plus-aim smoothness for the local player, NPCs, and remote actors.\n\nUse the existing child task animation-pose-diagnostics as the measurement-first subtask; do not create a duplicate task. Its scope is instrumentation and proof only, before pose tuning or arm-response changes:\n1. Recheck exact current source owners and rule IDs against docs/specs/animations/animations.md. Emit bounded, experiment-correlatable samples at the owner for local procedural pose, local render interpolation, and remote interpolation; include NPC/local/remote actor identity and correct tick pair.\n2. Add/complete the spec-required healthy samples and explicit bad detectors: pose interpolation/alpha and sample coverage; root/limb tick pair; previous-pose freshness; pose step/snap; arm follow step/reversal/oscillation/stale target; aim gate booleans and applied result. Preserve operands, units, actor/action/tick IDs and detector/config identity. Keep diagnostics rate-limited but detailed enough to evaluate every sample/window.\n3. Add scenario/evaluator assertions for sample readiness and absence/presence of these events, with experiment cursor exclusion; missing instrumentation, missing actor rows, or zero samples is NOT TESTED/FAIL, never PASS.\n4. Validate the diagnostic predicates with passing and deliberately failing evaluator fixtures, then run a pinned live baseline to establish that each actor/action row really emits. Record source/build/run IDs, journal/report paths, counts, expected vs actual, and FPS/server tick. Do not make animation behavior edits as part of this subtask.\n5. Only after the measurements are proven may the downstream pose/aim/remote-smoothness tasks tune behavior. Mutate a controlled candidate to prove the matching runtime assertion detects the fault, restore it, and rerun.\n\nSubtask acceptance: on a current pinned candidate, the local predicted player, a locally updated NPC, and a remote/replicated actor each produce valid, correctly correlated samples for idle, walking, and armed walking/aiming where applicable; all required spec detectors are enabled and their outcomes can be asserted; evaluator mutations fail the intended checks; a missing/disabled detector or sample row causes the gate to fail closed. This is measurement readiness, not a claim that the animation is already smooth.\n\nOrdering: animation-owner-evidence-map -> animation-pose-diagnostics (measurement first) -> behavior-fix tasks -> animation-proof-regressions -> human acceptance. Keep Gate 1 status BLOCKED/NOT TESTED until live evidence exists.

## Task linked

### 2026-12-13T18:45:56.493Z — animation-readiness-check

Task: animation-regression-auto-gate (step 0)

## Agent suggestion

### 2026-12-13T19:50:55.809Z — animation-smoothness-impl

ANIMATION OWNER EVIDENCE MAP (animation-smoothness-impl, task animation-owner-evidence-map, HEAD 3ebf8a17)

Stance: measurement-first confirmed. At HEAD only anim.pose.aim, anim.pose.clearance, anim.pose.weapon_blocked exist. Every spec-required anim.pose.* and anim.arm.* bad detector is ABSENT, and anim.pose.aim is limited to one diagnostic actor at 1 Hz with dead excluded, so an NPC or remote actor currently produces no arm-follow sample at all.

Observed (source read, no runtime sample):
- Local player pose: physics-mini.cpp:566 via simulate-tick.cpp:495 physicsMainUpdate(TICK_DT); seated simulate-tick.cpp:427; dead :586. Previous capture is per movementSimulationTick (player.cpp:227-235).
- Local NPC pose: npc.cpp:4378 physicsMainUpdate(..., animateNpc) where npc.cpp:4370-4377 gates animation on a 4 ms budget and kNpcAnimationStride=2, so a targetless NPC advances its pose about every second tick while the root still moves every tick. Spec requires tick-locked NPC playback at 60 Hz. This is the strongest candidate for reported NPC jitter and must be measured, not assumed.
- Remote replica: multiplayer-interpolation.cpp:2141 requires animationTickChanged before updateProceduralAnimation at :2165 with advanceDt = render dt; root comes from buildReceiveTimeRender at :1227 and is written at :1517. Candidate root/limb tick-pair mismatch.
- Render alpha is live: engine-tick-replay.cpp:1125 setAnimationRenderAlpha(simClock.alpha()). The "alpha pinned at 1.0" suspicion is disproved at HEAD.
- Silent fallback: player-render.cpp:115-127 returns the current pose when step > 8.0 m with no event on the non-module path; the module path emits actor.pose.interpolation. Prior investigation observed step_m 8.09.

Record: docs/investigations/2026-12-13-animation-pose-event-owner-map.md (full actor/event/owner table, gates, units, absent emitters).

Not tested: no live process (evidence-watch returned processes: []), published artifact stale against source, no mace/chainsaw control, no barrel-vs-camera-target sample.

Next: claim animation-pose-diagnostics, add the missing samples in the existing owners listed above, then re-run the actor rows and record the first divergent stage per actor class.

## Agent suggestion

### 2026-12-13T20:04:59.924Z — animation-smoothness-impl

DIAGNOSTICS IMPLEMENTED (animation-smoothness-impl, task animation-pose-diagnostics, source-only; no runtime proof yet)

Stance: the measurement gap is now closed in source. Detectors are in existing owners, read-only, rate-limited, and no pose/aim/interpolation value changed.

Added events and owners:
- anim.pose.step.check, anim.pose.snap, anim.pose.previous_stale: src/entities/player.cpp Player::updateModelWorldTransforms. One owner every actor class runs before presentation. Budget max(0.05 m, speed_mps * tick_dt * 2.0) with the provisional 2 world-units-per-metre scale (same as npc.cpp) recorded in each sample.
- anim.pose.tick_pair, anim.pose.tick_pair_mismatch (local player + local NPC): src/physics/physics-mini.cpp after physicsMainUpdate's animation step, so a strided or budget-skipped pose is visible. This is the measurement for the npc.cpp:4370-4377 2-tick stride / 4 ms budget candidate.
- anim.pose.tick_pair, anim.pose.tick_pair_mismatch (remote): src/network/multiplayer-interpolation.cpp updateRenderedReplica, root render tick vs limb pose tick with the declared LOD stride included so the documented 30/15 Hz work-avoidance is not reported as a defect while a beyond-stride lag is.
- anim.pose.interpolation.sampled, anim.pose.interpolation.disabled, anim.pose.previous_stale (>8 m guard): src/entities/player-render.cpp playerRenderPartTransform. The >8 m fallback previously returned the raw pose with no event on the non-module path.
- anim.arm.oscillation, anim.arm.snap, anim.arm.target_stale: src/entities/player-animation.cpp ArmAimFollowState. Eight fixed-tick reversal window, >=3 reversals, 1.0 deg target tolerance, 0.05 deg camera/step minima; all thresholds are emitted in the bad events.
- anim.pose.aim now carries camera_still, camera_step_deg, ragdoll, dead, pose_tick and gait_phase, and its 1 Hz gate plus the ik/gait/clearance gate now covers the configured diagnostic actor plus up to four recently active actors, so an NPC or remote row can produce a sample.

Spec updated: docs/specs/animations/animations.md detector constants paragraph and Decision log entry 2026-12-13.

Hypotheses this instrumentation discriminates (not conclusions):
1. npc.cpp:4370-4377 advances a targetless NPC pose roughly every second tick while the root moves every tick -> tick_pair_mismatch on npc_local.
2. Remote limbs advance only on animationTickChanged with a distance LOD stride of 2/4 ticks while the root is receive-time interpolated -> tick_pair mismatch beyond the declared stride.
3. Remote replicas never advance movementSimulationTick, so player.cpp:227-235 captures previousWorldTransform only once and player-render.cpp:126 rejects it at >8 m -> previous_stale and no_previous_pose.
4. Arm follow steps/oscillation were computed but undetectable.

Not tested: no build published yet with these emitters (a full game-DLL rebuild was already in progress and my saves during it queue the next batch), no run, no sample, no evaluator fixture yet. Gate 1 remains NOT TESTED.

## Agent suggestion

### 2026-12-13T20:38:27.471Z — animation-smoothness-impl

BLOCKER + SCENARIO ADDED (animation-smoothness-impl, 2026-12-13T20:40Z)

Build blocker (not animation): both game-DLL attempts after my inputs, game-dll-20261213T195705449841Z-53c3b1 and game-dll-20261213T202924651667Z-3999f3, failed in compile on src/vehicles/vehicle-system.cpp with "RocketSim::Vec::x must be initialized by mem-initializer in a constexpr constructor" from C:/mimita-reference/rocketsim/src/Math/MathTypes/MathTypes.h:14. Generation stays 1206. Appended the full evidence to issue-9b0d1593fdd1 and signalled rocketsim-backend-integration (issue owner) plus the RL agents. No animation source is implicated: attempt 2's changed_paths were the four animation diagnostic files only and it still failed on the vehicle TU.

Consequence: no runtime sample, no baseline, no Gate 1 for this issue until a game DLL publishes.

Added devscripts/scenarios/animation_pose_smoothness_walk_v1.json (parses with dev-loop --scenario-explain). It covers the local predicted player row in Juggernaut/dust2cyberiav4 (walk, stop, reverse, strafe) and requires anim.pose.step.check, anim.pose.interpolation.sampled, anim.pose.tick_pair and anim.pose.aim to be present, with anim.arm.oscillation absent. Honest limits recorded in the scenario description: launch mode 9 has no NPCs, and there is no scriptable camera-aim command, so the NPC, remote and armed walking-aim rows remain NOT COVERED and need their own pinned runs.

Still missing before this task can claim anything: published DLL with the five sources, evaluator fixtures (missing/reordered event, wrong id, boundary, absent detector), a pinned baseline, and the behavior fixes.

## Agent suggestion

### 2026-12-13T20:42:48.614Z — animation-smoothness-impl

BUILD-FREE FIXTURES + REGRESSION INDEX (animation-smoothness-impl, 2026-12-13T21:05Z)

Added while the whole-game DLL build is blocked by issue-9b0d1593fdd1:

1. devscripts/quality/test_animation_pose_assertions.py - 12 positive/negative evaluator fixtures for the new events. Passes locally with "python -m unittest devscripts.quality.test_animation_pose_assertions" (12 tests OK). Coverage: missing sample fails; event_absent alone vacuously passes on an empty journal, so the suite pairs it with a coverage assertion and that pairing fails as intended; snap present fails absence; max_step_m exactly at budget passes and 0.0501 fails; tick_pair lag within declared stride passes and beyond fails; wrong actor id fails; setup-only sample excluded by the experiment scope; reordered tick_pair/mismatch sequence fails while journal order passes; alpha 1.0 with alpha_pinned true fails an at-most-0.999 assertion.

2. devscripts/scenarios/animation_pose_smoothness_walk_v1.json - Juggernaut/dust2cyberiav4 local-player walk/stop/reverse/strafe scenario asserting anim.pose.step.check, .interpolation.sampled, .tick_pair, .aim present and anim.arm.oscillation absent. Parses with dev-loop --scenario-explain.

3. docs/regressions/animations/README.md - the animation regression domain index was missing; it now carries an assertion register with explicit NOT TESTED status for all four actor rows plus the armed walking-aim row, and links pose-jitter-REG-2026-11-30.md. docs/regressions/README.md now links the domain.

Fixture proof is evaluator proof, not runtime proof. Gate 1 for this issue stays NOT TESTED until a game DLL with the five diagnostic sources publishes and a pinned run samples the rows.
