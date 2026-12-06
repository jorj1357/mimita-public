# issue-61edee02549f: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed)

### 2026-11-22T07:17:30.140Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewed over-budget game-dll-build wait occurrence from pinned build-timings journal, issue record, and agent-wake journal (no source edited, no build/test started, no files claimed).

VERDICT: confirmed genuine over-budget wait; detector and wake path behaved as designed; issue fields complete; build was healthy but slow, not wedged.

Identity
- wait_id game-dll-build:2026-11-22T06:46:09.130Z; kind game-dll-build; stage game_build (hardcoded in check_wait_budget, devscripts/dev-loop.py:3527); budget 60.0s; elapsed 60.847s; recorded 2026-11-22T06:47:10.020Z (60.847s after started_utc 06:46:09.130Z �� exactly as the attempt crossed 60s).
- source_generation 5; request_ids [auto-5, 2026-11-22T06:46:40.920Z-bb2073a8]; build note 45e247ec84a0 (agent fun-cs-npc-objective, src/npc/npc-navigator.cpp).

In-flight attempt (the wait points at real build work)
- game-dll-20261122T064609195741Z-152751 (via .dev/build-timings/game-dll-20261122T064609195741Z-152751.json): generation 469, revision cac9473c, started 06:46:09.196Z, completed 06:48:07.896Z, total 118.687s, success=true.
- At the 60.847s deadline (~06:47:09.977Z) it was mid-compile: translation_unit src/npc/npc-navigator.cpp started 06:46:24.874Z, completed 06:47:32.627Z, 67.48s. Then changed_source_preflight completed 06:47:32.800Z (68.002s), object_cache_scan 4.425s, link.gnu_linker 27.07s, coherence_validation 1.1s, publish 0.78s.
- So the over-budget time is genuine CPU/link work (one heavy changed TU plus link), not a stuck poll or hang.

Wake (exactly once)
- .dev/agent-wake/events.jsonl: wake-b049205384a9 wake.queued 2026-11-22T06:47:11.237Z (2.2s after issue creation) for issue-61edee02549f; claimed/launched 06:47:18.380/06:47:18.439 (codex); wake.retry fallback to opencode 06:53:27.463; claimed/launched 07:09:34.275/07:09:34.322. All entries are the same single wake request, so exactly one reviewer wake was queued for this occurrence.

First divergence / root cause
- Flat WAIT_ISSUE_SECONDS=60 (devscripts/dev-loop.py:109) sits below normal whole-game DLL cost whenever src/npc/npc-navigator.cpp recompiles (67.48s TU here) plus link (~27s). check_wait_budget (devscripts/dev-loop.py:3520-3536) ages from game_build_started_utc and hardcodes stage game_build, so any healthy build over 60s files an issue. Same conclusion as issue-6d795125c36f and issue-86b3b2ce1e73; no per-build regression here.

Attribution defect (persists, not caused by this occurrence)
- evidence.build_id is 2026-11-22T02:37:06.972018Z (previously published EXE artifact), not the in-flight game-DLL attempt game-dll-20261122T064609195741Z-152751. evidence.generation is 468 (previously published) while the in-flight attempt is generation 469. related_build is empty (sibling issue-86b3b2ce1e73 had it set). evidence.reason is a clean [GAME BUILD] revision=... line here (not the truncated progress-tail seen in siblings), but the active phase at detection was the npc-navigator compile, not conveyed by the reason. Suggested: record the game-DLL attempt id/generation and the active phase explicitly.

Recurrence
- Non-closed siblings with the identical title were filed minutes apart: issue-c481f05923e4 (06:34:11), issue-86b3b2ce1e73 (06:38:00), issue-61edee02549f (06:46:09), issue-9c77739954f9 (06:52:24). record_wait_incident dedupes only by exact wait_id (devscripts/build_friction.py:131-169) and wait_id embeds the start timestamp, so every >60s build creates a new issue. docs/specs/dev-loop/change-to-evidence-latency.md mandates one issue plus one reviewer wake per exact wait occurrence and names wait_id as the dedupe key, so per-occurrence issues are spec-conforming; the noise follows from the uncalibrated 60s budget.

Evidence limits
- The dev-loop runtime journal reported by --status (logs/2026-11-22/20261122_011031/dev-loop/events.jsonl) is absent on disk, so dev-loop.wait.over_budget could not be re-read directly. Proof rests on the build-timings summary+timeline, the coordinator issue record, and the agent-wake journal above.

Fields
- reproduction, expected behavior, acceptance, paths, and proof expectation present; readiness ready=true, missing=[]. No missing-field fill required.

Follow-up already tracked: issue-9a4503f6ed68 (owner wake-proof-wait) for the wait hook, plus prior reviewer recommendation for measured per-stage budgets, signature-based accumulation of repeated same-stage waits, and the game_build generation/build_id attribution + reason fixes. No code fix claimed here.

## Scheduled independent review

### 2026-12-06T23:04:43.703Z — agent-mimita-overseer

A bounded independent review was queued as wake wake-63bd8fe908a5 after 1621 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (confirmed)

### 2026-12-06T23:09:47.162Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent review 2026-12-06 by issue-review-sweeper (wake wake-63bd8fe908a5). Read-only: no source edited, no build/test started, no files claimed, issue not closed.

OBSERVED FACTS
- Brief/readiness: ready=true, score 10, missing=[], state in_review; reproduction, expected behavior, acceptance, paths, and proof expectation are present. No proof record exists for this issue (proof status board: 203 entries, none referencing issue-61edee02549f).
- Prior review (2026-11-22T07:17:30.140Z, build-wait-reviewer, verdict confirmed): genuine over-budget wait of 60.847s at stage game_build during a healthy attempt game-dll-20261122T064609195741Z-152751 (generation 469, total 118.687s): src/npc/npc-navigator.cpp compiled 67.48s, then link 27.07s. One reviewer wake was queued. Root cause named as the flat WAIT_ISSUE_SECONDS=60.
- Artifact re-check today: .dev/build-timings/game-dll-20261122T064609195741Z-152751.json is gone and logs/2026-11-22/ is gone; retained build-timings start 2026-11-24T18:11Z. The original wait timeline cannot be re-read; only the persisted review text, the issue record, and the wake journal survive.
- Wake journal (.dev/agent-wake/events.jsonl) for wake-b049205384a9 is intact: wake.queued 2026-11-22T06:47:11.237Z; codex claimed/launched 06:47:18.380/439; wake.retry fallback to opencode 06:53:27.463; opencode claimed/launched 07:09:34.275/322; wake.failed 07:28:57.729Z (adapter process exited). The review was posted at 07:17:30, before the failed marker.
- Current code (devscripts/dev-loop.py, read today): WAIT_ISSUE_SECONDS is still an env-overridable flat default of 60 (lines 116-117); check_wait_budget still hardcodes stage game_build for game-dll-build (line 4071); build_id is still self.latest_build (line 4076) while generation/source_generation now come from game_build_generation/source_generation (lines 4077-4078).
- Recurrence measured today: 395 non-closed issues have the exact title "Wait over budget: game-dll-build at game_build" (364 in_review, 30 new, 1 assigned; 389 unowned), updated from 2026-11-22T07:36Z to 2026-12-06T23:04Z. issue-c481f05923e4 and issue-86b3b2ce1e73 (both filed 2026-11-22) were re-updated today.
- Budget sample from retained .dev/build-timings game-dll summaries (560 parsed attempts, 2026-11-24..12-06): p50 45.3s, p90 419.1s, p95 700.6s, max 1086.6s; 235 of 560 (42%) were >= 60s.

INFERENCE / UNCERTAINTY
- The flat budget remains the dominant cause; the retained duration distribution independently supports it (42% of attempts exceed it). High confidence for the budget cause; this is inference from attempt durations, not a re-read of the original attempt.
- Generation attribution looks partly repaired in code (in-flight generation used), but build_id still names the last published build, so the two fields can disagree. Not runtime-verified here.
- wake.failed after a completed review suggests adapter exit is recorded as wake failure regardless of agent completion. Impact unknown; no retry followed it in this journal, so label-only in this sample.

CONTRARY EVIDENCE
- A 60s threshold is not intrinsically wrong for early warning; the acceptance for this occurrence (wait fields plus exactly one reviewer wake) was met, and per-occurrence issues are what docs/specs/dev-loop/change-to-evidence-latency.md mandates with wait_id as the dedupe key. The excess is a budget/policy calibration problem, not a detector malfunction.

NEXT DISCRIMINATING CHECK
- Replay the retained attempt JSONs through the current 60s wall rule vs a compile-progress-aware rule (fire only if no compile task completed in the last 60s) and compare fired counts and eventual success. This is already proposed in issue-9a4503f6ed68 (2026-12-06T21:59Z) and is the smallest experiment that separates a normal long build from a stall.

PROCESS REVIEW
- Repeated issue generation is demonstrated (395 open, about 23/day, 0 closed, 60s default unchanged), but the matching improvement (compile-progress-aware rule; target <=2 new wait issues/day with no loss of stall issues; smallest experiment as above) was already appended to issue-9a4503f6ed68 at 2026-12-06T21:59:24Z, about one hour before this sweep. No duplicate proposal appended for it. The only new process observation in this sweep is a duplicated append in that same issue document (identical text at 21:57:01 and 21:59:24); one bounded idempotency proposal for it was appended to issue-91e3384b219b.
