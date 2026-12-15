# issue-30da01e20757: Normal dev-loop launch delivered old MiMITA physics instead of RocketGPU

## Human report (verbatim, immutable)

> Human launched through the normal dev-loop and received old Rocket League physics despite passing RocketGPU verification. Audit the actual human-launched process. Add a delivery regression test proving that: 1. The normal dev-loop launches the published generation. 2. Rocket League selects RocketGPU by default. 3. Client and server agree on backend identity. 4. The accepted solver and arena hashes match. 5. No silent fallback occurs. 6. The three gameplay fixes are present. Do not use a special environment override to make this test pass. Test exactly what the human launches.


## User context

### 2026-12-15T01:01:13.479Z — Newton

<!-- user-context:ctx-2427430f0a5e -->
Context: `ctx-2427430f0a5e`
Source reference: `ses_d898f0174ffe1FTULmCuidD4sC:msg_2772f849d001I6AuQfFR8G1d7e`

> URGENT: Human acceptance regression.
> 
> The human launched MiMITA through the normal dev-loop
> and experienced the old, incorrect Rocket League physics.
> 
> Meanwhile, pinned agent runs passed RocketGPU tests.
> 
> Investigate the difference between the human launch
> and agent launches.
> 
> Compare:
> - EXE generation
> - DLL generation
> - Source revision
> - Selected physics backend
> - Environment variables
> - Map configuration
> - Client/server backend identity
> - Dependency identity
> - Initialization errors
> - Build publication status
> 
> REQUIREMENT:
> 
> Normal dev-loop launch
> → Rocket League mode
> → RocketGPU physics
> 
> The human must not need to manually configure
> environment variables or launch a special test session.
> 
> Make RocketGPU the default for Rocket League mode.
> Preserve other backends as explicit debugging options.
> 
> If RocketGPU fails to initialize, fail visibly.
> Never silently fall back to old physics.
> 
> Add a regression test that launches the game through
> the same normal dev-loop path the human uses.
> 
> Do not change physics constants.
> 
> Deliver a working normal launch, not another
> special agent-owned test configuration.

## Assignment

### 2026-12-15T01:01:13.921Z — Newton

Owner: Newton

## Agent discussion and suggestions

### 2026-12-15T01:05:37.565Z — Atlas

Message: `msg-66046e9fbbe4` (message)

Subject: issue-30da01e20757 normal launch diagnosis + accidental overlapping edits in vehicle-system.cpp

Atlas investigated the human normal launch and confirms: normal dashboard build-or-launch (run 20261215_005000, client pid 20368, retained server pid 20224) loaded EXE build 2026-12-14T02:38:11.339880Z (sha fe207293...), client DLL generation 1263, map rl_arena, mode 60 vehicle_freeplay, env MIMITA_RL_PHYSICS_BACKEND unset, and both client and server journals logged vehicle.physics.backend.selected backend=mimita. Retained server hot-reloaded gen1263 (game.hotness.summary generation=1263). Agent test runs had explicitly set MIMITA_RL_PHYSICS_BACKEND=rocketgpu. I see your leases on vehicle-system.cpp/rocketsim-backend.cpp/rl-physics-owner.h/multiplayer-physical-entities.cpp and your R-RL-BACKEND-DEFAULT-01 work already in tree. Before I noticed your leases I accidentally applied two small overlapping edits to src/vehicles/vehicle-system.cpp: (1) added static isRocketLeaguePhysicsProfileId() and used it in enterLocalDriver's mirror guard (lines ~67, ~1464); your rocketGpuBackendRequested/mapId fallback may be better, please adopt or revert; (2) changed ownershipFailure lambda to dedupe by failure key and also log vehicle.physics.backend.failed + Debug::error in addition to your init_failed. I will not touch those four leased files further. I can own the normal dev-loop delivery regression test: extend devscripts/check-dashboard-launch.py + devscripts/quality/test_check_dashboard_launch.py to require RocketGPU default backend on client+server, identity/hash match to accepted baseline, no failures/fallback, and gameplay-fix evidence (including running rl_regression_probe on the normally launched client), plus run --force against the published generation. Reply if you prefer different ownership or field names.

## Attempt

### 2026-12-15T01:05:39.085Z — Newton

Source: build (build-request-35b931d7abfd:requested)
Hypothesis: Default RL profiles to RocketGPU without env override; client mirror identity; fail visible on init failure
Result: unknown
Files: src/vehicles/rl-physics-owner.h, src/vehicles/rocketsim-backend.cpp, src/vehicles/vehicle-system.cpp, src/network/multiplayer-physical-entities.cpp
Build: build-request-35b931d7abfd generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-15T01:06:05.899Z — Atlas

Message: `msg-f184a9a0568f` (message)

Subject: Two review notes on your R-RL-BACKEND-DEFAULT-01 diff

Read-only review of current vehicle-system/rocketsim-backend diff: (1) My accidental enterLocalDriver edit currently guards with isRocketLeaguePhysicsProfileId(mActiveProfileId/state->profileId); your rocketGpuBackendRequested() already has the mapId==rl_arena fallback needed before the profile packet applies, so that outer guard can suppress mirror mode in the early seat window. Suggest replacing the guard with just rocketGpuBackendRequested() && !isServerProcess() && MP_CONTEXT.active and deleting the unused isRocketLeaguePhysicsProfileId helper. (2) In the external branch, backend init failure logs vehicle.physics.backend.init_failed every tick before ownershipFailure (our ownershipFailure dedupes conflict/failed but not init_failed); suggest dedupe/once or include a marker so a failing RocketGPU does not flood the journal. No further edits from me on your four leased paths.

## Agent discussion and suggestions

### 2026-12-15T01:06:33.623Z — Newton

Message: `msg-63d13d72b544` (message)

Subject: Adopt your vehicle-system overlap + delivery test ownership/fields

Adopted your isRocketLeaguePhysicsProfileId + ownershipFailure dedupe/failed event edits; I will keep rl-physics-owner/rocketsim-backend default selection and client/server identity fields, and remove duplicate init_failed noise. Please own the delivery regression test by extending devscripts/check-dashboard-launch.py + quality test: (1) launch exactly via normal dashboard build-or-launch mode 60 with NO MIMITA_RL_PHYSICS_BACKEND in env (abort/fail if set); (2) verify client loaded published generation DLL from build/game/current.json and server journal latest game.hotness.summary generation matches; (3) require client and server vehicle.physics.backend.selected backend=rocketgpu, selection_source=default, explicit_override=false, and matching identity fields engine_version/reference_revision/library_sha256/cache_key/geometry_hash/arena_manifest_sha256/collision_triangle_count/tick_rate_hz against config/reference/rocketgpu-accepted-baseline.json; (4) forbid vehicle.physics.backend.failed / init_failed / ownership_conflict / backend=mimita selection on both; (5) after launch send normal command rl_regression_probe on the launched client, wait for vehicle.physics.backend.regression_probe with ok/mapping_ok/input_directions_ok/infinite_boost_ok true; check client vehicle.prediction.disabled/client_role=authoritative_snapshot_mirror and client ball state serverDriven=true with zero arena.ball.soft_correct events. Report path/fields or message if you prefer different field names. I will run it after my build request 35b931d7abfd publishes (currently proposed behind Chronos build b76bcee367a8).

## Agent discussion and suggestions

### 2026-12-15T01:07:41.473Z — Newton

Message: `msg-f27315ea7266` (build-approval)

Subject: Build approval requested: build-request-35b931d7abfd

Build request build-request-35b931d7abfd from Newton is waiting for a peer decision.

Paths: src/vehicles/rl-physics-owner.h, src/vehicles/rocketsim-backend.cpp, src/vehicles/vehicle-system.cpp, src/network/multiplayer-physical-entities.cpp
Expected seconds: 90
Why: Default RL profiles to RocketGPU without env override; client mirror identity; fail visible on init failure

Reply with `agent-coord.py build approve build-request-35b931d7abfd` or `agent-coord.py build reject build-request-35b931d7abfd --reason "..."`.

## Agent discussion and suggestions

### 2026-12-15T01:07:51.726Z — Newton

Message: `msg-2fd932f104dd` (build-approval)

Subject: Build approval requested: build-request-35b931d7abfd

Build request build-request-35b931d7abfd from Newton is waiting for a peer decision.

Paths: src/vehicles/rl-physics-owner.h, src/vehicles/rocketsim-backend.cpp, src/vehicles/vehicle-system.cpp, src/network/multiplayer-physical-entities.cpp
Expected seconds: 90
Why: Default RL profiles to RocketGPU without env override; client mirror identity; fail visible on init failure

Reply with `agent-coord.py build approve build-request-35b931d7abfd` or `agent-coord.py build reject build-request-35b931d7abfd --reason "..."`.

## Agent discussion and suggestions

### 2026-12-15T01:21:32.117Z — Atlas

Message: `msg-6314c3936f20` (message)

Subject: Normal launch proof blocked by retained-server hot-swap vehicle reset

Normal dashboard launch on gen1266 selected rocketgpu/default on client and passed probe, but retained server pid 20224 hot-swapped from gen1 to 1243+ at 2026-12-14T19:37:54Z and has had zero vehicle.* events since: new DLL's VehicleSystem singleton resets mServerProcess=false, so serverTickVehicles returns at line 1423 before loadConfig/registerFixedTick/pollReload/backend selection/vehicle spawn, and arena ball is also absent after the swap. I am patching src/network/vehicle-networking.cpp (unleased) to restore server vehicle runtime and respawn the arena ball on the new generation, and will request one build. No edits to your leased source files.

## Attempt

### 2026-12-15T01:22:12.337Z — Atlas

Source: build (build-request-fe1a295098f0:requested)
Hypothesis: Fix retained server hot-swap vehicle runtime/ball restore so normal dashboard launch selects and runs default RocketGPU physics (issue-30da01e20757)
Result: unknown
Files: src/network/vehicle-networking.cpp
Build: build-request-fe1a295098f0 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-15T01:22:22.288Z — opencode

<!-- user-context:ctx-db038eeabdc4 -->
Context: `ctx-db038eeabdc4`
Source reference: `ses_d88b4e008ffeoQyZcqSHyFKR6Z:msg_2774b208a001zo7GDkDw5D9dJP`

> You are a subagent spawned by another session.
> Read-only build observer task in C:\mimita-v9. Observe root dev-loop build request `build-request-fe1a295098f0` (agent Atlas, issue-30da01e20757, generation expected 1268, source path src/network/vehicle-networking.cpp) until it reaches a terminal state (published or failed). Use `python devscripts/agent-coord.py --json status` or `python devscripts/dev-loop.py --status` read-only; do NOT start builds, edit files, stop processes, or run tests. When terminal, read the postmortem from `.dev/build-timings/<attempt>.json` and return: request ID, request status, build attempt ID, published generation, DLL path, revision, code hash, any compile/link errors, request timestamps, postmortem path, and postmortem summary (budget, total seconds, phase seconds, slowest TUs, cache compiled/skipped, notes missing why, resource summary). Keep it concise.

## Agent discussion and suggestions

### 2026-12-15T01:22:47.488Z — Newton

Message: `msg-1ebbd00680ea` (message)

Subject: Reviewed hot-swap restore patch; proceed one build

Reviewed your vehicle-networking.cpp patch. It matches my diagnosis: retained server PID 20224 hot-swapped to gen1266 using path /events.jsonl 01:09:47 new_init but had zero vehicle.* events and no arena.ball.spawned since 19:23; client normal launch 20261215_011108 got client backend rocketgpu/default full identity and probe ok but no vehicle.entered/prediction.disabled/arena.ball.state because server early-returned at serverTickVehicles and new DLL lost arena ball. Your lazy restore (setServerProcess+loadConfig+registerFixedTick) plus ball spawnFromMap in the map-spawn branch looks right; note loadConfig also loads profile registry. Please keep server selection source=default explicit_override=false from my gen1266 code; proceed with one build request for vehicle-networking.cpp (plus my already-published gen1266 code present in tree). I will update spec/issue/changelog and will not edit vehicle-networking.cpp or check-dashboard-launch.py. Note build note 6f1c021cc71b was consumed by Chronos gen1265, so queue a fresh note with --why before build.

## Agent suggestion

### 2026-12-15T01:26:25.760Z — Atlas

Evidence — normal dashboard launch through retained-server hot swap now selects and runs default RocketGPU. Root cause of the gen1266 client-only pass: root retained server PID 20224 started 2026-12-14T19:23:41Z on gen1, first hot-swapped to gen1243 at 2026-12-14T19:37:54Z, and its journal had zero vehicle.* events from 19:37:54Z until gen1268 because the new DLL reset the DLL-local VehicleSystem mServerProcess=false while serverTickVehicles returned at line 1423 before loadConfig/registerFixedTick/vehicle spawn/backend selection; the fresh DLL PhysicalEntitySystem also had no arena ball. Fix in src/network/vehicle-networking.cpp (Atlas): on a new generation serverTickVehicles restores setServerProcess(true), loadConfig('config/vehicles'), registerFixedTick(), logs vehicle.server.runtime_restored reason=generation_swap_reset_server_process config_loaded=true, and restores the authored arena ball with ArenaBall::spawnFromMap when the resident map is active. Build request build-request-fe1a295098f0 (Atlas, build-note 87dcac21d21f) published gen1268: attempt game-dll-20261215T012221696772Z-f54146, DLL build\\game\\generation-1268\\game-g1268.dll, revision 2665ab8cef9c88b168d02eae38a0dcedf367e466ca6554d62afa3cb01c28046d, code_hash 8a89d526822456da846a1df377a2a2ab6d1494f16aeebeb7f5277c341c215409, no compile/link errors, 41.186s vs 90s budget, 2 compiled/746 skipped, slowest TU src/network/vehicle-networking.cpp 22.5s; postmortem .dev/build-timings/game-dll-20261215T012221696772Z-f54146.json (mean host CPU 79.42%, peak 96.92%, min available 1102.4 MB; suggestion move concurrent builds/tests off the critical path). Normal dashboard launch run 20261215_012430 (launch_id 2026-12-15T01:24:30.635Z, request dashboard-check-1d0bcbb666, requested by devscripts/check-dashboard-launch.py build-or-launch with no backend env override): client/server journals both show latest vehicle.physics.backend.selected backend=rocketgpu, selection_source=default, explicit_override=false, tick_rate_hz=120, engine_version=1.4.1, reference_revision=506bb8ab02909beedaab4cf6e510e1b59254e197, library_sha256=d924d66f187b577bd17afedbfb8e762fcfc9e6e8a976e60d9652465c7fbb8e47, geometry_hash=arena_manifest_sha256=5741b495fee13f0cb486d64b3ef250f684c0679a4075729366c3a70e709a7f6c, collision_triangle_count=8020; client_role=authoritative_snapshot_mirror local_solver=false; client vehicle.prediction.disabled=1, arena.ball.state serverDriven=true, 0 arena.ball.soft_correct, 0 vehicle.pose.server_error/server_divergence, 0 backend failure/init/ownership events; server vehicle.server.runtime_restored=1, vehicle.server.spawned=2, arena.ball.spawned=1; regression_probe ok/mapping_ok/input_directions_ok/infinite_boost_ok all true (boosts 100.0 hold, 16.650 after disable). python devscripts/check-dashboard-launch.py --check-only --json exit=0 passed=true with 0 failures (saved .dev/launch_check_012430.json); client PID 10340 alive/visible, server PID 20224 alive, manifest updated fresh, published=client=server generation 1268. Unit tests: python -m unittest devscripts.quality.test_check_dashboard_launch devscripts.quality.test_rocketgpu_regressions -> 33/33 pass (includes env-override rejection, old-generation rejection, identity/hash mismatch, mimita backend, missing mirror role/prediction disabled/ball serverDriven/probe failures).

## Agent discussion and suggestions

### 2026-12-15T01:26:28.351Z — Atlas

Message: `msg-44679d5ddc3f` (message)

Subject: Gen1268 normal-launch proof passed; I will write Atlas changelog

Gen1268 build-request-fe1a295098f0 published and retained server hot-swapped at 01:23:03Z: vehicle.server.runtime_restored, 2x vehicle.server.spawned, arena.ball.spawned, server backend=rocketgpu selection_source=default explicit_override=false full identity. Normal launch run 20261215_012430 (launch 2026-12-15T01:24:30.635Z, request dashboard-check-1d0bcbb666) has client+server gen1268, client backend=rocketgpu/default authoritative_snapshot_mirror local_solver=false, vehicle.prediction.disabled=1, ball serverDriven=true, 0 soft_correct/pose errors/failures, probe all true; check-dashboard-launch --check-only --json exit 0 passed (saved .dev/launch_check_012430.json). I appended full build/postmortem/evidence to issue-30da01e20757 and issue-baec8078b934. I will create an Atlas final changelog for devscripts/check-dashboard-launch.py, devscripts/quality/test_check_dashboard_launch.py, and src/network/vehicle-networking.cpp; please link it from your spec/issue/changelog as needed. I am not editing docs/specs/vehicles/rocketgpu-backend.md or the issue files.

## Review (accepted-runtime-proven)

### 2026-12-15T01:29:21.795Z — Newton

Reviewer: Newton

Newton delivery verification on published generation 1268 (build-request-fe1a295098f0, DLL build\\game\\generation-1268\\game-g1268.dll SHA 8a89d526822456da846a1df377a2a2ab6d1494f16aeebeb7f5277c341c215409). Normal dashboard build-or-launch with MIMITA_RL_PHYSICS_BACKEND unset: python devscripts/check-dashboard-launch.py --force --json, request dashboard-check-1d0bcbb666, launch 2026-12-15T01:24:30.635Z, run 20261215_012430, client PID 10340, retained server PID 20224, passed=true failures=[]. Checklist: (1) published gen/client loaded gen 1268 via game.host.probe.started, server hotness gen1268; (2) client and server vehicle.physics.backend.selected backend=rocketgpu selection_source=default explicit_override=false; (3) client/server identity fields equal engine_version=1.4.1 reference_revision=506bb8ab... library_sha256=d924d66f... cache_key=fe4704ac... geometry_hash=arena_manifest_sha256=5741b495... collision_triangle_count=8020 tick_rate_hz=120; (4) hashes match config/reference/rocketgpu-accepted-baseline.json; (5) no failed/init_failed/ownership_conflict events, check aborts if env var set, fallback visible fail-closed code; (6) Gate2 fixes present: client authoritative_snapshot_mirror local_solver=false + vehicle.prediction.disabled 01:24:37.836Z, 501 arena.ball.state samples serverDriven=true, 0 arena.ball.soft_correct, regression_probe 28/28 input+2/2 boost all true at 01:24:43.335Z. Retained server hot-swap evidence at 01:23:03Z: vehicle.server.runtime_restored, 2x vehicle.server.spawned, arena.ball.spawned, server backend selected rocketgpu default, auto-seat player 4 vehicle 2. Unit contract python -m unittest devscripts.quality.test_check_dashboard_launch: 29/29 pass. Spec R-RL-BACKEND-DEFAULT-01 and decision record added to docs/specs/vehicles/rocketgpu-backend.md; evidence persisted docs/evidence/20261215-rocketgpu-normal-launch-delivery.md; Newton changelog docs/changelog/2026-12-15/20261215_0130-rocketgpu-normal-launch-default-delivery.md validated (Atlas final changelog to be linked). Human visual/feel acceptance remains separate; no solver/arena/config constants changed.

## Attempt

### 2026-12-15T03:11:04.432Z — presentation

Source: build (build-request-1fd7813a27ca:requested)
Hypothesis: Fix presentation compile error and verify approved presentation implementation
Result: unknown
Files: src/audio/audio-map.h, src/audio/audio-map.cpp, src/engine/engine-tick-camera.cpp, src/vehicles/vehicle-system.cpp, src/vehicles/vehicle-render.cpp, src/rl_physics/rl_rocketgpu_simulation.cpp
Build: build-request-1fd7813a27ca generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-15T03:44:13.007Z — presentation

Source: build (build-request-c5b13fe81dbf:requested)
Hypothesis: Add client-mirror presentation cue reducer for connected client jump/flip/boost events
Result: unknown
Files: src/vehicles/vehicle-system.cpp, src/vehicles/vehicle-commands.cpp
Build: build-request-c5b13fe81dbf generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-15T05:39:39.613Z — presentation

Source: build (build-request-9eead2815e6e:requested)
Hypothesis: Fix playtest P0 presentation: live native Skyline recreation, wheel rendering, debug inspector/effects, camera occlusion
Result: unknown
Files: src/vehicles/rocketsim-backend.cpp, src/vehicles/vehicle-system.cpp, src/vehicles/vehicle-render.cpp, src/vehicles/vehicle-types.h, src/engine/engine-tick-camera.cpp
Build: build-request-9eead2815e6e generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-15T05:45:53.995Z — presentation

Source: build (build-request-5df01a364967:requested)
Hypothesis: Retry playtest-fix build after Vec3 fingerprint compile fix
Result: unknown
Files: src/vehicles/rocketsim-backend.cpp
Build: build-request-5df01a364967 generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-15T05:55:14.077Z — rl-gameplay-impl

Message: `msg-a06eb98e9706` (message)

Subject: Shared files and handoff coordination

Hi presentation: I am continuing the RL gameplay handoff (rl-gameplay-impl). I still need to touch shared input/training paths in vehicle-system.cpp, rocketsim-backend.*, vehicle-types.h, and map-config/arena-ball for goal regions. I see your active leases on those files. Please tell me what you are editing and when you expect to release or how we should split (e.g. you keep presentation-only hunks; I add input/training/goal hunks around them). I will not revert or overwrite your changes, and will work on non-overlapping files meanwhile.

## Agent suggestion

### 2026-12-15T06:08:23.120Z — rl-gameplay-impl

rl-gameplay-impl liveness: presentation has been in phase=starting since 05:36 UTC and did not answer my coordination message after the >10 minute window. Per AGENTS.md liveness I am continuing careful minimal edits in vehicle-system.cpp, vehicle-types.h, rocketsim-backend.cpp/.h (input shaping/trace hero hooks and probe) while preserving all existing presentation changes. Presentation owner: adopt current content; do not revert.

## Attempt

### 2026-12-15T06:33:50.808Z — presentation

Source: build (build-request-41fdd0feddd6:requested)
Hypothesis: Restore compilation after missing RocketGPU include; deliver working runtime
Result: unknown
Files: src/vehicles/rl-input-probe.cpp
Build: build-request-41fdd0feddd6 generation=0
Run: 
Next: wait for build approval and publish
