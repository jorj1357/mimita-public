# issue-6477930842b8: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-15T09:51:16.585Z — opencode

<!-- user-context:ctx-1384eb8096c6 -->
Context: `ctx-1384eb8096c6`
Source reference: `ses_d86e2f4a2ffehK4ODxgnDiDwrL:msg_2791d0b6d001DDDsMQDiFXP209`

> MiMITA agent-wake wake-4387cc2ca064 | agent build-wait-reviewer | issue issue-6477930842b8 | task: Review build/test wait issue issue-6477930842b8. The wait is game-dll-build at stage game_build, elapsed 60.273s, wait_id game-dll-build:2026-12-15T07:39:21.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-15T07-40-22.280Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-4387cc2ca064
> Coordination agent: build-wait-reviewer
> Issue: issue-6477930842b8
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-6477930842b8 --agent build-wait-reviewer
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
> Review build/test wait issue issue-6477930842b8. The wait is game-dll-build at stage game_build, elapsed 60.273s, wait_id game-dll-build:2026-12-15T07:39:21.059Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-15T09:56:54.980Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Read-only review from wake-4387cc2ca064 (session ses_d86e2f4a2ffehK4ODxgnDiDwrL). No source/config edits, no build or test started, no closure.

Acceptance: MET for record fields and queue-once. wait_id game-dll-build:2026-12-15T07:39:21.059Z, kind game-dll-build, stage game_build, elapsed 60.273s vs budget 60.0s, started_utc 2026-12-15T07:39:21.059Z, request_ids [build-request-f24aaa210432], source_generation 1, evidence present; readiness ready=true score=10 missing=[]; exactly one issue doc reports this wait_id (issue-6477930842b8; issue-9fece2eed103 only cites it as a positive control). Reviewer wake wake-4387cc2ca064 queued exactly once at 07:40:22.283Z (2.855s after issue creation 07:40:21.428Z), one wake.queued event, one request file.

Wait reality: genuine 60s budget trigger during healthy whole-game DLL attempt game-dll-20261215T073921341220Z-a5333d (request build-request-f24aaa210432, agent Atlas note 021c6b968d26, expected_seconds 120.0). Attempt started 07:39:21.341Z, completed 07:40:28.033Z, total 66.687s, success=true, published generation 1284 at 07:40:28.006Z (66.947s after wait start; trigger 07:40:21.059Z was ~6.9s before publish). Jobs=1 throughout (memory_aware_jobs / host_saturated_aggressive_jobs capacity 1; minimum available memory 1512 MB). Phase/timing: compile 31.375s (3 TUs compiled, 750 skipped; slowest main-init.cpp 16.619s, main-systems.cpp 11.94s, identity provider 2.296s), worker_total 51.454s, link 4.687s, object_scan 2.063s, publish 0.579s. Host CPU mean 57.49%, peak 88.3%. Not a stalled builder.

Wait journal events present: logs/2026-12-15/20261215_073410/dev-loop/events.jsonl lines 131-132: dev-loop.wait.reviewer-wake (07:40:24.019Z, wait_id/issue match, queued=true, adapter codex, launch deferred) and dev-loop.wait.over_budget (07:40:24.019Z, created=true, exact wait record). Journal half of proof_expectation present; missing-journal defect issue-6e2d7b91e7d9 did not recur.

Open defects recurred (appended to existing owners, no duplicate wait issue created):
1. issue-6e08d89b55e3: evidence.reason is a 240-char mid-JSON tail starting 3750.0,"build_attempt_id":"game-dll-20261215T073921341220Z-a5333d","source_generation":1,... rather than a readable stage summary.
2. issue-9a4503f6ed68: evidence.build_id 2026-12-15T06:21:01.501011Z is the prior published EXE artifact id (from issue-207ff3ffbf83), not the in-flight DLL attempt a5333d; no structured build_attempt_id or run_id (build wait, no run). Flat 60s wait budget fired on an attempt whose approved note expected 120s and which published in 66.687s.
3. issue-84c584957e65: wake dispatch very late and multi-launch. 31 wake.deferred (18 wake_quota, 6 batch_build_active, 5 batch_build_pending, 2 game_dll_building), 67 wake.daemon.error on request temp file (WinError 5=53, Errno 13=8, WinError 32=5, WinError 2=1), 3 defer overrides at 09:48:05.647Z (ram 1613mb), 09:51:16.073Z and .075Z (ram 1677mb). Two claims/launches: codex pid 13324 at 09:48:05.764Z, retry 09:48:49.146Z, one wake.failed Errno 13 at 09:51:16.088Z, opencode pid 34912 launched 09:51:16.110Z, session opened 09:51:16.808Z (ses_d86e2f4a2ffehK4ODxgnDiDwrL, attempts=1, defer_seconds=7852). Queue-to-first-launch 7663.481s (~2h07m43.5s); queue-to-final-launch 7853.827s (~2h10m53.8s); wait-start-to-final-launch 7915.051s (~2h11m55.1s). Queue-once held; exactly-one-launch and <=5min prompt-launch target failed.

Evidence-gap review: brain_check.build_resource_gaps lists build-resource-sampling:game-dll-20261215T073921341220Z-a5333d (plus ecaec0 and 35b008); all three were already appended once to issue-136d4553ff92 by wake-eab6d5662a4c and verified present; not duplicated. For a5333d: 62 samples @1s, mean host CPU 57.493%, peak 88.3%, min available memory 1,585,459,200 B, status captured, errors=[]; unavailable matched_prebuild_resource_baseline, host_commit_charge_and_limit, client_mode_independent_confirmation; runtime_alignment mode_unverified (client_mode_unverified, server_actual_mode vehicle_freeplay). Association only, not causation; missing samples unknown, not zero.

User context: 1 linked message (ctx-1384eb8096c6) is this wake prompt itself; no user requirement is being asked to repeat.
