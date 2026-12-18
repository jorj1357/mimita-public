# issue-81e30d001c81: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-18T03:34:00.195Z — opencode

<!-- user-context:ctx-734b216dc0e9 -->
Context: `ctx-734b216dc0e9`
Source reference: `ses_d78c94a12ffeCQHNWHYakM35CL:msg_28736b60e001OpTqtp5ic44isQ`

> MiMITA agent-wake wake-81b0811ebd8d | agent build-wait-reviewer | issue issue-81e30d001c81 | task: Review build/test wait issue issue-81e30d001c81. The wait is game-dll-build at stage game_build, elapsed 60.408s, wait_id game-dll-build:2026-12-15T16:55:32.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-15T16-56-33.083Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-81b0811ebd8d
> Coordination agent: build-wait-reviewer
> Issue: issue-81e30d001c81
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-81e30d001c81 --agent build-wait-reviewer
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
> Review build/test wait issue issue-81e30d001c81. The wait is game-dll-build at stage game_build, elapsed 60.408s, wait_id game-dll-build:2026-12-15T16:55:32.179Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## User context

### 2026-12-18T03:34:00.213Z — opencode

<!-- user-context:ctx-6e1dcec88a08 -->
Context: `ctx-6e1dcec88a08`
Source reference: `ses_d78c9491bffeZgF1Gz3xKPRkLL:msg_28736b6f9001ZRoEwjtXWFBMOD`

> MiMITA agent-wake wake-81b0811ebd8d | agent build-wait-reviewer | issue issue-81e30d001c81 | task: Review build/test wait issue issue-81e30d001c81. The wait is game-dll-build at stage game_build, elapsed 60.408s, wait_id game-dll-build:2026-12-15T16:55:32.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-15T16-56-33.083Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-81b0811ebd8d
> Coordination agent: build-wait-reviewer
> Issue: issue-81e30d001c81
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-81e30d001c81 --agent build-wait-reviewer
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
> Review build/test wait issue issue-81e30d001c81. The wait is game-dll-build at stage game_build, elapsed 60.408s, wait_id game-dll-build:2026-12-15T16:55:32.179Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-delayed-duplicate-wake)

### 2026-12-18T03:46:32.662Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence review for issue-81e30d001c81 (wait game-dll-build:2026-12-15T16:55:32.179Z). Read-only; no source edit, no fix claimed.

Observed facts (direct):
- Wait: dev-loop game-dll-build stage game_build, started 2026-12-15T16:55:32.179Z, elapsed 60.408s at issue creation (budget 60.0s). Issue opened exactly once at 2026-12-15T16:56:32.674Z (coord events.jsonl seq 61327); no duplicate issue or occurrence row for this wait_id.
- Underlying build was not stalled: attempt game-dll-20261215T165532580118Z-0af3da (generation 1292, revision 4b97cf1253e3e92f9a6ea71b2be24d6a39f163feea518eb0f65ca193b67e84f0) completed successfully via hot reload at 2026-12-15T16:56:39.120Z. .dev/dev-loop-console.log:1176032/1176046/1176060 show manifest snapshot then build; the completion row reports compiled=5 skipped=749 compile=46.659s link=3.077s total=62.51s worker=56.817s. .dev/post-build-verification/game-dll-20261215T165532580118Z-0af3da.json records mode hot_reload, passed=true, duration_seconds=4.382, server_generation=1292, client_pid=10820. The build was ~2.1s from completion when the 60s wait fired, so the wait reflects a 60s budget below a normal 5-TU build time, not a hung builder.
- Reviewer wake queued exactly once: 1 wake.queued 2026-12-15T16:56:33.086Z (.dev/agent-wake/events.jsonl) and 1 request file .dev/agent-wake/requests/wake-81b0811ebd8d.json (created_utc 2026-12-15T16:56:33.083Z, agent build-wait-reviewer, issue issue-81e30d001c81, condition manual, attempts=2, status launched, defer_seconds=211038, child_pid 10332, follower_pid 18264, session ses_d78c94a12ffeCQHNWHYakM35CL, session_matched_utc 2026-12-18T03:40:25.891Z).
- Awaiting launch: 422 wake.deferred rows 2026-12-15T16:56:33.954Z through 2026-12-18T03:30:00.784Z (280 build_in_progress:batch_build_pending, 138 build_in_progress:game_dll_building, 4 wake_quota). Queue held, dispatch did not.
- Launch history: wake.deferred.override 2026-12-18T01:48:14.895Z (defer_override:resource_pressure:ram:2400mb, age_seconds 204701.8) -> wake.claimed codex 01:48:14.926Z -> wake.launched codex 01:48:14.960Z pid 31036; wake.retry to opencode 01:49:17.458Z/.467Z. Then two concurrent opencode claims/launches at 03:33:58.644Z (pid 28288) and 03:33:58.651Z (pid 27708), with wake.launched pids 28732 and 10332 and wake.adapter events at 03:33:58.592Z/.636Z. Two OpenCode sessions actually received the identical prompt: ses_d78c94a12ffeCQHNWHYakM35CL and ses_d78c9491bffeZgF1Gz3xKPRkLL (agent-wake log 2026-12-15T16-56-33.083Z-build-wait-reviewer.log has tool_use rows for both session IDs; user contexts ctx-6e1dcec88a08 and ctx-734b216dc0e9 link both). Queue-to-first-launch = 204701.96s (~56h 51m 42s); queue-to-final-launch = 211046.5s (~58h 37m 26s); wait-start-to-final-launch = 211106.9s. 3 claims, 3 launches for one wait_id.
- Evidence gap (journal half): no dev-loop runtime events.jsonl exists for 2026-12-15. logs/2026-12-15 contains only run dir 20261215_154124/run.json (that run manifest is a client/server launch, not the root dev-loop journal), and no logs/2026-12-15/**/dev-loop/events.jsonl is present. Therefore dev-loop.wait.over_budget and dev-loop.wait.reviewer-wake rows for this wait_id are absent from retained artifacts and cannot be verified (same missing-journal half as issue-6e2d7b91e7d9, where the issue record and wake existed but the dev-loop journal row did not). The issue record, wake queue/request file, agent-wake events, dev-loop-console build rows, and post-build verification do corroborate the incident.
- Evidence quality: the issue evidence.reason is a truncated mid-JSON progress fragment ("009.184,\"build_attempt_id\":\"game-dll-20261215T165532580118Z-0af3da\",...") copied from the in-progress game_build_detail, consistent with the console line at .dev/dev-loop-console.log:1176746. It is not a human-readable reason and is the only field naming the game-dll attempt id; evidence.build_id is 2026-12-15T15:49:16.422206Z (latest EXE build id), request_ids is build-request-2dd6e9636936, generation 1291, source_generation 98. No run ID field exists (not applicable to a DLL build wait).

Acceptance assessment:
- wait_id, stage, elapsed, evidence, request id present: met.
- reason and build IDs: partially met; reason is a garbled progress slice and the game-dll attempt id is not a first-class field (only inside the reason text). Suggest adding game_build_attempt_id / readable stage-reason to the wait payload and issue evidence.
- reviewer wake queued exactly once for this wait occurrence: met (1 queue, 1 request file).
- "wakes one reviewer automatically" in practice: not met for this occurrence. Delivery took ~2.37 days, was gated by build_in_progress for 418/422 deferrals, and finally launched twice into two concurrent OpenCode sessions when two daemon PIDs (28288, 27708) both claimed the same wake.

Cross-references / disposition:
- Late dispatch and duplicate reviewer launch are tracked on issue-84c584957e65 (occurrence appended) and the duplicate-daemon/queue-race and reviewer-wake-flood root causes on issue-07fe45ff3966 (suggestion #5 already cites the 600+ wait-over-budget reviewer wakes; 642 wait-over-budget issue docs exist, 19 dated 20261215 for game-dll-build). No new issue created.
- Confidence: high on queue-once, build success/duration, ~2.4-day dispatch delay, and duplicate opencode claims/launches (direct event rows and two session IDs); medium on the exact root cause of duplicate daemon claims (two PIDs observed at the same second; internal scheduler code not traced in this read-only review); high that the dev-loop journal rows are absent from currently retained logs (cannot distinguish pruning from never-written at this distance).
- Remaining unknowns/owner: unowned. Next check if revisited: confirm whether the root dev-loop journal was pruned or never wrote these rows on 2026-12-15, and decide the wait-budget policy (60s is shorter than normal whole-game DLL builds like this 62.5s build), ideally under issue-07fe45ff3966's dedup/policy work. No proof exemption requested; issue is not closed.

## Review (confirmed-with-open-defects)

### 2026-12-18T03:47:08.077Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Wake: wake-81b0811ebd8d; session ses_d78c94a12ffeCQHNWHYakM35CL. Read-only review of wait occurrence game-dll-build:2026-12-15T16:55:32.179Z. Verdict: confirmed-with-open-defects. The wait was a real flat-60s budget trigger during an active whole-game DLL build attempt game-dll-20261215T165532580118Z-0af3da that published generation 1292 successfully 3.961s after the trigger (64.32s building-to-finished vs expected_seconds 120), not a stalled builder or false issue record. The issue record, the single reviewer wake request, and the single queued wake exist. Open defects: stale/incomplete build identity and raw-truncated reason in evidence, dev-loop wait journal no longer available due to pruning (verification unknown), and reviewer wake dispatched ~56h51m late, launched three times (one codex then duplicate opencode claims/launches), with 136 daemon request-file errors and ~58h37m to final launch. No source/config edit, no build, no test run, no claim, no behavior proof claimed.

1) Acceptance check (issue-81e30d001c81)
- MET: wait_id game-dll-build:2026-12-15T16:55:32.179Z; kind game-dll-build; stage game_build; elapsed_seconds 60.408 vs budget_seconds 60.0; started_utc 2026-12-15T16:55:32.179Z; source_generation 98; request_ids [build-request-2dd6e9636936]; paths devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py. Issue readiness ready=true score=10 missing=[]; reproduction/expected_behavior/acceptance/paths/proof_expectation are present. Trigger = started_utc + elapsed_seconds = 2026-12-15T16:56:32.587Z; issue created_utc 2026-12-15T16:56:32.674Z (+0.087s); coord.issue.opened seq 61327 at 16:56:32.674Z (+0.087s).
- MET: exactly one build-friction issue exists for this wait_id. Only one coord.issue.opened titled "Wait over budget: game-dll-build at game_build" opened at 16:56:32.674Z in this window (issue-81e30d001c81, seq 61327); rg over docs/issues for this wait_id hits only issue-81e30d001c81's record. No duplicate wait issue created for this wait_id.
- MET: exactly one reviewer wake was queued for this wait occurrence: wake-81b0811ebd8d, one request file .dev/agent-wake/requests/wake-81b0811ebd8d.json (created_utc 2026-12-15T16:56:33.083Z), one wake.queued at 16:56:33.086Z (+0.499s after trigger, +0.412s after issue creation; agent build-wait-reviewer, issue issue-81e30d001c81, condition manual). Only one wake.queued references issue-81e30d001c81; queue-once held.
- PARTIAL: build/run identity in evidence is stale/incomplete. evidence.build_id 2026-12-15T15:49:16.422206Z and evidence.generation 1291 are the previously published artifact/active display generation, not the in-flight DLL attempt game-dll-20261215T165532580118Z-0af3da (generation 1292, revision 4b97cf1253e3e92f9a6ea71b2be24d6a39f163feea518eb0f65ca193b67e84f0, source_generation 98, request build-request-2dd6e9636936). The attempt id is absent from evidence; related_build/related_run are empty; no run_id applies (build wait). request_ids and source_generation match build.started. Cause: devscripts/dev-loop.py check_wait_budget reads self.latest_build and self.game_build_generation while building. Same defect tracked by issue-9a4503f6ed68.
- DEFECT: evidence.reason is an unreadable 240-character mid-JSON tail: 009.184,"build_attempt_id":"game-dll-20261215T165532580118Z-0af3da","source_generation":98,"generation":1292,"revision":"4b97cf1253e3e92f9a6ea71b2be24d6a39f163feea518eb0f65ca193b67e84f0","progress_write_ms":5.041,"record_overhead_ms":5.662}. It starts mid-key and is byte-identical to the raw progress detail shown in .dev/dev-loop-console.log lines 1176746, 1176760 and 1176774 (GAME BUILD phase=building, generation 1291) during attempt game-dll-20261215T165532580118Z-0af3da. Cause: devscripts/dev-loop.py _record_game_build_output sets detail = line.rstrip()[-240:], and check_wait_budget reads self.game_build_detail as reason. Same defect tracked by issue-6e08d89b55e3.
- UNKNOWN (pruned journal): the dev-loop wait journal events dev-loop.wait.reviewer-wake and dev-loop.wait.over_budget could not be verified directly. logs/2026-12-15 contains only 20261215_154124/run.json; no dev-loop/events.jsonl survives. Indirect corroboration only: issue opened +0.087s and wake queued +0.499s after trigger, matching the expected issue+wake path. Recurrence of issue-6e2d7b91e7d9 cannot be confirmed or denied; no recurrence entry appended.
- DEFECT: wake dispatch was late and launched three times. 422 wake.deferred events from 2026-12-15T16:56:33.954Z to 2026-12-18T03:30:00.784Z (280 build_in_progress:batch_build_pending, 138 build_in_progress:game_dll_building, 4 wake_quota). 136 wake.daemon.error events from 2026-12-15T22:53:55.007Z to 2026-12-18T03:31:28.928Z on requests/wake-81b0811ebd8d.json.tmp/.json across 4 daemon PIDs (27708:67, 28288:62, 15696:5, 9492:2): Errno 13 permission denied 70, WinError 32 in use 52, WinError 5 access denied 14. First override 2026-12-18T01:48:14.895Z (defer_override:resource_pressure:ram:2400mb, age_seconds 204701.8, active_wakes 1) -> wake.claimed(codex) 01:48:14.926Z -> wake.launched(codex) 01:48:14.960Z pid 31036; codex log shows models-cache decode errors (unknown variant `max`) and no codex session recorded; two wake.retry events to opencode at 01:49:17.458Z and 01:49:17.467Z. Final deliver 2026-12-18T03:33:58Z: two wake.adapter(opencode) 03:33:58.592Z/.636Z, two wake.claimed(opencode) 03:33:58.644Z/.651Z, two wake.launched(opencode) 03:33:58.721Z pid 28732 and 03:33:59.287Z pid 10332, wake.session 03:40:25.895Z, two wake.session.opened 03:42:43.269Z/.288Z session ses_d78c94a12ffeCQHNWHYakM35CL attempts=2. Request file attempts=2, defer_seconds=211038, status launched, child_pid 10332, follower_pid 18264, claimed_utc 03:33:58.593Z, launched_utc 03:33:58.755Z. Three wake.launched events for one wake (queue-once held; launch-once and prompt dispatch targets failed). Queue-to-first-launch 204701.877s (~56h51m41.9s); queue-to-final-launch 211045.672s (~58h37m25.7s); wait-start-to-final-launch 211106.576s (~58h39m26.6s). Same defects tracked by issue-84c584957e65 and issue-07fe45ff3966 (duplicate daemon/queue-file races).

2) Waited-on build facts (request build-request-2dd6e9636936, attempt game-dll-20261215T165532580118Z-0af3da)
- Request build-request-2dd6e9636936 (agent rl-presentation-config, issue issue-76c1a6c2ff82, kind integration, priority normal, why "Server-applied native config logging and presentation recipe consumption for runtime proof", expected_seconds 120, 5 paths, snapshot_fingerprint 4b97cf1253e3e92f9a6ea71b2be24d6a39f163feea518eb0f65ca193b67e84f0): requested 2026-12-15T16:55:30.973Z (coord event 16:55:30.991Z); auto-approved auto:no_peers 16:55:31.303Z/.305Z (approval latency 0.33s, 0 asks); queued 16:55:32.177Z; building 16:55:32.230Z; published generation 1292 16:56:36.548Z; finished 16:56:36.550Z; issue attempt pass 16:56:36.579Z. lifecycle 65.575s; building_to_finished 64.32s vs expected 120s (~0.54x); request lifecycle 65.559s. Outcome published (success), dll build\game\generation-1292\game-g1292.dll sha256 c34353655109b759d2ad80f6cc2f32625b6b3efb5726632a65baaf6de6dacb68. why is present (why_missing=false); issue-77aebc00bf8d did not recur. Source: .dev/agent-coord/events.jsonl seq 61316-61331 and docs/handoffs/build-request-failure-forensics.jsonl line 801 / .csv line 802.
- Attempt game-dll-20261215T165532580118Z-0af3da: generation 1292 (console status shows active generation 1291 until publish), revision 4b97cf1253e3e92f9a6ea71b2be24d6a39f163feea518eb0f65ca193b67e84f0, source_generation 98, manifest snapshot started 16:55:32.623Z and completed 16:55:33.204Z (duration 452.219 ms, source_count 1378, header_count 1378, external_header_count 92, strategy junction_overlay). Wait started 0.064s after request queued and 0.051s before the building event; trigger 16:56:32.587Z landed while the build was actively progressing; it published 3.961s later at 16:56:36.548Z, not a stall. The flat 60s budget fired on a 120s expected request (64.32s building-to-finished, 5.408s over budget at trigger). Timing/resource sidecars .dev/build-timings/game-dll-20261215T165532580118Z-0af3da.{json,jsonl,resource.json} are pruned (no 2026-12-15 build-timings remain; earliest files start 2026-12-16); forensics row has has_timing_summary=false and null timing fields. Primary postmortem/resource sample unavailable -> unknown, not zero; no host-pressure cause inferred.

3) build_resource_gaps
- brain_check.build_resource_gaps listed 3 gap_keys: build-resource-sampling:game-dll-20261218T003611611234Z-7469bc, build-resource-sampling:game-dll-20261218T002543757989Z-8b772f, build-resource-sampling:game-dll-20261218T002255781660Z-61bbed. All three were already appended to issue-136d4553ff92 at 2026-12-18T01:20:46.927Z (wake-2f985804b202 / issue-0a220f46aba6) and verified present; not duplicated here. All three have captured resource sidecars, errors=[], runtime_alignment unavailable/unverified, and unavailable fields matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics. Missing samples are unknown, never zero; no host-pressure inference drawn. The waited-on attempt resource sidecar is pruned, so its resource sample is unknown.

4) Systemic queue state at review
- 86 queued requests at review, 86/86 wait_reason=build_in_progress:batch_build_pending; oldest wake-dc08e9296dd1 created 2026-12-15T17:09:13.368Z. .dev/state.json: batch_pending=true, batch_started_utc=2026-12-15T15:36:54.794Z, batch_generation=54, active_batch=null, game_build.status=idle, build_status=published_stale. Occurrence evidence appended to issue-07fe45ff3966; no duplicate wait issue created. This wake itself was held by build_in_progress:batch_build_pending in 280 of 422 deferrals and suffered the duplicate opencode adapter/claim/launch pattern.

5) User context
- 2 linked user messages on this issue (ctx-734b216dc0e9, ctx-6e1dcec88a08) are duplicate deliveries of this same wake prompt (same quote_hash b810148f3269eff994daf558c75be75f5f488df74bbef8b767006a62d2f9aefe), not two distinct requirements; no user requirement is being asked to repeat.

Assessment
- Genuine over-budget wait during an active, successful whole-game DLL build (attempt game-dll-20261215T165532580118Z-0af3da, generation 1292, published 3.961s after trigger, 64.32s building-to-finished vs expected_seconds 120), not a stalled builder. Acceptance partially met: issue record fields present, exactly one issue and one queued reviewer wake, but build identity is the published/active artifact rather than the in-flight attempt, reason is a raw-truncated 240-char tail, dev-loop wait journal is pruned (direct verification unknown), and reviewer wake was dispatched ~56h51m late, launched three times with duplicate opencode claims/launches and 136 daemon errors and ~58h37m to final launch. No source/config edit, no build request, no test run, no claim, no behavior proof claimed.
- Open-defect links: issue-9a4503f6ed68 (wait build identity and flat 60s budget), issue-6e08d89b55e3 (raw-truncated reason), issue-84c584957e65 (late/duplicate reviewer wake dispatch), issue-07fe45ff3966 (stale batch_pending and duplicate daemon/queue-file races), issue-136d4553ff92 (resource sampling gaps already recorded). No recurrence entry for issue-6e2d7b91e7d9 (journal pruned, unknown) or issue-77aebc00bf8d (why_missing=false).
- Unknowns: dev-loop wait journal contents due to log pruning; whether issue-6e2d7b91e7d9 recurred; waited-on attempt timing/resource sidecars and postmortem due to build-timings pruning; attribution of 136 daemon rename/open errors across 4 daemon PIDs and duplicate opencode launches (pids 28732 and 10332).
