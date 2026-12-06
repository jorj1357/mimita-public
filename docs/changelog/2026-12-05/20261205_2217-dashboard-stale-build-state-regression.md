# Dashboard stale build state regression

## Summary

Fixed the dev-loop dashboard reporting an inactive game DLL build as still
building when `build/game/progress.json` was left at `preparing` after the
dev-loop became idle. The dashboard now uses the live dev-loop build state as
the authority and labels orphaned active progress as stale.

## Evidence and cause

- **Observed:** build attempt
  `game-dll-20261205T204527069291Z-5fa824` started at `2026-12-05T20:45:27Z`.
  Its attempt journal records the manifest snapshot and then only
  `source_snapshot` starting at `20:45:36Z`; no compile stage or terminal result
  follows in that attempt log.
- **Observed:** `.dev/state.json` reported `game_build.status=idle`,
  `active_build_generation=null`, and the root dev-loop reported game-build
  idle. The stale progress file remained `preparing` with its last update at
  `20:45:36Z`.
- **Observed:** the dev-loop process disappearance was recorded at
  `2026-12-05T21:49:23Z`, with exit code unavailable. The cause of the daemon
  disappearance remains unknown.
- **Cause of dashboard display:** `gui.py` treated `progress.json` status alone
  as proof that a build was active and kept increasing its attempt timer using
  the age of that file.

## Changes

- `devscripts/dev_loop/gui.py`: daemon build state and active generation now
  determine live activity. Stale progress paired with idle daemon state shows
  `IDLE · stale progress record`, counts zero active builds, and preserves the
  recorded attempt duration. A daemon-reported active build with a stale
  heartbeat remains active and shows `NO PROGRESS`.
- `devscripts/quality/test_dashboard_build_state.py`: added five headless
  regression tests for stale/idle, fresh/active, stale/active, terminal,
  missing, and malformed progress states.
- `docs/specs/dev-loop/dashboard.md`: documented the authority and acceptance
  cases.

## Verification

- `python -m unittest devscripts.quality.test_dashboard_build_state -v` —
  **passed, 5 tests**.
- `git diff --check -- devscripts/dev_loop/gui.py docs/specs/dev-loop/dashboard.md`
  — **passed**.
- Live dashboard model against the checkout reported
  `Game DLL: IDLE · stale progress record`, `0 active DLL build`, and health
  `STALE 5471s`, matching the daemon status.
- Restarted the dashboard GUI only. The fresh visible window (PID 21764) showed
  `IDLE` and `0 active DLL build`; one dashboard window was visible. The
  existing game server/client pair remained running.
- No game build was requested or started. No C++ compiler input changed.

## Remaining unknown

The underlying DLL attempt did not log a terminal result, and the earlier
dev-loop disappearance has no exit code. This change corrects the dashboard's
state display; it does not diagnose that daemon/build interruption.

## Routing review

Reviewed `docs/specs/dev-loop/dashboard.md`,
`docs/skills/dev-loop-restart-v1.md`, and
`docs/skills/spec-behavior-review-v1.md`. Dashboard behavior is covered by
headless state-model tests and a visible post-restart check; no game runtime or
human gameplay acceptance was needed.
