# issue-44844d71bd9a: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-15T08:31:03.490Z — opencode

<!-- user-context:ctx-ba4bd3b9a18d -->
Context: `ctx-ba4bd3b9a18d`
Source reference: `ses_d872c65fcffeDeiDH5kB0qgP78:msg_278d39a1e001dbEqVm3CfhniG1`

> MiMITA agent-wake wake-a3015f3336e7 | agent build-wait-reviewer | issue issue-44844d71bd9a | task: Review build/test wait issue issue-44844d71bd9a. The wait is game-dll-build at stage game_build, elapsed 60.329s, wait_id game-dll-build:2026-12-14T23:51:05.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-14T23-52-07.129Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-a3015f3336e7
> Coordination agent: build-wait-reviewer
> Issue: issue-44844d71bd9a
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-44844d71bd9a --agent build-wait-reviewer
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
> Review build/test wait issue issue-44844d71bd9a. The wait is game-dll-build at stage game_build, elapsed 60.329s, wait_id game-dll-build:2026-12-14T23:51:05.951Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-15T08:41:17.995Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Wake: wake-a3015f3336e7; session ses_d872c65fcffeDeiDH5kB0qgP78. Read-only review of wait occurrence game-dll-build:2026-12-14T23:51:05.951Z. Verdict: confirmed-with-open-defects. The wait was a real 60 s budget trigger during a 202.426 s successful whole-game DLL build (generation 1261 published); the builder was progressing, not stalled, and the build exceeded its own 120 s approved note estimate by 82.426 s. The issue record and single queued reviewer wake exist. Open defects: stale/incomplete build identity, raw-truncated reason, missing dev-loop wait journal events, and late/duplicate reviewer wake dispatch.

1) Wait record and issue facts
- wait_id game-dll-build:2026-12-14T23:51:05.951Z; kind game-dll-build; stage game_build; budget_seconds 60.0; elapsed_seconds 60.329; elapsed trigger 2026-12-14T23:52:06.280Z (0.288 s after build.started); reason raw mid-JSON tail (see section 4); request_ids [build-request-a580fcca14a7]; source_generation 19; generation null; build_id 2026-12-14T02:38:11.339880Z (see section 4).
- Issue issue-44844d71bd9a opened 2026-12-14T23:52:06.434Z (coord.issue.opened 23:52:06.435Z, seq 59682), 0.154 s after trigger. Exactly one build-friction issue exists for this wait_id (coord DB issues query, 1 match: issue-44844d71bd9a; no duplicate wait issue created).
- Issue readiness ready=true score=10 missing=[]; reproduction/expected_behavior/acceptance/paths/proof_expectation are present; fields include wait_id, stage, reason, elapsed, request_ids/build_id, and evidence. Paths: devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py. Proof expectation: dev-loop wait event plus the issue record and reviewer wake record.
- Exactly one reviewer wake queued for this wait occurrence: wake-a3015f3336e7, wake.queued 2026-12-14T23:52:07.133Z (0.853 s after trigger; agent build-wait-reviewer, issue issue-44844d71bd9a, condition manual), one request file .dev/agent-wake/requests/wake-a3015f3336e7.json, one queued wake linked to the issue (distinct queued wakes for issue: 1).
- MET: exactly one issue and exactly one wake queued for this wait occurrence.
- PARTIAL: evidence carries wait_id/stage/elapsed/request id/source_generation, but build_id/generation are stale/wrong and no structured build_attempt_id or run_id exists.
- DEFECT: reason is an unreadable 240-char mid-JSON truncation (section 4).
- MISSING: no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists in retained journals (section 4).
- PARTIAL: wake dispatch was late and launched twice (section 3).

2) Waited-on build facts (.dev/build-timings/game-dll-20261214T235106232529Z-058a78.json and .jsonl)
- Attempt game-dll-20261214T235106232529Z-058a78, request build-request-a580fcca14a7 (Atlas integration, issue-4db74b9fc9cf): requested 23:51:00.309Z, approved 23:51:00.630Z auto:peers_idle, queued 23:51:05.948Z, building 23:51:06.012Z, attempt started 23:51:06.232Z (build.started 23:51:06.239Z), completed 23:54:28.658Z, ready 23:54:28.644Z. success true, total_seconds 202.426, worker_total_seconds 194.315, generation 1261, source_generation 19, revision 43f17c37bdf0d9d045da2855e811e69ff8a2223e9a395b0960bf2194a1c051de, DLL build\game\generation-1261\game-g1261.dll. Coord build published 23:54:28.771Z generation 1261.
- At the 23:52:06.280Z trigger the build was in compile phase (started 23:51:38.468Z, ended 23:54:18.792Z; postmortem compile 150.4 s, worker compile 160.324 s, 10 TUs compiled, 737 skipped, jobs=1, pending_compile_tasks=0). Compiled TUs before trigger: module-identity-provider.cpp 23:51:39.881Z (1.167 s), src/network/multiplayer-physical-entities.cpp 23:51:59.509Z (19.382 s). Next completed TUs: src/network/server-packet-chat.cpp 23:52:22.528Z (23.0 s, queue_wait_ms 19391.587), vehicle-render.cpp 23:52:31.690Z (9.156 s), arena-ball.cpp 23:52:44.432Z (12.735 s), vehicle-system.cpp 23:53:23.725Z (39.283 s), rl_lab_production.cpp 23:53:30.340Z (6.595 s), rocketsim-backend.cpp 23:53:39.752Z (9.399 s), vehicle-commands.cpp 23:53:53.183Z (13.425 s), vehicle-networking.cpp 23:54:08.884Z (15.701 s). Link 23:54:18.792-23:54:27.219Z (8.427 s), publish 23:54:27.355-23:54:28.156Z (0.801 s). Build published ~82 s after trigger; not stalled.
- Policy: approved notes Atlas 41031fe3e5a4 expected_seconds 120.0 and Newton 672950474494 expected_seconds 40.0. Postmortem budget class over, expected_seconds 120.0, overrun_seconds +82.426. Unlike earlier under-budget sibling waits, this build exceeded its approved 120 s estimate (compile dominates; slowest TUs vehicle-system.cpp 39.283 s, server-packet-chat.cpp 23.0 s, multiplayer-physical-entities.cpp 19.382 s; max per-TU queue wait 133.065 s on a single-worker queue). So the 60 s trigger is a real slow/over-estimate build wait, not merely wait-policy noise; the build was progressing and succeeded.
- Resource sidecar captured 201 samples at 1 s over 202.422 s; mean host CPU 81.573%, peak 100.0%, min available memory 824,512,512 B (~786.3 MiB); unavailable_fields matched_prebuild_resource_baseline, host_commit_charge_and_limit, client_mode_independent_confirmation; runtime_alignment status mode_unverified (client_pid 2868, server_pid 18340, reason fresh_authoritative_mode_missing_or_stale). Postmortem suggestions: compile dominates (150.4 s), resource pressure peak CPU 100%/min free 786 MB, max per-TU queue wait 133.1 s. Association only, not causation; unavailable fields are unknown, not zero.

3) Wake dispatch facts (.dev/agent-wake/events.jsonl and requests/wake-a3015f3336e7.json)
- 131 wake.deferred 2026-12-14T23:52:10.267Z to 2026-12-15T08:25:41.956Z (77 build_in_progress:batch_build_pending, 33 build_in_progress:game_dll_building, 14 wake_quota, 7 build_in_progress:batch_build_active).
- 138 wake.daemon.error events on wake-a3015f3336e7.json.tmp/.json from 23:53:17.621Z to 08:30:15.747Z across 6 daemon PIDs (772:49, 26100:28, 2440:23, 29412:23, 5052:8, 18392:7): WinError 5 access denied 79, Errno 13 permission denied 38, WinError 32 in use 20, WinError 2 not found 1.
- 2026-12-15T08:30:16.907Z wake.deferred.override (pid 18392, defer_override:resource_pressure:ram:2311mb, age 31089.8 s) -> wake.claimed(codex) -> wake.launched(codex) 08:30:16.960Z pid 34528. Codex log shows model refresh errors and turn.failed: The 'gpt-6-luna' model is not supported when using Codex with a ChatGPT account (model_not_found) at 08:31:01-02Z. Three wake.retry(opencode) events at 08:31:02Z; 08:31:02.742Z wake.deferred.override (pid 2440, ram:1801mb, age 31135.6 s) -> wake.adapter(opencode) -> wake.claimed(opencode) -> wake.launched(opencode) 08:31:02.823Z pid 24176 -> wake.session.opened 08:31:11.240Z (session ses_d872c65fcffeDeiDH5kB0qgP78, attempts=1).
- Queue-to-first-launch 31,089.827 s (~8 h 38 m 9.8 s); queue-to-final-launch 31,135.690 s (~8 h 38 m 55.7 s); two wake.launched events for one wait_id (exactly-once queue held; exactly-one-launch failed). Same defect as issue-84c584957e65.

4) Open defects and evidence-gap check
- DEFECT raw-truncated reason: issue evidence.reason (240 chars) is byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261214T235106232529Z-058a78.jsonl line 900 (event translation_unit.completed, sequence 739, path src/network/multiplayer-physical-entities.cpp, ended 2026-12-14T23:51:59.509Z, elapsed_ms 53270.319, status compiled). It starts mid-key ("tree CCP"...) and contains neither build_attempt_id nor path; captured ~6.8 s before trigger. Same defect as issue-6e08d89b55e3.
- DEFECT stale/incomplete identity: evidence.build_id 2026-12-14T02:38:11.339880Z matches runtime EXE artifact_id in logs/2026-12-14/20261214_192338/run.json, not the DLL attempt; evidence.generation null; actual in-flight attempt game-dll-20261214T235106232529Z-058a78 generation 1261. No structured build_attempt_id or run_id in evidence (build wait). Same defect as issue-9a4503f6ed68.
- MISSING dev-loop wait journal events: scanned all 113 events*.jsonl files under logs/ for this wait_id or issue id: 0 hits; logs/2026-12-14 contains only run dir 20261214_192338 (run.json + server-01/, no dev-loop/ directory). .dev/dev-loop-console.log has 678 `unable to record launch evidence` lines and no wait_id/issue id; lines 701374-701375 show [DEV CONTROL] request=2026-12-14T23:51:05.570Z-db016270 action=agent-build immediately followed by [DEV GAME] published: published generation 1261 build\game\generation-1261\game-g1261.dll. The issue record and .dev/agent-wake/events.jsonl corroborate the occurrence, but the dev-loop wait/reviewer-wake journal half of proof_expectation is missing. Same defect as issue-6e2d7b91e7d9.
- Evidence-gap check: brain_check.build_resource_gaps listed three gap_keys (build-resource-sampling:game-dll-20261215T073921341220Z-a5333d, build-resource-sampling:game-dll-20261215T064734226571Z-ecaec0, build-resource-sampling:game-dll-20261215T064350555223Z-35b008). All three were already recorded at 08:02Z in issue-b9edd402e658 review 1144 (verified present via issue_reviews query; also referenced later) and not duplicated here. Missing fields remain unknown, not zero, and no pressure cause is inferred.
- Recurrences appended (no duplicate wait issue created) to issue-84c584957e65, issue-6e08d89b55e3, issue-6e2d7b91e7d9, issue-9a4503f6ed68. Sibling wait issues issue-a7721ca1a394, issue-3015611ee20d, issue-7a7a03997f2d, issue-a0d6e25437c1 and issue-63fe8a497c94 are separate wait occurrences, not duplicates of this wait_id.

Assessment
- Genuine over-budget wait during a real successful build (compile phase at trigger; published 82 s later), not a stalled builder; the build itself overran its approved 120 s note estimate by 82.426 s.
- Acceptance partially met: issue record fields present and exactly one issue/wake; build_id is the stale runtime EXE id with null generation and no structured attempt id, reason is unreadable, dev-loop wait journal events are missing; reviewer wake was queued exactly once but dispatched ~8 h 39 m late and launched twice. No source/config edit, no build, no test run, no claim, no fix, no behavior proof claimed. Unknowns: attribution of the 138 daemon rename/open errors and whether host pressure lengthened the 202.426 s build (no matched prebuild baseline).
