# issue-2fe4dd3ed46a: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-14T20:50:13.239Z — opencode

<!-- user-context:ctx-4dc3d4a2a38d -->
Context: `ctx-4dc3d4a2a38d`
Source reference: `ses_d89ae09f5ffeGU7bOL5dKu9Bj6:msg_27651f6c300111UHVQ4Swo1cQP`

> MiMITA agent-wake wake-723357bd6f0d | agent build-wait-reviewer | issue issue-2fe4dd3ed46a | task: Review build/test wait issue issue-2fe4dd3ed46a. The wait is game-dll-build at stage game_build, elapsed 60.536s, wait_id game-dll-build:2026-12-14T15:53:58.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-14T15-55-00.535Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-723357bd6f0d
> Coordination agent: build-wait-reviewer
> Issue: issue-2fe4dd3ed46a
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-2fe4dd3ed46a --agent build-wait-reviewer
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
> Review build/test wait issue issue-2fe4dd3ed46a. The wait is game-dll-build at stage game_build, elapsed 60.536s, wait_id game-dll-build:2026-12-14T15:53:58.956Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-14T21:01:17.368Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer
Review of wait occurrence game-dll-build:2026-12-14T15:53:58.956Z
Wake: wake-723357bd6f0d; session ses_d89ae09f5ffeGU7bOL5dKu9Bj6
Verdict: confirmed-with-open-defects. The wait was a real 60.536 s flat-budget trigger during a 97.577 s successful whole-game DLL build; it was not a wait-hook stall or false timeout. The issue record and single queued reviewer wake exist; the journal half of the proof is missing, the reason field is an unreadable mid-JSON tail, the evidence build_id is the EXE artifact id with generation null, and wake dispatch was ~4 h 55 m late (queued once, launched twice). Read-only review: no source/config edit, no build/run, no claim, no proof claimed.

1) Acceptance check (issue-2fe4dd3ed46a)
- MET: evidence carries wait_id game-dll-build:2026-12-14T15:53:58.956Z, kind game-dll-build, stage game_build, elapsed_seconds 60.536, budget_seconds 60.0, started_utc 2026-12-14T15:53:58.956Z, build_id 2026-12-14T02:38:11.339880Z, generation null, source_generation 16, request_ids [build-request-58b51684d1f7]. Issue created 2026-12-14T15:54:59.637Z (coord.issue.opened). Direct read-only SQL on .dev/agent-coord/brain.db returns exactly 1 issue with this wait_id (this issue); issue-6ccbd0188b5e is the distinct 2026-12-14T02:30:49.116Z occurrence. No duplicate issue.
- PARTIAL (already tracked in issue-6e08d89b55e3): reason is the mid-JSON tail `503.725,"build_attempt_id":"game-dll-20261214T155359359998Z-cdc223","source_generation":16,"generation":1237,"revision":"3c476a3d34637bc767d00cc536c90f6fa626f2ab1739f25a902e20a3c419cbfe","progress_write_ms":5.237,"record_overhead_ms":6.104}`. Same dev-loop.py `_record_game_build_output` detail=line.rstrip()[-240:] defect.
- PARTIAL (already tracked in issue-9a4503f6ed68 and issue-6e08d89b55e3): build_id 2026-12-14T02:38:11.339880Z is the runtime EXE artifact id (dev-loop status runtime_build_id/latest_build_id 2026-12-14T02:38:11.339880Z:fe207293...), generation is null, while the in-flight attempt was game-dll-20261214T155359359998Z-cdc223 / generation 1237. The attempt id appears only inside the truncated reason tail and build timings, not as a structured evidence field.
- MET: exactly one wake.queued (WAKE_57dc83da3c524dcba5df1e353a69b322, 2026-12-14T15:55:00.538Z, agent build-wait-reviewer, issue issue-2fe4dd3ed46a) and one request file .dev/agent-wake/requests/wake-723357bd6f0d.json (created 15:55:00.535Z, attempts 2).
- NOT MET (already tracked in issue-6e2d7b91e7d9): no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake row exists for this wait_id/issue in any retained logs/**/dev-loop/events.jsonl (only logs/2026-12-14/20261214_192338/dev-loop/events.jsonl exists and has 3 wait/reviewer-wake rows, all for other waits such as the 19:33 wait issue-8b1a91ef0e3b; the wake-723357bd6f0d name appears there only inside a later launch_result deferral list). Direct evidence for this occurrence: .dev/dev-loop-console.log line 610158 records `[DEV CONTROL] request=2026-12-14T15:53:58.687Z-2ecf7166 action=agent-build`, immediately followed by `[DEV CONTROL] unable to record journal event: [Errno 2] No such file or directory: 'C:\mimita-v9\logs\2026-12-14\20261214_023816\dev-loop\events.jsonl'`, and the daemon's events_path at that time was the deleted 20261214_023816 run dir (that run dir contains no dev-loop directory; current .dev/state.json events_path is the 20261214_192338 journal). Console log currently has 12 "unable to record journal event: [Errno 2]" and 240 "unable to record launch evidence: [Errno 2]" lines. Wait/reviewer-wake journal rows for this occurrence are absent because the append target directory was missing.
- PARTIAL / dispatch defect (already tracked in issue-84c584957e65): wake.queued 15:55:00.538Z; 69 wake.deferred 15:55:02.763Z-20:45:14.165Z (52 build_in_progress:batch_build_pending, 14 build_in_progress:game_dll_building, 3 wake_quota); 68 wake.daemon.error on wake-723357bd6f0d.json.tmp/.json between 16:31:45.013Z and 20:47:03.603Z (31 WinError 5, 20 WinError 32, 17 Errno 13). Two wake.deferred.override: 20:24:19.702Z (defer_override:resource_pressure:ram:2342mb, age 16159.2 s) -> wake.claimed 20:24:19.735Z / wake.launched 20:24:19.782Z codex pid 21488 (wake log shows codex_models_manager unknown variant `max` errors), then wake.retry 20:25:10.629Z adapter opencode; second override 20:50:12.247Z (ram:1270mb, age 17711.7 s) -> wake.adapter / wake.claimed 20:50:12.276Z / wake.launched 20:50:12.310Z opencode pid 13164; wake.session.opened 20:50:14.521Z session ses_d89ae09f5ffeGU7bOL5dKu9Bj6. Queue-to-session latency 17,713.98 s = 4 h 55 m 13.98 s. Two wake.launched for one wake.queued; no wake.session.opened for the 20:24 codex attempt.

2) Build evidence (.dev/build-timings/game-dll-20261214T155359359998Z-cdc223.json/.resource.json)
- Attempt game-dll-20261214T155359359998Z-cdc223, generation 1237, source_generation 16, revision 3c476a3d34637bc767d00cc536c90f6fa626f2ab1739f25a902e20a3c419cbfe, request build-request-58b51684d1f7, success=true, started 2026-12-14T15:53:59.360Z, completed 2026-12-14T15:55:36.937Z, total 97.577 s, worker_total 91.427 s. Phase durations ms: compile 70134.242, toolchain_setup 11361.821, link 4923.636, object_cache_scan 3355.925, publish 723.827, coherence_validation 354.249. 4 compiled, 737 skipped; slowest compiles src/vehicles/vehicle-system.cpp 54.533 s, src/gamemode/arena-ball.cpp 20.099 s, src/vehicles/rocketsim-backend.cpp 4.803 s (queue_wait 54.538 s), module-identity-provider.cpp 0.423 s. changed_paths ['src/vehicles/vehicle-system.cpp', 'src/rl_physics/rl_physics_core.h']; build note agent rl-physics-gate1 expected_seconds 120.0, header_fanout_note_estimate 25, worker_measured header fanout 2 for rl_physics_core.h. Postmortem budget class under, overrun -22.423 s vs the 120 s expected budget.
- Coordinator request lifecycle: requested 15:53:52.097Z, approved auto:no_peers 15:53:52.478Z, queued 15:53:58.953Z, building 15:53:59.031Z, attempt started 15:53:59.360Z, published/terminal 15:55:36.917Z. Wait elapsed 60.536 s fired at ~15:54:59.49Z while compile phase was active (compile ended 15:55:30.015Z), ~36.9 s before publish. Flat 60 s trigger fired despite an approved expected_seconds of 120 s and a build that finished under that expected budget; not a stall.
- Resource sample captured for the waited-on attempt (no missing-sample gap for it): 97 samples at 1 s, mean host CPU 83.859%, peak 99.487%, minimum available memory 1,382,109,184 bytes (1318.1 MB); runtime_alignment unavailable (fresh server/client journal evidence not matched, same_run_server_client=false), unavailable_fields matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics; postmortem suggestion notes peak host CPU 99.5% and 54.5 s max queue wait for rocketsim-backend. Live mode unknown from this record; do not infer host pressure caused the 97.577 s duration.

3) Evidence-gap review (brain_check.build_resource_gaps)
- Three gap_keys are unchanged from prior reviews and belong to later builds (19:33-19:41Z), not this waited-on attempt: build-resource-sampling:game-dll-20261214T194109944821Z-713de1 (34.105 s), ...193712618261Z-35c507 (41.819 s), ...193310168795Z-a388a0 (215.587 s), all captured with the same unavailable reason triple. Already appended once to issue-1d8c82e7b1ee; not duplicated here. The waited-on attempt itself has a captured resource sample. Missing sample = unknown, never zero.

4) Assessment and ownership
- First divergence: flat 60 s wait budget fired during a normal successful 97.577 s whole-game DLL build whose approved note expected 120 s. No false wait / no wait-hook stall. Recommendation unchanged (issue-9a4503f6ed68): derive budget from approved expected_seconds or compile-progress stall and roll repeated same-kind/stage waits into one issue + occurrence.
- Open defects (all already tracked, none claimed here): missing dev-loop wait/reviewer-wake journal events (issue-6e2d7b91e7d9), truncated mid-JSON reason + stale/missing attempt identity (issue-6e08d89b55e3, issue-9a4503f6ed68), late/duplicate reviewer wake dispatch and request-file lock errors (issue-84c584957e65).
- Unknowns: exact events_path/error line for the wait-trigger daemon append at ~15:54:59Z is inferred from the directly observed 15:53:58.687Z request-line ENOENT append to the same missing 20261214_023816 journal; whether the 20:24 codex attempt created any visible session (no wake.session.opened); whether multiple daemons raced for this request (lock errors observed, races inferred from existing issue evidence).
