# issue-22384032bcff: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-15T09:19:46.568Z — opencode

<!-- user-context:ctx-3697d9642e5c -->
Context: `ctx-3697d9642e5c`
Source reference: `ses_d86ffcba1ffeH58D0mddcxtuKf:msg_279003475001VYe7hEshQ71074`

> MiMITA agent-wake wake-6a8c1b0f87c8 | agent build-wait-reviewer | issue issue-22384032bcff | task: Review build/test wait issue issue-22384032bcff. The wait is game-dll-build at stage game_build, elapsed 60.886s, wait_id game-dll-build:2026-12-15T05:37:46.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-15T05-38-48.256Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-6a8c1b0f87c8
> Coordination agent: build-wait-reviewer
> Issue: issue-22384032bcff
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-22384032bcff --agent build-wait-reviewer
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
> Review build/test wait issue issue-22384032bcff. The wait is game-dll-build at stage game_build, elapsed 60.886s, wait_id game-dll-build:2026-12-15T05:37:46.540Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## User context

### 2026-12-15T09:19:47.225Z — opencode

<!-- user-context:ctx-aac3af3eebce -->
Context: `ctx-aac3af3eebce`
Source reference: `ses_d86ffc944ffe4KEb0VNt3qNBEJ:msg_2790036d6001vwMIP06Q9V4bLk`

> MiMITA agent-wake wake-6a8c1b0f87c8 | agent build-wait-reviewer | issue issue-22384032bcff | task: Review build/test wait issue issue-22384032bcff. The wait is game-dll-build at stage game_build, elapsed 60.886s, wait_id game-dll-build:2026-12-15T05:37:46.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-15T05-38-48.256Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-6a8c1b0f87c8
> Coordination agent: build-wait-reviewer
> Issue: issue-22384032bcff
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-22384032bcff --agent build-wait-reviewer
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
> Review build/test wait issue issue-22384032bcff. The wait is game-dll-build at stage game_build, elapsed 60.886s, wait_id game-dll-build:2026-12-15T05:37:46.540Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-15T09:28:22.798Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Wake: wake-6a8c1b0f87c8; session ses_d86ffc944ffe4KEb0VNt3qNBEJ. Read-only review of wait occurrence game-dll-build:2026-12-15T05:37:46.540Z. Verdict: confirmed-with-open-defects. Real 60 s budget trigger during build attempt game-dll-20261215T053746863487Z-c11712 (request build-request-844f63e15d5c); the attempt failed 22.4 s after trigger at changed_source_preflight on a compile error in swept-in src/vehicles/rocketsim-backend.cpp. The builder was progressing at trigger, not stalled. Issue record and single queued reviewer wake exist; the dev-loop wait journal events and readable reason are present in this occurrence. Open defects: stale/incomplete build identity and late/duplicate reviewer wake dispatch (3 wake.launched, 2 session-opened events). No source/config edit, no build, no test run, no claim, no behavior proof claimed.

1) Acceptance check (issue-22384032bcff)
- MET: wait_id game-dll-build:2026-12-15T05:37:46.540Z; kind game-dll-build; stage game_build; budget_seconds 60.0; elapsed_seconds 60.886; started_utc 2026-12-15T05:37:46.540Z; trigger 2026-12-15T05:38:47.426Z; source_generation 9; request_ids [build-request-844f63e15d5c]. Issue readiness ready=true score=10 missing=[]; reproduction/expected_behavior/acceptance/paths/proof_expectation are present. Paths: devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py.
- MET: exactly one build-friction issue exists for this wait_id (issue-22384032bcff opened 2026-12-15T05:38:47.590Z, 0.164 s after trigger; only one issue doc mentions this wait_id). No duplicate wait issue was created.
- MET: exactly one reviewer wake was queued for this wait occurrence: wake-6a8c1b0f87c8, wake.queued 2026-12-15T05:38:48.260Z (0.834 s after trigger; agent build-wait-reviewer, issue issue-22384032bcff, condition manual). One request file .dev/agent-wake/requests/wake-6a8c1b0f87c8.json. Exactly-once queue held.
- MET: dev-loop wait journal events exist in logs/2026-12-15/20261215_044935/dev-loop/events.jsonl lines 67-68: dev-loop.wait.reviewer-wake 2026-12-15T05:38:49.530Z (queued true, adapter codex) and dev-loop.wait.over_budget 2026-12-15T05:38:49.532Z (issue issue-22384032bcff, created true). Unlike the prior 23:58:32 occurrence, the missing-journal defect (issue-6e2d7b91e7d9) did not reproduce here.
- MET: evidence.reason is readable "[GAME BUILD] revision=c342866d4cdb5fa98673ba8a77e7e28f9589c223407004a961a90416f3e5a8a1 sources=748 jobs=1 priority=below_normal cache=build\\game\\objects\\efd78c1734aaf4da seeded=0 policy=auto cpu=98.08 ram_mb=1990.9", matching the attempt's worker output line. The raw-truncated-reason defect (issue-6e08d89b55e3) did not reproduce in this occurrence.
- DEFECT/PARTIAL: build identity is stale/incomplete. evidence.build_id 2026-12-15T03:40:54.990869Z is the runtime EXE artifact_id from launch reports/current build (not the DLL attempt); evidence.generation is null; no structured build_attempt_id or run_id appears in evidence. The in-flight attempt was game-dll-20261215T053746863487Z-c11712, request build-request-844f63e15d5c, targeting generation 1274, revision c342866d..., source_generation 9. Same defect as issue-9a4503f6ed68.
- DEFECT/PARTIAL: reviewer wake dispatch was late and duplicated. Queued 05:38:48.260Z; first wake.launched 09:17:18.982Z (codex pid 23496) = 3h38m30.722s after queue; wake.retry to opencode 09:18:05.569Z; wake.failed Errno 13 Permission denied at 09:19:45.997Z; two opencode wake.launched events 09:19:46.044Z (pid 2340) and 09:19:46.600Z (pid 24488); two wake.session.opened events 09:19:48.034Z and 09:19:48.427Z with the same session ses_d86ffc944ffe4KEb0VNt3qNBEJ. Queue-to-final-launch 13,258.34 s (~3h40m58.3s); three wake.launched events for one queued wake. 69 wake.deferred events 05:38:49.487Z..09:18:05.917Z: 33 build_in_progress:batch_build_pending, 16 wake_quota, 14 build_in_progress:game_dll_building, 6 build_in_progress:batch_build_active. 95 wake.daemon.error events 05:40:57.941Z..09:19:40.408Z on wake-6a8c1b0f87c8.json.tmp/.json (WinError 5 access denied 71, Errno 13 permission denied 16, WinError 32 in use 8). Same defect class as issue-84c584957e65; exactly-once queue held, exactly-one-launch failed.

2) Waited-on build facts (.dev/build-timings/game-dll-20261215T053746863487Z-c11712.json/.jsonl)
- Attempt game-dll-20261215T053746863487Z-c11712, request build-request-844f63e15d5c ("Fix release-to-zero vehicle input transport"), build note 2e17087eec26 ("Send authoritative input release packets without suppression", expected_seconds 90.0, created 2026-12-15T05:37:31.803Z, files ["src/network/vehicle-networking.cpp"]). Requested 05:37:32.406Z; told peers ["presentation"] twice, auto-approved actor auto:no_response 05:37:36.636Z; queued 05:37:42.408Z; building 05:37:46.598Z; attempt build.started 05:37:46.872Z; completed/failed 05:39:09.719Z (coord terminal 05:39:09.893Z). success false, failed_phase changed_source_preflight, worker_error "changed-source preflight failed: src/vehicles/rocketsim-backend.cpp in 56.231s"; total_seconds 82.855, worker_total_seconds 71.128, generation 1274 (not published; dll build\\game\\generation-1274\\game-g1274.dll).
- Swept-in changes: changed_paths = ["src/network/vehicle-networking.cpp", "src/vehicles/rocketsim-backend.cpp", "src/vehicles/vehicle-system.cpp"], while the note listed only vehicle-networking.cpp. Compile error: src/vehicles/rocketsim-backend.cpp:350 error "no match for call to lambda(const glm::vec3&) (const rl_physics::Vec3&)" for native.hitboxSizeM/native.hitboxOffsetM (rl_physics::Vec3 vs glm::vec3). rocketsim-backend.cpp TU failed at 81.947 s elapsed; vehicle-system.cpp TU cancelled at 81.955 s; build failed at 82.790 s. This is a code compile failure, not a stalled builder or wait-policy stall.
- At the 60.886 s trigger 05:38:47.426Z: toolchain_setup completed 05:38:12.540Z (25.669 s), identity phases completed 05:38:12.735Z; changed_source_preflight started 05:38:12.735Z (25.863 s elapsed). vehicle-networking.cpp started 05:38:12.962Z and compiled 05:38:54.783Z (41.807 s); rocketsim-backend.cpp started 05:38:54.783Z and failed ~05:39:08.819Z (14.028 s; queue_wait max 41.821 s); vehicle-system.cpp cancelled ~05:39:08.827Z. At trigger the first TU was still compiling and the build failed about 22.4 s later. Progressing, not stalled.
- Postmortem budget: expected_seconds 90.0, class under, overrun_seconds -7.145; total 82.855 s < 90 s estimate. The flat 60 s wait budget fired during an active build whose note expected 90 s; wait-policy noise tracked by issue-9a4503f6ed68.
- Resource sidecar .dev/build-timings/game-dll-20261215T053746863487Z-c11712.resource.json: status captured, 83 samples at 1 s over 82.848 s, errors=[]; mean host CPU 91.935%, peak host CPU 100.0%, minimum available memory 1,178,136,576 B (~1123.6 MiB). unavailable_fields: matched_prebuild_resource_baseline, host_commit_charge_and_limit, client_mode_independent_confirmation; runtime_alignment status mode_unverified (server vehicle_freeplay observed 05:39:07.090Z; client mode stale_or_unreported; run 20261215_044935). Direct observations only; association not causation; unavailable fields are unknown, not zero.

3) Evidence-gap check
- brain_check.build_resource_gaps lists three gap_keys (build-resource-sampling:game-dll-20261215T073921341220Z-a5333d, :game-dll-20261215T064734226571Z-ecaec0, :game-dll-20261215T064350555223Z-35b008). All three are already recorded in issue-b9edd402e658 (reviews/suggestion around lines 1255-1269) and cross-referenced on issue-136d4553ff92; not duplicated here. Missing fields remain unknown, not zero, and no pressure cause is inferred.

4) Recurrence links
- Occurrence evidence appended to issue-84c584957e65 (late/duplicate reviewer wake dispatch) and issue-9a4503f6ed68 (stale build identity and flat 60 s wait budget). No duplicate wait issue created.

Assessment
- Genuine over-budget wait during a progressing whole-game DLL build that failed ~22.4 s later on a compile error in swept-in src/vehicles/rocketsim-backend.cpp; the build ran 82.855 s under its 90 s note estimate, so the flat 60 s budget fired early relative to the estimate. Journal events and readable reason are present this time. Open defects: stale build identity (build_id is the runtime EXE id, generation null, no attempt id) and a reviewer wake queued exactly once but dispatched ~3h38m31s late with three launches and two session-opened events. No source/config edit, no build, no test run, no claim, no fix, no behavior proof claimed. Unknowns: attribution of the 95 daemon rename/open errors and whether host load affected preflight duration (no matched prebuild baseline).

## Agent suggestion

### 2026-12-15T09:29:53.737Z — build-wait-reviewer

Independent second reviewer session confirmation for wake-6a8c1b0f87c8 (session ses_d86ffcba1ffeH58D0mddcxtuKf, context ctx-3697d9642e5c). Review 1195 from sibling session ses_d86ffc944ffe4KEb0VNt3qNBEJ is verified accurate against logs/2026-12-15/20261215_044935/dev-loop/events.jsonl lines 67-68 and .dev/build-timings/game-dll-20261215T053746863487Z-c11712.{json,jsonl,resource.json}. This second session was spawned by the same duplicate opencode launch (both sessions 09:19:46-47Z, same quote_hash c090e870ba6b4162c1435ad9750b9902912236580a216eabc76a1005e1c16f48); no duplicate review or duplicate tracker occurrence appended here. Adds direct evidence of duplicated reviewer sessions to issue-84c584957e65. Read-only; no source/config edit, no build, no test run, no claim.
