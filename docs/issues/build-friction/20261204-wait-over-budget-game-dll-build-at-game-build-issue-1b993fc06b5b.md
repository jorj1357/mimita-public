# issue-1b993fc06b5b: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (pass)

### 2026-12-04T04:59:03.369Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer. Verdict: pass (record complete); systemic recurrence needs a policy decision.

WAIT RECORD VERIFIED
- wait_id: game-dll-build:2026-12-04T04:35:32.759Z; stage game_build; elapsed 60.765s vs budget 60.0s (WAIT_ISSUE_SECONDS default 60, dev-loop.py:114).
- Issue carries wait_id, stage, reason, elapsed, request_ids (build-request-5c0bc78f6129), source_generation 37, and evidence. Reviewer wake queued exactly once: .dev/agent-wake/requests/wake-a01f71716365.json is the only wake file for this issue. Acceptance met; no duplicate issue for this wait_id.

THE WAIT WAS REAL WORK, NOT AN IDLE STALL
- In-flight attempt at the wait instant was game-dll-20261204T043532848120Z-70f8a6 (revision cec863de...), started 04:35:32.848Z, build.completed 04:37:27.496Z exit_code 0, generation 1022, elapsed 114.547s (.dev/build-timings/game-dll-20261204T043532848120Z-70f8a6.jsonl).
- The next build game-dll-20261204T044206458536Z-4e6d4b published gen 1023 in 295.394s. Both are far above the 60s budget.
- First-60s window of 70f8a6 has 241 timing rows (not stalled) at mean host CPU 93.3%/peak 99.9%, min available RAM 2.78GB; worker_capacity_history repeatedly downscaled 6->3->2->1 with reason host_saturated_aggressive_jobs/memory_aware_jobs. The wait is compile+link under host saturation, not a hung build.

EVIDENCE GAPS (observed vs inference)
- Observed: evidence.build_id=2026-12-03T23:03:43.407242Z and generation=1021 are the last SUCCESSFUL build, not the in-flight attempt (attempt id game-dll-...70f8a6, generation 1022). dev-loop.py:3919-3921 records self.latest_build/self.game_build_generation, which are only updated on completion (dev-loop.py:3277). Recommend also recording the active attempt id and in-flight generation so the issue points at the build that actually waited.
- Observed (separate, already tracked): the same attempt emitted 139 background snapshot.cleanup.failed [WinError 5] rows deleting .dev/build-snapshot-trash; tracked in issue-916633ab3313, not the cause of this wait.

RECURRENT FRICTION / PROPOSED CHANGE (shared authority; human decision)
- This exact title already appears in 379 docs/issues files, confirming the risk column: a 60s absolute budget is below the whole-game DLL build floor (~114-295s observed), so almost every non-trivial build mints a new issue and wakes a reviewer. This is process noise, not useful per-build signal.
- Proposal: make game-dll-build wait liveness progress-based, not wall-clock: fire build-friction only when the attempt shows no compile/TU progress for a window (e.g. no translation_unit.started/completed or phase.progress for 60s), or scale the budget to the measured class floor. Keep the 60s budget for true idle/queue waits. Metric target: over-budget game-dll-build issues per 10 full builds drop from ~9-10 to <=1 with zero missed genuine stalls, and no budget lowered to make a result pass.
- Open question in docs/specs/dev-loop/agent-build-queue.md:335 (default wait budget before auto-creating a build-friction issue) must be answered before changing WAIT_ISSUE_SECONDS. No source edit made by this reviewer.

## Context

### 2026-12-04T05:03:06.244Z — build-wait-reviewer

related_build: game-dll-20261204T043532848120Z-70f8a6
related_run: 20261204_030120
