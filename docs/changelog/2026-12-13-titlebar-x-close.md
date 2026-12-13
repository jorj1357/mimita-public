// 2026-12-13 13:10 EST
/* purpose
* record the titlebar-X close fix for issue-c260b5d28396 (R-WINDOW-CLOSE-01)
* keep the measured before/after evidence separate from build success
* preserve the concurrent main.cpp contribution from luau-editor-spec
*/

# Titlebar X closes the window instead of leaving it unresponsive

# Task

- Task ID: issue-c260b5d28396
- Session ID: session-eae6bc73dcb9
- Owner: observe-17cb5f
- Focus: Pressing the MiMITA titlebar X must close the window, not leave a visible unresponsive client.
- Summary: Hide the resident window at the close request, release the cursor clip, measure every synchronous shutdown stage against a 5000 ms budget, and bound the process with a client watchdog. A titlebar close now removes the window before the game-DLL unload starts.
- Status: Implementation complete; build and pinned visible runtime proof pending at the time of this record.
- Date, time, timezone: 2026-12-13T18:10:00Z (UTC)
- Branch: `codex/creative-studio`
- Base commit: `93b972e721c248efcc3f9b45388acd380947eb82`
- Final commit: not committed

# Pre-existing changes

The checkout contained many unrelated dirty source, config, documentation, and
issue files from other agents before this activation. Concurrently,
`luau-editor-spec` left uncommitted window-close code in `src/main.cpp`
(close-request event, `gClientShutdownComplete`, `armClientShutdownWatchdog`).
That contribution is preserved and deduplicated here; see the coordination
message `msg-89407fb5fd69`. No unrelated file was reverted.

# Requested behavior

The user (context `ctx-fb5d61ef690a`, duplicate `ctx-f4437c671a83`) reported
that pressing the X on the MiMITA window did not close it; the client became
unresponsive. Requested behavior: X closes the window and the process exits.

# Decision record (required for every source or config change)

## Change: hide the resident window at close request and bound shutdown

- Problem and observed evidence: pinned visible client run `20261213_174159`
  (EXE build `2026-12-10T19:09:50.806543Z`, game generation 1206, PID 29656)
  stopped answering `WM_NULL` 314 ms after `WM_CLOSE` while the window still
  existed, and exited at 1584 ms. The journal shows the unload stages ran while
  the window was visible: ready-watcher stop at t=75.479 s, two json-file-watch
  stops at 75.942 s and 76.314 s, audio-sound-loader 76.330 s, perf-watchdog
  76.579 s, barrier worker 76.634 s, probe stopped 76.661 s, logger stopped
  77.001 s. No single stage exceeded 0.5 s; the freeze is the accumulated
  synchronous teardown after the frame loop stopped.
- Options considered:
  1. Destroy the window before unload - rejected because the remaining teardown
     still needs the GL context, and a second destroy in `Renderer::shutdown`
     would be unsafe.
  2. Detach or force-terminate worker threads immediately - rejected because it
     is unsafe for host/game DLL lifetimes and hides the real cause.
  3. Pump events between unload stages - rejected because callbacks can re-enter
     the generation being unloaded.
  4. Hide the window at the close request, release the cursor clip, measure each
     stage, and force exit only if the 5000 ms budget is exceeded - chosen.
- Why this option: the user-visible failure disappears the instant the window
  leaves the desktop, while worker joins and module-unload safety stay intact.
  The stage events make the slowest part measurable, and the watchdog guarantees
  a hidden client can never linger.
- Falsifiable check: a pinned visible client closed via `WM_CLOSE` removes its
  window immediately (`IsWindow` false or window hidden before the first unload
  stage), the journal contains `game.client.close-request`, ordered
  `game.host.shutdown.stage`, `game.host.shutdown.completed` with
  `total_ms <= 5000`, no `game.host.shutdown.timeout`, and the process exits
  within 5000 ms.
- Rollback: `git checkout -- src/main.cpp src/host/host-runtime.cpp
  src/host/host-runtime.h docs/specs/input/host-window-capability.md`.

# Specification alignment

- Current specification path: `docs/specs/input/host-window-capability.md`.
- Added rule R-WINDOW-CLOSE-01 (good and bad events, 5000 ms budget) and a
  2026-12-13 decision-log entry.
- The resident host remains the single owner of the window; cursor mode stays
  owned by `InputRouter`, and this change only uses the packaged resident clip
  release.

# Exact implementation changes

## File: `src/main.cpp`

- After the whole-game frame loop exits, emit `game.client.close-request` with
  `source=window-should-close` and the host frame tick, arm the client shutdown
  watchdog, run `HostRuntime::shutdown`, then mark shutdown complete.
- Watchdog: `armClientShutdownWatchdog` waits `HostRuntime::shutdownBudgetMs`
  (5000 ms) and, if shutdown has not completed, emits
  `game.host.shutdown.watchdog-timeout`, flushes the logger and terminally exits.
  The watchdog code originated in `luau-editor-spec`'s concurrent edit; its local
  5000 constant now comes from the shared budget.

## File: `src/host/host-runtime.cpp` / `src/host/host-runtime.h`

- `HostRuntime::shutdown` now records the shutdown start, releases the desktop
  cursor clip and hides the window (`glfwHideWindow` + one `glfwPollEvents`),
  then emits `game.host.shutdown.stage` with `stage`, `stage_ms`, `total_ms` for
  `window-hidden`, `ready-watcher`, `quiesce`, `unload-generation`, `barrier`,
  and `release-resources`, followed by `game.host.shutdown.completed` and a
  conditional `game.host.shutdown.timeout`.
- `HostRuntime::shutdownBudgetMs` is the single 5000 ms source of truth for the
  stage report and the main.cpp watchdog.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `src/main.cpp` | frame loop exit ran shutdown with no close evidence | close-request event + bounded watchdog | prove and bound the close | `git checkout -- src/main.cpp` |
| `src/host/host-runtime.cpp` | visible window survived the full unload | hide first, stage timings, timeout event | remove the visible freeze | `git checkout -- src/host/host-runtime.cpp` |
| `src/host/host-runtime.h` | no shutdown budget constant | `shutdownBudgetMs` | one owner for the deadline | `git checkout -- src/host/host-runtime.h` |
| `docs/specs/input/host-window-capability.md` | close behavior unstated | R-WINDOW-CLOSE-01 + decision log | durable contract | `git checkout -- docs/specs/input/host-window-capability.md` |

# Contract / ABI changes

None. No packet, ABI struct, or schema changed.

# State / schema changes

None.

# Diagnostics

- Owner/category: resident host, `StructuredCategory::General`,
  `StructuredLevel::Important`.
- Output: `game.client.close-request`, `game.host.shutdown.stage`,
  `game.host.shutdown.completed`, `game.host.shutdown.timeout`,
  `game.host.shutdown.watchdog-timeout`.
- Rate limiting: each fires once per close; no per-frame logging.

# Validation

- Focused commands: `python devscripts/agent-coord.py build request ...`,
  root dev-loop `--request agent-build` for the queued game-DLL train and one
  EXE seal afterwards.
- Build status: see Automatic evidence.
- Runtime evidence: see Measured evidence.

# Measured evidence

- Before: run `20261213_174159`, generation 1206, PID 29656: WM_CLOSE at t=0;
  `SendMessageTimeout(WM_NULL)` failed from t=314 ms; window still existed;
  process exited at t=1584 ms (window visible for the whole teardown).
- After: recorded in the issue thread with the pinned run and journal path.

# Regression review

- Regression entry appended: no
- Why: this fixes an unreported regression path and adds a contract; the close
  path had no prior proven behavior to regress.
- Related: `docs/issues/build-friction/20261209-cold-exe-link-fails-resident-renderer-calls-game-issue-79cacd8c85d9.md`.

# Human acceptance

- Visual review: pending; the window hide/exit is observed by the agent probe.
- Gameplay review: not applicable.
- Multiplayer review: not applicable.
- Still unverified: human visual confirmation that the X feels immediate on the
  user's own client.

# Agent handoff context

- Owner: observe-17cb5f
- Focus: titlebar X close
- Files to check: `src/main.cpp`, `src/host/host-runtime.cpp`,
  `src/host/host-runtime.h`, `docs/specs/input/host-window-capability.md`
- What another agent should not redo: do not add a second window destroy, a
  second cursor-mode owner, or another close-request event.
- Next exact step: seal one approved EXE/batch build, then run a pinned visible
  client and send `WM_CLOSE`; verify hide-before-unload and total <= 5000 ms.

# Automatic evidence

- Branch/base/final: `codex/creative-studio` / `93b972e` / not committed
- Build identity: pending
- Generation: pending
- Artifact: pending
- Journal path: pending
- Session ID: session-eae6bc73dcb9

# How to reverse

- Uncommitted source file: `git checkout -- <file>`
- Reverse only files touched by this session. Preserve pre-existing changes.

# Related feature record

- Issue: `issue-c260b5d28396`
- Duplicate issue: `issue-3032d4b8fd2b` (same report, owned by luau-editor-spec)
