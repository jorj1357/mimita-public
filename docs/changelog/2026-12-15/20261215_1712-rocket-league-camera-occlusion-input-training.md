# Rocket League camera occlusion, input delivery, training and event handoff (integration batch)

- Task: RL-CAMERA-GAMEPLAY, camera/gameplay slice
- Date: 2026-12-15
- Build: game-DLL generation 1285 (`game-dll-20261215T154256088612Z-83c101`, shared request `build-request-d9feb1eb7a16`) compiled cleanly; normal launch failed backend ownership and was superseded. Runtime proof below uses the later shared generation 1292 launched through the root dev-loop.
- Runs: `20261215_170339` (camera occlusion, visible), `20261215_170508` (input delivery, D-pad training, goal editor), `20261215_170548` (input timing vs independent RocketGPU reference).

## Decision record

- Problem and observed evidence: current camera occlusion was only collision-push bypass plus distance-based proximity fade, so a merged arena wall/floor could still block the car or ball; `config/input/gamepad.json` mapped `airDribble` to nonexistent GLFW button 15 and `defendShot` to D-pad right (12), leaving D-pad up (11) unbound; unreliable input packets had no neutral timeout, so a lost release could remain held; goal volume overlay used an axis-aligned box while the scorer used facing-relative extents.
- Options rejected: moving the camera or restoring pushback (breaks approved framing); fading whole batches (merged arena disappears); changing RocketGPU control physics (would conceal transport faults); rebuilding the physics arena for goal edits (unnecessary).
- Chosen: final-pose presentation-only sightline fragment removal in the opaque world pass with live JSON; D-pad standard GLFW indices; six-tick server input freshness timeout; oriented goal-volume overlay; solver-owned flip availability telemetry handed to presentation.
- Falsifiable checks: visible camera scenario passes 2/2 assertions and captures frames; input/goal scenario passes 11/11; input timing reference scenario passes 5/5 including release-zero and 70-case trajectory match. Not all visual camera cases or authoritative event families are fully proven; see limits.

## Changes

- `src/render/camera-world-occlusion.{h,cpp}`, `shaders/basic.frag`, `src/render/render-world-mesh.cpp`, `src/engine/engine-tick-camera.cpp`: camera-to-car/ball sightline and near-camera screen-door fragment removal; world pass only; no camera pose, collision or simulation changes. Uniforms reset off for all non-world draws.
- `config/cameras/camera-world-occlusion.json`: live enabled, proximity distance, obstruction distance, minimum/maximum opacity, fade-in/out seconds, floor/wall/ceiling/other categories, distance-reduction fallback (disabled).
- `src/vehicles/vehicle-types.h`, `src/vehicles/vehicle-system.cpp`: `vehicle.flip.availability` with solver-owned available flag, source (`ground`, `leaving_surface`, `jump`, `ball`, `none`) and finite remaining seconds (null when untimed); input freshness fields and neutral timeout after six ticks.
- `src/network/vehicle-networking.cpp`: records accepted packet tick and clears timeout state.
- `config/input/gamepad.json`: D-pad left=14, right/airDribble=12, down=13, up/defendShot=11.
- `src/mapeditor/map-editor.cpp`: goal overlay draws the oriented facing/lateral/up volume.
- `docs/specs/vehicles/rocket-league-presentation.md`: occlusion contract, flip event semantics, implemented/unsupported mechanics and decision log.
- `devscripts/scenarios/rocket_rl_camera_world_occlusion_v1.json`: visible camera runtime scenario.

## Evidence and limits

- Camera scenario `20261215_170339`: PASS; frames `1772-camera_occlusion_1_floor.png`, `2082-camera_occlusion_2_wall.png`, `2400-camera_occlusion_3_ball_above.png`, `2699-camera_occlusion_4_ball_near_wall.png`, `3004-camera_occlusion_5_behind_wall.png`; `camera.world_occlusion.applied` shows enabled live inputs and final targets. `va_pose` did not reposition the RocketGPU car in this scenario, so the five poses are not all distinct physical cases; human visual acceptance remains.
- Input/training/goal scenario `20261215_170508`: PASS 11/11; tick-indexed send/receive/solver trace, D-pad request and server `arena.air_dribble.setup`, possession, defend shot, goal volume editor events. The server air-dribble setup fired from the corrected physical D-pad binding, but full client-visible wall-car sync remains a follow-up because the camera target stayed at the kickoff pose in this run.
- Input timing scenario `20261215_170548`: PASS 5/5; independent RocketGPU reference trajectory match, mapping and release-to-zero.
- Authoritative event contract: jump/double-jump/dodge/boost/supersonic/powerslide/landing/contact cues and flip availability exist; demolition gameplay is not implemented and is not fabricated. Full point/normal/strength and every listed event family are not all proven in this batch.
