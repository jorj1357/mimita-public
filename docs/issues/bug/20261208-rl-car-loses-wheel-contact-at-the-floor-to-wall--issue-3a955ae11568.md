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
