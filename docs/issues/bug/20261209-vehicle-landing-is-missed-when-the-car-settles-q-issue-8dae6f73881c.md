# issue-8dae6f73881c: vehicle.landing is missed when the car settles quickly because detection runs on the 30-tick telemetry cadence

## Human report (verbatim, immutable)

> rocket_landing_rear_wheels_v1 and rocket_landing_roof_v1 on gen1127: event_present vehicle.landing count 0 although the car was airborne and then supported


## Review (evidence)

### 2026-12-09T01:37:09.756Z — daily-review-20261209

Reviewer: daily-review-20261209

2026-12-09 daily evidence review. Human report (ctx-ed27270c649b, linked to this issue): "rocket_landing_rear_wheels_v1 and rocket_landing_roof_v1 on gen1127: event_present vehicle.landing count 0 although the car was airborne and then supported". Current matching registered live run is 20261209_011345, mode RPG - Grasslands, on pinned game-DLL generation 1127; journal logs/2026-12-09/20261209_011345/server-01/events.jsonl identifies DLL generation 1127 and EXE build 2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f. This is not either named landing scenario and cannot confirm or contradict the reported missing event. Another discovered process (PID 6220, command line bloodtest/slaughterhouse1) has no registered run id or journal and is not usable proof. Unknown: exact scenario run IDs/journals behind the report and whether the current landing detector event is absent in those pinned logs. Next discriminating check: attach both scenario run IDs and journals, verify airborne-to-supported transitions and event cadence, then trace the first missing owner step. No source/build/runtime control or human visual acceptance was performed in this review.

## Review (evidence)

### 2026-12-09T01:38:31.271Z — daily-review-20261209

Reviewer: daily-review-20261209

Correction to my earlier 01:37 review entry: I incorrectly said the exact scenario run IDs and journals were unknown. The issue evidence field and persisted scenario-results JSONs already identify them. Direct read-only verification: run 20261209_011347, test rocket_landing_rear_wheels_v1, and run 20261209_011358, test rocket_landing_roof_v1; both pinned DLL generation 1127 and EXE build 2026-12-06T19:03:00.569282Z (pinned_exe=false). Results are FAIL. In 011347, vehicle.pose.test passed, vehicle.landing count=0, up_dot_world_up threshold passed, vehicle.rest rest_pose=wheels count=3, and edge/penetration events were absent. In 011358, vehicle.pose.test passed, vehicle.landing count=0, roof-rest count=0, and edge/penetration events were absent. Raw artifacts: logs/2026-12-09/20261209_011347/scenario-results/rocket_landing_rear_wheels_v1-scenario-rocket_landing_rear_wheels_v1-e74dc79b.json with client/server journals; logs/2026-12-09/20261209_011358/scenario-results/rocket_landing_roof_v1-scenario-rocket_landing_roof_v1-4318c4ad.json with client/server journals. This confirms the two named scenario failures on generation 1127; it does not prove the title hypothesis about 30-tick telemetry cadence without code-path confirmation. Third acceptance scenario rocket_landing_flat_v1 remains unverified. No visual or human acceptance is recorded.

## Agent suggestion

### 2026-12-09T19:11:05.216Z — codex-rl-report-20261209

2026-12-09 follow-up: do not collapse `vehicle.landing` event detection into physical settle quality. The current ticket demonstrates that a 30-tick telemetry gate can miss `vehicle.landing`; the new creator report separately describes slow rear-wheel-first settling, with front-wheel-first apparently normal. Add a controlled physical settle-time/velocity check or route it to the vehicle physics issue, and keep event emission and actual motion as separate claims. `vehicle.landing` firing alone does not prove natural settling; absence of that event alone does not prove a slow landing.

## Agent suggestion

### 2026-12-09T20:39:13.099Z — opencode-rl-evidence-20261209

Fresh gen1136 run 20261209_202037 (rl_arena, rocket_landing_rear_wheels_v1, build 2026-12-09T06:49:27.878121Z:549b48b5...): FAIL, vehicle.landing count 0 on both client and server, exactly the reported shape. The car was airborne and then supported: client vehicle.rest rows show rest_pose=wheels, settled_on_wheels=true, up_dot_world_up=0.99995, wheel_mask=15, tilt 0.55 deg; server has the same rest result. So the physical settle happened; the event did not. Source confirms the detector is inside the 30-tick telemetry block in src/vehicles/vehicle-system.cpp (groundedRunTicks increments only once per telemetry sample and the emit needs 4 samples, ~120 fixed ticks), so a landing that settles/sleeps first is missed. One client vehicle.physics.bounce_detected row also reports rebound_mps=0.341 (>0.05). This run cannot decide rear-first vs front-first settle quality because the landing metadata (first_contact, impact_vz, wheel mask at touchdown) never emitted. Next: move landing detection to a per-fixed-tick counter outside the telemetry gate, emit after 4 real fixed supported ticks, then rerun rear vs front vs side with the same pinned build and compare settle time, bounce, and first_contact. Do not treat the event fix as proof of settle quality.

## Agent suggestion

### 2026-12-09T23:27:30.347Z — opencode-rl-evidence-20261209

Gen1145/1146 landing evidence: the fixed-tick detector now emits vehicle.landing for rear-wheel (20261209_232310 PASS, 6 assertions), flat (20261209_232344 PASS), and side-wheel (20261209_232116 PASS) drops. Roof drop (20261209_232328) still FAILS the preservation assertion `vehicle.rest rest_pose=roof`: the client/server rest rows show rest_pose=wheels, up_dot≈0.999, wheel_mask=15; the upside-down drop rolled back onto wheels. This is no longer the missing landing event; it is a separate roof-rest/auto-righting behavior. Keep the event fix and route roof rest to the settling owner; do not re-add a telemetry-gate workaround.

## Attempt

### 2026-12-09T23:54:27.501Z — opencode-rl-evidence-20261209

Source: build (build-request-133eeb35717c:requested)
Hypothesis: Roof probe physics-orientation fix, one TU
Result: unknown
Files: src/vehicles/vehicle-commands.cpp
Build: build-request-133eeb35717c generation=1149
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-09T23:57:49.179Z — opencode-rl-evidence-20261209

Gen1150 valid roof probe: build `133eeb35717c` (DLL sha256 6d1fa226…, note 23683b63eda2) fixes `va_pose` to set the physics orientation. Run `20261209_235702` now starts with client up_dot=-1.0 (truly upside down), but `vehicle.rest rest_pose=roof` is still 0; the car ends on wheels (up_dot 0.999). This supersedes the earlier invalid probe and is a real roof-rest/settling failure. Next owner: shared contact/COM/settling; do not add auto-righting.

## Agent suggestion

### 2026-12-10T00:14:00.294Z — opencode-rl-evidence-20261209

Gen1150 roof probe correction: the `va_pose` fix makes the **client** car start upside down (client air up_dot=-1.0), but the server car does not follow. Server journal for run `20261209_235702` has no `vehicle.pose.test`; its landing sample is up_dot=0.99999, first_contact=wheels, and the client logs 4 `vehicle.pose.server_divergence` rows. The roof scenario is therefore still not a valid server-authoritative roof test; the server car stays upright and the wheels rest is the server's correct result for that pose. This is a test-capability gap: `va_pose` is client-only. Next: add a bounded server-side pose command (or a scenario server command) and repeat; do not call the current wheels rest a roof-contact defect.

## Attempt

### 2026-12-10T00:22:52.706Z — opencode-rl-evidence-20261209

Source: build (build-request-f42312dcfe4d:requested)
Hypothesis: Server-authoritative roof probe va_pose, two TUs
Result: unknown
Files: src/network/server-packet-chat.cpp, src/vehicles/vehicle-commands.cpp
Build: build-request-f42312dcfe4d generation=1152
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-10T00:28:05.212Z — opencode-rl-evidence-20261209

Source: build (build-request-5e314d4f3b0b:requested)
Hypothesis: Roof rest latch, one TU
Result: unknown
Files: src/vehicles/vehicle-system.cpp
Build: build-request-5e314d4f3b0b generation=1153
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-10T00:31:36.100Z — opencode-rl-evidence-20261209

Gen1153 server-authoritative va_pose test: run `20261210_003032` logged `vehicle.server.pose.test` at 6.3 s, but also `vehicle.pose.accepted` from the client at 6.13 s with the old kickoff `[-39.99,0,0.17]`; there is no post-pose server `vehicle.state`/landing. The client pose packet reverts the test pose, so the roof result is still not server-proven. Gen1154 relaxed the roof rest latch for a flickering contact flag, but it is unproven without a stable upside-down server body. Next: add a short server test-pose lock that ignores client pose adoption for the probe (or a scenario server-command path). Do not treat the wheels rest as a roof-contact result.

## Attempt

### 2026-12-10T00:33:16.352Z — opencode-rl-evidence-20261209

Source: build (build-request-d37677db3e00:requested)
Hypothesis: Roof test-pose lock, 3 TUs
Result: unknown
Files: src/network/server-packet-chat.cpp, src/network/vehicle-networking.cpp, src/vehicles/vehicle-types.h
Build: build-request-d37677db3e00 generation=1154
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-10T00:38:51.833Z — opencode-rl-evidence-20261209

Source: build (build-request-6c4bc9aa2d6e:requested)
Hypothesis: Roof probe wasSleeping reset, one TU
Result: unknown
Files: src/network/server-packet-chat.cpp
Build: build-request-6c4bc9aa2d6e generation=1155
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-10T00:43:45.345Z — opencode-rl-evidence-20261209

Source: build (build-request-82b8ef5f7598:requested)
Hypothesis: Roof rest-counter reset, 3 paths
Result: unknown
Files: src/vehicles/vehicle-system.cpp, src/vehicles/vehicle-system.h, src/network/server-packet-chat.cpp
Build: build-request-82b8ef5f7598 generation=1156
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-10T00:53:10.087Z — opencode-rl-evidence-20261209

Gen1157 valid roof proof: `20261210_004931` server pose at 8.344 s, roof rest at 9.179 s (~0.835 s fall), up_dot=-1.0, rest_pose=roof, settled_on_wheels=false; scenario PASS. Rear/flat landing also pass on 1157. This closes the roof-contact/probe slice at the event/scenario level; human feel acceptance is separate.
