# issue-266f4fcaf861: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-build-friction)

### 2026-11-22T04:34:16.380Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewed: over-budget game-dll-build wait game-dll-build:2026-11-22T04:19:39.819Z (generation 452, build attempt game-dll-20261122T041939996065Z-df61cc).

FINDING 1 - no stall; the 60s budget is below the normal build critical path.
- Wait fired 2026-11-22T04:20:42.393Z at elapsed 61.085s; the build started 04:19:39.996Z and SUCCEEDED at 04:21:05.556Z in 85.547s (.dev/build-timings/game-dll-20261122T041939996065Z-df61cc.json).
- Phase timeline in the same attempt JSONL: changed_source_preflight 19.967s, object_cache_scan 3.099s (ended 04:20:36.604Z), vendor 0.014s, compile 1.842s (ended 04:20:38.460Z), link 24.982s (gnu_linker 24.622s, ended 04:21:03.441Z), coherence_validation 0.627s, publish 0.801s. At the 60s check the attempt was still in object_cache_scan/pre-link, i.e. normal work, not a hang.
- Recent attempts: 451=157.422s, 452=85.547s, 453=90.022s, 454=80.846s. Every one exceeds WAIT_ISSUE_SECONDS=60 (devscripts/dev-loop.py:109-110), so every game-DLL build now files an issue and wakes a reviewer.

FINDING 2 - recurring waits create duplicate open issues, contrary to the recurrence rule.
- Uniqueness key is the exact wait_id, and a new wait_id always creates a new issue: devscripts/build_friction.py:131-140 (_wait_issue), :143-170 (record_wait_incident; docstring :145-148). The title dedupe at :125-128 is bypassed for waits. Title is identical for all occurrences (:172).
- Observed identical-title issues today: bc45be2f32a3 (04:10:48), 266f4fcaf861 (04:19:39), 6202f0e8d9f4 (04:23:20), ce4c245a8a70 (04:24:51), 628187de3d6d (04:29:08); the board shows about 28 open/in_review 'Wait over budget: game-dll-build at game_build' issues. Today's journal has 24 dev-loop.wait.over_budget events and 24 reviewer wakes (1:1, no mismatched wait_id).
- This contradicts the reviewer instruction 'If the wait recurs, add the occurrence instead of creating a duplicate issue' and the risk recorded in this issue; it is the same wait class recurring, not a new report.

FINDING 3 - acceptance fields exist but reason is uninformative (truncated raw stdout).
- stage is hardcoded game_build (devscripts/dev-loop.py:3527). reason is game_build_detail (dev-loop.py:3528), which is set to the last 240 chars of any worker stdout line (dev-loop.py:2829-2830). In this issue evidence, reason starts mid-number (58445.797...), the 240-char tail of the module-identity-provider GAME_FILE JSON. It cannot identify the active phase (preflight/scan/compile/link), so 'carries stage, reason' is only formally met from devscripts/build_friction.py:187-190.

FINDING 4 - wake delivery is correct, exactly once per occurrence.
- For this wait_id there is exactly one dev-loop.wait.reviewer-wake and one dev-loop.wait.over_budget with created=true; wake-79c8de08d15e targets issue-266f4fcaf861. Across today's journal, over_budget=24 and reviewer-wake=24 with identical wait_ids.

Suggested fix (reported, NOT applied - shared build path; needs owner/human decision):
1) derive the wait budget from observed attempt durations (stage-aware or p95 of recent attempts) so normal builds do not trip it;
2) populate stage/reason from the live build phase/subphase in .dev/build-timings instead of the raw stdout tail;
3) collapse recurring identical waits into one issue with occurrences (or a recurrence window) while still waking once per occurrence, satisfying the recurrence rule.
Generic owners that already cover this: issue-136d4553ff92 (build lifecycle observability, build-coordinator), issue-e044a931c54b (remove avoidable waits), issue-7d3dcfd7433b (measure wait stages). Do not spawn more duplicate wait issues.

Evidence basis: dev-loop events.jsonl for run 20261122_011031, .dev/build-timings/game-dll-20261122T041939996065Z-df61cc.json and .jsonl, attempt 451/453/454 summaries, issue records. Confidence: high for findings 1/2/4 (direct timing + journal), medium for finding 3 intent (needs policy choice). No source edited; no behavior proof claimed.

## Scheduled independent review

### 2026-12-05T17:13:17.941Z — juggernaut-horde-performance

A bounded independent review was queued as wake wake-ffb83333ac57 after 1343 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (confirmed-recurring-build-friction)

### 2026-12-05T17:20:38.243Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review (issue-review-sweeper, read-only; no source edited, no build/run started, no fix claimed, no proof recorded). Re-review of the original 2026-11-22 occurrence after the same wait class recurred on 2026-12-05.

OBSERVED FACTS (2026-12-05, run 20261205_162814)
- Two over-budget game-DLL waits each created a NEW issue with the same title/summary/acceptance/paths as this issue:
  * wait_id game-dll-build:2026-12-05T16:39:50.310Z, elapsed 60.801s, created issue-a9b80334b9e4 at 16:40:52Z, reviewer wake wake-892a8f9faeb4 at 16:41:08Z; the waited-on attempt game-dll-20261205T163950510825Z-b9519e SUCCEEDED as generation 1045 at 16:45:25Z (total 334.579s, compile 218.828s, object scan 47.407s, link 7.422s, queue_wait_max 84.547s, min free RAM 446MB, peak host CPU 100%).
  * wait_id game-dll-build:2026-12-05T17:14:13.700Z, elapsed 60.052s, created issue-c32599df5cbd at 17:15:13Z (state new, no owner, no reviews), reviewer wake wake-a74c27a3e05b at 17:15:22Z; attempt game-dll-20261205T171413828505Z-b7b7f5 started 17:14:40Z and was still running at the last journal event.
- Journal: logs/2026-12-05/20261205_162814/dev-loop/events.jsonl (2 dev-loop.wait.over_budget and 2 dev-loop.wait.reviewer-wake, identical wait_ids; 1:1, no mismatched wait_id).
- Policy unchanged: WAIT_ISSUE_SECONDS is still one flat 60s env default (devscripts/dev-loop.py:114-115). Dedupe is still exact wait_id only (devscripts/build_friction.py:132-170 _wait_issue); the _existing title dedupe at :126 is bypassed for waits.

INFERENCE / UNCERTAINTY
- The 60s crossing is deterministic for a whole-game build whose compile alone (218.8s) and slowest TU (src/mapeditor/map-editor.cpp, 101.2s) exceed 60s, so every non-trivial build of this shape files one issue plus one wake. Confidence high for these two occurrences. A universal "every build" claim is NOT made: no_op or small incremental builds may finish under 60s and were not sampled here.
- The duplicate-issue volume predicted by the earlier review is reconfirmed with concrete 2026-12-05 issue ids; this is the same wait class recurring, not new reports. Confidence high.
- Resource pressure correlation is not causation: the reason carries a single start-time snapshot (cpu=96.8, ram_mb=2011), and the brain_check records build-resource-sampling:game-dll-20261205T163950510825Z-b9519e missing matched_prebuild_resource_baseline, host_commit_charge_and_limit, and client_mode_independent_confirmation. That gap is already logged once on sibling issue-a9b80334b9e4 and is not duplicated here.

CONTRARY EVIDENCE
- The earlier Finding 3 ("reason is uninformative, truncated raw stdout tail") no longer reproduces on today's captures: the reason is now the structured banner "[GAME BUILD] revision=... sources=729 jobs=2 priority=below_normal cache=... seeded=0 policy=auto cpu=... ram_mb=..." (worker print at devscripts/game_build_worker.py:2187, captured at devscripts/dev-loop.py:3160). Remaining gap: the reason still does not name the live phase at the 60s check, so a reader cannot distinguish object_scan from compile or link from reason alone. This updates, but does not fully clear, issue-6e08d89b55e3.
- Wake count is correct (exactly once per occurrence). This review makes no delivery-latency claim; that is tracked separately (issue-84c584957e65 and the sibling review of issue-a9b80334b9e4).

SCOPE NOTE
This issue is one occurrence of a duplicated class. Class-level fixes are tracked on umbrella issue-7d3dcfd7433b (stage-aware budget and dedupe), reason on issue-6e08d89b55e3, and late wake dispatch on issue-84c584957e65. This review does not close or resolve issue-266f4fcaf861; it remains a confirmed recurrence.

NEXT DISCRIMINATING CHECK
In one run, exercise one warm/no-op or small-incremental build expected to finish under 60s and one cold snapshot build, then record: number of dev-loop.wait.over_budget events, number of NEW issues created, number of distinct issue ids, and reviewer-wake count. Pass condition for the class fix: waits over 60s still emit one wake per occurrence, but open duplicate "Wait over budget: game-dll-build at game_build" issues stop growing beyond one per (kind, stage) within the recurrence window, and the wait reason names the active phase (object_scan/compile/link) at the crossing. Until WAIT_ISSUE_SECONDS and _wait_issue change, expect one new issue plus one wake per non-trivial build.
