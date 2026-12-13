# Window close on X: runtime proof plus two build-phase fixes

Issue: `issue-c260b5d28396` (canonical; duplicate `issue-3032d4b8fd2b` deferred)
Rule: `R-WINDOW-CLOSE-01` (`docs/specs/input/host-window-capability.md`)
Context: `ctx-f4437c671a83`, `ctx-fb5d61ef690a` (2 distinct user messages, same
verbatim request)

## Change

1. `devscripts/game_build_worker.py`: RocketSim/Bullet dependency include dirs
   are now passed as `-idirafter` instead of `-I`. The pinned Bullet root has a
   `VERSION` file (`3.24`) and NTFS is case-insensitive, so `-I` made
   `#include <version>` (nlohmann via `avatar.h` -> `player.h`) resolve to that
   text file. Attempt `game-dll-20261213T181532195498Z-ce3c05` failed in
   `src/debug/debug-visuals-scene.cpp` with `bullet3-3.24/version:1:1:
   expected unqualified-id before numeric constant` and compiled 0 of 13
   changed sources.
2. `src/network/server.cpp`: resident code no longer calls the game-owned
   `LuauScriptHost::setProject` (undefined reference in cold EXE
   `exe-build-20261213T134047-c8b802ed`, issue-79cacd8c85d9 class). It sets
   `MIMITA_LUAU_PROJECT`, which the game-owned server runtime already reads when
   its override is empty; dev-loop profiles export the same variable.
3. Recorded the two decisions in
   `docs/specs/vehicles/rocketsim-backend-integration.md` (Decision log) and
   verified the `R-WINDOW-CLOSE-01` implementation owned by `observe-17cb5f`
   (renderer close-callback hide, `game.client.close-request`, staged host
   shutdown events, flush + `std::_Exit(0)` exit bound).

No gameplay behavior changed in (1) or (2); (3) was verification of behavior
already implemented by the issue owner.

## Evidence

Separate claims, not one success:

- Source: `rg -n "LuauScriptHost::" src` shows no resident TU reference; the
  close path is `src/renderer/renderer.cpp` (close callback hides the window),
  `src/main.cpp` (close-request, watchdog, flush + `std::_Exit`),
  `src/host/host-runtime.cpp` (`game.host.shutdown.stage/completed`).
- Build: cold EXE `2026-12-13T20:29:19.908097Z`
  (`490d7a9cda45588e1db9e3a52924eee2769aa9ba618ad5ff7f170d83a16fea8a`,
  source_generation 26, `BUILD SUCCESS`, link reason `object_set_changed`).
  `debug-visuals-scene.cpp` compiled successfully in `ce3c05` under
  `-idirafter`, and the earlier `LuauScriptHost::setProject` link error did not
  recur.
- Runtime (pinned EXE above + game generation 1206, profile `tdm-validation`,
  map `atdm`, visible windows, `WM_CLOSE` posted with `PostMessage` to the exact
  HWND, same message as the titlebar X):
  - run `20261213_203143` client-01 pid 28964: `window-hidden` 0 ms,
    `shutdown.completed` 485 ms, process exit **598 ms**.
  - run `20261213_203143` client-02 pid 6008: `window-hidden` 0 ms,
    `shutdown.completed` 790 ms, process exit **840 ms**.
  - run `20261213_203346` client-01 pid 11992: `window-hidden` 0 ms,
    `shutdown.completed` 1044 ms, process exit **1080 ms**.
  - All three journals: `game.client.close-request` -> window-hidden ->
    ready-watcher -> quiesce -> unload-generation -> barrier ->
    release-resources -> `game.host.shutdown.completed`, no
    `game.host.shutdown.timeout`, no `game.host.shutdown.watchdog-timeout`, and
    no `logger.stopped` (expected with `std::_Exit`, proving the bounded exit
    path ran). Pre-fix EXE `2026-12-13T18:49:22.592833Z` hid the window in 0 ms
    but left the process alive past 30 s after logging stopped.
  - Proof record `task-proof-5e4b6c4bc554` (task `r-window-close-01`):
    **proven** against run `20261213_203346`.
- Human acceptance: not claimed; the three trials were machine-driven
  `WM_CLOSE`, which is the same window message as the titlebar X.

## Decision record

- Problem and evidence: pressing titlebar X left a visible window that the OS
  painted as "Not Responding"; see the three pre-fix journals above and the
  `game.host.shutdown.stage` `window-hidden` 0 ms / `completed` 756-1076 ms
  measurements. Two build phases also failed before any MiMITA TU compiled
  (`ce3c05` include shadowing; `c8b802ed` resident Luau symbol).
- Options considered: waiting for the dependency owner to change flags (tried;
  two 20-minute attempts still failed), editing the pinned RocketSim checkout
  (rejected: hash-checked, must stay clean), adding a host ABI field for the
  Luau project (rejected: host-contract change for one string), and leaving the
  close fix unproven (rejected: a build is not behavior proof).
- Chosen option: `-idirafter` for dependency dirs; environment handoff for
  `--luau-project`; verify the close fix on a pinned visible client with
  `WM_CLOSE`.
- Why: each change is the smallest that restores buildability and preserves
  visible behavior; the proof uses the real executable and the real close
  message instead of a synthetic test.
- Falsifiable check: a later tree build must reach MiMITA compilation with the
  dependency enabled, the cold EXE must link without game-owned Luau symbols,
  and three titlebar closes must exit within 5000 ms without a timeout event.
  All three held on `2026-12-13T20:29:19.908097Z`.
- Durable decision log:
  `docs/specs/vehicles/rocketsim-backend-integration.md` (2026-12-13 entries)
  and `docs/specs/input/host-window-capability.md` (`R-WINDOW-CLOSE-01`).

## Validation

- `python devscripts/changelog.py --validate <this file>`
- `python devscripts/agent-coord.py proof task-verify task-proof-5e4b6c4bc554`
  -> `proven`
- Run processes stopped through `dev-loop.py --stop-test-run` for
  `20261213_203006`, `20261213_203143`, `20261213_203346`; no other agent's
  process was stopped.
- Cursor clip check after the closes: `GetClipCursor` returned the full desktop
  rectangle `(-1536,0)-(1536,864)`, i.e. no window-sized clip trap remained
  from the `std::_Exit` close path (the pre-existing cursor-release regression
  did not recur in these trials).
- Known open item: the game DLL attempt still needs the remaining TUs
  (`RocketSim::Vec` constexpr errors were reported from
  `src/vehicles/vehicle-system.cpp` in
  `game-dll-20261213T195705449841Z-53c3b1`), which is owned by the RocketSim
  integration work and unrelated to the close fix.
