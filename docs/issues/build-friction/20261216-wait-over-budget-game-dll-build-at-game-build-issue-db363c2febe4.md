# issue-db363c2febe4: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-19T19:44:58.818Z — opencode

<!-- user-context:ctx-ffe908f6231a -->
Context: `ctx-ffe908f6231a`
Source reference: `ses_d7029f895ffeJQwhHvqWLzUOjM:msg_28fd6083b001dN4OyohX7eCcXG`

> MiMITA agent-wake wake-456ba5a86292 | agent build-wait-reviewer | issue issue-db363c2febe4 | task: Review build/test wait issue issue-db363c2febe4. The wait is game-dll-build at stage game_build, elapsed 60.854s, wait_id game-dll-build:2026-12-16T02:52:19.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-16T02-53-22.443Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-456ba5a86292
> Coordination agent: build-wait-reviewer
> Issue: issue-db363c2febe4
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-db363c2febe4 --agent build-wait-reviewer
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
> Review build/test wait issue issue-db363c2febe4. The wait is game-dll-build at stage game_build, elapsed 60.854s, wait_id game-dll-build:2026-12-16T02:52:19.378Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects; true-positive-budget-trigger; reason-readable; identity-stale; budget-60s-vs-expected-300s; wake-queued-once-two-launch-late; dev-loop-journal-pruned; gap-keys-already-recorded)

### 2026-12-19T19:56:35.127Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (read-only; no source/config edit, no build or test started, no fix or closure claimed).

Wait record: issue-db363c2febe4 was created 2026-12-16T02:53:20.554Z (coord.issue.opened 02:53:20.555Z) for wait_id game-dll-build:2026-12-16T02:52:19.378Z (kind game-dll-build, stage game_build, elapsed 60.854s vs budget 60.0s, started_utc 02:52:19.378Z). Trigger is ~02:53:20.232Z (started_utc+elapsed); issue creation +0.322s later. Reason is readable: "building whole-game revision 52b9f3860930" (not raw-truncated). Readiness ready=true score=10 missing=[]; all fields present (wait_id, kind, stage, reason, elapsed_seconds, budget_seconds, started_utc, build_id, generation, source_generation, request_ids, paths devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py). Only this issue carries this wait_id (docs/issues scan: 1 file, this issue; .dev/agent-coord/events.jsonl); occurrences=[] before this review. No recurrence of this wait_id, so no occurrence appended here.

Waited-on request: build-request-6c347d345220 (kind integration, issue-e861af9f7a13, why "Compile Task 2 vehicle_bots and vehicle_team capabilities, chat commands, multi-bot adapter", expected_seconds=300, snapshot_fingerprint 52b9f38609306643a057653a93cf9c12a8823b0e6be0a4211d2e554c9890a16b, paths src/vehicles/vehicle-script-capabilities.cpp, src/luau/luau-script-host.cpp, src/network/server-packet-chat.cpp). Coord lifecycle: requested 02:52:04.058Z, approved 02:52:05.483Z (auto:peers_idle), queued 02:52:19.375Z, building 02:52:19.551Z, failed 03:05:23.046Z ("compile failed: 1 file(s) in 343.747s"), finished 03:05:23.048Z; issue attempt fail at 03:05:23.076Z. Wait-start-to-failure 783.668s; trigger-to-failure 722.814s. The builder was progressing at trigger (snapshot/codegen/network_regression stages and whole-game compile rows observed; sources=770 jobs=1 cpu=100.0 ram_mb=1277.8), not stalled; it later failed at compile in src/vehicles/vehicle-script-capabilities.cpp and published no generation.

Attempt timeline: game-dll-20261216T025220487613Z-c8c1d3 (.dev/dev-loop-console.log first mention line 1588609; manifest_snapshot started 02:52:22.878Z; source_snapshot started 02:52:26.616Z; snapshot strategy full_hardlink fallback "unsupported snapshot overlay path: devscripts/quality/creative_c04_test.cpp"; codegen:packet_registry_codegen.py started 02:52:42.510Z; network_regression:test_network_trace started 02:52:45.286Z completed 02:52:48.136Z). Line 1591409 [GAME BUILD] revision=52b9f38609306643a057653a93cf9c12a8823b0e6be0a4211d2e554c9890a16b sources=770 jobs=1 priority=below_normal cache=build\game\objects\efd78c1734aaf4da seeded=0 policy=auto cpu=100.0 ram_mb=1277.8 generation=1312. Progress rows (e.g. line 1594181) show build_attempt_id game-dll-20261216T025220487613Z-c8c1d3, source_generation 323, generation 1313, revision 52b9f3860930. Line 1596309 failure detail (truncated progress JSON) "compile failed: 1 file(s) in 343.747s" with paths ["src/vehicles/vehicle-script-capabilities.cpp"]; line 1596319 "[DEV GAME] failed: compile failed: 1 file(s) in 343.747s"; line 1596324 phase=failed. Exact first compiler error text is not retained in dev-loop-console.log (0 error-line matches in lines 1588500-1596500) and the attempt summary is pruned; the requester filed retry build-request-e4462b3c577b at 03:06:43Z "after helper ordering fix" (docs/issues/capability/20261215-external-neural-vehicle-bots-and-lua-owned-repea-issue-e861af9f7a13.md lines 860+). Error text remains unknown, not guessed.

Reason readability: evidence.reason "building whole-game revision 52b9f3860930" is readable. Raw-truncated-reason defect issue-6e08d89b55e3 is not reproduced on this occurrence (no occurrence appended).

Build identity: evidence.build_id 2026-12-15T15:49:16.422206Z is the runtime EXE artifact id (console RUNTIME BUILD: 2026-12-15T15:49:16.422206Z:b72fd6d5a6a0490b12cf06fe8ea82bebd9874d7e9c2f0f15465f08549c040b22 match=True, e.g. line 1586006; .dev/builds/2026-12-15T15-49-16.422206Z/build-identity.json artifact_id matches, source_generation 39), not the in-flight DLL attempt. evidence.generation 1312 is the previously published game DLL (console line 1588510 published generation 1312 build\game\generation-1312\game-g1312.dll). In-flight attempt id c8c1d3 and target generation 1313/source_generation 323 appear only in progress rows / failure detail; no structured build_attempt_id; related_build/related_run empty; no run id applies to a build wait. Same identity defect issue-9a4503f6ed68 (occurrence appended). Policy: flat 60s budget fired at 60.854s while request expected_seconds=300 (60s is 20% of the request's own estimate); wait-start-to-failure 783.668s (also recorded on issue-9a4503f6ed68).

Pruned evidence: logs/2026-12-16 does not exist; logs/12-16-2026 contains only Server_log_201631.txt; retained log day dirs are 2026-12-17..19; retained logs/**/events.jsonl scan for this wait_id or issue id returned 0 hits. .dev/build-timings/ has no c8c1d3 summary or resource sidecar (earliest game-dll file now game-dll-20261216T190300768350Z-46bacd.json). .dev/post-build-verification/ has no c8c1d3 json (failed before publish). build/game/current.json is generation 1400; generation-1312/1313 directories are absent. The dev-loop.wait.over_budget / dev-loop.wait.reviewer-wake journal rows and the attempt resource sample are unknown, never zero. Surviving evidence: .dev/agent-coord/events.jsonl (coord.build.requested/approved/queued/building/failed/finished + issue opened lines around seq 62786-62862); .dev/dev-loop-console.log lines 1588510, 1588609-1596324; .dev/agent-wake/events.jsonl lines 31205+; .dev/agent-wake/requests/wake-456ba5a86292.json; .dev/agent-wake/logs/2026-12-16T02-53-22.443Z-build-wait-reviewer.log; .dev/builds/2026-12-15T15-49-16.422206Z/build-identity.json; docs/issues/capability/20261215-external-neural-vehicle-bots-and-lua-owned-repea-issue-e861af9f7a13.md.

Wake queue-once: one wake.queued at 2026-12-16T02:53:22.446Z (+1.892s after issue creation); one request file .dev/agent-wake/requests/wake-456ba5a86292.json (created_utc 2026-12-16T02:53:22.443Z, agent build-wait-reviewer, issue issue-db363c2febe4, attempts=2, defer_seconds=319891, deferred_utc 2026-12-19T19:36:34.343Z, claimed_utc 19:44:57.834Z, launched_utc 19:44:57.870Z, child_pid 31808, follower_pid 27084 started 19:44:57.952Z, session ses_d7029f895ffeJQwhHvqWLzUOjM, status launched). Only one request file references this issue.

Wake dispatch: 689 wake.deferred rows 2026-12-16T02:53:25.342Z to 2026-12-19T19:36:34.345Z (498 build_in_progress:batch_build_pending, 166 build_in_progress:game_dll_building, 19 wake_quota, 5 build_in_progress:batch_build_active, 1 build_in_progress:game_dll_progress_active). 142 wake.daemon.error rows 2026-12-16T16:16:53.213Z to 2026-12-19T19:44:39.151Z on wake-456ba5a86292.json.tmp/.json (71 Errno 13 Permission denied, 39 WinError 5 access denied, 30 WinError 32 in use, 2 WinError 2 not found). One wake.deferred.override 2026-12-19T19:44:57.816Z (defer_override:resource_pressure:cpu:99pct, age_seconds 319895.4, active_wakes 1). First launch: wake.claimed(codex) 19:30:53.620Z -> wake.launched(codex) 19:30:53.886Z pid 19468; two wake.retry(opencode) rows 19:31:45.782Z and 19:31:46.265Z. Final dispatch: wake.adapter(opencode) 19:44:57.833Z -> wake.claimed(opencode) 19:44:57.838Z -> wake.launched(opencode) 19:44:57.937Z pid 31808 -> wake.session 19:45:02.941Z/.216Z -> wake.session.opened 19:45:13.396Z. Queue-to-first-launch 319051.440s (~88h37m31.4s); queue-to-final-launch 319895.491s (~88h51m35.5s); wait-start-to-final-launch 319958.559s (~88h52m38.6s); first-to-final 844.051s (~14m4.1s). Queue-once held; launch-once and bounded dispatch failed (two wake.launched events for one wait_id). Recurring wake-dispatch defect issue-84c584957e65 and queue-file race/daemon-error defect issue-07fe45ff3966 reproduced (occurrences appended).

Evidence-gap review: sync brain_check.build_resource_gaps listed build-resource-sampling:game-dll-20261219T193114304569Z-333cce, :game-dll-20261219T192024986153Z-38d077, :game-dll-20261219T190040765083Z-ab1643. All three are 2026-12-19 builds unrelated to this 2026-12-16 wait and already recorded on issue-b9edd402e658 (reviews 1267/1261/1255); checked present in docs/issues and not duplicated. The waited-on attempt c8c1d3 resource sidecar is pruned; missing sample is unknown, not zero; no host-pressure cause is inferred. No new gap_key append or message made.

User context: 1 linked user message ctx-ffe908f6231a is this wake prompt itself (linked_user_message_count=1); no separate user requirement is waiting to be repeated.

Verdict: true positive 60s budget trigger during a progressing whole-game DLL build that failed compile in src/vehicles/vehicle-script-capabilities.cpp. Acceptance partially met: per-wait issue record, fields and one queued reviewer wake exist (queue-once held); open defects are stale/incomplete wait identity, flat 60s budget ignoring expected_seconds=300, 88.9h-late two-launch wake dispatch with 142 daemon queue errors, and pruned dev-loop wait journal/resource sidecar (unknown, not zero). Reason was readable on this occurrence. Proof expectation "Dev-loop wait event plus the issue record and reviewer wake record": issue and wake queue/dispatch records present; dev-loop.wait.* journal rows not retained (pruned, unknown).
