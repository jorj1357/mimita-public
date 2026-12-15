# issue-a0d6e25437c1: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-15T08:23:08.208Z — opencode

<!-- user-context:ctx-c7ccc7d426ef -->
Context: `ctx-c7ccc7d426ef`
Source reference: `ses_d8733a70bffeGUXqVgEz19lmXY:msg_278cc59ce001X5Swns0dhn4YjI`

> MiMITA agent-wake wake-7ded73aaaecc | agent build-wait-reviewer | issue issue-a0d6e25437c1 | task: Review build/test wait issue issue-a0d6e25437c1. The wait is game-dll-build at stage game_build, elapsed 60.658s, wait_id game-dll-build:2026-12-14T23:15:14.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-14T23-16-16.420Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-7ded73aaaecc
> Coordination agent: build-wait-reviewer
> Issue: issue-a0d6e25437c1
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-a0d6e25437c1 --agent build-wait-reviewer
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
> Review build/test wait issue issue-a0d6e25437c1. The wait is game-dll-build at stage game_build, elapsed 60.658s, wait_id game-dll-build:2026-12-14T23:15:14.898Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-15T08:30:00.567Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Wake: wake-7ded73aaaecc; session ses_d8733a70bffeGUXqVgEz19lmXY. Read-only review of wait occurrence game-dll-build:2026-12-14T23:15:14.898Z. Verdict: confirmed-with-open-defects. The wait was a real 60 s budget trigger during a 117.803 s successful whole-game DLL build (generation 1259 published; approved note expected 150 s), not a stalled builder. The issue record and the single queued reviewer wake exist. Open defects: stale/incomplete build identity and raw-truncated reason in evidence; missing dev-loop wait journal events; reviewer dispatch ~9 h 6 m 51 s late with two wake.launched events (codex then opencode) and daemon request-file lock errors. No source/config edit, no build, no test run, no claim, no behavior proof claimed.

1) Acceptance check (issue-a0d6e25437c1)
- MET: wait_id game-dll-build:2026-12-14T23:15:14.898Z; kind game-dll-build; stage game_build; elapsed_seconds 60.658 vs budget_seconds 60.0; started_utc 2026-12-14T23:15:14.898Z; source_generation 114; request_ids [build-request-ca4ca1017121]; paths devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py. Issue readiness ready=true score=10 missing=[]; reproduction/expected_behavior/acceptance/paths/proof_expectation are present. Trigger 2026-12-14T23:16:15.556Z; CoordStore coord.issue.opened 2026-12-14T23:16:15.680Z (~0.124 s later).
- MET: exactly one build-friction issue exists for this wait_id (issue-a0d6e25437c1). Sibling wait issues issue-45f5bf93a98b and issue-7a7a03997f2d are separate wait occurrences (different wait_ids/builds), not duplicates of this wait_id.
- MET: exactly one reviewer wake was queued for this wait occurrence: wake-7ded73aaaecc, wake.queued 2026-12-14T23:16:16.424Z, one request file .dev/agent-wake/requests/wake-7ded73aaaecc.json, attempts=2, defer_seconds=32808, status launched.
- PARTIAL: build/run identity in evidence is stale/incomplete. evidence.build_id is 2026-12-14T02:38:11.339880Z, which matches the runtime EXE artifact_id/build_id in logs/2026-12-14/20261214_192338/run.json (2026-12-14T02:38:11.339880Z:fe20729322fd69c1435ef730ffac2577a8b9db2ec3ffa525a49d86dec3ba60b7), not the DLL attempt. evidence.generation is 1258 (the previous published generation) while the in-flight attempt was game-dll-20261214T231515287385Z-7bb2bd, generation 1259, source_generation 114, request build-request-ca4ca1017121. The attempt id appears only inside the truncated reason tail. There is no run_id (build wait).
- DEFECT: evidence.reason is an unreadable 240-character mid-JSON tail: `9.91,"build_attempt_id":"game-dll-20261214T231515287385Z-7bb2bd","source_generation":114,"generation":1259,"revision":"66c8e309f0b02c1a86e5c1a9b5b412851a2f10cf5f792b84878b7b3f86c20526","progress_write_ms":14.765,"record_overhead_ms":15.715}`. It is byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261214T231515287385Z-7bb2bd.jsonl line 903 (event translation_unit.completed, wall_time 2026-12-14T23:16:02.697Z, path src/engine/engine-tick-ui-hud.cpp, elapsed_ms 47399.91, duration_ms 14889.907, queue_wait_ms 13668.784, sequence 744, status compiled), captured ~13 s before the trigger. Set by dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] and read at check_wait_budget. Same defect tracked by issue-6e08d89b55e3.
- MISSING: no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists for this wait_id in any retained journal. Scanned all 112 *.jsonl files under logs/: 0 hits for this wait_id or issue id. logs/2026-12-14 contains only run dir 20261214_192338 (run.json + server-01/, no dev-loop/ directory). Retained dev-loop journals are under logs/2026-12-15 runs starting 20261215_034100. .dev/dev-loop-console.log has 678 `unable to record launch evidence` lines, including 357 naming 20261214_192338\dev-loop; lines 701230-701231 show [DEV CONTROL] request=2026-12-14T23:15:14.646Z-304fe24c action=agent-build immediately followed by [DEV GAME] published: published generation 1259 build\game\generation-1259\game-g1259.dll. The wait/wake runtime events were dropped; the journal half of proof_expectation is missing. Same defect tracked by issue-6e2d7b91e7d9.
- PARTIAL: reviewer wake dispatch was 32,811.124 s (~9 h 6 m 51.1 s) after queue and spawned two wake.launched events (codex pid 29676 at 2026-12-15T08:16:40.582Z, then opencode pid 21320 at 2026-12-15T08:23:07.548Z). Queue-once held; launch-once did not. Same defect tracked by issue-84c584957e65.

2) Waited-on build facts (.dev/build-timings/game-dll-20261214T231515287385Z-7bb2bd.json and .jsonl)
- Attempt game-dll-20261214T231515287385Z-7bb2bd succeeded: started 2026-12-14T23:15:15.287Z, completed 2026-12-14T23:17:13.090Z (ready_utc 23:17:13.068Z), total_seconds 117.803, worker_total_seconds 111.643; published generation 1259 DLL build\game\generation-1259\game-g1259.dll; revision 66c8e309f0b02c1a86e5c1a9b5b412851a2f10cf5f792b84878b7b3f86c20526; code_hash 590769e8d55e08ec416d2cca333bca723fab22e3dc6591709893160300eb6936; source_generation 114; request build-request-ca4ca1017121 (approval auto:peers_idle 23:15:08.675Z; requested 23:15:08.103Z, queued 23:15:14.895Z, building 23:15:15.000Z, terminal 23:17:13.068Z; request_created_to_terminal 124.965 s, approved_to_terminal 124.393 s); changed_paths [src/debug/debug-visuals-lines.cpp, src/engine/engine-tick-render.cpp, src/rl_lab/rl_lab_runtime_ui.cpp, src/rl_lab/rl_lab_runtime_ui.h]; changed header src/rl_lab/rl_lab_runtime_ui.h fanout 2. Note: Chronos cbf97a386824 (`Draw production lab car/ball in the world pass, fix panel buttons, and fix real-solver recorded-future comparison`, created 2026-12-14T23:15:01.708Z, expected_seconds 150.0, files src/rl_lab/rl_lab_production.cpp,src/rl_lab/rl_lab_runtime_ui.h,src/rl_lab/rl_lab_runtime_ui.cpp,src/debug/debug-visuals-lines.cpp,src/engine/engine-tick-render.cpp; proof: pinned production selftest 18/18, rl_lab_open/step/rewind/takeover events, screenshot). Postmortem budget class under, expected_seconds 150.0, overrun_seconds -32.197. The flat 60 s wait budget therefore fires ~90 s before the approved expectation while the build is actively progressing.
- At the 60.658 s trigger (23:16:15.556Z) the build was inside the compile phase (started elapsed 17,636 ms, completed 109,068 ms). Last TU completed before trigger: src/engine/engine-tick-ui-hud.cpp at 2026-12-14T23:16:02.697Z. Remaining compiled TUs finished 23:16:27.696Z (src/engine/engine-tick-render.cpp), 23:16:45.729Z (src/rl_lab/rl_lab_runtime_ui.cpp) and 23:17:02.993Z (src/terminal/rl-lab-commands.cpp); publish completed 23:17:13.090Z (~57.5 s after trigger).
- Measured phases (postmortem seconds): compile 90.087 s, link 5.538 s, object_scan 4.422 s, publish 1.544 s, validation 0.832 s; worker compiled 6 TUs (741 skipped), jobs=1; queue_wait_max 71.613 s. Phase durations: compile 91,431.779 ms, link 5,601.471 ms, publish 1,709.113 ms, coherence_validation 832.172 ms, object_cache_scan 4,487.818 ms, toolchain_setup 6,995.173 ms, identity_and_cache 58.011 ms, vendor_compile 12.373 ms. Slowest TUs: src/engine/engine-tick-render.cpp 24.991 s (queue_wait 28.571 s), src/rl_lab/rl_lab_runtime_ui.cpp 18.034 s (queue_wait 53.572 s), src/terminal/rl-lab-commands.cpp 17.213 s (queue_wait 71.613 s), src/engine/engine-tick-ui-hud.cpp 14.890 s (queue_wait 13.669 s), src/debug/debug-visuals-lines.cpp 13.655 s (queue_wait 0.244 s). Postmortem suggestions: compile dominates (90.1 s) on engine-tick-render.cpp and top 5 TUs; resource pressure peak host CPU 100.0%, min free memory 1226 MB; max per-TU queue wait 71.6 s (worker pool starved or contended; check jobs=1 and concurrent runs).
- Resource sidecar captured: 141 samples, duration 117.795 s; mean host CPU 92.656%, peak 100.0%, minimum available memory 1,285,042,176 B (~1225.5 MB); unavailable_fields matched_prebuild_resource_baseline, host_commit_charge_and_limit, client_mode_independent_confirmation; runtime_alignment run 20261214_230719, client_pid 25488, server_pid 7672, server mode vehicle_freeplay, client mode unverified (reason fresh_authoritative_mode_missing_or_stale). Association only, not causation.
- Policy note: the flat 60 s wait budget fires for an active whole-game DLL build whose note expected 150 s and which published 32.197 s under that expectation; this is wait-policy noise relative to expected duration and progress, not evidence of a stalled builder. Budget/identity policy tracked on issue-9a4503f6ed68; no code fix claimed by this review.

3) Wake dispatch facts (.dev/agent-wake/events.jsonl and .dev/agent-wake/requests/wake-7ded73aaaecc.json)
- wake.queued 2026-12-14T23:16:16.424Z (agent build-wait-reviewer, issue issue-a0d6e25437c1, condition manual, pid 7880); one queued wake, one request file, attempts=2, defer_seconds=32808, child_pid 21320, deferral moved to 2026-12-15T08:17:27.426Z, launched_utc 2026-12-15T08:23:07.546Z, session ses_d8733a70bffeGUXqVgEz19lmXY.
- 151 wake.deferred from 2026-12-14T23:16:19.426Z to 2026-12-15T08:17:27.428Z: 91 build_in_progress:batch_build_pending, 39 build_in_progress:game_dll_building, 14 wake_quota, 7 build_in_progress:batch_build_active.
- 117 wake.daemon.error events on requests/wake-7ded73aaaecc.json.tmp/.json across 6 daemon PIDs (26100:35, 772:25, 29412:23, 2440:21, 18392:9, 5052:4): WinError 5 access denied 35, Errno 13 permission denied 42, WinError 32 in use 37, WinError 2 not found 3.
- First override burst 2026-12-15T08:16:40.553Z (pid 772, defer_override:resource_pressure:ram:2624mb, age 32424.1 s, active_wakes 1) -> wake.claimed(codex) 08:16:40.563Z -> wake.launched(codex) 08:16:40.582Z pid 29676 -> wake.retry(opencode) 08:17:25.362Z pid 18392.
- Second override burst 2026-12-15T08:23:07.512Z (pid 26100, defer_override:resource_pressure:ram:2492mb, age 32811.1 s, active_wakes 1) -> wake.adapter(opencode) 08:23:07.530Z -> wake.claimed(opencode) 08:23:07.532Z -> wake.launched(opencode) 08:23:07.548Z pid 21320 <- wake.session 08:23:09.056Z -> wake.session.opened 08:23:09.251Z (session ses_d8733a70bffeGUXqVgEz19lmXY, attempts=1).
- Queue-to-final-launch 32,811.124 s (~9 h 6 m 51.1 s); two wake.launched events for one wait_id (exactly-once queue held; exactly-one-launch failed). The waited-on build succeeded at 117.803 s and published generation 1259, so this is dispatch deferral/latency, not a stalled build.

4) Recurrences appended (no duplicate wait issue created)
- issue-84c584957e65: late/duplicate over-budget reviewer wake dispatch.
- issue-6e08d89b55e3: raw-truncated wait-issue reason field.
- issue-6e2d7b91e7d9: missing dev-loop wait journal events.
- issue-9a4503f6ed68: stale/incomplete wait build identity and flat 60 s wait budget policy.
- brain_check.build_resource_gaps had the same 3 current-build gap_keys already appended at 2026-12-15T08:02:31Z to issue-b9edd402e658 (build-resource-sampling:game-dll-20261215T073921341220Z-a5333d, :game-dll-20261215T064734226571Z-ecaec0, :game-dll-20261215T064350555223Z-35b008); checked and not duplicated here.
- Sibling wait issues issue-7a7a03997f2d (wait game-dll-build:2026-12-14T23:05:14.129Z) and issue-45f5bf93a98b (wait game-dll-build:2026-12-14T23:07:37.135Z) are separate wait occurrences, not duplicates of this wait_id.

Assessment
- Genuine over-budget wait during a real successful whole-game DLL build (generation 1259 published at 117.803 s, 57.803 s over the flat 60 s budget but 32.197 s under its 150 s note expectation), not a stalled builder. Acceptance partially met: issue record fields present but build_id/generation are stale identity with no attempt id, reason is unreadable, dev-loop wait journal events are missing; reviewer wake was queued exactly once but dispatched ~9 h 6 m 51 s late and launched twice. No source/config edit, no build, no test run, no claim, no fix, no behavior proof claimed. Unknowns: attribution of the 117 daemon rename/open errors, and whether host pressure (mean 92.656% CPU, min 1225.5 MB, jobs=1, max queue wait 71.613 s) lengthened compile (no matched prebuild resource baseline).
