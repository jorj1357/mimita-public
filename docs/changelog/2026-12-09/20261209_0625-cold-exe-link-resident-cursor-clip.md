# Cold EXE link: resident renderer releases cursor clip without a game symbol

## Task

- Task ID: issue-79cacd8c85d9
- Context: ctx-438a17198296 (acknowledged by npc-server-perf)
- Session ID: session-bfe265caa9ed
- Owner: npc-server-perf
- Focus: build authority / resident-game ownership split (cold EXE link)
- Status: source fix implemented; cold EXE link proven (exe-build-20261209T012857-64687a91 BUILD SUCCESS); pinned runtime run 20261209_063010 cursor-unlocked proven (task-proof-25b90c0282b1); issue-79cacd8c85d9 closed; human visible focused-window close check remains
- Date: 2026-12-09
- Rule: `docs/specs/input/host-window-capability.md` Cursor ownership + 2026-12-09 Decision log; `docs/specs/input/input-router.md` Pointer lock section
- Build requests: `build-request-b2c7d5bca140` (root, approved, same paths), `build-request-531ed3ecb0ef` (npc-server-perf, proposed/wait: build_in_progress)
- Build notes queued before first compiler-input save: `00d08d57919d`, `3566b5e66b18`

## Requested behavior

Verbatim report (ctx-438a17198296): `C:\mimita-v9\src/renderer/renderer.cpp:292:(.text+0xfb): undefined reference to 'InputRouter::setPointerLock(bool)' collect2.exe: error: ld returned 1 exit status`

A cold EXE rebuild must link, and the resident shutdown path must still release the desktop cursor clip so closing a window never traps the cursor.

## Review (spec-behavior-review-v1)

- Severity: high
- Type: spec-code disagreement
- Specification: `docs/specs/input/host-window-capability.md` — "The resident host owns the window, its GLFW state, cursor mode, and clipboard"; `config/source-owners.json` — `src/renderer/renderer.cpp` owner `resident`, `src/input/input-router.cpp` owner `game`
- Code path: `Renderer::shutdown()` in `src/renderer/renderer.cpp:292` called the game-owned setter defined in `src/input/input-router.cpp:352`
- Actual behavior: resident TU references a game-only symbol; cold EXE target fails to link while game-DLL generations still publish
- Expected behavior: resident shutdown releases the Win32 clip through a resident owner; game-owned lock-state reset stays in the game DLL
- Evidence: issue-79cacd8c85d9 evidence (attempt 2026-12-09T06:09:12.335Z-58fae968, `.dev/build-output.log`, manifest owners)
- Recommended action: add resident `releaseResidentCursorClip()` in `src/host/host-window-registry.cpp` and call it from `Renderer::shutdown`; remove the `input-router.h` include from `renderer.cpp`
- Human decision required: none (issue acceptance already states this split)

# Decision record

### Change: move the shutdown clip release to the resident host layer

- Problem and observed evidence: cold-target link error above; `rg setPointerLock` shows the only definition is game-owned `src/input/input-router.cpp:352`, while the call site `src/renderer/renderer.cpp:292` is resident-owned. The game tick path (`src/engine/whole-game-entry.cpp:189`) already resets game lock state when the engine stops.
- Options considered:
  1. Delete the shutdown call entirely: rejected because tick-less shutdown can leave the desktop cursor clipped to a destroyed window (issue risk note).
  2. Reassign `input-router.cpp` to resident ownership: rejected because moving the whole hot input owner into the resident set defeats the hot-reload split.
  3. Resident host clip release (`ClipCursor(nullptr)` in `src/host/host-window-registry.cpp`), called from `Renderer::shutdown`: chosen option — exact desktop-global effect of the old call, resident-owned, idempotent, no game symbol, no `windows.h` in `renderer.cpp`.
- Why this option: it keeps each owner doing its own state — Win32 clip is desktop-global/host state; pointer-lock wanted/look state is game DLL state.
- Falsifiable check: approved dev-loop cold/batch build links with no undefined game-owned symbol from `renderer.cpp`; a shutdown run leaves the cursor unlocked. Proof task `task-proof-5b145c35bd48` stays unverified until that build/run evidence exists.
- Rollback: restore the include + call in `renderer.cpp` and remove the host function; no data or config migration involved.

## Specification alignment

- Spec: `docs/specs/input/host-window-capability.md` Cursor ownership + new 2026-12-09 Decision log entry (decision, rationale, rejected alternatives, falsifiable check).
- Good events: cold target links; `cursor.pointer_clip` with `clip=false` still emitted by the game owner when the game tick releases; cursor usable after window close.
- Bad events: undefined reference to the game setter from `renderer.cpp` at link; cursor trapped after shutdown.

## Exact implementation changes

- `src/host/host-window-registry.h`: declare `mimita::host::releaseResidentCursorClip()`.
- `src/host/host-window-registry.cpp`: implement it with `::ClipCursor(nullptr)` (Win32, `WIN32_LEAN_AND_MEAN`/`NOMINMAX` guarded include).
- `src/renderer/renderer.cpp`: remove `#include "input/input-router.h"`; `shutdown()` now calls `mimita::host::releaseResidentCursorClip()` with an explanatory comment.
- `docs/specs/input/host-window-capability.md`: Decision log entry (above).
- No gameplay, tick, packet, or config behavior changed.

## Validation (local, pre-build)

- `rg "setPointerLock|input-router\.h" src/renderer/renderer.cpp src/host/host-window-registry.cpp src/host/host-window-registry.h` — 0 matches (exit 1).
- `python devscripts/source_manifest.py --check` — passes (resident=42, game=734; renderer resident, input-router game unchanged).
- Header fan-out: `dependency_graph.py --affected src/host/host-window-registry.h` = 3 sources.
- Build notes queued before first save (`00d08d57919d`, `3566b5e66b18`); edit leases taken and committed for all four files.
- Build requests: mine `build-request-531ed3ecb0ef` auto-evaluated to proposed/wait (`build_in_progress`, peer `rpg-windows-shop-drops` `build-request-cdde7404f5d7`); root's approved `build-request-b2c7d5bca140` covers the same paths — exactly one build must run, coordinated by message to root on issue-79cacd8c85d9.
- Brain-check resource gaps for attempts `game-dll-20261209T060900984167Z-3c161b` / `...T061038777201Z-bd385b` were checked first and are already recorded in issue-136d4553ff92; no duplicate appended.

## Build and runtime evidence (post-observer, verified directly)

- Cold EXE attempt `exe-build-20261209T012857-64687a91` (2026-12-09T06:28:57Z–06:29:17Z, 20.057s): compiled `src\host\host-window-registry.cpp`, `src\host\window-host-fallback.cpp`, `src\renderer\renderer.cpp` (Compiled: 3, Skipped: 84), `[LINK] mimita.exe`, `BUILD SUCCESS` in `.dev/build-output.log`; zero `setPointerLock` undefined-reference lines. Artifact `2026-12-09T06:29:17.078611Z`, sha256 `a16aa63f863fd9b6c696e159ee6f1ce5a4079edb5567cff9d51de51b90f61478` (`.dev/builds/2026-12-09T06-29-17.078611Z/build-identity.json`); dev-loop status `build_succeeded`, `stale=False`. Resource sample: mean host CPU 36.617%, peak 54.651%, min free RAM 4,439,162,880 bytes (`.dev/build-timings/exe-build-20261209T012857-64687a91.resource.json`).
- The EXE went through the mode3 cold batch (`request_ids` in build-identity), not coord request `b2c7d5bca140`; root was asked to release that approved request and my proposed duplicate `531ed3ecb0ef`.
- Peer game build `build-request-cdde7404f5d7` failed unrelated at compile (`src/network/server-packets.cpp:3244` ambiguous `enqueueRpgProfileForPlayer`, attempt `game-dll-20261209T061504827927Z-957c24`, 831.764s); game generation stays 1128. Resource evidence for that attempt (peak CPU 100%, min free RAM 70,553,600 bytes, queue wait 794.7s) appended once to issue-136d4553ff92; peer signalled via agent-signal.
- Runtime: pinned run `20261209_063010` (EXE sha above + game gen 1128, tdm-validation, headless) client journal `logs/2026-12-09/20261209_063010/client-01/events.jsonl` shows `cursor.mouse_lock_set` with `locked=false, mode_applied=true`, `cursor.launch_policy` (`cursor_mode=0`), and `game.generation.first_tick` at 2026-12-09T06:30:15Z; dev-loop stop clean (`failures=[]`). Proof task `task-proof-25b90c0282b1` verified **proven** against that event (predicate `locked=False`); earlier proof tasks for `cursor.pointer_clip` remain unverified because that event never fires in the headless run.
- Scope limit: the resident `ClipCursor(nullptr)` release emits no journal event (silent Win32 call) and the headless run's cursor was never clipped (unfocused, `--unlock-cursor`), so the shutdown instant itself is source-verified, not journal-proven.

## Still unverified

- Human level-2 check: visible focused window → pointer lock engaged → close window → cursor free. No human acceptance claimed.
- Coord cleanup by owners: release approved `build-request-b2c7d5bca140` (root) and proposed duplicate `build-request-531ed3ecb0ef`.

## Verification update (root, 2026-12-09, after batch terminal)

- Batch `2026-12-09T06:15:09.279Z-3f74b3a9` cold target **linked successfully** with this fix in tree: attempt `exe-build-20261209T012857-64687a91`, published build `2026-12-09T06:29:17.078611Z:a16aa63f863fd9b6c696e159ee6f1ce5a4079edb5567cff9d51de51b90f61478` (`.dev/builds/2026-12-09T06-29-17.078611Z/mimita.exe`, 22,035,604 bytes). No `InputRouter::setPointerLock` undefined reference. (Same batch's game target failed on an unrelated shop change: `server-packets.cpp:3244` ambiguous `enqueueRpgProfileForPlayer` overload; generation stays 1128.)
- Independent rescan (root): all 42 resident-owner sources contain zero `InputRouter::` references; positive controls pass (game definition `input-router.cpp:352`, game-path reset `whole-game-entry.cpp` `setPointerLock(false)`, host impl `ClipCursor(nullptr)`, renderer no longer includes `input/input-router.h`).
- Pinned isolated runtime: test run `20261209_063010` (new EXE build above + game generation 1128, headless) reached `online`, produced 4,078 client events including `client.window.focus`, and stopped cleanly (client PID exited). Journals: `logs/2026-12-09/20261209_063010/{client-01,server-01}/events.jsonl`.
- Not directly observed: the clip release itself — the resident `ClipCursor(nullptr)` has no journal event by design, and the headless unfocused run never engages a clip (`cursor.clip_suppressed` path). The release is code-verified (unconditional call in `Renderer::shutdown` before `glfwDestroyWindow`); human cursor acceptance after window close remains unclaimed.
- Root's duplicate approved request `build-request-b2c7d5bca140` (same paths) was not started; the batch cold target above is the single covering build.

## Changed source/config paths

| Path | Before | After | Why |
|---|---|---|---|
| `src/renderer/renderer.cpp` | Included game `input-router.h`, called game setter in shutdown | Resident host clip release only | Cold EXE must not reference game-owned symbols |
| `src/host/host-window-registry.h/.cpp` | Resident window handle only | Add `releaseResidentCursorClip()` | Resident owner for the desktop-global Win32 clip |
| `docs/specs/input/host-window-capability.md` | No shutdown ownership decision | 2026-12-09 Decision log entry | Durable record of the split and rejected alternatives |
