# issue-28d358433265: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-real-successful-build-budget-noise)

### 2026-12-01T19:28:39.465Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Read-only review: no source edit, no build/test/process started by this agent, no fix/close/proof claimed.

ACCEPTANCE CHECK (observability record, not a behavior claim)
- wait_id game-dll-build:2026-12-01T19:07:02.459Z; kind game-dll-build; stage game_build; elapsed 60.963s; budget 60.0s (+0.963s over); started 19:07:02.459Z.
- build_id 2026-11-30T06:53:14.724296Z; request_ids [build-request-6ee153f3929a]; source_generation 11; generation null at fire time (build not yet published).
- Journal logs/2026-12-01/20261201_162405/dev-loop/events.jsonl: exactly one dev-loop.wait.over_budget (created=true, issue issue-28d358433265, line 709) and exactly one dev-loop.wait.reviewer-wake for this wait_id (queued=true, adapter=codex, wake-e940179c6ff3, line 708). One wake per occurrence confirmed.
- Every required field is present. Acceptance met; the reason value is unreadable (defect below), not missing.

WHAT THE WAIT WAS (real, SUCCESSFUL build -- not a false alarm, not a no-op)
Waited-on attempt game-dll-20261201T190702548487Z-028f7d, generation 952.
- changed_paths: src/debug/structured-log.cpp, src/physics/physical-entity.cpp, src/vehicles/vehicle-system.cpp; header_fanout 0; note 6379e7eb7850 (rl-event-trace-impl; why: logger cross-module linkage fix; expected_seconds 90).
- success=true; published 19:08:06.753Z; total 64.25s, worker_total 54.625s; compiled 3, skipped 657, jobs=10, queue_wait_max 0.016s.
- phases: object_cache_scan 9.64s, compile 36.781s, link 4.891s, publish 1.50s, coherence_validation 0.531s.
- slowest TUs: vehicle-system.cpp 33.111s, physical-entity.cpp 27.749s, module-identity-provider 3.54s (parallel, so compile wall ~= slowest TU).
- resource sidecar: 59 samples; mean host CPU 72.17%, peak 95.1%, min free mem ~3512 MB; no worker starvation (queue wait ~0). Summary .dev/build-timings/game-dll-20261201T190702548487Z-028f7d.json.

FIRST DIVERGENCE
No code/build defect caused this wait: the build succeeded. The incremental floor itself exceeds the 60s budget -- ~9.6s object-cache scan + ~37s compile of two heavy TUs (parallel, wall ~33s slowest) + ~4.9s link + ~1.5s publish = 61.75s worker / 64.25s wall. The budget fired ~1s before a successful publish.

OBSERVABILITY DEFECT (canonical issue-6e08d89b55e3; occurrence appended, no duplicate issue filed)
evidence.reason is a truncated mid-JSON tail: incremental","raw":"tree SSA incremental ...ggc":{...}}],"truncated":true},...record_overhead_ms":8.095 -- not a readable stage summary. Root unchanged: dev-loop._record_game_build_output sets game_build_detail = line.rstrip()[-240:], read as reason in check_wait_budget.

BUDGET OBSERVATION (owner build-coordinator / umbrella; policy not changed here)
Corroborates the sibling review of issue-aeda7cf7f3b9: the 60s game-dll-build budget sits below the structural floor for even small game-DLL incremental builds (~60-65s). Unlike that earlier attempt (1084s timeout, jobs=3, ~100% CPU), this one had NO resource pressure (jobs=10, queue wait ~0) and still tripped the budget. Ordinary successful builds will therefore keep fanning out one reviewer wake each. A stage-aware budget (exclude object scan/publish) or a higher threshold (>65s) would remove the expected noise.

RECURRENCE / CROSS-LINKS
Same class as umbrella issue-136d4553ff92 (account for every DLL build stage / end-to-end speed); siblings issue-aeda7cf7f3b9 (gen-950, 60.847s) and issue-331459e884a6 (gen-951, 60.629s). No duplicate issue created.

CONFIDENCE
- High: exactly-once wait/wake, field completeness, success, phase timings, 3 TUs at jobs=10, resource numbers, and the two sibling over-budget waits.
- Medium: that ~60-65s is the stable floor (single successful sample; no matched no-build baseline).
- No runtime/behavior proof applies to this observability record; none claimed.
