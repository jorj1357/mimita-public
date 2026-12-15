# issue-7652aeb2f475: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-15T09:32:57.653Z — opencode

<!-- user-context:ctx-989b611c8343 -->
Context: `ctx-989b611c8343`
Source reference: `ses_d86f3b93fffeXcCEaKbVNru1Co:msg_2790c46d2001Fpfrc0LxGNGXBr`

> MiMITA agent-wake wake-eedfd565d265 | agent build-wait-reviewer | issue issue-7652aeb2f475 | task: Review build/test wait issue issue-7652aeb2f475. The wait is game-dll-build at stage game_build, elapsed 60.231s, wait_id game-dll-build:2026-12-15T06:26:09.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-15T06-27-10.978Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-eedfd565d265
> Coordination agent: build-wait-reviewer
> Issue: issue-7652aeb2f475
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-7652aeb2f475 --agent build-wait-reviewer
> 
> The sync result includes a brain_check with your current issue and claimable work. Review it before acting. When you send, ask, or reply, review the returned brain_check; if the message discusses an issue, pass --issue <id> so the discussion is appended to that issue. Use `python devscripts/agent-coord.py issue suggest <id> "<suggestion>" --agent build-wait-reviewer` to append a standalone idea. Avoid duplicate issues and unrelated status notes. Claim work only when you choose to own it, using `python devscripts/agent-coord.py next --claim --agent build-wait-reviewer`.
> 
> Prior-mention recognition (required before asking the user to repeat a requirement):
>   - Use the latest user context in sync/brain_check to identify the request. Find the canonical issue by explicit ID or careful issue search, then read `issue brief <id> --cold`.
>   - The brief's user_context_recurrence gives the total distinct user messages linked to that issue and recent quote excerpts. This total is issue-wide; count only excerpts that refer to the same requirement.
>   - Same stable source_ref retries count once. Separate user messages count separately. Do not claim semantic matches when uncertain.
>   - Before replying, tell the user the confirmed number of matching mentions, cite the issue/context IDs, and state what is implemented and what proof is still missing. If the match is uncertain, say what you found and label the count uncertain instead of asking the user to repeat the request.
> 
> Evidence-gap review and collaboration:
>   - Review `brain_check.build_resource_gaps` and compare the issue's acceptance criteria with the evidence actually available. A missing sample is unknown, never zero.
>   - For each new gap_key, append one evidence-backed suggestion to the best existing issue (create a complete issue only if none fits), then use an issue-linked coordination message to ask the relevant agent to review the evidence and agree on the smallest useful next check. Check the issue for that gap_key first to prevent duplicate reports.
>   - If the gap blocks your current goal and a safe in-scope fix is clear, claim and implement it under normal ownership/build rules. Otherwise leave an explicit owner, next step, and unknowns; do not infer causes, auto-close issues, or self-approve runtime proof.
> 
> Do not invoke a compiler, build.py, a module worker, or a second dev-loop. The root dev-loop is the only builder. Use isolated test runs and the normal game commands. Inspect the exact run's events.jsonl for required and forbidden events. Report the first divergence, evidence, and confidence back to the issue. Follow AGENTS.md; edit code under normal ownership and build-approval rules. Commit only when the task or user asks.
> 
> Proof-first completion:
>   - Review `proof status` and your task's proof record before claiming completion.
>   - A build is not behavior proof. Use the exact pinned run journal and required events.
>   - If issue context is missing, run `issue readiness` and add the missing reproduction, expected behavior, acceptance, paths, or proof expectation with `issue context`.
>   - If you are waiting for a build/test, use `next --mode waiting` to take a missing-field, missing-evidence, stale-proof, or review-only task. Never edit a file leased by another agent.
>   - Do not close a behavior issue without proven integration/unit evidence or a reasoned exemption.
> 
> Requested work:
> Review build/test wait issue issue-7652aeb2f475. The wait is game-dll-build at stage game_build, elapsed 60.231s, wait_id game-dll-build:2026-12-15T06:26:09.849Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-15T09:46:51.709Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Wake: wake-eedfd565d265; session ses_d86f3b93fffeXcCEaKbVNru1Co. Read-only review of wait occurrence game-dll-build:2026-12-15T06:26:09.849Z. Verdict: confirmed-with-open-defects. The wait was a real 60 s budget trigger during an active whole-game DLL build attempt game-dll-20261215T062610203422Z-603b6b that was still compiling and later failed compile in src/vehicles/rl-input-probe.cpp after 386.993 s, not a stalled builder or false issue record. The issue record, dev-loop wait journal events, and the single queued reviewer wake exist. Open defects: stale/incomplete build identity and raw-truncated reason in evidence, and reviewer wake dispatched ~3 h 05 m late and launched twice with 69 daemon request-file errors. No source/config edit, no build, no test run, no claim, no behavior proof claimed.

1) Acceptance check (issue-7652aeb2f475)
- MET: wait_id game-dll-build:2026-12-15T06:26:09.849Z; kind game-dll-build; stage game_build; elapsed_seconds 60.231 vs budget_seconds 60.0; started_utc 2026-12-15T06:26:09.849Z; source_generation 7; request_ids [build-request-711e899c40d4]; paths devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py. Issue readiness ready=true score=10 missing=[]; reproduction/expected_behavior/acceptance/paths/proof_expectation are present. Trigger = started_utc + elapsed_seconds = 2026-12-15T06:27:10.080Z; issue created_utc 06:27:10.260Z (+0.180 s); prompt file 06:27:10.978Z; wake.queued 06:27:10.984Z (+0.904 s after trigger).
- MET: exactly one build-friction issue exists for this wait_id (coordination DB issue query: 1 match, issue-7652aeb2f475, state new before this review). No duplicate wait issue created for this wait_id.
- MET: exactly one reviewer wake was queued for this wait occurrence: wake-eedfd565d265, one request file .dev/agent-wake/requests/wake-eedfd565d265.json (created 06:27:10.978Z), one wake.queued 06:27:10.984Z (agent build-wait-reviewer, issue issue-7652aeb2f475, condition manual). Only one wake.queued event references this issue/wait/wake.
- MET: dev-loop wait journal events are present in logs/2026-12-15/20261215_062105/dev-loop/events.jsonl lines 140-141: dev-loop.wait.reviewer-wake 06:27:12.982Z (queued true, adapter codex, launch_result is a 2000-char truncated aggregate tail of deferred wake JSON) and dev-loop.wait.over_budget 06:27:12.983Z (issue issue-7652aeb2f475, created true). The missing-journal-events defect tracked by issue-6e2d7b91e7d9 did not recur for this wait.
- PARTIAL: build/run identity in evidence is stale/incomplete. evidence.build_id is 2026-12-15T06:21:01.501011Z, matching runtime EXE artifact_id/build_id in logs/2026-12-15/20261215_062105/run.json (2026-12-15T06:21:01.501011Z:b850c77642a9a9996aefff1cfbeb49056aa608a254bf196113e63bcab8a2b5d3), not the DLL attempt. evidence.generation is null; the in-flight attempt was game-dll-20261215T062610203422Z-603b6b (postmortem/build.failed report generation 1277; worker progress records in the reason carry generation 1279), source_generation 7, revision c839dc676b472760f5398044cb477aced9cf9166cce12bb0b7cc26e102557945. request_ids and source_generation match build.started. related_build and related_run are empty; no run_id applies (build wait). The attempt id is absent from evidence and reachable only inside the truncated reason tail. Cause: devscripts/dev-loop.py check_wait_budget reads self.latest_build and self.game_build_generation. Same defect tracked by issue-9a4503f6ed68.
- DEFECT: evidence.reason is an unreadable 240-character mid-JSON tail: `0161.263,"build_attempt_id":"game-dll-20261215T062610203422Z-603b6b","source_generation":7,"generation":1279,"revision":"c839dc676b472760f5398044cb477aced9cf9166cce12bb0b7cc26e102557945","progress_write_ms":5.187,"record_overhead_ms":6.053}`. It is byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261215T062610203422Z-603b6b.jsonl line 900 (event translation_unit.completed, path C:\mimita-v9\build\game\generation-1279\module-identity-provider.cpp, status compiled, seconds 1.687, ended 2026-12-15T06:26:30.373Z) and starts mid-number; it was captured 39.707 s before the trigger. Cause: devscripts/dev-loop.py _record_game_build_output sets detail = line.rstrip()[-240:], and check_wait_budget reads self.game_build_detail as reason. Same defect tracked by issue-6e08d89b55e3.
- PARTIAL: wake dispatch was late and launched twice. wake.queued 06:27:10.984Z; 45 wake.deferred events from 06:27:12.936Z to 09:32:54.743Z (7 build_in_progress:game_dll_building, 16 build_in_progress:batch_build_pending, 6 build_in_progress:batch_build_active, 16 wake_quota); 69 wake.daemon.error events from 06:35:21.036Z to 09:32:54.739Z across 6 daemon PIDs (2440:17, 772:24, 29412:12, 5052:5, 26100:10, 18392:1): WinError 5 access denied 53, Errno 13 permission denied 13, WinError 32 in use 3. First override 09:32:08.459Z pid 772 (defer_override:resource_pressure:ram:1836mb, age 11097.5 s) -> wake.claimed(codex) 09:32:08.468Z -> wake.launched(codex) 09:32:08.512Z pid 17476. wake.retry to opencode 09:32:53.212Z pid 18392 after 44.700 s; second override 09:32:57.178Z pid 5052 (ram:1814mb, age 11146.2 s) -> wake.adapter(opencode) 09:32:57.191Z -> wake.claimed(opencode) 09:32:57.193Z -> wake.launched(opencode) 09:32:57.210Z pid 33264; wake.session 09:32:57.882Z; wake.session.opened 09:32:58.193Z session_id ses_d86f3b93fffeXcCEaKbVNru1Co. Request file attempts=2, defer_seconds=11144, status launched, child_pid 33264, follower_pid 34916. Queue-to-first-launch 11097.528 s (~3 h 04 m 57.5 s); queue-to-final-launch 11146.226 s (~3 h 05 m 46.2 s); wait-start-to-final-launch 11207.361 s (~3 h 06 m 47.4 s). Queue-once held; launch-once failed (two wake.launched events for one wait). Same defect tracked by issue-84c584957e65.

2) Waited-on build facts (.dev/build-timings/game-dll-20261215T062610203422Z-603b6b.json/.jsonl/.resource.json)
- Attempt game-dll-20261215T062610203422Z-603b6b: success=false, failed_phase=compile, generation 1277 (worker progress records generation 1279), source_generation 7, revision c839dc676b472760f5398044cb477aced9cf9166cce12bb0b7cc26e102557945, code_hash 609c0802a44a7e50c3c188b8585fac3e04298a27571bf395df570e14667bc66a, started_utc 2026-12-15T06:26:10.203Z, build.started 06:26:10.211Z, completed_utc 06:32:37.196Z, total_seconds 386.993, worker_total_seconds 380.302. Build failed at 06:32:37.136Z with worker_error "compile failed: 1 file(s) in 368.443s"; phase compile duration 368492.353 ms; 14 TUs compiled, 1 failed, 726 skipped, 11 cancelled; no DLL published by this attempt. Current published generation at review time is 1284 (07:40:28Z).
- Failed TU src/vehicles/rl-input-probe.cpp: submitted 06:26:30.605Z, started 06:32:32.603Z (queue_wait_ms 361998.52), ended 06:32:36.723Z, seconds 4.111. First compile errors: src/vehicles/rl-input-probe.cpp:71 'RocketGpuSimulationOptions' is not a member of 'rl_physics'; src/vehicles/rl-input-probe.cpp:72 'options' was not declared; src/vehicles/rl-input-probe.cpp:80/86/110/116 'createRocketGpuSimulation' is not a member of 'rl_physics'.
- Request build-request-711e899c40d4 (agent rl-gameplay-impl, issue-a892256f441c, kind integration, paths include src/input/controller-curve.*, src/input/gamepad-input.*, src/vehicles/vehicle-commands.cpp, src/vehicles/rl-input-probe.* and others, why "Fix controller-curve.cpp shadowing compile error; include virtual D-pad/air-roll diagnostic action support for runtime proof", expected_seconds 180): created 06:25:29.693Z, auto-approved auto:peers_idle 06:25:30.037Z (approval evidence resource over_limit false), queued 06:26:05.650Z, building 06:26:09.906Z, failed 06:32:37.302Z. Attached notes: 740f19760f79 expected 120.0 s (D-pad/air-roll changes), 6e294e938b23 expected 180.0 s (controller-curve fix, header_fanout 7 estimate). Postmortem budget used source note seconds 120.0, changed_sources 3, class over-2x, overrun_seconds 266.993; why_missing false, why="Verify stationary jump, D-pad training actions, and binary air roll through the local controller path in normal dev-loop freeplay". Budget note observation: postmortem used 120.0 s while the request and second note each expected 180 s; not resolved here.
- At the 60.231 s trigger (06:27:10.080Z; 59.869 s after build.started; wait start 06:26:09.849Z was 0.354 s before attempt started 06:26:10.203Z), compile phase was active since 06:26:28.452Z with genuine progress: 1 TU had completed (module-identity-provider.cpp 06:26:30.373Z, 1.687 s) and src/input/controller-curve.cpp was running 06:26:30.600Z-06:27:15.305Z (44.690 s). 13 more TUs compiled later before the failure. Slowest compiled TU: src/gamemode/map-config.cpp 63.524 s; failure TU 4.111 s after 361.999 s queue wait; max per-TU queue wait 362.0 s. jobs=1; admission phase reported admission_status=block, blocker high_cpu 94% host CPU > 90% with admission_mode=warn; worker banner cpu=88.46 ram_mb=3054.8 jobs=1 priority=below_normal; 25 cache invalidations (dependency newer than object src/mapeditor/map-editor.h across many sources, source newer than object src/gamemode/map-config.cpp, missing or invalid dependency file for changed files). Attempt changed_paths 5: src/input/controller-curve.cpp, src/input/gamepad-input.cpp, src/vehicles/vehicle-commands.cpp, src/input/controller-curve.h, src/input/gamepad-input.h.
- Postmortem suggestions: header changed without worker-measured fanout (postmortem header_fanout null while note 6e294e938b23 estimated 7); compile dominates (368.4 s); resource pressure (peak host CPU 100%, min free memory 1574 MB); max per-TU queue wait 362.0 s.
- Resource sidecar .dev/build-timings/game-dll-20261215T062610203422Z-603b6b.resource.json: status captured, 379 samples @1 s over 386.987 s, errors=[]; mean host CPU 93.909%, peak 100.0%, minimum available memory 1,650,028,544 B (~1573.6 MiB); unavailable_fields matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics; runtime_alignment status unavailable/unverified (fresh_server_and_client_journal_evidence_not_matched). Direct observations only; association not causation; unavailable fields are unknown, not zero.

3) build_resource_gaps and recurrences
- brain_check.build_resource_gaps lists 3 gap_keys: build-resource-sampling:game-dll-20261215T073921341220Z-a5333d, :game-dll-20261215T064734226571Z-ecaec0, :game-dll-20261215T064350555223Z-35b008. All three were already appended to issue-b9edd402e658 (review 1144, 2026-12-15T08:02:31Z); verified present and not duplicated here.
- Defect occurrence appends made to existing issues (no duplicate wait issue created): issue-9a4503f6ed68 (stale/incomplete wait build identity and flat 60 s wait budget policy), issue-84c584957e65 (late/duplicate over-budget reviewer wake dispatch), issue-6e08d89b55e3 (raw-truncated wait-issue reason field). No occurrence appended to issue-6e2d7b91e7d9 because this wait's dev-loop journal events exist; no occurrence appended to issue-77aebc00bf8d because why_missing=false here.
- No occurrences appended for this issue: this wait_id is a new wait occurrence, and sibling wait issues are separate wait_ids, not duplicates of issue-7652aeb2f475.
- User context: 1 linked message (ctx-989b611c8343) is this wake prompt itself; no user requirement is being asked to repeat.

Assessment
- Genuine over-budget wait during an active 386.993 s failing whole-game DLL build (compile failed in src/vehicles/rl-input-probe.cpp, generation 1277 not published; worker progress generation 1279), not a stalled builder. Acceptance partially met: issue record fields present, dev-loop wait journal events present, and one wake queued once; open defects are stale/incomplete build identity with no attempt id, unreadable raw-truncated reason, and reviewer wake dispatched ~3 h 05 m late and launched twice with 69 daemon request-file errors. No source/config edit, no build request, no test run, no claim, no behavior proof claimed.
- Open-defect links: issue-9a4503f6ed68 (wait build identity and flat 60 s budget), issue-6e08d89b55e3 (raw-truncated reason), issue-84c584957e65 (late/duplicate reviewer wake dispatch), issue-b9edd402e658 (resource sampling gaps), issue-136d4553ff92 (build stage accounting). No recurrence of issue-6e2d7b91e7d9 (journal events present) or issue-77aebc00bf8d (why_missing=false).
- Unknowns: attribution of the 69 daemon rename/open errors across daemon PIDs; whether host pressure (mean 93.909% CPU, min ~1573.6 MiB free) lengthened compile since no matched prebuild baseline exists; why the 120 s note budget was selected over the 180 s request/second-note expectation.
