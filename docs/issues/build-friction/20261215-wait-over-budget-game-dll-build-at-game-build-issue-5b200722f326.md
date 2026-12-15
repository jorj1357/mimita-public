# issue-5b200722f326: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-15T08:46:23.067Z — opencode

<!-- user-context:ctx-ee457973374c -->
Context: `ctx-ee457973374c`
Source reference: `ses_d871e5eb9ffet1P4UyG6QyuYDs:msg_278e1a2100011iMP8r2YNH7Nw5`

> MiMITA agent-wake wake-5ec946d396c0 | agent build-wait-reviewer | issue issue-5b200722f326 | task: Review build/test wait issue issue-5b200722f326. The wait is game-dll-build at stage game_build, elapsed 60.313s, wait_id game-dll-build:2026-12-15T01:08:17.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-15T01-09-19.251Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-5ec946d396c0
> Coordination agent: build-wait-reviewer
> Issue: issue-5b200722f326
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-5b200722f326 --agent build-wait-reviewer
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
> Review build/test wait issue issue-5b200722f326. The wait is game-dll-build at stage game_build, elapsed 60.313s, wait_id game-dll-build:2026-12-15T01:08:17.537Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## User context

### 2026-12-15T08:46:23.082Z — opencode

<!-- user-context:ctx-6a684a81804b -->
Context: `ctx-6a684a81804b`
Source reference: `ses_d871e5ebaffeZV2l0mtSwaaYHi:msg_278e1a214001P8P3SQLrFjDp3C`

> MiMITA agent-wake wake-5ec946d396c0 | agent build-wait-reviewer | issue issue-5b200722f326 | task: Review build/test wait issue issue-5b200722f326. The wait is game-dll-build at stage game_build, elapsed 60.313s, wait_id game-dll-build:2026-12-15T01:08:17.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-15T01-09-19.251Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-5ec946d396c0
> Coordination agent: build-wait-reviewer
> Issue: issue-5b200722f326
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-5b200722f326 --agent build-wait-reviewer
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
> Review build/test wait issue issue-5b200722f326. The wait is game-dll-build at stage game_build, elapsed 60.313s, wait_id game-dll-build:2026-12-15T01:08:17.537Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-15T08:54:48.658Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Wake: wake-5ec946d396c0; session ses_d871e5ebaffeZV2l0mtSwaaYHi. Read-only review of wait occurrence game-dll-build:2026-12-15T01:08:17.537Z. Verdict: confirmed-with-open-defects. The wait was a real 60 s budget trigger during an 88.957 s successful whole-game DLL build (generation 1266 published), within the build note's 90 s expectation, not a stalled builder. The issue record and the single queued reviewer wake exist. Open defects: stale/incomplete build identity and raw-truncated reason in evidence, missing dev-loop wait journal events, and reviewer wake dispatched ~7 h 38 m late and launched twice with 134 daemon request-file errors. No source/config edit, no build, no test run, no claim, no behavior proof claimed.

1) Acceptance check (issue-5b200722f326)
- MET: wait_id game-dll-build:2026-12-15T01:08:17.537Z; kind game-dll-build; stage game_build; elapsed_seconds 60.313 vs budget_seconds 60.0; started_utc 2026-12-15T01:08:17.537Z; source_generation 0; request_ids [build-request-35b931d7abfd]; paths devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py. Issue readiness ready=true score=10 missing=[]; reproduction/expected_behavior/acceptance/paths/proof_expectation are present. Trigger timing: build.started 01:08:17.734Z; CoordStore coord.issue.opened 01:09:18.126Z (+60.589 s). Trigger was 01:08:17.537Z + 60.313 s = 01:09:17.850Z.
- MET: exactly one build-friction issue exists for this wait_id (CoordStore issue_list kind=build-friction, 1 match: issue-5b200722f326). No duplicate wait issue created for this wait_id.
- MET: exactly one reviewer wake was queued for this wait occurrence: wake-5ec946d396c0, one request file .dev/agent-wake/requests/wake-5ec946d396c0.json (created 01:09:19.251Z), wake.queued 01:09:19.258Z (+61.721 s from wait start), condition manual. Only one wake request references issue-5b200722f326.
- PARTIAL: build/run identity in evidence is stale/incomplete. evidence.build_id is 2026-12-14T02:38:11.339880Z, which matches the runtime EXE artifact_id/build_id in logs/2026-12-14/20261214_192338/run.json (2026-12-14T02:38:11.339880Z:fe20729322fd69c1435ef730ffac2577a8b9db2ec3ffa525a49d86dec3ba60b7), not the DLL attempt. evidence.generation is null and source_generation 0. The in-flight attempt was game-dll-20261215T010817726364Z-06d877 (generation 1266, revision e489bb70ca6e56ba6085ac9ff09256e72306078f29f06e146a2975f02f614425, request build-request-35b931d7abfd); its id appears nowhere in evidence and is reachable only by resolving request_ids against .dev/build-timings/. devscripts/dev-loop.py check_wait_budget (current lines ~4598-4610) still reads self.latest_build and self.game_build_generation, and game_build_generation is only assigned after success. There is no run_id (build wait). Same defect tracked by issue-9a4503f6ed68.
- DEFECT: evidence.reason is an unreadable 240-character mid-JSON tail: `ptimization\",\"raw\":\"tree strlen optimization           :   0.01 (  0%)   335k (  0%)\",\"wall_seconds\":0.01,\"wall_percent\":0,\"ggc\":{\"value\":335.0,\"unit\":\"k\",\"percent\":0}}],\"truncated\":true},\"progress_write_ms\":3.24,\"record_overhead_ms\":3.764}`. It is byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261215T010817726364Z-06d877.jsonl line 131 (event translation_unit.completed, wall_time 2026-12-15T01:08:38.016Z, path src/vehicles/rocketsim-backend.cpp, status compiled, duration 9272.022 ms). It was the last [GAME_FILE] output line before the wait trigger. Cause: devscripts/dev-loop.py _record_game_build_output sets detail = line.rstrip()[-240:] and check_wait_budget reads self.game_build_detail as reason. Same defect tracked by issue-6e08d89b55e3.
- MISSING: no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists for this wait_id in any retained journal. logs/2026-12-14 contains only run 20261214_192338 (run.json + server-01/, no dev-loop/ directory). Retained dev-loop journals under logs/2026-12-15 are 32 runs starting at 20261215_011315; there is no 20261215_010911 directory (the resource sidecar's runtime_alignment.run_id). devscripts/dev-loop.py record_runtime_event catches OSError and only prints, so the wait/wake runtime events were not persisted; the journal half of proof_expectation is missing. Same defect tracked by issue-6e2d7b91e7d9.
- PARTIAL: wake dispatch. wake-5ec946d396c0 deferred_utc 08:41:53.298Z, defer_seconds 27418, attempts 2. Wake events for this request: 1 wake.queued (01:09:19.258Z), 120 wake.deferred (mostly build_in_progress:batch_build_pending / game_dll_building, plus wake_quota), 134 wake.daemon.error on requests/wake-5ec946d396c0.json.tmp -> .json (WinError 5 access denied / WinError 32 in use), 3 wake.deferred.override, 3 wake.claimed (codex 08:31:02.615Z; opencode twice 08:46:21.771Z), 2 wake.launched (codex pid 18024 08:31:02.984Z; opencode pid 15216 08:46:21.965Z), 1 wake.failed (08:46:22.041Z), 1 wake.session.opened (08:46:29.886Z). Queue-to-final-launch 27,482.665 s (~7 h 38 m 3 s) from wake.queued; 27,484.386 s from wait start. Queue-once held; launch-once failed (two launches for one wait). Same defect tracked by issue-84c584957e65.

2) Waited-on build facts (.dev/build-timings/game-dll-20261215T010817726364Z-06d877.json and .jsonl)
- Attempt game-dll-20261215T010817726364Z-06d877 succeeded: started 2026-12-15T01:08:17.734Z, completed 01:09:46.577Z (ready_utc 01:09:46.665Z), total_seconds 88.957, worker_total_seconds 83.699, success=true, no_op=false; published generation 1266 DLL build\game\generation-1266\game-g1266.dll; revision e489bb70ca6e56ba6085ac9ff09256e72306078f29f06e146a2975f02f614425; changed_paths [src/vehicles/rocketsim-backend.cpp, src/vehicles/vehicle-system.cpp]; request build-request-35b931d7abfd (issue-30da01e20757, Newton), approval actor auto:no_response after 2 asks. Build note expected_seconds 90. Coord build requested 01:05:39.081Z, approved 01:07:57.863Z, queued 01:08:13.321Z, building 01:08:17.582Z, published 01:09:46.811Z.
- At the 60.313 s trigger (01:09:17.850Z) the build was active in changed_source_preflight: rocketsim-backend.cpp completed 01:08:38.016Z (9.272 s) and vehicle-system.cpp completed 01:09:27.991Z (49.976 s, queue_wait 9.278 s), so work was progressing and ~12.59 s of build remained before publish. Phase durations: changed_source_preflight 59.553 s, compile 10.226 s (postmortem compile total 60.569 s), object_cache_scan 3.142 s, link 3.709 s, coherence_validation 0.504 s, publish 0.604 s. Postmortem budget (derived for 2 changed sources) 11.0 s, class over-5x, overrun 77.957 s; why_missing=true; notes=[].
- Resource sidecar .dev/build-timings/game-dll-20261215T010817726364Z-06d877.resource.json: status captured, 89 samples @1 s over 88.953 s, errors=[]; mean host CPU 87.061%, peak 100.0%, minimum available memory 369,012,736 B (~351.9 MiB). runtime_alignment status mode_unverified (server mode vehicle_freeplay observed; client mode stale_or_unreported; run_id 20261215_010911). unavailable_fields: matched_prebuild_resource_baseline, host_commit_charge_and_limit, client_mode_independent_confirmation (unknown, not zero). Association only, not causation; do not attribute the build duration or wait overrun to host pressure without a matched baseline.
- Policy note: the flat 60 s wait budget fired for a whole-game DLL build whose approved note expected 90 s and which published at 88.957 s (1.043 s under its 90 s expectation, 28.957 s over the flat 60 s wait budget). That is wait-policy noise relative to expected duration and ongoing progress (vehicle-system.cpp compile in flight), not evidence of a stalled builder. Budget/identity policy remains tracked on issue-9a4503f6ed68 for the wait-policy/build owners; no code fix claimed by this review.

3) build_resource_gaps and evidence-gap review
- brain_check.build_resource_gaps listed three gap_keys: build-resource-sampling:game-dll-20261215T073921341220Z-a5333d, build-resource-sampling:game-dll-20261215T064734226571Z-ecaec0, build-resource-sampling:game-dll-20261215T064350555223Z-35b008. All three are already recorded on issue-b9edd402e658 (build-resource gap audit at 2026-12-15T08:03Z); checked and not duplicated here.
- The waited build game-dll-20261215T010817726364Z-06d877 has the same unavailable-field pattern in its resource sidecar (matched_prebuild_resource_baseline, host_commit_charge_and_limit, client_mode_independent_confirmation). This is a missing sample, not zero; the pattern is tracked on issue-b9edd402e658. No new gap_key duplicating that issue was appended.

4) Recurrences and dedup
- No occurrences appended for this issue: this wait_id is new. Sibling wait issues (for example issue-45f5bf93a98b wait game-dll-build:2026-12-14T23:07:37.135Z, issue-7a7a03997f2d wait game-dll-build:2026-12-14T23:05:14.129Z, issue-a7721ca1a394 wait game-dll-build:2026-12-14T23:01:33.940Z) are separate wait occurrences, not duplicates of this wait_id.
- User context: 2 linked messages (ctx-6a684a81804b, ctx-ee457973374c) are the same wake prompt from the two prompt-plugin sessions; no user requirement is being asked to repeat. Count for this requirement: 1 unique message (same quote_hash 3ae2abfe0d201da774140e3a8bde7c4b1f7559e93a489f56d2c32eb457bfec11) delivered twice by intake.

Assessment
- Genuine over-budget wait during a real successful whole-game DLL build (generation 1266, 88.957 s total) whose progress was live at trigger time, not a stalled builder. Acceptance partially met: issue record fields present but build_id/generation stale, reason unreadable, dev-loop wait journal events absent; reviewer wake queued exactly once but dispatched ~7 h 38 m late and launched twice. No source edit, no build request, no test run, no claim, no behavior proof claimed.
- Open-defect links: issue-9a4503f6ed68 (stale/incomplete wait build identity, flat 60 s budget policy), issue-6e08d89b55e3 (raw-truncated wait-issue reason field), issue-6e2d7b91e7d9 (missing dev-loop wait journal events), issue-84c584957e65 (late/duplicate over-budget reviewer wake dispatch), issue-b9edd402e658 (build resource sampling gaps).
- Unknowns: attribution of the 134 daemon request-file access-denied/in-use errors across daemon PIDs; whether host resource pressure (mean 87.06% CPU, minimum 369 MB available) lengthened compile, since no matched prebuild baseline exists; whether vehicle-system.cpp's 49.976 s compile reflects normal include/PCH cost or a split candidate (postmortem suggests inspecting it).

## Review (confirmed-with-open-defects)

### 2026-12-15T08:56:08.952Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Wake: wake-5ec946d396c0; session ses_d871e5ebaffeZV2l0mtSwaaYHi. Read-only review of wait occurrence game-dll-build:2026-12-15T01:08:17.537Z. Verdict: confirmed-with-open-defects. The wait was a real 60 s budget trigger during an 88.957 s successful whole-game DLL build (generation 1266 published), not a stalled builder. The issue record and the single queued reviewer wake exist. Open defects: stale/incomplete build identity and raw-truncated reason in evidence, missing dev-loop wait journal events, and reviewer dispatch ~7 h 37 m late with two wake.launched events and daemon request-file lock errors. No source/config edit, no build, no test run, no claim, no behavior proof claimed.

1) Acceptance check (issue-5b200722f326)
- MET: wait_id game-dll-build:2026-12-15T01:08:17.537Z; kind game-dll-build; stage game_build; elapsed_seconds 60.313 vs budget_seconds 60.0; started_utc 2026-12-15T01:08:17.537Z; source_generation 0; request_ids [build-request-35b931d7abfd]; paths devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py. Issue readiness ready=true score=10 missing=[]; reproduction/expected_behavior/acceptance/paths/proof_expectation are present. Estimated trigger 2026-12-15T01:09:17.850Z; issue created 01:09:18.126Z (~0.276 s later); wake.queued 01:09:19.258Z (~1.408 s later).
- MET: exactly one build-friction issue exists for this wait_id (coordination DB issue query, 1 match: issue-5b200722f326). No duplicate wait issue created for this wait_id.
- MET: exactly one reviewer wake was queued for this wait occurrence: wake-5ec946d396c0, wake.queued 2026-12-15T01:09:19.258Z, one request file .dev/agent-wake/requests/wake-5ec946d396c0.json, attempts=2, defer_seconds=27418, status launched, child_pid 15216.
- PARTIAL: build/run identity in evidence is stale/incomplete. evidence.build_id is 2026-12-14T02:38:11.339880Z, which matches the runtime EXE artifact_id in logs/2026-12-14/20261214_192338/run.json and logs/2026-12-15/20261215_021708/run.json, not the DLL attempt. evidence.generation is null while the in-flight attempt game-dll-20261215T010817726364Z-06d877 targeted generation 1266, source_generation 0, request build-request-35b931d7abfd. The attempt id does not appear in evidence; there is no run_id (build wait). The request id and source_generation do match.
- DEFECT: evidence.reason is an unreadable 240-character mid-JSON tail: `ptimization\",\"raw\":\"tree strlen optimization           :   0.01 (  0%)   335k (  0%)\",\"wall_seconds\":0.01,\"wall_percent\":0,\"ggc\":{\"value\":335.0,\"unit\":\"k\",\"percent\":0}}],\"truncated\":true},\"progress_write_ms\":3.24,\"record_overhead_ms\":3.764}`. It is byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261215T010817726364Z-06d877.jsonl line 131 (event translation_unit.completed, path src/vehicles/rocketsim-backend.cpp, wall_time 2026-12-15T01:08:38.016Z, status compiled, seconds 9.272). Captured ~39.8 s before the trigger. Same defect tracked by issue-6e08d89b55e3.
- MISSING: no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists for this wait_id in any retained journal. Scanned 115 events*.jsonl files under logs/: 0 hits for this wait_id or issue-5b200722f326. Only 29 retained dev-loop journals exist, earliest logs/2026-12-15/20261215_034100/dev-loop/events.jsonl (positive control: line 62 dev-loop.wait.over_budget for wait game-dll-build:2026-12-15T03:44:19.986Z, issue-d26c5dd08d8e). logs/2026-12-15 has no 01:09 run directory; only 20261215_011315_lab-human (server-01 only) and 20261215_014744 (client-01 only). .dev/dev-loop-console.log has 678 `unable to record launch evidence` lines (357 logs/2026-12-14/20261214_192338, 240 logs/2026-12-14/20261214_023816, 80 logs/2026-12-15/20261215_021708, 1 Errno 28 no space left). Same defect tracked by issue-6e2d7b91e7d9.
- PARTIAL: wake dispatch was 27,422.707 s (~7 h 37 m 2.7 s) late and spawned two wake.launched events (codex pid 18024, then opencode pid 15216); queue-once held, launch-once did not. Tracked by issue-84c584957e65.

2) Waited-on build facts (.dev/build-timings/game-dll-20261215T010817726364Z-06d877.json and .jsonl)
- Attempt game-dll-20261215T010817726364Z-06d877 succeeded: success=true, failed_phase="", worker_error="", started 2026-12-15T01:08:17.726Z, completed 2026-12-15T01:09:46.683Z, ready_utc 01:09:46.665Z, total_seconds 88.957, worker_total_seconds 83.699; published generation 1266 DLL build\\game\\generation-1266\\game-g1266.dll; revision e489bb70ca6e56ba6085ac9ff09256e72306078f29f06e146a2975f02f614425; code_hash b7574cba44896fdaf57ac09c6233a91c3b538e82bbff4dadb84e84c402b78f58; source_generation 0; request build-request-35b931d7abfd (approved auto:no_response 01:07:57.863Z, queued 01:08:13.321Z, building 01:08:17.582Z, terminal_status published 01:09:46.665Z); changed_paths [src/vehicles/rocketsim-backend.cpp, src/vehicles/vehicle-system.cpp]. Note build/game/generation-1266 is not retained on disk now (build/game lists generations 1280-1284); publish status comes from attempt/request metadata.
- At the 60.313 s trigger (01:09:17.850Z; 60.124 s after attempt start) changed_source_preflight (started elapsed 10.788 s) was in progress: src/vehicles/rocketsim-backend.cpp compiled 01:08:28.733Z-01:08:38.016Z (9.272 s), and src/vehicles/vehicle-system.cpp was still compiling (started 01:08:38.013Z, completed 01:09:27.991Z, 49.976 s, queue_wait 9.278 s). After the trigger the build spent ~10.1 s finishing that TU, then object_cache_scan 3.142 s, compile/module-identity-provider 10.226 s (TU 0.775 s), link 3.709 s, coherence_validation 0.504 s, publish 0.604 s; build.completed at 01:09:46.577Z elapsed 88.825 s. Genuine progress, not a stalled builder. Slowest compiles: vehicle-system.cpp 49.976 s, rocketsim-backend.cpp 9.272 s, module-identity-provider.cpp 0.775 s; compiled 3, skipped 745. Top-level phase_durations_ms: changed_source_preflight 59553.389, compile 10225.949, toolchain_setup 5408.974, link 3709.047, object_cache_scan 3142.148, publish 604.38, coherence_validation 503.723.
- Postmortem: build notes [] and why_missing=true, why empty, expected_seconds 0.0; derived budget class over-5x (derived 11.0 s, overrun 77.957 s). Suggestions: add --why to build-note, compile dominates (60.6 s; inspect src/vehicles/vehicle-system.cpp and top slowest TUs), resource pressure peak host CPU 100.0% / minimum free memory 352 MB. Missing --why recurrence also noted on issue-77aebc00bf8d.
- Resource sidecar captured: 89 samples @1 s, duration 88.953 s; mean host CPU 87.061%, peak 100.0%, minimum available memory 369,012,736 B (~351.9 MB); errors []; unavailable fields matched_prebuild_resource_baseline, host_commit_charge_and_limit, client_mode_independent_confirmation; runtime_alignment status mode_unverified / client_mode_unverified, reason fresh_authoritative_mode_missing_or_stale, run_id 20261215_010911; observed pair server_pid 27580 vehicle_freeplay (61 ticks, 0 NPCs, 1 player), client_pid 8412 FPS 194.476 (195 frames, 144 over budget, max 10.041 ms, p95 7.176 ms). Association only, not causation; live mode/workload not aligned in this record.
- Policy note: the flat 60 s wait budget fires for a healthy whole-game DLL build that finished at 88.957 s, and no note expectation was recorded (why_missing=true). The budget/identity policy is tracked on issue-9a4503f6ed68 and remains a decision for the wait-policy/build owners; no code fix is claimed by this review.

3) Wake dispatch facts (.dev/agent-wake/events.jsonl and .dev/agent-wake/requests/wake-5ec946d396c0.json)
- wake.queued 2026-12-15T01:09:19.258Z (agent build-wait-reviewer, issue issue-5b200722f326, condition manual); one queued wake, one request file; request shows attempts=2, defer_seconds=27418, child_pid 15216, claimed_utc 2026-12-15T08:46:21.768Z, launched_utc 08:46:21.923Z, session_id ses_d871e5ebaffeZV2l0mtSwaaYHi, status launched.
- 120 wake.deferred from 01:09:20.394Z to 08:41:53.301Z: 69 build_in_progress:batch_build_pending, 28 build_in_progress:game_dll_building, 16 wake_quota, 7 build_in_progress:batch_build_active.
- 134 wake.daemon.error events on requests/wake-5ec946d396c0.json.tmp/.json across 6 daemon PIDs (26100:30, 2440:27, 29412:26, 772:23, 18392:16, 5052:12): WinError 5 access denied 83, Errno 13 permission denied 26, WinError 32 in use 24, WinError 2 not found 1.
- 3 wake.deferred.override rows: 08:31:02.606Z pid 772 (defer_override:resource_pressure:ram:1790mb, age 26503.4 s); 08:46:21.744Z pid 5052 (ram:1788mb, age 27422.5 s); 08:46:21.751Z pid 18392 (ram:1790mb, age 27422.5 s).
- First launch: override 08:31:02.606Z -> wake.claimed(codex) 08:31:02.615Z -> wake.launched(codex) 08:31:02.984Z pid 18024. Then two wake.retry rows 08:31:47.942Z pid 5052 and 08:31:48.113Z pid 18392 to opencode. Second launch race at 08:46:21: two overrides, two wake.adapter, two wake.claimed(opencode) pids 5052 & 18392; wake.launched(opencode) 08:46:21.965Z pid 15216 from pid 18392; wake.failed 08:46:22.041Z pid 5052 WinError 32; four wake.session rows 08:46:23.401Z-23.557Z; wake.session.opened 08:46:29.886Z (session ses_d871e5ebaffeZV2l0mtSwaaYHi, attempts=1).
- Queue-to-first-launch 26,503.726 s (~7 h 21 m 43.7 s); queue-to-final-launch 27,422.707 s (~7 h 37 m 2.7 s); first-to-final 918.981 s. Two wake.launched events for one wait_id (queue-once held; launch-once failed). The waited-on build succeeded at 88.957 s and published generation 1266, so this is dispatch deferral/latency and duplicate launch, not a stalled build.

4) Recurrences appended (no duplicate wait issue created)
- issue-84c584957e65: late/duplicate over-budget reviewer wake dispatch.
- issue-6e08d89b55e3: raw-truncated wait-issue reason field.
- issue-6e2d7b91e7d9: missing dev-loop wait journal events.
- issue-9a4503f6ed68: stale/incomplete wait build identity and flat 60 s wait budget policy.
- issue-77aebc00bf8d: why_missing=true build postmortem occurrence.
- brain_check.build_resource_gaps has the same 3 current-build gap_keys already appended at 2026-12-15T08:02:31Z to issue-b9edd402e658 (build-resource-sampling:game-dll-20261215T073921341220Z-a5333d, :game-dll-20261215T064734226571Z-ecaec0, :game-dll-20261215T064350555223Z-35b008); checked and not duplicated here.
- Sibling wait occurrences around this time are separate wait_ids, not duplicates of issue-5b200722f326.

Assessment
- Genuine over-budget wait during a real successful whole-game DLL build (generation 1266 published at 88.957 s), not a stalled builder. Acceptance partially met: issue record fields present but build_id/generation are stale identity with no attempt id, reason is unreadable, dev-loop wait journal events are missing; reviewer wake was queued exactly once but dispatched ~7 h 37 m late and launched twice. No source/config edit, no build, no test run, no claim, no fix, no behavior proof claimed. Unknowns: attribution of the 134 daemon rename/open errors, and whether host pressure (mean 87.06% CPU, min 351.9 MB) lengthened compile (no matched prebuild resource baseline).

## Agent suggestion

### 2026-12-15T08:58:04.653Z — build-wait-reviewer

Clarification to reviewer 1178 (this session ses_d871e5eb9ffe...): request build-request-35b931d7abfd records expected_seconds=90 and why 'Default RL profiles to RocketGPU without env override; client mirror identity; fail visible on init failure' from Newton for issue-30da01e20757, so the build published generation 1266 at 88.957 s, 1.043 s under the request's 90 s expectation; the attempt postmortem still shows notes [] why_missing=true expected_seconds 0.0 because no build-note was attached. The flat 60 s wait budget therefore fired 28.957 s before the request expectation elapsed. Also, two concurrent reviewer sessions processed this same wake: ses_d871e5ebaffe... (review 1177) and ses_d871e5eb9ffe... (review 1178); both confirm the same open defects. Read-only correction; no fix claimed.
