# Bounded entity subsystem trace request spec

## Task

- Task ID: work-484e561e3958
- Session ID: work-484e561e3958
- Agent: `trace-events-jsonl`
- Issue: `issue-7228e75c9652`
- Date: 2026-12-10
- Branch: `codex/creative-studio`
- Status: Specified and tracked; implementation and runtime proof remain open.

## Requested behavior

The user wants agents to express a trace request with an entity, subsystem,
tick range, and frequency, then use the canonical `events.jsonl` as evidence.
Concrete example: `car_1`, suspension, ticks 1200–1440, every tick.

## Findings

- Existing `vehicle.physics.tick` records include wheel suspension fields in
  `src/vehicles/vehicle-system.cpp`.
- Current `vehicle_physics` category configuration has no per-entity or tick
  window selector. Its configured trace level can produce high-volume records
  for all active cars; the implementation also lacks complete missing-range
  evidence.
- The vehicle owner and `StructuredLogger` are the existing producers and
  canonical writer. No runtime test was run in this documentation session.

## Change

Updated `docs/specs/debug-logging/debug-logging.md` with a bounded
`trace_requests` contract, a concrete JSON request, RL suspension as the first
supported slice, a reuse map, lifecycle/completeness requirements, and live
proof criteria. The spec decision links context `ctx-c9149822b815` and issue
`issue-7228e75c9652`.

Created the complete capability issue and linked the user context. The issue
remains unowned for implementation.

## Validation and limits

- `python devscripts/changelog.py --validate docs/changelog/2026-12-10/20261210_210434-bounded-entity-subsystem-trace-request-spec.md` passed.
- `git diff --check -- docs/specs/debug-logging/debug-logging.md` passed.
- No C++ or configuration changes, build, or runtime capture were performed.
- Next proof: implement request parsing/filtering through the root dev-loop,
  then validate exact sample rows, lifecycle and loss events, journal bytes,
  and tick-time impact in a pinned RL run.
