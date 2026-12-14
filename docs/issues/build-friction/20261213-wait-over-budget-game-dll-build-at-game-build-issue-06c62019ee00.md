# issue-06c62019ee00: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-14T02:44:02.014Z — opencode

<!-- user-context:ctx-85c4b12ba0c9 -->
Context: `ctx-85c4b12ba0c9`
Source reference: `ses_d8d9078c6ffe3pibb4S9qgGyel:msg_2726f87ef0015Wm5nYJJLwaYaR`

> MiMITA agent-wake wake-95593d8079c6 | agent build-wait-reviewer | issue issue-06c62019ee00 | task: Review build/test wait issue issue-06c62019ee00. The wait is game-dll-build at stage game_build, elapsed 60.717s, wait_id game-dll-build:2026-12-13T22:50:29.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-13T22-51-31.210Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-95593d8079c6
> Coordination agent: build-wait-reviewer
> Issue: issue-06c62019ee00
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-06c62019ee00 --agent build-wait-reviewer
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
> Review build/test wait issue issue-06c62019ee00. The wait is game-dll-build at stage game_build, elapsed 60.717s, wait_id game-dll-build:2026-12-13T22:50:29.326Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (evidence-recorded)

### 2026-12-14T02:53:48.519Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Read-only review by build-wait-reviewer (wake wake-95593d8079c6). No source edit, no build, no lease claimed, no runtime run.

## 1. The wait was real (not a false positive)

- wait_id `game-dll-build:2026-12-13T22:50:29.326Z`; `build-request-5f61332a92e8` moved queued→building at 22:50:29.323Z/22:50:29.402Z (`.dev/agent-coord/events.jsonl` seq 57580/57581).
- Attempt `game-dll-20261213T225029880366Z-009bf6` ran 22:50:29.949Z → 22:55:45.706Z = **315.7 s**, exit 0, published **generation 1218** (`.dev/build-timings/game-dll-20261213T225029880366Z-009bf6.jsonl`, `build.completed`).
- So at detection the 60.717 s wait covered ~19% of a build that compiled 26 translation units (`build/game/current.json` `compile_seconds` 189.172 for the same header fan-out). The 60 s budget tripped legitimately on a normal whole-game incremental build.

## 2. Journal + issue record present (acceptance, part 1)

- `dev-loop.wait.over_budget` at 22:51:33.130Z, issue `issue-06c62019ee00`, `created: true`, wait_id/stage/elapsed/budget/build_id/generation/source_generation/request_ids all present (logs/2026-12-13/20261213_221411/dev-loop/events.jsonl line 181).
- `build/game` evidence name in evidence: build_id `2026-12-13T22:06:25.736983Z`, request `build-request-5f61332a92e8`, generation 1217/source_generation 39 — those are the *previous* published values at stage entry, consistent with the snapshot taken before attempt 009bf6 finished.
- Readiness `issue readiness` = ready, score 10/10, missing [].

## 3. Reviewer wake queued exactly once (acceptance, part 2)

- Exactly one `wake.queued` for wake-95593d8079c6: 22:51:31.215Z (`.dev/agent-wake/events.jsonl`).
- No duplicate issue: `build_friction._wait_issue()` keys on wait_id and `DevLoop.reported_wait_ids` dedupes; only one build-friction issue carries this wait_id (list of 200 checked).
- `dev-loop.wait.reviewer-wake` journaled at 22:51:33.079Z with `queued: true`.

## 4. Divergences (each with pinned evidence)

### A. Reviewer wake reached the reviewer 3 h 52 m after the queue — acceptance met in letter, not in intent

Timeline for wake-95593d8079c6:
| UTC | event |
|---|---|
| 22:51:31.215 | `wake.queued` |
| 22:51:33.024 | first `wake.deferred` `build_in_progress:game_dll_building` |
| 22:51:33 → 02:34:42 | **77 `wake.deferred`**: 26 `game_dll_building`, 51 `batch_build_pending` |
| 00:56:29.705 | `wake.claimed` adapter codex |
| 00:56:29.778 | `wake.launched` codex pid 28344 |
| 00:57:18.737 | `wake.retry` → opencode (codex exited; log shows model-cache/model errors from 00:56:30Z) |
| 02:44:01.161 | `wake.claimed` adapter opencode |
| 02:44:01.179 | `wake.launched` opencode pid 6652 |
| 02:44:02.067 | `wake.session` ses_d8d9078c6ffe3pibb4S9qgGyel |

Mechanism, stated by the code: `agent-wake.py` `max_active_wakes_during_build = 0` and the build gate is `deferred(..., overridable=False)` (agent-wake.py:192-193), so `max_defer_seconds = 1800` can never rescue a reviewer while builds are active or batch-pending. With a near-continuous build train this defers the review for hours. This same symptom (codex primary fails, opencode fallback not drained promptly) is the already-open **issue-84c584957e65**; this occurrence was appended there rather than opening a duplicate.

### B. Concurrent agent-wake daemons race on the same request file

- **300** `wake.daemon.error` records mention wake-95593d8079c6 between 22:51:54.979Z and 02:43:26.028Z across **8 daemon PIDs** (1916, 5252, 15936, 17536, 23884, 25344, 27256, 31724): 134 `[WinError 5] Access is denied`, 83 `[Errno 13] Permission denied`, 81 `[WinError 32] ... being used by another process`, 2 `[WinError 2]`, all on `wake-95593d8079c6.json.tmp -> wake-95593d8079c6.json`.
- Direct observation: two daemons deferred the same wake 63 ms apart (22:55:49.034 pid 5252, 22:55:49.097 pid 23884).
- Inference (labelled inference, not proven): `build_friction.wake_reviewer()` runs `agent-wake.py run --once` on every created issue while a persistent daemon is already running, so competing processes drain the same queue. Worth one bounded check by the wake owner; not claimed by me.

### C. The recorded `reason` is not a reason

The evidence `reason` is a truncated fragment of the worker progress record:
`cremental","raw":"tree SSA incremental : 0.17 ( 1%) 961k ( 0%)","wall_seconds":0.17,...`
Same shape on issue-fc441307eca9 (`0016.0,"build_attempt_id":...`) and issue-6ccbd0188b5e (`tree FRE","raw":...`), while other occurrences carry readable text ("building whole-game revision 4fe70986f140"). First divergence point: `DevLoop.game_build_detail`, read into the wait dict at dev-loop.py:4157, can hold the truncated progress tail. Acceptance text says the issue must carry a `reason`; it does, but it is unusable for triage. Owner and fix not claimed here — the smallest check is one bounded reason source (`building whole-game revision <sha12>` style) instead of the truncated progress record.

## 5. Assessment

For this occurrence the literal acceptance holds: one wait_id, one journal event, one issue, exactly one queued reviewer wake, no duplicate issue. The two real defects are dispatch latency (A, B) and evidence quality (C); both are handed to existing owners, neither is closed or self-approved here. No runtime/behavior proof is claimed — this is a dev-loop tooling issue and its proof expectation (wait event + issue + wake record) is the evidence pinned above.
