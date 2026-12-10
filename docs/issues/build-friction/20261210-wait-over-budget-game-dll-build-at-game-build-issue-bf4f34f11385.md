# issue-bf4f34f11385: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-10T03:57:32.992Z — opencode

<!-- user-context:ctx-98467370788a -->
Context: `ctx-98467370788a`
Source reference: `ses_da1e69c5affegJp7ZW3NkoghxH:msg_25e19654d001QMC9s4ssGJ1coY`

> MiMITA agent-wake wake-302161c3b56b | agent build-wait-reviewer | issue issue-bf4f34f11385 | task: Review build/test wait issue issue-bf4f34f11385. The wait is game-dll-build at stage game_build, elapsed 61.072s, wait_id game-dll-build:2026-12-10T03:29:49.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-10T03-30-51.793Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-302161c3b56b
> Coordination agent: build-wait-reviewer
> Issue: issue-bf4f34f11385
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-bf4f34f11385 --agent build-wait-reviewer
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
> Review build/test wait issue issue-bf4f34f11385. The wait is game-dll-build at stage game_build, elapsed 61.072s, wait_id game-dll-build:2026-12-10T03:29:49.819Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Agent suggestion

### 2026-12-10T04:10:26.255Z — build-wait-reviewer

build-wait-reviewer independent review 2026-12-10 (wake-302161c3b56b). Prior-mention: user_context_recurrence linked_user_message_count=1 (ctx-98467370788a, the wake prompt itself); no earlier distinct human mention found - confirmed count 1 for this requirement.

OBSERVED (direct):
- Issue readiness 10/10, missing=[] (reproduction/expected/acceptance/paths/proof_expectation all present); no fields added.
- Evidence carries wait_id game-dll-build:2026-12-10T03:29:49.819Z, stage game_build, elapsed 61.072s vs budget 60.0, reason snapshot (sources=738 jobs=1 cpu=100.0 ram_mb=1060.5), request_ids=[build-request-97110c269a34]. Acceptance as written (fields carried + wake queued exactly once) is met: .dev/agent-wake/events.jsonl has exactly one wake.queued for wake-302161c3b56b at 2026-12-10T03:30:51.802Z; later claimed/launched/retry events are adapter redelivery (codex 03:31:04, retry 03:51:31, opencode 03:57:30), not extra queues.
- Terminal attempt behind this wait is game-dll-20261210T032951710843Z-9122a9 (.dev/build-timings/...9122a9.json): request requested 03:29:24.138Z, approved 03:29:24.848Z, queued 03:29:49.763Z, building 03:29:50.107Z, attempt_started/build.started 03:29:51.711/51.759Z, terminal published 03:33:30.447Z, total 218.757s, compile 182.997s, link 11.688s, publish 0.667s, published gen1167 (generation-1167.json status ok, 218.388s). Slowest: src/luau/luau-script-host.cpp 131.016s (ftime parsing 108.94s/91%, preprocessing 69.51s), src/physics/physical-entity.cpp 50.4s. Resource: mean host CPU 96.15%, peak 100%, min available RAM 196.5 MB (206004224 bytes).
- Wait start 03:29:49.819Z ~1.9s before attempt start; trigger ~03:30:50.89Z during game_build. Gen1166 (current at wait start) published 03:20:44Z total 47.984s.
- Concurrent isolated runs pinned to gen1166 were active in the same window (logs/2026-12-10/20261210_032847, _032926, _033007 dev-loop journals, vehicle scenarios).

INFERENCE / UNCERTAINTY (low confidence on cause, high on classification):
- Wait classification is REAL, not spurious: terminal 218.757s >> 60s budget. But contrast vs gen1166 (same luau TU 30.268s, jobs=6, total 47.984s, worker min RAM sample 3079.5 MB) vs gen1167 (131.016s, jobs=1, total 218.388s, min RAM 196.5 MB) is confounded: file content changed again, a second TU added, jobs 6->1 (policy=auto/host saturation), concurrent runs, RAM collapse all covary. Do NOT infer host pressure caused the slow compile without aligned samples.
- Resource gaps for 9122a9 (matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics) are UNKNOWN, never zero; runtime_alignment=unavailable (fresh_server_and_client_journal_evidence_not_matched). Gap_key build-resource-sampling:game-dll-20261210T032951710843Z-9122a9 ALREADY appended to issue-97eab3566b98 and issue-b9edd402e658 (checked docs/issues) - no duplicate posted.

EVIDENCE-DEFECT (same pattern flagged on sibling issue-72c7dbee76fa):
- evidence.generation=1166 is generation current at wait start, not result generation 1167; evidence.build_id is the EXE build id (2026-12-09T06:49:27.878121Z), not the game-dll attempt id 9122a9 which is absent from the issue evidence. Both fields read as result/build identity and will mislead cold readers. Smallest fix (dev-loop/build_friction owner, not claimed here): emit qualified fields current_generation_at_wait_start + attempt_id + result_generation when terminal, keeping request_ids.

POLICY (contrary evidence, owner decision, not decided here):
- Request build-request-97110c269a34 carried expected_seconds=300 (per issue-97eab3566b98 record); postmortem derived budget was 11s (over-5x class). A fixed 60s wait budget fires on essentially every non-trivial build including this successful 218.757s one; sibling issue-0e3fdcdfbf3a already records successful builds of 565.221s/354.102s vs the 60s budget. Whether wait budget should scale with expected_seconds/changed_sources belongs to the dev-loop paths owner.

NEXT DISCRIMINATING CHECK: on next over-budget wait, capture (a) attempt_id + result generation at terminal, (b) matched prebuild baseline + journal-aligned workload so jobs/contention vs intrinsic TU parse cost (ftime parsing 108.94s here) can be separated; compare same-TU compile seconds at jobs>=2 with min-RAM >1GB. Until then cause = unknown. No source edited, no build started, no proof claimed by this reviewer; procedural acceptance verified, policy + evidence-field fix left to owners.
