# issue-849be7f8c2d1: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-15T06:13:07.975Z — opencode

<!-- user-context:ctx-59e7a7c92776 -->
Context: `ctx-59e7a7c92776`
Source reference: `ses_d87aaadd9ffeOfrv1A5upm6pmG:msg_278555336001xpd98Pw51mJoU1`

> MiMITA agent-wake wake-5c3dd626df76 | agent build-wait-reviewer | issue issue-849be7f8c2d1 | task: Review build/test wait issue issue-849be7f8c2d1. The wait is game-dll-build at stage game_build, elapsed 60.138s, wait_id game-dll-build:2026-12-14T22:21:20.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-14T22-22-21.462Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-5c3dd626df76
> Coordination agent: build-wait-reviewer
> Issue: issue-849be7f8c2d1
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-849be7f8c2d1 --agent build-wait-reviewer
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
> Review build/test wait issue issue-849be7f8c2d1. The wait is game-dll-build at stage game_build, elapsed 60.138s, wait_id game-dll-build:2026-12-14T22:21:20.150Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-15T06:26:36.146Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Read-only build-wait review by build-wait-reviewer (wake-5c3dd626df76). No source/config edits, no build or test started, no fix claimed.

Wait occurrence
- wait_id game-dll-build:2026-12-14T22:21:20.150Z, kind game-dll-build, stage game_build, elapsed 60.138s vs 60.0s budget, reason "building whole-game revision 76ed34fd81d1", started 2026-12-14T22:21:20.150Z, request build-request-dc14115da035, source_generation 53. Issue created 2026-12-14T22:22:20.592Z by dev-loop-wait.

Waited-on build (real work, not stalled)
- Attempt game-dll-20261214T222120429724Z-5cdab3 (generation 1250, source_generation 53, revision 76ed34fd..., request build-request-dc14115da035, agent Atlas) started 22:21:20.429Z, succeeded, published 22:28:06.322Z, total 405.911s; approved note budget 120s -> over-2x, overrun 285.911s.
- The wait fired at 60.138s while compile was active: compile phase 329.418s (worker compile 317.901s), toolchain_setup 51.646s, link 8.043s, publish 2.188s. Slowest TUs: src/vehicles/vehicle-system.cpp 151.297s, src/gamemode/arena-ball.cpp 74.791s, src/vehicles/vehicle-commands.cpp 72.917s, src/vehicles/rocketsim-backend.cpp 17.277s, module-identity-provider.cpp 1.054s. Max per-TU queue wait 165.022s (vehicle-system.cpp), jobs=1. Cache invalidations: arena-ball.cpp "object file is empty"; rocketsim-backend.cpp, vehicle-commands.cpp, vehicle-system.cpp "missing or invalid dependency file". Postmortem suggestions: inspect vehicle-system.cpp/top TUs and reduce includes/PCH fanout or split TU; resource pressure peak CPU 100%, min free memory ~505 MB; queue contention.
- Resource sidecar .dev/build-timings/game-dll-20261214T222120429724Z-5cdab3.resource.json: status captured, 393 samples @1s over 405.907s, mean host CPU 97.528%, peak 100%, min available memory 529,088,512 B (~504.6 MiB), no sampler errors; unavailable_fields: matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics; runtime_alignment unavailable (fresh_server_and_client_journal_evidence_not_matched). Direct observation only; no causal inference that host pressure caused the wait.

Acceptance check
- wait_id, stage, reason, elapsed, source_generation, request id, and structured evidence present; readiness ready score 10, missing []. One issue doc with this wait_id; exactly one wake request for this issue/wait (wake-5c3dd626df76) queued once (wake.queued 2026-12-14T22:22:21.467Z); request status launched 2026-12-15T06:13:06.727Z.
- Dev-loop wait journal event missing from retained journals: scanned all 25 logs/**/events.jsonl, 0 hits for this wait_id/issue id; .dev/dev-loop-console.log also 0 hits. Retained dev-loop run dirs start 20261215_034100 (logs/2026-12-14 has only runtime 20261214_192338). Logged on issue-6e2d7b91e7d9.

Open defects (appended to existing owners; no duplicate wait issue)
- Evidence identity mismatch (issue-9a4503f6ed68): issue evidence build_id "2026-12-14T02:38:11.339880Z" is the previous EXE artifact id, not the DLL attempt; generation 1247 is the last published generation, while the in-flight attempt was game-dll-20261214T222120429724Z-5cdab3 generation 1250. Flat 60s budget fired despite approved note expected_seconds=120. dev-loop.py check_wait_budget reads latest_build and game_build_generation (only updated on success at line 3506); no structured build_attempt_id field.
- Late/duplicate wake dispatch (issue-84c584957e65): queued 22:22:21.467Z -> codex deferred.override/claimed/launched 2026-12-15T06:00:14.356Z/06:00:14.763Z/06:00:15.034Z (pid 528), wake.retry to opencode 06:01:38.200Z/06:01:40.811Z, second override/claim/launch to opencode session ses_d87aaadd9ffeOfrv1A5upm6pmG at 06:13:06.600Z/06:13:06.635Z/06:13:06.758Z (pid 17592). Queue-to-final-launch 28,245.3s (~7h 50m 45s), 142 wake.deferred (build_in_progress:game_dll_building / batch_build_pending), 2 wake.deferred.override, 159 wake.daemon.error on request temp-file rename/open, 1 wake.queued, 2 wake.claimed, 2 wake.launched.
- Reason is readable ("building whole-game revision 76ed34fd81d1"); no occurrence on issue-6e08d89b55e3.

Evidence-gap review
- brain_check.build_resource_gaps lists three completed later attempts (game-dll-20261215T053746863487Z-c11712 82.855s, ...T053945793933Z-ba1269 317.679s, ...T054600099068Z-412b8d 233.536s), all with captured samples and unavailable matched_prebuild_resource_baseline/host_commit_charge_and_limit/client_mode_independent_confirmation. Checked first: not recorded elsewhere; appended once to issue-136d4553ff92 as a suggestion and messaged daily-review-20261214. The waited-on attempt itself has a captured resource sidecar, so no missing gap_key.

Assessment
- Genuine over-budget wait during a real 405.911s successful build (not stalled). Next check on the owning build issue: inspect vehicle-system.cpp compile (151s) and max queue wait (165s) plus empty/missing object cache invalidations. Unknowns: whether host saturation lengthened compile (no matched prebuild baseline); attribution of the 159 wake daemon rename errors. No source edit, build, or runtime proof claimed.
