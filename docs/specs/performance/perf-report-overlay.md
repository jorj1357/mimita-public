# Performance report overlay

## Purpose

Define how the in-game performance report captures, displays, and journals
frame data. The report is a diagnostic tool. It must not become the reason a
frame misses its budget, and its numbers must name the owner of measured time.

This document is a desired-behavior specification. Current generated build
state belongs in `build/hot-reload/status.json` and the live `events.jsonl`.

## Ownership and hot boundary

- `src/perf/perf.cpp`, `perf-overlay.cpp`, `perf-commands.cpp`, and
  `perf-frame.cpp` are game-owned and hot-reloadable.
- The report may read resident mechanisms, but it must not require a cold host
  change for ordinary display, sampling, or journal fields.
- The report never writes the EXE and never controls gameplay.

## Modes

`perf_report [0|1|2|3]` selects the mode. `perf [0|1|2|3]` sets the report mode.
With no argument, both toggle between off and the last nonzero mode. The
default when enabling is **mode 2**.

| Mode | Data refresh | Display | Intended use |
|---|---|---|---|
| `0` | none | off | normal play |
| `1` | every frame | full detail every frame | short interactive inspection |
| `2` | 1000 ms wall time | compact: summary + top 5 scopes + top 5 timers | **default sustained measurement** |
| `3` | 1000 ms wall time | full detail from cached lines, redrawn every frame | full detail without per-frame formatting |

Rules:

- Sampling is wall-time based. It must not scale with render FPS or server tick
  count.
- The sample interval is `perf_sample_ms [100..10000]`, default `1000`.
- Mode 1 is diagnostic only. Do not use mode 1 to claim that the game itself is
  slow; the profiler is part of the frame.
- Mode 2 is the measurement mode for performance work and the default for
  sustained play.
- Mode 3 caches its formatted lines at the sample interval and redraws them
  every frame so the panel stays visible. Drawing cost remains visible in
  `OVERLAY`.

## Required fields

The report shows, at minimum:

- FPS, average FPS, frame ms, budget ms, and worst frame since the report
  opened.
- `HOST GAP`: full cycle time minus the game frame; includes host loop,
  post-frame logging, command queue, generation watcher consumption, and
  deferred host work.
- `GAME`: inclusive sum of non-crossed `EngineTick::*` roots.
- `SWAP`, `SLEEP`, and true `UNACCOUNTED` residual.
- `OVERLAY`: the report's own measured inclusive time.
- `SERVER RX Hz`: observed authoritative tick rate from
  `latestServerTick` deltas over a wall-time window.
- `SERVER ACTUAL Hz`: actual server outer-loop rate only when a local/listen
  server genuinely exposes it; otherwise `n/a`.
- `SERVER TICK`: latest received authoritative tick.
- `GEN`: best-effort published/ready game generation.
- Top scopes from the completed frame, sorted by self time.
- Nonzero legacy timers, sorted by time.

Server state rules:

- Not connected: `SERVER: off`.
- Connected but no recent tick: `SERVER RX: 0.0 Hz (stale)`.
- Never fabricate actual server Hz. The client cannot know a remote server's
  outer-loop rate; RX Hz is the contract.
- A local/listen server may show actual loop Hz only from a real local
  measurement.

## Journal contract

The report must be readable live from `events.jsonl` without per-frame writes.

- `performance.fps` remains an always-on compact 1 Hz event.
- While any report mode is enabled, emit one `performance.report` event per
  second with: mode, cycle/frame/host/root/swap/sleep/unaccounted, overlay ms,
  server RX/actual/tick/stale fields, published generation, and the top scopes.
- `PERFORMANCE_FRAME` remains the richer 1 Hz frame summary.
- `performance.frame-budget` is rate-limited to at most one record per second,
  even when every frame is over budget.
- No performance record may be emitted once per frame.

This is the AI feedback loop:

```text
edit source -> root dev-loop builds a new game DLL generation
-> same PID activates it -> performance.report shows new FPS/top scopes
```

## Budgets and targets

- Client target: 240 FPS minimum, 4.17 ms per frame or less, 99.99% of frames.
- Server target: 60 Hz, 59.9–60.1 Hz, 99.99% of measured windows.
- Mode 2 overlay p95 target: `<= 0.20 ms` CPU.
- The overlay must report its own cost. If mode 2 misses its overlay target,
  reduce the compact line count before changing game systems.
- A profiler screenshot is not proof that a gameplay performance target is met.

## Evidence

A performance claim requires:

- executable/build identity, process ID, run ID, and journal path;
- active game generation and report mode;
- a steady window with frame count and duration;
- FPS/percentiles and over-budget counts;
- host/game/swap/sleep/unaccounted split;
- top scopes and overlay cost;
- server RX Hz and, when available, actual local server Hz;
- separate build, runtime, and human-review claims.

## Acceptance gate rule

### R-PERF-GATE-01 — Automated 60 Hz / 240 FPS acceptance gate

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | opt-in dev-loop scenario `payload_npc_perf_gate_v1`; any run dir evaluated with `devscripts/perf-goal-gate.py --scene` | infra-evidence (`perf-gate` lane); `devscripts/perf-goal-gate.py`, `devscripts/perf-attribution.py` | - | 2026-12-06 |

One command answers whether a run held the client per-frame gate and the server
fixed-tick gate on the canonical payload scene, and, when it did not, which
owner phase failed. The command is the dev-loop scenario file; the evaluator is
`devscripts/perf-goal-gate.py`. It returns exactly `PASS` (0), `FAIL` (1), or
`INCONCLUSIVE` (2). `FAIL` and `INCONCLUSIVE` are both non-zero: missing,
capped, unfocused, minimized, stale, or gapped evidence is `INCONCLUSIVE`, never
`PASS`.

Invalid evidence wins over a measured dip. If the host was saturated, the
window was not focused, the raw stream was truncated, the roster or scene did
not match, or the build identity could not be re-verified, the verdict is
`INCONCLUSIVE` even when the measured values are over budget, and the measured
values stay in the report as advisory data. Conversely, producing fewer frames
or ticks than the target rate is a measured miss (`FAIL`), not missing
evidence: the raw stream is complete and the client or server simply did not
produce 240 FPS or 60 Hz. Host contention means host CPU at or above 90% in at
least three one-second observations inside the measured window.

This rule owns the report shape and the three verdicts only. The numeric client
and server acceptance belongs to `R-PERF-CLIENT-240-01`
(`docs/specs/performance/performance.md`) and `R-NPC-SERVER-60HZ-01`
(`docs/specs/npc-behavior/npc-brain.md`). This rule cites those numbers through
the config keys below and must not restate, relax, or override them.

Evidence layers:

- The server fixed-tick rate is EXE-owned: it is produced by the host loop in
  `src/network/server.cpp` and can only change in an EXE build. A DLL-only
  publish is never new 60 Hz evidence; a gate report records the pinned EXE
  build id, executable SHA-256, and EXE source generation alongside the game
  DLL generation and SHA-256.
- The client per-frame cost is EXE+DLL-owned: a new DLL generation invalidates
  earlier client FPS evidence and requires a new measured run.
- A run whose executable identity cannot be re-verified as the pinned published
  artifact is `INCONCLUSIVE` with reason `stale_exe`.

One sampled source per quantity: server rate only from
`performance.server-tick-window` raw `tick_samples` plus `server.tick.rate`;
client FPS only from `performance.fps` raw `frame_samples_ms`. The gate never
recomputes FPS or Hz from wall-clock loops, `PERFORMANCE_FRAME`, or
`performance.resource-window`.

The canonical payload scene is launch mode 79 (`mimita-pipes`, payload, one
client plus 23 roster NPCs, client AI active). It is the only accepted payload
scene. A run that launches a different roster (for example a `--npcs` override)
is `INCONCLUSIVE` with reason `roster_mismatch`; there is no silent fallback to
a smaller scene.

The measured window is the last `acceptance_window_seconds` of the continuous
visible-sampler interval. The scenario warmup (match active, 240 FPS target,
uncapped frame pacer, client AI) sits outside acceptance, so a startup hitch is
not scored as a gameplay dip; any over-budget frame or late tick inside the
measured window still fails.

The gate is opt-in per scenario for now: a scenario JSON declares
`perf_gate: {"scene": "<scene id>"}` and only then does the dev-loop post-run
hook evaluate, persist, and report. Automatic evaluation of every run returns
later, when the measured cost of the test is small enough.

Numbers: `client_frame_budget_ms`, `server_tick_budget_ms`, `server_min_hz`,
`server_max_hz`, `acceptance_window_seconds`, `min_frame_samples`,
`max_visible_observation_gap_seconds`, `allowed_dropped_steps`
(`config/invariants/performance.json`).

Good events: `perf.gate.pass` once per evaluated run with `scene`, `run_id`,
`exe_build_id`, `exe_source_generation`, `game_generation`, `game_dll_sha256`,
`window_s`, `min_hz`, `max_hz`, `max_tick_ms`, `max_frame_ms`, `frames`,
`ticks`, `dropped_steps`, `measurement_class`, and `visible_240`; and
`dev-loop.perf-gate.pass` with the persisted report path.

Bad events: `perf.gate.fail` with `owner_phase`, `owner_function`, and up to 12
slowest ticks/frames; `perf.gate.invalid` with `reason` in {`headless`,
`capped`, `unfocused`, `minimized`, `stale_exe`, `host_contention`,
`sample_gap`, `scene_mismatch`, `roster_mismatch`, `display_unmeasured`,
`client_ai_inactive`, `gameplay_absent`, `short_window`, `scene_missing`,
`read_error`, `invalid_evidence`}; `dev-loop.perf-gate.fail` or
`dev-loop.perf-gate.invalid`; any scenario run that exits 0 without a
`perf.gate.pass` when it declared a `perf_gate` scene.

Falsifier: a `perf.gate.pass` while a human or an independent clock observes a
dip inside the measured window, or a `PASS` produced from fewer samples than
`min_frame_samples` or a shorter window than `acceptance_window_seconds`.

## Non-goals

- Per-frame logging or per-frame journal flushes.
- Hiding unaccounted time inside an "other" bucket.
- Treating a synthetic self-test as user-visible performance evidence.
- Using the overlay as gameplay acceptance.

## Decision log

- 2026-12-06 — The post-run acceptance gate is **opt-in per scenario**
  (`perf_gate` block in the scenario JSON), not automatic for every dev-loop
  run. Rationale: a full 60 s visible payload run plus evaluation is too
  expensive to pay on every unrelated scenario today; the user asked for it to
  become automatic only once the test is quick and efficient enough. Agreed by
  the user in `ctx-cf662e722261`; tracked in `issue-e69d9b2c3837`.
- 2026-12-06 — `INCONCLUSIVE` exits non-zero (2) and can never be reported as a
  pass, because "we did not measure" and "we measured and it held" must stay
  distinguishable in an automated loop. User decision in
  `ctx-cf662e722261`; tracked in `issue-e69d9b2c3837`.
- 2026-12-06 — Evidence is layered (EXE owns 60 Hz, EXE+DLL owns client frame
  cost) and launch mode 79 is the only canonical payload scene; a smaller
  `--npcs` roster is `INCONCLUSIVE`, not a fallback. User agreed in
  `ctx-cf662e722261`; tracked in `issue-e69d9b2c3837`.
- 2026-12-06 — Acceptance scores the last 60 s of the continuous visible
  window, after the scenario's 10 s warmup, instead of the whole run. Rationale:
  startup shader/asset work is not steady-state gameplay, and the scenario
  already warms before measuring; a hitch inside the measured tail still fails.
  Implemented as `common_window.policy` in `perf-goal-gate.py` and proven by the
  warmup/tail self-test pair; tracked in `issue-e69d9b2c3837`.
- 2026-12-06 — Invalid evidence takes precedence over a measured dip, and a
  frame/tick count below the target rate is a measured `FAIL`, not missing
  evidence. Rationale: the first unfocused, host-saturated acceptance run
  measured real slowness but could not attribute it to a code owner, so calling
  it `FAIL` would have sent an optimiser after a contaminated number; equally,
  a slow client produces fewer than 14,400 frames, which is a real 240 FPS miss
  and must not be excused as `INCONCLUSIVE`. Host contention is three or more
  one-second samples at or above 90% CPU. Proven by the self-test precedence
  mutations; tracked in `issue-e69d9b2c3837`.

## Draft target: performance coverage for every mode

### R-PERF-MODE-COVERAGE-01 — Every mode has a protected performance workload

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | every registered and newly added game mode | performance; `devscripts/performance-scenes.json`, `devscripts/perf-goal-gate.py` | - | 2026-12-07 |

Every existing mode MUST have a representative, reproducible performance workload that measures the client against `R-PERF-CLIENT-240-01` and the authoritative server against `R-NPC-SERVER-60HZ-01` where that mode uses an authoritative server. Every new mode MUST add its workload and behavior regressions to the mode registry before the mode is accepted. A change to a mode MUST rerun its applicable behavior and performance regressions; the complete matrix MUST be rerun for shared engine, physics, rendering, or networking changes that can affect multiple modes. Missing or invalid evidence is `INCONCLUSIVE`, never `PASS`.

The workload matrix, supported hardware profile, cost budget, exact event coverage, and registration enforcement are pending review under `issue-f7be57b463a0`. This draft does not claim any current mode passes and does not replace Rocket League's creator-led handling acceptance.

## Decision log

- 2026-12-07 — The performance target is to extend representative 240 FPS / 60 Hz performance coverage from the current opt-in Payload scene to every existing mode, and require future modes to add applicable performance and behavior regressions before acceptance. Mode-specific changes rerun their relevant suites; shared engine changes rerun the affected matrix. The existing opt-in execution policy remains in force while the all-mode workload matrix and affordable run strategy are designed. Rationale: the user explicitly asked for consistency across current modes and regression protection for later additions, while the Dec. 6 decision keeps the costly visible gate opt-in until it is quick and efficient enough. Context `ctx-ef899dcffc4f`; tracked by `issue-f7be57b463a0`.
