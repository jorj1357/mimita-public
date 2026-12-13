# Task

- Task ID: `issue-c260b5d28396` (R-WINDOW-CLOSE-01)
- Session ID: `session-74ea73eca554` (coordination work-session `work-cb7950458bf9`)
- Owner: `mimita-window-close-continuation` (wake `wake-ff6cb7f3e22b`)
- Focus: unblock and independently verify the titlebar-X close fix after the exit-bound edit failed to compile
- Status: runtime proof independently verified against the exact artifact and source hashes; no new close trials were run by this session
- Date, time, timezone: 2026-12-13T20:40:00Z
- Branch: `codex/creative-studio`
- Base commit: `3ebf8a1745a7c9bdfd9872d571c3329c98fe92d8`
- Final commit: not committed

# Pre-existing changes

The resident fix (`src/renderer/renderer.cpp`, `src/host/host-runtime.cpp`,
`src/host/host-runtime.h`) was already committed in `3ebf8a17` by other agents.
`observe-17cb5f` had added an exit-bound tail to `src/main.cpp` and filed
`build-request-1590b8ca9ff2`. This session did not change the hide/stage design,
the watchdogs, or any other agent's files; its only source edit is the exit
primitive on the last line of that tail. `observe-17cb5f` remains the owner of
the three visible close trials and wrote the canonical session changelog
`docs/changelog/2026-12-13-window-titlebar-x-close-issue-c260b5d28396.md`.

# Requested behavior

Verbatim (context `ctx-fb5d61ef690a`): "need to make it so pressing teh X button
on mimtia window = closes not just like mimtia not responign can u do that? make
a issue or find exisitng issue, then fix the problem like u acn change code
nadand stuff like chacnge code like in 1 turn make it so it works and rpove it
works and pressing x doesnt make it just not responing it just clsoes the
window".

# Decision record

## Change: use `std::_Exit(0)` instead of `std::quick_exit(0)` for the bounded close

- Problem and observed evidence: cold attempt
  `exe-build-20261213T145006-fd707ea9` (batch `2026-12-13T19:50:06.385Z-4cc5435e`,
  source generation 96) failed at `src/main.cpp:869:18: error: 'quick_exit' is
  not a member of 'std'`, so no EXE carrying the close fix could publish. The
  first post-fix artifact (`2026-12-13T18-49-22.592833Z`, run
  `20261213_185353`) had already shown the remaining defect: `shutdown.completed`
  at 876 ms but process exit at 8973 ms, outside the 5000 ms budget.
- Options considered:
  1. Keep `std::quick_exit` and force it into scope with an extra include or a
     `-include cmath`-style flag - rejected: the symbol is guarded by
     `_GLIBCXX_HAVE_QUICK_EXIT`, which this MinGW target does not define, so the
     real declaration does not exist; a flag would only move the failure.
  2. Return normally (`return 0`) - rejected: generation static destructors are
     the measured 3-8 s tail that broke the budget.
  3. `std::_Exit(0)` - chosen: declared unconditionally by the same `<cstdlib>`
     and skips static destructors and `atexit` handlers, which is exactly the
     required behavior after the explicit journal/logger flush.
- Why this option: smallest possible unblock, no behavior change beyond the
  exit symbol, and it restores the spec's stated contract that the measured
  budget ends at process exit.
- Falsifiable check: the cold EXE compiles with `[CXX ] src/main.cpp`; three
  visible titlebar-X closes each show close-request -> ordered
  `game.host.shutdown.stage` -> `game.host.shutdown.completed` with
  `total_ms <= budget_ms`, no timeout/watchdog-timeout event, and process exit
  well inside 5000 ms.
- Rollback: restore `std::quick_exit(0)` only if the toolchain gains
  `_GLIBCXX_HAVE_QUICK_EXIT`; otherwise revert to `return 0` and re-open the
  exit-budget question.

# Specification alignment

- Rule: `docs/specs/input/host-window-capability.md`, `R-WINDOW-CLOSE-01`.
- The ownership bullet and the 2026-12-13 decision entry were corrected from
  `std::quick_exit(0)` to `std::_Exit(0)` with the toolchain evidence, so the
  spec still names `src/main.cpp` as the only forced-exit owner and keeps the
  5000 ms close-request-to-process-exit budget.

# Exact implementation changes

## File: `src/main.cpp`

- `std::quick_exit(0)` -> `std::_Exit(0)` in the user-close path, with a
  comment recording that `_GLIBCXX_HAVE_QUICK_EXIT` is undefined here.
- Nothing else changed: the close-request event, the 5000 ms watchdog, the
  flush order (`flushEvents`, `LogManager::shutdown`, `fflush(nullptr)`) and the
  non-close bootstrap-failure path are untouched.

## File: `docs/specs/input/host-window-capability.md`

- Ownership bullet and the 2026-12-13 decision entry now say `std::_Exit` and
  record attempt `fd707ea9` as the evidence for the correction.

# Evidence

## Build

- Failure: `src\main.cpp:869:18: error: 'quick_exit' is not a member of 'std'`
  (`.dev/build-output.log`, attempt `exe-build-20261213T145006-fd707ea9`).
- Header proof: `C:\important\msys64\mingw64\include\c++\16.2.0\cstdlib` declares
  `quick_exit` only under `_GLIBCXX_HAVE_QUICK_EXIT` (lines 64-68, 146-170) and
  `_Exit` unconditionally (lines 71, 213-216).
- Fix build: cold batch `2026-12-13T19:59:19.463Z-346a140a` published artifact
  `2026-12-13T20:29:19.908097Z` (sha `490d7a9c...`, source generation 26,
  worktree `44ceac7d...`, `stale=False`); `[CXX ] src\main.cpp` then
  `BUILD SUCCESS`, `Compiled: 1`, `Skipped: 86`, 17.54 s;
  `build/obj-debug/main.o` 20:29:16Z; `nm -C` shows an undefined `_exit` and no
  `quick_exit`.
- Build note `0afc7473dde9`; spec lease `lease-62885d405931`; code lease
  `lease-8d0e446e067a` (both released).

## Runtime proof (verified, not re-run by this session)

Pinned artifact `2026-12-13T20:29:19.908097Z` (sha `490d7a9c...`), game
generation 1206. Independently re-read journals:

| Run | Client pid | close-request | `window-hidden` | `shutdown.completed` |
|---|---|---|---|---|
| `20261213_203016` | 27684 | 20:30:23.164Z | 0 ms | 266 ms |
| `20261213_203025` | 29948 | 20:30:32.473Z | 0 ms | 982 ms |
| `20261213_203035` | 17576 | 20:30:41.663Z | 0 ms | 1032 ms |
| `20261213_203346` | 11992 | 20:34:25.319Z | 0 ms | 1044 ms |

Every journal has the order `game.client.close-request` -> `window-hidden` ->
`ready-watcher` -> `quiesce` -> `unload-generation` -> `barrier` ->
`release-resources` -> `game.host.shutdown.completed`, monotonic `total_ms`,
`total_ms <= budget_ms` (5000), no `game.host.shutdown.timeout`, no
`game.host.shutdown.watchdog-timeout`, and the journal ends at
`shutdown.completed` (the `_Exit` tail). All four client PIDs and their servers
are gone from the OS.

Proof records `task_proofs` 302 (`game.client.close-request`, run 203025), 304
(`game.host.shutdown.completed total_ms=266`, run 203016) and 305 (run 203346)
are `result=proven`, and their `source_hashes` match the current files:
`src/main.cpp` `0a81cdd5...`, `renderer.cpp` `7e4e8dda...`,
`host-runtime.cpp` `5d65a23b...`.

# Remaining risk

- The external probe numbers reported by `observe-17cb5f` (window gone 27/94/85 ms,
  process exit 347/1058/2225 ms, `IsHungAppWindow` false) are not persisted as
  JSON in the run directories, so they remain the owner's measurement; this
  session verified the journals, source hashes, and process disappearance only.
- Closing during the synchronous startup load can still show Not Responding
  before the close is processed; recorded as a separate limitation.
- No automated close/cursor-clip regression test exists in `devscripts`; the
  acceptance line "existing close/cursor regressions still pass" is unevidenced
  by this session (unknown, not zero).

# Validation

- `python devscripts/changelog.py --validate docs/changelog/2026-12-13/20261213_2040-titlebar-x-exit-primitive-unblock-and-independent-verification.md`
