# issue-4bc4d785837a: Wait over budget: exe-build at compiling

## Human report (verbatim, immutable)

> exe-build wait at compiling exceeded the wait budget


## Review (confirmed-with-open-defects)

### 2026-11-29T05:16:43.170Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake-6b071eb012b4), read-only: no source edit, no build request, no close, no self-approved runtime proof.

OBSERVED FACTS (direct)
1. Wait event exists exactly once: logs/2026-11-29/20261129_005539/dev-loop/events.jsonl:1016 dev-loop.wait.over_budget, wall 2026-11-29T05:00:24.409Z, wait_id exe-build:139:2026-11-29T04:59:18.426Z, kind=exe-build, stage=compiling, elapsed=60.047s vs budget=60.0s, started_utc=04:59:18.426Z, build_id=2026-11-29T00:39:01.809092Z, generation=139, source_generation=141, request_ids=["2026-11-29T04:59:17.379Z-be362f95:mode3:cold"], reason="compiling 0/45 [CXX] src\\network\\server-ice.cpp", created=true -> issue-4bc4d785837a. Exactly one over_budget event exists for this wait_id in this run journal.
2. Exactly one reviewer wake for this occurrence: line 1015 dev-loop.wait.reviewer-wake, wall 05:00:24.337Z, issue=issue-4bc4d785837a, wake.queued=true, adapter=codex. The embedded launch_result is a truncated slice of a DIFFERENT wake's prompt (issue-review-sweeper / issue-abac88bacd0d), the known 'agent-wake.py run --once drain-tail' misattribution (devscripts/build_friction.py:244-246), tracked on issue-84c584957e65.
3. The waited-on EXE build is genuine and succeeded: line 1019 dev-loop.build.completed, artifact=2026-11-29T05:00:29.382620Z, source_generation start=139 end=141 (source_changed_during_build=true), duration_seconds=71.093, build_script_seconds=59.047, setup=0.453, post_build=7.328, artifact_validation=0.641, artifact_publish=0.234, source_identity_start=1.594, publish=6.359, unattributed=2.671. This is a cold mode3 EXE target that compiles 45 TUs; the reason shows it was at 0/45 (server-ice.cpp) when the 60s budget was crossed while compile ran ~59s and total ~71s. Healthy long build, not a stall.
4. Resource sidecar exe-build-20261128T235918-b459ac60: status=captured, 57 samples @1s, mean_host_cpu=80.407%, peak_host_cpu=98.7%, minimum_available_memory_bytes=887,250,944 (~846 MiB). runtime_alignment=unavailable (fresh server/client journals not matched); unavailable_fields=[matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics]. Peak CPU pressure is real but not proven causal because there is no matched pre-build baseline; absence is unknown, not zero.
5. Wake dispatch timeline (.dev/agent-wake/events.jsonl, wake-6b071eb012b4): wake.queued 05:00:19.796Z; codex claimed/launched 05:00:24 (pid 33320) then exited; wake.retry 05:01:40 switched to opencode; opencode claimed/launched 05:12:36.344/05:12:36.363 (pid 30344, this reviewer). Queue-to-usable = 736.567s (~12m17s), ABOVE the <=5 min target. One wake.queued but two wake.launched events for one wake id (codex primary + opencode fallback). The opencode fallback sat ~11 min after wake.retry -> the no-daemon-drains-fallback pattern, not a stalled build.
6. Duplicate issue risk: this is a new auto-created issue for a new wait_id, not a duplicate of an existing issue; no duplicate issue filed by this review.

ACCEPTANCE CHECK
- Issue carries wait_id, stage, reason, elapsed, build/run IDs, evidence: mostly present and the reason is readable on this occurrence (names stage + current TU). Gaps: evidence.build_id is stale (the active/last EXE artifact, not the in-flight attempt exe-build-20261128T235918-b459ac60) and no run_id, build_attempt_id, dev-loop journal path, or build-timing path is stored in evidence.
- One issue + one over_budget + one reviewer-wake (one wake.queued) per occurrence: MET.
- Reviewer wake fires once but embeds a different wake's prompt (misattribution) and delivery took 736.6s (>5 min): NOT met on dispatch.
- Flat 60s budget below a genuine cold EXE compile (59.0s script / 71.1s total): the wait is a legitimate duration crossing, not an avoidable stall.

DEFECTS (existing owners; no duplicate wait issue filed)
A. Flat 60s budget below a genuine cold mode3 EXE build (45 TUs, compile 59.047s, total 71.093s): routed to issue-136d4553ff92 (build stage accounting/speed) and the wait-policy umbrella issue-9a4503f6ed68. A sibling game-dll occurrence was appended there at ~05:04; this exe-build variant is noted here rather than duplicated.
B. Stale/incomplete wait build identity (evidence.build_id=2026-11-29T00:39:01.809092Z is the prior EXE artifact, not this attempt; no run_id/attempt id/journal path): routed to issue-136d4553ff92.
C. Late + duplicate reviewer-wake dispatch and wake-record misattribution for this occurrence (736.6s > 5 min; embedded issue-review-sweeper prompt): occurrence appended to issue-84c584957e65.
D. Unreadable/truncated reason: NOT reproduced on this exe-build occurrence (reason is a readable "compiling 0/45 ... server-ice.cpp"). Contrast noted for issue-6e08d89b55e3; no occurrence appended there.
E. Resource-sampling gaps (three unavailable fields; no matched pre-build baseline; min free memory ~846 MiB, lower than the sibling's ~2.05 GiB): routed to issue-136d4553ff92.

NEXT DISCRIMINATING CHECKS: (1) derive per-kind budget from build-note expected_seconds + margin and/or one issue+wake per run/batch instead of per wait_id (issue-9a4503f6ed68); (2) store the in-flight build_attempt_id, generation, run_id, journal path and build-timing path in wait evidence instead of the last EXE artifact (issue-136d4553ff92); (3) keep a running wake daemon or drain with a bounded retry/timeout so the opencode fallback launches within <=5 min and the reviewer-wake event embeds its own wake id (issue-84c584957e65); (4) capture a matched pre-build host baseline plus commit charge/limit (issue-136d4553ff92).

Conclusion: confirmed real over-budget wait on a healthy cold EXE build (71.1s); one-issue/one-wake core met; the wait is a budget-policy crossing, not a stall. Dispatch missed the <=5 min target (736.6s) and the wake record is misattributed; identity is stale. No source fix claimed; no runtime/behavior proof claimed.

Evidence JSON:
{"wait_id":"exe-build:139:2026-11-29T04:59:18.426Z","issue":"issue-4bc4d785837a","run_id":"20261129_005539","journal":"logs/2026-11-29/20261129_005539/dev-loop/events.jsonl","journal_lines":{"over_budget":1016,"reviewer_wake":1015,"exe_build_completed":1019},"over_budget_events_for_wait":1,"reviewer_wakes_for_wait":1,"wake":"wake-6b071eb012b4","wake_queued_utc":"2026-11-29T05:00:19.796Z","wake_codex_launched_pid":33320,"wake_retry_utc":"2026-11-29T05:01:40","wake_usable_opencode_utc":"2026-11-29T05:12:36.363Z","wake_usable_opencode_pid":30344,"wake_attempts":2,"wake_launches_for_wake_id":2,"wake_dispatch_seconds":736.567,"wake_dispatch_target_seconds":300,"wake_dispatch_over_target":true,"wake_record_misattribution":"embedded issue-review-sweeper/issue-abac88bacd0d prompt instead of wake-6b071eb012b4","wait_elapsed_seconds":60.047,"wait_budget_seconds":60.0,"kind":"exe-build","stage":"compiling","reason_readable":true,"targets":["cold"],"compiled_tus":45,"exe_build_artifact":"2026-11-29T05:00:29.382620Z","exe_build_attempt_id":"exe-build-20261128T235918-b459ac60","build_outcome":"success","build_total_seconds":71.093,"build_script_seconds":59.047,"source_generation_start":139,"source_generation_end":141,"source_changed_during_build":true,"wait_build_id":"2026-11-29T00:39:01.809092Z","wait_build_id_kind":"prior_exe_artifact_not_in_flight_attempt","wait_generation":139,"mean_host_cpu_percent":80.407,"peak_host_cpu_percent":98.7,"minimum_available_memory_bytes":887250944,"resource_sampling_status":"captured","resource_alignment":"unavailable","unavailable_fields":["matched_prebuild_resource_baseline","host_commit_charge_and_limit","journal_aligned_live_mode_workload_and_frame_tick_metrics"],"unreadable_reason_reproduced":false,"routed_defects":["issue-136d4553ff92","issue-9a4503f6ed68","issue-84c584957e65","issue-6e08d89b55e3"],"duplicate_wait_issue":false,"fix_claimed":false}
