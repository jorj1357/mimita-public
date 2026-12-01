# Performance regressions

Domain regression index. Each linked record owns its chronology and evidence.

Entries: 19
---

## Evidence-backed recurring problems and fixes

| Recurring pattern | Evidence-backed response |
|---|---|
| NPC, contact, or per-actor work overruns fixed-tick budget. | Record phase timings, precompute map data before ticks, and optimize the measured owner. |
| Synchronous journal or recording I/O stalls a tick or heartbeat. | Buffer diagnostics and move merges/writes off latency-sensitive paths; inspect the exact run. |
| Fixed-step loop sleeps or loses time outside the measured tick. | Wait to a deadline with a high-resolution timer; instrument the whole loop, not only the tick body. |
| New workload lands without a cost gate. | Pin a canary scenario with a numeric gate and a per-actor budget before merge. |
| Per-entity JSON, formatting, or allocation on a hot path. | Change-edge or 1 Hz aggregates; enqueue a struct and format on a worker. |
| No cadence or LOD for distant or invisible work. | Relevance/cadence table; freeze or throttle far actors; never simulate presentation offscreen. |

---

## Entry 1 — NPC Avatar Frame Stall

- Recorded: 2026-09-09T11:51:43Z
- Status: ATTEMPTED FIX (1)
- Summary: docs/specs/performance/performance.md
- Detail: [npc-avatar-frame-REG-2026-09-09.md](npc-avatar-frame-REG-2026-09-09.md)

## Entry 2 — Frame Timing Policy Repeats

- Recorded: 2026-09-21T01:23:53Z
- Status: UNRESOLVED
- Summary: - docs/architecture/time-and-formatting/time-and-formatting.md - docs/features/live-code-development/live-code-development.md
- Detail: [frame-timing-policy-REG-2026-09-21.md](frame-timing-policy-REG-2026-09-21.md)

## Entry 3 — Repeated Background Work in the Frame Loop

- Recorded: 2026-09-21T02:00:00Z
- Status: SOLUTION AS OF 2026-09-21T02:54:48Z
- Summary: docs/features/live-code-development/live-code-development.md
- Detail: [repeated-background-work-REG-2026-09-21.md](repeated-background-work-REG-2026-09-21.md)

## Entry 4 — Animation and death frame choppiness

- Recorded: 2026-10-28T13:34:00Z
- Status: ATTEMPTED FIX (1) — major measured improvement; full performance acceptance remains open
- Summary: docs/specs/performance/performance.md
- Detail: [animation-death-frame-REG-2026-10-28.md](animation-death-frame-REG-2026-10-28.md)

## Entry 5 — Weapon hot reload re-scanned the animation library per melee action

- Recorded: 2026-11-01T22:55:00Z
- Status: IMPLEMENTED IN SOURCE; FREEZE REDUCED; LONG-RUN VISUAL PENDING
- Summary: docs/specs/debug-logging/debug-logging.md
- Detail: [weapon-reload-full-REG-2026-11-01.md](weapon-reload-full-REG-2026-11-01.md)

## Entry 6 — Fixed-tick stalls from NPC containment and per-record journal flushes

- Recorded: 2026-11-03T19:09:00Z
- Status: ATTEMPTED FIX (1) — containment path removed and flush bounded; runtime review pending
- Summary: 707 fixed-tick stalls with NPC stage 112-320 ms, and every Important event flushed the journal under a cross-process mutex.
- Detail: [server-tick-budget-REG-2026-11-03.md](server-tick-budget-REG-2026-11-03.md)

## Entry 8 — Fullscreen shadow cadence flicker

- Recorded: 2026-11-04T00:13:49Z
- Status: ATTEMPTED FIX (2) — source cadence restored; mode 6 visual review pending
- Summary: Fullscreen mode 6 world flicker recurred after shadow-map updates were switched back to alternating frames for performance.
- Detail: [fullscreen-shadow-cadence-REG-2026-11-04.md](fullscreen-shadow-cadence-REG-2026-11-04.md)

## Entry 9 — Streamed world frame stalls

- Recorded: 2026-11-06 (exact time unknown)
- Status: UNRESOLVED — radius-10 repeat run pending
- Summary: Earlier two-cell-radius run exceeded the 4.17 ms frame budget;
  measured stall windows included menu, swap, and audio work.
- Detail: [streamed-world-frame-stalls-REG-2026-11-06.md](streamed-world-frame-stalls-REG-2026-11-06.md)

## Entry 10 — FCS journal rotation stalls and NPC tick overload

- Recorded: 2026-11-08T02:22:00Z
- Status: PARTIAL FIX — synchronous journal copy removed; NPC tick overload and
  reconnect remain unresolved
- Summary: A 100 MB JSONL segment copy held the server journal writer for
  870.635 ms. Separate FCS runs show 19 NPC updates taking about 50–100 ms per
  server tick, with repeated client reconnect failures.
- Detail: [fcs-journal-rotation-and-npc-tick-REG-2026-11-08.md](fcs-journal-rotation-and-npc-tick-REG-2026-11-08.md)

## Entry 11 — Build time and cold-build frequency

- Recorded: 2026-11-08T22:45:00Z
- Status: MITIGATION COMMITTED — matched full-rebuild timing and causal attribution remain open
- Summary: The previous four-job/below-normal policy was replaced with all logical processors at high priority. A later 11m40s cold lane build exposed zero ccache hits and a stale last-file status display; module workers were also missing shared-cache setup. Wide-header fan-out and cold dependency invalidation can still require many compile units.
- Detail: [build-time-REG-2026-11-08.md](build-time-REG-2026-11-08.md)
- Gold reference: [Build speed, one dev-loop, and liveable iteration](../../gold/2026-11-09-build-speed-and-diagnosis-reference.md)
## Entry 12 — Client frame budget remains unmet

- Recorded: 2026-11-15T02:21:00Z
- Status: OPEN — measured client frame windows are over the 4 ms / 240 FPS target; fix not accepted
- Summary: Current resident and hot clients complete only about 10–50 ms average frames. 100% of sampled frames exceed 4 ms. The largest measured scopes are simulation lifecycle, actor-pair collision, hot-reload/module polling, weapon containment, shadows, UI, and swap. Cosmetic rendering is not the measured CPU bottleneck.
- Detail: [fps-frame-budget-REG-2026-11-15.md](fps-frame-budget-REG-2026-11-15.md)

## Entry 13 — Unaccounted frame time was computed from the wrong frame

- Recorded: 2026-11-16T20:45:00Z
- Status: SOURCE CORRECTED — live accounting observed; 240 FPS target remains open
- Summary: The overlay compared the previous full `gFramePacer` cycle to the current partial legacy `PerfTimes` totals. It now uses the completed frame's `gPerfScopes`, names the host gap, and reports the true residual. Observed residual dropped to 0.04 ms; `GAME` remained about 31 ms in the same scene.
- Detail: [unaccounted-frame-time-REG-2026-11-16.md](unaccounted-frame-time-REG-2026-11-16.md)

## Entry 14 — Non-ragdoll player animation stall

- Recorded: 2026-11-17T16:00:00Z
- Status: OPEN — ragdoll mode bypasses a costly non-ragdoll path
- Summary: Ragdoll mode early-returns from `updateProceduralAnimation()` and skips normal final-pose containment. Non-ragdoll mode measured `PlayerAnimation` up to ~169 ms and `Physics::CollisionSteps` ~29–32 ms. Ragdoll is a diagnostic bypass, not the fix.
- Detail: [nonragdoll-animation-stall-REG-2026-11-17.md](nonragdoll-animation-stall-REG-2026-11-17.md)

## Entry 15 — Fixed-tick loop sleeps a full tick after ticking

- Recorded: 2026-12-01
- Status: OPEN — deterministic code defect; fix pending
- Summary: the dedicated loop resets `accumulator = 0.0` after one step and then
  sleeps `SERVER_DT - accumulator`, so the loop period is `tick + 16.667 ms`.
  With no `timeBeginPeriod(1)`, sleep overshoot lowers it further. A 1.5 ms tick
  is capped near 55 Hz (measured ~38); a 12 ms tick near 35 (measured ~28).
- Detail: [perf-240-60-code-audit-REG-2026-12-01.md](perf-240-60-code-audit-REG-2026-12-01.md) §S1, §S2

## Entry 16 — Server NPC work is unbounded per actor

- Recorded: 2026-12-01
- Status: OPEN — phase budget and nav deferral pending
- Summary: every living NPC runs movement, physics, collision, animation and
  pose every tick with no per-actor slice; an extra ground query runs per NPC
  per tick; full pose history is copied per NPC per tick; target selection does
  roster-wide scans. One actor can consume the tick (measured 436 ms path,
  294 ms navigator on a single PATROL actor).
- Detail: [perf-240-60-code-audit-REG-2026-12-01.md](perf-240-60-code-audit-REG-2026-12-01.md) §N1-§N7

## Entry 17 — Client builds JSON per remote actor per frame

- Recorded: 2026-12-01
- Status: OPEN
- Summary: `renderPlayerInternal` builds and dumps an 11-key JSON per remote
  actor every frame for change detection; `traceReplica` does the same. At 99
  actors and 240 FPS this is ~24k JSON builds/s before any drawing.
- Detail: [perf-240-60-code-audit-REG-2026-12-01.md](perf-240-60-code-audit-REG-2026-12-01.md) §C1

## Entry 18 — Effects run collision raycasts on the render frame

- Recorded: 2026-12-01
- Status: OPEN
- Summary: `EffectPartSystem::Update` processes up to 12 blood-decal requests
  per frame, each up to 3 segment traces, each scanning candidate triangles and
  all `world.blocks`. Measured 4.75 ms median self time on frames where it
  appears in the top scopes.
- Detail: [perf-240-60-code-audit-REG-2026-12-01.md](perf-240-60-code-audit-REG-2026-12-01.md) §C6, §C7

## Entry 19 — Logging queue spec not implemented; payload truncation hidden

- Recorded: 2026-12-01
- Status: OPEN
- Summary: `debug-logging.md` §11 requires a bounded queue with a formatting
  worker; `StructuredLogger::writeEvent` still builds JSON and writes under a
  mutex with `fflush` on the caller. The DLL log bridge truncates a fields
  payload above 16 KB, and the host stores the invalid JSON as an unparsable
  `{"raw": ...}`; the 60-frame `performance.resource-window` report is lost.
- Detail: [perf-240-60-code-audit-REG-2026-12-01.md](perf-240-60-code-audit-REG-2026-12-01.md) §N7, §I2

