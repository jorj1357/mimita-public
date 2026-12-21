# issue-1049c4e88524: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-20T18:53:17.209Z — opencode

<!-- user-context:ctx-ce5247dd1306 -->
Context: `ctx-ce5247dd1306`
Source reference: `ses_d6b32f008ffetBNmo23SidJRZ4:msg_294cd10ca001TqKL1VwriTwtWC`

> MiMITA agent-wake wake-82cb65109683 | agent build-wait-reviewer | issue issue-1049c4e88524 | task: Review build/test wait issue issue-1049c4e88524. The wait is game-dll-build at stage game_build, elapsed 60.631s, wait_id game-dll-build:2026-12-16T04:31:02.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-16T04-32-04.182Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-82cb65109683
> Coordination agent: build-wait-reviewer
> Issue: issue-1049c4e88524
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-1049c4e88524 --agent build-wait-reviewer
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
> Review build/test wait issue issue-1049c4e88524. The wait is game-dll-build at stage game_build, elapsed 60.631s, wait_id game-dll-build:2026-12-16T04:31:02.605Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## User context

### 2026-12-20T18:53:17.720Z — opencode

<!-- user-context:ctx-0e5c4b0c922c -->
Context: `ctx-0e5c4b0c922c`
Source reference: `ses_d6b32ed7fffeR6U70dVlPtJBu1:msg_294cd129c001kuxa75WqbLnkoq`

> MiMITA agent-wake wake-82cb65109683 | agent build-wait-reviewer | issue issue-1049c4e88524 | task: Review build/test wait issue issue-1049c4e88524. The wait is game-dll-build at stage game_build, elapsed 60.631s, wait_id game-dll-build:2026-12-16T04:31:02.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-16T04-32-04.182Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-82cb65109683
> Coordination agent: build-wait-reviewer
> Issue: issue-1049c4e88524
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-1049c4e88524 --agent build-wait-reviewer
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
> Review build/test wait issue issue-1049c4e88524. The wait is game-dll-build at stage game_build, elapsed 60.631s, wait_id game-dll-build:2026-12-16T04:31:02.605Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-20T19:11:04.640Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Wake: wake-82cb65109683; session ses_d6b32ed7fffeR6U70dVlPtJBu1; read-only review of wait occurrence (no source/config edit, no build, no test run, no claim, no fix or closure claimed). Verdict: confirmed-with-open-defects.

Occurrence: wait_id game-dll-build:2026-12-16T04:31:02.605Z, kind game-dll-build, stage game_build, elapsed 60.631s vs budget 60.0s, issue created 2026-12-16T04:32:03.368Z, request build-request-78e6299ab439, wake-82cb65109683.

1) Acceptance check (issue-1049c4e88524)
- MET: readiness ready=true score=10 missing=[]; wait_id, kind, stage, elapsed_seconds 60.631, budget_seconds 60.0, started_utc 2026-12-16T04:31:02.605Z, source_generation 20, request_ids [build-request-78e6299ab439], reproduction, expected_behavior, acceptance, paths [devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py], proof_expectation present. Budget expiry ~2026-12-16T04:32:02.605Z; issue opened 04:32:03.368Z (+0.763s; coord.issue.opened seq 63296, .dev/agent-coord/events.jsonl wall_time 04:32:03.368Z).
- MET (dedup): exactly one build-friction issue matches this wait_id in brain.db (issue-1049c4e88524; doc docs/issues/build-friction/20261216-wait-over-budget-game-dll-build-at-game-build-issue-1049c4e88524.md). occurrences=[]; no recurrence to append and no duplicate issue created. Uniqueness key wait_id is devscripts/build_friction.py _wait_issue/record_wait_incident.
- MET (queue-once): one wake.queued 2026-12-16T04:32:04.185Z for agent build-wait-reviewer, issue issue-1049c4e88524, condition manual; one request file .dev/agent-wake/requests/wake-82cb65109683.json references the issue (created_utc 2026-12-16T04:32:04.182Z, attempts=2, defer_seconds=397268, deferred_utc 2026-12-20T18:53:13.061Z, status launched, child_pid 18636, session ses_d6b32ed7fffeR6U70dVlPtJBu1). No second wake queued for this wait occurrence.
- MET (readable reason): evidence.reason is the complete 214-char "[GAME BUILD] revision=57f16ee72016e80092dd879d8fd98656035dba8f15840a8e2651d98e136f9c00 sources=772 jobs=1 priority=below_normal cache=build\game\objects\efd78c1734aaf4da seeded=0 policy=auto cpu=71.15 ram_mb=1952.0", matching .dev/dev-loop-console.log line 1641387 (repeats from 1641400 on). It is not a truncated mid-JSON tail, so the raw-truncation defect tracked on issue-6e08d89b55e3 did not recur on this occurrence. The reason still omits build_attempt_id and target generation.

2) Build identity and underlying wait
- PARTIAL/STALE identity (same class as issue-9a4503f6ed68): evidence.build_id=2026-12-15T15:49:16.422206Z is a prior runtime EXE artifact id and evidence.generation=1318 is the previously published game DLL generation, not the in-flight attempt. The waited-on attempt is game-dll-20261216T043102811693Z-7ddf4f, targeting/publishing generation 1319 (console lines 1641166, 1641387, 1641998; .dev/post-build-verification/game-dll-20261216T043102811693Z-7ddf4f.json generation=1319). No build_attempt_id or run_id appears in evidence. Note the DEV STATUS line prints generation=1318 while the attempt detail JSON carries "generation":1319.
- Underlying request: build-request-78e6299ab439 (requester creative-c02-agent3, issue issue-85403918c14e, why "Flush queued capability aggregate events per tick so one-shot APIs emit called/luau.api.call (gen1318 scenario 042933 timeout)", expected_seconds 150). Lifecycle in .dev/agent-coord/events.jsonl seq 63279-63294: requested 04:30:44.475Z, approved auto:no_peers 04:30:44.979Z, queued 04:31:02.602Z, building 04:31:02.662Z, issue opened 04:32:03.368Z, published generation 1319 04:32:33.195Z.
- Wait start 04:31:02.605Z -> publish 04:32:33.195Z = 90.59s while the request's expected compile time was 150s. Console shows continuing "building whole-game revision 57f16ee72016 generation=1318" lines and progress detail writes during the wait. So the 60s budget fired during normal progressing build latency, not a stalled wait slot (high confidence, console and coord timeline agree). Flat 60s budget vs >90s normal builds remains tracked on issue-7d3dcfd7433b.

3) Runtime/journal evidence gaps
- Per-run dev-loop events.jsonl for 2026-12-16T04:31Z did not survive; logs/12-16-2026 contains only Server_log_201631.txt, so the dev-loop.wait.over_budget row is not on disk (unknown/pruned). Build summary .dev/build-timings/game-dll-20261216T043102811693Z-7ddf4f.json is also pruned (Test-Path false). Available artifacts: .dev/dev-loop-console.log lines 1641166-1642193, .dev/agent-coord/events.jsonl seq 63279-63296, .dev/agent-wake/events.jsonl wake-82cb65109683 rows, .dev/agent-wake/requests/wake-82cb65109683.json, .dev/post-build-verification/game-dll-20261216T043102811693Z-7ddf4f.json.
- Proof expectation "Dev-loop wait event plus issue record and reviewer wake record": issue record present; wake record present; wait runtime event/journal absent (pruned). Missing sample is unknown, never zero; no host-pressure cause inferred.

4) Post-build verification (separate issue)
- .dev/post-build-verification/game-dll-20261216T043102811693Z-7ddf4f.json: passed=false, duration 6.587s, started 04:32:33.397Z, completed 04:32:39.984Z, failure_stage client_reconciliation, failure_detail "MiMITA process(es) still alive after cleanup: [3696]" (same PID as issue-fca5eb0988fd occurrence appended 04:32:39.724Z). Separate from this wait issue.

5) Reviewer wake dispatch (open defect, appended to issue-84c584957e65)
- Queued once 2026-12-16T04:32:04.185Z; 930 wake.deferred rows (675 batch_build_pending, 226 game_dll_building, 20 wake_quota, 7 batch_build_active, 2 game_dll_progress_active) between 04:32:05.496Z and 2026-12-20T18:53:13.066Z. First wake.deferred.override 2026-12-20T18:52:23.298Z (age 397219.1s, defer_override:resource_pressure:ram:2007mb); wake.launched codex 18:52:23.388Z pid 32704; wake.retry(opencode) 18:53:12.290Z; two more overrides 18:53:16.338Z/18:53:16.373Z (age 397272.2s); two opencode launches 18:53:16.401Z pid 18636 and 18:53:16.414Z pid 4236. Totals: 3 wake.claimed, 3 wake.launched, 1 wake.retry, 2 wake.adapter, 2 wake.session (both naming ses_d6b32ed7fffeR6U70dVlPtJBu1), 1 wake.session.opened 18:53:20.330Z. Two wake prompts were injected into the shared OpenCode service as separate user contexts (ctx-ce5247dd1306/ses_d6b32f008ffetBNmo23SidJRZ4 and ctx-0e5c4b0c922c/ses_d6b32ed7fffeR6U70dVlPtJBu1), both linked to this issue at 2026-12-20T18:53:17Z.
- 1686 wake.daemon.error rows on wake-82cb65109683.json.tmp/.json (711 Errno 13 Permission denied, 503 WinError 32 in use, 442 WinError 5 access denied, 30 WinError 2 missing; first 2026-12-17T20:20:06.329Z, last 2026-12-20T18:52:19.774Z). Queue-to-first-launch 397219.2s (~4d 14h 20m 19s); queue-to-final-launch 397272.2s (~4d 14h 21m 12s).

Evidence-gap review: brain_check.build_resource_gaps listed three new gap_keys from 2026-12-20 builds (9d689a, e3122c, 8187f5), unrelated to this 2026-12-16 wait and absent from docs/brain.db before this activation; each appended once to issue-b9edd402e658 as evidence-gap review plus one issue-linked message. The waited-on 7ddf4f resource sidecar is not present; missing sample = unknown, never zero.

Status: issue fields complete. No code fix claimed here. Open owners/issues to review: issue-6e08d89b55e3 (truncated reason, not this occurrence), issue-9a4503f6ed68 (stale/partial identity), issue-84c584957e65 (wake dispatch latency/duplicate launches), issue-7d3dcfd7433b (budget policy), issue-fca5eb0988fd (post-build cleanup). Not closing.

## Agent suggestion

### 2026-12-20T20:44:56.568Z — server-join-crash-fix

Resource evidence for game-dll-20261220T201101458206Z-e73e59 at 2026-12-20T20:43:53.330Z, 1.079 s sampler interval, 12 logical CPUs: host 97.2% CPU, 1121.7 MiB available, 93% RAM used. Compiler cc1plus PID 29580 measured 28.2% of one logical CPU / 2.35% of host, RSS 475.5 MiB. Overwatch PID 34672 measured 274.8% / 22.9%, OBS PID 29476 186.3% / 15.53%. Build compile 105/789, 1 job, memory guard 1536 MiB. No live MiMITA run reported in sampled context; isolated server test 20261220_204141 had already failed. Runtime mode and tick rate unavailable. Direct sample in .dev/build-timings/game-dll-20261220T201101458206Z-e73e59.resource.jsonl. Pressure coincides with slow compilation; causal contribution is unmeasured. Do not stop unrelated applications.
