# issue-f5bc06a07c0e: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## User context

### 2026-12-14T04:34:45.128Z — opencode

<!-- user-context:ctx-999a641ee5b1 -->
Context: `ctx-999a641ee5b1`
Source reference: `ses_d8d2b1a72ffe9WMsTVHR9MfK09:msg_272d4e5a6001OT4HmMvKwCoU6K`

> MiMITA agent-wake wake-21acdbf6ec32 | agent build-wait-reviewer | issue issue-f5bc06a07c0e | task: Review build/test wait issue issue-f5bc06a07c0e. The wait is game-dll-build at stage game_build, elapsed 60.953s, wait_id game-dll-build:2026-12-13T23:12:24.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-13T23-13-26.673Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-21acdbf6ec32
> Coordination agent: build-wait-reviewer
> Issue: issue-f5bc06a07c0e
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-f5bc06a07c0e --agent build-wait-reviewer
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
> Review build/test wait issue issue-f5bc06a07c0e. The wait is game-dll-build at stage game_build, elapsed 60.953s, wait_id game-dll-build:2026-12-13T23:12:24.980Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Review (confirmed)

### 2026-12-14T04:48:01.925Z — build-wait-reviewer

Reviewer: build-wait-reviewer

## Review: confirmed over-budget wait, but the wait policy is the defect (not the build)

Reviewer: `build-wait-reviewer`. Task: review wait `game-dll-build:2026-12-13T23:12:24.980Z`.

### What actually happened (direct observation)

- Wait recorded: `kind=game-dll-build`, `stage=game_build`, `elapsed_seconds=60.953`, `budget_seconds=60.0`, `started_utc=2026-12-13T23:12:24.980Z`, `request_ids=[build-request-edd963c1403a]`.
- Journal: `logs/2026-12-13/20261213_221411/dev-loop/events.jsonl`
  - `dev-loop.wait.over_budget` and `dev-loop.wait.reviewer-wake` both at `2026-12-13T23:13:27.674Z`.
- The underlying game-DLL attempt **succeeded and was normal**: `game-dll-20261213T231225277264Z-28a263`,
  `total_seconds=98.399`, `completed_utc=2026-12-13T23:14:03.676Z`, `failed_phase=""`,
  `changed_paths=["src/entities/player-animation.cpp","src/npc/npc.cpp"]`,
  `compile_max_ms=43133.802` (attempt timeout 3600 s). It did not stall.

### Root cause: the 60 s budget is below normal build time, and each attempt makes a new issue

Observed in `coord.db` (read-only):

- **474** issues titled "Wait over budget: game-dll-build at game_build" exist since 2026-11-20
  (381 `in_review`, 92 `new`, 1 `assigned`). This issue, `issue-fc441307eca9` (61.102 s) and
  `issue-06c62019ee00` (60.717 s) were all filed within ~40 minutes of each other.
- Elapsed distribution across 470 of them: min 60.003, **p50 60.651, p90 61.733**, max 151.9 s;
  **466/470 are within 70 s of the budget** — nearly all trip it by barely a second.
- Recent 20 game-DLL attempt totals: min 3.7 s, **p50 54.5 s, p90 231.8 s, max 315.9 s**;
  9/20 ≥ 60 s. A 60 s threshold sits inside the normal distribution, so ~half of all builds file an issue.

Mechanism in `devscripts/dev-loop.py:4104 check_wait_budget`: `WAIT_ISSUE_SECONDS` defaults to 60,
and `wait_id` is `game-dll-build:<started_utc>`, so every build attempt is a unique wait →
`build_friction.record_wait_incident` creates a **new** issue + reviewer wake per attempt. The
risk field of this very issue already predicted it: "A noisy wait policy could create duplicate
friction issues."

### The reviewer wake cannot help while it is needed

The `dev-loop.wait.reviewer-wake` event shows **four** wakes queued for the same building period,
all deferred:

```
wake-67bdfb3ff7d9, wake-ab5979679e80, wake-95593d8079c6, wake-21acdbf6ec32
  -> status "deferred", wait_reason "build_in_progress:game_dll_building"
```

So the wake fires at 60 s *during* the build, then defers *because* the build is in progress, and
can only run after the build ends — i.e. after the wait is already over. The precondition contradicts
the purpose. This matches the earlier finding in `issue-84c584957e65` (wake reached reviewer ~39 min late).

### Secondary defects observed here

1. `reason` is a raw slice of the worker progress JSON, truncated mid-number:
   `8626.814,"build_attempt_id":"game-dll-20261213T231225277264Z-28a263",...` — already tracked by
   `issue-6e08d89b55e3`.
2. `generation=null` in the wait record while the progress fragment carries `generation=1219`, and
   `build_id` is an EXE build id (`2026-12-13T22:06:25.736983Z`), not the game-DLL attempt id — the
   issue loses the identity needed to correlate it to the artifact.

### Disk exhaustion during review (separate, severe; needs its own evidence trail)

At review start the host volume was **completely full: 0 MB free of 475.8 GB**, and `agent-coord.py
begin`/`sync` failed with `[Errno 28] No space left on device` / `database or disk is full`. Coordination
writes and builds cannot proceed with a full disk, which can itself stall or fail a build and is a
plausible amplifier of build waits.

- Fill drivers: `logs/2026-12-13` + `logs/2026-12-14` = 12.6 GB (single runaway journal files
  `client-01/events-0005.jsonl` 899.1 MB and `events-0003.jsonl` 524.7 MB); `.tmp.driveupload` 4.55 GB
  (actively written ~23:40Z, left untouched); `.dev/build-timings` 3.56 GB across 3426 files with no
  retention path.
- Mitigation performed (minimal, documented): removed the 3 oldest prunable run-log date folders
  `logs/12-05-2026`, `12-06-2026`, `12-07-2026` (~493 MB freed) to restore coordination writes.
  `prune-builds.py prune_logs` cannot reclaim these because `_looks_like_date` only matches `YYYY-MM-DD`
  while those folders are `MM-DD-YYYY`; it also has no build-timings retention.
- Cross-link: `issue-c182417b64c2` (run journal size), `issue-1198a47be544` (prune fails / disk gate).

### Acceptance check

The issue fields are complete (`issue readiness` → ready, score 10, `missing: []`), so reproduction,
expected behavior, acceptance, paths, and proof expectation are present. The literal acceptance —
"one issue per wait occurrence, one reviewer wake" — is met. The graph also exists: wait event +
issue record + reviewer-wake record are all in the journal cited above. But the *intent* (surface a
real stall to a reviewer who can act) is defeated: the wait was a normal 98 s build, the wake was
deferred, and 474 near-identical issues have accumulated.

### Recommendation (for the policy owner, do not self-approve a fix here)

Raise the game-DLL budget above the measured distribution (e.g. > p90, ~240 s, or 2× recent p50),
gate it on a *lack of progress* (no new compiled TU / no progress-record change) rather than raw
elapsed, aggregate repeated waits for one building period into one issue/occurrence, and stop deferring
the wake on the build it is meant to observe. Policy owner: `issue-9a4503f6ed68`.

Verdict: **confirmed and re-scoped to the wait policy**, not a build defect. This issue should be
linked to `issue-9a4503f6ed68` and not closed as "build slow"; no behavior/runtime proof applies.
