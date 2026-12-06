# Dashboard stale progress was shown as an active build

Recorded: `2026-12-05T22:10:12Z`  
Status: **FIXED — headless status cases pass and the restarted visible dashboard showed idle**

## Expected behavior

The dashboard's active-build count and headline agree with the root dev-loop's
live `game_build.status` and `active_build_generation`. An old progress file is
history, not proof that a worker is currently running.

## Observed behavior

The dashboard continued to display `BUILDING game DLL` and `1 active DLL
build` for about an hour. The root dev-loop reported `game_build.status=idle`
with no active generation. `build/game/progress.json` still said `preparing`
because it stopped updating at `2026-12-05T20:45:36.271Z`.

The attempt `game-dll-20261205T204527069291Z-5fa824` started at
`20:45:27.077Z`, completed its manifest snapshot, then recorded
`source_snapshot` as the next started stage without a later stage or terminal
result. The dev-loop process later disappeared at `21:49:23Z`; its exit code
was unavailable. The daemon/build interruption cause remains unknown.

## Cause and correction

`devscripts/dev_loop/gui.py` treated the worker's last `preparing` or `running`
progress snapshot as current live authority, even when the dev-loop had
returned to idle. It also extended the attempt timer by adding the stale file's
age.

The dashboard now resolves active state from the daemon's `game_build.status`
and `active_build_generation`. Idle daemon plus stale active progress displays
`IDLE · stale progress record`, counts zero active builds, and preserves the
recorded attempt duration. A daemon that still reports a build keeps it counted
as active; a heartbeat older than 120 seconds is shown as `NO PROGRESS`.

## Verification

- `python -m unittest devscripts.quality.test_dashboard_build_state -v` —
  passed 5 tests for idle/stale, fresh active, active/stale, terminal, and
  missing/corrupt progress cases.
- The live dashboard model returned `Game DLL: IDLE · stale progress record`,
  `0 active DLL build`, and `STALE 5471s`, matching the daemon state.
- After the dashboard-only restart, one visible dashboard window showed idle
  and zero active DLL builds. The existing game server/client pair remained
  running; no game build was started.

## Prevention and links

- Keep the state cases in
  `devscripts/quality/test_dashboard_build_state.py`; run them after dashboard
  status changes.
- Behavior contract: [`dashboard.md`](../../specs/dev-loop/dashboard.md).
- Root issue and investigation: [issue-7ee67a85a40c](../../issues/improvement/20261121-automatically-test-every-dev-loop-gui-button-and-issue-7ee67a85a40c.md).
- Knowledge indexing proposal: [issue-4023ec6d0092](../../issues/capability/20261205-make-mimita-ai-work-observable-increasingly-auto-issue-4023ec6d0092.md).
- Fix session: [`20261205_2217-dashboard-stale-build-state-regression.md`](../../changelog/2026-12-05/20261205_2217-dashboard-stale-build-state-regression.md).


## Follow-up: incomplete-attempt display (2026-12-05)

A later attempt, `game-dll-20261205T233238737994Z-01d6c1`, also stopped after
`source_snapshot` began. The daemon was idle, the recorded worker duration was
4.8 seconds, and the last progress was more than 20 minutes old at review time.
The dashboard correctly counted zero active builds, but the prominent timer
showed the frozen duration followed only by `TOTAL`, which looked like a live
timer that had stopped updating.

The presentation now labels this combination `INCOMPLETE · NOT RUNNING` and
shows the age of last progress, while keeping the recorded attempt duration
frozen. This describes the observed state without guessing why the attempt
ended. Five headless tests pass, including an assertion that the stale age
advances while the attempt duration does not.
