# Dashboard labels incomplete DLL attempts and advancing stale age

## Request

The user agreed to make an abandoned DLL attempt visibly incomplete and to show
how long its progress has been stale, with tests that prevent recurrence.

## Change

- `devscripts/dev_loop/gui.py`: stale `preparing`/`running` progress paired
  with an idle daemon now labels the build card and timer
  `INCOMPLETE · NOT RUNNING · last progress Ns ago`. The historical attempt
  duration remains frozen.
- `devscripts/quality/test_dashboard_build_state.py`: the stale-state test
  asserts zero active builds, incomplete label, preserved 9.3s duration, and
  increasing last-progress age.
- `docs/specs/dev-loop/dashboard.md`: documents the display rule and rationale.
- `docs/regressions/dev-loop/dashboard-stale-progress-REG-2026-12-05.md`:
  appends the follow-up evidence and prevention.

## Evidence

- `python -m unittest devscripts.quality.test_dashboard_build_state -v` —
  passed, 5 tests.
- `git diff --check -- devscripts/dev_loop/gui.py
  devscripts/quality/test_dashboard_build_state.py
  docs/specs/dev-loop/dashboard.md` — passed.
- Live model currently reports `Game DLL: IDLE · stale progress record`,
  `INCOMPLETE · NOT RUNNING · last progress 1260s ago`, and `0 active DLL
  build`; the attempt duration remains `00:04.8`.
- No game build or compiler was started. The existing dashboard process could
  not be safely refreshed through the available desktop controls, so the new
  label is verified through the same live status model and regression tests;
  the already-open window may still show its old loaded Python code until it is
  restarted.

## Review

Reviewed `docs/specs/dev-loop/dashboard.md`,
`docs/skills/dev-loop-restart-v1.md`, and
`docs/skills/spec-behavior-review-v1.md`. Exact cause of the interrupted build
attempt remains unknown.
