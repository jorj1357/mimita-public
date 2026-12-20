# issue-b2428229c8d0: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-19T19:03:57.895Z — opencode

<!-- user-context:ctx-5b0314a0572e -->
Context: `ctx-5b0314a0572e`
Source reference: `ses_d704f8601ffei8n3QMkDvizfaJ:msg_28fb07a3c001CDU85wY99S0Pvu`

> MiMITA agent-wake wake-b7bb13cedbcd | agent build-wait-reviewer | issue issue-b2428229c8d0 | task: Review build/test wait issue issue-b2428229c8d0. The wait is game-dll-build at stage game_build, elapsed 60.802s, wait_id game-dll-build:2026-12-16T01:45:48.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-16T01-46-49.928Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-b7bb13cedbcd
> Coordination agent: build-wait-reviewer
> Issue: issue-b2428229c8d0
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-b2428229c8d0 --agent build-wait-reviewer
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
> Review build/test wait issue issue-b2428229c8d0. The wait is game-dll-build at stage game_build, elapsed 60.802s, wait_id game-dll-build:2026-12-16T01:45:48.013Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-true-positive-wait; identity-stale-generation-mismatch; reason-raw-truncated; wake-queued-once-late-two-launch; dev-loop-journal-pruned; gap-keys-appended)

### 2026-12-19T19:23:41.351Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer. Wake: wake-b7bb13cedbcd (session ses_d704f8601ffei8n3QMkDvizfaJ; queued 2026-12-16T01:46:49.931Z, first launched codex 2026-12-19T18:37:20.016Z pid 20596, retried to opencode 18:38:40.200Z, final launched opencode 2026-12-19T19:03:53.831Z pid 14720; session matched 19:04:10.640Z, tab opened 19:04:14.980Z). Read-only review of wait occurrence game-dll-build:2026-12-16T01:45:48.013Z. Verdict: confirmed-true-positive-wait; identity-stale-generation-mismatch; reason-raw-truncated; wake-queued-once-late-two-launch; dev-loop-journal-pruned; gap-keys-appended.

The wait was a real 60 s budget trigger during a progressing whole-game DLL build attempt game-dll-20261216T014548291500Z-c69827 (request build-request-cff744178bbd); the attempt published generation 1309 at 2026-12-16T01:47:19.595Z, 30.78 s after the trigger (~91.58 s from wait start). The issue record fields are present, exactly one wait issue and one queued reviewer wake exist for this wait occurrence, and no duplicate issue exists. Open defects: evidence.reason is a raw truncated worker progress tail (defect issue-6e08d89b55e3 reproduced), stale/mismatched build identity (build_id is the runtime EXE artifact id, generation 1306 vs published 1309, attempt id absent), no retained dev-loop wait journal events (logs/pruned postmortem), and a reviewer wake queued once but dispatched ~89.3 h late with two wake.launched events and 151 daemon request-file errors. No source/config edit, no build, no test run, no claim, no fix, no behavior proof claimed.

1) Acceptance check (issue-b2428229c8d0)
- MET: wait_id game-dll-build:2026-12-16T01:45:48.013Z; kind game-dll-build; stage game_build; budget_seconds 60.0; elapsed_seconds 60.802; started_utc 2026-12-16T01:45:48.013Z; trigger ~2026-12-16T01:46:48.815Z; source_generation 268; request_ids [build-request-cff744178bbd]. Issue created 2026-12-16T01:46:48.945Z (0.130 s after trigger). Readiness ready=true score=10 missing=[]; reproduction, expected_behavior, acceptance, paths, proof_expectation present. Paths: devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py.
- MET: exactly one build-friction issue exists for this wait_id (brain.db query `select id,state,title from issues where evidence like '%game-dll-build:2026-12-16T01:45:48%'` returned only issue-b2428229c8d0). The 48 sibling 2026-12-16 over-budget game-dll-build issues (4 in_review, 44 new) have distinct wait_ids/requests and are not duplicates. Dedupe key is wait_id in build_friction._wait_issue; no second issue created.
- MET: exactly one reviewer wake was queued for this occurrence: one wake.queued 2026-12-16T01:46:49.931Z (agent build-wait-reviewer, issue issue-b2428229c8d0, condition manual; 0.986 s after issue creation). One request file .dev/agent-wake/requests/wake-b7bb13cedbcd.json references the issue; no other request file references it. Exactly-once queue held.
- DEFECT/REPRODUCED: evidence.reason is not readable; it is a mid-JSON tail of a worker progress line: '"tree eh","raw":"tree eh ... : 0.11 ( 0%) 9538k ( 1%)","wall_seconds":0.11,"wall_percent":0,"ggc":{"value":9538.0,"unit":"k","percent":1}}],"truncated":true},"progress_write_ms":8.772,"record_overhead_ms":11.116}'. It matches .dev/dev-loop-console.log line 1547006 (same progress_write_ms 8.772 / record_overhead_ms 11.116, generation 1306). Cause: check_wait_budget reads self.game_build_detail, the tail of the last worker output line. Tracked on issue-6e08d89b55e3; occurrence appended (review 1252).
- DEFECT: stale/mismatched build identity. evidence.build_id 2026-12-15T15:49:16.422206Z is the runtime EXE artifact id (console:1546357 'RUNTIME BUILD: 2026-12-15T15:49:16.422206Z:b72fd6d5...'), not the DLL attempt; evidence.generation 1306 was the requested target generation (console:1546369/1546382/1546408; compile line console:1546499 generation=1306) while the attempt published generation 1309 (console:1547431/1547436; coord.build.finished 01:47:19.598Z). Actual attempt id game-dll-20261216T014548291500Z-c69827 and build_attempt_id are absent from evidence; no run_id applies (build wait). Same defect class as issue-9a4503f6ed68; occurrence appended (review 1251).
- MISSING/UNKNOWN: no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record is retained for this wait_id/issue id. logs/2026-12-16 does not exist (logs/12-16-2026 contains only Server_log_201631.txt; retained run logs start 2026-12-17), and .dev/build-timings summary/postmortem for c69827 is pruned (glob `.dev/build-timings/*c69827*` empty). Unknown whether wait journal rows were written before pruning or never written; no recurrence entry claimed on issue-6e2d7b91e7d9. Retained console log (408 MB, 4,084,225 lines) confirms phase=building across the trigger, but dev-loop wait events go to the runtime journal, not console.
- FAIL/PARTIAL: wake dispatch was ~89.3 h late and launched twice (section 3). Owner issue-84c584957e65 occurrence appended (review 1253); queue/daemon occurrence appended to issue-07fe45ff3966 (review 1254) with issue-linked message msg-eab33e139b7a.

2) Waited-on build facts (retained console/coord/post-build verification; original postmortem pruned)
- Request build-request-cff744178bbd: kind integration, agent opencode-creative-platform-agent1, issue issue-7fa82d2dcce5, priority normal, why 'Combined unblock build: C01 selftest eventsPath fallback + Agent1 isolated command queue reader reliability + C05 checkpoint MIMITA_EVENTS_FILE fallback/General replay events + vehicle ONNX header snaps'; attempt files include src/creative/creative-kernel.cpp, src/engine/whole-game-entry.cpp, src/replay/replay-capture.cpp, src/ai/model-runtime.cpp, include/third_party/onnxruntime/include/onnxruntime_c_api.h. Requested 2026-12-16T01:44:54.195Z; approval requested 01:44:55.783Z (path_lease, asks 1, msg-f6c88c848bc3); approved 01:45:33.647Z by creative-kernel-agent2 (peer); queued 01:45:48.010Z; building 01:45:48.100Z; published generation 1309 01:47:19.595Z (coord.build.finished).
- Attempt game-dll-20261216T014548291500Z-c69827: manifest_validation completed 01:45:49.144Z (source_count 1395), source_snapshot started 01:45:49.272Z, network_regression:test_packet_registry_codegen started 01:45:51.731Z (console:1546369/1546382/1546408); compile line console:1546499 '[GAME BUILD] revision=de93fdf2061d09c55775e62fd652d2d2276202089874c5ff80db232ad5375022 sources=765 jobs=1 priority=below_normal cache=build\game\objects\efd78c1734aaf4da seeded=0 policy=auto cpu=42.95 ram_mb=1658.0 generation=1306'; slow line console:1547422 'slow 20.49s src/engine/whole-game-entry.cpp generation=1306'; published generation 1309 at console:1547431/1547436. Immediately before this request the prior attempt failed at console:1546355 'phase=failed detail=compile failed: 1 file(s) in 17.749s generation=1306'.
- Post-build verification .dev/post-build-verification/game-dll-20261216T014548291500Z-c69827.json: passed=true, generation 1309, previous_generation 1305, recorded_utc 2026-12-16T01:47:42.938Z, launch_id 2026-12-16T01:47:26.102Z, failures [], gameplay_events 4; launch report .dev/launch-reports/2026-12-16T01-47-26.102Z/launch.json succeeded 01:47:35.591Z. Build timing summary/postmortem for c69827 is pruned, so exact total seconds/slowest TU postmortem rows are unavailable; retained console shows sources=765, jobs=1, slow 20.49 s whole-game-entry.cpp.
- At trigger 01:46:48.815Z the build was ~60.3 s into a ~91.6 s compile and published 30.78 s later. Real over-budget trigger on a progressing builder, not a stall; however the flat 60 s budget is shorter than ordinary whole-game compile time, so the threshold structurally fires on ordinary builds. Budget/identity policy tracked on issue-9a4503f6ed68.

3) Wake dispatch facts (.dev/agent-wake/events.jsonl and requests/wake-b7bb13cedbcd.json)
- One wake.queued 2026-12-16T01:46:49.931Z. 696 wake.deferred rows 2026-12-16T01:46:51.161Z to 2026-12-19T19:00:45.526Z: 508 build_in_progress:batch_build_pending, 168 build_in_progress:game_dll_building, 16 wake_quota, 3 build_in_progress:batch_build_active, 1 build_in_progress:game_dll_progress_active; plus one wake.deferred.override 2026-12-19T19:03:53.378Z (defer_override:resource_pressure:cpu:86pct, age_seconds 321423.4, active_wakes 1). Build-gate deferral is non-overridable at devscripts/agent-wake.py:192-193.
- 151 wake.daemon.error rows on requests/wake-b7bb13cedbcd.json.tmp/.json across daemon PIDs 27708:34, 28288:33, 2424:41, 12440:33, 20292:2, 28604:5, 7620:3: Errno 13 permission denied=99, WinError 32 in use=30, WinError 5 access denied=22 (2026-12-17:3, 2026-12-18:64, 2026-12-19:84).
- Two wake.launched events for one queued wake: wake.claimed(codex) 2026-12-19T18:37:16.578Z -> wake.launched(codex) 18:37:20.016Z pid 20596 (codex log .dev/agent-wake/logs/2026-12-16T01-46-49.928Z-build-wait-reviewer.log shows models-cache 'unknown variant max' errors); wake.retry(opencode) 18:38:40.200Z; final wake.deferred.override 19:03:53.378Z -> wake.adapter(opencode) 19:03:53.515Z -> wake.claimed(opencode) 19:03:53.598Z -> wake.launched(opencode) 19:03:53.831Z pid 14720 -> wake.session 19:04:10.401Z/.684Z ses_d704f8601ffei8n3QMkDvizfaJ -> wake.session.opened 19:04:16.077Z attempts 1. Request file status launched, attempts=2, defer_seconds=321417, follower started 19:03:54.002Z, session ses_d704f8601ffei8n3QMkDvizfaJ.
- Queue-to-first-launch 319830.085 s (~88 h 50 m 30 s); queue-to-final-launch 321423.900 s (~89 h 17 m 4 s); wait-start-to-final-launch 321485.818 s (~89 h 18 m 6 s); first-to-final-launch 1593.815 s (~26 m 34 s). Exactly-once queue held; launch-once and <=5 min dispatch targets failed. Root-cause occurrence evidence appended to issue-07fe45ff3966 (review 1254, message msg-eab33e139b7a) and issue-84c584957e65 (review 1253).

4) Evidence-gap check
- brain_check.build_resource_gaps at activation listed build-resource-sampling:game-dll-20261219T190040765083Z-ab1643 and :game-dll-20261219T185415097547Z-f11264 (both new, absent from issue-b9edd402e658 earlier reviews 1237/1245 and coordinator events), plus :game-dll-20261219T183500666958Z-12ed63 already appended in review 1245 (not duplicated). New key :game-dll-20261219T192024986153Z-38d077 appeared in later sync and was also absent; appended once. All three new keys appended once each as evidence-gap reviews 1255 (ab1643), 1256 (f11264), 1261 (38d077) on issue-b9edd402e658, with two issue-linked messages msg-d65ad1faff8d (ab1643+f11264) and msg-a743bff10ced (38d077).
- ab1643: attempt game-dll-20261219T190040765083Z-ab1643 success=true generation 1398 source_generation 10 total 186.579 s worker 173.516 s request_ids ['2026-12-19T19:00:39.978Z-0b6129d2:mode3:game'] completed 19:03:47.352Z; sidecar status=captured errors=[], 164 samples over 186.563 s, mean/peak host CPU 94.512%/100.0%, minimum available memory 2,215,292,928 B (~2.06 GiB), process_discovery_wall_ms_total 53292.031, sampler_thread_cpu_ms 41390.625; unavailable_fields matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics; runtime_alignment unavailable (fresh_server_and_client_journal_evidence_not_matched).
- f11264: attempt game-dll-20261219T185415097547Z-f11264 success=false error 'codegen check failed: packet_registry_codegen.py' source_generation 10 total 15.109 s completed 18:54:30.201Z; sidecar status=captured errors=[], 14 samples over 15.093 s, mean/peak host CPU 88.869%/99.9%, minimum available memory 3,375,312,896 B (~3.14 GiB), process_discovery_wall_ms_total 7077.906, sampler_thread_cpu_ms 4750.0; same unavailable_fields and runtime_alignment unavailable.
- 38d077: attempt game-dll-20261219T192024986153Z-38d077 success=true generation 1399 source_generation 0 total 137.875 s worker 114.688 s request_ids ['build-request-e394f15254be'] completed 19:22:42.868Z; sidecar status=captured errors=[], 121 samples over 137.86 s, mean/peak host CPU 90.827%/100.0%, minimum available memory 2,496,339,968 B (~2.33 GiB), process_discovery_wall_ms_total 44511.23, sampler_thread_cpu_ms 37562.5; same unavailable_fields and runtime_alignment unavailable.
- Missing samples are unknown, not zero; no host-pressure cause is inferred.

5) User context and recurrence links
- User context recurrence: 1 linked message (ctx-5b0314a0572e) is this wake prompt itself; no separate user requirement is being asked to repeat. Original issue quote 'game-dll-build wait at game_build exceeded the wait budget' is the immutable auto-generated report.
- Occurrences appended: issue-9a4503f6ed68 (stale wait identity + flat budget, review 1251); issue-6e08d89b55e3 (raw truncated reason, review 1252); issue-84c584957e65 (late/two-launch dispatch, review 1253); issue-07fe45ff3966 (queue/daemon/override occurrence, review 1254 + msg-eab33e139b7a). Evidence gaps on issue-b9edd402e658 (reviews 1255/1256/1261; messages msg-d65ad1faff8d/msg-a743bff10ced). No entry added to issue-6e2d7b91e7d9 (journal absence is pruning/unknown). No duplicate wait issue created.

Assessment
- Genuine over-budget wait during a progressing whole-game DLL build (request build-request-cff744178bbd, attempt c69827, 765 sources, jobs=1) that published generation 1309 30.78 s after trigger; not a stalled builder. Acceptance partially met: issue record fields and exactly-one issue/queued wake exist; evidence.reason is raw truncated progress text, evidence.build_id is the runtime artifact id, evidence.generation 1306 differs from published 1309, attempt id is absent, dev-loop wait journal is pruned/unavailable, and the reviewer wake was dispatched ~89 h 17 m late with two launches and 151 daemon errors. No source/config edits, no build, no test run, no claim or fix; no behavior proof claimed. Unknowns: whether wait journal rows were written before pruning; exact dispatch causes beyond duplicate-daemon/gate-deferral evidence.
