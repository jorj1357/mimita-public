# Builds run under host pressure with aggressive memory-aware jobs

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
- Use as many compile jobs as available memory supports, with a hard minimum
  of one.
- Show in the dev-loop dashboard how many build jobs are running, with CPU and
  RAM context and a “host is busy” tip.
- Keep working instead of stopping the build queue.

## Specification changes

`docs/specs/dev-loop/build-preflight-and-admission.md` now separates:

- **hard blockers**: halt/freeze, another active build, path lease, disk;
- **advisory pressure**: host CPU and free RAM. Pressure records evidence,
  chooses the aggressive memory-aware job count (minimum one), lowers compiler
  priority only under critical pressure, emits `admission.pressure`, and
  continues the build.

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
  - memory sets the count with a hard minimum of one;
  - host CPU does not halve the count; it is expected during a build;
  - reserve 384 MB, estimated 320 MB per compile job, so the count is the
    aggressive maximum available memory supports.
- Added a native Windows fallback using `GetSystemTimes` and
  `GlobalMemoryStatusEx` when `psutil` is unavailable (the daemon runs under
  Python 3.14, which has no `psutil` here).
- When pressure is critical (host CPU near 100% or free RAM below the critical
  floor), the worker lowers itself and its compiler children to below-normal
  priority. Busy CPU alone does not lower priority.
- Writes `jobs`, `job_policy`, and `resource` (CPU, available RAM, logical CPUs,
  reserve, per-job estimate, over-limit reason) into `progress.json`.
- Logs `[BUILD PRESSURE] ... using aggressive memory-aware jobs=N`.

### `devscripts/dev_loop/game_build.py`

- Changed the driver command to `--jobs 0 --priority below_normal`.
- This takes effect when the daemon reloads; the worker’s new cap semantics
  protect the currently running daemon immediately.

### `devscripts/dev-loop.py`

- Added `[DEV STATUS] BUILD JOBS: <n> jobs cpu=<%> ram_mb=<n>
  policy=<mode> host-saturated-aggressive-jobs`.
- Reads `build/game/progress.json` directly.

### `devscripts/dev_loop/gui.py`

- The game-DLL card summary now shows compile jobs, host CPU, free RAM, and
  `MEMORY-AWARE AGGRESSIVE JOBS` when pressure is high.
- The detail area shows `RESOURCE TIP: host saturated; build uses the aggressive
  memory-aware job count and continues.`

## Verification

- `python -m py_compile` passed for all edited Python files.
- `memory_aware_jobs(0)` with ~822 MB free returned `(1, ...
  reason=host_saturated_aggressive_jobs)`; at ~1.6 GB free it returns 3, and
  the count scales to logical cores as memory grows.
- `memory_aware_jobs(10)` on this host returned the memory-derived count with
  `mode=capped`.
- Native fallback `_windows_host_resource()` returned CPU and available RAM
  without `psutil`.
- Dashboard restarted: old PID 19156, new PID 26600, using
  `dev-loop.py --dev-loop-role=dashboard`.
- Daemon and game pair were not restarted; the running daemon uses the old
  `--jobs 10 --priority high` command, but the worker caps that to the
  memory-aware count.

## Current build

- Generation 835 was published before the aggressive edit. The worker record
  for it showed `jobs=1`, `priority=below_normal`, `cpu=89%`, `ram_mb=1649.6`,
  `policy=capped`, proving the resource-aware path.
- Generation 836 published the M1 animation editor files. It was started before
  the aggressive policy edit and used the previous one-job calculation.
- The aggressive formula is now active for the next build: reserve 384 MB,
  320 MB per job, minimum one, no CPU halving, priority downgrade only under
  critical pressure.

## Next

1. Confirm the next build’s `BUILD JOBS` line shows a measured CPU/RAM and the
   aggressive job count under pressure.
2. Restart the daemon only when no healthy game pair must be preserved, so
   `game_build.py` uses `--jobs 0 --priority below_normal` directly.
3. Verify the dashboard tip during a pressure build.
