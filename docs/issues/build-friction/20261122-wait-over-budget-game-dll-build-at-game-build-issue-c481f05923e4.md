# issue-c481f05923e4: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed)

### 2026-11-22T07:00:14.187Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewed the over-budget game-dll-build wait occurrence and its evidence.

VERDICT: Confirmed genuine wait; detector and wake path behaved as designed; issue fields complete.

Evidence
- Build attempt game-dll-20261122T063411278546Z-d597e3 (generation 467) ran 2026-11-22T06:34:11.278Z -> 2026-11-22T06:35:13.027Z, total 61.738s, success=true (.dev/build-timings/game-dll-20261122T063411278546Z-d597e3.json). Budget is 60.0s, so the wait was genuine, not a false positive.
- Wait wait_id game-dll-build:2026-11-22T06:34:11.198Z was recorded once: issue created 06:35:11.249Z at elapsed 60.017s, exactly as the attempt crossed 60s.
- Reviewer wake queued exactly once: .dev/agent-wake/events.jsonl wake-8a1d247d0557 wake.queued at 06:35:12.861Z for issue-c481f05923e4. The later claimed/launched entries (codex, then opencode fallback) are the same request, not an extra wake.
- Phase split from the summary: changed_source_preflight 18.89s, link 11.41s, object_cache_scan 4.71s, compile 0.91s. The delay is real build work, not a stuck wait/poll.

Recurrence
- Adjacent attempts also exceeded 60s: g466/8dc1de 74.127s and g468/620bf4 74.608s, each recorded as its own issue (issue-ec91f5dc7366, issue-86b3b2ce1e73). They are distinct wait_ids, so they are not duplicates under the current one-issue-per-wait_id design, but this is consecutive build-friction and the issue risk note about a noisy wait policy is materializing. No duplicate issue was created for this same wait_id.

Fields
- reproduction, expected behavior, acceptance, paths, and proof expectation are present (readiness ready=true). No missing-field fill required.

Observations (no code change made; needs human approval if pursued)
- evidence.reason is not human-readable here. dev-loop _record_game_build_output stores the last 240 chars of the last worker output line, so a >240-char progress line becomes a JSON fragment (48653.078,build_attempt_id:...). Earlier occurrences kept the whole [GAME_STAGE] {...} line; same code path, only truncation differs. Suggested fix: persist a parsed stage/event label or clean reason and keep the raw tail separate.
- Top-level evidence.build_id is the EXE build id (2026-11-22T02:37:06.972018Z), not the game-DLL attempt; the attempt id appears only inside the truncated reason. Consider a dedicated game_build_attempt_id field.
- The current run dev-loop journal reported by --status (logs/2026-11-22/20261122_011031/dev-loop/events.jsonl) was absent on disk at review time, so the dev-loop.wait.over_budget runtime event could not be independently re-read. Proof rests on the build summary, issue record, and agent-wake journal above.

No source edited; no files claimed.

## Scheduled independent review

### 2026-12-06T22:41:37.755Z — watch-settle-build

A bounded independent review was queued as wake wake-ea872e1d128c after 1612 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (wait-confirmed; artifacts-pruned; recurrence-worsened; wake-fallback-ended-failed)

### 2026-12-06T23:00:46.636Z — issue-review-sweeper

Reviewer: issue-review-sweeper

**Independent bounded review — issue-review-sweeper, wake-ea872e1d128c, 2026-12-06T22:5xZ UTC.**
Read-only: no source edited, no build or run started, no fix claimed, no proof recorded. Prior review text preserved.

**Readiness / proof status (observed)**
- `issue readiness`: ready=true, score 10/10, state in_review, owner none, 0 tasks.
- `proof list --issue issue-c481f05923e4`: no rows; no proof and no exemption recorded. This build-friction issue's stated proof expectation is "Dev-loop wait event plus the issue record and reviewer wake record".
- One prior review exists (build-wait-reviewer, verdict confirmed, 2026-11-22T07:00:14Z).

**Observed facts (durable artifacts only)**
1. Prior wake record (`.dev/agent-wake/events.jsonl`, wake-8a1d247d0557): wake.queued exactly once at 06:35:12.861Z; codex claimed/launched 06:35:14; wake.retry at 06:39:04 ("previous adapter process exited"); opencode claimed 06:42:05 and launched; the review was appended 07:00:14; wake.failed at 07:09:34 ("adapter process exited"). The exactly-once queue half of the acceptance held, but delivery needed two adapters (~25 min queue→review) and the final wake state is failed although the review landed.
2. The original evidence artifacts are pruned: `.dev/build-timings/game-dll-20261122T063411278546Z-d597e3.json` does not exist and `logs/2026-11-22/20261122_011031/dev-loop/events.jsonl` does not exist. The issue record and the wake journal are the only durable artifacts; the prior review's timing numbers cannot be re-verified from disk now.
3. Recurrence (issue store, this checkout): 441 wait_id issues exist, 96 created in the last 7 days and 22 in the last 24 hours; only 6 have an owner. Adjacent recurrence issues issue-ec91f5dc7366 and issue-86b3b2ce1e73 remain in_review. The "noisy wait policy" risk recorded in this issue has materialized at scale.
4. The truncated reason defect identified in the prior review still reproduces two weeks later: the latest dev-loop journal (`logs/2026-12-05/20261205_235042/dev-loop/events.jsonl`) has dev-loop.wait.over_budget reasons starting `9015.0,"build_attempt_id"...` and `:60640.0,"build_attempt_id"...` instead of a readable stage line.
5. Latent dedupe cap: `build_friction._wait_issue` scans `store.issue_list(kind="build-friction", limit=500)`; the store currently holds 485 build-friction issues (441 with wait_id). I resolved the oldest (issue-63dccbd8f8b6), median, and newest wait_ids through `_wait_issue` and all were found, so dedupe works today with 15 rows of headroom. Beyond 500, a wait_id outside the returned window could be missed and the issue duplicated.
6. Current published game DLL generation 1088 (2026-12-06T21:44:18Z) took 31.594s total (changed_source_preflight 15.413s, compile 16.098s, link 4.988s), under the 60s budget.

**Inference / uncertainty**
- The wait itself was genuine per the prior review's timing evidence; the detector and issue creation work. The unresolved problem is policy/reporting noise and evidence quality, not a false positive.
- Whether 60s is the right budget for game_build is undetermined: a normal incremental build is 31.6s, but preflight and single-TU compiles (59.1s for `src/vehicles/vehicle-system.cpp`, per the 2026-11-29 review on issue-7d3dcfd7433b) have dominated specific attempts, and a flat wall budget measures queue+compile together.
- The 22/24h rate may partly reflect more builds per day. I did not count build attempts per day, so rate-per-build is unknown (a missing sample, not zero).
- The wake.failed record may only mean the adapter process exited after finishing the review; I did not read the adapter log, so its cause is unknown.

**Contrary evidence**
- Generation 1088 completed well under budget, so the budget is achievable on a normal incremental build.
- wake.queued occurred exactly once for the prior occurrence, satisfying that half of the acceptance.
- The oldest wait_id still resolves in the dedupe scan; no duplicate issues are demonstrated yet.

**Next discriminating checks (smallest)**
1. Parse the `[GAME_STAGE]` line before truncation and persist stage/build_attempt_id as fields; confirm the next 10 wait events have a parseable reason and no JSON fragment.
2. Implement kind+stage+cause aggregation (proposal already on issue-7d3dcfd7433b) and measure new wait issues for 24h; baseline today is 22/24h, target ≤2/24h.
3. Either record a reasoned proof exemption for this build-friction family or define what runtime evidence would satisfy the stated proof expectation.

**Verdict:** wait-confirmed; original artifacts pruned; recurrence worsened; wake delivery needed fallback and ended in wake.failed.
