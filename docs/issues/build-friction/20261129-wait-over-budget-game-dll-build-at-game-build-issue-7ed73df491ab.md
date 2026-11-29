# issue-7ed73df491ab: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-with-open-defects)

### 2026-11-29T05:01:52.044Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake-12009a96d600), read-only: no source edit, no build, no close, no self-approved runtime proof.

OBSERVED FACTS (direct)
1. Wait event: logs/2026-11-29/20261129_005539/dev-loop/events.jsonl:929 dev-loop.wait.over_budget, wall 2026-11-29T04:36:36.560Z, wait_id game-dll-build:2026-11-29T04:34:53.267Z, kind=game-dll-build, stage=game_build, elapsed=62.098s vs budget=60.0s, started_utc=04:34:53.267Z, created=true. Wait evidence: build_id=2026-11-29T00:39:01.809092Z, generation=880, source_generation=129, request_ids=["2026-11-29T04:34:52.710Z-1df3effd:mode3:game"]. Exactly one over_budget event exists for this wait_id in this run journal.
2. Exactly one reviewer wake for this occurrence: line 928 dev-loop.wait.reviewer-wake, wall 04:36:33.677Z, issue=issue-7ed73df491ab, wake=wake-12009a96d600, adapter=codex, queued=true. Wake timeline (.dev/agent-wake/events.jsonl): wake.queued 04:36:30.453Z; codex claimed/launched 04:36:33.335/04:36:33.403Z (pid 24452); codex process exited; wake.retry -> opencode 04:39:12.257Z; opencode claimed/launched 04:58:52.571/04:58:52.670Z (pid 26300, this session). Queue-to-usable opencode launch 1342.2s (~22.4 min).
3. The monitored attempt is game-dll-20261129T043453899119Z-612c95 (.dev/build-timings/game-dll-20261129T043453899119Z-612c95.json): request 2026-11-29T04:34:52.710Z-1df3effd:mode3:game, started 04:34:53.899Z, completed 04:37:11.401Z, total_seconds=137.516, generation=880, success=FALSE, failed_phase=resource_blocked. compiled=0, skipped=0.
4. Failure cause recorded on the attempt (direct quote): worker_error = "host resources are below one compile job: available_ram_mb=452.8, cpu_percent=98.4, reserve_mb=1024, per_job_mb=384. Free memory or wait for the resource gate; not starting a one-job crawl." This is a genuine resource-gate stall, not a long compile: the attempt never started a compile job.
5. Resource pressure during the attempt (postmortem.resource / resource_sampling): mean host CPU 97.64%, peak 100%, minimum available memory 89.3 MB, sample_count=65 at 1s. resource_sampling.status=partial with error "sampler background thread did not stop before timeout"; runtime_alignment.mode_match=false, status=unavailable. Values are correlation-only; no matched pre-build baseline, so host pressure is not proven causal (see gap note below).
6. Build why/note present (why_missing=false): agent rocket-rl-boost-smooth-proof, why="Gen 880 wall speed reached 23 m/s; the else branch kept adding 60 m/s^2 above the 10 m/s target", expected_seconds=120, changed src/vehicles/vehicle-system.cpp. postmortem.budget class="over", overrun_seconds=17.516. The attempt exceeded its own 120s build-note budget by 17.5s before the resource gate failed it.

ACCEPTANCE CHECK: wait_id, stage, elapsed, evidence and request_ids are present, and exactly one over_budget event and one reviewer-wake were emitted, so the "one visible issue + one reviewer wake per occurrence" core is MET. It is NOT fully met on the required build/run IDs and reason quality:
(a) evidence.build_id=2026-11-29T00:39:01.809092Z is the last EXE artifact (self.latest_build), not the DLL attempt game-dll-20261129T043453899119Z-612c95;
(b) no run_id, dev-loop journal path, or build-timing path is stored in evidence (run inferred here as 20261129_005539);
(c) evidence.reason is a raw truncated worker tail, the packet-codegen timing JSON "ms\": 14.917, \"reference_scan\": {...}, \"total_ms\": 508.056}", and does not name the actual resource_blocked stage;
(d) generation=880 DOES match the in-flight attempt this time (improvement over the stale 874/879 seen earlier).

DEFECTS (existing owners; no duplicate wait issue filed)
A. Flat 60s budget below normal game-DLL build duration: crossed at 62.098s while the attempt ran 137.516s and its own build-note budget was 120s. Routed to issue-9a4503f6ed68 (recurrence appended there).
B. Stale/incomplete build identity (EXE build_id, no run_id/attempt path in evidence). Routed to issue-136d4553ff92 / issue-6e08d89b55e3.
C. Unreadable/truncated reason field (raw worker tail, dev-loop.py:3130 detail=line.rstrip()[-240:], :3160 assign, :3912 reason). Routed to issue-6e08d89b55e3 (occurrence appended there).
D. Late wake dispatch: codex exit -> opencode retry -> usable ~22.4 min after queue. Routed to issue-84c584957e65 (occurrence appended there).
E. Resource-gate false "hang": the wait is real but the build was resource_blocked (available_ram_mb=452.8 < reserve 1024), so this occurrence is evidence for both the budget policy (A) and host resource pressure; resource-sampling gap key build-resource-sampling:game-dll-20261129T043453899119Z-612c95 lacks matched_prebuild_resource_baseline, host_commit_charge_and_limit, and journal_aligned_live_mode_workload_and_frame_tick_metrics.

NEXT DISCRIMINATING CHECKS: (1) per-kind budget from build-note expected_seconds + margin and/or one issue + one wake per run/batch instead of per wait_id (issue-9a4503f6ed68); (2) store the in-flight build_attempt_id, run_id, journal path and build-timing path in wait evidence instead of the EXE build_id (issue-136d4553ff92/6e08d89b55e3); (3) derive reason from the postmortem stage (resource_blocked) rather than the raw worker tail (issue-6e08d89b55e3); (4) fix wake fallback latency (issue-84c584957e65).

Conclusion: confirmed real over-budget wait; this one reflects a genuine host-resource-gate block (build FAILED resource_blocked, 0 TUs compiled) rather than a healthy-but-long build. Leave open under the routed defects; no duplicate wait issue; no source fix claimed; no runtime/behavior proof claimed.

Evidence JSON:
{"wait_id":"game-dll-build:2026-11-29T04:34:53.267Z","issue":"issue-7ed73df491ab","run_id":"20261129_005539","journal":"logs/2026-11-29/20261129_005539/dev-loop/events.jsonl","journal_lines":{"over_budget":929,"reviewer_wake":928},"over_budget_events_for_wait":1,"reviewer_wakes_for_wait":1,"wake":"wake-12009a96d600","wake_queued_utc":"2026-11-29T04:36:30.453Z","wake_codex_launched_utc":"2026-11-29T04:36:33.403Z","wake_retry_utc":"2026-11-29T04:39:12.257Z","wake_usable_opencode_utc":"2026-11-29T04:58:52.670Z","wake_dispatch_seconds":1342.2,"wait_elapsed_seconds":62.098,"wait_budget_seconds":60.0,"wait_build_id":"2026-11-29T00:39:01.809092Z","wait_build_id_kind":"exe_artifact_not_dll_attempt","wait_generation":880,"in_flight_generation":880,"in_flight_build_attempt_id":"game-dll-20261129T043453899119Z-612c95","build_outcome":"failed","failed_phase":"resource_blocked","build_total_seconds":137.516,"compiled":0,"skipped":0,"worker_error":"host resources are below one compile job: available_ram_mb=452.8, cpu_percent=98.4, reserve_mb=1024, per_job_mb=384","peak_host_cpu_percent":100.0,"mean_host_cpu_percent":97.64,"minimum_available_memory_mb":89.3,"resource_sampling_status":"partial","resource_alignment":"unavailable","build_note_expected_seconds":120.0,"postmortem_class":"over","postmortem_overrun_seconds":17.516,"reason_readable":false,"why_missing":false,"routed_defects":["issue-9a4503f6ed68","issue-136d4553ff92","issue-6e08d89b55e3","issue-84c584957e65"],"duplicate_wait_issue":false,"fix_claimed":false}

## Context

### 2026-11-29T05:02:13.170Z — build-wait-reviewer

related_build: game-dll-20261129T043453899119Z-612c95
related_run: 20261129_005539
