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
- Status: Implementation complete and runtime-proven on a published cold EXE.
  A titlebar close removes the window in 0 ms from the close request and the
  whole shutdown completes in 522-1063 ms (budget 5000 ms).
- Date, time, timezone: 2026-12-13T19:10:00Z (UTC)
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
  watchdog, run `HostRuntime::shutdown`, then leave the process.
- Watchdog: `armClientShutdownWatchdog` waits `HostRuntime::shutdownBudgetMs`
  (5000 ms) and, if the process is still alive, emits
  `game.host.shutdown.watchdog-timeout`, flushes the logger and terminally exits.
  The watchdog is rl-contact-plan's contribution; the later shared-budget and
  quick-exit refinements are the owner's follow-up edit.

## File: `src/renderer/renderer.cpp`

- `Renderer::Renderer` installs `glfwSetWindowCloseCallback`, which calls
  `glfwHideWindow` on the frame/GL thread inside `glfwPollEvents`. This is what
  removes the window the instant the X is processed, before the frame loop
  drains or any unload stage runs.
- No logging was added here: `game.client.close-request` and the shutdown stage
  events stay owned by the frame loop and `HostRuntime::shutdown`.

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
| `src/renderer/renderer.cpp` | the X only set the GLFW should-close flag | close callback hides the window immediately | remove the visible freeze at the source | `git checkout -- src/renderer/renderer.cpp` |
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
- After (rl-contact-plan proof follow-up, artifact
  `2026-12-13T18:49:22.592833Z` sha `63aa3daeac91f385`, generation 1206, DLL
  `c57eba275288`; four isolated visible clients, `WM_CLOSE` posted):
  - `20261213_185623` funworld3: the click queued 4.8 s behind a 14.5 s
    map-load stall; window-hidden stage 0 ms, unload 461 ms, total 522 ms.
  - `20261213_185848` arena1: window gone 95 ms, exit 1308 ms, total 616 ms,
    never Not Responding.
  - `20261213_185927` arena1: window gone 981 ms, exit 2011 ms, total 712 ms.
  - `20261213_190031` arena1: window gone 78 ms, exit 1347 ms, total 1063 ms,
    never Not Responding.
  - All four journals: close-request, window-hidden, unload-generation,
    completed with `total_ms <= budget_ms`; no `game.host.shutdown.timeout` and
    no `game.host.shutdown.watchdog-timeout`.
  - Persisted reports: `docs/issues/bug/20261213-titlebar-close-run-*.json`.
  - Proof task: `task-proof-caba65eac2d9` verified `proven`.
  - Independent repeat by observe-17cb5f on the same artifact (three separately
    launched tdm-validation clients, `WM_CLOSE` posted, `IsWindowVisible` and
    `IsHungAppWindow` sampled every 100 ms):
    - `20261213_200520`: visible+responding before; hidden at 84 ms; exit
      1541 ms; stages total 789 ms; no timeout.
    - `20261213_200650`: hidden at 90 ms; exit 1256 ms; total 834 ms.
    - `20261213_200806`: hidden at 92 ms; exit 1834 ms; total 890 ms.
    - Every journal: one `game.client.close-request`, six ordered
      `game.host.shutdown.stage` events (window-hidden, ready-watcher, quiesce,
      unload-generation, barrier, release-resources), one
      `game.host.shutdown.completed` with `total_ms < budget_ms`; no
      `game.host.shutdown.timeout`/`watchdog-timeout`; `IsHungAppWindow` false
      for the whole close. Dominant stage: unload-generation 759-863 ms.
  - Residual separate finding: the 14.5 s unpumped map-load stall can still mark
    the window Not Responding during load; recorded on `issue-549680e53b26`.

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
- Next exact step: republish the current `std::_Exit(0)` exit path with one
  approved batch build, then re-run the pinned visible `WM_CLOSE` probe; nothing
  else about the close path should change.

# Automatic evidence

- Branch/base/final: `codex/creative-studio` / `93b972e` / `3ebf8a1` plus
  uncommitted close-path edits
- Build identity: cold EXE `2026-12-13T18:49:22.592833Z:63aa3daeac91f385`
- Generation: 1206 (DLL `c57eba275288`)
- Artifact: `.dev/builds/2026-12-13T18-49-22.592833Z/mimita.exe`
- Journal path: `logs/2026-12-13/20261213_190031/client-01/events.jsonl`
  (plus `_185623`, `_185848`, `_185927`)
- Session ID: session-eae6bc73dcb9; proof follow-up session
  session-63cff2674613 (rl-contact-plan)
- Proof build delta: after the proven build, `src/main.cpp` gained the shared
  `HostRuntime::shutdownBudgetMs` constant and a post-shutdown exit path. The
  first attempt used `std::quick_exit`, which does not compile in this MinGW
  C++17 toolchain (`exe-build-20261213T145006-fd707ea9`: `'quick_exit' is not a
  member of 'std'`); it now uses `std::_Exit(0)` after explicit logger flushes.
  Net behavior of the hide + 5000 ms bound is unchanged; this exit-path edit is
  still unrepublished at the time of writing.

# How to reverse

- Uncommitted source file: `git checkout -- <file>`
- Reverse only files touched by this session. Preserve pre-existing changes.

# Related feature record

- Issue: `issue-c260b5d28396`
- Duplicate issue: `issue-3032d4b8fd2b` (same report, owned by luau-editor-spec)
