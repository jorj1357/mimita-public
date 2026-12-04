# RL controls freeze: trigger convention, pad merge, freeplay pass

- **Date:** 2026-12-03 (UTC)
- **Agent:** `rl-controls`
- **Handoff:** `docs/handoffs/2026-12-03-rl-controls-freeze-handoff.md`
- **Issues:** `issue-4b39c4193cd7`, `issue-e5a086b0a441`
- **User contexts:** `ctx-b733b693c201`, `ctx-dc1acbeeaece`
- **Build:** pending; build note `efdf18088b96`
- **Runtime proof:** pending visible `vehicle-freeplay` sweep on `rl_arena`

## What changed

### Trigger normalization (`src/input/gamepad-input.cpp`)

- The trigger convention is chosen from the active backend instead of being
  guessed from a live travel window:
  - raw DualShock 4 HID (`device_id=-2`): `axis01`, released 0.0, pressed 1.0;
  - GLFW standard mapping: resolved once per controller from the released
    extreme of axes 4/5. The documented mapping is `signed` (-1..1), but a
    Bluetooth DS4 on this host passes the raw 0..1 axis through; the lower of
    the two triggers is released, so a held trigger cannot hide the convention.
    Both-held selection reports 0 until one is released instead of guessing.
- Run `20261203_194029` (generation 992) proved the fixed-signed assumption
  wrong: the GLFW-standard samples logged raw axes `~0.0` with
  `throttle=brake=0.5783224105834961` until the raw-HID backend took over.
- `updateTriggerCalibration` no longer writes `rest` from every poll. Known
  backends do not use a measured rest at all; only an unknown raw GLFW joystick
  falls back to the window and it latches the minimum released value.
- Release snap, deadzone, upper deadzone, and the calibration window are
  loaded from `config/input/gamepad.json`
  (`triggerReleaseSnap`, `deadzone`, `upperDeadzone`,
  `triggerCalibrationFrames`). C++ holds only the convention choice.
- `input.gamepad.state` is emitted at least once per second with `backend`,
  raw axes 4/5, rest/lo/hi, convention, and normalized throttle/brake.
- Backend selection stays raw-HID-first while the device reports; a flip is
  only possible after `hidDs4Read` closes a silent handle (>1 s), and the
  backend-derived convention makes that flip unable to blank or invert a
  trigger.

### Source-valid merge (`src/vehicles/vehicle-system.cpp`)

- `readLocalInput` keeps keyboard and pad values separate and drops every pad
  channel when the pad is disconnected or muted. Signed drive
  (`throttle - brake`), R1 powerslide, and Q/E air roll are unchanged.

### Freeplay pass

- `config/input/gamepad.json`: `passBall` is D-pad left, button 14 (the raw
  DS4 parser already maps D-pad west to button 14).
- `VehicleSystem::pollLocalPass` latches the press edge and calls the new
  shared `VehicleSystem::requestArenaBallPass`; `va_ball_pass` and the pad now
  share that one owner. The server still owns the predictive throw with a
  0.45 s velocity lead.
- `vehicle_input` accepts a negative throttle and maps it to the brake channel
  so reverse is injectable through the drivetrain clamp.

### Focus and capture

- Launch mode 60 (`devscripts/dev-launch-modes.json`) sets
  `MIMITA_INPUT_CAPTURE=always` for the local freeplay run only. The shared
  `gamepad.json` default stays `"focused"` for networked clients.
- `devscripts/dev-loop.py` now applies a launch mode's `env` block to the
  shared client too (the isolated test-run path already did), so the override
  reaches both the dashboard run and a `--start-test-run` run.
- `GamepadInput::muted()` exposes the focused-capture mute and the arena HUD
  draws `INPUT MUTED - click the game window`. The `input.gamepad.muted` /
  `resumed` events are unchanged.

### Coverage

- `config/coverage/reference-domains.json` no longer declares `passBall` as a
  known gap. `python devscripts/check-control-coverage.py` reports 28 items,
  28 consumed, 0 known gap, 0 missing.
- Shared-build repair: `config/hot-reload/packet-ledger.json` was regenerated
  (`packets=82`) after a concurrent npc/packet change made the packet codegen
  precheck stale. No packet source was edited here.

### Freeplay spawn, seat-once, and `va_car_spawn`

- Vehicle-mode pilots spawn at the arena car kickoffs (`arena.kickoffs`),
  offset beside the authored car and ground-settled. The generic map
  spawnpoint/probe path now rejects probes above `bounds_max.z`; `rl_arena` no
  longer spawns the pilot at `z=23.52` above its `z_max=21.75`.
- Freeplay auto-seats once per life. A new `serverResetSeatPolicyForPlayer` /
  `serverConsumeSeatPolicyForPlayer` owner tracks the per-life policy so an F
  exit is not undone by the next auto-seat tick; a respawn clears it.
- F is now the vehicle in/out key: on foot it enters the nearest car inside
  that car's configured interaction radius, seated it exits. It logs
  `vehicle.seat.key` with `action=enter|exit`.
- `va_car_spawn` queues one driverless, teamless car at the nearest free arena
  kickoff; `serverTickVehicles` spawns it and the existing vehicle spawn event
  replicates it. It marks the requester's seat policy consumed so F enters it.
- The isolated `vehicle-freeplay` test profile now requires
  `vehicle.input.local` (`require_local_driver`) within 120 s, so a
  connected-but-unseated run fails loudly instead of being reported online.
- The enter/exit prompt default is profile data: `exitPrompt` is parsed from the
  vehicle profile and `rl_soccar_freeplay` sets `true`; the console
  `vehicle_exit_prompt` still overrides it. F works whether or not the prompt is
  visible.
- F tracing: `vehicle.seat.key` logs enter/exit/no-candidate with distance and
  radius, `vehicle.interaction.enter` logs the chosen seat and path,
  `vehicle.seat.request.queued` / `.clear` log the client bridge,
  `vehicle.seat.server_enter` logs the server acceptance, and
  `vehicle.prompt.state` logs why the popup is visible or hidden (no target,
  off screen, camera too far).
- `vehicle.auto_seat.gate` logs the blocking gate (dead, seated, spawn state,
  policy consumed) at most every 5 s.
- Freeplay uses weapon set 2 as a workaround: with set 1, the player reaches
  `spawn_activated` but never auto-seats (`issue-02d46084c17a`). Freeplay does
  not use weapons.
- The client arms `SpawnAck` from the snapshot new-life reconcile path
  (`client.actor.spawn_ack.armed`) so a dropped respawn packet cannot leave the
  server in `AwaitingSpawnAck` and gate out auto-seat.

## Docs

- `docs/specs/gamemodes/vehicle-arena.md` section 11.2-11.4 updated and two
  decision-log entries added (trigger convention + run-scoped capture;
  freeplay pass owner).
- `docs/regressions/vehicles/vehicle-trigger-calibration-REG-2026-12-03.md`
  now says FIX IMPLEMENTED, proof pending; the vehicles regression index is
  updated.

## Evidence

- Source: `python devscripts/check-control-coverage.py` -> 28/28 consumed.
- Run `20261203_194029` (generation 992, visible `vehicle-freeplay`,
  `rl_arena`, client journal
  `logs/2026-12-03/20261203_194029/client-01/events.jsonl`): capture mode
  `always` from `env:MIMITA_INPUT_CAPTURE`; raw-HID backend selected; at rest
  `throttle=0`, `brake=0` on raw HID. The same journal exposed the GLFW
  standard 0.578 pair before the raw-HID switch, which motivated the
  convention-resolution fix and build note `78baaec59862`.
- Build: generation 1007 published and used for the accepted sweep; the
  controls build notes are `47f10b494a63`, `3f912135bf40`, and the
  prompt/tracing freeze note `fa8567ceb302`.
- Runtime sweep: PASS on generation 1007, run `20261203_220633` (rl_arena,
  mode 60). Raw axes 4/5 `0..1.0`; pad throttle/brake `0..1.0`; local
  throttle/brake `0..1.0`, steer/pitch/roll `+/-1.0`; rest exactly 0;
  `raw_hid` + `axis01`; `server.actor.spawn_activated` and one
  `vehicle.auto_seat`; `vehicle.seat.replicated`; `vehicle.input.local` 1 Hz.
  The user drove/reversed and accepted the controls. F exit does not re-seat;
  R3 look-behind and right-stick swivel confirmed. Controls are frozen here.
- Ball divergence is a physics item: in the same run the client ball ended at
  `(20.36, 14.07)` moving while the server ended at `(-29.86, -13.61)` at rest;
  no reset events. Routed to `rl-input-physics`, not controls.

## Limits

- A successful build is not control proof.
- No `runtime_proven` or human acceptance is claimed until the visible sweep
  journal shows the values.
- `vehicle-system.cpp` also carries a concurrent physics owner's uncommitted
  truth-layer change; this session did not edit or revert it. Two shared builds
  failed on that block (`entity.velocity` on a pointer, out-of-scope `grounded`)
  and this session applied only the minimal compile fix: `entity->velocity.z`
  and an explicit any-wheel-grounded scan. The owner was notified; no physics
  behavior was changed here.
