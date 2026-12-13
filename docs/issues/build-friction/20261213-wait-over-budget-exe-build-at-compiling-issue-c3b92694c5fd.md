# issue-c3b92694c5fd: Wait over budget: exe-build at compiling

## Human report (verbatim, immutable)

> exe-build wait at compiling exceeded the wait budget


## User context

### 2026-12-13T21:36:34.455Z — opencode

<!-- user-context:ctx-d8887db21bae -->
Context: `ctx-d8887db21bae`
Source reference: `ses_d8ea9f6bcffeoj30V9xbSqbPeW:msg_2715609e8001dEu3i8G0JtyLEB`

> MiMITA agent-wake wake-b0838e34957b | agent build-wait-reviewer | issue issue-c3b92694c5fd | task: Review build/test wait issue issue-c3b92694c5fd. The wait is exe-build at stage compiling, elapsed 60.307s, wait_id exe-build:0:2026-12-13T19:50:06.952Z. Do... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-13T19-51-08.172Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-b0838e34957b
> Coordination agent: build-wait-reviewer
> Issue: issue-c3b92694c5fd
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-c3b92694c5fd --agent build-wait-reviewer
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
> Review build/test wait issue issue-c3b92694c5fd. The wait is exe-build at stage compiling, elapsed 60.307s, wait_id exe-build:0:2026-12-13T19:50:06.952Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (provisional_pass_needs_followup)

### 2026-12-13T21:48:19.248Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake-b0838e34957b), 2026-12-13T21:5xZ. Verdict: provisional pass on record completeness; follow-up required on budget calibration, journal retention, and wake timeliness. No source edited; no file claimed.

ACCEPTANCE CHECK (all present)
- wait_id exe-build:0:2026-12-13T19:50:06.952Z
- kind=exe-build, stage=compiling, budget_seconds=60.0, elapsed_seconds=60.307
- reason "compiling 0/0 [CXX] src\network\server.cpp"
- build_id 2026-12-13T18:49:22.592833Z (last published EXE artifact), generation 0, source_generation 0
- request_ids ["2026-12-13T19:50:06.385Z-4cc5435e:mode3:cold"]
- evidence JSON present on the issue
- reviewer wake queued exactly once for this issue: wake-b0838e34957b at 2026-12-13T19:51:08.177Z (.dev/agent-wake/events.jsonl:8884). The "one wake queued" acceptance is met; delivery is not (gap 3).

BUILD HEALTH AT THE 60s TRIGGER (direct observation)
- Exact attempt: exe-build-20261213T145006-fd707ea9, started 2026-12-13T19:50:06.966Z (0.014s after the wait clock) and completed 19:51:26.352Z = 79.386s.
- .dev/build-timings/exe-build-20261213T145006-fd707ea9.resource.json: 80 samples at 1.0s, mean_host_cpu_percent 90.775, peak_host_cpu_percent 100.0, minimum_available_memory_bytes 3011104768, errors [].
- Sample 19:51:07.883Z (60.9s in): phase=compiling, build elapsed 59.377s, host CPU 87.56%. Last sample 19:51:26.350Z: phase=compiling, elapsed 74.417s, CPU 100%. The build was compiling and CPU-bound for the whole window: a true "over 60s", not a stall.
- The daemon pid 26736 had been restarted by the watcher at 19:49:42.380Z after a source-hash change (.dev/dev-loop-watch-16320.log), so this was a post-restart rebuild, slower than an incremental one.
- Flat budget source: dev-loop.py:119-120 WAIT_ISSUE_SECONDS = max(10, MIMITA_WAIT_ISSUE_SECONDS or 60), applied to exe-build (4115), exe-build-queue (4134) and game-dll-build (4152) with no per-kind or progress-aware rule.

GAPS (unknown, never zero)
1. Build outcome not retained. No EXE published near 19:51:26Z: today's .dev/builds are only 2026-12-13T18-49-22.592833Z, 20-29-19.908097Z, 20-54-26.373706Z, 21-36-32.375431Z. The attempt keeps only its resource summary; its publish/failure reason is unknown. The next candidate attempt game-dll-20261213T195126743985Z-1e3dab (19:51:26.744Z) failed in 1.238s with "codegen check failed: packet_registry_codegen.py" and is a different event.
2. Expected wait journal events missing. rg over logs/2026-12-13/**/dev-loop/events.jsonl and .dev found no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake row for this wait_id; it appears only in this issue, .dev/agent-wake/requests/wake-b0838e34957b.json and .dev/agent-wake/events.jsonl. The first run journal of restart-daemon pid 26736 is logs/2026-12-13/20261213_195139 (first row 19:51:39.083Z, after the wait), and .dev/state.json currently has events_path=null; dev-loop.py:2494-2496 returns without writing when no journal path exists. Absence is observed; that exact drop path is inferred. Same class as issue-6e2d7b91e7d9.
3. Wake delivered 1h45m25s late. queued 19:51:08.177Z; wake.launched codex 21:29:41.129Z pid 2276; wake.launched opencode 21:36:33.356Z pid 21896; queue->final launch 6325.2s. From 19:51:09.383Z to 21:14:41.555Z admission deferred it with wait_reason build_in_progress:{batch_build_active|game_dll_building|batch_build_pending} (.dev/agent-wake/events.jsonl 8885, 8888, 8894, 8904, 8916, 8926, 8934, 8942, 8947, 8952, 8957, 8972, 8978, 8990, 8997, 9004, 9011, 9019, 9037, 9042, 9096, 9112, 9128, 9133, 9197). agent-wake.py:192-193 defers any wake while a build is active/pending with overridable=False, so max_defer_seconds (agent-wake.py:44, 1800s) never releases it: the wait reviewer is starved by the build train it reviews. Two wake.launched for one wait also reproduces issue-84c584957e65.
4. Concurrent wake daemons contend on the request file. .dev/agent-wake/events.jsonl has wake.daemon.error WinError 32 / [WinError 5] on .dev/agent-wake/requests/wake-b0838e34957b.json.tmp at 20:50:15.112Z, 20:53:13.239Z, 20:53:18.765Z, 20:54:08.195Z, 20:55:14.529Z, 21:04:15.079Z, 21:10:10.497Z, 21:11:12.556Z, 21:13:00.451Z, 21:14:36.000Z, 21:16:08.092Z, 21:16:25.288Z, 21:19:30.994Z with pids 5252/23884/31724. At review time two agent-wake daemons are alive (31724 started 19:24:39Z, 25344 started 21:39:29Z). No singleton guard is evident. Not clearly owned by an existing issue; no duplicate issue opened now.

RELATED OWNERS (existing issues; no duplicate created)
- issue-9a4503f6ed68: flat 60s budget and one-issue-per-wait minting (20+ open "exe-build at compiling" issues; same-day sibling issue-d239bf4a4b6b at 18:41:50Z, 60.652s, reason "compiling 0/0 [CXX] src\hot-reload\module-host.cpp").
- issue-7d3dcfd7433b: wait identity. build_id is the previous published artifact while the in-flight attempt is fd707ea9; request_ids are populated here (unlike the 2026-12-03 launch-triggered case with empty request_ids).
- issue-6e2d7b91e7d9: journal drop (gap 2).
- issue-84c584957e65: late and duplicate wake (gap 3).

NEXT CHECKS (smallest useful; owner decides)
a) Calibrate the exe-build budget from measured attempt duration, or alert on absence of progress (heartbeat) instead of raw elapsed. Today's published EXE attempts took 20-33s; this attempt took 79.386s. Target: no new "exe-build at compiling" issue while the build emits progress within the last N seconds, and exactly one issue for a real no-progress stall.
b) Do not starve an over-budget wait-review wake behind build_in_progress: admit it at reduced resource or cap build_in_progress by max_defer_seconds. Measure queue->launch for the next 5 wait occurrences (target p95 <= 300s, one wake.launched per wait_id).
c) Repair journal parent/events_path after a daemon restart so wait.over_budget and reviewer-wake rows are retained; verify on the next wait.
d) Coalesce new waits by (kind, stage) into one occurrence log.

Confidence: high on the recorded evidence and on build-health/timeliness numbers; medium on the journal-loss mechanism (absence observed, mechanism inferred); unknown on the EXE attempt's terminal outcome.
