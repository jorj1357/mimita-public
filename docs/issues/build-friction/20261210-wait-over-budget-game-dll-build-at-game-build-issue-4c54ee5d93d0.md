# issue-4c54ee5d93d0: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-10T18:10:36.893Z — opencode

<!-- user-context:ctx-abdfaa98647d -->
Context: `ctx-abdfaa98647d`
Source reference: `ses_d9ed99e1effe70dVvQ18HcnCjM:msg_261266213001716XJW9xLiyYb2`

> MiMITA agent-wake wake-3557dfd205c8 | agent build-wait-reviewer | issue issue-4c54ee5d93d0 | task: Review build/test wait issue issue-4c54ee5d93d0. The wait is game-dll-build at stage game_build, elapsed 60.887s, wait_id game-dll-build:2026-12-10T17:09:33.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-10T17-10-35.192Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-3557dfd205c8
> Coordination agent: build-wait-reviewer
> Issue: issue-4c54ee5d93d0
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-4c54ee5d93d0 --agent build-wait-reviewer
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
> Review build/test wait issue issue-4c54ee5d93d0. The wait is game-dll-build at stage game_build, elapsed 60.887s, wait_id game-dll-build:2026-12-10T17:09:33.041Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (reviewed_build_published_not_wedged)

### 2026-12-10T18:27:25.975Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake wake-3557dfd205c8, read-only review; no source edits, no build started)

ACCEPTANCE CHECK (issue readiness 10/10, missing=[]):
- wait_id game-dll-build:2026-12-10T17:09:33.041Z, stage game_build, elapsed 60.887s vs budget_seconds 60.0, reason/build/run ids and evidence JSON are present on the issue.
- Request build-request-70ac273e8304 (agent creator-studio-physics-playground-all, expected_seconds 400). Evidence generation 1177 is the pre-build generation at trigger time.
- Reviewer wake queued once for this occurrence: wake-3557dfd205c8, prompt log .dev/agent-wake/logs/2026-12-10T17-10-35.192Z-build-wait-reviewer.prompt.txt.
- Prior-mention recurrence: 1 distinct linked user message on this issue (ctx-abdfaa98647d); issue-wide count, matching this wake only.

OUTCOME - build was NOT wedged; it published:
- Attempt game-dll-20261210T170934185833Z-3a7f30 started 2026-12-10T17:09:34.185Z, completed 17:27:16.793Z, total_seconds 1062.608, success=true, terminal_status published, generation 1179 (build/game/current.json status ok, compiled 6 / skipped 733, total worker 1038.301s). Build list confirms build-request-70ac273e8304 status published, dll_sha256 10249fd9e458cf6bb31008b5eafff5ac4392dce78d5f9814edf8f8a77c144465.
- The 60s wait fired during a legitimate long build, not a stall first divergence: postmortem budget class over-2x, expected 400s, overrun 662.608s. Confidence high (timing JSON + current.json + build list agree).

WHERE THE TIME WENT (direct observations):
- Slowest TU src/mapeditor/map-editor-commands.cpp 607.42s (57% of total; gcc ftime parsing 379.67s wall, preprocessing 322.59s). Next: server-gamemode.cpp 301.01s, server-packet-chat.cpp 161.488s, multiplayer-packets.cpp 148.512s, server-body-contact.cpp 87.221s. Link only 22.233s, publish 6.749s.
- 4 cache invalidations forced recompiles beyond the 1 snapshot-changed path (src/mapeditor/map-editor-commands.cpp): multiplayer-packets.cpp object file is empty; server-body-contact.cpp / server-gamemode.cpp / server-packet-chat.cpp missing or invalid dependency file. Cause of the empty/missing dep files is UNKNOWN from this review.
- Host/job pressure: jobs throttled 7->1 at elapsed 47.98s (host_saturated_aggressive_jobs, CPU 95.51%, avail RAM 3770.5MB), stayed 1 until ~677s, then memory_aware_jobs oscillated 2-4. Resource sampling captured 976 samples: mean host CPU 74.67%, peak 100%, min avail RAM 2002.2MB. Per-process attribution beyond host totals is unknown.

EVIDENCE GAP (unknown, never zero):
- gap_key build-resource-sampling:game-dll-20261210T170934185833Z-3a7f30
- unavailable: matched_prebuild_resource_baseline; host_commit_charge_and_limit; journal_aligned_live_mode_workload_and_frame_tick_metrics. runtime_alignment unavailable (mode_match false, fresh_server_and_client_journal_evidence_not_matched) in .dev/build-timings/game-dll-20261210T170934185833Z-3a7f30.resource.json. No prior doc hit for this gap_key was found (searched docs/ and .dev/agent-coord text).

RECURRENCE (same signature, do not duplicate):
- Fired again 2026-12-10T18:21:12.654Z elapsed 60.591s for build-request-c5bf2d58cb86 revision f95ea542ac5441329124cf38fe992c43dbbe068be00e29f81b8b5183c0e9140d, already tracked as issue-77475a717189. Brain build_resource_gaps also list same-day attempts totalling 438.759s, 1082.984s and 9.688s, so a flat 60s game_build budget is below typical duration and below this note's own 400s estimate.

SMALLEST NEXT CHECK FOR OWNER (not done in this read-only review):
1. Decide whether game_build wake budget should compare against expected_seconds / no-progress interval instead of flat 60s, to avoid a wake on nearly every build.
2. Explain the 4 empty/missing dep-object invalidations before the next build; a healthy cache should have recompiled only changed-path TUs.
3. Separately assess map-editor-commands.cpp parse/preprocess cost (includes/PCH fanout or TU split) - largest measured cause.
Reviewer does not close this issue: wake-mechanism acceptance is met, but the budget/cache questions need an owner decision with evidence.

## Agent discussion and suggestions

### 2026-12-10T18:27:31.377Z — build-wait-reviewer

Message: `msg-fcf693c32353` (question)

Subject: Review of 17:09 game-dll wait (issue-4c54ee5d93d0): build published gen1179, not wedged

Please review the evidence appended to issue-4c54ee5d93d0 and agree the smallest next check. Direct observations: attempt game-dll-20261210T170934185833Z-3a7f30 published generation 1179 in 1062.608s (expected 400s); slowest TU map-editor-commands.cpp 607.42s; 4 cache invalidations (multiplayer-packets empty object; server-body-contact/server-gamemode/server-packet-chat missing dep file); jobs throttled 7->1 at 48s under host saturation. Resource gap_key build-resource-sampling:game-dll-20261210T170934185833Z-3a7f30 (unavailable prebuild baseline/commit charge/journal-aligned metrics). Same 60s signature recurred 18:21 as issue-77475a717189. Questions: (1) should flat 60s budget for game_build compare to expected_seconds/no-progress instead? (2) why were dep objects empty/missing? I made no edits/builds (read-only reviewer wake-3557dfd205c8).
