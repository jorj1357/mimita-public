# issue-331459e884a6: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-legitimate-wait)

### 2026-12-01T19:27:57.862Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review by build-wait-reviewer, wake-6f677ebd3914 (session-4510c4b256e9), 2026-12-01. Read-only: no source edit, no build/test requested, no fix or closure claimed.

CONCLUSION
Not a hung build and not a duplicate. The wait fell during a legitimate, header-driven full rebuild. The waited-on attempt game-dll-20261201T184612010579Z-ee1ef4 ran 978.485s, compiled 350 of 659 TUs, and ended failed at link (undefined symbol vehiclePhysicsTraceEnabled()). At the 60.0s budget crossing it was mid-compile. The flat 60s budget sits far below the build note's 1080s expectation, so this occurrence is expected wait-policy noise, not a monitor defect. Record/wake are queued exactly once, but the record still carries the two known attribution defects: stale build/generation identity and an unreadable reason tail.

VERIFIED WAIT OCCURRENCE AND WAKE
- wait_id game-dll-build:2026-12-01T18:46:11.948Z; kind game-dll-build; stage game_build; elapsed 60.629s; budget 60.0s; started_utc 2026-12-01T18:46:11.948Z; request_ids [build-request-7542f523a20d]; source_generation 9; generation null (structured).
- Exactly one issue exists for this wait_id; not a duplicate. The nearest sibling (19:07:02.459Z, elapsed 60.963s) is a different wait_id for the later incremental attempt 028f7d and is its own issue.
- Exactly one reviewer wake: wake-6f677ebd3914. .dev/agent-wake/events.jsonl shows a single wake.queued at 18:47:13.861Z; claimed/launched on adapter codex at 18:47:32.727Z/827Z; codex exited and wake.retry fired 19:08:17.307Z; opencode fallback claimed/launched at 19:14:57.834Z/882Z. One queue entry, delivered about 27.7 minutes late by codex-to-opencode fallback. This review is that late delivery.

PINNED ATTEMPT EVIDENCE
- .dev/build-timings/game-dll-20261201T184612010579Z-ee1ef4.json: started 2026-12-01T18:46:12.010Z; completed 19:02:30.495Z; total_seconds 978.485; success false; failed_phase link; recorded generation 949; revision 0c6d6a153da0b4fd59ed6cc6522f9bd5479d97a481ffdef906d4589b4f4ab612; compiled 350; skipped 310; source_count 659.
- Phases: compile 956.484s, link 5.86s, object_scan 10.046s; queue_wait_max 937.6s, queue_wait_mean 470.5s.
- changed_paths include src/debug/structured-log.h (346 dependents) and src/vehicles/vehicle-types.h, i.e. a header-driven rebuild, not an idle or wedged worker.
- worker_error: undefined symbol vehiclePhysicsTraceEnabled(), referenced by physical-entity.cpp:2177/1072 and vehicle-system.cpp:4456. Build note f7d9f7ff9cbc (agent rl-event-trace-impl) expected_seconds 1080.
- Follow-up attempt game-dll-20261201T190702548487Z-028f7d (separate 60.963s wait) then built incrementally and succeeded as generation 952 in 64.25s (compile 36.765s, compiled 3). This confirms the 978s cost was the full 350-TU rebuild, not normal steady-state.

ACCEPTANCE CHECK
- wait_id, stage, elapsed, evidence present; readiness ready=true, missing=[].
- build/run IDs: gap. Structured evidence.build_id is the stale EXE artifact 2026-11-30T06:53:14.724296Z and generation is null; the in-flight attempt id ee1ef4, source_generation 9 and generation 951 appear only inside the truncated reason text, and that 951 disagrees with the attempt summary's recorded generation 949. First divergence: dev-loop _record_game_build_output keeps detail = last 240 chars of a raw worker row and check_wait_budget stores it as reason, while build_id/generation come from latest_build/game_build_generation rather than the in-flight attempt.
- reason: unreadable mid-JSON tail ("53156.0,"build_attempt_id":"game-dll-20261201T184612010579Z-ee1ef4",..."). Same root as issue-6e08d89b55e3; occurrence appended there.
- One reviewer wake for this occurrence: yes, exactly one queue entry (delivered late as above).

RESOURCE EVIDENCE AND GAP
- Direct observation, attempt ee1ef4 resource.json: mean_host_cpu_percent 99.123, peak_host_cpu_percent 100.0, minimum_available_memory about 130-136 MB, sample_count 851, status captured. Host CPU pressure during the compile is directly observed.
- brain_check build_resource_gaps gap_key build-resource-sampling:game-dll-20261201T184612010579Z-ee1ef4 (kind missing_build_resource_measurement, state completed) is therefore recorded once here. Unavailable fields: matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics. Because there is no matched baseline or journal-aligned live workload, I do not infer that host pressure caused the over-budget wait; the dominant measured cause is the 350-TU header rebuild itself.

RECOMMENDATION (not claimed)
- Systemic build-duration ownership stays with issue-136d4553ff92 (stage accounting) and issue-e044a931c54b (remove avoidable waits); reason/identity defect with issue-6e08d89b55e3.
- Do not change the 60s budget here; a measured per-class budget needs human approval.
- Keep in_review until a later over-budget wait records evidence.build_id/generation equal to the in-flight attempt (not the prior EXE artifact) and a human-readable reason.
- No source fix claimed. This is build-friction, not gameplay, so no runtime proof is required.

Confidence: high (pinned attempt JSON, build current.json/ready.json, one wake queue entry with lifecycle events, direct resource sample, issue dedupe).
