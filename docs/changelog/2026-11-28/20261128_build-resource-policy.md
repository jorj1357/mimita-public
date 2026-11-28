# Builds run under host pressure with memory-aware minimum jobs

- Task/agent: `build-resource-policy`
- Date, time, timezone: 2026-11-28T21:20Z, ISO 8601
- Status: policy and worker implemented; dashboard/CLI indicator added; build
  running with the pre-fix fallback worker; next build uses the new path
- Related issues: `issue-2d4032ac8044` (M1 umbrella), `issue-ed3ac775283d`
  (CPU/resource measurement), `issue-b7d828b14f6d` (build request id is not an
  issue; request is `build-request-b7d828b14f6d`)

## Requested behavior

- Builds must still run when the host is saturated.
- A saturated host should make the build slower, not block it.
- Use a minimum of one compile job when memory is tight.
- Show in the dev-loop dashboard how many build jobs are running, with CPU and
  RAM context and a “host is busy” tip.
- Keep working instead of stopping the build queue.

## Specification changes

`docs/specs/dev-loop/build-preflight-and-admission.md` now separates:

- **hard blockers**: halt/freeze, another active build, path lease, disk;
- **advisory pressure**: host CPU and free RAM. Pressure records evidence,
  lowers jobs to a minimum of one, lowers compiler priority, emits
  `admission.pressure`, and continues the build.

The steady-state headroom target remains 4 GB free and host CPU below 40%, but
it is no longer a gate.

## Code changes

### `devscripts/agent_coord.py`

- Removed the `resource_pressure` wait decision.
- Host CPU/RAM still appear in build-policy evidence, but no longer block a
  build.
- Peer/path coordination still applies.

### `devscripts/game_build_worker.py`

- Added `memory_aware_jobs()`:
  - `--jobs 0` = fully automatic;
  - a positive `--jobs` is a **maximum**, not a demand;
  - memory/CPU lower the count with a hard minimum of one;
  - high host CPU halves the count.
- Added a native Windows fallback using `GetSystemTimes` and
  `GlobalMemoryStatusEx` when `psutil` is unavailable (the daemon runs under
  Python 3.14, which has no `psutil` here).
- When pressure is high, the worker lowers itself and its compiler children to
  below-normal priority.
- Writes `jobs`, `job_policy`, and `resource` (CPU, available RAM, logical CPUs,
  reserve, per-job estimate, over-limit reason) into `progress.json`.
- Logs `[BUILD PRESSURE] ... continuing with the minimum job count`.

### `devscripts/dev_loop/game_build.py`

- Changed the driver command to `--jobs 0 --priority below_normal`.
- This takes effect when the daemon reloads; the worker’s new cap semantics
  protect the currently running daemon immediately.

### `devscripts/dev-loop.py`

- Added `[DEV STATUS] BUILD JOBS: <n> jobs cpu=<%> ram_mb=<n>
  policy=<mode> host-saturated-min-jobs`.
- Reads `build/game/progress.json` directly.

### `devscripts/dev_loop/gui.py`

- The game-DLL card summary now shows compile jobs, host CPU, free RAM, and
  `MEMORY-AWARE MINIMUM` when pressure is high.
- The detail area shows `RESOURCE TIP: host saturated; build continues with the
  minimum job count.`

## Verification

- `python -m py_compile` passed for all edited Python files.
- `memory_aware_jobs(0)` on this host returned `(1, ... over_limit=True,
  reason=host_saturated_min_jobs)`.
- `memory_aware_jobs(10)` on this host returned `(1, ... mode=capped)`.
- Native fallback `_windows_host_resource()` returned CPU and available RAM
  without `psutil`.
- Dashboard restarted: old PID 19156, new PID 26600, using
  `dev-loop.py --dev-loop-role=dashboard`.
- Daemon and game pair were not restarted; the running daemon uses the old
  `--jobs 10 --priority high` command, but the worker now caps that to the
  memory-aware count.

## Current build

- Attempt `game-dll-20261128T211603364320Z-5d8baa`, generation 833, is running
  with the **pre-fix fallback** worker: `jobs=2`, `policy=fallback`,
  `reason=No module named 'psutil'`.
- The next build uses the native Windows fallback and should show `jobs=1`,
  `cpu`/`ram`, and `host-saturated-min-jobs` in `BUILD JOBS`.
- The CLI status already shows the job count; the dashboard has the new code.

## Next

1. Let attempt 833 finish.
2. Confirm the next build’s `BUILD JOBS` line shows a measured CPU/RAM and the
   minimum job count under pressure.
3. Restart the daemon only when no healthy game pair must be preserved, so
   `game_build.py` uses `--jobs 0 --priority below_normal` directly.
4. Verify the dashboard tip during a pressure build.
