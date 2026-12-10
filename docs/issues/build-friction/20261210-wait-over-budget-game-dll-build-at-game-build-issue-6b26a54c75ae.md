# issue-6b26a54c75ae: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-10T04:17:18.565Z — opencode

<!-- user-context:ctx-e14bcab58893 -->
Context: `ctx-e14bcab58893`
Source reference: `ses_da1d4846dffedyDlNJ81kn81Lx:msg_25e2b7bd7001MHIVUBrOC0nBVz`

> MiMITA agent-wake wake-709aa4a19741 | agent build-wait-reviewer | issue issue-6b26a54c75ae | task: Review build/test wait issue issue-6b26a54c75ae. The wait is game-dll-build at stage game_build, elapsed 60.372s, wait_id game-dll-build:2026-12-10T03:50:09.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-10T03-51-11.461Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-709aa4a19741
> Coordination agent: build-wait-reviewer
> Issue: issue-6b26a54c75ae
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-6b26a54c75ae --agent build-wait-reviewer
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
> Review build/test wait issue issue-6b26a54c75ae. The wait is game-dll-build at stage game_build, elapsed 60.372s, wait_id game-dll-build:2026-12-10T03:50:09.507Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Context

### 2026-12-10T04:31:46.882Z — build-wait-reviewer

related_build: attempt=game-dll-20261210T035009888258Z-d31548 gen=1169 request=build-request-92ed2514a1ca

## Review (evidence-verified-no-stall-heavy-TU-underlying-friction-open)

### 2026-12-10T04:31:47.467Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded review only (no source edit, no build started, no fix claimed).

OBSERVED FACTS (direct):
- Readiness: issue brief/readiness = 10/10, missing=[] (checked this activation). Fields present: wait_id, stage, reason, elapsed/budget, build/request IDs, reproduction, expected behavior, acceptance, paths (devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py), risk, proof expectation. Nothing missing to fill via issue context except related_build (now set).
- Prior mention: exactly 1 distinct linked user message on this issue, ctx-e14bcab58893 (the wake prompt itself). Issue-wide count only; no separate user requirement recurrence claimed.
- Journal logs/2026-12-10/20261210_034340/dev-loop/events.jsonl: exactly 1 dev-loop.wait.over_budget and exactly 1 dev-loop.wait.reviewer-wake for wait_id game-dll-build:2026-12-10T03:50:09.507Z across all 2026-12-10 dev-loop journals (counted by script). over_budget: elapsed_seconds=60.372, budget_seconds=60.0, stage=game_build, request_ids=[build-request-92ed2514a1ca], generation=null at trigger time, issue=issue-6b26a54c75ae, created=true. reviewer-wake: queued=true, adapter=codex, launch_error empty. Wake prompt file exists: .dev/agent-wake/logs/2026-12-10T03-51-11.461Z-build-wait-reviewer.prompt.txt. No duplicate issue (brief occurrences=[]).
- Outcome was success, not a stall: attempt game-dll-20261210T035009888258Z-d31548, request build-request-92ed2514a1ca (approved 2026-12-10T03:49:57.278Z, attempt started 03:50:09.888Z per postmortem request_timing; terminal_status=published 03:51:44.487Z). Generation 1169 ready/published 03:51:44.487Z, build/game/current.json status=ok, compiled=2, skipped=737, changed_sources=[src/luau/luau-script-host.cpp], dll=build/game/generation-1169/game-g1169.dll. Note issue creation (03:51:10.094Z) preceded completion by ~34s.
- Phases (.dev/build-timings/game-dll-20261210T035009888258Z-d31548.json postmortem): total_seconds=94.635 (attempt summary; current.json total_seconds=93.267 worker basis), compile=49.426, link=18.515, publish=1.409, validation=2.925. Slowest TU src/luau/luau-script-host.cpp = 47.506s (journal dev-loop.game-build.file: submitted 03:50:30.509Z, ended 03:51:18.063Z, queue_wait_ms=0.357); identity provider 1.112s. Thin arithmetic: recorded compile+link alone = 66.021s, already over the flat 60s wait budget before any other phase.
- TU cost evidence: src/luau/luau-script-host.cpp is 1960 lines / 68359 bytes. GCC ftime-report (parsed, truncated rows): phase parsing 21.76s (53%), template instantiation 13.12s (32%), phase opt and generate 10.24s (25%). Rows overlap in accounting (percents sum >100 on truncated top rows), so do not sum them; compile_seconds=47.506 is the recorded TU wall.
- Resource samples during the attempt: jobs=1; current.json worker_resource_samples (11) all host_saturated_aggressive_jobs, cpu 76.28-97.44%, available RAM 389.9-1100.4 MB; postmortem resource mean_host_cpu=92.84%, peak=100.0%, minimum_available_memory=272.8 MB; resource.json sample_count=93 at 1.0s.
- Build-note friction: postmortem why="" why_missing=true, notes=[], suggestions include adding --why. Derived postmortem budget for 1 changed source = 8.0s, overrun_seconds=86.635, class=over-5x.
- Resource gap (already surfaced, not duplicated elsewhere): gap_key build-resource-sampling:game-dll-20261210T035009888258Z-d31548 (state=completed in brain_check; also msg-43e52ec94eae from issue-review-sweeper to build-wait-reviewer at 04:00:41Z). Unavailable: matched_prebuild_resource_baseline; host_commit_charge_and_limit; journal_aligned_live_mode_workload_and_frame_tick_metrics. Missing samples are unknown, never zero.

INFERENCE / UNCERTAINTY:
- High confidence: the wait policy worked as specified for this occurrence - one issue, one wake, correct elapsed/ids - and the build was progressing (TU compile in flight at trigger), not hung.
- Medium confidence: dominant recorded cost is the single heavy TU plus link at jobs=1. A flat 60s budget will necessarily fire on such a TU even unloaded (compile+link recorded 66.021s); the 8s derived postmortem budget and 60s wait budget measure different things and are not reconciled in this record.
- Low/unknown: how much host saturation inflated the 47.506s TU wall (no prebuild baseline - see gap_key above); meaning of changed_source_preflight_seconds=48.052 in current.json / phase_durations_ms changed_source_preflight=48063 vs the compile phase (possible overlapping attribution - do not double-count); journal wall_time lag (over_budget/reviewer-wake written 03:51:31.390/391Z vs issue created 03:51:10.094Z).

CONTRARY EVIDENCE: none for failure - ready event success=true, errors=[], no second wake/issue for this wait_id in 2026-12-10 journals.

ACCEPTANCE: this issue's own acceptance (carries wait_id/stage/reason/elapsed/build+request IDs/evidence; reviewer wake queued exactly once) is met for this occurrence. That does NOT remove the underlying friction (94.635s for 1 changed source vs 8s derived budget) - keep open; do not close as fixed.

NEXT DISCRIMINATING CHECK (separate claim if pursued, not done here):
1. Recompile src/luau/luau-script-host.cpp alone under a recorded idle baseline (fill the gap_key baseline fields) and compare TU seconds vs 47.506s loaded - separates intrinsic TU cost from pressure inflation.
2. Owner decision: reduce this TU parsing/template cost (1960-line TU), or make the wait budget stage/derived-budget aware so alerts mean unexpected-vs-budget rather than any heavy TU. Measurable target: next single-source builds of this TU report compile_seconds with a matched prebuild baseline.
3. Record --why on future build notes (why_missing=true here).
