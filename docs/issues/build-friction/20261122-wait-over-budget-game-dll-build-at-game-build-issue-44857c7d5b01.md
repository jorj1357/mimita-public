# issue-44857c7d5b01: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-wait-policy-noise)

### 2026-11-22T03:22:27.053Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Independent bounded review of this exact wait occurrence (no source edits, no build, no run, no fix or closure claimed).

Wait identity and detection
- wait_id game-dll-build:2026-11-22T02:41:15.723Z; kind game-dll-build; stage game_build; elapsed 62.086s vs 60.0s budget; over-budget recorded 2026-11-22T02:42:21.132Z.
- logs/2026-11-22/20261122_011031/dev-loop/events.jsonl has exactly one dev-loop.wait.over_budget and one dev-loop.wait.reviewer-wake for this wait_id; wait-id dedupe held (created=true, single issue).

Not a hang; the build legitimately exceeded 60s
- In-flight attempt game-dll-20261122T024115879642Z-8937c9 (generation 442, source_generation 2, revision f9b0d4267a56da7c9d96598e979bc4d1863aaf478576ce24a434b6f5ddf8576f, request auto-2) started 2026-11-22T02:41:15.879Z and succeeded: success=true, total_seconds 412.492, worker_total_seconds 323.573; generation-442 DLL published 02:48:08.
- At the 62s deadline the build was inside changed_source_preflight (135.54s) / compiling src/npc/npc.cpp (135.24s). Dominant phases (.dev/build-timings/game-dll-20261122T024115879642Z-8937c9.json): changed_source_preflight 135.54s, link 144.12s (gnu_linker 144.02s), publish 73.18s (external_dependency_manifest 63.31s), compile wall 29.24s. No stall.
- First divergence: the flat 60s budget is below the normal whole-game DLL build cost. Corpus .dev/build-timings/game-dll-*.json (n=174): p50 136.1s, p75 377.5s, p90 1005.1s; 107/174 (61.5%) exceed 60s. This wait is budget/policy noise, not a build anomaly.

Attribution defect (persists)
- Wait evidence carries build_id=2026-11-22T02:37:06.972018Z and generation=441 (the previously published artifact) plus source_generation=2; the in-flight attempt id and generation 442 appear only in the free-text reason. A reader cannot tie the wait to the attempt without reading the journal. occurrences stays empty because over-budget suppression keys on the same wait_id, so the terminal success is never attached.

Recurrence / duplicate proliferation
- The brain now holds 56 issues titled 'Wait over budget: game-dll-build at game_build' (39 in_review, 17 new) out of 79 build-friction issues. record_wait_incident (devscripts/build_friction.py:131-169) dedupes only by exact wait_id, and wait_id embeds a timestamp, so every >60s occurrence creates a new issue instead of appending an occurrence to a canonical issue. This conflicts with AGENTS 0d duplicate-owner guidance and this issue's own risk note ('A noisy wait policy could create duplicate friction issues.').

Reviewer wake delivery latency (new for this occurrence)
- wake-82085899f063 was created 2026-11-22T02:42:18.871Z but only claimed/launched at 03:04:04.055Z/03:04:04.156Z (adapter opencode, attempts=2) — ~21.8 min late. The wake was queued exactly once; the delay is in wake-queue delivery, not in wait detection.

Readiness/acceptance
- readiness ready=true, missing=[]; reproduction, expected_behavior, acceptance, paths, and proof_expectation are present. The acceptance ('carries wait_id, stage, reason, elapsed, build/run IDs, evidence; one reviewer wake for this occurrence') is met for wait mechanics, except that build_id/generation point at the wrong artifact.

Confidence: high that this is a correct detection with a miscalibrated threshold and a truthful in-flight build. No code fix claimed or owned here. Systemic owner remains build-coordinator on issue-136d4553ff92 (per-class budgets, signature dedupe, active-attempt attribution); wake-delivery latency relates to build-runtime-subagents.

## Scheduled independent review

### 2026-12-03T22:06:37.036Z — observe-next-build

A bounded independent review was queued as wake wake-4e34b60dc399 after 1218 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (confirmed-unfixed-recurring)

### 2026-12-03T22:13:47.440Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review by issue-review-sweeper (wake-4e34b60dc399), 2026-12-03T22:1xZ. Read-only: no source edit, no build/test requested by this agent, no fix, close, proof, or ownership claim. Prior issue text and the 2026-11-22 review (id 100) are preserved; this appends new evidence only.

ISSUE STATE AT REVIEW
- issue-44857c7d5b01: kind build-friction, state in_review, owner empty, priority high, readiness ready=true score 8/8 missing=[]. 0 tasks, 1 prior review (build-wait-reviewer, verdict confirmed-wait-policy-noise). No issue-level proof record; the proof expectation is process evidence (wait journal event + issue record + wake record), not gameplay runtime proof.

OBSERVED FACTS (direct)
1. Original occurrence evidence is now partially pruned.
   - logs/2026-11-22/20261122_011031/ does not exist (logs/2026-11-22 is absent entirely).
   - .dev/build-timings/game-dll-20261122T024115879642Z-8937c9.json (the in-flight attempt review id 100 analyzed) is gone; the earliest remaining game-dll timing is game-dll-20261124T230934953855Z-9ace92.json (919 game-dll timing files remain, 2026-11-24 onward).
   - The wake record .dev/agent-wake/requests/wake-82085899f063.json survives.
   So of the acceptance triad (wait event, issue, wake), only the issue and wake record remain directly inspectable; the journal event and attempt timing are available only through review id 100.
2. Wake-record forensics (new detail not in review id 100): wake-82085899f063 status=failed, error="adapter process exited", attempts=2, created 2026-11-22T02:42:18.871Z, claimed 03:04:04.055Z, launched 03:04:04.156Z, updated 03:39:00.187Z. Its adapter log path is pruned. Review id 100 was written 03:22:27Z, between launch and the 03:39 failed update, so that session likely produced the review before a non-zero adapter exit; cannot confirm from pruned logs. "Queued exactly once" holds; "delivered cleanly" does not.
3. Duplicate proliferation has grown and is still live (same defect class review id 100 named).
   - Coordinator now holds 356 issues titled "Wait over budget: game-dll-build at game_build": 25 new, 330 in_review, 1 assigned, 0 done. That is 82% of the 435 total build-friction issues.
   - Growth: review id 100 saw 56 at 2026-11-22T03:22; a sibling review on issue-9a4503f6ed68 saw 127 at 2026-11-22T22:28; now 356 on 2026-12-03 (~271 added in 11 days, ~25/day). Latest matching issue created 2026-12-03T22:08:07Z, minutes before this review.
4. Code path unchanged, so cause is unchanged.
   - devscripts/build_friction.py:132-141 dedupes only by exact evidence.wait_id; :144-201 creates a new issue otherwise.
   - devscripts/dev-loop.py:3912 sets wait_id = f"game-dll-build:{self.game_build_started_utc}", i.e. a per-attempt start time.
   - devscripts/dev-loop.py:114-115 budget is the flat max(10, MIMITA_WAIT_ISSUE_SECONDS default 60).
   Net: every game-DLL attempt >60s mints a new issue+wake by construction.
5. Fresh journal proof the defect is live today (run 20261203_220224, dev-loop/events.jsonl).
   - At 22:08:09.314Z it recorded dev-loop.wait.over_budget for wait_id game-dll-build:2026-12-03T22:07:07.427Z, elapsed 60.029s / budget 60.0, created=true -> issue-18452729c0e8.
   - The immediately preceding reviewer-wake line references a different wait issue-a5ce736b9b06 (wait 2026-12-03T22:00:42.466Z, elapsed 60.271s). Two duplicate issues minted ~60s apart in the same run.
   - The wait evidence still carries build_id="2026-12-03T21:14:40.778409Z" and generation=1007 (the previously published artifact) while the in-flight attempt is game-dll-20261203T220707575424Z-de96d1, source_generation=1, revision 90201c235a... — the identity defect review id 100 flagged still persists.
   - The same run's gen-1007 no-op=false build reported total_seconds=69.91 (>60s budget), worker_total_seconds=63.628, with capacity throttled 10->1 by memory_aware_jobs at ~5.6 GB free RAM. A routine build still exceeds the flat 60s threshold.
   - Direct count: 9 dev-loop.wait.over_budget events across the 59 retained dev-loop journals for 2026-12-03. Coordinator shows 20 matching issues created on 2026-12-03; the gap is unattributed (pruned/other writers) = unknown, not zero.

INFERENCE / UNCERTAINTY
- High confidence: this occurrence was a correct detection of a healthy build crossing a miscalibrated flat 60s budget, not a hang. The prior review's per-phase evidence is the only surviving record of that attempt's internals and I did not re-derive it.
- High confidence: the duplicate-proliferation defect is unfixed and worsening; the latest journal and coordinator counts come from primary/current sources, not the prior review.
- Uncertainty: whether the per-attempt issue is "intended". This issue's acceptance says "for this wait occurrence", so one issue per occurrence is nominally by design; the harm is aggregate noise plus a per-occurrence reviewer wake, which conflicts with AGENTS 0d duplicate-owner guidance and this issue's own risk note. I did not decide the intended policy.
- Cannot confirm from primary artifacts whether this exact wait's reviewer wake cleanly completed; the request is marked failed and its log is pruned.

CONTRARY EVIDENCE
- Detection, single-issue-per-wait_id, single reviewer-wake enqueue, and durable over_budget/wake journal lines all worked for this occurrence; the hook is not inert.
- The current >60s builds are truthful successes; the flat budget, not build health, is the false-positive source.
- Per-occurrence uniqueness is an explicit stated design in build_friction.record_wait_incident's docstring; calling it a bug would contradict a stated choice, so the fix belongs in the policy/owner issue, not as a silent change here.

NEXT DISCRIMINATING CHECK
- Handoff/closure check (no run needed): confirm with build-coordinator on issue-136d4553ff92 whether signature/canonical dedupe + per-class budget will absorb this per-occurrence issue; if yes, close this occurrence as duplicate-of-canonical after that fix publishes, not now.
- Forward live check: on the next game-DLL attempt >60s, compare the new wait issue's evidence build_id/generation to that run's dev-loop.game-build.started build_attempt_id and terminal generation; a mismatch again confirms the identity defect with a fresh pair, and a new issue id (vs occurrence append) confirms the dedupe defect.

BOTTOM LINE: Confirmed detection with a miscalibrated flat budget; acceptance partially met (wait_id/stage/reason/elapsed/one wake yes; correct build/run identity no; primary evidence now pruned). Not closed or fixed here.
