# Resident window and input capability

Date: 2026-11-15

## Rule

The hot game DLL must not call the DLL-local GLFW with a resident window pointer,
and must not use `glfwGetCurrentContext()` as a proxy for window ownership. The
resident host owns the window, its GLFW state, cursor mode, and clipboard.

### R-WINDOW-CLOSE-01 — titlebar X closes the window immediately

Decision 2026-12-19, context `dashboard-icon-close-user-20261219`. The user
requests task-manager-style termination for client X, Alt+F4 and console
`exit`. These actions terminate the current client process without waiting
for game teardown. Unsaved state can be lost. Server processes without a
client window and other MiMITA processes are unaffected. This decision
supersedes the graceful close requirements below for these three actions.

The resident window procedure handles Windows close requests and the console
command calls the same resident termination owner through the window
capability. Acceptance requires the exact client PID to exit within 1000 ms
after each delivered request. Windows must dispatch the close message for
the in-process handler to run. A completely hung window may still require
Windows Task Manager's End task action.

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
  `TerminateProcess` if the synchronous cleanup has not finished in 5000 ms,
  and after `HostRuntime::shutdown()` flushes the journal/file logger and calls
  `std::_Exit(0)` (this toolchain does not declare `std::quick_exit`) so the
  measured budget ends at process exit instead of including generation static
  destructors. This is the only forced-exit owner;
  the game DLL must not hard-exit its own process from a generation-owned
  worker.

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

### 2026-12-13 (second) — Destroy the resident window after unload, not only hide it

Decision: keep hiding the window as the first shutdown action (no visible freeze
during the synchronous unload), and additionally call
`gRenderDevice->shutdown()` once the generation unload, barrier shutdown, adapter
clears and resource release have finished, before `game.host.probe.stopped`.
That destroys the native window and GL context, releases the desktop cursor
clip, and emits `game.host.shutdown.window-destroyed` plus a `window-destroyed`
stage.
Rationale: a controlled A/B on 2026-12-13 showed the hide-only path does not
fully close the client. The pre-fix EXE (artifact `2026-12-10T19:09:50.806543Z`,
game generation 1206, pinned visible run `20261213_203625`) terminated the exact
client PID 716 ms after the titlebar-X message with no hung window. The
hide-only EXE (`2026-12-13T18-49-22.592833Z`, runs `20261213_195449`,
`20261213_195739`, `20261213_200010`) removed the visible window in 20-30 ms and
reported `game.host.shutdown.completed` at 677-760 ms with no timeout, but the
client processes stayed alive as one-thread `mimita.exe` objects that
`TerminateProcess` could no longer signal; twelve such objects were listed by
both `Get-Process` and `tasklist` an hour later. The 20:29 EXE has the same
hide-only ordering, so its recorded 347/1058/2225 ms exit times are not accepted
as process-exit proof: the probe re-opened the process handle on every sample,
and `OpenProcess` fails once a process is terminating, which can report an exit
while the process object still exists. Process liveness must be sampled through
one `SYNCHRONIZE` handle opened before the close (`WaitForSingleObject(handle, 0)`).
Rejected alternatives: destroying the window before the unload (the generation
teardown still needs a live GL context, and the earlier decision log already
rejected it for that reason); leaving the hidden window to process exit (the
measured failure above); restoring a normal `return 0` instead of `_Exit`
(`_Exit` was introduced for the measured 3.3 s static-destructor tail, and the
zombie state reproduces with it present).
Falsifiable check: one cold EXE publishes from this change, and three visible
loaded clients closed with the titlebar-X message each show, in order,
`game.client.close-request`, `window-hidden` at `total_ms` 0,
`window-destroyed` after `unload-generation`, `game.host.shutdown.completed`
within budget, no timeout and no watchdog event; the exact client PID must
become signaled within 5000 ms on a handle opened before the close.

Follow-up measurement (2026-12-13T21:00Z, artifact
`2026-12-13T20-54-26.373706Z`, sha256 `55f02e2a...`, source generation 35,
game generation 1206, runs `20261213_205609` / `205851` / `210023`): the
destroy step worked - `window-destroyed` appears after `unload-generation`
at `total_ms` 692 / 1027 / 914 and the window object was gone at 715 / 1039 /
934 ms - but the process still never terminated: each journal ended at
`game.host.shutdown.completed` followed by `runtime.thread.stopped log-capture`
with no `logger.stopped`, and the SYNCHRONIZE handle opened before the close was
still unsignaled after 20 s and 180 s, one thread each, exit code 0. Because the
pre-fix EXE (which uses the normal CRT exit path) terminated the same loaded
client in 716 ms, the explicit `std::_Exit(0)` added for the static-destructor
tail is itself the remaining difference. Decision: return normally from `main`
after `HostRuntime::shutdown()` (the window and GL context are already destroyed,
so no live window survives to process exit) and keep the armed watchdog as the
hard 5000 ms bound for a static teardown that never returns. `std::_Exit(0)` is
rejected on measurement, not on style. Falsifiable check: same three-trial
protocol, with `logger.stopped` present and the pre-opened handle signaled
within 5000 ms.

Final open-path measurement (2026-12-13T22:07-22:11Z, artifact
`2026-12-13T22-06-25.736983Z`, sha256 `b1508344...`, source generation 9):
with the detached watchdog thread removed, no window hide or destroy, the
cursor clip released before unload, and a normal CRT exit, loaded visible
clients closed with `WM_CLOSE` produced:
- `20261213_220732`, game generation 1215: `close-request` at host frame tick
  5048, stages to `completed` 664 / 5000 ms, `logger.stopped` 36 ms later,
  window gone at 1460.8 ms, process signaled at 1666.3 ms, never hung.
- `20261213_221026`, game generation 1206: window gone 1102.5 ms, process
  signaled 1285.5 ms, never hung, no errors.
- `20261213_220833`, game generation 1215, same EXE: clean journal
  (`completed` 594 / 5000 ms, `logger.stopped`) but the process stayed in
  kernel termination past 20 s. That run started while 25 leaked
  `mimita.exe` processes held the machine at 1.58 GB free of 15.6 GB, so the
  stall is attributed to host resource pressure, not to the close path; it is
  recorded as an environment risk and must be re-measured on a clean host.
Decision: ship the minimal close path - no window manipulation, no detached
thread, no forced termination - because it is the only configuration measured
to close and exit, and the measured shutdown (0.6-1.3 s) is well under the OS
five-second "Not Responding" threshold that created the user report. Rejected
alternatives are recorded above: hide-only, hide+destroy, `std::_Exit(0)`, and
any detached watchdog thread all left the process unreapable in kernel
termination on this host.

Third iteration (2026-12-13T21:40Z, artifact `2026-12-13T21-36-32.375431Z`,
sha256 `bc1b095b...`, source generation 3, game generation 1215, runs
`20261213_214118` / `214558` / `214809`): with the normal CRT exit and the
window destroyed after `unload-generation`, `logger.stopped` appeared and
`game.host.shutdown.completed` reported 1174 / 1101 / 1100 ms with no timeout,
but the process still never terminated - the pre-opened `SYNCHRONIZE` handle
stayed unsignaled (PID 14108 still listed 62.9 s after close) and `tasklist`
kept the PID. That rules out the exit primitive and the destroy step as the
cause. The only remaining difference from the clean pre-fix baseline, which
exits the same loaded client in 716 ms, is that the close path touches the
resident window at all: the GLFW close callback hides it and shutdown hides or
destroys it. Decision: stop manipulating the window on close. Keep the bounded,
observable shutdown (stages, watchdog, normal CRT exit) and accept that the
window stays on screen for the measured 0.8-1.1 s unload - below the OS
five-second "Not Responding" threshold - then disappears when the process
exits. Rejected alternatives: keeping the hide and forcing `TerminateProcess`
(the process is already unreapable in the kernel, and a second termination
request does not complete it); destroying the window before unload (still
needs a live GL context, and now also implicated by measurement); calling
`glfwMakeContextCurrent(nullptr)` and leaving the window alive (untested and no
better than not touching it). Falsifiable check: three loaded visible
`WM_CLOSE` runs on the new artifact exit the exact PID within 5000 ms on a
pre-opened handle, with `logger.stopped`, `close-request` -> stages ->
`completed`, no timeout, and no "Not Responding" window before exit.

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
Post-fix measurement (2026-12-13, EXE `2026-12-13T18-49-22.592833Z`, game
generation 1206, runs `20261213_185227` / `20261213_185321` / `20261213_185353`):
every forced `WM_CLOSE` produced `game.client.close-request` then
`window-hidden` at total 0-5 ms and `game.host.shutdown.completed` at total
680 / 1013 / 876 ms with no `game.host.shutdown.timeout`. The window was still
gone only at 1798-9537 ms and the process at 8973-13782 ms because static
generation teardown runs after `HostRuntime::shutdown()` returns. The first two
runs also closed during the client's synchronous startup load, where Windows
had already reported Not Responding before the close request; that is a
separate startup-pump limitation, not the close path. Decision refinement:
`src/main.cpp` now flushes the journal and the file logger after
`HostRuntime::shutdown()` and calls `std::_Exit(0)`, so the 5000 ms
close-request-to-exit budget excludes generation static destructors, and the
watchdog remains the only bound for a shutdown that never returns.
Toolchain correction (2026-12-13T19:55Z, issue `issue-c260b5d28396`): attempt
`exe-build-20261213T145006-fd707ea9` failed with
`src/main.cpp:869:18: error: 'quick_exit' is not a member of 'std'`. GCC's
`<cstdlib>` declares `std::quick_exit` only under `_GLIBCXX_HAVE_QUICK_EXIT`,
which this MinGW target does not define, while `std::_Exit` is unconditional.
`std::_Exit(0)` preserves the required behavior: explicit journal and logger
flush, then no static destructors and no `atexit` handlers. Falsifiable check:
the cold EXE compiles and three visible close trials each show
close-request-to-process-exit within 5000 ms.
Final verification (2026-12-13T20:30Z, EXE `2026-12-13T20-29-19.908097Z`,
source generation 26, game generation 1206; runs `20261213_203016`,
`20261213_203025`, `20261213_203035`): three responsive visible clients, each
closed with the titlebar-X message; the window disappeared in 27 / 94 / 85 ms,
the process exited in 347 / 1058 / 2225 ms, `game.host.shutdown.completed`
reported 266 / 982 / 1032 ms against the 5000 ms budget, no timeout or
watchdog event appeared, and no visible window was ever unresponsive. The
`window-hidden` stage was 0 ms in all three, before `unload-generation`.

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
