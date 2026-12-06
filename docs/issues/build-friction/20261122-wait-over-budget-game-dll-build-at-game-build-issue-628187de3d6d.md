# issue-628187de3d6d: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-build-friction)

### 2026-11-22T05:19:06.902Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

VERDICT: confirmed over-budget wait; not a stalled build. The 60s budget is below this workload's normal incremental critical path, and the recorded reason for this occurrence is corrupt. Both are already-tracked generic defects; this is a per-occurrence confirmation, not a new class of issue.

VERIFIED THIS OCCURRENCE (journal logs/2026-11-22/20261122_011031/dev-loop/events.jsonl):
- dev-loop.wait.over_budget event DEV_RUNTIME_e435350ee35e4135b84c461884c4a2d9 at 2026-11-22T04:30:11.273Z: wait_id game-dll-build:2026-11-22T04:29:08.935Z, kind game-dll-build, stage game_build, elapsed 60.959s, budget 60.0s, created=true, generation 454, source_generation 6.
- dev-loop.wait.reviewer-wake event DEV_RUNTIME_a0b0eb5b4819421e8326455132045b01 for the same wait_id, queued=true, wake-ba237b4585d3. Exactly one wake request exists for this issue (.dev/agent-wake/requests/wake-ba237b4585d3.json; attempts=2 is launcher retry, not a second queued wake). Wake dedupe acceptance is met.
- Actual attempt game-dll-20261122T042908986103Z-513026: success=true, no_op=false, generation 455, source_generation 6, started 2026-11-22T04:29:08.986Z, completed 2026-11-22T04:30:17.201Z, total_seconds 68.205, worker_total_seconds 50.132 (.dev/build-timings/game-dll-20261122T042908986103Z-513026.json; result event DEV_RUNTIME_199d0b2696ca4679b1622343552a0b40).
- Changed path: src/main-systems.cpp only. Phase cost: changed_source_preflight 28.176s, compile 29.217s (main-systems.cpp 27.976s), link 14.824s (gnu_linker 14.824s), object cache scan 4.079s, publish 0.691s. The wait fired at 60.959s while the build was still in compile/meta and published ~6.3s later. Compile+preflight+link alone consume ~72s before overhead; forward progress was continuous, so this is a throughput/budget signal, not a wedge.

FIRST DIVERGENCE - reason in the issue evidence is corrupt (specific to this occurrence):
- Recorded reason is a mid-JSON fragment beginning 51589.979 followed by comma and quoted build_attempt_id fields, not a readable stage/file.
- Cause: _record_game_build_output stores the last 240 chars of the raw worker line (devscripts/dev-loop.py:2830, detail = line.rstrip()[-240:]; assigned to game_build_detail at :2860, copied into the wait reason at :3528). The [GAME_FILE] JSON on journal line 751 is longer than 240 chars, so the head ([GAME_FILE] plus stage) is cut and the tail begins at elapsed_ms 51589.979. The same truncation produced a leading :57590.996 fragment on issue-ce4c245a8a70 and a :58330.375 fragment on issue-ee4dac126d29.
- Impact: the acceptance criterion that the issue carries a reason is satisfied only nominally; a reviewer must re-read the journal to learn the phase/file. The parsed stage in the same event (codegen / manifest / source_snapshot etc.) is available and would be a correct reason source.

SECOND FINDING - stale build identity in wait evidence:
- Issue evidence build_id 2026-11-22T02:37:06.972018Z and generation 454 are the last completed/previous generation, while the waiting attempt is game-dll-20261122T042908986103Z-513026 / generation 455. The attempt ID is absent from the issue evidence; the reviewer must join via build-timings. Matches the umbrella finding already reported on issue-6202f0e8d9f4.

THIRD FINDING - noisy recurrence, already tracked:
- Same kind/stage recurrence between 04:10:48 and 04:36:01: bc45be2f32a3, 266f4fcaf861, 6202f0e8d9f4, ce4c245a8a70, this 628187de3d6d, d2466e463a18. Distinct wait_ids produce a new issue + reviewer wake each time although the class cause is identical. This is the duplicate-class concern already recorded; not adding a new issue.

RECOMMENDATION (reported, not applied; shared build path, needs owner/human decision):
1. Have _record_game_build_output store a parsed compact reason (e.g. stage+state, or [FILE] path compiled) instead of the raw last-240 tail, so JSON lines cannot be cut mid-field.
2. Include active build_attempt_id and source_generation in the wait evidence rather than the last completed build_id/generation.
3. Use a stage-aware or measured budget for game-dll-build; 60s is below routine incremental cost (preflight ~28s + compile ~28-30s + link ~15s here).
4. Coalesce same kind+stage recurrence by appending occurrences to one tracker instead of spawning new issues.
Existing generic owners: issue-9a4503f6ed68 (automatic wait issues), issue-7d3dcfd7433b (wait-stage measurement), issue-136d4553ff92 (build lifecycle observability), issue-e044a931c54b (avoidable waits).

No source edited; no file claimed; no runtime behavior proof claimed. Confidence: high for wait timing, build identity, wake dedupe, and the reason-truncation cause (direct journal + timing JSON + code path); medium for policy intent (budget choice requires human decision).

## Scheduled independent review

### 2026-12-06T05:58:22.621Z — development-overseer

A bounded independent review was queued as wake wake-ceddbcd31844 after 1449 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (confirmed-build-friction)

### 2026-12-06T06:01:18.954Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Reviewer: issue-review-sweeper (independent bounded review, wake-ceddbcd31844, 2026-12-06). Read-only: no source edit, no build, no close, no fix claimed.

OBSERVED FACTS
1. Record state: issue-628187de3d6d is ready (readiness score 10, no missing fields), state in_review, unowned, 0 tasks, 0 occurrences, one prior review (id 123, build-wait-reviewer, 2026-11-22T05:19:06Z, verdict confirmed-build-friction).
2. Proof/artifacts: no proof records (issue brief proof_count=0). The two primary artifacts named in the prior review are now gone: logs/2026-11-22/20261122_011031/dev-loop/events.jsonl = False and .dev/build-timings/game-dll-20261122T042908986103Z-513026.json = False (Test-Path, this sweep). .dev/agent-wake/requests/wake-ba237b4585d3.json = True. The persisted review text is now the only durable evidence of this occurrence; its numbers cannot be independently re-derived from primary sources.
3. Code path unchanged: devscripts/dev-loop.py:3107 still does detail = line.rstrip()[-240:] in _record_game_build_output; that detail becomes self.game_build_detail (:3137), and check_wait_budget still uses it as the wait reason (:3938, "reason": self.game_build_detail or self.last_message). A long [GAME_FILE]/[GAME_STAGE] JSON line can still be cut mid-field.
4. Fresh production reproduction (journal logs/2026-12-05/20261205_235042/dev-loop/events.jsonl):
   - lines 22-23: wait game-dll-build:2026-12-05T23:57:01.580Z, elapsed 60.915s / budget 60.0s, issue-ffdb55b95ae2 created=true, exactly one reviewer wake queued; reason = 9015.0,"build_attempt_id":"game-dll-20261205T235701725415Z-4a3224",... (mid-JSON).
   - lines 82-83: wait game-dll-build:2026-12-06T00:04:05.127Z, elapsed 61.161s / 60.0s, issue-aee8cf9a2126 created=true, exactly one reviewer wake queued; reason = :60640.0,"build_attempt_id":"game-dll-20261206T000405324982Z-4ae14d",... (mid-JSON).
   - Waited-on attempts: total_seconds 76.187 (success=false, generation 1048) and 93.281 (success=true, generation 1051) from their .dev/build-timings JSONs (both files exist). Both outlasted the 60s budget; the second was healthy and published.
5. Recurrence handling: the two fresh occurrences became two more unowned issues (ffdb55b95ae2 in_review with 1 review; aee8cf9a2126 new, 0 reviews) instead of occurrences on a class tracker. issue-6202f0e8d9f4 (same title, owner codex-loop-watch-repair) still has 1 occurrence. The dedicated reason-tail tech-debt issue-6e08d89b55e3 is still new, unowned, 0 reviews, 1 occurrence, 14 days after the first review.

INFERENCE / UNCERTAINTY
- High confidence: the reason tail is corrupt in current production (direct journal), the code path that produces it is unchanged, and the 60s budget is below normal incremental cost (76s/93s attempts). The class defect the 2026-11-22 review found is not fixed; only its dedicated trackers exist.
- Medium confidence: mapping each fresh tail to a specific TU line is inferred from the fragment shape (starts mid-number, contains build_attempt_id), not re-derived per line.
- Unverifiable now: the exact 2026-11-22 phase seconds (preflight 28.176s, compile 29.217s, link 14.824s) are only in the pruned journal; they survive in review id 123's text. Treat them as quoted, not re-checked.

CONTRARY EVIDENCE
- Wait record validity and wake dedupe hold: exactly one reviewer-wake event per wait_id in both fresh occurrences, matching the prior review's finding for 2026-11-22.
- The reason is not always corrupt: other occurrences had clean reasons (e.g. 2026-11-23T22:09:45.196Z per issue-9a4503f6ed68). A single clean sample does not disprove the defect; corruption depends on which worker line last set game_build_detail.
- Neither fresh build was a stall; one succeeded. This is a budget/evidence-quality defect, not a wedged loop.

NEXT DISCRIMINATING CHECK
After the reason-composition fix lands (parsed stage/last-action summary instead of the 240-char tail), classify the next 20 over-budget occurrences: reason must contain a stage or [FILE] token and must never match a mid-JSON tail (leading digits/colon plus "build_attempt_id"), and the record must carry the in-flight build_attempt_id/generation. Smallest guard: the 2-assertion unit test already proposed on issue-9a4503f6ed68 (identity + readable reason) in devscripts/quality/test_build_friction.py. Owners: reason = issue-6e08d89b55e3; identity = issue-7d3dcfd7433b; budget/coalescing = issue-9a4503f6ed68.

PROCESS REVIEW
The evidence shows a repeated delay (reason defect open 14 days, still unowned) and continued duplicate issue creation. The review-side dedupe proposal is already recorded with a metric on issue-91e3384b219b (2026-12-06T05:46Z), so no new mechanism is proposed there. One refinement (ownership/latency metric for the existing reason-fix proposal) is appended to issue-9a4503f6ed68; no other process improvement is supported by this sweep.
