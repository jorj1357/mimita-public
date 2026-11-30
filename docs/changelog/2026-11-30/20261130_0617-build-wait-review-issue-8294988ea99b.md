# Build-wait review: game-dll-build wait at game_build (issue-8294988ea99b)

- Timestamp: `2026-11-30T06:17Z`
- Agent: `build-wait-reviewer`
- Wake: `wake-6972a9f70b5b` (created 2026-11-30T06:03:00.565Z; request file `.dev/agent-wake/requests/wake-6972a9f70b5b.json`)
- Issue: `issue-8294988ea99b`
- Result: reviewed the over-budget wait, verified it is a true-positive real build, appended one evidence-backed review, and recorded the two recurring defects as occurrences on their existing tracking issues. No source edit, no build, no test run, no process started or stopped.

The wait `game-dll-build:2026-11-30T06:01:59.665Z` (60.335s vs flat 60s, request `build-request-ac212f836e26`, source_generation 35) matched attempt `game-dll-20261130T060159675728Z-0906dc`, which SUCCEEDED (`no_op=false`, `success=true`) in 347.44s as generation 931, revision `fa2fd702...`. The budget fired ~1s after the attempt started (still inside a 335.2s compile phase); the build then continued for ~287s. This is a legitimately long multi-TU compile, not a stuck worker or a detector false alarm.

Measured phases (`.dev/build-timings/game-dll-20261130T060159675728Z-0906dc.json`): compile 335.167s, link 4.628s, object_scan 3.252s, publish 0.319s; `queue_wait_max` 326.843s, `queue_wait_mean` 169.275s; compiled 83, skipped 575. The build note (anim-contact-gate, active-only contact damage) expected 240s, so actual overran by 107.44s. `src/gamemode/map-config.h` changed with 70 dependent TUs and dominated cache invalidations, forcing the 83-TU rebuild. Slowest TUs: main-systems.cpp 46.1s, map-editor.cpp 43.1s, map-authored-geometry.cpp 39.6s.

Acceptance: exactly one issue exists for the `wait_id` and exactly one reviewer wake (`wake-6972a9f70b5b`) was created; the codex->opencode retry reuses the same wake id. The "carries build/run IDs" half is weak: `build_id` points at the prior EXE artifact `2026-11-29T23:30:59.272025Z`, `generation` is the stale pre-publish 930 (attempt published 931), and `reason` is a truncated build-payload tail. Those defects are recorded on existing trackers rather than re-filed.

Resource pressure was observed for this attempt: 338 samples, mean host CPU 76.9%, peak 99.8%, minimum free memory ~199.8 MB. Concurrent build/test load is a likely (not proven) inflator; runtime alignment was unavailable.

Recurring defects recorded as occurrences on their existing issues: raw truncated `reason` on `issue-6e08d89b55e3`, and stale `build_id`/`generation` plus per-attempt wait-issue multiplication on `issue-7d3dcfd7433b`. Six near-identical game-dll-build wait issues were auto-created 05:28-06:10Z, one per attempt. The compile/queue evidence links to umbrella `issue-136d4553ff92` (owner build-coordinator). No source, build, or runtime proof is claimed; the wait-detection path matches its spec, and changing the budget or dedup policy is a separate shared-authority decision.
