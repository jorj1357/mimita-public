# Dev-loop Dashboard Resource Refresh

## Requested behavior

The dashboard should update host CPU, free RAM, resource pressure guidance, and
the number of memory-supported compile jobs whenever its other values update.

## Changes

- Removed the separate two-second status-read throttle. The shared one-second
  GUI refresh now requests a status snapshot whenever the previous read has
  completed.
- Sampled host CPU and available RAM in the status worker, then calculated the
  available compile-job capacity using the build worker's 1024 MB reserve,
  384 MB per job, and logical-CPU ceiling.
- Added capacity and an actionable host-pressure tip to the build queue panel.
  The Tk thread applies the snapshot with the rest of each successful refresh.
- Updated `docs/specs/dev-loop/dashboard.md` with the refresh contract.

## Evidence and limits

- Source review: `devscripts/dev_loop/gui.py` previously refreshed the GUI every
  second, but skipped status reads until two seconds elapsed. Host CPU and free
  RAM in the queue panel came only from `build/game/progress.json`, so they could
  remain stale between builds or absent while idle.
- Restarted the checkout-owned dashboard window cleanly from the updated
  source. The new dashboard process (PID 24412) owns `.dev/dev-loop-dashboard.lock`;
  exactly one dashboard process, one watchdog, and one daemon were observed.
- A live window screenshot was captured after restart, but other windows covered
  part of the dashboard, so the resource values were not visually verified.
  Inspect them during idle and active-build states for final runtime proof.
- No build or test was requested or run.
- Tracking issue: `issue-1dca0dec4cde`.
