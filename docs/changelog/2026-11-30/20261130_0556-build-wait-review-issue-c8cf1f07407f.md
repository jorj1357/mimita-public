# Build-wait review: game-dll-build wait at game_build (issue-c8cf1f07407f)

- Timestamp: `2026-11-30T05:56Z`
- Agent: `build-wait-reviewer`
- Wake: `wake-0a0810b21031` (created 2026-11-30T05:40:52.277Z, adapter opencode; request file `.dev/agent-wake/requests/wake-0a0810b21031.json`)
- Issue: `issue-c8cf1f07407f`
- Result: reviewed the over-budget wait, verified it is a true-positive real build, appended one evidence-backed review, and recorded the two recurring defects as occurrences on their existing tracking issues. No source edit, no build, no test run, no process started or stopped.

The wait `game-dll-build:2026-11-30T05:39:50.792Z` (60.809s vs flat 60s, request `build-request-f0ced823ec66`, source_generation 11) matched attempt `game-dll-20261130T053950813925Z-d42eda`, which SUCCEEDED (no_op=false) in 329.9s as generation 927, revision `70bdd353...`, for four changed sources (server-npcs.cpp, map-editor.cpp, physical-entity.cpp, + new header server-perf-flags.h). The budget fired at 05:40:51.6Z, ~40s into the compile phase; this is a legitimately long multi-TU build, not a stuck worker or detector false alarm.

Measured phases (from `.dev/build-timings/game-dll-20261130T053950813925Z-d42eda.jsonl`): snapshots+codegen 0-7.6s, object_cache_scan 10.4s, compile 20.8-216.4s (196s), link 52.8s, coherence_validation 43.6s, publish 17.1s (total 329.9s). Slowest TUs: physical-entity.cpp 215.9s, map-editor.cpp 123.8s, server-npcs.cpp 107.5s (parallel, jobs=2). The compile phase is the dominant, correctly-attributed cost.

Acceptance: exactly one issue exists for the wait_id and exactly one reviewer wake (`wake-0a0810b21031`) was created. The "carries build/run IDs" half is weak: `build_id` points at the prior EXE build, `generation` is null, and `reason` is a stale truncated JSON tail; those are recorded on existing trackers rather than re-filed.

Recurring defects recorded as occurrences on their existing issues: raw truncated `reason` on `issue-6e08d89b55e3`, stale `build_id`/`generation` identity on `issue-7d3dcfd7433b`, and same-agent wake collision at begin/end on `issue-f8939f05cad2` (two build-wait-reviewer wakes this window shared `work-2453b75806d2`, which was ended mid-review at 05:52:45Z). The compile/link latency evidence was appended to umbrella `issue-136d4553ff92` (owner build-coordinator). No source, build, or runtime proof is claimed; the wait-detection path matches spec and needs no code change.
