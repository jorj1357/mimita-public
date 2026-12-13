# Resident window and input capability

Date: 2026-11-15

## Rule

The hot game DLL must not call the DLL-local GLFW with a resident window pointer,
and must not use `glfwGetCurrentContext()` as a proxy for window ownership. The
resident host owns the window, its GLFW state, cursor mode, and clipboard.

### R-WINDOW-CLOSE-01 — titlebar X closes the window immediately

A titlebar close (`glfwWindowShouldClose` via the resident render device, or the
in-game quit action that sets it) must remove the visible window from the
desktop before the synchronous unload begins, and the whole close must finish
within a 5000 ms budget from close request to process exit. The close path must
emit, in order, `game.client.close-request`, one
`game.host.shutdown.stage` per teardown stage with `stage_ms` and `total_ms`,
and `game.host.shutdown.completed` with `total_ms` and `budget_ms`. A
`game.host.shutdown.timeout` event means the budget was exceeded and is a
regression. If the synchronous teardown still exceeds the same 5000 ms budget,
the client watchdog records `game.host.shutdown.watchdog-timeout` and terminates
the process; that is a last resort, not a normal path, because the visible window
has already been removed. The window must never be left visible and unresponsive
("Not Responding").

Good events: close-request, ordered stage events, shutdown-completed with
`total_ms <= budget_ms`, window removed before `unload-generation`.

Bad events: no close-request after the X, a visible window while stages run,
any stage total over budget without a timeout event, or a shutdown-timeout
event.

Ownership inside the rule:

- `src/renderer/renderer.cpp` (resident) hides the window in the GLFW
  close callback, on the frame/GL thread, before the loop drains.
- `src/host/host-runtime.cpp` (resident) hides again as an idempotent safety
  net, then emits the ordered stage evidence.
- `src/main.cpp` (bootstrap) owns the hard deadline: a detached watchdog
  records `game.host.shutdown.watchdog-timeout` and calls
  `TerminateProcess` if the synchronous cleanup has not finished in 5000 ms.
  This is the only forced-exit owner; the game DLL must not hard-exit its own
  process from a generation-owned worker.

## Boundary

`HostCapabilityId::Window` (`WindowCapabilityV1`) provides:

- window size and framebuffer size;
- window position;
- cursor position and cursor positioning;
- focus;
- cursor mode (`0` normal, `1` hidden, `2` disabled);
- focused and iconified state;
- mouse-button and key state;
- bounded clipboard copy in and out.

The game uses `game/window-bridge-module` and falls back to `InputRouter` for
cursor/mouse/key state when the host capability is unavailable. No GLFWwindow
crosses into the bridge as a required argument.

## Cursor ownership

Mouse look has exactly one owner: the resident cursor callback feeds
`GameInputKind::Cursor` events into `InputRouter`, and the router applies deltas
only while pointer lock is active. The Win32 absolute-position fallback is used
only until the first host cursor event, and then permanently disabled for that
process. Camera look is intentionally unavailable while pointer lock is off.

This prevents the cursor-inside-window double-application/jitter caused by the
resident GLFW callback and the Win32 fallback both owning yaw/pitch.

Implementation path: `HostRuntime::installInputCallbacks` installs
`inputCursorCallback`; it enqueues `GameInputKind::Cursor` with the latest
position (consecutive cursor events coalesce); `handleGameInputEvent` calls
`InputRouter::ingestCursor`. The resident renderer's direct camera callback is
replaced in the hot client by this callback. The Win32 fallback remains only for
processes that never receive host cursor events.

## Known exceptions

The static gate allows three documented exceptions:

- `src/game/game-cli.cpp`: a hidden replay-export FBO self-test creates its own
  GLFW context. It is not the live game window path.
- `src/replay/replay-export-subprocess.cpp`: replay export owns a separate
  hidden capture window/context. Migrating it to a host export capability is
  deferred; the tradeoff is an isolated, explicit process-owned context rather
  than a live-window bypass.
- `src/physics/movement/actor-triangle-spike.cpp`: a legacy diagnostic probe.
  It is not gameplay/UI and is scheduled for removal or conversion to
  `gRenderer`.

These exceptions must remain explicit in `config/game-static-gate.json`; do not
widen the gate with a blanket GLFW allowance.

## Callers

GUI, GUI editor, map editor, avatar editor, chat text input, notifications, music
widget, pause/menu diagnostics, and engine cursor/focus checks use the bridge.

## Decision log

### 2026-12-13 — Hide the resident window at close request, then bounded teardown

Decision: `HostRuntime::shutdown()` hides the resident window
(`glfwHideWindow`, one `glfwPollEvents`) before `stopReadyWatcher`, quiesce,
generation unload, barrier shutdown, adapter/resource release, then emits
`game.host.shutdown.completed` and a `game.host.shutdown.timeout` when the
5000 ms budget is exceeded. `src/main.cpp` emits `game.client.close-request`
when its whole-game frame loop observes `gameShouldClose`.
Rationale: a measured pinned client (run `20261213_174159`, EXE
`2026-12-10T19:09-50.806543Z`, game generation 1206) stopped answering
`WM_NULL` 314 ms after `WM_CLOSE` and exited after 1584 ms. The window was
visible and unpumped during the entire synchronous unload, which is exactly
the state Windows paints as "Not Responding" when teardown is slower than
5 s. Hiding first removes the visible freeze without skipping worker joins or
module-unload safety; the stage events make the slowest stage measurable.
Rejected alternatives: destroying the window before unload (the remaining
teardown still needs the GL context); detaching or terminating worker threads
(unsafe for the host/game DLL lifetime and hides the real cause); pumping
events between unload stages (callbacks can re-enter the generation being
unloaded).

### 2026-12-09 — Resident shutdown releases the desktop clip without a game symbol

Decision: `Renderer::shutdown` (resident, `src/renderer/renderer.cpp`) releases
the desktop cursor clip through `mimita::host::releaseResidentCursorClip()`
(resident host layer, `src/host/host-window-registry.cpp`, which calls Win32
`ClipCursor(nullptr)`). It must not call the game-owned pointer-lock setter in
`src/input/input-router.cpp`. The game-owned lock-state reset
(`gPointerLockWanted`, pending look, `firstMouse` baseline) stays with
`InputRouter::setPointerLock(false)` on the game tick path
(`src/engine/whole-game-entry.cpp` when the engine stops running), which runs
before resident shutdown in the normal flow; the resident clip release is an
idempotent safety net for window destruction.
Rationale: `config/source-owners.json` assigns `renderer.cpp` to `resident`
and `input-router.cpp` to `game` (default rule), so a resident reference to
the game symbol makes the cold EXE target fail to link (undefined reference,
`issue-79cacd8c85d9`, context `ctx-438a17198296`). Rejected alternatives:
deleting the shutdown call entirely (could leave the desktop cursor clipped
to a destroyed window if the game tick never ran) and moving
`input-router.cpp` to resident ownership (would drag the whole hot input
owner into the resident set and defeat the hot-reload split).
Falsifiable check: cold/batch dev-loop target links with no undefined
game-owned symbol from `renderer.cpp`, and a shutdown run leaves the cursor
unlocked (no clip trap after window close).

### 2026-12-13 — Titlebar X hides first; the resident bootstrap owns the hard deadline

Decision: `R-WINDOW-CLOSE-01`. `Renderer` installs a
`glfwSetWindowCloseCallback` that calls `glfwHideWindow` on the frame/GL thread
so the X removes the window immediately; `HostRuntime::shutdown` hides again as
a safety net and emits `game.client.close-request`,
`game.host.shutdown.stage` and `game.host.shutdown.completed/timeout`;
`src/main.cpp` arms a 5000 ms watchdog that logs
`game.host.shutdown.watchdog-timeout` and calls `TerminateProcess` if the
synchronous teardown (DLL unload joins audio, file-watch, rebuild and
agent-command workers) has not returned.
Rationale: the reported symptom is a visible window that Windows marks Not
Responding after the user asked it to close. Hiding is the only step that must
happen before the joins; the budget turns any stuck join into a bounded exit
instead of a freeze. The deadline must be enforced by the resident bootstrap
process owner because it survives the DLL it is about to unload.
Rejected alternatives: leaving the window visible and joining workers first
(the reported freeze); destroying the GL context/window before unload (teardown
still touches GL and the cursor clip); detaching or force-terminating from the
game DLL or a generation-owned thread (`std::_Exit` can execute after
`loader_.unloadActive` unmaps that module, and it would skip the resident
cursor-clip release); two independent hard-exit watchdogs (the earlier one
silently decides the exit path and hides the measured cause).
Falsifiable check: on a pinned visible client, `WM_CLOSE` (what the titlebar X
sends) makes the window disappear within one frame; the journal contains
`game.client.close-request`, ordered stages and `game.host.shutdown.completed`
with `total_ms <= budget_ms`; `game.host.shutdown.watchdog-timeout` is absent
and the process is gone within 5000 ms.

## Acceptance

- `rg "glfwGetCurrentContext|glfwGetCursorPos|glfwGetWindowSize|..."
  src/gui src/mapeditor src/audio src/notifications src/avatar` returns only
  intentional resident-owner calls, not hot UI/editor calls.
- Clipboard paste/copy works through the bridge.
- Cursor mode, focus, iconified, window size, and cursor position change through
  the host capability in the live hot client.
- R-WINDOW-CLOSE-01: pressing the titlebar X removes the visible window before
  the unload stages run and the process exits within 5000 ms; the journal has
  close-request, ordered stage events, and shutdown-completed with no
  shutdown-timeout and no shutdown.watchdog-timeout.
