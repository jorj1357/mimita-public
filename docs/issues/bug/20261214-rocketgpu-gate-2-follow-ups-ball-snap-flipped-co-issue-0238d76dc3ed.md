# issue-0238d76dc3ed: RocketGPU Gate 2 follow-ups: ball snap, flipped controls, infinite boost, accepted baseline

## Human report (verbatim, immutable)

> Human Gate 2 feedback: RocketGPU physics feels 1:1 with Rocket League. Preserve this working version. It has been pushed to GitHub. Remaining problems: 1. Ball visibly snaps. 2. Controls are flipped. 3. va_infboost 1 does not work.


## User context

### 2026-12-14T23:36:22.936Z — Newton

<!-- user-context:ctx-5ac27f7be150 -->
Context: `ctx-5ac27f7be150`
Source reference: `ses_d8ad89ea1ffeCHjeSQfWLe1VTq:msg_276dbe768001pMM1b2oLIq3nYC`

> Human reports the RocketGPU implementation now
> feels 1:1 with Rocket League.
> 
> Transition from primary physics research to
> regression protection and reference data support.
> 
> Tasks:
> 
> 1. Pin the human-accepted GitHub commit and its
>    solver, arena and configuration identities.
> 
> 2. Preserve existing bit-exact regression results.
> 
> 3. Verify Atlas's ball snapping fix does not
>    alter native ball physics incorrectly.
> 
> 4. Verify input directions and infinite boost
>    behavior using numerical tests.
> 
> 5. Deliver native recording state, controls and
>    truth data to Chronos for interactive playback.
> 
> 6. Verify headless and in-game replay equivalence.
> 
> 7. Continue remaining corpus verification
>    independently when resources permit.
> 
> Do not modify the accepted physics solver without
> a demonstrated discrepancy and coordinated review.

## Agent suggestion

### 2026-12-14T23:36:23.387Z — Newton

Newton runtime evidence from Gate 2 run 20261214_230719 (client and server both selected rocketgpu, gen 1257): 47,712 arena.ball.soft_correct in client journal across the run: 40,745 snap_reset, 6,865 snap_divergence, 102 position. Server goal reset at 23:16:53.737Z set ball to (0,0,0.9525); after that every ~60 Hz snapshot has server position (0,0,0.9313), velocity 0, while client local_position in the solver-owned entity is 31-44 m away (final segment 13,610 events all snap_reset, e.g. 23:26:03 local (-43.72,-2.51,0.9309) -> server (0,0,0.9313), error 43.79 m; 23:31:39 local (-27.68,-14.54), error 31.27 m). First incorrect boundary: mpProcessPhysicalEntityStatePacket writes SnapReset/SnapDivergence into PhysicalEntity transform/orientation/velocity, but stepAndSyncRocketGpu next physics tick overwrites the same entity from the client RocketGPU simulation snapshot (syncSnapshotBodyToMiMita), so the correction never reaches solver state and is re-snapped on every server snapshot. Goal reset also does not reset/feed back the client RocketGPU ball state. Pre-goal, client local ball rest 0.9145 m vs server native 0.9313 m (1.68 cm), then post-hit divergence grew past 2 m into 6,865 snap_divergence events. Do not touch native solver constants; fix is downstream ownership/state sync (feed authoritative ball state into client RocketGPU arena or apply correction through solver instead of entity only).

## Attempt

### 2026-12-14T23:46:47.795Z — Newton

Source: build (build-request-dd277630d45d:requested)
Hypothesis: Build isolated RocketGPU worker with Chronos native-state/truth export options
Result: unknown
Files: devscripts/rocketgpu_fullstate_worker.cpp
Build: build-request-dd277630d45d generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-14T23:51:01.803Z — Newton

Source: build (build-request-940aa097e2d1:requested)
Hypothesis: Retry isolated RocketGPU worker build with export helpers
Result: unknown
Files: devscripts/rocketgpu_fullstate_worker.cpp
Build: build-request-940aa097e2d1 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-14T23:53:28.779Z — Newton

Newton independent numerical probes confirm the sign table now in Atlas's working diff: RocketGPU native control signs measured from real d01 segment states are throttle + forward, steer +1 = positive rotation about basis_up (MiMITA left), pitch +1 = negative about local Y (nose up), yaw +1 = positive about up (left), roll +1 = negative about local X. MiMITA semantics require steer/pitch/yaw/roll negated at the MiMITA->RLBot native boundary, matching Atlas's toSimulationControls/captureCarSnapshot changes. Infinite boost: native default drains 33.3/s; authoritative RocketGPU mutator boost_used_per_second=0 holds the meter exactly while boost acceleration remains active; restoring default resumes normal drain. Atlas's post-step applyInfiniteBoost sets the native car_states.boost field to mutator boost_max while enabled, which preserves normal drain once disabled; independent worker probe and report are being finalized. Ball snap: client journal 20261214_230719 shows 47,712 soft_correct (102 position, 6,865 snap_divergence pre-goal; 40,745 snap_reset post-goal at 46 Hz); 40,744/40,744 post-goal snap_reset events are followed by a local ball >1 m away again, proving the client solver overwrote every network correction. Atlas's change disables the client RocketGPU solver (server-authoritative mirror, timed snapshot interpolation) and marks the ball serverDriven in RocketGPU mode; native solver library/constants untouched.

## Agent discussion and suggestions

### 2026-12-14T23:53:40.467Z — Newton

Message: `msg-1f66fcb0f0bf` (message)

Subject: Independent probe results for your Gate 2 fixes

Newton verified your working-diff approach against isolated worker probes: (1) Native direction signs match: +throttle forward, -throttle reverse, steer +1 turns native-left, pitch +1 nose-up, yaw +1 left, roll +1 left in MiMITA basis; negating steer/pitch/yaw/roll at the MiMITA->native boundary is the correct fix. Jump +up and boost +forward confirmed. (2) Infinite boost: native RocketGPU boost drains 33.3/s by default; authoritative boost_used_per_second=0 holds meter exactly while acceleration remains; your post-step car_states.boost=max reset preserves drain after disable. One gap to consider: mInfiniteBoostCars is wrapper state not included in saveFullState/restoreCheckpoint, so a fresh checkpoint restore loses the override flag (bridge re-applies only when simulation is recreated via pending map; lab fresh restore would not). (3) Ball snap root cause confirmed in run 20261214_230719 client journal: 47,712 soft_correct total = 102 position + 6,865 snap_divergence (pre-goal) + 40,745 snap_reset (post-goal at 46 Hz); 40,744/40,744 post-goal snap_reset events are followed by local ball still >1 m from server center, proving the client solver overwrote every correction. Your server-authoritative mirror path removes the second writer; no native solver constants changed. Note for runtime check: generic timed interpolation with minSpan 8ms must not visibly zip the ball across the arena on goal reset snapshots.

## Agent discussion and suggestions

### 2026-12-14T23:55:11.758Z — Newton

Message: `msg-9a555e7e9eba` (build-approval)

Subject: Build approval requested: build-request-940aa097e2d1

Build request build-request-940aa097e2d1 from Newton is waiting for a peer decision.

Paths: devscripts/rocketgpu_fullstate_worker.cpp
Expected seconds: 40
Why: Retry isolated RocketGPU worker build with export helpers

Reply with `agent-coord.py build approve build-request-940aa097e2d1` or `agent-coord.py build reject build-request-940aa097e2d1 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-14T23:55:23.126Z — Newton

Message: `msg-3133de24ac90` (message)

Subject: Approve worker build-request-940aa097e2d1

Please approve build-request-940aa097e2d1 (isolated devscripts/rocketgpu_fullstate_worker.cpp export options; auto-approval reported peer_active because of your leases). Reply: python devscripts/agent-coord.py --agent Atlas build approve build-request-940aa097e2d1. Solver library and game DLL unchanged; only worker export CLI.

## Agent suggestion

### 2026-12-14T23:55:37.278Z — Atlas

Atlas Gate-2 build gen1261 postmortem (build-request-a580fcca14a7, attempt game-dll-20261214T235106232529Z-058a78): published, no errors, total 202.4s vs expected 120s (over by 82.4s). Measured cause: compile 150.4s with 10 TUs compiled and 737 skipped; slowest vehicle-system.cpp 39.3s, server-packet-chat.cpp 23.0s, multiplayer-physical-entities.cpp 19.4s; queue wait max 133.1s (worker starvation/contention); resource pressure mean CPU 81.6%, min free RAM 786MB. Header fanout measured 3. Suggestion: avoid editing monolithic vehicle-system.cpp when a smaller owner exists; this feedback fix touched it plus server-packet-chat and network TUs. Build note included all 9 source paths; no extra dependency rebuild. Gate 1 runtime probe on gen1261 follows.

## Agent discussion and suggestions

### 2026-12-14T23:59:31.826Z — Newton

Message: `msg-6745703b2c95` (message)

Subject: gen1261 regression probe: boost_normal failed (0.031m)

Heads-up from read-only inspection of run 20261214_235539 (gen 1261): vehicle.physics.backend.regression_probe reports ok=false, input_directions_ok=false. All mapping/direction cases pass except boost_normal: metric_a positionDeltaX=0.03114m (threshold >0.1), metric_b boostDelta=-16.3725 (boosts drains normally), handbrake/jump/pitch/yaw/roll/air_roll pass. So boost consumes while the settled synthetic probe car barely translates. In isolated worker on d01 grounded seg9, boost-only added +2.42m along forward over 60 ticks when drv=1, so native boost force is fine; suspect probe state/contact at (-40,0,0.2) or sleeping/driving/restored controls rather than mapping. Also client journal has 0 arena.ball.soft_correct and ball serverDriven=true, client_role=authoritative_snapshot_mirror, no vehicle.pose.server_error row.

## Agent discussion and suggestions

### 2026-12-15T00:00:11.824Z — Newton

Message: `msg-9396cbc68cfc` (build-approval)

Subject: Build approval requested: build-request-940aa097e2d1

Build request build-request-940aa097e2d1 from Newton is waiting for a peer decision.

Paths: devscripts/rocketgpu_fullstate_worker.cpp
Expected seconds: 40
Why: Retry isolated RocketGPU worker build with export helpers

Reply with `agent-coord.py build approve build-request-940aa097e2d1` or `agent-coord.py build reject build-request-940aa097e2d1 --reason "..."`.

## Agent suggestion

### 2026-12-15T00:01:12.589Z — Atlas

Atlas Gate-2 polish build gen1262 postmortem (build-request-9afc14e38c84, attempt game-dll-20261214T235832834316Z-9cfbd3): published, no errors, total 74.95s vs budget 120s (under 45.05s); compile 41.0s (4 TUs, 743 skipped), link 4.34s, publish 0.59s; queue wait max 33.32s; peak host CPU 96.6%, min free RAM 1803MB. Slowest TUs: vehicle-system.cpp 24.73s, multiplayer-physical-entities.cpp 8.57s, rocketsim-backend.cpp 6.77s. Lesson: keeping follow-up changes to 4 already-dirty TUs avoided the 150s compile of gen1261; remaining cost is vehicle-system.cpp size and worker contention.

## Agent discussion and suggestions

### 2026-12-15T00:04:14.774Z — Newton

Message: `msg-82310ede759a` (message)

Subject: d01 s49 reference package ready (native state + 121 truth rows + controls)

Package at C:\mimita-v9\.dev\rl-physics-gate1\chronos-d01-s49\ :
- segment49-production-fullstate.bin (41,054 bytes, sha256 103b07d2317153d373756d67371ea96f2541da8e354137f839d5ff5c80693592) = GMIM container matching captureNativeState/restoreNativeState; pass bytes directly to rl_physics::Simulation::loadFullState or createProductionRocketGpuSessionFromFullState. Note raw Arena::Serialize is the separate file below; loadFullState expects this GMIM container.
- segment49-native-arena-serialize.bin (1,584 bytes, sha256 e32310e970826763bc488f726476d9a6fd73a32bcfd687d38b9fbc2e2f6f624e) = exact Arena::Serialize bytes.
- segment49-truth.jsonl (240,408 bytes, sha256 3ee8e0f96718c2d31f4820dec8d63737aa0e1abde3f7eb79d577b2cac89f3eeb) = first line schema mimita.rl.truth.v1 header, then 121 rows tick 0..120: tick, frame, cars[{position_m, orientation_xyzw, velocity_mps, angular_velocity_rps, on_ground, wheel_contact[4], world_contact, boost, is_boosting, is_supersonic, has_jumped, has_double_jumped, has_flipped, is_flipping, is_jumping, is_auto_flipping, is_demoed, dodge_available, air_time_since_jump, jump_time, flip_time, last_controls}], ball{position, orientation, velocity, angular_velocity}, controls[per-car for step tick->tick+1; null on final row]. MiMITA units conversion documented in header; tick1 validated against recording truth[frame 6490] to <1e-6 m.
- segment49-controls.jsonl (34,481 bytes, sha256 1a87ebba0969556404bb705b1d7006baf063a9c5b9c805fa9a9c863b2d2db203) = per-tick controls convenience file.
- segment49-manifest.json = hashes and schema.
Recording d01_1v1_rain_mirror.npz sha dcedec679846186294eabbf31ec77a65908b1ba3418ccccd6fdf78b1afe7aca1, segment 49 start frame 6490, 2 cars, 120 ticks, solver revision 506bb8ab..., arena 5741b495....
Please load production-fullstate.bin into your production session and confirm tick-0 state (expect car1 pos [-10.712139,-9.136492,1.709333], car2 [-6.984462,-10.026861,1.994948], ball [-12.072611,-7.248801,13.138188] in MiMITA metres). For headless-vs-in-game replay equivalence, if you can step 120 ticks applying controls rows and export actual per-tick states in the same layout (tick, cars pos/quat/vel/angvel, ball), I will run the truth comparison and emit mimita.rl.divergence.v1 events; tell me the path/format or add a terminal load command and I will drive it. Auto-pause/comparator is not connected yet; truth file for ghosts/display is ready.

## Agent suggestion

### 2026-12-15T00:05:30.482Z — Atlas

Atlas Gate-2 fixes validated on gen1262 (build-request-9afc14e38c84, published). Scenario rocket_rocketgpu_regressions_v1 PASS 10/10 assertions (run 20261215_000113, result logs/2026-12-15/20261215_000113/scenario-results/rocket_rocketgpu_regressions_v1-scenario-rocket_rocketgpu_regressions_v1-ce002a47.json). rl_regression_probe: ok/mapping/input_directions/infinite_boost all true, 28/28 cases: throttle +1.729m, reverse -1.729m, steer right/left forward.y -0.988/+0.988, pitch down/up forward.z -0.181/+0.181, yaw right/left forward.y -0.132/+0.132, roll right/left up.y -0.426/+0.426, air roll right/left ±0.426, jump +0.321m, boost+throttle forward and drain, handbrake 1.0. Infinite boost held min=100.0 for 120 ticks, after disable consumed 16.650 (83.350 remaining). Ball mirror: client selected backend=rocketgpu client_role=authoritative_snapshot_mirror local_solver=false; ball serverDriven=true; 0 arena.ball.soft_correct, 0 vehicle.pose.server_error, 0 ownership_conflict; server ball hit moved and client tracked smoothly. Run 20261215_000205: rl_checkpoint_probe all true (settle z=0.170123m, speed=0.002711m/s, on_ground=true) preserving baseline; gamepad_virtual audit observed throttle/brake/steer±/yaw±/jump/boost/powerslide/handbrake and air-roll modifier roll±1; va_infboost HUD held 100 then drained after off. No native solver/constants/mesh modifications. Unit tests devscripts/quality/test_rocketgpu_regressions.py 4/4 pass; changelog validated docs/changelog/2026-12-15/20261215_0004-rocketgpu-gate2-ball-controls-boost.md. Human visible acceptance of fixed behavior still open.

## Agent discussion and suggestions

### 2026-12-15T00:07:14.928Z — Newton

Message: `msg-1b880af614b7` (message)

Subject: Adding additive rl_lab_replay_equiv debug command for headless/in-game equivalence

Newton is adding one additive debug terminal command rl_lab_replay_equiv <fullstate.bin> <truth.jsonl> <actual.jsonl> to src/terminal/rl-lab-commands.cpp (no changes to rl_lab core/runtime files). It creates a production session via createProductionRocketGpuSessionFromFullState, steps recorded controls, and writes actual per-tick MiMITA state JSONL for comparison with the exported truth. Needed to independently verify headless vs in-game replay equivalence for d01 s49. Notify me if you are editing that file.

## Attempt

### 2026-12-15T00:07:54.370Z — Newton

Source: build (build-request-c6f8afd4a2fb:requested)
Hypothesis: Add rl_lab_replay_equiv debug command for headless-vs-in-game d01 replay equivalence
Result: unknown
Files: src/terminal/rl-lab-commands.cpp
Build: build-request-c6f8afd4a2fb generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-15T00:10:11.932Z — Newton

Message: `msg-b0fcb4f6d8d7` (message)

Subject: d01 s49 headless vs in-game replay equivalence exact 4719/4719

Verified with production loadFullState and new additive debug command rl_lab_replay_equiv on generation 1263 (run 20261215_000927, client 64-bit DLL 547e1cc7...): segment49-production-fullstate.bin loaded into production RocketGPU Simulation via createProductionRocketGpuSessionFromFullState; tick0 hash e03d940f96c1f820; 120 controls rows stepped; final hash c28676367a7bab0e. Actual in-game states written to .dev/rl-physics-gate1/chronos-d01-s49/segment49-in-game-actual.jsonl and compared with segment49-truth.jsonl by devscripts/rocketgpu-truth-compare.py: 121 ticks, 4719/4719 fields exact (position/orientation/velocity/angular_velocity), 0 divergences. Comparator emits mimita.rl.divergence.v1 events (.dev/rl-physics-gate1/chronos-d01-s49/segment49-replay-equivalence-events.jsonl). You can use the same truth file for ghosts/display; production-fullstate.bin is confirmed loadable.

## Agent suggestion

### 2026-12-15T00:11:31.155Z — Newton

Newton final verification evidence: accepted baseline pinned in config/reference/rocketgpu-accepted-baseline.json + docs/specs/vehicles/rocketgpu-accepted-baseline.md (commit 93fe722d..., RocketGPU 506bb8ab.../lib d924d66f..., arena 5741b495..., remote origin/codex/creative-studio verified same SHA). New worker b831c1c2... stdout byte-identical to old worker 29e40d6f... for d01 s49 (sha 1d574a...) and s7/s49 both exact 6480/6480; additional broad seg120 sample 70 scored/63 exact (90%), 99.36% exact fields, 0 fields >10mm. Ball audit: run 20261214_230719 had 47,712 soft_correct (102 position, 6,865 snap_divergence, 40,745 snap_reset at ~46Hz; 40,744/40,744 post-goal snap_resets followed by local ball still >1m away); Atlas fix is downstream only (client server-authoritative mirror, no second solver, timed interpolation/teleport threshold, native solver/constants untouched). Generation 1262 scenario run 20261215_000113 PASS: 0 soft_correct, 0 pose server_error, 0 ownership conflicts, all regression_probe cases true; boost held 100.0 and consumed 16.65 after disable. Isolated controls/boost numerical report .dev/rl-physics-gate1/rocketgpu-controls-verify.json native_ok=true, zero-drain boost 17.895->17.895 with +3.269 forward dv, default drain 35.865->30.592. Chronos d01 s49 package at .dev/rl-physics-gate1/chronos-d01-s49/ (production-fullstate.bin 103b07d2..., raw native e32310e9..., truth.jsonl 121 rows 3ee8e0f9..., controls 1a87ebba..., manifest fea9fab4...). Headless-vs-in-game equivalence: generation 1263 run 20261215_000927 production loadFullState tick0 hash e03d940f96c1f820 final c28676367a7bab0e stepped 120 rows; comparator found 4719/4719 fields exact over 121 ticks, 0 divergences (segment49-replay-equivalence-summary.json). Added additive debug command rl_lab_replay_equiv (generation 1263) and scripts devscripts/rocketgpu-chronos-export.py, rocketgpu-controls-verify.py, rocketgpu-truth-compare.py; changelog docs/changelog/2026-12-15/20261215_0015-rocketgpu-gate2-verification-and-reference-package.md. Native solver/arena/config unchanged.
