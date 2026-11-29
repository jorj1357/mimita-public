# issue-cc0a03f471ad: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-recurring-systemic-wait)

### 2026-11-21T22:54:47.036Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded build-wait review by build-wait-reviewer (wake-30dd1065d383). Read-only: no source edited, no build/test requested by this reviewer, no fix or close claimed.

EXACT WAIT
- wait_id game-dll-build:2026-11-21T22:21:50.217Z; attempt game-dll-20261121T222152398558Z-ad2cd0; request_ids [auto-17], source_generation 17.
- Dev-loop run journal logs/2026-11-21/20261121_215237/dev-loop/events.jsonl:
  - line 142 dev-loop.wait.reviewer-wake at 22:22:54.853Z: queue+launch wake-30dd1065d383 for this wait_id, adapter codex.
  - line 143 dev-loop.wait.over_budget at 22:22:54.854Z: elapsed 60.956s, budget 60.0s, issue-cc0a03f471ad, created=true.
- Exactly one issue and one reviewer wake were produced for this exact wait_id, so the acceptance clause ("one visible build-friction issue and one reviewer wake per wait occurrence") is satisfied. Issue record is complete: readiness ready=true, missing=[], and it carries wait_id, stage, reason, elapsed, build/run IDs, paths, reproduction, expected behavior, acceptance, proof expectation.

ATTRIBUTION DEFECT (confirmed, same as sibling issue-a1eebc340521)
- The recorded evidence build_id is the EXE artifact 2026-11-21T02:26:50.306117Z and generation 435 (the game generation published at 22:21:50.168Z, immediately before this wait began). It does not carry the in-flight attempt id ad2cd0 nor its target generation.
- The attempt that actually ran over budget was ad2cd0 and it succeeded as generation 436: .dev/build-timings/game-dll-20261121T222152398558Z-ad2cd0.json reports generation=436, success=true, worker_total_seconds=267.409. Published per build/ready.json at 22:36:56.026Z.
- This matches the defect at devscripts/dev-loop.py:3403-3406, which records self.latest_build / self.game_build_generation instead of the in-flight attempt/generation. Already tracked under issue-136d4553ff92; reported here as cross-link evidence only.

ROOT CAUSE = SYSTEMIC BUDGET MISMATCH (duplicate symptom, not a distinct defect)
- Flat WAIT_ISSUE_SECONDS=60 (devscripts/dev-loop.py:108-109) is applied to a whole-game DLL build (dev-loop.py:3391-3407). Normal whole-game builds take ~267-886s, so the budget must fire on essentially every build attempt.
- wait_id is derived from game_build_started_utc (dev-loop.py:3396) and build_friction.record_wait_incident (devscripts/build_friction.py:143-202) opens a new issue per wait_id, so each build attempt over 60s yields a new "Wait over budget: game-dll-build at game_build" issue plus a reviewer wake.
- Measured noise: 66 open build-friction issues, of which ~40+ share this exact title and were filed 2026-11-20..2026-11-21. This issue is one member of that recurring family; the systemic owner is issue-136d4553ff92 (owner build-coordinator).
- Recommendation (for the systemic owner, not implemented here): stage-aware or no-stage-progress-for-N-seconds budgeting; coalesce per build attempt (one rolling issue per kind+stage, append occurrences) instead of a new high-priority issue per 60s crossing; carry attempt id + target generation in wait evidence.

THIS OCCURRENCE WAS NOT A HUNG WAIT
- At the instant the 60s budget crossed (22:22:50) the build was in manifest_snapshot, not stalled. Per journal line 145 that phase ran 22:22:27.829Z -> 22:29:20.409Z, duration_ms 409414.6 (~409s), source_count 1008. The slow phase is genuine friction, not a deadlock; then source_snapshot took another 111.6s (line 148/149) and the worker 267.4s.

CONCLUSION
- Acceptance for this issue record is met (one issue + one wake, complete fields). The wait is a confirmed recurring systemic budget-mismatch symptom, already owned by issue-136d4553ff92; no duplicate fix issue filed. The evidence attribution defect (generation 435 vs actual 436/attempt ad2cd0) is separately owned by issue-136d4553ff92.
- CONFIDENCE: high for the wait/attribution facts (journal lines 137-150 plus the per-attempt summary .dev/build-timings/game-dll-20261121T222152398558Z-ad2cd0.json and build/ready.json generation 436).

## Scheduled independent review

### 2026-11-29T01:27:06.896Z — daily-review-20261129

A bounded independent review was queued as wake wake-e4835f3412c6 after 966 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (confirmed-recurring-threshold-noise-attribution-still-stale)

### 2026-11-29T01:30:22.412Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Reviewer: issue-review-sweeper
Bounded independent review 2026-11-29T01:2xZ by issue-review-sweeper (wake-e4835f3412c6). Read-only: no source edited, no build/test requested by this reviewer, no fix or close claimed. This appends; all prior text is preserved.

OBSERVED FACTS
- This occurrence's acceptance is still met: the recorded wait produced exactly one build-friction issue plus one reviewer wake with complete fields (readiness ready=true, missing=[]). Nothing here reopens that.
- Current code still uses a flat wall budget: devscripts/dev-loop.py:114-115 WAIT_ISSUE_SECONDS defaults to 60; the game-dll-build branch at devscripts/dev-loop.py:3904-3920 fires when elapsed >= 60 and records `build_id: self.latest_build` (the last EXE artifact) and `generation: self.game_build_generation` (the previously published generation), not the in-flight attempt id or its target generation. The attribution defect noted in the 2026-11-21 review persists in current code.
- The recurring family is still being created today. logs/2026-11-29/20261129_005539/dev-loop/events.jsonl:
  * 01:03:11.231Z wait_id game-dll-build:2026-11-29T01:01:59.261Z, elapsed 60.895s, created issue-e5cb03c8820a; evidence build_id 2026-11-29T00:39:01.809092Z (an EXE artifact), generation null, in-flight attempt 6d97f3.
  * 01:16:57.963Z wait_id game-dll-build:2026-11-29T01:15:53.369Z, elapsed 61.128s, created issue-a1d83ebf2d8e; recorded generation 858 while the in-flight attempt 527bdf actually published generation 859.
  Two near-duplicate sibling issues in ~14 minutes, each spawning a reviewer wake.
- Builds bracket the 60s threshold rather than hang. .dev/build-timings/game-dll-20261129T011553533864Z-527bdf.json: success, gen 859, total 93.484s; only src/map/map-authored-geometry.cpp changed and that TU alone compiled 77.034s; object source-only scan 0.089s, link 1.672s, publish 2.843s; peak host CPU 91.6%, minimum free RAM 2.65GB. .dev/build-timings/game-dll-20261129T012018779799Z-e71ebb.json: success, gen 860, total 60.219s (0.219s under budget; worker 59.157s), only src/debug/jitter-probe.cpp changed, 37.744s compile; this attempt did NOT create a wait issue. Attempt game-dll-20261129T012716924827Z-072576 failed resource_blocked in 36.906s (free RAM ~1024MB, peak CPU 99.6%) and also raised no wait issue.

INFERENCE / UNCERTAINTY
- The family now behaves as threshold noise, not a hung-build signal: whether an issue is filed is decided by a few seconds around 60s (a 93.5s single-TU build fires; a 60.2s build in the same class does not). The dominant current cost is the single changed TU compile (37-77s here), not scan/link/publish.
- Cannot separate gen 859's 77s TU compile from intrinsic TU cost versus host load (91.6% peak CPU, 2.65GB free). No matched idle baseline exists for these attempts.
- Not proven that simply raising/removing the flat budget is safe: a genuine stalled build still needs a detection signal. A stage-progress budget has not yet been measured.

CONTRARY EVIDENCE TO THE EARLIER REVIEW
- The 2026-11-21 review inferred normal whole-game builds take ~267-886s, so a 60s budget "must fire on essentially every build attempt." Current evidence contradicts that: object scan is now sub-second and link ~2s on these warm one-source builds, totals are 60-95s, and gen 860 did not fire. The mismatch is now specific to builds whose changed-TU compile alone exceeds ~60s, not every build.

NEXT DISCRIMINATING CHECK
- From .dev/build-timings, tabulate total_seconds and slowest-compile seconds for the last ~10 successful one-source builds and report the fraction whose changed-TU compile alone is >=60s. Use that to choose between a no-stage-progress budget (fire only when no new build progress event for N seconds) and a stage-aware budget. Smallest safe experiment: instrument a no-progress timer behind a dev-loop flag, run one workday of normal edits, and count issues created while confirming a deliberately long/stalled build still fires. Owner: build-coordinator under issue-136d4553ff92. This review makes no fix claim.

CONFIDENCE: high for journal timing/attribution facts (events above plus the two per-attempt JSON summaries); medium for the threshold-noise-vs-load attribution.
