# issue-bdaf4fd7f73b: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-15T05:23:13.361Z — opencode

<!-- user-context:ctx-462148d5d05b -->
Context: `ctx-462148d5d05b`
Source reference: `ses_d87d85f6bffeqH8mN1P67xUS1F:msg_27827a0be001NkglBjO13fdCEB`

> MiMITA agent-wake wake-4465a50beae1 | agent build-wait-reviewer | issue issue-bdaf4fd7f73b | task: Review build/test wait issue issue-bdaf4fd7f73b. The wait is game-dll-build at stage game_build, elapsed 60.072s, wait_id game-dll-build:2026-12-14T21:43:27.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-14T21-44-29.127Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-4465a50beae1
> Coordination agent: build-wait-reviewer
> Issue: issue-bdaf4fd7f73b
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-bdaf4fd7f73b --agent build-wait-reviewer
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
> Review build/test wait issue issue-bdaf4fd7f73b. The wait is game-dll-build at stage game_build, elapsed 60.072s, wait_id game-dll-build:2026-12-14T21:43:27.246Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-15T05:38:51.791Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer
Wake: wake-4465a50beae1; session ses_d87d85f6bffeqH8mN1P67xUS1F
Review of wait occurrence game-dll-build:2026-12-14T21:43:27.246Z
Verdict: confirmed-with-open-defects. The wait was a real 60.072 s budget trigger during a 367.351 s successful whole-game DLL build (generation 1247 published), not a stalled builder or false timeout; the build overran its own approved note expected_seconds 90.0 by 277.351 s. The issue record and single queued reviewer wake exist. Open defects: raw-truncated reason and stale/incomplete build identity in evidence, missing dev-loop wait journal events, and reviewer dispatch ~7 h 39 m late with two launches, four duplicate retry records, and request-file lock errors. Read-only review: no source/config edit, no build, no test run, no claim, no behavior proof claimed.

1) Acceptance check (issue-bdaf4fd7f73b)
- MET: wait_id game-dll-build:2026-12-14T21:43:27.246Z; kind game-dll-build; stage game_build; elapsed_seconds 60.072 vs budget_seconds 60.0; started_utc 2026-12-14T21:43:27.246Z; request_ids [build-request-db236ae7ec8b]; paths devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py. Readiness ready=true score=10 missing=[]; reproduction/expected_behavior/acceptance/paths/proof_expectation all present. Issue opened 2026-12-14T21:44:27.707Z (coord.issue.opened), ~1.4 s after the 60 s budget crossed.
- MET: exactly one reviewer wake is queued for this wait occurrence: wake-4465a50beae1, wake.queued 2026-12-14T21:44:29.131Z (WAKE_5c5752d976b44365a787fec4a1ec86fc, agent build-wait-reviewer, issue issue-bdaf4fd7f73b, condition manual); one request file .dev/agent-wake/requests/wake-4465a50beae1.json (created 21:44:29.127Z, attempts=2). Read-only SQL on .dev/agent-coord/brain.db returns exactly 1 issue whose evidence.wait_id matches this wait_id (issue-bdaf4fd7f73b); no duplicate issue.
- PARTIAL: build/run identity in evidence is stale/incomplete. evidence.build_id 2026-12-14T02:38:11.339880Z is the runtime EXE artifact id (logs/2026-12-14/20261214_192338/run.json build_id/artifact_id 2026-12-14T02:38:11.339880Z:fe207293...), not the DLL attempt. evidence.generation is 1246, the previously published generation, while the in-flight attempt was game-dll-20261214T214327447634Z-a7ae80 publishing generation 1247; source_generation 13 matches the attempt. The actual build_attempt_id appears only inside the truncated reason tail. Cause: dev-loop.py check_wait_budget reads self.game_build_generation (set only after completion at line 3506) and self.latest_build (EXE artifact id) at lines 4161-4162.
- DEFECT (already tracked in issue-6e08d89b55e3): evidence.reason is an unreadable mid-JSON tail: `661.808,"build_attempt_id":"game-dll-20261214T214327447634Z-a7ae80","source_generation":13,"generation":1247,"revision":"a2170851132b18d7a3cf9bd92bf0ce70c5b3f3008f9aca9bf33d7b1e9aacc98f","progress_write_ms":4.608,"record_overhead_ms":5.251}`. Verified byte-equal to the last 240 chars of .dev/build-timings/game-dll-20261214T214327447634Z-a7ae80.jsonl line 887 (translation_unit.completed for build/game/generation-1247/module-identity-provider.cpp, wall_time 21:43:43.117Z, elapsed_ms 15661.808). Same dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] defect read at check_wait_budget line 4157.
- MISSING (already tracked in issue-6e2d7b91e7d9): no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists for this wait_id in any retained journal. Scanned all 22 events.jsonl files under logs/: 0 hits for the wait_id or issue id. logs/2026-12-14 contains only run dir 20261214_192338 (server runtime run.json + server-01/, no dev-loop/ directory). Retained dev-loop journals are 7 files, all later runs under logs/2026-12-15 starting 20261215_034100. .dev/dev-loop-console.log has 357 `[DEV RUNTIME] unable to record launch evidence: [Errno 2] No such file or directory: '...\logs\2026-12-14\20261214_192338\dev-loop\events.jsonl'` lines, and lines 701157-701158 show the active daemon handling request 2026-12-14T21:43:27.020Z-c470c31d action=agent-build and publishing generation 1247. record_runtime_event catches OSError and only prints (dev-loop.py:2510-2515), so the wait/reviewer-wake events were dropped; exact drop path inferred from the missing parent directory, not directly captured. The journal half of proof_expectation is absent.
- PARTIAL: wake dispatch was 27,522.8 s (~7 h 38 m 42.8 s) late and launched twice (codex, then opencode); queue-once held, but launch-once and prompt dispatch did not.

2) Waited-on build facts (.dev/build-timings/game-dll-20261214T214327447634Z-a7ae80.json/.jsonl/.resource.json)
- Attempt game-dll-20261214T214327447634Z-a7ae80: generation 1247, source_generation 13, revision a2170851132b18d7a3cf9bd92bf0ce70c5b3f3008f9aca9bf33d7b1e9aacc98f, request build-request-db236ae7ec8b, success=true. started 2026-12-14T21:43:27.447Z, ready_utc 21:49:34.779Z, completed_utc 21:49:34.799Z, total_seconds 367.351, worker_total_seconds 358.581. Published build/game/generation-1247/game-g1247.dll (console line 701158). changed_paths [src/main-systems.cpp, src/rl_lab/rl_lab.cpp, src/rl_lab/rl_lab_selftest.cpp, src/terminal/rl-lab-commands.cpp]. Request lifecycle: requested 21:43:21.939Z, approved auto:no_peers 21:43:22.272Z, queued 21:43:27.244Z, building 21:43:27.292Z, terminal published 21:49:34.779Z. Note Chronos 64c294a541fc expected_seconds 90.0, postmortem budget class over-2x, overrun_seconds 277.351; why present (why_missing=false).
- At the 60.072 s trigger (~21:44:27.318Z) the build was ~307.5 s before publish and still compiling the 4 changed TUs. Measured phases: compile 339.106 s (worker compile 306.047 s; 5 TUs compiled, 739 skipped; slowest main-systems.cpp 97.472 s, rl_lab.cpp 91.368 s, rl-lab-commands.cpp 66.332 s, rl_lab_selftest.cpp 49.415 s, module-identity-provider.cpp 0.658 s; max per-TU queue wait 255.3 s at jobs=1), link 9.437 s (lld 9.271 s), object_cache_scan 1.855 s, publish 1.783 s, toolchain_setup 4.334 s, coherence_validation 1.603 s, identity_and_cache 0.027 s, vendor_compile 0.007 s. Postmortem suggestions: compile dominates (306.0 s), resource pressure peak CPU 100% / minimum free memory 675 MB, max per-TU queue wait 255.3 s with starved/contended worker pool.
- Resource sidecar captured (no missing-sample gap for this attempt): 349 samples at 1 s; mean host CPU 97.96%, peak 100%; minimum available memory 707,571,712 B (674.8 MB). Unavailable fields: matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics; runtime_alignment unavailable (fresh_server_and_client_journal_evidence_not_matched, same_run_server_client=false). Live mode unknown from this record; association only, do not infer host pressure caused the 367.351 s duration.

3) Wake dispatch facts (.dev/agent-wake/events.jsonl, .dev/agent-wake/requests/wake-4465a50beae1.json)
- wake.queued 2026-12-14T21:44:29.131Z (one). 150 wake.deferred from 2026-12-14T21:44:32.111Z to 2026-12-15T05:19:22.985Z: 84 build_in_progress:batch_build_pending, 61 build_in_progress:game_dll_building, 5 wake_quota.
- 504 wake.daemon.error events on wake-4465a50beae1.json.tmp/.json between 2026-12-14T21:49:34.995Z and 2026-12-15T05:23:18.378Z from 6 daemon PIDs (2440:161, 772:131, 29412:123, 26100:43, 5052:30, 18392:16): WinError 32 in use 181, Errno 13 permission denied 180, WinError 5 access denied 139, WinError 2 not found 4.
- wake.deferred.override 2026-12-15T05:08:29.842Z (defer_override:resource_pressure:ram:1794mb, age 26640.7 s) -> codex claimed 05:08:29.875Z / launched 05:08:29.968Z pid 29560 -> four duplicate wake.retry records at 05:09:20.442/459/465/651Z switched to opencode after ~50.6 s.
- wake.deferred.override 2026-12-15T05:23:11.873Z (defer_override:resource_pressure:ram:1426mb, age 27522.7 s) -> wake.adapter opencode 05:23:11.903Z, claimed 05:23:11.908Z, launched 05:23:11.940Z pid 5396; wake.session records 05:23:16.972Z and 05:23:18.384/482/592/820Z for session ses_d87d85f6bffeqH8mN1P67xUS1F; request session_matched_utc 05:23:18.808Z, status launched, attempts=2.
- Queue-to-final-launch 27,522.81 s (~7 h 38 m 42.8 s); wait-start-to-final-launch 27,584.69 s (~7 h 39 m 44.7 s). Two wake.launched events for one wait_id (exactly-once queue held; exactly-one-launch failed). Waited-on build succeeded at 367.351 s, so this is dispatch deferral/latency, not a stalled build.

4) Evidence-gap review (brain_check.build_resource_gaps)
- Three gap_keys in this activation belong to later builds, not this waited-on attempt: build-resource-sampling:game-dll-20261215T034420465447Z-0b048e (94.925 s), build-resource-sampling:game-dll-20261215T033201497754Z-13d233 (349.898 s), build-resource-sampling:game-dll-20261215T032406367221Z-471ebb (401.006 s); all state=completed with the same unavailable reason set. Already appended to issue-136d4553ff92 and the sibling occurrence docs (e.g. issue-cce2ca3a6055) and messaged to daily-review-20261214 (msg-530cac96a8af); checked and not duplicated here. The waited-on attempt itself has a captured resource sidecar (sample_count 349), so no missing gap_key. Missing sample is unknown, never zero.

5) Recurrences appended (no duplicate wait issue created)
- issue-84c584957e65: late/duplicate over-budget reviewer wake dispatch, duplicate retry records, and request-file lock errors.
- issue-6e08d89b55e3: raw-truncated wait-issue reason field.
- issue-6e2d7b91e7d9: missing dev-loop wait journal events.
- issue-9a4503f6ed68: stale/missing build attempt identity and flat 60 s wait budget policy evidence.

6) Assessment and ownership
- First divergence: flat 60 s wait budget fired during a real 367.351 s successful build that also overran its own approved 90 s note budget by 277.351 s; not a wait-hook stall. Dominant measured cost was compile (306.047 s worker compile across 4 changed TUs with max per-TU queue wait 255.3 s at jobs=1), not environment-only setup. Recommendation unchanged (issue-9a4503f6ed68): record structured attempt id/phase/generation in the wait record and make the wait budget progress-aware or derived from expected_seconds; roll repeated same-kind/stage waits into one issue with occurrences if desired.
- Open defects (all already tracked, none claimed here): missing dev-loop wait/reviewer-wake journal events (issue-6e2d7b91e7d9); truncated mid-JSON reason and stale/missing attempt identity (issue-6e08d89b55e3, issue-9a4503f6ed68); late/duplicate reviewer wake dispatch and request-file lock errors (issue-84c584957e65).
- Unknowns: exact events_path/append error line for the wait-trigger daemon at ~21:44:27Z is not retained (357 ENOENT console lines for the same missing run dev-loop path and absent journal; exact drop inferred); whether multiple daemons raced for this request (6 error PIDs and lock errors observed; races inferred from existing issue evidence); whether the 05:08 codex attempt created any visible session (no wake.session record for it). No source fix claimed by this review; no code file touched; no build or test run started.
