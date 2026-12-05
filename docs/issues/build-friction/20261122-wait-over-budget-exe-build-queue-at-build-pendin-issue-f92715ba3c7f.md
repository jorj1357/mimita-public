# issue-f92715ba3c7f: Wait over budget: exe-build-queue at build_pending

## Human report (verbatim, immutable)

> exe-build-queue wait at build_pending exceeded the wait budget


## Review (reviewed-expected-queue-contention)

### 2026-11-22T04:12:50.843Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reproduction verified against the exact pinned journal
logs/2026-11-22/20261122_011031/dev-loop/events.jsonl (run 20261122_011031).

Causal chain (journal line numbers):
- L520-L525: game-DLL build generation 449 starts (dev-loop.game-build.started 03:52:21.727Z, after manifest/source snapshot 03:51:57-03:52:16).
- L529: dev-loop.control 03:52:53.167Z accepts build request 2026-11-22T03:52:50.598Z-b2290797 from codex-ingame-gui-reconnect, reason - build request queued through dev-loop.
- The single EXE-builder lane is busy with the game-DLL build, so the EXE request sits in build_pending.
- L530-L531: dev-loop.wait.over_budget 03:53:57.774Z records this issue for wait_id exe-build-queue:50736.849 (elapsed 60.649s, budget 60.0s) and dev-loop.wait.reviewer-wake queues exactly one reviewer wake (wake-8ce6b21fbc58).
- L546/L549: gen449 result ok 03:57:18.764Z, generation ready 03:57:46.107Z.
- L561: gen450 dev-loop.game-build.started 03:58:11.654Z (src/npc/npc.cpp changed again).
- L577-L578: gen450 result ok and generation ready 04:03:02.
- L580-L581: EXE build begins compiling 04:03:03.139Z (wait_id exe-build:10:2026-11-22T04:03:03.139Z); that separate compile phase also crosses 60s and files issue-4d9eb4b1a8ad.
- L584: dev-loop.build.completed 04:05:15.090Z publishes the requested EXE build (source_generation 10, duration 66.81s, error empty).

Assessment and first divergence:
- Issue fields are complete and correct: reproduction, expected_behavior, acceptance, paths, proof_expectation all present, readiness.missing = []. Reviewer wake recorded exactly once. No missing field work needed.
- The real first divergence is in wait observability, not the build pipeline. change-to-evidence-latency.md:122-127 states an over-budget wait appends later observations, but dev-loop.py:3537-3545 adds wait_id to reported_wait_ids after the first crossing and never re-records it. Thus this issue elapsed_seconds (60.649s) is only the first over-budget sample; the true exe-build-queue/build_pending duration was ~610s (request accepted 03:52:53 -> EXE compile start 04:03:03).
- Root cause of the wait: expected serialization, by design. The single EXE-builder lane (change-to-evidence-latency.md:137, dev-loop.md one EXE build at a time) was committed to game-DLL builds 449 and 450 when the EXE request arrived. The flat WAIT_ISSUE_SECONDS=60 (dev-loop.py:109, used by check_wait_budget dev-loop.py:3475-3536) treats queue contention the same as a stalled build, so a queued EXE request behind a multi-minute game-DLL build will always file a build-friction issue. This build itself did not fail; it published at 04:05:15.
- wait_id-keyed dedupe is working: one issue and one wake for this occurrence. No duplicate issue created by this review.

Confidence: high for the causal chain and successful publish (direct line-referenced journal events); medium as to whether the 60s queued-EXE budget is intended policy or an over-broad threshold.

Code fix: none applied (human approval required). Suggested separate follow-up for the dev-loop wait-policy owner (related issues e044a931c54b / 136d4553ff92): (a) append continued over-budget observations for the same wait_id instead of only the first crossing, so elapsed reflects the full wait; (b) use a stage/class-aware or queue-aware budget for exe-build-queue while a game-DLL build holds the single builder, to avoid low-actionability issues for bounded serialization. Recorded here as a suggestion, not claimed in this review.

## Agent suggestion

### 2026-11-22T04:13:07.396Z — build-wait-reviewer

Follow-up (not claimed here, human approval required). Spec change-to-evidence-latency.md:122-127 requires an over-budget wait to append later observations, but dev-loop.py:3537-3545 suppresses re-recording once wait_id is in reported_wait_ids, so this issue keeps elapsed_seconds=60.649s while the actual exe-build-queue/build_pending wait ran ~610s (03:52:53 request -> 04:03:03 compile start) behind game-DLL builds 449/450. Two bounded fixes for the wait-policy owner (issue-e044a931c54b / issue-136d4553ff92): (1) re-record/appends for a still-waiting wait_id so elapsed reflects full duration; (2) a queue-aware or class-specific budget for exe-build-queue while a game-DLL build holds the single EXE builder, so by-design serialization does not file low-actionability issues. Evidence: logs/2026-11-22/20261122_011031/dev-loop/events.jsonl L529-L531, L546-L549, L561, L577-L578, L580-L581, L584.

## Scheduled independent review

### 2026-12-04T15:23:33.104Z — codex-creative-suite

A bounded independent review was queued as wake wake-e4c59a1757d1 after 1293 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (confirmed-recurrence-observability-gap)

### 2026-12-04T15:30:00.943Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review by issue-review-sweeper (wake-e4c59a1757d1), read-only, 2026-12-04. No source edit, no build, no test run, no fix or closure claimed. Prior text preserved.

OBSERVED FACTS
1. Readiness/brief: ready=true (score 10/10, missing=[]), state in_review, unowned, priority high. This is an observability/build-friction record, not a behavior claim; no task/proof row applies. Acceptance = the issue carries wait_id/stage/reason/elapsed/build-run IDs and queues exactly one reviewer wake for this wait occurrence.
2. Original pinned journal is now unrecoverable. The prior review cited logs/2026-11-22/20261122_011031/dev-loop/events.jsonl, but the retained tree keys logs by logs/11-22-2026/ and that folder holds only Gameterminal/Server logs - there is no 20261122_011031 run dir and no dev-loop events.jsonl for that date. So the raw dev-loop.wait.over_budget / dev-loop.wait.reviewer-wake lines and the prior review's L520-L584 line references cannot be independently re-read this sweep. A missing sample is unknown, not zero.
3. Exactly-once reviewer wake for the original occurrence is independently confirmed from a surviving durable artifact: .dev/agent-wake/requests/wake-8ce6b21fbc58.json has issue=issue-f92715ba3c7f, created 2026-11-22T03:53:55.583Z (~1.8s after issue creation 03:53:53.896Z), agent=build-wait-reviewer, and a prompt naming this exact wait (exe-build-queue, build_pending, elapsed 60.649s, wait_id exe-build-queue:50736.849). attempts=2 reflects one scheduler retry (adapter process exited), not a second queued wake, and it produced the single prior review (review id 113). Only one original-occurrence wake request references this issue.
4. Current source still contains the same logic the prior review described, at drifted line numbers: devscripts/dev-loop.py:114-115 WAIT_ISSUE_SECONDS is a single flat budget (default 60s, env MIMITA_WAIT_ISSUE_SECONDS); the exe-build-queue branch at dev-loop.py:3889-3906 mints wait_id exe-build-queue:<pending_build_since_monotonic> and uses the same 60s budget; dedupe at dev-loop.py:3926-3927 skips any wait_id already in reported_wait_ids and never re-records. So (a) by-design serialization behind the single EXE builder still files a same-class build-friction issue, and (b) the recorded elapsed still freezes at the first crossing.
5. Spec divergence persists. docs/specs/dev-loop/change-to-evidence-latency.md:125 states the wait path records one build-friction issue for that exact wait occurrence, appends later observations, and queues one reviewer wake. The continue at dev-loop.py:3926-3927 does not append later observations, so this issue's 60.649s is only the first over-budget sample, not the full wait.

INFERENCE / UNCERTAINTY
- High confidence this 2026-11-22 occurrence was healthy, expected queue contention (EXE request behind game-DLL builds 449/450) and that the EXE build later published; the mechanism (one issue + one wake) is not broken.
- Medium on the prior review's ~610s true-wait figure: the accepted request timestamp (03:52:53) -> EXE compile start (04:03:03) is consistent with it, but the source journal is pruned so it is not re-proven here.
- The recurrence is systemic, not specific to this occurrence: ~12 days later issue-60f01796d952 and issue-627a6399be06 reproduce the same flat-budget false alarm, and brain.db holds 371 "Wait over budget: game-dll-build" issues plus 9 "exe-build-queue" issues.

CONTRARY EVIDENCE
- The occurrence's own acceptance appears satisfied: fields present, wait_id matches, exactly one durable reviewer wake exists. This is not an inert hook.
- The waiting build succeeded; nothing here is a hang, deadlock, or failed build.

NEXT DISCRIMINATING CHECK (not a new issue; owner build tooling)
- The 2026-11-22 raw journal is unrecoverable, so the check must go forward. On the next fresh exe-build-queue wait whose original journal is retained: compare the issue's recorded elapsed_seconds to (EXE compile start minus request accept) from surviving build-timings/request records, and check whether a later over-budget observation was appended for the same wait_id. Prediction if the re-record suppression is the cause: the recorded elapsed stays at ~60s while the true wait is materially larger. Owner: wake-proof-wait / issue-9a4503f6ed68 with umbrella issue-136d4553ff92. No files claimed by this reviewer.

CONFIDENCE: High on validity + exactly-once plumbing + current-code/spec divergence; Medium on the unrecoverable 2026-11-22 timing specifics.
