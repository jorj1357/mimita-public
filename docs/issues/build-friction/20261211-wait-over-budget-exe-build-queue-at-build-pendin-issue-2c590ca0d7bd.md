# issue-2c590ca0d7bd: Wait over budget: exe-build-queue at build_pending

## Human report (verbatim, immutable)

> exe-build-queue wait at build_pending exceeded the wait budget


## User context

### 2026-12-11T01:33:43.738Z — opencode

<!-- user-context:ctx-da0234aee7cb -->
Context: `ctx-da0234aee7cb`
Source reference: `ses_d9d43eec7ffeOzefYSHYnmFTfh:msg_262bc1255001aLC5uYfHZpbArR`

> MiMITA agent-wake wake-0dbfe50f801d | agent build-wait-reviewer | issue issue-2c590ca0d7bd | task: Review build/test wait issue issue-2c590ca0d7bd. The wait is exe-build-queue at stage build_pending, elapsed 60.051s, wait_id exe-build-queue:34908.338. Do n... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-11T01-13-14.488Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-0dbfe50f801d
> Coordination agent: build-wait-reviewer
> Issue: issue-2c590ca0d7bd
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-2c590ca0d7bd --agent build-wait-reviewer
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
> Review build/test wait issue issue-2c590ca0d7bd. The wait is exe-build-queue at stage build_pending, elapsed 60.051s, wait_id exe-build-queue:34908.338.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (occurrence-confirmed-evidence-misleading-fix-reported-not-implemented)

### 2026-12-11T01:57:29.410Z — build-wait-reviewer

Reviewer: build-wait-reviewer

OBSERVED readiness: issue readiness 10/10 ready missing=[] so no reproduction/expected/acceptance/paths/proof field needed filling. Acceptance met for this occurrence recording: wait_id/stage/reason/elapsed/build_id present, reviewer wake queued exactly once.

OBSERVED journal logs/2026-12-11/20261211_002545/dev-loop/events.jsonl: line627 01:07:20.788Z hot.build.plan generation=4 targets=[game] mode=batch changed=src/luau/luau-script-host.cpp; line628 01:07:54.565Z control agent-build accepted build-request-e27628cc926e; lines629-644 game-build stages progressed, started 01:08:02.535Z attempt game-dll-20261211T010754804682Z-d0ef98; line662 01:12:09.655Z control restart-instance server-01 request 2026-12-11T01:12:09.439Z-b8edc5e7 status=accepted message='server restart waiting for source validation/build'; line663 01:13:18.026Z dev-loop.wait.reviewer-wake wait_id=exe-build-queue:34908.338 wake queued=true adapter=codex wake=wake-0dbfe50f801d; line664 01:13:18.027Z dev-loop.wait.over_budget elapsed=60.051 budget=60.0 reason='idle; waiting for explicit batch-build or launch request' build_id=2026-12-10T19:09:50.806543Z generation=4 source_generation=4 request_ids=[] started_utc='' created=true. Outcome: line668 01:18:12.315Z game-generation.ready gen1198; EXE build started 01:18:12.572Z (exe-build wait issue-5e44cbceeb2d at 01:19:20.175Z elapsed=61.667 stage=compiling) and failed 01:22:40.640Z duration=266.556s. So queue wait was ~363s from restart request until EXE start, resolved by game-build completion, not indefinite idle.

MECHANISM (code): devscripts/dev-loop.py:3928-3937 restart-instance with latest_stale sets launch_after_build=True and _queue_build_if_needed(); 3226-3234 _queue_build_if_needed sets build_pending=True + pending_build_since_monotonic but adds no pending_build_request_id and does not update active_build_detail; 4255-4260 start_build_worker returns immediately if game_build_worker is not None; main loop 6376-6379 retries start_build_worker while build_pending; check_wait_budget 4099-4116 emits exe-build-queue wait when elapsed>=WAIT_ISSUE_SECONDS (116-117 default 60) with reason=self.active_build_detail, which still holds startup text from 1530-1533 'idle; waiting for explicit batch-build or launch request', started_utc=self.active_build_started_utc or '' (None here), request_ids=pending list (empty here), generation=self.generation (source gen 4). Dedup: 4134-4137 reported_wait_ids + build_friction.py:132-149 _wait_issue by exact wait_id, so exactly one issue/one wake for this wait_id; occurrences=[] before this review.

FIRST DIVERGENCE (confidence high): not a stall and not a wake-mechanism failure. The wait truly was queued behind the progressing game DLL build d0ef98 (616.219s total, note expected_seconds=600, slowest TU src/luau/luau-script-host.cpp 489.137s per issue-96a55b006bff review), but the recorded reason misclassifies it as idle waiting for an explicit request. Divergence is evidence accuracy: _queue_build_if_needed/restart path does not propagate cause/blocker into active_build_detail, pending request ids, or started_utc used by check_wait_budget.

RECURRENCE: same run generated separate wait issues by design for each new wait_id (build_friction.py:148): game-dll-build issue-96a55b006bff 01:08:59Z, this exe-build-queue 01:13:18Z, exe-build issue-5e44cbceeb2d 01:19:20Z, game-dll-build issue-c9f92b82bed8 01:33:41Z. Repo issue list shows 11 exe-build-queue build-friction issues 2026-11-20..2026-12-11. This exact wait_id occurs once; do not add as occurrence to those or vice versa.

BUILD_RESOURCE_GAPS: brain_check gap build-resource-sampling:game-dll-20261211T010754804682Z-d0ef98 (missing matched_prebuild_resource_baseline/host_commit_charge) is already recorded in issue-96a55b006bff doc/reviews, so not new here and no duplicate suggestion appended. Missing sample = unknown, never zero; host saturation is correlation only.

REPORTED FIX (not implemented/claimed in this wake per instructions): owner to claim separately the smallest change in check_wait_budget exe-build-queue branch and/or _queue_build_if_needed: when build_pending is set by restart/launch validation, record reason including blocking game_build_worker attempt/revision if present and launch_after_build, include pending request ids, and set started_utc to the wall time corresponding to pending_build_since_monotonic; owner also decides policy question from issue-96a review whether absolute 60s elapsed should be replaced/supplemented by a no-progress condition while a worker is progressing within its note expected_seconds. Discriminating check: replay journal window 01:12:09-01:18:12 and the 01:33 recurrence; target reason names blocking attempt d0ef98, zero wakes for stage-progressing serialized queues within note budget, and a truly idle build_pending (no active worker, no request) still fires exactly once.

UNKNOWNS: exact monotonic pending_since wall time not in journal fields (inferred ~01:12:18Z from 60.051s elapsed at 01:13:18.027Z, confidence medium); EXE build failure at 01:22:40Z not root-caused here (tracked via issue-5e44cbceeb2d/build.failed line).
