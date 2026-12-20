# issue-7643591122ae: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-19T19:30:52.916Z — opencode

<!-- user-context:ctx-cb50bb5814b4 -->
Context: `ctx-cb50bb5814b4`
Source reference: `ses_d7036e153ffe8O3p7DT7E2f0y0:msg_28fc92010001j9HQzQjC0pTBuy`

> MiMITA agent-wake wake-a65b7db18812 | agent build-wait-reviewer | issue issue-7643591122ae | task: Review build/test wait issue issue-7643591122ae. The wait is game-dll-build at stage game_build, elapsed 61.126s, wait_id game-dll-build:2026-12-16T02:19:53.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-16T02-20-56.238Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-a65b7db18812
> Coordination agent: build-wait-reviewer
> Issue: issue-7643591122ae
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-7643591122ae --agent build-wait-reviewer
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
> Review build/test wait issue issue-7643591122ae. The wait is game-dll-build at stage game_build, elapsed 61.126s, wait_id game-dll-build:2026-12-16T02:19:53.870Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects; true-positive-budget-trigger; reason-raw-truncated; identity-stale; wake-queued-once-two-launch-late; dev-loop-journal-pruned; gap-keys-already-recorded)

### 2026-12-19T19:43:16.346Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (read-only; no source/config edit, no build or test started, no fix or closure claimed).

Wait record: issue-7643591122ae was created 2026-12-16T02:20:55.193Z (coord.issue.opened 02:20:55.195Z) for wait_id game-dll-build:2026-12-16T02:19:53.870Z (kind game-dll-build, stage game_build, elapsed 61.126s vs budget 60.0s, started_utc 02:19:53.870Z). Trigger is ~02:20:54.996Z (started_utc+elapsed); issue creation ~0.197s later. Readiness ready=true score=10 missing=[]; all fields present (wait_id, kind, stage, reason, elapsed_seconds, budget_seconds, started_utc, build_id, generation, source_generation, request_ids, paths devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py). Only this issue carries this wait_id (checked docs/issues and .dev/agent-coord/events.jsonl); occurrences=[] before this review.

Waited-on request: build-request-9fdabc81db16 (kind integration, issue-e861af9f7a13, why "Compile vehicle AI capability fix and integration", expected_seconds=180, snapshot_fingerprint c836662110f92cdff70d564e43f229f273d7a7f410f89e5a3167adf728902248). Coord lifecycle: requested 02:19:47.127Z, approved 02:19:47.528Z (auto:peers_idle), queued 02:19:53.865Z, building 02:19:53.949Z, failed 02:26:16.840Z ("compile failed: 1 file(s) in 334.129s"), finished 02:26:16.842Z; issue attempt 1244 fail. Wait-start-to-failure 382.970s; trigger-to-failure 321.844s. The builder was progressing at trigger (snapshot/codegen/compile stages observed), not stalled; it later failed at compile and published no generation.

Attempt timeline: game-dll-20261216T021954401013Z-3d2fce (.dev/dev-loop-console.log first mention line 1568233; snapshot stage 02:19:56.201Z; source_snapshot started 02:19:57.086Z; snapshot fallback "unsupported snapshot overlay path: devscripts/quality/agent_command_queue_reader_test.cpp" strategy full_hardlink; packet codegen ok packets=89). Line 1568667 [GAME BUILD] revision c836662110f92cdff70d564e43f229f273d7a7f410f89e5a3167adf728902248 sources=767 jobs=1 priority=below_normal cache=build\game\objects\efd78c1734aaf4da seeded=0 policy=auto cpu=89.88 ram_mb=2829.8 generation=1309. First progress row line 1568765 shows generation 1311 source_generation 301. Failure line 1572135 "[DEV GAME] failed: compile failed: 1 file(s) in 334.129s"; line 1572111 path list ["src/vehicles/vehicle-script-capabilities.cpp"]; line 1572140 phase=failed.

Reason readability: evidence.reason is a 240-char raw mid-JSON tail: `74.922,"build_attempt_id":"game-dll-20261216T021954401013Z-3d2fce","source_generation":301,"generation":1311,"revision":"c836662110f92cdff70d564e43f229f273d7a7f410f89e5a3167adf728902248","progress_write_ms":8.446,"record_overhead_ms":12.08}`. Matches console progress rows 1568765-1568905. Raw-truncated-reason defect issue-6e08d89b55e3 reproduced (occurrence appended).

Build identity: evidence.build_id 2026-12-15T15:49:16.422206Z is the runtime EXE artifact id (console lines 1572085/1572099 RUNTIME BUILD: 2026-12-15T15:49:16.422206Z:b72fd6d5a6a0490b12cf06fe8ea82bebd9874d7e9c2f0f15465f08549c040b22 match=True; .dev/builds/2026-12-15T15-49-16.422206Z/build-identity.json artifact_id matches, source_generation 39), not the in-flight DLL attempt. evidence.generation 1309 is the previously published game DLL (post-build-verification game-dll-20261216T014548291500Z-c69827.json passed=true generation=1309 completed 2026-12-16T01:47:42.924Z; console line 1547431 published generation 1309). The in-flight attempt id 3d2fce and target generation 1311/source_generation 301 appear only in progress rows / truncated reason tail; no structured build_attempt_id; related_build/related_run empty; no run id applies to a build wait. Same identity defect issue-9a4503f6ed68 (occurrence appended). Policy: flat 60s budget fired at 61.126s while request expected_seconds=180; wait-start-to-failure 382.970s (also recorded on issue-9a4503f6ed68).

Pruned evidence: logs/2026-12-16 does not exist; logs/12-16-2026 contains only Server_log_201631.txt; retained log day dirs are 2026-12-17..19; retained logs/**/events.jsonl scan for the wait_id/issue returned 0 hits. .dev/build-timings/ has no 3d2fce summary or resource sidecar (earliest game-dll file now game-dll-20261216T190300768350Z-46bacd.json). .dev/post-build-verification/ has no 3d2fce file (failed before publish). build/game/current.json is generation 1400; generation-1309/1310/1311 directories are absent. The dev-loop.wait.over_budget / dev-loop.wait.reviewer-wake journal rows and the attempt resource sample are unknown, never zero. Surviving evidence: .dev/agent-coord/events.jsonl lines 62579-62594, 62626-62629, 67573-67577; .dev/dev-loop-console.log lines 1547431, 1568667-1572140; .dev/agent-wake/events.jsonl, .dev/agent-wake/requests/wake-a65b7db18812.json, .dev/agent-wake/logs/2026-12-16T02-20-56.238Z-build-wait-reviewer.log; .dev/post-build-verification/game-dll-20261216T014548291500Z-c69827.json; .dev/builds/2026-12-15T15-49-16.422206Z/build-identity.json.

Wake queue-once: one wake.queued at 2026-12-16T02:20:56.241Z (+1.048s after issue creation); one request file .dev/agent-wake/requests/wake-a65b7db18812.json (created 02:20:56.238Z, agent build-wait-reviewer, issue issue-7643591122ae, attempts=2, defer_seconds=320991, deferred_utc 2026-12-19T19:30:15.234Z, launched_utc 19:30:51.964Z, child_pid 8620, session ses_d7036e153ffe8O3p7DT7E2f0y0). Only one request file references this issue.

Wake dispatch: 686 wake.deferred rows 2026-12-16T02:20:57.702Z to 2026-12-19T19:30:15.237Z (503 build_in_progress:batch_build_pending, 162 build_in_progress:game_dll_building, 16 wake_quota, 4 build_in_progress:batch_build_active, 1 build_in_progress:game_dll_progress_active). 138 wake.daemon.error rows 2026-12-17T20:10:27.222Z to 2026-12-19T19:28:26.563Z on wake-a65b7db18812.json.tmp/.json (81 Errno 13 Permission denied, 33 WinError 5 access denied, 23 WinError 32 in use, 1 WinError 2 not found). One wake.deferred.override 2026-12-19T19:03:58.026Z (defer_override:resource_pressure:cpu:83pct, age_seconds 319381.8, active_wakes 1). First launch: wake.claimed(codex) 19:03:58.256Z -> wake.launched(codex) 19:03:58.401Z pid 32004; wake.retry(opencode) 19:07:24.788Z (206.387s after first launch). Final dispatch: wake.adapter(opencode) 19:30:51.943Z -> wake.claimed(opencode) 19:30:51.946Z -> wake.launched(opencode) 19:30:51.967Z pid 8620 -> wake.session 19:30:53.246Z/.285Z -> wake.session.opened 19:30:54.509Z. Queue-to-first-launch 319382.160s (~88h 43m 2.2s); queue-to-final-launch 320995.726s (~89h 9m 55.7s); wait-start-to-final-launch 321058.097s (~89h 10m 58.1s); first-to-final 1613.566s (~26m 53.6s). Queue-once held; launch-once and bounded dispatch failed (two wake.launched events for one wait_id). Recurring wake-dispatch defect issue-84c584957e65 and queue-file race issue-07fe45ff3966 reproduced (occurrences appended).

Evidence-gap review: sync brain_check.build_resource_gaps listed build-resource-sampling:game-dll-20261219T193114304569Z-333cce, :game-dll-20261219T192024986153Z-38d077, :game-dll-20261219T190040765083Z-ab1643. All are 2026-12-19 builds unrelated to this 2026-12-16 wait. ab1643 and 38d077 were already appended on issue-b9edd402e658 (reviews 1255/1256/1261); 333cce was appended there once by the sibling build-wait-reviewer activation for issue-ed8e5434c790 at 19:40:53Z with message msg-991e4327b962. The older key build-resource-sampling:game-dll-20261216T021954401013Z-3d2fce was already appended on issue-136d4553ff92 at 2026-12-16 02:56Z (doc line 10481). No duplicate append or message made here. Missing samples are unknown, not zero; no host-pressure cause is inferred.

User context: 1 linked user message ctx-cb50bb5814b4 is this wake prompt itself (linked_user_message_count=1); no separate user requirement is waiting to be repeated.

Verdict: true positive 60s budget trigger during a progressing whole-game DLL build that failed compile. Acceptance partially met: per-wait issue record, fields and one queued reviewer wake exist (queue-once held); open defects are raw-truncated reason, stale/incomplete wait identity, flat 60s budget ignoring expected_seconds=180, 89h-late two-launch wake dispatch with 138 daemon queue errors, and pruned dev-loop wait journal/resource sidecar (unknown, not zero). Proof expectation "Dev-loop wait event plus the issue record and reviewer wake record": issue and wake queue/dispatch records present; dev-loop.wait.* journal rows not retained (pruned, unknown).
