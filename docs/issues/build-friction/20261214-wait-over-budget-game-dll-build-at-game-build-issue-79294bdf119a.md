# issue-79294bdf119a: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-14T19:40:32.225Z — opencode

<!-- user-context:ctx-0c2fb04878c2 -->
Context: `ctx-0c2fb04878c2`
Source reference: `ses_d89edd741ffe5w0eKDG5la15Ze:msg_276122a3a001ygUhC3SskgQYhp`

> MiMITA agent-wake wake-c15e9bd85887 | agent build-wait-reviewer | issue issue-79294bdf119a | task: Review build/test wait issue issue-79294bdf119a. The wait is game-dll-build at stage game_build, elapsed 60.634s, wait_id game-dll-build:2026-12-14T00:56:26.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-14T00-57-27.618Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-c15e9bd85887
> Coordination agent: build-wait-reviewer
> Issue: issue-79294bdf119a
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-79294bdf119a --agent build-wait-reviewer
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
> Review build/test wait issue issue-79294bdf119a. The wait is game-dll-build at stage game_build, elapsed 60.634s, wait_id game-dll-build:2026-12-14T00:56:26.293Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-14T19:50:53.229Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer
Review of wait occurrence game-dll-build:2026-12-14T00:56:26.293Z
Wake: wake-c15e9bd85887; session ses_d89edd741ffe5w0eKDG5la15Ze
Verdict: confirmed-with-open-defects. The wait was a real 60.634 s budget trigger during a 211.245 s whole-game DLL compile that later failed on its own compile error; it was not a wait-hook stall or false timeout. The issue record and single queued reviewer wake exist; the journal half of the proof is missing, the reason field is an unreadable mid-JSON tail, the evidence build_id is the EXE artifact id (attempt id absent from evidence), and wake dispatch was ~18 h 43 m late (queued once, launched twice). Read-only review: no source/config edit, no build/run, no claim, no proof claimed.

1) Acceptance check (issue-79294bdf119a)
- MET: evidence carries wait_id game-dll-build:2026-12-14T00:56:26.293Z, kind game-dll-build, stage game_build, elapsed_seconds 60.634, budget_seconds 60.0, started_utc 2026-12-14T00:56:26.293Z, build_id 2026-12-14T00:00:52.381540Z, generation 1230, source_generation 17, request_ids [build-request-5a2e3f78898a].
- PARTIAL (already tracked in issue-6e08d89b55e3): reason is the mid-JSON tail `A rewrite","raw":"tree SSA rewrite                   :   0.08 (  0%)  4803k (  1%)","wall_seconds":0.08,"wall_percent":0,"ggc":{"value":4803.0,"unit":"k","percent":1}}],"truncated":true},"progress_write_ms":6.618,"record_overhead_ms":7.243}`. Same dev-loop.py `_record_game_build_output` detail=line.rstrip()[-240:] defect. Identity is partly stale: build_id 2026-12-14T00:00:52.381540Z is the runtime EXE artifact id, not the DLL build attempt id, and the attempt id game-dll-20261214T005627153951Z-91fec8 does not appear anywhere in the issue evidence (only recoverable from .dev/build-timings by matching request_ids). generation 1230 matches the failed attempt's generation, source_generation 17 matches.
- MET: exactly one wake queued for this wait occurrence: wake.queued 2026-12-14T00:57:27.620Z (wake-c15e9bd85887, agent build-wait-reviewer, issue issue-79294bdf119a); one request file, but request attempts=2. No duplicate issue: only one build-friction issue exists for this wait_id (issue-a795acab839e lists it only as a recurrence entry).
- NOT MET (already tracked in issue-6e2d7b91e7d9): no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake event exists in any retained journal for this wait_id. The run dir active at wait time logs/2026-12-14/20261214_002336 contains only run.json (no dev-loop directory); of 41 retained 2026-12-14 run dirs only 20261214_192338 has a dev-loop/events.jsonl (139,165 bytes; current .dev/state.json events_path). .dev/dev-loop-console.log has 240 `[DEV RUNTIME] unable to record launch evidence: [Errno 2] No such file or directory: ...20261214_023816\dev-loop\events.jsonl` lines and 1 `[Errno 28] No space left on device`. Absence observed directly; exact drop path for 00:56:26 is inferred as the same missing-directory ENOENT.
- PARTIAL / dispatch defect (already tracked in issue-84c584957e65): 175 wake.deferred between 2026-12-14T00:57:28.472Z and 19:37:55.160Z: 147 build_in_progress:batch_build_pending, 23 build_in_progress:game_dll_building, 5 wake_quota. Two wake.deferred.override: 19:01:31.130Z (defer_override:resource_pressure:ram:2584mb) -> wake.claimed 19:01:31.145Z / wake.launched 19:01:31.200Z codex pid 29840; wake.retry 19:02:25.141Z and 19:02:25.154Z (adapter opencode); 19:40:30.910Z (defer_override:resource_pressure:ram:2329mb) -> wake.claimed 19:40:30.932Z / wake.launched 19:40:30.972Z opencode pid 16872; wake.session.opened 19:40:33.488Z (ses_d89edd741ffe5w0eKDG5la15Ze). Queue-to-session latency 67,385.868 s = 18 h 43 m 05.9 s. 497 wake.daemon.error lines reference this wake's request file: 176 WinError 5, 169 WinError 32, 152 Errno 13. Two wake.launched for one wake.queued; no wake.session.opened for the 19:01:31 codex attempt.

2) Build evidence (.dev/build-timings/game-dll-20261214T005627153951Z-91fec8.json/.resource.json)
- Attempt game-dll-20261214T005627153951Z-91fec8, generation 1230, source_generation 17, revision 17e477276cdaa964e3324f985e5f0a7a653ef5d2385583a11aa761cae37b718d, request build-request-5a2e3f78898a. Request lifecycle: requested 00:56:20.887Z, approved 00:56:21.221Z (auto:peers_idle), queued 00:56:26.289Z, building 00:56:26.376Z. Attempt started 00:56:27.154Z, completed 00:59:58.398Z, total 211.245 s, success=false, failed_phase=compile, worker_error "compile failed: 1 file(s) in 194.207s" (src/vehicles/vehicle-system.cpp:3671 lambda call error). Changed paths: src/engine/engine-tick-camera.cpp, src/vehicles/vehicle-profile.cpp, src/vehicles/vehicle-system.cpp, src/vehicles/vehicle-profile.h. Build note agent animation-smoothness-impl, budget 150.0 s class over by 61.245 s. Phase durations: compile 194.249 s, toolchain_setup 5.598 s, object_cache_scan 2.786 s; worker compiled 20 TUs, compile_max 29.365 s. The 60 s wait budget fired ~150.6 s before the attempt ended, while compilation was genuinely active; the failure was a source compile error, separate from the wait.
- Resource sample captured for the waited-on attempt (no missing-sample gap for it): 209 samples at 1 s, mean host CPU 78.996%, peak 100%, min available memory 2,304,745,472 bytes (2.305 GB); runtime_alignment unavailable (fresh server/client journal not matched); unavailable fields matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics. Live mode unknown from this record; do not infer host pressure caused the 211.245 s or the failure.

3) Evidence-gap review (brain_check.build_resource_gaps)
- Three gap_keys are for later builds (19:33-19:41Z), not this waited-on 00:56:27 attempt: build-resource-sampling:game-dll-20261214T193310168795Z-a388a0 (215.587 s, failed, 211 samples), build-resource-sampling:game-dll-20261214T193712618261Z-35c507 (41.819 s, 42 samples), build-resource-sampling:game-dll-20261214T194109944821Z-713de1 (34.105 s, 35 samples). All three are captured with the same unavailable reason triple: "unavailable: matched_prebuild_resource_baseline; unavailable: host_commit_charge_and_limit; unavailable: journal_aligned_live_mode_workload_and_frame_tick_metrics". Appended once to issue-1d8c82e7b1ee (existing resource-sampling scope) and sent an issue-linked message to build-cache-explainability. Missing sample = unknown, never zero.

4) Assessment and ownership
- First divergence: expected by design - the 60 s budget trigger fired while a real whole-game DLL compile was running (attempt lasted 211.245 s and failed compile); no false wait hook. The wait issue is low-value noise unless the budget is compile-progress-aware, which is the structural budget-mismatch recommendation already recorded on issue-a795acab839e.
- Open defects (all already tracked, none claimed here): corrupt truncated reason + stale/missing attempt identity (issue-6e08d89b55e3), missing dev-loop wait/reviewer-wake journal events (issue-6e2d7b91e7d9), late/duplicate reviewer wake dispatch and request-file lock errors (issue-84c584957e65).
- Unknowns: exact events_path/append error line for the 00:56:26 daemon instance is not retained (current-run ENOENT path directly observed); whether the 19:01:31 codex attempt created any visible session (no wake.session.opened for it); whether multiple daemons raced for this request (inferred from lock errors and existing issue evidence).
