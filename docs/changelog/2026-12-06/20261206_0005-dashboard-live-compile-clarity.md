# Dashboard reports live compile counts clearly

## Request and observed state

The user asked why the dashboard appeared not to be building and how to see
whether it was building. The screenshot showed a stale incomplete attempt and a
new generation queued for resource pressure. Live inspection then showed the
queued request had started as generation 1049.

## Verified build evidence

- Attempt: `game-dll-20261205T235701725415Z-4a3224`, generation 1049.
- Daemon status: `game_build.status=building`.
- Progress status: `running`, phase `compile`, attempt elapsed 49.8s at sample.
- Worker counters: 2 compiled, 10 pending compile tasks, one worker job.
- Attempt log records completed translation units `module-identity-provider.cpp`
  and `src/effects/effect-part-render.cpp`, and starts
  `src/vehicles/vehicle-system.cpp`.
- Resource sample: 974.7 MB available at worker sample, CPU 69.1%; a later host
  sample showed 801.4 MB available and CPU 89.7%.

## Changes

- `devscripts/dev_loop/gui.py`: during active compile, the headline shows actual
  compiled/pending task counts instead of presenting the resolved source scan
  count as compile completion. Structured subphase data renders as a name and
  duration rather than a raw dictionary.
- `devscripts/quality/test_dashboard_build_state.py`: added a regression test for
  compile counts and structured subphase formatting.
- `docs/specs/dev-loop/dashboard.md`: made these display rules explicit.

## Verification

- `python -m unittest devscripts.quality.test_dashboard_build_state -v` —
  passed, 6 tests.
- `git diff --check -- devscripts/dev_loop/gui.py
  devscripts/quality/test_dashboard_build_state.py
  docs/specs/dev-loop/dashboard.md` — passed.
- No build was started by this dashboard task. The observed generation 1049 was
  already active and was left alone.


## Follow-up: terminal state and worker-count clarity

The live dashboard later showed `PUBLISHED · game-g1051.dll · 100%`, with
`0 active DLL build` and `0 queued generation`. Attempt 1051 completed
successfully at 2026-12-06T00:05:55Z. Its retained worker count is now labeled
`last build used N compile job(s)` while idle so the historical result is not
confused with active work. The exact visual terminal state was observed in the
open dashboard window.

The previous attempts failed for distinct compile errors:

- Attempt 1049: `spec` was undeclared in `src/vehicles/vehicle-system.cpp`.
- Attempt 1050: `src/network/server-packet-chat.cpp` passed a `std::string` to
  an `ack(bool, const char*)` callback.

Attempt 1051 was owned by `rl-physics-handoff`; this dashboard task did not
start, stop, or modify any build attempt.


Final validation after the terminal-state wording update: focused dashboard build
state suite passed 7/7; `git diff --check` passed.
