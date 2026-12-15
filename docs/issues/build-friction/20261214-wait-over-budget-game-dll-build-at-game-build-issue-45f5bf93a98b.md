# issue-45f5bf93a98b: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-15T08:16:41.291Z — opencode

<!-- user-context:ctx-b72b1026361b -->
Context: `ctx-b72b1026361b`
Source reference: `ses_d87398e0cffe7BtdQwJGOBNTZ4:msg_278c67204001IJmQZxgLtzXunk`

> MiMITA agent-wake wake-67473bc8064f | agent build-wait-reviewer | issue issue-45f5bf93a98b | task: Review build/test wait issue issue-45f5bf93a98b. The wait is game-dll-build at stage game_build, elapsed 60.742s, wait_id game-dll-build:2026-12-14T23:07:37.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-14T23-08-38.620Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-67473bc8064f
> Coordination agent: build-wait-reviewer
> Issue: issue-45f5bf93a98b
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-45f5bf93a98b --agent build-wait-reviewer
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
> Review build/test wait issue issue-45f5bf93a98b. The wait is game-dll-build at stage game_build, elapsed 60.742s, wait_id game-dll-build:2026-12-14T23:07:37.135Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-15T08:27:49.417Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Wake: wake-67473bc8064f; session ses_d87398e0cffeBtdQwJGOBNTZ4. Read-only review of wait occurrence game-dll-build:2026-12-14T23:07:37.135Z. Verdict: confirmed-with-open-defects. The wait was a real 60 s budget trigger during a 94.106 s successful whole-game DLL build (generation 1258 published, within its 150 s approved note budget), not a stalled builder. The issue record and the single queued reviewer wake exist. Open defects: stale/incomplete build identity and raw-truncated reason in evidence, missing dev-loop wait journal events, and reviewer dispatch ~9 h 08 m late with three wake.launched events and daemon request-file lock errors. No source/config edit, no build, no test run, no claim, no behavior proof claimed.

1) Acceptance check (issue-45f5bf93a98b)
- MET: wait_id game-dll-build:2026-12-14T23:07:37.135Z; kind game-dll-build; stage game_build; elapsed_seconds 60.742 vs budget_seconds 60.0; started_utc 2026-12-14T23:07:37.135Z; source_generation 109; request_ids [build-request-1e962cd09ace]; paths devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py. Issue readiness ready=true score=10 missing=[]; reproduction/expected_behavior/acceptance/paths/proof_expectation are present. Trigger 2026-12-14T23:08:37.877Z; CoordStore coord.issue.opened 2026-12-14T23:08:38.014Z (~0.137 s later).
- MET: exactly one build-friction issue exists for this wait_id (CoordStore issue query, 1 match: issue-45f5bf93a98b). No duplicate wait issue created for this wait_id.
- MET: exactly one reviewer wake was queued for this wait occurrence: wake-67473bc8064f, wake.queued 2026-12-14T23:08:38.624Z, one request file .dev/agent-wake/requests/wake-67473bc8064f.json, attempts=2, defer_seconds=32835, status launched, child_pid 3076.
- PARTIAL: build/run identity in evidence is stale/incomplete. evidence.build_id is 2026-12-14T02:38:11.339880Z, which matches the runtime EXE artifact_id in logs/2026-12-14/20261214_192338/run.json (2026-12-14T02:38:11.339880Z:fe20729322fd...), not the DLL attempt. evidence.generation is 1257 (the previous published generation) while the in-flight attempt was game-dll-20261214T230737536682Z-8e263d, generation 1258, source_generation 109, request build-request-1e962cd09ace. The attempt id does not appear anywhere in evidence (the reason tail is truncated after the attempt fields); there is no run_id (build wait). The request id and source_generation do match.
- DEFECT: evidence.reason is an unreadable 240-character mid-JSON tail: `ase\":\"TOTAL\",\"raw\":\"TOTAL                              :  31.80          669M\",\"wall_seconds\":31.8,\"wall_percent\":null,\"ggc\":{\"value\":669.0,\"unit\":\"M\",\"percent\":null}}],\"truncated\":false},\"progress_write_ms\":7.03,\"record_overhead_ms\":8.905}`. It is byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261214T230737536682Z-8e263d.jsonl line 897 (event translation_unit.completed, path src/engine/engine-tick-ui-hud.cpp, seconds 32.67, status compiled). Same defect tracked by issue-6e08d89b55e3.
- MISSING: no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists for this wait_id in any retained journal. Scanned 112 events*.jsonl files under logs/: 0 hits for this wait_id or issue id. logs/2026-12-14 contains only run dir 20261214_192338 (run.json + server-01/, no dev-loop/ directory). The 29 retained dev-loop journals are under logs/2026-12-15 runs starting 20261215_034100. .dev/dev-loop-console.log has 678 `unable to record launch evidence` lines, including `C:\\mimita-v9\\logs\\2026-12-14\\20261214_192338\\dev-loop\\events.jsonl`. Same defect tracked by issue-6e2d7b91e7d9.
- PARTIAL: wake dispatch was 32,882.102 s (~9 h 8 m 2.1 s) late and spawned three wake.launched events (codex pid 24228, codex pid 12932, then opencode pid 3076); queue-once held, launch-once did not. Tracked by issue-84c584957e65.

2) Waited-on build facts (.dev/build-timings/game-dll-20261214T230737536682Z-8e263d.json and .jsonl)
- Attempt game-dll-20261214T230737536682Z-8e263d succeeded: started 2026-12-14T23:07:37.536Z, completed 2026-12-14T23:09:11.637Z, total_seconds 94.106, worker_total_seconds 82.544; published generation 1258 DLL build\\game\\generation-1258\\game-g1258.dll; revision 6cdeb5315b0f05fe474efc151c8d6b4d2fa7d62cf5b870a419331adcf004c851; code_hash d13c98a8273de30d47efe70a377e6c9c68d708604f29efd8e1e035759daf8638; source_generation 109; request build-request-1e962cd09ace; changed_paths [src/engine/engine-tick-ui-hud.cpp, src/rl_lab/rl_lab_runtime_ui.cpp, src/terminal/rl-lab-commands.cpp]. Note attached: Chronos 0773f913942c (expected_seconds 150.0, why `Render real RocketGPU states in-game with tick display, play/pause/step/rewind/restart/take-control, and retest the production solver mechanics`). Postmortem budget class under: expected_seconds 150.0 (source note), overrun -55.894 s. The flat 60 s wait trigger fired although the build was within its approved note budget.
- At the 60.742 s trigger (23:08:38.278Z) the build was progressing inside compile: TU1 src/engine/engine-tick-ui-hud.cpp had completed at 23:08:34.130Z (32.67 s), TU2 src/rl_lab/rl_lab_runtime_ui.cpp completed at 23:08:47.522Z (13.386 s, queue_wait 32.706 s), TU3 src/terminal/rl-lab-commands.cpp completed at 23:08:57.375Z (9.853 s, queue_wait 46.097 s); module-identity-provider.cpp 2.892 s. Compile phase duration 64.619 s completed at elapsed 85.112 s, link 6.998 s, coherence_validation 0.318 s, publish 0.954 s, build.completed at elapsed 93.995 s (~33 s after trigger). Worker jobs=1; max per-TU queue wait 46.097 s. Top-level phase_durations_ms: compile 64618.642, toolchain_setup 5697.678, link 6998.292, object_cache_scan 3280.922, publish 954.146, coherence_validation 318.475, identity_and_cache 68.103, identity_provider_source_generation 25.996, vendor_compile 16.791. Postmortem suggestions: `Resource pressure: peak host CPU 100.0%, minimum free memory 782 MB. Move concurrent builds/tests off the critical path or schedule off-peak.` and `Max per-TU queue wait is 46.1s. The worker pool is starved or the build slot is contended; check jobs and concurrent runs.`
- Resource sidecar captured: 94 samples @1 s, duration 94.1 s; mean host CPU 92.868%, peak 100.0%, minimum available memory 820,342,784 B (~782.3 MB); unavailable fields matched_prebuild_resource_baseline, host_commit_charge_and_limit, client_mode_independent_confirmation; runtime_alignment mode_unverified (run_id 20261214_230719, client_pid 25488, server_pid 7672, server mode vehicle_freeplay, client FPS 130.17). Association only, not causation; live mode/workload not aligned in this record.
- Policy note: the flat 60 s wait budget fires for a healthy whole-game DLL build that finished at 94.106 s under a 150 s note expectation and was still compiling at trigger. The budget/identity policy is tracked on issue-9a4503f6ed68 and remains a decision for the wait-policy/build owners; no code fix is claimed by this review.

3) Wake dispatch facts (.dev/agent-wake/events.jsonl and .dev/agent-wake/requests/wake-67473bc8064f.json)
- wake.queued 2026-12-14T23:08:38.624Z (agent build-wait-reviewer, issue issue-45f5bf93a98b, condition manual); one queued wake, one request file, attempts=2, defer_seconds=32835, child_pid 3076, claimed_utc 2026-12-15T08:16:40.699Z, launched_utc 2026-12-15T08:16:40.724Z, session ses_d87398e0cffeBtdQwJGOBNTZ4.
- 156 wake.deferred from 2026-12-14T23:08:39.815Z to 2026-12-15T08:15:40.642Z: 94 build_in_progress:batch_build_pending, 42 build_in_progress:game_dll_building, 13 wake_quota, 7 build_in_progress:batch_build_active.
- 234 wake.daemon.error events on requests/wake-67473bc8064f.json.tmp/.json across 6 daemon PIDs (2440:71, 772:48, 29412:45, 26100:39, 5052:16, 18392:15): WinError 5 access denied 121, Errno 13 permission denied 63, WinError 32 in use 48, WinError 2 not found 2.
- First override 2026-12-15T07:47:27.546Z pid 26100 (defer_override:resource_pressure:ram:2670mb, age 31128.9 s) -> wake.claimed(codex) 07:47:27.557Z -> wake.launched(codex) 07:47:27.668Z pid 24228. Second override 08:15:55.435Z pid 5052 (ram:2739mb, age 32836.8 s) -> wake.claimed(codex) 08:15:55.450Z -> wake.launched(codex) 08:15:55.494Z pid 12932. Then wake.retry 08:16:40.551Z pid 772 to opencode -> override 08:16:40.692Z pid 29412 (ram:2648mb, age 32882.1 s) -> wake.adapter(opencode) 08:16:40.698Z -> wake.claimed(opencode) 08:16:40.701Z -> wake.launched(opencode) 08:16:40.726Z pid 3076 -> wake.session 08:16:42.168Z -> wake.session.opened 08:16:42.381Z (session ses_d87398e0cffeBtdQwJGOBNTZ4, attempts=1).
- Queue-to-first-launch 31,129.044 s (~8 h 38 m 49.0 s); queue-to-final-launch 32,882.102 s (~9 h 8 m 2.1 s); three wake.launched events for one wait_id (queue-once held; launch-once failed). The waited-on build succeeded at 94.106 s and published generation 1258, so this is dispatch deferral/latency and duplicate launch, not a stalled build.

4) Recurrences appended (no duplicate wait issue created)
- issue-84c584957e65: late/duplicate over-budget reviewer wake dispatch.
- issue-6e08d89b55e3: raw-truncated wait-issue reason field.
- issue-6e2d7b91e7d9: missing dev-loop wait journal events.
- issue-9a4503f6ed68: stale/incomplete wait build identity and flat 60 s wait budget policy.
- brain_check.build_resource_gaps has the same 3 current-build gap_keys already appended at 2026-12-15T08:02:31Z to issue-b9edd402e658 (build-resource-sampling:game-dll-20261215T073921341220Z-a5333d, :game-dll-20261215T064734226571Z-ecaec0, :game-dll-20261215T064350555223Z-35b008); checked and not duplicated here.
- Sibling wait occurrences around this time (e.g. issue-7a7a03997f2d, issue-a7721ca1a394) are separate wait_ids, not duplicates of issue-45f5bf93a98b.

Assessment
- Genuine over-budget wait during a real successful whole-game DLL build (generation 1258 published at 94.106 s, 55.894 s under its 150 s note expectation), not a stalled builder. Acceptance partially met: issue record fields present but build_id/generation are stale identity with no attempt id, reason is unreadable, dev-loop wait journal events are missing; reviewer wake was queued exactly once but dispatched ~9 h 8 m late and launched three times. No source/config edit, no build, no test run, no claim, no fix, no behavior proof claimed. Unknowns: attribution of the 234 daemon rename/open errors, and whether host pressure (mean 92.87% CPU, min 782 MB) lengthened compile (no matched prebuild resource baseline).
