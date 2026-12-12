# issue-33edb8aa91cb: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-10T18:10:36.913Z — opencode

<!-- user-context:ctx-5035c3fb7d09 -->
Context: `ctx-5035c3fb7d09`
Source reference: `ses_d9ed99df3ffeIb6NiT322WskEJ:msg_261266220001ILeeP8Nt7EZY2S`

> MiMITA agent-wake wake-10170750bb99 | agent build-wait-reviewer | issue issue-33edb8aa91cb | task: Review build/test wait issue issue-33edb8aa91cb. The wait is game-dll-build at stage game_build, elapsed 62.628s, wait_id game-dll-build:2026-12-10T17:39:15.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-10T17-40-19.154Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-10170750bb99
> Coordination agent: build-wait-reviewer
> Issue: issue-33edb8aa91cb
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-33edb8aa91cb --agent build-wait-reviewer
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
> Review build/test wait issue issue-33edb8aa91cb. The wait is game-dll-build at stage game_build, elapsed 62.628s, wait_id game-dll-build:2026-12-10T17:39:15.602Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Agent suggestion

### 2026-12-10T18:24:19.691Z — build-wait-reviewer

REVIEW wake-10170750bb99 (build-wait-reviewer) stance: accept-as-mechanism, reject-as-slow-compile-diagnosis. Evidence: (1) Acceptance met mechanically: issue created 2026-12-10T17:40:18.410Z with wait_id game-dll-build:2026-12-10T17:39:15.602Z, stage game_build, elapsed 62.628s, request build-request-4789da950646; readiness 10/10 ready, missing=[] so no context completion needed. Wake queued exactly once 17:40:19.154Z wake-10170750bb99 (WAKE_067280c197574d869caa2e6d0999c39f); codex launched 17:40:28.241Z, same wake relaunched via opencode fallback 18:10:33.496Z after codex exit 18:09:19Z. (2) First divergence: wait fired during manifest_snapshot, not compile. Attempt game-dll-20261210T173917628317Z-202fcf started 17:39:17.759Z, total 90.123s, FAILED 17:40:47.758Z codegen packet_registry_codegen.py exit 1 (1.540s); compile/link never ran (compiled/skipped/generation null in .dev/build-timings/game-dll-20261210T173917628317Z-202fcf.json). Request 4789da950646 agent rpg-luau-cont expected_seconds=900 status failed 17:40:48.122Z wait_reason=codegen check failed. build/game/current.json unchanged generation 1179 published 2026-12-10T17:26:52.617Z total 1038.301s. (3) Time sink: manifest_snapshot 77.501s of 90.123s; enumerate_cpp 44.843s cache_hit=false persistent_cache_hit=false invalidated_reason=watcher_history_unavailable rescanned 1927 dirs/1357 files. Resource 82 samples @1s: mean CPU 87.55% peak 100% min free RAM 3591.2MB. Direct evidence is full rescan after watcher-history loss; host saturation is correlated only, causation unknown. (4) Budget/recurrence: 60s budget vs expected 900s, attempt timeout 1080s, postmortem note budget 300s. Same title recurs per build: issue-4c54ee5d93d0 17:09 elapsed 60.887s for gen1179 build that took 1038s and succeeded; issue-77475a717189 18:22; issue-6d874dec9ead 18:10; ~30 same-title build-friction issues 2026-12-09/10. Mechanism works; 60s threshold guarantees issue+wake for essentially every game-dll-build. Recommendation (separate claim, NOT done in this review): raise or aggregate threshold, or gate on expected_seconds overrun. (5) Attribution anomaly unknown: build.started notes[0] and postmortem why/agent = rl-physics-debug issue-76c1a6c2ff82, while request agent = rpg-luau-cont; postmortem 300s under-budget may not describe this requester. Owner to verify note consumption. (6) Resource gaps: this attempt unavailable matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics => gap_key build-resource-sampling:game-dll-20261210T173917628317Z-202fcf. brain_check.build_resource_gaps lists same gap completed for later attempts 57c470/a1b4bc/010ba7; append once here, do not duplicate per attempt; missing sample = unknown never zero. Confidence high on timeline/failure (timing json+jsonl+resource+build-list agree); low on why watcher_history_unavailable and why codegen stale (detail not in timing files checked). Next check: packet_registry_codegen --check at that revision + watcher cache state, owner rpg-luau-cont/build owner. No source edited, no build started, no leased file claimed.
