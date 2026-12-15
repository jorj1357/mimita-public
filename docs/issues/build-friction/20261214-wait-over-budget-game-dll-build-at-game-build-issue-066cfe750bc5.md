# issue-066cfe750bc5: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-15T08:42:11.847Z — opencode

<!-- user-context:ctx-0a5be7d1b23d -->
Context: `ctx-0a5be7d1b23d`
Source reference: `ses_d872233ccffeKVX6Dp12odYqqt:msg_278ddccd70012BKWorRrLgFP4p`

> MiMITA agent-wake wake-54ce97735055 | agent build-wait-reviewer | issue issue-066cfe750bc5 | task: Review build/test wait issue issue-066cfe750bc5. The wait is game-dll-build at stage game_build, elapsed 60.239s, wait_id game-dll-build:2026-12-14T23:58:32.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-14T23-59-33.586Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-54ce97735055
> Coordination agent: build-wait-reviewer
> Issue: issue-066cfe750bc5
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-066cfe750bc5 --agent build-wait-reviewer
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
> Review build/test wait issue issue-066cfe750bc5. The wait is game-dll-build at stage game_build, elapsed 60.239s, wait_id game-dll-build:2026-12-14T23:58:32.600Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-15T08:51:28.483Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Wake: wake-54ce97735055; session ses_d872233ccffeKVX6Dp12odYqqt. Read-only review of wait occurrence game-dll-build:2026-12-14T23:58:32.600Z. Verdict: confirmed-with-open-defects. The wait was a real 60 s budget trigger during a 74.948 s successful whole-game DLL build (generation 1262 published); the builder was progressing, not stalled, and the build finished under its own 120 s approved note estimate. The issue record and single queued reviewer wake exist. Open defects: stale/incomplete build identity, raw-truncated reason, missing dev-loop wait journal events, and late/duplicate reviewer wake dispatch with daemon request-file lock errors. No source/config edit, no build, no test run, no claim, no behavior proof claimed.

1) Acceptance check (issue-066cfe750bc5)
- MET: wait_id game-dll-build:2026-12-14T23:58:32.600Z; kind game-dll-build; stage game_build; budget_seconds 60.0; elapsed_seconds 60.239; started_utc 2026-12-14T23:58:32.600Z; trigger 2026-12-14T23:59:32.600Z; source_generation 21; request_ids [build-request-9afc14e38c84]. Issue readiness ready=true score=10 missing=[]; reproduction/expected_behavior/acceptance/paths/proof_expectation are present. Paths: devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py. Proof expectation: dev-loop wait event plus the issue record and reviewer wake record.
- MET: exactly one build-friction issue exists for this wait_id (CoordStore issue_list kind=build-friction, 1 match: issue-066cfe750bc5; opened 2026-12-14T23:59:32.981Z, 0.381 s after trigger). No duplicate wait issue was created for this wait_id.
- MET: exactly one reviewer wake was queued for this wait occurrence: wake-54ce97735055, wake.queued 2026-12-14T23:59:33.589Z (0.989 s after trigger; agent build-wait-reviewer, issue issue-066cfe750bc5, condition manual). One request file .dev/agent-wake/requests/wake-54ce97735055.json; one queued wake linked to the issue.
- PARTIAL: build/run identity in evidence is stale/incomplete. evidence.build_id 2026-12-14T02:38:11.339880Z matches the runtime EXE artifact_id in logs/2026-12-14/20261214_192338/run.json, not the DLL attempt. evidence.generation 1261 is the predecessor published generation while the in-flight attempt was game-dll-20261214T235832834316Z-9cfbd3 targeting generation 1262. No structured build_attempt_id or run_id appears in evidence. dev-loop.py check_wait_budget (lines 4599-4613) reads self.latest_build and self.game_build_generation; game_build_generation is only set after success.
- DEFECT: evidence.reason is an unreadable 240-char mid-JSON tail (section 4).
- MISSING: no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists in retained journals (section 4).
- PARTIAL: wake dispatch was ~8 h 42 m 38 s late and produced three wake.launched events for one queued wake (section 3).
- Exactly-once issue creation and exactly-once wake queueing held for this occurrence.

2) Waited-on build facts (.dev/build-timings/game-dll-20261214T235832834316Z-9cfbd3.json and .jsonl)
- Attempt game-dll-20261214T235832834316Z-9cfbd3, request build-request-9afc14e38c84, Atlas integration note c083558bf50e ("Fix regression probe boost+throttle, expire mirror input override, snap RocketGPU teleports, reapply infinite boost after restore"; expected_seconds 120.0, created 2026-12-14T23:58:19.004Z). requested 23:58:19.164Z, approved 23:58:19.516Z auto:peers_idle, queued 23:58:32.598Z, building 23:58:32.653Z, attempt started 23:58:32.834Z (build_start_utc 23:58:32.841Z), completed 23:59:47.782Z, ready_utc 23:59:47.764Z. success true, total_seconds 74.948, worker_total_seconds 68.934, generation 1262, source_generation 21, revision b3b84e42d7305c242f0529dd380b1d5d59b62163898a858d4e90ea272b5a62ca, DLL build\game\generation-1262\game-g1262.dll. Postmortem budget class under: expected_seconds 120.0, overrun_seconds -45.052.
- At the 60.239 s trigger 23:59:32.600Z the build was in the compile phase (phase compile elapsed 21.874-69.237 s, i.e. about 23:58:54.7-23:59:42.1Z from build_start_utc). Compiled TUs before trigger: module-identity-provider.cpp completed 23:58:55.408Z (0.467 s), src/network/multiplayer-physical-entities.cpp 23:59:04.209Z (8.572 s), src/vehicles/vehicle-system.cpp 23:59:28.948Z (24.734 s, queue_wait 8.578 s). src/vehicles/rocketsim-backend.cpp started at about 23:59:28.94Z (elapsed 56.102 s, queue_wait 33.317 s) and completed 23:59:35.715Z (6.767 s) about 3.1 s after trigger. Link ran elapsed 69.237-73.605 s (~4.337 s), publish elapsed 73.749-74.448 s (~0.590 s). Build published about 15.2 s after trigger; progressing, not stalled.
- Compile phase 47.362 s for 4 compiled TUs (743 skipped, jobs=1, pending_compile_tasks=0); slowest TUs vehicle-system.cpp 24.734 s, multiplayer-physical-entities.cpp 8.572 s, rocketsim-backend.cpp 6.767 s, module-identity-provider 0.467 s. Other phases: toolchain_setup 14.549 s (dependency.rocketgpu_simulation 8.927 s, dependency.rocketsim_static 3.955 s), object_cache_scan 1.345 s, link 4.369 s, publish 0.699 s. Worker cache invalidations for 3 files (multiplayer-physical-entities.cpp, rocketsim-backend.cpp, vehicle-system.cpp) with reason "missing or invalid dependency file". Postmortem suggestions: resource pressure (peak host CPU 96.6%, minimum free memory 1803 MB) and max per-TU queue wait 33.3 s.
- Resource sidecar .dev/build-timings/game-dll-20261214T235832834316Z-9cfbd3.resource.json: 76 samples at 1 s over 74.943 s, errors=[]; mean host CPU 63.358%, peak host CPU 96.569%, minimum available memory 1,890,111,488 B (~1802.6 MiB). unavailable_fields: matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics; runtime_alignment status unavailable (reason fresh_server_and_client_journal_evidence_not_matched). Direct observations only; association not causation; unavailable fields are unknown, not zero.
- Policy note: the flat 60 s wait budget fires during an active whole-game DLL build whose approved note expected 120 s; the build finished in 74.948 s, under that estimate. This is wait-policy noise relative to expected duration, not evidence of a stalled builder. The budget/identity policy remains tracked by issue-9a4503f6ed68; no code fix is claimed by this review.

3) Wake dispatch facts (.dev/agent-wake/events.jsonl and .dev/agent-wake/requests/wake-54ce97735055.json)
- wake.queued 2026-12-14T23:59:33.589Z; request file status launched, attempts=2, defer_seconds=31354.
- 138 wake.deferred events from 2026-12-14T23:59:34.524Z to 2026-12-15T08:41:53.294Z: 80 build_in_progress:batch_build_pending, 34 build_in_progress:game_dll_building, 17 wake_quota, 7 build_in_progress:batch_build_active.
- 287 wake.daemon.error events on requests/wake-54ce97735055.json.tmp/.json from 2026-12-15T00:05:32.515Z to 08:42:12.013Z: WinError 5 access denied 151, WinError 32 in use 70, Errno 13 permission denied 63, WinError 2 not found 3.
- First launch attempt: 2026-12-15T08:31:02.556-561Z three wake.deferred.override rows (defer_override:resource_pressure:ram:1790mb, age_seconds 30689.0), three wake.claimed(codex) rows 08:31:02.565-570Z, then two wake.launched(codex) rows at 08:31:02.601Z pid 34688 and 08:31:02.661Z pid 31968; wake.failed 08:31:02.603Z (Errno 13 Permission denied wake-54ce97735055.json.tmp); three wake.retry(opencode) rows 08:31:52.025-033Z.
- Working launch: 2026-12-15T08:42:11.078Z wake.deferred.override (defer_override:resource_pressure:ram:1835mb, age_seconds 31357.5) -> wake.adapter(opencode) -> wake.claimed(opencode) 08:42:11.097Z -> wake.launched(opencode) 08:42:11.120Z pid 28096 -> wake.session 08:42:12.012Z -> wake.session.opened 08:42:13.736Z (session ses_d872233ccffeKVX6Dp12odYqqt, attempts=1).
- Queue-to-first-launch 30,689.0 s (~8 h 31 m 29 s); queue-to-final-launch 31,357.531 s (~8 h 42 m 37.5 s); three wake.launched events for one wait_id (two codex, one opencode). Exactly-once queue held; exactly-one-launch failed. The dominant hold reason was build_in_progress:batch_build_pending (80 of 138 deferrals): agent-wake.py build_state treats a pending Mode 3 batch as an active build (lines 131-151) and the build rule is non-overridable (lines 192-193), so max_defer_seconds=1800 cannot release it. Same defect class as issue-84c584957e65.

4) Open defects and evidence-gap check
- DEFECT raw-truncated reason: issue evidence.reason (240 chars) is byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261214T235832834316Z-9cfbd3.jsonl line 900 (event translation_unit.completed, sequence 746, path src/vehicles/vehicle-system.cpp, wall_time 2026-12-14T23:59:28.948Z, elapsed_ms 56106.627, queue_wait_ms 8577.899, status compiled). It starts mid-key ("e\":\"tree eh\"...") and contains neither build_attempt_id nor path; captured about 3.6 s before trigger. Same defect as issue-6e08d89b55e3.
- DEFECT stale/incomplete identity: evidence.build_id 2026-12-14T02:38:11.339880Z is the runtime EXE artifact_id from logs/2026-12-14/20261214_192338/run.json, not the DLL attempt; evidence.generation 1261 is the predecessor published generation while the in-flight attempt was game-dll-20261214T235832834316Z-9cfbd3 targeting generation 1262. No structured build_attempt_id or run_id in evidence. Same defect as issue-9a4503f6ed68.
- MISSING dev-loop wait journal events: scanned all 115 events*.jsonl files under logs/ for this wait_id or issue id: 0 hits (wake-54ce97735055 appears only in later reviewer-wake launch_result queue dumps, not as a wait record). logs/2026-12-14 contains only run dir 20261214_192338 (run.json + server-01/; no dev-loop/ directory). .dev/dev-loop-console.log has 678 "unable to record launch evidence" lines and no wait_id/issue id; lines 701377-701378 show [DEV CONTROL] request=2026-12-14T23:58:32.277Z-4dc9d894 action=agent-build immediately followed by [DEV GAME] published: published generation 1262 build\game\generation-1262\game-g1262.dll. record_runtime_event (dev-loop.py:2683-2708) catches OSError and only prints, so the wait/wake runtime events were dropped; the journal half of proof_expectation is missing. Same defect as issue-6e2d7b91e7d9.
- Evidence-gap check: brain_check.build_resource_gaps listed three gap_keys (build-resource-sampling:game-dll-20261215T073921341220Z-a5333d, build-resource-sampling:game-dll-20261215T064734226571Z-ecaec0, build-resource-sampling:game-dll-20261215T064350555223Z-35b008). All three were already appended at 08:02Z to issue-b9edd402e658 (review 1144; cross-referenced on issue-136d4553ff92) and are not duplicated here. Missing fields remain unknown, not zero, and no pressure cause is inferred.
- Recurrences appended (no duplicate wait issue created) to issue-84c584957e65, issue-6e08d89b55e3, issue-6e2d7b91e7d9, and issue-9a4503f6ed68. Sibling wait issue issue-44844d71bd9a (wait game-dll-build:2026-12-14T23:51:05.951Z) is the preceding build occurrence, not a duplicate of this wait_id.

Assessment
- Genuine over-budget wait during a real successful build (compile phase at trigger; published about 15.2 s later), not a stalled builder; the build finished in 74.948 s, under its approved 120 s note estimate.
- Acceptance partially met: issue record fields are present and exactly one issue and one queued wake exist; build_id is the stale runtime EXE id, generation is the stale predecessor 1261 with no structured attempt id, reason is unreadable, dev-loop wait journal events are missing; reviewer wake was queued exactly once but dispatched ~8 h 42 m 38 s late and launched three times. No source/config edit, no build, no test run, no claim, no fix, no behavior proof claimed. Unknowns: attribution of the 287 daemon rename/open errors and whether host memory pressure lengthened the 74.948 s build (no matched prebuild baseline).
