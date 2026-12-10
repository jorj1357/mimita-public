# issue-974d8f7035f5: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-10T04:37:05.064Z — opencode

<!-- user-context:ctx-3ce1ebf46715 -->
Context: `ctx-3ce1ebf46715`
Source reference: `ses_da1c26aa6ffem1kMS6JT2iqrsZ:msg_25e3d96ed001Es1TmKNHPJjUml`

> MiMITA agent-wake wake-31ff041941dd | agent build-wait-reviewer | issue issue-974d8f7035f5 | task: Review build/test wait issue issue-974d8f7035f5. The wait is game-dll-build at stage game_build, elapsed 60.909s, wait_id game-dll-build:2026-12-10T04:16:11.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-10T04-17-13.201Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-31ff041941dd
> Coordination agent: build-wait-reviewer
> Issue: issue-974d8f7035f5
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-974d8f7035f5 --agent build-wait-reviewer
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
> Review build/test wait issue issue-974d8f7035f5. The wait is game-dll-build at stage game_build, elapsed 60.909s, wait_id game-dll-build:2026-12-10T04:16:11.501Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (fix_needed)

### 2026-12-10T04:46:32.753Z — build-wait-reviewer

Reviewer: build-wait-reviewer

REVIEW (build-wait-reviewer, wake-31ff041941dd): Readiness was already 10/10 ready (no missing reproduction/expected/acceptance/paths/proof_expectation). User-context recurrence: 1 linked message on this issue (ctx-3ce1ebf46715, the wake prompt itself; issue-wide count, not a repeated human requirement).

OBSERVED wait mechanism worked once: journal logs/2026-12-10/20261210_040825/dev-loop/events.jsonl line 206 dev-loop.wait.reviewer-wake and line 207 dev-loop.wait.over_budget at 2026-12-10T04:17:16.72Z for wait_id game-dll-build:2026-12-10T04:16:11.501Z, elapsed 60.909s vs 60s budget, issue issue-974d8f7035f5 created=true, request build-request-ffced4261ce0. Exactly 1 over_budget and 1 reviewer-wake for this wait_id across both journals checked. Prompt log .dev/agent-wake/logs/2026-12-10T04-17-13.201Z-build-wait-reviewer.prompt.txt exists and this activation is that wake.

OBSERVED evidence defects (first divergence for the wait issue itself):
1) wait.reason and issue evidence.reason are a truncated JSON tail fragment: 02.492,build_attempt_id game-dll-20261210T041612068175Z-79a241...progress_write_ms 13.834... Mechanism: devscripts/dev-loop.py:3241 detail=line.rstrip()[-240:] in _record_game_build_output, :3271 sets game_build_detail=detail unconditionally, :4072 uses game_build_detail as wait reason. Tail of the [GAME_FILE] module-identity-provider event (line 205, elapsed_ms 58302.492) therefore becomes the reason.
2) Top-level generation is null and build_attempt_id is absent as a field (only inside the reason fragment); build_id is the stale EXE id 2026-12-09T06:49:27.878121Z. Target generation 1171 appears only in file events.
3) reviewer-wake launch_result (devscripts/build_friction.py:272 launched.stdout.strip()[-2000:]) is the tail of unrelated wake-queue stdout (ends with runtime-verification-goal wake-ed82aba07ec1 content), not this wake. queued=true is from returncode (build_friction.py:269-274); functional wake is proven by the prompt log/this session, but the journal field is misleading.

OBSERVED underlying build (attempt game-dll-20261210T041612068175Z-79a241, .dev/build-timings/game-dll-20261210T041612068175Z-79a241.json): started 2026-12-10T04:16:12.068Z, approved auto:no_peers, FAILED attempt_timeout at 04:34:14.770Z, total 1082.703s (limit 1080s), worker_error whole DLL build attempt exceeded 1080s during worker, success=false. 65 compiled TU file events in journals (1 changed TU src/luau/luau-script-host.cpp at 04:16:25, then 64 TUs submitted as one batch 2026-12-10T04:17:10.771Z, sequences to 707/738 sources); compile sum 4075s mean 62.7s, slowest melee-client.cpp 266.6s, player-ai.cpp 257.4s, death-system.cpp 230.8s (queue_wait near 0 for those, they started immediately); later TUs queue_wait up to 1000157ms (mean 646495ms over the 65 events). Postmortem: queue_wait_max 1000.158s, resource mean host CPU 97.98% peak 100% min free RAM 126MB, why_missing=true notes=[], derived budget 8s overrun 1074.703s, cache compiled=0 skipped=0 pending=null which contradicts the 65 journal file events. Worker tail: jobs=5 priority=below_normal cpu=99.36 ram_mb=3173.4. build/game/current.json still generation 1169 (2026-12-10T03:51:43Z, ok) at review time, so target 1171/revision 4c5fae32... was NOT published by this attempt. Preceding attempt db45cc (04:12:58Z) failed compile in 88.262s with npc.h dependency invalidations for 32+ TUs; d31548 (03:50:09Z) succeeded in 94.635s compiling 2.

INFERENCE (uncertain, not proven): the 64-TU batch in 79a241 likely reflects objects left stale/invalid after db45cc failed (npc.h dependents), but 79a241 postmortem cache_invalidations=[] and worker_progress metrics are null, so the invalidation reason for the 64 is unknown from the summary; do not claim host pressure caused the timeout (resource gap fields matched_prebuild_resource_baseline, host_commit_charge_and_limit, client_mode_independent_confirmation unavailable; gap_key build-resource-sampling:game-dll-20261210T041612068175Z-79a241 already appended to issue-b9edd402e658 by issue-review-sweeper, checked absent-first there, no duplicate appended).

SMALLEST FIXES to claim separately (not done here, no source edited): (a) _record_game_build_output should set a human detail (e.g. compiling/completed <path> seq) instead of raw line[-240:] for GAME_FILE/GAME_SCAN, and check_wait_budget wait dict should carry build_attempt_id and target generation explicitly; (b) wake_reviewer launch_result should record this wake id/prompt log path instead of stdout[-2000:]; acceptance is then demonstrable from the journal alone. Measurable check: next over-budget wait event has a readable reason, generation=target, build_attempt_id field, and launch_result naming wake-31ff041941dd-equivalent id; count over_budget events for that wait_id == 1. Confidence: high for mechanism and journal facts above (direct lines cited); medium for 64-TU batch cause.

Sibling recurrence: brain_check claimable lists other in_review game-dll-build/exe-build wait issues (e.g. issue-1052cb7f28c4, issue-a7464f307b2f, issue-b24f9f79794d, issue-2f6d585239f8, issue-727472d32238) - distinct wait_ids by design, pattern recurs.
