# issue-4b39c4193cd7: DualShock trigger axes at rest decode to ~0.5 throttle and brake, so the car is never neutral

## Human report (verbatim, immutable)

> can u continue this Handoff written: docs/handoffs/20261125_rocket-league-mode-handoff.md


## Agent suggestion

### 2026-12-03T17:49:57.275Z — rl-input-physics

REOPEN/EXTEND 2026-12-03: the same trigger-convention ownership now fails in the opposite direction. On gen 984 test run 20261203_173022, raw DS4 HID axis 5 reaches 0.235/0.482/0.600/0.925/1.0 at 17:44:58.649-17:45:10.669 and raw axis 4 reaches 1.0 at 17:44:59.517, but normalized throttle and brake stay 0.0 in every input.gamepad.axes/state sample. Sticks/buttons work in the same run (steer -0.7375, pitch 0.7638, roll -0.7375, powerslide true). Cause: src/input/gamepad-input.cpp updateTriggerCalibration sets cal.rest=observed every poll, so pressing the trigger moves rest to the pressed value and (value-rest)/travel becomes 0. Existing issue acceptance is still right: rest=0, full press=1.0, convention detected per device, not guessed globally. Required: explicit backend convention (GLFW standard signed -1..1 with rest -1; raw DS4 HID axis01 0..1 with rest 0), latch rest only while released, no live rest tracking, keep backend/calibration sticky across raw-HID/GLFW flips. Keyboard path is unaffected. Evidence journals: logs/2026-12-03/20261203_173022/client-01/events.jsonl and logs/2026-12-03/20261203_170530_01/client-01/events.jsonl (old run logs raw axes 0.0 with throttle=brake=0.5783132314682007).
