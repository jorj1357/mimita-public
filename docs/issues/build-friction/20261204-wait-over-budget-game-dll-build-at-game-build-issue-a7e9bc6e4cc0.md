# issue-a7e9bc6e4cc0: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (reviewed-wait-correct-record-defects-tracked)

### 2026-12-04T18:30:21.386Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake-6e6721fd2197). Verdict: the 60s wait alert is CORRECT and fired exactly once; the issue record is usable but inherits the known truncated-reason and stale-identity defects tracked in issue-6e08d89b55e3. No wait-policy defect found.

Verified for this exact occurrence (wait_id game-dll-build:2026-12-04T17:15:09.375Z, journal logs/2026-12-04/20261204_143456/dev-loop/events.jsonl):
- Exactly one dev-loop.wait.over_budget and one dev-loop.wait.reviewer-wake for this wait_id (2 lines mention it total; adapter=codex, wake-6e6721fd2197, issue=issue-a7e9bc6e4cc0). Acceptance reviewer-wake-queued-exactly-once = PASS.
- The waited-on attempt game-dll-20261204T171509408454Z-8065d3 genuinely ran 421.125s and FAILED at compile: success=false, failed_phase=compile, phase_durations_ms.compile=406921, worker_error=compile failed 1 file(s) in 406.921s (.dev/build-timings/game-dll-20261204T171509408454Z-8065d3.json).
- First wrong step: src/luau/luau-commands.cpp:10 registerCommand brace-init overload mismatch (worker_errors), from the in-flight Luau work. 429 TUs compiled, queue_wait_max=398.469s, skipped=0 (cold cache).
- Resource pressure (resource.json): minimum available memory 287,297,536 B = 274 MB; mean host CPU 74.97 percent, peak 100 percent; 376 samples at 1s. The build was slow because it was a cold, memory-starved full compile that also failed, not because the wait threshold was spurious.
- The next wait in the same session (17:30:50, attempt game-dll-20261204T173050798662Z-31ca4c) also ran 388.7s and succeeded as generation 1030, so this was not a wedged loop.

Divergences in this issue record (diagnostic, not the trigger):
1. evidence.reason is a raw truncated JSON tail: 9906.0,build_attempt_id:game-dll-20261204T171509408454Z-8065d3,...,record_overhead_ms:17.655}. It is the last 240 chars of a [GAME_FILE] worker line assigned to game_build_detail (dev-loop.py:3130 detail=line.rstrip()[-240:], assigned :3160) and copied into reason (dev-loop.py:3915). Existing tracker: issue-6e08d89b55e3.
2. Stale identity: evidence.build_id=2026-12-03T23:03:43.407242Z (self.latest_build / latest_successful_build_id) and evidence.generation=null, while the in-flight attempt was game-dll-20261204T171509408454Z-8065d3, generation 1026, source_generation 0. The in-flight attempt id survives only inside the truncated reason; there is no run_id field. Root: dev-loop.py:3919-3921 records self.latest_build/self.game_build_generation, updated only on completion.
3. Minor: the reason fragment encodes generation 1029 while the attempt summary reports generation 1026, so the fragment is not a reliable identity source.

Action: appended this occurrence to issue-6e08d89b55e3 (no duplicate issue filed). No code fix claimed here. Smallest next check for that tracker: set game_build_detail/detail from the parsed [GAME_STAGE]/[GAME_BUILD] summary or an explicit attempt record (build_attempt_id, generation, source_generation) instead of the raw last-240-char line, and carry the in-flight attempt id/generation into the wait dict. Unknown: whether 1029-vs-1026 is a worker/summary reporting mismatch or stale snapshot reuse; owner should confirm under issue-6e08d89b55e3.
