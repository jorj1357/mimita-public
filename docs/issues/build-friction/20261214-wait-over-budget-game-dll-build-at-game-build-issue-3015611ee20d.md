# issue-3015611ee20d: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-15T07:48:17.166Z — opencode

<!-- user-context:ctx-bd73f9973cf7 -->
Context: `ctx-bd73f9973cf7`
Source reference: `ses_d87538ecfffeQ09k1fZjT6jxjm:msg_278ac7143001gQKJLq5X5mP6tJ`

> MiMITA agent-wake wake-68fd43619553 | agent build-wait-reviewer | issue issue-3015611ee20d | task: Review build/test wait issue issue-3015611ee20d. The wait is game-dll-build at stage game_build, elapsed 60.961s, wait_id game-dll-build:2026-12-14T22:51:07.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-14T22-52-09.366Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-68fd43619553
> Coordination agent: build-wait-reviewer
> Issue: issue-3015611ee20d
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-3015611ee20d --agent build-wait-reviewer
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
> Review build/test wait issue issue-3015611ee20d. The wait is game-dll-build at stage game_build, elapsed 60.961s, wait_id game-dll-build:2026-12-14T22:51:07.287Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-15T08:01:37.053Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Wake: wake-68fd43619553; session ses_d87538ecfffeQ09k1fZjT6jxjm. Read-only review of wait occurrence game-dll-build:2026-12-14T22:51:07.287Z. Verdict: confirmed-with-open-defects. The wait was a real 60 s budget trigger during a 152.638 s successful whole-game DLL build (generation 1254 published), not a stalled builder. The issue record and the single queued reviewer wake exist. Open defects: stale/incomplete build identity and raw-truncated reason in evidence, missing dev-loop wait journal events, and reviewer dispatch ~8 h 56 m 7 s late with two wake.launched events and daemon request-file lock errors. No source/config edit, no build, no test run, no claim, no behavior proof claimed.

1) Acceptance check (issue-3015611ee20d)
- MET: wait_id game-dll-build:2026-12-14T22:51:07.287Z; kind game-dll-build; stage game_build; elapsed_seconds 60.961 vs budget_seconds 60.0; started_utc 2026-12-14T22:51:07.287Z; source_generation 92; request_ids [build-request-f0a4cca7d9ec]; paths devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py. Issue readiness ready=true score=10 missing=[]; reproduction/expected_behavior/acceptance/paths/proof_expectation are present. Issue opened 2026-12-14T22:52:08.381Z, ~0.13 s after the 60 s budget crossed (trigger 22:52:08.248Z).
- MET: exactly one build-friction issue exists for this wait_id (CoordStore issue_list kind=build-friction, 1 match: issue-3015611ee20d). No duplicate wait issue created for this wait_id.
- MET: exactly one reviewer wake was queued for this wait occurrence: wake-68fd43619553, wake.queued 2026-12-14T22:52:09.369Z, one request file .dev/agent-wake/requests/wake-68fd43619553.json, attempts=2, defer_seconds=32165.
- PARTIAL: build/run identity in evidence is stale/incomplete. evidence.build_id is 2026-12-14T02:38:11.339880Z, which matches the runtime EXE artifact_id/build_id in logs/2026-12-14/20261214_192338/run.json (2026-12-14T02:38:11.339880Z:fe20729322fd...), not the DLL attempt. evidence.generation is 1252 (the last published generation; predecessor attempt game-dll-20261214T224757326619Z-a58d12 failed in compile after 139.887 s) while the in-flight attempt was game-dll-20261214T225107583240Z-f9dcca, generation 1254, source_generation 92, request build-request-f0a4cca7d9ec. The attempt id does not appear anywhere in evidence. dev-loop.py check_wait_budget (lines 4599-4602) reads self.latest_build and self.game_build_generation; game_build_generation is only set after success (dev-loop.py:3750).
- DEFECT: evidence.reason is an unreadable mid-JSON tail from compiler output: `reason` length 240 starts `grated RA","raw":"integrated RA...` and ends `...progress_write_ms":6.536,"record_overhead_ms":8.604}`. It is byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261214T225107583240Z-f9dcca.jsonl line 907 (event translation_unit.completed, path src/terminal/rl-lab-commands.cpp, wall_time 2026-12-14T22:52:01.516Z, elapsed_ms 53925.041, queue_wait_ms 16419.5, sequence 743); set by dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] (line 3532/3572) and read at check_wait_budget line 4595. Same defect tracked by issue-6e08d89b55e3.
- MISSING: no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists for this wait_id in retained journals. Scanned all 104 events*.jsonl files under logs/: 0 hits for this wait_id or issue id. logs/2026-12-14 contains only run dir 20261214_192338 (run.json + server-01/, no dev-loop/ directory). .dev/dev-loop-console.log has 363 lines naming 20261214_192338\dev-loop and 697 `unable to record` lines; line 701218 shows [DEV CONTROL] request=2026-12-14T22:51:06.900Z-332858df action=agent-build immediately followed by line 701219 [DEV GAME] published: published generation 1254. record_runtime_event (dev-loop.py:2683-2708) catches OSError and only prints, so the wait/wake runtime events were dropped; the journal half of proof_expectation is missing. Same defect tracked by issue-6e2d7b91e7d9.
- PARTIAL: wake dispatch was 32,167.13 s (~8 h 56 m 7.1 s) late and launched twice (codex, then opencode); queue-once held, launch-once did not. Tracked by issue-84c584957e65.

2) Waited-on build facts (.dev/build-timings/game-dll-20261214T225107583240Z-f9dcca.json and .jsonl)
- Attempt game-dll-20261214T225107583240Z-f9dcca succeeded: started 2026-12-14T22:51:07.583Z, completed 22:53:40.221Z (ready_utc 22:53:40.204Z), total_seconds 152.638, worker_total_seconds 141.81; published generation 1254 DLL build\game\generation-1254\game-g1254.dll; revision 048d4a8177c64d0f8e10af40766c8ff27c25b12bff88218f63d0c3fabe51d7ac; source_generation 92; request build-request-f0a4cca7d9ec; changed_paths [src/terminal/rl-lab-commands.cpp, src/vehicles/vehicle-render.cpp, src/rl_lab/rl_lab_production.cpp]. Notes attached: Chronos 816b44339366 (`Production RocketGPU simulation adapter and real-solver mechanics self-test`, created 22:49:19.025Z, expected_seconds 120.0) and Atlas 7ae763881367 (`Fix layer trace renderAlpha call to use PhysicalEntitySystem instance; non-behavioral compile fix`, created 22:51:01.390Z, expected_seconds 180.0). Postmortem budget class over: expected_seconds 120.0 (source note), overrun 32.638 s.
- At the 60.961 s trigger (22:52:08.248Z) the build was in the compile phase, ~92.0 s before completion/publish. Measured phases: compile 120.713 s, object_cache_scan 7.381 s, toolchain_setup 7.183 s (dependency.rocketsim_static 3.667 s, dependency.rocketgpu_cpu 3.026 s), link 5.120 s (link.lld_linker 5.037 s, link.input_verify 7.488 s), publish 0.623 s, coherence_validation 0.166 s, identity_and_cache 0.060 s, identity_provider_source_generation 0.032 s, vendor_compile 0.015 s. Worker compile_seconds 113.196 s for 6 compiled TUs, 740 skipped, jobs=1; compile_max 47.332 s, compile_sum 112.552 s, object_scan_seconds 7.306. Slowest TUs: src/vehicles/vehicle-system.cpp 47.332 s (queue_wait 64.165 s), src/gamemode/arena-ball.cpp 19.168 s (queue_wait 26.838 s), src/vehicles/vehicle-render.cpp 18.169 s (queue_wait 46.026 s), src/rl_lab/rl_lab_production.cpp 16.374 s (queue_wait 0.324 s), src/terminal/rl-lab-commands.cpp 10.411 s, module-identity-provider 1.382 s. Max per-TU queue wait 64.2 s. Postmortem suggestions: compile dominates (113.2 s), inspect vehicle-system.cpp and top 5 slowest TUs; resource pressure peak host CPU 100.0% / minimum free memory 1557 MB; max per-TU queue wait 64.2 s with a starved/contended worker pool.
- Resource sidecar captured: 151 samples at 1 s, duration 152.632 s; mean host CPU 89.32%, peak 100.0%; minimum available memory 1,633,042,432 B (1557.4 MB); unavailable fields matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics; runtime_alignment status unavailable (fresh_server_and_client_journal_evidence_not_matched). Association only, not causation; live mode/workload not aligned in this record.
- Policy note: the flat 60 s wait budget fires for an active whole-game DLL build whose approved note expected 120 s; this is wait-policy noise relative to expected duration, not evidence of a stalled builder. The budget/identity policy is tracked on issue-9a4503f6ed68 and remains a decision for the wait-policy/build owners; no code fix is claimed by this review.

3) Wake dispatch facts (.dev/agent-wake/events.jsonl and .dev/agent-wake/requests/wake-68fd43619553.json)
- wake.queued 2026-12-14T22:52:09.369Z (agent build-wait-reviewer, issue issue-3015611ee20d, condition manual); one queued wake, one request file, attempts=2, defer_seconds=32165, child_pid 33244.
- 154 wake.deferred: 144 build_in_progress (game_dll_building / batch_build_pending), 10 wake_quota.
- 153 wake.daemon.error events on requests/wake-68fd43619553.json.tmp/.json from 2026-12-14T23:12:22.395Z to 2026-12-15T07:48:07.706Z, 6 daemon PIDs (26100:38, 2440:34, 772:29, 29412:18, 5052:17, 18392:17): WinError 5 access denied 86, Errno 13 permission denied 35, WinError 32 in use 30, WinError 2 not found 2.
- First override 2026-12-15T07:46:38.281Z (defer_override:resource_pressure:ram:2458mb, age_seconds 32068.9) -> codex claimed/launched 07:46:38.292/07:46:38.343Z pid 11400 -> wake.retry to opencode 07:47:27.469Z (three duplicate retry records .469/.472/.474) after ~49.1 s.
- Second override 07:48:16.366Z (defer_override:resource_pressure:ram:1958mb, age_seconds 32167.0) -> wake.adapter opencode 07:48:16.408Z, claimed 07:48:16.412Z, launched 07:48:16.499Z pid 33244; wake.session 07:48:17.140Z, wake.session.opened 07:48:17.804Z (session ses_d87538ecfffeQ09k1fZjT6jxjm, attempts=1).
- Queue-to-final-launch 32,167.13 s (~8 h 56 m 7.1 s); two wake.launched events for one wait_id (exactly-once queue held; exactly-one-launch failed).
- Waited-on build game-dll-20261214T225107583240Z-f9dcca succeeded at 152.638 s and published generation 1254, so this is dispatch deferral/latency, not a stalled build.

4) Recurrences appended (no duplicate wait issue created)
- issue-84c584957e65: late/duplicate over-budget reviewer wake dispatch.
- issue-6e08d89b55e3: raw-truncated wait-issue reason field.
- issue-6e2d7b91e7d9: missing dev-loop wait journal events.
- issue-9a4503f6ed68: stale/incomplete wait build identity and flat 60 s wait budget policy.
- Gaps from this activation's brain_check.build_resource_gaps (3 current-build gap_keys: game-dll-20261215T073921341220Z-a5333d, game-dll-20261215T064734226571Z-ecaec0, game-dll-20261215T064350555223Z-35b008) were not previously recorded in the coordination DB or events; appended once to issue-b9edd402e658 with an issue-linked message to Atlas.
- Sibling wait issue issue-a40d10ce2d06 (wait game-dll-build:2026-12-14T22:47:57.026Z) is a separate wait occurrence, not a duplicate of this wait_id.
