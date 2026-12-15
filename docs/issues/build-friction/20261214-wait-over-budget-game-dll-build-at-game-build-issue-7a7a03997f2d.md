# issue-7a7a03997f2d: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-15T08:03:16.176Z — opencode

<!-- user-context:ctx-74b41f76f53f -->
Context: `ctx-74b41f76f53f`
Source reference: `ses_d8745d861ffepX370FoPXnU9So:msg_278ba28b5001Dc2ZIzp3eF8USS`

> MiMITA agent-wake wake-2e682ac89b9b | agent build-wait-reviewer | issue issue-7a7a03997f2d | task: Review build/test wait issue issue-7a7a03997f2d. The wait is game-dll-build at stage game_build, elapsed 60.257s, wait_id game-dll-build:2026-12-14T23:05:14.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-14T23-06-15.162Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-2e682ac89b9b
> Coordination agent: build-wait-reviewer
> Issue: issue-7a7a03997f2d
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-7a7a03997f2d --agent build-wait-reviewer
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
> Review build/test wait issue issue-7a7a03997f2d. The wait is game-dll-build at stage game_build, elapsed 60.257s, wait_id game-dll-build:2026-12-14T23:05:14.129Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-15T08:16:06.701Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Wake: wake-2e682ac89b9b; session ses_d8745d861ffepX370FoPXnU9So. Read-only review of wait occurrence game-dll-build:2026-12-14T23:05:14.129Z. Verdict: confirmed-with-open-defects. The wait was a real 60 s budget trigger during a 90.625 s successful whole-game DLL build (generation 1257 published), not a stalled builder. The issue record and the single queued reviewer wake exist. Open defects: stale/incomplete build identity and raw-truncated reason in evidence, missing dev-loop wait journal events, and reviewer dispatch ~8 h 57 m late with two wake.launched events and 232 daemon request-file errors. No source/config edit, no build, no test run, no claim, no behavior proof claimed.

1) Acceptance check (issue-7a7a03997f2d)
- MET: wait_id game-dll-build:2026-12-14T23:05:14.129Z; kind game-dll-build; stage game_build; elapsed_seconds 60.257 vs budget_seconds 60.0; started_utc 2026-12-14T23:05:14.129Z; source_generation 102; request_ids [build-request-b42f1c43819e]; paths devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py. Issue readiness ready=true score=10 missing=[]; reproduction/expected_behavior/acceptance/paths/proof_expectation are present. Issue opened 2026-12-14T23:06:14.548Z (coord.issue.opened in .dev/agent-coord/events.jsonl line 59516), 0.162 s after the trigger time 23:06:14.386Z.
- MET: exactly one build-friction issue exists for this wait_id (coord DB issues query, 1 match: issue-7a7a03997f2d). No duplicate wait issue created for this wait_id.
- MET: exactly one reviewer wake was queued for this wait occurrence: wake-2e682ac89b9b, wake.queued 2026-12-14T23:06:15.165Z (0.779 s after trigger), one request file .dev/agent-wake/requests/wake-2e682ac89b9b.json, attempts=2, defer_seconds=32217, status launched.
- PARTIAL: build/run identity in evidence is stale/incomplete. evidence.build_id is 2026-12-14T02:38:11.339880Z, which matches the runtime EXE artifact_id/build_id in logs/2026-12-14/20261214_192338/run.json (2026-12-14T02:38:11.339880Z:fe20729322fd...), not the DLL attempt. evidence.generation is 1256 (the last published generation before this build, per .dev/dev-loop-console.log lines 701224-701227) while the in-flight attempt was game-dll-20261214T230514486315Z-426067, generation 1257, source_generation 102, request build-request-b42f1c43819e. dev-loop.py check_wait_budget (lines 4602-4612) builds this record from self.game_build_detail/self.last_message, self.latest_build and self.game_build_generation; the attempt id appears in evidence only inside the truncated reason tail, with no structured build_attempt_id field and no run_id.
- DEFECT: evidence.reason is an unreadable 240-char mid-JSON tail from compiler output: `.782,"build_attempt_id":"game-dll-20261214T230514486315Z-426067",...,"record_overhead_ms":18.321}`. It is byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261214T230514486315Z-426067.jsonl line 901 (event translation_unit.completed, path build/game/generation-1257/module-identity-provider.cpp, sequence 746, ended 2026-12-14T23:06:09.774Z, elapsed_ms 55277.782). Same defect tracked by issue-6e08d89b55e3.
- MISSING: no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists for this wait_id or issue id in retained journals. Scanned all 110 events*.jsonl files under logs/: 0 hits for this wait_id or issue id. logs/2026-12-14 contains only run dir 20261214_192338 (run.json + server-01/, no dev-loop/ directory). The only retained-log mention of wake-2e682ac89b9b is logs/2026-12-15/20261215_044935/dev-loop/events.jsonl line 67, a reviewer-wake launch_result for a different wait_id listing this wake as deferred, not a wait event for this wait. record_runtime_event catches OSError and only prints, so the wait/wake runtime events were not recorded; the journal half of proof_expectation is missing. Same defect tracked by issue-6e2d7b91e7d9.
- PARTIAL: wake dispatch was late and launched twice (details in section 3). Tracked by issue-84c584957e65.

2) Waited-on build facts (.dev/build-timings/game-dll-20261214T230514486315Z-426067.json and .jsonl)
- Attempt game-dll-20261214T230514486315Z-426067 succeeded: started 2026-12-14T23:05:14.486Z (build.started event 23:05:14.496Z), completed 23:06:45.111Z, ready_utc 23:06:45.093Z, total_seconds 90.625, worker_total_seconds 82.679; published generation 1257 DLL build\game\generation-1257\game-g1257.dll; revision 609170d55517d9e312d7afb6a8e075ad910902567b09136f408fb78069002917; source_generation 102; request build-request-b42f1c43819e, requested 2026-12-14T23:05:08.445Z, approved 23:05:08.894Z auto:peers_idle, queued 23:05:14.127Z, building 23:05:14.218Z. changed_paths [src/rl_lab/rl_lab_production.cpp, src/vehicles/rocketsim-backend.cpp, src/vehicles/vehicle-render.cpp]. Note attached: Atlas 303297283676 (`Wait for networked ball entity before first RocketGPU client step; denser bounded layer trace sampling`, created 23:05:08.007Z, expected_seconds 120.0). Postmortem budget class under: expected_seconds 120.0 (note), overrun -29.375 s.
- At the 60.257 s trigger (23:06:14.386Z, 59.89 s after build.started) the build was in the compile phase (phase compile 23:06:08.701Z-23:06:18.736Z), 30.725 s before completion/publish. Measured phases: changed_source_preflight 38.622 s (23:05:26.513Z-23:06:05.135Z), compile phase 10.035 s / worker compile_seconds 39.716 s for 4 compiled TUs (742 skipped, jobs=1, pending_compile_tasks=0), link 24.252 s (lld_linker 24.252 s, input_verify 8.914 s), object_cache_scan 3.554 s, toolchain_setup 3.896 s (rocksim_static 2.032 s, rocketgpu_cpu 1.354 s), publish phase 680 ms (postmortem seconds.publish 0.605), coherence_validation 0.927 s, vendor_compile 11.6 ms, identity_and_cache 49 ms. Slowest TUs: src/rl_lab/rl_lab_production.cpp 14.164 s (queue_wait 0.422 ms), src/vehicles/vehicle-render.cpp 12.582 s (queue_wait 25.654 s), src/vehicles/rocketsim-backend.cpp 11.49 s (queue_wait 14.180 s), module-identity-provider 0.825 s. Max per-TU queue wait 25.654 s, mean 0.053 s. Postmortem suggestions: link is 24.3 s (check link_input_count/fewer or lighter object inputs or targeted link path); resource pressure peak host CPU 100.0%, minimum free memory 1926 MB (move concurrent builds/tests off critical path or schedule off-peak).
- Resource sidecar captured: 89 samples at 1 s over 90.619 s, 12 logical CPUs; mean host CPU 90.872%, peak 100.0%; minimum available memory 2,020,012,032 B (~1926.4 MiB); unavailable_fields matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics; runtime_alignment status unavailable (fresh_server_and_client_journal_evidence_not_matched). Association only, not causation; live mode/workload not aligned in this record.
- Policy note: the flat 60 s wait budget fires for an active whole-game DLL build whose approved note expected 120 s (actual 90.625 s < 120 s); this is wait-policy noise relative to expected duration, not evidence of a stalled builder. Budget/identity policy is tracked on issue-9a4503f6ed68 and remains a decision for the wait-policy/build owners; no code fix is claimed by this review.

3) Wake dispatch facts (.dev/agent-wake/events.jsonl and .dev/agent-wake/requests/wake-2e682ac89b9b.json)
- wake.queued 2026-12-14T23:06:15.165Z (agent build-wait-reviewer, issue issue-7a7a03997f2d, condition manual); one queued wake, one request file, attempts=2, defer_seconds=32217, child_pid 560, session_id ses_d8745d861ffepX370FoPXnU9So, session_matched_utc 2026-12-15T08:03:19.946Z.
- 160 wake.deferred: 96 build_in_progress:batch_build_pending, 45 build_in_progress:game_dll_building, 12 wake_quota, 7 build_in_progress:batch_build_active; first 2026-12-14T23:06:16.368Z, last 2026-12-15T07:55:40.185Z.
- 232 wake.daemon.error events on requests/wake-2e682ac89b9b.json.tmp/.json from 2026-12-14T23:07:46.602Z to 2026-12-15T08:03:02.808Z across 6 daemon PIDs (2440:54, 772:48, 29412:45, 26100:35, 18392:26, 5052:24): WinError 5 access denied 188, Errno 13 permission denied 30, WinError 32 in use 13, WinError 2 not found 1.
- 3 wake.deferred.override events at 2026-12-15T07:47:27.532/.533/.657Z (defer_override:resource_pressure:ram:2670mb, age_seconds 31272.4-31272.5) -> wake.claimed codex 07:47:27.542Z and 07:47:27.676Z; wake.failed 07:47:27.543Z Errno 13 permission denied requests/wake-2e682ac89b9b.json.tmp; wake.launched codex 07:47:27.971Z pid 3864; two wake.retry events 07:48:14.720Z and 07:48:14.982Z to opencode; wake.adapter opencode 08:03:14.732Z; wake.claimed opencode 08:03:14.736Z; wake.launched opencode 08:03:14.780Z pid 560; wake.session.opened 08:03:18.191Z (session ses_d8745d861ffepX370FoPXnU9So, attempts=1).
- Queue-to-first-launch 31,272.806 s (~8 h 41 m 12.8 s); queue-to-final-launch 32,219.615 s (~8 h 56 m 59.6 s); first-to-final-launch 946.809 s. Two wake.launched events exist for one wait_id: queue-once held, launch-once did not. The waited-on build succeeded at 90.625 s, so this is dispatch deferral/latency, not a stalled build.

4) Recurrences appended (no duplicate wait issue created)
- issue-84c584957e65: late/duplicate over-budget reviewer wake dispatch occurrence for this wake.
- issue-6e08d89b55e3: raw-truncated wait-issue reason field occurrence.
- issue-6e2d7b91e7d9: missing dev-loop wait journal events occurrence.
- issue-9a4503f6ed68: stale/incomplete wait build identity, flat 60 s wait budget policy, per-occurrence issue noise.
- Evidence-gap check: brain_check.build_resource_gaps listed three gap_keys (game-dll-20261215T073921341220Z-a5333d, game-dll-20261215T064734226571Z-ecaec0, game-dll-20261215T064350555223Z-35b008). All three were already recorded minutes earlier at 08:02-08:03Z in issue-b9edd402e658 review 1144 and issue-linked messages 6559 (to Atlas) and 6560 (to daily-review-20261214); verified present and not duplicated here. Missing fields remain unknown, not zero, and no pressure cause is inferred.
- Sibling wait issue issue-a7721ca1a394 (wait game-dll-build:2026-12-14T23:01:33.648Z) and reviewed siblings issue-3015611ee20d / issue-a40d10ce2d06 are separate wait occurrences, not duplicates of this wait_id.

Assessment
- Genuine over-budget wait during a real successful build (compile phase at trigger), not a stalled builder. Acceptance partially met: record fields present but build_id is the stale runtime EXE id with no structured attempt id, reason is unreadable, and dev-loop wait journal events are missing; reviewer wake was queued exactly once but dispatched ~8 h 57 m late and launched twice. No source/config edit, no build, no test run, no claim, no fix, no behavior proof claimed. Unknowns: attribution of the 232 daemon rename/open errors and whether host pressure lengthened the 90.625 s build (no matched prebuild baseline).
