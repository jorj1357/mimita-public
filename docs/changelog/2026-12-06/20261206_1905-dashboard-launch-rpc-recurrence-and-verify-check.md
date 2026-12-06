// 2026-12-06 14:05 EST
/* purpose
* record the dashboard launch RPC recurrence, the daemon-exit evidence gap,
* the executable post-GUI launch check, and the preserved daemon stderr change
* keep direct observations separate from inference and unknowns
* this file DOES NOT claim a proven daemon exception cause
*/

# Dashboard launch RPC recurrence and executable GUI launch check

# Task

- Task ID: work-2f542697d664
- Session ID: session-eb24e7eb9bc0
- Owner: plan-payload-npc-vertical
- Focus: Dev-loop dashboard launch control path and post-GUI verification
- Summary: Launched MiMITA through the dev-loop dashboard path, verified one healthy launch, traced a recurrence where the daemon's authenticated status RPC failed under build load and the daemon and client exited with code 1, preserved daemon stderr for the next diagnosis, and added `devscripts/verify-launch.py` as the fail-closed post-GUI check.
- Status: Recurrence recorded; daemon exception cause still unknown
- Date, time, timezone: 2026-12-06T19:05:00+00:00
- Branch: codex/creative-studio
- Base commit: 3f73dd6f2cd66568c8627c0e46a86a2fe88794b1
- Final commit: 3f73dd6f2cd66568c8627c0e46a86a2fe88794b1 (no commit requested)

# Pre-existing changes

- `git status --short` shows many unrelated modified/deleted/untracked files owned by other agents and earlier sessions (for example `.tmp.drivedownload/*`, build and coordination state). They were not created or modified by this session and were not reverted.
- The dashboard RPC regression detail and the launch-feedback check section were created by the earlier `dashboard-launch-investigation` session and remain uncommitted; this session appended to them.

# Requested behavior

Use the on-screen dashboard path to launch MiMITA, trace why it is not
working, record exactly what broke and how it was fixed in accumulated
knowledge, and add a test that runs after every GUI test to prove the launch
path is not broken.

# Decision record (required for every source or config change)

## Decision: preserve daemon stdout/stderr when the watcher restarts it
- Problem and observed evidence (run/issue link): daemon PIDs 11352, 9664, and earlier 22996 exited code 1 with `cause unknown`; the watcher started them with `stdout=DEVNULL, stderr=STDOUT`, so no traceback existed. See issue `issue-601b415c9ecc` and `.dev/last-dev-loop-exit.json`.
- Options considered:
  1. Reproduce the daemon exit under a synthetic build - rejected because competing with active agents would break the one-build-at-a-time rule while the host was already saturated by real work.
  2. Add a daemon-side exception hook that writes a separate crash file - deferred because it touches the daemon hot path and needs its own review; the watcher sink recovers the same traceback with a smaller change.
  3. Make the watcher append daemon output to `.dev/dev-loop-console.log` (the same sink `dev-loop.py` uses for detached daemons) - chosen.
- Why this option: it is a one-file, behavior-neutral change that turns the next daemon exit from `cause unknown` into a real traceback.
- Falsifiable check (event or metric that proves it worked): after the watcher restarts with this code, a daemon exit with code 1 leaves a Python traceback in `.dev/dev-loop-console.log` with a timestamp after the restart.
- Rollback: `git checkout -- devscripts/dev-loop-watch.py`.

## Decision: make the post-GUI launch check executable and fail-closed
- Problem and observed evidence (run/issue link): the earlier check was a manual six-step list; it passed once and then missed that the client and daemon exited minutes later. On 2026-12-06 the run `20261206_183901` was healthy at launch and dead by 18:43; run `20261206_184657` was healthy at 18:47 and its journals were stale by 18:52.
- Options considered:
  1. Keep the manual checklist only - rejected because it depends on a human noticing stale rows and cannot be run consistently after every GUI test.
  2. Put the check inside the game client - rejected because the launch path is dev-loop/Tk owned, not game code, and a dead client cannot report its own death.
  3. Add a standalone `devscripts/verify-launch.py` that reads the launch report, stages, run manifest, processes, window list, and journals and exits nonzero on any failure - chosen.
- Why this option: it fails closed on exactly the observed failure modes (RPC timeout, missing stage, stale manifest, dead PID, absent window, missing post-launch snapshot) without touching runtime behavior.
- Falsifiable check (event or metric that proves it worked): on the dead runs it exits 1 with the failing checks named; on a fresh healthy launch it exits 0 with all checks passing.
- Rollback: delete `devscripts/verify-launch.py` and the two documentation references.

## Decision: record the recurrence in the existing regression entry
- Problem and observed evidence (run/issue link): three daemon code-1 exits in 24 minutes, each after a run of authenticated status-RPC failures during a saturated game-DLL build; the existing entry still said `OPERATIONAL RECOVERY VERIFIED ONCE`.
- Options considered:
  1. Create a new issue/entry - rejected because it is the same failure signature and the issue is owned by another agent; duplicates were explicitly discouraged.
  2. Append the recurrence, labeled direct/inference/unknown, to the existing entry and issue - chosen.
- Why this option: preserves one append-only record and keeps the debate on the owning issue.
- Falsifiable check: the entry names the exact daemon PIDs, timestamps, exit codes, build failure, and the unresolved items.
- Rollback: do not delete; append a correction if later evidence changes the interpretation.

# Specification alignment

- Current specification paths: `docs/specs/dev-loop/launch-feedback.md`; `docs/specs/dev-loop/dev-loop.md`; `docs/regressions/dev-loop/README.md`.
- Exact requirements: a successful launch requires a complete stage timeline, matching server/client identity, connection, map, mode, first frame, and events; an RPC timeout must not be reported as a game startup failure.
- Why the change follows the specification: `verify-launch.py` requires the terminal stage, matching build identity, live PIDs, a visible window, a post-launch snapshot, and fresh journals, and it reports the daemon RPC separately.
- Conflicts or decisions: none. The daemon exception cause and whether the client exit follows the daemon exit remain unknown.

# Exact implementation changes

## File: `devscripts/dev-loop-watch.py`

- Lines/functions/headings: `DAEMON_LOG_PATH`; `start_daemon`.
- Old content or behavior: the watcher started the daemon with `stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT`, discarding any traceback.
- New content or behavior: it appends daemon output to `.dev/dev-loop-console.log` and closes its own copy of the handle after spawn.
- Reason: make the next daemon exit diagnosable.
- Why unrelated behavior is preserved: the daemon arguments, creation flags, lock handling, and health policy are unchanged.

## File: `devscripts/verify-launch.py`

- Lines/functions/headings: new `Checker`, `pid_alive`, `visible_windows`, `probe_daemon_status`, `verify`.
- Old content or behavior: no executable post-GUI check existed.
- New content or behavior: checks the authenticated daemon status RPC, fresh terminal launch stages (server start or reuse), online manifest with matching build ID and fresh journals, live PIDs, a visible titled client window, a post-launch `network.client.snapshot.applied`, and exits 1 on any failure; `--json`, `--launch-dir`, `--max-age-seconds`, `--max-event-age-ms`, and `--rpc-timeout` are supported.
- Reason: the user asked for a test to run after every GUI test.
- Why unrelated behavior is preserved: it is read-only and runs no process control.

## File: `docs/regressions/dev-loop/dashboard-control-rpc-REG-2026-12-06.md`

- Lines/functions/headings: status line; new `Recurrence 2026-12-06T18:39-18:43Z` section; `Automated check`.
- Old content or behavior: one recovered launch and a manual repeat checklist.
- New content or behavior: adds the recurrence evidence, labeled inference/unknowns, the stale-run-state observation, the later daemon exits, and the executable check.
- Reason: accumulated knowledge with exact failure signatures.
- Why unrelated behavior is preserved: earlier sections are unchanged.

## File: `docs/specs/dev-loop/launch-feedback.md`

- Lines/functions/headings: `GUI launch regression check`.
- Old content or behavior: required the manual check only.
- New content or behavior: names `python devscripts/verify-launch.py` as the executable form.
- Reason: keep the contract and the tool in sync.
- Why unrelated behavior is preserved: the acceptance criteria are unchanged.

## File: `docs/regressions/dev-loop/README.md`

- Lines/functions/headings: Entry 33 status and summary.
- Old content or behavior: `OPERATIONAL RECOVERY VERIFIED ONCE`.
- New content or behavior: states the recurrence, the three daemon exits, the preserved stderr, and the executable check.
- Reason: keep the index honest.
- Why unrelated behavior is preserved: other entries are untouched.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `devscripts/dev-loop-watch.py` | daemon stderr discarded | daemon output appended to `.dev/dev-loop-console.log` | diagnose the next code-1 exit | `git checkout -- devscripts/dev-loop-watch.py` |
| `devscripts/verify-launch.py` | absent | executable fail-closed post-GUI check | user-requested repeatable test | `Remove-Item -LiteralPath 'devscripts/verify-launch.py'` |
| `docs/regressions/dev-loop/dashboard-control-rpc-REG-2026-12-06.md` | one recovery + manual checklist | recurrence evidence + automated check | accumulated knowledge | do not delete; append corrections |
| `docs/specs/dev-loop/launch-feedback.md` | manual check reference | names the executable check | keep contract in sync | `git checkout -- docs/specs/dev-loop/launch-feedback.md` (preserves the earlier uncommitted section only if re-applied) |
| `docs/regressions/dev-loop/README.md` | Entry 33 recovery-once status | recurrence status | honest index | `git checkout -- docs/regressions/dev-loop/README.md` |
| `docs/changelog/2026-12-06/20261206_1905-dashboard-launch-rpc-recurrence-and-verify-check.md` | absent | this record | session history | do not delete; append a correction |

# Contract / ABI changes

- Contract: none.
- Version bump: none.
- Compatibility: unchanged.
- Reverse: not applicable.

# State / schema changes

- Domain: none.
- Old schema: none.
- New schema: none.
- Migration: none.
- Reverse: not applicable.

# Deleted paths

- Path: none.
- Before: not applicable.
- Why: not applicable.
- Reverse: not applicable.

# Diagnostics

- Owner/category: dev-loop watcher and launch coordinator.
- Input: authenticated daemon status response, launch report stages, run manifest, process and window identity, journals.
- Decision: report RPC failure separately from game startup failure; require a fresh terminal stage and live evidence.
- Output: watcher health lines, daemon exit report, launch report, run manifest, and `verify-launch.py` PASS/FAIL lines.
- Failure or rejection reason: authenticated status request failed; daemon exited code 1; client exited code 1.
- Rate limiting: the watcher's existing cadence; no new polling loop was added.

# Validation

- Focused skill paths and results: none loaded; `docs/specs/dev-loop/launch-feedback.md` and the regression entry were the governing documents.
- Tests and exact commands: `python -m unittest devscripts.quality.test_dev_loop_watch -v` -> 10 tests OK. `python devscripts/verify-launch.py` on the dead run `20261206_184657` -> exit 1 with `run-manifest`, `processes`, and `window` FAIL. `python devscripts/verify-launch.py --launch-dir .dev/launch-reports/2026-12-06T18-39-01.411Z` -> exit 1 with five FAIL checks. A fresh launch was requested through `python devscripts/dev-loop.py --request launch`; its result is recorded under Measured evidence.
- Build status: the launch path rebuilt the EXE (45 TUs, run `20261206_185832`) because the source was stale; this went through the root dev-loop only. A concurrent game-DLL build by another agent failed compiling `src/audio/music-manager.cpp`; that failure is not this session's change.
- Runtime or hot-reload evidence: run `20261206_183901`, launch `2026-12-06T18:39:01.411Z`, build ID `2026-12-06T18:38:57.817489Z:825327c9cfaa6fd69260dc740c1542e06f8aff06247156275352d2b51563a916`, server PID 30740, client PID 29224, visible `mimita.exe` window, `network.client.snapshot.applied` in `logs/2026-12-06/20261206_183901/client-01/events.jsonl`.
- Output files: regression detail, issue discussion entry, and this changelog.

# Measured evidence

- Before values: the 18:13 launch had one success; by 18:31 the daemon had 152 consecutive authenticated RPC failures and exited code 1.
- After values: the 18:39 launch reached `complete/succeeded` in 11.5 s and was healthy with a visible window; by 18:43 the client's last event was 18:42:56.452Z, the client exited code 1, and daemon PID 11352 exited code 1. Daemon 9664 repeated 64 RPC failures and exited code 1 at 18:55:00Z.
- Timestamps: RPC failure windows 18:40:35-18:42:55Z and up to 18:53:54Z; build failure 18:42:56.464Z.
- Tick/frame/network measurements: host CPU 98-100%, minimum available memory 596 MB during the build (build postmortem); no gameplay-quality metric was claimed.

# Regression review

- Regression entry appended: yes, Entry 33 detail updated.
- Why this is or is not a confirmed regression: the RPC failures, code-1 exits, and client exit are directly observed and repeated. The daemon exception cause is not proven, so it is not presented as a fixed defect.
- Related regression paths: `docs/regressions/dev-loop/dashboard-control-rpc-REG-2026-12-06.md`; `docs/regressions/dev-loop/process-scan-fallback-REG-2026-11-21.md`.

# Human acceptance

- Visual review: the 18:39 launch had a visible `mimita.exe` window; the later window state was checked programmatically.
- Gameplay review: not assessed.
- Multiplayer review: local matching server/client only.
- Still unverified: the daemon exception cause, whether the client exit is caused by the daemon exit, and whether a longer stability window passes under build load.

# Agent handoff context

- Owner: rl-physics-handoff owns `issue-601b415c9ecc`; plan-payload-npc-vertical made these edits and holds the leases at writing time.
- Focus: daemon RPC starvation under build load and the daemon code-1 exit.
- Files to check: `devscripts/dev-loop-watch.py`; `devscripts/verify-launch.py`; `docs/regressions/dev-loop/dashboard-control-rpc-REG-2026-12-06.md`; `.dev/last-dev-loop-exit.json`; `.dev/dev-loop-watch-22564.log`; `.dev/dev-loop-console.log`.
- What another agent should not redo: the 18:39 launch trace and the 18:43/18:55 daemon exit correlation.
- Next exact step: after the watcher restarts with the stderr sink, reproduce a daemon exit under a real build and read the traceback from `.dev/dev-loop-console.log`; fix the owning exception, then rerun `python devscripts/verify-launch.py`.

# Automatic evidence

- Branch/base/final: codex/creative-studio / 3f73dd6f2cd66568c8627c0e46a86a2fe88794b1 / 3f73dd6f2cd66568c8627c0e46a86a2fe88794b1 (no commit requested)
- Git status: captured below
- Diff stat: captured below
- Build identity: `2026-12-06T18:38:57.817489Z:825327c9cfaa6fd69260dc740c1542e06f8aff06247156275352d2b51563a916` at the 18:39 launch
- Generation: source 5 at the 18:38 EXE publish
- Artifact: `.dev/builds/2026-12-06T18-38-57.817489Z/mimita.exe`
- Journal path: `logs/2026-12-06/20261206_183901/client-01/events.jsonl` and `logs/2026-12-06/20261206_183901/server-01/events.jsonl`
- Session ID: session-eb24e7eb9bc0

# How to reverse

- Uncommitted source file: `git checkout -- <file>`
- Deleted file: `git restore --source=<base> -- <file>`
- Committed change: `git revert <commit>`
- Generated file: rerun its generator
- ABI/state/schema change: restore the old generation and state backup; do not
  assume a migration reverse is automatic.
- Reverse only files touched by this session. Preserve pre-existing changes.

# Related feature record

- Feature path: `issue-601b415c9ecc` (owned by rl-physics-handoff)

## Captured git state

```text
 M devscripts/dev-loop-watch.py
 M docs/specs/dev-loop/launch-feedback.md
 M docs/regressions/dev-loop/README.md
?? devscripts/verify-launch.py
?? docs/regressions/dev-loop/dashboard-control-rpc-REG-2026-12-06.md
(plus many unrelated pre-existing changes not listed)
```

## Captured diff stat

```text
 devscripts/dev-loop-watch.py           | 13 ++++++++++++-
 docs/specs/dev-loop/launch-feedback.md | 24 ++++++++++++++++++++++++
```

## Captured changed paths

```text
devscripts/dev-loop-watch.py
devscripts/verify-launch.py
docs/regressions/dev-loop/dashboard-control-rpc-REG-2026-12-06.md
docs/regressions/dev-loop/README.md
docs/specs/dev-loop/launch-feedback.md
docs/changelog/2026-12-06/20261206_1905-dashboard-launch-rpc-recurrence-and-verify-check.md
```
