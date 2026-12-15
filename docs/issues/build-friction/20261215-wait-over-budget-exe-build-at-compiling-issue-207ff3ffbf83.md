# issue-207ff3ffbf83: Wait over budget: exe-build at compiling

## Human report (verbatim, immutable)

> exe-build wait at compiling exceeded the wait budget


## User context

### 2026-12-15T09:39:23.496Z — opencode

<!-- user-context:ctx-e7edcc811c31 -->
Context: `ctx-e7edcc811c31`
Source reference: `ses_d86edd61bffeFrag03483EoD4a:msg_2791229f70018JfxBzN9EAV1IW`

> MiMITA agent-wake wake-f0d5243378eb | agent build-wait-reviewer | issue issue-207ff3ffbf83 | task: Review build/test wait issue issue-207ff3ffbf83. The wait is exe-build at stage compiling, elapsed 60.214s, wait_id exe-build:74:2026-12-15T06:19:37.865Z. Do... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-15T06-20-41.797Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-f0d5243378eb
> Coordination agent: build-wait-reviewer
> Issue: issue-207ff3ffbf83
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-207ff3ffbf83 --agent build-wait-reviewer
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
> Review build/test wait issue issue-207ff3ffbf83. The wait is exe-build at stage compiling, elapsed 60.214s, wait_id exe-build:74:2026-12-15T06:19:37.865Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-15T09:49:30.992Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Wake: wake-f0d5243378eb; session ses_d86edd61bffeFrag03483EoD4a. Read-only review of wait occurrence exe-build:74:2026-12-15T06:19:37.865Z. Verdict: confirmed-with-open-defects. The wait was a real 60 s budget trigger during a healthy, progressing EXE build attempt exe-build-20261215T011937-fb9a4616 that succeeded and published artifact 2026-12-15T06:21:01.501011Z (source generation 74) 23.422 s after the trigger, not a stalled builder. The issue record, single wait_id issue, and single queued reviewer wake exist; dev-loop wait journal events are present this time. Open defects: stale/incomplete build identity in evidence, 0/0 progress counter in the reason, and reviewer wake dispatched ~3 h 19 m late with four wake.launched events for one wait. No source/config edit, no build request, no test run, no claim, no behavior proof claimed.

1) Acceptance check (issue-207ff3ffbf83)
- MET: wait_id exe-build:74:2026-12-15T06:19:37.865Z; kind exe-build; stage compiling; reason "compiling 0/0 [CXX] src\network\server.cpp"; elapsed_seconds 60.214 vs budget_seconds 60.0; started_utc 2026-12-15T06:19:37.865Z; generation 74; source_generation 74; request_ids []; paths devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py. Issue readiness ready=true score=10 missing=[]; reproduction/expected_behavior/acceptance/paths/proof_expectation present. Trigger = started_utc + elapsed_seconds = 2026-12-15T06:20:38.079Z; coord.issue.opened 2026-12-15T06:20:38.986Z (issue created 06:20:38.962Z, +0.883 s after trigger); wake request file created 06:20:41.797Z; wake.queued 06:20:41.801Z (+2.839 s after issue creation; +63.722 s after wait start).
- MET: exactly one build-friction issue exists for this wait_id (searched docs/issues for the wait_id: only issue-207ff3ffbf83; no duplicate wait issue created). Sibling wait issues are separate wait_ids. Only one wake references issue-207ff3ffbf83: wake-f0d5243378eb.
- PARTIAL: build/run identity in evidence is stale/incomplete. evidence.build_id 2026-12-15T03:40:54.990869Z matches the prior published EXE artifact in .dev/builds/2026-12-15T03-40-54.990869Z/build-identity.json (build_id 2026-12-15T03:40:54.990869Z:bce1664e3573545f32a2f6b96f10b797d9c6902062ff38e8ba81b0ab567865a3) and logs/2026-12-15/20261215_044935/run.json, not the in-flight attempt. The in-flight attempt exe-build-20261215T011937-fb9a4616 published artifact/build_id 2026-12-15T06:21:01.501011Z:b850c77642a9a9996aefff1cfbeb49056aa608a254bf196113e63bcab8a2b5d3, source_generation 74, and is absent from evidence. evidence.generation/source_generation 74 match the active dev-loop generation. No run_id applies (build wait). request_ids [] matches artifact identity request_ids []. Same defect tracked by issue-9a4503f6ed68 (check_wait_budget reads self.latest_build, updated only after success).
- MET / did not recur: dev-loop.wait.over_budget and dev-loop.wait.reviewer-wake records exist for this wait_id in logs/2026-12-15/20261215_044935/dev-loop/events.jsonl lines 302 (06:20:43.640Z created true) and 301 (06:20:43.637Z queued true adapter codex launch_error empty). Positive contrast to the earlier missing-journal-event occurrences tracked on issue-6e2d7b91e7d9; journal half of proof_expectation is present here.
- PARTIAL: wake queued exactly once but dispatched late and launched four times. Queue-to-first-launch 11,486.570 s (~3 h 11 m 26.6 s); queue-to-final-launch 11,921.199 s (~3 h 18 m 41.2 s); wait-start-to-final-launch 11,985.135 s (~3 h 19 m 45.1 s); first-to-final launch 434.629 s. Details in section 4 and appended to issue-84c584957e65.
- OBSERVATION (reason readable but counter missing): evidence.reason is a structured progress detail from dev-loop._record_build_progress, not the raw 240-char game-build worker tail (raw-truncated defect on issue-6e08d89b55e3 did not recur). However its counter reads 0/0: build.py progress_current and _record_worker_sample call write_progress("compiling", ...) without compiled/total, overwriting build/progress.json, and dev-loop._record_build_progress defaults missing counts to 0. This is the exe-build 0/0 variant already noted on issue-6e08d89b55e3 (~line 581); occurrence appended there, no duplicate issue created.

2) Waited-on EXE build facts (.dev/build-timings/exe-build-20261215T011937-fb9a4616.resource.json/.jsonl; .dev/builds/2026-12-15T06-21-01.501011Z/build-identity.json; logs/2026-12-15/20261215_044935/dev-loop/events.jsonl lines 299-306)
- Attempt id exe-build-20261215T011937-fb9a4616; started 06:19:37.865Z (resource capture started 06:19:37.960Z), completed 06:21:01.837Z. Artifact published 06:21:01.501011Z, build_id 2026-12-15T06:21:01.501011Z:b850c77642a9a9996aefff1cfbeb49056aa608a254bf196113e63bcab8a2b5d3, source_generation 74, build_mode debug, source_at_build_start/source_at_publish revision e208ac17758529ac471c8e1fa29256206b90975d dirty=true worktree_sha256 33a450ac8dba222f91a49cd6dbd6d231139fa1b39c98ce3fd20360a4bda278e6, source_changed_during_build false, request_ids []. Total duration 83.8798 s (worker timing: setup 0.019 s, build_script 79.897 s, post_build_processing 3.878 s, artifact_validation 0.067 s, artifact_publish 0.33 s, source_identity publish 3.423 s). At the 60.214 s trigger the attempt was still compiling (stage compiling, reason src\network\server.cpp); publish followed 23.422 s later (wait start to publish 83.636 s). Genuine progressing build, not a stalled builder.
- Nearby control events: logs/.../dev-loop/events.jsonl lines 299-300 accepted agent-build request id 2026-12-15T06:19:35.391Z-b85caa08 ("agent build build-request-2b7e41c55e0c queued") at 06:19:36.008Z and launch request 2026-12-15T06:19:37.399Z-baff0449 at 06:19:37.445Z; EXE attempt started 06:19:37.865Z. Coordination log shows build-request-2b7e41c55e0c (issue-a892256f441c) expected_seconds=360, approved auto:peers_idle at 06:19:27.222Z. Flat 60 s budget fired despite that expected budget; no build note was attached to this EXE attempt. Policy/identity defect tracked on issue-9a4503f6ed68.
- Resource sidecar .dev/build-timings/exe-build-20261215T011937-fb9a4616.resource.json: status captured, sample_count 80 @1 s over 83.877 s, errors=[], mean host CPU 98.427%, peak host CPU 100.0%, minimum available memory 1,086,754,816 B (~1.01 GiB); runtime_alignment status unavailable (pair_alignment_status unavailable, mode_verification_status unverified, same_run_server_client false, reason fresh_server_and_client_journal_evidence_not_matched); unavailable_fields matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics. Direct observations only; association not causation; missing fields are unknown, not zero.

3) build_resource_gaps and evidence-gap review
- brain_check.build_resource_gaps lists 3 gap_keys in state completed: build-resource-sampling:game-dll-20261215T073921341220Z-a5333d, :game-dll-20261215T064734226571Z-ecaec0, :game-dll-20261215T064350555223Z-35b008. All three are already documented on issue-b9edd402e658 (and cross-referenced on issue-136d4553ff92); checked and not duplicated here.
- The waited EXE attempt sidecar has the same unavailable-field pattern (matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics); no exe gap_key is listed in brain_check for it. Pattern remains tracked on issue-b9edd402e658; no new gap_key duplicated and no pressure cause inferred.

4) Wake dispatch occurrence (wake-f0d5243378eb, issue-207ff3ffbf83)
- wake.queued 2026-12-15T06:20:41.801Z (agent build-wait-reviewer, condition manual); one request file .dev/agent-wake/requests/wake-f0d5243378eb.json created_utc 06:20:41.797Z; request attempts=2, defer_seconds=11918, child_pid 34320, follower_pid 13104, session_id ses_d86edd61bffeFrag03483EoD4a, status launched.
- 48 wake.deferred events 06:20:43.524Z to 09:32:59.065Z: 18 build_in_progress:batch_build_pending, 8 build_in_progress:game_dll_building, 6 build_in_progress:batch_build_active, 16 wake_quota. 167 wake.daemon.error events on wake-f0d5243378eb.json.tmp/.json: WinError 5 access denied 81, Errno 13 permission denied 52, WinError 32 in use 34; daemon PIDs 772:44, 2440:32, 26100:50, 29412:28, 5052:3, 18392:10.
- Overrides: 09:32:08.300Z pid 29412 (defer_override:resource_pressure:ram:1844mb, age 11486.5 s); 09:32:08.316Z pid 26100 (ram:1843mb, age 11486.5 s); 09:39:22.954Z pid 18392 (ram:1532mb, age 11921.2 s).
- Three wake.claimed(codex) at 09:32:08.312/.326/.334Z (pids 29412, 26100, 2440) and three wake.launched(codex) at 09:32:08.371/.372/.444Z (pids 31064, 33576, 3596). wake.retry to opencode 09:32:57.176Z (pid 5052). Final override 09:39:22.954Z -> wake.adapter opencode 09:39:22.973Z -> wake.claimed(opencode) 09:39:22.977Z -> wake.launched(opencode) 09:39:23.000Z pid 34320; wake.session 09:39:23.811Z; wake.session.opened 09:39:24.242Z (session ses_d86edd61bffeFrag03483EoD4a, attempts=1). Four wake.launched events for one wait_id and one opencode session observed; exactly-once queue held, exactly-one-launch and <=5 min dispatch target failed. Same defect tracked by issue-84c584957e65; occurrence appended there.

5) Recurrences and dedup
- No occurrence appended to issue-207ff3ffbf83 itself before this review; this wait_id is new, no duplicate wait issue created.
- Defect occurrence appends made to existing canonical issues: issue-9a4503f6ed68 (stale build identity and flat 60 s budget crossing on healthy EXE build exe-build-20261215T011937-fb9a4616), issue-84c584957e65 (late/multiple launch wake dispatch for wake-f0d5243378eb), issue-6e08d89b55e3 (exe-build 0/0 counter in wait reason), issue-6e2d7b91e7d9 (evidence that wait journal events were present for this occurrence; defect did not recur here).
- User context: 1 linked message (ctx-e7edcc811c31) is this wake prompt itself; no user requirement is being asked to repeat.

Assessment
- Genuine over-budget wait during a healthy successful EXE build attempt exe-build-20261215T011937-fb9a4616 (artifact 2026-12-15T06:21:01.501011Z, generation 74, published 23.422 s after trigger), not a stalled builder. Acceptance partially met: issue record fields present, one issue per wait_id, one reviewer wake queued once, and dev-loop wait journal events present; evidence build_id is the prior published artifact (attempt id absent), reason counter is 0/0, and the reviewer wake was dispatched ~3 h 19 m late with four wake.launched events. No source/config edit, no build request, no test run, no claim, no behavior proof claimed.
- Open-defect links: issue-9a4503f6ed68 (wait build identity and flat 60 s budget policy), issue-6e08d89b55e3 (0/0 wait reason counter variant), issue-84c584957e65 (late/duplicate reviewer wake dispatch), issue-6e2d7b91e7d9 (wait journal missing-event defect not reproduced here), issue-b9edd402e658 (resource sampling unavailable fields).
- Unknowns: whether host pressure observed in the sidecar (mean 98.427% CPU, peak 100%, min ~1.01 GiB free) contributed to the 83.88 s build crossing 60 s, since no matched prebuild baseline or host commit-charge/limit exists; attribution of the 167 daemon request-file access-denied/in-use errors across six daemon PIDs; whether the three codex launches produced failed codex attempts before wake.retry to opencode (no codex session ID was recorded for this wake; only one opencode session opened).
