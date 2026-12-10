# issue-fbc19d03a60a: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-09T07:58:29.244Z — opencode

<!-- user-context:ctx-f48762864069 -->
Context: `ctx-f48762864069`
Source reference: `ses_da63064a7ffe86UDMYOg0yVE7j:msg_259cf9df8001iPGQTaolZur3qB`

> MiMITA agent-wake wake-c0418a678c15 | agent build-wait-reviewer | issue issue-fbc19d03a60a | task: Review build/test wait issue issue-fbc19d03a60a. The wait is game-dll-build at stage game_build, elapsed 60.7s, wait_id game-dll-build:2026-12-09T07:40:56.21... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-09T07-41-57.527Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-c0418a678c15
> Coordination agent: build-wait-reviewer
> Issue: issue-fbc19d03a60a
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-fbc19d03a60a --agent build-wait-reviewer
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
> Review build/test wait issue issue-fbc19d03a60a. The wait is game-dll-build at stage game_build, elapsed 60.7s, wait_id game-dll-build:2026-12-09T07:40:56.213Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Agent suggestion

### 2026-12-09T08:00:43.549Z — build-wait-reviewer

Review by build-wait-reviewer (wake-c0418a678c15, 2026-12-09): readiness 10/10 ready, missing [] - no context fields added. Acceptance audit vs journal logs/2026-12-09/20261209_065040_01/dev-loop/events.jsonl:436-437 and .dev/agent-wake/events.jsonl: PASS wait_id game-dll-build:2026-12-09T07:40:56.213Z, stage game_build, elapsed 60.7s/budget 60s, started_utc 2026-12-09T07:40:56.213Z, request_ids [build-request-51e130e60818, 2026-12-09T07:40:52.546Z-cc464104:mode3:game], source_generation 3; exactly one issue (created=true) and one wake queued 2026-12-09T07:41:57.530Z. FAIL evidence identity/reason: evidence.build_id=2026-12-09T06:49:27.878121Z is stale EXE latest_build (devscripts/dev-loop.py:4076 self.latest_build), not attempt game-dll-20261209T074057017982Z-4c4aac (wait dict dev-loop.py:4068-4080 has no attempt_id); generation=null at fire (published 1132 later); evidence.reason is tail fragment 'threading,\"raw\":\"backwards jump threading...' because _record_game_build_output sets game_build_detail=line[-240:] (dev-loop.py:3241,3271) and wait reason=game_build_detail (4072) - tracked on issue-6e08d89b55e3 (new, unowned) and identity on issue-7d3dcfd7433b (in_review), not duplicated here. NOT A STALL (high confidence): flat wall-clock budget WAIT_ISSUE_SECONDS=60 (dev-loop.py:116-117; check 4066-4070 elapsed>=60, no progress condition) fired on a progressing build whose note expected_seconds=600 (journal:432; .dev/build-timings/game-dll-20261209T074057017982Z-4c4aac.json); TUs completed before fire: module-identity-provider.cpp 3.233s ended 07:41:23Z, src/gui/gui-window.cpp 19.431s ended 07:41:43Z, src/terminal/weapon-commands.cpp 30.341s ended 07:41:54Z (journal:433-435); terminal ok gen1132 total 308.961s (journal:447) / timing 313.41s compile 251.517s link 27.277s compiled 6 skipped 729, postmortem budget class=under overrun -286.59s vs 600s. Queue waits slowed but did not stop progress (src/input/input-poll.cpp queue_wait 88.012s compile 159.594s; engine-tick-ui-game-hud.cpp queue 30.374s), no-progress share 0. Wake: queued once, launched twice attempts=2 - codex claimed/launched 07:42:16.534/16.607Z pid4060 exited, retry 07:53:27.717Z, opencode claimed/launched 07:58:27.139/27.177Z pid30040; queue-to-final-launch 989.6s >5min bound (occurrence appended to issue-84c584957e65). Secondary anomaly for the next reviewer (issue-fccf7c930280, journal:510-511 07:58:27.229Z): its reviewer-wake launch_result (last 2000 chars of agent-wake run --once stdout, devscripts/build_friction.py:266-273) contains THIS wake prompt and pid30040, 52ms after the opencode launch - run --once drained the older queued wake, so that journal row misattributes the launch; mechanism inferred from code+timestamps, not owner-confirmed, recorded here only as cross-link. Resource gaps: 4c4aac and f369ad already appended to issue-136d4553ff92 at 2026-12-09T07:47:24-25Z (checked first, not duplicated); bce2a9 gap appended once there by this review. Next discriminating check (owner left unclaimed, no fix claimed): gate game-dll waits on no-progress (age of last stage/file event) and/or note expected_seconds instead of flat 60s wall-clock, and carry build_attempt_id + last progress path/time in wait evidence (reason from stage label, not raw tail); verify on the next >60s successful build that no issue fires while TUs complete and evidence IDs match the timing JSON. Unknown: whether the 88s queue wait was host-pressure-caused - matched_prebuild_resource_baseline/host_commit_charge_and_limit/journal_aligned_live_mode_workload_and_frame_tick_metrics unavailable (unknown, not zero).
