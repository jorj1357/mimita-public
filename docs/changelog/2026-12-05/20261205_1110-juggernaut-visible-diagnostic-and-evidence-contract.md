# Juggernaut visible diagnostic and evidence contract

## Changes

- Added a goal-specific visible rendered-client contract in `docs/specs/performance/performance.md`: omit `--test-headless`, verify the window and manifest, preserve ordered complete frame samples, and distinguish software throughput from display presentation.
- Added a companion server tick evidence contract in `docs/specs/performance/server-tick-budget.md` for ordered tick samples, measured one-second rates, missed steps, and drift. Both additions remain proposed pending owner review and do not weaken the established 10-minute gates.
- Appended the visible candidate's pinned identity, measured failure, host sample, and unknown contention cause to issue `issue-8bfc1ca56222`; appended the evidence limitation for client-frame completeness to `issue-13d080318e1c`.

## Visible runtime evidence

- Run `20261205_160249`, created `2026-12-05T16:02:49.857Z`, mode `juggernaut horde`, map `dust2cyberiav4`, profile `networking-validation` with mode/map overrides.
- EXE SHA `a1d0757fd664182576b6f7b6f3b15949f7200247c297084e1b07aeb18cab016a`; DLL generation 1044, SHA `a9cbb7b7368f932bd0d0f5a3a7807ae86a221e232b370cda88415df970ccd3ce`.
- Client PID 7292 and server PID 8608. No `--test-headless` argument. The actual `mimita.exe` window was raised and its rendered Horde HUD was visually observed.
- Journal paths: `logs/2026-12-05/20261205_160249/client-01/events.jsonl` and `server-01/events.jsonl`. Persisted aggregate reports: `juggernaut-visible-frame-measurement.json` and `juggernaut-visible-server-tick-measurement.json` in the run directory.
- Client aggregation: 141 `PERFORMANCE_FRAME` rows, p95 frame mean 24.518 ms / max 63.987 ms; p99 mean 34.683 ms / max 554.461 ms. 682 frame-slice rows, frame-max mean 30.942 ms / max 2548.875 ms.
- Server aggregation: six tick windows, total average tick mean 50.593 ms / max 65.453 ms; total p95 mean 84.642 ms / max 111.696 ms; four stall events. HUD at `16:04:36.658Z` showed approximately 26.8 Hz server rate and approximately 236 FPS.
- This run visibly confirms the non-headless requirement and gameplay presence but fails performance targets. Aggregate events do not prove every-frame compliance or a complete continuous 60-second interval.
- A separate active Vehicle Arena server PID 3124 was preserved. A 5.018-second host sample found 12 logical CPUs and 1.99 GB available RAM; CPU deltas were 1.20 s for PID 3124, 6.47 s for client PID 7292, and 5.52 s for server PID 8608. Concurrent load is a confounder; causal contribution is unknown.

## Gate status

- Build: no build requested or performed; candidate was already published.
- Launch: pinned visible client/server pair launched successfully.
- Gameplay: visible Horde HUD and active match confirmed; complete spawn/pursuit/fight acceptance is not claimed.
- Performance: fail on observed client frame summaries and server tick summaries.
- Regression: not evaluated in this diagnostic capture.
- Release-ready: not established; instrumentation contract awaits owner review and a clean full proof remains outstanding.
