# issue-9d80bd1b1c75: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-with-open-defects)

### 2026-11-29T04:13:14.385Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer build-wait-reviewer (wake-a432d92d830d), read-only: no source edit, build, close, or self-approved runtime proof.

OBSERVED FACTS (direct)
1. Wait: logs/2026-11-29/20261129_005539/dev-loop/events.jsonl:701 dev-loop.wait.over_budget at 2026-11-29T04:01:01.684Z for wait_id game-dll-build:2026-11-29T03:59:49.867Z: kind=game-dll-build, stage=game_build, elapsed=62.128s, budget=60.0s, started_utc=03:59:49.867Z, request_ids[0]=2026-11-29T03:59:49.551Z-e8123aa9:mode3:game, source_generation=118, created=true.
2. Exactly one reviewer wake for this occurrence: line 700 dev-loop.wait.reviewer-wake (same wait_id -> issue-9d80bd1b1c75); .dev/agent-wake/events.jsonl shows wake.queued once at 04:00:53.287Z (wake-a432d92d830d). The "queued exactly once" acceptance is met.
3. The wait was genuine, not a hang: attempt game-dll-20261129T035949996954Z-aa954b ran 167.859s and ended status=failed at 04:02:37.444Z on src/combat/weapon-pose.cpp:171 "error: 'Warn' is not a member of 'StructuredLevel'" (journal lines 714 error, 715 result, 716 failed; .dev/build-timings/game-dll-20261129T035949996954Z-aa954b.json total_seconds=167.859, compile worker 155.0s, 17 compiled / 554 skipped).
4. The 62s crossing is compile time + contention, not a stalled stage: peak host CPU 99.8%, mean 81.25%, min free memory 744.2 MB (…aa954b.resource.json); per-TU queue wait rose 0 -> 130.109s while worker jobs=2 on a 17-TU rebuild set invalidated by src/npc/npc-navigator.h plus the one changed source src/vehicles/vehicle-system.cpp.
5. Budget mismatch: the build note b14e07b34f60 declared expected_seconds=120.0, but the wait budget is the flat 60.0s (dev-loop.py:114 WAIT_ISSUE_SECONDS default 60). An as-expected build of this size therefore always trips the issue. Parent issue-9a4503f6ed68 already tracks the flat-budget concern; this occurrence is consistent evidence for it.

DEFECTS (existing owners; no duplicate wait issue filed)
A. Malformed reason (tracked issue-6e08d89b55e3): evidence.reason is a mid-JSON tail "57328.0,\"build_attempt_id\":\"game-dll-20261129T035949996954Z-aa954b\",…,\"record_overhead_ms\":10.59". It is the trailing 240 chars of the game-build.file event for src/combat/melee-client.cpp (line 697, elapsed_ms=57328.0), from dev-loop.py:3129-3164 _record_game_build_output (detail=line.rstrip()[-240:]) then used as reason at dev-loop.py:3912. Occurrence appended to issue-6e08d89b55e3.
B. Wrong build_id for game-dll waits: check_wait_budget stores build_id=self.latest_build (an EXE artifact id, here 2026-11-29T00:39:01.809092Z) at dev-loop.py:3916, not the DLL attempt aa954b. The real DLL attempt id survives only inside the malformed reason, so "carries build/run IDs" is met incidentally; fixing (A) without adding build_attempt_id would drop it. Same edit.
C. Wake dispatch latency (tracked issue-84c584957e65): wake.queued 04:00:53.287Z -> codex claimed/launched 04:01:01.587/654Z -> codex failed model_not_found (gpt-6-luna) -> wake.retry to opencode 04:05:05.801Z -> opencode launched 04:05:07.526Z. Queued-to-usable ~4m14s with an ~4m04s codex->opencode recovery. Occurrence appended to issue-84c584957e65.

SOURCE NOTE (not build proof): src/combat/weapon-pose.cpp now uses StructuredLevel::Important in the working tree (git diff), but this reviewer ran no build, so the next build passing is unproven.

ACCEPTANCE CHECK: wait_id/stage/elapsed/evidence/request_ids present and one wake queued once; reason unreadable and build_id mislabeled, so not fully met.

NEXT DISCRIMINATING CHECKS: (1) fix A+B and verify a new game-dll wait carries a readable reason and the correct build_attempt_id; (2) weapon-pose owner confirms the next build compiles; (3) wake owner bounds queued->launched to <=5 min per issue-84c584957e65.

Conclusion: confirmed real over-budget wait. Direct evidence points at compile contention plus an unrelated weapon-pose compile error, not a stalled stage. Leave open under issue-6e08d89b55e3 (reason/build-id evidence) and issue-84c584957e65 (wake latency); no duplicate wait issue.
