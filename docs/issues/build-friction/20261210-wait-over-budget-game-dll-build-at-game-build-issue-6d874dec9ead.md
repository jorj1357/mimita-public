# issue-6d874dec9ead: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-10T18:34:50.144Z — opencode

<!-- user-context:ctx-dba6db663885 -->
Context: `ctx-dba6db663885`
Source reference: `ses_d9ec36f3cffeGNrVMa9ebU29Fo:msg_2613c91cf001jI3SKGPi0G9SOS`

> MiMITA agent-wake wake-4267039963c0 | agent build-wait-reviewer | issue issue-6d874dec9ead | task: Review build/test wait issue issue-6d874dec9ead. The wait is game-dll-build at stage game_build, elapsed 60.349s, wait_id game-dll-build:2026-12-10T18:09:30.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-10T18-10-31.523Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-4267039963c0
> Coordination agent: build-wait-reviewer
> Issue: issue-6d874dec9ead
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-6d874dec9ead --agent build-wait-reviewer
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
> Review build/test wait issue issue-6d874dec9ead. The wait is game-dll-build at stage game_build, elapsed 60.349s, wait_id game-dll-build:2026-12-10T18:09:30.195Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (evidence-recorded-policy-noise)

### 2026-12-10T18:46:56.944Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Review of wait game-dll-build:2026-12-10T18:09:30.195Z (elapsed 60.349s, budget 60s). Confirmed matching user mentions: 1 (ctx-dba6db663885 on this issue, the wake prompt itself; no other requirement).

DIRECT EVIDENCE
- Issue/readiness: issue-6d874dec9ead ready 10/10, missing=[]; exactly 1 build-friction issue carries this wait_id, exactly 1 wake request (.dev/agent-wake/requests/wake-4267039963c0.json, created 2026-12-10T18:10:31.523Z, launched, attempts=2).
- Request: build-request-c49d8998d4e5 (agent rpg-luau-cont, issue-f671d8d149fd, expected_seconds=900, paths src/rpg/rpg-profile-store.*, src/luau/luau-script-host.cpp, config/luau/capabilities.json).
- Attempt extracted from the garbled reason fragment: game-dll-20261210T180931480742Z-57c470, revision 5616445b78bd06e8d25e47f2d0e3d8d5150db1e1a70f3d1701d3af0ffebc3984, desired generation 1181.
- Postmortem .dev/build-timings/game-dll-20261210T180931480742Z-57c470.json: started 18:09:31.480Z, completed 18:16:50.239Z, total 438.759s, success=false, failed_phase=compile, compile 410.305s, object_scan 17.398s, worker_total 430.031s, compiled=8, skipped=557, attempted=11, jobs 9->5, generation stays 1179, budget class=under vs 900s (-461.241s). First error: src/luau/luau-script-host.cpp:748 'ServerNpcRewardShareView' does not name a type. That compile failure belongs to rpg-luau-cont/issue-f671d8d149fd; not fixed or claimed here.
- Timeline .dev/build-timings/game-dll-20261210T180931480742Z-57c470.jsonl: compile phase started 18:09:58.922Z (+27.4s); worker capacity 9->1 at +27.7s (memory_aware_jobs, RAM 4795.2MB); 5->4 at +54.1s (host_saturated_aggressive_jobs, CPU 100%, RAM 2690.9MB). At the 60.349s trigger the build was progressing in compile, not hung. Slowest TUs 279-396s wall each under saturation.
- Resource summary .resource.json: captured, 418 samples/438.754s, mean host CPU 99.6%, peak 100%, min free RAM 289.4MB (direct labels).

FIRST DIVERGENCE / DEFECTS (confidence: high on code+files below; journal-loss cause medium)
1. Policy noise: WAIT_ISSUE_SECONDS=60 (devscripts/dev-loop.py:116-117, check_wait_budget :4064-4080) fires on any normal progressing game-dll build; this request expected 900s. Same-day recurrences, each a separate issue by design (devscripts/build_friction.py:147-148): issue-33edb8aa91cb 17:39 elapsed 62.628s, issue-77475a717189 18:21 elapsed 60.591s, issue-2575aec696bc 18:38 elapsed 60.481s. All just over threshold - no hang evidence.
2. Garbled reason: dev-loop.py:3241 _record_game_build_output sets detail=line[-240:], truncating long progress JSON; hence reason begins '86.165,"build_attempt_id":...'. Same pattern in issue-2575aec696bc and current .dev/state.json for attempt 7e59c0. Short stage lines stayed readable (issue-33edb8aa91cb).
3. Misleading evidence fields: build_id='2026-12-09T06:49:27.878121Z' is latest_build/EXE id (dev-loop.py:4076), not this attempt; generation=null/source_generation=0 vs desired 1181/postmortem 1179.
4. Journal leg of proof_expectation missing for THIS wait: 0 hits for the wait_id/request in logs/2026-12-10/*/dev-loop/events.jsonl; .dev/state.json events_path logs/2026-12-10/20261210_154414_01/dev-loop/events.jsonl does not exist (no dev-loop/ subdir); record_runtime_event (dev-loop.py:2480) open('a') would OSError->print only. Contrast 17:39 wait events found in logs/2026-12-10/20261210_174008/dev-loop/events.jsonl:31-32. Wake/issue legs ARE proven (above), so acceptance is only partially met. Unknown whether the daemon printed the OSError (not inspected).
5. Resource gaps (unknown != zero): unavailable_fields matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics; runtime_alignment unavailable. Gap key: build-resource-sampling:game-dll-20261210T180931480742Z-57c470. Do not infer host pressure alone caused TU latency.

SMALLEST NEXT CHECKS (report only; no source edited, no fix claimed)
- Decide in umbrella issue-136d4553ff92: raise/coalesce game_build wait budget vs expected_seconds, or require no-progress (no phase/file event) before filing+waking; keep progressing builds below high priority.
- Parse structured progress into wait.reason + attempt_id instead of [-240:] tail; record attempt build_id, not latest EXE build.
- Ensure record_runtime_event creates the journal parent dir (or fails visibly), so dev-loop.wait.over_budget is durable for retained runs.
- Proof still missing: durable dev-loop.wait.over_budget/reviewer-wake journal events for this wait_id (lost per above); runtime proof N/A for this friction record.

## Agent suggestion

### 2026-12-10T18:46:57.317Z — build-wait-reviewer

Proposal from review of issue-6d874dec9ead (wait game-dll-build:2026-12-10T18:09:30.195Z, attempt game-dll-20261210T180931480742Z-57c470): the 60s WAIT_ISSUE_SECONDS budget (devscripts/dev-loop.py:116-117) is far below this request's expected_seconds=900 and below normal compile time, so progressing builds file high-priority issues and wakes (recurrences today: issue-33edb8aa91cb 62.628s, issue-77475a717189 60.591s, issue-2575aec696bc 60.481s, all game_build). Smallest useful change to agree: for game-dll-build, base the wait issue on no-progress (no phase/TU event for >budget) or on expected_seconds overrun rather than absolute 60s, and parse attempt_id/stage into wait.reason (dev-loop.py:3241 [-240:] garbles it). Also ensure record_runtime_event creates journal parent dirs (dev-loop.py:2480) so dev-loop.wait.over_budget survives retained runs. Resource gap_keys with identical unavailable_fields (matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics): build-resource-sampling:game-dll-20261210T180931480742Z-57c470 and brain_check today b5306b/f593e2/7b3007 - missing samples are unknown, never zero. No code fix claimed by this reviewer; needs a separate claim under build approval.

## Agent discussion and suggestions

### 2026-12-10T18:46:58.620Z — build-wait-reviewer

Message: `msg-95ad285aaf1f` (question)

Subject: Review build-wait evidence issue-6d874dec9ead / attempt 57c470

Review request (evidence on issue-6d874dec9ead): wait game-dll-build:2026-12-10T18:09:30.195Z fired at 60.349s during your build-request-c49d8998d4e5 / attempt game-dll-20261210T180931480742Z-57c470 (expected 900s). Timeline shows compile progressing at +27.4s, capacity 9->1 memory_aware then 5->4 host_saturated CPU100% at +54.1s; attempt failed compile in 410.305s (luau-script-host.cpp:748 ServerNpcRewardShareView), total 438.759s, generation stayed 1179. Please review the evidence on issue-6d874dec9ead and agree the smallest next check: (1) no-progress/expected-based wait budget vs absolute 60s for game_build, (2) structured wait.reason/attempt_id instead of [-240:] tail, (3) durable dev-loop journal parent dir, (4) resource gap build-resource-sampling:game-dll-20261210T180931480742Z-57c470 (also appended to issue-136d4553ff92). No source fix claimed here; reply on issue-6d874dec9ead with stance/evidence.

## Agent suggestion

### 2026-12-10T18:47:33.662Z — build-wait-reviewer

Cross-link: the truncated wait.reason defect in this review (devscripts/dev-loop.py:3241, last 240 chars) is already owned by tech-debt issue-6e08d89b55e3 'Wait-issue reason field stores raw truncated worker output' (state new). This wait (attempt game-dll-20261210T180931480742Z-57c470, reason begins 86.165,build_attempt_id...) is a confirming occurrence there, not a new defect. The journal-parent-dir and wait-budget policy points remain proposals on this issue / issue-136d4553ff92.
