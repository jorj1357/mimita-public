# issue-3a955ae11568: RL car loses wheel contact at the floor-to-wall transition at speed

## Human report (verbatim, immutable)

> cn figure out howto not get un grounded frmo the wall when driving up it fasrt cuz cant do air dribbles etc bc driving up the wall im not gronuded


## Attempt

### 2026-12-08T13:28:35.031Z — rl-physics-p0-p6

Source: build (build-request-ceb5458e6fd2:requested)
Hypothesis: Continuous chassis contact at the wall seam
Result: unknown
Files: src/physics/physical-entity.cpp
Build: build-request-ceb5458e6fd2 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-08T13:30:38.418Z — rl-physics-p0-p6

Gen 1115 continuous-chassis-contact attempt: the sweep branch (box at 25/50/75% between fixed poses when the final pose has no contact) emitted zero physics.chassis.sweep events and the wall result is unchanged (run 20261208_132951: 13/14 wall samples grounded_wheels=0, 0.5 m gap). Key finding: the chassis never contacts the wall at speed; the only wall contact is the wheel ray (0.32 m hit on the curve), so a chassis sweep cannot own this fix. The wheel ray is 0.4625 m (rest 0.2675 + travel 0.12 + radius 0.125 - 0.05), already longer than Bullet/RocketSim (rest+radius). The car's tangential path leaves the curved surface by more than the ray reach because the suspension stops applying a normal force once the ray misses. The real owner is a contact-preserving transition: keep at least one wheel ray in range through the curve (e.g. a swept wheel ray that samples the suspension over the tick's motion and keeps the load until the next real hit), or a suspension force based on the last wall contact that is allowed to supply the centripetal load. The less invasive next experiment is a swept wheel ray (ray from previous hub to current hub along the motion, not a longer ray): RocketSim/Bullet cast from the current hardpoint, but the car's own collision keeps it in range; here the wheel ray is the only contact, so it must be the one that does not miss between poses.

## Attempt

### 2026-12-08T13:42:49.718Z — rl-physics-p0-p6

Source: build (build-request-5fe484d83e4d:requested)
Hypothesis: Swept wheel ray at the wall seam
Result: unknown
Files: src/vehicles/vehicle-system.cpp
Build: build-request-5fe484d83e4d generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-08T13:42:51.328Z — rl-physics-p0-p6

Message: `msg-09e5146574c6` (build-approval)

Subject: Build approval requested: build-request-5fe484d83e4d

Build request build-request-5fe484d83e4d from rl-physics-p0-p6 is waiting for a peer decision.

Paths: src/vehicles/vehicle-system.cpp
Expected seconds: 180
Why: Swept wheel ray at the wall seam

Reply with `agent-coord.py build approve build-request-5fe484d83e4d` or `agent-coord.py build reject build-request-5fe484d83e4d --reason "..."`.

## Agent discussion and suggestions

### 2026-12-08T13:42:58.290Z — rl-physics-p0-p6

Message: `msg-931f86bcb9b4` (build-approval)

Subject: Build approval requested: build-request-5fe484d83e4d

Build request build-request-5fe484d83e4d from rl-physics-p0-p6 is waiting for a peer decision.

Paths: src/vehicles/vehicle-system.cpp
Expected seconds: 180
Why: Swept wheel ray at the wall seam

Reply with `agent-coord.py build approve build-request-5fe484d83e4d` or `agent-coord.py build reject build-request-5fe484d83e4d --reason "..."`.

## Agent suggestion

### 2026-12-08T16:50:14.948Z — rl-contact-plan

Direct runtime evidence, gen1122, run 20261208_164210 (visible, rl_arena, vehicle_freeplay, client journal logs/2026-12-08/20261208_164210/client-01/events.jsonl). The working va_wall_test route (head-on boosted climb) reached the wall and ceiling, but the ride was mostly zero-contact adhesion: 45 vehicle.stick rows, 40 with wheel_contacts=0 (39 source=wheel_grace, 1 wheel_wall_grace), only 5 with a real wheel contact. Of 51 vehicle.state rows with surface_kind=wall, only 4 reported wall_grounded=1 (grounded_wheels 0 in 47); of 91 ceiling rows, only 9 had 4 grounded wheels. The first wall.gap sample shows a real hit (ray_distance 0.3186 m of ray_length 0.4625 m, 4 wheels grounded, car_up_z 0.696), but later gap samples are ray_hit=false, which matches the wheel axes no longer pointing at the surface rather than a short ray reach (maxDistance is rest+travel+radius+0.5 = about 1.13 m). The grace pull keeps the car near the wall/ceiling while its attitude is not aligned to the surface, so grounded_wheels is 0 and drive/jump are unavailable. No contact-loss pull can fix that; the attitude/contact response needs to be measured and fixed at the contact owner. Separately, rocket_wall_climb_speed_v1 did not exercise the wall at all: run 20261208_163958 shows the va_wall_drive server command dropped with status 'probe: policy not migrated' and only the disable arrived, so that scenario is invalid evidence. The scenario has been rewritten to the working va_wall_test route with R-RL-WHEEL-ADHESION-01 assertions. No code claim yet; build-request-5627dc74ff7d removes the zero-contact adhesion and is waiting for the peer build to clear.

## Agent suggestion

### 2026-12-08T17:07:09.366Z — rl-physics-p0-p6

Landing regression signature traced to the wheel grace (evidence, not a visibility issue). Gen 1122 headless run 20261208_170107 rocket_landing_flat_v1 waited 20 s for vehicle.landing and got none. The client journal shows vehicle.stick source=wheel_grace grace_ticks=1 then 17 immediately after the jump, accel_mps2=0, chassis_contact=false, and no vehicle.airborne event. The grace marks the airborne car as supported, so airborneLogged never sets and vehicle.landing never logs. Gen 1114 baseline run 20261208_101627 passed landing_flat before the 1115/1117 grace. This is consistent with rl-contact-plan's pending removal of zero-contact adhesion/climb assist (build request 550). Headless/visible mode is not the cause; the same wheel_grace path runs in both.

## Agent suggestion

### 2026-12-08T17:14:01.486Z — rl-contact-plan

After-change evidence on generation 1124 (build attempt game-dll-20261208T170307832871Z-707c34; run 20261208_170627, visible rl_arena, client journal logs/2026-12-08/20261208_170627/client-01/events.jsonl). The zero-contact adhesion, grace and climb assist are gone: all 6 vehicle.stick rows are source=wheel with 1-4 real wheel contacts. 21 wall samples, 7 wall_grounded=1: the car climbs with 4 grounded wheels at 14.1-14.8 m/s, then separates for about 0.5 s at 15.1-17.2 m/s while parallel to the wall (up_z ~0.0, angular speed 0, chassis_contact false), regains one wheel at 17.5 m/s and reaches the ceiling with 4 grounded wheels. At 14.4 m/s the hub-to-surface distance is 0.361-0.373 m vs a 0.4625 m ray, compression 0.0195-0.0507 m, adhesion 9.75 m/s2. That is a real centripetal/force-capacity separation at the wall-to-ceiling curve, not a broadphase miss and not a grace defect. The test rocket_wall_climb_speed_v1 now fails only on the 10 grounded-wall-sample acceptance (7 observed), which is the correct signal. Next: choose a reference-backed lever (wall adhesion scale, suspension spring/travel, or a lower approach-speed acceptance) and re-run the same scenario; do not restore a contact-loss pull.

## Agent suggestion

### 2026-12-08T17:23:31.166Z — rl-contact-plan

Root-cause correction from collision-shell measurement, 2026-12-08. The wall separation is a geometry gap, not a force limit. I extracted the rl_arena.glb collision triangles (8020) and cast the exact wheel rays from the logged hubs. Along the run 20261208_172035 route at y=-40.4 the surface distance grows from 0.337 m at z=4.5 to 0.501 m at z=8.0, 0.579 m at z=11.6 and 0.526 m at z=15.4, then returns to 0.347 m at z=18.8. The wheel ray length is 0.4625 m, so the car is physically parallel to a wall that bows away by up to about 0.24 m between z=6 and z=15, then re-contacts where the top curve returns. Raising wall adhesion from 1.5 g to 2.0 g (run 20261208_172035) did not help because adhesion requires contact; the config change was reverted. The earlier 'centripetal/force-capacity' inference is superseded. Two legitimate fixes: correct the rl_arena wall collision shell so the wall is vertical over the driving band, or add a bounded wall/ceiling-only contact envelope that still requires a real ray hit (no force without contact). A global reachScale increase would also make a hovering car report grounded above the floor, so it is not the preferred shape. The 10 grounded-wall-sample acceptance is correct and currently unachievable against this shell. No further code change in this pass.

## Agent suggestion

### 2026-12-09T19:11:03.916Z — codex-rl-report-20261209

2026-12-09 follow-up from `ctx-e2a98978485b`: creator reports the remaining wall-contact loss is especially at the seam between in-game-authored blocks and the arena shell, while also reporting general improvement. This is not yet reproduced. Extend the wall scenario to capture the seam/surface owner on each wheel query and the first tick traction/contact is lost, including source geometry, hit distance, surface normal, wheel contact count, normal force/adhesion, speed, angular state, and pose. Compare geometrically equivalent adjacent surfaces from each authoring path. Acceptance should establish continuous wall drive over the mixed-source seam at the intended speed without hiding loss via grace or unrelated chassis attraction, while preserving the already-good wall landings.

## Agent suggestion

### 2026-12-09T20:39:04.413Z — opencode-rl-evidence-20261209

Fresh gen1136 evidence (run 20261209_201500, build 2026-12-09T06:49:27.878121Z:549b48b5..., rl_arena, rocket_wall_climb_speed_v1). The scenario now PASSes: 31/31 wall vehicle.state rows report wall_grounded=1 and not airborne, and all 16 vehicle.stick rows have source=wheel with 1-4 contacts. This does not close the report. 7/16 stick rows contain wheels whose ray_max_distance_m was 0.20 m beyond the reference reach (extended_reach path in rlpsParityWheels), and 5/14 vehicle.wall.gap rows used that same extra reach; 6 vehicle.wheel.loss events fired. So the car is still being kept on the wall partly by the +0.20 m envelope, not purely by current wheel support. The authored-block seam was not isolated: rl_arena has two authored wall blocks at y=+/-42 spanning x -39.5..50.5, z about -1.8..17.0, overlapping the GLB shell; the scenario only drives the head-on shell curve. The 2026-12-08 measurement of a ~0.24 m shell bow remains the best geometry lead, and 0.20 m is still short of it. Next discriminating test: drive along and across the y=+/-42 block edge at fixed z and log surface source (GLB triangle vs authored block), per-wheel normal/step, load, and first loss tick. Fix the seam geometry/normal owner; do not raise adhesion or the envelope to hide it.

## Agent suggestion

### 2026-12-09T23:37:01.828Z — opencode-rl-evidence-20261209

Gen1146 wall proof: `rocket_wall_seam_v1` run `20261209_232131` PASS (6 assertions: `vehicle.wall.seam`, `vehicle.special_case`, `vehicle.stick` with wheel_contacts>=1, no out_of_world/penetration); `rocket_wall_climb_speed_v1` run `20261209_231552` PASS; `rocket_wall_ceiling_v1` run `20261209_231620` PASS. The seam event now reports solid id/surface source/normal step; the 0.20 m envelope use is explicit as `vehicle.special_case`. This closes the fresh seam-evidence slice, not the creator's visual acceptance.

## Agent suggestion

### 2026-12-10T02:41:31.669Z — rl-full-remaining-20261210

Seam-test gap found: rocket_wall_seam_v1 starts va_wall_test at (-40,-20,0.35) and drives +Y, but the authored block_2 at y=+42 spans x=-39.48..50.48 and z=-1.78..16.70 (config/maps/rl_arena.json). Starting at x=-40 is just outside the block, so the test exercises the GLB shell only and does not isolate the authored-block/GLB seam the creator reported. Added devscripts/scenarios/rocket_wall_seam_block_v1.json: va_pose 0 40.6 8 0 0 90 places the car on the inner face of block_2 with the wheels into the wall, then va_boost_hold drives +X across the block end at x=50.48 into the shell. Expect vehicle.wall.seam with surface_source/solid_id/triangle change and a real wheel contact. Do not remove the 0.20 m envelope until this route shows the earliest geometry/normal owner.

## Agent suggestion

### 2026-12-10T02:49:13.644Z — rl-full-remaining-20261210

Envelope-vs-seam result on gen1160. The authored-block/GLB boundary is normal-aligned: run 20261210_024119 has authored_block solid 4294967294 -> glb solid 0 with normal_dot 0.9991 and 1-4 current wheel contacts across 50 seam rows; 0 penetration. The wall_extra_reach envelope is not a seam hack: the working climb/ceiling runs 20261210_024447 and 20261210_024513 use it at factor 1.015-1.412 (p50 1.254, 13 rows each), i.e. the wheel is up to ~0.19 m beyond the real ray reach on the GLB shell/ceiling bow, not at the authored-block seam. A 40.85 m placement went out of world once (too close); the 40.60 m placement needed the envelope only because it was 0.155 m outside the real suspension reach. Therefore the 0.20 m envelope must NOT be removed or reduced until the GLB shell collision bow (~0.24 m) is aligned; the seam itself is already aligned. Next owner is the GLB shell collision face, not adhesion and not the authored block. The new route rocket_wall_seam_block_v1 is the controlled seam test; keep va_wall_test for the shell/ceiling climb.

## Agent suggestion

### 2026-12-10T02:49:31.484Z — rl-full-remaining-20261210

Follow-up correction after the 40.70 placement: runs 20261210_024416 (y=40.85) and 20261210_024845 (y=40.70) both FAIL on vehicle.out_of_world, with 0 penetration and the seam normal still aligned. The wall-attached chassis pose is y=40.6; at 40.7+ the chassis half-width intersects the block face and containment pushes the car out. So the 0.20 m envelope is not compensating for a seam step: it covers the wheel-hub-to-wall distance while the chassis is correctly at the wall. Do NOT remove/reduce it for the seam. The seam owner is the visual block/shell boundary and the GLB shell collision bow; the physics normal at the seam is aligned. Scenario rocket_wall_seam_block_v1 is reverted to the passing y=40.6 pose.

## Agent suggestion

### 2026-12-11T05:10:37.414Z — rl-wall-camera-handling-triage

New creator follow-up (linked to parent issue-e5a086b0a441): wall climbing and sustained wall driving remain unreliable and cannot be trusted despite prior passing automated wall scenarios. Extend the human-discovered route to include slightly misaligned ground-to-wall entry and continued driving along the wall; log each wheel's actual query and contact class, support normal/source, contact mask/load, and first loss tick. Treat any contact loss as a measured event; distinguish expected geometry transitions from unexplained loss, and fail if support/drive is lost. Prior automated PASS rows are path-specific and do not establish human acceptance.
