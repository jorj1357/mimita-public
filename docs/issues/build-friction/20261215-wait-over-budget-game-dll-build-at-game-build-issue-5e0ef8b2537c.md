# issue-5e0ef8b2537c: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-18T13:31:36.837Z — opencode

<!-- user-context:ctx-479ab049505f -->
Context: `ctx-479ab049505f`
Source reference: `ses_d76a62c80ffeweMuBh5mIihCiL:msg_28959d49f001351CntTBKKApUc`

> MiMITA agent-wake wake-dc08e9296dd1 | agent build-wait-reviewer | issue issue-5e0ef8b2537c | task: Review build/test wait issue issue-5e0ef8b2537c. The wait is game-dll-build at stage game_build, elapsed 60.719s, wait_id game-dll-build:2026-12-15T17:08:11.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-15T17-09-13.368Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-dc08e9296dd1
> Coordination agent: build-wait-reviewer
> Issue: issue-5e0ef8b2537c
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-5e0ef8b2537c --agent build-wait-reviewer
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
> Review build/test wait issue issue-5e0ef8b2537c. The wait is game-dll-build at stage game_build, elapsed 60.719s, wait_id game-dll-build:2026-12-15T17:08:11.492Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## User context

### 2026-12-18T13:31:36.959Z — opencode

<!-- user-context:ctx-744ec35b1562 -->
Context: `ctx-744ec35b1562`
Source reference: `ses_d76a62c83ffeuSosgdcjQChe4f:msg_28959d47b001GnpHXRk06uEq1q`

> MiMITA agent-wake wake-dc08e9296dd1 | agent build-wait-reviewer | issue issue-5e0ef8b2537c | task: Review build/test wait issue issue-5e0ef8b2537c. The wait is game-dll-build at stage game_build, elapsed 60.719s, wait_id game-dll-build:2026-12-15T17:08:11.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-15T17-09-13.368Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-dc08e9296dd1
> Coordination agent: build-wait-reviewer
> Issue: issue-5e0ef8b2537c
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-5e0ef8b2537c --agent build-wait-reviewer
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
> Review build/test wait issue issue-5e0ef8b2537c. The wait is game-dll-build at stage game_build, elapsed 60.719s, wait_id game-dll-build:2026-12-15T17:08:11.492Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-true-positive-wait; record-fields-defective-stale-build-id; wake-queued-once-late-multi-launch-duplicate-session; dev-loop-journal-pruned)

### 2026-12-18T13:42:35.357Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Wait game-dll-build:2026-12-15T17:08:11.492Z (issue-5e0ef8b2537c) was a genuine 60 s flat-budget trigger during active whole-game DLL attempt game-dll-20261215T170812072984Z-abeb38 (request build-request-89f42dae8857, issue-76c1a6c2ff82, expected_seconds 90, started 2026-12-15T17:08:11.492Z). The builder was not stalled: generation 1293 published 2026-12-15T17:10:12.139Z (120.647 s after start; 59.928 s after the 17:09:12.211Z trigger), post-build verification passed (hot_reload, duration 4.004 s, failures=[], .dev/post-build-verification/game-dll-20261215T170812072984Z-abeb38.json). Issue created 2026-12-15T17:09:12.519Z (+0.308 s after trigger). Record fields present: wait_id, stage=game_build, elapsed_seconds=60.719, budget_seconds=60.0, started_utc, request_ids=[build-request-89f42dae8857], source_generation=102, and a readable reason '[GAME BUILD] revision=fd1c90ec598416e1d9b16f9467a8d38c21c2ed9fc23ed863eb8c4b20923a5636 sources=753 jobs=2 priority=below_normal cache=build\game\objects\efd78c1734aaf4da seeded=0 policy=auto cpu=91.67 ram_mb=3490.6'; readiness ready=true score=10 missing=[]. Evidence defect: evidence.build_id=2026-12-15T15:49:16.422206Z and generation=1292 are the previously published EXE artifact/active generation, not the in-flight attempt; evidence has no build_attempt_id or run_id (owner issue-9a4503f6ed68). Wake record: one request .dev/agent-wake/requests/wake-dc08e9296dd1.json created_utc 2026-12-15T17:09:13.368Z, one wake.queued 17:09:13.371Z (+0.852 s after issue), and only one issue/request for this wait_id; queue-once held. Dispatch failed targets: 492 wake.deferred 2026-12-15T17:09:14.738Z-2026-12-18T13:21:29.042Z (342 build_in_progress:batch_build_pending, 143 build_in_progress:game_dll_building, 6 wake_quota, 1 build_in_progress:game_dll_progress_active); 3065 wake.daemon.error 2026-12-15T23:02:14.073Z-2026-12-18T13:31:27.392Z on wake-dc08e9296dd1.json.tmp/.json across daemon PIDs 28288:1557, 27708:1507, 15696:1 (Errno 13:1752, WinError 32:1293, WinError 5:14, WinError 2:6). First claim/launch codex 2026-12-18T03:34:08.917Z/03:34:19.005Z pid 3468, wake.retry to opencode 03:42:47.891Z. Final override 2026-12-18T13:31:33.700Z/.706Z (defer_override:resource_pressure:ram:2731mb, age_seconds 246140.3) -> wake.claimed opencode 13:31:33.723Z -> two wake.launched 13:31:33.919Z/.920Z pids 22812/6236 -> two wake.session.opened 13:31:38.089Z/.470Z; two distinct OpenCode sessions received the identical prompt (ctx-479ab049505f ses_d76a62c80ffeweMuBh5mIihCiL and ctx-744ec35b1562 ses_d76a62c83ffeuSosgdcjQChe4f, same quote_hash 9de05dc3b145ddfe73db1f9c813739744075934c1514c8e1653efca11d2dbaa7). Queue-to-first-launch 210305.637 s (~58h25m5.6s); queue-to-final-launch 246140.551 s (~68h22m20.6s); wait-start-to-final-launch 246202.427 s (~68h23m22.4s). Wait journal absent: logs/2026-12-15 has only 20261215_154124/run.json (no dev-loop/events.jsonl), and .dev/build-timings/game-dll-20261215T170812072984Z-abeb38.json is pruned, so dev-loop wait/reviewer-wake events and attempt resource sample are unknown. Systemic queue census at review: 85 queued requests, 85/85 wait_reason=build_in_progress:batch_build_pending, oldest wake-70b24ce173e2 created 2026-12-16T00:05:34.106Z; .dev/state.json batch_pending=true, batch_started_utc=2026-12-15T15:36:54.794Z, batch_generation=8, active_batch=null, game_build.status=published, build_status=published_stale. User context: 2 linked messages (ctx-479ab049505f, ctx-744ec35b1562) are duplicate deliveries of this same wake prompt, not two distinct requirements. brain_check.build_resource_gaps: new keys build-resource-sampling:game-dll-20261218T044757673117Z-602c21 and ...T042456760238Z-7f6109 appended to issue-136d4553ff92; ...T003611611234Z-7469bc already recorded there. Read-only review; no source edit, build, or fix claimed.

## Review (confirmed-with-open-defects)

### 2026-12-18T13:44:05.726Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (session ses_d76a62c80ffeweMuBh5mIihCiL; wake wake-dc08e9296dd1). Bounded read-only review of issue-5e0ef8b2537c / wait game-dll-build:2026-12-15T17:08:11.492Z. No source/config edit, build, test run, fix claim, or behavior proof.

Verdict: confirmed-with-open-defects. The wait was a true-positive flat-60 s budget trigger during an active whole-game DLL build attempt game-dll-20261215T170812072984Z-abeb38 that succeeded and published generation 1293 about 59.9 s later, not a stalled builder or false issue record. The issue record, single reviewer wake request, and single queued wake exist.

1) Acceptance check (issue-5e0ef8b2537c)
- MET: wait_id game-dll-build:2026-12-15T17:08:11.492Z; kind game-dll-build; stage game_build; elapsed_seconds 60.719 vs budget_seconds 60.0; started_utc 2026-12-15T17:08:11.492Z; source_generation 102; request_ids [build-request-89f42dae8857]; paths devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py. Issue readiness ready=true score=10 missing=[]; reproduction/expected_behavior/acceptance/paths/proof_expectation present. Trigger = started_utc + elapsed_seconds = 2026-12-15T17:09:12.211Z; issue created_utc 2026-12-15T17:09:12.519Z (+0.308 s); coord.issue.opened seq 61353 at 17:09:12.520Z (+0.309 s).
- MET: exactly one build-friction issue exists for this wait_id. Only one coord.issue.opened at 17:09:12.520Z (seq 61353, quote_hash 1331248510fde3307b3cdc0766ca7293d4f54af01705402292f812ff0cccf5c9); repo search over docs/issues and .dev/agent-coord/events.jsonl for wait_id/started_utc yields issue-5e0ef8b2537c only. No duplicate wait issue or recurrence occurrence.
- MET: exactly one reviewer wake was queued for this wait occurrence: wake-dc08e9296dd1, one request file .dev/agent-wake/requests/wake-dc08e9296dd1.json (created_utc 2026-12-15T17:09:13.368Z), one wake.queued at 2026-12-15T17:09:13.371Z (+1.160 s after trigger, +0.852 s after issue creation; agent build-wait-reviewer, issue issue-5e0ef8b2537c, condition manual). Only one request file references issue-5e0ef8b2537c. Queue-once held.
- PARTIAL: build/run identity in evidence is stale/incomplete. evidence.build_id 2026-12-15T15:49:16.422206Z and evidence.generation 1292 identify the previously published EXE/active artifact, not the in-flight DLL attempt game-dll-20261215T170812072984Z-abeb38 (generation 1293, revision fd1c90ec598416e1d9b16f9467a8d38c21c2ed9fc23ed863eb8c4b20923a5636, source_generation 102, request build-request-89f42dae8857). The attempt id appears only inside the reason text; related_build/related_run are empty; no run id applies to a build wait. Same defect tracked by issue-9a4503f6ed68.
- DEFECT (existing owner issue-6e08d89b55e3): evidence.reason is not a human-readable wait reason. It is the 214-character `[GAME BUILD] revision=fd1c90ec... sources=753 jobs=2 priority=below_normal cache=build\game\objects\efd78c1734aaf4da seeded=0 policy=auto cpu=91.67 ram_mb=3490.6` status detail, matching .dev/dev-loop-console.log:1185065 with its trailing ` generation=1292` dropped. It is a diagnostic-slurp field copied from game_build_detail, not a curated reason.
- UNKNOWN (pruned journal): dev-loop wait proof events (dev-loop.wait.over_budget / dev-loop.wait.reviewer-wake) cannot be directly verified. logs/2026-12-15 contains only 20261215_154124/run.json; no logs/2026-12-15/**/dev-loop/events.jsonl survives, and rg for wait_id over logs finds no dev-loop wait rows. Indirect corroboration only: issue opened +0.308 s and wake queued +1.160 s after trigger, matching the expected issue+wake path. Same observability gap class as issue-6e2d7b91e7d9 (unknown whether recurrence; no recurrence entry appended).
- DEFECT: reviewer wake dispatch was late and launched three times. 492 wake.deferred events 2026-12-15T17:09:14.738Z to 2026-12-18T13:21:29.042Z: 342 build_in_progress:batch_build_pending, 143 build_in_progress:game_dll_building, 6 wake_quota, 1 build_in_progress:game_dll_progress_active. 3065 wake.daemon.error events 2026-12-15T23:02:14.073Z to 2026-12-18T13:31:27.392Z on requests/wake-dc08e9296dd1.json.tmp/.json across 3 daemon PIDs (28288:1557, 27708:1507, 15696:1): Errno 13 permission denied 1752, WinError 32 in use 1293, WinError 5 access denied 14, WinError 2 file not found 6.
  First override/claim: wake.claimed(codex) 2026-12-18T03:34:08.917Z pid 28288 -> wake.launched(codex) 03:34:19.005Z pid 3468 (first launch ~58 h 25 m after queueing); codex log .dev/agent-wake/logs/2026-12-15T17-09-13.368Z-build-wait-reviewer.log shows model_not_found for gpt-6-luna with a ChatGPT account (and models-cache unknown variant `max`); wake.retry to opencode 03:42:47.891Z pid 27708; 79 further deferrals followed to 13:21:29Z.
  Final dispatch: two wake.deferred.override rows 2026-12-18T13:31:33.700Z and .706Z (defer_override:resource_pressure:ram:2731mb, age_seconds 246140.3) from PIDs 27708 and 28288; wake.adapter(opencode) 13:31:33.718Z; wake.claimed(opencode) 13:31:33.723Z pid 27708; two wake.launched(opencode) at 13:31:33.919Z pid 22812 (daemon 27708) and 13:31:33.920Z pid 6236 (daemon 28288); three wake.session rows 13:31:35.804Z/.820Z/13:31:36.073Z; two wake.session.opened rows 13:31:38.089Z pid 10624 and 13:31:38.470Z pid 17704. Request file status launched, attempts=2, defer_seconds=246134, deferred_utc 13:21:29.039Z, claimed_utc 13:31:33.719Z, launched_utc 13:31:33.868Z, child_pid 6236, follower_pid 10624, session_id ses_d76a62c80ffeweMuBh5mIihCiL, session_matched_utc 13:31:36.002Z.
  Two distinct OpenCode sessions actually received the identical prompt: ses_d76a62c80ffeweMuBh5mIihCiL and ses_d76a62c83ffeuSosgdcjQChe4f (tool_use rows for both in the wake log; contexts ctx-479ab049505f and ctx-744ec35b1562; both registered as agent build-wait-reviewer at 13:36:55Z and 13:36:59Z and ran this review concurrently). Queue-to-first-launch 210305.637 s (~58 h 25 m 5.6 s); queue-to-final-launch 246140.552 s (~68 h 22 m 20.6 s); wait-start-to-final-launch 246202.428 s (~68 h 23 m 22.4 s); first-to-final-launch 35834.915 s (~9 h 57 m 14.9 s). Queue-once held; launch-once and prompt dispatch failed.

2) Waited-on build facts (request build-request-89f42dae8857, attempt game-dll-20261215T170812072984Z-abeb38)
- Request build-request-89f42dae8857 (agent rl-presentation-config, issue issue-76c1a6c2ff82, kind integration, priority normal, why "Fix native mirror wheel placement from server compression and live schema", expected_seconds 90, paths src/vehicles/vehicle-system.cpp, src/network/vehicle-networking.cpp, snapshot_fingerprint fd1c90ec598416e1d9b16f9467a8d38c21c2ed9fc23ed863eb8c4b20923a5636): requested 2026-12-15T17:05:22.334Z; approval requested 17:05:26.619Z (peer RL-CAMERA-GAMEPLAY); approved 17:08:06.284Z actor auto:no_peers; queued 17:08:11.489Z; building 17:08:11.576Z; published generation 1293 at 17:10:12.139Z; finished 17:10:12.140Z; issue-76c1a6c2ff82 attempt 1155 result pass 17:10:12.168Z. Source .dev/agent-coord/events.jsonl seq 61336-61358.
- Outcome: successful publication, not a stalled or failed build. Console summary .dev/dev-loop-console.log:1186129 reports generation=1293 revision=fd1c90ec... compiled=3 skipped=751 compile=79.366 s link=4.029 s total=118.924 s worker=110.117 s dll=build\game\generation-1293\game-g1293.dll. Building-to-published 120.563 s; the wait trigger at 17:09:12.211Z landed while the build was actively compiling, ~59.9 s before publish; the request's own expected_seconds=90 was also below the 118.924 s total. Post-build verification .dev/post-build-verification/game-dll-20261215T170812072984Z-abeb38.json passed=true, mode hot_reload, duration_seconds 4.004, server_generation 1293, activation game.generation.activated 17:10:14.318Z old_generation 1292 -> 1293, first tick 17:10:14.726Z, failures=[].
- Primary postmortem/timing/resource sidecars for this attempt are pruned: .dev/build-timings has no 2026-12-15 files (148 files, earliest game-dll 2026-12-16T19:03, exe 2026-12-17T14:19); docs/handoffs/build-request-failure-forensics.jsonl:802 records request_id build-request-89f42dae8857, status published, generation 1293, has_timing_summary false, total_seconds null, expected_seconds 90. Missing sample is unknown, not zero; no host-pressure cause inferred.

3) build_resource_gaps
- brain_check.build_resource_gaps listed 3 gap keys: build-resource-sampling:game-dll-20261218T044757673117Z-602c21, :game-dll-20261218T042456760238Z-7f6109, :game-dll-20261218T003611611234Z-7469bc. The third already appears in docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md (prior wake-2f985804b202) and sibling reviews, so not duplicated. The first two are new (0 hits in docs/issues) and were appended once each to existing issue-136d4553ff92 as a suggestion, with an issue-linked message to daily-review-20261216; they are telemetry gaps only, missing fields unknown, never zero, no host-pressure cause inferred. The waited-on 2026-12-15 attempt resource sidecar is pruned, so its resource sample is unknown.

4) Dedup / routing
- Late/duplicate reviewer wake occurrence appended to existing issue-84c584957e65 via issue suggestion (no duplicate issue).
- Stale batch_pending admission and request-file race/daemon errors appended to existing issue-07fe45ff3966 (no duplicate issue). Current queue census at 2026-12-18T13:36Z: 85 queued requests, 85/85 wait_reason=build_in_progress:batch_build_pending, oldest wake-70b24ce173e2 created 2026-12-16T00:05:34.106Z; .dev/state.json batch_pending=true, batch_started_utc=2026-12-15T15:36:54.794Z, batch_generation=8, active_batch=null, build_status=published_stale, game_build.status=published generation=1383.
- Stale build identity/flat 60 s budget tracked by issue-9a4503f6ed68; status-line-slice reason tracked by issue-6e08d89b55e3; dev-loop journal retention gap tracked by issue-6e2d7b91e7d9 (unknown whether recurrence); issue-77aebc00bf8d did not recur (why_missing=false).
- User context: 2 linked records (ctx-479ab049505f and ctx-744ec35b1562) carry the same wake prompt (identical quote_hash 9de05dc3b145ddfe73db1f9c813739744075934c1514c8e1653efca11d2dbaa7) from the duplicate opencode launch into two sessions; this is 1 distinct user requirement (the reviewer wake prompt itself), and no user requirement is being asked to repeat.

Verdict: true-positive over-budget wait on a real progressing whole-game DLL build that published generation 1293 ~59.9 s after the trigger. Per-occurrence issue and single queued wake record are correct, but acceptance is only partly met: wait_id/stage/elapsed/evidence present and one issue + one wake queued, while build identity is the previous artifact and reason is a status-line slice, the primary dev-loop wait journal and postmortem are pruned (direct proof unknown), and the reviewer wake was delivered ~58 h 25 m after queueing / ~68 h 22 m to final launch, launched three times with two concurrent OpenCode reviewer sessions and 3065 request-file daemon errors. No source edit, build, test run, claim, or behavior proof claimed. Open code fixes remain unowned on issue-07fe45ff3966, issue-84c584957e65, issue-6e08d89b55e3, issue-9a4503f6ed68 (and issue-6e2d7b91e7d9). Unknowns: pruned dev-loop wait journal and primary postmortem/resource sidecar; attribution of daemon errors across 3 PIDs; whether issue-6e2d7b91e7d9 recurred; resource state of the waited-on attempt.
