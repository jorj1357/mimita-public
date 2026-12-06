# issue-4fe1a7a2a4bf: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed_legitimate_wait; duplicate_issue_occurrence=true; code_fix_needed=no; wake_queued_once=true)

### 2026-11-22T06:09:51.674Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review 2026-11-22T05:5xZ by build-wait-reviewer (wake-512cb083e2fb). Read-only: no source edit, no build requested by this agent, no fix or close claimed. Examined issue brief/readiness (ready, score 8), the exact wait_id, .dev/build-timings for the wait window, sibling wait issues, and the wake journal.

VERDICT: confirmed_legitimate_wait (not a stalled/duplicate infrastructure fault).
- wait_id game-dll-build:2026-11-22T05:49:32.594Z fired at 05:50:32.909Z (60.315s) while the build was genuinely in flight.
- The waited build is attempt game-dll-20261122T054932720222Z-9f7d98, generation 459, request auto-1, changed file src/npc/npc-navigator.cpp. It started 05:49:32.720Z, ended 05:51:03.540Z, total 90.811s, success=false, failed_phase=changed_source_preflight (47.3s). Evidence: .dev/build-timings/game-dll-20261122T054932720222Z-9f7d98.json.
- FIRST DIVERGENCE (real cause): the changed-source preflight compile failed on the note-9b42616af50c edit (agent fun-cs-npc-objective, 05:45:16.053Z) at src/npc/npc-navigator.cpp:760: error: 'const class Npc' has no member named 'team' (npc.team), plus a follow-on nlohmann::json brace-init error at line 766. The source did not compile, so the wait was not an infrastructure hang.
- Retry timeline: attempt game-dll-20261122T055104141967Z-435000 (auto-2, same revision 6abf1cd3...) failed at compile 05:52:23.664Z after 79.503s (.dev/build-timings/...-435000.json); attempt game-dll-20261122T055224056464Z-80d87f (auto-3, revision 16292a51...) succeeded, generation 462 published 05:54:05.911Z after 101.086s. So the owning agent's follow-up edit cleared the compile error; no lasting build block.

WAKE/ISSUE POLICY EVIDENCE
- Wake was queued exactly once for this wait occurrence: .dev/agent-wake/events.jsonl has one wake.queued for wake-512cb083e2fb (05:50:34.865Z); the later wake.claimed/wake.launched and one adapter retry (codex exited, opencode fallback 05:53:28) are transport retries, not duplicate issues/wakes. Acceptance holds for this occurrence.
- DUPLICATE ISSUE OCCURRENCE (same signature, different wait_ids): each subsequent retry >60s minted its own wait issue because check_wait_budget keys wait_id on game_build_started_utc (devscripts/dev-loop.py:3520-3536): issue-bccd816a3abd (wait 05:51:04.003Z, 60.619s, attempt 435000) and issue-6d795125c36f (wait 05:52:23.994Z, 60.848s, attempt 80d87f, which ultimately SUCCEEDED). Three build-friction issues were created in ~3 minutes for one broken edit plus its retries.
- ROOT POLICY GAP: WAIT_ISSUE_SECONDS defaults to 60s (devscripts/dev-loop.py:107-110), but the observed one-source incremental game-DLL wall time in this window was 79.5-101.1s even on success. Any ordinary one-file build therefore trips the budget, and every retry adds another issue. This is the same latency/observability problem owned by issue-136d4553ff92 and the avoidable-wait problem tracked by issue-e044a931c54b. Suggested follow-up for those owners (not implemented here): make the wait progress-aware using build worker heartbeat/progress rows, or raise/align the budget to measured per-stage norms, and suppress a new wait issue while a previous wait for the same source revision is still open.

No code fix claimed. The build result is separate from behavior proof; no runtime claim is made. Recommend triage as duplicate-of-signature noise consolidated under issue-136d4553ff92, with this record retained as the occurrence evidence.

## Scheduled independent review

### 2026-12-06T07:46:19.089Z — development-overseer

A bounded independent review was queued as wake wake-94683700a00d after 1500 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (recurrence_confirmed; acceptance_partial; journal_evidence_missing; no_fix_claimed)

### 2026-12-06T07:49:04.633Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent review 2026-12-06T07:5xZ by issue-review-sweeper (wake-94683700a00d). Read-only: no source edit, no build requested, no fix or close claimed.

BRIEF/READINESS: ready=true score=10, state=in_review, owner=(none), priority=high. Proof record: 0 proof tasks, 0 runs, 0 builds; proof status next action is wait with no reason. Last substantive activity before today's scheduling was the 2026-11-22T06:09:51Z review; the issue sat unowned ~14 days.

OBSERVED FACTS
1. Acceptance for the original occurrence is partly verifiable and holds: the issue evidence carries wait_id game-dll-build:2026-11-22T05:49:32.594Z, stage game_build, reason, elapsed 60.315s, budget 60s, build id 2026-11-22T02:37:06.972018Z, generation 459, request auto-1. .dev/agent-wake/events.jsonl has exactly one wake.queued for wake-512cb083e2fb (05:50:34.865Z), then claimed/launched codex, a retry to opencode (05:52:08.761Z), claimed/launched opencode (05:53:28Z).
2. The runtime-journal half of the proof is unavailable: logs/2026-11-22/20261122_011031/dev-loop/events.jsonl does not exist, so dev-loop.wait.over_budget / dev-loop.wait.reviewer-wake for this wait cannot be confirmed. Same failure as issue-0498cbef4ef3.
3. The attempt summary .dev/build-timings/game-dll-20261122T054932720222Z-9f7d98.json is pruned; the prior review's timings (90.811s attempt, 47.3s preflight) are no longer re-verifiable from artifacts. The prior conclusion is not contradicted, just no longer independently checkable.
4. Wake anomaly: wake.failed for wake-512cb083e2fb is recorded at 2026-11-22T06:22:22Z ("adapter process exited"), after the review was recorded at 06:09:51Z. "Queued exactly once" holds, but the wake's terminal state is failed despite delivered work.
5. Policy unchanged: devscripts/dev-loop.py:115-116 still defaults WAIT_ISSUE_SECONDS to 60; check_wait_budget (3885-3955) is purely elapsed-time based and keys game-dll-build on game_build_started_utc (:3935), so every retry mints a new issue. No progress-awareness, no revision/chain dedupe.
6. Recurrence is large: issue list --kind build-friction today shows 352 in_review + 29 new issues titled "Wait over budget: game-dll-build at game_build". Today's occurrence issue-6202f0e8d9f4 (wait 2026-12-06T05:23:09.718Z, elapsed 60.581s, owner codex-loop-watch-repair) maps to attempt game-dll-20261206T052309848422Z-714257, summary total 90.968s (current.json 88.14s): a successful ~90s build still trips the 60s budget.
7. Same-window duplicates from the original report remain unowned: issue-bccd816a3abd and issue-6d795125c36f are in_review with owner empty.

INFERENCE/UNCERTAINTY
- The original wait was legitimate (build in flight) per the prior review; I did not re-derive its timing numbers because the artifacts are pruned.
- The wake.failed-after-delivery suggests a wake accounting inconsistency; I observed event order only and did not inspect wake-check state.

CONTRARY EVIDENCE
- For this occurrence the issue record is complete and the wake was queued once; the waited build eventually succeeded (generation 462 per prior review). The failure mode is noisy duplicate reporting and unverifiable journal evidence, not a stuck build.

NEXT DISCRIMINATING CHECK
- Take issue-6202f0e8d9f4 / attempt 714257 and check its exact dev-loop runtime journal for exactly one dev-loop.wait.over_budget and one dev-loop.wait.reviewer-wake, plus the wake count for its wake id. If present, the current policy still reproduces this issue and the remaining question is dedupe/progress-awareness; if absent, issue-0498cbef4ef3 is the first blocker to fix before any wait-policy proof.

No code fix claimed. Build evidence is separate from behavior proof; no runtime behavior claim is made.
