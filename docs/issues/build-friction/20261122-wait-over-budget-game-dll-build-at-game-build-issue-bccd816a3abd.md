# issue-bccd816a3abd: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed_legitimate_wait; diagnostic_reason_corrupt=true; duplicate_issue_occurrence=true; code_fix_needed=no; wake_queued_once=true)

### 2026-11-22T06:20:07.748Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review 2026-11-22T06:14Z by build-wait-reviewer (wake-07e6bf519cd0). Read-only: no source edit, no build/test requested by this agent, no fix or close claimed. Examined issue brief/readiness (ready, score 8, no missing fields), the exact wait_id, .dev/build-timings for the wait window, sibling wait issues, the dev-loop wait-budget source, and the wake journal.

VERDICT: confirmed_legitimate_wait (real in-flight build, not a stalled or duplicate infrastructure fault), plus one new diagnostic-quality defect: the recorded wait reason is corrupted/truncated.

WAIT + BUILD TIMELINE
- wait_id game-dll-build:2026-11-22T05:51:04.003Z fired at 60.619s at the 60s budget while the game-DLL build was genuinely in flight.
- Waited build: attempt game-dll-20261122T055104141967Z-435000, generation 459, request auto-2, revision 6abf1cd3..., changed source src/npc/npc-navigator.cpp. Started 05:51:04.142Z; ended 05:52:23.664Z; total 79.503s; success=false; failed_phase=compile. Evidence: .dev/build-timings/game-dll-20261122T055104141967Z-435000.json (worker tail: "compile failed: 1 file(s) in 39.785s") and its .jsonl.
- First divergence (real cause): src/npc/npc-navigator.cpp did not compile - error: 'const class Npc' has no member named 'team' at line 760 (npc.team), plus a follow-on nlohmann::json brace-init error at line 766. The wait was a failing compile, not an infrastructure hang.
- Recovery: note 408af55ca1dc ("Remove invalid team field from area-escape event...", created 05:52:02.552Z) fixed the source; retry game-dll-20261122T055224056464Z-80d87f (auto-3) compiled and published generation 462 at 05:54:05.911Z after 101.696s (success=true). Current src/npc/npc-navigator.cpp:758-770 no longer references npc.team.

NEW FINDING - recorded wait reason is corrupt
- Issue evidence "reason" is ":40535.598,\"build_attempt_id\":\"game-dll-20261122T055104141967Z-435000\",...}". This is not a human-readable reason; it is a mid-JSON tail of the last [GAME_FILE] event. It exactly matches the translation_unit.completed row for generation-461/module-identity-provider (elapsed_ms=40535.598, progress_write_ms=9.773, record_overhead_ms=11.2) at .dev/build-timings/game-dll-20261122T055104141967Z-435000.jsonl line 755.
- Owner/localization: _record_game_build_output sets detail = line.rstrip()[-240:] for every stdout line and assigns it to self.game_build_detail (devscripts/dev-loop.py:2829-2864); check_wait_budget copies game_build_detail into wait["reason"] (devscripts/dev-loop.py:3528). For structured [GAME_FILE]/[GAME_STAGE]/etc lines this yields a truncated JSON fragment instead of a readable reason.
- Impact: the issue carries stage/elapsed/build id (acceptance technically met) but "reason" is unusable - exactly the evidence a reviewer needs. Suggested minimal fix for the owner: for structured prefixes, derive a short human summary (phase + counts + last file status) instead of the raw 240-char tail; keep raw JSON in a separate field. Not implemented here.

WAKE / ISSUE POLICY EVIDENCE
- Wake queued exactly once for this occurrence: .dev/agent-wake/events.jsonl has one wake.queued for wake-07e6bf519cd0 at 2026-11-22T05:52:06.781Z targeting issue-bccd816a3abd. Acceptance holds.
- Duplicate signature: same wait as issue-4fe1a7a2a4bf (05:49:32Z, 60.315s, attempt 9f7d98) and issue-6d795125c36f (05:52:23Z, attempt 80d87f, which actually succeeded). check_wait_budget keys wait_id on game_build_started_utc (devscripts/dev-loop.py:3520-3536), so each retry >60s mints a new issue; three issues were created in ~3 minutes for one broken edit plus its retries.
- Root policy gap: WAIT_ISSUE_SECONDS defaults to 60s (devscripts/dev-loop.py:107-110), but measured one-source incremental game-DLL wall time here was 79.5s (failed) and 101.7s (success). Any ordinary one-file build trips the budget. Owners: issue-136d4553ff92 (latency/observability) and issue-e044a931c54b (avoidable waits). Suggested: progress-aware wait using build-worker heartbeat, or align the budget to measured per-stage norms, and suppress a new wait issue while an earlier wait for the same revision is open.

No code fix claimed. Build evidence is separate from behavior proof; no runtime claim is made. Recommend triage as duplicate-of-signature noise consolidated under issue-136d4553ff92, retaining this record as occurrence evidence for wait_id game-dll-build:2026-11-22T05:51:04.003Z.

## Scheduled independent review

### 2026-12-06T08:17:16.256Z — development-overseer

A bounded independent review was queued as wake wake-c1a0b5c641a4 after 1501 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (confirmed_recurrence; in_flight_not_stalled=true (2026-12-06 sample); reason_corrupt_reproduces=true; code_fix_landed=false; wake_queued_once=true; no_runtime_proof_claimed)

### 2026-12-06T08:20:40.051Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent review 2026-12-06T08:20Z by issue-review-sweeper (wake-c1a0b5c641a4). Read-only: no source edit, no build/test requested, no fix or close claimed.

SCOPE AND PROOF STATUS
- Readiness: ready (score 10, no missing fields), state in_review, owner empty, tasks 0, proof_count 0. The proof expectation is documentary (dev-loop wait event + issue record + reviewer wake record), not runtime behavior, so no runtime_proven proof task applies. The prior review (build-wait-reviewer, 2026-11-22T06:20Z) already verified the wake-once acceptance; I re-verified it below rather than trusting it.

OBSERVED FACTS (re-verified 2026-12-06)
1. Wake-once acceptance still holds for the original occurrence: .dev/agent-wake/events.jsonl line 1279 has exactly one wake.queued for wake-07e6bf519cd0 at 2026-11-22T05:52:06.781Z targeting issue-bccd816a3abd. This review's wake wake-c1a0b5c641a4 was also queued once (line 6440, 2026-12-06T08:17:16.232Z).
2. The two prior code findings are unchanged in the current tree:
   - WAIT_ISSUE_SECONDS still defaults to 60s (devscripts/dev-loop.py:115-116).
   - _record_game_build_output still assigns the raw 240-char stdout tail to game_build_detail for every line (dev-loop.py:3107, 3137), and check_wait_budget still copies it into wait["reason"] (dev-loop.py:3938).
   - game-dll wait_id still keys on game_build_started_utc (dev-loop.py:3935), so each retry mints a new wait_id; reported_wait_ids only suppresses repeats within one daemon session.
3. Recurrence is heavy: docs/issues/build-friction holds 428 wait-over-budget issue docs (all kinds; 96 on 2026-11-22, 6 on 2026-12-06). Of the 8 most recent game-dll wait issues, 4 still carry a truncated JSON tail as reason (issue-ffdb55b95ae2, issue-aee8cf9a2126, issue-bf28dc8a2793, issue-6a0031a4e553) and 4 have readable [GAME BUILD] lines.
4. New in-flight sample: for issue-bf28dc8a2793 (wait fired 60.205s after 2026-12-06T01:27:20.312Z), the waited attempt game-dll-20261206T012720423631Z-ab3baa has a full journal (1164 rows). The last event at or before the wait fire was 2026-12-06T01:28:16.990Z (translation_unit.started), only 3.527s old. The attempt ran 01:27:20.423Z to 01:32:14.480Z (294.062s) and failed at coherence_validation. The wait fired while the build was actively progressing, and the recorded reason was corrupt.
5. Budget vs ordinary build time: today's generation-1061 attempt game-dll-20261206T052309848422Z-714257 took 88.14s total per build/game/current.json (compile 64.047s, link 5.25s; worker total 76.828s) and 90.968s in its build-timing summary. Both exceed the 60s budget with no stall.
6. Issue age is 14d 2h (idle 14d 1h) and still unowned. The prior review's recommendation to consolidate under issue-136d4553ff92 has not been acted on.

INFERENCE AND UNCERTAINTY
- Inference (medium-high confidence): the dominant cause of the wait-issue volume is that the flat 60s budget is below normal in-flight game-DLL build time, not that builds are stalled. One 2026-12-06 sample directly shows a 3.5s-fresh progress event at wait fire.
- Uncertainty: the 2026-11-22 attempt journal cited by the prior review is gone from .dev/build-timings (pruned), so its 79.5s/101.7s numbers are no longer re-verifiable from artifacts, only from the issue record. The running daemon's MIMITA_WAIT_ISSUE_SECONDS value was not inspected. I sampled one recent attempt, not a distribution.

CONTRARY EVIDENCE
- Some waits do correspond to genuinely long or failing builds (ab3baa: 294s, failed coherence_validation). Suppressing wait issues entirely would hide those.
- The corrupt-reason defect is intermittent: 4 of the 8 most recent game-dll issues have readable reasons.

NEXT DISCRIMINATING CHECK
Join the next 10 game-dll wait issues to their attempt .jsonl and compute last-progress age at wait fire plus final outcome. Hypothesis: at least 80% have last-progress age under 30s (in flight) and at least 50% have a corrupt reason. If confirmed, the smallest fix is progress-age gating (mint an issue only when no progress for at least 60s) plus a structured human-readable reason, keeping the 60s budget. If any sample shows no progress for over 60s, that occurrence is a true stall and must stay. Owner: unowned; candidate owners issue-e044a931c54b (wait instrumentation) and issue-136d4553ff92 (DLL latency umbrella).
