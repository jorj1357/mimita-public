# issue-36529f2e6f53: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed)

### 2026-12-03T03:58:31.910Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Verdict: confirmed. The wait is real; this is one occurrence and no duplicate issue was created.

Scope checked: this issue record; dev-loop journal logs/2026-12-03/20261203_024203_01/dev-loop/events.jsonl; build-timings game-dll-20261203T031912248483Z-c8b3c2.{json,jsonl}; .dev/agent-wake/events.jsonl.

Findings
1. The 60.147s figure is the first budget check, not the stall length. Attempt game-dll-20261203T031912248483Z-c8b3c2 started 2026-12-03T03:19:12.248Z and FAILED at 03:37:15.046Z with failed_phase=attempt_timeout, total 1082.798s ("whole DLL build attempt exceeded 1080s"). It never published. Generation 979 came from the next attempt game-dll-20261203T034313557380Z-926bbe (total 405.994s, compiled 95, status ok, published 03:49:59.977Z).
2. Cause is queue starvation under resource pressure, not a wedged game_build stage. A near-full rebuild was forced by src/npc/npc-behavior.h (header_fanout 100; note expected 300s). Worker tail reports sources=659 jobs=1 priority=below_normal cpu=99.36 ram_mb=941.5. Postmortem: mean host CPU 85.42%, peak 100%, minimum free memory 271.3 MB, queue_wait_max 1015.242s, queue_wait_mean 605.555s. compiled=0 was recorded only because the timeout hit before the worker summary. This is the memory-aware-jobs collapse to jobs=1 under concurrent load, tracked by the build-resource work, not a slow stage.
3. Evidence-quality defect reproduced: evidence.reason is a mid-JSON tail ("019.637,\"build_attempt_id\":...\"record_overhead_ms\":40.523}"), not a readable stage summary. Source: dev-loop.py _record_game_build_output sets detail = line.rstrip()[-240:] and check_wait_budget copies it verbatim as reason. Tracked in issue-6e08d89b55e3; occurrence appended there.
4. evidence.build_id "2026-12-02T11:50:21.385428Z" and generation null are not this attempt's identity; the real build_attempt_id is only recoverable from the JSON tail in reason. Acceptance asks for build/run IDs, so the wait payload should carry the worker build_attempt_id and resolved generation.
5. Late reviewer dispatch reproduced, with no misattribution. wake-fb81c4f590fe was queued exactly once at 03:20:13.554Z; primary codex claimed/launched 03:20:31.036/03:20:31.120Z (pid 26020) then exited without a review; wake.retry to opencode 03:44:23.679Z; opencode claimed/launched 03:52:57.345/03:52:57.358Z (pid 27356). Queue-to-final-launch 1963.804s (~32m44s) vs the <=5 min target. The dev-loop.wait.reviewer-wake event (03:20:31.200Z) correctly embeds wake-fb81c4f590fe / issue-36529f2e6f53. Tracked in issue-84c584957e65; occurrence appended there.

Field completion: reproduction, expected_behavior, acceptance, paths, and proof_expectation are present; readiness=ready with missing=[]. No fields needed editing.
Proof: this review is evidence/analysis, not behavior proof. The wait-issue proof expectation (dev-loop wait event + issue record + reviewer wake record) is met by the retained journal, this issue, and the wake journal.
Owner/next step: unassigned. Smallest useful fixes: #4 (populate real build_attempt_id/generation in the wait payload) and #3 (readable reason, issue-6e08d89b55e3); dispatch latency stays with issue-84c584957e65 and jobs=1 starvation with the build-resource work. Not claimed here.

## Context

### 2026-12-03T03:59:04.481Z — build-wait-reviewer

related_build: game-dll-20261203T031912248483Z-c8b3c2
related_run: 20261203_024203_01
