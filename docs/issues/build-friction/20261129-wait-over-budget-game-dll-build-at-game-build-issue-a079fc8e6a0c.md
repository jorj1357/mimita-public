# issue-a079fc8e6a0c: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Context

### 2026-11-29T05:04:34.457Z — build-wait-reviewer

related_build: game-dll-20261129T045738228480Z-ab9596
related_run: 20261129_005539

## Review (confirmed-with-open-defects)

### 2026-11-29T05:04:39.413Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake-4d950bd764d2), read-only: no source edit, no build request, no close, no self-approved runtime proof.

OBSERVED FACTS (direct)
1. Wait event: logs/2026-11-29/20261129_005539/dev-loop/events.jsonl:1008 dev-loop.wait.over_budget, wall 2026-11-29T04:58:52.839Z, wait_id game-dll-build:2026-11-29T04:57:38.067Z, kind=game-dll-build, stage=game_build, elapsed=61.109s vs budget=60.0s, started_utc=04:57:38.067Z, created=true. Wait evidence: build_id=2026-11-29T00:39:01.809092Z, generation=882, source_generation=136, request_ids=["2026-11-29T04:57:37.940Z-87da9a2c:mode3:game"]. Exactly one over_budget event exists for this wait_id in this run journal.
2. Exactly one reviewer wake for this occurrence: line 1007 dev-loop.wait.reviewer-wake, wall 04:58:52.838Z, issue=issue-a079fc8e6a0c, wake=wake-4d950bd764d2, adapter=codex, queued=true, pid 3164. The launch_result field embeds a truncated slice of the reviewer prompt, not a bounded launch result (known defect, issue-6e08d89b55e3/84c584957e65 class).
3. Wake timeline (.dev/agent-wake/events.jsonl): wake.queued 04:58:41.013Z; codex claimed/launched 04:58:52.692/04:58:52.810Z (pid 3164); codex exited; wake.retry -> opencode 05:00:24.155Z; opencode claimed/launched 05:01:40.278/05:01:40.316Z (pid 26616, this session). requests/wake-4d950bd764d2.json attempts=2, launched 05:01:40.314Z. One wake.queued and two wake.launched events for one wait_id. Queue-to-usable opencode launch 179.303s (~2m59s), WITHIN the <=5 min target, so this occurrence does NOT reproduce the late-dispatch bound; it does reproduce the codex-primary-exit + fallback duplicate-launch pattern.
4. Monitored attempt game-dll-20261129T045738228480Z-ab9596 (.dev/build-timings/game-dll-20261129T045738228480Z-ab9596.json): request 2026-11-29T04:57:37.940Z-87da9a2c:mode3:game, started 04:57:38.228Z, completed 04:59:02.133Z, total_seconds=83.891, generation=883, success=TRUE, compiled=2, skipped=653, compile=47.844s (src/vehicles/vehicle-system.cpp 44.576s; generated identity provider 3.114s), link=19.938s, publish=0.5s. This is a genuine healthy long build, not a stall and not resource_blocked.
5. Build note/why present (why_missing=false): agent rocket-rl-boost-smooth-proof, expected_seconds=60.0, changed src/vehicles/vehicle-system.cpp, why="Server telemetry showed a parked car asleep at z 0.30 waking with 2.3-4.0 m/s vertical kicks...". postmortem.budget class="over", overrun_seconds=23.891: the attempt overran its own 60s build-note estimate by 23.9s.
6. Resource sidecar: status=captured, errors=[], 73 samples @1s, mean host CPU 74.325%, peak 97.2%, minimum available memory 2,152,624,128 B (~2.05 GiB). runtime_alignment unavailable. unavailable_fields = matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics. Direct numbers exist but there is no matched pre-build baseline, so host pressure is not proven causal; absence is unknown, not zero.

ACCEPTANCE CHECK: wait_id, stage, elapsed, evidence and request_ids are present, and exactly one over_budget event and one reviewer-wake (one wake.queued) were emitted, so the "one visible issue + one reviewer wake per occurrence" core is MET. It is NOT fully met on the required build/run IDs and reason quality:
(a) evidence.build_id=2026-11-29T00:39:01.809092Z is the last EXE artifact, not this DLL attempt game-dll-20261129T045738228480Z-ab9596;
(b) evidence.generation=882 is stale: the in-flight attempt and published generation were 883;
(c) no run_id, dev-loop journal path, or build-timing path is stored in evidence (run inferred here as 20261129_005539);
(d) evidence.reason is a raw truncated worker tail ending in the module-identity-provider TU record (":56984.0,...progress_write_ms":8.01,...) and does not name the wait stage/subphase.

DEFECTS (existing owners; no duplicate wait issue filed)
A. Flat 60s budget below a genuine one-file build duration: crossed at 61.109s while the attempt ran 83.891s and its own build-note budget was 60s (overran by 23.9s). Routed to issue-9a4503f6ed68 (recurrence appended there).
B. Stale/incomplete build identity (last EXE build_id, generation 882 vs in-flight 883, no run_id/attempt path in evidence). Routed to issue-136d4553ff92.
C. Unreadable/truncated reason field (raw worker tail). Routed to issue-6e08d89b55e3 (occurrence appended there).
D. Duplicate launch (codex primary exited, opencode fallback) with one wake.queued; delivery 179.3s is within the <=5 min target, so this is a bounded non-defect here and is left on the existing dispatch umbrella issue-84c584957e65.
E. Resource-sampling gap key build-resource-sampling:game-dll-20261129T045738228480Z-ab9596 (captured; three fields unavailable) appended once to issue-136d4553ff92; the same ask is already pending from the 04:47 build-coordinator message, so no duplicate message sent.

NEXT DISCRIMINATING CHECKS: (1) derive per-kind budget from build-note expected_seconds + margin and/or one issue + one wake per run/batch instead of per wait_id (issue-9a4503f6ed68); (2) store the in-flight build_attempt_id, generation, run_id, journal path and build-timing path in wait evidence instead of the last EXE build_id (issue-136d4553ff92); (3) derive reason from the postmortem stage/subphase rather than the raw worker tail (issue-6e08d89b55e3); (4) capture a matched pre-build host baseline plus commit charge/limit (issue-136d4553ff92).

Conclusion: confirmed real over-budget wait on a healthy 83.9s build; one-issue/one-wake core met; leave open under the routed defects. No source fix claimed; no runtime/behavior proof claimed.

Evidence JSON:
{"wait_id":"game-dll-build:2026-11-29T04:57:38.067Z","issue":"issue-a079fc8e6a0c","run_id":"20261129_005539","journal":"logs/2026-11-29/20261129_005539/dev-loop/events.jsonl","journal_lines":{"over_budget":1008,"reviewer_wake":1007},"over_budget_events_for_wait":1,"reviewer_wakes_for_wait":1,"wake":"wake-4d950bd764d2","wake_queued_utc":"2026-11-29T04:58:41.013Z","wake_codex_launched_utc":"2026-11-29T04:58:52.810Z","wake_retry_utc":"2026-11-29T05:00:24.155Z","wake_usable_opencode_utc":"2026-11-29T05:01:40.316Z","wake_attempts":2,"wake_dispatch_seconds":179.303,"wait_elapsed_seconds":61.109,"wait_budget_seconds":60.0,"wait_build_id":"2026-11-29T00:39:01.809092Z","wait_build_id_kind":"exe_artifact_not_dll_attempt","wait_generation":882,"in_flight_generation":883,"in_flight_build_attempt_id":"game-dll-20261129T045738228480Z-ab9596","build_outcome":"success","build_total_seconds":83.891,"compiled":2,"skipped":653,"compile_seconds":47.844,"link_seconds":19.938,"slowest_compile_seconds":44.576,"build_note_expected_seconds":60.0,"postmortem_class":"over","postmortem_overrun_seconds":23.891,"mean_host_cpu_percent":74.325,"peak_host_cpu_percent":97.2,"minimum_available_memory_bytes":2152624128,"resource_sampling_status":"captured","resource_sampling_errors":[],"resource_alignment":"unavailable","unavailable_fields":["matched_prebuild_resource_baseline","host_commit_charge_and_limit","journal_aligned_live_mode_workload_and_frame_tick_metrics"],"reason_readable":false,"why_missing":false,"routed_defects":["issue-9a4503f6ed68","issue-136d4553ff92","issue-6e08d89b55e3","issue-84c584957e65"],"duplicate_wait_issue":false,"fix_claimed":false}
