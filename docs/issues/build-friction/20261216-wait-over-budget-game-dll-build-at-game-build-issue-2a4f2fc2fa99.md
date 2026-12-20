# issue-2a4f2fc2fa99: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-19T18:37:06.608Z — opencode

<!-- user-context:ctx-03c7a1fc0338 -->
Context: `ctx-03c7a1fc0338`
Source reference: `ses_d70681af4ffeND3vXmiYneaNMr:msg_28f97e531001mXUHGcxQYrdxk5`

> MiMITA agent-wake wake-6c283e81c703 | agent build-wait-reviewer | issue issue-2a4f2fc2fa99 | task: Review build/test wait issue issue-2a4f2fc2fa99. The wait is game-dll-build at stage game_build, elapsed 60.853s, wait_id game-dll-build:2026-12-16T01:19:07.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-16T01-20-09.057Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-6c283e81c703
> Coordination agent: build-wait-reviewer
> Issue: issue-2a4f2fc2fa99
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-2a4f2fc2fa99 --agent build-wait-reviewer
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
> Review build/test wait issue issue-2a4f2fc2fa99. The wait is game-dll-build at stage game_build, elapsed 60.853s, wait_id game-dll-build:2026-12-16T01:19:07.173Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-true-positive-wait; identity-stale-reason-readable; wake-queued-once-late-three-launch; dev-loop-journal-pruned; gap-12ed63-appended)

### 2026-12-19T18:50:53.438Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer. Wake: wake-6c283e81c703 (session ses_d70681af4ffeND3vXmiYneaNMr; queued 2026-12-16T01:20:09.061Z, first launched codex 2026-12-19T10:16:13.240Z pid 6380, second launched codex 18:11:23.776Z pid 25140, final launched opencode 18:37:05.877Z pid 3352). Read-only review of wait occurrence game-dll-build:2026-12-16T01:19:07.173Z. Verdict: confirmed-true-positive-wait; identity-stale-reason-readable; wake-queued-once-late-three-launch; dev-loop-journal-pruned; gap-12ed63-appended.

The wait was a real 60 s budget trigger during a progressing whole-game DLL build attempt game-dll-20261216T011907735022Z-661c00 (request build-request-cd5a4b514487, issue-0e45626f7eda); the attempt published generation 1305 at 2026-12-16T01:20:53.311Z, 45.285 s after the trigger, ~105.4-105.6 s total against expected_seconds 120. The issue record fields are present and exactly one wait issue and one queued reviewer wake exist. Open defects: stale/incomplete build identity, no retained dev-loop wait journal events (logs pruned), and a reviewer wake queued once but dispatched ~89.3 h late with three wake.launched events and 253 daemon request-file errors. No source/config edit, no build, no test run, no claim, no fix, no behavior proof claimed.

1) Acceptance check (issue-2a4f2fc2fa99)
- MET: wait_id game-dll-build:2026-12-16T01:19:07.173Z; kind game-dll-build; stage game_build; budget_seconds 60.0; elapsed_seconds 60.853; started_utc 2026-12-16T01:19:07.173Z; trigger ~2026-12-16T01:20:08.026Z; source_generation 233; request_ids [build-request-cd5a4b514487]. Readiness ready=true score=10 missing=[]; reproduction, expected_behavior, acceptance, paths, proof_expectation are present. Paths: devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py.
- MET: exactly one build-friction issue exists for this wait_id (docs search returned only this issue doc; no second wait_id issue). Issue created 2026-12-16T01:20:08.162Z, 0.136 s after trigger. No duplicate wait issue created.
- MET: exactly one reviewer wake was queued for this occurrence: wake.queued 2026-12-16T01:20:09.061Z (agent build-wait-reviewer, issue issue-2a4f2fc2fa99, condition manual; 1.035 s after trigger). One request file .dev/agent-wake/requests/wake-6c283e81c703.json; no other request file references this issue. Exactly-once queue held.
- MET: evidence.reason is readable and not a raw truncated tail: '[GAME BUILD] revision=df5599b5b55e5bf9211e3e18415f5acc626e4e30ea8ca26bc407cb7ae217e02d sources=761 jobs=2 priority=below_normal cache=build\game\objects\efd78c1734aaf4da seeded=0 policy=auto cpu=69.23 ram_mb=3193.6', matching .dev/dev-loop-console.log line 1528822. The raw-truncated-reason defect in issue-6e08d89b55e3 did not reproduce.
- DEFECT/PARTIAL: build identity is stale/incomplete. evidence.build_id 2026-12-15T15:49:16.422206Z is the runtime EXE artifact_id (console RUNTIME BUILD/latest-id 2026-12-15T15:49:16.422206Z:b72fd6d5...; line 1523340), not the in-flight DLL attempt. evidence.generation 1304 is the previously published DLL (post-build verification previous_generation 1304); worker progress rows for this attempt carry generation 1305, source_generation 233, revision df5599b5b55e5bf9211e3e18415f5acc626e4e30ea8ca26bc407cb7ae217e02d and build_attempt_id game-dll-20261216T011907735022Z-661c00 (console lines 1528584/1529634). The attempt id and structured build_attempt_id are absent from evidence; no run_id applies (build wait). Cause: devscripts/dev-loop.py check_wait_budget reads self.latest_build and self.game_build_generation. Same defect class as issue-9a4503f6ed68 (occurrence appended, review 1243).
- MISSING/UNKNOWN: no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record is retained for this wait_id or issue id. logs/2026-12-16 does not exist (retained run logs start 2026-12-17) and the postmortem .dev/build-timings/game-dll-20261216T011907735022Z-661c00.* is pruned. Unknown whether wait journal rows were written before pruning or never written; no recurrence entry claimed on issue-6e2d7b91e7d9.
- FAIL/PARTIAL: wake dispatch was ~89.3 h late and launched three times (section 3). Owner issue-84c584957e65 occurrence appended (review 1244).

2) Waited-on build facts (retained console/coord/post-build verification/changelog; original postmortem pruned)
- Request build-request-cd5a4b514487: agent creative-c02-agent3, kind integration, priority normal, issue issue-0e45626f7eda, expected_seconds 120, why 'C02 bounded Lua called-event aggregation fix after gen1304 runtime scenario showed 1238 called events in 45s; incremental 1-file rebuild for runtime reverification', paths src/luau/luau-script-host.cpp, config/hot-reload/packet-ledger.json. Requested 2026-12-16T01:17:50.575Z, auto-approved auto:peers_idle 01:17:50.929Z, queued 01:19:07.169Z, building 01:19:07.340Z, published generation 1305 01:20:53.311Z (lifecycle 182.754 s). Request build-request-fa2aa1dc2d39 was folded in as same_snapshot_in_flight at 01:18:46.750Z.
- Attempt game-dll-20261216T011907735022Z-661c00: started 2026-12-16T01:19:07.735Z, published generation 1305 at 01:20:53.311Z (105.576 s wall; changelog 20261216_0025 reports postmortem total 105.386 s: compiled=3, skipped=759, compile 66.673 s incl luau-script-host.cpp 65.46 s and replay-capture.cpp 61.72 s, link 4.757 s, under expected 120 s). Post-build verification .dev/post-build-verification/game-dll-20261216T011907735022Z-661c00.json passed at 2026-12-16T01:21:14.438Z (client/server generation 1305, rocketgpu, gameplay_probe_ok true, failures []).
- At trigger 01:20:08.026Z the build was ~60.3 s into a ~105.6 s compile; the reason line reports sources=761 jobs=2 priority=below_normal cpu=69.23 ram_mb=3193.6, and it published successfully 45.285 s later. Real over-budget trigger on a progressing builder, not a stall; however the flat 60 s budget is shorter than the single TU compile time (luau-script-host.cpp 65.46 s), so the threshold structurally fires on ordinary whole-game builds. Budget/identity policy remains tracked on issue-9a4503f6ed68.

3) Wake dispatch facts (.dev/agent-wake/events.jsonl and requests/wake-6c283e81c703.json)
- One wake.queued at 2026-12-16T01:20:09.061Z. 700 wake.deferred rows 2026-12-16T01:20:10.405Z to 2026-12-19T18:35:04.396Z: 513 build_in_progress:batch_build_pending, 171 build_in_progress:game_dll_building, 12 wake_quota, 3 build_in_progress:batch_build_active, 1 build_in_progress:game_dll_progress_active; plus one wake.deferred.override 2026-12-19T10:16:12.569Z (defer_override:resource_pressure:ram:2534mb) from PID 12440. Build-gate deferral is non-overridable at devscripts/agent-wake.py:192-193.
- 253 wake.daemon.error rows 2026-12-16T20:15:19.929Z to 2026-12-19T18:35:00.590Z referencing requests/wake-6c283e81c703.json(.tmp) across daemon PIDs 9492, 28288, 27708, 2424, 12440, 28604, 7620: Errno 13 permission denied=150, WinError 32 in use=84, WinError 5 access denied=15, WinError 2 not found=4.
- Three wake.launched events for one queued wake: first wake.claimed(codex) 2026-12-19T10:16:12.687Z PID 12440 -> wake.launched(codex) 10:16:13.240Z pid 6380 (codex log 2026-12-16T01-20-09.057Z shows models-cache 'unknown variant max' and unknown model gpt-6-luna); second wake.claimed(codex) 18:11:23.608Z PID 12440 -> wake.launched(codex) 18:11:23.776Z pid 25140 -> wake.retry(opencode) 18:12:22.809Z PID 7620; final wake.adapter(opencode) 18:37:05.844Z -> wake.claimed(opencode) 18:37:05.848Z -> wake.launched(opencode) 18:37:05.877Z pid 3352 -> wake.session 18:37:08.536Z/.578Z -> wake.session.opened 18:37:09.320Z attempts 1. Request file status launched, attempts=2, defer_seconds=321414, session ses_d70681af4ffeND3vXmiYneaNMr.
- Queue-to-first-launch 291364.179 s (~80 h 56 m 4 s); queue-to-final-launch 321416.816 s (~89 h 17 m 0 s); wait-start-to-final-launch 321478.704 s (~89 h 17 m 59 s); first-to-final-launch 30052.637 s (~8 h 20 m 53 s). Exactly-once queue held; launch-once and <=5 min dispatch targets failed. Root-cause occurrence evidence appended to issue-07fe45ff3966 (suggestion + issue-linked message msg-f3605bc201d9).

4) Evidence-gap check
- brain_check.build_resource_gaps listed three gap_keys during this activation: build-resource-sampling:game-dll-20261219T183500666958Z-12ed63 (completed 18:37:02.584Z), :game-dll-20261219T182328095605Z-9870e5, :game-dll-20261219T181223913482Z-1207d9. The latter two were already appended once in the sibling review's evidence-gap review 1237 on issue-b9edd402e658 and are not duplicated here.
- New key 12ed63 was absent from issue list/reviews/docs and coordinator events; it was appended once as evidence-gap review 1245 on issue-b9edd402e658 with sidecar observations, plus issue-linked message msg-b23d452edcd8. Attempt game-dll-20261219T183500666958Z-12ed63: success=true, generation 1397, source_generation 4, total 121.906 s, worker 114.704 s, request_ids ['2026-12-19T18:34:59.864Z-5fa8439d:mode3:game'], completed 18:37:02.584Z. Sidecar .dev/build-timings/game-dll-20261219T183500666958Z-12ed63.resource.json: status=captured, errors=[], 113 samples over 121.89 s, mean/peak host CPU 73.805%/89.9%, minimum available memory 2,401,013,760 B (~2.24 GiB); unavailable_fields matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics; runtime_alignment unavailable (fresh_server_and_client_journal_evidence_not_matched). Missing samples remain unknown, not zero; no host-pressure cause inferred.

5) User context and recurrence links
- User context recurrence: 1 linked message (ctx-03c7a1fc0338) is this wake prompt itself; no user requirement is being asked to repeat.
- Occurrences appended to issue-9a4503f6ed68 (stale wait identity + flat 60 s budget, review 1243) and issue-84c584957e65 (late/three-launch reviewer wake dispatch, review 1244); queue/daemon evidence suggestion + issue-linked message on issue-07fe45ff3966 (msg-f3605bc201d9). No entry added to issue-6e08d89b55e3 (reason defect did not reproduce) or issue-6e2d7b91e7d9 (journal absence is retention/pruning, unknown whether dropped). No duplicate wait issue created. Sibling issue-00705d54965f (wait game-dll-build:2026-12-16T00:30:52.659Z) and issue-79bf94439826 (wait game-dll-build:2026-12-16T01:22:20.223Z) are separate wait_ids/requests, not duplicates.

Assessment
- Genuine over-budget wait during a progressing whole-game DLL build (761 sources, jobs=2, cpu=69.23%) that succeeded and published generation 1305 45.285 s after the trigger; not a stalled builder. Acceptance partially met: issue record fields and exactly-one issue/queued wake exist; build_id/generation are stale, attempt id is absent, dev-loop wait journal is pruned/unavailable, and the reviewer wake was dispatched ~89 h 17 min late with three launches and 253 daemon errors. No source/config edits, no build, no test run, no claim or fix; no behavior proof claimed. Unknowns: whether wait journal rows were written before pruning; exact dispatch sequence cause beyond duplicate-daemon/gate deferral evidence.
