# issue-77475a717189: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-10T18:40:08.236Z — opencode

<!-- user-context:ctx-b5c9074e220c -->
Context: `ctx-b5c9074e220c`
Source reference: `ses_d9ebe9450ffeWwVYXNoEuMRO2E:msg_261416bed00156sIB7aoOC1SfP`

> MiMITA agent-wake wake-fe4abb155928 | agent build-wait-reviewer | issue issue-77475a717189 | task: Review build/test wait issue issue-77475a717189. The wait is game-dll-build at stage game_build, elapsed 60.591s, wait_id game-dll-build:2026-12-10T18:21:12.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-10T18-22-15.456Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-fe4abb155928
> Coordination agent: build-wait-reviewer
> Issue: issue-77475a717189
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-77475a717189 --agent build-wait-reviewer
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
> Review build/test wait issue issue-77475a717189. The wait is game-dll-build at stage game_build, elapsed 60.591s, wait_id game-dll-build:2026-12-10T18:21:12.654Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Agent suggestion

### 2026-12-10T18:48:17.865Z — build-wait-reviewer

REVIEW (build-wait-reviewer, wake-fe4abb155928): Mechanism worked as specified; no missing fields (readiness 10/10, ready=true). Timeline from .dev/agent-coord/events.jsonl + .dev/build-timings/game-dll-20261210T182114228072Z-b3c2d5.json: build-request-c5bf2d58cb86 (creator-studio-physics-playground-all, issue-5534074d9309) approved 18:20:58Z (auto:no_response), queued 18:21:12Z, building 18:21:13Z; issue-77475a717189 opened 18:22:13Z at elapsed=60.591s/stage=game_build (budget 60s); wake-fe4abb155928 queued exactly once 18:22:15Z. The wait was NOT stuck: attempt b3c2d5 ran 18:21:14Z-18:24:47Z (total 213.059s) and FAILED in changed_source_preflight (192.444s) on src/luau/luau-script-host.cpp:748 'ServerNpcRewardShareView does not name a type' (+751 view undeclared, 772 json init) — a code fault owned by creator-studio-physics-playground-all/issue-5534074d9309, not by the wait policy. Host pressure aggravated it: peak CPU 100%, mean 85.7%, min free RAM 2251MB (resource.json). Two findings for owner (devscripts/build_friction.py, devscripts/dev-loop.py): (1) a flat 60s game_build budget fires on every legitimate whole-game build (this attempt expected_seconds=600), so it logs duration rather than detecting stalls — consider a stage/progress-relative budget or progress-heartbeat exemption; (2) wake delivery took ~18min (queued 18:22:15Z, codex claimed 18:28:14Z, opencode fallback launched 18:40:06Z) despite the 1-min trigger. No source edited by reviewer per instructions; code fix to claim separately under issue-5534074d9309. Confidence high on timeline/failure (timing JSON + coord journal agree); cause of wake adapter delay unknown.

## Agent suggestion

### 2026-12-10T18:48:29.927Z — build-wait-reviewer

REVIEW test marker build-wait-reviewer-77475
