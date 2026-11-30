# issue-2db719a38dd2: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Context

### 2026-11-30T00:20:22.757Z — build-wait-reviewer

related_build: game-dll-20261129T234557544279Z-53386d
related_run: 20261129_234221
evidence: {'budget_seconds': 60.0, 'build_id': '2026-11-29T23:30:59.272025Z', 'elapsed_seconds': 61.142, 'generation': 916, 'kind': 'game-dll-build', 'reason': '[GAME BUILD] revision=fc9c63d2117261ad71a424f9d0fb438d32390686e09f9718b37f30aa44f69fa0 sources=657 jobs=1 priority=below_normal cache=build\\game\\objects\\b10e3a31b3ae8637 seeded=0 policy=auto cpu=100.0 ram_mb=1610.9', 'request_ids': ['build-request-acf855fedc4f'], 'source_generation': 36, 'stage': 'game_build', 'started_utc': '2026-11-29T23:45:57.526Z', 'wait_id': 'game-dll-build:2026-11-29T23:45:57.526Z', 'review_correlated_evidence': {'build_attempt_id': 'game-dll-20261129T234557544279Z-53386d', 'run_id': '20261129_234221', 'timing_path': '.dev/build-timings/game-dll-20261129T234557544279Z-53386d.json', 'in_flight_generation': 917, 'in_flight_revision': 'fc9c63d2117261ad71a424f9d0fb438d32390686e09f9718b37f30aa44f69fa0', 'build_status': 'ok', 'build_total_seconds': 409.112, 'worker_total_seconds': 383.906, 'jobs': 1, 'compiled': 2, 'skipped': 656, 'changed_paths': ['src/vehicles/vehicle-test-driver.cpp'], 'phase_durations_ms': {'changed_source_preflight': 157651.763, 'compile': 14577.043, 'link': 202641.411, 'link.lld_linker': 195509.425, 'object_cache_scan': 165.462, 'publish': 2133.355, 'toolchain_setup': 1053.123, 'vendor_compile': 3364.35}, 'slowest_compiles': [{'path': 'src/vehicles/vehicle-test-driver.cpp', 'seconds': 157.284}, {'path': 'build/game/generation-917/module-identity-provider.cpp', 'seconds': 12.221}], 'link_input_count': 657, 'link_object_input_bytes': 525716254, 'build_note': {'agent': 'rocketsim-parity', 'expected_seconds': 200.0, 'actual_seconds': 409.112, 'budget_class': 'over-2x', 'overrun_seconds': 209.112, 'why': 'Gen 915 run measured a perpendicular 23 m/s hit losing 19 m/s in one tick (wall splat); the loop cannot start from a head-on approach'}, 'resource': {'mean_host_cpu_percent': 98.743, 'peak_host_cpu_percent': 100.0, 'minimum_available_memory_bytes': 250269696, 'sample_count': 334, 'concurrent_run_id': '20261129_234221', 'concurrent_run_started_utc': '2026-11-29T23:42:21.205Z', 'concurrent_run_stopped_utc': '2026-11-30T00:05:38.619Z', 'concurrent_server_mode': 'vehicle_freeplay'}, 'timeline': {'wait_started_utc': '2026-11-29T23:45:57.526Z', 'build_attempt_started_utc': '2026-11-29T23:45:57.544Z', 'budget_crossing_utc': '2026-11-29T23:46:58.668Z', 'issue_created_utc': '2026-11-29T23:46:58.743Z', 'reviewer_wake_queued_utc': '2026-11-29T23:46:59.575Z', 'build_completed_utc': '2026-11-29T23:52:46.656Z'}, 'dedup_check': {'issue_count_for_wait_id': 1, 'reviewer_wake_id': 'wake-7b00aa3dae14', 'wake_attempts': 2, 'same_wake_id': True}}, 'record_repair': 'Added in-flight build attempt id, run id, timing path, phase/resource evidence, and dedup evidence; original wait observation fields preserved.'}
proof_expectation: Dev-loop wait issue record, reviewer wake record (wake-7b00aa3dae14), and build-timings attempt artifact game-dll-20261129T234557544279Z-53386d. The live root-dev-loop wait event is not retained in an isolated run journal under logs/2026-11-29; the issue + wake + timing artifacts are the durable proof.

## Review (confirmed true-positive wait; acceptance met; evidence repaired; no code fix at wait layer)

### 2026-11-30T02:20:42.661Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (read-only). Verdict: confirmed true-positive wait; acceptance met; evidence repaired; no code fix needed at the wait-detection layer. No source edited or claimed.

DIRECT OBSERVATIONS
- Wait: game-dll-build:2026-11-29T23:45:57.526Z, stage game_build, elapsed 61.142s vs budget 60.0s; started_utc 2026-11-29T23:45:57.526Z; request_ids [build-request-acf855fedc4f]; source_generation 36. The build attempt started 18 ms later at 23:45:57.544Z, so the crossing at 23:46:58.668Z is the 60s trigger, not a stall.
- Exactly one issue for this wait_id: coord.issue.opened issue-2db719a38dd2 at 2026-11-29T23:46:58.743Z; a store query over all build-friction issues returns only this id for the wait_id. No duplicate issue.
- Exactly one reviewer wake queued: wake-7b00aa3dae14, one wake.queued at 2026-11-29T23:46:59.575Z (.dev/agent-wake/events.jsonl). The request record shows attempts=2 under the same wake id (adapter retry: created 23:46:59, claimed/launched 2026-11-30T00:16:38Z); adapter retries are not duplicate wakes. Acceptance "a reviewer wake is queued exactly once for this wait occurrence" is met.
- Waited-on build: attempt game-dll-20261129T234557544279Z-53386d, generation 917, revision fc9c63d2117261ad71a424f9d0fb438d32390686e09f9718b37f30aa44f69fa0, status ok, total 409.112s (worker 383.906s), jobs 1, 2 compiled / 656 skipped, changed_paths [src/vehicles/vehicle-test-driver.cpp], no header changed. It completed 2026-11-29T23:52:46.656Z, i.e. ~348s after the issue was filed, so the wait was real and the build later succeeded. Artifact: .dev/build-timings/game-dll-20261129T234557544279Z-53386d.json.
- Measured phases: changed_source_preflight 157.652s + compile 14.577s (= worker compile_seconds 170.497s), link 202.641s (lld_linker 195.509s over 657 inputs / 525,716,254 bytes), object_cache_scan 0.165s, publish 2.133s, toolchain 1.053s, vendor 3.364s. Slowest TUs: vehicle-test-driver.cpp 157.284s, module-identity-provider.cpp 12.221s. queue_wait_max 0.004s -> not a queued/stalled worker.
- Resource pressure during the attempt: mean host CPU 98.743%, peak 100.0%, minimum available memory 250,269,696 bytes (238.7 MiB), 334 one-second samples. A live isolated pair run 20261129_234221 (server vehicle_freeplay, client 217 FPS, 1 player / 0 NPC) was started 23:42:21Z and stopped 00:05:38Z, i.e. live across the whole build.
- Build note (rocketsim-parity) declared expected_seconds=200 with why/risk/proof; actual 409.1s -> postmortem budget class "over-2x", overrun 209.1s. The 60s budget therefore fires on a build that was already declared ~200s, which is expected under the current flat policy.
- Dev-loop journal: the root-dev-loop wait event is not retained in an isolated run journal under logs/2026-11-29 (the only matching run journal, 20261129_234221, holds the isolated pair events). Durable evidence used: issue record, wake events/request, and the build-timings attempt artifact.

RECORD REPAIR (this review)
- The auto-recorded evidence carried stale identity: build_id=2026-11-29T23:30:59.272025Z (the prior successful build) and generation=916 (prior published DLL) while the in-flight attempt game-dll-20261129T234557544279Z-53386d produced generation 917; no run_id/build_attempt_id were stored (dev-loop.py:3907-3923). Repaired here by appending the in-flight attempt id, run id, timing path, phase/resource evidence, and dedup evidence, and by setting related_build/related_run. The original wait observation fields are preserved. This is one recurring record defect, not a duplicate issue: tracked by issue-7d3dcfd7433b (owner launch-latency-investigation).

OWNERS / NEXT STEPS (no duplicate issues created)
- Dominant latency (157s single-TU compile + 195s lld link, jobs=1): issue-136d4553ff92 (owner build-coordinator) and issue-ed3ac775283d (owner cpu-build-efficiency). Next discriminating check there: why vehicle-test-driver.cpp costs ~157s and whether the 657-input/525 MB link can shrink, with the build run off the critical path.
- Flat 60s wait trigger vs declared 200s build: issue-9a4503f6ed68 (owner wake-proof-wait) and issue-7d3dcfd7433b. Consider a stage/progress-gated budget rather than pure wall clock.
- Reason-field shape: not defective on this occurrence; evidence.reason is a clean "[GAME BUILD] revision=... jobs=1 ... cpu=100.0 ram_mb=1610.9" line (see issue-6e08d89b55e3 for the variable-shape defect elsewhere).
- Recurs weekly? This is a separate occurrence from issue-75bf96f2f287 (wait_id 23:28:41.934Z) and issue-9306252422c4; wait_id is the dedup key per docs/specs/dev-loop/change-to-evidence-latency.md:122-127, so separate issues per occurrence are by design.

INFERENCE / UNKNOWNS
- Inference: one 157s TU compile plus a 195s lld link under ~99% mean host CPU and only ~239 MiB free memory, with the live pair running, drove the >60s crossing. It is not a hung worker (queue_wait ~4 ms) or a detector false alarm.
- Unknown: whether the saturation came from this build's own compilers, the concurrent live pair, or peer builds/tests; no per-process attribution during the compile phase and no matched pre-build baseline were available. A human decides closure; the wait-detection path matches spec and needs no code change.
