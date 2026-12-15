# issue-1767801be637: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-15T03:55:53.045Z — opencode

<!-- user-context:ctx-1b9e137c1156 -->
Context: `ctx-1b9e137c1156`
Source reference: `ses_d882854e6ffe907ooiUWfyfipt:msg_277d7ab72001odqccSbZFjLcjo`

> MiMITA agent-wake wake-f7afd112911c | agent build-wait-reviewer | issue issue-1767801be637 | task: Review build/test wait issue issue-1767801be637. The wait is game-dll-build at stage game_build, elapsed 60.809s, wait_id game-dll-build:2026-12-14T21:16:38.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-14T21-17-40.403Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-f7afd112911c
> Coordination agent: build-wait-reviewer
> Issue: issue-1767801be637
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-1767801be637 --agent build-wait-reviewer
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
> Review build/test wait issue issue-1767801be637. The wait is game-dll-build at stage game_build, elapsed 60.809s, wait_id game-dll-build:2026-12-14T21:16:38.584Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-15T04:08:10.606Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer
Wake: wake-f7afd112911c; session ses_d882854e6ffe907ooiUWfyfipt
Review of wait occurrence game-dll-build:2026-12-14T21:16:38.584Z
Verdict: confirmed-with-open-defects. The wait was a real 60 s budget trigger during a 68.54 s successful whole-game DLL build (generation 1245 published), not a stalled builder or false timeout. The issue record and the single queued reviewer wake exist. Open defects: stale/incomplete build identity and raw-truncated reason in evidence, missing dev-loop wait journal events, and reviewer dispatch ~6 h 38 m late with two launches and daemon request-file lock errors. Read-only review: no source/config edit, no build, no test run, no claim, no behavior proof claimed.

1) Acceptance check (issue-1767801be637)
- MET: wait_id game-dll-build:2026-12-14T21:16:38.584Z; kind game-dll-build; stage game_build; elapsed_seconds 60.809 vs budget_seconds 60.0; started_utc 2026-12-14T21:16:38.584Z; request_ids [build-request-65188dee75df]; paths devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py. Readiness ready=true score=10 missing=[]; reproduction/expected_behavior/acceptance/paths/proof_expectation are all present.
- MET: exactly one reviewer wake is queued for this wait occurrence: wake-f7afd112911c, wake.queued 2026-12-14T21:17:40.406Z, one request file. Read-only SQL on .dev/agent-coord/brain.db returns exactly 1 issue whose evidence.wait_id matches this wait_id (issue-1767801be637).
- PARTIAL: build/run identity in evidence is stale/incomplete. evidence.build_id is 2026-12-14T02:38:11.339880Z (not the 2026-12-14T21:16:39 attempt), evidence.generation is 1244 while the attempt published generation 1245, and the actual build_attempt_id game-dll-20261214T211639167626Z-5433b7 appears only inside the truncated reason tail.
- DEFECT: evidence.reason is an unreadable mid-JSON tail: `94.523,"build_attempt_id":"game-dll-20261214T211639167626Z-5433b7","source_generation":36,"generation":1245,"revision":"3b6a41a969b20aa340a17c00ea1079de4349828b66c37e30217e265187ea7528","progress_write_ms":20.204,"record_overhead_ms":24.05}` (same truncation defect as issue-6e08d89b55e3).
- MISSING: no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists for this wait_id in retained journals. Scanned logs/**/events.jsonl: 0 hits. logs/2026-12-14 contains only run dir 20261214_192338 (server runtime only, no dev-loop/ directory). The journal half of proof_expectation is absent (same defect as issue-6e2d7b91e7d9).
- PARTIAL: wake dispatch was 23,891.5 s late and launched twice (codex, then opencode); queue-once held, but launch-once and prompt dispatch did not.

2) Waited-on build facts (.dev/build-timings/game-dll-20261214T211639167626Z-5433b7.json and .jsonl)
- Attempt game-dll-20261214T211639167626Z-5433b7 succeeded: started 2026-12-14T21:16:39.177Z, build.completed 21:17:47.459Z, total_seconds 68.54; published generation 1245 at 21:17:47.509Z; revision 3b6a41a969b20aa340a17c00ea1079de4349828b66c37e30217e265187ea7528; DLL build/game/generation-1245/game-g1245.dll; request build-request-65188dee75df; note agent rl-physics-gate1 expected_seconds 60.0 (overrun 8.54 s); changed_paths [devscripts/rocketgpu_fullstate_worker.cpp]; cache compiled 1 / skipped 740.
- At the 60.809 s trigger (21:17:39.393Z) the build was ~4 s into link (compile phase ended 21:17:34.896Z, link ended 21:17:44.206Z), about 8.1 s before completion.
- Measured phases: toolchain_setup 22.271 s (subphases dependency.rocketgpu_cpu 14.287 s, dependency.rocketsim_static 7.261 s), compile phase 11.577 s (worker compile 1.974 s; slowest TU module-identity-provider.cpp 1.706 s), link 9.310 s (link.input_verify 9.582 s), object_cache_scan 3.186 s, publish 1.477 s, manifest_snapshot 0.552 s, coherence_validation 0.746 s, vendor_compile 0.014 s.
- Resource sidecar: 67 samples at 1 s; mean host CPU 91.03%, peak 100%; minimum available memory 827.1 MB (867,229,696 B); postmortem suggestion flags resource pressure. Unavailable: matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics. Observation is association only, not causation.

3) Wake dispatch facts (.dev/agent-wake/events.jsonl, .dev/agent-wake/requests/wake-f7afd112911c.json)
- wake.queued 2026-12-14T21:17:40.406Z. 120 wake.deferred 21:17:41.479Z -> 2026-12-15T03:45:57.768Z: 65 build_in_progress:batch_build_pending, 52 build_in_progress:game_dll_building, 3 wake_quota.
- First override 2026-12-15T02:47:14.717Z (defer_override:resource_pressure:ram:1187mb, age 19774.3 s); codex claimed/launched 02:47:14.827/02:47:15.112Z (pid 29800); wake.retry 02:48:25.731Z switched to opencode after 70.6 s without session delivery.
- Second override 03:55:51.829Z (defer_override:resource_pressure:ram:2656mb, age 23891.4 s); opencode claimed/launched 03:55:51.851/03:55:51.908Z (pid 8048); session ses_d882854e6ffe907ooiUWfyfipt matched 03:55:53.452Z; GUI tab opened 03:55:54.193Z.
- Queue-to-final-launch 23,891.5 s (~6 h 38 m 11.5 s); request attempts=2; two wake.launched events for one wait_id.
- 315 wake.daemon.error events on requests/wake-f7afd112911c.json.tmp from 6 daemon PIDs (772, 2440, 5052, 18392, 26100, 29412): WinError 5 access denied 159, WinError 32 in use 81, Errno 13 permission denied 73, WinError 2 not found 2.

4) Recurrences appended (no duplicate wait issue created)
- issue-84c584957e65: late/duplicate over-budget reviewer wake dispatch.
- issue-6e08d89b55e3: raw-truncated wait-issue reason field.
- issue-6e2d7b91e7d9: missing dev-loop wait journal events.
- Gaps from this activation's brain_check.build_resource_gaps (3 current-build gap_keys) appended to issue-136d4553ff92.
- Wait-policy note: the 60 s wait budget fires for an active successful build whose measured floor here is toolchain/dependency setup + link rather than compilation; whether to exempt active single-TU builds or raise the budget is a policy decision for the wait-policy/build owners. No code fix is claimed by this review.
