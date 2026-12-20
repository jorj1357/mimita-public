# issue-47e13c4276a5: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-19T19:55:06.696Z — opencode

<!-- user-context:ctx-4112d2906c26 -->
Context: `ctx-4112d2906c26`
Source reference: `ses_d7020b32effeuBUc1SDmJBH80S:msg_28fdf4eeb00101afExlZksuE2b`

> MiMITA agent-wake wake-3c638dd946a6 | agent build-wait-reviewer | issue issue-47e13c4276a5 | task: Review build/test wait issue issue-47e13c4276a5. The wait is game-dll-build at stage game_build, elapsed 61.23s, wait_id game-dll-build:2026-12-16T03:16:31.1... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-16T03-17-34.020Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-3c638dd946a6
> Coordination agent: build-wait-reviewer
> Issue: issue-47e13c4276a5
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-47e13c4276a5 --agent build-wait-reviewer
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
> Review build/test wait issue issue-47e13c4276a5. The wait is game-dll-build at stage game_build, elapsed 61.23s, wait_id game-dll-build:2026-12-16T03:16:31.148Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects; true-positive-budget-trigger; build-published-generation-1314; postbuild-verify-false-fail-on-stale-pid; enospc-daemon-crash; reason-readable; identity-stale; budget-flat-60-vs-expected-180-and-total-931; wake-queued-once-two-launch-late-88h37m; dev-loop-wait-journal-summary-missing; resource-sample-unavailable; gap-keys-unrelated-already-recorded)

### 2026-12-19T20:06:12.001Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (read-only; no source/config edit, no build or test started, no fix or closure claimed).

Wait record: issue-47e13c4276a5 created 2026-12-16T03:17:32.818Z (coord.issue.opened 03:17:32.819Z seq 62946) for wait_id game-dll-build:2026-12-16T03:16:31.148Z (kind game-dll-build, stage game_build, elapsed 61.23s vs budget 60.0s, started_utc 03:16:31.148Z). Trigger 03:17:32.378Z (started + elapsed); issue 0.44s later; wake queued 1.645s after trigger / 1.205s after issue. Readiness ready=true score=10 missing=[]; fields present: wait_id, kind, stage, reason, elapsed_seconds, budget_seconds, started_utc, build_id, generation, source_generation=384, request_ids [build-request-b10a38710ca5], paths [devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py]. SQLite issues.evidence query returns exactly one issue carrying this wait_id (this issue); reviews=[] before this review. Reason is readable and matches .dev/dev-loop-console.log line 1604435 exactly: `[GAME BUILD] revision=d59eac68daa7b74e14f842b4f1af0b0b67d4c6fef070445125cd06337e210c05 sources=772 jobs=1 priority=below_normal cache=build\game\objects\efd78c1734aaf4da seeded=0 policy=auto cpu=99.36 ram_mb=1225.0`. Not a truncated raw worker tail, so defect issue-6e08d89b55e3 is not reproduced for this occurrence.

Waited-on build: request build-request-b10a38710ca5 (kind integration, issue-85403918c14e, agent creative-c02-agent3, why "Compile C03 Lua app layer: editor context, default-deny, per-script reload/state/job, GUI/creative bindings, demo project", expected_seconds=180, fingerprint d59eac68daa7b74e14f842b4f1af0b0b67d4c6fef070445125cd06337e210c05). Coord lifecycle: requested 03:16:23.214Z; approved 03:16:23.556Z (auto:peers_idle); queued 03:16:31.146Z; building 03:16:31.249Z; published generation 1314 03:32:05.031Z (coord.build.finished 03:32:05.033Z). Attempt game-dll-20261216T031631606575Z-32fbf5. Console: manifest_snapshot started 03:16:31.633Z (line 1603931); snapshot 1406 sources line 1603945; [GAME BUILD] line 1604435; summary line 1613647 `compiled`:17, `skipped`:756, `object_scan_seconds`:11.178, `compile_seconds`:850.636, `link_seconds`:10.185, `total_seconds`:930.974, `worker_total_seconds`:922.424, `pending_after_generation`:3; slowest 143.69s src/vehicles/vehicle-script-capabilities.cpp line 1613661; change line 1613675; published lines 1613685/1613690. Wait-start-to-publish 933.883s; request created-to-finished 941.823s vs expected_seconds=180; trigger-to-publish 872.653s. Trigger occurred 61.23s into an actively progressing whole-game build (jobs=1 policy=auto host-saturated-aggressive-jobs, cpu=99% ram_mb=1225.0, progress rows updating); true-positive flat 60s budget trigger, not a hang.

Post-build verification for attempt 32fbf5: .dev/post-build-verification/game-dll-20261216T031631606575Z-32fbf5.json shows passed=false completed 03:32:10.496Z, delivery_mode=hot_reload, initial client PID 29652, failures [live client PID changed or disappeared during hot reload: initial=[29652] current=[]; client process is not alive after hot reload; client did not activate generation 1314], restore_requested=true, ready restored to last known good generation 1312. Existing issue-aa030847fd26 already records this false failure from a stale already-exited client PID (PID exited 02:59:45Z); no duplicate issue created. Also console lines 1613756-1613811 (~03:32:14Z) show an unhandled dev-loop daemon exception, OSError [Errno 28] No space left on device in dev_loop/state.py write_json/save_state; exit report .dev/exit-reports/daemon-4848-20261216T033217464820Z.json reports pid 4848 observed 03:32:17.455Z exit_code=1 classification "nonzero process exit; cause unknown" (occurrence appended to issue-1198a47be544). Consistent with that crash/retention: .dev/build-timings has no 32fbf5 summary or resource sidecar now (only 46bacd of 2026-12-16T19:03Z dated 20261216), build/game/generation-1314 is absent, logs/2026-12-16 does not exist (retained 12-16-2026 holds only Server_log_201631.txt). No dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake journal row found in retained logs for this wait_id; direct absence observed, exact drop path inferred from the ENOSPC crash/retention. Resource sample for 32fbf5 is not persisted in brain.db (SQL text search for 32fbf5 finds only issue-aa030847fd26 and creative agent coordination messages); only console build line cpu=99.36 ram_mb=1225.0 and progress rows ~98-99% CPU are known from this review; unavailable fields unknown, never zero, and no host-pressure cause is inferred.

Build identity: evidence.build_id 2026-12-15T15:49:16.422206Z is the runtime EXE artifact id (console line 1603933 `RUNTIME BUILD: 2026-12-15T15:49:16.422206Z:... match=True`), not the in-flight DLL attempt. evidence.generation 1312 is the previously published game DLL before this attempt. In-flight attempt game-dll-20261216T031631606575Z-32fbf5, target generation 1314, and source_generation 384 appear only in console progress rows, not structured wait fields; related_build/related_run empty; no run_id applies to a build wait. Defect issue-9a4503f6ed68 reproduced (occurrence appended).

Wake queue and dispatch: one request file .dev/agent-wake/requests/wake-3c638dd946a6.json (created 2026-12-16T03:17:34.020Z, agent build-wait-reviewer, issue issue-47e13c4276a5, attempts=2, defer_seconds=319048); one wake.queued 2026-12-16T03:17:34.023Z. 685 wake.deferred rows 2026-12-16T03:17:36.272Z to 2026-12-19T19:45:56.515Z: 498 build_in_progress:batch_build_pending, 162 build_in_progress:game_dll_building, 19 wake_quota, 5 build_in_progress:batch_build_active, 1 build_in_progress:game_dll_progress_active; no wake.deferred.override row. 131 wake.daemon.error rows 2026-12-16T20:04:25Z to 2026-12-19T19:54:00Z on wake-3c638dd946a6.json.tmp/.json: 74 Errno 13 Permission denied, 43 WinError 5 access denied, 11 WinError 32 in use, 3 WinError 2 not found. First launch wake.claimed(codex) 2026-12-19T19:44:59.262Z -> wake.launched(codex) 19:44:59.342Z pid 32360; wake log shows codex_models_manager `unknown variant max` and model gpt-6-luna HTTP 400 model_not_found / turn.failed. wake.retry(opencode) 19:45:54.392Z. Final dispatch: wake.adapter(opencode) 19:55:05.322Z -> wake.claimed(opencode) 19:55:05.327Z -> wake.launched(opencode) 19:55:05.362Z pid 12240 -> wake.session 19:55:06.865Z ses_d7020b32effeuBUc1SDmJBH80S -> wake.session.opened 19:55:08.107Z. Queue-to-first-launch 318445.319s (~88h 27m 25.3s); queue-to-final-launch 319051.339s (~88h 37m 31.3s); wait-start-to-final-launch 319114.214s (~88h 38m 34.2s); first-to-final 606.02s (~10m 6.0s). Queue-once held; launch-once and bounded <=5min dispatch failed (two wake.launched events, two adapters for one wait_id). Recurring defects issue-84c584957e65 and issue-07fe45ff3966 reproduced (occurrences appended to both).

Evidence-gap check: sync brain_check.build_resource_gaps listed build-resource-sampling:game-dll-20261219T200102329996Z-24d4fe, :game-dll-20261219T193114304569Z-333cce, :game-dll-20261219T192024986153Z-38d077. All are 2026-12-19 builds unrelated to this 2026-12-16 wait and already appended on issue-b9edd402e658 by prior reviews (ab1643, 38d077, 333cce); no duplicate append or message made here. The waited-on 32fbf5 resource sample is unavailable/persisted nowhere (see above); missing fields remain unknown, not zero.

User context: 1 linked user message (ctx-4112d2906c26) is this automated wake prompt envelope itself (linked_user_message_count=1); no separate user requirement is waiting to be repeated.

Verdict: true positive 60s budget trigger during a progressing whole-game DLL build that published generation 1314; post-build verification then falsely failed on a stale dead client PID (issue-aa030847fd26) and restored ready to 1312, and the dev-loop daemon crashed on ENOSPC shortly after (issue-1198a47be544). Acceptance partially met: per-wait issue fields and exactly-one queued reviewer wake exist (queue-once held); open defects are stale/incomplete build identity and flat 60s budget vs expected 180/build total 930.974s (issue-9a4503f6ed68), ~88h37m late two-launch wake dispatch with 131 daemon queue-file errors (issue-84c584957e65, issue-07fe45ff3966), and missing/pruned dev-loop wait journal and build summary files (wait journal rows unknown; ENOSPC daemon crash observed in console; resource sample unavailable).
