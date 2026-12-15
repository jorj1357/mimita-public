# issue-a892256f441c: RL controller input precision, release delivery, curves, and goal editor integration

## Human report (verbatim, immutable)

> HUMAN PLAYTEST FAILED - INPUT PRECISION: excessive response to small and brief controller inputs; brief throttle/brake and Square/Circle air roll press produce excessive movement/rotation; release must reach authoritative solver even when all remaining inputs are zero.


## Attempt

### 2026-12-15T06:19:26.876Z — rl-gameplay-impl

Source: build (build-request-2b7e41c55e0c:requested)
Hypothesis: RL input precision P0 continuation: tick-indexed input trace, live controller curves, RocketGPU reference timing probe, goal editor integration
Result: unknown
Files: src/input/controller-curve.cpp, src/input/controller-curve.h, src/input/gamepad-input.cpp, src/input/gamepad-input.h, src/input/input-commands.cpp, config/input/controller-curves.json, config/input/gamepad.json, src/vehicles/vehicle-input-trace.cpp, src/vehicles/vehicle-input-trace.h, src/vehicles/vehicle-system.cpp, src/network/vehicle-networking.cpp, src/vehicles/rl-input-probe.cpp, src/vehicles/rl-input-probe.h, src/vehicles/vehicle-commands.cpp, src/mapeditor/map-editor.cpp, src/mapeditor/map-editor.h, src/mapeditor/map-editor-commands.cpp, devscripts/scenarios/rocket_rl_input_timing_v1.json, docs/specs/vehicles/rl-freeplay-1to1.md
Build: build-request-2b7e41c55e0c generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-15T06:25:29.698Z — rl-gameplay-impl

Source: build (build-request-711e899c40d4:requested)
Hypothesis: Fix controller-curve.cpp shadowing compile error; include virtual D-pad/air-roll diagnostic action support for runtime proof
Result: unknown
Files: src/input/controller-curve.cpp, src/input/gamepad-input.h, src/input/gamepad-input.cpp, src/vehicles/vehicle-commands.cpp, src/input/controller-curve.h, src/input/input-commands.cpp, config/input/controller-curves.json, config/input/gamepad.json, src/vehicles/vehicle-input-trace.cpp, src/vehicles/vehicle-input-trace.h, src/vehicles/vehicle-system.cpp, src/network/vehicle-networking.cpp, src/vehicles/rl-input-probe.cpp, src/vehicles/rl-input-probe.h, src/mapeditor/map-editor.cpp, src/mapeditor/map-editor.h, src/mapeditor/map-editor-commands.cpp, devscripts/scenarios/rocket_rl_input_timing_v1.json, docs/specs/vehicles/rl-freeplay-1to1.md
Build: build-request-711e899c40d4 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-15T06:28:58.881Z — rl-gameplay-impl

Build postmortem a7c48a: compile failed in src/input/controller-curve.cpp shadowing local profile with profile(0); fixed. Measured cause compile dominated (81s on new TU due PCH/JSON + host CPU 99% min free RAM 443MB); next build decoupled nlohmann from public header and kept new headers small. Also queued virtual D-pad/air-roll diagnostic actions for runtime verification.

## Attempt

### 2026-12-15T06:33:50.465Z — rl-gameplay-impl

Source: build (build-request-efe9e02ba1f5:requested)
Hypothesis: Include fix for rl-input-probe.cpp plus pending virtual-pad connection-independent runtime proof support
Result: unknown
Files: src/vehicles/rl-input-probe.cpp, src/input/gamepad-input.cpp, src/vehicles/vehicle-system.cpp, src/input/controller-curve.cpp, src/input/controller-curve.h, src/input/gamepad-input.h, src/vehicles/vehicle-commands.cpp, src/vehicles/rl-input-probe.h, src/vehicles/vehicle-input-trace.cpp, src/vehicles/vehicle-input-trace.h, src/network/vehicle-networking.cpp, src/mapeditor/map-editor.cpp, src/mapeditor/map-editor.h, src/mapeditor/map-editor-commands.cpp, config/input/controller-curves.json, config/input/gamepad.json, devscripts/scenarios/rocket_rl_input_timing_v1.json, docs/specs/vehicles/rl-freeplay-1to1.md
Build: build-request-efe9e02ba1f5 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-15T06:37:06.607Z — rl-gameplay-impl

Published generation 1277 release-fix identity check: build/game/generation-1277/link.rsp line 537 links object 50da336e9b3cfa63de5f.o (mtime 2026-12-15T05:38:54Z, compiled after vehicle-networking.cpp release fix saved at 05:37:24Z before generation 1277 published 05:49:53Z). So gen 1277 DLL contains the vehicle-networking release fix; next build also compiles vehicle-networking.cpp with new transition trace.

## Attempt

### 2026-12-15T06:39:03.593Z — rl-gameplay-impl

Source: build (build-request-77355c6ecfbc:requested)
Hypothesis: Fix undefined toSimulationControls link by sharing production mapping owner; include pending virtual-pad runtime proof support
Result: unknown
Files: src/vehicles/rl-input-controls.h, src/vehicles/rl-input-controls.cpp, src/vehicles/rocketsim-backend.cpp, src/vehicles/rl-input-probe.cpp, src/input/gamepad-input.cpp, src/vehicles/vehicle-system.cpp, src/input/controller-curve.cpp, src/input/controller-curve.h, src/input/gamepad-input.h, src/vehicles/vehicle-commands.cpp, src/vehicles/rl-input-probe.h, src/vehicles/vehicle-input-trace.cpp, src/vehicles/vehicle-input-trace.h, src/network/vehicle-networking.cpp, src/mapeditor/map-editor.cpp, src/mapeditor/map-editor.h, src/mapeditor/map-editor-commands.cpp, config/input/controller-curves.json, config/input/gamepad.json, devscripts/scenarios/rocket_rl_input_timing_v1.json, docs/specs/vehicles/rl-freeplay-1to1.md
Build: build-request-77355c6ecfbc generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-15T06:43:42.532Z — rl-gameplay-impl

Source: build (build-request-0e3779de170f:requested)
Hypothesis: Bounded input timing probe diagnostics so runtime failure is readable
Result: unknown
Files: src/vehicles/vehicle-commands.cpp
Build: build-request-0e3779de170f generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-15T06:46:58.475Z — rl-gameplay-impl

Source: build (build-request-0468846e1df2:requested)
Hypothesis: Initialize input timing probe aggregate flags before ANDing passing cases
Result: unknown
Files: src/vehicles/rl-input-probe.cpp
Build: build-request-0468846e1df2 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-15T07:26:02.174Z — rl-gameplay-impl

Runtime evidence recorded at generation 1283 (DLL sha256 468499b04f048c81bd967bca414ae617c629b14b8ea4b322cb2faa0be4492129), all evidence rows proven:
- evidence-affc4fe776c8 run 20261215_065543: scenario.finished passed=true (5/5) and vehicle.physics.backend.input_timing_probe ok=true, 70/70 cases, mapping/release_zero/trajectory_match true, max deltas 0.
- evidence-a8c420c2857d run 20261215_065801: vehicle.input.send/receive/solver traces, release-zero solver rows, arena.training.possession/defend_shot, arena.air_dribble.setup, map-editor.goal_volume.created; scenario had 11/11 assertions true in dev-loop journal.
- evidence-2a3dd5b0b8b9 run 20261215_071335 (two-client host+ClientB): non-host request queued; host status pending=1; allow 2 once applied va_take_possession + arena.training.possession; deny 2 once denied request 2 with no defend event; training off rejected; training on + allow session applied immediately.
- evidence-28870b3ec9e7 run 20261215_071335: goal editor created/applied/committed/saved probe_goal; server arena.config.loaded goal_count=3 success and arena.goal.detected goal_id=probe_goal; mapeditor reload retained probe_goal; original config/maps/rl_arena.json restored byte-identical sha256 f4c88b8e6e28f21fd83e901cf411b49c2ecb7657c287df94b8c05a8263a85469 with only presentation skyline_rl diff preserved; server reloaded goal_count=2.
- evidence-730d579c18bc run 20261215_072324 (pinned gen 1283): input.controller_curve.loaded revisions 1/2 defaults, revision 3 with temporary default.throttle.sensitivity=0.75 and players.1 override (throttle+analogAirRoll), revision 4 after exact config restore (sha256 f8c4d15d2cfe6d6396050a38e1241c90752e16644d535bdb3fe6ba5119715fa7).
Changelog validated: docs/changelog/2026-12-15/20261215_0630-rl-input-precision-curves-goal-editor.md. Peer Atlas host-runtime edits after gen 1283 are intentionally unbuilt by this task; human physical-controller feel acceptance is still separate.

## Resolution

### 2026-12-15T07:26:17.146Z — rl-gameplay-impl

Implemented and runtime-verified at generation 1283; five evidence records proven (timing probe 70/70, input trace/training/goal scenario, two-client training permissions, goal editor save/reload/live scorer, controller curve live reload/override). Human physical-controller feel acceptance remains a separate human playtest.

Evidence: evidence-affc4fe776c8, evidence-a8c420c2857d, evidence-2a3dd5b0b8b9, evidence-28870b3ec9e7, evidence-730d579c18bc; docs/changelog/2026-12-15/20261215_0630-rl-input-precision-curves-goal-editor.md (integration, proven)
