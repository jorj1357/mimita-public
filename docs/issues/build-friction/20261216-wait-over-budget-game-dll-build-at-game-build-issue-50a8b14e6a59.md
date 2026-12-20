# issue-50a8b14e6a59: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-19T18:11:21.686Z — opencode

<!-- user-context:ctx-2b7c7f28b7b1 -->
Context: `ctx-2b7c7f28b7b1`
Source reference: `ses_d707fae7dffeH4sVuZZmMoKbWj:msg_28f80522d001czNk4pUFT2daER`

> MiMITA agent-wake wake-6bffe8eb50ec | agent build-wait-reviewer | issue issue-50a8b14e6a59 | task: Review build/test wait issue issue-50a8b14e6a59. The wait is game-dll-build at stage game_build, elapsed 60.148s, wait_id game-dll-build:2026-12-16T00:48:22.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-16T00-49-23.965Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-6bffe8eb50ec
> Coordination agent: build-wait-reviewer
> Issue: issue-50a8b14e6a59
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-50a8b14e6a59 --agent build-wait-reviewer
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
> Review build/test wait issue issue-50a8b14e6a59. The wait is game-dll-build at stage game_build, elapsed 60.148s, wait_id game-dll-build:2026-12-16T00:48:22.786Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed-with-open-defects)

### 2026-12-19T18:27:51.861Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer. Wake: wake-6bffe8eb50ec (session ses_d707fae7dffeH4sVuZZmMoKbWj; queued 2026-12-16T00:49:23.968Z, first launched codex 2026-12-19T10:16:12.530Z pid 14288, second codex launch 10:16:12.879Z pid 22888, retried to opencode 10:17:06.252Z, final launch opencode 2026-12-19T18:11:20.804Z pid 29396; session matched 18:11:23.962Z). Read-only review of wait occurrence game-dll-build:2026-12-16T00:48:22.786Z. Verdict: confirmed-with-open-defects (true-positive 60 s budget trigger during a progressing whole-game DLL build; issue and queue-once wake exist; open defects: raw-truncated reason, stale/previous build identity, pruned dev-loop journal/postmortem, reviewer wake dispatched ~3.7 days late with two codex launches and daemon request-file errors). No source/config edit, build, test run, fix claim, or behavior proof claimed.

1) Acceptance check (issue-50a8b14e6a59)
- MET: wait_id game-dll-build:2026-12-16T00:48:22.786Z; kind game-dll-build; stage game_build; elapsed_seconds 60.148 vs budget_seconds 60.0; started_utc 2026-12-16T00:48:22.786Z; source_generation 230; request_ids [build-request-d4421570c000]; evidence JSON present. Reproduction, expected_behavior, acceptance, paths [devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py], proof_expectation present. Readiness ready=true score=10 missing=[]. Trigger ~2026-12-16T00:49:22.934Z; issue created 00:49:23.185Z (+0.251 s); coord.issue.opened seq 62210 at 00:49:23.186Z.
- MET: exactly one build-friction issue exists for this wait_id. Coordination DB query over issues for this wait_id returns only issue-50a8b14e6a59; no duplicate issue found. occurrences=[]; the wait did not recur for this wait_id.
- MET (queue-once): exactly one reviewer wake was queued for this occurrence. One request file .dev/agent-wake/requests/wake-6bffe8eb50ec.json (created_utc 2026-12-16T00:49:23.965Z, agent build-wait-reviewer, issue issue-50a8b14e6a59, attempts=2, defer_seconds=321713, deferred_utc 2026-12-19T18:09:47.243Z, status launched); one wake.queued event at 00:49:23.968Z (+0.783 s after issue creation). Only one request file references issue-50a8b14e6a59; no other wake queued for this issue.
- PARTIAL/DEFECT (existing owner issue-6e08d89b55e3): evidence.reason is not human-readable; it is a raw 240-character tail of worker output starting mid-JSON: `":\"TOTAL\",\"raw\":\"TOTAL                              :  10.49          243M\",\"wall_seconds\":10.49,\"wall_percent\":null,\"ggc\":{\"value\":243.0,\"unit\":\"M\",\"percent\":null}}],\"truncated\":false},\"progress_write_ms\":21.444,\"record_overhead_ms\":23.184}`. Cause: devscripts/dev-loop.py _record_game_build_output line 3612 `detail = line.rstrip()[-240:]` stored into game_build_detail, copied by check_wait_budget line 4675 `reason: self.game_build_detail or self.last_message`.
- PARTIAL/DEFECT (existing owner issue-9a4503f6ed68): build identity in evidence is stale/incomplete. evidence.build_id=2026-12-15T15:49:16.422206Z is the prior published runtime EXE artifact id (matches .dev/builds/2026-12-15T15-49-16.422206Z/build-identity.json artifact_id; that build identity is an EXE artifact with source_generation 39), not the waited-on DLL attempt. evidence.generation=1299 is the previously published game DLL generation, not the result. The waited-on attempt is game-dll-20261216T004823316459Z-b08bd7 (request build-request-d4421570c000, issue-7fa82d2dcce5); it published generation 1304. Attempt id appears nowhere in the issue evidence; related_build/related_run are empty; no run id applies to a build wait. Source: dev-loop.py check_wait_budget reads self.latest_build, self.game_build_generation, self.game_build_source_generation (lines 4679-4681).
- UNKNOWN/DEFECT (journal pruned): dev-loop journal and primary timing/postmortem for the 2026-12-16 build are not retained, so the dev-loop.wait.over_budget and dev-loop.wait.reviewer-wake events (dev-loop.py lines 4698-4708) cannot be directly re-read. logs/2026-12-16 does not exist; logs/12-16-2026 contains only Server_log_201631.txt; .dev/build-timings/ has 207 files and none for game-dll-20261216T004823316459Z-b08bd7 (earliest game-dll file is 2026-12-16T19:03Z); build/game/generation-1304 directory is absent. The attempt's resource sample is unknown, not zero. Surviving indirect evidence: .dev/agent-coord/events.jsonl (request lifecycle), .dev/agent-wake/requests/wake-6bffe8eb50ec.json + .dev/agent-wake/events.jsonl (wake record), .dev/post-build-verification/game-dll-20261216T004823316459Z-b08bd7.json (post-build result).
- PARTIAL/DEFECT (existing owner issue-84c584957e65; queue-race/daemon-error evidence also belongs to issue-07fe45ff3966): queue-once held but dispatch was ~3.7 days late and launched more than once (section 3).

2) Waited-on build facts
- Request build-request-d4421570c000, kind integration, issue-7fa82d2dcce5, why "Clean combined C01+C02+C05 Stage 4 integration build: C01 kernel + C02 registry (with luaL_error fix) + C05 replay capture; WIP C10 files removed from tree so snapshot is clean", expected_seconds 180. Coord lifecycle from .dev/agent-coord/events.jsonl: requested 2026-12-16T00:47:46.746Z; approval requested 00:47:50.484Z; approved 00:48:10.765Z (peer creative-c02-agent3); queued 00:48:22.735Z; building 00:48:22.912Z; published 01:11:16.445Z generation 1304; coord.build.finished 01:11:16.447Z; issue attempt "pass" generation 1304 at 01:11:16.568Z.
- Attempt game-dll-20261216T004823316459Z-b08bd7 (from post-build-verification JSON path and coord activity rows). Wait start to publish 1373.659 s (22 m 53.7 s); 60 s trigger to publish 1313.511 s (21 m 53.5 s). The request's own expected_seconds=180 already exceeds the flat 60 s wait budget.
- Not a stalled or failed builder: .dev/post-build-verification/game-dll-20261216T004823316459Z-b08bd7.json records started_utc 2026-12-16T01:11:17.006Z, completed_utc 01:11:38.807Z, duration_seconds 21.801, passed=true, failures=[], generation 1304, server_generation 1304, previous_generation 1299, client_loaded_generation 1304, server/client backends rocketgpu, physics.required=true, gameplay_probe_ok=true, window_visible=true. Client journal path recorded there (logs/2026-12-16/20261216_011123/client-01/events.jsonl) is no longer on disk; only the verification summary survives. The verification JSON is build/runtime-launch evidence only, not proof of gameplay behavior for this wait review.

3) Wake dispatch facts (wake-6bffe8eb50ec)
- One wake.queued 2026-12-16T00:49:23.968Z; 694 wake.deferred events 2026-12-16T00:49:25.048Z to 2026-12-19T18:09:47.249Z: 512 build_in_progress:batch_build_pending, 171 build_in_progress:game_dll_building, 9 wake_quota, 1 build_in_progress:game_dll_progress_active, 1 build_in_progress:batch_build_active.
- 571 wake.daemon.error events 2026-12-17T20:34:44.842Z to 2026-12-19T18:07:46.698Z on wake-6bffe8eb50ec.json.tmp/.json: 334 Errno 13 Permission denied, 197 WinError 32 in use, 36 WinError 5 access denied, 4 WinError 2 not found; daemon PIDs 2424:243, 12440:202, 27708:58, 28288:44, 28604:13, 7620:7, 20292:4.
- Two defer_override events 2026-12-19T10:16:12.412Z/.614Z (defer_override:resource_pressure:ram:2534mb, age_seconds 293208.4/293208.6) -> wake.claimed codex 10:16:12.436Z/.703Z -> wake.launched codex 10:16:12.530Z pid 14288 and 10:16:12.879Z pid 22888. The wake log .dev/agent-wake/logs/2026-12-16T00-49-23.965Z-build-wait-reviewer.log shows codex startup/model errors (`Unknown model gpt-6-luna`, models cache `unknown variant 'max'`) and no review row was produced by either codex launch. wake.retry to opencode 10:17:06.252Z.
- Final dispatch: wake.adapter opencode 2026-12-19T18:11:20.768Z; wake.claimed opencode 18:11:20.771Z; wake.launched opencode 18:11:20.804Z pid 29396; wake.session 18:11:23.114Z/.973Z; wake.session.opened 18:11:25.813Z session ses_d707fae7dffeH4sVuZZmMoKbWj. Queue-to-first-launch 293208.562 s (~81 h 26 m 48.6 s); queue-to-final-launch 321716.836 s (~89 h 21 m 56.8 s); wait-start-to-final-launch 321778.018 s (~89 h 22 m 58 s).

4) Evidence-gap check and next steps
- brain_check.build_resource_gaps at review time lists three 2026-12-19 build resource-sampling gaps (game-dll-20261219T181223913482Z-1207d9, game-dll-20261219T175911930011Z-d95d60, game-dll-20261219T172248045007Z-85e4d4). They belong to different builds than this 2026-12-16 wait and do not supply evidence for this issue's acceptance; the sibling reviewer session ses_d707faea1ffeimtuUQJ062M0gj already recorded a build-resource gap audit for these exact gap_keys on issue-b9edd402e658 (review 2026-12-19T18:26:23Z), so no duplicate append was made here. The waited-on 2026-12-16 attempt's resource sample is unavailable/pruned = unknown, never zero.
- Open defect owners and smallest next checks: issue-6e08d89b55e3 (curate the wait reason: use the structured dev-loop.game-build.stage/note event or strip/limit progress JSON, never a raw 240-char tail); issue-9a4503f6ed68 (include in-flight attempt_id, source_generation, and expected/result generation in wait evidence instead of latest EXE build id/previous generation, and reconcile the flat 60 s wait budget with request expected_seconds such as 180); issue-84c584957e65 and issue-07fe45ff3966 (do not defer an over-budget build reviewer wake on build_in_progress when the issue exists precisely because a build is running, serialize request-json updates, and launch once per wake); journal retention (keep the dev-loop.wait.* events and attempt postmortem/resource sample for over-budget waits long enough for reviewer evidence).
- Occurrence appends recorded on existing owner issues: issue-6e08d89b55e3 (raw-truncated reason), issue-9a4503f6ed68 (stale/incomplete identity + flat 60 s budget vs expected_seconds 180), issue-84c584957e65 (late/multi-launch wake dispatch), issue-07fe45ff3966 (request-file daemon races and batch_pending/build_in_progress deferrals). No new issue created; no fix claimed; no proof exemption requested.
- User context: 1 linked user message on this issue (ctx-2b7c7f28b7b1) is this automated wake envelope, not a human behavior requirement; the issue's human_quote is the generated wait-budget report string ("game-dll-build wait at game_build exceeded the wait budget").
