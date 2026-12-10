# issue-dfaa70948f6e: Wait over budget: exe-build-queue at build_pending

## Human report (verbatim, immutable)

> exe-build-queue wait at build_pending exceeded the wait budget


## User context

### 2026-12-09T07:42:17.597Z — opencode

<!-- user-context:ctx-958b966e1852 -->
Context: `ctx-958b966e1852`
Source reference: `ses_da63f3577ffeow91RmJBnF0CDR:msg_259c0cb98001e7jN0EGs3o9IAX`

> MiMITA agent-wake wake-494c65378d24 | agent build-wait-reviewer | issue issue-dfaa70948f6e | task: Review build/test wait issue issue-dfaa70948f6e. The wait is exe-build-queue at stage build_pending, elapsed 60.236s, wait_id exe-build-queue:3244.626. Do no... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-09T06-39-08.798Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-494c65378d24
> Coordination agent: build-wait-reviewer
> Issue: issue-dfaa70948f6e
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-dfaa70948f6e --agent build-wait-reviewer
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
> Review build/test wait issue issue-dfaa70948f6e. The wait is exe-build-queue at stage build_pending, elapsed 60.236s, wait_id exe-build-queue:3244.626.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Agent suggestion

### 2026-12-09T07:47:18.465Z — build-wait-reviewer

Review (build-wait-reviewer, wake-494c65378d24): wait_id exe-build-queue:3244.626 kind=exe-build-queue stage=build_pending elapsed=60.236s budget=60.0s request_ids=[2026-12-09T06:38:07.670Z-7deee482:mode3:cold] generation=source_generation=15. Readiness 10/10 missing=[] (verified issue readiness), so reproduction/expected/acceptance/paths/proof_expectation already complete; nothing added via issue context. TIMELINE (observed): batch request 7deee482 sealed 06:38:07.670Z with :mode3:game and :mode3:cold targets; game attempt game-dll-20261209T063807648687Z-dd51ae started 06:38:07.648Z, succeeded 06:48:28.050Z (620.402s, generation 1130, .dev/build-timings/game-dll-20261209T063807648687Z-dd51ae.json); issue created 06:39:08.256Z at the 60.236s threshold crossing only; cold EXE published 06:49:27.878121Z:549b48b5... (state build_identity request_ids=[...7deee482:mode3:cold], source_generation 15), so total request-to-publish was 680.208s, not 60.236s. Inference (medium confidence): EXE started after the game target reached terminal ~06:48:28Z (queue ~620s, EXE build ~59s); no exe-build timing file for this attempt was found, exact EXE start is unknown. Run 20261209_065040_01 launched 06:50:40Z with that artifact (its dev-loop/events.jsonl). CAUSE (high confidence serialization, not a stall/lost queue): cold target queued behind the same-batch game target under the one-build-at-a-time rule; dd51ae postmortem: compile 602.6s dominates, jobs=1 host_saturated_aggressive_jobs in later gen1131 samples, peak host CPU 100%, min free RAM 53MB, max per-TU queue wait 572.1s. ACCEPTANCE: wait_id/stage/elapsed/budget/request_ids present and exactly one wake queued (agent-wake events wake.queued 06:39:08.802Z; request wake-494c65378d24 attempts=2, codex claimed 06:39:21Z then opencode fallback launched 07:42:16Z - delivery took ~63min, observed). FIRST DIVERGENCE (high confidence, code+evidence): evidence.reason/build_id/started_utc are defective for the queue branch. dev-loop.py:4055 sets reason=active_build_detail, i.e. the last-240-char tail of the ACTIVE GAME worker line (here the fragment embeds build_attempt_id ...dd51ae, generation 1130), not an EXE-queue reason; build_id (4059) is the previous successful EXE 2026-12-09T06:29:17.078611Z; started_utc is empty (4058, active_build_started_utc); generation==source_generation==15 duplicates one value (4060-4061). Same fragment pattern recurs in issue-9d10e85d7820 (06:16Z, 65.057s, already reviewed) and Dec-07/08 game-dll waits - systemic. JOURNAL GAP: no dev-loop.wait.over_budget/wait_id event for 3244.626 in any logs/**/dev-loop/events.jsonl (searched; positive control: the 07:42:16Z game-dll wait event DEV_RUNTIME_3c4cbb91 for issue-fbc19d03a60a IS found in 20261209_065040_01 by the same search). record_runtime_event no-ops without events_path (dev-loop.py:2462-2464, call sites 4095/4101) and no shared run was active 06:39Z (isolated run 20261209_063010 stopped 06:31:00Z, next run starts 06:50:40Z) - inference medium-high confidence the journal events were dropped; proof expectation therefore partially met: issue record + wake record yes, dev-loop journal event missing/unknown (never treated as zero). RECURRENCE: issue-9d10e85d7820 at 06:16:16Z is the same kind/stage 23min earlier; record_wait_incident keys uniqueness on the exact monotonic wait_id (build_friction.py:147-149,165-170; dev-loop.py:4051-4052), so each pending period mints a new issue+wake, conflicting with the wake template instruction to add an occurrence instead of a duplicate (build_friction.py:246-247) - owner decision needed, not fixed here; this review is appended to this issue only, no duplicate created. EVIDENCE GAPS: brain_check.build_resource_gaps lists dd51ae (this wait's blocker), f369ad (gen1131, 868.98s), 4c4aac (313.41s); checked issue-136d4553ff92 doc first - none of the three gap_keys present, so each is appended there once by this review; missing fields stay unknown. NEXT STEP (owner unclaimed, code fix reported not claimed): in the queue branch use a real pending-since UTC and request/blocking-attempt-derived reason, label build_id as previous-successful, persist the wait journal event without an active run, and decide occurrence-aggregation vs per-wait issues; smallest check is a test_build_friction-style unit test for the queue branch. Do not auto-close on this review; no source edited, no build started, no files claimed.
