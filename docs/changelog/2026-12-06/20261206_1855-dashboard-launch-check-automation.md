# Automate the post-GUI-test dashboard launch check

## Request and observed state

User request (verbatim, `ctx-cd53166bd84a`): “can u  launch mimita thru the
dashboard on screen and trace why itsn ot working and when u figure it out  add
to accumulatd knowledge somehow  exaactl what why brkoe  how u fixed it  and
then a test that we run each time afterawrd to prove that it isnt broken whewn we
do gui tests”

The linked issue `issue-601b415c9ecc` already recorded one failed dashboard
launch while the dev-loop daemon was unresponsive to authenticated status
requests, one successful launch after the watcher replaced the daemon, and an
unresolved root cause.

## Trace evidence (observed)

- The `authenticated status request failed` health row is the watcher's 1 s
  socket probe (`dev-loop-watch.py::probe_daemon_status(timeout=1.0)`), not a
  dead-daemon verdict. For daemon `22996` the watcher logged 152 consecutive
  `unresponsive` rows while the daemon still recorded compile results with
  queue waits up to 782 s; it logged `blocked ... active game run or build;
  preserved` beside them by policy.
- Daemon exits: `28496` code 0 at 18:12:19Z (caller unknown); `22996` code 1 at
  18:31:04Z right after a coherence-validation failure (sources changed during
  build); `11352` code 1 at 18:43:00Z right after a compile failure
  (`src/audio/music-manager.cpp`). The game client also exited code 1 at
  18:43:00.931Z with no fatal journal event and no crash artifact. Every exit
  report classifies the cause as unknown.
- Process scans in the same window failed with `[WinError 31] A device
  attached to the system is not functioning.`
- Inference, not proven: host saturation during whole-game builds makes the
  1 s probe time out. The low-level starvation/lock trigger is unknown.
- Recovery is operational: the watcher restarted the daemon. No game source or
  build setting was changed for this record.

## Verified dashboard launch

`python devscripts/check-dashboard-launch.py` sent the dashboard's own
`build-or-launch` action at 18:46:57Z. Result: launch
`2026-12-06T18:46:57.275Z` succeeded; server PID `30740` reused; client PID
`27436` started; build `2026-12-06T18:38:57.817489Z:825327c9…`; visible
`mimita.exe` window; `network.client.snapshot.applied` events in
`logs/2026-12-06/20261206_184657/client-01/events.jsonl`. A later
`--check-only` re-verified sustained liveness (client still visible, 162
matching snapshot events).

`--check-only` also failed closed, as designed, on the previous half-dead run:
the manifest no longer listed a client, no snapshot event matched the launch,
and no visible window existed.

## Changes

- `devscripts/check-dashboard-launch.py` (new): sends the dashboard's
  `build-or-launch` control action, waits for a terminal launch report, and
  validates the required stages (server start/readiness or `server_reuse`), an
  online server/client pair sharing one build ID, a fresh
  `network.client.snapshot.applied` event, and a visible top-level MiMITA
  window owned by the client. Modes: default launch+verify, `--check-only`,
  `--force`, `--json`, `--timeout`. It refuses to replace an online
  same-checkout client without `--force`.
- `devscripts/quality/test_check_dashboard_launch.py` (new): 11 isolated tests
  for the evidence rules (complete pass, missing/failed stage, failed report
  code, build mismatch, offline client, missing snapshot, missing window,
  missing manifest, reused server).
- `docs/regressions/dev-loop/dashboard-control-rpc-REG-2026-12-06.md` and
  `docs/specs/dev-loop/launch-feedback.md`: a disjoint patch with the evidence
  and the automated command was proposed to the current lease owner
  (`proposal-30d3e65c2330`, `proposal-86ae1551aed9`) rather than overwritten.

## Decision record

- Problem: the prior repeat check was prose only. A launch that waited on a
  saturated build, a reused server, or a client that died after launch could
  each look green from one kind of evidence.
- Options considered:
  1. A manual checklist only. Rejected: the same ambiguity that caused the
     original report would recur, and no agent would run it consistently.
  2. A unit test of the launch report parser only. Rejected as insufficient:
     it cannot observe the live server/client pair, journal, or window.
  3. A Tk-button hook test that restarts the dashboard. Rejected for now: the
     dashboard has one instance lock, so it would disturb the on-screen
     dashboard; the button callback is one line over the same daemon action.
  4. A script that sends the exact dashboard control action and validates the
     whole evidence chain, plus isolated unit tests for its rules. Chosen.
- Why chosen: it exercises the daemon path the button uses, needs no dashboard
  restart, fails closed on every missing sample, and names the exact stage,
  code, PIDs, journals, and paths.
- Falsifiable check: on a launch whose client has exited, the script must FAIL
  with the manifest/snapshot/window items (observed); on the verified launch it
  must PASS (observed). `python -m unittest
  devscripts.quality.test_check_dashboard_launch` must stay green.

## Verification

- `python -m unittest devscripts.quality.test_check_dashboard_launch` - 11
  tests, OK.
- `python devscripts/check-dashboard-launch.py` - PASS on launch
  `2026-12-06T18:46:57.275Z`.
- `python devscripts/check-dashboard-launch.py --check-only` - FAIL closed on
  the previous dead run, then PASS on the verified launch.
- No build was started by this change; the dev-loop was already building.

## Remaining gap

The low-level cause of the authenticated status-probe timeouts and the daemon
exit codes remains unknown. Issue `issue-601b415c9ecc` stays open until a
reviewed change prevents it or repeated GUI checks pass while the watcher
preserves active runs/builds.
