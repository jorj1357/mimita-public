# issue-00705d54965f: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-19T18:11:21.691Z — opencode

<!-- user-context:ctx-a7b9c5889b4b -->
Context: `ctx-a7b9c5889b4b`
Source reference: `ses_d707faea1ffeimtuUQJ062M0gj:msg_28f80522f001oVORb7WOosysy7`

> MiMITA agent-wake wake-e810528798a6 | agent build-wait-reviewer | issue issue-00705d54965f | task: Review build/test wait issue issue-00705d54965f. The wait is game-dll-build at stage game_build, elapsed 60.101s, wait_id game-dll-build:2026-12-16T00:30:52.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-16T00-31-54.371Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-e810528798a6
> Coordination agent: build-wait-reviewer
> Issue: issue-00705d54965f
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-00705d54965f --agent build-wait-reviewer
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
> Review build/test wait issue issue-00705d54965f. The wait is game-dll-build at stage game_build, elapsed 60.101s, wait_id game-dll-build:2026-12-16T00:30:52.659Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-true-positive-wait; identity-stale-reason-readable; wake-queued-once-late-two-launch; dev-loop-journal-pruned; gap-keys-appended)

### 2026-12-19T18:25:33.224Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer. Wake: wake-e810528798a6 (session ses_d707faea1ffeimtuUQJ062M0gj; queued 2026-12-16T00:31:54.375Z, first launched codex 2026-12-19T10:16:12.540Z pid 27432, retried to opencode 10:17:06.246Z, final launched opencode 2026-12-19T18:11:20.728Z pid 29380). Read-only review of wait occurrence game-dll-build:2026-12-16T00:30:52.659Z. Verdict: confirmed-true-positive-wait; identity-stale-reason-readable; wake-queued-once-late-two-launch; dev-loop-journal-pruned; gap-keys-appended.

The wait was a real 60 s budget trigger during a progressing whole-game DLL build attempt game-dll-20261216T003053480757Z-71ee4d (request build-request-3eb2d2ebd130, issue-09ac398deea2); the attempt later failed at compile in src/luau/luau-script-host.cpp after 638.144s. The issue record fields are present and exactly one wait issue and one queued reviewer wake exist. Open defects: stale/incomplete build identity, no retained dev-loop wait journal events (run logs pruned), and a reviewer wake queued once but dispatched ~89.6 h late with two wake.launched events and 2807 daemon request-file errors. No source/config edit, no build, no test run, no claim, no fix, no behavior proof claimed.

1) Acceptance check (issue-00705d54965f)
- MET: wait_id game-dll-build:2026-12-16T00:30:52.659Z; kind game-dll-build; stage game_build; budget_seconds 60.0; elapsed_seconds 60.101; started_utc 2026-12-16T00:30:52.659Z; trigger 2026-12-16T00:31:52.760Z; source_generation 209; request_ids [build-request-3eb2d2ebd130]. Readiness ready=true score=10 missing=[]; reproduction, expected_behavior, acceptance, paths, proof_expectation are present. Paths: devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py.
- MET: exactly one build-friction issue exists for this wait_id (CoordStore build-friction issue_list query returned only issue-00705d54965f; only one issue doc mentions the wait_id). Issue created 2026-12-16T00:31:52.946Z, 0.186 s after trigger. No duplicate wait issue created.
- MET: exactly one reviewer wake was queued for this occurrence: wake.queued 2026-12-16T00:31:54.375Z (agent build-wait-reviewer, issue issue-00705d54965f, condition manual; 1.615 s after trigger). One request file .dev/agent-wake/requests/wake-e810528798a6.json; no other request file references this issue. Exactly-once queue held.
- MET: evidence.reason is readable and not a raw truncated tail: '[GAME BUILD] revision=c5268d96e0ca225ddbbc33209df5c18581106ea33f14cfb8cb03d059357eb3b8 sources=760 jobs=1 priority=below_normal cache=build\game\objects\efd78c1734aaf4da seeded=0 policy=auto cpu=100.0 ram_mb=1603.0', matching dev-loop-console.log line 1497222. The raw-truncated-reason defect in issue-6e08d89b55e3 did not reproduce here.
- DEFECT/PARTIAL: build identity is stale/incomplete. evidence.build_id 2026-12-15T15:49:16.422206Z is the runtime EXE artifact_id (console RUNTIME BUILD/latest-id 2026-12-15T15:49:16.422206Z:b72fd6d5...), not the in-flight DLL attempt. evidence.generation 1299 is the previously published DLL (post-build verification game-dll-20261215T175226832269Z-4d0f94, build\game\generation-1299\game-g1299.dll, activated 2026-12-15T17:53:22.863Z); worker progress rows for this attempt carry generation 1303, source_generation 209, revision c5268d96e0ca.... The attempt id game-dll-20261216T003053480757Z-71ee4d and structured build_attempt_id are absent from evidence; no run_id applies (build wait). Cause: devscripts/dev-loop.py check_wait_budget reads self.latest_build and self.game_build_generation. Same defect class as issue-9a4503f6ed68 (occurrence appended).
- MISSING/UNKNOWN: no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists in any retained journal for this wait_id or issue id (scanned retained logs/**/events*.jsonl: 0 hits). The runtime run was 20261215_231602 (console manifest logs/2026-12-15/20261215_231602/run.json); logs/2026-12-15 and logs/2026-12-16 run directories are not retained (pruned; retained run logs start 2026-12-17). Unknown whether the wait events were never written or were pruned with the run directory; no recurrence entry claimed on issue-6e2d7b91e7d9.
- FAIL/PARTIAL: wake dispatch was ~89.6 h late and launched twice (section 3). Owner issue-84c584957e65 occurrence appended.

2) Waited-on build facts (secondary records: retained .dev/dev-loop-console.log and .dev/c08-board.json; original postmortem pruned)
- Request build-request-3eb2d2ebd130: agent opencode-creative-platform-agent4, issue issue-09ac398deea2, kind integration, expected_seconds 90, why 'C05 Stage 4 presentation-complete replay capture compile and runtime verification (source ownership unblocked)'; created 2026-12-16T00:30:44.596Z, building 00:30:52.846Z, failed updated 2026-12-16T00:43:01.037Z with wait_reason 'compile failed: 1 file(s) in 638.144s'.
- Dev-loop control accepted agent-build at 2026-12-16T00:30:52.224Z; GAME BUILD phase=building at 00:30:52.659Z generation=1299; manifest_snapshot started 00:30:53.990Z; manifest_validation completed 00:30:55.699Z (source_count 1386); source_snapshot started 00:30:56.003Z (strategy full_hardlink, fallback_reason 'unsupported snapshot overlay path: devscripts/quality/vehicle_control_arbiter_test.cpp'); codegen:packet_registry_codegen.py started 00:31:05.556Z completed 00:31:07.666Z; network_regression:test_packet_registry_codegen started 00:31:09.708Z; worker line [GAME BUILD] revision=c5268d96e0ca... sources=760 jobs=1 priority=below_normal cache=build\game\objects\efd78c1734aaf4da seeded=0 policy=auto cpu=100.0 ram_mb=1603.0 generation=1299 repeated at 00:31:36Z and through the trigger.
- At trigger 00:31:52.760Z the build was in phase=building with 1 job (host-saturated-aggressive-jobs), cpu=100%, ram_mb=1603.0, compiling 760 sources; it was progressing, not stalled. The attempt later failed: GAME BUILD compile error 'compile failed: 1 file(s) in 638.144s' with paths ['src/luau/luau-script-host.cpp'] (console line 1504712), [DEV GAME] failed line 1504736, request status failed at 00:43:01.037Z (~728 s after wait start; issue-09ac398deea2 attempt 1210 records first_error 'compile failed: 1 file(s) in 638.144s'). Original postmortem .dev/build-timings/game-dll-20261216T003053480757Z-71ee4d.* is pruned.
- Policy note: the flat 60 s budget fired during an active whole-game DLL build whose request expected_seconds was 90; the attempt ran a 638.144 s compile and failed at compile. This is a real over-budget/failed build, not a stalled builder; budget/identity policy remains tracked by issue-9a4503f6ed68.

3) Wake dispatch facts (.dev/agent-wake/events.jsonl and requests/wake-e810528798a6.json)
- One wake.queued at 2026-12-16T00:31:54.375Z; request file status launched, attempts=2, defer_seconds=322762, child_pid 29380, follower_pid 14264, session ses_d707faea1ffeimtuUQJ062M0gj.
- 689 wake.deferred rows 2026-12-16T00:31:55.851Z to 2026-12-19T18:09:47.233Z: 505 build_in_progress:batch_build_pending, 173 build_in_progress:game_dll_building, 9 wake_quota, 1 build_in_progress:game_dll_progress_active, 1 build_in_progress:batch_build_active. The build gate is non-overridable at devscripts/agent-wake.py:192-193 (max_defer_seconds=1800 overrides only resource-pressure deferrals).
- 2807 wake.daemon.error rows 2026-12-17T20:06:12.481Z to 2026-12-19T18:11:16.997Z on requests/wake-e810528798a6.json.tmp/.json across daemon PIDs 12440:1348, 2424:1239, 27708:97, 28288:85, 28604:35, 7620:3: Errno 13 permission denied 1532, WinError 32 in use 1196, WinError 5 access denied 50, WinError 2 not found 29.
- First override: two wake.deferred.override rows 2026-12-19T10:16:12.368Z/.374Z (defer_override:resource_pressure:ram:2534mb, age_seconds 294258.0) from daemon PIDs 12440 and 2424; wake.claimed(codex) 10:16:12.406Z pid 2424; wake.failed 10:16:12.407Z pid 12440 (WinError 32 rewriting request JSON); wake.launched(codex) 10:16:12.540Z pid 27432. Codex log .dev/agent-wake/logs/2026-12-16T00-31-54.371Z-build-wait-reviewer.log lines 21-58 show models-cache 'unknown variant max' and model_not_found for gpt-6-luna with a ChatGPT account; wake.retry to opencode 10:17:06.246Z.
- Final dispatch: wake.adapter(opencode) 2026-12-19T18:11:20.697Z -> wake.claimed(opencode) 18:11:20.700Z -> wake.launched(opencode) 18:11:20.728Z pid 29380 -> wake.session 18:11:23.119Z -> wake.session.opened 18:11:23.671Z.
- Queue-to-first-launch 294258.165 s (~81 h 44 m 18 s); queue-to-final-launch 322766.353 s (~89 h 39 m 26 s); wait-start-to-final-launch 322828.069 s (~89 h 40 m 28 s); first-to-final launch 28508.188 s (~7 h 55 m 8 s). Two wake.launched events for one wait_id: exactly-once queue held, exactly-one-launch and <=5 min dispatch target failed. Root-cause occurrence evidence appended to issue-84c584957e65 (late/duplicate dispatch) and issue-07fe45ff3966 (stale batch_pending/daemon file race/wake backlog).

4) Evidence-gap check
- brain_check.build_resource_gaps lists three new gap_keys for 2026-12-19 builds: build-resource-sampling:game-dll-20261219T181223913482Z-1207d9 (gen 1396, total 119.766 s, 107 samples), build-resource-sampling:game-dll-20261219T175911930011Z-d95d60 (gen 1395, total 595.781 s, 531 samples), build-resource-sampling:game-dll-20261219T172248045007Z-85e4d4 (gen 1394, total 205.39 s, 182 samples). Searched issue list/reviews and issue docs: no prior record. All three appended once as an evidence-gap review on issue-b9edd402e658 with sidecar observations, plus one issue-linked coordination message to all. All three have status=captured, errors=[], and unavailable matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics; missing fields are unknown, not zero, and no host-pressure cause is inferred.

5) Recurrence links
- Occurrences appended to issue-9a4503f6ed68 (stale wait identity + flat 60 s budget), issue-84c584957e65 (late/duplicate reviewer wake dispatch), and issue-07fe45ff3966 (queue/daemon/stale batch_pending evidence suggestion + issue-linked message). No occurrence entry added to issue-6e08d89b55e3 (reason defect did not reproduce) or issue-6e2d7b91e7d9 (journal absence is retention/pruning, unknown whether dropped). No duplicate wait issue created. Sibling issue-50a8b14e6a59 (wait game-dll-build:2026-12-16T00:48:22.786Z) is a separate wait_id/request, not a duplicate.

Assessment
- Genuine over-budget wait during a progressing whole-game DLL build (760 sources, jobs=1, cpu=100%) that failed later in compile on src/luau/luau-script-host.cpp after 638.144 s; not a stalled builder. Acceptance partially met: issue record fields and exactly-one issue/queued wake exist; build_id/generation are stale, attempt id is absent, dev-loop wait journal is pruned/unavailable, and the reviewer wake was dispatched ~89 h 40 min late with two launches and 2807 daemon errors. No source/config edits, no build, no test run, no claim or fix; no behavior proof claimed. Unknowns: whether wait journal rows were written before log pruning; compile-time cause of the 638.144 s failure; attribution of daemon file-lock errors beyond the duplicate-daemon race.
