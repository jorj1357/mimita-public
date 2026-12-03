# RL Controls Freeze Handoff - 2026-12-03

**Owner:** controls agent (keyboard + mouse + controller, solidify and
regression-proof).
**Not owner:** `rl-input-physics` is physics-only from this point.

> **Status:** ready for a controls implementation agent. The GLFW/DS4 spec
> (`vehicle-arena.md` §11.2-11.4), the trigger regression record, the generic
> search/coverage spec, and the coverage tools are already landed. The draft
> text below is retained as evidence. The implementation, build, and visible
> control sweep are still open.

## Definition of done for the controls agent

The controls agent owns this list and must not hand back a partial result.

- Keyboard and mouse: W/S reverse, A/D steer, Shift powerslide/air roll,
  Q/E air roll, LMB boost, RMB jump/double jump/flip, Space ball cam.
- Controller: R2/L2 throttle/reverse, sticks, R1/L1, Square/Circle, Cross,
  Triangle, R3 look behind, right stick camera, D-pad left freeplay pass.
- At rest the pad logs `throttle=0`, `brake=0`; full R2/L2 logs `1.0`.
- No phantom trigger values, no dropped held input, no raw-HID/GLFW backend
  flapping, no focus-loss surprise without a visible muted state.
- `python devscripts/check-control-coverage.py` reports 0 missing. `passBall`
  either moves to consumed or remains a visible known gap with an issue id.
- Visible freeplay control sweep passes once for keyboard/mouse and once for
  the controller, with build/run IDs and journal paths recorded.
- No regression to reverse, powerslide friction, air roll, look-behind,
  camera swivel, ball cam, or the R1 no-brake behavior.
- Do not edit physics/solver behavior in this pass. Do not revert the signed
  drive, R1 powerslide, or Q/E changes.

Start here:

```text
python devscripts/check-control-coverage.py
python devscripts/dev-loop.py --status
```

Then follow §7 implementation order and §8 control sweep below.

## 1. Task and session identity

- **Agent:** `rl-input-physics`
- **Date:** 2026-12-03
- **Branch:** `checkpoint/one-checkout-condensation-20261111`
- **HEAD:** `fbd560ca` — `roket elague m ode controls on ps4 in spec`
- **Shared visible run:** `20261203_170530_01` (old runtime build
  `2026-12-02T11:50:21.385428Z:2ebde528...`; client currently not running)
- **Gen 984 test run:** `20261203_173022` (`rl_arena`,
  `vehicle_freeplay`, gen 984 DLL)
- **Current generation:** 984 published; no control-fix build yet
- **User request:** keyboard + mouse and controller must all work and stay
  working before any more physics work. After this handoff, `rl-input-physics`
  is the physics-only agent.

## 2. Current state

### Working

- Keyboard and mouse driving works (user confirmation on 2026-12-03).
- Controller sticks, face buttons, R1/L1, and R3 work.
- R3 look-behind and right-stick camera work; they are implemented in
  `src/engine/engine-tick-camera.cpp` (around lines 1231-1353) through
  `pad.lookBehind()` and `pad.swivelX/Y`. They are **not** part of
  `VehicleSystem::readLocalInput`, so they kept working while throttle did not.
- The signed drive change is correct and must stay:
  `realThrottle = clamp(state.throttle - state.brake, -1, 1)` in
  `src/vehicles/vehicle-system.cpp` around line 2290. Reverse and R1
  powerslide were proven in run `20261203_173022` with terminal input.

### Broken

- Controller **triggers** are physically seen but normalized to zero:
  R2/L2 never produce throttle/brake.
- The keyboard and pad are merged without source validity, so a stale pad value
  can fight or cancel a keyboard value.
- Focus loss silently zeroes pad axes and disables keyboard movement.
- Freeplay D-pad-left predictive pass is in the spec but is not bound or
  implemented.
- `vehicle_input` test command still clamps throttle to `0..1`; it cannot
  inject reverse for a test sweep.

### Not the cause

- The controller is not dead. Same run `20261203_173022` shows live steer,
  pitch, roll, powerslide, and look-behind.
- Look-behind is not missing. It is camera-owned, not vehicle-owned.
- The physics solver is not the trigger problem.

## 3. Evidence

### Run `20261203_173022` — gen 984, raw DS4 HID

Journal:
`logs/2026-12-03/20261203_173022/client-01/events.jsonl`

`input.gamepad.axes` records the raw trigger axes reaching full press while
normalized throttle/brake stay at zero:

| UTC | raw axis 4 (L2) | raw axis 5 (R2) | throttle | brake |
|---|---:|---:|---:|---:|
| 17:44:58.649 | 0.000 | 0.235 | 0.0 | 0.0 |
| 17:44:58.900 | 0.000 | **1.000** | 0.0 | 0.0 |
| 17:44:59.517 | **1.000** | **1.000** | 0.0 | 0.0 |
| 17:45:00.024 | 0.486 | **1.000** | 0.0 | 0.0 |
| 17:45:03.891 | 0.000 | **1.000** | 0.0 | 0.0 |
| 17:45:06.302 | 0.000 | **1.000** | 0.0 | 0.0 |
| 17:45:10.415 | 0.000 | 0.541 | 0.0 | 0.0 |

The axis range in this run was:

```text
axes max = [1.0, 1.0, 0.2598, 0.1654, 1.0, 1.0]
axes min = [-1.0, -1.0, -1.0, -0.7087, 0.0, 0.0]
```

So both triggers physically travel from 0 to 1 and are decoded by
`hidDs4Parse`; the conversion to normalized input is what fails.

The same run proves sticks/buttons work:

- `vehicle.input.local` tick 142852:
  `throttle=0.0`, `brake=0.0`, `steer=-0.7375`, `pitch=0.7638`,
  `roll=-0.7375`, `powerslide=true`.
- Last `input.gamepad.state`:
  `device_id=-2`, `standard_mapping=false`,
  `name="Wireless Controller (raw HID)"`,
  `raw_throttle_axis=0.0`, `raw_brake_axis=0.0`,
  `throttle=0.0`, `brake=0.0`, `steer=-0.685`.
- `input.gamepad.calibrated` for raw HID:
  axes 4 and 5 have `rest=0.0`, `lo=0.0`, `hi=1.0`, `convention="axis01"`.

Focus/mute evidence in the same journal:

- `17:30:30.477` `input.gamepad.muted` `window_focused=false`
- `17:30:32.090` `input.gamepad.resumed` `window_focused=true`
- `17:33:45.079` `input.gamepad.muted` `window_focused=false`
- `input.focus.changed focused=false` at the same time

While unfocused, pad axes are zeroed and keyboard movement is ignored.

### Run `20261203_170530_01` — old runtime, the inverse bug

Journal:
`logs/2026-12-03/20261203_170530_01/client-01/events.jsonl`

- 229 `input.gamepad.state` samples with
  `device_id=0`, `standard_mapping=true`,
  `raw_throttle_axis=0.0`, `raw_brake_axis=0.0`,
  `throttle=0.5783132314682007`, `brake=0.5783132314682007`.
- 3210 `vehicle.input.local` samples, mostly the same phantom pair.
- With the correct signed drive, those equal values cancel: zero throttle.

This run is on the old runtime build, not gen 984. Do not use it as proof of
the current source without checking the build identity.

## 4. Root causes

### 4.1 Live rest tracking eats a pressed trigger (primary regression)

File: `src/input/gamepad-input.cpp`
Function: `GamepadInput::updateTriggerCalibration()` lines ~653-678

Current code after the first calibration frame does:

```cpp
cal.rest = observed;
cal.lo = std::min(cal.lo, observed);
cal.hi = std::max(cal.hi, observed);
```

`rest` is the **released** value. Updating it every poll means that while R2 is
held at 1.0, `rest` becomes 1.0. Then:

```text
(value - rest) / travel = (1.0 - 1.0) / 1.0 = 0
```

`axisValue()` lines ~1090-1103 therefore reports throttle 0.0 exactly while the
trigger is pressed. This is the direct cause of “controller broke” on gen 984.

The old 0.578-at-rest bug came from the same ownership error in the other
direction: a GLFW standard trigger rests at `-1`, raw HID rests at `0`, and
auto-calibration guessed the wrong convention, so raw 0 became
`(0 - (-1)) / 2 = 0.5`. The repo already has
`issue-4b39c4193cd7` for that symptom.

### 4.2 GLFW standard and raw DS4 HID use different trigger conventions

Observed backends:

| Backend | `mDeviceId` | `mStandardMapping` | Axes 4/5 released | Axes 4/5 pressed |
|---|---:|---|---:|---:|
| GLFW standard mapping | `>= 0` | `true` | `-1.0` | `+1.0` |
| Raw DS4 HID (`hidDs4Parse`) | `-2` | `false` | `0.0` | `1.0` |

This is the confusing part that belongs in the spec. Auto mode cannot know
which convention applies from the first 30 frames, especially if the player is
already holding a trigger. Both a released trigger and a pressed trigger can be
learned as “rest”.

### 4.3 Backend flapping resets calibration

`GamepadInput::poll()` tries raw HID first and falls back to GLFW. It resets
calibration when `mCalibratedDeviceId != mDeviceId` (lines ~847-855 and
~918-926). A raw-HID/GLFW flip therefore:

- changes the trigger convention,
- blanks throttle during recalibration,
- can learn a held trigger as rest.

That produces the “works, breaks, works, breaks” feel.

### 4.4 Signed drive exposes equal false triggers

`VehicleSystem::readLocalInput()` merges keyboard and pad independently:

```cpp
input.throttle = max(keyboard throttle, pad.throttle());
input.brake    = max(keyboard brake,    pad.brake());
```

Then physics correctly computes `throttle - brake`. If both pad triggers are
false at the same value, the car gets no drive. This is correct physics
behavior; the defect is the pad value.

### 4.5 Focus and capture policy

`config/input/gamepad.json` sets `capture_mode: "focused"`.
`src/input/gamepad-input.cpp` lines ~795-823 zero all pad axes while the game
window is unfocused. `InputCommandSystem::isKeyHeld()` also requires focus.
There is no on-screen “input muted” state, so clicking the dashboard or terminal
looks like a broken controller.

### 4.6 Missing freeplay pass and incomplete source ownership

- `gamepad.json` has `lookBehind` (R3) and `swivelX/Y` (right stick); the
  camera reads them.
- `D-pad left` is not in `gamepad.json` and no pass action is bound to it.
  The existing `va_ball_pass` terminal behavior is the implementation to reuse.
- `vehicle_input` clamps throttle to `0..1`, so a test sweep cannot inject
  reverse.

## 5. Spec change already landed in `docs/specs/gamemodes/vehicle-arena.md`

The text below is now §11.2-11.4 of the spec. It is retained here so the
controls agent can compare the desired behavior with the current code.

```markdown
### 11.1 Device backends and trigger conventions (2026-12-03)

The same logical trigger has two observed wire conventions and they must not be
guessed from live input.

| Backend | Detection | Axes | Released | Pressed | Normalization |
|---|---|---|---:|---:|---|
| GLFW standard mapping | `standard_mapping=true`, device id >= 0 | 4/5 | -1.0 | +1.0 | `clamp((raw + 1) / 2, 0, 1)` |
| Raw DualShock 4 HID | device id -2, `hidDs4Parse` | 4/5 | 0.0 | 1.0 | `clamp(raw, 0, 1)` |

- `rest` is the released value. Latch it only while the trigger is released;
  never update it from a live pressed sample.
- Select the normalization explicitly from the active backend. Do not
  auto-guess the convention from the first 30 frames.
- Keep backend selection and calibration sticky for the same physical
  controller. A raw-HID/GLFW flip must not learn a new rest or blank throttle.
  Switch backends only after sustained read failure.
- Use deadzone 0.02, upperDeadzone 0.85, and a release snap at <= 0.03.
- `input.gamepad.state` must log backend, raw axes 4/5, latched rest, hi/lo,
  and normalized throttle/brake at least once per second.
- A released pad must log `throttle=0` and `brake=0`; a full R2/L2 press must
  log `1.0` for that channel.

### 11.2 Focus and capture (2026-12-03)

- Local visible freeplay uses `capture_mode="always"` so clicking another
  window does not silently kill the car.
- Networked clients keep `capture_mode="focused"`, but must show a visible
  `INPUT MUTED — click the game window` state and log
  `input.gamepad.muted` / `input.gamepad.resumed`.
- Focus loss must not leave a stuck throttle: zero the axes, but make the
  muted state visible before the player wonders why the car stopped.

### 11.3 Complete control map (2026-12-03)

- Keyboard/mouse: `W`/`S` throttle/reverse, `A`/`D` steer, `Left Shift`
  powerslide/air-roll modifier, `Q`/`E` air roll left/right, `Left Mouse`
  boost, `Right Mouse` jump/double jump/flip, `Space` ball cam.
- PS4: `R2` throttle, `L2` brake/reverse, `R1` powerslide + air roll, `L1`
  boost, `Square` air roll left, `Circle` air roll right, `Cross` jump,
  `Triangle` ball cam, left stick steer/air rotation, right stick camera,
  `R3` look behind, `D-pad left` freeplay predictive pass.
- Vehicle input owns throttle/brake/steer/pitch/yaw/roll/jump/boost/
  powerslide/air roll/ball cam. Camera owns right-stick swivel and R3.
- Freeplay D-pad left reuses the existing `va_ball_pass` predictive pass; it
  must lead the player's movement, not pass to the current position.
```

## 6. Regression record already created

Path:
`docs/regressions/vehicles/vehicle-trigger-calibration-REG-2026-12-03.md`

The record is in the repository and is indexed from
`docs/regressions/vehicles/README.md`. The draft below is retained for
reference; update the record with the fix commit/build/run when it is proven.

```markdown
# Vehicle trigger calibration learned a pressed trigger as rest

**Date:** 2026-12-03
**Issue:** `issue-4b39c4193cd7`, `issue-e5a086b0a441`
**Spec:** `docs/specs/gamemodes/vehicle-arena.md` §11.1
**Status:** OPEN — controller triggers decode to 0 while held.

## Symptom

Controller sticks and buttons work, but R2/L2 never produce throttle/brake.
Run `20261203_173022` raw HID axis 5 reaches 1.0 while normalized throttle
stays 0.0. Run `20261203_170530_01` logs the inverse: raw axes 0.0 with
throttle=brake=0.5783132314682007.

## First incorrect state

`GamepadInput::updateTriggerCalibration` sets `cal.rest = observed` on every
poll. Pressing R2 moves rest to the pressed value and
`(value - rest) / travel` collapses to 0.

## Reproduction

- Visible DS4 freeplay on gen 984, run `20261203_173022`.
- Hold R2; read `input.gamepad.axes` raw axis 5 and normalized `throttle`.
- Raw axis 5 = 1.0, throttle = 0.0.
- At rest raw axis 5 = 0.0, throttle = 0.0.

## Required fix

Explicit per-backend trigger convention; latched released rest; sticky backend;
no live rest tracking. Keep the signed drive and the R1 powerslide changes.

## Acceptance

- At rest, 10 s of journal shows throttle=0 and brake=0.
- Full R2 press shows throttle=1.0; full L2 press shows brake=1.0.
- Backend switch does not blank or invert the trigger.
- Keyboard W/S still works while the pad is connected.
- `vehicle.input.local` shows the same values as `input.gamepad.state`.

## Reverse

Reintroduce live rest tracking only if a future backend genuinely reports a
moving rest while released; do not apply it to pressed samples.
```

Also add the record to the appropriate regression index (`docs/regressions/`
domain index) and link it from the issue discussion. No automatic tracker
exists; this is a manual step.

## 7. Implementation order for the controls agent

1. **Fix trigger conversion first.**
   - `src/input/gamepad-input.cpp`
   - `updateTriggerCalibration`: do not assign `cal.rest = observed` after the
     initial released latch.
   - `axisValue`: for triggers choose explicitly:
     - GLFW standard: `remap01((raw + 1) * 0.5)`.
     - Raw DS4 HID: `remap01(raw)`.
   - Prefer a small `TriggerMode` enum or a per-binding `mode` resolved from
     `mStandardMapping` / `mDeviceId`.
   - Add release snap <= 0.03.
   - Keep calibration logs but log the latched rest and raw axes.

2. **Make the backend sticky.**
   - In `poll()`, do not switch raw HID/GLFW every frame.
   - Keep the raw HID handle open while healthy; switch only after a sustained
     read failure (1-2 s) and log the reason.
   - Do not reset calibration merely because `mDeviceId` changed between the
     raw HID sentinel and GLFW id for the same physical DS4.

3. **Merge input by source.**
   - In `VehicleSystem::readLocalInput`, compute keyboard throttle/brake and
     pad throttle/brake separately.
   - Ignore pad channels when the pad is disconnected, muted, or invalid.
   - Merge with `max` per positive channel, then let physics compute
     `drive = throttle - brake`.
   - Keep `Q`/`E` air roll and the R1 powerslide friction modifier.
   - Do not revert the signed reverse or the R1 no-brake change.

4. **Focus policy.**
   - For local visible freeplay, set `capture_mode="always"` or add an explicit
     run flag; for network clients keep `focused`.
   - Add a visible muted overlay and keep the mute/resume events.

5. **Complete controls.**
   - Add `D-pad left` to `config/input/gamepad.json` as a `passBall` button.
   - Wire `passBall` to the existing predictive `va_ball_pass` behavior.
   - Verify `lookBehind` and `swivelX/Y` still work in
     `src/engine/engine-tick-camera.cpp`.
   - Allow `vehicle_input` throttle `-1..1` for reverse testing.

6. **Proof.**
   - One build note, one approved build request, one visible freeplay run.
   - Run a full control sweep and record the journal values.
   - Do not touch physics until every row passes.

## 8. Control sweep acceptance

Record `vehicle.input.local` plus a new `vehicle.input.resolved` event or the
existing `input.gamepad.state` fields.

| Control | Expected |
|---|---|
| W / S | throttle 1 / brake 1 (or signed drive +1 / -1) |
| A / D | steer -1 / +1 |
| Left Shift | powerslide true; lateral grip reduced, speed retained |
| Left Mouse | boost true, meter drains |
| Right Mouse | jump; second press dodges |
| Space | ball cam toggles |
| Q / E | air roll left/right in air |
| R2 / L2 | throttle 1 / brake 1, rest 0 |
| R1 | powerslide true on ground, air-roll modifier in air |
| L1 | boost true |
| Square / Circle | air roll left/right |
| Cross | jump / double jump |
| Triangle | ball cam toggles |
| Left stick | steer, pitch, yaw/roll |
| Right stick | camera swivel |
| R3 | look behind |
| D-pad left | predictive pass |

No control may read nonzero at rest. No control may drop while held. Focus
loss/resume must be visible in the journal.

## 9. Build and run instructions

- Add the DLL change note with `devscripts/build-note.py` before the first
  compiler-input save.
- File an approved request:
  `agent-coord.py build request --auto --kind integration --why ... --paths ...`.
- Build only through:
  `python devscripts/dev-loop.py --request agent-build --build-request <id>`.
- Start a visible test run:
  `python devscripts/dev-loop.py --start-test-run --test-profile vehicle-freeplay ...`
  with `--test-map rl_arena`.
- Read the exact client journal for that run. Do not use the old shared
  `20261203_170530_01` runtime as proof of the new DLL.
- Keep headless disabled. If a headless run is ever used, require an explicit
  human/`--allow-headless` reason.

## 10. File ownership

This handoff may edit:

- `src/input/gamepad-input.cpp`
- `src/input/gamepad-input.h`
- `config/input/gamepad.json`
- `src/vehicles/vehicle-system.cpp` (`readLocalInput` merge only; do not undo
  the signed reverse, R1 powerslide, or Q/E work)
- `src/vehicles/vehicle-commands.cpp` (`vehicle_input` range only)
- `src/engine/engine-tick-camera.cpp` (only if pass/look-behind needs wiring)
- `docs/specs/gamemodes/vehicle-arena.md`
- `docs/regressions/vehicles/vehicle-trigger-calibration-REG-2026-12-03.md`
- the relevant regression index
- `docs/issues/...` entries through the issue tool, not hand-edited quotes

Do not edit `src/physics/physical-entity.cpp` or the RL solver in this pass.

## 11. Coordination and tracking state

- Existing trigger issue: `issue-4b39c4193cd7`
  (“DualShock trigger axes at rest decode to ~0.5 throttle and brake”).
  New 2026-12-03 evidence was appended to its discussion.
- RL mode capability issue: `issue-e5a086b0a441`. The same evidence was
  appended there.
- Regression records are **manual**. `docs/regressions/README.md` requires one
  detail file per domain and append-only chronology. No `devscripts` automatic
  regression tracker was found.
- Per `AGENTS.md`, a confirmed regression also needs an issue and a manual
  regression file; a build alone is not a fix.

## 12. Search discipline and control coverage guard

The durable contract is now
`docs/specs/dev-loop/search-and-reference-coverage.md`, `AGENTS.md` gate 0f,
the manifest `config/coverage/reference-domains.json`, and the tools
`devscripts/check-reference-coverage.py` /
`devscripts/check-control-coverage.py`. The controls agent should run
`python devscripts/check-control-coverage.py` after changing a binding or
consumer.

This handoff exists partly because a prior search missed the existing R3
look-behind implementation. The cause was a non-recursive shell search
(`Select-String -Path src` without `-Recurse`) returning no output, which was
mistaken for absence. The same terms found the implementation immediately with
`rg`:

```text
src/engine/engine-tick-camera.cpp:1343  if (pad.lookBehind())
src/engine/engine-tick-camera.cpp:1346  const float swivelX = pad.swivelX();
config/input/gamepad.json:31           "lookBehind": { "button": 10 }
config/cameras/vehicle-camera.json:40  "lookBehindYawDeg": 180.0
```

Durable fixes to land with the controls work:

1. **Search rule in `AGENTS.md`.** Always use the recursive grep tool or
   `rg` for repository-wide search. Never treat empty output from
   `Select-String -Path <directory>` as absence. Before claiming a capability
   is missing, search `src`, `config`, and `docs` for the action key, the
   consumer symbol, and the runtime event; record the exact command, scope,
   hit count, and a positive control (a known query that must match).
2. **Enumerate all consumers for partial controls.** When one part of a device
   works and another does not, list every reader of the input owner, e.g.
   `rg -n "GamepadInput::instance|pad\\." src`, not only the suspected
   subsystem. R3 is camera-owned; throttle is vehicle-owned.
3. **Control ownership table.** Add to `vehicle-arena.md`:
   `Action | Binding owner | Runtime consumer | Proof event | Status`.
   R3/right-stick map to `engine-tick-camera.cpp`; throttle/brake map to
   `VehicleSystem::readLocalInput`; D-pad pass is currently missing.
4. **Generated coverage check.** Add
   `devscripts/check-control-coverage.py` that reads
   `config/input/gamepad.json` and every vehicle profile’s `bindings`, then
   searches `src`/`config`/`docs` for each action key. It must report:
   `action, binding, consumer file/function, proof event, status`, and exit
   nonzero when an action has a binding but no consumer, or a consumer but no
   test/event. This catches D-pad pass now and future “I thought it existed”
   cases.
5. **Runtime control sweep.** A visible freeplay run must press every action
   and assert a matching journal event. String references alone are not proof
   that the control reaches the vehicle or camera.
6. **Negative-claim proof in issues/handoffs.** Write “No references found by
   `<command>` over `<paths>`; positive control matched” instead of “not
   implemented.” If the search was not recursive or did not include the owner
   directory, the claim is invalid.

Absolute “no missing ever” is not achievable with prose. The enforceable
guarantee is the inventory plus the failing coverage check plus the runtime
sweep. Agent diligence is the backup, not the primary control.

## 13. Known limits

- The controller hardware is not faulty; only the trigger conversion is.
- R3 look-behind and right-stick camera are already working; do not rewrite
  them as vehicle input.
- The shared visible run is on the old runtime build. Do not compare its
  behavior to gen 984 without checking the build identity.
- The user has not accepted any fix yet. Only a visible run with the journal
  evidence above counts as control proof.
- After this handoff, `rl-input-physics` must work only on physics: landing,
  edge/side rest, wheel bounce, sticky force, dodge-cancel momentum, ball
  out-of-bounds reset, and effects.
