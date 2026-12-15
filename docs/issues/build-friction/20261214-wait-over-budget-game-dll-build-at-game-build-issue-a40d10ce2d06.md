# issue-a40d10ce2d06: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-15T07:47:30.307Z — opencode

<!-- user-context:ctx-d708ab97571b -->
Context: `ctx-d708ab97571b`
Source reference: `ses_d875445daffeNmBH6Cf0DWzh22:msg_278abba380016sDIAw0LPvcQ7k`

> MiMITA agent-wake wake-eab6d5662a4c | agent build-wait-reviewer | issue issue-a40d10ce2d06 | task: Review build/test wait issue issue-a40d10ce2d06. The wait is game-dll-build at stage game_build, elapsed 60.263s, wait_id game-dll-build:2026-12-14T22:47:57.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-14T22-48-58.005Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-eab6d5662a4c
> Coordination agent: build-wait-reviewer
> Issue: issue-a40d10ce2d06
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-a40d10ce2d06 --agent build-wait-reviewer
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
> Review build/test wait issue issue-a40d10ce2d06. The wait is game-dll-build at stage game_build, elapsed 60.263s, wait_id game-dll-build:2026-12-14T22:47:57.026Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-15T08:02:53.399Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Wake: wake-eab6d5662a4c; session ses_d875445daffeNmBH6Cf0DWzh22. Read-only review of wait occurrence game-dll-build:2026-12-14T22:47:57.026Z. Verdict: confirmed-with-open-defects. The wait was a real 60.263 s budget trigger during a 139.887 s whole-game DLL build attempt that failed compile at 104.077 s (not a stalled builder); the issue record and the single queued reviewer wake exist, but reviewer dispatch was ~8 h 58 m 31 s late with two wake.launched events and 441 daemon request-file errors. No source/config edit, no build, no test run, no claim, no behavior proof claimed.

1) Acceptance check (issue-a40d10ce2d06)
- MET: wait_id game-dll-build:2026-12-14T22:47:57.026Z; kind game-dll-build; stage game_build; elapsed_seconds 60.263 vs budget_seconds 60.0; started_utc 2026-12-14T22:47:57.026Z; source_generation 88; generation 1252; request_ids [build-request-b584261403a0]; paths devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py. Issue readiness ready=true score=10 missing=[]; reproduction/expected_behavior/acceptance/paths/proof_expectation are present.
- MET: exactly one build-friction issue exists for this wait_id (1 match among 502 open 'Wait over budget: game-dll-build at game_build' issues; no duplicate for this wait_id). The next wait occurrence 22:51:07.287Z has its own issue-3015611ee20d (different wait_id, request build-request-f0a4cca7d9ec), not a duplicate of this occurrence; per-attempt issue noise tracked on issue-9a4503f6ed68.
- MET: exactly one reviewer wake was queued for this wait occurrence: wake-eab6d5662a4c, wake.queued 2026-12-14T22:48:58.009Z, one request file .dev/agent-wake/requests/wake-eab6d5662a4c.json, attempts=2, defer_seconds=32257.
- PARTIAL: evidence.build_id 2026-12-14T02:38:11.339880Z matches the runtime EXE artifact_id/build_id in logs/2026-12-14/20261214_192338/run.json, not the DLL attempt. The attempt id game-dll-20261214T224757326619Z-a58d12 appears only in .dev/build-timings; there is no structured build_attempt_id field and no run_id (build wait). generation 1252 is the last published generation; the failed attempt also reports generation 1252.
- DEFECT: evidence.reason is an unreadable 240-char mid-JSON tail, byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261214T224757326619Z-a58d12.jsonl line 897 (translation_unit.completed, path src/vehicles/rocketsim-backend.cpp, progress_write_ms/record_overhead_ms tail).
- MISSING: no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake event for this wait_id exists in any retained events.jsonl (scanned logs/: 0 hits; logs/2026-12-14 contains only run dir 20261214_192338 with run.json and server-01/, no dev-loop/ directory). .dev/dev-loop-console.log has 363 'unable to record launch evidence: ... 20261214_192338\dev-loop\events.jsonl' lines; record_runtime_event catches OSError, so the journal half of proof_expectation was dropped. Issue creation itself is verified in .dev/agent-coord/events.jsonl coord.issue.opened 2026-12-14T22:48:57.408Z.
- PARTIAL: wake dispatch was late and launched twice (details in section 3).

2) Waited-on build facts (.dev/build-timings/game-dll-20261214T224757326619Z-a58d12.json and .jsonl)
- Attempt game-dll-20261214T224757326619Z-a58d12 FAILED: started 2026-12-14T22:47:57.326Z (timeline 22:47:57.334Z), completed 22:50:17.213Z, total_seconds 139.887, failed_phase compile, worker_error 'compile failed: 1 file(s) in 104.077s', exit_code 1, generation 1252, source_generation 88, revision fe94824306de46130ab10f28a4a5075316259661e02c0de92ad0c8914484bccd, code_hash b9ce7e9585fef79153b89faed7f1e93d92c5e36c079e27e9124c34e52b6237c0, request build-request-b584261403a0, note Atlas 746ebcba21a8 expected_seconds 180.0 (budget class under, overrun -40.113 s).
- First compile error: src/vehicles/vehicle-render.cpp:498:56: cannot call member function 'float PhysicalEntitySystem::renderAlpha() const' without object. The later request build-request-f0a4cca7d9ec published generation 1254 (dev-loop-console.log lines 701218-701219), outside this wait.
- At the 60.263 s trigger (~2026-12-14T22:48:57.289Z) the build was in compile phase, ~79 s before terminal failure. Phase durations: compile 104.109 s, toolchain_setup 25.494 s, object_cache_scan 2.346 s; worker compile 104.077 s for 6 compiled TUs (736 skipped). Slowest TUs: vehicle-commands.cpp 48.918 s, rl_lab_selftest.cpp 13.856 s, rl_lab_project.cpp 13.653 s, rocketsim-backend.cpp 11.907 s, vehicle-render.cpp 7.619 s (failed), module-identity-provider 0.820 s. Max per-TU queue wait ~95.1 s (vehicle-render.cpp 95.111 s). Postmortem suggestions: compile dominates (104.1 s); resource pressure peak host CPU 100.0%, minimum free memory 1643 MB; max per-TU queue wait 95.1 s with a starved/contended worker pool.
- Resource sidecar captured: 138 samples @1 s; mean host CPU 88.164%, peak 100.0%, minimum available memory 1,723,154,432 B (~1643 MiB); unavailable matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics; runtime_alignment unverified/unavailable. Association only, not causation; live mode/workload not aligned.
- Policy note: the flat 60 s wait budget fires while an active whole-game DLL build with an approved 180 s note expectation is still compiling (terminal 139.887 s < 180 s); this is wait-policy noise relative to expected duration plus an underlying compile failure, not a stalled builder. Budget/identity policy tracked on issue-9a4503f6ed68; no code fix claimed.

3) Wake dispatch facts (.dev/agent-wake/events.jsonl and .dev/agent-wake/requests/wake-eab6d5662a4c.json)
- wake.queued 2026-12-14T22:48:58.009Z (agent build-wait-reviewer, issue issue-a40d10ce2d06, condition manual). One queued wake, one request file, attempts=2, defer_seconds=32257, status launched.
- 149 wake.deferred: 91 build_in_progress:batch_build_pending, 46 build_in_progress:game_dll_building, 9 wake_quota, 3 build_in_progress:batch_build_active; first 2026-12-14T22:48:58.698Z (build_in_progress:game_dll_building), last 2026-12-15T07:46:20.307Z.
- 441 wake.daemon.error events on requests/wake-eab6d5662a4c.json.tmp/.json from 2026-12-14T22:49:00.423Z to 2026-12-15T07:46:38.276Z across 6 daemon PIDs (26100:109, 772:98, 2440:94, 29412:73, 5052:34, 18392:33): WinError 5 access denied 192, Errno 13 permission denied 132, WinError 32 in use 115, WinError 2 not found 2.
- Override 2026-12-15T07:46:38.206Z (defer_override:resource_pressure:ram:2458mb, age 32260.2 s) -> codex claimed/launched 07:46:38.217/07:46:38.278Z pid 7692 -> wake.retry 07:47:27.466Z switched to opencode after ~49 s -> second override 07:47:28.936Z (ram:2620mb, age 32310.9 s) -> adapter opencode 07:47:28.947Z, claimed 07:47:28.952Z, launched 07:47:29.383Z pid 28428; wake.session 07:47:37.515/07:47:40.313Z, wake.session.opened 07:47:43.749Z (session ses_d875445daffeNmBH6Cf0DWzh22, attempts=1).
- Queue-to-final-launch 32,311.374 s (~8 h 58 m 31.4 s); two wake.launched events for one wait_id (queue-once held; launch-once failed). The waited-on attempt failed compile at 139.887 s; dispatch deferral is independent of that compile failure but made this review start ~9 h after the wait.

4) Recurrences appended (no duplicate wait issue created)
- issue-84c584957e65: late/duplicate over-budget reviewer wake dispatch.
- issue-6e08d89b55e3: raw-truncated wait-issue reason field.
- issue-6e2d7b91e7d9: missing dev-loop wait journal events.
- issue-9a4503f6ed68: stale/incomplete wait build identity, flat 60 s budget policy, per-occurrence issue noise.
- issue-136d4553ff92: 3 new brain_check.build_resource_gaps from this activation recorded as an evidence-backed suggestion plus issue-linked message (later attempts a5333d, ecaec0, 35b008; missing fields are unknown, not zero, no pressure cause inferred).
- Sibling wait issue-3015611ee20d (wait game-dll-build:2026-12-14T22:51:07.287Z, request build-request-f0a4cca7d9ec) is a separate wait occurrence, not a duplicate of this wait_id.

Assessment
- Genuine over-budget wait during a real compile that failed on src/vehicles/vehicle-render.cpp:498, not a stalled builder. Acceptance partially met: record fields present but build_id is the stale EXE id with no attempt id, reason is unreadable, dev-loop wait journal events are missing; reviewer wake was queued exactly once but dispatched ~8 h 58 m late and launched twice. No source/config edit, no build, no test run, no claim, no fix, no behavior proof claimed. Unknowns: attribution of the 441 daemon rename/open errors and whether host pressure lengthened compile (no matched prebuild baseline).
