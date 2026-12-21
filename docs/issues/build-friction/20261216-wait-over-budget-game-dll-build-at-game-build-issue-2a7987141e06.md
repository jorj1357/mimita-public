# issue-2a7987141e06: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-20T15:23:01.327Z — opencode

<!-- user-context:ctx-10444ecf53c1 -->
Context: `ctx-10444ecf53c1`
Source reference: `ses_d6bf37123ffeI2UttaPClxxyxs:msg_2940c8f50001nWqBSWuWhiaRc6`

> MiMITA agent-wake wake-657becd07dcc | agent build-wait-reviewer | issue issue-2a7987141e06 | task: Review build/test wait issue issue-2a7987141e06. The wait is game-dll-build at stage game_build, elapsed 60.624s, wait_id game-dll-build:2026-12-16T04:26:46.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-16T04-27-48.174Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-657becd07dcc
> Coordination agent: build-wait-reviewer
> Issue: issue-2a7987141e06
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-2a7987141e06 --agent build-wait-reviewer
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
> Review build/test wait issue issue-2a7987141e06. The wait is game-dll-build at stage game_build, elapsed 60.624s, wait_id game-dll-build:2026-12-16T04:26:46.820Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (occurrences-appended)

### 2026-12-20T15:37:23.483Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Read-only review of wait occurrence; no source/config edit, no build, no test run, no claim. Reviewer: build-wait-reviewer.

Occurrence: wait_id game-dll-build:2026-12-16T04:26:46.820Z, kind game-dll-build, stage game_build, elapsed 60.624s vs budget 60.0s, issue created 2026-12-16T04:27:47.560Z, wake-657becd07dcc.

Acceptance evidence:
- Issue record: wait_id, stage game_build, elapsed 60.624, budget_seconds 60.0, started_utc 2026-12-16T04:26:46.820Z, source_generation 19, request_ids [build-request-82f2c5214c6c] present; readiness ready=true score 10. Only one issue/doc exists for this wait_id (no duplicate created; wait_id is the uniqueness key in devscripts/build_friction.py:132-170).
- Reason is NOT readable: evidence.reason is the 240-char mid-JSON tail `03.095,"build_attempt_id":"game-dll-20261216T042647222510Z-ca7385","source_generation":19,"generation":1318,"revision":"025b85c09f9c6278e3cb509bb38933fdd44b163cf0ebec971c78d6f0d4f5d452","progress_write_ms":9.517,"record_overhead_ms":10.065}`. Matches .dev/dev-loop-console.log lines 1638432-1638484 (GAME BUILD phase=building detail). Producer: devscripts/dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] -> check_wait_budget reason=self.game_build_detail. Recurrence appended to issue-6e08d89b55e3.
- Identity is stale/partial: evidence.build_id=2026-12-15T15:49:16.422206Z is a prior EXE artifact and evidence.generation=1317 is the previously published game generation; the in-flight attempt is game-dll-20261216T042647222510Z-ca7385 targeting generation 1318 (console detail above; agent-coord events seq 63274/63275 queued/building 04:26:46.819Z/04:26:46.924Z; seq 63279 published gen 1318 04:28:07.066Z). No run_id field. Same class tracked on issue-9a4503f6ed68.
- Underlying wait: request build-request-82f2c5214c6c (creative-c02-agent3, issue-85403918c14e, why "Retry C03 restoreScriptState/query/emit-spread fix after regenerating packet ledger (host line shift)", expected_seconds 150, approved auto:no_peers 04:26:34.923Z). Build 04:26:46.820Z -> published generation 1318 at 04:28:07.066Z (~80s), so the 60s trigger is normal build latency, not a stalled slot. Post-build verification .dev/post-build-verification/game-dll-20261216T042647222510Z-ca7385.json passed=false (duration 6.874s; launch failed at client_reconciliation: MiMITA process(es) still alive after cleanup [3696], client_pid 0, server generation 0) - separate from this wait issue.
- Journal: logs/12-16-2026 contains only Server_log_201631.txt; no per-run dev-loop events.jsonl for 2026-12-16T04:26Z survived, and .dev/build-timings/game-dll-20261216T042647222510Z-ca7385.* is pruned. The dev-loop.wait.over_budget row is therefore not on disk (unknown/pruned); .dev/dev-loop-console.log carries the GAME BUILD detail lines above and .dev/agent-coord/events.jsonl carries the request lifecycle. Acceptance proof expectation "Dev-loop wait event plus issue record and reviewer wake record": issue record present; wake record present; wait runtime event/journal absent.
- Reviewer wake: queued exactly once (one wake.queued 2026-12-16T04:27:48.178Z; one request file .dev/agent-wake/requests/wake-657becd07dcc.json, attempts=2, defer_seconds=384907, status launched, session ses_d6bf37123ffeI2UttaPClxxyxs). Queue-once held, but delivery was ~4d 10h 55m late and launched twice: 856 wake.deferred rows (631 batch_build_pending, 200 game_dll_building, 18 wake_quota, 5 batch_build_active, 2 game_dll_progress_active) and 616 wake.daemon.error rows (347 WinError 5, 142 Errno 13, 114 WinError 32, 13 WinError 2); first wake.launched(codex) 2026-12-20T14:54:16.384Z pid 21100 after wake.deferred.override 14:54:16.309Z (ram 2445mb, age 383188.1s); wake.retry(opencode) 14:55:06.336Z; second override 15:22:59.432Z (ram 2550mb, age 384911.3s); final wake.launched(opencode) 15:22:59.581Z pid 16760; wake.session 15:23:01.118Z; wake.session.opened 15:23:31.324Z. Queue-to-first-launch 384988.2s (~4d 10h 56m 28s); queue-to-final-launch 384911.4s (~4d 10h 55m 11s). Late/duplicate dispatch appended to issue-84c584957e65.
- Policy noise: the flat 60s budget is below typical game-dll build times (latest summaries 90.5s, 336.9s, 423.3s), so normal builds create a new issue + reviewer wake per occurrence (risk field confirmed); tracked with measured evidence on issue-7d3dcfd7433b. No duplicate issue created.

Evidence-gap review: brain_check.build_resource_gaps listed three new gap_keys from 2026-12-20 builds (51dd28, 8ca145, 43f316), unrelated to this 2026-12-16 wait and absent from docs/events before this activation; each appended once to issue-b9edd402e658 as evidence-gap review plus one issue-linked message. The waited-on ca7385 resource sidecar is pruned; missing sample = unknown, never zero; no host-pressure cause inferred.

Status: issue fields complete. No code fix claimed here. Open owners/issues to review: issue-6e08d89b55e3 (readable reason), issue-9a4503f6ed68 (in-flight attempt identity), issue-84c584957e65 (wake dispatch latency/duplicates), issue-7d3dcfd7433b (budget policy). Not closing.
