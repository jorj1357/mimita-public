# issue-4611062ade7b: Wait over budget: exe-build at compiling

## Human report (verbatim, immutable)

> exe-build wait at compiling exceeded the wait budget


## User context

### 2026-12-15T09:07:33.856Z — opencode

<!-- user-context:ctx-697851cb423f -->
Context: `ctx-697851cb423f`
Source reference: `ses_d870af9deffeQ13Z2Rz44vBPpp:msg_278f506380017DNA959wWMG2ve`

> MiMITA agent-wake wake-e0d5c978394e | agent build-wait-reviewer | issue issue-4611062ade7b | task: Review build/test wait issue issue-4611062ade7b. The wait is exe-build at stage compiling, elapsed 60.581s, wait_id exe-build:17:2026-12-15T03:39:40.070Z. Do... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-15T03-40-41.850Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-e0d5c978394e
> Coordination agent: build-wait-reviewer
> Issue: issue-4611062ade7b
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-4611062ade7b --agent build-wait-reviewer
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
> Review build/test wait issue issue-4611062ade7b. The wait is exe-build at stage compiling, elapsed 60.581s, wait_id exe-build:17:2026-12-15T03:39:40.070Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-15T09:18:45.694Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Wake: wake-e0d5c978394e; session ses_d870af9deffeQ13Z2Rz44vBPpp. Read-only review of wait occurrence exe-build:17:2026-12-15T03:39:40.070Z. Verdict: confirmed-with-open-defects. The wait was a real 60 s budget trigger during an active EXE build attempt exe-build-20261214T223940-1863d6a7 that succeeded and published artifact 2026-12-15T03:40:54.990869Z (source generation 17) about 14.34 s after the trigger, not a stalled builder. The issue record and the single queued reviewer wake exist. Open defects: stale/incomplete build identity in evidence, missing dev-loop wait journal events, and reviewer wake dispatched ~5 h 27 m late and launched twice with 133 daemon request-file errors. The raw-truncated reason defect did not recur (reason here is readable). No source/config edit, no build, no test run, no claim, no behavior proof claimed.

1) Acceptance check (issue-4611062ade7b)
- MET: wait_id exe-build:17:2026-12-15T03:39:40.070Z; kind exe-build; stage compiling; reason "compiling 3/45 [CXX] src\\host\\game-state-bridge-legacy.cpp"; elapsed_seconds 60.581 vs budget_seconds 60.0; started_utc 2026-12-15T03:39:40.070Z; generation 17; source_generation 17; request_ids []; paths devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py. Issue readiness ready=true score=10 missing=[]; reproduction/expected_behavior/acceptance/paths/proof_expectation are present. Trigger = started_utc + elapsed_seconds = 2026-12-15T03:40:40.651Z; coord.issue.opened 2026-12-15T03:40:40.833Z (+0.182 s); wake request file created 03:40:41.850Z; wake.queued 03:40:41.856Z (+1.205 s after issue open; +61.786 s after wait start).
- MET: exactly one build-friction issue exists for this wait_id (coordination DB issue query on evidence containing exe-build:17:2026-12-15T03:39:40.070Z, 1 match: issue-4611062ade7b). No duplicate wait issue created for this wait_id. Sibling wait issues (e.g. issue-1efc3d386678, issue-5b200722f326) are separate wait_ids.
- MET: exactly one reviewer wake was queued for this wait occurrence: wake-e0d5c978394e, one request file .dev/agent-wake/requests/wake-e0d5c978394e.json (created_utc 03:40:41.850Z), one wake.queued event 03:40:41.856Z (agent build-wait-reviewer, issue issue-4611062ade7b, condition manual). Only one wake request references issue-4611062ade7b.
- PARTIAL: build/run identity in evidence is stale/incomplete. evidence.build_id is 2026-12-14T02:38:11.339880Z, which matches the prior published EXE artifact_id/build_id in logs/2026-12-14/20261214_192338/run.json (2026-12-14T02:38:11.339880Z:fe20729322fd69c1435ef730ffac2577a8b9db2ec3ffa525a49d86dec3ba60b7) and the latest-id shown in dev-loop status during the build, not the in-flight EXE attempt. The in-flight attempt was exe-build-20261214T223940-1863d6a7, which published artifact/build_id 2026-12-15T03:40:54.990869Z:bce1664e3573545f32a2f6b96f10b797d9c6902062ff38e8ba81b0ab567865a3 with source_generation 17 and request_ids []. evidence.generation 17 and source_generation 17 do match the active dev-loop generation; there is no run_id (build wait). The attempt id appears nowhere in issue evidence and is reachable only from .dev/build-timings/exe-build-20261214T223940-1863d6a7.resource.json*. Cause: devscripts/dev-loop.py check_wait_budget (current lines ~4560-4606) reads self.latest_build for build_id and self.active_build_started_utc handles the wait start, while self.latest_build is only updated after success. Same defect tracked by issue-9a4503f6ed68.
- CLEAN (did not recur): evidence.reason is readable structured progress "compiling 3/45 [CXX] src\\host\\game-state-bridge-legacy.cpp", from dev-loop.py _record_build_progress detail built from phase/compiled/total/current (not the raw 240-char tail of _record_build_output). The raw-truncated reason defect tracked by issue-6e08d89b55e3 did not reproduce for this exe-build wait.
- MISSING: no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists for this wait_id or issue id in any retained journal. Scanned all events*.jsonl files under logs/: 0 hits for either id. At trigger time the runtime manifest was logs/2026-12-14/20261214_192338/run.json; that directory contains only run.json and server-01/ (no dev-loop/ directory), and .dev/dev-loop-console.log printed "unable to record launch evidence: [Errno 2] No such file or directory: ...\\2026-12-14\\20261214_192338\\dev-loop\\events.jsonl" during the same build window (678 such lines total in the console log). devscripts/dev-loop.py record_runtime_event catches OSError and only prints. The earliest retained dev-loop journal logs/2026-12-15/20261215_034100/dev-loop/events.jsonl starts at 03:41:00, after the 03:40:40 wait. Positive control: same journal line 62 has dev-loop.wait.over_budget for later wait game-dll-build:2026-12-15T03:44:19.986Z (issue-d26c5dd08d8e). Journal half of proof_expectation is missing. Same defect tracked by issue-6e2d7b91e7d9.
- PARTIAL: wake queued once but dispatched late and launched twice. wake.queued 2026-12-15T03:40:41.856Z; 79 wake.deferred from 03:40:43.309Z to 09:06:17.735Z (44 build_in_progress:batch_build_pending, 15 wake_quota, 13 build_in_progress:game_dll_building, 7 build_in_progress:batch_build_active); 133 wake.daemon.error events from 03:44:50.945Z to 09:07:28.056Z on requests/wake-e0d5c978394e.json.tmp -> .json across 6 daemon PIDs (26100:32, 772:30, 29412:29, 2440:27, 5052:9, 18392:6): WinError 5 access denied 104, Errno 13 permission denied 16, WinError 32 in use 13. Two wake.deferred.override rows: 09:05:33.887Z pid 18392 (defer_override:resource_pressure:ram:1607mb, age 19492.0 s) and 09:07:33.228Z pid 18392 (ram:1860mb, age 19611.4 s). First launch: override -> wake.claimed(codex) 09:05:33.904Z -> wake.launched(codex) 09:05:33.931Z pid 28804. wake.retry to opencode 09:06:16.806Z; opencode wake.adapter 09:07:33.238Z -> wake.claimed(opencode) 09:07:33.242Z -> wake.launched(opencode) 09:07:33.272Z pid 35232; wake.session 09:07:33.961Z pid 2440; wake.session.opened 09:07:34.512Z pid 28072 (session ses_d870af9deffeQ13Z2Rz44vBPpp, attempts=1). Request file shows attempts=2, defer_seconds=19607, child_pid 35232, status launched. Queue-to-first-launch 19,492.075 s (~5 h 24 m 52 s); queue-to-final-launch 19,611.416 s (~5 h 26 m 51 s); first-to-final launch 119.341 s; wait-start-to-final-launch 19,673.202 s (~5 h 27 m 53 s). Two wake.launched events for one wait (queue-once held; launch-once failed). Same defect tracked by issue-84c584957e65.

2) Waited-on EXE build facts (.dev/build-timings/exe-build-20261214T223940-1863d6a7.resource.json/.jsonl; .dev/builds/2026-12-15T03-40-54.990869Z/build-identity.json; .dev/dev-loop-console.log lines ~771650-771964)
- Attempt id exe-build-20261214T223940-1863d6a7 (local filename timestamp 22:39:40 = 03:39:40Z). Resource capture: status captured, 75 samples @1 s over 75.151 s (03:39:40.113Z-03:40:55.264Z), errors=[]; worker progressed through phases: sample 0 at 03:39:40.123Z still showed stale prior build_complete elapsed 20.858; setup 03:39:42.143Z elapsed 0.208; presentation_dll 03:39:43.148Z elapsed 1.267; compiling 03:39:55.340Z elapsed 13.65; linking 03:40:49.128Z elapsed 67.724; build_complete 03:40:52.199Z elapsed 69.078. Artifact published/created 03:40:54.990869Z: build_id 2026-12-15T03:40:54.990869Z:bce1664e3573545f32a2f6b96f10b797d9c6902062ff38e8ba81b0ab567865a3, sha256 bce1664e..., source_generation 17, build_mode debug, executable .dev/builds/2026-12-15T03-40-54.990869Z/mimita.exe, source_at_build_start and source_at_publish revision e208ac17758529ac471c8e1fa29256206b90975d dirty=true worktree_sha256 dfcc01dbe32f3c235b3d08659dcd79cc17e9265069e681c69ef2bf4ca4d95a05, source_changed_during_build false, request_ids []. Total wait start to publish = 74.921 s; trigger to publish = 14.340 s.
- Console log facts: starting incremental build; elapsed 00:00:01 waiting for the EXE build slot (single EXE build exclusivity); slot acquired; elapsed 00:00:02 preparing build; elapsed 00:00:14 "[HOT RELOAD] optional presentation DLL failed (build_game_dll.py exited with code 1, 12.049s); continuing with the EXE build" (line 771719); elapsed 00:00:15 compiling 0/45 [CXX] src\\host\\window-host-fallback.cpp; elapsed 00:00:39 [CXX] src\\network\\server.cpp; elapsed 00:00:57 [SKIP] src\\network\\udp-echo.cpp; elapsed 00:00:58 BUILD DETAIL "compiling 3/45 [CXX] src\\host\\game-state-bridge-legacy.cpp" (line 771843, the detail captured in the wait issue); elapsed 00:01:08 [SKIP] src\\host\\host-badconn-fallback.cpp; elapsed 00:01:09 [LINK] mimita.exe reason=object_set_changed; BUILD SUCCESS (line 771916) Compiled: 4 Skipped: 83 Time: 69.08 sec; "[DEV] published build 2026-12-15T03:40:54.990869Z" (line 771964). At the 60.581 s trigger the build was compiling, linked about 8.5 s later and published 14.34 s later: genuine progress, not a stalled builder.
- Resource sidecar: mean host CPU 87.379%, peak 100.0%, minimum available memory 1,238,667,264 B (~1.15 GiB); unavailable_fields matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics; runtime_alignment status unavailable/unavailable/unverified (reason fresh_server_and_client_journal_evidence_not_matched); runtime_context run_id 20261214_192338 reported_mode vehicle_freeplay. Direct observations only; association not causation; unavailable fields are unknown, not zero.
- Policy/observation note: the flat 60 s wait budget fired 14.34 s before a healthy EXE build finished. The attempt spent 12.049 s in the fail-open optional presentation-DLL helper before continuing (pre-existing issue-ae248907f1f1), plus the 45-TU compile phase; the budget/identity policy is tracked on issue-9a4503f6ed68. No code fix is claimed by this review.

3) build_resource_gaps and evidence-gap review
- brain_check.build_resource_gaps lists 3 gap_keys in state completed: build-resource-sampling:game-dll-20261215T073921341220Z-a5333d, :game-dll-20261215T064734226571Z-ecaec0, :game-dll-20261215T064350555223Z-35b008. All three are already documented on issue-b9edd402e658 (positive control: issue doc contains game-dll-20261215T073921341220Z-a5333d); checked and not duplicated here.
- The waited EXE attempt sidecar has the same unavailable-field pattern (matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics); missing sample is unknown, not zero. Pattern remains tracked on issue-b9edd402e658; no new gap_key duplicated.

4) Recurrences and dedup
- No occurrence appended to issue-4611062ade7b itself: this wait_id is new; sibling wait issues are separate wait_ids, not duplicates of this wait occurrence.
- Defect occurrence appends made to existing canonical issues (no duplicate wait issue created): issue-9a4503f6ed68 (stale/incomplete wait build identity and flat 60 s budget crossing on healthy EXE build exe-build-20261214T223940-1863d6a7), issue-84c584957e65 (late/duplicate over-budget reviewer wake dispatch for wake-e0d5c978394e), issue-6e2d7b91e7d9 (missing dev-loop wait journal events for issue-4611062ade7b), issue-ae248907f1f1 (12.049 s failing optional presentation DLL inside this 75.151 s EXE build). No occurrence appended to issue-6e08d89b55e3 because the reason field was readable here.
- User context: 1 linked message (ctx-697851cb423f) is this wake prompt itself; no user requirement is being asked to repeat.

Assessment
- Genuine over-budget wait during a real successful EXE build (artifact 2026-12-15T03:40:54.990869Z, source generation 17, published ~14.34 s after trigger), not a stalled builder. Acceptance partially met: issue record fields present and one reviewer wake queued once, but evidence build_id is the prior published artifact (attempt id absent), dev-loop wait journal events are absent, and the reviewer wake was dispatched ~5 h 27 m late and launched twice. No source/config edit, no build request, no test run, no claim, no behavior proof claimed.
- Open-defect links: issue-9a4503f6ed68 (wait build identity and flat 60 s budget policy), issue-6e2d7b91e7d9 (missing dev-loop wait journal events), issue-84c584957e65 (late/duplicate reviewer wake dispatch), issue-ae248907f1f1 (failing optional presentation-DLL phase), issue-b9edd402e658 (resource sampling gaps).
- Unknowns: whether the failing presentation-DLL phase or host pressure (mean 87.379% CPU, min ~1.15 GiB free) contributed to the build crossing 60 s, since no note expectation was recorded and no matched prebuild baseline exists; attribution of the 133 daemon request-file access-denied/in-use errors across daemon PIDs.
