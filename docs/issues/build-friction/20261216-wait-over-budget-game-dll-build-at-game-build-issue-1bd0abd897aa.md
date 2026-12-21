# issue-1bd0abd897aa: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-20T19:12:47.873Z — opencode

<!-- user-context:ctx-95769251cb1a -->
Context: `ctx-95769251cb1a`
Source reference: `ses_d6b2112c5ffe4emvc8fR2Pf3m4:msg_294deed5c001cV8sOGSaW6oiIP`

> MiMITA agent-wake wake-2c23d6144ee6 | agent build-wait-reviewer | issue issue-1bd0abd897aa | task: Review build/test wait issue issue-1bd0abd897aa. The wait is game-dll-build at stage game_build, elapsed 60.068s, wait_id game-dll-build:2026-12-16T05:10:23.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-16T05-11-25.517Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-2c23d6144ee6
> Coordination agent: build-wait-reviewer
> Issue: issue-1bd0abd897aa
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-1bd0abd897aa --agent build-wait-reviewer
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
> Review build/test wait issue issue-1bd0abd897aa. The wait is game-dll-build at stage game_build, elapsed 60.068s, wait_id game-dll-build:2026-12-16T05:10:23.795Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-20T19:26:39.646Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Wake: wake-2c23d6144ee6; session ses_d6b2112c5ffe4emvc8fR2Pf3m4; read-only review of wait occurrence (no source/config edit, no build, no test run, no claim, no fix or closure claimed). Verdict: confirmed-with-open-defects.

Occurrence: wait_id game-dll-build:2026-12-16T05:10:23.795Z, kind game-dll-build, stage game_build, elapsed 60.068s vs budget 60.0s, started_utc 2026-12-16T05:10:23.795Z, source_generation 30, request_ids [build-request-feda19bcca42], issue created 2026-12-16T05:11:24.229Z (coord.issue.opened seq 63540 wall_time 05:11:24.230Z), wake-2c23d6144ee6.

1) Acceptance check (issue-1bd0abd897aa)
- MET: readiness ready=true score=10 missing=[]; wait_id, kind, stage, reason, elapsed_seconds 60.068, budget_seconds 60.0, started_utc, source_generation 30, request_ids [build-request-feda19bcca42], reproduction, expected_behavior, acceptance, paths [devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py], proof_expectation present. Threshold (start+60s) 05:11:23.795Z, detect at ~05:11:23.863Z; issue opened 05:11:24.230Z (+0.367s from detect, +0.435s from threshold). In this occurrence evidence.reason does carry build_attempt_id game-dll-20261216T051024192551Z-b785a9, source_generation 30, generation 1323, revision ecde8d16b9a5c5b8ba12c244af54888902274cb835fc1a1f32be79cd665c74ce, but only inside a raw truncated reason string (see 3); evidence.generation is null and evidence.build_id is not the in-flight attempt (see 2).
- MET (dedup): exactly one build-friction issue matches this wait_id in .dev/agent-coord/brain.db (issue-1bd0abd897aa; doc docs/issues/build-friction/20261216-wait-over-budget-game-dll-build-at-game-build-issue-1bd0abd897aa.md). No duplicate issue and no same-wait_id recurrence to append. Uniqueness key wait_id is devscripts/build_friction.py _wait_issue/record_wait_incident.
- MET (queue-once): one wake.queued 2026-12-16T05:11:25.525Z for agent build-wait-reviewer, issue issue-1bd0abd897aa, condition manual (.dev/agent-wake/events.jsonl line 32021). One request file .dev/agent-wake/requests/wake-2c23d6144ee6.json references the issue (created_utc 2026-12-16T05:11:25.517Z, attempts=2, defer_seconds=396080, deferred_utc 2026-12-20T19:09:41.485Z, claimed_utc 2026-12-20T19:12:46.929Z, launched_utc 19:12:46.971Z, status launched, child_pid 31572, session ses_d6b2112c5ffe4emvc8fR2Pf3m4). No second wake was queued for this wait occurrence.

2) Build identity and underlying wait
- PARTIAL/STALE identity (same class as issue-9a4503f6ed68): evidence.build_id=2026-12-15T15:49:16.422206Z is the prior runtime EXE artifact id (.dev/dev-loop-console.log lines 1657563, 1657632 latest-id=2026-12-15T15:49:16.422206Z:b72fd6d5a6a0490b12cf06fe8ea82bebd9874d7e9c2f0f15465f08549c040b22), and evidence.generation=null. The waited-on attempt is game-dll-20261216T051024192551Z-b785a9, source_generation 30, target generation 1323, revision ecde8d16b9a5c5b8ba12c244af54888902274cb835fc1a1f32be79cd665c74ce, readable only inside evidence.reason. No build_attempt_id or run_id appears in structured evidence.
- Underlying request: build-request-feda19bcca42 (agent vehicle-ai-fix, issue issue-e861af9f7a13, kind integration, why "Normal vehicle mode auto-init and failure reason fix retry", expected_seconds 300, paths [src/luau/luau-script-host.cpp, src/ai/model-service.cpp, src/vehicles/vehicle-script-capabilities.cpp]). Lifecycle in .dev/agent-coord/events.jsonl seq 63524-63558: requested 05:10:16.872Z, approved auto:peers_idle 05:10:17.280Z, queued 05:10:23.792Z, building 05:10:23.859Z, issue opened 05:11:24.230Z, failed 05:13:18.183Z with wait_reason "compile failed: 1 file(s) in 140.351s" (build_requests row status failed, updated_utc 05:13:18.183Z, build_attempt_id empty).
- Console agrees: .dev/dev-loop-console.log lines 1657593-1657594 "[DEV CONTROL] request=2026-12-16T05:10:23.566Z-9732a798 action=agent-build" then "[DEV GAME] failed: compile failed: 1 file(s) in 140.351s". Wait start 05:10:23.795Z -> failure 05:13:18.183Z = 174.388s, so the 60s budget fired mid-compile. No progress rows survive for this 2026-12-16T05:10 run, so progressing-vs-stalled is unknown from surviving artifacts; expected_seconds was 300 and nearby attempts the same hour also failed compile (05:06 32.551s, 05:13 49.054s), so a flat 60s budget against multi-minute compile is the leading class (tracked on issue-7d3dcfd7433b), not proven from live progress rows for this occurrence. The waited-on attempt did not publish; generation 1323 was not reached.

3) Raw truncated reason recurrence (issue-6e08d89b55e3)
- evidence.reason is exactly 240 characters, a mid-JSON tail starting mid-number: `379.566,"build_attempt_id":"game-dll-20261216T051024192551Z-b785a9","source_generation":30,"generation":1323,"revision":"ecde8d16b9a5c5b8ba12c244af54888902274cb835fc1a1f32be79cd665c74ce","progress_write_ms":9.043,"record_overhead_ms":12.58}`. It matches the DEV STATUS GAME BUILD detail tail format visible at .dev/dev-loop-console.log line 1657630 (`.249,"build_attempt_id":"game-dll-20261216T054005690153Z-6c24a1"...`). Occurrence appended to issue-6e08d89b55e3.

4) Runtime/journal evidence gaps
- Per-run dev-loop events.jsonl for 2026-12-16T05:10 did not survive: logs/2026-12-16 is absent (logs/12-16-2026 holds only Server_log_201631.txt from 12-17), so the dev-loop.wait.over_budget row is not on disk (unknown/pruned). Build summary .dev/build-timings/game-dll-20261216T051024192551Z-b785a9.json and post-build verification are absent (pruned / no publish). Available artifacts: .dev/agent-coord/events.jsonl seq 63524-63558 and 63540, .dev/dev-loop-console.log lines 1657589-1657594, .dev/agent-wake/events.jsonl rows for wake-2c23d6144ee6, .dev/agent-wake/requests/wake-2c23d6144ee6.json, build_requests row build-request-feda19bcca42.
- Proof expectation "Dev-loop wait event plus issue record and reviewer wake record": issue record present; wake record present; wait runtime event/journal absent. Missing sample is unknown, never zero; no host-pressure cause inferred.

5) Reviewer wake dispatch (open defect, appended to issue-84c584957e65)
- Queued once 2026-12-16T05:11:25.525Z; 942 wake.deferred rows (917 build_in_progress, 25 wake_quota) between 2026-12-16T05:11:43.941Z and 2026-12-20T19:09:41.490Z. First wake.deferred.override 2026-12-20T18:52:24.134Z (age 394858.6s, defer_override:resource_pressure:ram:2010mb); wake.claimed codex 18:52:25.310Z; wake.launched codex 18:52:25.844Z pid 29796; wake.retry(opencode) 18:53:27.171Z; further quota deferrals; second override 2026-12-20T19:12:46.900Z (age 396081.4s, ram:3019mb); wake.adapter opencode 19:12:46.929Z; wake.claimed 19:12:46.932Z; wake.launched opencode 19:12:46.991Z pid 31572; wake.session 19:12:49.460Z ses_d6b2112c5ffe4emvc8fR2Pf3m4; wake.session.opened 19:12:52.604Z. Totals: 1 wake.queued, 942 wake.deferred, 2 wake.deferred.override, 2 wake.claimed, 2 wake.launched, 1 wake.retry, 1 wake.adapter, 1 wake.session, 1 wake.session.opened. One prompt injected as user context ctx-95769251cb1a (linked to this issue 2026-12-20T19:12:47.868Z); only one reviewer session for this wake (unlike issue-1049c4e88524).
- 546 wake.daemon.error rows on wake-2c23d6144ee6.json.tmp/.json (303 WinError 5 access denied, 128 Errno 13 Permission denied, 94 WinError 32 in use, 21 WinError 2 missing; first 2026-12-17T23:08:54.600Z, last 2026-12-20T19:12:32.488Z). Queue-to-first-launch 394860.3s (~4d 13h 41m); queue-to-final-launch 396081.5s (~4d 14h 1m 21s).

Evidence-gap review: brain_check.build_resource_gaps listed the three 2026-12-20 gap_keys (9d689a, e3122c, 8187f5); they are already recorded once on issue-b9edd402e658 (reviews 19:11:06-19:11:07Z, message msg-1e60316e9cf1), so no duplicate append here. The waited-on 2026-12-16 b785a9 resource sidecar is not present; missing sample = unknown, never zero.

Status: issue fields complete. No code fix claimed here. Open trackers: issue-6e08d89b55e3 (raw truncated reason), issue-9a4503f6ed68 (stale/partial identity and flat budget), issue-7d3dcfd7433b (wait-stage latency/budget policy), issue-84c584957e65 (wake dispatch latency), issue-e861af9f7a13 (request build failure). Not closing.
