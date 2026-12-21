# issue-7dea71487ef6: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-20T08:43:52.392Z — opencode

<!-- user-context:ctx-046f11a30fe2 -->
Context: `ctx-046f11a30fe2`
Source reference: `ses_d6d60dff8ffe8f75aZmobtqO0t:msg_2929f20430017896p3psd81Eia`

> MiMITA agent-wake wake-18017c0b710d | agent build-wait-reviewer | issue issue-7dea71487ef6 | task: Review build/test wait issue issue-7dea71487ef6. The wait is game-dll-build at stage game_build, elapsed 60.105s, wait_id game-dll-build:2026-12-16T03:41:23.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-16T03-42-26.786Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-18017c0b710d
> Coordination agent: build-wait-reviewer
> Issue: issue-7dea71487ef6
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-7dea71487ef6 --agent build-wait-reviewer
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
> Review build/test wait issue issue-7dea71487ef6. The wait is game-dll-build at stage game_build, elapsed 60.105s, wait_id game-dll-build:2026-12-16T03:41:23.249Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects; true-positive-budget-trigger; build-published-generation-1315; postbuild-verify-false-fail-on-stale-pid; reason-readable; identity-stale; budget-flat-60-vs-expected-300-and-total-604; wake-queued-once-two-launch-late-4d5h; dev-loop-wait-journal-pruned-unknown; resource-sample-unavailable; gap-keys-appended-on-b9edd402e658)

### 2026-12-20T08:59:37.897Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (read-only; no source/config edit, no build or test started, no fix or closure claimed).

Wait record: issue-7dea71487ef6 created 2026-12-16T03:42:24.110Z (coord.issue.opened 03:42:24.132Z seq 63058) for wait_id game-dll-build:2026-12-16T03:41:23.249Z (kind game-dll-build, stage game_build, elapsed 60.105s vs budget 60.0s, started_utc 03:41:23.249Z, reason "building whole-game revision 28ec862eb57d"). Trigger ~03:42:23.354Z (started+elapsed); issue 0.756s later; wake queued 03:42:26.796Z (3.442s after trigger, 2.686s after issue). Readiness ready=true score=10 missing=[]; fields present: wait_id, kind, stage, reason, elapsed_seconds, budget_seconds, started_utc, build_id, generation (null), source_generation=4, request_ids [build-request-0a08c12fd963], paths [devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py]. SQLite issues.evidence query returns exactly one issue carrying this wait_id (issue-7dea71487ef6); reviews=0 before this review. Reason is a readable stage summary, not a raw truncated worker tail, so defect issue-6e08d89b55e3 is not reproduced for this occurrence.

Waited-on build: request build-request-0a08c12fd963 (kind integration, issue-e861af9f7a13, agent vehicle-ai-impl, why "Task 2 roster commands and adapter verification with current tree queue-reader diagnostics", expected_seconds=300). Coord lifecycle: requested 03:39:14.241Z; approved 03:39:15.026Z (auto:peers_idle); queued 03:41:19.074Z (dev_loop_queue) then 03:41:19.236Z (resource_pressure); building 03:41:23.665Z; published generation 1315 03:51:26.970Z (coord.build.finished 03:51:26.972Z; issue attempt 1267 result pass). Attempt game-dll-20261216T034125296849Z-81ef36. Console .dev/dev-loop-console.log line 1613857 "[DEV GAME] published: published generation 1315 build\game\generation-1315\game-g1315.dll"; line 1613864 GAME BUILD phase=published generation=1315. Wait-start-to-publish 603.721s; trigger-to-publish 543.616s; request-created-to-finished 732.731s vs expected_seconds=300. Trigger fired 60.105s into a progressing whole-game DLL build that published, not a hang; the flat 60s threshold is 20% of expected_seconds and 12% of actual 603.721s. Compile/link breakdown and build summary JSON are unavailable: .dev/build-timings earliest retained game-dll is 2026-12-16T190300768350Z-46bacd; no 81ef36 summary/resource sidecar retained (unknown, not zero).

Post-build verification for attempt 81ef36: .dev/post-build-verification/game-dll-20261216T034125296849Z-81ef36.json completed 2026-12-16T03:51:37.902Z, generation 1315, passed=false, duration 10.604s, mode normal_launch, failure_stage client_reconciliation, failure_detail "MiMITA process(es) still alive after cleanup: [3696]" with client_pid 0/server_pid 29340 (failures also include missing client journal/window). Existing issue-aa030847fd26 already lists game-dll-20261216T034125296849Z-81ef36 among its build_attempts; no duplicate issue created.

Build identity: issue.evidence.build_id=2026-12-15T15:49:16.422206Z is the runtime EXE artifact id (.dev/dev-loop-console.log lines 1613720/1613734/1613849 RUNTIME BUILD: 2026-12-15T15:49:16.422206Z:b72fd6d5...; .dev/builds/2026-12-15T15-49-16.422206Z), not the in-flight DLL attempt. evidence.generation is null (previously published generation 1314 existed at 03:32:05, console line 1613685). In-flight attempt game-dll-20261216T034125296849Z-81ef36, target/published generation 1315 and source_generation 4 appear only in the post-build-verification file, console lines, coord.build.updated/finished rows and other issue docs, not in structured wait fields; related_build/related_run are empty; no run id applies to a build wait. Cause per code: devscripts/dev-loop.py check_wait_budget sets build_id=self.latest_build, generation=self.game_build_generation, source_generation=self.game_build_source_generation instead of in-flight attempt identity. Defect issue-9a4503f6ed68 reproduced (occurrence appended).

Wake queue and dispatch: one request file .dev/agent-wake/requests/wake-18017c0b710d.json (created 2026-12-16T03:42:26.786Z, agent build-wait-reviewer, issue issue-7dea71487ef6, attempts=2, defer_seconds=363677, claimed_utc 2026-12-20T08:43:48.461Z, launched_utc 08:43:49.431Z, child_pid 34700, follower_pid 25452, session ses_d6d60dff8ffe8f75aZmobtqO0t); one wake.queued 2026-12-16T03:42:26.796Z. 815 wake.deferred rows 2026-12-16T03:44:11.370Z to 2026-12-20T08:39:55.459Z: 594 build_in_progress:batch_build_pending, 194 build_in_progress:game_dll_building, 20 wake_quota, 5 build_in_progress:batch_build_active, 2 build_in_progress:game_dll_progress_active; three wake.deferred.override rows: 2026-12-19T21:18:23.521Z (defer_override:resource_pressure:ram:983mb, age 322556.7s), 2026-12-20T00:18:41.853Z (ram:2665mb, age 333375.1s), 2026-12-20T08:43:48.297Z (ram:2500mb, age 363681.5s). 2227 wake.daemon.error rows 2026-12-17T20:33:02.960Z to 2026-12-20T08:43:31.157Z on wake-18017c0b710d.json.tmp/.json: 900 Errno 13 Permission denied, 869 WinError 32 in use, 396 WinError 5 access denied, 62 WinError 2 not found. First dispatch: wake.claimed(codex) 2026-12-19T21:18:23.536Z -> wake.launched(codex) 21:18:23.593Z pid 5784; two wake.retry(opencode) rows 21:19:11.922Z and 21:19:11.927Z. Second override wake.adapter(opencode) 2026-12-20T00:18:41.869Z had no following claim/launch row recorded (adapter outcome unknown). Final dispatch: wake.adapter(opencode) 2026-12-20T08:43:48.441Z -> wake.claimed(opencode) 08:43:48.493Z -> wake.launched(opencode) 08:43:49.513Z pid 34700 -> wake.session 08:43:57.407Z -> wake.session.opened 08:44:03.754Z. Queue-to-first-launch 322556.797s (~3d 17h 35m 56.8s); queue-to-final-launch 363682.717s (~4d 5h 1m 22.7s); wait-start-to-final-launch 363746.264s (~4d 5h 2m 26.3s); first-to-final 41125.920s (~11h 25m 25.9s). Queue-once held; launch-once and bounded <=5 min dispatch failed (two wake.launched events for one queued wake). Recurring defects issue-84c584957e65 and issue-07fe45ff3966 reproduced (occurrences appended to both).

Journal/pruning: logs/2026-12-16 does not exist (retained log date dirs are 12-16-2026 holding only Server_log_201631.txt, plus 2026-12-18/19/20). A scan of retained logs/**/events.jsonl finds no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake row for this wait_id/issue/attempt; dev-loop.wait.* journal rows are unknown (pruned/not retained), not zero. .dev/build-timings has no 81ef36 summary/resource sidecar and no persisted resource sample for 81ef36; unknown, not zero; no host-pressure cause is inferred. Note the dev-loop daemon pid 4848 crashed on ENOSPC at 03:32:17Z before this wait (issue-1198a47be544), and daemon pid 31612 performed this 03:41-03:51 build (coord.build.updated pid 31612).

Evidence-gap check: sync brain_check.build_resource_gaps listed three 2026-12-20 attempts (ba2288, 66e7ea, 635107), all unrelated to this 2026-12-16 wait. Each new gap_key was appended once to issue-b9edd402e658 (verdict evidence-gap) and one issue-linked coordination message sent to all. Missing samples remain unknown, not zero.

User context: 1 linked user message (ctx-046f11a30fe2) is this automated wake prompt envelope itself; no separate user requirement awaits repetition.

Verdict: true-positive flat 60s budget trigger during a progressing whole-game DLL build that published generation 1315. Acceptance partially met: wait_id, stage, reason, elapsed, request_ids and wait evidence are present, exactly one issue exists per wait_id, and exactly one reviewer wake was queued. Open defects: stale/incomplete build identity and flat 60s budget vs expected 300/actual 603.721s (issue-9a4503f6ed68); late two-launch reviewer wake dispatch after 4d5h with 2227 queue-file daemon errors (issue-84c584957e65, issue-07fe45ff3966); post-build verification false fail already tracked (issue-aa030847fd26); dev-loop wait journal and build summary/resource sample pruned or unavailable (unknown).
