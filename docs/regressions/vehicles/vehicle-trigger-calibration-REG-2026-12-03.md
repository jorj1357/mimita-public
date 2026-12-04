# Vehicle trigger calibration learned a pressed trigger as rest

**Date:** 2026-12-03
**Issue:** `issue-4b39c4193cd7`, `issue-e5a086b0a441`
**Spec:** `docs/specs/gamemodes/vehicle-arena.md` section 11.2
**Status:** FIXED and runtime-proven on generation 1007, run
`20261203_220633` (rl_arena): raw axes 4/5 `0..1.0`, pad throttle/brake
`0..1.0`, local throttle/brake `0..1.0`, steer/pitch/roll `+/-1.0`, rest exactly
0, `raw_hid` + `throttle_convention=axis01`. The user drove and reversed and
accepted the controls. F exit does not re-seat; R3 look-behind and right-stick
swivel confirmed. Controls are frozen here.

## Symptom

Controller sticks, buttons, and R3 look-behind work, but R2 and L2 never
produce throttle or brake. The user reported "it didn't work at all for
controller, keyboard works but the controller broke." The controller hardware
is not faulty; the trigger normalization is.

## Reproduction

- Visible DualShock 4 freeplay on game generation 984, run
  `20261203_173022`, map `rl_arena`, profile `vehicle-freeplay`.
- Client journal:
  `logs/2026-12-03/20261203_173022/client-01/events.jsonl`.
- Hold R2 and read `input.gamepad.axes`: raw axis 5 reaches 1.0 while
  normalized `throttle` stays 0.0.
- Hold L2: raw axis 4 reaches 1.0 while normalized `brake` stays 0.0.
- At rest: raw axes 4/5 are 0.0 and normalized throttle/brake are 0.0.

## Evidence

Run `20261203_173022`:

| UTC | raw axis 4 (L2) | raw axis 5 (R2) | throttle | brake |
|---|---:|---:|---:|---:|
| 17:44:58.649 | 0.000 | 0.235 | 0.0 | 0.0 |
| 17:44:58.900 | 0.000 | **1.000** | 0.0 | 0.0 |
| 17:44:59.517 | **1.000** | **1.000** | 0.0 | 0.0 |
| 17:45:00.024 | 0.486 | **1.000** | 0.0 | 0.0 |
| 17:45:03.891 | 0.000 | **1.000** | 0.0 | 0.0 |
| 17:45:06.302 | 0.000 | **1.000** | 0.0 | 0.0 |
| 17:45:10.415 | 0.000 | 0.541 | 0.0 | 0.0 |

The same journal proves the rest of the controller path works:

- `vehicle.input.local` tick 142852: `throttle=0.0`, `brake=0.0`,
  `steer=-0.7375`, `pitch=0.7638`, `roll=-0.7375`, `powerslide=true`.
- Last `input.gamepad.state`: `device_id=-2`,
  `standard_mapping=false`, `name="Wireless Controller (raw HID)"`,
  `raw_throttle_axis=0.0`, `raw_brake_axis=0.0`, `throttle=0.0`,
  `brake=0.0`, `steer=-0.685`.
- `input.gamepad.calibrated`: raw axes 4 and 5 have `rest=0.0`, `lo=0.0`,
  `hi=1.0`, `convention="axis01"`.

Run `20261203_170530_01` (old runtime build) shows the inverse symptom:

- 229 `input.gamepad.state` samples with `device_id=0`,
  `standard_mapping=true`, `raw_throttle_axis=0.0`,
  `raw_brake_axis=0.0`, `throttle=0.5783132314682007`,
  `brake=0.5783132314682007`.
- 3210 `vehicle.input.local` samples, mostly the same phantom pair.

## First incorrect state

`src/input/gamepad-input.cpp`,
`GamepadInput::updateTriggerCalibration()`:

```cpp
cal.rest = observed;
cal.lo = std::min(cal.lo, observed);
cal.hi = std::max(cal.hi, observed);
```

`rest` is the released value. Updating it every poll means that while R2 is
held at 1.0, `rest` becomes 1.0. `axisValue()` then computes:

```text
(value - rest) / travel = (1.0 - 1.0) / 1.0 = 0
```

So the trigger reads 0 exactly while pressed.

The earlier 0.578-at-rest symptom is the same ownership error in the other
direction: GLFW standard triggers rest at -1, raw DS4 HID triggers rest at 0,
and auto-calibration guessed the wrong convention. The distinction is now
specified in `vehicle-arena.md` section 11.2.

## Fix

Applied 2026-12-03 (build note `f2553f29988c`; no runtime proof yet):

- `src/input/gamepad-input.cpp` resolves the trigger convention from the
  active backend: raw DS4 HID (`device_id=-2`) uses `axis01` (0..1). A GLFW
  standard mapping may be signed (-1..1) or pass the raw 0..1 axis through;
  the convention is resolved once per controller from the released extreme of
  axes 4/5 and never revised. Run `20261203_194029` (generation 992) showed
  the GLFW-standard mapping reporting raw 0.0 and throttle=brake=0.578 before
  the raw-HID backend took over, so a fixed "signed" assumption was wrong.
- The measured-rest path is now only for an unknown raw GLFW joystick, and it
  latches the minimum released sample as rest. A held trigger can no longer
  become its own rest value.
- A release snap at <= 0.03 travel, deadzone 0.02, upperDeadzone 0.85. These
  numbers (plus `triggerCalibrationFrames`) are live-editable in
  `config/input/gamepad.json`; C++ holds only the convention choice.
- `input.gamepad.state` is emitted at least once per second with backend, raw
  axes 4/5, rest/lo/hi, convention, and normalized throttle/brake.
- `VehicleSystem::readLocalInput` merges keyboard and pad by source and drops
  pad channels when the pad is disconnected or muted. The signed drive,
  R1 powerslide, and Q/E air roll are unchanged.

Previously required behavior (now implemented):

- explicit per-backend trigger convention (GLFW standard signed -1..1, raw
  DS4 HID axis01 0..1);
- latch `rest` only from a released sample; never track a live pressed value;
- keep backend selection and calibration sticky across raw-HID/GLFW flips;
- merge keyboard and pad by source, ignoring invalid pad values;
- add release snap <= 0.03 and keep deadzone 0.02 / upperDeadzone 0.85;
- keep the signed drive `throttle - brake`, R1 powerslide friction, Q/E air
  roll, and reverse behavior.

Files: `src/input/gamepad-input.cpp`, `src/input/gamepad-input.h`,
`config/input/gamepad.json`, and the `readLocalInput` merge in
`src/vehicles/vehicle-system.cpp`.

## Acceptance

- Ten seconds at rest: `throttle=0`, `brake=0`. PASS in run
  `20261203_220633` (149 `input.gamepad.state` samples, raw axes 0).
- Full R2: `throttle=1.0`; full L2: `brake=1.0`. PASS: raw axes 4/5 reached
  1.0 and normalized throttle/brake reached 1.0.
- Backend switch does not blank or invert the trigger. PASS: GLFW standard
  resolved to `axis01`, raw HID used `axis01`.
- Keyboard W/S still works while the pad is connected. PASS: user drove and
  reversed; `vehicle.input.local` throttle/brake reached 1.0.
- `vehicle.input.local` agrees with `input.gamepad.state`. PASS in the same run.
- A visible control sweep passes for both keyboard/mouse and the controller.
  Driving/reverse/steer/air axes and seat in/out are proven; ball-cam, D-pad
  pass and camera are wired and were visually checked where noted in the
  changelog.

## Limits

- The controller hardware is not faulty; only trigger normalization is.
- The shared run `20261203_170530_01` is on the old runtime build. Do not use it
  as proof of the current generation.
- A string reference or a successful coverage check is not runtime proof.

## Reverse

Reintroduce live rest tracking only if a future backend genuinely reports a
moving rest while released. Never apply it to pressed samples.
