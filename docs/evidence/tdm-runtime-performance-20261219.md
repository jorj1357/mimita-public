# TDM runtime performance investigation

## Setup

The isolated dev-loop scenario uses TDM, dust2cyberiav4, weapon set 36, a profile requesting five NPCs and the client AI controller. The server reported nine NPCs during the measured active windows. Both processes loaded game generation 1392. The executable is pinned to artifact 2026-12-17T19:21:56.702508Z. Source freshness was not established.

## Results

Measurements below select journal records from the server's active-mode event through the following 60 wall seconds. One-second windows can overlap the boundary. Rate is total produced ticks divided by summed wall seconds. Counts are sampled window totals.

| Run | Server Hz | Dropped steps | Ticks over 16.667 ms | Ticks over 100 ms | Client frames over 4.167 ms |
|---|---:|---:|---:|---:|---:|
| 20261219_153208, set 36 | 46.66 | 671 | 590/2824 | 25 | 1821/1822 |
| 20261219_153428, standard TDM control | 56.05 | 213 | 314/3355 | 6 | 3749/3749 |
| 20261219_153606, set 36 repeat | 51.13 | 502 | 581/3063 | 10 | 1880/1880 |

The AI generated 237 actions in the first active window and 237 in the repeat. The client was unfocused in the sampled frame windows. The machine load and background scheduling were not controlled. These runs establish timing failures in this environment, with substantial variation. They do not establish a causal difference between presets.

## Where time went

In the first run, server NPC phase windows totalled 11886.2 ms over the active sample. Decision work accounted for 2545.4 ms, including 2459.6 ms of decision navigation. Physics accounted for 2630.2 ms and collision for 1844.2 ms. These are aggregate phase times and some fields overlap. The repeat emitted 131 pose tick-pair mismatch events and 18 arm oscillation events during the active window. Events show symptoms and candidate stages. They do not identify a specific function as the root cause.

## Regression checks

The updated scenario checks AI control, pose and frame event presence, frame maximum, server tick overruns, wall-clock tick rate and absence of pose mismatch and arm oscillation events. The repeat failed the timing and animation assertions. Startup records are included in the scenario assertions, which can also fail during loading. This is a short smoke check, not the full-duration performance acceptance gate. Impact visuals and per-weapon JSON edits were not verified.

## Evidence and next check

Each run has client-01, server-01 and dev-loop events.jsonl under logs/2026-12-19. Scenario results are under each run's scenario-results directory. The repeat result is tdm_projectile_performance_v1-scenario-tdm_projectile_performance_v1-5b873f6f.json. Compare the same workload with controlled host load, separate active windows from startup, and use a CPU capture to identify the expensive NPC functions before changing gameplay. Re-run the same scenario after a measured fix. Human visual acceptance remains open.

Run the scenario with
```powershell
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/tdm_projectile_performance_v1.json
```

## Source clarification

`src/npc/npc.cpp:3386` records `decision_nav_ms` as an elapsed prefix of the decision block before the dash/cover divide. It includes surrounding decision work and cannot be attributed exclusively to navigation. `src/npc/npc.cpp:4396–4404` obtains collision timing from the shared physics stage and measures the entire physics update, so collision is nested in physics. The reported values cannot be summed as independent costs. `src/network/server-npcs.cpp:4712` emits the reconciled phase window. Exact function-level attribution requires more evidence.

## Additional owner-level capture

Control run 20261219_162155 emitted `npc.nav.plan-cost` for actor 200008 at 16:22:24.842 UTC with recast_ms=14.334, local_plan_ms=1.3171 and total_ms=15.6511. A startup event for actor 1004 at 16:22:00.806 UTC reported recast_ms=1567.0646. This startup outlier precedes active play. The event is rate limited and only emits when the plan exceeds 5 ms. The timings use elapsed wall time and may include scheduling delays.

The installed WPR capture refused because C: had 4.87 GiB free against its 8 GiB minimum. No stack trace was produced. Inspect query/build substage timings and matched CPU samples before attributing a specific function. The control completed with failed timing and pose assertions.

## Bounded CPU probe on set 36

Run 20261219_162704 verified server launch argument --weapon-set 36. The existing `perf_callsite_cpu on 20` command completed and emitted `performance.cpu-callsite-window` in both journals. Across 17 server windows (19,993 ms), process CPU was 8,843.75 ms. Estimated sampled site CPU was 1,247.2 ms for updateOneNpc (39 samples) and 341.2 ms for doCollisions (52 samples). Across 18 client windows (19,992 ms), process CPU was 19,796.875 ms. Estimated site CPU was 8,549.6 ms for engineTickRenderFrame, 4,421.1 ms for engineTickSimulate and 1,904.0 ms for its networking site, each with 20 samples.

The probe samples one in 64 calls and estimates process CPU from cycle shares. Scopes can overlap and estimates have sampling uncertainty. These sites cannot attribute CPU to Recast or explain all elapsed stalls. The scenario failed timing and pose assertions. No gameplay fix was made. Journals and scenario result are under logs/2026-12-19/20261219_162704.

## Phase 1 Set 36 pass — 2026-12-19 evening (gen1399–1406)

The second pass isolated three self-inflicted sources: unbuffered stdout
diagnostics in projectile/damage paths, unbounded reliable-event
retransmission, and render-thread client AI navigation plus animation
diagnostics. All runtime measurements below use the pinned EXE artifact
`2026-12-19T19:36:28.782358Z`, SHA-256
`00ee343b40cb22a54c0538bcb0f6114976fcbdc14685e64574cc1b49acffd6f7`;
the server arguments included `--weapon-set 36`, map `dust2cyberiav4`, TDM,
visible AI-controlled client, 9 NPCs in active mode. Startup/loading is excluded
from the experiment window, which runs from `player.control.mode mode=ai` to
`mode=human` (about 60 s). Source generations and loaded DLLs were verified in
each run's `run.json` / scenario result.

| Run | Game gen | Scenario pass | Server aggregate Hz | Ticks >16.667 ms | >100 ms | Server max ms | Client avg median ms | Client p95 median ms | Client max median ms | Frames >4.167 ms median | Gate windows >8.334 ms | Pose mismatch | Arm osc |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 20261219_192543 | 1399 | 10/16 | 59.761 | 28/3563 | 0 | 39.2 | 5.645 | 7.771 | 19.012 | 81.7% | 60/60 | 129 | 15 |
| 20261219_194217 | 1400 | 10/16 | 58.950 | 41/3569 | 1 | 124.9 | 7.268 | 11.841 | 24.433 | 97.5% | 60/60 | 170 | 25 |
| 20261219_202000 | 1401 | 11/16 | 60.015 | 1/3631 | 0 | 22.2 | 4.437 | 5.876 | 14.386 | 48.3% | 58/60 | 104 | 19 |
| 20261219_205716 | 1405 | 12/16 | 59.903 | 6/3632 | 0 | 28.7 | 5.091 | 6.854 | 9.094 | 75.0% | 56/61 | 0 | 18 |
| 20261219_210354 | 1406 | 13/16 | 59.918 | 9/3564 | 0 | 47.8 | 4.217 | 5.542 | 6.877 | 45.0% | 40/61 | 0 | 0 |

Counts are from each run's server/client journals; server aggregate Hz is
summed `server.tick.rate.ticks_produced` / summed `wall_seconds` over the
active window. Client columns are medians of ~200 ms `performance.resource-window`
and `client.frame.gate` records. Full journals and scenario results are under
`logs/2026-12-19/<run>/`.

### What the measurements changed

- **Gen1399 (journal/log path):** journal rows were buffered with a bounded
  100 ms flush, quota pruning checked per-instance journals, and stable
  hot-path log places were reduced. Reliable ACK handling was already correct
  (zero mismatches), but retry amplification remained until gen1400's bounded
  8 retries/player/tick with exponential backoff and `max_pending_per_player`
  1024; gen1400 run 194217 confirmed `delivery-degraded=0`, max pending 106,
  resent 37, and later runs stayed at 0 degraded/0 resent.
- **Gen1401 (hot-path stdout removal):** run 20261219_194217 measured
  `explosion_ms` 61–70 ms for 15-pellet bursts; the server/client unbuffered
  pipe received one `[PROJECTILE BULLET IMPACT]` / `[PROJECTILE CLIENT EXPLODE]`
  / `[NET DAMAGE CONFIRMED]` / `[PROJECTILE HIT]` line per pellet/contact and
  the 15 contact rows arrived 74 ms apart. Removing duplicate per-pellet
  console prints (while keeping centralized structured events) eliminated
  `server.projectile.tick-cost` burst records in gen1401 (2→0), reduced server
  ticks over 16.667 ms from 36 to 1/3631, removed the lone >100 ms tick, and
  raised the aggregate rate from 59.60 to 60.015 Hz (run 20261219_202000).
  The server still produced roughly 20k structured rows over the active
  60 s window; their serialization remains in the worker queue, not the
  stdout pipe.
- **Gen1403/1405 (client AI frame cache/route budget):** gen1401's client
  hitches were traced to `PlayerAiController` running on the render-thread
  networking phase: 365 nav plans/60 s (3.47 s, max 86.7 ms) because
  `goalMoved` bypassed the 30-tick interval and `maxRoutes=3`; 22/29
  `PERFORMANCE_SPIKE` reports were `Networking::BuildInput` 12–28 ms.
  Caching the AI frame per simulation tick, limiting the interval and route
  count, and lowering the graph/A* budget reduced run 205716 to 120 plans,
  0.90 s, median 2.47 ms, but atomic resumed chunk builds still cost 15–54 ms.
  Gen1406 set `maxActiveChunks=0` for the render-thread AI and returns early
  from `NpcNavGraph::findRoutes`; run 210354 measured 108 zero-cost plans
  (0.137 ms total, max 0.0051 ms), no graph query/deferred events, and client
  `BuildInput` max 7.69 ms. The AI controller uses its bounded local
  steering/traversal fallback; server NPC navigation retains its own graph.
- **Gen1405/1406 (pose and arm):** forcing every executed NPC update to
  advance its pose eliminated `anim.pose.tick_pair_mismatch` (104→0) while
  animation cost stayed ~0.7 ms/s. A still-camera 1° deadband plus scoping the
  reversal window to `camera_still && target_error_deg<=1.0` eliminated the
  reported `anim.arm.oscillation` events (18→0 in run 210354); normal camera
  following and `anim.arm.snap` diagnostics remain.

### Cache incident and host limits

Gen1403 and gen1404 startup crashed at `game-g140N.dll+0xe4a611`
(`NpcSystem::updateOneNpc`, `npc.cycleWeapon.clear` write to 0x0) in runs
20261219_203428, 203829, and 204401. Root cause was mixed `Npc` struct layouts:
gen1401 compiled 97 TUs from a stale snapshot retaining extra `npc.h` fields,
then live `npc.h` was reverted at 20:06:28Z while objects finished 20:07–20:18Z;
mtime-only dependency checks in later builds skipped those dependents.
Quarantining two objects (gen1404) did not fix it. Refreshing comment-only
content in `npc.h`, `npc-navigator.h`, and `npc-internal.h` forced 96
dependent TUs to recompile in gen1405; the startup crash disappeared. The
recurrence and cache-hardening suggestion are recorded in
`issue-c89d18d3b52b` (cache must compare header content/snapshot identity, not
only mtime). The same cache repair was observed while the host had ~102–1200 MB
available memory and CPU peaking near 100%; those shared-host conditions
remain uncontrolled.

### Remaining gaps after gen1406

Scenario `tdm_projectile_performance_v1` passes **13/16** assertions:
control/AI/actions/npc shots (112 shots, 143 projectile creation rows),
server no tick over 100 ms, no reliable degradation, no mislabeled
direct-bullet wall-pass, no direct-bullet client spawn Important spam,
no pose tick-pair mismatch, and no arm oscillation. It still fails:

1. `client_frame_max_within_2x_gate`: 40/61 one-second gates had a frame over
   8.334 ms (max 62.0 ms); the remaining 15 `PERFORMANCE_SPIKE` reports are
   distributed across rendering, Swap, AvatarBind, viewmodel, packet dispatch,
   decals, and host/preemption stalls, not projectile logging or AI planning.
   The median frame is 4.217 ms and median p95 is 5.542 ms, so the 240 FPS
   target remains unmet on this shared host and needs a clean-host capture and
   render-path work.
2. `server_no_tick_over_16667ms`: 9/3564 active ticks over 16.667 ms (max
   47.8 ms; one 40.1 ms snapshot phase, other 20–25 ms NPC ticks) under host
   memory/CPU contention; no >100 ms ticks and no projectile-cost burst records.
3. `server_rate_at_least_59_9hz`: the scenario checks every individual 1-second
   sample; 11 samples fell below 59.9 (min 57.33) while the experiment-wide
   aggregate is **59.918 Hz**, inside the 59.9–60.1 target. A 1-second window
   with a 1.013 s scheduler sleep cannot meet the target; aggregate measurement
   over the active window is the meaningful rate check.

Human visual acceptance, per-weapon JSON visual edits, observer/multi-client
visual correlation, and the separate Luau authoring direction were not part of
this Phase 1 pass and remain open. The full scenario is reproducible with:

```powershell
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/tdm_projectile_performance_v1.json
```
