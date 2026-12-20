# issue-80209b94244d: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-19T19:43:04.518Z — opencode

<!-- user-context:ctx-90b16d66f15e -->
Context: `ctx-90b16d66f15e`
Source reference: `ses_d702bb6eaffe2C6cM2LNN4JqfV:msg_28fd449de001hbvAAbjVKEJ09D`

> MiMITA agent-wake wake-cc3997150b94 | agent build-wait-reviewer | issue issue-80209b94244d | task: Review build/test wait issue issue-80209b94244d. The wait is game-dll-build at stage game_build, elapsed 60.691s, wait_id game-dll-build:2026-12-16T02:27:14.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-16T02-28-17.314Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-cc3997150b94
> Coordination agent: build-wait-reviewer
> Issue: issue-80209b94244d
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-80209b94244d --agent build-wait-reviewer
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
> Review build/test wait issue issue-80209b94244d. The wait is game-dll-build at stage game_build, elapsed 60.691s, wait_id game-dll-build:2026-12-16T02:27:14.829Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects; true-positive-budget-trigger; build-published-generation-1312; reason-raw-truncated; identity-stale; budget-flat-60-vs-expected-180; wake-queued-once-two-launch-late; dev-loop-journal-pruned; resource-sample-persisted-on-136d; gap-keys-already-recorded)

### 2026-12-19T19:52:37.578Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (read-only; no source/config edit, no build or test started, no fix or closure claimed).

Wait record: issue-80209b94244d created 2026-12-16T02:28:16.024Z (coord.issue.opened 02:28:16.025Z seq 62647) for wait_id game-dll-build:2026-12-16T02:27:14.829Z (kind game-dll-build, stage game_build, elapsed 60.691s vs budget 60.0s, started_utc 02:27:14.829Z). Trigger ~02:28:15.520Z (started + elapsed); issue creation 0.504s later. Readiness ready=true score=10 missing=[]; fields present: wait_id, kind, stage, reason, elapsed_seconds, budget_seconds, started_utc, build_id, generation, source_generation=304, request_ids [build-request-02051c04f051], paths [devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py]. SQLite issues.evidence query plus docs/issues and coord events confirm only this issue carries this wait_id; occurrences=[] before this review.

Waited-on build: request build-request-02051c04f051 (kind integration, issue-e861af9f7a13, agent vehicle-ai-impl, why "Compile vehicle AI capability namespace fix and input telemetry", expected_seconds=180, snapshot fingerprint fb8faa5c73139d6cbe530647df52d2e497af74201ca933e4d3b5656f15e03252, path src/vehicles/vehicle-script-capabilities.cpp). Coord lifecycle: requested 02:27:07.998Z; approved 02:27:08.333Z (auto:peers_idle); queued 02:27:14.826Z; building 02:27:14.920Z; published 02:31:39.343Z generation 1312 (coord.build.finished). Attempt game-dll-20261216T022715333540Z-849363 succeeded, not failed. Wait-start-to-publish 264.514s; trigger-to-publish 203.823s; request created-to-finished 271.345s vs expected_seconds=180. Console timeline: manifest_validation 02:27:16.127Z (line 1572785); source_snapshot 02:27:16.544Z (1572799); snapshot fallback unsupported overlay path devscripts/quality/agent_command_queue_reader_test.cpp strategy full_hardlink (1572855); packet_registry codegen started 02:27:23.112Z (1572869) and completed 02:27:27.142Z (1572925); [GAME BUILD] revision fb8faa5c... sources=767 jobs=1 cache=build\game\objects\efd78c1734aaf4da seeded=0 policy=auto generation=1309 (1573065); progress rows show target generation 1312 source_generation 304 attempt 849363 (e.g. 1573121, 1573443); build summary line 1575697 `generation=1312 revision=fb8faa5c... compiled=10 skipped=758 compile=216.432s link=8.746s total=261.749s worker=249.018s dll=build\game\generation-1312\game-g1312.dll`; slowest 31.16s src/vehicles/vehicle-script-capabilities.cpp (1575711); published lines 1575721/1575726. Post-build verification .dev/post-build-verification/game-dll-20261216T022715333540Z-849363.json passed=true generation 1312 hot_reload same_pid=true first_tick 02:31:42.547Z first_snapshot 02:31:43.392Z completed 02:31:47.122Z duration 7.386s; no failures. The builder was progressing at trigger, not stalled.

Reason readability: evidence.reason is a 240-char raw mid-JSON tail, not a readable wait reason: `ncremental","raw":"tree SSA incremental               :   0.08 (  0%)   639k (  0%)","wall_seconds":0.08,"wall_percent":0,"ggc":{"value":639.0,"unit":"k","percent":0}}],"truncated":true},"progress_write_ms":5.924,"record_overhead_ms":6.751}`. It matches .dev/dev-loop-console.log lines 1573457-1573933 (35 repeated status snapshots; same progress_write_ms 5.924 / record_overhead_ms 6.751, attempt 849363, target generation 1312). Cause unchanged: devscripts/dev-loop.py `_record_game_build_output` stores `detail = line.rstrip()[-240:]` into game_build_detail, and `check_wait_budget` supplies `self.game_build_detail or self.last_message` as reason. Defect issue-6e08d89b55e3 reproduced (occurrence appended).

Build identity: evidence.build_id 2026-12-15T15:49:16.422206Z is the runtime EXE artifact id (console lines 1572787/1573259 etc `RUNTIME BUILD: 2026-12-15T15:49:16.422206Z:b72fd6d5a6a0490b12cf06fe8ea82bebd9874d7e9c2f0f15465f08549c040b22 match=True`; .dev/builds/2026-12-15T15-49-16.422206Z/build-identity.json artifact_id, source_generation 39), not the in-flight DLL attempt. evidence.generation 1309 is the previously published game DLL (post-build-verification game-dll-20261216T014548291500Z-c69827.json passed=true generation=1309; console line 1572700 prior failed attempt generation=1309). In-flight attempt game-dll-20261216T022715333540Z-849363, target generation 1312 and source_generation 304 appear only in progress rows and the truncated reason tail, not structured wait fields; related_build/related_run empty; no run_id applies to a build wait. Defect issue-9a4503f6ed68 reproduced (occurrence appended).

Budget policy: flat WAIT_ISSUE_SECONDS=60.0 fired at elapsed 60.691s while request expected_seconds=180 and the attempt's own summary reports compile=216.432s, link=8.746s, total=261.749s. Trigger-to-publish 203.823s; wait-start-to-publish 264.514s. True-positive over-budget trigger during a progressing whole-game DLL build that later published generation 1312, not a hang; the fixed 60s threshold is shorter than the request's expected_seconds and ordinary whole-game compile time. Same issue-9a4503f6ed68 occurrence covers identity and flat-budget policy.

Wake queue and dispatch: one request file .dev/agent-wake/requests/wake-cc3997150b94.json (created 2026-12-16T02:28:17.314Z, agent build-wait-reviewer, issue issue-80209b94244d, attempts=2, defer_seconds=321284); one wake.queued at 02:28:17.318Z (+1.294s after issue creation, +1.798s after trigger). 688 wake.deferred rows 02:28:26.816Z to 2026-12-19T19:36:34.339Z: 503 build_in_progress:batch_build_pending, 163 build_in_progress:game_dll_building, 16 wake_quota, 5 build_in_progress:batch_build_active, 1 build_in_progress:game_dll_progress_active; one wake.deferred.override 2026-12-19T19:43:03.504Z (defer_override:resource_pressure:ram:2336mb, age_seconds 321286.2, active_wakes 1). 145 wake.daemon.error rows 2026-12-16T07:36:43.900Z to 2026-12-19T19:42:46.190Z on wake-cc3997150b94.json.tmp/.json: 81 Errno 13 Permission denied, 32 WinError 32 in use, 30 WinError 5 access denied, 2 WinError 2 not found. First launch: wake.claimed(codex) 2026-12-19T19:30:53.018Z -> wake.launched(codex) 19:30:53.140Z pid 24292; wake log shows codex_models_manager cache error `unknown variant max` 19:30:57.596Z and model gpt-6-luna HTTP 400 model_not_found / turn.failed. Two wake.retry(opencode) rows 19:31:45.778Z and 19:31:46.195Z. Final dispatch: wake.adapter(opencode) 19:43:03.518Z -> wake.claimed(opencode) 19:43:03.520Z -> wake.launched(opencode) 19:43:03.549Z pid 20952 -> wake.session 19:43:05.718Z/.805Z -> wake.session.opened 19:43:06.060Z session ses_d702bb6eaffe2C6cM2LNN4JqfV. Queue-to-first-launch 320555.822s (~89h 2m 35.8s); queue-to-final-launch 321286.231s (~89h 14m 46.2s); wait-start-to-final-launch 321348.720s (~89h 15m 48.7s); first-to-final 730.409s (~12m 10.4s). Queue-once held; launch-once and bounded <=5min dispatch failed (two wake.launched events for one wait_id). Recurring defects issue-84c584957e65 and issue-07fe45ff3966 reproduced (occurrence appended to both).

Retention/evidence: logs/2026-12-16 does not exist now; logs/12-16-2026 contains only Server_log_201631.txt; retained log day dirs are 12-16-2026..12-19-2026 and 2026-12-17..19. Retained 360 logs/**/events.jsonl files scanned for this wait_id, issue id, request id and attempt id returned 0 hits. .dev/build-timings has no 849363 summary or resource sidecar now; .dev/post-build-verification retains the 849363 verification JSON above; build/game/generation-1312 is absent now. Resource sample was captured earlier and persisted on issue-136d4553ff92 (2026-12-16T02:55Z/02:56Z entries): attempt 849363 success=true generation 1312 completed 2026-12-16T02:31:39.153Z total_seconds 263.82; 259 samples @1s, mean host CPU 89.132%, peak 100.0%, min available memory 1,297,752,064 B (~1.24 GiB); unavailable fields matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics. Thus the attempt resource sample is known from that persisted record (missing subfields unknown, never zero), while the summary/sidecar files and dev-loop.wait.over_budget/reviewer-wake journal rows are pruned/unavailable = unknown.

Evidence-gap check: sync brain_check.build_resource_gaps listed build-resource-sampling:game-dll-20261219T193114304569Z-333cce, :game-dll-20261219T192024986153Z-38d077, :game-dll-20261219T190040765083Z-ab1643. All are 2026-12-19 builds unrelated to this 2026-12-16 wait and already appended on issue-b9edd402e658 (ab1643 review 1255; 38d077 review 1261; 333cce review 1267 with message msg-991e4327b962). The waited-on 849363 gap was already appended on issue-136d4553ff92 on 2026-12-16. No duplicate append or message made here; missing fields remain unknown, not zero, and no host-pressure cause is inferred.

User context: 1 linked user message (ctx-90b16d66f15e) is this automated wake prompt envelope itself (linked_user_message_count=1); no separate user requirement is waiting to be repeated.

Verdict: true positive 60s budget trigger during a progressing whole-game DLL build that published generation 1312. Acceptance partially met: per-wait issue fields and exactly-one queued reviewer wake exist (queue-once held); open defects are raw-truncated reason, stale/incomplete build identity, flat 60s budget vs request expected_seconds=180 and build total 261.749s, ~89h15m late two-launch wake dispatch with 145 daemon queue-file errors, and pruned dev-loop wait journal/summary files (wait journal rows unknown; attempt resource sample persisted on issue-136d4553ff92).
