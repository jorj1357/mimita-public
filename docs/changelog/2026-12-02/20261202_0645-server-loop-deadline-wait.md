// 2026-12-02
/* purpose
* server fixed-tick loop deadline wait (audit S1/S2), measured
* this file DOES NOT replace the spec or the issue record
* this file DOES NOT claim 60 Hz at 99 actors (it does not hold yet)
*/

# Server fixed-tick loop: deadline wait and shared precise wait

# Task

- Task ID: session-18ea8f807328
- Session ID: session-18ea8f807328
- Owner: server-60hz-loop
- Focus: server 60 Hz pacing (S1/S2), shared precise-wait helper
- Summary: the dedicated and listen server loops waited a full `SERVER_DT`
  after doing the tick, so the period was work + 16.667 ms. Both now wait to
  the next fixed-tick deadline before the work, with one step + drop. The
  client `FramePacer` and both server loops now share one precise-wait
  implementation. `performance.server-loop-window` reports `sleep_avg_ms` and
  `period_avg_ms`.
- Status: source changed, EXE built, pinned runtime evidence recorded
- Date, time, timezone: 2026-12-02T06:45Z
- Branch: checkpoint/one-checkout-condensation-20261111
- Base commit: 97a0bf89e57c8d9316247ed09e0331c59dd4b0a8 (no commit made)
- Final commit: none (working tree)

# Pre-existing changes

- The working tree was already dirty (`config/*.json`, `docs/issues/*`,
  `devscripts/emergence-toy.py`, several specs) before this session. Those
  files were not touched here.
- `docs/specs/performance/server-tick-budget.md` was already modified by the
  earlier perf-spec session; this session appended one measured-result
  subsection and one decision-log entry to it.

# Requested behavior

User: "how come still not 60hz performance 240fps ... i want to get to those
targets even on a 100 actor juggernaut horde server", then "yes do all that".

# Specification alignment

- `docs/specs/performance/server-tick-budget.md` §"Loop deadline and precise
  wait": loop waits to a deadline, one step + drop, 1 ms waitable timer, two
  independent pacing implementations forbidden, `server.tick.rate` and loop
  phase evidence.
- `docs/specs/performance/performance.md` §"Frame pacing contract": the pacer
  keeps `maxFrames = 0` uncapped and finite caps are exact.

# Exact implementation changes

## `src/perf/precise-wait.h` (new)

- Header-only inline `mimita::precise_wait`: `nowUs`, `ensureTimerResolution`
  (dynamic `timeBeginPeriod(1)`), `waitUntilUs` (high-resolution waitable
  timer, 250 us bounded spin, late return), `waitUntil(time_point)`.
- Header-only so it adds no translation unit and no shared-header fanout.

## `src/network/server.cpp`

- Dedicated loop: added `nextTickDeadline`/`tickPeriod`; the loop now waits to
  the deadline at the top of each iteration; a whole missed tick resets the
  deadline and emits the existing `server.tick.catchup`; removed the trailing
  `sleep_for(SERVER_DT - accumulator)`; the catch-up drop accounting moved to
  the single top-of-loop owner.
- Step loop condition is `steps < maxSteps && (steps == 0 || accumulator >=
  SERVER_DT)` so exactly one authoritative step runs per paced iteration
  (never zero, never a 2-5 burst).
- Listen loop: same deadline wait, no trailing sleep.
- `ServerLoopPerf.totalSleepUs`, `recordServerLoopPerf(..., sleepUs, ...)`,
  `performance.server-loop-window` `sleep_avg_ms` and `period_avg_ms`.

## `src/video/frame-pacer.cpp`

- Deleted the local timer/wait copies and now calls
  `mimita::precise_wait::nowUs` / `waitUntilUs`. Behavior unchanged.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `src/network/server.cpp` | work then full-tick sleep | deadline wait before work | 60 Hz ceiling | `git checkout -- src/network/server.cpp` |
| `src/video/frame-pacer.cpp` | local wait copy | shared helper | one implementation | `git checkout -- src/video/frame-pacer.cpp` |
| `src/perf/precise-wait.h` | absent | shared helper | reuse | remove file |
| `docs/specs/performance/server-tick-budget.md` | PROPOSED | measured result + decision | durable record | `git checkout --` for pre-existing, or revert the two appended sections |

# Validation

- Build: EXE `2026-12-02T06:31:40.956610Z` (source generation 22), requested
  once through the root dev-loop with approved build request
  `build-request-0bf15ae95fa9`; game DLL generation 953 unchanged.
- Build note queued (`note_id=c5c0d2adf205`).
- Run A `20261202_063240` (pinned EXE above, gen 953, dust2cyberiav4, 9 NPCs).
- Run B `20261202_063430` (pinned EXE above, gen 953, jugger_horde,
  dust2cyberiav4, 99 NPCs).
- Both runs are isolated `--start-test-run` pairs; the shared mode-45 runtime
  was left running on the previous EXE.

# Measured evidence

- Run A `server.tick.rate`: 92 windows, p50 **59.06 Hz**, max 60.96,
  34/92 >= 59.9 Hz. `performance.server-loop-window`: actual_hz 57.48,
  loop_avg 11.58 ms, sleep_avg 5.77 ms, period_avg 17.36 ms.
- Run C `20261202_064032` (`zero-actor-floor` profile, mode 41, atdm,
  **0 NPCs**): 56 windows, p50 **59.11 Hz**, min 45.9, 19/56 >= 59.9 Hz;
  tick-window npcs 0, npc_avg 0.745 ms, **0.0 % of ticks over 16.667 ms**;
  loop_avg 8.80 ms, sleep_avg 9.25 ms, period_avg 18.04 ms, 6 overruns.
  This is the clean loop-floor proof: before the fix the same class of run
  produced 36-41 Hz. The remaining ~1.4 ms/iteration is loop work outside the
  measured tick (polls, ICE, logger, stdout flush, 1 Hz reports), which is
  audit S3 and needs `server.loop.phase` attribution.
- Run B `server.tick.rate`: p50 **22.4 Hz** (17.6 before the fix),
  `server-loop-window` loop_avg 41.29 ms, **sleep_avg 0.0 ms**, overruns
  25/25, 0 ticks > 100 ms.
- Run B actor owners: tick-window `npc_avg_ms` 32.96, `npc_max_ms` 50.44,
  100 % of ticks > 16.667 ms; phase per second physics 183.3, collision 139.1,
  decision 130.0, navigator 42.7, sense 30.5; aim/animation already skipping
  1518/s each.
- Journals: `logs/2026-12-02/20261202_063240/server-01/events.jsonl`,
  `logs/2026-12-02/20261202_063430/server-01/events.jsonl`,
  `logs/2026-12-02/20261202_064032/server-01/events.jsonl`.

# Regression review

- Not a regression; fixes a measured defect (audit S1/S2).
- No authoritative deferral, no behavior change to movement/collision/damage.
  The only semantic change is pacing and the single-step rule that the spec had
  already decided.

# Human acceptance

- Visual review: none.
- Gameplay review: none.
- Still unverified: 60 Hz at 99 actors (fails: 22.4 Hz), 240 FPS with 99
  actors visible on the client, and the 0-NPC floor run.

# Third step: NPC per-actor attribution (2026-12-02, later)

Build gen 959 (game DLL) added two attributions: `untimed_tail_ms` in
`npc.phase-window` / `tail_ms` in `npc.slow-update` (`src/npc/npc.cpp`) and
`ground_clamp_ms` in `npc.server-phase-window` (`src/network/server-npcs.cpp`).

Run `20261202_101344` (99 NPCs, horde, gen 959):

| Owner | Per second | Per tick (~25 ms AI) |
|---|---|---|
| physics (includes collision) | 221-232 ms | ~13 ms |
| collision | 175-176 ms | ~10.3 ms (0.10 ms/actor) |
| decision | 169-170 ms | ~10 ms (1/4-tick gated) |
| navigator + path | 67-83 ms | ~3.5 ms |
| sense | 28-37 ms | ~2 ms |
| untimed tail | 34-80 ms | 1-3 ms |
| ground clamp | 8.9-10.0 ms | ~0.4 ms |
| pair | 13.6-18.2 ms | ~0.6 ms |
| rebuild incl. pose history | 9.7-11.2 ms | ~0.4 ms |

Conclusions: the per-tick `groundHeightAt` clamp is **not** the problem
(0.37 ms/tick) and the untimed tail is small (1-3 ms/tick). The measured
owners are the collision/pair pass and the decision roster scans, exactly the
spec's actor-budget and pair-budget phases that are still unimplemented.
`npc.slow-update` spikes are single-actor: 34.9 ms `combat_ms` (tryFire),
18.5 ms `physics_ms`.

Caveat recorded in the issue: the same EXE measured 36.2 Hz p50 on gen 953 and
17.3 Hz p50 on gen 959 in this run with a similar NPC AI per tick (22 vs
25 ms), so an A/B on a quiet host is required before calling gen 959 a
regression.

# Test visibility and perf overlay (2026-12-02, same session)

Every isolated test run is now **visible and interactive by default**, with the
compact performance overlay on for the whole run.

- `devscripts/dev_loop/parallel_test_runs.py`: `start_parallel_run(...,
  visible=True, perf_report_mode=2)`; the client env gets
  `MIMITA_AGENT_HEADLESS_GUI=0` (was hardcoded `1`), the second-client path is
  visible too, and both paths enqueue `perf_report <mode>` through the agent
  command queue.
- `devscripts/dev_loop/cli.py` + `devscripts/dev-loop.py`: new `--test-headless`
  escape hatch; visible is the default.

Proof (run `20261202_110804`, EXE `2026-12-02T07:17:39.859026Z`, gen 959):
client journal `window_visible: 1`; `dev-loop.command.delivered`
`perf_report 2`; `terminal.command.received` command `perf_report` args `["2"]`;
67 `performance.report` events in ~55 s (compact 1 Hz mode).

Not done in this session (next): window placement/cascade/monitor selection,
continuous mute, window titles, `--ps`. The decision-grid change was not
started.

# Agent handoff context

- Next exact step: implement the spec's pair budget (player/damage contacts
  always this tick, non-damaging NPC-vs-NPC separation deferrable one tick,
  4096 candidate / 512 narrow per tick) for the measured 10.3 ms/tick collision
  cost, then replace the 7 O(n^2) decision roster scans with one per-tick
  spatial grid for the measured 10 ms/tick decision cost.
- Do not redo: the loop deadline change, the shared precise-wait helper, the
  1 Hz config reload gate, or the ground-clamp investigation (measured 0.37
  ms/tick, not the cause).

# Second fix in the same session (2026-12-02, later)

- Sub-phase attribution added to `performance.server-loop-window`
  (`config_avg_ms`, `drain_avg_ms`, `loop_tail_avg_ms`, plus `poll_avg_ms`,
  `pre_tick_avg_ms`, `tick_avg_ms`, `post_tick_avg_ms`).
- Measured owner: `serverPolicyPollReload` at 5.6-12 ms/loop (14 pollers at
  60 Hz). The resident loop now calls it at 1 Hz; `config_avg_ms` 0.07-0.46 ms.
- 0-actor floor after both fixes: `actual_hz` 60.16-60.82, `period_avg_ms`
  16.41-16.51, `sleep_avg_ms` 14.85-14.87 (run `20261202_071928`, EXE
  `2026-12-02T07:17:39.859026Z`).
- 99-actor horde on the quiet host: `server.tick.rate` p50 36.2 Hz
  (17.6 Hz before today), sleep 0, tick 37 ms (run `20261202_072447`, gen 953).
- Builds: EXE `2026-12-02T07:11:41.788095Z` (attribution), EXE
  `2026-12-02T07:17:39.859026Z` (1 Hz config gate).
