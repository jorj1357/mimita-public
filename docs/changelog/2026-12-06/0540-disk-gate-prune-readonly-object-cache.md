# Disk-gate auto-prune: clear ReadOnly attributes and obsolete object caches

## Date

2026-12-06

## Agent

`codex-loop-watch-repair`

## Session

- Wake: `wake-22d93787f674`, context `ctx-3fcfc20e19ac`
- Issue: `issue-1198a47be544` (build-friction)
- No DLL build and no run started; the shared build was already running with
  `npc-server-perf`'s request.

## Summary

The whole-game DLL build failed in 8.7 s with
`disk_low: 1344 MB free, need 2048 MB after auto-prune`. The low-disk recovery
path could not reclaim anything because Windows marks old generations, log date
directories, and snapshot trash `ReadOnly`; `shutil.rmtree` stops with
`[WinError 5] Access is denied` and every caller swallowed or ignored it
(73 `snapshot.cleanup.failed` rows in attempt
`game-dll-20261206T051730974074Z-786cf2`).

The change adds one shared owner, `devscripts/build_cache.py`:

- `remove_tree()` clears the ReadOnly attribute with `os.chmod` and retries the
  failed operation once; anything still blocked is returned as
  `"<path> (<attributes>): <error>"` instead of being silently dropped.
- `prune_object_caches()` removes `build/game/objects/<flags-identity>`
  directories that `ready.json`/`current.json` do not reference, never touches
  `<identity>.bak-*` quarantines, and reports current/kept/quarantined/blocked.

`devscripts/dev_loop/game_build.py` uses the shared helper in snapshot cleanup,
generation prune, log prune, and the synchronous low-disk prune, and now also
prunes obsolete object identities under disk pressure. If the gate still
refuses, the failure names the blocked paths with attributes and the exact
PowerShell `SetAttributes` remedy. `devscripts/prune-builds.py` gains
`--objects`/`--objects-only` and reports blocked paths with attributes.
`devscripts/quality/test_game_build_snapshot.py` covers read-only tree removal,
the synchronous snapshot-trash path, object-cache retention, and the blocked
detail.

## Evidence

- Attempt journal `.dev/build-timings/game-dll-20261206T051730974074Z-786cf2.jsonl`:
  73 `snapshot.cleanup.failed` rows, first errors on
  `.dev/build-snapshot-trash/<snapshot>/source/...` with `[WinError 5] Access is
  denied`, then `build.failed disk_low: 1344 MB free...`.
- Live attributes: `logs/2026-12-05` and `build/game/generation-946..976` are
  `ReadOnly, Directory`; `build/game/objects/7c60d17ffcf193fb` is
  `ReadOnly, Directory`; three `b10e3a31b3ae8637.bak-*` quarantines total 4.04 GB.
- Direct reproduction: a read-only directory makes `shutil.rmtree` fail at
  `os.rmdir` with the same WinError 5 path shape; a read-only file fails at
  `os.unlink`.
- `python -m unittest devscripts.quality.test_game_build_snapshot -v` -> 29
  tests OK; `devscripts.quality.test_game_build_timeout_classification` -> 6 OK.
- `python devscripts/prune-builds.py --objects-only --dry-run` ->
  `current=['7c60d17ffcf193fb'] removed=[] kept=['7c60d17ffcf193fb']
  quarantined=[b10e3a31b3ae8637.bak-20261127-0400,
  b10e3a31b3ae8637.bak-20261128T174023Z, b10e3a31b3ae8637.bak-20261128T235723Z]`.
- Disk at check time: 5.21 GB free on C:.

## Changed paths

| Path | Change |
| --- | --- |
| `devscripts/build_cache.py` | new shared ReadOnly-safe cleanup and object-cache retention |
| `devscripts/dev_loop/game_build.py` | shared helper in every prune; object identities under low disk; actionable `disk_low` detail |
| `devscripts/prune-builds.py` | `--objects`/`--objects-only`; blocked paths reported with attributes |
| `devscripts/quality/test_game_build_snapshot.py` | read-only removal, snapshot trash, object retention, blocked-detail tests |

# Decision record

Problem: the disk gate's auto-prune reclaims nothing on `ReadOnly` artifacts,
so a build fails even though old generations, log dates, snapshot trash, and
obsolete object identities are prunable. Callers also discarded the error, so
the failure message could not say what blocked the prune.

Options considered:

- **Patch each `shutil.rmtree` call site with its own `onerror`/`onexc`
  handler.** Rejected because duplicating the retry and reporting logic in the
  dev-loop and `prune-builds.py` would let the two drift.
- **Clear attributes once with an external `attrib -R` pass before pruning.**
  Rejected because the recorded evidence shows `cmd attrib -R` does not clear
  these directories while `[System.IO.File]::SetAttributes` does; shelling out
  also adds a process per path and still needs error collection.
- **Delete only logs/generations.** Rejected because the 4.1 GB of obsolete
  flags-identity object caches was the largest recoverable block and the issue
  explicitly asks for it to be listed and pruned while `.bak` quarantines stay.
- **Parse `current.json` for the protected identity.** Chosen over protecting
  every identity that has a generation: object caches are a speed cache, not a
  rollback artifact, and the published manifests name the only identity a
  build can reuse today.

Chosen: one shared `devscripts/build_cache.py` with `remove_tree()` (chmod +
single retry + attributed errors) and `prune_object_caches()` (protect the
manifest identity and every `.bak-*`, remove the rest only under disk
pressure), wired into the low-disk path and the manual prune tool.

Why this option: it fixes every failing call site with one implementation,
keeps the current cache and quarantines intact, and turns a silent skip into an
actionable message.

Durable decision: `docs/specs/dev-loop/dev-loop.md` Decision log, 2026-12-06
entry.

Falsifiable check: with a read-only directory inside snapshot trash, the
synchronous prune removes it and reports no blocked path (test
`test_synchronous_snapshot_prune_clears_readonly_trash`); with an obsolete
object identity plus a `.bak` and the current identity, only the obsolete one
is removed (`test_object_cache_prune_keeps_current_and_quarantine`). The next
real low-disk build must either start after the auto-prune or name the blocked
paths and the remedy in `build.failed`.

## Not proven

The end-to-end proof expectation (a real build starting after an automatic
prune with before/after free space) is not reproduced here: C: had 5.21 GB free,
a shared build for another agent was running, and forcing the disk-low path
would need either artificial low disk on the shared host or a fake build
request. The running daemon also still has the pre-change code loaded; the
watchdog defers its controlled replacement while the live run
`20261206_020520` is present, so the fix activates on the next daemon restart.
Unit, real-filesystem, and dry-run evidence is recorded above; the runtime
proof stays open with the issue.

## Files

- `devscripts/build_cache.py` (new)
- `devscripts/dev_loop/game_build.py`
- `devscripts/prune-builds.py`
- `devscripts/quality/test_game_build_snapshot.py`
