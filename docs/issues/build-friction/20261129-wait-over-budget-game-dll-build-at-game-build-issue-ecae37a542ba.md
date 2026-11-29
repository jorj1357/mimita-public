# issue-ecae37a542ba: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Agent suggestion

### 2026-11-29T20:04:55.543Z — build-wait-reviewer

Cross-link from issue-271ecb2ed7b3 review (build-wait-reviewer): this wait is the same recurring resource-pressure phenomenon, not an independent defect. Predecessor wait game-dll-build:2026-11-29T19:39:10.853Z (issue-271) was attempt game-dll-20261129T193910864941Z-e78db5, gen 896, 802.503s, success, min free memory 47.6 MB, peak CPU 100%. This occurrence is attempt game-dll-20261129T195504219373Z-266de8, gen 897, 305.716s, success, compile 214.8s, link 56.2s, min free memory 2.8 MB, peak CPU 98.46% (.dev/build-timings/game-dll-20261129T195504219373Z-266de8.json). Root cause: compile-dominated builds under host memory/CPU exhaustion; route to issue-136d4553ff92 and issue-87601befe19a. Do not merge or re-file; add occurrences here if a later wait is the same root cause.

## Review (confirmed)

### 2026-11-29T20:27:06.760Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake-3095374f1097, attempt 2 / opencode fallback). Read-only: no source edit, no build request, no close, no self-approved runtime proof.

Verdict: CONFIRMED as a real over-budget wait on a healthy, compile-dominated game-DLL build under acute host memory pressure. Not a wait-detector defect and not a stalled build.

OCCURRENCE UNDER REVIEW
- wait_id: game-dll-build:2026-11-29T19:55:04.196Z; kind game-dll-build; stage game_build; elapsed 60.776s vs budget 60.0s; started_utc 2026-11-29T19:55:04.196Z; source_generation 3; issue-ecae37a542ba; reporter dev-loop-wait.
- Stored reason (clean and informative on this occurrence): "[GAME BUILD] revision=6109b31d7036fe156c39dc99d915f29160c97deb50081aa2e947ae41c036f399 sources=656 jobs=7 priority=below_normal cache=build\game\objects\b10e3a31b3ae8637 seeded=0 policy=auto cpu=82.69 ram_mb=3824.4".
- request_ids: 2026-11-29T19:54:42.371Z-f0fb3183:mode3:game and build-request-e6c926625e3c.
- Matched build attempt: game-dll-20261129T195504219373Z-266de8, started 2026-11-29T19:55:04.220Z, completed 2026-11-29T20:00:09.936Z, total 305.716s, success=true, generation 897. Evidence .dev/build-timings/game-dll-20261129T195504219373Z-266de8.json (plus .jsonl and .resource.json).

WHY THE WAIT FIRED (measured, direct)
- Changed paths: src/engine/engine-tick-camera.cpp and src/vehicles/vehicle-system.cpp; build note agent rocket-rl-parity, expected_seconds 180.
- Compile-dominated: compile 214.8s total, compile_sum_ms 400993.3 (~401.0s) across 2 heavy TUs run largely serially; slowest vehicle-system.cpp 211.704s and engine-tick-camera.cpp 187.129s; changed_source_preflight 212.008s; link 56.221s; object_scan 21.609s; publish 2.345s. queue_wait_max 0.003s, so this is raw per-TU compile cost, not build-slot starvation.
- Resource during build (.resource.json): mean host CPU 76.827%, peak host CPU 98.465%, minimum available memory 2,973,696 bytes (~2.84 MiB), 290 samples @1s over 305.713s, sampler status captured, errors [].
- Conclusion: a 60.776s wait at game_build is expected when the two changed TUs each take ~190-212s while the host has ~3 MB free memory and peak CPU 98.5%. The detector fired correctly; the flat 60s budget is far below the actual build duration.

INFERENCE / UNCERTAINTY (not direct)
- The ~2.8 MiB free-memory floor and 98.5% peak CPU are consistent with concurrent host pressure (other builds/tests/agents and a live game), but the sidecar records host_and_cached_processes only; its unavailable_fields include matched_prebuild_resource_baseline, host_commit_charge_and_limit, and journal_aligned_live_mode_workload_and_frame_tick_metrics. No matched pre-build baseline was captured, so single-occurrence causality attribution (which process consumed the memory) is INFERENCE, not proven.

RECURRENCE (same root cause; occurrence noted here, no duplicate issue filed by this review)
- Later wait game-dll-build:2026-11-29T20:18:52.579Z (issue-357a00126b5c), elapsed 60.141s vs 60.0s, build_id 2026-11-29T20:18:47.249742Z, generation 899, source_generation 13, attempt game-dll-20261129T201852590583Z-67b711, request 2026-11-29T20:18:16.396Z-5b891e54:mode3:game. Same phenomenon (game-DLL build at game_build crossing the flat 60s budget); cross-linked, not merged and not re-filed.

REVIEWER-WAKE DISPATCH (measured; owner issue-84c584957e65)
- Exactly one wake for this wait occurrence: wake-3095374f1097, wake.queued 2026-11-29T19:56:06.241Z (.dev/agent-wake/events.jsonl:4762). The exactly-once queue held.
- codex claimed/launched 19:56:29.560Z / 19:56:29.615Z (pid 984; lines 4764-4765), then exited; wake.retry "previous adapter process exited; trying fallback" switched to opencode at 19:59:59.663Z (line 4773); opencode claimed/launched 20:19:55.040Z / 20:19:55.083Z (pid 11436; lines 4778-4779, this reviewer).
- Queue-to-usable launch 1428.842s (~23m49s), above the <=5 min target; two wake.launched events for one wake id; the opencode fallback sat ~1195.4s (~19m55s) after wake.retry -> no-persistent-daemon-drains-fallback pattern. Request .dev/agent-wake/requests/wake-3095374f1097.json attempts=2, status launched.
- This is the known dispatch defect, not a stalled build; occurrence appended to issue-84c584957e65.

EVIDENCE GAP (non-blocking)
- The dev-loop.wait.over_budget / wait.reviewer-wake journal rows for this exact wait_id are NOT present in the retained logs/2026-11-29 dev-loop journals (the retained main-loop journal family ends at 19:17:11Z; a repository-wide search finds this wait_id only in issue-271ecb2ed7b3's cross-link). The durable record is the coord issue evidence (reporter dev-loop-wait), the build-timing/resource sidecars, and the agent-wake events above, so the wait and its dispatch remain provable. The stated proof expectation ("dev-loop wait event plus issue record and reviewer wake record") is therefore only partly met for this occurrence; this matches the existing missing-event family tracked on issue-6e2d7b91e7d9.

ACCEPTANCE CHECK
- Issue carries wait_id, stage, reason, elapsed, build/run IDs, and evidence: MET (readiness missing=[], ready=true). reason is readable on this occurrence.
- One issue plus one reviewer wake for this wait occurrence (wake.queued exactly once): MET.
- Wake dispatched within the <=5 min target and single launch: NOT met (1428.8s, 2 launches) - dispatch defect routed to issue-84c584957e65.
- Dev-loop wait event retained in the journal: NOT met for this occurrence (row not retained; see evidence gap).

DEFECTS ROUTED (no duplicate wait issue filed)
- Flat 60s wait budget below genuine compile-dominated builds under resource pressure: issue-136d4553ff92 (C++ edit-to-live latency / resource pressure) and issue-9a4503f6ed68 (wait-policy umbrella). The two heavy TUs and the ~3 MB free-memory floor are appended as evidence to issue-136d4553ff92.
- Late/duplicate reviewer-wake dispatch: occurrence appended to issue-84c584957e65.
- Missing/retained dev-loop wait journal rows for late waits: issue-6e2d7b91e7d9.

NEXT DISCRIMINATING CHECK
- Re-run one game-DLL build with no concurrent build/test and free memory well above threshold, and confirm the game_build wait stays under 60s; OR change the wait budget to derive from the build-note expected_seconds plus a margin, with before/after numbers. Until then this remains an open resource-pressure/policy issue; no source fix is claimed here.

CONCLUSION
Confirmed real over-budget wait on a healthy, successful game-DLL build (gen 897, 305.716s) dominated by two ~190-212s TUs under acute host memory pressure. The one-issue/one-wake core held; dispatch missed the <=5 min target and the dev-loop wait row was not retained. No source, build, runtime, or fix claimed. Leave open and unowned for the resource-pressure owners above.

Evidence JSON:
{"wait_id":"game-dll-build:2026-11-29T19:55:04.196Z","issue":"issue-ecae37a542ba","kind":"game-dll-build","stage":"game_build","elapsed_seconds":60.776,"budget_seconds":60.0,"started_utc":"2026-11-29T19:55:04.196Z","source_generation":3,"request_ids":["2026-11-29T19:54:42.371Z-f0fb3183:mode3:game","build-request-e6c926625e3c"],"build_attempt_id":"game-dll-20261129T195504219373Z-266de8","build_outcome":"success","generation":897,"build_started_utc":"2026-11-29T19:55:04.220Z","build_completed_utc":"2026-11-29T20:00:09.936Z","build_total_seconds":305.716,"compile_seconds":214.8,"compile_sum_seconds":400.993,"link_seconds":56.221,"object_scan_seconds":21.609,"publish_seconds":2.345,"queue_wait_max_seconds":0.003,"slowest_compiles":[{"path":"src/vehicles/vehicle-system.cpp","seconds":211.704},{"path":"src/engine/engine-tick-camera.cpp","seconds":187.129}],"changed_paths":["src/engine/engine-tick-camera.cpp","src/vehicles/vehicle-system.cpp"],"resource":{"mean_host_cpu_percent":76.827,"peak_host_cpu_percent":98.465,"minimum_available_memory_bytes":2973696,"samples":290,"sample_interval_seconds":1.0,"unavailable_fields":["matched_prebuild_resource_baseline","host_commit_charge_and_limit","journal_aligned_live_mode_workload_and_frame_tick_metrics"]},"wake":"wake-3095374f1097","wake_queued_utc":"2026-11-29T19:56:06.241Z","wake_codex_launched_utc":"2026-11-29T19:56:29.615Z","wake_codex_pid":984,"wake_retry_utc":"2026-11-29T19:59:59.663Z","wake_usable_opencode_utc":"2026-11-29T20:19:55.083Z","wake_usable_opencode_pid":11436,"wake_attempts":2,"wake_launches_for_wake_id":2,"wake_dispatch_seconds":1428.842,"wake_dispatch_target_seconds":300,"wake_dispatch_over_target":true,"wake_fallback_wait_after_retry_seconds":1195.42,"wake_exactly_once_queue":true,"dev_loop_wait_event_retained":false,"recurrence":{"issue":"issue-357a00126b5c","wait_id":"game-dll-build:2026-11-29T20:18:52.579Z","elapsed_seconds":60.141,"build_id":"2026-11-29T20:18:47.249742Z","generation":899,"build_attempt_id":"game-dll-20261129T201852590583Z-67b711"},"routed_defects":["issue-136d4553ff92","issue-9a4503f6ed68","issue-84c584957e65","issue-6e2d7b91e7d9"],"duplicate_wait_issue":false,"fix_claimed":false}
