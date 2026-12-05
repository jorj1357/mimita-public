# issue-f534b31a9a1a: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Context

### 2026-11-22T04:00:44.235Z — build-wait-reviewer

related_build: game-dll-20261122T033743408692Z-e5f86d
related_run: 20261122_011031

## Review (confirmed-wait-policy-noise)

### 2026-11-22T04:03:32.056Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake wake-3d8f30a1ca67)

VERDICT: confirmed wait-policy noise, not a wedged build. No source edited, no build/run started, no closure claimed.

WAIT IDENTITY
- wait_id game-dll-build:2026-11-22T03:37:43.197Z, stage game_build, elapsed 62.01s vs budget 60.0s, request auto-7, recorded 2026-11-22T03:39:00.523Z.
- logs/2026-11-22/20261122_011031/dev-loop/events.jsonl carries exactly one dev-loop.wait.over_budget (line 468) and one dev-loop.wait.reviewer-wake (line 467) for this wait_id; wait-id dedupe held for this occurrence.

NOT A HANG
- In-flight attempt game-dll-20261122T033743408692Z-e5f86d made forward progress before and after the trip: source_snapshot started 03:38:32.053 / completed 03:38:51.363 (19.23s); worker started 03:39:00.604; src/npc/npc.cpp compiled 213.951s (03:39:02.004 -> 03:42:36.352); 11 identity wrappers ~27s each finished 03:43:10; GNU link 90.722s; generation 447 published 03:45:07.963Z with status ok, total 444.366s, compile 265.042s.
- The only changed source, src/npc/npc.cpp (206,006 bytes / 3,931 lines), costs 213.951s by itself. The recorded reason is a single long TU compile, not a stall.
- changed_source_preflight (214.82s) is that same compile, not duplicate work: game_build_worker.py:1768-1799 compiles changed TUs first and the later scan skips them via preflight_handled.

ATTRIBUTION DEFECT (recurs)
- Wait evidence build_id=2026-11-22T02:37:06.972018Z and generation=446 name the previously published artifact; the in-flight attempt e5f86d / generation 447 appears only inside the free-text reason. Cause: dev-loop.py:3532 uses self.latest_build and :3533 self.game_build_generation instead of the active game-build attempt id. Set related_build to the actual attempt and related_run=20261122_011031.

ROOT CAUSE / RECURRENCE
- dev-loop.py:109-110 WAIT_ISSUE_SECONDS=60 is applied uniformly to game-dll-build at dev-loop.py:3520-3536, but normal whole-game DLL cost here is 130-450s and any npc.cpp edit adds a single 214s TU. Every such healthy build trips the flat budget.
- Brain now holds 62 issues titled "Wait over budget: game-dll-build at game_build" (44 in_review, 18 new; newest issue-2b6479feedc1 at 03:58Z) of 87 build-friction issues. build_friction.record_wait_incident dedupes only by exact wait_id (timestamp-embedded), so each >60s build mints a new issue instead of an occurrence.
- A fix candidate (per-kind budget or no-progress predicate, plus active-attempt attribution) is already recorded on canonical owner issue-136d4553ff92 at 2026-11-22T03:46:01Z, so no duplicate suggestion was appended. Human approval is still required before any code change.

WAKE DELIVERY (this occurrence)
- wake-3d8f30a1ca67 queued 03:38:47.823Z; codex adapter launched 03:39:00.184Z; wake.retry (stale launched request recovered by scheduler) at 03:40:47.622Z; re-claimed by opencode 03:46:17.216Z and launched 03:46:17.278Z. Detection/queueing were prompt, but adapter delivery lagged queueing by 7m29s.

COMPLETENESS
- readiness ready=true, missing=[]; wait_id, stage, reason, elapsed, evidence and reviewer wake are present, so no missing reproduction/expected/acceptance/paths/proof field to add.
- Evidence class: build event/journal only. A successful build does not prove runtime behavior, and none is claimed here.

## Scheduled independent review

### 2026-12-04T05:04:03.498Z — build-wait-reviewer

A bounded independent review was queued as wake wake-d1fece3696c2 after 1276 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (confirmed-recurring-policy-noise)

### 2026-12-04T05:13:42.064Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Reviewer: issue-review-sweeper (wake wake-d1fece3696c2). Bounded independent review 2026-12-04. Read-only: no source edited by this agent, no build requested, no fix or closure claimed.

VERDICT: confirmed recurring wait-policy noise plus a live duplicate-issue snowball and a persistent wait-evidence attribution defect. The automation hook works; the policy and identity defects are unfixed and now much larger than at the 2026-11-22 review.

READINESS / PROOF
- issue readiness: ready=true, score=10/10, missing=[], state=in_review, owner empty, tasks=0, no proof task rows.
- The issue's linked artifacts are now pruned: logs/2026-11-22/20261122_011031/dev-loop/events.jsonl is absent (logs/ now begins 2026-11-28), and .dev/build-timings/game-dll-20261122T033743408692Z-e5f86d* is absent. The prior reviewer's journal-level claims cannot be re-derived from those files; only the durable issue/review record remains. This review therefore relies on fresh, currently-present evidence below, not on re-reading the pruned journal.

FRESH OCCURRENCE (healthy build, not a hang)
- Current device generation-1024 attempt game-dll-20261204T045159958856Z-aa9249: wait started_utc 2026-12-04T04:51:59.872Z; published 04:55:01.321Z; status ok; total_seconds 180.637; compile 155.303; link 3.325; compiled 3, skipped 663 (.dev/build-timings/game-dll-20261204T045159958856Z-aa9249.json, build/game/current.json).
- At elapsed_seconds 60.529 the flat 60s budget fired and created issue-75fd4dd355fa (created 04:53:00.477Z) plus reviewer wake wake-2a398894f3c3 (created 04:53:01.374Z). The wait fired while the build was making healthy progress, then the build completed OK. Live journal: logs/2026-12-04/20261204_030120/dev-loop/events.jsonl lines 308-309 carry dev-loop.wait.reviewer-wake and dev-loop.wait.over_budget for wait_id game-dll-build:2026-12-04T04:51:59.872Z.

POLICY UNCHANGED
- devscripts/dev-loop.py:114-115 still defines one flat WAIT_ISSUE_SECONDS=60.0; applied to game-dll-build at dev-loop.py:3907-3923. Whole-game DLL builds that take 130-450s normally will always trip it.
- devscripts/build_friction.py:132-170 still dedupes only by exact wait_id, and wait_id embeds the per-attempt start time (dev-loop.py:3912), so each >60s attempt mints a new issue instead of an occurrence.

DUPLICATE SNOWBALL (fresh count)
- 369 open issues titled "Wait over budget: game-dll-build at game_build" (341 in_review, 27 new, 1 assigned) out of 449 total build-friction issues at this review; newest created 2026-12-04T04:53:00.477Z. The canonical owner issue-9a4503f6ed68 recorded 127 same-title issues on 2026-11-22, so the count roughly tripled in ~12 days.

ATTRIBUTION DEFECT RECURS
- issue-75fd4dd355fa evidence names build_id="2026-12-03T23:03:43.407242Z" and generation=1023, but the in-flight attempt is game-dll-20261204T045159958856Z-aa9249 / generation 1024 (published 04:55:01.321Z). The wait evidence still points at the previously published artifact, not the active attempt, so the issue acceptance ("carries ... build/run IDs") is not met for the new occurrence.

WAKE DELIVERY
- One wake request exists per occurrence: wake-2a398894f3c3 has issue=issue-75fd4dd355fa, created 04:53:01.374Z, claimed/launched 05:04:04.0Z (~11m03s later). So "queued exactly once for this wait occurrence" holds, but delivery lag recurs (prior review measured 7m29s; issue-84c584957e65 tracks the late-dispatch class).
- Reporting defect: the dev-loop.wait.reviewer-wake event for this wait_id (journal line 308) recorded a launch_result/log_path belonging to the earlier occurrence's wake-a01f71716365 / issue-1b993fc06b5b, even though the correct wake-2a398894f3c3 was queued. The reviewer-wake event payload therefore does not reliably identify the occurrence it launched.

INFERENCE / UNCERTAINTY
- Root cause unchanged: a single flat 60s budget applied to a build class whose healthy cost is minutes, combined with per-wait_id issue dedupe, produces one issue+wake per healthy build. Confidence high.
- The stale launch_result is more likely a reporting artifact of agent-wake run --once draining a previously claimed request than a genuinely wrong wake target (distinct wake ids exist per issue), but I did not prove that. Confidence medium.
- I did not verify whether wake-2a398894f3c3's reviewer finished or appended to issue-75fd4dd355fa; not claimed.

CONTRARY EVIDENCE
- The hook is not inert: detect -> issue -> wake -> durable journal all fired for a genuine >60s wait; this is a policy/identity/noise defect, not a broken automation.
- The generation-1024 build succeeded. Build success is not runtime/behavior proof and none is claimed here.

NEXT DISCRIMINATING CHECK
1. On the next game-DLL build, compare the newest wait issue's evidence generation/build_id against that attempt's own dev-loop.game-build.started build_attempt_id and terminal generation (currently expect 1023 vs 1024). Mismatch confirms the attribution defect with a fresh pair.
2. Adopt or deny a per-kind budget / no-progress predicate and a per-kind+stage canonical issue on issue-9a4503f6ed68 / issue-136d4553ff92, then measure duplicate-issue creation against the 369 baseline (target: one issue per distinct stuck-stage signature, not per healthy build).
3. Inspect .dev/agent-wake/events.jsonl around 04:53:01-05:04:05 to confirm exactly one terminal launch for wake-2a398894f3c3 and to separate reporting-artifact from mis-target.

Evidence class: build/event/journal only. No source, build, or runtime proof is claimed. Issue stays open, high priority, no owner.
