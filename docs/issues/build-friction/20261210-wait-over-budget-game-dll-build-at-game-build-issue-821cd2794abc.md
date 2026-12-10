# issue-821cd2794abc: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-10T02:53:26.865Z — opencode

<!-- user-context:ctx-86d505df81fb -->
Context: `ctx-86d505df81fb`
Source reference: `ses_da2214af6ffeS7VrmMVKf3Bq3U:msg_25ddeb536001aFdK30g0Hoo0tf`

> MiMITA agent-wake wake-c8810ef0ba34 | agent build-wait-reviewer | issue issue-821cd2794abc | task: Review build/test wait issue issue-821cd2794abc. The wait is game-dll-build at stage game_build, elapsed 61.037s, wait_id game-dll-build:2026-12-10T02:26:26.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-10T02-27-28.157Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-c8810ef0ba34
> Coordination agent: build-wait-reviewer
> Issue: issue-821cd2794abc
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-821cd2794abc --agent build-wait-reviewer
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
> Review build/test wait issue issue-821cd2794abc. The wait is game-dll-build at stage game_build, elapsed 61.037s, wait_id game-dll-build:2026-12-10T02:26:26.368Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (reviewed-evidence-appended-no-code-fix-claimed)

### 2026-12-10T03:03:14.198Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer build-wait-reviewer (wake-c8810ef0ba34). Readiness already complete: ready=true score 10/10 missing=[] (issue readiness re-run), so no reproduction/expected/acceptance/paths/proof fields needed completion.

Direct observations: wait_id game-dll-build:2026-12-10T02:26:26.368Z stage game_build elapsed 61.037s budget 60.0s request build-request-13b2c9fe1b7c revision 9c77ef5d978c7ed3848e0ad7d9bcde2d83477c4abf58939abbe68cca817cff9d. Attempt game-dll-20261210T022626620896Z-b2b9e1 (.dev/build-timings/game-dll-20261210T022626620896Z-b2b9e1.json and .jsonl timeline): started 2026-12-10T02:26:26.621Z completed 2026-12-10T02:28:11.305Z total 104.684s success=true generation 1159 dll build/game/generation-1159/game-g1159.dll compiled 3 skipped 734. Postmortem: compile 67.546s link 18.316s publish 1.303s validation 2.595s worker_total 92.249s; slowest src/engine/whole-game-entry.cpp 64.362s, src/network/multiplayer-physical-entities.cpp 61.467s, identity-provider 1.895s; note expected_seconds=600 class=under overrun=-495.316s; request approved auto:peers_idle, approved-to-terminal 118.409s. Timeline: [GAME BUILD] 2026-12-10T02:26:39.957Z cpu=95.51 ram_mb=4157.1 jobs=8; both TUs started 2026-12-10T02:26:40.6Z. Resource sampling captured 103 samples x 1s over 104.675s, mean CPU 96.78% peak 100% min available RAM 2766.1MB.

Wake/dedupe: .dev/agent-wake/requests/wake-c8810ef0ba34.json created 2026-12-10T02:27:28.157Z for this issue, launched 2026-12-10T02:53:25.678Z; rg for the full wait_id across .dev and docs/issues found only this issue doc and that wake request. devscripts/build_friction.py:132-170 _wait_issue/record_wait_incident dedupes by exact wait_id (existing -> occurrence append, else create).

Recurrence (not the same wait_id): issue-d06b099cf124 wait 2026-12-10T02:52:21.820Z elapsed 60.868s request build-request-5c41002ef9be attempt game-dll-20261210T025221986629Z-482e32. Per build_friction.py:147-149 a new wait_id gets a new issue by design. Issue list kind=build-friction limit=100 contains dozens of identical Wait over budget game-dll-build at game_build issues.

Inference (labelled): this attempt published successfully in 104.7s, well under its 600s note budget; each changed TU alone exceeded 60s, so the 60s wait budget fires mid-build for normal successful builds of this size, not only abnormal waits. Confidence high for this attempt, medium for generalisation from the recurrence examples above.

Unknowns: resource_sampling.unavailable_fields = matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics. Missing is unknown, not zero; do not infer host pressure caused the duration beyond observed build-period CPU. No proof record matching this issue/attempt in proof status scan (245 proofs); no runtime behaviour proof claimed - published DLL is compile/link evidence only.

Suggestion for a separately-claimed owner fix (not edited here): compare the 60s game_build wait budget against note expected_seconds/postmortem budget class, or aggregate game_build occurrences, before waking per build. Smallest check: count game_build wait issues versus published under-budget builds in postmortems. No source edited by this reviewer.
