// 2026-12-13 13:46 EST
/* purpose
* record the titlebar-X close deconfliction for issue-c260b5d28396
* keep the pre-existing cold-EXE link blocker separate from the close behavior
* show why no duplicate implementation, build, or proof run was started
*/

# Titlebar X close: deconflict duplicate work and record the cold-EXE link blocker

# Task

- Task ID: issue-c260b5d28396 (canonical), issue-3032d4b8fd2b (duplicate), issue-c385fb1dc165 (new blocker)
- Session ID: session-79042151e8e5
- Owner: rl-contact-plan
- Focus: Route the high-priority X-close user context, avoid a third overlapping implementation, and identify why the resident fix cannot yet publish a proof EXE.
- Status: Routing and deconfliction complete. Source fix committed by other owners in `3ebf8a17`. No build or runtime proof is claimed by this session. A new cold-EXE link blocker was found and filed.
- Date, time, timezone: 2026-12-13T18:45:00Z (UTC)
- Branch: `codex/creative-studio`
- Base commit: `93b972e721c248efcc3f9b45388acd380947eb82`
- Final commit: not committed

# Pre-existing changes

The checkout contained many unrelated dirty source, config, documentation, and
issue files from other agents. `luau-editor-spec` and `observe-17cb5f` had
already staged the resident close fix (`src/renderer/renderer.cpp`,
`src/main.cpp`, `src/host/host-runtime.cpp`) under their leases and filed
`build-request-be4de10a394a` / `build-request-352766a7e3f7`. A committed
changelog `docs/changelog/2026-12-13-titlebar-x-close.md` and a continuation
handoff `docs/handoffs/2026-12-13-mimita-titlebar-x-close-handoff.md` existed.
Those changes were preserved; no peer source file was reverted.

# Requested behavior

The user (context `ctx-f4437c671a83`, duplicate capture `ctx-fb5d61ef690a`)
reported that pressing the X on the MiMITA window did not close it; the client
became unresponsive. Requested behavior: X closes the window and the process
exits, proven on a real run.

# Decision record

## Change: do not add a third close implementation; record the EXE link blocker

- Problem and observed evidence: the canonical issue already had two active
  owners editing the resident path (`src/renderer/renderer.cpp`,
  `src/main.cpp`, `src/host/host-runtime.cpp`). This session had begun a
  game-DLL variant in `src/engine/whole-game-entry.cpp` before discovering the
  leases. Separately, the cold EXE attempt
  `exe-build-20261213T134047-c8b802ed` failed at 2026-12-13T18:43:25Z with
  `src/network/server.cpp:871: undefined reference to
  LuauScriptHost::setProject(std::string const&)`. `build/link.rsp` contains
  `network_server.o` but no `luau_script_host.o`; `server.cpp` is resident and
  `luau-script-host.cpp` is game-owned (git blame: commit `0a323033`,
  2026-12-11). The newest published EXE is `2026-12-10T19-09-50.806543Z`, which
  predates the call.
- Options considered:
  1. Keep the game-DLL variant as a third implementation - rejected because it
     duplicates the already-leased resident fix, can double-hide the window, and
     cannot change the resident shutdown path anyway.
  2. Remove or rewrite the `setProject` call immediately - rejected because it
     changes R-LUAU-REMOTE-01 behavior and the defining source is owned by
     another active agent; a silent removal would hide a feature loss.
  3. Stand down from implementation, reply to the proof/build owner, file one
     complete issue for the resident->game link boundary, and let the
     continuation/owner drive the build and visible proof - chosen.
- Why this option: one concept keeps one owner. The resident fix is already
  correct in source and the queued cold+game batch would waste another long
  build unless the link blocker is known first. Recording the exact link error
  gives the Luau owner a concrete, testable task.
- Falsifiable check: the next cold EXE link has no undefined
  `LuauScriptHost::setProject` reference from `src/network/server.cpp` and emits
  an artifact newer than `2026-12-10T19-09-50.806543Z`; after that, the visible
  3x `WM_CLOSE` proof shows the window hidden, `game.client.close-request`
  followed by ordered `game.host.shutdown.stage` and
  `game.host.shutdown.completed`, no timeout, and process exit.

# Changes

- Link context `ctx-f4437c671a83` to canonical `issue-c260b5d28396`, acknowledge
  it, and identify `issue-3032d4b8fd2b` as the duplicate.
- Revert only this session's duplicate edit to
  `src/engine/whole-game-entry.cpp` and release its edit lease.
- Reject only this session's proposed build request
  `build-request-da079fc780d8`; it never built.
- File complete issue `issue-c385fb1dc165` for the resident->game
  `LuauScriptHost::setProject` link boundary with reproduction, expected
  behavior, acceptance, paths, risk, and proof expectation.
- Notify `observe-17cb5f` (build and proof owner), `survive-luau-loop` (Luau
  owner), and `mimita-window-close-continuation` with the exact link evidence.

# Evidence

- Source trace: `src/main.cpp:811` loop -> `HostRuntime::gameShouldClose` ->
  `gameShouldClose` -> `wholeGameShouldClose` -> `Engine::running` ->
  `Renderer::shouldClose` (`glfwWindowShouldClose`); close is polled in
  `Renderer::endFrame`; shutdown joins generation workers synchronously.
- Pre-fix runtime evidence supplied by `observe-17cb5f`: run
  `20261213_174838` (EXE `2026-12-10T19-09-50.806543Z`, gen 1206) kept the
  window visible and Windows reported unresponsive at 5019 ms; process exited
  at 5193 ms.
- Build evidence: `.dev/build-output.log` lines 79-84; attempt summary
  `.dev/build-timings/exe-build-20261213T134047-c8b802ed.resource.json`;
  `build/link.rsp` object list.
- No post-fix run was started by this session. Missing sample is unknown, not
  zero.

# Validation

- `python devscripts/changelog.py --validate docs/changelog/2026-12-13/20261213_1845-titlebar-x-deconflict-and-exe-link-blocker.md`
- `python devscripts/game_static_gate.py` after the revert: unchanged 20
  pre-existing violations; no resident/bootstrap file is scanned by that gate.

# Follow-up

- `issue-c385fb1dc165`: fix the resident->game boundary, then publish a cold
  EXE.
- `issue-c260b5d28396`: `observe-17cb5f` runs the visible 3x `WM_CLOSE` proof on
  the published EXE; `mimita-window-close-continuation` continues if needed.
- Human acceptance of the titlebar X remains pending.
