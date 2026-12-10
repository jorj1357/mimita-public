# issue-9d10e85d7820: Wait over budget: exe-build-queue at build_pending

## Human report (verbatim, immutable)

> exe-build-queue wait at build_pending exceeded the wait budget


## User context

### 2026-12-09T06:39:21.743Z — opencode

<!-- user-context:ctx-80b8074bd3c5 -->
Context: `ctx-80b8074bd3c5`
Source reference: `ses_da678d157ffeNn8J6iJWL0uGOX:msg_259872f3d001YgoZ257pS21l30`

> MiMITA agent-wake wake-75d5d4584b78 | agent build-wait-reviewer | issue issue-9d10e85d7820 | task: Review build/test wait issue issue-9d10e85d7820. The wait is exe-build-queue at stage build_pending, elapsed 65.057s, wait_id exe-build-queue:1866.467. Do no... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-09T06-16-16.110Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-75d5d4584b78
> Coordination agent: build-wait-reviewer
> Issue: issue-9d10e85d7820
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-9d10e85d7820 --agent build-wait-reviewer
> 
> The sync result includes a brain_check with your current issue and claimable work. Review it before acting. When you send, ask, or reply, review the returned brain_check; if the message discusses an issue, pass --issue <id> so the discussion is appended to that issue. Use `python devscripts/agent-coord.py issue suggest <id> "<suggestion>" --agent build-wait-reviewer` to append a standalone idea. Avoid duplicate issues and unrelated status notes. Claim work only when you choose to own it, using `python devscripts/agent-coord.py next --claim --agent build-wait-reviewer`.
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
> Review build/test wait issue issue-9d10e85d7820. The wait is exe-build-queue at stage build_pending, elapsed 65.057s, wait_id exe-build-queue:1866.467.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Agent suggestion

### 2026-12-09T06:41:35.758Z — build-wait-reviewer

Review (build-wait-reviewer, wake-75d5d4584b78): wait_id exe-build-queue:1866.467 kind=exe-build-queue stage=build_pending elapsed=65.057s budget=60.0s request_ids=[2026-12-09T06:15:09.279Z-3f74b3a9:mode3:cold] source_generation/generation=6. Readiness 10/10 missing=[] so reproduction/expected/acceptance/paths/proof_expectation already complete; nothing added via issue context. Timeline (observed): game attempt game-dll-20261209T061504827927Z-957c24 ran 06:15:04.827Z-06:28:56.591Z (831.764s, failed compile, request_ids incl. 2026-12-09T06:15:09.279Z-3f74b3a9:mode3:game); EXE cold attempt exe-build-20261209T012857-64687a91 started 06:28:57.290Z, 20.057s, success, published 2026-12-09T06:29:17.078611Z:a16aa63f863fd9b6c696e159ee6f1ce5a4079edb5567cff9d51de51b90f61478; .dev/state.json build_requests[06:15:09 cold]=success. So the 65.057s in the issue is only the threshold-crossing snapshot; actual pending time was ~828s (06:15:09Z to 06:28:57Z). Inference (medium-high confidence, from timestamps): the cold EXE target started ~1s after the same-batch game target reached terminal. Acceptance partially met: wait_id/stage/elapsed/budget/request_ids present and exactly one wake queued (agent-wake events.jsonl wake.queued 06:16:16.113Z wake-75d5d4584b78; request attempts=2 after codex exit 06:17:55, opencode claimed/launched 06:39:21Z, session ses_da678d157ffeNn8J6iJWL0uGOX). FIRST DIVERGENCE (high confidence, code+evidence): evidence.reason is defective and build_id/started_utc are misleading for this branch. dev-loop.py:4055 sets reason=active_build_detail, which _record_build_output sets to the last 240 chars of a worker output line (dev-loop.py:4247-4252); with no EXE build active it is a stale truncated tail of game-worker JSON progress (reason fragment embeds build_attempt_id ...957c24). build_id (dev-loop.py:4059) is the previous successful EXE 2026-12-06T19:03:00.569282Z, started_utc is empty (4058), and generation==source_generation==6 is duplicated (4060-4061). Same fragment pattern recurs in issue-dfaa70948f6e and in Dec-07/08 game-dll-build waits, so this is systemic, not one-off. Journal gap: no dev-loop.wait.over_budget/reviewer-wake event for this wait_id found in any logs/**/dev-loop/events.jsonl (rg searched; only .dev/agent-wake/requests/wake-75d5d4584b78.json contains it); record_runtime_event no-ops without events_path (dev-loop.py:2462-2464) and no run was active at 06:16Z (state run_dir=None) - inference, medium confidence, that the journal event was dropped. Proof expectation therefore partially met: issue record + wake record yes, dev-loop journal event unknown/missing (never treated as zero). Recurrence: issue-dfaa70948f6e created 06:39:08Z (wait exe-build-queue:3244.626, 60.236s, request 2026-12-09T06:38:07.670Z-7deee482:mode3:cold, still queued; game attempt ...dd51ae building, source_generation 15). record_wait_incident keys uniqueness on the exact monotonic wait_id (build_friction.py:147-149,165-170; dev-loop.py:4051-4052), so each pending period mints a new issue+wake - this conflicts with the wake template instruction to add an occurrence instead of a duplicate (build_friction.py:246-247); owner decision needed, not fixed here. Evidence gaps: brain_check.build_resource_gaps lists 957c24/bd385b/3c161b; checked issue-136d4553ff92 first - all three gap_keys already appended there once (bd385b/3c161b and 957c24 entries), so no duplicate gap report filed; missing fields stay unknown. Dev-loop --status at review: lifecycle=game_building build=pending, latest_build_id matches the 06:29Z success above. Next step (owner unclaimed, code fix reported not claimed): in the queue branch use a real pending-since UTC/request-derived reason, label build_id as previous-successful, persist the wait journal event without an active run, and decide occurrence-aggregation vs per-wait issues; smallest check is a test_build_friction-style unit test for the queue branch. Do not auto-close on this review; no source edited, no build started, no files claimed.
