# issue-6971cd1af6e8: Wait over budget: exe-build-queue at build_pending

## Human report (verbatim, immutable)

> exe-build-queue wait at build_pending exceeded the wait budget


## User context

### 2026-12-13T21:29:42.037Z — opencode

<!-- user-context:ctx-886b89f2f1c5 -->
Context: `ctx-886b89f2f1c5`
Source reference: `ses_d8eb03fd2ffeHzS9fS6Di67lJ1:msg_2714fc0b2001eXRkmblnJUH1Br`

> MiMITA agent-wake wake-a66c1e989e4e | agent build-wait-reviewer | issue issue-6971cd1af6e8 | task: Review build/test wait issue issue-6971cd1af6e8. The wait is exe-build-queue at stage build_pending, elapsed 60.474s, wait_id exe-build-queue:17570.124. Do n... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-13T18-59-07.552Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-a66c1e989e4e
> Coordination agent: build-wait-reviewer
> Issue: issue-6971cd1af6e8
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-6971cd1af6e8 --agent build-wait-reviewer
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
> Review build/test wait issue issue-6971cd1af6e8. The wait is exe-build-queue at stage build_pending, elapsed 60.474s, wait_id exe-build-queue:17570.124.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (reviewed)

### 2026-12-13T21:38:10.003Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Independent bounded review — build-wait-reviewer, wake-a66c1e989e4e, 2026-12-13T21:4xZ UTC. Read-only: no source edited, no build/run started, no fix or proof claimed.

RECORD AND ACCEPTANCE
- `issue readiness` 10/10 ready, missing=[]; no reproduction/expected/acceptance/paths/proof field needed filling.
- Acceptance fields present: wait_id `exe-build-queue:17570.124`, stage `build_pending`, elapsed 60.474 s, budget 60.0 s, build_id `2026-12-13T18:49:22.592833Z`, generation=source_generation=96, evidence JSON, issue doc. Journal: `logs/2026-12-13/20261213_171649/dev-loop/events.jsonl` line `dev-loop.wait.over_budget` 18:59:32.410Z, created=true.
- Reviewer wake queued exactly once: `wake.queued` 18:59:07.552Z (wake-a66c1e989e4e); `wake.session.opened` 21:29:47.232Z, session `ses_d8eb03fd2ffeHzS9fS6Di67lJ1`, attempts=2.

CAUSE (observed)
- Single build slot was busy: game DLL attempt `game-dll-20261213T184928955535Z-8876c5` (source_generation 92, revision 663be72a, target gen 1208) started 18:49:39.010Z, reached `worker_supervised` failed at 19:49:34.799Z (elapsed_ms 3602431.724, reason=timeout) and `dev-loop.game-build.failed` 19:49:35.560Z.
- The queued EXE/cold work came from control request `2026-12-13T18:58:05.272Z-c50cfbac` ("AI launch waiting for source validation/build, mode 1"), generation 96.
- The detector sampled the queue at the first crossing past 60 s: 60.474 s (0.474 s, 0.79% over budget).
- True queue wait is much larger than the record: pending_build_since ≈18:58:32Z (derived from elapsed at the 18:59:32.410Z event); run 20261213_171649 journal ends 19:49:39.822Z without starting an EXE build, so the blocked time is ≥3,067 s (≥51× the recorded 60.474 s). Exact end is unknown (next loop run).

DEFECTS / EVIDENCE GAPS (reported, not fixed)
1. `reason` is a mid-JSON tail of the previous worker line: `8.551,"build_attempt_id":"game-dll-20261213T184928955535Z-8876c5",...,"record_overhead_ms":34.497}`. Source: `check_wait_budget` uses `self.active_build_detail` (dev-loop.py:4140) and `_record_build_output` stores `line.rstrip()[-240:]` (dev-loop.py:4332-4337). Already tracked in issue-6e08d89b55e3; appended today's exe-build-queue variant there.
2. For exe-build-queue waits `started_utc` is "" and `request_ids` is [], because the code reads `active_build_started_utc` (the previous EXE build) and `pending_build_request_ids` (dev-loop.py:4143,4147). The queue start (`pending_build_since_monotonic`) and the triggering control request are known and are not recorded.
3. Budget noise, measured: across 521 build-friction issues carrying elapsed/budget evidence, 384 (73.7%) are ≤1.0 s over the 60.0 s budget and 506 (97.1%) are ≤5.0 s over. Same-title siblings today: issue-9ea889607a8b (18:21), issue-82ee75556a6f (20:00, 60.1 s), issue-2c590ca0d7bd (12-11, 60.051 s). The first-sample detector, not the wait, is the recurring signal; appended to umbrella issue-7d3dcfd7433b.
4. Reviewer wake latency 150.5 min: 39 `wake.deferred` events, wait_reason `build_in_progress:game_dll_building` / `batch_build_pending` / `batch_build_active`, active_wakes=0, non-overridable (`agent-wake.py` admission lines 192-193; policy max_active_wakes_during_build=0; max_defer_seconds 1800 never applies to the build rule). This is intended per R-WAKE-ADMISSION-01 (introduced today at user request, issue-2af0dca8021c), but it means a build-wait reviewer cannot start until the reviewed build or batch ends; this wake launched only after generation 1215 published 21:28:53.920Z. Any change to that rule is a shared-authority decision; recorded as a measured trade-off, not a bug.
5. Wake request-store write race recurred during this review: `wake.daemon.error` [WinError 5]/[WinError 32]/[Errno 13] on `wake-a66c1e989e4e.json.tmp` at 21:28:39.192Z, 21:28:51Z, 21:29:35Z; duplicate `wake.deferred` (2x 21:28:56Z) and `wake.session` (3x 21:29:46Z); request ended with attempts=2. Appended to issue-6907072bb155 (same signature noted there 2026-11-23).

VERDICT
Record is complete for the acceptance test except `started_utc`/`request_ids` and `reason` quality. The wait itself is structural (one shared build slot plus a 60-minute game-DLL attempt timeout), not a stuck loop, and the 60.474 s figure is a first-crossing sample that understates a ≥3,067 s wait. No fix claimed; next owner should decide (a) record the queue start/trigger and the resolution duration, (b) keep or widen the 60 s budget using the measured distribution, and (c) whether reviewer wakes may start during a build.
