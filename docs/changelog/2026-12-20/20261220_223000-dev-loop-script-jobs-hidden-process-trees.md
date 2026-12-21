# Dev-loop-owned script jobs, hidden process trees, and launcher boundaries

# Task

- Task ID: session-835e97988635
- Agent: dev-loop-jobs
- Issue: issue-f0b932e4c206 (window/focus popups), issue-0bff776475f1 (launcher boundary)
- User request: implement all AI/background script execution as dev-loop-owned jobs with hidden consoles, live dashboard stdout/stderr, PID/owner/start/status/exit tracking, saved logs, owned stop, nested subprocess safety, preserved human CLI, and watcher + nested Python + launcher proof.

# Requested behavior

AI/background scripts must not open visible console windows or steal focus. The
root dev-loop owns each script job, exposes live combined stdout/stderr and
status facts in the dashboard, persists logs, stops only its owned tree, and
leaves normal direct human CLI behavior unchanged. GUI launcher and detached
daemon boundaries must not allocate visible Python/game consoles; nested
subprocesses must inherit safe behavior.

# Decision record

- Problem and observed evidence: `prove_launcher_local.py` repeatedly flashed a
  Python 3.12 console window. `MimitaLauncher.exe` is a GUI-subsystem process;
  `launcher/updater_stage1.h:708` called
  `CreateProcessA(..., 0, ...)` for the mock `python.exe` game, which allocated a
  new visible console and could take foreground. `dev-loop.py` and
  `dev-loop-watch.py` used `DETACHED_PROCESS` roots, and arbitrary scripts were
  detached ad-hoc instead of owned by the dev-loop. A 75-second watcher over
  normal OpenCode shell Python commands saw zero windows, isolating the issue
  to console-less roots/GUI boundaries and unowned script launches.
- Options considered:
  1. Patch only the launcher proof mock to `pythonw.exe`; rejected because
     patching only that one proof leaves other console children and nested
     scripts launched by GUI/detached roots still allocating visible consoles.
  2. Globally alias `python` to `pythonw.exe` or use registry/console-hider
     hacks; rejected because global aliasing breaks CLI stdout/stderr/waits, does
     not cover absolute paths, and registry hacks are fragile/admin-only.
  3. Chosen: add dev-loop-owned script jobs using a Windows Job Object per job
     with `JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE`, `CREATE_NO_WINDOW` + hidden
     startup info and suspended-assign-resume launch, persisted logs/state,
     dashboard SCRIPT JOBS panel, and CLI job controls; give watchdog/daemon
     roots a hidden console (`CREATE_NO_WINDOW`, not `DETACHED_PROCESS`); add
     `CREATE_NO_WINDOW` at the GUI launcher `CreateProcessA` boundaries.
- Why this option is chosen: it fixes the ownership and process-creation
  boundary instead of one script. A hidden-console root is inherited by normal
  nested children, and the Job Object keeps the whole tree owned/stoppable.
  Normal direct `python` and existing `dev-loop.py` commands are untouched.
- Falsifiable check: visible-window watcher records zero new console windows
  across a nested Python job and `prove_launcher_local.py`; root/child/grandchild
  PIDs report `gw=0` and all appear in job `process_ids` before stop and are dead
  after stop; dashboard shows the job owner/PID/status and live tail marker;
  direct human Python still emits stdout/stderr with exit code 7.

# Exact implementation changes

## `devscripts/dev_loop/process.py`

Single shared helper for hidden startup info and creation flags:
`hidden_startupinfo()`, `hidden_creationflags()`,
`hidden_subprocess_kwargs()`, and `run_hidden()`. Existing callers keep working.

## `devscripts/dev_loop/jobs.py`

Added `JobManager`, `WindowsJob`, and `_LiveJob`:
- Launches commands suspended with hidden `STARTUPINFO` + `CREATE_NO_WINDOW`,
  assigns the process to a Job Object with
  `JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE`, then resumes via `NtResumeProcess`.
- Tracks `job_id`, owner, label, command/cwd, PID, `process_started_utc`,
  start/finish UTC, status, exit code, saved output log/state paths, output
  bytes/tail, Windows Job process IDs, and active count.
- Streams combined stdout/stderr live into persisted `output.log` and mirrors
  tail into daemon status; records `dev-loop.job.started`,
  `dev-loop.job.finished`, and `dev-loop.job.stop_requested` in the job events
  log and daemon journal.
- `stop` terminates the owned Job Object tree only; `stop_all` cleans active
  jobs on daemon shutdown. Persisted active records from a previous daemon are
  marked `orphaned` rather than adopted/killed.

## `devscripts/dev-loop.py`

- Added `JobManager` instance, `jobs` in daemon state, and control actions
  `start-job`, `stop-job`, `list-jobs`.
- Added CLI job actions `--job-run` (foreground streaming, optional `--job-bg`),
  `--job-list`, `--job-status`, `--job-log`, `--job-stop`, plus `--job-owner`,
  `--job-label`, `--job-cwd`; accepts optional `--` after `--job-run`.
- `_detached_flags` and `_spawn_detached` now use hidden console creation
  (`CREATE_NO_WINDOW`) and hidden startup info; watchdog-spawned daemon and
  dashboard use the shared hidden boundary.
- Daemon shutdown stops owned jobs before releasing control/locks; GUI status
  passes `jobs` to the dashboard.

## `devscripts/dev_loop/cli.py`

Added parser options for owned script jobs and documented the optional `--`
separator.

## `devscripts/dev_loop/gui.py`

Added collapsible `SCRIPT JOBS` panel (`jobs` panel height):
- Lists recent jobs with id, status, owner, PID, start time, exit code, command.
- Stop button for active jobs sends `stop-job` with the selected `job_id`.
- Selecting a job shows its saved log path and live combined stdout/stderr tail;
  active job state keeps the dashboard in active refresh cadence.

## `devscripts/dev-loop-watch.py`, `devscripts/open-dev-loop-dashboard.py`

Replaced `DETACHED_PROCESS` root creation with `CREATE_NO_WINDOW` + hidden
startup info so daemon/watchdog/dashboard descendants inherit a hidden console;
no second daemon or extra stack was created.

## `launcher/updater_stage1.h`, `launcher/main.cpp`

Passed `CREATE_NO_WINDOW` to the existing `CreateProcessA` calls in
`launchChild` and `launchGame`, so the GUI launcher gives console children (the
Python mock game, the real game, or future scripts) a hidden console that their
descendants inherit. `updater-stage1-impl` held the file leases and did not
answer two asks (22:07Z and 22:17Z); the stale approved request
`build-request-4d96d17566f5` was released and this minimal disjoint change was
applied with the issue discussion recording the liveness decision.

## Proof harness added

- `devscripts/quality/job_nested_probe.py`: root spawns a plain `python.exe`
  child with no hide flags, which spawns a plain grandchild; all print PID,
  parent PID, `GetConsoleWindow` handle, and job id.
- `devscripts/quality/verify_dev_loop_jobs.py`: visible-window watcher + nested
  chain, nested stop, exit-code tracking, human CLI preservation, and launcher
  proof through the root dev-loop.

# Validation

- `python -m py_compile devscripts/dev_loop/jobs.py devscripts/dev-loop.py devscripts/dev_loop/cli.py devscripts/dev_loop/gui.py devscripts/quality/verify_dev_loop_jobs.py devscripts/quality/job_nested_probe.py` passed.
- Launcher build approval: `build-request-3a10a09cb059` created with
  `--auto`, approved `auto:peers_idle`, launched through root dev-loop
  `--request launcher-build --build-request build-request-3a10a09cb059`,
  released with artifact identity
  `.dev/launcher-builds/2026-12-20T22-19-13.397Z/result.json`: success, 30.813s,
  artifact `MimitaLauncher.exe` 1,665,536 bytes, SHA-256
  `447787b0dc4a64c99363f6e9cedfac3bc01e7208be8fb677bcf3c5732eebc8af`.
- Full verification command:
  `python devscripts/quality/verify_dev_loop_jobs.py --launcher .dev/launcher-builds/2026-12-20T22-19-13.397Z/MimitaLauncher.exe --exe .dev/launcher-builds/2026-12-20T22-19-13.397Z/MimitaLauncher.exe --game-dll glfw3.dll --report docs/evidence/dev-loop/20261220-script-jobs-verification.json`
  returned 0 with `all_passed: true`.
  - Nested chain job `job-20261220T222603-3c5ec298`: PASS, root 14948 / child
    32884 / grandchild 22176, all `gw=0`, zero new console windows, 154
    watcher samples, job started/finished events present.
  - Nested stop job `job-20261220T222607-4409f082`: PASS, root 1292 / child
    31764 / grandchild 32700 all in job `process_ids`, alive before stop, dead
    after stop, status `stopped`, zero new console windows, 304 watcher samples.
  - Exit tracking `job-20261220T222612-f8bfc073`: PASS, status `failed`, exit
    code 7, saved log contains stdout/stderr, CLI returns 7.
  - Human CLI: PASS, direct Python returns 7 with `HUMAN_STDOUT`/`HUMAN_STDERR`;
    `dev-loop.py --status` returns 0.
  - Launcher proof job `job-20261220T222617-933bb7f3`: PASS,
    `prove_launcher_local.py` `proof.all_passed=true`, 23 mock-game events,
    1604 watcher samples, zero new console windows. Unrelated user desktop
    windows (`Roblox`, Game Bar, task switching) appeared during the 30s proof
    and were recorded as non-console windows; no window was owned by the job.
- Hidden Tk dashboard smoke test with a fake running job: `SCRIPT JOBS`,
  `job-smoke-ui`, `owner=ui-smoke`, `CHILD pid=222 gw=0`, and the later
  `LIVE-TAIL-MARKER` update were all present in the rendered widget text;
  dashboard process restarted at PID 19580 and was responding with no startup
  errors.
- Dev-loop restart evidence: watcher replaced old 27416 -> new 34780 at
  22:15:47Z; daemon old 28236 -> new 30928 at 22:25:16Z via watcher source
  replacement; daemon hash `cbf405a6e45cc64b2c099c2b35d316a212c40ce3306168e3bb616db522f9b6a3`
  matches current source; dashboard old 31584 -> new 19580 at 22:22:21Z.
  Existing game processes/builds owned by other agents were left untouched.
- Journal evidence: job events in `.dev/script-jobs/events.jsonl` and
  `logs/2026-12-20/20261220_221628/dev-loop/events.jsonl`:
  `dev-loop.job.started`, `dev-loop.job.finished`, `dev-loop.job.stop_requested`.

# Measured evidence

- Before: `updater_stage1.h` GUI launcher `CreateProcessA` flags `0` with
  `python.exe` mock game; observed many Python 3.12 console flashes during
  `prove_launcher_local.py` (reported by user, earlier 75s watcher isolated no
  windows from OpenCode shell commands).
- After: nested Python root/child/grandchild `gw=0`; verified stop leaves 0 of 3
  role PIDs alive; watcher `new_console_windows=[]` for all five scenarios;
  launcher proof `all_passed=true`; GUI smoke found live tail marker.
- Artifact/log paths:
  `docs/evidence/dev-loop/20261220-script-jobs-verification.json`,
  `.dev/script-jobs/job-20261220T222617-933bb7f3/output.log`,
  `.dev/script-jobs/events.jsonl`,
  `.dev/launcher-builds/2026-12-20T22-19-13.397Z/result.json`.

# Regression review

- No confirmed regression entry appended; this is a new process-hygiene and
  ownership capability plus the launcher boundary fix. Existing window policy
  and runtime tests were not changed.

# Changed files and reverse steps

| File | Change | Reverse |
|---|---|---|
| `devscripts/dev_loop/jobs.py` | New job owner | remove file |
| `devscripts/dev_loop/process.py` | Shared hidden creation helpers | revert edited hunk |
| `devscripts/dev-loop.py` | Job control/CLI/daemon hidden roots | revert edited hunks |
| `devscripts/dev_loop/cli.py` | Job CLI options | revert edited hunk |
| `devscripts/dev_loop/gui.py` | SCRIPT JOBS panel | revert edited hunks |
| `devscripts/dev-loop-watch.py` | Hidden daemon spawn flags | revert edited hunk |
| `devscripts/open-dev-loop-dashboard.py` | Hidden startup flags | revert edited hunk |
| `launcher/updater_stage1.h` | `CREATE_NO_WINDOW` in launchChild | revert edited hunk |
| `launcher/main.cpp` | `CREATE_NO_WINDOW` in launchGame | revert edited hunk |
| `devscripts/quality/job_nested_probe.py` | New nested probe | remove file |
| `devscripts/quality/verify_dev_loop_jobs.py` | New watcher verifier | remove file |
| `docs/specs/dev-loop/dev-loop.md` | R-DEVLOOP-JOB-01 spec + decision | revert edited hunks |
| `docs/specs/dev-loop/dashboard.md` | R-DASHBOARD-JOB-01 spec + decision | revert edited hunks |
| `docs/evidence/dev-loop/20261220-script-jobs-verification.json` | Evidence report | remove file |
| `docs/changelog/2026-12-20/20261220_223000-dev-loop-script-jobs-hidden-process-trees.md` | This record | remove file |

# Human acceptance

- Automated evidence is complete for hidden windows, nested ownership, stop,
  exit code, human CLI, launcher proof, and hidden Tk widget text.
- Human visual review of the live dashboard SCRIPT JOBS panel is not claimed;
  dashboard startup and rendered widget text were verified programmatically.
- No game gameplay behavior or multiplayer acceptance is claimed; game changes
  from other agents were untouched.
