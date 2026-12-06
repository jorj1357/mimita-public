# NPC phase1 proof: independent review of Juggernaut goal-evidence contracts

## Changes

- Acknowledged high-priority user context `ctx-5aadcecb7a6f` (the Codex goal
  objective at `01d57da9-...\goal-objective.md`) via
  `agent-coord.py context ack`. Routing was already correct: both
  `ctx-5aadcecb7a6f` and `ctx-6d7b7de88a7c` are primary-linked to
  `issue-8bfc1ca56222`, now owned by the active worker
  `juggernaut-horde-performance`.
- Performed a read-only independent review of the proposed goal-evidence
  contracts the owner added to `docs/specs/performance/performance.md` and
  `docs/specs/performance/server-tick-budget.md` (working-tree only, owner
  still editing). Appended as issue review id 850, verdict
  `supplement-needed`, on `issue-8bfc1ca56222`.
- Did not start a duplicate quiet-host Horde run or edit the owner's files.
  `juggernaut-horde-performance` holds the active work session and owns the
  next run.

## Review findings (gaps to resolve before source implementation)

- GAP A server cadence: the goal-specific acceptance checks only per one-second
  window Hz 59.9-60.1. A sub-second stall that catches up inside one window
  could pass while a fixed tick missed 16.667 ms. Add a per-tick deadline
  assertion over the retained ordered `total_ms` list.
- GAP B frame completeness: 60 s at >=240 FPS implies ~14,400 frame samples;
  the contract does not bound batch size or require a minimum sample count, so
  a truncated capture could trivially pass. Define the batch/length bound and
  reject truncated windows.
- GAP C presentation: run `20261205_160249` client journal reports
  `display_hz: 144`, `measurement_class: visual_144`. A 240 FPS
  presented-to-display claim is not observable on this host; the result must be
  labeled render throughput, not 240 presented frames.

## Evidence

- `context ack ctx-5aadcecb7a6f` -> acknowledged 1.
- `issue review issue-8bfc1ca56222 --verdict supplement-needed` -> review id 850.
- Existing owner visible diagnostic: run `20261205_160249`, generation 1044,
  EXE `2026-12-04T23:02:41.343781Z`; client `p95_frame_ms` mean 24.518 ms,
  server six tick windows `total_avg_ms` mean 50.593 ms, HUD ~26.8 Hz; host
  contended by unrelated Vehicle Arena server PID 3124.
- `performance.fps` PERFORMANCE_4244/4259/4274 in that run report
  `display_hz: 144`.

## Gate status

- Source: no source edited; issue review appended only.
- Build: none requested or performed.
- Runtime: no new run started (avoided duplicate resource load beside the active
  owner run).
- Proof: 240 FPS / 60 Hz goal remains BLOCKED pending the owner's quiet-host
  visible pinned 60 s run and the GAP A/B/C contract resolutions.
