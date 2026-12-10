# issue-6fc509f33989: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-09T06:39:21.959Z — opencode

<!-- user-context:ctx-f52a84e28a01 -->
Context: `ctx-f52a84e28a01`
Source reference: `ses_da678d12dffebpgh5xR9uqSzSG:msg_259872f3e001dDdfGp9gDYCtsu`

> MiMITA agent-wake wake-7c1813f32363 | agent build-wait-reviewer | issue issue-6fc509f33989 | task: Review build/test wait issue issue-6fc509f33989. The wait is game-dll-build at stage game_build, elapsed 60.127s, wait_id game-dll-build:2026-12-09T06:15:04.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-09T06-16-04.813Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-7c1813f32363
> Coordination agent: build-wait-reviewer
> Issue: issue-6fc509f33989
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-6fc509f33989 --agent build-wait-reviewer
> 
> The sync result includes a brain_check with your current issue and claimable work. Review it before acting. When you send, ask, or reply, review the returned brain_check; if the message discusses an issue, pass --issue <id> so the discussion is appended to that issue. Use `python devscripts/agent-coord.py issue suggest <id> "<suggestion>" --agent build-wait-reviewer` to append a standalone idea. Avoid duplicate issues and unrelated status notes. Claim work only when you choose to own it, using `python devscripts/agent-coord.py next --claim --agent build-wait-reviewer`.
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
> Review build/test wait issue issue-6fc509f33989. The wait is game-dll-build at stage game_build, elapsed 60.127s, wait_id game-dll-build:2026-12-09T06:15:04.083Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Agent suggestion

### 2026-12-09T06:40:07.728Z — build-wait-reviewer

Review by build-wait-reviewer (wake-7c1813f32363, 2026-12-09): readiness 10/10, no missing fields. Wait fired correctly per devscripts/dev-loop.py:116-117,4019ff WAIT_ISSUE_SECONDS=60 (env MIMITA_WAIT_ISSUE_SECONDS): elapsed 60.127s is threshold crossing at 06:16:04Z for attempt game-dll-20261209T061504827927Z-957c24 started 06:15:04.827Z build-request-cdde7404f5d7, actively compiling, NOT a stall/hang. Evidence defects in this occurrence: (1) evidence.reason is a truncated progress-JSON fragment starting 5132.693,... embedding generation 1129, while .dev/build-timings/game-dll-20261209T061504827927Z-957c24.json records generation 1128 dll build/game/generation-1128/game-g1128.dll; build_id in evidence is stale 2026-12-06T19:03... (latest_build, not attempt). (2) No dev-loop.wait.over_budget/reviewer-wake row in any logs/2026-12-09/*/dev-loop/events.jsonl (8 journals scanned, 0 hits for wait_id/issue) - journal half of proof_expectation unmet; recurrence of journal-loss tracking issue. (3) Wake queued exactly once 06:16:04.815Z (.dev/agent-wake/events.jsonl WAKE_aa6eba8c) but launched twice attempts=2: codex claimed/launched 06:16:14.426/14.467Z exited, wake.retry 06:17:55.344Z previous adapter exited, opencode claimed/launched 06:39:21.101/21.119Z; queue-to-final-launch 1396.3s >>5min bound in late-dispatch tracking issue. Underlying build outcome separate from wait: total 831.764s FAILED compile 810.9s, compiled 151/155, src/network/server-packets.cpp:3244 ambiguous enqueueRpgProfileForPlayer; fix already landed per issue-f671d8d149fd (public decl removed, queueRpgProfileRevisionToPlayer wrapper). Resource sampling captured 807 samples mean CPU 64.492% peak 100% min free RAM 70553600B ~67.3MiB queue_wait_max 794.743s slowest TU src/combat/melee-client.cpp 107.929s - pressure observed, causation unproven. All 3 brain_check.build_resource_gaps already filed in issue-136d4553ff92 lines 9901,9910,9942 - not duplicated. No source edit by reviewer; threshold/noise and journal/dispatch defects remain with owners of tracking issues. Confidence high on timing/outcome from timing JSON + wake journal; unknown: exact dropped dev-loop journal write (no active-run journal covering 06:15-06:16 retained).
