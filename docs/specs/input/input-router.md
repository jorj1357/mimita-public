# Input Router

## Purpose

`InputRouter` is the single hot owner for local input normalization. Every
keyboard, mouse, agent, scenario, and future gamepad/touch/VR source feeds the
same snapshot. Gameplay, UI, camera, terminal, and bindings read that snapshot;
they do not call the platform backend directly.

The OS/window event pump remains resident. The router is hot.

## Console toggle in every client screen state

### R-INPUT-CONSOLE-01 — Console toggle is independent of menu state

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | focused client window, including Main Menu and all in-game menus | `src/game/game-input-module.cpp::handleGameInputKey`; `src/devtools/terminal.cpp::Terminal::toggle` | - | 2026-12-07 |

Current source facts: the resident key handler already recognizes the grave-accent key, but previously skipped the toggle while `PauseMenu::isOpen()`. `PauseMenu::toggle` in `src/gui/menus/pause-menu.cpp` refuses to open unless `GAME_STATE == GAME_PLAYING`, so this gate proves a console-access failure over the pause modal but does not by itself prove why the reported Main Menu path fails. `engine-tick.cpp` renders the console after `guiMain`, placing it over the menu when the terminal is open. The exact Main Menu failure still needs visible runtime reproduction.

The grave-accent key (`\`` / `~`, `GLFW_KEY_GRAVE_ACCENT`) MUST toggle the in-game console on a key press in every client screen or menu state while the MiMITA client window has keyboard focus. No menu or popup state, including Main Menu, may suppress opening the console. A second press closes it. While open, the console owns keyboard input before menu, editor, and gameplay handlers; its existing Escape behavior closes it before Escape is offered to menu handlers. The console renders above the active screen.

**Existing owners / reuse map:** `handleGameInputKey` in `src/game/game-input-module.cpp` owns resident-dispatched key priority and already recognizes `GLFW_KEY_GRAVE_ACCENT`; `Terminal::toggle`, `Terminal::handleKey`, and `Terminal::render` in `src/devtools/terminal.cpp`, `src/devtools/terminal-input.cpp`, and `src/devtools/terminal-render.cpp` own console visibility, input, and presentation. Reuse these owners; do not add a second menu-specific toggle or a separate console instance.

Numbers: zero client screen/menu states intentionally block the console toggle while the client window is focused.
Good events: `terminal.opened` after the toggle key in Main Menu and other client screen states; console is visibly rendered above the active screen; `terminal.closed` after the second toggle; an entered command is handled by the terminal.
Bad events: the toggle key reaches the client but no `terminal.opened` follows; an open console is hidden behind the active screen; keyboard input reaches a menu/gameplay handler while the console is open; the second toggle fails to close it.
Falsifier: a visible, focused client run from any screen state where the toggle press fails to open and visibly render the console, or where console-open keystrokes activate an underlying menu/game action.

**Required proof gate (script, not agent discretion):** every claim that this rule works MUST run the deterministic checker against the exact pinned run's client `events.jsonl` and record its verdict on `issue-433863e8495b`:

```
python devscripts/check-terminal-events.py <run-id-or-events.jsonl> --cycles 2
```

The checker word-matches the exact parsed event names `terminal.opened` / `terminal.closed`, requires at least `--cycles` complete opened→closed cycles in strict alternation, and fails closed (exit 1 or 2) on a missing journal, a missing `terminal.closed`, or wrong order. Exit 0 (`PASS`) is required; an agent eyeballing a journal is not a substitute. Triggering the toggle in an isolated test run: `python devscripts/dev-loop.py --command "agent.input terminal_toggle" --client <instance> --expected-run-id <run>` (twice for one cycle), or a physical grave-accent press on a visible focused client.

## Decision log

### 2026-12-09 — Console proof is a required script check on events.jsonl

Decision: the console-toggle behavior is proven by running `devscripts/check-terminal-events.py` against the pinned run's client `events.jsonl`; the script's exit code is part of the proof record, so future dev-loop runs that claim this behavior must pass it.
Rationale: the user required a check that does not depend on an agent remembering to look (`ctx-1337e6635c86`), restating the earlier "make it a test future runs have to pass too" requirement (`ctx-1da3106106ee`). A word-match on the exact structured event names is deterministic and fail-closed.
Evidence/context: `issue-433863e8495b`; user contexts `ctx-08e8b919fe94`, `ctx-1da3106106ee`, `ctx-1337e6635c86`.
Agreed by: admin (requested behavior); console-all-windows (recorded).

### 2026-12-07 — Allow console access over every client screen

Decision: the existing grave-accent toggle opens the in-game console regardless of menu or popup state, including Main Menu; while open, it takes keyboard priority and renders above the active screen.
Rationale: users need the same diagnostic and command surface before entering gameplay as during gameplay. The existing resident key path and terminal remain the single owners. The `PauseMenu` gate was a confirmed menu-state blocker, while its role in the reported Main Menu failure remains a hypothesis until a visible run reproduces it.
Evidence/context: `issue-433863e8495b`; user context `ctx-08e8b919fe94`; source inspection found `PauseMenu::isOpen()` gating the grave-key toggle in `src/game/game-input-module.cpp`; `PauseMenu::toggle` only opens during `GAME_PLAYING`.
Agreed by: admin (requested behavior); console-all-windows (recorded).

## Source adapters

- `Host`: resident-dispatched key/char/scroll/focus events.
- `Win32`: hot fallback for the resident window's mouse/pointer state.
- `Agent`: `agent.input` commands used by live development.
- `Scenario`: recorded/replayed input.
- Future: `Gamepad`, `Touch`, `VRHead`, `VRHand`.

Adapters only produce normalized tokens. They do not own actions, gameplay, or
camera policy.

## Gamepad capture mode

`config/input/gamepad.json` owns `capture_mode`, which decides whether a MiMITA
process reads a shared controller at all. The default is `focused`.

| Value | Name | Behaviour |
|---|---|---|
| `focused` | Mode 2 (default) | The pad is polled only while this process's game window has OS focus (`InputRouter::gameWindowFocused()`). When the window is not focused, axes and buttons are zeroed and no gameplay input is produced. A headless or server process with no focused game window never captures the pad. |
| `always` | Mode 1 (old behaviour) | The pad is polled whenever the process is open, even while another application is in front. This is the behaviour before the focus policy and is retained only for a deliberate single-process setup or a debugging session. |

- The mode is loaded at startup and logged as `input.gamepad.capture_mode`.
  Transitions are logged once as `input.gamepad.muted` /
  `input.gamepad.resumed`.
- Rationale: the first MiMITA process that opens the pad must not consume it
  from the foreground application. With parallel server/client runtimes, mode 1
  lets a background client eat every controller event.
- Mode 2 is presentation/input ownership only. It does not change vehicle
  physics, bindings, or the virtual `gamepad_virtual` test path; virtual input
  remains available to agent scenarios regardless of focus.

## Raw DualShock 4 HID fallback

GLFW 3.4's Windows joystick backend can report a Bluetooth DualShock 4 as
present and standard-mapped while every axis stays at about `1.5e-05`.
`GamepadInput` therefore keeps a direct HID fallback for Sony `VID 054C`
devices `PID 09CC`/`05C4`:

- When GLFW's standard and raw joystick states are both idle, enumerate the HID
  interface with SetupAPI, open it shared with overlapped I/O, and decode USB
  report `0x01` or Bluetooth report `0x11` into the same GLFW-standard axis
  (0-5) and button (0-14) slots the rest of the input path already uses.
- The raw HID backend is selected only for an idle GLFW device and remains in
  effect while reports arrive. If it stalls or the device leaves, GLFW is tried
  again. Virtual input still wins.
- Selection and the first decoded report are logged once as
  `input.gamepad.hid.selected` and `input.gamepad.hid.report`; the periodic
  `input.gamepad.poll` names the active source as `Wireless Controller (raw
  HID)`.
- `devscripts/hid-ds4-probe.py` is the read-only standalone probe for the same
  device. Run it only while the game is stopped because it opens the HID
  interface for the duration of its sample.
- DirectInput is not a usable fallback for this device on the affected host:
  `joy.cpl` did not list it even though Windows and Roblox could read it.

## Versioning

- `input_version` covers the normalized event/action contract.
- `binds_version` covers `config/input/binds.json`.
- Both are explicit and may evolve independently.
- New source types must not change gameplay action semantics.

### 2026-12-22 — R-MOUSE-SENS-01

The user requested direct multipliers including 0.01, 1 and 10. The settings
loader previously clamped values to 0.01–2 and no sensitivity command was
registered. Use the existing camera multiplier and player settings so the
command and mouse input share one value. A separate multiplier would introduce
competing sensitivity values. Verify by setting each value, checking look
deltas and reloading the saved setting.

## Mouse sensitivity console multiplier

R-MOUSE-SENS-01: `sensitivity N` sets the mouse look multiplier directly.
`1` applies one degree per input unit, `10` applies ten, and `0.01`
applies one hundredth. The value is saved in player settings and restored
without a minimum of 1 or an upper cap. Reject invalid, negative and
non-finite values without changing the setting. Zero disables mouse look.

Proof: `sensitivity` reports the stored multiplier. Compare `camera.look-input`
input deltas and resulting yaw and pitch at 1, 10 and 0.01.
Invalid values must leave the previous setting unchanged.

## Frame and tick contract

Render frame:

1. `beginFrame(frameId, clientTick, serverTick)` samples each source once.
2. Mouse look is applied immediately to the camera.
3. UI pointer/hover state is updated immediately.

Fixed 60 Hz tick:

1. Action edges are consumed exactly once.
2. Held movement/combat state is snapshotted.
3. `MpInput` is built and sent to the server.

The server never receives render-frame input. Look stays immediate on the
client; the latest yaw/pitch travel with the next fixed-tick packet.

## Bindings

`config/input/binds.json` is authoritative:

```json
{
  "version": 1,
  "input_version": 1,
  "default": {},
  "binds": { "walkforward": "W" },
  "accounts": {}
}
```

Tokens remain backend-neutral: `key:W`, `mouse:left`, `pad:...`, `touch:...`,
`vr:...`. Account-specific overrides are future work; the structure is reserved
now. JSON reload wins. Terminal `input.bind` changes runtime state;
`input.save` writes the JSON explicitly.

## DRAFT — Shooter controller profile and scalable input normalization

Status: DRAFT — target contract for review. No implementation is authorized by
this draft. Companions: `docs/specs/binds/binds.md`,
`docs/architecture/accessibility/accessibility.md`,
`docs/specs/cross-platform/cross-platform-support-program.md`,
`docs/specs/gamemodes/gamemodes.md`, and the mode-specific gameplay specs.
Tracking issue: `issue-22e043046cd0`.

### Purpose and scope

Define an editable controller layout for MiMITA's projectile-shooter gameplay,
and a reusable normalization layer so future devices can express the same
named actions. The same profile should work in TDM and other modes that expose
the corresponding actions. The controller adapter owns device sampling and
normalization; the shared action/context system owns what those actions do.

This draft does not change weapon behavior, movement physics, mode rules, menu
implementation, or the existing vehicle controller profile. It does not claim
that shooter controls or full controller-only UI are implemented today.

### Evidence contract

| Class | Event or indicator | Required proof |
|---|---|---|
| Good | `input.normalized` | Source, active context, action, normalized value, binding/profile, and tick identify the action delivered to its shared owner. |
| Good | `input.gamepad.profile.loaded` (proposed) | Profile id/version and effective bindings are accepted; invalid fields are reported. |
| Good | `input.gamepad.look.applied` (proposed, bounded aggregate) | Stick input, curve output, sensitivity multipliers, ADS state, and yaw/pitch delta agree within configured tolerance. |
| Good | `input.context.changed` (proposed) | Gameplay, menu, terminal, text-entry, and editor contexts each receive only their routed actions. |
| Bad | `input.gamepad.profile.rejected` (proposed) | Invalid profile/version or binding collision has a reason and the last valid profile remains active. |
| Bad | `input.normalized.rejected` | A disconnected, unfocused, or context-blocked device produces no gameplay action. |
| Bad | `input.gamepad.look.bad_value` (proposed) | Non-finite value, wrong sign, deadzone leakage, or output outside the declared mapping is observed. |
| Accuracy | Stick response | At rest output is zero; at full deflection output reaches the configured maximum; points between them match the configured response curve within tolerance. |
| Accuracy | Look tuning | Sensitivity `1.0` is the profile baseline; `1.1`, `1.5`, `99.0`, and negative values are preserved as multipliers, with negative values reversing that axis. |
| Accuracy | Action edges | One press creates one press edge; a held button does not repeat a press-only action unless repeat is explicitly configured. |

Event rates are change-edge or bounded sampled aggregates, never one record per
render frame. Proposed event names must be added to the canonical event catalog
before implementation.

### Current facts and existing owners

- `InputRouter` in `src/input/input-router.h/.cpp` is the shared normalized
  input owner. `docs/architecture/accessibility/accessibility.md` already
  requires device adapters to feed one action/context model.
- `GamepadInput` in `src/input/gamepad-input.h/.cpp` polls the gamepad, loads
  `config/input/gamepad.json`, handles device mappings, and exposes named
  bindings. Its current actions are vehicle-focused (`steer`, `pitch`,
  `throttle`, `brake`, `jump`, `boost`, `powerslide`, `ballcam`, and related
  actions); a shooter profile is not established by this fact alone.
- `config/input/binds.json` owns keyboard/mouse named-action bindings.
- `config/input/gamecontrollerdb.txt` owns hardware mapping data.
- `src/input/input-commands.cpp` coordinates input polling and focus.
- Existing `input.normalized` is the common journal event. The proposed events
  above do not exist until an implementation adds them and updates the event
  catalog.

Reuse these owners. Do not add a parallel shooter poller or let gameplay code
read raw platform axes directly. The existing controller config can remain
vehicle-specific until a reviewed schema migration gives it explicit
per-profile ownership.

### R-INPUT-GAMEPAD-SHOOTER-01 — Remappable shooter controller profile

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | shooter gameplay and UI contexts | `docs/specs/input/input-router.md`; `GamepadInput` in `src/input/gamepad-input.cpp`; shared gameplay action owner | - | 2026-12-07 |

Numbers: proposed keys are under `config/input/profiles/shooter_default.json`;
this file and schema do not exist yet. Good events, bad events, and accuracy
indicators are listed in the evidence contract above.
Pending: `issue-22e043046cd0`.

### Default shooter layout (proposed)

| Controller input | Named action | Behavior/context |
|---|---|---|
| Left stick | `move` (2D vector) | Omnidirectional movement; diagonals are normalized so they are not faster than full cardinal movement. |
| Right stick | `look` (2D vector) | Camera look; configured center deadzone produces exactly zero. |
| L2 | `aim` | Held aim/ADS state. |
| R2 | `fire` | Trigger value drives the shared fire action; press/hold semantics come from the weapon/action owner. |
| L1 / R1 | `weapon.previous` / `weapon.next` | One weapon-cycle step per press edge. |
| Cross (X) | `jump` | Existing shared jump action. |
| Square | `dash` | Existing shared dash action. |
| Circle | `down_dash` | Existing shared down-dash action. |
| Triangle | `freeze` | Existing shared freeze action. |
| R3 | `crouch` | Held crouch. |
| D-pad Up | `terminal.toggle` | Opens/closes the terminal in the focused client; terminal context owns input while open. |
| D-pad Left | `menu.pause` | Opens the pause/escape menu; the menu context owns input until dismissed. |
| D-pad Down / Right | Unbound | Available for user binding, emotes, or mode-specific actions. |
| L3 | Unbound | Available for user binding. Double-tap movement-to-dash is not a default. |

The Cross/Square/Circle/Triangle layout keeps jump, dash, down-dash, and freeze
on buttons reachable while both thumbs remain on the sticks. Users may remap
every action. A mode that does not offer an action must report it as unavailable
and must not silently redirect it to a different action.

### Analog normalization and tuning

Each axis or stick binding declares a physical source, semantic action, context,
polarity, deadzone, saturation range, response curve, and sensitivity
multiplier. A paired stick is treated as one vector: apply radial deadzone and
radial saturation before response shaping, preserving direction. A stick inside
its deadzone maps to exactly `(0, 0)`; full deflection maps to unit magnitude.
Triggers use their own calibrated rest and travel range and never share stick
deadzone rules.

Look response is fully profile-editable: horizontal/vertical sensitivity,
aim-down-sights multipliers, response curve and exponent, optional ramp or
acceleration time, and inversion. Multipliers use `1.0` as baseline. Any finite
positive magnitude, including `99.0`, remains a valid user value; a negative
multiplier reverses that axis. Config parsing rejects NaN/infinity. Final camera
angular velocity may be bounded by the camera's declared physical maximum, but
the saved multiplier is not silently rewritten. Default sensitivity is `1.0`
for each axis and ADS multiplier is `1.0`; the preferred curve/ramp defaults
remain open for playtesting.

Movement output is a normalized 2D intent vector, not four digital directions.
`(0,0)` means stationary, cardinal/full-diagonal magnitude is at most `1.0`,
and the named movement action reaches the existing movement owner. Keyboard
WASD, controller sticks, touch, and later devices must converge on that same
action contract.

Example target JSON shape (illustrative draft; schema and keys are not yet
implemented):

```json
{
  "schema_version": 1,
  "profile_id": "shooter_default",
  "device": "gamepad",
  "bindings": {
    "move": { "type": "stick2", "stick": "left", "deadzone": 0.12, "saturation": 1.0 },
    "look": { "type": "stick2", "stick": "right", "deadzone": 0.08, "saturation": 1.0,
      "sensitivity": { "x": 1.0, "y": 1.0 }, "ads_multiplier": { "x": 1.0, "y": 1.0 },
      "curve": "configurable", "curve_exponent": 1.0, "ramp_seconds": 0.0,
      "invert": { "x": false, "y": false } },
    "aim": "pad:trigger:left",
    "fire": "pad:trigger:right",
    "weapon.previous": "pad:button:left_bumper",
    "weapon.next": "pad:button:right_bumper",
    "jump": "pad:button:south",
    "dash": "pad:button:west",
    "down_dash": "pad:button:east",
    "freeze": "pad:button:north",
    "crouch": "pad:button:right_stick",
    "terminal.toggle": "pad:dpad:up",
    "menu.pause": "pad:dpad:left"
  },
  "navigation": { "mode": 1, "cursor_speed": 1.0, "dpad_step": 1.0 }
}
```

The sample uses semantic controller tokens, not device-specific GLFW button
indices. A hardware adapter resolves standard controller mappings into these
tokens. Binding conflicts are surfaced in settings and require an explicit
choice; reserved system actions remain reachable.

### Context and navigation

Input contexts are exclusive owners with explicit priority: terminal/text entry,
modal menu, editor/tool, then gameplay. Opening a higher-priority context
consumes its controls and prevents accidental gameplay actions. Focus loss and
device disconnect clear held actions and stick output; reconnect starts from
neutral and requires a fresh press edge.

Navigation modes are profile-selectable per context:

1. **Focus navigation:** D-pad moves focus between controls; Cross activates;
   Circle goes back. Focus is visibly indicated. Left/right stick behavior is
   configurable and does not activate neighboring controls.
2. **Analog cursor:** the left stick moves a visible cursor; near-zero input
   remains still, and increasing magnitude changes cursor speed linearly until
   at least 90% deflection reaches configured maximum speed. D-pad steps the
   cursor by a separately configured small increment. Selection/activation is
   a separate binding, so moving the cursor cannot click.
3. **Pointing:** future VR controller pointing adapter; unsupported until a VR
   runtime and proof path exist.
4. **Controller text entry:** future on-screen keyboard or chorded/multi-tap
   entry, including terminal/code-editor use. It must support cancel, delete,
   confirm, visible focus, and a discoverable layout. Voice dictation may be an
   additional adapter, with explicit permission and a typed-text review step.

Controller text entry is a long-term design goal, not an established 100 WPM
capability. Measure entry rate and error correction in a dedicated usability
scenario before setting a numeric acceptance target. Chord schemes, old-phone
multi-tap, and speech remain alternatives to compare rather than settled
decisions.

### Open decisions

- **OD-INPUT-PAD-01:** choose default look curve and ramping from visible TDM
  trials that include tracking, fast 180-degree turns, bunny hopping, and ADS.
- **OD-INPUT-PAD-02:** decide whether D-pad Down/Right and L3 receive default
  emote or mode actions, or stay unbound.
- **OD-INPUT-PAD-03:** test whether an optional forward double-tap dash is useful
  and reliable; it must be opt-in, configurable, and must not fire repeatedly
  from small stick movements.
- **OD-INPUT-PAD-04:** select controller text-entry method by measured speed,
  error rate, accessibility, and terminal/code-editor usability.
- **OD-INPUT-PAD-05:** define settings UI, profile storage scope (device,
  account, or local), import/export, reset-to-default, and conflict resolution.

### Failure behavior and performance

Malformed profile values, duplicate exclusive bindings, unknown actions, or
unsupported source tokens produce a clear settings diagnostic and retain the
last valid profile. Device disconnect/focus loss clears held inputs. Device
polling and normalization occur at most once per render frame; gameplay action
edges are consumed once per fixed tick under the existing input timing contract.
Normalization adds no per-frame allocations, locks, filesystem access, or
unbounded logging.

### Acceptance and staged migration

The draft is accepted for implementation when each open decision affecting the
first slice is resolved and the code owners agree. Each implementation phase is
independently measurable:

1. Define and validate backend-neutral action tokens plus per-profile JSON
   schema; prove round-trip loading, invalid-profile fallback, and settings
   persistence.
2. Adapt standard gamepad buttons, triggers, and sticks into normalized tokens;
   prove neutral deadzone, calibrated triggers, disconnect/focus clearing, and
   action-edge behavior.
3. Route the shooter profile through the shared gameplay action owner; visible
   TDM run proves movement, aim, fire, weapon cycling, jump, dash, down-dash,
   freeze, crouch, terminal, and pause controls.
4. Add settings UI for remapping and tuning; visibly prove remap, sensitivity
   multiplier including negative inversion, reset, conflict feedback, and save.
5. Add context-focused menu/terminal navigation, then controller text entry;
   prove context isolation and measure entry rate/error for the selected text
   method.
6. Add touch/mobile, TV remote, and VR adapters to the same action contract and
   extend the per-device compatibility matrix with observed device evidence.

### Regression system: prove the shared contract once, then every adapter

Status: proposed; none of these controller-shooter checks is yet verified or
mandatory in the build gate. Keep this status until an implementation lands,
the named checks run against a pinned build, and the run evidence is reviewed.

Use one versioned, data-driven **input conformance suite** for every adapter.
Each case names the adapter/device, profile version, context, raw sample or
press sequence, expected normalized action/value/edge, expected owner result,
and required evidence. Keyboard, physical gamepad, virtual gamepad, touch,
remote, and future VR samples run the same applicable cases; device-specific
calibration cases remain separate. A new input device adds adapter cases to
this suite instead of creating a second set of gameplay semantics.

| Case family | Required examples | Invariant |
|---|---|---|
| Neutral and deadzone | centered stick; noise below deadzone; exact deadzone boundary | output is zero at rest and never produces unintended movement/look |
| Range and shape | cardinal half travel; full travel; diagonal; deadzone-to-saturation sweep | output follows the configured mapping; movement magnitude never exceeds 1 |
| Sign and tuning | positive multiplier; negative multiplier; 1.0, 1.1, 1.5, 99.0; ADS multiplier on/off | config value is retained and produces the specified axis direction and scale |
| Buttons and triggers | press, hold, release, quick re-press; trigger rest, partial, full travel | edges occur once; held state and trigger value have defined semantics |
| Focus and lifetime | focus lost while held; unplug while held; reconnect while still physically held | gameplay state clears and reconnect does not create a phantom press |
| Context routing | gameplay, pause menu, terminal, text entry, editor | only the active context's owner receives the action; no gameplay leakage |
| Remapping and errors | remap, duplicate exclusive bind, unknown token, malformed/non-finite value | effective mapping is visible; invalid profile is rejected without losing last valid settings |
| Timing and replay | repeated samples on different render rates; fixed-tick playback | action edge is consumed once; simulation result does not depend on render sampling rate |

For radial stick normalization with deadzone `d` and saturation `s`, the
reference behavior is: compute radius `r`; produce zero when `r <= d`; otherwise
remap magnitude as `clamp((r-d)/(s-d), 0, 1)`, apply the selected response
curve, and preserve the original direction. Reject invalid bounds such as
`s <= d`. The implementation may change, but every adapter must match this
observable mapping within the configured numerical tolerance.

The suite is layered so a pass states exactly what it proves:

1. **Profile/schema checks** validate defaults, all supported tokens, remapping,
   serialization round trips, invalid-value rejection, and last-valid-profile
   fallback. They prove configuration handling only.
2. **Pure normalization checks** test the reference vectors and response math
   without hardware. These are allowed as isolated component tests; they do not
   prove visible gameplay.
3. **Adapter conformance checks** feed standardized samples through each real
   adapter and compare normalized actions. Use the existing virtual-gamepad
   capability where it applies, but first extend it to represent the shooter
   action schema; the current `gamepad_virtual` command and
   `GamepadInput::setVirtualState` are vehicle-shaped and are not controller
   shooter proof.
4. **Visible integration proof** uses the root dev-loop with a pinned EXE and
   generation, opens TDM, exercises the controller, and checks the client and
   server `events.jsonl` journals. Where automated scenario injection can drive
   the shared normalized action owner, use it for repeatability; still do a
   visible real-controller pass for OS mapping, feel, menus, and focus behavior.
   Scenario playback or a unit test alone cannot claim controller usability.
5. **Cross-mode/device expansion** runs the shared conformance suite for each
   supported adapter and a small visible smoke scenario for each mode that
   changes action meaning or ownership. A mode that lacks an action must report
   it unavailable; it must not be treated as a failed binding or redirected.

### Mandatory regression routing

Every input change MUST declare its affected contract areas in the change/issue
record. The regression runner selects required cases from these areas:

| Changed area | Minimum required regression set |
|---|---|
| Binding/profile JSON or loader | Profile/schema checks; default-profile snapshot; invalid-profile fallback |
| Stick math, deadzone, curve, ramp, inversion, sensitivity | All pure normalization vectors; adapter conformance; visible look/movement integration |
| Device polling, mapping database, triggers, focus/disconnect | Adapter conformance; focus/lifetime cases; visible physical-controller pass |
| Named action or action owner | Source-parity conformance; affected gameplay action cases; visible mode scenario |
| Menu, console, text-entry context or focus | Context-routing cases; controller-only navigation scenario; visible menu/terminal pass |
| Shared input frame, tick sampling, or replay | Timing/replay cases; fixed-tick integration scenario; compare accepted actions by tick |

Before accepting future changes, the owner MUST consult this table, the
existing issue and regression history, and the input/action consumer inventory.
Run `python devscripts/check-control-coverage.py` and
`python devscripts/check-reference-coverage.py` when bindings, action names, or
their consumers change. Each binding must resolve to one intended consumer and
proof; a dead binding or an undocumented second owner fails review. Regressions
become permanent cases in the shared conformance data and link back to the
issue/run that discovered them. Do not clone the same test into per-device
implementations.

The first visible TDM proof records, for each action: configured physical
binding, normalized action and value, context, client tick, whether the shared
owner accepted it, and the resulting visible/server-authoritative state. The
proof is pinned to executable hash/build ID, game-DLL generation, controller
model/connection type, profile version, mode/map, run ID, and exact journal
paths. A pass requires the expected good events, zero related bad events, and
human-visible confirmation of aiming, firing, movement, and menu behavior.

### Regression artifact and status ledger

The implementation issue owns one machine-readable conformance suite and one
results record per pinned run. Proposed layout:

```text
config/input/tests/controller-conformance.json
logs/<date>/<run-id>/input-proof.json
```

The suite contains versioned case IDs and expected values, not a second source
of bindings. The run record includes pass/fail, actual values, tolerance,
adapter/device/profile, build/generation, run/journal identity, and whether the
run was virtual or physical. Keep separate states: `proposed`, `implemented`,
`component_verified`, `adapter_verified`, `runtime_proven`, and `human_reviewed`.
Never promote a proposed or component-only case to runtime-proven. A changed
input owner or profile invalidates proof for affected cases until rerun.

### Decision log

#### 2026-12-07 — Draft a remappable shooter controller profile

Decision: use one backend-neutral action layer and propose the user's
left-stick movement, right-stick look, shoulder aim/fire and weapon cycle,
face-button jump/dash/down-dash/freeze, R3 crouch, D-pad Up terminal, and D-pad
Left pause layout as the default profile. Keep uncertain dash-on-double-tap,
look ramping, unused D-pad assignments, and controller typing as explicit open
decisions. Preserve sensitivity values as signed multipliers with baseline
`1.0`.

Rationale: this keeps both thumbs available for movement/look and leaves every
action editable, while separating normalized device input from mode-specific
action ownership. The current code has a vehicle-focused poller and shared
router but no verified shooter layout or controller text-entry flow.

Evidence/context: user request 2026-12-07; existing issue
`issue-22e043046cd0`; current owners inspected in `src/input/gamepad-input.cpp`,
`src/input/input-router.cpp`, `config/input/gamepad.json`, and
`config/input/binds.json`. Runtime behavior is unverified.
Agreed by: admin (requested direction); controller-input-spec (draft synthesis).

## Latency

The frame path performs no allocations, locks, filesystem work, or extra thread
hops. Input sampling is measured separately and should remain near 0 ms. A
frame budget target is not satisfied by hiding work in a queue.

## Logging

All router events use existing `StructuredLogger` categories. AI/contributors
enable them in `config/debuglogger.json`; do not create a parallel log file.
See the Logging Catalog in `docs/specs/debug-logging/debug-logging.md`.


## Pointer lock and L behavior

- L toggles gameplay pointer lock, matching the established behavior.
- Lock uses the router/Win32 window owner, not the game DLL's static GLFW.
- Locked: cursor is clipped to the game window, hidden, and recentered for
  unlimited look.
- Unlocked: clipping and hiding are removed, and `firstMouse` is reset once.
- The router is the only look owner. Do not apply host callback deltas and Win32
  deltas in the same frame.
- The resident cursor callback feeds `GameInputKind::Cursor` events into the
  router. After the first host cursor event, the Win32 absolute-position
  fallback is disabled for the process.
- Look deltas are applied only while pointer lock is on.
- Pointer-lock and focus transitions reset the cursor baseline, so no delta is
  carried across a warp, lock change, or alt-tab.

## Decision log — PC VR input extension

### 2026-12-25 — Reuse the shared input owner for PC VR

Decision: head pose drives the stereo view, each hand has independent pose
and bindable controls, and the existing InputRouter and binding owners remain
authoritative. The PC VR presentation contract is drafted in
`docs/specs/vr/pc-vr-openxr.md` under R-VR-PC-01.

Rationale: one input owner preserves context routing and settings across
desktop and VR. OpenXR session and stereo presentation need a separate
presentation owner. Event names and thresholds remain subject to review.

Context: `ctx-94ff280c9e0d`, `issue-c5d14c0342a9`,
`issue-22e043046cd0`.
