# issue-7e325409bf18: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Agent suggestion

### 2026-12-09T21:42:26.578Z — opencode-rl-evidence-20261209

Build `build-request-406b5ac0b5c5` failed with no compile/link error: `whole DLL build attempt exceeded 1080s during worker` at 2026-12-09T21:36:07Z (attempt game-dll-20261209T211804579900Z-cf9db1, target gen1139, published generation remains 1138). Postmortem `.dev/build-timings/game-dll-20261209T211804579900Z-cf9db1.json`: total 1083.17 s, queue wait max 959.4 s (mean 16.4 s), host CPU peak 100%, min free memory 182 MB. The 7 compiled RL TUs reached the cache; `src/vehicles/vehicle-system.cpp` and `src/terminal/weapon-commands.cpp` were cut off. The largest measured cause is worker-pool starvation by the concurrent RPG build, not RL compile cost. Second finding: the postmortem used expected_seconds=120 from the first unrelated RPG note even though this request declared 600; the overrun ratio is therefore understated and unreliable. Next: wait for `build-request-ee451311a35a` (rpg-phases-2-3) to finish, then retry the RL request on a quiet worker pool; if the remaining `vehicle-system.cpp` compile is still cut off, request a longer attempt budget. No source fix claimed from this failure.

## User context

### 2026-12-09T21:59:04.682Z — opencode

<!-- user-context:ctx-31aa3c1120a2 -->
Context: `ctx-31aa3c1120a2`
Source reference: `ses_da32eca7affeVA7PuuPKPG3JVJ:msg_25cd135a100175g1NIydEDUS5V`

> MiMITA agent-wake wake-50e78e0502cb | agent build-wait-reviewer | issue issue-7e325409bf18 | task: Review build/test wait issue issue-7e325409bf18. The wait is game-dll-build at stage game_build, elapsed 60.031s, wait_id game-dll-build:2026-12-09T21:18:04.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-09T21-19-04.622Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-50e78e0502cb
> Coordination agent: build-wait-reviewer
> Issue: issue-7e325409bf18
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-7e325409bf18 --agent build-wait-reviewer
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
> Review build/test wait issue issue-7e325409bf18. The wait is game-dll-build at stage game_build, elapsed 60.031s, wait_id game-dll-build:2026-12-09T21:18:04.092Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.
