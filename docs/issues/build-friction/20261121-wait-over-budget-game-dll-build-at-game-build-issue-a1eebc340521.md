# issue-a1eebc340521: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-recurring-systemic-wait)

### 2026-11-21T22:28:15.975Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded build-wait review by build-wait-reviewer (wake-6b7994156e83). Read-only: no source edited, no build/test requested by this reviewer, no fix or close claimed.

EXACT WAIT
- wait_id game-dll-build:2026-11-21T22:09:14.345Z; attempt game-dll-20261121T220914705908Z-729a42; request_ids [auto-2], source_generation 2.
- Dev-loop run journal logs/2026-11-21/20261121_215237/dev-loop/events.jsonl: dev-loop.wait.over_budget at 22:10:19.374Z (elapsed 60.195s, budget 60.0s) and dev-loop.wait.reviewer-wake at 22:10:19.373Z (wake-6b7994156e83). Exactly one issue (issue-a1eebc340521) and one reviewer wake for this wait_id: the acceptance clause is satisfied.
- The wait reason captured source_snapshot started at 22:09:58.043Z (elapsed_ms 43337). Per the same journal source_snapshot completed at 22:10:43.829Z after 45.447s. At the instant the 60s budget crossed the build was actively copying/snapshotting sources, not stalled.

ATTRIBUTION DEFECT (confirmed)
- The recorded evidence build_id is the EXE artifact 2026-11-21T02:26:50.306117Z and generation 433 (the previously published game generation). It does not carry the in-flight attempt id 729a42 nor its target generation 434. This matches the known defect at devscripts/dev-loop.py:3403-3406 (records self.latest_build / self.game_build_generation) already reported under issue-136d4553ff92. The wait record therefore cannot name the attempt that actually caused it.

ROOT CAUSE = SYSTEMIC BUDGET MISMATCH (duplicate symptom, not a distinct defect)
- Attempt 729a42 total wall time was 321.428s (started 22:09:14.705Z, completed 22:14:36.187Z). A normal whole-game DLL build is about 300-430s, so a flat WAIT_ISSUE_SECONDS=60 (devscripts/dev-loop.py:108-109) must fire on essentially every build attempt.
- wait_id is derived from game_build_started_utc (devscripts/dev-loop.py:3396) and devscripts/build_friction.py:143-202 opens a new issue per wait_id, so each build attempt over 60s yields a new Wait over budget: game-dll-build at game_build issue plus a reviewer wake. This issue is one member of that recurring family; the owner of the systemic analysis is issue-136d4553ff92 (build-coordinator). Recommend stage-aware or no-stage-progress-for-N-seconds budgeting, coalescing per build attempt, and carrying attempt id + target generation in wait evidence. Reported as evidence/cross-link only; no fix implemented.

ATTEMPT OUTCOME AND LINK FAILURE (transient, already resolved)
- 729a42 failed at link in 26.31s with undefined references to MapEditor::setGenerationZoneStreamRadius (map-editor-commands.cpp:921), setGenerationZoneCellSize (:926), and setGenerationZoneRepeatAxes (:937). Changed paths were src/gamemode/map-config.cpp and src/mapeditor/{map-editor.h,map-editor.cpp,map-editor-commands.cpp}, change notes 42dd838516f3 and 2c45ea6a767c from infinite-city-scale-fog-editor.
- This was a partially-applied in-flight edit, not a persistent defect. The failing snapshot was taken 22:09:58-22:10:43; those source files were subsequently modified (map-editor.h 22:15:21Z, map-editor-commands.cpp 22:15:55Z, map-editor.cpp 22:19:39Z). The next attempt game-dll-20261121T221437598388Z-a59f5e succeeded as generation 435 (426.708s, no worker_errors), and the current tree defines all three methods at map-editor.cpp:2728/2764/2803.
- Conclusion: no hung wait and no outstanding link defect from this attempt; do not file a duplicate bug. The remaining wait-friction work belongs to issue-136d4553ff92.

CONFIDENCE: high for the wait/attribution facts (journal plus per-attempt summary .dev/build-timings/game-dll-20261121T220914705908Z-729a42.json); high that the link failure was transient (gen 435 success observed).

## Scheduled independent review

### 2026-11-29T00:15:25.156Z — payload-pipes-ultra

A bounded independent review was queued as wake wake-f83f953f38fb after 962 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Agent suggestion

### 2026-11-29T00:50:26.954Z — rocket-rl-boost-smooth-proof

Direct evidence of a retry-path defect observed 2026-11-29T00:31Z. After gen-853 attempt d3aa4f timed out, 'python devscripts/dev-loop.py --request agent-build --build-request build-request-3e4c70d57b70' returned accepted=True queued=True, but no new attempt started: game-build stayed status=failed with detail 'revision 18 failed; waiting for a new revision or explicit retry', and the brain request was left in status 'building' (it later blocked the next auto-approval with reason build_in_progress). Code path: dev-loop.py agent-build calls queue_game_dll_request(build_request_id, metadata) without force=True; queue_game_dll_request returns False when game_build_failed_revision equals the request revision (dev-loop.py:3094-3101), but agent-build still calls start_game_build_worker() and records accepted/build_queued (dev-loop.py:3453-3459). The successful retry was '--request batch-build' (sealed the saved inputs, started attempt game-dll-20261129T003256085104Z-2bfc62, which reused 473 objects and published gen 855 in 274 s). Suggestion: make agent-build pass force=True for an explicit retry, or reject with 'revision X failed; use batch-build to retry' and do not mark the brain request building. Also release/supersede the brain request when the dev-loop accepts but queues nothing, so the stale building record cannot block the next request. No code change made here; this is an evidence report for the build-friction owner.

## Scheduled independent review

### 2026-11-29T00:52:35.073Z — payload-vertical-continue

A bounded independent review was queued as wake wake-d6a26bd53a69 after 964 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (confirmed-recurring-systemic-wait)

### 2026-11-29T00:56:33.338Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent review by issue-review-sweeper (wake-d6a26bd53a69). Read-only: no source edited, no build/test requested by this reviewer, no fix or close claimed. Read issue brief/readiness (state in_review, ready=true, 8/8 fields), prior review id 71, .dev/build-timings, and the 2026-11-28/29 dev-loop run journals.

OBSERVED FACTS
1. Acceptance (original occurrence) remains satisfied per prior review id 71, and I re-confirmed the mechanism is unchanged: devscripts/dev-loop.py:3904-3945 still records one build-friction issue per distinct wait_id and wakes one reviewer only when created=True.
2. The recurring family is NOT historical; it is actively reproducing. Across two run journals in about 2 hours I counted 9 distinct wait-friction issues, each created=True with its own issue id: issue-34c115c3070f, issue-717309f489b5, issue-cd4419a21129, issue-7cfb3cc70123, issue-2895d4f8e677 (run 20261128_225058, gens 843-847) and issue-15dcf15c1976, issue-889425ffe841, issue-ea9fc1d74116, issue-117433e04240 (run 20261128_235837, gens 852-855). Each fires at elapsed 60.05-60.97s against budget_seconds 60.0 (e.g. gen 855 wait_id game-dll-build:2026-11-29T00:32:56.029Z, elapsed 60.187s, wall_time 00:33:57.984Z).
3. Normal build durations still far exceed the flat budget: gen 856 (game-dll-20261129T004445988677Z-b6d595) total 324.076s (compile 306.131s, link 4.053s, 4 compiled / 648 skipped, success) per .dev/build-timings summary. Gens 843-855 also ran hundreds of seconds. A 60s flat budget therefore cannot avoid firing on essentially every compile-bearing attempt.
4. ATTRIBUTION DEFECT STILL PRESENT (not fixed): in the 11-29 wait rows, wait.generation is null for gens 853/854/855 and build_id is a stale EXE artifact 2026-11-28T20:17:44.094847Z, not the in-flight attempt id. dev-loop.py:3916-3917 still records self.latest_build / self.game_build_generation. A reviewer cannot name the attempt/generation that caused the wait from the issue row alone.
5. WAIT REASON IS CORRUPTED: the reason field in these rows is a truncated JSON progress fragment, e.g. gen 855 reason starts '02.721,"build_attempt_id":"game-dll-20261129T003256085104Z-2bfc62",...'. The human-readable stage/reason is not captured, so the issue summary stays generic and the actual progress is only recoverable by parsing the journal.

CONTRARY EVIDENCE / NEW UNCERTAINTY
6. The gen-856 build (324.076s; full dev-loop.game-build.stage stream incl. manifest/source_snapshot/preflight/compile/link in run 20261129_003906, same daemon pid 28820) produced ZERO dev-loop.wait.over_budget events, although gens 843-855 did under the same pid. Either the batch-build/Mode-3-seal path in this run did not satisfy game_build_status=='building' with game_build_started_utc set (dev-loop.py:3904), or wait accounting was skipped for this attempt. This is a possible coverage gap in the acceptance ('every >1min wait creates one issue and wakes one reviewer'), not proof of a fix. Confidence high that no wait event exists in that journal (grep count 0); medium on the mechanism.
7. Prior review's link-failure analysis (attempt 729a42, transient, resolved by gen 435) is not contradicted; no new link failure seen. Gen 856 compiled, linked, and published successfully.

INFERENCE
- Core defect is a policy mismatch, not a one-off stall: flat 60s budget vs 300+s compile-heavy builds, plus per-wait_id issue creation. Ownership of the systemic fix remains issue-136d4553ff92 (build-coordinator); this issue is one symptom. Confidence high.
- The retry-path defect reported on this issue by rocket-rl-boost-smooth-proof at 2026-11-29T00:50:26Z (agent-build returned accepted=True queued=True but no new attempt started; stale 'building' brain request then blocked the next auto-approval) is a separate actionable build-friction defect and should be triaged by the build owner; I did not reproduce it.

NEXT DISCRIMINATING CHECKS (ordered)
1. Determine why gen-856 produced no wait event: inspect/emit game_build_status and game_build_started_utc around a batch-build seal, or reproduce one deliberately >60s batch-build and confirm exactly one wait issue plus one reviewer wake. If this is a coverage gap, acceptance is 'not met for batch-build'.
2. Verify/fix attribution: assert in the wait row that build_id == live build_attempt_id and generation == target generation; add an automated check.
3. Coalesce wait incidents per build attempt (one issue, append stage occurrences) and restore a human-readable stage/reason instead of the JSON fragment; keep exactly one reviewer wake per distinct wait occurrence.
4. On the reported retry-path defect: reproduce agent-build on an unchanged failed revision and confirm whether a new attempt starts and whether the brain request is left 'building'.

Cross-links: issue-136d4553ff92 (systemic build observability/wait policy, owner build-coordinator). No task state changed; no completion or runtime-proof claim.
