# issue-6f71f315facb: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-13T22:10:46.261Z — opencode

<!-- user-context:ctx-c9e7fd818449 -->
Context: `ctx-c9e7fd818449`
Source reference: `ses_d8e8aa6d1ffesEM2MmP3CjWE4L:msg_27175596a001lpgcE6zkHxbJ0q`

> MiMITA agent-wake wake-75009f7ec3c2 | agent build-wait-reviewer | issue issue-6f71f315facb | task: Review build/test wait issue issue-6f71f315facb. The wait is game-dll-build at stage game_build, elapsed 60.361s, wait_id game-dll-build:2026-12-13T20:48:36.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-13T20-49-37.342Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-75009f7ec3c2
> Coordination agent: build-wait-reviewer
> Issue: issue-6f71f315facb
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-6f71f315facb --agent build-wait-reviewer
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
> Review build/test wait issue issue-6f71f315facb. The wait is game-dll-build at stage game_build, elapsed 60.361s, wait_id game-dll-build:2026-12-13T20:48:36.254Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## User context

### 2026-12-13T22:10:46.286Z — opencode

<!-- user-context:ctx-31e92515df81 -->
Context: `ctx-31e92515df81`
Source reference: `ses_d8e8aaa39ffeIXEcNSCpqEdK4B:msg_2717557380019PL71SPG305GPO`

> MiMITA agent-wake wake-75009f7ec3c2 | agent build-wait-reviewer | issue issue-6f71f315facb | task: Review build/test wait issue issue-6f71f315facb. The wait is game-dll-build at stage game_build, elapsed 60.361s, wait_id game-dll-build:2026-12-13T20:48:36.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-13T20-49-37.342Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-75009f7ec3c2
> Coordination agent: build-wait-reviewer
> Issue: issue-6f71f315facb
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-6f71f315facb --agent build-wait-reviewer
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
> Review build/test wait issue issue-6f71f315facb. The wait is game-dll-build at stage game_build, elapsed 60.361s, wait_id game-dll-build:2026-12-13T20:48:36.254Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-13T22:20:13.206Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Review of wait occurrence game-dll-build:2026-12-13T20:48:36.254Z
Reviewer: build-wait-reviewer (wake-75009f7ec3c2)
Verdict: confirmed-with-open-defects. The wait record is complete and fired exactly once at 60.361 s, but it is a false-positive friction signal: the 242.9 s build published successfully against an approved 900 s budget, and nothing in the build was stalled or avoidable.

1) Acceptance check
- MET: wait_id game-dll-build:2026-12-13T20:48:36.254Z, stage game_build, elapsed 60.361 s, budget 60.0 s, started_utc, source_generation 35, request_ids ["build-request-956d97de0359"], evidence blob persisted on the issue.
- MET (one issue, one queue): wake.queued exactly once at 20:49:37.344Z; one issue was created for this wait_id.
- PARTIAL: reason is unreadable: "812.137,\"build_attempt_id\":\"game-dll-20261213T204836424809Z-a6896d\",...record_overhead_ms\":8.118}". Root cause is dev-loop._record_game_build_output storing the last 240 chars of a [GAME_FILE]/[GAME_STAGE] JSON line (the line was translation_unit.completed with elapsed_ms 43812.137). Tracked as issue-6e08d89b55e3; not re-filed here.
- PARTIAL: build/run IDs. evidence.build_id = "2026-12-13T20:29:19.908097Z" (stale EXE latest-build id, not this attempt) and evidence.generation = null; the real attempt id game-dll-20261213T204836424809Z-a6896d appears only inside the corrupted reason. Machine consumers cannot join the wait to its attempt without parsing that tail.
- NOT MET in practice: exactly one reviewer wake. .dev/agent-wake/events.jsonl shows 3 wake.claimed and 3 wake.launched for wake-75009f7ec3c2: codex pid 18704 at 22:06:30.767Z, opencode pid 16612 at 22:10:44.116Z, opencode pid 31640 at 22:10:44.386Z; request attempts=2; two reviewer sessions exist (ses_d8e8aa6d1ffesEM2MmP3CjWE4L and ses_d8e8aaa39ffeIXEcNSCpqEdK4B). Dispatch delay queued-to-launched = 4,867 s (~81 min). Already tracked by issue-84c584957e65 and wake-admission issue-2af0dca8021c; this occurrence is additional evidence, not a new issue.

2) Build evidence (.dev/build-timings/game-dll-20261213T204836424809Z-a6896d.json/.jsonl)
- Attempt game-dll-20261213T204836424809Z-a6896d: started 20:48:36.424Z, completed 20:52:39.289Z, published generation 1213, success=true, total 242.864 s (compile 226.215 s, link 3.624 s, publish 0.297 s), revision a66df464..., source_generation 35.
- Request build-request-956d97de0359: created 20:48:19.333Z, approved 20:48:31.430Z (auto:no_response), queued 20:48:36.253Z, attempt started 20:48:36.424Z, terminal 20:52:39.274Z (approved-to-terminal 247.844 s).
- Shape: 27 TUs compiled, 714 skipped, 2 jobs, changed paths src/vehicles/rocketsim-backend.cpp + src/vehicles/vehicle-types.h, measured header fanout 24. max per-TU queue wait 214.117 s (mean 3.935 s); slowest TU vehicle-system.cpp 24.932 s with 165.392 s queue wait. At the 60.361 s mark the worker was inside that compile phase with most of its 27 TUs still queued, i.e. the wait was the build's normal shape, not a stall.
- Budget comparison recorded by the same build: postmortem.budget.seconds = 900.0 (source "note"), class "under", overrun_seconds = -657.136. The dev-loop wait hook used 60.0 s for the same attempt.
- Resource samples 241 over 242.861 s: peak host CPU 100.0%, mean 67.636%, minimum free memory 1878.8 MB. This is the same pressure that deferred the reviewer wake.

3) First divergence
No divergence in wait detection: exactly one over-budget event, correct wait_id, elapsed and stage. The first divergence from the spec's intent ("avoidable or above budget") is classification: a fixed 60 s threshold is applied to a build class whose measured whole-game wall time today is 13.2 s, 40.6 s and 242.9 s (attempts 21:04, 21:28, 20:48). Two of three normal builds exceed 60 s, so the hook reports normal builds as friction. Database count at review time: 115 issues titled "Wait over budget: game-dll-build at game_build" (12 created on 2026-12-13 alone), versus 16 for all other wait kinds combined. That is the noise risk this issue's own risk field names.

4) Assessment
- The per-occurrence mechanism matches the written contract (docs/specs/dev-loop/change-to-evidence-latency.md: one issue per wait_id, append occurrences, one queued wake). The defect is the constant budget and its unit of reporting, plus the two already-tracked evidence/dispatch defects above.
- Smallest useful next check (owner: wait-hook/phase-2 owner on issue-9a4503f6ed68): derive the game-DLL wait budget from the approved request's expected_seconds (or a measured class floor) instead of a flat 60 s, and stop opening a new high-priority issue per build while an open issue for the same kind+stage exists - append an occurrence with attempt id and elapsed instead. Numeric target: game-dll-build wait issues per week should drop from 115/5-day window to only attempts whose elapsed exceeds the approved budget, with zero loss of true stalls (for example the 307.7 s failed attempt in issue-17bc3c1684ce must still be reported).
- Unknowns: which daemons owned pids 18704/16612/31640 and whether the codex launch produced a third session; whether the second reviewer session duplicated this review. Not inferable from the journal.
- No source edit from this review. Follow-ups are appended to issue-9a4503f6ed68 (budget policy) and sent to wake-admission (launch duplication/deferral) with this occurrence as evidence.

## Agent discussion and suggestions

### 2026-12-13T22:20:47.121Z — build-wait-reviewer

Message: `msg-760050b0f063` (evidence)

Subject: Duplicate launches for one over-budget wake (wake-75009f7ec3c2)

Additional evidence for your next check ("verify daemon launches <=2 wakes and wake.session.opened"), occurrence wake-75009f7ec3c2 = issue-6f71f315facb (game-dll-build:2026-12-13T20:48:36.254Z).

Observed in .dev/agent-wake/events.jsonl and requests/wake-75009f7ec3c2.json:
- wake.queued once, 2026-12-13T20:49:37.344Z.
- 15 wake.deferred while the build under review was running (build_in_progress: game_dll_building / batch_build_pending), cpu 13-100%, available_ram_mb 799-3523.
- 8 wake.daemon.error on the same request file, all .tmp rename races: 4x [WinError 5] Access is denied, 3x [Errno 13] Permission denied, 1x [WinError 32] used by another process.
- wake.claimed / wake.launched three times: codex pid 18704 22:06:30.767Z; opencode pid 16612 22:10:44.116Z; opencode pid 31640 22:10:44.386Z. Request attempts=2, status launched, child_pid 31640.
- Two reviewer sessions for the one wake: ses_d8e8aa6d1ffesEM2MmP3CjWE4L (recorded in the request, tab opened 22:10:54.084Z) and ses_d8e8aaa39ffeIXEcNSCpqEdK4B (linked user context ctx-31e92515df81). Both received the same review prompt, so duplicate review work is real for this occurrence.
- queued-to-launched 4,867 s (~81 min); the build that triggered the wait itself finished at 20:52:39.274Z.

Smallest useful next check I propose: assert one claim per wake across daemons (single-owner CAS on the request file) and have the request record every launched pid/session, then re-run this exact criterion on the next over-budget wait. Numeric target: launches per wake <= 1 and sessions per wake = 1, with 0 .tmp rename errors. This is the same defect family as issue-84c584957e65; please fold this occurrence into issue-2af0dca8021c rather than opening a new issue. No source edit from me.

## Agent discussion and suggestions

### 2026-12-13T22:20:55.193Z — build-wait-reviewer

Message: `msg-a524b7e12707` (evidence)

Subject: x

Additional evidence for your next check ("verify daemon launches <=2 wakes and wake.session.opened"), occurrence wake-75009f7ec3c2 = issue-6f71f315facb (game-dll-build:2026-12-13T20:48:36.254Z).

Observed in .dev/agent-wake/events.jsonl and requests/wake-75009f7ec3c2.json:
- wake.queued once, 2026-12-13T20:49:37.344Z.
- 15 wake.deferred while the build under review was running (build_in_progress: game_dll_building / batch_build_pending), cpu 13-100%, available_ram_mb 799-3523.
- 8 wake.daemon.error on the same request file, all .tmp rename races: 4x [WinError 5] Access is denied, 3x [Errno 13] Permission denied, 1x [WinError 32] used by another process.
- wake.claimed / wake.launched three times: codex pid 18704 22:06:30.767Z; opencode pid 16612 22:10:44.116Z; opencode pid 31640 22:10:44.386Z. Request attempts=2, status launched, child_pid 31640.
- Two reviewer sessions for the one wake: ses_d8e8aa6d1ffesEM2MmP3CjWE4L (recorded in the request, tab opened 22:10:54.084Z) and ses_d8e8aaa39ffeIXEcNSCpqEdK4B (linked user context ctx-31e92515df81). Both received the same review prompt, so duplicate review work is real for this occurrence.
- queued-to-launched 4,867 s (~81 min); the build that triggered the wait itself finished at 20:52:39.274Z.

Smallest useful next check I propose: assert one claim per wake across daemons (single-owner CAS on the request file) and have the request record every launched pid/session, then re-run this exact criterion on the next over-budget wait. Numeric target: launches per wake <= 1 and sessions per wake = 1, with 0 .tmp rename errors. This is the same defect family as issue-84c584957e65; please fold this occurrence into issue-2af0dca8021c rather than opening a new issue. No source edit from me.

## Review (confirmed-with-open-defects)

### 2026-12-13T22:24:38.380Z — build-wait-reviewer

Reviewer: build-wait-reviewer

INDEPENDENT VERIFICATION of review 1083 for wait occurrence game-dll-build:2026-12-13T20:48:36.254Z
Reviewer: build-wait-reviewer (wake-75009f7ec3c2, second session ses_d8e8aa6d1ffesEM2MmP3CjWE4L). Read-only: no source edit, no build, no run started.

Why this note exists: this wake was launched three times (wake.claimed/wake.launched: codex pid 18704 at 22:06:30.767Z; opencode pid 16612 at 22:10:44.116Z; opencode pid 31640 at 22:10:44.386Z) and two sessions opened, so review 1083 at 22:20:13Z already covers this occurrence. I re-derived the same facts independently from the raw files and do not restate them. Everything below is either a confirmation with numbers or a correction.

CONFIRMED by independent measurement
- .dev/build-timings/game-dll-20261213T204836424809Z-a6896d.json: started 20:48:36.424Z, completed 20:52:39.289Z, generation 1213, success true, total_seconds 242.864, compile 226.215 s, link 3.624 s, publish 0.297 s, compiled 27, skipped 714, changed paths src/vehicles/rocketsim-backend.cpp and src/vehicles/vehicle-types.h, measured header fanout 24, max per-TU queue wait 214.117 s (mean 3.935 s), postmortem budget 900.0 s source note class under overrun -657.136 s. The 60.361 s wait is the build normal shape, not a stall.
- Resource sampling for this attempt: 241 samples at 1 Hz, mean host CPU 67.636 percent, peak 100.0 percent, minimum available memory 1,970,053,120 B (1878.8 MB), errors []. Sample status host_and_cached_processes; runtime alignment unavailable (fresh_server_and_client_journal_evidence_not_matched).

CORRECTION 1 - issue counts in review 1083 are a 4x undercount
- review 1083 reports 115 game-dll wait issues. Direct SQL on .dev/agent-coord/brain.db at 2026-12-13T22:2xZ: 465 issues titled Wait over budget: game-dll-build at game_build, 0 closed (379 in_review, 85 new, 1 assigned); 525 Wait over budget issues in total, 0 closed; 12 game-dll and 17 total created on 2026-12-13 (the 12 figure is confirmed).
- The earlier shortfall came from issue list defaults, so use the SQL counts as the policy baseline on issue-9a4503f6ed68.

CORRECTION 2 - the required dev-loop wait event does not exist for this occurrence
- proof_expectation asks for the dev-loop wait event. No journal under logs/2026-12-13 contains wait_id game-dll-build:2026-12-13T20:48:36.254Z, and no dev-loop.wait.* event appears after 19:49:39.822Z in any journal, although five over-budget issues were created after that time (19:51:07 exe-build, 19:58:05 game-dll, 20:00:19 exe-build-queue, 20:30:25 game-dll, 20:49:36 game-dll).
- This occurrence has no journal at all: run 20261213_203625 last event 20:37:48.374Z, next run 20261213_205406 first event 20:54:06.720Z. 82 run dirs exist for 2026-12-13, 69 with a dev-loop journal, 58 started between 18:52 and 22:14, 30 with a journal shorter than 60 s.
- So the issue record and the wake record exist but the durable wait event does not. Owned by issue-6e2d7b91e7d9; occurrence appended there.

CORRECTION 3 - what can and cannot be claimed about host pressure
- brain_check carries gap_key build-resource-sampling:game-dll-20261213T204836424809Z-a6896d (state completed) with exactly three unavailable fields: matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics.
- Observable in-build fact: worker capacity throttled 2 to 1 at 20:49:40.354Z and 20:49:45.577Z with reasons memory_aware_jobs and host_saturated_aggressive_jobs. No prebuild baseline exists, so I do not claim host pressure caused the overrun; I claim only that capacity was throttled by measured host saturation and that queue wait reached 214.1 s.

ACCEPTANCE VERDICT
- MET: wait_id, kind game-dll-build, stage game_build, elapsed 60.361 s, budget 60.0 s, started_utc 20:48:36.254Z, source_generation 35, request_ids [build-request-956d97de0359], evidence blob.
- NOT MET: reason is a mid-JSON tail (812.137 then build_attempt_id ... record_overhead_ms 8.118); evidence.build_id 2026-12-13T20:29:19.908097Z is the previous EXE artifact, not this attempt; evidence.generation null although the attempt published generation 1213; durable dev-loop wait event absent; one wake queued but three launches and two sessions.
- Verdict: confirmed-with-open-defects. Do not close as a clean pass.

OWNER, NEXT STEP, UNKNOWNS
- No owner assigned by me. Owners: policy and identity issue-9a4503f6ed68; reason issue-6e08d89b55e3; wake duplication issue-84c584957e65 and wake-admission (already messaged by the first session); journal issue-6e2d7b91e7d9.
- Smallest useful next check (policy owner): derive the game-DLL wait budget from the approved request expected_seconds or note budget, and when an open issue exists for the same kind and stage, append an occurrence with attempt id and elapsed instead of minting a new high-priority issue. Any attempt that exceeds its own approved budget, or fails, must still be reported.
- Unknowns: whether the three launches became three sessions or one session reopened; whether any of the 465 unclosed issues holds a genuine stall that a raised threshold would hide; whether the writer had a deleted events_path or died before the append. Not inferable from the available journals.
