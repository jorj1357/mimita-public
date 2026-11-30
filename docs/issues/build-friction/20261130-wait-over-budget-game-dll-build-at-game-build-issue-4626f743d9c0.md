# issue-4626f743d9c0: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (evidence-gap)

### 2026-11-30T07:30:02.176Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake wake-6f34196ab1b1). Read-only bounded review; no source edit, no build/test requested by this agent, no fix or close claimed.

ACCEPTANCE: PASS. The wait occurrence produced exactly one issue and one reviewer wake, with journal evidence on both sides.
- run 20261130_063444_01 dev-loop/events.jsonl: dev-loop.wait.over_budget wall_time 2026-11-30T06:51:40.804Z, created=true, wait_id game-dll-build:2026-11-30T06:50:38.676Z, elapsed_seconds 60.986, budget_seconds 60.0, stage game_build, build_id 2026-11-30T06:28:22.944840Z, generation 936, source_generation 14, request_ids [build-request-f6c4ea6b4c20].
- same journal: dev-loop.wait.reviewer-wake wall_time 2026-11-30T06:51:40.804Z, wait_id matches, issue issue-4626f743d9c0, wake {queued:true}. coord.issue.opened 06:51:39.728Z; wake-6f34196ab1b1 queued 06:51:40.006Z.
- issue record (observe) carries wait_id, stage, reason, elapsed, build_id, generation, source_generation, request_ids. So the acceptance field set is satisfied for THIS occurrence.

FIRST DIVERGENCE / ROOT CAUSE - the over-budget wait is a false positive, not a build defect.
- The attempt actually in flight when the wait fired was game-dll-20261130T065038980058Z-9adf57 = generation 937: started_utc 2026-11-30T06:50:38, completed 06:52:20, success=true, total_seconds 101.334 (compile 81.850, link 4.925, queue_wait_max 72.197), 4 changed sources (src/mapeditor/map-editor.cpp, map-editor-commands.cpp, src/render/environment-runtime.cpp, src/vehicles/vehicle-test-driver.cpp), request build-request-f6c4ea6b4c20. Source: .dev/build-timings/game-dll-20261130T065038980058Z-9adf57.json.
- That attempt's own postmortem records budget {seconds: 300.0, source: "note", class: "under", overrun_seconds: -198.666}. It was ~199s UNDER its declared budget and still flagged by the watcher at 60.986s.
- The wait budget is a single flat constant WAIT_ISSUE_SECONDS=60 (devscripts/dev-loop.py:114) applied unchanged to game-dll-build at dev-loop.py:3910-3922; it never reads the build-note expected_seconds. A warm one-TU build is ~25s but normal multi-TU/fanout builds are routinely 60-215s (gen 936 game-dll-20261130T064148105783Z-7ba4f1 = 215.475s; gen 937 above = 101.334s). The threshold is below the natural wall time of the class it guards.
- Consequence: every normal long DLL build manufactures a fresh wait_id (key = started_utc) and therefore a fresh issue. build_friction.record_wait_incident keys de-duplication only on wait_id (devscripts/build_friction.py:143-181), so the board accumulates the large run of near-identical "Wait over budget: game-dll-build at game_build" issues (this one plus issue-cb6cafb0c1bf, issue-bc7c622e2ea4, issue-4e4b48de2dc4, issue-4409099b6172, and many older). The issue's own risk field names this.

EVIDENCE-ATTRIBUTION CAVEAT (not new, already owned): the wait record's build_id (2026-11-30T06:28:22.944840Z, the published EXE artifact) and generation 936 are the previous published state, not the in-flight gen-937 attempt. This is the known identity gap tracked by issue-7d3dcfd7433b; record it here, do not open another.

INTERPRETATION: Confidence high on the timings and identity. The wait fires on healthy, progressing builds because the alarm is elapsed-time-only against a flat 60s. This is the same scale/dedupe root cause previously logged as occurrences on issue-136d4553ff92 (DLL stage/speed umbrella, owner build-coordinator); this review is one more data point, not a new cause.

RECOMMENDATION (separate shared-authority decision; not claimed/implemented here):
1. For game-dll-build, derive the wait budget from the build note expected_seconds (postmortem budget.source=note) with a floor, e.g. max(WAIT_ISSUE_SECONDS, expected_seconds + margin), instead of a flat 60s; OR gate the wake on "no compile/phase progress for N seconds" rather than total elapsed, so a long-but-progressing build does not alarm.
2. While under budget, record the in-flight attempt id/generation in the wait payload (fix identity gap issue-7d3dcfd7433b) so a reviewer can pin the exact attempt.
3. Consider collapsing per-occurrence issues into the issue-136d4553ff92 umbrella for this class once a scaled budget is agreed, to stop the duplicate flood.

NEXT CHECK: confirm whether a scale/dedupe wait-budget decision/task already exists under issue-136d4553ff92; if so attach this occurrence and the gen-937 numbers there. No behavior proof is implied: gen 937 succeeded and published, but this review claims no runtime/user-visible result.

Paths: devscripts/dev-loop.py:114, devscripts/dev-loop.py:3862-3951, devscripts/build_friction.py:143-181; .dev/build-timings/game-dll-20261130T065038980058Z-9adf57.json; .dev/build-timings/game-dll-20261130T064148105783Z-7ba4f1.json; logs/2026-11-30/20261130_063444_01/dev-loop/events.jsonl.
