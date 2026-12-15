# issue-1702590c9b92: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-15T06:13:07.993Z — opencode

<!-- user-context:ctx-51f391fcbd8b -->
Context: `ctx-51f391fcbd8b`
Source reference: `ses_d87aaad40ffeLNmnLflG5moYN4:msg_27855533a001I9Xz8vaCqwHoM0`

> MiMITA agent-wake wake-cd209ecaa2c9 | agent build-wait-reviewer | issue issue-1702590c9b92 | task: Review build/test wait issue issue-1702590c9b92. The wait is game-dll-build at stage game_build, elapsed 60.213s, wait_id game-dll-build:2026-12-14T22:37:41.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-14T22-38-42.047Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-cd209ecaa2c9
> Coordination agent: build-wait-reviewer
> Issue: issue-1702590c9b92
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-1702590c9b92 --agent build-wait-reviewer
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
> Review build/test wait issue issue-1702590c9b92. The wait is game-dll-build at stage game_build, elapsed 60.213s, wait_id game-dll-build:2026-12-14T22:37:41.083Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-15T06:29:54.019Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Wake: wake-cd209ecaa2c9; session ses_d87aaad40ffeLNmnLflG5moYN4. Read-only review of wait occurrence game-dll-build:2026-12-14T22:37:41.083Z. Verdict: confirmed-with-open-defects. The wait was a real 60 s budget trigger during a 174.134 s successful whole-game DLL build (generation 1252 published), not a stalled builder. The issue record and the single queued reviewer wake exist. Open defects: stale/incomplete build identity and raw-truncated reason in evidence, missing dev-loop wait journal events, and reviewer dispatch ~7 h 34 m 25 s late with two wake.launched events and daemon request-file lock errors. No source/config edit, no build, no test run, no claim, no behavior proof claimed.

1) Acceptance check (issue-1702590c9b92)
- MET: wait_id game-dll-build:2026-12-14T22:37:41.083Z; kind game-dll-build; stage game_build; elapsed_seconds 60.213 vs budget_seconds 60.0; started_utc 2026-12-14T22:37:41.083Z; source_generation 62; request_ids [build-request-aa1554d7bac5]; paths devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py. Issue readiness ready=true score=10 missing=[]; reproduction/expected_behavior/acceptance/paths/proof_expectation are present.
- MET: exactly one build-friction issue exists for this wait_id (CoordStore issue_list kind=build-friction, 1 match: issue-1702590c9b92). No duplicate wait issue created.
- MET: exactly one reviewer wake was queued for this wait occurrence: wake-cd209ecaa2c9, wake.queued 2026-12-14T22:38:42.050Z, one request file .dev/agent-wake/requests/wake-cd209ecaa2c9.json, attempts=2.
- PARTIAL: build/run identity in evidence is stale/incomplete. evidence.build_id is 2026-12-14T02:38:11.339880Z, which matches the runtime EXE artifact_id/build_id in logs/2026-12-14/20261214_192338/run.json (2026-12-14T02:38:11.339880Z:fe207293...), not the DLL attempt. evidence.generation is 1251 (the previously published generation from 22:33:39Z) while the in-flight attempt was game-dll-20261214T223741360449Z-daa9f9, generation 1252, source_generation 62, request build-request-aa1554d7bac5. The attempt id game-dll-20261214T223741360449Z-daa9f9 appears only inside the truncated reason tail.
- DEFECT: evidence.reason is an unreadable mid-JSON tail from compiler output. It is byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261214T223741360449Z-daa9f9.jsonl line 895 (translation_unit.completed, wall_time 2026-12-14T22:38:20.499Z, elapsed_ms 39131.843, path src/network/vehicle-networking.cpp); set by dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] and read at check_wait_budget line 4157. Same defect tracked by issue-6e08d89b55e3.
- MISSING: no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists for this wait_id in retained journals. Scanned all 46 events*.jsonl files under logs/: 0 hits for this wait_id or issue id. logs/2026-12-14 contains only run dir 20261214_192338 (run.json + server-01/, no dev-loop/ directory). .dev/dev-loop-console.log has 363 `unable to record ... No such file or directory ... 20261214_192338\dev-loop` lines; line 701214 shows [DEV CONTROL] request=2026-12-14T22:37:40.942Z-bc03cf94 action=agent-build immediately followed by [DEV GAME] published generation 1252. record_runtime_event catches OSError and only prints (dev-loop.py:2510-2515), so the wait/wake runtime events were dropped; the journal half of proof_expectation is missing. Same defect tracked by issue-6e2d7b91e7d9.
- PARTIAL: wake dispatch was 27,264.90 s (~7 h 34 m 24.9 s) late and launched twice (codex, then opencode); queue-once held, launch-once did not.

2) Waited-on build facts (.dev/build-timings/game-dll-20261214T223741360449Z-daa9f9.json and .jsonl)
- Attempt game-dll-20261214T223741360449Z-daa9f9 succeeded: started 2026-12-14T22:37:41.360Z, completed 22:40:35.494Z, total_seconds 174.134; published generation 1252 DLL build/game/generation-1252/game-g1252.dll; revision f89b9c3c15897520c9312395dd5f44380ce32ef6b6a626c3744e11a4dd0a8d17; code_hash b9ce7e9585fef79153b89faed7f1e93d92c5e36c079e27e9124c34e52b6237c0; request build-request-aa1554d7bac5; note Atlas 72367f40ff4c ("Add RocketGPU spawn/settle diagnostics to checkpoint probe and reject server client-pose adoption while RocketGPU owns chassis", expected_seconds 160.0, expected_overrun_seconds 14.134); changed_paths [src/network/vehicle-networking.cpp, src/vehicles/rocketsim-backend.cpp, src/vehicles/vehicle-commands.cpp, src/vehicles/rocketsim-backend.h].
- At the 60.213 s trigger (22:38:41.296Z) the build was in the compile phase, ~114 s before completion/publish. Measured phases: compile 146.145 s, link 11.964 s (link.input_verify 9.404 s, lld 11.865 s), toolchain_setup 3.160 s (dependency.rocketsim_static 1.618 s, dependency.rocketgpu_cpu 1.170 s), object_cache_scan 1.929 s, publish 1.780 s, coherence_validation 1.461 s, identity_and_cache 0.026 s, vendor_compile 0.017 s. Worker compile 136.714 s for 6 compiled TUs, 739 skipped, jobs=1, worker_total_seconds 166.85. Slowest TUs: vehicle-system.cpp 69.27 s (queue_wait 25.071 s), vehicle-networking.cpp 25.067 s, vehicle-commands.cpp 17.108 s (queue_wait 94.350 s), arena-ball.cpp 13.531 s (queue_wait 120.400 s), rocketsim-backend.cpp 8.926 s (queue_wait 111.468 s), module-identity-provider 2.553 s. Max per-TU queue wait 120.4 s. Postmortem suggestions: compile dominates (136.7 s); resource pressure peak host CPU 100.0% / minimum free memory 1218 MB; max per-TU queue wait 120.4 s with a starved/contended worker pool.
- Resource sidecar captured: 169 samples at 1 s; mean host CPU 81.249%, peak 100.0%; minimum available memory 1,276,755,968 B (1217.6 MB); unavailable matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics. Association only, not causation; live mode/workload not aligned in this record.
- Policy note: the flat 60 s wait budget fires for an active whole-game DLL build whose approved note expected 160 s; this is wait-policy noise relative to expected duration, not evidence of a stalled builder. The budget/identity policy is tracked on issue-9a4503f6ed68 and remains a decision for the wait-policy/build owners; no code fix is claimed by this review.

3) Wake dispatch facts (.dev/agent-wake/events.jsonl and .dev/agent-wake/requests/wake-cd209ecaa2c9.json)
- wake.queued 2026-12-14T22:38:42.050Z (agent build-wait-reviewer, issue issue-1702590c9b92, condition manual); one queued wake, one request file, attempts=2, defer_seconds=27263.
- 121 wake.deferred: 74 build_in_progress:batch_build_pending, 40 build_in_progress:game_dll_building, 7 wake_quota.
- 156 wake.daemon.error events on requests/wake-cd209ecaa2c9.json.tmp/.json from 2026-12-14T22:52:54.597Z to 2026-12-15T06:11:12.274Z, 6 daemon PIDs (2440:39, 772:35, 5052:23, 18392:20, 29412:20, 26100:19): WinError 5 access denied 116, Errno 13 permission denied 21, WinError 32 in use 16, WinError 2 not found 3.
- First override 2026-12-15T06:00:15.107Z (defer_override:resource_pressure:ram:814mb, age 26493.1 s) -> codex claimed/launched 06:00:15.255/06:00:15.526Z pid 31912 -> wake.retry 06:01:30.717Z switched to opencode after ~75.5 s.
- Second override 06:13:06.820Z (defer_override:resource_pressure:ram:2091mb, age 27264.8 s) -> wake.adapter opencode 06:13:06.840Z, claimed 06:13:06.849Z, launched 06:13:06.953Z pid 33764; wake.session 06:13:08.037Z, wake.session.opened 06:13:10.609Z (session ses_d87aaad40ffeLNmnLflG5moYN4, attempts=1).
- Queue-to-final-launch 27,264.90 s (~7 h 34 m 24.9 s); two wake.launched events for one wait_id (exactly-once queue held; exactly-one-launch failed).
- Waited-on build game-dll-20261214T223741360449Z-daa9f9 succeeded at 174.134 s and published generation 1252, so this is dispatch deferral/latency, not a stalled build.

4) Recurrences appended (no duplicate wait issue created)
- issue-84c584957e65: late/duplicate over-budget reviewer wake dispatch.
- issue-6e08d89b55e3: raw-truncated wait-issue reason field.
- issue-6e2d7b91e7d9: missing dev-loop wait journal events.
- issue-9a4503f6ed68: stale/incomplete wait build identity and flat 60 s wait budget policy.
- Gaps from this activation's brain_check.build_resource_gaps (3 current-build gap_keys: game-dll-20261215T062118626452Z-a7c48a, game-dll-20261215T054600099068Z-412b8d, game-dll-20261215T053945793933Z-ba1269) were already recorded on issue-136d4553ff92 by the sibling review (wake-5c3dd626df76 / issue-849be7f8c2d1, suggestions and issue-linked messages msg-dc3ddc5f0455 / msg-04a2858ec107); not duplicated here.
- Sibling wait issue-849be7f8c2d1 (wait game-dll-build:2026-12-14T22:21:20.150Z, generation 1250) is a separate wait occurrence, not a duplicate of this wait_id.
