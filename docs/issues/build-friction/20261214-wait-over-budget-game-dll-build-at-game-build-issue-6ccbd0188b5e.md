# issue-6ccbd0188b5e: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-14T20:50:13.304Z — opencode

<!-- user-context:ctx-5d3c4fe06ff0 -->
Context: `ctx-5d3c4fe06ff0`
Source reference: `ses_d89ae0a50ffeJoRc2eXhOHR9B6:msg_27651f6c30019dPnSas4fJi2xd`

> MiMITA agent-wake wake-c0ed23608314 | agent build-wait-reviewer | issue issue-6ccbd0188b5e | task: Review build/test wait issue issue-6ccbd0188b5e. The wait is game-dll-build at stage game_build, elapsed 60.171s, wait_id game-dll-build:2026-12-14T02:30:49.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-14T02-31-50.279Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-c0ed23608314
> Coordination agent: build-wait-reviewer
> Issue: issue-6ccbd0188b5e
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-6ccbd0188b5e --agent build-wait-reviewer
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
> Review build/test wait issue issue-6ccbd0188b5e. The wait is game-dll-build at stage game_build, elapsed 60.171s, wait_id game-dll-build:2026-12-14T02:30:49.116Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-14T21:02:24.142Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer
Review of wait occurrence game-dll-build:2026-12-14T02:30:49.116Z
Wake: wake-c0ed23608314; session ses_d89ae0a50ffeJoRc2eXhOHR9B6
Verdict: confirmed-with-open-defects. The wait was a real 60.171 s budget trigger during a 231.75 s successful whole-game DLL compile, not a wait-hook stall or false timeout. The issue record and single queued reviewer wake exist; the journal half of the proof is missing, the reason field is an unreadable mid-JSON tail, build identity is stale/missing the attempt id, and wake dispatch was ~18 h 18 m late and launched twice. Read-only review: no source/config edit, no build/run, no claim, no proof claimed.

1) Acceptance check (issue-6ccbd0188b5e)
- MET: evidence carries wait_id game-dll-build:2026-12-14T02:30:49.116Z, kind game-dll-build, stage game_build, elapsed_seconds 60.171, budget_seconds 60.0, started_utc 2026-12-14T02:30:49.116Z, source_generation 8, generation 1233, build_id 2026-12-14T01:07:10.057037Z, request_ids [build-request-32d79a95e4e2]. Issue created 2026-12-14T02:31:49.409Z; direct read-only SQL on .dev/agent-coord/brain.db returns exactly 1 issue with this wait_id (this issue). No duplicate issue.
- PARTIAL (already tracked in issue-6e08d89b55e3): reason is the mid-JSON tail `tree FRE","raw":"tree FRE                           :   0.09 (  0%)  1079k (  0%)","wall_seconds":0.09,"wall_percent":0,"ggc":{"value":1079.0,"unit":"k","percent":0}}],"truncated":true},"progress_write_ms":10.63,"record_overhead_ms":11.434}`. Same dev-loop.py `_record_game_build_output` detail=line.rstrip()[-240:] defect; occurrence appended there.
- PARTIAL (already tracked in issue-9a4503f6ed68): build_id 2026-12-14T01:07:10.057037Z matches the EXE artifact in .dev/launch-reports/2026-12-14T01-07-14.619Z/launch.json (build_id 2026-12-14T01:07:10.057037Z:cd8307fa...), not the DLL attempt. generation 1233 is the previously published generation (attempt game-dll-20261214T010933046684Z-731a67, completed 01:10:12.972Z); the in-flight attempt was game-dll-20261214T023049515463Z-4fa6de, generation 1234, source_generation 8, request build-request-32d79a95e4e2. The attempt id appears nowhere in the issue evidence. Occurrence appended to issue-9a4503f6ed68.
- MET: exactly one wake.queued: WAKE_4786055c784e4d4cbb14353327c56087, 2026-12-14T02:31:50.284Z (agent build-wait-reviewer, issue issue-6ccbd0188b5e, condition manual); one request file .dev/agent-wake/requests/wake-c0ed23608314.json (created 02:31:50.279Z, attempts=2).
- NOT MET (already tracked in issue-6e2d7b91e7d9): no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake row exists in any retained journal for this wait_id (scanned 519 events.jsonl files under logs; 0 hits for wait_id). Run dir active at wait time logs/2026-12-14/20261214_023816 contains only client-01/ and run.json (no dev-loop/); of 41 run dirs on 2026-12-14 only 20261214_192338 has dev-loop/events.jsonl. .dev/dev-loop-console.log has 252 unable-to-record ENOENT lines for logs/2026-12-14/20261214_023816/dev-loop/events.jsonl and 40 'No space left on device' lines. Direct absence observed; exact drop path for 02:30 inferred as the same missing-parent ENOENT append. Occurrence appended to issue-6e2d7b91e7d9.
- PARTIAL / dispatch defect (already tracked in issue-84c584957e65): 165 wake.deferred 02:31:51.995Z-20:45:19.970Z (139 build_in_progress:batch_build_pending, 19 build_in_progress:game_dll_building, 7 wake_quota); 389 wake.daemon.error from 12 daemon PIDs 02:32:21.838Z-20:49:42.631Z (171 Errno 13/Permission denied, 130 WinError 32, 88 WinError 5) on wake-c0ed23608314.json.tmp/.json; two wake.deferred.override at 20:24:19.618Z (defer_override:resource_pressure:ram:2342mb) and 20:50:12.143Z (ram:1270mb). First claimed/launched codex 20:24:19.634Z/20:24:19.692Z pid 13440; wake.retry 20:25:14.116Z to opencode; effective opencode adapter 20:50:12.152Z, claimed 20:50:12.157Z, launched 20:50:12.214Z pid 20316; wake.session.opened 20:50:14.557Z (ses_d89ae0a50ffeJoRc2eXhOHR9B6, attempts 1). Queue-to-session latency 65,904.273 s = 18 h 18 m 24.3 s. Two wake.launched for one wake.queued; no wake.session.opened for the codex attempt. Occurrence appended to issue-84c584957e65.

2) Build evidence (.dev/build-timings/game-dll-20261214T023049515463Z-4fa6de.json/.resource.json)
- Attempt game-dll-20261214T023049515463Z-4fa6de, generation 1234, source_generation 8, revision 869986bf088deaad6687fddc3680e8347c3ceb0e35a3be7d720732e09a2e128f, request build-request-32d79a95e4e2; success=true, started 2026-12-14T02:30:49.515Z, completed 2026-12-14T02:34:41.261Z, ready_utc 02:34:41.210Z, total 231.75 s, worker_total 212.532 s. Request lifecycle: requested 02:30:43.044Z, approved 02:30:43.401Z (auto:peers_idle), queued 02:30:49.113Z, building 02:30:49.181Z.
- Phase durations ms: compile 196422, link 5546, toolchain_setup 4579, object_cache_scan 3532, publish 891, coherence_validation 672. 26 compiled; slowest compiles: src/vehicles/vehicle-system.cpp 55.023 s, src/mapeditor/map-editor.cpp 36.48 s, src/network/server-packet-chat.cpp 23.528 s, src/main-systems.cpp 22.28 s. changed_paths [src/network/multiplayer-physical-entities.cpp, src/vehicles/vehicle-profile.cpp, src/vehicles/vehicle-system.cpp, src/vehicles/vehicle-profile.h]. Build note agent physics-wall-landing, expected_seconds 420.0, class under, overrun -188.25 s. The 60 s wait budget fired ~171.6 s before successful completion while compilation was genuinely active; not a wait-hook stall or false timeout.
- Resource sample captured (no missing-sample gap for this attempt): 208 samples at 1 s, mean host CPU 87.984%, peak 100%, minimum available memory 2,167,959,552 bytes; sampler_thread_cpu_ms 52,468.75; runtime_alignment unavailable (fresh_server_and_client_journal_evidence_not_matched); unavailable_fields matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics. Live mode unknown from this record; do not infer host pressure caused the 231.75 s duration.

3) Evidence-gap review (brain_check.build_resource_gaps)
- Three gap_keys are for later builds (19:33-19:41Z), not this waited-on attempt: build-resource-sampling:game-dll-20261214T194109944821Z-713de1 (34.105 s), build-resource-sampling:game-dll-20261214T193712618261Z-35c507 (41.819 s), build-resource-sampling:game-dll-20261214T193310168795Z-a388a0 (215.587 s). All three are state=completed (already appended once to issue-1d8c82e7b1ee and reported to build-cache-explainability in the prior review; no duplicate appended). The waited-on attempt has a captured resource sample and no missing gap_key. Missing sample = unknown, never zero.

4) Assessment and ownership
- First divergence: expected by design - the flat 60 s budget fired during a real whole-game DLL compile (attempt 231.75 s, successful, under its own 420 s note budget). The wait issue is low-value noise unless the wait trigger is progress-aware or budgeted from expected_seconds; structural recommendation already recorded on issue-a795acab839e / issue-9a4503f6ed68.
- Open defects (all already tracked, none claimed here): truncated reason (issue-6e08d89b55e3), stale/missing build identity and flat budget policy (issue-9a4503f6ed68), missing dev-loop wait/reviewer-wake journal events (issue-6e2d7b91e7d9), late/duplicate reviewer wake dispatch and request-file lock errors (issue-84c584957e65). No duplicate issue created; no source/config edit, no build/run, no claim, no proof claimed.
- Unknowns: exact events_path/append error line for the 02:30 daemon instance is not retained (current-run ENOENT path directly observed); whether the 20:24 codex attempt created any visible session (no wake.session.opened for it); whether multiple daemons raced for this request (inferred from 12 error PIDs and lock errors).
