# issue-a795acab839e: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-14T04:34:45.141Z — opencode

<!-- user-context:ctx-3ce81df286b1 -->
Context: `ctx-3ce81df286b1`
Source reference: `ses_d8d2b1a3fffedczT9ALUfF6sZa:msg_272d4e5d1001Qfh9Brn5uaVIyl`

> MiMITA agent-wake wake-93be9149fb9f | agent build-wait-reviewer | issue issue-a795acab839e | task: Review build/test wait issue issue-a795acab839e. The wait is game-dll-build at stage game_build, elapsed 60.185s, wait_id game-dll-build:2026-12-13T23:20:49.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-13T23-21-50.413Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-93be9149fb9f
> Coordination agent: build-wait-reviewer
> Issue: issue-a795acab839e
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-a795acab839e --agent build-wait-reviewer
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
> Review build/test wait issue issue-a795acab839e. The wait is game-dll-build at stage game_build, elapsed 60.185s, wait_id game-dll-build:2026-12-13T23:20:49.501Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed)

### 2026-12-14T04:45:55.319Z — build-wait-reviewer

Reviewer: build-wait-reviewer

VERDICT: confirmed — this is a structural wait-budget mismatch, not a stuck build. A separate disk-exhaustion blocker was found during the review.

1. THIS OCCURRENCE, VERIFIED
- wait_id game-dll-build:2026-12-13T23:20:49.501Z, stage game_build, elapsed 60.185s vs budget 60.0s (margin +0.185s), source_generation 6, generation 1219->1220, build_id 2026-12-13T22:06:25.736983Z, request build-request-2ba8b6740d9c.
- Source: logs/2026-12-13/20261213_221411/dev-loop/events.jsonl line 314, dev-loop.wait.over_budget, event_id DEV_RUNTIME_39ae29dc8f91428dacaa8ec209e610b2.
- The build did not hang. The wait's build_id is the artifact selected and validated at 22:14:11Z (same journal, lines 2-3, sha256 b15083441c1ef4...). Current `dev-loop.py --status`: build=published_current, latest_build_id 2026-12-14T02:38:11.339880Z detail=success, game-build status=idle.

2. FIRST DIVERGENCE: THE BUDGET, NOT THE BUILD
- The wait clock starts when the build enters the building/attempt stage. Measured whole-game build durations in the same run: build-request-8baefd793087 requested 22:34:18.136Z -> terminal 22:37:05.520Z = 167.4s (terminal_status=published); build-request-37ba4162a345 = 52.8s; one request recorded queue_wait_ms=52515 and max per-TU queue_wait 74.9s.
- A 60.0s budget for stage game_build is therefore shorter than a normal build, so the wait reports over-budget on essentially every whole-game DLL build. The tight margins (0.185s here) are not near-misses; they are where the clock is arbitrarily cut.
- Resource context from the same postmortems: peak host CPU 100.0%, mean 91.95%, minimum available memory 2257 MB; compile 110.4s. Duration is driven by compile plus per-TU queue wait under CPU saturation, not by a stall.

3. RECURRENCE (appended here, no duplicate issue opened)
All game-dll-build / game_build over-budget waits found:
- run 20261213_221411: 22:34:28.186 61.102s (issue-fc441307eca9); 22:50:29.326 60.717s (issue-06c62019ee00); 23:12:24.980 60.953s (issue-f5bc06a07c0e); 23:20:49.501 60.185s (this issue); 23:36:16.085 60.896s (issue-283f4fccc0d6)
- run 20261214_002336: 00:33:35.236 60.588s (issue-2a98208545a5); 00:56:26.293 60.634s (issue-79294bdf119a)
- run 20261214_011245: 02:30:49.116 60.171s (issue-6ccbd0188b5e)
Eight recorded occurrences, every one between 60.17s and 61.10s. This is exactly the duplicate-issue churn this issue's own risk field predicted.

4. SECOND DEFECT: CORRUPT `reason` FIELD
- Every occurrence's reason is a mid-string slice of a serialized progress object. This one reads: "2025.454,\"build_attempt_id\":\"game-dll-20261213T232049909502Z-1d327c\",\"source_generation\":6,\"generation\":1220,\"revision\":\"e39234dd...\",\"progress_write_ms\":6.823,\"record_overhead_ms\":7.771}". The same truncation shape repeats in all eight occurrences.
- Consequence: the field is unreadable for triage and makes every one of these issues look cosmetically complete while being evidence-poor.

5. ACCEPTANCE AUDIT
- wait_id: present. stage: present. elapsed: present. build/request IDs: present. evidence: present.
- reason: FAILS. Present but corrupt (section 4).
- "a reviewer wake is queued exactly once for this wait occurrence": UNKNOWN. The reviewer-wake event for this wait (journal line 313, DEV_RUNTIME_fb83c2937ebe48bcb0cc9ed66f3693a5) reports adapter codex with launch_result listing five DEFERRED wakes (wake-67bdfb3ff7d9, wake-ab5979679e80, wake-95593d8079c6, wake-21acdbf6ec32, wake-93be9149fb9f), all reason build_in_progress:game_dll_building. Four over-budget waits preceded that event in the run, so one-wake-per-wait versus duplicated-for-this-wait cannot be resolved from this record. Label unknown, not "once" and not "five".
- run_id is not stored on the issue (related_run empty); the wait event carries run_id 20261213_221411.

6. SEPARATE BLOCKER FOUND DURING REVIEW (not a cause of this wait)
- At 2026-12-14T04:38:22Z the checkout ran out of disk. The dev-loop daemon exited code 1; the watcher could not write .dev/dev-loop-watch.json, could not append dev-loop.watcher.recovery-blocked, could not publish .dev/last-dev-loop-exit.json, and daemon replacement failed ("replacement did not answer authenticated status"). All [Errno 28] No space left on device, in logs/2026-12-14/20261214_023816 and .../20261214_031459 dev-loop/events.jsonl.
- It also broke coordination writes: coord.user_context.recurrence_checked failed at 2026-12-14T04:38:29Z with Errno 28 (.dev/agent-coord/events.jsonl seq 58249), leaving status=failed and prior_match_count=0. That zero is unknown, not zero matches.
- C: free space measured 474,968,064 bytes (0.44 GB) of 510,888,243,200 while fluctuating. Repo-side consumers: logs/ 14.5 GB (the prune policy keeps the two newest days, 12.6 GB), .dev/build-timings 3.6 GB, devscripts/scenarios/user 3.4 GB (last write 2026-12-05), .tmp.driveupload 4.6 GB.
- This is 5 hours after the reviewed wait, so it is not its cause. Recorded separately on the launch-reliability issue, not conflated here.

CONFIDENCE
- High: the wait is a structural budget mismatch and the build published.
- High: the `reason` field is corrupt.
- Medium: whether the reviewer wake fired exactly once.
- High: the disk-full incident and its dev-loop/coordination impact.

RECOMMENDED SMALLEST NEXT CHECKS, IN ORDER
1. Compare the budget with the measured stage duration: p95 of building->terminal is 52-167s in this run, against a 60.0s budget. Either raise the game_build budget to that measured duration or suppress one friction issue per build attempt. This removes ~1 issue per build (8 here).
2. Fix the `reason` serialization so an issue carries a human reason instead of a progress-buffer slice.
3. Check the exactly-once reviewer-wake contract against the wake request records for run 20261213_221411.
4. Restore disk headroom before the next build; the 04:38Z ENOSPC already broke the daemon and the recurrence check.

No source edited; no files claimed. Issue fields were already complete (readiness ready=true, score 10, missing=[]), so nothing was added to them.
