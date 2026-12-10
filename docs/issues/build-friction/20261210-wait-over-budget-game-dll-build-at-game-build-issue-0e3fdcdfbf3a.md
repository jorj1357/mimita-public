# issue-0e3fdcdfbf3a: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-10T03:31:07.738Z — opencode

<!-- user-context:ctx-9b339d692400 -->
Context: `ctx-9b339d692400`
Source reference: `ses_da1fed19effefIuPGrvKEYX2O8:msg_25e012f270010EL3e76CrK1obR`

> MiMITA agent-wake wake-e8a8808f0175 | agent build-wait-reviewer | issue issue-0e3fdcdfbf3a | task: Review build/test wait issue issue-0e3fdcdfbf3a. The wait is game-dll-build at stage game_build, elapsed 60.316s, wait_id game-dll-build:2026-12-10T03:04:30.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-10T03-05-31.801Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-e8a8808f0175
> Coordination agent: build-wait-reviewer
> Issue: issue-0e3fdcdfbf3a
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-0e3fdcdfbf3a --agent build-wait-reviewer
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
> Review build/test wait issue issue-0e3fdcdfbf3a. The wait is game-dll-build at stage game_build, elapsed 60.316s, wait_id game-dll-build:2026-12-10T03:04:30.699Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Agent suggestion

### 2026-12-10T03:45:42.527Z — build-wait-reviewer

Bounded build-wait review (build-wait-reviewer, wake-e8a8808f0175), 2026-12-10. Read-only: no source edit, no build started, no file claim, no fix claimed, issue not closed.

PRIOR-MENTION CHECK (required): issue brief --cold / observe shows exactly 1 linked user message on this issue, ctx-9b339d692400 (the wake prompt itself). Confirmed matching mentions of this wait requirement = 1; no separate human requirement repeat found. Implemented/proven below is the wait-reporting mechanism only; no runtime behavior proof is claimed.

READINESS: ready=true score=10 missing=[] (re-checked this activation via observe). No missing reproduction/expected/acceptance/paths/proof_expectation to complete. State=new, owner='', tasks=0.

OBSERVED FACTS (direct)
- Wait: wait_id game-dll-build:2026-12-10T03:04:30.699Z, kind=game-dll-build, stage=game_build, budget=60.0s, elapsed=60.316s, request_ids=[build-request-c71baebcac69] (agent creator-studio-luau-world).
- Wake: wake-e8a8808f0175 created 2026-12-10T03:05:31.801Z, issue_id=this issue, prompt file .dev/agent-wake/logs/2026-12-10T03-05-31.801Z-build-wait-reviewer.prompt.txt exists; .dev/agent-wake/requests/wake-e8a8808f0175.json status=launched (claimed/launched 03:31:04.723Z, attempts=2). One wake id for this occurrence.
- Attempt game-dll-20261210T030431006016Z-33c9bc: build.started 2026-12-10T03:04:31.014Z (timeline .dev/build-timings/game-dll-20261210T030431006016Z-33c9bc.jsonl), completed/published 2026-12-10T03:13:56Z, generation=1165, total=565.221s, compile=545.203s, link=7.901s, object_scan=2.723s, compiled=65 skipped=674, changed_paths=[src/luau/luau-script-host.cpp]. Slowest: src/network/server-gamemode.cpp 126.397s, server-packet-chat.cpp 95.835s, main-systems.cpp 95.02s. queue_wait_max=490.706s. So the 60s wait fired ~501s before terminal success.
- Postmortem (same .json): budget derived 8s, class over-5x, overrun 557.221s, expected_seconds=0, why_missing=true (why='').
- Resource sampling: 548 samples captured, mean host CPU 95.158%, peak 100.0%, minimum available memory 30855168 bytes (29.4 MB). unavailable_fields=[matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics] = UNKNOWN, never zero; no host-pressure cause inferred. This gap_key was ALREADY appended to issue-97eab3566b98 earlier 2026-12-10 by build-wait-reviewer (msg-5f1c797da8a1 thread) — not re-appended here.
- Tree not wedged at review time: build/game/current.json generation=1168 status=ok published 2026-12-10T03:43:15Z (later builds published after 33c9bc).

INFERENCE (labelled, not direct observation)
- TRUE POSITIVE for 'build exceeded 60s', NOT a hang or stall: the build genuinely ran 565.221s and succeeded/published gen1165. Confidence high (timeline .jsonl + postmortem .json + resource sidecar agree).
- A fixed 60s budget is far below ordinary successful game-dll builds measured today (565.221s here; 218.757s gen1167 attempt 9122a9; 354.102s gen1168 attempt 3ccbee) and below request-declared expected_seconds=300 on sibling requests. Whether the budget should scale with expected_seconds/changed_sources is a dev-loop policy decision for the paths owner, not decided here.

EVIDENCE DEFECTS FOUND (contrary to acceptance 'carries ... reason, build/run IDs'; same recurrence already documented on sibling issue-72c7dbee76fa and asked 2026-12-10T03:42:52Z msg-3699f58b400b — cross-referenced here, not re-asked to avoid a duplicate treadmill)
1. Issue evidence 'reason' is a truncated JSON fragment ('...7.991,"build_attempt_id":"game-dll-20261210T030431006016Z-33c9bc","source_generation":65,"generation":1165,...') — build_attempt_id buried in a broken string, not a structured field.
2. Internal inconsistency: evidence generation=1160 vs fragment generation=1165; evidence build_id='2026-12-09T06:49:27.878121Z' is the EXE build id (identical value on sibling issue-72c7dbee76fa), not this attempt/request.
Owner paths: devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py. Smallest next check: emit structured build_attempt_id/generation/request_id in wait issue evidence (no truncated reason fragment) and re-check with one synthetic over-budget wait.

PROOF: proof_expectation='Dev-loop wait event plus the issue record and reviewer wake record' — satisfied by the 33c9bc timeline .jsonl (build.started 03:04:31.014Z) + this issue record + wake-e8a8808f0175 files. This is build evidence, NOT runtime_proven behavior proof; no behavior claim made.

NEXT STEP (unowned unless claimed): dev-loop/build_friction owner to (a) fix structured evidence fields above, (b) decide 60s-vs-expected_seconds budget policy with a measured false-positive rate, (c) close telemetry unavailable_fields on issue-97eab3566b98 (new gap 3ccbee appended there this activation). If a code fix is pursued, claim it separately under normal ownership/build-approval rules.
