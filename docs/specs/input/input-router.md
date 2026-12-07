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

## Decision log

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
