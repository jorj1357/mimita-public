# issue-63ee521eafcd: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-real-over-budget-build-failed-at-link-identity-defect)

### 2026-12-02T07:13:32.614Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake-5081ed3017ae)

Read-only review: no source edit, no build/test/process started by this agent, no fix/close/proof claimed.

ACCEPTANCE CHECK (observability record, not a behavior claim)
- wait_id game-dll-build:2026-12-02T06:55:44.146Z; kind game-dll-build; stage game_build; elapsed 60.396s; budget 60.0s (+0.396s); started 06:55:44.146Z.
- request_ids [build-request-d2954538d4de]; source_generation 4.
- Journal logs/2026-12-02/20261202_061614_01/dev-loop/events.jsonl: exactly one dev-loop.wait.over_budget (created=true, issue issue-63ee521eafcd, line 101) and exactly one dev-loop.wait.reviewer-wake for this wait_id (queued=true, adapter=codex, wake-5081ed3017ae, line 100). One wake per occurrence confirmed.
- Every required field is present, but identity is stale and reason is unreadable (defects below).

WHAT THE WAIT WAS (real progressing build; the attempt later FAILED at link)
Waited-on attempt game-dll-20261202T065544476753Z-a5baaa, run 20261202_061614_01.
- changed_paths: src/entities/player-animation.cpp; header fanout 23 via src/entities/player-avatar-animations.h; note c04f78165791 (arm-aim-stability, expected_seconds 120).
- Phases (postmortem): total 215.028s, worker 204.003s; compile 186.348s, link 12.189s, object_cache_scan 3.257s, publish 0; queue_wait_max 118.39s, queue_wait_mean 45.001s; jobs 9 initial -> 1 final.
- Cache: 21 compiled / 639 skipped; 19 invalidations, dominated by "dependency newer than object: player-avatar-animations.h" plus 2 empty object files (avatar-atlas.cpp, avatar.cpp).
- Slowest TUs: map-editor.cpp 100.327s, server-physical-contact-actors.cpp 64.06s, avatar.cpp 63.035s, server-players.cpp 58.502s, engine-tick-render.cpp 57.93s.
- Resource sidecar: mean host CPU 96.72%, peak 100%, min free memory 153.7 MB; worker capacity dropped 9 -> 1 at 07:00:39 with reason host_saturated_aggressive_jobs.
- At the 60s crossing (~06:56:44) the worker was mid-compile with the queue backed up; TUs completed from 06:56:24 to 06:59:05. Progressing, not stalled.
- The attempt itself FAILED at link at 06:59:18 (undefined symbols replayRocketState(), engineTickCamera(), and gRplx* counters). That is a build-failure cause for the build owner, separate from this wait. The next gen-957 build changed src/engine/engine-tick-camera.cpp and published at 07:01:14.

FIRST DIVERGENCE
No single stuck stage. The flat 60s wall budget crossed ~60s into a 186s compile phase driven by the player-avatar-animations.h fanout plus heavy CPU/memory saturation (a concurrent mode3 cold build was draining host resources). Real work, not a stall; the wait is a true positive but low-value per occurrence.

OBSERVABILITY DEFECT (canonical issue-6e08d89b55e3; occurrence appended, no duplicate issue filed)
evidence.reason = ':44197.84,"build_attempt_id":"game-dll-20261202T065544476753Z-a5baaa",...,"record_overhead_ms":7.217}' - a mid-JSON tail, not a readable stage summary. Root unchanged: devscripts/dev-loop.py _record_game_build_output sets game_build_detail = line.rstrip()[-240:], read as reason in check_wait_budget.
Identity defect (umbrella issue-7d3dcfd7433b): evidence.generation=null and build_id=2026-12-02T06:31:40.956610Z (the prior EXE artifact, not the in-flight DLL attempt); no run_id. The true attempt id survives only inside the corrupted reason. The postmortem JSON records generation 954 while the worker rows carry generation 956, another internal identity inconsistency.

RECURRENCE / CROSS-LINKS
Same class as umbrella issue-7d3dcfd7433b and issue-136d4553ff92; reason-truncation canonical issue-6e08d89b55e3; the link failure matches the build-self-repair runbook docs/regressions/dev-loop/game-dll-link-loses-translation-units-REG-2026-11-27.md for the build owner. No duplicate issue created.

CONFIDENCE
- High: exactly-once wait/wake, field completeness, compile/queue/resource numbers, failure at link, and the reason/identity defects (direct journal + postmortem).
- Medium: that host saturation from a concurrent mode3 cold build caused the overrun versus the header fanout alone; correlation only, no matched baseline.
- No runtime/behavior proof applies to this observability record; none claimed.
