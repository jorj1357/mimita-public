# issue-902b10b017a4: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-10T16:44:03.805Z — opencode

<!-- user-context:ctx-12ba7ec71b22 -->
Context: `ctx-12ba7ec71b22`
Source reference: `ses_d9f28db4fffevdRsIVtgESzpMO:msg_260d727d2001VbKIRASsqzQsCH`

> MiMITA agent-wake wake-23b7cb560aa8 | agent build-wait-reviewer | issue issue-902b10b017a4 | task: Review build/test wait issue issue-902b10b017a4. The wait is game-dll-build at stage game_build, elapsed 61.321s, wait_id game-dll-build:2026-12-10T16:22:35.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-10T16-23-37.700Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-23b7cb560aa8
> Coordination agent: build-wait-reviewer
> Issue: issue-902b10b017a4
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-902b10b017a4 --agent build-wait-reviewer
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
> Review build/test wait issue issue-902b10b017a4. The wait is game-dll-build at stage game_build, elapsed 61.321s, wait_id game-dll-build:2026-12-10T16:22:35.530Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (healthy-published-build-flat-60s-and-stale-identity)

### 2026-12-10T17:06:26.413Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Review by build-wait-reviewer (wake-23b7cb560aa8, ctx-12ba7ec71b22; 1 distinct linked user message for this requirement).

READINESS: issue readiness ready=true score=10/10 missing=[] invalid=[] tasks=0. No reproduction/expected/acceptance/paths/proof fields were missing, so none were added.

JOURNAL (logs/2026-12-10/20261210_154414_01/dev-loop/events.jsonl): line189 dev-loop.control agent-build build-request-24379cc34291 queued (2026-12-10T16:22:36.282Z); line207 dev-loop.game-build.started attempt game-dll-20261210T162237305856Z-a318c1 source_generation=12; line209 dev-loop.wait.reviewer-wake x1 for wait_id game-dll-build:2026-12-10T16:22:35.530Z; line210 dev-loop.wait.over_budget x1 elapsed=61.321 budget_seconds=60.0 stage=game_build. Counter over that journal for this wait_id: reviewer-wake=1, over_budget=1. Wake artifact: .dev/agent-wake/logs/2026-12-10T16-23-37.700Z-build-wait-reviewer.prompt.txt (only matching prompt for issue-902b10b017a4).

OUTCOME (not a stall/wedge): line218 dev-loop.game-build.result status=ok generation=1177 compiled=2 skipped=737 total_seconds=388.442 compile_seconds=307.454 link_seconds=19.056; line220 dev-loop.game-generation.ready generation=1177 duration_seconds=391.681. Build-timings .dev/build-timings/game-dll-20261210T162237305856Z-a318c1.json: total_seconds=390.628 (scope differs from result event), phase changed_source_preflight=300.372s, slowest src/network/server-body-contact.cpp=298.743s, jobs=1, postmortem resource mean_cpu=99.56% peak=100% min_free_ram=79.3MB, budget note expected_seconds=120 class=over-2x overrun=270.628s. Agent request record: build-request-24379cc34291 status=published generation=1177 terminal 2026-12-10T16:29:08.058Z, why=Fix RL freeplay chassis self-damage + blood cube (issue-d1f8fbc9e984). This published build is compilation evidence only; it is NOT runtime proof for issue-d1f8fbc9e984 behavior.

ACCEPTANCE literal check: wait_id/stage/reason/elapsed/budget/request_ids present in issue evidence; exactly one issue + one reviewer wake for this wait_id. Proof expectation (dev-loop wait event + issue record + reviewer wake record) is satisfied by lines209-210, this issue, and wake-23b7cb560aa8. No behavior/runtime proof claimed here.

DEFECTS RECURRING (contrary to a clean acceptance pass):
1) Stale identity: issue evidence generation=1176 and build_id=2026-12-09T06:49:27.878121Z (last published EXE/prior generation) vs in-flight generation 1177 / attempt a318c1. Root still in devscripts/dev-loop.py check_wait_budget:4076-4077 (build_id=self.latest_build; generation=self.game_build_generation, assigned only on result at :3433). request_ids and source_generation=12 were correct.
2) Flat 60s budget: devscripts/dev-loop.py:116-117 WAIT_ISSUE_SECONDS default 60, applied :4067. It fired ~330s before terminal while changed_source_preflight alone took 300.372s, i.e. mid healthy build, not on no-progress. This is the already-filed umbrella pattern in issue-9a4503f6ed68 (signature dedup / stall-progress-aware budget / in-flight identity); this occurrence is appended there as a suggestion, no duplicate issue created.

UNCERTAINTY / GAP: brain_check.build_resource_gaps gap_key=build-resource-sampling:game-dll-20261210T162237305856Z-a318c1 state=completed captured, reason=unavailable matched_prebuild_resource_baseline; unavailable host_commit_charge_and_limit; unavailable journal_aligned_live_mode_workload_and_frame_tick_metrics. That gap_key was already filed once in issue-136d4553ff92 (docs line ~10222), so no duplicate append. Observed CPU/RAM pressure above is direct postmortem data; that it *caused* the 298.743s TU is inference only — missing baseline/commit/aligned workload samples are unknown, never zero.

NEXT SMALLEST CHECK (umbrella-owned, not done here; no source edited): carry build_attempt_id + in-flight generation + run_id/journal path in wait evidence; suppress/coalesce by kind+stage while attempt timeline/progress advances (or stage-aware budget from measured p95), keeping one wake per genuine stall. Confidence: high that wait fired as designed and build published; high that identity is stale; medium/inference only on resource-pressure causation.
