# issue-9fcd3d35c0bc: Rocket League vehicle handling: powerslide, wheel friction, landing, wall grip, and snagging

## Human report (verbatim, immutable)

> Issue tracker for Rocket League mode. I'm playing right now. It's gotten much better. It's gotten much better. I want to freeze this current behavior and make like some sort of gold behavior thing, probably going into how this shows, this is really good for like future AI use and like fun in general, being able to implement, like basically implement like what we're really stuck on next, I think the biggest next issues would be vehicle, I mean like NPC navigation of the Rocket League cars. But we already have like RLBot that like exists and it makes it so you can have a really powerful NPC. Like we already have the framework for this stuff. It's only been like a week. And it's like, it's not, it's not actually free. There's nothing that's free. But it costs much less than going, and you have much more control over it as well. Like you have Rocket League in the code here. I think that's awesome. But for the issues, Airroll does work. Power slide on the ground doesn't work. We need to get that. The wheels friction is much too high. Like if you land like sideways, then yeah, if you land sideways on your wheels then you'll bounce. If you don't land perfectly on your wheels, like you land on your edge, on the edge of the car, then you won't, like you won't just land. You'll hit the edge of the car and you like your velocity will be like almost totally killed. Dodge cancels the movement much too, like way too strong. Like if you cancel a dodge, it should be like you can't, you don't gain the speed from going back. Like if you dodge forward then cancel it by going back, you shouldn't, you're not, you shouldn't be able to rotate backward at all. Like you can only slow down the forward rotation. But you can kind of cancel it enough to be like. We also need to control a dead zone, like being able to, and like make it across, like up, down, left, right. So if you hold the stick like a little bit too far up or down while holding it left or right, it still counts as like a left or right hold. Landing on the walls, landing at all generally is an issue. Like also the car might be too big, like the hitbox, like the wheels might be too small and the car might be too big. And I can't just drive smoothly up the goal. I had another wheel bounce issue. We shouldn't, when you hit the world with your wheels, you shouldn't bounce at all. Like at least in the Rocket League mode. I know that this is based on like the like realistic vehicle implementation, but can't have any bounce whatsoever. Like we need the sticky force too. We need power slide. Friction for the wheels needs to get like much lower instead of, also I had another issue where I didn't fully land and I got stuck in geometry on my, on the side of the car. Sticky force is so that you can drive up a wall and with full throttle and like a little bit of speed, like you won't fall off the wall. Because right now when I'm driving on the wall, I'm not like stuck to the wall. It's still like, and it's like normal physics, like in real life if you were on a wall, it would kind of be like this. But it's Rocket League, so we need to make it like a, like arcade. Like you can, you can stick to the wall. I had another issue. I just like hitting, I was on the wall and then I was driving normal. And I think I'm like too far inside of the wall maybe. I don't know. The hitbox hit some invisible thing on the wall and then I got hit off of the wall. So we can't have any, any like snagging, any edges, any, any non-smooth edges. I do think the wheels might benefit from being bigger. And in Rocket League mode, there's no wheel bounce. There should be no wheel bouncing. And I think we need to further invest, we need to make so the walls have texture in the Rocket League. RL Arena is the map, but the walls are just invisible totally right now. We need to be able to see the walls. And we need to get the sticky force and no more wheel bouncing at all. Better dodge canceling like it doesn't, no bouncing from like landing on your wheels, just like at all. Like I don't think you should bounce at all unless you're hitting the ball. But I don't know how to get the underlying physics to behave good like that. The ball also has an issue where it's like I hit it, but it doesn't, the server doesn't count it. So we need like networking for that. Power slide doesn't work on the ground. And friction is much too high for the wheels on the ground, I think. Wheels might not be big enough or the hitbox is too, or the wheels might not be low enough, like away, like far enough from the hitbox. Still having some issues landing on the edges. If I land on like just my front wheels and then I just go forward, then I might end up like landing strangely and then landing on like two wheels and then only driving on those two wheels. And then I'll be like tilted and I'm not going the direction that I intended to go. Like it should be very simple. And you should not lose speed by jumping from the ground onto the wall. You should be able to continue your speed because it's like a natural nice bounce. Yeah, there's like just some issues where I don't, I won't settle. Yeah, the physics aren't there fully yet either. So we need to compare what is like bullet physics have versus our physics and what are our physics doing wrong and what can we do with Bullet Physics? I think that's the main thing


## Agent suggestion

### 2026-12-09T20:27:28.497Z — wake-sidebar-test-2

[wake-sidebar-test-2 routing ctx-e2a98978485b] Evidence clauses for this issue's traction/wall-grip scope, observed 2026-12-09:
- Track EVERY traction loss with cause and an intended/not-intended flag (explicit user ask). Suggested acceptance evidence: per-event log (surface owner, wheel contacts before/after, grip state), not aggregate counts.
- Traction loss reproduced at the seam between in-game authored blocks and DLB-authored blocks at the wall intersection; that location detail discriminates from generic wall grip.
- Side-of-car against a wall: car snags/sticks and is hard to drive away (user hypothesis: special wheel rules; unknown). Fits this issue's snagging scope; floor-to-wall curve contact loss itself remains issue-3a955ae11568 (linked).

## Agent suggestion

### 2026-12-09T20:36:48.166Z — runtime-verification

ctx ctx-e2a98978485b (2026-12-09 voice report) adds three cases to this issue. OBSERVED in server journal logs/2026-12-09/20261209_184824_01/server-01/events*.jsonl: vehicle.landing first_contact wheels=164 chassis=69; landing.edge wheel_mask rear-pair(12)=31 vs front-pair(3)=5; vehicle.state surface_kind=wall total=2857 with grounded_wheels=0 on 1992 (70%) and airborne on 1501. (1) Rear-wheel-only landing settles slowly and still reads airborne, front-wheel landing does not; user asks whether an artificial slowing/special wheel rule causes it. (2) Traction loss recurs at the seam between in-game authored blocks and DLB-authored blocks; user asks to track every traction-loss tick and why. (3) Side-of-car against a wall is hard to leave (inverse snag; see also issue-9b7bf195d8af). HYPOTHESIS (user, untested): wheels should protrude beyond the body sides so a side landing touches wheels and self-settles; config/vehicles/octane_rl.json hubs y=+/-0.259 front / +/-0.295 rear with width 0.22 put outer faces at 0.369/0.405 m, inside the 0.4335 m half collision width, and collisionRadius=0; the file comment forbids widening the box to fake wheel width, so hub/track change is the distinct lever. UNKNOWN: cause of slow rear settle (suspension tuning, telemetry cadence per issue-8dae6f73881c, or attitude logic); whether right-side two-wheel non-settle + no-rotate report was camera confound (user unsure).

## Agent suggestion

### 2026-12-13T22:27:43.522Z — physics-parity-experiments

Source-parity implementation packet added at docs/research/physics-parity/native-physics-experiment-handoff.md. This is an implementation proposal, not a confirmed runtime diagnosis. The corrected Python harness independently implements CatSim, counts executed states, distinguishes 4,096 unique ray patterns from eight repeated flags, sweeps suspension contact counts 1-4, and computes the present Octane inertia/contact-point friction outputs.

Requested implementation sequence: preserve all existing behavior as the default; add three independent hot-reloaded RL profile selectors; implement only (A) the low-dot suspension relVel=0 branch, (B) RocketSim hardpoint velocity for friction-curve sampling, and (C) contact-point Jacobian/effective mass while keeping the existing COM-height projected impulse application. One code build should enable A/B/C; use profile reload to run baseline, A-only, B-only, C-only, then combinations without rebuilding each trial.

The handoff gives exact SI outputs, source paths, current Octane inertia/box/hub geometry, required diagnostic fields, front/rear landing, wall-drive/release and 10/15/20 m/s powered-180 scenarios, applicable rl-freeplay-1to1.md acceptance values, and five named fault mutations for each treatment. It directs the implementation owner to preserve damping anti-reversal and impulse caps, update the normative spec and canonical event names before behavior edits, use the approved dev-loop build path once, and report source, runtime, FPS/server tick and creator acceptance separately. No runtime defect is claimed; baseline and treatments still need pinned live runs.

## User context

### 2026-12-13T22:33:57.787Z — opencode

<!-- user-context:ctx-5eb4237071f1 -->
Context: `ctx-5eb4237071f1`
Source reference: `ses_d8e756d79ffe72Nh10tE2tqu6v:msg_2718a9282001PWZZNyPXyE5Shs`

> Implement the existing handoff:
> 
> `C:/mimita-v9/docs/research/physics-parity/native-physics-experiment-handoff.md`
> 
> Parent issue: `issue-9fcd3d35c0bc`
> 
> The read-only research and implementation planning have already been completed. Do not restart the broad physics investigation.
> 
> Implement the three independently selectable native physics improvements described in the handoff:
> 
> A. Suspension relative-velocity threshold.
> 
> B. Wheel-hardpoint velocity sampling for friction.
> 
> C. Contact-point effective-mass calculation.
> 
> Use the existing approved build infrastructure. Aim for one initial C++ build, followed by JSON hot-reloaded experiments.
> 
> Run baseline, A-only, B-only, C-only and appropriate combined configurations.
> 
> Prioritize:
> 
> - Front/rear wheel landing.
> - Wall driving and release.
> - Powered 180-degree powersliding.
> - Physics accuracy and performance.
> - Permanent regression protection.
> 
> Execute the specified fault mutations and preserve all measured evidence and failed attempts.
> 
> Do not integrate RocketSim, CatSim or Bullet into MiMITA.
> 
> Continue autonomously through implementation and verification. Report blockers with exact evidence rather than restarting research.
> 
> The deliverable is a playable MiMITA Rocket League session with experimentally verified native physics improvements.

## Attempt

### 2026-12-13T22:49:30.262Z — physics-parity-impl

Source: build (build-request-5f61332a92e8:requested)
Hypothesis: One build enables native physics experiment selectors A/B/C; trials then run from JSON hot reload
Result: unknown
Files: src/vehicles/vehicle-profile.h, src/vehicles/vehicle-profile.cpp, src/vehicles/vehicle-system.cpp, config/vehicle-profiles/rl_soccar.json, config/vehicle-profiles/rl_soccar_freeplay.json
Build: build-request-5f61332a92e8 generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-13T22:49:31.092Z — physics-parity-impl

Message: `msg-dcc05089d9a0` (build-approval)

Subject: Build approval requested: build-request-5f61332a92e8

Build request build-request-5f61332a92e8 from physics-parity-impl is waiting for a peer decision.

Paths: src/vehicles/vehicle-profile.h, src/vehicles/vehicle-profile.cpp, src/vehicles/vehicle-system.cpp, config/vehicle-profiles/rl_soccar.json, config/vehicle-profiles/rl_soccar_freeplay.json
Expected seconds: 420
Why: One build enables native physics experiment selectors A/B/C; trials then run from JSON hot reload

Reply with `agent-coord.py build approve build-request-5f61332a92e8` or `agent-coord.py build reject build-request-5f61332a92e8 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-13T22:49:50.596Z — physics-parity-impl

Message: `msg-f0593b12bb13` (question)

Subject: build-request-5f61332a92e8 second ask

Second ask for build-request-5f61332a92e8 (native physics experiment selectors). My paths are src/vehicles/vehicle-profile.h, src/vehicles/vehicle-profile.cpp, src/vehicles/vehicle-system.cpp and two config/vehicle-profiles JSONs. Your active leases are src/entities/player.cpp, src/entities/player-animation.cpp, src/network/multiplayer-interpolation.cpp. No path overlap, no active build, resource policy reports available. Please approve or object; otherwise I record no-response and proceed under the two-ask rule.

## Agent discussion and suggestions

### 2026-12-13T22:50:13.239Z — physics-parity-impl

Message: `msg-f9c758a30a24` (build-approval)

Subject: Build approval requested: build-request-5f61332a92e8

Build request build-request-5f61332a92e8 from physics-parity-impl is waiting for a peer decision.

Paths: src/vehicles/vehicle-profile.h, src/vehicles/vehicle-profile.cpp, src/vehicles/vehicle-system.cpp, config/vehicle-profiles/rl_soccar.json, config/vehicle-profiles/rl_soccar_freeplay.json
Expected seconds: 420
Why: One build enables native physics experiment selectors A/B/C; trials then run from JSON hot reload

Reply with `agent-coord.py build approve build-request-5f61332a92e8` or `agent-coord.py build reject build-request-5f61332a92e8 --reason "..."`.

## Agent suggestion

### 2026-12-13T22:57:24.733Z — physics-parity-impl

Implementation build published: game DLL generation 1218 (sha256 f666c4bb7f65d5808c2d47d5f4e9afda963e22529b3f6802d6c6a32e866fd1e8), build attempt game-dll-20261213T225029880366Z-009bf6, status ok. Changed game sources include src/vehicles/vehicle-profile.cpp, src/vehicles/vehicle-system.cpp and src/vehicles/vehicle-profile.h (26-source header fanout, 23 recorded). The working tree matches the build snapshot byte-for-byte for all three files.

Postmortem (measured): compiled 29 TUs, skipped 712; compile 283.7 s, link 4.2 s, publish 0.5 s, total worker 302.0 s. Slowest TU src/vehicles/vehicle-system.cpp 42.4 s with queue_wait 199.1 s. Largest measured cause of wall time is queue wait caused by other agents' concurrent work in the same snapshot, not this change: the header fanout is inherent to adding typed profile fields, and the licensing fanout is 23 vs the 26 predicted by dependency_graph.py. Suggestion: keep this header change a one-time cost and never edit vehicle-profile.h per trial; trials must stay on JSON hot reload. No further build is needed for the A/B/C matrix.

Note for the record: no compile errors, no warnings surfaced in the build output for the three changed files.

## Agent suggestion

### 2026-12-13T23:13:07.307Z — physics-parity-impl

Implementation evidence, generation 1218 (game DLL sha256 f666c4bb7f65d5808c2d47d5f4e9afda963e22529b3f6802d6c6a32e866fd1e8):

1. Profile surface: VehicleProfile gained a VehiclePhysicsExperimentProfile block plus a content-revision hash (FNV-1a of the profile file bytes) in src/vehicles/vehicle-profile.{h,cpp}; both RL profiles carry the block with all three selectors false. No other profile value changed.
2. Physics: three independent selectors in rlParityWheels. A changes only relVel (0 when denom<=0.1); B changes only which point supplies the friction curve velocity; C changes only the bilateral denominator lever while the impulse stays applied at the COM-height projected point. Anti-reversal damping, the 12000*dt cap, spring scale, axle/steer, curve tables and the inertia are untouched.
3. Diagnostics (5 canonical names added): vehicle.physics.experiment.config, .suspension, .friction.curve, .friction.mass, .experiment.tick. All are vehicle.physics.* so the existing live-reloadable category gate keeps ordinary play quiet; the samples cost nothing when the trace is off.
4. Baseline oracle on a real trace run (run 20261213_225801, generation 1218, all selectors false): 13,650 sampled rows, 4,232 flat-ground effective-mass rows, 0 oracle failures. The flat-ground rows rebuild the bilateral denominator from the logged contact lever, axle and the documented Octane inertia (13.51696796, 75.17679459, 84.21018451 kg m^2) and match it, which is also the baseline-inertia preservation check.
5. Fault mutations: all 15 named mutations in the handoff are executed against the same assertion code and each is caught by its owning check (A1 rel_vel/threshold, A2 boundary, A3 clip_inv, A4 sign, A5 caps, B1-B4 sample velocity, B5 threshold, C1/C2/C3/C5 flat-ground denominator reference, C4 application point). Preserved at docs/research/physics-parity/results/_mutations.json; permanent test devscripts/quality/test_physics_experiment_oracles.py (19 tests) pins the handoff's exact scalar rows.

Config-revision validity is already observable: in run 20261213_225801 the client logged a spawn-window fallback revision 3978618324789747119 and then the matching rl_soccar_freeplay revision 7556250360411034370 that the server used, so a trial whose roles disagree is mechanically rejectable.

## Agent suggestion

### 2026-12-14T00:04:47.236Z — physics-parity-impl

Measured matrix complete (generation 1218 initial build; trials 1218-1228 with the same vehicle physics object; live session generation 1224). Durable evidence: docs/research/physics-parity/results/EXPERIMENT-SUMMARY.md plus one JSON/Markdown report per run, run ids in the _trial-*.json manifests.

ORACLE: 167,046 live per-tick samples across 10 trace runs (baseline, A, B, C, ABC on rear-wheel landing and powered 180), 7,760 flat-ground contact-lever reference rows, 0 failures. Max abs errors: clip <1e-9, selected relVel <1e-6 m/s, curve input <1e-6, bilateral impulse 1.5e-5 N*s. The flat-ground rows rebuild the denominator from the logged contact lever + axle + the documented Octane inertia, so the baseline inertia is also confirmed unchanged.

TREATMENT MAGNITUDE ON REAL STATES (within-row counterfactual): A hides up to 10.86 m/s of relative velocity on low-dot rows, mean damping-impulse difference 3.55 N*s, worst 50.4 N*s. B changes the curve side speed by 0.111 m/s mean (max 2.01) and the curve input by 0.018 mean (max 0.543). C raises the flat-ground denominator 1.28-1.33x mean (max 1.71), i.e. the lateral impulse falls ~20-24%.

BEHAVIOUR MATRIX (trace off, 5 routes x 8 configs): all configs pass rear landing, front landing, powered 180 and the normal-steer control. AB and AC FAIL rocket_wall_climb_speed_v1 3/3 each: 39-47 wall-surface samples but only 4-6 wheel-grounded, versus 13-16 grounded for baseline, A alone (3/3 pass), B, C, BC and ABC. This is a reproduced risk of enabling A together with B or C, not yet a proven cause; the route is a threshold route owned by issue-3a955ae11568 and needs a fixed-tick wall harness. Consequence: A is left disabled.

FAULT MUTATIONS: all 15 executed and each caught by its owning check (A1 rel_vel, A2 boundary, A3 clip_inv, A4 sign, A5 caps, B1-B4 sample velocity, B5 threshold, C1/C2/C3/C5 flat-ground denominator reference, C4 application point). Preserved at results/_mutations.json; permanent tests devscripts/quality/test_physics_experiment_oracles.py (19 tests) pin the handoff's exact scalar rows.

REGRESSION: the three new routes are in rl_gold_baseline_v1.json; the five experiment routes pass at baseline and are recorded in results/rl-experiment-baseline.json.

ENABLED: rl_soccar.json all false (competitive baseline, creator gate); rl_soccar_freeplay.json has sampleFrictionCurveAtWheelHardpoint=true and calculateFrictionEffectiveMassAtContact=true, A=false. Live session run 20261214_000055 (rl_arena, mode 60, server 14444, client 29636) runs that revision on both roles (server revision 5322050264131799144 at tick 1, client the same at tick 508). Hot reload without restart was observed on the earlier session: server moved from revision 15665455536173390682 to 5322050264131799144 at tick 10,611.

OPEN: creator feel acceptance of B+C (powerslide, wall grip, landing); fixed-tick wall harness for the AB/AC window; full gold-suite baseline (only the five experiment routes are recorded).

## Attempt

### 2026-12-14T00:33:16.342Z — physics-wall-landing

Source: build (build-request-67e0d9d5240c:requested)
Hypothesis: Chassis support ownership yield plus the inertia length correction already in the tree
Result: unknown
Files: src/physics/physical-entity.cpp, config/vehicles/octane_rl.json, config/vehicle-profiles/rl_soccar_freeplay.json
Build: build-request-67e0d9d5240c generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-14T00:33:19.946Z — physics-wall-landing

Message: `msg-f881b88ab835` (build-approval)

Subject: Build approval requested: build-request-67e0d9d5240c

Build request build-request-67e0d9d5240c from physics-wall-landing is waiting for a peer decision.

Paths: src/physics/physical-entity.cpp, config/vehicles/octane_rl.json, config/vehicle-profiles/rl_soccar_freeplay.json
Expected seconds: 150
Why: Chassis support ownership yield plus the inertia length correction already in the tree

Reply with `agent-coord.py build approve build-request-67e0d9d5240c` or `agent-coord.py build reject build-request-67e0d9d5240c --reason "..."`.

## Agent discussion and suggestions

### 2026-12-14T00:33:26.247Z — physics-wall-landing

Message: `msg-ffe1288d50a0` (build-approval)

Subject: Build approval requested: build-request-67e0d9d5240c

Build request build-request-67e0d9d5240c from physics-wall-landing is waiting for a peer decision.

Paths: src/physics/physical-entity.cpp, config/vehicles/octane_rl.json, config/vehicle-profiles/rl_soccar_freeplay.json
Expected seconds: 150
Why: Chassis support ownership yield plus the inertia length correction already in the tree

Reply with `agent-coord.py build approve build-request-67e0d9d5240c` or `agent-coord.py build reject build-request-67e0d9d5240c --reason "..."`.

## Agent suggestion

### 2026-12-14T00:39:18.936Z — physics-wall-landing

Inertia root cause found and fixed (data, not tuning). config/vehicles/octane_rl.json had length=2.20507 while collisionLength=1.20507; refreshMassProperties (physical-entity.cpp:170-175) derives inertia from (length,width,height), so the car ran with pitch inertia 75.18 and yaw 84.21 kg m^2 instead of the collision-box values 24.02 and 33.06 (pitch 3.13x, yaw 2.55x too large). The file already carried a commented-out 'length: 1.20507' line, so the wrong value was known but live. Corrected length to 1.20507; inertia is now (13.517, 24.025, 33.058).

Measured effect on generation 1228 tree (selectors baseline), rear-wheel drop (nose 25 deg up, 4 m):
- before: first contact wheels, wheel_mask 12 (one axle), tilt 18.1 deg, vehicle.rest at +89/+87/+90 ticks = 0.73-0.75 s
- after: first contact wheels, wheel_mask 15 (all four), tilt 3.7 deg, rest at +60 ticks = 0.50 s
Front-wheel drop (nose 25 deg down):
- before: mask 3, tilt 19.1 deg, rest +120 ticks = 1.00 s
- after: mask 15, tilt 1.4 deg, rest +53 ticks = 0.44 s
So the car now lands on all four wheels and settles in about half the time. Runs: 20261214_002954 (rear), 20261214_003008 (front), 20261214_003022 (powered 180). Reports: docs/research/physics-parity/results/inertia_baseline_*.json.

Also in flight: build 1228 (sha256 bd9c18bb2dc16a0cb8a16f2152b859ffef34d9ec8623386f0df446cb01f97005) adds a scoped chassis-contact yield (R-RL-WHEEL-SUPPORT-OWNER-01): a chassis-world contact is dropped only when >=2 wheels are loaded, the normals agree at >=0.8 and penetration <=0.02 m; deep, different-face and corner/edge cases keep the full manifold. Regression gate: rocket_landing_roof_v1, rocket_landing_tilted_v1, rocket_landing_side_wheels_v1, rocket_rigidbody_settle_v1, rocket_rigidbody_settle_perturbed_v1, rocket_no_underground_v1.

Note on W1 (flatten the climb face): the wall is assets/maps/rl_arena.glb (16 meshes, one stadium_wall material, produced by devscripts/rl-arena-material.py from assets/maps/rl/arena.glb). A blind vertex edit risks the goal recesses (meshes 8-15) and the top curve, so it needs the mesh owner or a screenshot-verified pass. The measured adhesion budget is the alternative: v_max = sqrt((0.5+stickyWall)*6.5*R); at the measured transition radius R=2.5-7 m, 15 m/s needs stickyWall 5.3-14.9.

## Attempt

### 2026-12-14T00:57:35.870Z — physics-wall-landing

Source: build (build-request-9287f5c67fa3:requested)
Hypothesis: JSON feel-tuning surface plus wall along-surface probes
Result: unknown
Files: src/vehicles/vehicle-profile.h, src/vehicles/vehicle-profile.cpp, src/vehicles/vehicle-system.cpp, config/vehicle-profiles/rl_soccar_freeplay.json
Build: build-request-9287f5c67fa3 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-14T02:30:43.048Z — physics-wall-landing

Source: build (build-request-32d79a95e4e2:requested)
Hypothesis: Wall hold rule plus ball correction policy
Result: unknown
Files: src/vehicles/vehicle-profile.h, src/vehicles/vehicle-profile.cpp, src/vehicles/vehicle-system.cpp, src/network/multiplayer-physical-entities.cpp, config/vehicle-profiles/rl_soccar_freeplay.json
Build: build-request-32d79a95e4e2 generation=0
Run: 
Next: wait for build approval and publish
