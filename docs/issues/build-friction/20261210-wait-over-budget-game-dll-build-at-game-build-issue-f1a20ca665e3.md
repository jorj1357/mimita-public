# issue-f1a20ca665e3: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-10T16:23:54.460Z — opencode

<!-- user-context:ctx-1a9efe065637 -->
Context: `ctx-1a9efe065637`
Source reference: `ses_d9f3b50d6ffez8Pi6XwOJRjz5H:msg_260c4b0c2001dQtUfJWNw12qWq`

> MiMITA agent-wake wake-822e69dbb18a | agent build-wait-reviewer | issue issue-f1a20ca665e3 | task: Review build/test wait issue issue-f1a20ca665e3. The wait is game-dll-build at stage game_build, elapsed 60.446s, wait_id game-dll-build:2026-12-10T16:05:04.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-10T16-06-05.506Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-822e69dbb18a
> Coordination agent: build-wait-reviewer
> Issue: issue-f1a20ca665e3
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-f1a20ca665e3 --agent build-wait-reviewer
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
> Review build/test wait issue issue-f1a20ca665e3. The wait is game-dll-build at stage game_build, elapsed 60.446s, wait_id game-dll-build:2026-12-10T16:05:04.508Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Agent suggestion

### 2026-12-10T16:41:33.281Z — build-wait-reviewer

Build-wait review (build-wait-reviewer, wake-822e69dbb18a). Prior-mention: issue-f1a20ca665e3 user_context_recurrence linked_user_message_count=1 (ctx-1a9efe065637, the wake prompt itself); no separate human requirement repeat found. Readiness: ready 10/10, missing=[] (reproduction/expected/acceptance/paths/proof_expectation all present) - no fields to fill.

OBSERVED FACTS (journal logs/2026-12-10/20261210_154414_01/dev-loop/events.jsonl; summary .dev/build-timings/game-dll-20261210T160504746328Z-c924d6.json):
- Wait game-dll-build:2026-12-10T16:05:04.508Z, stage game_build, elapsed 60.446s vs budget 60.0s (WAIT_ISSUE_SECONDS default dev-loop.py:116-117); recorded line161 wall 16:06:17.390Z, created=true, issue=this. Request build-request-667feeec6231 approved auto:peers_idle 16:05:00.182Z, queued 16:05:04.507Z (line134).
- Attempt game-dll-20261210T160504746328Z-c924d6, changed src/luau/luau-script-host.cpp, build note expected_seconds=400 (note decb7ce41db3, agent creator-studio-physics-playground). Manifest/source snapshot/codegen/network_regression stages all completed in <3s (lines135-148).
- No stall at trigger: last completed TU before the record was seq736 src/physics/constraints/constraint-commands.cpp ended 16:05:58.850Z elapsed_ms 54097.542 (line158); TU completions continued 16:06:10/19/33Z (lines159-163).
- Outcome: published generation 1176 (build\game\generation-1176\game-g1176.dll), total 110.888s (worker 106.794, compile 82.416, link 17.32, compiled 12, skipped 727). Postmortem budget class=under, overrun -289.112s vs the 400s note. Resource (postmortem): mean host CPU 81.43%, peak 100%, min free RAM 903.6MB.
- FIRST DIVERGENCE (acceptance 'carries reason/build IDs' only partly met): evidence.reason is a mid-JSON tail '4097.542,"build_attempt_id":"game-dll-20261210T160504746328Z-c924d6",...,"record_overhead_ms":5.227}' = last 240 chars of line158; evidence.generation=null; evidence.build_id=2026-12-09T06:49:27.878121Z is the stale EXE latest_build (matches dev-loop --status runtime_build_id), not this DLL attempt. Root: devscripts/dev-loop.py:3241 (_record_game_build_output detail=line.rstrip()[-240:]), :3271 (game_build_detail=detail), :4072 (reason=self.game_build_detail), :4076 (build_id=self.latest_build), :4077 (generation=self.game_build_generation, only set on result at :3433).
- Wake evidence misattributed: line160 reviewer-wake queued=true adapter=codex, but its launch_result (build_friction.py:266-273 runs a global `agent-wake run --once` and keeps stdout[-2000:]) actually launched unrelated wake-e73148a3b10a (codex-idea-intake). This wait's wake-822e69dbb18a (prompt .dev/agent-wake/logs/2026-12-10T16-06-05.506Z-build-wait-reviewer.prompt.txt) was launched at 16:23:51.199Z pid11460, recorded inside the NEXT wait's launch_result (line209, issue-902b10b017a4). Exactly one issue and one queued wake for this wait_id, but execution was delayed ~17m45s and the recorded launch proof points at the wrong wake.
- Recurrence in same journal: line210 wait game-dll-build:2026-12-10T16:22:35.530Z elapsed 61.321s created issue-902b10b017a4 - flat 60s fires on ordinary progressing DLL builds.
- Evidence gap: brain_check.build_resource_gaps gap_key build-resource-sampling:game-dll-20261210T160504746328Z-c924d6 (unavailable: matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics) already recorded on issue-136d4553ff92 (docs lines 10188,10216) - checked, no duplicate appended. Missing sample is unknown, never zero; do not infer host pressure caused this wait.

INFERENCE (high confidence, direct source + journal): this was not a stuck build - healthy TU cadence and a successful publish well under the declared 400s expectation. The 60s raw-elapsed threshold is policy noise for game_build; the durable defects are (a) unreadable reason/identity in the wait record and (b) misattributed/delayed wake launch evidence. Contrary evidence: none - no failed TU, no failed stage, no timeout in this attempt.

NEXT (report only, no source edited and no fix claimed here; claim separately under normal ownership/spec rules): canonical homes issue-6e08d89b55e3 (readable reason) and issue-7d3dcfd7433b/issue-136d4553ff92 (identity + threshold/dedupe). Smallest discriminating checks: (1) store a human summary (stage/path/status/sequence) in game_build_detail for [GAME_FILE]/[GAME_STAGE] instead of the raw line tail, keeping the raw row only in the runtime event; (2) track the in-flight build_attempt_id/generation in DevLoop state and use it for build_id/generation in the game-dll wait branch; (3) fire game_build waits on no-progress or past note expected_seconds, not raw elapsed>=60 while TUs complete every few seconds; (4) record the wake id actually launched (filter run --once output, do not tail-truncate another wake's stdout). Falsifiable target: next game-dll over-budget record shows a readable reason, the in-flight attempt id + generation, and launch_result naming that same wake id. Proof: none claimed - build success is not runtime/behavior proof; proof_count=0 on this issue and no behavior proof task exists.
