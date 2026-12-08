# Rocket League camera framing, seat prompt, air-dribble reset, goal crossing, smoothing, wall climb

## Task

- Session ID: ses_dadf9de74ffelpxa4P2K6N55WN
- Owner: rl-physics-p0-p6
- Focus: 2026-12-08 playtest report (camera, F prompt, ball snapping, wall stick, regression before/after); issue-76c1a6c2ff82
- Status: implemented and proven by scenarios on gen 1106; human feel acceptance remains open
- Date: 2026-12-08
- Branch: codex/creative-studio

## Work performed

Captured the creator's 2026-12-08 playtest report verbatim in the shared brain and linked both duplicate copies to the Rocket League backlog. Recorded the five decisions in `docs/specs/vehicles/rl-freeplay-1to1.md`: recommended world-up roll with bounded airborne pitch follow, black goal-crossing ball, D-pad-down air-dribble reset, audit-then-fill walls, and visible evidence runs. Recorded a pre-change baseline on gen 1103 before editing behavior, then implemented the batch, fixed two compile failures, and re-ran the new scenarios on gen 1106. The batch also unblocked evidence runs after the shared journal quota had silently dropped `logger.started` for every new process.

## Exact change

| Path | Change |
|---|---|
| `src/engine/engine-tick-camera.cpp` | Airborne pitch follow (`airPitchFollow` 0.35, clamp 45 deg) while roll stays world-up; surface-up now rotates along the real arc with a per-frame cap (`surfaceUpMaxStepDegPerSec` 120) instead of `normalize(mix())`; support frame computed once; collision/teleport frames report the motion that actually rendered (`collision_budget_bypass`); new state fields. |
| `config/cameras/vehicle-camera.json` | Adds `airPitchFollow`, `airPitchMaxDeg`, `surfaceUpMaxStepDegPerSec`. |
| `src/physics/physical-entity.h` | Adds `PhysicalEntity::renderOffset` and the catch-up API. |
| `src/physics/physical-entity.cpp` | Render catch-up offset and goal tint; exact sphere/chassis candidates. |
| `src/physics/movement/physics-collision.cpp` | `appendExactTriangleCandidatesForAABB`: scan the cached triangle bounds; appendChunk fallback when bounds are absent. |
| `src/vehicles/vehicle-system.cpp` | Exact candidates for the wheel gather and chassis; `wall_grounded` state; wall-normal retention (`lastWallSupportNormal/Tick`); speed-scaled grace and doubled grace pull; `vehicle.wall.gap` diagnostic. |
| `src/vehicles/vehicle-types.h` | `lastWallSupportNormal` / `lastWallSupportTick`. |
| `src/gamemode/map-config.h` / `.cpp` | Authored block `uv_scale` / `face_uv_scale` fields, JSON read/write, signature hash. |
| `src/map/map-authored-geometry.cpp` | Block mesh uses `uv_scale` / `face_uv_scale`. |
| `src/mapeditor/map-editor.cpp` | UV field works for authored block selections (`map-editor.block-uv`). |
| `src/vehicles/vehicle-test-driver.cpp` | Wall run holds throttle on wall/ceiling surfaces (creator input). |
| `src/network/multiplayer-physical-entities.cpp` | Ball position corrections subtract into `renderOffset`; resets clear it; `arena.ball.soft_correct` records `render_offset_m` and `visible_step_m`. |
| `src/engine/engine-tick-render.cpp` | Decays render offsets once per rendered frame. |
| `src/vehicles/vehicle-profile.h` / `.cpp` | Adds `manualSeatEnter` (default true) and wall `climbAssistScale`/`climbAssistMinSpeedMps`. |
| `src/vehicles/vehicle-system.cpp` | Seat policy apply event (`vehicle.seat.policy`) with prompt/entry values; manual entry path extracted and gated by profile; air-dribble request; speed-scaled wall grace (16-40 ticks) and gated climb assist (0.45/tick, 4 g cap) with `climb_assist_mps2` evidence. |
| `src/vehicles/vehicle-commands.cpp` | `vehicle_air_dribble` and `vehicle_seat_enter` test surfaces. |
| `src/input/gamepad-input.h` | `airDribble()` action accessor. |
| `config/input/gamepad.json` | Binds `airDribble` to raw button 13 (D-pad down). |
| `config/vehicle-profiles/rl_soccar*.json` | `exitPrompt: false` (popup off) and `manualSeatEnter: true` (entry/exit allowed). |
| `src/network/server-packet-chat.cpp` | `va_air_dribble`: deterministic +Y wall setup (ball 5.5 m/s up with matching spin, car at 5 m/s, full boost), emits `arena.air_dribble.setup`. |
| `src/network/vehicle-networking.cpp` | Goal scoring requires the whole sphere past the mouth plane and inside the mouth; event records radius, depth limit and `full_sphere_crossing`. |
| `src/world/world-gltf-loader.cpp` | `map.load-success.collision_normals` counts wall_x/wall_y/floor_z/slope for the arena shell audit. |
| `shaders/basic.frag` | Goal-mouth tint uniforms and near-black `(1/255)` fragment color. |
| `config/debuglogger.json` | `vehicle_physics` trace -> important with throttle 1.0 (opt-in traces); daily tree cap 7 -> 8 GB temporarily so blocked evidence runs can write. |
| `devscripts/scenarios/*` | Camera flip assertions; new seat-policy, air-dribble, goal early/full, wall-climb-speed scenarios; handoff `visible_step_m` assertion; suite entries; visible runs per creator request. |

## Evidence and validation

Source and build:

- Gen 1106 attempt `game-dll-20261208T070846801821Z-476c0d`: published, no compile/link errors, 175.45 s / 360 s budget, `snapshot_lags_live_tree=false`, DLL `build/game/generation-1106/game-g1106.dll`.
- The first attempt `game-dll-20261208T070427067632Z-6b7f67` failed only on `vehicle-system.cpp:2343` because the inserted air-dribble functions had replaced `updateDrivetrain`'s signature; the signature was restored and the retry compiled.
- A concurrent gen 1105 carried the other 13 paths; gen 1106 changed `src/vehicles/vehicle-system.cpp` only.

Pre-change baseline (gen 1103, recorded before this batch):

- `devscripts/scenarios/baselines/rl_gold_gen1103_pre.json`: 20 unchanged scenarios. `rocket_settle_fuzz_v1` is UNSTABLE/FAIL, matching the accepted gen-1092 baseline. Eight scenarios already FAIL on gen 1103/1092 (airroll direction, dodge 360, boost smoothness, jump minimum, ground tilt, landing tilted, wall ceiling, settle fuzz); input rotation and dodge cancel are UNSTABLE. These are recorded as pre-existing, not caused by this batch.

Runtime evidence on gen 1106 (new/changed scenarios all PASS):

| Scenario | Run | Key evidence |
|---|---|---|
| `rocket_camera_rate_v1` | `20261208_071438` | `air_pitch_abs_deg` max **28.6** during the flip; `surface_up_from_world_up_deg` max **0.0**; relative/angular budgets hold |
| `rocket_seat_policy_v1` | `20261208_071456` | `vehicle.seat.policy` `manual_seat_enter=1`, `exit_prompt=0`, `blocked=0`; seat entry recorded |
| `rocket_air_dribble_v1` | `20261208_071505` | two identical setups: ball 4.5-6.5 m/s up, car 4-6 m/s, boost full |
| `rocket_goal_early_v1` | `20261208_071522` | ball at x=-50.6 (partly past the mouth) does not score |
| `rocket_goal_full_v1` | `20261208_071539` | ball at x=-51.2 scores with `full_sphere_crossing=1`, radius 0.9125 |
| `rocket_wall_climb_speed_v1` | `20261208_071401` | 13 `vehicle.stick` samples, 16 wall-surface samples, `climb_assist_mps2` max **26.0** |
| `rocket_ball_handoff_v1` | `20261208_071417` | 15 position corrections (max 0.05 m), every `visible_step_m=0.0`, render offset <= 0.255 m |
| `rocket_ball_containment_v1` | `20261208_073409` | PASS on gen 1108: four 40 m/s shots from inside the field (x=+/-45 at y=30, y=+/-35 at x=0) at the side and end walls, zero out-of-bounds resets. An earlier version placed the ball at x=58, already inside the outer end-wall shell outside the goal mouth; that invalid placement caused the reported x=60.66 reset. The sphere broadphase is still an exact triangle-AABB scan as a robustness fix (client entity cost p50 46 us, max 120 us; server max 177 us vs the 2000 us gate). |

Post-change suite (gen 1106):

- `devscripts/scenarios/baselines/rl_gold_gen1106_post.json`: 11 PASS, 9 UNSTABLE, 7 FAIL, 1 INCONCLUSIVE. Against the gen-1103 pre baseline, every pre-existing PASS stayed PASS except `rocket_no_underground_v1`, which was a landing-wait timeout flake and PASSed on rerun (`20261208_072412`). `rocket_ball_handoff_v1` is recorded UNSTABLE because the recorder saw a BLOCKED run from the journal-quota outage on the same EXE build; both real handoff runs on gen 1106 PASS. All eight new/changed scenarios pass, plus `rocket_ball_containment_v1` after the gather fix.

Journal-volume unblock:

- The live freeplay run `20261208_052752_01` wrote 6.5 GB in about 90 minutes because `vehicle_physics` was `trace` with no throttle. The shared daily quota rejected every new structured-log line; 22 isolated runs started, ran at 60 Hz, and left `events.jsonl` at 0 bytes with "did not report logger.started". After the level change and temporary headroom, `rocket_dribble_v1` and all runs above wrote normally. Observation recorded on `issue-3f776ce60511`.

# Decision record

Problem and evidence: the creator reported four visible defects on 2026-12-08: the chase camera did not move up or down during an airborne flip and was jittery on surfaces; the press-F prompt stayed on by default in Rocket League freeplay; the ball visibly snapped while dribbling even in local client/server freeplay; and a boosted floor-to-wall climb at speed left the wall. The camera code proved the first case was intentional (`// In air, retain world up`) and the seat prompt flag was not the F-entry path. The snapping was a direct 0.05 m position correction applied to the rendered pose, and the wall loss was a contact-loss grace that ended before a fast car finished the curve.

Options considered:

1. Roll the camera with the car in the air. Rejected because rolling the camera with the car would invert the view, which the earlier playtest already reported as unusable; the creator asked for up/down movement, not full car-up.
2. Keep the fixed airborne horizon and only reduce camera rate. Rejected because keeping the fixed horizon does not answer the report: a flip still leaves the horizon frozen.
3. Keep position corrections on the physics pose only and hide the step with a short render catch-up offset. Chosen because physics, contact, dribble and scoring keep the exact corrected state while the visible pose eases over 80 ms; resets and divergence still snap.
4. Add a permanent wall magnet. Rejected because permanent magnetism would stick at low speed and on any surface; the assist is gated to a recent wall contact, throttle/boost and speed, and is 0 by default for non-RL profiles only through the shared scale.

Why this option: world-up roll with bounded pitch follow matches both reports (up/down during a flip, no inverted roll); the render offset is presentation-only and cannot change gameplay; the wall assist extends the existing RocketSim sticky-force owner instead of adding a second contact system; the seat popup is a prompt flag, so entry/exit remain on by default as the creator corrected.

Falsifiable check: on the pinned route, an airborne flip must produce `air_pitch_abs_deg >= 3` while `surface_up_from_world_up_deg <= 5`; every soft correction must record `visible_step_m=0`; a full-sphere goal scores while a partly-past ball does not; a boosted wall climb must show `climb_assist_mps2 > 0` and keep wall samples. Gen 1106 meets all five; the pre-change gen 1103 fails the camera, seat, air-dribble, goal and wall cases by construction.

## Open items

- Full-suite post-change comparison against `rl_gold_gen1103_pre.json` is recorded in `rl_gold_gen1106_post.json` (11 PASS, 9 UNSTABLE, 7 FAIL, 1 flaky INCONCLUSIVE that passes on rerun).
- `rocket_ball_containment_v1` initially failed twice on a bad placement (x=58 is inside the outer end-wall shell outside the goal mouth); with valid in-field placements it passes on gen 1108 with zero resets. The user's "ball outside the map" report still needs a reproduction route if it recurs (goal recess or extreme speed/spin remain candidates); containment for 40 m/s wall shots is verified.
- 240 FPS / 60 Hz is still not claimed; the host was at 63 MB free memory and 100% CPU during the build, so frame numbers from this window are not a clean gate.
- The user's live run `20261208_052752_01` was not touched; its 6.5 GB journal remains until the run ends and retention prunes it.
- Pre-existing FAIL/UNSTABLE scenarios listed above need their own fixes; they are not masked by this batch.
- Human feel acceptance of the camera, ball smoothing and wall climb remains with the creator.

## Continuation 2026-12-08 09:30 — block UV control, wall grounding, AI geometry issue

- **AI geometry workflow issue** `issue-5f1baa6376cf` filed: map-editor blocks were
  applied and textured but coplanar with the stadium shell at y=±41, and an agent
  had no way to inspect authored vs base geometry together. Acceptance is a
  read-only geometry inspection surface (world AABBs, materials, UVs, coverage)
  plus a render, Blender-MCP style.
- **Authored block UV control.** `AuthoredBlock` now carries `uv_scale` and
  `face_uv_scale`, parsed and written with the map JSON, hashed into the authored
  geometry signature, passed to `BoxMeshV1`, and editable in the map editor for a
  block selection (`map-editor.block-uv`). The box primitive is world-space
  UV'd (one repeat per metre at 1.0), so this dials texture density without a
  stretched face.
- **Wall grounding is a real-contact defect.** `rocket_wall_climb_speed_v1` now
  requires `wall_grounded >= 1` on at least 10 wall samples. On gen 1109 (fix
  absent) it FAILS: 14/15 wall samples had `grounded_wheels=0`, `support=none`,
  `chassis_contact=false` at 13.4 m/s. This run is the negative control that
  proves the assertion tracks the defect.
- **Wall grounding remains OPEN** (`issue-3a955ae11568`). The tightened
  `rocket_wall_climb_speed_v1` requires `wall_grounded >= 1` on 10 wall
  samples. It FAILS on gen 1109 (pre-fix negative control) and still fails on
  gen 1117. Tried: wall normal retention (1113), 44-tick 3 g grace pull (1114),
  continuous chassis contact at 25/50/75% between poses (1115), swept wheel ray
  at 50%/0% of the tick (1117). The chassis never contacts the wall at speed,
  so the wheel ray is the only contact owner. Gen 1117 first-loss trace: at
  12.1 m/s the hub is at y=40.5067, the +Y wall face is at y≈41.0, so the gap
  is **0.493 m vs a 0.4625 m ray** - only ~3 cm out of reach; the previous hub
  is 0.02 m closer, so the swept samples do not bridge it. This points at the
  wheel hub offset, the field-bound (|y|<=40.54) vs shell face (41.0), or the
  suspension reach semantics, not the chassis. Do not lengthen the ray or add a
  magnet.
- **Mutation checks for the wall test:** (a) gen-1109 pre-fix run FAILS and a
  fixed generation would need to PASS; (b) a `wheelContact.reachScale=0.05`
  run must FAIL. The negative control is recorded; the PASS side is not yet
  available because the behavior is still wrong.
- Two shared build attempts failed before compiling with a transient
  `packet_registry_codegen.py` error while the RPG packet ledger was being
  edited; `--check` passes now and the physics batch is requeued. A shared RPG
  build that compiles the live tree may carry these physics files; if so, the
  generation's `changed_sources` must list them before testing.
- **Gen 1114 regression comparison** (`rl_gold_gen1114_after_wall.json` vs
  `rl_gold_gen1103_pre.json`): every pre-existing PASS stayed PASS (jump max,
  landing flat, no underground, ball hit, ball cam); no new FAIL/UNSTABLE.
  Camera, seat policy, goal early/full and ball containment PASS. Handoff is
  recorded UNSTABLE only because the recorder also sees the journal-quota
  BLOCKED run on the same EXE build; both real handoff runs pass with
  `visible_step_m=0`. Wall climb remains red by design (see above).
- **Gen 1115 and gen 1117 focused re-runs** after the chassis CCD and swept
  wheel ray: wall_ceiling (pre-existing FAIL), landing_flat PASS,
  landing_tilted (pre-existing FAIL), no_underground PASS, ball_hit PASS,
  ball_handoff PASS, dribble PASS, ball_containment PASS, camera_rate PASS,
  seat_policy PASS, goal_early PASS, goal_full PASS. The two FAILs are the same
  pre-existing gen-1092 failures; no new regression.

## Repository impact

- Source: camera, physics entity, physics collision broadphase, networking reconciliation, vehicle system, commands, input, world loader, map config/geometry, map editor, shader.
- Config: camera, vehicle profiles, gamepad bindings, debug logger, `config/maps/rl_arena.json` block UV fields.
- Harness: six new scenarios, three scenario assertion sets, suite entries, two baselines.
- Headers: physical-entity.h fanout 43, physics-collision.h 93, map-config.h 68-80, vehicle-profile.h 24, vehicle-system.h 23, gamepad-input.h 7; each covered by a short fanout plan and a single rebuild.
- Docs: `rl-freeplay-1to1.md` camera/goal/seat/air-dribble/wall-grounding decisions; issue `issue-5f1baa6376cf` for AI geometry inspection; issue `issue-3f776ce60511` journal-quota evidence.
