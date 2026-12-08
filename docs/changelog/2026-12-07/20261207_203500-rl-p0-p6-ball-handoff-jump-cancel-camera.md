// 2026-12-07 20:35 EST
/* purpose
* record one source/config session for the RL P0-P6 physics/camera pass
* link the user report, live evidence, implementation, and pending proof
* keep build evidence separate from runtime and human acceptance
* this file DOES NOT claim the build or runtime proof succeeded
*/

# RL P0-P6 ball handoff, jump ticks, dodge cancel, wall stick, camera

# Task

- Task ID: session-rl-p0-p6
- Session ID: session-rl-p0-p6
- Owner: rl-physics-p0-p6
- Focus: Rocket League physics and camera
- Summary: Implemented P0-P6 source changes: age-compensated position-only ball handoff with 60 Hz ball snapshots and delta contact requests; analytic sphere ball; ball speed/spin config; wall adhesion grace; deterministic 60 Hz jump hold; side-dodge cancel latch; surface-relative camera with a separate ball cam; dribble/camera evidence and camera rate budget. Gen 1094/1095 published; ball hit and moving handoff scenarios PASS. Dribble/camera build queued; no full runtime/240 FPS proof claimed.
- Status: source saved, build queued
- Date, time, timezone: 2026-12-07T20:35:00-05:00
- Branch: codex/creative-studio
- Base commit: 85edd64bb811f53c4cd04ce12a2ecf770c0998be
- Final commit: 85edd64bb811f53c4cd04ce12a2ecf770c0998be (no commit made)

# Pre-existing changes

- The workspace already contained unrelated modified and untracked docs, issue files, `ROADMAP.md`, `docs/specs/input/input-router.md`, and `devscripts/blender-ai` from other agents. This session did not create or modify those paths.
- Live human run `20261207_190347_01` (server PID 3112, client PID 13092, `rl_arena`, `vehicle_freeplay`) was used read-only and was not stopped or adopted.

# Requested behavior

- User: "still driving up the wall i dont sitck to the wall the whole time it need sot be stuck whole time" and "yes start with p0 try to do p0 to p6 all".
- Earlier in the same report: bottom-center teal max-speed marker, ball with no max speed, consistent ball movement, camera inside the arena and surface-relative, higher editable ball cam, side-dodge cancel, wall/curve wheel contact and flip, dribble/air-dribble/flip-reset support, 1-5/6-15 60 Hz jump hold ticks, and 240 FPS / 60 Hz plus controls regression proof. NPC behavior and 1v1/2v2/3v3 stay later.

# Decision record (required for every source or config change)

## Decision record

- Problem and observed evidence: live run `20261207_190347_01` had 1558 `arena.ball.soft_correct` rows (p50 0.455 m, p90 7.385 m, max 24.771 m), 28 `arena.ball.hard_resync` rows up to 51.14 m, 208 accepted client contact requests vs 77 server physical contacts, and a 21.98/39.25 -> 18.56/33.15 m/s cut in one 30 Hz snapshot with identical server velocity. Source inspection found `kMaxCorrectionSpeed` capping `serverVelocity + errorVec*2.5` (the whole desired velocity) at 10 m/s and a 0.20 velocity mix. The user also reported wall-stick loss, side-dodge cancel failure, and requested the fixed-tick jump model.
- Options considered:
  1. Keep the server-authoritative ball and shrink the velocity spring or its cap - rejected because velocity correction ties ball speed to snapshot rate and continues the reported braking.
  2. Make the ball client-owned in freeplay - rejected because changing authority breaks the multiplayer contract; the user chose the server handoff fix.
  3. Keep the server authoritative, age-compensate the snapshot, correct position only, send ball state at 60 Hz, and send contact deltas - chosen.
  4. Remove the side-dodge cancel latch and rely on the proportional RocketSim value - rejected because observed `opposing` was 0.15-0.37 and `cancel_scale` stayed 0.63-0.85; the car kept its 9.5 rad/s spin.
  5. Keep world-up camera height - rejected because world-up is parallel to a wall and pushes through a ceiling; the surface-normal frame is chosen.
- Why this option: it preserves server authority and the accepted landing behavior while removing the measured braking and the reported wall/cancel/jump failures. Values are config-driven so they can be tuned without another rebuild.
- Falsifiable check: an isolated `rl_arena` run must show no `divergence_safety` resync, a ball handoff error under 5 cm / 0.1 m/s, a 5-tick jump lower than a 15-tick jump, a full cancel with `latch=true` and 90-95% spin removal, wall adhesion through a seam, and a surface-relative camera that never sits at the old 0.45 m car distance.
- Rollback: revert the source/config files listed below; no database, profile, or user data was changed.
- Source/config scope: 19 compiler/config paths plus the specs, handoff, issue notes, `devscripts/rl-events.py`, and this changelog.

# Specification alignment

- `docs/specs/vehicles/rl-freeplay-1to1.md` §11, §12a, §10, §14, §17: updated ball cap/spin, position-only handoff, 60 Hz snapshots, delta contact, 16-tick wall grace, jump/dodge decisions, and acceptance.
- `docs/specs/vehicles/rocketsim-parity.md` §5.5 and the decision log: updated exact RocketSim ball values and the intentional no-cap deviation; surface-relative/ball-cam decision.
- P1 analytic sphere is included in the retry: the ball has no local triangle proxy; world and body/car contact use exact sphere tests, and the spawn event records `collision_triangles=0`.

# Exact implementation changes

## File: `src/network/multiplayer-physical-entities.cpp`

- Lines/functions: `mpProcessPhysicalEntityStatePacket` ball branch, client ball spawn.
- Old behavior: `desired = serverVelocity + errorVec*2.5`, capped to 10 m/s, mixed 0.20; only reset/>25 m snapped.
- New behavior: age estimated from the measured inter-snapshot interval (half interval, cap 50 ms), age-compensated expected position, position-only correction <=0.05 m/snapshot, snap only reset or >1 m; 1 Hz `arena.ball.handoff` sample. Client ball uses map spin/angular damping/max linear override. The old 60 Hz tick assumption saturated at 100 ms on the ~54 Hz proof server.
- Reason: remove the reported beach-ball braking and let a resting ball converge without velocity tremble.

## File: `src/network/physical-entity-replication.cpp`

- Old behavior: state packet every other 60 Hz tick (30 Hz).
- New behavior: every 60 Hz tick while an arena ball exists; ordinary entities stay 30 Hz.
- Reason: fresher authoritative ball state for the handoff.

## File: `src/network/server-packet-chat.cpp`

- Old behavior: `ball->velocity = clientBallAfter` on an accepted client contact.
- New behavior: apply `after - before` delta, 5 m proximity, 46 m/s delta cap, server-before/after error dedupe, log `client_delta_velocity` and `already_applied`.
- Also added `va_ball_set` (authoritative test placement) so the client `ball_set` command can place the ball after the car settles; the server logs `arena.ball.set`.
- Reason: the absolute future velocity was applied at the wrong server tick and caused the second handoff failure; the dribble scenario needs a post-settle placement.

## File: `src/physics/physical-entity.h` / `src/physics/physical-entity.cpp`

- New behavior: `maxLinearSpeedOverride` (-1 global, 0 no cap, >0 cap) used by the fixed-step clamp.
- Reason: the arena ball has no cap without changing every other object.

## File: `src/gamemode/map-config.h` / `src/gamemode/map-config.cpp` / `src/gamemode/arena-ball.cpp`

- New behavior: `maxAngularSpeed` (default 6) and `angularDamping` (default 0) map fields; ball uses them and the linear override.
- Reason: match RocketSim `BALL_MAX_ANG_SPEED` and Bullet's zero angular damping, with creator no-cap.

## File: `config/maps/rl_arena.json`

- New behavior: `maxSpeed: 0`, `maxAngularSpeed: 6.0`, `angularDamping: 0.0`.
- Reason: creator no-cap and RocketSim spin defaults.

## File: analytic sphere ball (`src/physics/physical-entity.cpp`, `src/gamemode/arena-ball.cpp`, `src/network/multiplayer-physical-entities.cpp`)

- Old behavior: the arena ball authored a 16x32 sphere triangle mesh; the entity pair path tested that mesh and aggregated triangle normals into a center-line contact.
- New behavior: the ball authors no local triangles. `PhysicalEntityShape::Sphere` uses a centre±radius world AABB, exact sphere-vs-world-triangle contact, a dedicated sphere-vs-body/car pair path, sphere-sphere contact, and the existing `2/5 m r²` sphere inertia. The client spawn and server spawn both skip mesh generation.
- Reason: user requested the ball be 100% a sphere, not a tessellated proxy.

## File: `src/vehicles/vehicle-system.cpp`

- Wall stick: 16-tick full-strength grace, chassis-normal fallback, source/grace fields.
- Jump: deterministic 60 Hz hold model; `vehicle.jump.hold`; min/max hold fields on `vehicle.jump`.
- Dodge: per-channel cancel comparison, `cancelOppositeThreshold` latch, residual flip-axis damping after the torque window.

## File: `src/vehicles/vehicle-types.h` / `src/vehicles/vehicle-profile.h` / `src/vehicles/vehicle-profile.cpp`

- New state/profile fields for jump hold ticks and dodge cancel channels/latch/threshold.

## File: `config/vehicle-profiles/rl_soccar.json` / `rl_soccar_freeplay.json`

- New behavior: `minJumpHoldTicks: 5`, `maxJumpHoldTicks: 15`, `extraJumpDeltaVelMps: 2.9166`, `cancelOppositeThreshold: 0.5`.

## File: `src/camera.h` / `src/camera.cpp` / `src/engine/engine-tick-camera.cpp` / `config/cameras/vehicle-camera.json`

- New behavior: `followSurface` distance along the look-back tangent, height along the support normal; surface up blend from wheel/chassis normal; separate ball-cam distance/height/pitch/FOV/stiffness and 1.4 m car floor; camera JSON mtime hot reload; ball-cam pitch clamp; hard car-visible floor raised from 0.45 m to 0.90 m.
- Reason: keep the camera inside the arena and out of the car on walls/ceilings and under the ball.

## File: `devscripts/rl-events.py`

- New behavior: include `arena.ball.handoff`, `vehicle.jump`, `vehicle.jump.hold`, `vehicle.flip.cancel`, `vehicle.stick`, `vehicle.camera.follow`.

## File: `docs/handoffs/2026-12-07-rl-p0-p6-implementation-handoff.md`

- New handoff with source status, build id, proof checklist, and open wheel/camera decisions.

## File: dribble/camera evidence (2026-12-07 playtest)

- `arena.ball.dribble` samples a ball above the car at 10 Hz with relative pose/velocity, roof clearance, contact point/normal, and a vertical sign-flip `bounce_count`.
- `vehicle.camera.state` samples position/target/distance, yaw/pitch, linear/relative/angular speed, collision state, and `snap_reason` at 10 Hz.
- Camera budget: `maxRelativeSpeedMps=6.0` and `maxAngularSpeedDegPerSec=360.0` in `config/cameras/vehicle-camera.json`; collision/respawn bypass the linear budget but not the angular budget.
- New scenarios: `rocket_dribble_v1` (launch mode 80, ball on the car roof) and `rocket_camera_rate_v1` (sustained right/left turns).
- The gen-1096 dribble trace showed the car->ball extra intent impulse accelerating a stationary roof ball 0 -> 2.4 m/s and `bounce_count` 0 -> 6. The impulse is now gated to `>= 3 m/s` relative speed (`extraImpulseMinRelativeSpeedMps`) and logs `min_relative_speed_mps`; real hits stay above it.
- Gen-1099 post-settle result: `bounce_count=0`, but the ball still rolls off a stationary roof (relative x 0.22 -> 1.35 m, roof clearance 0.91 -> 0.67 m, car speed ~0.02-0.08 m/s). The ball's weight pitches the car; this is the remaining dribble balance issue, not the extra impulse. Do not mark stationary dribble done.
- Live gen-1095 client `20261207_205810`: average frame 2.4–3.1 ms, p99 6–7 ms, 8/64 frames over the 4.167 ms budget, server 60.16 Hz. The reported FPS drop is a hitch/p99 symptom.

# Build and test evidence

- Build note: queued (`note_id=a5e4dcc0961b`), 19 paths, header fanout 157 (`camera.h`), plus `physical-entity.h` 43, `vehicle-types.h` 25, `vehicle-profile.h` 24.
- Build request: `build-request-38e515c5f69f` (failed only on the 1080 s watchdog; 200/208 TUs compiled, no compile/link error), `build-request-809cf3d96b83` published generation 1094 (137.6 s, 19 TUs), `build-request-f17a3aa42404` published generation 1095 (36.5 s, 2 TUs) for the age-estimator fix, `build-request-5a4fb737dff4` for dribble/camera evidence and the camera rate budget (published gen 1096), `build-request-9229cb962736` for the car-ball extra-impulse dribble gate (published gen 1097), `build-request-e18946c04a55` for server-authoritative `ball_set` post-settle placement (failed at `server-packet-chat.cpp:819` because `ArenaBall::setState` was not declared with the new spin argument), and `build-request-2b35b6f46ef8` for the declaration fix (published gen 1099, 50.2 s). All were queued with `dev-loop.py --request agent-build`.
- Compile/link: pending at changelog time. A background build observer reports the terminal status; no compile success is claimed here.
- Runtime: not run for this change. No 240 FPS / 60 Hz claim.
- Live before-evidence: run `20261207_190347_01` (read-only) as quoted above.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `src/network/multiplayer-physical-entities.cpp` | old velocity spring | age-compensated position correction | beach-ball handoff | `git checkout -- src/network/multiplayer-physical-entities.cpp` |
| `src/network/physical-entity-replication.cpp` | 30 Hz state | 60 Hz with ball | fresher ball state | `git checkout -- src/network/physical-entity-replication.cpp` |
| `src/network/server-packet-chat.cpp` | absolute after velocity | delta velocity | no time-travel overwrite | `git checkout -- src/network/server-packet-chat.cpp` |
| `src/physics/physical-entity.h` | no linear override | `maxLinearSpeedOverride` | no-cap ball | `git checkout -- src/physics/physical-entity.h` |
| `src/physics/physical-entity.cpp` | global cap | per-entity override | no-cap ball | `git checkout -- src/physics/physical-entity.cpp` |
| `src/gamemode/map-config.h` | no spin/damping | map fields | RocketSim ball | `git checkout -- src/gamemode/map-config.h` |
| `src/gamemode/map-config.cpp` | no parse | parse fields | RocketSim ball | `git checkout -- src/gamemode/map-config.cpp` |
| `src/gamemode/arena-ball.cpp` | 66 rad/s, 0.03 angular | 6 rad/s, 0 angular, no cap | RocketSim ball | `git checkout -- src/gamemode/arena-ball.cpp` |
| `config/maps/rl_arena.json` | 60 m/s cap | no cap, 6 rad/s | creator/RocketSim | `git checkout -- config/maps/rl_arena.json` |
| `src/vehicles/vehicle-system.cpp` | 7-tick half grace, continuous jump, yaw+roll cancel | 16-tick full grace, tick jump, per-channel latch | user report | `git checkout -- src/vehicles/vehicle-system.cpp` |
| `src/vehicles/vehicle-types.h` | no jump/cancel fields | new fields | jump/cancel | `git checkout -- src/vehicles/vehicle-types.h` |
| `src/vehicles/vehicle-profile.h` | no tick/cancel fields | new fields | jump/cancel | `git checkout -- src/vehicles/vehicle-profile.h` |
| `src/vehicles/vehicle-profile.cpp` | no parse | parse fields | jump/cancel | `git checkout -- src/vehicles/vehicle-profile.cpp` |
| `config/vehicle-profiles/rl_soccar.json` | no tick/cancel | new values | jump/cancel | `git checkout -- config/vehicle-profiles/rl_soccar.json` |
| `config/vehicle-profiles/rl_soccar_freeplay.json` | no tick/cancel | new values | jump/cancel | `git checkout -- config/vehicle-profiles/rl_soccar_freeplay.json` |
| `src/camera.h` | no surface follow | `followSurface` | wall/ceiling camera | `git checkout -- src/camera.h` |
| `src/camera.cpp` | world-up height | surface frame | wall/ceiling camera | `git checkout -- src/camera.cpp` |
| `src/engine/engine-tick-camera.cpp` | world-up offset, one ball body | surface up + ball profile | wall/ceiling + ball cam | `git checkout -- src/engine/engine-tick-camera.cpp` |
| `config/cameras/vehicle-camera.json` | no ballCam | ballCam block | editable camera | `git checkout -- config/cameras/vehicle-camera.json` |
| `devscripts/rl-events.py` | missing events | new event filters | proof readability | `git checkout -- devscripts/rl-events.py` |
| `devscripts/scenarios/rocket_ball_handoff_v1.json` | none | handoff scenario | ball proof | remove the file |
| `devscripts/scenarios/rocket_jump_min_v1.json` | none | min jump scenario | jump proof | remove the file |
| `devscripts/scenarios/rocket_jump_max_v1.json` | none | max jump scenario | jump proof | remove the file |
| `devscripts/scenarios/rocket_dribble_v1.json` | none | roof dribble scenario | dribble proof | remove the file |
| `devscripts/scenarios/rocket_camera_rate_v1.json` | none | camera budget scenario | camera proof | remove the file |
| `devscripts/scenarios/suites/rl_gold_baseline_v1.json` | no handoff/jump/dribble/camera cases | five cases added | regression suite | `git checkout -- devscripts/scenarios/suites/rl_gold_baseline_v1.json` |
| `devscripts/dev-launch-modes.json` | no RL handoff/dribble probe modes | mode 73 and 80 | deterministic probes | `git checkout -- devscripts/dev-launch-modes.json` |
| `docs/specs/vehicles/rl-freeplay-1to1.md` | old handoff contract | §17 decisions | spec alignment | `git checkout -- docs/specs/vehicles/rl-freeplay-1to1.md` |
| `docs/specs/vehicles/rocketsim-parity.md` | old ball/camera | exact values/deviation | spec alignment | `git checkout -- docs/specs/vehicles/rocketsim-parity.md` |
| `docs/handoffs/2026-12-07-rl-p0-p6-implementation-handoff.md` | none | new handoff | continuation | remove the file |

# Risks and unresolved items

- The analytic sphere is implemented for world and vehicle/body pairs. Player-on-foot sphere contact is not covered by the car/ball proof scope; a sphere fully inside the car box still resolves through the box-triangle normal rather than an OBB nearest-face push-out. Normal car/ball hits do not take that path.
- The three-ray wheel envelope is still present; the single-ray RocketSim/Bullet decision and wall/ceiling flip rule remain open.
- The camera alternative-position solver is not implemented; the hard floor is raised but a very tight corner can still be imperfect.
- The build and all runtime claims are pending. The live human run is not proof.
- The 240 FPS target is machine-dependent; record host/display and visible mode.
