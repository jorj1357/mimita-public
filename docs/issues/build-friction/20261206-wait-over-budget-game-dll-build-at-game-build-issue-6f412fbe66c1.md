# issue-6f412fbe66c1: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-occurrence; wait record and single wake correct; flat 60s budget is miscalibrated for game-dll builds (not a stall); no fix claimed)

### 2026-12-06T20:31:04.809Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Independent bounded review by build-wait-reviewer (wake-e9056d9d9cc3), read-only: no source edited, no build or run started, no fix claimed, no proof recorded.

VERIFIED OCCURRENCE (direct evidence)
- Issue evidence carries wait_id game-dll-build:2026-12-06T19:50:44.884Z, kind game-dll-build, stage game_build, elapsed 60.248s vs budget 60.0s, source_generation 6, request build-request-019b95d41d2f, build_attempt_id game-dll-20261206T195045197076Z-f37bb2, build_id 2026-12-06T19:03:00.569282Z.
- Run journal logs/2026-12-06/20261206_190303/dev-loop/events.jsonl has exactly one dev-loop.wait.over_budget and one dev-loop.wait.reviewer-wake for this wait_id, both at 2026-12-06T19:52:15.521Z, issue issue-6f412fbe66c1, created true, wake queued true (adapter codex). .dev/agent-wake/events.jsonl has one wake wake-e9056d9d9cc3: launched codex 19:52:15.488Z, retry to opencode 19:56:54.439Z, claimed/launched opencode 20:03:58Z. The acceptance half "wait identity fields + exactly one reviewer wake" holds for this occurrence.
- Waited-on attempt game-dll-20261206T195045197076Z-f37bb2: started 19:50:45.197Z, completed 19:52:53.092Z, total 127.895s, success false, failed_phase compile, postmortem failure_class compile-failed. Its worker output contains src/network/server-gamemode.cpp:4834:45: error: 'struct MimitaGamemode::PayloadRuntime' has no member named 'checkpointReached'. The build was actively progressing when the wait fired (recorded reason carries progress_write_ms 7.551 and record_overhead_ms 8.683) and ran about 68s past the wait.

INFERENCE / UNCERTAINTY (not proven causation)
- This is not a stall or a wedged loop. The attempt was compiling and ended in a real compile error. The wait is an artifact of the flat 60s WAIT_ISSUE_SECONDS (devscripts/dev-loop.py:116-117) applied to whole-game DLL builds. Current timing corpus .dev/build-timings/game-dll-*.json (n=543 attempts with total_seconds>0): p50 45.3s, p75 150.3s, p90 419.1s, p95 700.6s; 229/543 (42.2%) exceed 60s. So a large share of routine builds can mint one issue plus one reviewer wake.
- Recurrence is heavy: 391 issues titled "Wait over budget: game-dll-build at game_build" exist (357 in_review, 33 new, 1 assigned), 14 created on 2026-12-06 alone. Siblings from this run include issue-a24cf9480cbe (wait 19:30:56), issue-bc702cf64511 (19:55:32), issue-7f7b7d9d04b7 (20:09:55).
- The recorded reason is a truncated fragment of raw progress JSON ("28487.45,\"build_attempt_id\":...") rather than a readable stage summary. Prior reviews (issue-bccd816a3abd, issue-467dc2860040) already traced this to dev-loop.py _record_game_build_output/check_wait_budget copying game_build_detail, and to build_id carrying the EXE artifact identity instead of the DLL attempt.
- The server-gamemode.cpp compile error is a source-owner question (cross-agent signals 4678-4680 were sent to npc-elite-fcs-3, payload-cart-transform-evidence, server-tick); it is not the wait-policy defect.

NEXT DISCRIMINATING CHECK
- Owner for budget calibration: build-coordinator via issue-136d4553ff92 (build-time observability). Smallest check: make the game-dll wait measure time since the last progress heartbeat (or use a per-kind budget at or above p90), then confirm one 5+ minute build produces no wait issue while a simulated 60s no-progress stall still does. This occurrence adds one data point for that decision; no new ask beyond the existing proposal.
