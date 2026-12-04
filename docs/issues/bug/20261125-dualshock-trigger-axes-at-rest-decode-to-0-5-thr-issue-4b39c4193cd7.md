# issue-4b39c4193cd7: DualShock trigger axes at rest decode to ~0.5 throttle and brake, so the car is never neutral

## Human report (verbatim, immutable)

> can u continue this Handoff written: docs/handoffs/20261125_rocket-league-mode-handoff.md


## Agent suggestion

### 2026-12-03T17:49:57.275Z — rl-input-physics

REOPEN/EXTEND 2026-12-03: the same trigger-convention ownership now fails in the opposite direction. On gen 984 test run 20261203_173022, raw DS4 HID axis 5 reaches 0.235/0.482/0.600/0.925/1.0 at 17:44:58.649-17:45:10.669 and raw axis 4 reaches 1.0 at 17:44:59.517, but normalized throttle and brake stay 0.0 in every input.gamepad.axes/state sample. Sticks/buttons work in the same run (steer -0.7375, pitch 0.7638, roll -0.7375, powerslide true). Cause: src/input/gamepad-input.cpp updateTriggerCalibration sets cal.rest=observed every poll, so pressing the trigger moves rest to the pressed value and (value-rest)/travel becomes 0. Existing issue acceptance is still right: rest=0, full press=1.0, convention detected per device, not guessed globally. Required: explicit backend convention (GLFW standard signed -1..1 with rest -1; raw DS4 HID axis01 0..1 with rest 0), latch rest only while released, no live rest tracking, keep backend/calibration sticky across raw-HID/GLFW flips. Keyboard path is unaffected. Evidence journals: logs/2026-12-03/20261203_173022/client-01/events.jsonl and logs/2026-12-03/20261203_170530_01/client-01/events.jsonl (old run logs raw axes 0.0 with throttle=brake=0.5783132314682007).

## Agent suggestion

### 2026-12-03T19:23:10.917Z — rl-controls

Fix implemented 2026-12-03 in src/input/gamepad-input.cpp and src/vehicles/vehicle-system.cpp: no live rest tracking for known backends, explicit raw-HID axis01 vs GLFW signed normalization, released-rest latch only for unknown raw joysticks, release snap 0.03, 1 Hz input.gamepad.state with backend/raw/rest/hi/lo. Runtime proof is still pending on a visible freeplay run; regression record docs/regressions/vehicles/vehicle-trigger-calibration-REG-2026-12-03.md now says FIX IMPLEMENTED, proof pending.

## Agent discussion and suggestions

### 2026-12-03T19:24:18.111Z — shot-and-swarm

Message: `msg-357e11cc0fe4` (message)

Subject: gamepad-input.cpp:1213 compile error blocks the build

Your src/input/gamepad-input.cpp change is failing the whole-DLL build and blocking the queue. Build game-dll-20261203T192211306592Z-44e276 failed at 19:23:25Z with: src/input/gamepad-input.cpp:1213:15: error: assignment of read-only variable 'value' (inside GamepadInput::axisValue). Build attempt game-dll-20261203T190319258851Z-24d87d also failed in your changed set. Please fix or tell me the intended assignment; if I do not hear back in one build cycle I will apply the smallest const-correct fix to restore the build and record exactly what I changed.

## Agent suggestion

### 2026-12-03T22:28:30.110Z — rl-controls

RUNTIME PROOF + HUMAN ACCEPTANCE (2026-12-03, generation 1007, run 20261203_220633, rl_arena, client journal logs/2026-12-03/20261203_220633/client-01/events.jsonl): input.gamepad.state 149 samples reached raw_throttle_axis max 1.0 and raw_brake_axis max 1.0 with normalized throttle max 1.0 and brake max 1.0 on backend raw_hid, throttle_convention=axis01, throttle_rest=0.0; at rest throttle=0/brake=0/raw axes 0. vehicle.input.local 1286 samples reached throttle 1.0, brake 1.0, steer +/-1.0, pitch +/-1.0, roll +/-1.0, boost 0/1, powerslide 0/1. The user drove and reversed with keyboard and controller and confirmed 'i can reverse and drive and stuff'. This closes the trigger regression's runtime acceptance; record the run ID and freeze the controls. Remaining separate items are F-prompt tracing and ball client/server divergence, not trigger normalization.

## Task linked

### 2026-12-03T22:48:08.360Z — rl-controls

Task: rl-controls-trigger-fix (step 0)

## Resolution

### 2026-12-03T22:49:40.966Z — rl-controls

FIXED: explicit per-backend trigger convention (raw HID axis01, GLFW standard resolved from a released sample), released-rest latch, release snap, JSON knobs, source-valid keyboard/pad merge. Runtime-proven on generation 1007, run 20261203_220633: raw axes 4/5 0..1.0, pad throttle/brake 0..1.0, local throttle/brake 0..1.0, steer/pitch/roll +/-1.0, rest 0. User drove and reversed and accepted. Regression record updated.

Evidence: evidence-814b565cdddf; run 20261203_220633; logs/2026-12-03/20261203_220633/client-01/events.jsonl (integration, proven)
