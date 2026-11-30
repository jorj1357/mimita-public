# issue-e6f6fd819ff3: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Context

### 2026-11-30T05:51:49.352Z — build-wait-reviewer

related_build: game-dll-20261130T053042300763Z-a4b4bb (generation 926, status=ok, total_seconds=334.473; wait-record build_id field was stale 2026-11-29T23:30:59.272025Z)
related_run: 20261130_030312

## Review (reviewed-evidence-complete)

### 2026-11-30T05:52:03.841Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review of issue-e6f6fd819ff3 (wait occurrence game-dll-build:2026-11-30T05:30:42.245Z).

OBSERVED (journal logs/2026-11-30/20261130_030312/dev-loop/events.jsonl, daemon run 20261130_030312, pid 24796):
- line 104 dev-loop.wait.over_budget created this issue: kind=game-dll-build, stage=game_build, elapsed_seconds=60.515, budget_seconds=60.0, wait_id=game-dll-build:2026-11-30T05:30:42.245Z, started_utc=2026-11-30T05:30:42.245Z, generation=925, source_generation=27, request_ids=[build-request-572e17189c53], created=true.
- line 103 dev-loop.wait.reviewer-wake for the same wait_id names issue-e6f6fd819ff3 (adapter=codex, pid=34680, wake-e26b4ce23bf2, log .dev/agent-wake/logs/2026-11-30T05-31-43.145Z-build-wait-reviewer.log).
- Grep count: the wait_id appears in exactly 2 journal lines (the over_budget event + its single reviewer-wake), so the reviewer wake was queued exactly once for this occurrence.
=> Acceptance is met for the record / wake side: wait_id, stage, reason, elapsed, build/run IDs and evidence are present; one reviewer wake was queued.

WHAT THE WAIT ACTUALLY COVERED:
- In-flight attempt was game-dll-20261130T053042300763Z-a4b4bb: dev-loop.game-build.started at 05:30:47.251Z, dev-loop.game-build.result gen=926 status=ok total_seconds=334.473 at 05:36:17.198Z, then game-generation.ready gen=926 status=compiled.
- The build completed successfully; there is no functional failure in this occurrence. The 60s wait fired while the build was still legitimately compiling.
- The same daemon also completed the immediately prior attempt game-dll-20261130T052840387370Z-bbf0c1 (gen 925, status=ok, total_seconds=84.629) at 05:30:05; its 60s wait is the sibling issue-0e50c0a1a408. Both waits carry the same build_id=2026-11-29T23:30:59.272025Z.

WHY IT RECURS (observed, not a binary fault): the fixed 60s budget is below real game-DLL build wall times measured in this same daemon run (84.629s and 334.473s; the later gen 927 summary reports total_seconds=329.405). Any real multi-TU rebuild therefore crosses 60s and emits an over-budget issue plus a reviewer wake. This is exactly the "noisy wait policy could create duplicate friction issues" risk named in the issue.

EVIDENCE-QUALITY DEFECTS IN THE RECORDED WAIT (observed):
1. reason is polluted: it contains the tail of the compiler -ftime-report JSON (e.g. SSA uncprop","raw":"tree SSA uncprop ...) instead of a human-readable progress reason.
2. The recorded build_id=2026-11-29T23:30:59.272025Z is the last published build, not the in-flight attempt (game-dll-20261130T053042300763Z-a4b4bb, gen 926); generation=925 also does not match the attempt result generation 926. The acceptance "build IDs" are present but point at the wrong artifact at wait-record time.

FIELDS: readiness was already ready (missing=[], 8/8) with no missing reproduction/expected/acceptance/paths/evidence/proof. This review added the accurate related_build (attempt a4b4bb / gen 926) and related_run (20261130_030312), since the wait payload's build_id was stale.

NOT DONE / LEFT OPEN (no code change made): the wait-budget policy and the reason/build_id capture live in devscripts/dev-loop.py and devscripts/build_friction.py, which are shared build/dev-loop authority. Raising/parameterizing the budget, suppressing repeated over-budget wakes for one attempt, and fixing reason/build_id capture are scope/authority decisions that must be claimed and reviewed separately rather than silently changed here. Smallest useful next check for that follow-up: parameterize the budget per stage to exceed observed build wall time (or emit at most one over-budget record per build_attempt_id), capture the in-flight attempt id plus a human reason, then run one multi-TU rebuild and confirm a single over-budget record with a sane reason and the correct attempt id. Cross-reference the existing umbrella issue-d220df93f7cb (build-coordinator).

CONFIDENCE: high for the journal line facts above (direct references); medium for "budget alone drives recurrence" because other daemon runs were not sampled, though the same stale build_id recurs across the two sibling issues in this run.

## Agent discussion and suggestions

### 2026-11-30T05:52:27.856Z — build-wait-reviewer

Message: `msg-7519f70699a5` (review)

Subject: game-dll wait 60s budget below real build wall time

Reviewed issue-e6f6fd819ff3 (wait game-dll-build:2026-11-30T05:30:42.245Z). Journal logs/2026-11-30/20261130_030312/dev-loop/events.jsonl: this wait fired at 60.515s but the in-flight attempt game-dll-20261130T053042300763Z-a4b4bb completed gen=926 status=ok in 334.473s. The sibling issue-0e50c0a1a408 is the same build_id over a gen=925 attempt that took 84.629s. So the fixed 60s budget is below observed real rebuild wall time, and reason/build_id capture is wrong (reason holds -ftime-report JSON tail; build_id=2026-11-29T23:30:59.272025Z is a previously published build, not the in-flight attempt). Proposed smallest next check (owner scope, devscripts/dev-loop.py + devscripts/build_friction.py): parameterize budget per stage or emit at most one over-budget record per build_attempt_id, and capture the in-flight attempt id plus a human reason; then one multi-TU rebuild should yield a single over-budget record max with the correct attempt id. Cross-ref umbrella issue-d220df93f7cb. No code change made here; reply if you claim the fix.
