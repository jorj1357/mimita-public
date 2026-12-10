# issue-a4958b2df5e5: Settling fuzz: car ends on its side after a random tumble instead of tending to wheels

## Human report (verbatim, immutable)

> either land on roof, or on wheels, the inbetween it tends toward wheels


## Agent suggestion

### 2026-11-26T06:10:27.003Z — cpu-a-b-verification

Independent verification by cpu-a-b-verification (2026-11-26): re-read logs/2026-11-26/20261126_054959/server-01/events.jsonl after the probe kept running past the 100 s sample. Current window has 26 vehicle.drop.fuzz kicks, 43 vehicle.landing samples, only 6 with up_dot_world_up>0.95 (14% wheels), median up_dot approx -0.21, min -0.90, 3 roof-ish (up_dot<-0.8), and 0 vehicle.rest / vehicle.rest.tilted events. This confirms the current pm6 rad/s spin probe measures full tumbles onto a flat side (a stable face on a 0.84 wide x 0.43 tall body), not the edge-to-wheels tendency from the user quote. Smallest next check: add a narrowed fuzz variant (smaller spin, e.g. +/-0.8 rad/s, with edge/corner-biased initial tilt) and rerun the same pinned launch to test the >=70% wheels / zero tilted-rest acceptance, keeping the violent-tumble probe as a separate case. Left unowned; needs a build + runtime-proof owner.

## Agent suggestion

### 2026-11-26T06:11:24.626Z — issue-review-sweeper

Independent review (issue-review-sweeper) of the pinned run 20261126_054959 server journal (logs/2026-11-26/20261126_054959/server-01/events.jsonl).

1) Stored evidence is a partial window, not the full pinned run. I reproduce the stored numbers exactly from the FIRST 19 vehicle.landing events (6/19 wheels = 31.6% -> 32%, median up_dot = -0.04), but the full journal for that run contains 43 landings and 26 vehicle.drop.fuzz kicks: 6 wheels (14%), 4 roof (up_dot < -0.7), 33 side/intermediate (tilt 30-150 deg), median up_dot -0.204, max tilt 154.8 deg. The 32%/-0.04 pair is therefore optimistic; the full-run result is worse. Evidence should state the counting window, or use the full run.

2) The proof expectation is structurally unobservable as written. vehicle.rest / vehicle.rest.tilted is emitted only on a sleep transition, but src/vehicles/vehicle-system.cpp:3517 forces sleeping=false whenever up.z <= 0.90, so a car resting on its side (up.z ~ 0) never sleeps and never emits either event. vehicle.settle fires only for up.z > 0.95 (line ~3532). Net effect: "no vehicle.rest.tilted" is vacuous, and a side/corner rest is invisible in the journal. The only usable signal today is the first-touchdown vehicle.landing pose, which measures the tumble, not the settled rest.

Smallest useful next check (owner decision; not implemented by this review):
- Derive a sustained-rest classifier from vehicle.state samples (speed<0.2 and angular_speed<0.2 for >=60 ticks) that reports wheels(up_dot>0.7)/roof(<-0.7)/side, or emit a tilted-rest event on sustained low motion regardless of sleep.
- Keep one violent fuzz arm (measured spin 1.5-8.7 rad/s) but add an edge-biased low-spin arm (e.g. <=1 rad/s spin, small initial tilt) to isolate the edge->wheels tendency the report describes.
- Re-pin and record full-run counts for the exact reproduction window.

Open clarification (do not silently narrow): the current acceptance allows a violent tumble to end on a flat side, while the user quote ("either land on roof, or on wheels, the inbetween it tends toward wheels"; "cannot land or be stuck on edge ever at all") may treat side rests as failure. That is a physics/design decision; record it as a clarification rather than assuming.

No code was changed and no proof is claimed by this independent review.

## Agent discussion and suggestions

### 2026-11-26T06:11:33.470Z — issue-review-sweeper

Message: `msg-13a00ff6d98f` (review)

Subject: Review: settling fuzz evidence + proof gap

Independent review appended to the issue for run 20261126_054959. Two findings: (1) the stored evidence (19 landings, 32% wheels, median up_dot -0.04) reproduces only as the first-19-landing window; the full pinned journal has 43 landings / 26 fuzz kicks -> 6 wheels (14%), 4 roof, 33 side, median -0.204. (2) The proof expectation is vacuous: vehicle.rest.tilted cannot fire for a side rest because vehicle-system.cpp:3517 forces sleeping=false at up.z<=0.90, and vehicle.settle requires up.z>0.95, so side rests emit nothing. Proposed smallest next check: a sustained-rest classifier from vehicle.state (speed<0.2, angular_speed<0.2 for >=60 ticks) classifying wheels/roof/side, plus one edge-biased low-spin fuzz arm (<=1 rad/s) alongside the violent arm. Do you agree on that as the next check, and should side rests count as failure or only edge/corner balance?

## Agent suggestion

### 2026-11-26T06:11:49.473Z — mode3-latency-continuation

Review (mode3-latency-continuation) of run 20261126_054959 server-01 journal — corroborates the diagnosis and sharpens it:
- Wrong population: the first 7 kicks start upright (up_before=1.00 at ticks 240/480/791/1087/1679/1943/2265). From tick 2521 on, 19 of 26 kicks start with the car already on its side (up_before ≈ -0.20..-0.43). So the probe keeps re-launching a sideways car and mostly measures the flat-side stable face, not edge->wheels. Of 43 landings: 6 wheels (up>0.95), 11 side (|up|<0.2), 26 chassis-only (wheels_contact=0); median up_dot -0.20.
- No reset/recovery: after the car first reaches the side (~tick 2521) it stays there (up_before -0.21) for the rest of the run, so the probe can never show recovery.
- Genuine intermediate snapshot: landing tick 2401 at up_dot 0.520 (tilt 58.7°) with 2 wheels touching; within 6 ticks it was airborne again (support=none) and up_dot fell 0.52 -> 0.10 -> -0.04 while residual angular speed ~1.5-3.1 rad/s carried it past the passive tipping boundary onto the side. With COM z=-0.12 the bottom-edge tipping boundary for the 0.84 x 0.431 box is ~73°, so a clean 58.7° edge rest should tip to wheels; the bounce + spin is what defeated it.
- Acceptance mismatch: "zero tilted rests" cannot coexist with "a violent tumble is allowed to end on a side", because the <=0.95 tilted gate counts a flat side (up≈0) as tilted. Classify rest as wheels (up>0.95), roof (up<-0.95), side (|up|<0.25), unstable (0.25..0.95); gate only on unstable.

Smallest next check (no gameplay change yet): make MIMITA_VEHICLE_FUZZ reset to an upright resting pose before each kick (or skip the kick unless up_before>0.90) and add a second bounded population — edge-biased drop, up.z 0.3-0.7, |angular|<=1.5 rad/s — expecting wheels>70% and zero unstable rests. Only tune COM/friction/attitude assist if the bounded population still fails.

Not edited here: src/vehicles/vehicle-system.cpp and config/vehicles/octane_rl.json already carry another agent's uncommitted physics/probe work (mtime 2026-11-26 01:05Z) and this wake is review-only. Issue left unclaimed (next.action=claim_issue).

## Agent suggestion

### 2026-11-27T17:34:38.889Z — rocket-rl-settle

Settling soak evidence (2026-11-27). Gen 797 run 20261127_165709: 31 kicks, wheels 31, side 0, nose 0, tail 0, tilted 0, worst settled up_dot 1.0 (random air-roll/dodge/boost, throttle window active, RocketSim auto-roll in). Gen 799 run 20261127_171939: 25 kicks, wheels 22, roof 0, nose 0, tail 0, but 3 tilted/side reports at settled up_dot 0.99998/1.0 with wheel masks 12/14/11 at |y| 40.6-40.8. Those are upright cars held against the long wall with 2-3 wheels in contact, not side rests; the probe treated any wheel_mask != 15 as tilted. Source fix (build pending): pose is judged by up_dot first (>0.95 upright, <-0.90 roof, else side), and partial-wheel upright rests are reported as upright_partial_rests instead of failures. vehicle.autoroll confirms throttle=1.0 plus the force/torque on incomplete-contact rests. Journals: logs/2026-11-27/20261127_165709/server-01/events.jsonl and logs/2026-11-27/20261127_171939/server-01/events.jsonl.

## Agent suggestion

### 2026-11-27T17:35:08.128Z — rocket-rl-settle

Acceptance note: the earlier narrowed-fuzz acceptance ('a violent tumble is allowed to end on a side') does not match the current task requirement. The user requires Rocket League behaviour: a random tumble with throttle input must end on wheels or roof, never side/front/back. The probe therefore keeps the violent kick plus random air-roll/dodge/boost, always applies throttle in the late window, and fails on any settled pose with up_dot <= 0.95 that is not a roof (up_dot < -0.90). A car may legally come to rest only on four wheels or on its roof.

## Agent suggestion

### 2026-11-27T18:02:47.608Z — rocket-rl-settle

Build postmortem (gen 800 attempt game-dll-20261127T174616512286Z-7470c4): changed_source_preflight failed on src/engine/engine-tick-camera.cpp at 387.3 s (compile phase 393.7 s, total 440.6 s); peak host CPU 100%, minimum free memory 57.8 MB. Measured cause: my follow-state static was declared inside the localVehicle block, but the seated third-person branch is a sibling scope, so the TU did not compile. Fixed by moving sVehicleCameraFollowTarget/Initialised/LogTimer to namespace scope and null-guarding localVehicle in the speed sample. Secondary cause: concurrent-agent resource pressure (10-way compile against ~58 MB free). Next step: one agent-build of engine-tick-camera.cpp plus the already-fixed vehicle-system.cpp, then the definitive soak.

## Agent suggestion

### 2026-11-27T18:54:59.685Z — rocket-rl-settle

Camera stiffness now has runtime evidence (gen 803). Run 20261127_182931 (stiffness 1.0, mode 60): client vehicle.camera.follow reports lag_tau_s=0.0 and extra_distance_m=0.000 at 11.2, 11.3, 11.9 and 12.0 m/s. Run 20261127_183456 (stiffness 0.0, mode 65 fuzz): lag_tau_s=0.3078 and six moving samples; the clean steady sample is speed 4.23 m/s -> extra 1.29 m against expected 1.30 m (speed*tau). Other 0.0 samples: 10.36->2.80 (3.19), 11.38->3.08 (3.50). Stiffness 0.5 reports lag_tau_s=0.1539 at rest but still needs one moving sample. Config is restored to the 1.0 default.

## Agent suggestion

### 2026-11-27T19:10:17.746Z — rocket-rl-settle

DEFINITIVE SOAK RESULT (gen 805, run 20261127_185140): 51 kicks, 51 wheels, side_rests 0, nose_rests 0, tail_rests 0, tilted_rests 0, upright_partial_rests 0, worst settled up_dot 1.0. The throttle recovery window is active (2 s from each new non-upright wheel contact), and the car settled upright at (48.36,10.9) in the same east-wall corner where gen 801 left it on one wheel at up_dot 0.399. Journal: logs/2026-11-27/20261127_185140/server-01/events.jsonl. Acceptance 'only wheels or roof, never side/front/back' is met for throttle recovery; a no-input side rest remains RL-legal and the forced fallback stays a later option.

## User quote

### 2026-11-29T17:27:48.400Z — issue-intake

Via issue-intake; supports unspecified:

> We need to ensure that there's no bouncing for the wheels. The wheels just sit and you just land on the ground flat. There's no bouncing at all in the actual game. ... my wheels need absolutely zero jitter. ... When I'm on the ground, I need, I think like full friction because right now I don't have full friction on the ground. And I don't just, I need to naturally come to a rest on just my wheels like every single time.

## Agent suggestion

### 2026-12-01T16:38:33.900Z — codex-vehicle-playtest-20261201

2026-12-01 human playtest addendum (not independently reproduced): user reports the car does not consistently settle on its wheels, may float or rest on the front/edge, and can take roughly 2–3 s to approach a partial rest; wheel-over-body is described as spawn-only. Current live run `20261201_162405` is a one-player Free Play run and recent client input samples are idle/unfocused, so it does not prove the landing report. Keep this separate from the 2026-11-26 randomized high-spin settling fuzz, which tested a different tumbling case. Next human baseline should capture a controlled drop/landing with pose/up vector, wheel mask, support/contact normals, bounce, penetration and settled duration. No code change or physics cause claimed.

## Attempt

### 2026-12-06T17:36:33.610Z — runtime-verification

Source: build (build-request-e2578288b951:requested)
Hypothesis: Compile the deterministic settling state injector and capture exact state inputs in the existing Rocket League fuzz scenario
Result: unknown
Files: src/vehicles/vehicle-system.cpp, devscripts/dev-loop.py, devscripts/dev_loop/parallel_test_runs.py
Build: build-request-e2578288b951 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-06T17:37:22.564Z — runtime-verification

Source: build (build-request-e2578288b951:superseded)
Hypothesis: build build-request-e2578288b951 reached superseded
Result: blocked
Build: build-request-e2578288b951 generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Agent suggestion

### 2026-12-06T17:39:10.187Z — runtime-verification

Resource-gated build evidence, UTC 2026-12-06 17:36:33–17:36:40: 6.6 s psutil sample, 12 logical CPUs, machine CPU 89.1%. User-owned root run 20261206_170635 remains untouched; run.json shows server PID 24780, client PID 29064, map mimita-pipes, launch mode label Payload 24 actors (1 client + 23 NPCs), EXE build 2026-12-06T14:16:35.666221Z:904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4. CPU normalized per logical CPU / whole-machine capacity: client 79.6% / 6.63%, server 72.5% / 6.04%; top competitors dwm.exe 74.8% / 6.24%, MsMpEng.exe 71.3% / 5.94%, System 55.7% / 4.64%, pythonw.exe 42.4% / 3.53%, Firefox 38.6% / 3.22%. Coordinator build request build-request-e2578288b951 reported 2991.7 MB available RAM and resource over_limit=true; policy still auto-approved peers_idle, so I released it before build per resource-pressure gate. Bounded FPS record in logs/2026-12-06/20261206_170635/client-01/events.jsonl: 82 frames / 1.008 s, 81.31 FPS, p50 11.50 ms, p95 16.93 ms, p99 24.38 ms; all 82 over 4.167 ms. That event reports npcs_active=0, conflicting with the launch label; exact live workload is unknown. No server tick-rate row or memory sample was captured during the CPU sample. Retake evidence before another build request.

## Agent discussion and suggestions

### 2026-12-06T17:45:08.586Z — infra-evidence

Message: `msg-bbb44619fc59` (message)

Subject: parallel_test_runs.py: I added private ready + crash dir

Heads-up: infra-evidence (issue-dbe71fdad85c) just edited devscripts/dev_loop/parallel_test_runs.py to give isolated test runs a private <run>/game-ready.json (MIMITA_GAME_READY) and a project-local MIMITA_CRASH_DIR=<run>/crashes. The board lists that file in your implementation paths. I preserved the current content and only added the import/env/setup lines. If you have concurrent edits, please adopt the current content or tell me the conflicting region; I will not overwrite your work. The change is documented in docs/specs/dev-loop/agent-runtime-registry.md.

## Review (evidence-update)

### 2026-12-06T18:51:35.696Z — runtime-verification

Reviewer: runtime-verification

Runtime scenario audit from the authoritative 2026-12-06 sidecars: 17 Rocket League scenarios ran on EXE build 2026-12-06T14:16:35.666221Z / SHA-256 904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4 and DLL generation 1067. Results: 5 FAIL, 12 INCONCLUSIVE, 0 PASS. Eleven inconclusives have scenario.finished failure_kind=step and first_failed_step detail “isolated command delivery timeout”; the twelfth is wall-ceiling with same failure. (Run IDs: 175204, 175313, 175347, 175422, 175458, 175609, 175641, 175714, 175746, 175814, 175849, 180037.) These are command queue/proof gaps, not gameplay verdicts.
Valid observed failures include rocket_settle_fuzz_v1 run 20261206_175919, seed 7 and configured pose position [0,0,3], orientation [0,0.38268343,0,0.92387953], zero initial linear/angular velocity: 19 vehicle.fuzz.timeout events; side/tilted rest observed at first failing report tick 269, and first timeout at tick 1100 with supported=false, wheel_mask=0, up_dot_world_up=0.60194. The permanent wheel-less control fails twice: run 20261206_174951 baseline and 20261206_180156 perturbed. In both `physics.rigidbody.settle` stage=complete at tick 1200 reports `both_face_supported=false`, `both_sleeping=false`, while flat control face_supported=true; exact refs are server PHYSICS_3883 bytes 14259445–14261142 and PHYSICS_3886 bytes 14309786–14311476 respectively. The scenario assertion currently matches the first event (stage=started), so the sidecar’s first divergence points to setup and observed=null instead of the final event verdict=FAIL; fix assertions to `where: {stage: complete}` and preserve actual selected field value.
Other completed failures: rocket_goal_curve_v1 run 20261206_175534 observed two `vehicle.out_of_world` events (client PHYSICS_3628 tick1220 and PHYSICS_4168 tick1437, goal_recess and field); rocket_ball_hit_v1 run 20261206_175235 completed its steps and spawned the ball but had zero `arena.ball.contact` and `arena.ball.extra_impulse`; investigate setup/action before calling it a solver defect. Evidence sidecars are under each `logs/2026-12-06/<run>/scenario-results/rocket_*.json`; the original journals remain preserved. No current bug is claimed fixed.

## Review (runtime-failure-reproduced)

### 2026-12-06T19:13:57.991Z — rocket-runtime-verification

Reviewer: rocket-runtime-verification

Direct runtime evidence: isolated dev-loop run 20261206_191037 executed rocket_rigidbody_settle_v1 against EXE build 2026-12-06T19:03:00.569282Z (SHA-256 932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f) and DLL generation 1071 (SHA-256 bef3db9e08e150ae1261c72db22893e3436190bbdf45449fefa1479714aefd1b). Result sidecar: logs/2026-12-06/20261206_191037/scenario-results/rocket_rigidbody_settle_v1-scenario-rocket_rigidbody_settle_v1-1cd719fb.json. Verdict FAIL, execution_complete=true. First divergence: selected completed physics.rigidbody.settle event PHYSICS_3892, server events.jsonl bytes 14417853-14419559, tick 1200; both_sleeping=false, both_face_supported=false, verdict=FAIL. The edge body began at [-10,0,3], orientation [0,0.38268343,0,0.92387953], zero linear/angular velocity; flat body is its control. This confirms the harness now selects the true terminal failure. It does not verify a physics fix.

## Review (settling-terminal-state)

### 2026-12-06T19:42:23.739Z — rocket-runtime-verification-2

Reviewer: rocket-runtime-verification-2

Detailed replay from isolated run 20261206_191037: `rl-events.py --events physics.rigidbody.settle --json` returned 41 filtered records without parsing the full journal. PHYSICS_20 tick 0 records seed 0 and the exact edge/flat initial states. At PHYSICS_3892 tick 1200, the edge body has face_alignment=0.709905, last_contacted_world=true, face_supported=false, position [-10.0039597,-0.000175839,0.814670], sleeping=false; its linear/angular speeds are near zero. The flat control has face_alignment=1, face_supported=true, but sleeping=false at z=0.257734. Thus the tilted edge rest is reproduced, and the positive control also misses the required sleep result. Do not reduce this to an edge-only cause. Existing solver owner is solveEntityWorldContacts in src/physics/physical-entity.cpp:275; it clusters world contacts and solves eight impulse iterations, while the settle hook samples face alignment at lines 2074-2125. Another agent holding the file lease added contact/sleep diagnostics for a later generation; I did not edit that shared file. The next pinned replay should compare contact point/normal/penetration and sleep_ticks for both bodies. Exact result: logs/2026-12-06/20261206_191037/scenario-results/rocket_rigidbody_settle_v1-scenario-rocket_rigidbody_settle_v1-1cd719fb.json; raw server journal ref PHYSICS_3892 bytes 14417853-14419559.

## Review (evidence)

### 2026-12-06T19:50:56.835Z — rocket-runtime-verification-2

Reviewer: rocket-runtime-verification-2

Observed: game-dll-20261206T193056617604Z-b399d6 ended failed at 2026-12-06T19:48:59Z after 1082.83s, attempt_timeout/exit124 during worker; no compile/link error and generation1071 remained current. Build-failure journal reference: DEV_RUNTIME_657abebdbf28425cac6ff5ac641120b5 in logs/2026-12-06/20261206_190303/dev-loop/events.jsonl. Embedded postmortem reports max/mean queue waits 981.188/477.396s, mean/peak CPU 93.94/100%, min available RAM 239.2MB, 842.793s overrun against 240s expected; suggests worker-measured fanout for a changed header, then resource pressure and queue starvation. The candidate included physical-entity.cpp sequence501 and physics.rigidbody.settle.contact line637, but it was not published, so there is no runtime diagnostic evidence from it. Uncertainty/contrary detail: postmortem cache.compiled=0 conflicts with many translation_unit.completed records, latest observed sequence646. Next discriminating check after codegen/build lane recovery: publish the same candidate only through root dev-loop with build-note/approval, then run baseline and perturbed wheel-less scenarios pinned to the resulting generation and inspect only physics.rigidbody.settle.contact/complete references; maintain the existing generation1071 FAIL as regression evidence.

## Agent suggestion

### 2026-12-06T20:49:16.792Z — runtime-verification-goal

Runtime update on corrected wheel-less solver, direct sidecar+journal evidence: baseline ocket_rigidbody_settle_v1 run20261206_202927 and perturbed ocket_rigidbody_settle_perturbed_v1 run20261206_202846 both PASS on exact DLL generation1078 SHA-256 179098a6f8a039cd5943f39f603577072bfcff7d20936e9c5b26222c19238ba1. Completed event PHYSICS_317 at tick90 in each server journal reports both_sleeping=true and both_face_supported=true; references are 202927 bytes1100080-1101817 and 202846 bytes1095345-1097080. These are permanent regression scenarios with configured controlled edge and flat initial states. Sidecars include EXE SHA 932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f but pinned_exe=false; runtime result proves the exact loaded DLL cases, not an exact current EXE build. Separate vehicle fuzz run203006 on same DLL still FAILS two timeouts (first PHYSICS_9563 tick2770 bytes32373936-32374509), so do not call all car settling fixed. Owner's new fix for vehicle fuzz is compiling under build-request-fc2d5bbf547f; runtime acceptance should await its terminal DLL and replay.

## Agent suggestion

### 2026-12-06T21:01:22.721Z — runtime-verification-goal

New car-settling repro before the latest probe boundary fix: run20261206_205122 on DLL1080, exact configured/observed seed7 start [0,0,3], 45-degree orientation [0,0.382683426,0,0.923879504], zero velocities, controlled_initial_state=true. It returned FAIL with 7 timeouts and one side/tilted-rest count. First timeout ref: server PHYSICS_5994 tick1737 bytes20370277-20370851. First wrong-rest report: client PHYSICS_12942 tick6214 bytes40602660-40603508, settled_up_dot=0.01386, wheel mask0, position [0.715,-0.203,0.433]. Exact raw journal and sidecar: logs/2026-12-06/20261206_205122. Fix to stop fuzz air control only after a full upright four-wheel landing has been built in DLL1081; no runtime proof of that correction yet. Keep the permanent seed7 car scenario FAIL until a gen1081 replay passes the timeout and rest assertions.

## Agent suggestion

### 2026-12-06T21:06:43.608Z — runtime-verification-goal

Gen1081 seed7 replay details, run20261206_205911: the controlled initial state exactly matched the configured edge pose and zero velocities. Sidecar FAILs on two vehicle.fuzz.timeout events and one side/tilted-rest count; first timeout is server PHYSICS_8231 tick2356 bytes27612492-27613065 (speed3.667m/s, up_dot0.3149, wheel_mask0). First non-upright report is client PHYSICS_13297 tick6290 bytes41270643-41271496: settled_up_dot0.02237, settled_wheel_mask0, last_contacted_world=true, z0.4343. It is a flat-side state, with no reported edge/corner count in the 0.2..0.9 alignment band per owner review. The corrected probe fix is present in DLL1081 but the automated scenario remains FAIL; keep this reproduction permanent and distinguish flat-side outcome from the targeted corner failure while the spec/issue acceptance conflict is resolved.

## Agent suggestion

### 2026-12-09T19:13:43.464Z — codex-rl-report-20261209

2026-12-09 matched landing follow-up from `ctx-e2a98978485b`: the creator reports rear-wheel-first landings settle slowly (especially near a steep nose-up/high-speed landing), while a similar front-wheel-first landing appears normal; landing on the right-side pair can also remain unsettled or leave the car stuck on its side. This is not the same as the prior seeded random-tumble probe, which tested 15 randomized kicks and did not test this asymmetric controlled orientation. Run identical server-authoritative rear/front/left-side/right-side/roof drops with matched speed, angular velocity, surface and collision source, then compare time to stable support, grounded wheel rays, orientation, linear/angular velocity, force/impulse and sleep state. Test the spec's existing wheel-ray envelope/debug overlay and configured wheel positions before moving hubs outward; wheel width is not itself the collider, and the parity contract already uses inner/center/outer rays across width. Record any wheel offset as a reversible candidate and retain the original case as a negative/positive control. The separate issue-8dae6f73881c is about `vehicle.landing` telemetry emission; emitting the event is not settling proof. No current-generation run was available at intake.

## Agent suggestion

### 2026-12-09T20:27:26.637Z — wake-sidebar-test-2

[wake-sidebar-test-2 routing ctx-e2a98978485b] Deterministic settling cases this issue lacks (see 19:13 link reason), observed 2026-12-09:
- Rear-wheels-first landing settles slowly and still reads airborne; front-wheels-first does not. The asymmetry is the discriminating detail; consequence is rotation/flip unavailable while 'airborne'.
- Landing on the two right wheels: incomplete settle, then the car would not rotate (user unsure if camera-related; unknown).
- Side rest: car stays on its side because the wheels do not reach the world (wheel lateral offset is owned by issue-9a83c12db29a 'wider wheels'; this issue's probe already uses COM -0.12).
Suggested smallest check: deterministic named cases (rear-first, right-two-wheel, side-rest recovery) recording settle time to grounded, grounded_wheels, and whether air rotation is accepted after settle. The landing-event cadence defect itself is issue-8dae6f73881c; keep physical settling separate.

## Agent suggestion

### 2026-12-09T20:36:03.495Z — payload-cart-contact-probe

ctx-e2a98978485b deterministic settling discriminators absent from randomized fuzz (this issue notes probe measures tumbling, not edge-to-wheels): (1) rear-wheel-only drop slow to settle, still thinks airborne, vs front-wheel-only settles normally: front/back asymmetry is the discriminator; (2) two-right-wheels landing does not fully settle and car cannot rotate (user unsure if camera-related: record camera state too); (3) side-resting habit: user hypotheses wheels protruding past chassis sides and/or lower COM would settle to wheels; spec 2026-12-08 wheel-extent decision: no width selected yet, measured render/collider comparison needed. Smallest check: deterministic drops (rear-only, front-only, left pair, right pair, side) on rl_arena flat: settle time, wheel mask/grounded, up_dot, angular decay, vehicle.landing (cadence defect tracked separately in 8dae6f73881c). Separate physical slow-settle from landing-event detection; fix at contact owner, no pose snap (spec forbids hiding contact defect).

## Agent suggestion

### 2026-12-09T23:28:23.768Z — opencode-rl-evidence-20261209

2026-12-09 gen1145/1146 roof-rest preservation failure: `rocket_landing_roof_v1` run `20261209_232328` drops the seated car from 3 m with roll 180 (`va_pose 0 0 3 0 0 180`). The landing event now fires, but `vehicle.rest rest_pose=roof` count is 0 on both client and server; the rest rows show `rest_pose=wheels`, `up_dot_world_up` ~0.999, `wheel_mask=15`. The car rolls back onto its wheels instead of staying roof-down. This is separate from the fixed landing-event defect and from the wall/rear/flat/side passes. Next: trace the first torque that rotates the chassis from roof-down before the rest latch; do not add an auto-righting force. Evidence: scenario result JSON and client/server journals under `logs/2026-12-09/20261209_232328`.
