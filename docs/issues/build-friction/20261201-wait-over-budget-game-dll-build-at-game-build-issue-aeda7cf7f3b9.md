# issue-aeda7cf7f3b9: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-real-build-friction-timeout)

### 2026-12-01T19:19:28.276Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake-428d12a62658). Read-only: no source edit, no build/test started by this agent, no fix/close/proof claimed.

ACCEPTANCE CHECK (observability record, not a behavior claim)
- wait_id game-dll-build:2026-12-01T18:18:50.906Z; kind game-dll-build; stage game_build; elapsed 60.847s; budget 60.0s; started 2026-12-01T18:18:50.906Z.
- build_id 2026-11-30T06:53:14.724296Z; request_ids [build-request-77410c363899]; source_generation 0.
- Journal logs/2026-12-01/20261201_162405/dev-loop/events.jsonl: exactly one dev-loop.wait.over_budget (created=true, issue issue-aeda7cf7f3b9, line 82) and exactly one dev-loop.wait.reviewer-wake for this wait_id (queued=true, adapter=codex, wake-428d12a62658, line 81). One wake per occurrence confirmed.
- Every required field is present. Acceptance is met; the reason value is unreadable but present (see observability defect below).

WHAT THE WAIT WAS (real build, not a no-op)
Waited-on attempt game-dll-20261201T181850977988Z-adebc8 (requested target generation 950).
- changed_paths: src/debug/structured-log.cpp, src/physics/physical-entity.cpp, src/vehicles/vehicle-system.cpp, plus headers src/debug/structured-log.h and src/vehicles/vehicle-types.h.
- It was a whole-DLL recompile: 659 sources, jobs=3 (auto policy under pressure), object cache b10e3a31b3ae8637, seeded=0; 228 translation units completed before the kill.
- game-build.started 18:19:09.644Z; last completed TU row seq 538 src/network/server-packet-chat.cpp at elapsed 1073656 ms; stage worker_supervised failed reason=timeout at 18:36:54.831Z (1062.6s); game-build.failed 18:36:55.225Z, failed_phase attempt_timeout, exit 124, total 1084.031s vs note budget 150s (class over-5x, +934.031s).
- Resource sidecar: 959 samples, mean host CPU 85.49%, peak 100.0%, minimum available memory 714,743,808 B (~681.6 MiB), jobs=3, max per-TU queue wait 1010.594s.
- Successor attempt game-dll-20261201T184612010579Z-ee1ef4 also failed (978.485s, compiled 350, link undefined vehiclePhysicsTraceEnabled), corroborating the header-fanout/full-rebuild blowup. Generation 952 finally published in 64.28s only after note f7d9f7ff9cbc reduced header fanout (header_fanout 0). Summary: .dev/build-timings/game-dll-20261201T181850977988Z-adebc8.json.

FIRST DIVERGENCE
The note attached to this attempt (22e953baf853) changed src/debug/structured-log.h (reported 346 dependents) and src/vehicles/vehicle-types.h without recording --header-fanout. The resulting dependent recompile (350+ TUs) ran with only jobs=3 under 100% peak host CPU, so it could not finish inside the 1080s worker cap. The 60.847s wait was therefore correct, not a false alarm: a whole-DLL recompile cannot complete in 60s.

OBSERVABILITY DEFECT (recorded on canonical issue-6e08d89b55e3, no duplicate filed)
evidence.reason is a truncated mid-JSON tail: 45875.0,build_attempt_id:game-dll-20261201T181850977988Z-adebc8,...,progress_write_ms:10.675,record_overhead_ms:12.568 - not a readable stage summary. Root unchanged: devscripts/dev-loop.py _record_game_build_output sets game_build_detail = line.rstrip()[-240:], read as reason in check_wait_budget (~line 3915). Filed as an occurrence on issue-6e08d89b55e3.

BUDGET OBSERVATION (for umbrella/build-coordinator)
The 60s game-dll-build budget sits below the structural floor for even tiny game-DLL builds: the successful 3-TU generation-952 attempt took 64.28s total (object scan 9.6s + compile 36.8s + link 4.7s + publish 1.2s) and also tripped an over-budget wait (issue-28d358433265, 60.963s). A stage-aware budget or a higher game-dll threshold would remove this expected noise; that is a policy decision for the owner, not a change this reviewer makes.

RECURRENCE / CROSS-LINKS
Same class as umbrella issue-136d4553ff92 (account for every DLL build stage / end-to-end speed) and sibling over-budget records issue-331459e884a6, issue-28d358433265, issue-d220df93f7cb. Treated as an occurrence of the existing class; no duplicate issue created.

RECOMMENDATIONS (owner build-coordinator / rl-event-trace-impl; no fix claimed here)
1. Require --header-fanout on any note touching structured-log.h, vehicle-types.h, or physics headers, and report >50 fanout as an over-5x load per the AGENTS.md header-fanout gate.
2. Do not schedule a header-fanout rebuild while the auto policy has already dropped jobs to 3 / host CPU ~100%; defer behind resource pressure as the postmortem suggests (worker pool is starved).
3. Fix the reason field to a parsed stage/heartbeat summary (canonical issue-6e08d89b55e3).
4. Consider a stage-aware or higher game-dll-build wait budget so ordinary 60-65s builds do not each fan out a reviewer wake.

CONFIDENCE
- High: wait/wake exactly-once, field completeness, the 1084s timeout, 659 sources at jobs=3, resource numbers, the two changed headers.
- Medium: header-fanout x concurrency as the dominant cause (both exist; no matched no-build baseline).
- No runtime/behavior proof applies to this observability record. No build, test, or process was started by this reviewer.
