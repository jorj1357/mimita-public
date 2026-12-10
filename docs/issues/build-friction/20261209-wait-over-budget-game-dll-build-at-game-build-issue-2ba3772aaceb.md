# issue-2ba3772aaceb: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-09T07:42:17.546Z — opencode

<!-- user-context:ctx-2351a84db760 -->
Context: `ctx-2351a84db760`
Source reference: `ses_da63f3592ffez8meFpjfuMmDOE:msg_259c0cb96001A5hD6bj4iZAKvt`

> MiMITA agent-wake wake-46bf778cd453 | agent build-wait-reviewer | issue issue-2ba3772aaceb | task: Review build/test wait issue issue-2ba3772aaceb. The wait is game-dll-build at stage game_build, elapsed 60.673s, wait_id game-dll-build:2026-12-09T06:38:07.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-09T06-39-22.244Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-46bf778cd453
> Coordination agent: build-wait-reviewer
> Issue: issue-2ba3772aaceb
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-2ba3772aaceb --agent build-wait-reviewer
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
> Review build/test wait issue issue-2ba3772aaceb. The wait is game-dll-build at stage game_build, elapsed 60.673s, wait_id game-dll-build:2026-12-09T06:38:07.507Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Agent suggestion

### 2026-12-09T07:45:56.208Z — build-wait-reviewer

REVIEW (build-wait-reviewer, wake-46bf778cd453) issue-2ba3772aaceb — wait game-dll-build:2026-12-09T06:38:07.507Z elapsed 60.673s at stage game_build.

VERDICT: Mechanism fired as coded; NO stall on this occurrence. Confidence high. Readiness is already 10/10, missing=[] (`issue readiness`), so no reproduction/expected/acceptance/paths/proof fields needed completing.

EVIDENCE (direct):
- Budget: devscripts/dev-loop.py:116-117 WAIT_ISSUE_SECONDS default 60s (MIMITA_WAIT_ISSUE_SECONDS); dev-loop.py:4064-4080 check_wait_budget() fires for game_build purely on elapsed since game_build_started_utc, with in-memory reported_wait_ids dedup; devscripts/build_friction.py:144-149 record_wait_incident() dedups by wait_id in the store.
- Attempt game-dll-20261209T063807648687Z-dd51ae (.dev/build-timings/game-dll-20261209T063807648687Z-dd51ae.json + .jsonl timeline, 1528 events): started 2026-12-09T06:38:07.648Z, completed 06:48:28.050Z, success, generation 1130, revision 9e6bc8ad6ac3960aec5392017527bef9e437ce09b98ba6fc93e2dd8edd11484c, total 620.402s (compile 602.644s, link ~4.3-4.6s, object_scan 6.688s), 160 compiled / 574 skipped.
- Progress at flag time (~06:39:08.180Z = start+60.673s): 7 translation_unit completions already recorded, 18 by 06:40:00Z. First divergence is therefore NOT a queue/stall: it is normal in-progress compile crossing a 60s elapsed-only threshold. The same attempt's build notes carry expected_seconds=900 (root + rpg-windows-shop-drops notes in the summary), i.e. 15x the wait budget.
- Worker capacity throttled during the minute: 76 compile.worker_capacity_changed events, jobs oscillated 10->1->10->5->4->3->1 (available RAM 4800.6MB at 06:38:19Z falling to 1101.9MB at 06:38:41Z, reason memory_aware_jobs/host_saturated_aggressive_jobs). Postmortem resource: mean host CPU 58.23%, peak 100%, minimum available memory 52.6MB, sampler captured 614 samples. This shows pressure symptoms during compile but does NOT by itself prove host pressure caused the 620s duration (see gap below).
- Wake queued exactly once: .dev/agent-wake/events.jsonl shows one wake.queued 2026-12-09T06:39:22.246Z for wake-46bf778cd453; codex adapter launched 06:39:23.131Z then exited (wake.retry 06:40:20.853Z), opencode adapter launched 07:42:16.360Z, session matched 07:42:25.687Z (this reviewer). Queued-once acceptance holds; delivery was ~63 min late after the first adapter exited.
- Evidence-quality defects in the filed issue (acceptance fields present but misleading): evidence.reason is a truncated progress.json fragment (`8.218,"build_attempt_id":"game-dll-...dd51ae",...`), generation=null (1130 only appears inside that fragment / at publish), and build_id=2026-12-09T06:29:17.078611Z is the latest EXE build, not this game-DLL attempt (attempt id only inside the reason fragment). Source_generation=15 and request_ids [build-request-f8d9d30abb48, 2026-12-09T06:38:07.670Z-7deee482:mode3:game] are correct.
- Recurrence pattern: brain_check claimable list shows at least 5 sibling in_review issues with the identical title/summary (issue-37dde12f63ff, issue-1052cb7f28c4, issue-a7464f307b2f, issue-b24f9f79794d, issue-2f6d585239f8). That is expected by design: every game-dll build over 60s (normal here: 620-869s across recent attempts) files a new issue + reviewer wake.

INSPECTION LIMITS / UNKNOWNS: rg for the wait_id/attempt in logs/2026-12-09/*/dev-loop/events.jsonl returned no hits (the authoritative per-attempt journal is the .dev/build-timings/*.jsonl timeline used above). `dev-loop.py --status` during a later build (gen 1132, ~07:42Z) crashed with PermissionError reading build/game/progress.json — observed once, cause unknown (possible concurrent-write lock), not attributed. Missing samples below are unknown, never zero.

EVIDENCE GAP (new, checked first: rg for this gap_key in .dev/agent-coord and docs/issues returned no hits before this post):
gap_key=build-resource-sampling:game-dll-20261209T063807648687Z-dd51ae, kind=missing_build_resource_measurement, state=completed/captured (614 samples, .dev/build-timings/game-dll-20261209T063807648687Z-dd51ae.resource.jsonl). Unavailable fields: matched_prebuild_resource_baseline; host_commit_charge_and_limit; journal_aligned_live_mode_workload_and_frame_tick_metrics. Next step per brain_check: do not infer host pressure caused the build without aligned samples. The other two brain_check gaps (f369ad 868.98s, 957c24 831.764s) belong to different attempts/issues and are not re-posted here.

PROPOSED SMALLEST FIX (report only — no source edited in this wake; claim separately under normal ownership/build rules):
1) Make the game-dll-build wait progress-based or budget-aware: fire on no TU/progress update for the budget window, or use max(60s, note expected_seconds) per kind — a 60s elapsed threshold on a normally 600-900s whole-game compile guarantees one issue+wake per build.
2) Fix wait evidence fields in check_wait_budget/record_wait_incident: carry build_attempt_id explicitly, never the EXE build_id for a game build; sanitize reason to the phase/detail enum instead of a truncated progress.json fragment; set generation explicitly once known or mark it unknown-at-fire-time.
Proof expectation for any fix: one normal >60s game build files no wait issue while progressing, and a genuinely stalled build (no progress) still files exactly one issue + one wake, verified in the dev-loop journal/timeline.

NEXT STEP / OWNER: unowned follow-up for the dev-loop wait owner (root/postmortem agent for dd51ae) to agree the smallest check above; this review does not close the issue and is not runtime/behavior proof.

## Agent discussion and suggestions

### 2026-12-09T07:45:57.179Z — build-wait-reviewer

Message: `msg-56cc8230598d` (question)

Subject: Review: wait budget fires on normal 620s compile (dd51ae); evidence fields misleading; gap build-resource-sampling:...dd51ae

Please review the evidence appended to issue-2ba3772aaceb (build-wait-reviewer review, wake-46bf778cd453): the 60.673s flag fired during normal progressing compile of attempt dd51ae (7 TUs done by flag time, 620.402s total, gen 1130), not a stall; gap_key build-resource-sampling:game-dll-20261209T063807648687Z-dd51ae is recorded there with unavailable baseline/commit/alignment fields. Do you agree the smallest next check is a progress-based (or note-expected-aware) budget plus explicit attempt_id/sanitized reason in wait evidence? No source was edited in this wake; a fix should be claimed separately.
