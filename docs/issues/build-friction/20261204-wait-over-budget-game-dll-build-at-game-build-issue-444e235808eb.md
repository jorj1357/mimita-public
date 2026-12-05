# issue-444e235808eb: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed_legitimate_wait)

### 2026-12-04T18:30:05.102Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Independent review (build-wait-reviewer, wake-f0890c6eb444). Read-only; no source edited, no build requested, no fix claimed.

VERDICT: confirmed_legitimate_wait (true-positive elapsed crossing, routine whole-game DLL build; duplicate wait-class — no new issue).

WAIT OCCURRENCE
- wait_id game-dll-build:2026-12-04T17:30:50.756Z, stage game_build, elapsed 61.792s vs budget_seconds=60.0, request build-request-75139a414e2d, source_generation=1.
- In-flight attempt game-dll-20261204T173050798662Z-31ca4c (generation 1030, revision 2005e6dab612ee8d525603b26e546c06452e59a1f45d13021ebeaa11c956d922) SUCCEEDED: total_seconds=388.734, compile=377.64, link=3.359, success=true, compiled=300, skipped=428. Generation 1030 published 2026-12-04T17:37:19Z and was later superseded by generation 1031 (attempt game-dll-20261204T181252248927Z-a2f288, 38.594s).
- The flat 60s budget fired ~61.8s into a build that legitimately ran 388.7s. The attempt's own declared expected_seconds was 900 (postmortem expected_overrun_seconds=-511.266, i.e. class under), so the build was well inside the author estimate when the wait issue was minted.

ACCEPTANCE / REPORTER INVARIANTS (observed from the exact journal)
- Journal C:\mimita-v9\logs\2026-12-04\20261204_143456\dev-loop\events.jsonl: exactly one dev-loop.wait.over_budget (issue issue-444e235808eb, created:true, 17:31:53.726Z) and exactly one dev-loop.wait.reviewer-wake (wake queued:true, adapter codex, 17:31:53.725Z) for wait_id game-dll-build:2026-12-04T17:30:50.756Z.
- So "one issue and one reviewer wake queued exactly once for this wait occurrence" holds for this occurrence (build_friction.record_wait_incident + dev-loop.reported_wait_ids).

KNOWN EVIDENCE DEFECTS (not new; recorded on the umbrella)
- Attribution is stale: evidence.build_id=2026-12-03T23:03:43.407242Z (previous artifact) and evidence.generation=null, while the in-flight attempt was generation 1030. Cause unchanged: dev-loop.py check_wait_budget uses self.latest_build / self.game_build_generation (assigned only on completion). The real attempt id appears only inside the truncated reason fragment. RELEVANT BUILD IDS/run ID clauses are therefore only partly met.
- This is one of hundreds of identical "Wait over budget: game-dll-build at game_build" issues; the flat WAIT_ISSUE_SECONDS=60 (dev-loop.py:114-115) is far below routine whole-game DLL cost, so this is policy noise, not a stall.

RESOURCE SAMPLE
- Matched build timings .dev/build-timings/game-dll-20261204T173050798662Z-31ca4c.json: mean_host_cpu_percent=80.313, peak_host_cpu_percent=100.0, minimum_available_memory=~689-723 MB, queue_wait_mean=183.047s, queue_wait_max=367.437s, jobs=10. Worker capacity was throttled by memory pressure (6->1->3). Direct observation; no matched pre-build baseline exists, so this is not claimed as the sole cause.
- GAP KEY build-resource-sampling:game-dll-20261204T173050798662Z-31ca4c (completed/captured): unavailable matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics. Appended once to issue-136d4553ff92 for the build-stage owner.

LARGEST CAUSE / NEXT STEP
- Compile dominated (377.6s; slowest TU src/network/server-gamemode.cpp 25.757s) under 100% CPU and <1 GB free RAM, with 367s max per-TU queue wait from memory-aware job throttling. The immediate wait-policy defect is the flat 60s budget vs the 900s declared expectation.
- Fix is cross-cutting (per-kind/mode/expected-seconds budget plus kind+stage+cause coalescing) and already proposed many times on issue-9a4503f6ed68; not re-opened or claimed here. This review only records the occurrence and confirms the reporter invariants. Owner of the policy decision remains build-coordinator / wake-proof-wait.
