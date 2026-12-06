# Dev-loop watcher PID reuse and recovery blocker

Date: 2026-12-05 (UTC)
Issue: `issue-80dfb9ab9c5c`
Animation build request: `build-request-d5f2df9f5147`
User context: `ctx-f4098cc218e3`

## Changes

- Updated `docs/specs/dev-loop/dev-loop.md` to require exact daemon identity
  before trusting a lock PID, recover a lock whose live PID was reused by an
  unrelated process, and keep watcher diagnostics bounded.
- Updated `devscripts/dev-loop-watch.py` to verify lock owners against the
  checkout daemon inventory before treating them as healthy, clear a lock only
  after a successful inventory excludes that exact PID, and start one daemon
  after that stale lock is removed.
- Watcher logs now rotate after 2,000,000 bytes while retaining the old file.
  If Windows refuses to rename a still-open log, the watcher switches to a new
  PID-specific log. Newly started daemon stdout no longer grows the watcher log.
- Added regression coverage for PID-reuse recovery and both log-rotation paths.

## Verification

- `py -3 -m py_compile devscripts/dev-loop-watch.py devscripts/process_identity.py devscripts/dev-loop.py devscripts/quality/test_dev_loop_watch.py devscripts/quality/test_build_coordinator.py` passed.
- `py -3 -m unittest devscripts.quality.test_dev_loop_watch devscripts.quality.test_build_coordinator` passed: 18 tests.
- Live attempt `game-dll-20261205T204527069291Z-5fa824` reached `source_snapshot` and never recorded a compile start, generation, or terminal postmortem.
- The updated watcher safely stopped exact unresponsive checkout daemon PID 19604 after failed authenticated probes. Replacement attempts then failed with `another dev-loop is already running for this checkout (PID 25920)`, although separate process queries in this execution view reported that PID absent. The health file and watcher lock also reported different watcher PIDs (26064 vs 28052), so the live process view is not consistent enough to claim a healthy singleton.
- Root dev-loop status currently reports no active run and `game_build=idle`; coordinator still labels the animation request `building`. No new build was started, and no runtime behavior was claimed.
- The existing watcher log is 1,421,794,818 bytes. Windows denied a rename with `WinError 32`; the new PID-specific fallback is covered by a test, but its live activation remains unverified.

## Outcome and next action

Source and focused tests pass. Automatic live recovery and the animation build are
still **blocked** by a cross-process identity/singleton conflict and the stuck
coordination request. Resolve the process-view mismatch, restore one daemon that
answers authenticated status, reconcile the old request with its owner, then
retry the approved build and validate the exact published runtime.
