# issue-d97129d4cc70: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-14T19:40:32.131Z — opencode

<!-- user-context:ctx-16bb3c1ae8aa -->
Context: `ctx-16bb3c1ae8aa`
Source reference: `ses_d89edd71bffeIxaV87vJdubgF0:msg_276122a04001JbyvH7lIUlcJJC`

> MiMITA agent-wake wake-76706d8a677e | agent build-wait-reviewer | issue issue-d97129d4cc70 | task: Review build/test wait issue issue-d97129d4cc70. The wait is game-dll-build at stage game_build, elapsed 60.371s, wait_id game-dll-build:2026-12-14T01:00:30.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-14T01-01-31.817Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-76706d8a677e
> Coordination agent: build-wait-reviewer
> Issue: issue-d97129d4cc70
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-d97129d4cc70 --agent build-wait-reviewer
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
> Review build/test wait issue issue-d97129d4cc70. The wait is game-dll-build at stage game_build, elapsed 60.371s, wait_id game-dll-build:2026-12-14T01:00:30.644Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-14T19:52:31.289Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer
Review of wait occurrence game-dll-build:2026-12-14T01:00:30.644Z
Wake: wake-76706d8a677e; session ses_d89edd71bffeIxaV87vJdubgF0
Verdict: confirmed-with-open-defects. The wait was a real 69.328 s successful DLL build, not a wait-hook stall or false timeout. The issue record and single queued reviewer wake exist; the journal half of the proof is missing, the reason field is an unreadable mid-JSON tail, build identity is stale, and wake dispatch was ~18 h 39 m late and launched twice. Read-only review: no source/config edit, no build/run, no claim, no proof claimed.

1) Acceptance check (issue-d97129d4cc70)
- MET: evidence carries wait_id game-dll-build:2026-12-14T01:00:30.644Z, kind game-dll-build, stage game_build, elapsed_seconds 60.371, budget_seconds 60.0, started_utc 2026-12-14T01:00:30.644Z, source_generation 0, request_ids [build-request-9287f5c67fa3]. Issue created 2026-12-14T01:01:31.120Z; direct read-only SQL on .dev/agent-coord/brain.db returns exactly 1 issue with this wait_id (this issue). No duplicate issue.
- PARTIAL (already tracked): reason is the mid-JSON tail `:58078.0,"build_attempt_id":"game-dll-20261214T010030736739Z-31dc44","source_generation":0,"generation":1232,"revision":"b6c8e5dfd5120fe01c87a5f97dc32a346e0b7842ea29fd7198bd81ac479be30d","progress_write_ms":6.953,"record_overhead_ms":7.768}`. This is dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] copied into game_build_detail. Same defect as issue-6e08d89b55e3; occurrence appended there.
- PARTIAL (already tracked): build_id 2026-12-14T00:00:52.381540Z is the previous EXE artifact (matches logs/2026-12-14/20261214_000055/run.json artifact_id/build_id b725418e..., source_generation 16), generation is null, while the in-flight attempt was game-dll-20261214T010030736739Z-31dc44 / generation 1232. Appended to issue-9a4503f6ed68.
- MET: exactly one wake.queued (WAKE_b7584f9a2b4b406daf6e7edb0aaed5b4, 2026-12-14T01:01:31.820Z, agent build-wait-reviewer, issue issue-d97129d4cc70) and one request file .dev/agent-wake/requests/wake-76706d8a677e.json.
- NOT MET (already tracked): no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake row exists in any retained journal for this wait_id (scanned 519 events.jsonl files under logs; 0 hits for wait_id/issue). Run dir active around the wait logs/2026-12-14/20261214_000055 contains only run.json (no dev-loop dir). .dev/dev-loop-console.log shows 252 unable-to-record ENOENT lines for logs/2026-12-14/20261214_023816/dev-loop/events.jsonl; exact drop path for this 01:00 occurrence is inferred as the same missing-parent ENOENT append, not directly observed. Same defect as issue-6e2d7b91e7d9; occurrence appended there.
- PARTIAL / dispatch defect (already tracked): wake.queued 01:01:31.820Z; 180 wake.deferred 01:01:33.023Z-19:37:55.175Z (153 batch_build_pending, 22 game_dll_building, 5 wake_quota); 298 wake.daemon.error from 13 daemon PIDs 01:01:55.942Z-19:36:58.640Z (217 WinError 5, 51 WinError 32, 30 Errno 13) on wake-76706d8a677e.json.tmp/.json; two wake.deferred.override at 19:01:31.204Z (ram:2584mb) and 19:40:30.998Z (ram:2329mb). First claimed/launched codex 19:01:31.223Z/19:01:31.301Z pid 20736 (wake log shows codex_models_manager unknown variant 'max' errors); wake.retry 19:02:21.250Z/281Z to opencode; effective opencode adapter/claimed/launched 19:40:31.005Z/19:40:31.008Z/19:40:31.030Z pid 5176; wake.session.opened 19:40:33.479Z. Queue-to-session latency 67,141.7 s = 18 h 39 m 02 s. Two wake.launched for one wake.queued; no wake.session.opened for codex. Occurrence appended to issue-84c584957e65.

2) Build evidence (.dev/build-timings/game-dll-20261214T010030736739Z-31dc44.json/.resource.json)
- Attempt game-dll-20261214T010030736739Z-31dc44, generation 1232, source_generation 0, revision b6c8e5dfd5120fe01c87a5f97dc32a346e0b7842ea29fd7198bd81ac479be30d, request build-request-9287f5c67fa3; success=true, started 2026-12-14T01:00:30.736Z, completed 2026-12-14T01:01:40.063Z, total 69.328 s, worker_total 61.859 s. Phase durations ms: changed_source_preflight 26813, compile 28985, link 2203, object_cache_scan 1734, publish 625, validation 125, toolchain_setup 891. Postmortem note budget expected_seconds 420.0, class under, overrun -350.672 s.
- 7 compiled, 734 skipped; slowest compiles: src/vehicles/vehicle-system.cpp 26.557 s, src/engine/engine-tick-net.cpp 11.223 s, src/vehicles/vehicle-commands.cpp 9.294 s, src/sim/simulate-tick.cpp 9.018 s, src/engine/engine-tick-setup.cpp 8.888 s. changed_paths ["src/vehicles/vehicle-system.cpp"]; build note from physics-wall-landing header_fanout 26.
- Coordinator events: build-request-9287f5c67fa3 requested 00:57:35.864Z, approved auto:peers_idle 01:00:24.492Z, queued 01:00:28.307Z, building 01:00:30.673Z, published gen 1232 01:01:40.146Z. Issue opened 01:01:31.120Z (wait elapsed 60.371 s). The 60 s budget fired ~9 s before a normal successful publish; not a stall.
- Resource sample captured (no missing-sample gap for this attempt): 64 samples at 1 s, mean host CPU 65.203%, peak 86.6%, minimum available memory 2,610,434,048 bytes; runtime_alignment unavailable; unavailable_fields matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics. Live mode unknown from this record; do not infer host pressure caused the 69.328 s duration.

3) Evidence-gap review (brain_check.build_resource_gaps)
- Three gap_keys are for later builds (19:33-19:41Z), not this waited-on attempt: build-resource-sampling:game-dll-20261214T194109944821Z-713de1 (34.105 s), ...193712618261Z-35c507 (41.819 s), ...193310168795Z-a388a0 (215.587 s), all captured with the same unavailable reason triple. Appended once to issue-1d8c82e7b1ee (existing resource-sampling scope) and issue-linked message sent to build-cache-explainability. Missing sample = unknown, never zero.

4) Assessment and ownership
- First divergence: expected by design - trigger fires at flat 60 s budget; the underlying build succeeded in 69.328 s, so this occurrence is low-value noise unless the wait trigger is progress-aware or budgeted from expected_seconds. No false wait.
- Open defects: missing dev-loop wait/reviewer-wake journal events (issue-6e2d7b91e7d9), unreadable reason (issue-6e08d89b55e3), stale build/generation identity and flat-budget/aggregation policy (issue-9a4503f6ed68), late/duplicate reviewer wake dispatch and request-file lock errors (issue-84c584957e65). No duplicate issue; no source fix claimed here.
- Unknowns: exact events_path for the 01:00 daemon instance is not retained; whether the 19:01 codex attempt produced any visible session (no wake.session.opened for it); whether multiple daemons raced for this request (inferred from 13 error PIDs and lock errors).
