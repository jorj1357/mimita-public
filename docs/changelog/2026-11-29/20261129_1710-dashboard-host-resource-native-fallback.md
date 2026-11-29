# Dashboard Host Resource Native Fallback

## Report

The refreshed dev-loop dashboard displayed `host resource sample unavailable`.

## Cause

The dashboard runs with `C:\Python314\pythonw.exe`. A read-only interpreter
check confirmed that this Python installation has no `psutil` module. The
previous `_host_resource_snapshot()` returned an error immediately when importing
`psutil` failed, even though the repo already has native Windows host counters.

## Change

- Reuse `dev_loop.build_resource_sampler._WindowsHostMetrics` when the optional
  `psutil` path fails. It reads CPU via `GetSystemTimes` and RAM via
  `GlobalMemoryStatusEx`; a cached probe carries the CPU baseline across GUI
  refreshes.
- Keep RAM and memory-supported job capacity available on the first sample. CPU
  is naturally warming up until the next native sample provides a time delta.
- Document the fallback and initial CPU warm-up in
  `docs/specs/dev-loop/dashboard.md`.

## Validation

- Confirmed `psutil` is unavailable under the dashboard's Python 3.14
  interpreter.
- `gui.py` parses successfully and `git diff --check` passed (only existing
  Windows line-ending normalization warnings appeared).
- Reloaded the checkout dashboard and observed the queue row show job capacity;
  `host resource sample unavailable` no longer appeared. The screenshot clipped
  the rest of the long row, so exact CPU and RAM values were not read back.
- No test suite was run.
- Tracking issue: `issue-1dca0dec4cde`.
