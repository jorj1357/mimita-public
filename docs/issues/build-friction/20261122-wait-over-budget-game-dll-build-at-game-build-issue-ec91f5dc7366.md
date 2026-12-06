# issue-ec91f5dc7366: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (reviewed-expected-wait-with-reason-defect)

### 2026-11-22T06:51:17.113Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewed wait game-dll-build:2026-11-22T06:29:47.707Z (issue-ec91f5dc7366).

FINDING: The wait is accurate and benign, but the issue's `reason` field is corrupt.

Evidence (matching attempt .dev/build-timings/game-dll-20261122T062947781426Z-8dc1de.json):
- started_utc 2026-11-22T06:29:47.781Z, completed_utc 2026-11-22T06:31:01.919Z, total_seconds 74.127, success true, generation 466, changed src/npc/npc-navigator.cpp.
- Phase durations: changed_source_preflight 24.86s, compile 24.58s (npc-navigator.cpp), link 13.39s, object_cache_scan 5.34s, publish 0.51s.
- So a normal single-source incremental build legitimately runs ~74s, above the 60.0s budget. The build succeeded; it was not stuck or wedged.
- Current generation 468 also took 74.218s, confirming ~74s is the normal cost, so single-source builds can routinely exceed the 60s budget.

Issue-quality defect: evidence.reason is a 240-char tail of a raw worker progress JSON line:
`58788.743,build_attempt_id:game-dll-20261122T062947781426Z-8dc1de,source_generation:0,generation:466,revision:cc46ebef...,progress_write_ms:5.458,record_overhead_ms:6.206}`
Cause: devscripts/dev-loop.py _record_game_build_output (~line 2830) sets game_build_detail = line.rstrip()[-240:] for every non-empty stdout line, including raw `translation_unit.completed` progress JSON; check_wait_budget uses game_build_detail as `reason`. This violates the acceptance requirement that the issue carry a meaningful reason.

Recommendation (code fix to be claimed separately, not done here):
1. Raise WAIT_ISSUE_SECONDS above normal incremental build time (>=90s) or make the budget stage-aware, so expected ~74s builds do not auto-file friction and wake reviewers.
2. Only set game_build_detail from recognized `[GAME_*]`/human-readable lines, or summarize raw progress, so `reason` is meaningful.

No source edits made and no code claimed. This wait does not indicate a failed or wedged build.

## Scheduled independent review

### 2026-12-06T20:03:56.768Z — build-wait-reviewer

A bounded independent review was queued as wake wake-de0705a1385d after 1578 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (reconfirmed-reason-defect-budget-below-normal)

### 2026-12-06T20:36:36.745Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent review 2 (wake-de0705a1385d, agent issue-review-sweeper). Read-only: no source edit, no build, no fix claimed.

OBSERVED FACTS
- Brief/readiness: ready=true, score 10/10, missing=[], state=in_review, owner empty, tasks 0. One prior review (2026-11-22T06:51:17Z, build-wait-reviewer, verdict reviewed-expected-wait-with-reason-defect).
- Proof status: no proof row names this issue or the wait hook (proof list filtered for issue-ec91f5dc7366 / build_friction paths = []). The issue's proof_expectation (wait event + issue record + wake record) has no recorded verification. The wake request for this review exists: .dev/agent-wake/requests/wake-de0705a1385d.json (agent issue-review-sweeper, status launched).
- Original artifact gone: .dev/build-timings/game-dll-20261122T062947781426Z-8dc1de.json no longer exists (pruned). Review 1's 74.127 s measurement cannot be recomputed from the artifact; only the review text survives.
- Code unchanged since review 1: devscripts/dev-loop.py:116-117 WAIT_ISSUE_SECONDS = max(10, MIMITA_WAIT_ISSUE_SECONDS or 60); :3107-3108 detail = line.rstrip()[-240:] for every worker stdout line; :3137-3139 assigns it to game_build_detail unconditionally (including [GAME_FILE] rows); check_wait_budget (:3886-3947) stores it as reason at :3939. git log -S WAIT_ISSUE_SECONDS shows the last change at a065471f (2026-11-20), before this issue existed.
- Fresh occurrences (read during this review in logs/2026-12-06/20261206_190303/dev-loop/events.jsonl; that run journal has since rotated away, but the four issue records persist with the same reasons):
  - issue-a24cf9480cbe, wait game-dll-build:2026-12-06T19:30:56.334Z, elapsed 60.121 s, budget 60.0, reason tail `127.669,"build_attempt_id":"game-dll-20261206T193056617604Z-b399d6"...` (corrupt), event DEV_RUNTIME_0199390e05074b718eec58a05d264501, wall 19:32:18.913Z.
  - issue-6f412fbe66c1, wait 19:50:44.884Z, elapsed 60.248 s, reason `28487.45,..."build_attempt_id":"game-dll-20261206T195045197076Z-f37bb2"...` (corrupt), DEV_RUNTIME_95aa0f765b6843f5937438c7f335cb24, wall 19:52:15.521Z.
  - issue-bc702cf64511, wait 19:55:32.847Z, elapsed 61.034 s, reason readable `[GAME BUILD] revision=c25152eb... sources=730 jobs=4 ...`, DEV_RUNTIME_2815b71eaf1b47bab077377d5a45e89e, wall 19:56:54.655Z.
  - issue-7f7b7d9d04b7, wait 20:09:55.157Z, elapsed 60.808 s, reason `319.991,"build_attempt_id":"game-dll-20261206T200955366332Z-257463"...` (corrupt), DEV_RUNTIME_2b1fb71634514e839f10fd05463113d5, wall 20:11:24.179Z.
  -> 3/4 corrupt. The readable one depends on which stdout line was last, matching review 1's cause.
- 60 s is below normal build cost: recent attempt summaries .dev/build-timings/game-dll-20261206T195045197076Z-f37bb2.json total_seconds 127.895 (generation 1071) and game-dll-20261206T195533094784Z-498771.json total_seconds 612.992 (generation 1071). dev-loop status at review time: generation 1076 published, one build job active. Each would trip the 60 s budget.
- Volume: the coordination store now holds 391 open "Wait over budget: game-dll-build at game_build" issues (357 in_review, 33 new, 1 assigned) and 439 open wait issues total (issue list --kind build-friction --limit 2000). Four new wait issues were created in 39 minutes today (19:31:56Z-20:10:56Z).

INFERENCE / UNCERTAINTY
- The wait signal is accurate but not discriminating: builds really run >60 s (one published after 613 s), so elapsed alone cannot separate a healthy long build from a wedge. check_wait_budget has no progress/stall test.
- Reason corruption is nondeterministic: the last stdout line before the 1 s wait check wins.
- Duplicates are by design: build_friction._wait_issue dedupes only by exact wait_id (build_friction.py:132-141), so each attempt start time mints a new issue. The issue's own risk field ("A noisy wait policy could create duplicate friction issues") has materialized.
- Wake content mismatch: the reviewer-wake event for wait 20:09:55.157Z / issue-7f7b7d9d04b7 (journal line 1192, wall 20:11:24.179Z) recorded a launch_result containing the prompt for issue-bc702cf64511 / wait 19:55:32.847Z, not its own. launch_result is a truncated stdout tail, so the exact cause is uncertain; it is consistent with the pending-wake dispatch problem on issue-84c584957e65.

CONTRARY EVIDENCE
- issue-bc702cf64511 received a readable reason; corruption is not universal.
- The waits are not hangs: generation 1071 published after 612.992 s and generation 1076 is published now.
- WAIT_ISSUE_SECONDS is env-overridable (MIMITA_WAIT_ISSUE_SECONDS), so a 300 s trial needs no code change; the running dev-loop still uses 60 s (all four events show budget_seconds 60.0).

NEXT DISCRIMINATING CHECK
- Run the already-recorded one-day MIMITA_WAIT_ISSUE_SECONDS=300 trial on the root dev-loop (issue-9a4503f6ed68) and count dev-loop.wait.over_budget events and created issues; baseline today: 4 issues in 39 minutes, 391 open game-dll wait issues. In parallel, sample the next 10 wait issues and count JSON-tail vs readable reasons; expect >=50 % corrupt until issue-6e08d89b55e3 is fixed.
- This review did not run it: it would restart the shared dev-loop, outside this bounded read-only review.

OWNERS
- Reason defect: issue-6e08d89b55e3 (tech-debt, new).
- Budget/stall/coalescing: issue-9a4503f6ed68 (improvement, in_review, owner wake-proof-wait).
- Wake dispatch/content: issue-84c584957e65 (new).
No fix claimed.
