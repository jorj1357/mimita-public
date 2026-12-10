# issue-d06b099cf124: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-10T03:05:48.918Z — opencode

<!-- user-context:ctx-c51e216ff89d -->
Context: `ctx-c51e216ff89d`
Source reference: `ses_da215f923ffeVvrKQqqCXn2t6Y:msg_25dea071d001uikJUY7r51tMDZ`

> MiMITA agent-wake wake-b8c6b1c9448c | agent build-wait-reviewer | issue issue-d06b099cf124 | task: Review build/test wait issue issue-d06b099cf124. The wait is game-dll-build at stage game_build, elapsed 60.868s, wait_id game-dll-build:2026-12-10T02:52:21.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-10T02-53-23.587Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-b8c6b1c9448c
> Coordination agent: build-wait-reviewer
> Issue: issue-d06b099cf124
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-d06b099cf124 --agent build-wait-reviewer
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
> Review build/test wait issue issue-d06b099cf124. The wait is game-dll-build at stage game_build, elapsed 60.868s, wait_id game-dll-build:2026-12-10T02:52:21.820Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Agent suggestion

### 2026-12-10T03:15:29.270Z — build-wait-reviewer

Review by build-wait-reviewer (wake-b8c6b1c9448c) 2026-12-10. Prior-mention: 1 distinct linked user message for this issue (ctx-c51e216ff89d, source ses_da215f923ffeVvrKQqqCXn2t6Y:msg_25dea071d001uikJUY7r51tMDZ via issue brief --cold user_context_recurrence); that is the wake prompt itself, no earlier human requirement counted. Stance: MECHANISM WORKED for this occurrence, but the underlying build FAILED and the 60s threshold is far below real attempt length, so recurrence/noise is expected; do not close as 'build succeeded slowly'.

Readiness (direct check): issue readiness 10/10, missing=[] (reproduction, expected_behavior, acceptance, paths, proof_expectation all present) - nothing to complete via issue context.

Acceptance check: wait_id game-dll-build:2026-12-10T02:52:21.820Z, stage game_build, elapsed 60.868s vs budget 60.0s, request_ids [build-request-5c41002ef9be] are in issue evidence. Exactly one wake prompt found in .dev/agent-wake/logs for this wait_id/attempt (2026-12-10T02-53-23.587Z-build-wait-reviewer.prompt.txt; grep over that dir = 1 match). Issue created 2026-12-10T02:53:22.936Z, consistent with started+elapsed.

Attempt outcome (direct observation, .dev/build-timings/game-dll-20261210T025221986629Z-482e32.json + .jsonl timeline): build.started 2026-12-10T02:52:21.994Z, attempt game-dll-20261210T025221986629Z-482e32, request build-request-5c41002ef9be, COMPLETED FAILED 2026-12-10T02:58:46.971Z, success=false, failed_phase=compile, total_seconds=384.985, compile=369.535s, object_scan=7.05s. First error verbatim: external/luau/VM/include/lualib.h:7:44: error: void value not ignored as it ought to be (in expansion at src/luau/luau-script-host.cpp:354 return luaL_error(L, "wait() outside a script")); then src/luau/luau-script-host.cpp:718 'ENTITY_PLAYER' was not declared (did you mean MimitaNet::ENTITY_PLAYER, packet-common.h:89) and :771/:782 'luaL_ref' was not declared (did you mean lua_ref). worker_error='compile failed: 1 file(s) in 369.535s'. This Luau compile fix owner is creator-studio-luau-world (request build-request-5c41002ef9be) - report only here, claim separately; not edited by reviewer.

Postmortem (same file, postmortem.*): budget derived 29.0s for 8 changed sources, class over-5x, overrun 355.985s; seconds.queue_wait_max=347.7s, queue_wait_mean=8.564s; slowest TUs src/engine/engine-tick-state.cpp 39.246s (queue 190.13s), src/network/multiplayer-tick.cpp 34.206s (queue 294.94s), src/devtools/terminal.cpp 27.49-28.179s range in top list. Postmortem suggestions verbatim themes: compile dominates 369.5s; max per-TU queue wait 347.7s worker pool starved/contended; missing --why (why='', why_missing=True, notes=[]) - build-note friction, separate from wait mechanism. Largest measured cause = compile/queue-wait, NOT manifest_snapshot (4.285s).

Resource (direct observation vs unknowns): resource_sampling captured 377 samples @1s, mean_host_cpu 85.914%, peak 100.0%, minimum_available_memory_bytes 333426688 (~318 MB). BUT unavailable_fields=[matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics] - missing is UNKNOWN, never zero/inferred; do not claim host pressure caused queue wait. This 482e32 gap_key was already appended to issue-97eab3566b98 at 2026-12-10T03:03Z (verified in that issue doc) - not duplicated here.

Evidence-quality defects in this issue record: (1) evidence.reason is a malformed/truncated JSON fragment starting '50111.2,"build_attempt_id":...' embedding generation 1162/revision 969cf21... while top-level generation=1160 (attempt json generation=1160, failed so nothing published at 1162 by this attempt); (2) evidence.build_id '2026-12-09T06:49:27.878121Z' does not identify this attempt. Smallest next check for wait-mechanism owner (paths devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py): fix evidence serialization so reason/build_id/generation are parseable and attempt-accurate; consider whether 60s flat budget vs derived 29s budget vs typical 60-565s attempts warrants a budget/threshold review - do NOT change threshold in this review. Confidence: high for timestamps/outcome (attempt json+jsonl+resource json agree); medium for 'exactly once' (prompt-log grep only). No runtime/game proof claimed - build-friction proof expectation is wait event + issue + wake record, which are present; compile failure proof is the attempt summary above.

## Review (mechanism_confirmed_attempt_failed_open)

### 2026-12-10T03:16:08.614Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer build-wait-reviewer: wait mechanism confirmed for this occurrence (1 linked ctx-c51e216ff89d; exactly one wake prompt; readiness 10/10) but attempt game-dll-20261210T025221986629Z-482e32 FAILED compile (luau-script-host.cpp errors, 384.985s, queue_wait_max 347.7s). Full evidence in preceding suggestion on this issue. NOT closing: evidence.reason malformed/generation mismatch and 60s-vs-real-duration threshold need wait-mechanism owner decision (devscripts/dev-loop.py, build_friction.py, agent-wake.py); Luau compile fix belongs to creator-studio-luau-world request build-request-5c41002ef9be, claim separately. No runtime proof claimed.
