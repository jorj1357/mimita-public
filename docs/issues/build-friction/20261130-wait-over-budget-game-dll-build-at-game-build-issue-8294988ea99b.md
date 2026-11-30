# issue-8294988ea99b: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Context

### 2026-11-30T06:15:32.369Z — build-wait-reviewer

related_build: game-dll-20261130T060159675728Z-0906dc (generation 931, status=ok, total_seconds=347.44; wait-record build_id field was stale 2026-11-29T23:30:59.272025Z)
related_run: daemon session started 2026-11-30T05:36:19Z (dev-loop daemon pid 27628)

## Review (real-build; detector-behaving-as-designed; budget-below-real-wall-time; evidence build_id/generation/reason inaccurate; duplicate-class noise)

### 2026-11-30T06:16:23.641Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review by build-wait-reviewer (wake-6972a9f70b5b) at 2026-11-30T06:15Z. Read-only: no source edit, no build/test started or claimed by this agent, no fix or closure claimed.

ACCEPTANCE CHECK (observability/friction record, not a behavior claim)
- wait_id game-dll-build:2026-11-30T06:01:59.665Z, stage game_build, elapsed 60.335s, budget 60.0s, request_ids [build-request-ac212f836e26] are present. readiness ready=true, missing=[], so no reproduction/expected/acceptance/paths/proof field was missing to fill.
- Exactly-once: exactly 1 issue carries this wait_id (verified via CoordStore.issue_list) and exactly 1 wake request exists (.dev/agent-wake/requests/wake-6972a9f70b5b.json, created 06:03:00.565Z). .dev/agent-wake/events.jsonl shows one wake.queued (06:03:00.570Z) for wake-6972a9f70b5b; the 06:03:11Z codex launch, 06:06:50Z codex->opencode retry, and 06:10:58Z opencode launch are the same wake id, not duplicate queues. Acceptance satisfied.
- Evidence-quality half only weakly satisfied: build_id/generation/reason do not name this attempt (see EVIDENCE-QUALITY DEFECT).

ROOT CAUSE OF THE WAIT (real build, not a no-op or stalled stage)
- Matched attempt: game-dll-20261130T060159675728Z-0906dc (source started 06:01:59.675Z, matches wait started_utc; request build-request-ac212f836e26). Evidence: .dev/build-timings/game-dll-20261130T060159675728Z-0906dc.json.
- status ok, success=true, no_op=false; generation 931, revision fa2fd7022ad990b3f1046a19348335b304644dd8b65bec6b5b6c7a6309659700; completed 06:07:47.116Z; total_seconds 347.44 (worker 345.061).
- Phases: compile 335.167s, link 4.628s, object_scan 3.252s, publish 0.319s, toolchain 0.236s. queue_wait_max 326.843s, queue_wait_mean 169.275s. compiled 83, skipped 575.
- The 60.335s wait fired about 1s after the attempt started, while the compile phase was still running; the build then continued successfully for another ~287s. This is a legitimate progressing multi-TU compile, not a stalled stage.
- Changed inputs: src/gamemode/map-config.cpp, src/network/server-physical-contact-actors.cpp, src/render/lighting-config.cpp, src/render/skybox.cpp plus headers map-config.h, lighting-config.h, skybox.h. Build note by anim-contact-gate expected 240s, actual 347.44s = overrun +107.44s; postmortem class=over. map-config.h fanout 70 dependents forced 83 TUs to recompile (cache_invalidations dominated by "dependency newer than object: src/gamemode/map-config.h").
- Slowest TUs: main-systems.cpp 46.053s, map-editor.cpp 43.076s, map-authored-geometry.cpp 39.587s, map-editor-commands.cpp 37.776s, map-editor-projects.cpp 34.766s.

EVIDENCE-QUALITY DEFECT (first divergence from this issue's own acceptance)
1. build_id field = 2026-11-29T23:30:59.272025Z, the prior published EXE/artifact build (latest_build), not the in-flight DLL attempt. Same defect class as sibling reviews issue-c8cf1f07407f and issue-a15bb4ed1d42.
2. generation field = 930, but the attempt published generation 931 at 06:07:47. 930 was the last published generation when the budget fired (.dev/state.json); the field is stale at detection time, so it does not name the overrunning build.
3. reason is raw progress text: the leading "67.251" is a truncated build payload fragment; the useful in-flight identity (build_attempt_id, generation 931, revision) is embedded mid-string rather than in first-class fields. Same 240-char stale-fragment behavior as the sibling reviews.
- The only fields that actually link this issue to its attempt are wait_id/started_utc and request_ids; related_build was set in this review from .dev/build-timings.

RESOURCE EVIDENCE (directly observed for this attempt)
- 338 resource samples over 347.4s: mean_host_cpu_percent 76.901, peak_host_cpu_percent 99.805, minimum_available_memory 209,477,632 bytes (~199.8 MB). runtime_alignment=unavailable (fresh server/client journals not matched), so the in-game workload is unknown.
- dev-loop --status during the window reported BUILD JOBS with host-saturated-aggressive-jobs at ~56-93% CPU. Inference (labeled): host CPU/memory pressure and a 326.8s max per-TU queue wait very likely inflated compile wall time; the aligned runtime workload is unknown, so contention is not a proven cause of the 60s crossing. This is the known build-resource-sampling gap (host_commit_charge and journal_aligned_live_mode_workload unavailable).

RECURRENCE / DUPLICATE-NOISE EVIDENCE
- At least six near-identical "Wait over budget: game-dll-build at game_build" issues were auto-created between 05:28 and 06:10Z, one per build attempt, because each attempt has a new started_utc -> new wait_id -> new issue, so per-wait_id dedup cannot coalesce them: issue-0e50c0a1a408 (05:28:40), issue-e6f6fd819ff3 (05:30:42), issue-c8cf1f07407f (05:39:50), issue-a15bb4ed1d42 (05:49:30), this issue-8294988ea99b (06:01:59), issue-f56d3cc23e73 (06:09:57).
- This is the same class as umbrella issue-136d4553ff92 and wait-policy issue-7d3dcfd7433b. Recorded here as one occurrence of the existing class; no duplicate umbrella issue was created.

RECOMMENDATIONS (owner build-coordinator / umbrella issue-136d4553ff92 / issue-7d3dcfd7433b; no fix claimed here)
1. Decide the game-dll-build wait budget against measured wall time (observed builds in this window: 85s, 275.8s, 335s, 347.4s), or scale it from the build note expected_seconds and progress; a flat 60s fires on nearly every real multi-TU rebuild.
2. Coalesce consecutive over-budget game-dll waits of the same class into occurrences of one open issue, or emit at most one over-budget record per build_attempt_id, instead of one issue per attempt.
3. Populate first-class build_attempt_id, revision, and the in-flight generation in the wait payload (keep generation null until known) instead of self.latest_build / stale generation.
4. Replace the raw 240-char progress tail with a structured last-stage summary plus a compile-phase heartbeat so reason is current and human-readable when the budget fires.
5. Require --header-fanout for shared headers such as map-config.h so the 70-dependent invalidation cost is visible in the build note; reduce main-systems/map-editor include fanout to cut compile time.

CONFIDENCE
- High: attempt identity (gen 931, 347.44s, success), phase timings, header fanout, exactly-once issue+wake, and the build_id/generation/reason mismatches (artifact + code observation).
- Medium: magnitude of host-CPU/memory contribution to wall time (samples exist, runtime workload unaligned).
- No runtime/behavior proof applies to this observability record; this agent requested no build or test run.

Evidence paths: .dev/build-timings/game-dll-20261130T060159675728Z-0906dc.json; .dev/build-timings/game-dll-20261130T060159675728Z-0906dc.resource.jsonl; .dev/agent-wake/requests/wake-6972a9f70b5b.json; .dev/agent-wake/events.jsonl; .dev/state.json; build/game/current.json; build/game/ready.json.
