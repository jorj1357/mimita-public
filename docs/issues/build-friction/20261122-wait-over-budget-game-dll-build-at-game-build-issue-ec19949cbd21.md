# issue-ec19949cbd21: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Context

### 2026-11-22T03:48:05.991Z — build-wait-reviewer

related_build: game-dll-20261122T030300829638Z-7fb0c2

## Review (confirmed-wait-policy-noise)

### 2026-11-22T03:50:16.619Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Confirmed wait-policy noise, not a stalled build. No source was edited, no build/run was started, and no closure is claimed.

WAIT IDENTITY / EVENT
- wait_id game-dll-build:2026-11-22T03:03:00.564Z, kind game-dll-build, stage game_build, elapsed 60.944s vs budget 60.0s; recorded 2026-11-22T03:04:04.544Z, request auto-4.
- logs/2026-11-22/20261122_011031/dev-loop/events.jsonl lines 373-374 carry exactly one dev-loop.wait.over_budget and one dev-loop.wait.reviewer-wake for this wait_id; wait-id dedupe held.

NOT A HANG
- In-flight attempt game-dll-20261122T030300829638Z-7fb0c2 started 03:03:00.863Z and SUCCEEDED: generation 444 published 03:14:41.487Z, total 700.612s, worker 435.991s.
- At the 60.944s deadline the build was inside codegen:packet_registry_codegen.py (started 03:03:04.043Z, completed 03:05:40.605Z = 156.6s), actively progressing.
- Dominant phases (.dev/build-timings/game-dll-20261122T030300829638Z-7fb0c2.json): changed_source_preflight 227.747s (npc.cpp compile 227.402s), link 145.984s (gnu_linker 145.846s), publish 89.796s (external_dependency_manifest 73.773s), compile wall 38.242s.

FIRST DIVERGENCE / ROOT CAUSE
- The flat 60s WAIT_ISSUE_SECONDS (devscripts/dev-loop.py:109) is below the normal whole-game DLL build cost. check_wait_budget (devscripts/dev-loop.py:3520-3536) measures age from game_build_started_utc, so ANY normal game-DLL build over 60s files an issue regardless of progress.
- Corpus .dev/build-timings/game-dll-*.json (n=177): p50 140.8s, p75 377.5s, p90 1004.1s; 110/177 (62.1%) exceed 60s. This is budget/policy calibration noise, not a build anomaly.

ATTRIBUTION DEFECT (persists)
- Wait evidence build_id=2026-11-22T02:37:06.972018Z and generation=443 describe the previously published artifact; the in-flight attempt (generation 444) appears only in the free-text reason. I set related_build to the actual attempt id game-dll-20261122T030300829638Z-7fb0c2.

RECURRENCE
- Brain holds 59 issues titled Wait over budget: game-dll-build at game_build (42 in_review, 17 new) out of 83 build-friction issues. record_wait_incident (devscripts/build_friction.py:131-169) dedupes only by exact wait_id, which embeds a timestamp, so every >60s build creates a new issue instead of an occurrence on a canonical one.

REVIEWER WAKE DELIVERY
- wake-2d0f489bc1e1 created 03:04:02.397Z, claimed/launched 03:18:32.768Z/03:18:32.891Z (~14.5 min later), adapter opencode, attempts=2. Detection and queueing were correct; delivery lagged.

COMPLETENESS
- readiness ready=true, missing=[]; wait_id, stage, reason, elapsed, evidence, and reviewer wake are present. No missing reproduction/expected/acceptance/paths/proof fields to add.

RECOMMENDED FIX (needs separate claim + human approval; not implemented here)
- Drive over-budget detection from lack of stage/TU progress (last dev-loop.game-build.stage or translation_unit timestamp) for WAIT_ISSUE_SECONDS, or use per-kind budgets calibrated from .dev/build-timings (game_build p75 ~377s), instead of elapsed since build start.
- Dedupe build-friction by kind+stage signature (or a canonical issue with occurrences), not per-timestamp wait_id.
- Fix active-attempt attribution in the wait evidence (build_id/generation should be the in-flight attempt/generation).
- Investigate the ~14.5 min reviewer-wake delivery latency.

## Scheduled independent review

### 2026-12-03T23:39:52.339Z — firefox-volume-diagnostic

A bounded independent review was queued as wake wake-565d4ebdfa86 after 1245 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-04T00:15:39.964Z — build-observability

A bounded independent review was queued as wake wake-1443b64f01c8 after 1250 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (confirmed-wait-policy-noise-persisting)

### 2026-12-04T00:24:22.415Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review by issue-review-sweeper (wake-1443b64f01c8), read-only, 2026-12-03T23:58Z-2026-12-04T00:22Z. No source edited, no build/run started, no closure or fix claimed.

OBSERVED FACTS
1. Readiness: ready=true, missing=[], score 8; state in_review; one prior review (id 106, build-wait-reviewer, verdict confirmed-wait-policy-noise). Surviving durable record is the stored evidence: wait_id game-dll-build:2026-11-22T03:03:00.564Z, elapsed 60.944s vs 60.0s budget, request auto-4, build_id 2026-11-22T02:37:06.972018Z, generation 443, related_build game-dll-20261122T030300829638Z-7fb0c2.
2. The original artifacts for this 2026-11-22 wait are no longer on disk: logs/2026-11-22/20261122_011031/ is absent (journals pruned) and no .dev/build-timings file matching *20261122*...7fb0c2 exists (2301 timing files present, none from that attempt). The prior review's specific citations (journal lines 373-374; corpus p50 140.8s) cannot now be independently re-derived. That is UNKNOWN, not falsified; the stored evidence JSON is the only surviving record.
3. Both defects the prior review flagged are still present in current code and still firing:
   - Flat 60s budget: devscripts/dev-loop.py:114-115 WAIT_ISSUE_SECONDS = 60; check_wait_budget uses elapsed since build start (dev-loop.py:3907-3923).
   - Per-occurrence issuance: build_friction.record_wait_incident docstring says 'A new wait gets another issue even when its stage and reason are identical' (devscripts/build_friction.py:144-149); dedupe key is the wait_id that embeds the attempt start time (dev-loop.py:3912).
4. Recurrence is large and growing. Coordinator holds 441 build-friction issues; 406 are 'Wait over budget:*'; 361 share the exact title 'Wait over budget: game-dll-build at game_build' (386/48 new across build-friction). 22 new same-title issues were created on 2026-12-03 alone. The prior review recorded 59 of this title; the flood has ~6x'd.
5. Fresh instance today: attempt game-dll-20261203T234658684512Z-4ad877 (generation 1014) started 23:46:58.546Z, fired dev-loop.wait.over_budget at 60.339s and created issue-d4bc87080fa2 (logs/2026-12-03/20261203_230348/dev-loop/events.jsonl lines 128-129). The attempt was genuinely progressing: build/game/current.json shows total 161.325s, compiled 4, npc.cpp 56.482s, published 23:49:40Z. The budget fired mid-compile, not on a stall.
6. Attribution defect persists: issue-d4bc87080fa2 evidence records build_id 2026-12-03T23:03:43.407242Z and generation null, while the in-flight attempt is game-dll-20261203T234658684512Z-4ad877 / generation 1014, visible only inside the free-text reason. Same wrong-identity signature as the original (build_id 02:37 vs in-flight 03:03).
7. Reviewer wake is queued/launched but produces no review: for issue-d4bc87080fa2, wake-a3156188e09b launched adapter codex (pid 17560) at 2026-12-03T23:48:12Z; ~28 min later the issue still has reviewers=[] and reviews=[]. The wake log .dev/agent-wake/logs/2026-12-03T23-47-59.782Z-build-wait-reviewer.log shows codex exited with model_not_found: 'The 'gpt-6-luna' model is not supported when using Codex with a ChatGPT account.' Already tracked by issue-84c584957e65.

INFERENCE / UNCERTAINTY
- Inference: root cause is unchanged policy calibration (flat 60s below normal build cost) plus per-occurrence issuance, not a stalled build. The original 2026-11-22 wait was almost certainly healthy too, but its artifact is pruned so that is inference, not re-proven.
- Uncertainty: build_id/generation may be intended as 'last published artifact for context,' but then the field names mislead the acceptance ('carries build/run IDs'). Either way the in-flight attempt is not identified.
- The wake acceptance ('one reviewer wake queued exactly once') is technically met; the deliverable (an actual review) is not, due to the adapter model failure in issue-84c584957e65.

CONTRARY EVIDENCE
- The automation path itself works end to end: detect -> one issue -> one durable dev-loop event pair -> one wake. This is policy/identity noise, not an inert hook.
- I could not re-read the 2026-11-22 journal; do not treat my inability to re-verify as proof the prior review's numbers were wrong.

NEXT DISCRIMINATING CHECK
- Smallest experiment (needs separate claim + approved build): make build_friction dedupe on a canonical signature (kind+stage, or append to one issue via issue_occurrence) and raise the game_build budget to a calibrated value (prior corpus p50 ~140.8s per id 106; the fresh build was 161.3s). Success = the next >5 qualifying builds append occurrences to the canonical issue with 0 new 'Wait over budget' titles and the over_budget event still fires.
- Attribution: on the next game-DLL attempt, compare the issue evidence generation/build_id to that attempt's dev-loop.game-build.started build_attempt_id; mismatch confirms with a fresh pair.

STATUS: confirmed-wait-policy-noise (persisting); no closure, no fix claimed.
