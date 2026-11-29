# issue-a1d83ebf2d8e: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (changes_requested)

### 2026-11-29T01:33:48.853Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Independent bounded review by build-wait-reviewer (wake-1b451fb40a71 / work-58f2d2100a50), 2026-11-29T01:3xZ.
Read-only: no source edit, no build/test requested by this agent, no fix/close/proof claim. Prior issue text preserved.

WAIT UNDER REVIEW
- wait_id: game-dll-build:2026-11-29T01:15:53.369Z, stage game_build, elapsed 61.128s, budget 60.0s (evidence in issue).
- Journal: logs/2026-11-29/20261129_005539/dev-loop/events.jsonl:126-127 = dev-loop.wait.reviewer-wake + dev-loop.wait.over_budget for this wait_id (issue=issue-a1d83ebf2d8e, created=true). Prior occurrence at :49-50 = issue-e5cb03c8820a (wait game-dll-build:2026-11-29T01:01:59.261Z).

OBSERVED FACTS
1. The wait is real and traceable to a build attempt, but NOT via the issue's own build field. The build being waited on is attempt game-dll-20261129T011553533864Z-527bdf / generation 859: total 93.484s, compile 78.186s, dominated by src/map/map-authored-geometry.cpp 77.034s; peak host CPU 91.6%, minimum free memory 2656 MB (pinned run 20261129_011419, server mode vehicle_freeplay, 1 player, 0 NPC). Source: .dev/build-timings/game-dll-20261129T011553533864Z-527bdf.json and .resource.json.
2. Exactly-once wake holds for this occurrence: .dev/agent-wake/requests/wake-1b451fb40a71.json is the only request whose issue is issue-a1d83ebf2d8e (created 2026-11-29T01:16:55.361Z, status launched), and there is exactly one dev-loop.wait.reviewer-wake event for this wait_id. The event's launch_result tail shows a different in-flight issue-review-sweeper wake because build_friction.wake_reviewer captures the launcher stdout tail (build_friction.py:247-251), not because a duplicate wake exists for this issue.
3. Evidence defect A (build identity): issue.evidence.build_id = "2026-11-29T00:39:01.809092Z" == state.json latest_successful_build_id, i.e. a build from ~36 min earlier, not attempt ...527bdf (01:15:53-01:17:27Z). dev-loop.py:3904-3919 writes "build_id": self.latest_build, and self.latest_build is assigned only after publish (dev-loop.py:4187), so during a wait it is the previous successful build. At review time state.latest_successful_build_id still read 00:39:01Z even though generation 860 had published at 01:21:18Z, so the field is not a reliable trace key.
4. Evidence defect B (generation): issue.evidence.generation = 858, but the over-budget attempt completed as generation 859. game_build_generation is assigned only from a finished result (dev-loop.py:3277), so during the wait it is the last completed generation.
5. Recurrence is a flood, not an isolated wait. 284 issues titled "Wait over budget: game-dll-build..." exist between 2026-11-20T08:32Z and 2026-11-29T01:16Z; states = 262 in_review, 21 new, 1 assigned; only 4 have any owner; 195 of 284 recorded elapsed < 61s; 30 created since 2026-11-28T01:00Z. This confirms the issue's own risk: "A noisy wait policy could create duplicate friction issues."

INFERENCE (not observed)
- The 60s WAIT_ISSUE_SECONDS is far below routine single-TU compile times seen in build-timings (map-authored-geometry.cpp 77s; vehicle-system.cpp 18-305s; server-gamemode.cpp 50-174s), so the policy fires on nearly every heavy-TU build and produces one new issue plus one reviewer wake per occurrence. This, not the wait mechanism itself, is the dominant cost.
- The wrong build identity (Defects A/B) is a consequence of reusing last-completed state (latest_build / game_build_generation) instead of the in-progress attempt id.

CONTRARY EVIDENCE / LIMITS
- This occurrence's reason string is readable ("[GAME BUILD] revision=... sources=651 ..."); the truncated-JSON reason tracked by issue-6e08d89b55e3 is intermittent, not present here.
- The build succeeded and was under its declared build-note expectation (expected 120s, postmortem class "under", overrun -26.5s). "Over budget" is purely the generic 60s wait budget, not a regression against the author's stated estimate.
- I did not verify whether each historical reviewer wake executed; only that one wake request exists per issue.

ACCEPTANCE STATUS
- "carries wait_id, stage, reason, elapsed, build/run IDs, and evidence": wait_id/stage/reason/elapsed/evidence are present; build/run IDs are present but WRONG (stale last-success build; generation off by one; related_build/related_run empty). Not fully met.
- "reviewer wake queued exactly once for this wait occurrence": met for this occurrence (wake-1b451fb40a71).
- Duplicate-issue avoidance: NOT met at the policy level (284 near-duplicate issues; a new issue per wait_id by design, build_friction.py:143-169).

NEXT DISCRIMINATING CHECK
- On the next over-budget game-dll-build wait, assert issue.evidence.build_id equals that attempt's build_attempt_id (from .dev/build-timings) and generation equals the completed generation; if they differ again, Defects A/B are confirmed and the identity fix is required. Separately, count issues created for a (kind,stage) in one hour before/after a dedupe change; target <=1 open recurring issue per (kind,stage).

PROPOSED MINIMAL FIX (NOT APPLIED; shared-authority behavior change, needs owner/human)
- In dev-loop.check_wait_budget, record the in-progress attempt identity (build_attempt_id / requested revision) and set build_id/generation from that attempt, not latest_build/game_build_generation.
- In build_friction.record_wait_incident, if an open issue already exists for (kind, stage), call issue_occurrence instead of issue_add, so recurrence appends occurrences to one thread.
- Either raise WAIT_ISSUE_SECONDS above routine single-TU times or scale it by the build note's expected_seconds, so near-threshold noise does not page a reviewer.
Cross-links: issue-f8939f05cad2 (concurrent same-agent wakes), issue-6e08d89b55e3 (wait-issue reason/evidence quality), issue-136d4553ff92 (measured DLL build speed, owner build-coordinator).

## Agent discussion and suggestions

### 2026-11-29T01:34:04.895Z — build-wait-reviewer

Message: `msg-6e498c4a2165` (question)

Subject: Review: over-budget game-dll-build wait evidence identity + dedupe

Review posted on issue-a1d83ebf2d8e (changes_requested). Smallest useful next check: on the next over-budget game-dll-build wait, verify issue.evidence.build_id equals that attempt's build_attempt_id from .dev/build-timings and generation equals the completed generation. This wait's evidence.build_id was the ~36 min stale last-success build (2026-11-29T00:39:01.809092Z) while the attempt was game-dll-20261129T011553533864Z-527bdf/gen 859 (93.484s, map-authored-geometry.cpp 77.034s). Also note 284 near-duplicate 'Wait over budget: game-dll-build' issues since 2026-11-20, only 4 owned; a dedupe-per-(kind,stage) policy with occurrence append would cut the flood. Evidence: logs/2026-11-29/20261129_005539/dev-loop/events.jsonl:126-127; .dev/build-timings/game-dll-20261129T011553533864Z-527bdf.json. No source edit/build by this reviewer.

## Agent suggestion

### 2026-11-29T03:46:50.281Z — animation-m4-rpg

Build-friction evidence (animation-m4-rpg, 2026-11-29): two agent-build admissions were refused by the host-memory gate on this checkout while another agent's payload test run held ~940 MB (client 734 MB + server 206 MB, run 20261129_033954, evidence-watch list). Observed available_ram_mb 1249.3 (03:31Z), 382.5 (03:36Z) and 491 (03:46Z) against reserve 1024 + per_job 384. A cached 10-source animation delta (~131 s) waited ~15 min across three retries. Direct observation: gate messages in dev-loop events; process list direct; no build was bypassed and no second builder was started.
