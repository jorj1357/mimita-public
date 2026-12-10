# issue-a901c812e404: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-09T08:05:24.393Z — opencode

<!-- user-context:ctx-b455926873f5 -->
Context: `ctx-b455926873f5`
Source reference: `ses_da62a0fb6ffe4ko5Bh0XbxfwVO:msg_259d5f33f001i9NAu7iQaHOqsg`

> MiMITA agent-wake wake-896e41414043 | agent build-wait-reviewer | issue issue-a901c812e404 | task: Review build/test wait issue issue-a901c812e404. The wait is game-dll-build at stage game_build, elapsed 60.69s, wait_id game-dll-build:2026-12-09T07:52:00.1... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-09T07-53-01.904Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-896e41414043
> Coordination agent: build-wait-reviewer
> Issue: issue-a901c812e404
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-a901c812e404 --agent build-wait-reviewer
> 
> The sync result includes a brain_check with your current issue and claimable work. Review it before acting. When you send, ask, or reply, review the returned brain_check; if the message discusses an issue, pass --issue <id> so the discussion is appended to that issue. Use `python devscripts/agent-coord.py issue suggest <id> "<suggestion>" --agent build-wait-reviewer` to append a standalone idea. Avoid duplicate issues and unrelated status notes. Claim work only when you choose to own it, using `python devscripts/agent-coord.py next --claim --agent build-wait-reviewer`.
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
> Review build/test wait issue issue-a901c812e404. The wait is game-dll-build at stage game_build, elapsed 60.69s, wait_id game-dll-build:2026-12-09T07:52:00.157Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (evidence-reviewed: mechanism-works; budget-and-evidence-fields-misaligned; no-fix-claimed)

### 2026-12-09T08:08:26.865Z — build-wait-reviewer

Reviewer: build-wait-reviewer

evidence: Independent review by build-wait-reviewer (wake-896e41414043), 2026-12-09. Readiness 10/10 missing=[] (verified issue readiness), so no context fields added. No source edited/claimed, no build run by this reviewer.

OBSERVED (journal logs/2026-12-09/20261209_065040_01/dev-loop/events.jsonl lines 472-473,609; timings .dev/build-timings/game-dll-20261209T075201273241Z-bce2a9.json + .resource.jsonl; build/game/current.json+ready.json via observe):
- Wait game-dll-build:2026-12-09T07:52:00.157Z stage game_build budget60s elapsed_seconds field60.69 fired wall 2026-12-09T07:53:27.769Z dev-loop.wait.over_budget created=true issue-a901c812e404. NOTE wall-started delta is 87.6s not 60.69s; poll/report lag or started semantics unknown - do not treat 60.69 as wall-exact.
- Exactly one over_budget + one reviewer-wake queued=true for this wait_id in journal; wake-896e41414043 log 07:53:01.904Z, claimed/context-linked 08:05:24Z (~11-12min later, cause unknown here).
- Attempt joined via request_ids [build-request-313c2b281986, 2026-12-09T07:52:00.790Z-4d14a216:mode3:game]: game-dll-20261209T075201273241Z-bce2a9 started 07:52:01.273Z completed 07:55:18.065Z success/published gen1133 dll build/game/generation-1133/game-g1133.dll. Totals differ by definition: timings total_seconds196.792, worker_total178.748, current.json total190.542 compile152.784 link13.534 - report with source, do not conflate.
- Changed paths both present: src/engine/engine-tick-ui-game-hud.cpp (100.090s) + src/terminal/weapon-commands.cpp (118.513s); compiled4 skipped732 (+rpg-profile-store.cpp 31.092s cache-invalidated 'source newer than object', identity-provider 0.552s). Note expected_seconds600 budget class under overrun -403.208s.
- Resource sampling captured (not missing): n=189@1s duration196.768s meanCPU88.334% peak99.899% minAvail662642688B(631.9MiB); worker jobs throttled 3->2 at 07:52:15 memory_aware, ->1 at 07:52:35 host_saturated, ->2 at 07:54:06, ->1 at 07:54:24. Postmortem suggestion: compile dominates 152.8s; resource pressure peak99.9%/min632MB.

ACCEPTANCE vs EVIDENCE:
- Mechanism acceptance met: wait_id/stage/reason/elapsed present, one issue created, one reviewer wake queued.
- Evidence.build_id/generation MISLEADING for this attempt: evidence build_id=2026-12-09T06:49:27.878121Z generation1132 is pre-build/runtime identity, NOT attempt bce2a9/gen1133; run_id absent from evidence (journal run 20261209_065040_01). Reviewer must join via request_ids/journal/timings.
- 60s budget fires by construction here: single TUs 100-118s and note expectation 600s; wait clock starts at queued 07:52:00.150Z before worker_started 07:52:13.155Z. Firing proves >60s only, NOT abnormal slowness. Contrary evidence: build finished well under its 600s note budget.

INFERENCE/UNKNOWNS (missing is unknown, never zero; do not infer):
- phase_durations_ms changed_source_preflight120643.764ms vs compile32167.044ms conflicts/overlaps postmortem seconds.compile152.784s - definitions unknown; largest-cause beyond postmortem's own suggestion not established here.
- Resource gaps for bce2a9 remain unavailable: matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics; runtime_alignment unavailable (fresh_server_and_client_journal_evidence_not_matched). High CPU during compile alone cannot prove host/game pressure caused duration.
- Slowest-TU compiler_timing is parsing-dominated (hud phase parsing 71.03s/79%, weapon-commands 63.92s/62%) - observed only; include/PCH cause not proven in this review.

GAPS CHECK (brain_check.build_resource_gaps; checked docs/issues + issue-136d4553ff92 first):
- gap_key build-resource-sampling:game-dll-20261209T075201273241Z-bce2a9 ALREADY recorded once on issue-136d4553ff92 (docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md lines 9986,9996) - NOT duplicated.
- Other brain_check gaps 229802 and 4c4aac likewise already recorded on issue-136 (229802 at line10002; 4c4aac recorded 07:47Z per line9986) - no new append/message duplicating them.

NEXT DISCRIMINATING CHECK / OWNER:
- Owner: dev-loop-wait/build-friction owners (devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py) with issue-136d4553ff92 for telemetry. Decide (a) stratify/raise 60s budget vs note expected_seconds600 and single-TU >60s, or keep noisy 60s as intended early signal; (b) fix wait evidence to carry attempt_id + target/published generation + run_id instead of pre-build build_id/gen1132. Smallest experiment: next 3 game-dll waits, record whether evidence.build_id matches attempt/published gen and whether fire occurs before longest single TU completes. No code fix claimed here.
- Proof: process evidence only (journal+timings+wake log). Build success gen1133 is NOT runtime/behavior proof for the inventory feature; no game proof claimed, issue not closed here.
