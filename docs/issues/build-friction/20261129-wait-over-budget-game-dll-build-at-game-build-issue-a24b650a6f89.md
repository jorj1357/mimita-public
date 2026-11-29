# issue-a24b650a6f89: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (changes_requested)

### 2026-11-29T04:04:30.660Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Independent bounded review by build-wait-reviewer (work-915b1e80085a / wake-348079e812d7), 2026-11-29T04:0xZ.
Read-only: no source edit, no build/test requested by this agent, no fix/close/proof claim. Prior issue text preserved.

WAIT UNDER REVIEW
- wait_id: game-dll-build:2026-11-29T03:21:00.611Z, stage game_build, elapsed 60.438s, budget 60.0s.
- Dev-loop journal: logs/2026-11-29/20261129_005539/dev-loop/events.jsonl:508 = dev-loop.wait.reviewer-wake (issue-a24b650a6f89), :509 = dev-loop.wait.over_budget (created=true) for this wait_id.

OBSERVED FACTS
1. The wait is real and traces to attempt game-dll-20261129T032100668848Z-e46d9d / generation 873: started 03:21:00.668Z, completed 03:24:09.342Z, total 188.672s, compile 148.328s, 8 TUs compiled, jobs=1, queue_wait_max 125.813s, queue_wait_mean 41.473s. Slowest TUs: src/mapeditor/map-editor.cpp 44.474s, src/entities/animation-procedural.cpp 25.654s, src/entities/player-animation.cpp 25.204s, src/terminal/weapon-commands.cpp 20.693s, src/entities/player.cpp 16.491s. Resource: peak host CPU 99.6%, mean 71.2%, minimum free memory 458.2 MB. The build SUCCEEDED, so this is budget/dispatch friction, not a stalled build. Source: .dev/build-timings/game-dll-20261129T032100668848Z-e46d9d.json and .resource.json.
   Postmortem classified the attempt "over-5x" against a derived 23.0s budget (overrun 165.672s) with why_missing=true; the per-TU queue wait (max 125.8s) and 99.6% host CPU show CPU contention dominated, not a single slow TU.
2. Evidence defect A (build identity): issue.evidence.build_id = 2026-11-29T00:39:01.809092Z, a last-successful build from ~2h42m earlier, NOT e46d9d (03:21:00Z). Defect B (generation): issue.evidence.generation = 872, but the over-budget attempt completed as generation 873. Cause is unchanged from issue-a1d83ebf2d8e: dev-loop.py:3904-3919 writes self.latest_build and self.game_build_generation, and both are updated only after a build completes (dev-loop.py:3277), so during a wait they name the previous build. related_build/related_run are also empty.
3. Exactly-once queue: one wake request exists for this issue (wake-348079e812d7.json, status launched, attempts=2) and exactly one wake.queued row (.dev/agent-wake/events.jsonl:4558, 03:22:02.341Z). The one-launch target did NOT hold: codex claimed/launched 03:22:03.879/03:22:03.921Z (pid 7560), wake.retry to opencode at 03:37:00.282Z, opencode claimed/launched 04:01:01.318/04:01:01.365Z (pid 33776). Queue-to-effective-launch = 2339.0s (~39m); two wake.launched rows for one wait_id.
4. Wake-record misattribution: journal line 508 is stamped wait_id game-dll-build:2026-11-29T03:21:00.611Z / issue-a24b650a6f89 but its launch_result embeds wake-53134fbc17e8 (issue-0c01785d23c6, the prior wait), not wake-348079e812d7. Cause: build_friction.py:244-246 runs `agent-wake.py run --once` and returns that drain's stdout tail, which drained the older pending wake.
5. The reason field is truncated JSON (starts mid-key: `\":\"TOTAL\",\"raw\":\"TOTAL ... 7.09 ... 453M\"...`), so the wait's human-readable reason is not readable; same intermittent reason/evidence-quality defect tracked by issue-6e08d89b55e3.

INFERENCE (not observed)
- The 60s WAIT_ISSUE_SECONDS is below routine compile time for this 8-TU/148s delta (and earlier TUs up to 305s), so nearly every heavy-TU build pages a reviewer. The dominant cost here is build contention (jobs=1, queue_wait_max 125.8s, 458 MB free RAM), not a defect in the wait mechanism.
- Recurrence is a flood, not a single wait: multiple sibling "Wait over budget: game-dll-build at game_build" issues already exist for waits at 02:38:10, 02:57:10, and later. A new issue per wait_id is by design (build_friction.py:143-169), so recurrence keeps adding threads instead of appending occurrences.

ACCEPTANCE STATUS
- "carries wait_id, stage, reason, elapsed, build/run IDs, and evidence": wait_id/stage/elapsed/evidence present; reason present but unreadable (truncated JSON); build_id WRONG (stale last-success), generation off by one (872 vs 873), related_build/related_run empty. Not met.
- "a reviewer wake is queued exactly once for this wait occurrence": queue side met (one request, one wake.queued); one-launch side not met (two wake.launched rows, ~39m latency). Misattributed launch_result. Partially met.
- Duplicate-issue avoidance: not met at policy level (one new issue per wait_id; many sibling wait issues).

NEXT DISCRIMINATING CHECK
- Since Defects A/B reproduced on this occurrence (see issue-a1d83ebf2d8e prediction), they are now confirmed, not merely suspected: assert on the next over-budget game-dll-build wait that issue.evidence.build_id equals that attempt's build_attempt_id from .dev/build-timings and generation equals the completed generation. Then count issues created per (kind,stage) in one hour before/after a dedupe change; target <=1 open recurring issue per (kind,stage).

PROPOSED MINIMAL FIX (NOT APPLIED; shared-authority behavior change, needs owner/human)
- In dev-loop.check_wait_budget, record the in-progress attempt identity (build_attempt_id / requested revision) and set build_id/generation from that attempt, not latest_build/game_build_generation.
- In build_friction.record_wait_incident, if an open issue already exists for (kind, stage), call issue_occurrence instead of issue_add.
- In build_friction.wake_reviewer, do not synchronously run `run --once` and return its tail; dispatch detached/persistent and record the specific wake's own launch result.
- Scale WAIT_ISSUE_SECONDS with the build note's expected_seconds (or raise it above routine heavy-TU compile times) so near-threshold noise does not page a reviewer.

CROSS-LINKS
- issue-a1d83ebf2d8e (same Defects A/B; this occurrence confirms the predicted identity defect).
- issue-84c584957e65 (late reviewer-wake dispatch / codex-primary fallback).
- issue-6e08d89b55e3 (wait-issue reason/evidence quality).
- issue-136d4553ff92 (measured DLL build speed).
