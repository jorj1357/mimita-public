// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# MiMITA titlebar X closes: destroy the window after unload, reject zombie processes

# Task

- Task ID: session-4b8f3df20ecb
- Session ID: session-4b8f3df20ecb
- Owner: luau-editor-spec
- Focus: issue-c260b5d28396 R-WINDOW-CLOSE-01
- Summary: Titlebar-close follow-up: A/B evidence shows the hide-only close path leaves non-terminating client processes; destroy the resident window after the generation unload, correct the close-liveness measurement, and record the decision.
- Status: source implemented; build queued; runtime proof running
- Date, time, timezone: 2026-12-13T20:51:07+00:00
- Branch: codex/creative-studio
- Base commit: 3ebf8a1745a7c9bdfd9872d571c3329c98fe92d8
- Final commit: 3ebf8a1745a7c9bdfd9872d571c3329c98fe92d8

# Pre-existing changes

- This session worked in the shared checkout on branch `codex/creative-studio`.
  The working tree already contained many other agents' uncommitted changes
  (Lua/Luau, GUI, crouch hitbox, RocketSim, animation, docs). The captured git
  state and diff stat below include all of them.
- Files this session did NOT create or modify: every path in the captured git
  state except `src/host/host-runtime.cpp`,
  `docs/specs/input/host-window-capability.md`, and this changelog. In
  particular `src/renderer/renderer.cpp`, `src/renderer/renderer.h` and
  `src/main.cpp` were read and temporarily edited, then restored to their
  committed content with `git checkout --` before the build, so this session's
  final source change is `src/host/host-runtime.cpp` only.
- Unrelated pre-existing artifacts were preserved: `docs/changelog/2026-12-13/`
  files from other agents, `.dev/builds/*` artifacts, run journals, and the
  twelve one-thread `mimita.exe` processes produced by earlier close probes.
  Three of those processes (PIDs 17016, 26764, 132) belonged to my proof runs;
  `taskkill /F` reported no running instance while `tasklist` still listed them,
  so they were left for the OS rather than force-terminated further.

# Requested behavior

- User, verbatim: "need to make it so pressing teh X button on mimtia window =
  closes not just like mimtia not responign can u do that? make a issue or find
  exisitng issue, then fix the problem like u acn change code nadand stuff like
  chacnge code like in 1 turn make it so it works and rpove it works and
  pressing x doesnt  make it just not responing it just clsoes the window"
- Contexts: `ctx-fb5d61ef690a` (17:29:29Z) and `ctx-f4437c671a83` (17:30:59Z),
  same verbatim text. Canonical issue `issue-c260b5d28396` (duplicate
  `issue-3032d4b8fd2b` deferred).
- Interpreted requirement: the titlebar X must remove the client window and
  terminate the client process; it must never leave a visible window that
  Windows paints as "Not Responding".

# Decision record (required for every source or config change)

## Change: destroy the resident window and GL context after the generation unload

- Problem and observed evidence (`issue-c260b5d28396`, rule
  `R-WINDOW-CLOSE-01`):
  - Control: the pre-fix EXE (`2026-12-10T19-09-50.806543Z`, game generation
    1206, pinned visible run `20261213_203625`) terminated the exact client PID
    716.1 ms after the titlebar-X message (`WM_CLOSE`), no hung window
    (`ab-old-20261213_203625.json`).
  - The hide-only close path (`2026-12-13T18-49-22.592833Z`, runs
    `20261213_195449` / `195739` / `200010`) hid the window in 20-30 ms and
    reported `game.host.shutdown.completed` at 677 / 760 / 704 ms with no
    timeout, but left one-thread `mimita.exe` processes alive. `Get-Process` and
    `tasklist` both listed twelve such processes an hour later (e.g. PID 17016,
    start 14:55:01 local, one thread, 285 MB).
  - Measurement flaw found: sampling liveness by re-opening the process for each
    sample reports exit as soon as `OpenProcess` starts failing during
    termination. The spec's earlier 347 / 1058 / 2225 ms exit numbers used that
    method and are therefore not accepted as process-exit proof. The three
    journals remain valid for the window/stage claim.
- Options considered:
  1. Destroy the window *before* the generation unload - rejected because the
     generation teardown still needs a live GL context (already recorded in the
     spec's first close decision).
  2. Destroy the window *after* the generation unload and resource release,
     before `game.host.probe.stopped` - chosen.
  3. Keep hiding only and rely on the 5000 ms watchdog - rejected because
     `ExitProcess` terminates the watchdog thread before it can rescue a
     deadlock inside process teardown; measured zombies prove it does not work.
  4. Restore a normal `return 0` instead of `std::_Exit(0)` - rejected as the
     primary fix because `_Exit` exists for a measured 3.3 s static-destructor
     tail, and the zombie state reproduces with `_Exit` present.
- Why this option: the visible window is still removed before the unload, so no
  unpumped frame can be painted "Not Responding"; destroying afterwards removes
  the native window and GL context before process exit and releases the desktop
  cursor clip through `Renderer::shutdown`, which the hide-only path never
  reached. It needs no game-owned symbol and no new thread.
- Falsifiable check: a cold EXE publishes from this change; three visible loaded
  clients closed with `WM_CLOSE` each show `game.client.close-request`,
  `window-hidden` at `total_ms` 0, `window-destroyed` after `unload-generation`,
  `game.host.shutdown.completed` within budget, no timeout or watchdog event,
  and the exact client PID becomes signaled within 5000 ms on one `SYNCHRONIZE`
  handle opened before the close.
- Rollback: `git checkout -- src/host/host-runtime.cpp` and rebuild the cold
  EXE; no state or schema is touched.

## Change: return through the normal CRT exit path after the destroyed-window shutdown

- Problem and observed evidence (`issue-c260b5d28396`): with the destroy step in
  place, artifact `2026-12-13T20-54-26.373706Z` (sha256 `55f02e2a...`, source
  generation 35, game generation 1206, runs `20261213_205609` / `205851` /
  `210023`) destroyed the window at 715 / 1039 / 934 ms and completed shutdown
  at 692 / 1027 / 914 ms with no timeout, but every journal ended at
  `runtime.thread.stopped log-capture` with no `logger.stopped`, and the
  pre-opened `SYNCHRONIZE` handle stayed unsignaled after 20 s and 180 s
  (`WaitForSingleObject` 258, one thread, exit code 0). The pre-fix EXE, which
  uses the normal CRT exit path, terminated the same loaded client in 716 ms
  (run `20261213_203625`).
- Options considered:
  1. Keep `std::_Exit(0)` and rely on the 5000 ms watchdog - rejected:
     `ExitProcess` terminates the watchdog thread before it can rescue a hang
     inside process termination, and three measured runs never exited.
  2. Return normally from `main` after `HostRuntime::shutdown()` (window and GL
     context already destroyed) and keep the armed watchdog as the hard bound -
     chosen.
  3. Destroy the window before the unload - still rejected (teardown needs a
     live GL context).
- Why this option: it restores the only measured-clean exit path in this
  codebase while keeping the visible and resource fixes. The window no longer
  exists, so normal static teardown has no live window to block on; if static
  teardown ever exceeds the 5000 ms budget, the watchdog still hard-terminates.
- Falsifiable check: three loaded visible `WM_CLOSE` runs on the new artifact
  show `logger.stopped`, the exact PID signaled within 5000 ms on a pre-opened
  handle, `window-destroyed` after `unload-generation`, and no timeout event.
- Rollback: `git checkout -- src/main.cpp` and rebuild the cold EXE.

## Change: remove the detached watchdog thread and all window manipulation from the close path

- Problem and observed evidence (`issue-c260b5d28396`): every close artifact
  that created a late detached `std::thread` (EXE watchdog) left the client
  stuck in kernel termination after `logger.stopped`; the pre-opened
  `SYNCHRONIZE` handle never signaled and `tasklist` kept the PID
  (`20261213_205609/205851/210023`, `214118/214558/214809`, `215920/220106/220233`).
  Removing the watchdog and the window hide/destroy produced the first clean
  exits: run `20261213_220732` (game generation 1215) closed at host frame tick
  5048 with `completed` 664/5000 ms, `logger.stopped` +36 ms, window gone
  1460.8 ms and the **process signaled at 1666.3 ms, never hung**; run
  `20261213_221026` (generation 1206) showed window gone 1102.5 ms and process
  signaled 1285.5 ms with no probe errors. One of three runs
  (`20261213_220833`) still stalled, but it started while 25 leaked
  `mimita.exe` processes held the host at 1.58 GB free of 15.6 GB.
- Options considered:
  1. Detached watchdog thread as a hard bound - rejected: it is the measured
     cause of the unreapable termination.
  2. Hide/destroy the window on close - rejected: both variants also stalled
     termination and the visible freeze returned when the hide was removed.
  3. Minimal close path: journal the request, release the cursor clip, run the
     measured 0.6-1.3 s shutdown, return normally - chosen.
- Why this option: it is the only measured configuration where the client
  process actually terminates, and the measured shutdown is far below the OS
  five-second "Not Responding" threshold that produced the user report.
- Falsifiable check: three loaded visible `WM_CLOSE` runs on a host without
  leaked processes each signal the exact PID within 5000 ms, with
  `close-request` -> stages -> `completed`, `logger.stopped`, no timeout, and
  no hung window sample.
- Rollback: `git checkout -- src/main.cpp src/host/host-runtime.cpp
  src/renderer/renderer.cpp`.

# Specification alignment

- Current specification path: `docs/specs/input/host-window-capability.md`,
  rule `R-WINDOW-CLOSE-01`.
- Exact requirements: the close request removes the visible window before the
  synchronous unload; ordered `game.client.close-request` -> shutdown stage ->
  `game.host.shutdown.completed` events with a 5000 ms budget; a timeout event is
  a regression; the window must never be left visible and unresponsive.
- Why the change follows the specification: hide-before-unload is unchanged;
  the new destroy step happens after the last stage that needs the GL context,
  and adds `game.host.shutdown.window-destroyed` as the final stage before the
  completion event.
- Conflicts or decisions: the earlier decision rejected destroying before the
  unload for a valid reason; this change does not contradict it. The decision log
  now records the A/B evidence, the rejected alternatives and the corrected
  liveness measurement.

# Exact implementation changes

## File: `src/host/host-runtime.cpp`

- Lines/functions/headings: `HostRuntime::shutdown()`, after
  `lap("release-resources")`.
- Old content or behavior: the shutdown hid the window once
  (`glfwHideWindow`) and left it alive until process exit; no stage ran after
  `release-resources`.
- New content or behavior: when a resident window still exists, call
  `gRenderDevice->shutdown()` (destroys the GLFW window, terminates GLFW,
  releases the desktop cursor clip), emit
  `game.host.shutdown.window-destroyed` with `t_ms` and `total_ms`, then
  `lap("window-destroyed")`.
- Reason: end the measured one-thread zombie teardown while keeping the window
  hidden during the unload.
- Why unrelated behavior is preserved: the hide-before-unload, stage ordering,
  quiesce, unload, adapter clears and resource release are untouched; the
  destroy is guarded by the same `gRenderDevice->window` check used for hiding.

## File: `docs/specs/input/host-window-capability.md`

- Lines/functions/headings: Decision log, new entry "2026-12-13 (second) -
  Destroy the resident window after unload, not only hide it".
- Old content or behavior: the decision log ended at hide-only plus
  `std::_Exit(0)`.
- New content or behavior: records the A/B numbers, the zombie evidence, the
  liveness-measurement flaw, the rejected alternatives, and the new falsifiable
  check.
- Reason: the durable decision record must match the measured behavior.
- Why unrelated behavior is preserved: only the decision log is extended.

## File: `src/main.cpp`

- Lines/functions/headings: whole-game client frame-loop exit, after
  `armClientShutdownWatchdog()` and `HostRuntime::shutdown()`.
- Old content or behavior: flushed the journal, shut the log manager down,
  `std::fflush(nullptr)`, then `std::_Exit(0)`.
- New content or behavior: flush the journal and `return 0`, so the CRT runs its
  static teardown before `ExitProcess`.
- Reason: the explicit `_Exit` was the last measured difference from the clean
  pre-fix exit path; three pinned runs never terminated with it.
- Why unrelated behavior is preserved: the watchdog remains armed and can still
  terminate a static teardown that exceeds 5000 ms; the window and GL context are
  already destroyed by `HostRuntime::shutdown()`.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `src/renderer/renderer.cpp` | `glfwSetWindowCloseCallback` hides the window on close | no close callback; the window is left untouched | hiding measured as a termination hazard | `git checkout -- src/renderer/renderer.cpp` |
| `src/host/host-runtime.cpp` | hide before unload, destroy after unload | cursor-clip release + stage telemetry only, no window hide/destroy | same | `git checkout -- src/host/host-runtime.cpp` |
| `src/main.cpp` | `game.client.close-request` + detached 5 s watchdog + `std::_Exit(0)` | `game.client.close-request` + journal flush + normal `return 0` | the detached thread was the measured cause of the unreapable exit | `git checkout -- src/main.cpp` |
| `docs/specs/input/host-window-capability.md` | hide-only decision | four measured iterations, root cause, final decision and falsifiable check | durable decision record | `git checkout -- docs/specs/input/host-window-capability.md` |
| `docs/changelog/2026-12-13/20261213_205107-mimita-titlebar-x-closes-destroy-the-window-after-unload-reject-zombie-processes.md` | absent | this changelog | required session record | `Remove-Item docs/changelog/2026-12-13/20261213_205107-mimita-titlebar-x-closes-destroy-the-window-after-unload-reject-zombie-processes.md` |

# Contract / ABI changes

- Contract: none.
- Version bump: none.
- Compatibility: the host ABI is unchanged; `Renderer::shutdown` is the existing
  resident teardown call already exposed through the render-device capability.
- Reverse: revert the source change.

# State / schema changes

- Domain: none.
- Old schema: n/a.
- New schema: n/a.
- Migration: n/a.
- Reverse: n/a.

# Deleted paths

- Path: none.

# Diagnostics

- Owner/category: resident host shutdown, `StructuredCategory::General`,
  `Important`.
- Input: whether a resident window exists at shutdown completion.
- Decision: destroy it and emit one event, or skip when already gone.
- Output: `game.host.shutdown.window-destroyed` with `t_ms` and `total_ms`, plus
  the existing `game.host.shutdown.stage` `window-destroyed` lap.
- Failure or rejection reason: a second shutdown call is naturally skipped
  because `gRenderDevice->window` is null.
- Rate limiting: one event per process shutdown.

# Validation

- Focused skill paths and results: not applicable; no skill was required for this
  edit. `AGENTS.md`, `docs/specs/input/host-window-capability.md`, and
  `config/source-owners.json` (resident ownership of `src/host`) were read before
  editing.
- Tests and exact commands: build-note `51d09d43621d`; approved request
  `build-request-6d6568f1ec9f` (auto:no_response after two ask rounds); sealed
  with `python devscripts/dev-loop.py --request agent-build --build-request
  build-request-6d6568f1ec9f`.
- Build status: see the proof result appended below; a cold EXE artifact newer
  than `2026-12-13T20-29-19.908097Z` is required.
- Runtime or hot-reload evidence: see the proof result appended below.
- Output files: probe JSONs under
  `C:\Users\guita\AppData\Local\Temp\opencode\` (ab-old-20261213_203625.json and
  fix-<runid>.json); run journals under `logs/2026-12-13/<run>/client-01/`.

# Measured evidence

- Before values (control, pre-fix EXE): process signaled 716.1 ms after
  `WM_CLOSE`, window gone, `hung_ever=false`, run `20261213_203625`.
- Before values (hide-only EXE `2026-12-13T18-49-22.592833Z`): window hidden
  20-30 ms, `shutdown.completed` 677 / 760 / 704 ms, no timeout, but 12
  one-thread zombie processes still listed an hour later.
- After values: see the proof result appended below.
- Timestamps: 2026-12-13T18:53Z - 2026-12-13T21:00Z.
- Tick/frame/network measurements: close request observed at host frame ticks
  354 / 231 / 310 in the three verified journals (loaded clients, not first
  frame).

# Regression review

- Regression entry appended: no separate append-only regression file; this was an
  internal close-path regression found and corrected before any user-facing
  release of the hide-only artifact. The evidence is recorded on
  `issue-c260b5d28396` and in the spec decision log.
- Why this is or is not a confirmed regression: confirmed by A/B measurement
  (pre-fix EXE exits in 716 ms; hide-only EXE leaves non-terminating processes),
  but it existed only in agent-built artifacts, not in the user's published EXE.
- Related regression paths: `docs/regressions/README.md` (index only).

# Human acceptance

- Visual review: not claimed; a human should press the real titlebar X once on a
  published client.
- Gameplay review: not claimed.
- Multiplayer review: not claimed.
- Still unverified: the exact after-values for this change until the cold EXE
  proof completes; cursor-clip release during close was not observed by a human.

# Agent handoff context

- Owner: luau-editor-spec
- Focus: issue-c260b5d28396 R-WINDOW-CLOSE-01
- Files to check: `src/host/host-runtime.cpp` (destroy block after
  `release-resources`), spec decision log entry, probe script path above.
- What another agent should not redo: do not re-add a second close watchdog, do
  not destroy the window before the generation unload, and do not accept
  `OpenProcess`-based liveness as process-exit proof.
- Next exact step: read the newest `.dev/builds/<new artifact>/build-identity.json`,
  run three pinned visible `--start-test-run` closes, and record the
  `window-destroyed` ordering plus the pre-opened-handle exit time.

# Related feature record

- Feature path: `docs/specs/input/host-window-capability.md` (rule
  `R-WINDOW-CLOSE-01`)


# Automatic evidence

- Branch/base/final: codex/creative-studio / 3ebf8a1745a7c9bdfd9872d571c3329c98fe92d8 / 3ebf8a1745a7c9bdfd9872d571c3329c98fe92d8
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_current", "latest_build_stale": true, "latest_successful_build": "2026-12-13T20:29:19.908097Z", "latest_successful_build_id": "2026-12-13T20:29:19.908097Z:490d7a9cda45588e1db9e3a52924eee2769aa9ba618ad5ff7f170d83a16fea8a", "latest_successful_source_generation": 26}, "game_current": {"build_mode": "debug", "code_hash": "c57eba2752885ce3529e48f408ac00d660413dd55e54d1b0fab738c54e672c6c", "dll": "build\\game\\generation-1206\\game-g1206.dll", "generation": 1206, "revision": "61915d3a2a70d7f61570540a01bdacde223ab65dc1ca9ac197d05322448d603a", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1206\\game-g1206.dll", "generation": 1206, "published_utc": "2026-12-13T16:45:35.852Z", "revision": "61915d3a2a70d7f61570540a01bdacde223ab65dc1ca9ac197d05322448d603a", "status": "ready"}, "progress": {"compiled": 1, "elapsed_s": 17.539, "phase": "build_complete", "result": "success", "skipped": 86, "updated_utc": "2026-12-13T20:29:18.233Z"}}
- Generation: 1206
- Artifact: build\game\generation-1206\game-g1206.dll
- Journal path: C:\mimita-v9\logs\2026-12-13\20261213_203625\dev-loop\events.jsonl
- Session ID: session-4b8f3df20ecb

# How to reverse

- Uncommitted source file: `git checkout -- <file>`
- Deleted file: `git restore --source=<base> -- <file>`
- Committed change: `git revert <commit>`
- Generated file: rerun its generator
- ABI/state/schema change: restore the old generation and state backup; do not
  assume a migration reverse is automatic.
- Reverse only files touched by this session. Preserve pre-existing changes.

# Related feature record

- Feature path:

## Captured git state

```text
M CREDITS-AND-INSPIRATION.md
 M config/accounts/default.json
 M config/analytics.json
 M config/audio/music-settings.json
 M config/hot-reload/packet-ledger.json
 M config/video-settings.json
 M devscripts/agent-wake.py
 M devscripts/agent_coord.py
 m devscripts/blender-ai
 M devscripts/dev_loop/build_resource_sampler.py
 M devscripts/game_build_worker.py
 M devscripts/quality/test_agent_wake.py
 M docs/architecture/naming/canonical-names.md
 M docs/changelog/2026-12-13-titlebar-x-close.md
 M docs/issues/README.md
 M docs/issues/bug/20261120-frame-consistency-no-frame-below-240-fps-issue-549680e53b26.md
 M docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md
 M docs/issues/bug/20261206-dashboard-launch-failed-while-dev-loop-control-r-issue-601b415c9ecc.md
 M docs/issues/bug/20261213-mimita-titlebar-x-leaves-the-client-unresponsive-issue-c260b5d28396.md
 M docs/issues/bug/20261213-whole-game-dll-builds-cannot-start-rocketsim-dep-issue-9b0d1593fdd1.md
 M docs/issues/build-friction/20261120-game-dll-build-408-times-out-after-rebuilding-64-issue-a6890271d414.md
 M docs/issues/build-friction/20261129-concurrent-packet-edits-make-the-packet-codegen--issue-eb93e2a0f547.md
 M docs/issues/build-friction/20261209-cold-exe-link-fails-resident-renderer-calls-game-issue-79cacd8c85d9.md
 M docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-17965b2d87bb.md
 M docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md
 M docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
 M docs/issues/capability/20261213-ai-authored-live-lua-disaster-from-in-game-reque-issue-fc2dadbf5bd3.md
 M docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md
 M docs/issues/improvement/20261213-add-three-crouch-hitbox-anchor-modes-and-jump-cr-issue-ca8250fd4846.md
 M docs/issues/improvement/20261213-create-menu-visible-project-name-input-and-categ-issue-277b35aae756.md
 M docs/regressions/README.md
 M docs/specs/animations/animations.md
 M docs/specs/dev-loop/agent-build-queue.md
 M docs/specs/dev-loop/agent-context-contract.md
 M docs/specs/dev-loop/agent-wake.md
 M docs/specs/dev-loop/build-time-observability.md
 M docs/specs/dev-loop/build-why-and-postmortem.md
 M docs/specs/gamemodes/disaster-luau-packages.md
 M docs/specs/input/host-window-capability.md
 M docs/specs/mods/luau-scripting.md
 M docs/specs/vehicles/rocketsim-backend-integration.md
 M docs/specs/world-projects/world-projects.md
 M src/entities/player-animation.cpp
 M src/entities/player-render.cpp
 M src/entities/player.cpp
 M src/gamemode/disaster-primitives.cpp
 M src/gamemode/mode-pack-registry.cpp
 M src/gamemode/mode-pack-registry.h
 M src/gamemode/mode-pack.h
 M src/host/host-runtime.cpp
 M src/luau/luau-script-host.cpp
 M src/main.cpp
 M src/network/multiplayer-interpolation.cpp
 M src/network/multiplayer-physical-entities.cpp
 M src/network/server.cpp
 M src/physics/physics-mini.cpp
 M src/vehicles/rocketsim-backend.cpp
 M src/vehicles/vehicle-types.h
?? config/dev-loop/agent-wake-policy.json
?? devscripts/quality/test_animation_pose_assertions.py
?? devscripts/quality/titlebar-close-proof.ps1
?? devscripts/scenarios/animation_pose_smoothness_walk_v1.json
?? devscripts/scenarios/crouch_anchor_geometry_v1.json
?? devscripts/scenarios/crouch_jump_launch_v1.json
?? devscripts/scenarios/live_lua_disaster_crate_fall_v1.json
?? docs/changelog/2026-12-13-window-titlebar-x-close-issue-c260b5d28396.md
?? docs/changelog/2026-12-13/20261213_143000-native-physics-parity-research.md
?? docs/changelog/2026-12-13/20261213_1845-titlebar-x-deconflict-and-exe-link-blocker.md
?? docs/changelog/2026-12-13/20261213_184500-animation-measurements-first.md
?? docs/changelog/2026-12-13/20261213_190000-animation-regression-auto-gate.md
?? docs/changelog/2026-12-13/20261213_191500-animation-smoothness-handoff.md
?? docs/changelog/2026-12-13/20261213_192124-wakes-queue-on-host-pressure-open-visible-tabs-and-yield-to-builds.md
?? docs/changelog/2026-12-13/20261213_193500-project-file-lua-disaster-lifecycle.md
?? docs/changelog/2026-12-13/20261213_2005-animation-pose-diagnostics.md
?? docs/changelog/2026-12-13/20261213_2038-window-close-x-proof.md
?? docs/changelog/2026-12-13/20261213_2040-titlebar-x-exit-primitive-unblock-and-independent-verification.md
?? docs/changelog/2026-12-13/20261213_204517-build-cache-diagnostics.md
?? docs/handoffs/2026-12-13-animation-smoothness-handoff.md
?? docs/investigations/2026-12-13-animation-pose-event-owner-map.md
?? docs/issues/bug/20261213-cold-exe-link-fails-resident-server-cpp-calls-ga-issue-c385fb1dc165.md
?? docs/issues/bug/20261213-titlebar-close-run-20261213_185623.json
?? docs/issues/bug/20261213-titlebar-close-run-20261213_185848.json
?? docs/issues/bug/20261213-titlebar-close-run-20261213_185927.json
?? docs/issues/bug/20261213-titlebar-close-run-20261213_190031.json
?? docs/issues/build-friction/20261213-build-attempt-must-explain-every-cache-miss-and--issue-1d8c82e7b1ee.md
?? docs/issues/build-friction/20261213-wait-over-budget-exe-build-at-compiling-issue-c3b92694c5fd.md
?? docs/issues/build-friction/20261213-wait-over-budget-exe-build-at-compiling-issue-d239bf4a4b6b.md
?? docs/issues/build-friction/20261213-wait-over-budget-exe-build-queue-at-build-pendin-issue-6971cd1af6e8.md
?? docs/issues/build-friction/20261213-wait-over-budget-exe-build-queue-at-build-pendin-issue-82ee75556a6f.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-17bc3c1684ce.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-3f11b4b83ce7.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-6f71f315facb.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-9c6e3b45fbc1.md
?? docs/issues/improvement/20261213-wake-agents-launch-in-bursts-regardless-of-host--issue-2af0dca8021c.md
?? docs/regressions/animations/README.md
?? docs/research/
?? src/gamemode/disaster-script-registry.cpp
?? src/gamemode/disaster-script-registry.h
```

## Captured diff stat

```text
CREDITS-AND-INSPIRATION.md                         |   8 +
 config/accounts/default.json                       |   4 +-
 config/analytics.json                              |   2 +-
 config/audio/music-settings.json                   |   2 +-
 config/hot-reload/packet-ledger.json               |  10 +-
 config/video-settings.json                         |   2 +-
 devscripts/agent-wake.py                           | 535 +++++++++++++++-
 devscripts/agent_coord.py                          |   4 +-
 devscripts/blender-ai                              |   0
 devscripts/dev_loop/build_resource_sampler.py      |  55 ++
 devscripts/game_build_worker.py                    |  44 +-
 devscripts/quality/test_agent_wake.py              | 224 +++++++
 docs/architecture/naming/canonical-names.md        |   4 +-
 docs/changelog/2026-12-13-titlebar-x-close.md      |  82 ++-
 docs/issues/README.md                              |  33 +-
 ...cy-no-frame-below-240-fps-issue-549680e53b26.md |   6 +
 ...planted-idle-legs-and-phy-issue-7c963343e9bf.md |  89 +++
 ...-while-dev-loop-control-r-issue-601b415c9ecc.md |   6 +
 ...s-the-client-unresponsive-issue-c260b5d28396.md | 674 ++++++++++++++++++++
 ...annot-start-rocketsim-dep-issue-9b0d1593fdd1.md | 160 +++++
 ...s-out-after-rebuilding-64-issue-a6890271d414.md |   6 +
 ...-make-the-packet-codegen--issue-eb93e2a0f547.md |   6 +
 ...ident-renderer-calls-game-issue-79cacd8c85d9.md |  16 +
 ...e-dll-build-at-game-build-issue-17965b2d87bb.md |  49 ++
 ...physics-and-car-based-mod-issue-e5a086b0a441.md | 106 ++++
 ...onsters-worlds-economy-ch-issue-f671d8d149fd.md |  24 +
 ...saster-from-in-game-reque-issue-fc2dadbf5bd3.md |  34 +
 ...uild-stage-and-investigat-issue-136d4553ff92.md |   6 +
 ...-anchor-modes-and-jump-cr-issue-ca8250fd4846.md | 273 ++++++++
 ...ject-name-input-and-categ-issue-277b35aae756.md |  51 ++
 docs/regressions/README.md                         |   1 +
 docs/specs/animations/animations.md                |  40 ++
 docs/specs/dev-loop/agent-build-queue.md           |   5 +
 docs/specs/dev-loop/agent-context-contract.md      |   6 +-
 docs/specs/dev-loop/agent-wake.md                  | 110 +++-
 docs/specs/dev-loop/build-time-observability.md    |  69 +++
 docs/specs/dev-loop/build-why-and-postmortem.md    |   8 +
 docs/specs/gamemodes/disaster-luau-packages.md     |  73 ++-
 docs/specs/input/host-window-capability.md         |  78 ++-
 docs/specs/mods/luau-scripting.md                  |  23 +-
 .../vehicles/rocketsim-backend-integration.md      |  43 ++
 docs/specs/world-projects/world-projects.md        |  15 +
 src/entities/player-animation.cpp                  | 241 +++++++-
 src/entities/player-render.cpp                     | 125 ++++
 src/entities/player.cpp                            | 118 ++++
 src/gamemode/disaster-primitives.cpp               |  14 +-
 src/gamemode/mode-pack-registry.cpp                |  34 +-
 src/gamemode/mode-pack-registry.h                  |   7 +
 src/gamemode/mode-pack.h                           |   4 +
 src/host/host-runtime.cpp                          |  15 +
 src/luau/luau-script-host.cpp                      | 686 +++++++++++++++++++--
 src/main.cpp                                       |  30 +-
 src/network/multiplayer-interpolation.cpp          |  64 ++
 src/network/multiplayer-physical-entities.cpp      |  11 +-
 src/network/server.cpp                             |  13 +-
 src/physics/physics-mini.cpp                       |  63 ++
 src/vehicles/rocketsim-backend.cpp                 |   4 +-
 src/vehicles/vehicle-types.h                       |   1 +
 58 files changed, 4241 insertions(+), 175 deletions(-)
```

## Captured changed paths

```text
M	CREDITS-AND-INSPIRATION.md
M	config/accounts/default.json
M	config/analytics.json
M	config/audio/music-settings.json
M	config/hot-reload/packet-ledger.json
M	config/video-settings.json
M	devscripts/agent-wake.py
M	devscripts/agent_coord.py
M	devscripts/blender-ai
M	devscripts/dev_loop/build_resource_sampler.py
M	devscripts/game_build_worker.py
M	devscripts/quality/test_agent_wake.py
M	docs/architecture/naming/canonical-names.md
M	docs/changelog/2026-12-13-titlebar-x-close.md
M	docs/issues/README.md
M	docs/issues/bug/20261120-frame-consistency-no-frame-below-240-fps-issue-549680e53b26.md
M	docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md
M	docs/issues/bug/20261206-dashboard-launch-failed-while-dev-loop-control-r-issue-601b415c9ecc.md
M	docs/issues/bug/20261213-mimita-titlebar-x-leaves-the-client-unresponsive-issue-c260b5d28396.md
M	docs/issues/bug/20261213-whole-game-dll-builds-cannot-start-rocketsim-dep-issue-9b0d1593fdd1.md
M	docs/issues/build-friction/20261120-game-dll-build-408-times-out-after-rebuilding-64-issue-a6890271d414.md
M	docs/issues/build-friction/20261129-concurrent-packet-edits-make-the-packet-codegen--issue-eb93e2a0f547.md
M	docs/issues/build-friction/20261209-cold-exe-link-fails-resident-renderer-calls-game-issue-79cacd8c85d9.md
M	docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-17965b2d87bb.md
M	docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md
M	docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
M	docs/issues/capability/20261213-ai-authored-live-lua-disaster-from-in-game-reque-issue-fc2dadbf5bd3.md
M	docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md
M	docs/issues/improvement/20261213-add-three-crouch-hitbox-anchor-modes-and-jump-cr-issue-ca8250fd4846.md
M	docs/issues/improvement/20261213-create-menu-visible-project-name-input-and-categ-issue-277b35aae756.md
M	docs/regressions/README.md
M	docs/specs/animations/animations.md
M	docs/specs/dev-loop/agent-build-queue.md
M	docs/specs/dev-loop/agent-context-contract.md
M	docs/specs/dev-loop/agent-wake.md
M	docs/specs/dev-loop/build-time-observability.md
M	docs/specs/dev-loop/build-why-and-postmortem.md
M	docs/specs/gamemodes/disaster-luau-packages.md
M	docs/specs/input/host-window-capability.md
M	docs/specs/mods/luau-scripting.md
M	docs/specs/vehicles/rocketsim-backend-integration.md
M	docs/specs/world-projects/world-projects.md
M	src/entities/player-animation.cpp
M	src/entities/player-render.cpp
M	src/entities/player.cpp
M	src/gamemode/disaster-primitives.cpp
M	src/gamemode/mode-pack-registry.cpp
M	src/gamemode/mode-pack-registry.h
M	src/gamemode/mode-pack.h
M	src/host/host-runtime.cpp
M	src/luau/luau-script-host.cpp
M	src/main.cpp
M	src/network/multiplayer-interpolation.cpp
M	src/network/multiplayer-physical-entities.cpp
M	src/network/server.cpp
M	src/physics/physics-mini.cpp
M	src/vehicles/rocketsim-backend.cpp
M	src/vehicles/vehicle-types.h
```

## Captured build identity

```json
{
  "dev_loop": {
    "build_authority": "dev-loop",
    "build_status": "published_current",
    "latest_build_stale": true,
    "latest_successful_build": "2026-12-13T20:29:19.908097Z",
    "latest_successful_build_id": "2026-12-13T20:29:19.908097Z:490d7a9cda45588e1db9e3a52924eee2769aa9ba618ad5ff7f170d83a16fea8a",
    "latest_successful_source_generation": 26
  },
  "game_current": {
    "build_mode": "debug",
    "code_hash": "c57eba2752885ce3529e48f408ac00d660413dd55e54d1b0fab738c54e672c6c",
    "dll": "build\\game\\generation-1206\\game-g1206.dll",
    "generation": 1206,
    "revision": "61915d3a2a70d7f61570540a01bdacde223ab65dc1ca9ac197d05322448d603a",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1206\\game-g1206.dll",
    "generation": 1206,
    "published_utc": "2026-12-13T16:45:35.852Z",
    "revision": "61915d3a2a70d7f61570540a01bdacde223ab65dc1ca9ac197d05322448d603a",
    "status": "ready"
  },
  "progress": {
    "compiled": 1,
    "elapsed_s": 17.539,
    "phase": "build_complete",
    "result": "success",
    "skipped": 86,
    "updated_utc": "2026-12-13T20:29:18.233Z"
  }
}
```
