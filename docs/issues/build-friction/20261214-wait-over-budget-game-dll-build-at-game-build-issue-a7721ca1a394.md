# issue-a7721ca1a394: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-15T08:03:16.164Z — opencode

<!-- user-context:ctx-4532400f082f -->
Context: `ctx-4532400f082f`
Source reference: `ses_d8745d863ffeHWg5Scv8f0jY9J:msg_278ba28a9001LpuQD54flulK1l`

> MiMITA agent-wake wake-d867c59e164a | agent build-wait-reviewer | issue issue-a7721ca1a394 | task: Review build/test wait issue issue-a7721ca1a394. The wait is game-dll-build at stage game_build, elapsed 60.096s, wait_id game-dll-build:2026-12-14T23:01:33.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-14T23-02-34.916Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-d867c59e164a
> Coordination agent: build-wait-reviewer
> Issue: issue-a7721ca1a394
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-a7721ca1a394 --agent build-wait-reviewer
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
> Review build/test wait issue issue-a7721ca1a394. The wait is game-dll-build at stage game_build, elapsed 60.096s, wait_id game-dll-build:2026-12-14T23:01:33.940Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-15T08:15:14.605Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Wake: wake-d867c59e164a; session ses_d8745d863ffeHWg5Scv8f0jY9J. Read-only review of wait occurrence game-dll-build:2026-12-14T23:01:33.940Z. Verdict: confirmed-with-open-defects. The wait was a real 60 s budget trigger during a 71.928 s successful whole-game DLL build (generation 1256 published), not a stalled builder. The issue record and the single queued reviewer wake exist. Open defects: stale/incomplete build identity and raw-truncated reason in evidence, missing dev-loop wait journal events, and reviewer dispatch ~9 h 0 m 40 s late with three wake.launched events (including two concurrent codex launches) and daemon request-file lock errors. No source/config edit, no build, no test run, no claim, no behavior proof claimed.

1) Acceptance check (issue-a7721ca1a394)
- MET: wait_id game-dll-build:2026-12-14T23:01:33.940Z; kind game-dll-build; stage game_build; elapsed_seconds 60.096 vs budget_seconds 60.0; started_utc 2026-12-14T23:01:33.940Z; source_generation 99; request_ids [build-request-fd7d1127c0bd]; paths devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py. Issue readiness ready=true score=10 missing=[]; reproduction/expected_behavior/acceptance/paths/proof_expectation are present. Trigger was 2026-12-14T23:02:34.036Z; CoordStore coord.issue.opened 2026-12-14T23:02:34.155Z (~0.119 s later).
- MET: exactly one build-friction issue exists for this wait_id (CoordStore issue_list kind=build-friction, 1 match: issue-a7721ca1a394). No duplicate wait issue created for this wait_id.
- MET: exactly one reviewer wake was queued for this wait occurrence: wake-d867c59e164a, wake.queued 2026-12-14T23:02:34.919Z, one request file .dev/agent-wake/requests/wake-d867c59e164a.json, attempts=2, defer_seconds=32437, status launched.
- PARTIAL: build/run identity in evidence is stale/incomplete. evidence.build_id is 2026-12-14T02:38:11.339880Z, which matches the runtime EXE artifact_id/build_id in logs/2026-12-14/20261214_192338/run.json (2026-12-14T02:38:11.339880Z:fe20729322fd...), not the DLL attempt. evidence.generation is 1255 (the previous published generation) while the in-flight attempt was game-dll-20261214T230134499881Z-0221e2, generation 1256, source_generation 99, request build-request-fd7d1127c0bd. The attempt id does not appear anywhere in evidence except inside the truncated reason tail. dev-loop.py check_wait_budget (lines 4599-4613) reads self.latest_build and self.game_build_generation; game_build_generation is only set after success (dev-loop.py:3750). There is no run_id (build wait).
- DEFECT: evidence.reason is an unreadable 240-character mid-JSON tail: `1.843,"build_attempt_id":"game-dll-20261214T230134499881Z-0221e2","source_generation":99,"generation":1256,"revision":"783431506ddc3a21b77c4327d5cc437468863b78457a153c63972f7bbd874d97","progress_write_ms":13.997,"record_overhead_ms":15.095}`. It is byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261214T230134499881Z-0221e2.jsonl line 905 (event translation_unit.completed, wall_time 2026-12-14T23:02:28.613Z, path src/terminal/rl-lab-commands.cpp, elapsed_ms 54101.843, duration_ms 13481.763, queue_wait_ms 16992.235, sequence 746, status compiled). Set by dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] (lines 3542/3572) and read at check_wait_budget line 4605. Same defect tracked by issue-6e08d89b55e3.
- MISSING: no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists for this wait_id in any retained journal. Scanned all 110 events*.jsonl files under logs/: 0 hits for this wait_id or issue id. logs/2026-12-14 contains only run dir 20261214_192338 (run.json + server-01/, no dev-loop/ directory). Retained dev-loop journals are 29 files under logs/2026-12-15 runs starting 20261215_034100. .dev/dev-loop-console.log has 678 `unable to record launch evidence` lines, including 357 naming 20261214_192338\dev-loop; line 701223 shows [DEV CONTROL] request=2026-12-14T23:01:33.648Z-79a12580 action=agent-build immediately followed by line 701224 [DEV GAME] published: published generation 1256. record_runtime_event (dev-loop.py:2683-2708) catches OSError and only prints, so the wait/wake runtime events were dropped; the journal half of proof_expectation is missing. Same defect tracked by issue-6e2d7b91e7d9.
- PARTIAL: wake dispatch was 32,439.839 s (~9 h 0 m 39.8 s) late and spawned three wake.launched events (codex pid 16672, codex pid 11072, then opencode pid 32536); queue-once held, launch-once did not. Tracked by issue-84c584957e65.

2) Waited-on build facts (.dev/build-timings/game-dll-20261214T230134499881Z-0221e2.json and .jsonl)
- Attempt game-dll-20261214T230134499881Z-0221e2 succeeded: started 2026-12-14T23:01:34.499Z, completed 23:02:46.427Z (ready_utc 23:02:46.408Z), total_seconds 71.928, worker_total_seconds 65.903; published generation 1256 DLL build\game\generation-1256\game-g1256.dll; revision 783431506ddc3a21b77c4327d5cc437468863b78457a153c63972f7bbd874d97; code_hash 5338b33c30d170cb5dd8703dd28a7aaa6d2fbf44688ef9c1423c29d0c9017953; source_generation 99; request build-request-fd7d1127c0bd; changed_paths [src/rl_lab/rl_lab_production.cpp, src/rl_lab/rl_lab_production.h]. Note attached: Chronos 2ce4268d829f (`Lab production adapter uses Atlas lab step ownership, owner state digest, diagnostics and native full-state initial load`, created 2026-12-14T23:01:07.647Z, expected_seconds 60.0, proof rl_lab.production_selftest.result with real RocketGPU backend and owner digest). Postmortem budget class over: expected_seconds 60.0 (source note), overrun 11.928 s.
- At the 60.096 s trigger (23:02:34.036Z) the build was inside the compile phase's nested link.input_verify subphase (started 23:02:28.648Z, completed 23:02:38.693Z, 10.045 s), ~12.39 s before terminal completion/publish. Measured phases: compile 45.136 s (worker compile_seconds 35.068 s, module_identity_provider 4.285 s, nested link.input_verify 10.045 s), object_cache_scan 5.972 s (worker object_scan 5.873 s), toolchain_setup 6.789 s (dependency.rocketsim_static 3.797 s, dependency.rocketgpu_cpu 2.354 s), link 5.572 s (link.lld_linker 5.485 s), publish 0.983 s, coherence_validation 0.723 s, identity_and_cache 0.112 s, identity_provider_source_generation 0.021 s, vendor_compile 0.015 s. Worker compiled 3 TUs (743 skipped), jobs=1; capacity changed 2->1 at 23:01:53.793Z reason host_saturated_aggressive_jobs (available_ram_mb 2950.3, cpu_percent 98.72). Slowest TUs: src/rl_lab/rl_lab_production.cpp 16.979 s (queue_wait 0.57 ms), src/terminal/rl-lab-commands.cpp 13.482 s (queue_wait 16.992 s), module-identity-provider.cpp 3.996 s (queue_wait 12.0 ms). Max per-TU queue wait 16.992 s. Postmortem suggestion: `Resource pressure: peak host CPU 100.0%, minimum free memory 1395 MB. Move concurrent builds/tests off the critical path or schedule off-peak.`
- Resource sidecar captured: 72 samples @1 s, duration 71.921 s; mean host CPU 92.947%, peak 100.0%, minimum available memory 1,463,054,336 B (~1395.3 MB); unavailable fields matched_prebuild_resource_baseline, host_commit_charge_and_limit, client_mode_independent_confirmation; runtime_alignment mode_unverified (run_id 20261214_230140, client_pid 30212, server_pid 5348, server mode vehicle_freeplay, client FPS 146.79). Association only, not causation; live mode/workload not aligned in this record.
- Policy note: the flat 60 s wait budget fires for an active whole-game DLL build whose approved note expected 60 s and which published 11.928 s over that expectation; this is wait-policy noise relative to expected duration and work still progressing (compile/link input verify), not evidence of a stalled builder. The budget/identity policy is tracked on issue-9a4503f6ed68 and remains a decision for the wait-policy/build owners; no code fix is claimed by this review.

3) Wake dispatch facts (.dev/agent-wake/events.jsonl and .dev/agent-wake/requests/wake-d867c59e164a.json)
- wake.queued 2026-12-14T23:02:34.919Z (agent build-wait-reviewer, issue issue-a7721ca1a394, condition manual); one queued wake, one request file, attempts=2, defer_seconds=32437, child_pid 32536, launched_utc 2026-12-15T08:03:14.758Z, session ses_d8745d863ffeHWg5Scv8f0jY9J.
- 145 wake.deferred from 2026-12-14T23:02:36.377Z to 2026-12-15T07:55:40.162Z: 84 build_in_progress:batch_build_pending, 42 build_in_progress:game_dll_building, 12 wake_quota, 7 build_in_progress:batch_build_active.
- 226 wake.daemon.error events on requests/wake-d867c59e164a.json.tmp/.json from 2026-12-14T23:04:29.793Z to 2026-12-15T08:03:14.720Z across 6 daemon PIDs (26100:51, 2440:45, 5052:19, 18392:21, 772:54, 29412:36): WinError 5 access denied 125, Errno 13 permission denied 55, WinError 32 in use 44, WinError 2 not found 2.
- First override burst 2026-12-15T07:47:27.473-478Z (three daemons 26100/29412/2440, defer_override:resource_pressure:ram:2670mb, age 31492.6 s) -> three wake.claimed(codex) 07:47:27.485/486/490Z -> wake.launched(codex) 07:47:27.529Z pid 16672 (pid 2440) and 07:47:27.630Z pid 11072 (pid 29412), while pid 26100 hit wake.failed 07:47:27.530Z WinError 32 on the request rename -> wake.retry to opencode 07:48:13.462Z.
- Second override burst 2026-12-15T08:03:14.694/701/719Z (pids 772/2440/26100, defer_override:resource_pressure:ram:2709mb, age 32439.8 s) -> wake.adapter(opencode) 08:03:14.709Z pids 772/2440 and 08:03:14.726Z pid 26100 -> wake.failed 08:03:14.722Z pid 772 Errno 13 -> wake.claimed(opencode) 08:03:14.730Z pid 26100 -> wake.launched(opencode) 08:03:14.760Z pid 32536 <- wake.session 08:03:17.320/17.473Z -> wake.session.opened 08:03:18.197Z (session ses_d8745d863ffeHWg5Scv8f0jY9J, attempts=1).
- Queue-to-final-launch 32,439.839 s (~9 h 0 m 39.8 s); three wake.launched events for one wait_id (exactly-once queue held; exactly-one-launch failed, including two concurrent codex launches). The waited-on build succeeded at 71.928 s and published generation 1256, so this is dispatch deferral/latency, not a stalled build.

4) Recurrences appended (no duplicate wait issue created)
- issue-84c584957e65: late/duplicate over-budget reviewer wake dispatch.
- issue-6e08d89b55e3: raw-truncated wait-issue reason field.
- issue-6e2d7b91e7d9: missing dev-loop wait journal events.
- issue-9a4503f6ed68: stale/incomplete wait build identity and flat 60 s wait budget policy.
- brain_check.build_resource_gaps had the same 3 current-build gap_keys already appended at 2026-12-15T08:02:31Z to issue-b9edd402e658 (build-resource-sampling:game-dll-20261215T073921341220Z-a5333d, :game-dll-20261215T064734226571Z-ecaec0, :game-dll-20261215T064350555223Z-35b008); checked and not duplicated here.
- Sibling wait issues issue-a40d10ce2d06 (wait game-dll-build:2026-12-14T22:47:57.026Z) and issue-3015611ee20d (wait game-dll-build:2026-12-14T22:51:07.287Z) are separate wait occurrences, not duplicates of this wait_id.

Assessment
- Genuine over-budget wait during a real successful whole-game DLL build (generation 1256 published at 71.928 s, over its 60 s note expectation by 11.928 s), not a stalled builder. Acceptance partially met: issue record fields present but build_id/generation are stale identity with no attempt id, reason is unreadable, dev-loop wait journal events are missing; reviewer wake was queued exactly once but dispatched ~9 h 0 m late and launched three times. No source/config edit, no build, no test run, no claim, no fix, no behavior proof claimed. Unknowns: attribution of the 226 daemon rename/open errors, and whether host pressure (mean 92.95% CPU, min 1395 MB) lengthened compile (no matched prebuild resource baseline).
