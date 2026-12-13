# Task

- Task ID: issue-c260b5d28396
- Session ID: session-05525e86071f (coordination work-session work-642622234498)
- Owner: observe-17cb5f
- Focus: the MiMITA titlebar X must close the window instead of leaving it showing Not Responding
- Summary: Routed and linked the duplicated high-priority user contexts to the canonical issue, reproduced the failure on the pinned artifact, verified the R-WINDOW-CLOSE-01 implementation in the shared tree, identified that the only artifact that can carry the fix is a cold EXE (not a game DLL), drove the Mode 3 cold build route, measured the first post-fix EXE (close path passes, 5 s exit budget failed on the static-teardown tail), added the flush-then-`std::_Exit` exit bound, and proved it with three responsive titlebar-X closes on artifact `2026-12-13T20-29-19.908097Z` (window gone 27/94/85 ms, process exit 347/1058/2225 ms, ordered journal events, no timeout, no Not Responding).
- Status: complete and runtime-proven; issue proof `evidence-ba2a20e7c404`, task proofs `window-close-x-runtime` and `window-close-x-close-request` verified
- Date, time, timezone: 2026-12-13T19:10:00Z, ISO 8601
- Branch: `codex/creative-studio`
- Base commit: `3ebf8a1745a7c9bdfd9872d571c3329c98fe92d8` (includes the earlier resident fix committed by the parallel agent; unrelated dirty work was present)
- Final commit: not committed (`src/main.cpp` only)

# Pre-existing changes

- The shared tree was already dirty with other agents' work when this session started (44+ paths, including `devscripts/dev-loop.py`, `devscripts/game_build_worker.py`, `devscripts/rocketsim_dependency.py`, config, specs, and issue docs).
- The R-WINDOW-CLOSE-01 implementation in `src/renderer/renderer.cpp`, `src/host/host-runtime.cpp`, and `src/host/host-runtime.h` was authored by the parallel `observe-17cb5f` wake session and is now in commit `3ebf8a17`; this session did not claim it as its own edit. This session's only source edit is the `std::_Exit` exit bound in `src/main.cpp`.
- `src/main.cpp` was under no edit lease at the start; this session took `lease-11e57c2fb0f9` and released it after saving.

# Requested behavior

Verbatim: "need to make it so pressing teh X button on mimtia window = closes not just like mimtia not responign can u do that? make a issue or find exisitng issue, then fix the problem like u acn change code nadand stuff like chacnge code like in 1 turn make it so it works and rpove it works and pressing x doesnt make it just not responing it just clsoes the window"

# Decision record

## Change: hide the window at the close request and bound close-request to process exit

- Problem and observed evidence (run/issue link): pre-fix pinned EXE `2026-12-10T19-09-50.806543Z` + game generation 1206, run `20261213_174838`: after a forced `WM_CLOSE` the window stayed visible and unpumped, Windows reported it unresponsive at 5019 ms, and the process exited at 5193 ms; the journal showed the unload stages at 0.9 s and a ~3 s post-logging tail. Run `20261213_174159` showed the same shape at a 1584 ms exit, so scene weight decides whether the 5 s Windows threshold is crossed. First post-fix EXE `2026-12-13T18-49-22.592833Z` (source generation 92), run `20261213_185353`: `window-hidden` stage 0 ms, `shutdown.completed` 876 ms, window gone 1798 ms, but process exit 8973 ms.
- Options considered:
  1. Accept the game-DLL `agent-build` as proof - rejected because `config/source-owners.json` assigns `src/main.cpp` to bootstrap and `src/host/**` and `src/renderer/renderer.cpp` to resident, which `dev-loop.py` `agent-build` never compiles (`queue_game_dll_request`), so no artifact from that route can contain the fix; the attempt also failed in the unrelated RocketSim dependency stage.
  2. Bound the exit by keeping the 5 s watchdog armed through process exit - rejected because the watchdog event means the synchronous cleanup did not return, and firing it on every slow static teardown would misreport a successful close as a stuck shutdown.
  3. Flush the journal and file logger after `HostRuntime::shutdown()` and call `std::_Exit(0)` so generation static destructors are outside the measured close, keeping the watchdog only for a shutdown that never returns - chosen.
- Why this option: the close request, window hide, and all shutdown stages already complete in under 1.1 s; only the unloaded generation's static teardown tail broke the 5 s budget. `std::_Exit` keeps the measured budget honest without weakening the hang guard or reordering shutdown.
- Falsifiable check: on a cold EXE that contains this edit, three responsive titlebar-X closes must each show the window gone well under 1000 ms and the process gone within 5000 ms, with journal order `game.client.close-request` -> ordered `game.host.shutdown.stage` -> `game.host.shutdown.completed` (`total_ms` <= `budget_ms`), no `game.host.shutdown.timeout`, no `game.host.shutdown.watchdog-timeout`, and no sample where a visible window is unresponsive. Any failed assertion rejects the fix.
- Rollback: revert this session's `src/main.cpp` tail to `HostRuntime::shutdown(); return 0;`; the committed resident fix is independent and stays.

# Specification alignment

- Owning rule: `docs/specs/input/host-window-capability.md`, `R-WINDOW-CLOSE-01` ("titlebar X closes the window immediately"), with its 2026-12-13 decision entry updated to record the post-fix measurements and the `_Exit` refinement.
- Requirement: remove the visible window before the unload stages, emit `game.client.close-request`, one `game.host.shutdown.stage` per stage, `game.host.shutdown.completed` within a 5000 ms budget, and never leave a visible unresponsive window.
- Why the change follows the specification: the hide happens on the frame/GL thread in the GLFW close callback and is repeated idempotently in `HostRuntime::shutdown`; the ordered stage events are unchanged; the exit bound is owned by bootstrap (`src/main.cpp`), which the spec names as the only forced-exit owner.

# Exact implementation changes

## File: `src/main.cpp`

- Removed the `std::atomic<bool> gClientShutdownComplete` disarm path so the detached watchdog is not silently cancelled; it now sleeps the full `HostRuntime::shutdownBudgetMs` (5000 ms) and, only if the synchronous shutdown never returns, records `game.host.shutdown.watchdog-timeout`, flushes, and calls `TerminateProcess`.
- After `HostRuntime::shutdown()` the client now calls `StructuredLogger::instance().flushEvents()`, `LogManager::instance().shutdown()`, `std::fflush(nullptr)`, then `std::_Exit(0)` instead of returning through generation static destructors.
- Reason: measured exit tail of 3-8 s after `shutdown.completed` broke the close-request-to-exit budget.
- Why unrelated behavior is preserved: only the user-close path reaches this block; the bootstrap-failure path still calls `shutdown()` and returns 1.

## Files: `docs/specs/input/host-window-capability.md`, `docs/issues/.../issue-c260b5d28396.md`

- Recorded the post-fix measurements, the startup-phase caveat, the `_Exit` decision, and the corrected build route in the decision log and the issue discussion.

# Evidence

## Pre-fix (pinned EXE `2026-12-10T19-09-50.806543Z`, game generation 1206)

| Run | Close request | Window unresponsive at | Process exit | Journal close-stage evidence |
|---|---|---|---|---|
| `20261213_174838` | forced `WM_CLOSE`, responsive before | 5019 ms | 5193 ms | last gameplay 17:48:50.767Z, stage stops to 51.676Z, `logger.stopped` 52.160Z |
| `20261213_174159` | forced close | n/a (under 5 s) | 1584 ms | same shutdown shape |

## Builds

- `game-dll-20261213T175030999030Z-13652b`: failed, `rocketsim_dependency`, 1292.7 s, 92% in the RocketSim/Bullet rebuild, first error `Math.cpp:80:54 M_PI was not declared`; game-DLL only, so it could not carry the resident fix.
- `game-dll-20261213T181532195498Z-ce3c05`: failed, `compile`, 1514.3 s, first error Bullet `libsrc/bullet3-3.24/version:1:1` shadowing `<version>`; the owner fixed the include ordering with `-idirafter` in `game_build_worker.py`.
- Cold EXE `2026-12-13T18-49-22.592833Z` (source generation 92): published; `main.o` 18:42:12Z, `host_host-runtime.o` 18:41:24Z, `renderer_renderer.o` 18:43:01Z, all after the source edits.
- Cold batch `2026-12-13T19:50:06.385Z-4cc5435e:mode3:cold`: failed compiling in 79.4 s on this session's first exit-bound attempt, `src/main.cpp:869:18: error: 'quick_exit' is not a member of 'std'`. No artifact. Corrected the call to `std::_Exit(0)`, which has the same skip-static-destructors behavior and is declared by this toolchain's `<cstdlib>`; no behavior change beyond the symbol.

## Post-fix close path (EXE `2026-12-13T18-49-22.592833Z`, game generation 1206)

| Run | Responsive before close | close-request -> `window-hidden` | `shutdown.completed` | Window gone | Process exit | Result |
|---|---|---|---|---|---|---|
| `20261213_185227` | no (startup load, already Not Responding) | 5 ms | 680 ms | 5961 ms | 11162 ms | invalid proof (startup phase) |
| `20261213_185321` | no (startup load) | 0 ms | 1013 ms | 9537 ms | 13782 ms | invalid proof (startup phase) |
| `20261213_185353` | yes | 0 ms | 876 ms | 1798 ms | 8973 ms | close path passes, exit budget fails |

All three journals contained `game.client.close-request`, ordered `game.host.shutdown.stage` events, and `game.host.shutdown.completed` with no `shutdown.timeout` and no `watchdog-timeout`.

## Final 3x proof (passed)

Artifact `2026-12-13T20-29-19.908097Z`, build id `2026-12-13T20:29:19.908097Z:490d7a9cda45588e1db9e3a52924eee2769aa9ba618ad5ff7f170d83a16fea8a`, source generation 26, game generation 1206. `build/obj-debug/main.o` 20:29:16Z is newer than `src/main.cpp` 19:55:36Z, and cold request `2026-12-13T19:59:19.463Z-346a140a:mode3:cold` succeeded, so the `std::_Exit(0)` tail is in the linked binary. Each trial launched an isolated visible client, waited until `Responding=True` with the journal advancing, then sent the exact titlebar-X message `PostMessage(hwnd, WM_CLOSE)`; the window had `WS_CAPTION` (`style 0x16CA0000`).

| Run | Window gone | Process exit | `shutdown.completed` (`budget_ms`) | Visible unresponsive sample | Events |
|---|---|---|---|---|---|
| `20261213_203016` | 27 ms | 347 ms | 266 ms (5000) | none | close-request -> stages -> completed |
| `20261213_203025` | 94 ms | 1058 ms | 982 ms (5000) | none | close-request -> stages -> completed |
| `20261213_203035` | 85 ms | 2225 ms | 1032 ms (5000) | none | close-request -> stages -> completed |

`window-hidden` was 0 ms in all three, before `unload-generation` (261/969/1027 ms). No `game.host.shutdown.timeout` and no `game.host.shutdown.watchdog-timeout` appeared. Issue proof `evidence-ba2a20e7c404` and both task proofs verified `proven`.

# Remaining risk

- `std::_Exit(0)` skips generation static destructors after shutdown; journals and the file logger are flushed first, and the game DLL has already been unloaded. This is the documented trade-off for the bounded exit; the 3x proof shows process exit 0.3-2.2 s from close request.
- Closing while the client is still in its synchronous startup load can still show Not Responding before the close request is processed; that is a separate startup message-pump limitation and is recorded, not claimed fixed.
- The RocketSim dependency rebuild and the full game-DLL rebuild are unrelated blockers; the cold EXE proof does not depend on the game DLL.
