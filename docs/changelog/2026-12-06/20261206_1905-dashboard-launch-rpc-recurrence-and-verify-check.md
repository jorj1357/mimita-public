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
- Summary: Launched MiMITA through the dev-loop dashboard path, verified healthy launches, traced a recurrence where the daemon's authenticated status RPC failed under build load and the daemon exited with code 1, saw a later client exit with heap corruption, preserved daemon stderr for the next diagnosis, and extended `devscripts/check-dashboard-launch.py` with daemon-RPC, PID-liveness, and freshness checks as the fail-closed post-GUI check.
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

## Decision: extend the existing post-GUI launch check instead of adding a second one
- Problem and observed evidence (run/issue link): `devscripts/check-dashboard-launch.py` already existed and had been used at 18:46, but it trusted the manifest's cached `state: online` and did not check daemon RPC health, PID liveness, or evidence freshness. On 2026-12-06 run `20261206_183901` was healthy at launch and dead by 18:43; run `20261206_184657` was healthy at 18:47 and its journals were stale by 18:52; run `20261206_190303` launched at 19:03 and its client crashed at 19:13 with heap corruption while the manifest still said online.
- Options considered:
  1. Keep the manual checklist only - rejected because it depends on a human noticing stale rows and cannot be run consistently after every GUI test.
  2. Add a second standalone verifier - rejected because it duplicates the existing owner and splits the acceptance rules across two scripts.
  3. Extend the existing `devscripts/check-dashboard-launch.py` with an authenticated daemon status probe, PID liveness, and journal/manifest freshness - chosen.
- Why this option: one owner keeps the launch, evidence, and fail-closed rules together, and the additions target exactly the observed blind spots without touching runtime behavior.
- Falsifiable check (event or metric that proves it worked): `--check-only` on the dead 19:03 run exits 1 naming the dead client PID, absent window, stale manifest, and refused daemon RPC; the focused unit tests pass.
- Rollback: `git checkout -- devscripts/check-dashboard-launch.py devscripts/quality/test_check_dashboard_launch.py`.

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
- Why the change follows the specification: `check-dashboard-launch.py` requires the terminal stage, matching build identity, live PIDs, a visible window, a post-launch snapshot, and fresh journals, and it reports the daemon RPC separately.
- Conflicts or decisions: none. The daemon exception cause and whether the client exit follows the daemon exit remain unknown.

# Exact implementation changes

## File: `devscripts/dev-loop-watch.py`

- Lines/functions/headings: `DAEMON_LOG_PATH`; `start_daemon`.
- Old content or behavior: the watcher started the daemon with `stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT`, discarding any traceback.
- New content or behavior: it appends daemon output to `.dev/dev-loop-console.log` and closes its own copy of the handle after spawn.
- Reason: make the next daemon exit diagnosable.
- Why unrelated behavior is preserved: the daemon arguments, creation flags, lock handling, and health policy are unchanged.

## File: `devscripts/check-dashboard-launch.py`

- Lines/functions/headings: `parse_utc`, `pid_alive`, `probe_daemon_status`, `last_event_wall_time`, `validate_evidence`, `gather_and_validate`, `main`.
- Old content or behavior: validated the launch report, stages, manifest `state`, snapshot events, and window, but not daemon RPC health, PID liveness, or evidence freshness.
- New content or behavior: adds an authenticated daemon status probe, server/client PID liveness, and journal/manifest freshness with `--rpc-timeout` and `--max-event-age-ms`; `--check-only` remains read-only.
- Reason: the observed failures were stale manifest rows and a dead client while the report stayed green.
- Why unrelated behavior is preserved: the launch request, stage requirements, snapshot scan, and window check are unchanged.

## File: `devscripts/quality/test_check_dashboard_launch.py`

- Lines/functions/headings: `DashboardLaunchCheckTests`.
- Old content or behavior: 11 evidence-rule tests.
- New content or behavior: 15 tests, adding daemon-RPC failure, dead client PID, stale journal, and fresh-live-evidence cases.
- Reason: prove the new fail-closed rules.
- Why unrelated behavior is preserved: existing cases are unchanged.

## File: `docs/regressions/dev-loop/dashboard-control-rpc-REG-2026-12-06.md`

- Lines/functions/headings: status line; new `Recurrence 2026-12-06T18:39-18:43Z` section; `Automated check`.
- Old content or behavior: one recovered launch and a manual repeat checklist.
- New content or behavior: adds the recurrence evidence, labeled inference/unknowns, the stale-run-state observation, the later daemon exits, and the executable check.
- Reason: accumulated knowledge with exact failure signatures.
- Why unrelated behavior is preserved: earlier sections are unchanged.

## File: `docs/specs/dev-loop/launch-feedback.md`

- Lines/functions/headings: `GUI launch regression check`.
- Old content or behavior: required the manual check only.
- New content or behavior: names `python devscripts/check-dashboard-launch.py` as the executable form.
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
| `devscripts/check-dashboard-launch.py` | manifest-state-only evidence | adds daemon RPC, PID liveness, and freshness checks | user-requested repeatable test | `git checkout -- devscripts/check-dashboard-launch.py` |
| `devscripts/quality/test_check_dashboard_launch.py` | 11 tests | 15 tests | prove the new rules | `git checkout -- devscripts/quality/test_check_dashboard_launch.py` |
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
- Output: watcher health lines, daemon exit report, launch report, run manifest, and `check-dashboard-launch.py` PASS/FAIL lines.
- Failure or rejection reason: authenticated status request failed; daemon exited code 1; client exited code 1.
- Rate limiting: the watcher's existing cadence; no new polling loop was added.

# Validation

- Focused skill paths and results: none loaded; `docs/specs/dev-loop/launch-feedback.md` and the regression entry were the governing documents.
- Tests and exact commands: `python -m unittest devscripts.quality.test_dev_loop_watch -v` -> 10 tests OK. `python -m unittest devscripts.quality.test_check_dashboard_launch -v` -> 15 tests OK. `python devscripts/check-dashboard-launch.py --check-only` on the dead 19:03 run -> exit 1 naming the dead client PID, absent window, stale manifest (270.6s), and refused daemon RPC (PID 28136). A launch was requested through `python devscripts/dev-loop.py --request launch`; the dev-loop rebuilt the EXE and launched run `20261206_190303` at 19:03.
- Build status: the launch path rebuilt the EXE (45 TUs, run `20261206_185832`, `BUILD SUCCESS`, compiled 20, skipped 67, 262 s) because the source was stale; this went through the root dev-loop only. Concurrent game-DLL builds by other agents failed (compile `src/audio/music-manager.cpp`; later `packet_registry_codegen.py`); those failures are not this session's change.
- Runtime or hot-reload evidence: run `20261206_183901`, launch `2026-12-06T18:39:01.411Z`, build ID `2026-12-06T18:38:57.817489Z:825327c9cfaa6fd69260dc740c1542e06f8aff06247156275352d2b51563a916`, server PID 30740, client PID 29224, visible `mimita.exe` window, `network.client.snapshot.applied` in `logs/2026-12-06/20261206_183901/client-01/events.jsonl`. Later run `20261206_190303` (launch `2026-12-06T19:03:03.564Z`, client PID 29888) also launched with a visible window and snapshots, then its client exited at 19:13:37 with `0xC0000374` heap corruption.
- Output files: regression detail, issue discussion entry, and this changelog.

# Measured evidence

- Before values: the 18:13 launch had one success; by 18:31 the daemon had 152 consecutive authenticated RPC failures and exited code 1.
- After values: the 18:39 launch reached `complete/succeeded` in 11.5 s and was healthy with a visible window; by 18:43 the client's last event was 18:42:56.452Z, the client exited code 1, and daemon PID 11352 exited code 1. Daemon 9664 repeated 64 RPC failures and exited code 1 at 18:55:00Z. The 19:03 client ran about 10 minutes and then exited at 19:13:37.721Z with `0xC0000374` (heap corruption); daemon 28136 then showed 46 consecutive RPC failures by 19:15.
- Timestamps: RPC failure windows 18:40:35-18:42:55Z, up to 18:53:54Z, and 19:15Z; build failure 18:42:56.464Z; heap-corruption exit 19:13:37.721Z.
- Tick/frame/network measurements: host CPU 98-100%, minimum available memory 596 MB during the build (build postmortem); no gameplay-quality metric was claimed.

# Regression review

- Regression entry appended: yes, Entry 33 detail updated.
- Why this is or is not a confirmed regression: the RPC failures, code-1 exits, and the client heap-corruption exit are directly observed and repeated. The daemon exception cause and the heap-corruption cause are not proven, so neither is presented as a fixed defect. The heap-corruption signature matches earlier NPC/startup entries that pointed at object-cache incoherence, which is a hypothesis only.
- Related regression paths: `docs/regressions/dev-loop/dashboard-control-rpc-REG-2026-12-06.md`; `docs/regressions/dev-loop/process-scan-fallback-REG-2026-11-21.md`.

# Human acceptance

- Visual review: the 18:39 launch had a visible `mimita.exe` window; the later window state was checked programmatically.
- Gameplay review: not assessed.
- Multiplayer review: local matching server/client only.
- Still unverified: the daemon exception cause, whether the client exit is caused by the daemon exit, and whether a longer stability window passes under build load.

# Agent handoff context

- Owner: rl-physics-handoff owns `issue-601b415c9ecc`; plan-payload-npc-vertical made these edits and holds the leases at writing time.
- Focus: daemon RPC starvation under build load and the daemon code-1 exit.
- Files to check: `devscripts/dev-loop-watch.py`; `devscripts/check-dashboard-launch.py`; `devscripts/quality/test_check_dashboard_launch.py`; `docs/regressions/dev-loop/dashboard-control-rpc-REG-2026-12-06.md`; `.dev/last-dev-loop-exit.json`; `.dev/last-game-client-exit.json`; `.dev/dev-loop-watch-22564.log`; `.dev/dev-loop-console.log`.
- What another agent should not redo: the 18:39 launch trace and the 18:43/18:55 daemon exit correlation.
- Next exact step: after the watcher restarts with the stderr sink, reproduce a daemon exit under a real build and read the traceback from `.dev/dev-loop-console.log`; fix the owning exception. Separately, investigate the 19:13 client heap corruption starting from a clean-cache rebuild for the current flags identity, then rerun `python devscripts/check-dashboard-launch.py`.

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
 M devscripts/check-dashboard-launch.py
 M devscripts/quality/test_check_dashboard_launch.py
 M docs/specs/dev-loop/launch-feedback.md
 M docs/regressions/dev-loop/README.md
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
devscripts/check-dashboard-launch.py
devscripts/quality/test_check_dashboard_launch.py
docs/regressions/dev-loop/dashboard-control-rpc-REG-2026-12-06.md
docs/regressions/dev-loop/README.md
docs/specs/dev-loop/launch-feedback.md
docs/changelog/2026-12-06/20261206_1905-dashboard-launch-rpc-recurrence-and-verify-check.md
```
