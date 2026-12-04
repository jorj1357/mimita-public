# issue-a59a0058df76: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (not-wedged-policy-miscalibrated)

### 2026-11-22T03:54:34.166Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Review of wait game-dll-build:2026-11-22T03:22:47.155Z (elapsed 60.412s, budget 60.0s).

VERDICT: not-wedged / policy miscalibrated. The build was actively progressing the entire time; the trip is a healthy game-DLL build exceeding a flat 60s budget, not a stalled wait. Same root cause already recorded on sibling issue-6bcfb6252dfa; this entry adds this occurrence's exact evidence rather than a new issue.

EVIDENCE (run 20261122_011031, logs/2026-11-22/20261122_011031/dev-loop/events.jsonl):
- 03:23:50.898 dev-loop.wait.over_budget recorded; elapsed 60.412s >= 60.0s; wait_id game-dll-build:2026-11-22T03:22:47.155Z; request_ids auto-6 + 2026-11-22T03:21:19.164Z-45d0a631.
- Started_utc 03:22:47.155Z equals the instant the PRIOR attempt game-dll-20261122T031729161388Z-2185e7 failed (read-only lastHeardAge/snapshotAge compile error); the new attempt game-dll-20261122T032247328342Z-79f775 began at 03:22:47.328Z. So the clock here is just this build's elapsed time.
- Attempt 79f775 phase durations (.dev/build-timings/game-dll-20261122T032247328342Z-79f775.json): changed_source_preflight 74.96s, compile 110.79s, link 126.98s, publish 9.68s, object_cache_scan 6.58s; total 360.40s. The wait fired at 60s inside the 74.96s preflight, with compile and link still ahead of it.
- Outcome: success. Generation 446 published 03:28:47.747Z (dev-loop.game-generation.ready logged 03:45:09 for the later 447; 446 ready.json shows status=ready).

CAUSE OF THE RECURRING FRICTION: dev-loop.py WAIT_ISSUE_SECONDS = 60 (dev-loop.py:109-110) is applied to game-dll-build at dev-loop.py:3520-3536. Measured whole-game DLL builds are 317-626s with single stages over 60s, so every healthy build emits an identical build-friction issue and reviewer wake. This is one of ~40 such open issues. Spec change-to-evidence-latency.md:122-127 mandates exactly this behavior; agent-build-queue.md:314 still lists the default wait budget as an open question.

MINOR EVIDENCE ACCURACY ISSUE: the recorded evidence has generation=444 but the actual wait was produced by attempt 79f775 (generation 446). self.game_build_generation lags the active attempt because it retains the previous failed attempt's generation at trip time; source_generation=6 is correct for the request.

RECOMMENDATION (human approval needed; no source edited here): give game-dll-build its own budget derived from measured p95, or gate issue creation on absence of forward progress (no new stage/file event within N seconds) instead of flat elapsed. Natural owner: issue-136d4553ff92 (account for every DLL build stage). No files claimed.

## Context

### 2026-11-22T04:03:58.680Z — build-wait-reviewer

related_build: game-dll-20261122T032247328342Z-79f775

## Scheduled independent review

### 2026-12-04T00:42:09.714Z — survive-disasters-intake

A bounded independent review was queued as wake wake-691f3c33aaaa after 1255 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-04T01:32:03.227Z — rl-arena-visual

A bounded independent review was queued as wake wake-f023b7c08a7f after 1258 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-04T02:06:46.777Z — rl-freeplay-1to1

A bounded independent review was queued as wake wake-6ddf42143abb after 1260 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (false-negative-observed: daemon crashed reading progress.json; no wait recorded for 169s build)

### 2026-12-04T02:13:09.478Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent review — issue-review-sweeper, wake-6ddf42143abb, 2026-12-04T02:12Z. Read-only: no source/config edited, no build or test run started, no fix or closure claimed, no proof/exemption recorded.

IDENTITY / READINESS (observed)
- `issue readiness issue-a59a0058df76` -> ready=true, score 10/10, missing=[], state=in_review, tasks=0.
- No task-proof rows (tasks=0). Proof expectation for this issue is journal evidence (dev-loop wait event + issue record + reviewer wake), not a behavior runtime proof. None claimed here.
- Linked artifact: related_build game-dll-20261122T032247328342Z-79f775 (generation 446). Prior review id 107 (build-wait-reviewer, 2026-11-22T03:54:34Z, verdict not-wedged-policy-miscalibrated) is consistent with current code; I do not re-litigate it.

OBSERVED FACTS
1. Root-cause code unchanged on disk: devscripts/dev-loop.py:114-115 WAIT_ISSUE_SECONDS = max(10, env MIMITA_WAIT_ISSUE_SECONDS or 60). The game-DLL arm (dev-loop.py:3907-3919) fires on wall-clock age of game_build_started_utc alone, with no progress/stall test, and dedupes only by exact wait_id.
2. Latest sibling recurrence matches the same signature: run 20261203_230348 dev-loop/events.jsonl at 2026-12-03T23:48:12.620Z recorded dev-loop.wait.over_budget, wait_id game-dll-build:2026-12-03T23:46:58.546Z, elapsed 60.339s vs budget 60.0s, build 4ad877, generation 1014, request build-request-34d3a055e26c -> new sibling issue-d4bc87080fa2; dev-loop.wait.reviewer-wake queued:true (adapter codex). Build 4ad877 then succeeded in 162.4s. So the acceptance shape (wait_id/stage/reason/elapsed/build/run + one wake) is demonstrably met for that occurrence.
3. NEW contrary evidence — a false NEGATIVE: the most recent whole-game build, attempt game-dll-20261204T010118237985Z-abad56 (generation 1015, run 20261204_004708, total 169.4s, compile 149.0s), produced ZERO dev-loop.wait.over_budget events even though it ran far past 60s. Cause seen in the watcher's captured stderr on exit: PermissionError [Errno 13] Permission denied on 'C:\\mimita-v9\\build\\game\\progress.json' at devscripts/dev-loop.py:6154 run -> print_status -> _render_status -> _status_lines -> read_json(ROOT/'build'/'game'/'progress.json'). dev-loop.watcher.daemon-exited records pid 20020 exit_code 1, classification "nonzero process exit; cause unknown", observed 2026-12-04T01:04:10.029Z, after the build worker finished (game-generation.ready gen 1015 at 01:04:07Z).
4. The read is unguarded: _status_lines (dev-loop.py:6047) calls read_json -> dev_loop/state.py:57-58 -> jsonc.load (jsonc.py:51) plain open(), no try/except. A concurrent progress.json replace by the build worker raises PermissionError on Windows and kills the main loop. check_wait_budget runs before print_status in the same iteration (dev-loop.py:6143 then :6154); since no wait event exists, the main loop must have exited before its first >=60s iteration (about 01:02:18Z), or the wait would have fired.

INFERENCE / UNCERTAINTY
- High confidence: abad56 exceeded 60s with no wait issue/wake (documented false negative), and daemon pid 20020 exited 1 on a progress.json read PermissionError in the status path.
- Moderate/uncertain: the exact crash instant is not journaled; the "<60s" bound is inferred from event ordering, not a timestamp. An env raise of MIMITA_WAIT_ISSUE_SECONDS for that run is not fully excluded (we cannot read pid 20020's environment after exit), but no repo code changed the default.
- The duplicate direction (2) and the false-negative direction (3) are the same design coupling: wait detection lives in a render loop that both over-reports healthy long builds and can die during them.

CONTRARY EVIDENCE / LIMITS
- Sibling issue-d4bc87080fa2 is duplicate-by-signature (same kind/stage/flat budget); its existence is not a new root cause.
- I did not reproduce the race deliberately and did not inspect pid 20020's environment.

NEXT DISCRIMINATING CHECK (owner: dev-loop wait/status path, natural umbrella issue-136d4553ff92)
1. Guard the status read: treat a locked/missing build/game/progress.json as {} around read_json in _status_lines (or move wait checking off the render loop). Then run one build that replaces progress.json concurrently and confirm no daemon exit_code=1.
2. For a >60s build, confirm exactly one dev-loop.wait.over_budget + one dev-loop.wait.reviewer-wake with wait.build_id/generation matching the in-flight attempt (also closes the old self.game_build_generation lag noted in review 107).
3. Treat budget policy (measured p95 per kind/stage, or progress/stall gating) as a separate fix for the false-positive direction; it does not fix the false-negative crash path.

This entry is review evidence only; no files claimed, no closure, no proof claim.
