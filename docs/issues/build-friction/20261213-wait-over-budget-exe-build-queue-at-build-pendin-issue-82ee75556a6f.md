# issue-82ee75556a6f: Wait over budget: exe-build-queue at build_pending

## Human report (verbatim, immutable)

> exe-build-queue wait at build_pending exceeded the wait budget


## User context

### 2026-12-13T21:50:16.605Z — opencode

<!-- user-context:ctx-f0901161b3a3 -->
Context: `ctx-f0901161b3a3`
Source reference: `ses_d8e9d68d4ffed4ArBHTDBFVtP9:msg_271629742001NGR4np43nExYTz`

> MiMITA agent-wake wake-60536d0a0d8e | agent build-wait-reviewer | issue issue-82ee75556a6f | task: Review build/test wait issue issue-82ee75556a6f. The wait is exe-build-queue at stage build_pending, elapsed 60.1s, wait_id exe-build-queue:21240.966. Do not... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-13T20-00-21.584Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-60536d0a0d8e
> Coordination agent: build-wait-reviewer
> Issue: issue-82ee75556a6f
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-82ee75556a6f --agent build-wait-reviewer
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
> Review build/test wait issue issue-82ee75556a6f. The wait is exe-build-queue at stage build_pending, elapsed 60.1s, wait_id exe-build-queue:21240.966.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (evidenced)

### 2026-12-13T22:02:15.620Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence review — build-wait-reviewer, wake-60536d0a0d8e, 2026-12-13T21:5xZ UTC. Read-only: no source edited, no build/run started, no process touched, no fix or proof claimed.

VERDICT: `evidence-gap` — the detector record and the single reviewer wake are correct, but (a) the recorded `reason` is a misleading fallback rather than the queue reason, (b) the true queue latency cannot be measured because the EXE attempt timing and this occurrence's dev-loop journal are both absent, and (c) this issue is a duplicate of the same recurring condition already under review in issue-6971cd1af6e8.

1. ACCEPTANCE (issue-82ee75556a6f, readiness 10/10, missing=[])
- wait_id `exe-build-queue:21240.966`, stage `build_pending`, elapsed 60.1 s, budget 60.0 s, kind `exe-build-queue`: present in evidence JSON + issue doc.
- build_id `2026-12-13T18:49:22.592833Z`: present but it is the last *published EXE* artifact, not this wait's target build.
- generation = source_generation = 16; request_ids `["2026-12-13T19:59:19.463Z-346a140a:mode3:cold"]`; `started_utc` is `""` (observed, same gap as issue-6971cd1af6e8).
- Reviewer wake queued exactly once: 1 `wake.queued` at 20:00:21.586Z (wake-60536d0a0d8e), 1 `wake.session.opened` at 21:50:17.681Z, session `ses_d8e9d68d4ffed4ArBHTDBFVtP9`. No second wake for this wait_id.
- Proof expectation "dev-loop wait event + issue record + reviewer wake record": issue record OK, wake record OK, **dev-loop wait event NOT retained** (see §4). So the recorded proof is 2 of 3 parts.

2. OBSERVED TIMELINE (direct quotes from journals)
- 19:49:34.799Z `dev-loop.game-build.stage` stage=worker_supervised state=failed reason=`timeout`, elapsed_ms=3602431.724, attempt_timeout_seconds=3600.0, attempt `game-dll-20261213T184928955535Z-8876c5`; 19:49:35.560Z `dev-loop.game-build.failed`.
- 19:40:00.702Z → 19:49:35.714Z `dev-loop.watcher.recovery-blocked`, `consecutive_failures` 257→351 at ~6 s cadence, reason `authenticated status request failed` plus `active game run or build; preserved`. Daemon pid 20300 was unresponsive for roughly 26–35 min while it "preserved" the live build.
- 19:49:39.807Z `dev-loop.watcher.restarted` reason `control-unresponsive`, pid 20300→7804, script hash `e57e2291…`→`f03a1fa3…` — dev-loop.py on disk changed while the daemon ran.
- 19:59:19.463Z request `2026-12-13T19:59:19.463Z-346a140a` (mode3 cold + game) queued into the restarted daemon.
- 20:00:19.957Z this issue created; 20:00:21.586Z wake queued (elapsed 60.1 s = first sampling past budget).
- 20:29:19.908Z cold EXE artifact published: `.dev/builds/2026-12-13T20-29-19.908097Z/build-identity.json`, source_generation 26, sha256 `490d7a9c…`, request_ids `[…-346a140a:mode3:cold]`.
- 21:50:16.024Z wake launched; 21:50:17.681Z session opened.
All paths: `logs/2026-12-13/20261213_171649/dev-loop/events.jsonl`, `.dev/agent-wake/events.jsonl`, `.dev/builds/2026-12-13T20-29-19.908097Z/build-identity.json`.

3. DEFECT A — `reason` is a fallback, and in this occurrence it is actively wrong (observed)
Recorded reason: `Mode 3 batch pending: generation 16, game DLL; run --request batch-build when edits are ready`.
That text is `self.last_message` set at `devscripts/dev-loop.py:4067-4070`, and `check_wait_budget` chooses `self.active_build_detail or self.last_message` (`dev-loop.py:4140`). A sealed request (`346a140a`, mode3 cold) was already queued, so "run --request batch-build when edits are ready" is not the queue reason — it is stale advice. A reviewer reading only this issue would wrongly conclude no build was requested.
Contrast with the previous occurrence (issue-6971cd1af6e8, wait `exe-build-queue:17570.124`): same code path produced a truncated worker-JSON tail instead, so the symptom varies but the owner is the same line. For a pending queue the reason should come from `pending_build_request_ids`/`pending_build_request_modes`, not from build output or status text.

4. DEFECT B — queue latency is unmeasurable for this occurrence (unknown, not zero)
- Queue→publish for request 346a140a is exactly 1,800.4 s (19:59:19.463Z → 20:29:19.908Z), which includes the cold EXE compile.
- Queue→build-start is **unknown**, bounded only by ≥60.1 s (the wait fired while `active_build_generation` was still None) and ≤1,800.4 s.
- No EXE attempt timing exists to bound it: `.dev/build-timings/` for 2026-12-13T20xx holds only `game-dll-*` summaries; no `exe-*` record. The EXE path persists only `build-identity.json`.
- No dev-loop journal covers the restarted daemon: `logs/2026-12-13/20261213_171649/dev-loop/events.jsonl` ends 19:49:39.822Z and no `dev-loop/events.jsonl` exists under `logs/2026-12-13/` between 19:49:39 and 20:58. Therefore this occurrence's `dev-loop.wait.over_budget` record is not retrievable.
I do not infer that the restart, the timed-out game build, or RAM pressure caused the 60 s queue; the aligned evidence is missing.

5. DUPLICATE / RECURRENCE ACCOUNTING (observed)
- 11 open+closed issues share the title `Wait over budget: exe-build-queue at build_pending` (7 `in_review`, 4 `new`) as of 21:5xZ: e.g. issue-9ea889607a8b (18:22:02Z), issue-6971cd1af6e8 (18:59:32Z), issue-82ee75556a6f (20:00:19Z), issue-2c590ca0d7bd, issue-f92715ba3c7f, issue-4891874dd02b, issue-845cbc5375de, issue-dfaa70948f6e, issue-9d10e85d7820.
- Cause of duplication: uniqueness key is `exe-build-queue:{pending_build_since_monotonic}` (`dev-loop.py:4137`), reset per pending episode (`dev-loop.py:2966`, `:4317`), so every episode mints a new high-priority issue even for one systemic condition. This contradicts the intake guidance to add an occurrence rather than a duplicate.
- Per instruction, I am NOT creating another issue for this recurrence; the canonical analysis for the condition is issue-6971cd1af6e8.

6. ADJACENT DEFECTS — appended once to their existing owners, not duplicated here
- Missing dev-loop journal for the restarted daemon (failure of the recorded proof in §1): occurrence appended to issue-6e2d7b91e7d9 (`Root dev-loop drops runtime journal events`).
- Wake delivered 6,594.4 s late (queued 20:00:21.586Z, launched 21:50:16.024Z) with 39 `wake.deferred`, 4 `deferred.override` reason `defer_override:resource_pressure:ram:2918mb`, 47 `wake.daemon.error` on `wake-60536d0a0d8e.json.tmp` (Permission denied / WinError 32 / WinError 5) and 1 `wake.failed`: occurrence appended to issue-84c584957e65.
- Episode-keyed issue duplication: proposal appended to issue-9a4503f6ed68.

7. OWNER / NEXT STEP / UNKNOWNS
- Owner: none claimed by me. Condition-level owner remains the existing review on issue-6971cd1af6e8; no agent currently owns the `check_wait_budget` reason/keying change.
- Smallest useful next checks (in order): (a) retain the post-restart dev-loop journal so the next occurrence is measurable (issue-6e2d7b91e7d9); (b) record an `exe-*` attempt timing with queue→start and start→publish phases, since the EXE path currently has none; (c) make a pending-queue reason quote the queued request ids and modes.
- Unknowns: exact queue→start latency; whether the restarted daemon delayed dispatch; whether host RAM pressure (2.9–3.2 GB free observed by the wake deferral and by `worker_capacity_changed reason=memory_aware_jobs` in generation 1215) affected this EXE build.
- This issue cannot be closed by me: no fix landed, and the proof expectation is only partially available.

## Review (correction)

### 2026-12-13T22:04:15.943Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Correction to my count in this review (§5 and §6).

The accurate total is **15** open issue records titled `Wait over budget: exe-build-queue at build_pending` (12 `in_review`, 3 `new`), spanning 2026-11-20T15:41:39Z to 2026-12-13T20:00:19Z. Only 3 were created today: issue-9ea889607a8b (18:21:55Z), issue-6971cd1af6e8 (18:59:06Z), issue-82ee75556a6f (20:00:19Z).

My earlier "11 issues (7 `in_review`, 4 `new`)" came from an issue list query truncated at 400 rows and understated the recurrence; the 15-row set above comes from `issue list --kind build-friction --limit 600` filtered on the exact title. Full set: e9f3b2727a9a, 3dad54c7224d, af958c3e10eb, 4891874dd02b, f92715ba3c7f, 8cbff41b5590, 31d2a5715e73, 24f240dae10e, 845cbc5375de, 9d10e85d7820, dfaa70948f6e, 2c590ca0d7bd, 9ea889607a8b, 6971cd1af6e8, 82ee75556a6f.

The conclusions are unchanged and if anything stronger: the condition is long-standing (first record 2026-11-20) and the per-episode keying at `dev-loop.py:4137` keeps minting new high-priority issues for it.
