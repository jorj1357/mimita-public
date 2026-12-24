# Pending batch build and dev-loop control-endpoint investigation

- Session ID: devloop-build-investigator
- Date, time, timezone: 2026-12-24T04:30:00+00:00
- Branch: current shared checkout (no source/config edits by this session)
- Focus: issue-80dfb9ab9c5c, issue-e3ffc99a9dd8

## Task

Run the approved pending MiMITA shared batch (`build-request-e2c6ae600ae7`,
generation 86) through the root dev-loop, report the build result, and
investigate why the batch did not auto-build and why the earlier `batch-build`
seal/control path failed in the Codex/ChatGPT shell while root dev-loop
processes stayed alive.

## Summary

- Root dev-loop stack was healthy: dashboard PID 5876, root watchdog PID 27644,
  daemon PID 21276 (started 2026-12-23T22:19:41.604Z) listening on
  `127.0.0.1:52244` for run `20261224_013036`.
- Sealed the pending batch once with
  `python devscripts/dev-loop.py --request batch-build --json` at
  2026-12-24T04:18:02Z: accepted and queued request
  `2026-12-24T04:18:02.165Z-0be36b56`.
- Build attempt `game-dll-20261224T041802484665Z-6554ae` failed in
  `pre_worker` at 04:18:04.294Z: `disk_low: 930 MB free, need 2048 MB after
  auto-prune`. No compiler/linker ran; no new game DLL generation was
  published. Latest published generation remains 1548; batch generation 86
  remains pending.
- Configured trigger mode is Mode 3 `batch` (`build_trigger_mode="batch"`,
  `MIMITA_BUILD_TRIGGER_MODE` unset): saved compiler inputs intentionally do
  not auto-build; they wait for an explicit `--request batch-build` seal
  (`devscripts/dev-loop.py:1524-1530`, `5189-5238`,
  `docs/specs/dev-loop/dev-loop.md` Mode 3).
- Earlier 03:47–03:57Z failure was not the root daemon being down. Temporary
  watchers/daemons launched from the ChatGPT/Codex Luna 6 Medium shell
  (MXC sandbox) saw root daemon 21276 as absent (including WinError 5 handle
  access), spawned replacements 31592/21912/21216/27860 that disappeared, and
  produced connect timeouts (`socket timeout: timed out`) while root watchdog
  27644 kept authenticating healthy daemon 21276 and at 03:57:33Z restored the
  lock to 21276.
- OpenCode/DeepSeek shell (`deepseek-v4.1-flash`, opencode-pty -> pwsh) had
  direct loopback and process visibility; its 04:18 command was accepted by
  daemon 21276.

## Build retry

- User requested triggering the build again after disk space was restored
  (~15.9 GB free).
- Root dev-loop accepted `python devscripts/dev-loop.py --request batch-build`
  at 2026-12-24T04:38:52Z as request `2026-12-24T04:38:52.662Z-0dba926f`
  sealing batch generation 96 (13 paths, note `31b1349bbb85`).
- Attempt `game-dll-20261224T043852966475Z-2ef550` **succeeded**: compiled 99,
  skipped 694, failed 0; published generation **1549**
  (`build\game\generation-1549\game-g1549.dll`) at 2026-12-24T04:56:02.068Z.
- Duration 1028.551 s (compile 980.596 s, link 5.142 s, queue wait max
  953.349 s). Host CPU mean 79.18%, peak 100%, min available memory 498.3 MB.
  Header fanout: `src/gamemode/map-config.h` affects 85 sources.
- Postmortem embedded in
  `.dev/build-timings/game-dll-20261224T043852966475Z-2ef550.json`.
- Build/compile/link/publish evidence only; no runtime proof claimed.

## Evidence

- Production control events:
  `logs/2026-12-24/20261224_013036/dev-loop/events.jsonl`
- State and diagnostics: `.dev/state.json`,
  `.dev/last-dev-loop-unresponsive.json`, `.dev/dev-loop-watch.json`
- Exit reports: `.dev/exit-reports/daemon-21276-20261224T035033768140Z.json`,
  `daemon-31592-20261224T035240939819Z.json`,
  `daemon-21912-20261224T035611321661Z.json`,
  `daemon-21216-20261224T035622107029Z.json`,
  `daemon-21216-20261224T035627788181Z.json`,
  `daemon-27860-20261224T035632247476Z.json`,
  `daemon-27860-20261224T035637957644Z.json`
- Watcher logs: `.dev/dev-loop-watch-34340.log`,
  `.dev/dev-loop-watch-35072.log`, `.dev/dev-loop-watch-21736.log`,
  `.dev/dev-loop-watch-22472.log`, `.dev/dev-loop-watch-27644.log`
- Build postmortem (embedded):
  `.dev/build-timings/game-dll-20261224T041802484665Z-6554ae.json`
- Runtime/session comparison: `~/.local/share/opencode/opencode.db`
  (`session_v2`), `~/.codex/config.toml`, `~/.codex/sqlite/codex.db`
  (`local_thread_catalog`), `~/.codex/.sandbox/sandbox.2026-12-24.log`
- Issue records: appended recurrence/plan to `issue-80dfb9ab9c5c`; recorded
  failed build attempt on `issue-e3ffc99a9dd8`.

## Decision record

### Change: Seal pending batch once and record control-path investigation instead of editing dev-loop source

- Problem and observed evidence: Pending Mode 3 batch generation 86 needed an
  explicit seal; the prior seal failed from the Codex shell with control
  timeouts while root daemon PID 21276 was alive and healthy on port 52244.
  The fresh seal was accepted and queued, then the build failed pre-worker on
  disk space (930 MB free, need 2048 MB).
- Options considered:
  1. Implement a broad dev-loop watcher/sandbox redesign now - rejected
     because it changes shared build/process authority and needs an owner/spec
     scope decision; the issue also already has an open in-review design path.
  2. Retry the build immediately after the disk-space failure - rejected
     because C: has only ~293 MB free; the dev-loop admission gate requires
     2048 MB after auto-prune, so no compiler can start safely.
  3. Seal the pending batch through the root dev-loop once, report the exact
     failure, append evidence/plan to the existing issue, and leave source
     unchanged - chosen because it follows the user's build authorization and
     preserves shared authority while documenting the control-path defect.
- Why this option: It proved the configured control path works from the
  OpenCode/DeepSeek environment, captured the actual build blocker
  (disk_low), and separated runtime/environment differences from model
  capability without making an unscoped shared-code change.
- Falsifiable check: The dev-loop journal contains `dev-loop.control`
  `accepted` for request `2026-12-24T04:18:02.165Z-0be36b56`, batch sealed
  generation 86, failed attempt `game-dll-20261224T041802484665Z-6554ae` with
  `disk_low`, no new generation published, and issue-80dfb9ab9c5c contains the
  recurrence evidence and plan; any missing item would falsify this record.
- Rollback: No source/config changes to roll back. This changelog and the
  append-only issue suggestions are the only repository records added.

## Validation

- `python devscripts/changelog.py --validate <this file>` (run below).
- No runtime proof is claimed: the build did not compile or publish, and no
  live game behavior was exercised.
