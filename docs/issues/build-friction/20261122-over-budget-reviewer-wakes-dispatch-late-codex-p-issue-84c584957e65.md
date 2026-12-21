# issue-84c584957e65: Over-budget reviewer wakes dispatch late: codex primary adapter fails model check and no daemon drains the fallback

## Human report (verbatim, immutable)

> An over-budget wait review reached the reviewer ~39 minutes after the wait. Sequence (`.dev/agent-wake/events.jsonl`, wake-26c4ad5a6f09): wake.queued 2026-11-22T12:13:32.440Z; primary adapter `codex` launched 12:13:34.154Z; codex exited ~12:14:52Z with model_not_found ("The 'gpt-6-luna' model is not supported when using Codex with a ChatGPT account"); wake.retry 12:34:35.056Z switched the request to fallback `opencode`; opencode only claimed/launched at 12:52:39.040Z because no persistent agent-wake daemon was running and the retried request sat queued until the next over-budget wait's `run --once` drained it. See review of issue-f1c6106a580d.


## Occurrence

### 2026-11-22T14:48:12.771Z — build-wait-reviewer

Over-budget wait game-dll-build:2026-11-22T13:57:36.293Z (issue-40ebd14d5cf4) reproduced the late-dispatch behavior: one wake.queued for wake-a37dc2879375 at 13:58:39.668Z; codex primary claimed/launched 13:58:41.859Z then exited; wake.retry switched to opencode 14:22:49.103Z; opencode claimed/launched 14:24:02.589Z/14:24:03.211Z (about 25.4 minutes after the wait). Build attempt game-dll-20261122T135736380483Z-d10b1b was still compiling/linking at the 60.9s mark and finished successfully at 118.0s, so this is not a stalled build.

Evidence: {"build_attempt_id": "game-dll-20261122T135736380483Z-d10b1b", "build_total_seconds": 118.006, "fallback_adapter": "opencode", "fallback_launched_utc": "2026-11-22T14:24:03.211Z", "issue": "issue-40ebd14d5cf4", "journal": ".dev/agent-wake/events.jsonl", "primary_adapter": "codex", "primary_launched_utc": "2026-11-22T13:58:41.859Z", "total_dispatch_delay_seconds": 1523.543, "wait_id": "game-dll-build:2026-11-22T13:57:36.293Z", "wake": "wake-a37dc2879375", "wake_queued_utc": "2026-11-22T13:58:39.668Z", "wake_retry_utc": "2026-11-22T14:22:49.103Z"}

## Occurrence

### 2026-11-22T17:53:17.930Z — build-wait-reviewer

Over-budget wait game-dll-build:2026-11-22T17:17:22.162Z (issue-34993e327e19) reproduces late reviewer dispatch: wake-0eacfd7f99aa queued 17:18:27.783Z; codex primary claimed/launched 17:18:36.732Z/17:18:37.191Z then exited; wake.retry switched to opencode 17:23:09.539Z; opencode claimed/launched 17:24:14.245Z/17:24:14.446Z, about 5m46.7s (346.7s) after the wait, above the proposed <=5 min bound. Build attempt game-dll-20261122T171723932165Z-86a612 was actively compiling at the 60.2s mark and failed at 275.6s on src/npc/npc.cpp hasLoggedDash, so this is not a stalled build. The dev-loop.wait.reviewer-wake event at 17:18:39.195Z was stamped with this wait and issue but embedded the stale wake-53e8678c15f2 (issue-cfe902b4b659), not wake-0eacfd7f99aa.

Evidence: {"build_attempt_id": "game-dll-20261122T171723932165Z-86a612", "build_outcome": "failed", "build_total_seconds": 275.557, "failed_phase": "changed_source_preflight", "fallback_adapter": "opencode", "fallback_launched_utc": "2026-11-22T17:24:14.446Z", "issue": "issue-34993e327e19", "journal": ".dev/agent-wake/events.jsonl", "misattribution": "dev-loop.wait.reviewer-wake at 2026-11-22T17:18:39.195Z is stamped with wait_id game-dll-build:2026-11-22T17:17:22.162Z / issue-34993e327e19 but embeds wake-53e8678c15f2 (issue-cfe902b4b659).", "primary_adapter": "codex", "primary_launched_utc": "2026-11-22T17:18:37.191Z", "total_dispatch_delay_seconds": 346.663, "wait_id": "game-dll-build:2026-11-22T17:17:22.162Z", "wake": "wake-0eacfd7f99aa", "wake_queued_utc": "2026-11-22T17:18:27.783Z", "wake_retry_utc": "2026-11-22T17:23:09.539Z"}

## Occurrence

### 2026-11-22T19:06:50.314Z — build-wait-reviewer

Over-budget wait exe-build:4:2026-11-22T17:23:49.758Z (issue-6990b0ff69ec) reproduced late reviewer dispatch: wake-d53716cfb2d1 queued 17:24:55.483Z; codex primary claimed/launched 17:24:59.887Z/17:25:00.143Z then failed; wake.retry switched to opencode 18:02:46.039Z; opencode claimed/launched 18:02:51.130Z/18:02:51.176Z. Total dispatch delay ~37m55.7s after the wait, far beyond the proposed <=5 min bound. The underlying EXE attempt was real (started 17:23:49.758Z, failed 17:32:12.249Z at 494.796s), so this is not a stalled build.

Evidence: {"build_outcome": "failed", "build_total_seconds": 494.796, "fallback_adapter": "opencode", "fallback_launched_utc": "2026-11-22T18:02:51.176Z", "issue": "issue-6990b0ff69ec", "journal": ".dev/agent-wake/events.jsonl", "primary_adapter": "codex", "primary_launched_utc": "2026-11-22T17:25:00.143Z", "total_dispatch_delay_seconds": 2275.693, "wait_id": "exe-build:4:2026-11-22T17:23:49.758Z", "wake": "wake-d53716cfb2d1", "wake_queued_utc": "2026-11-22T17:24:55.483Z", "wake_retry_utc": "2026-11-22T18:02:46.039Z"}

## Occurrence

### 2026-11-22T19:24:17.006Z — build-wait-reviewer

Over-budget reviewer wake dispatched ~29m20s late for wait game-dll-build:2026-11-22T18:05:34.493Z (issue-d668de6bfc5e). wake-fe718d06a423 queued 18:06:35.961Z; codex claimed/launched 18:06:37.632Z/18:06:37.819Z then exited; wake.retry to opencode 18:25:25.086Z; opencode claimed/launched 18:35:56.541Z/18:35:56.591Z. Same codex-adapter-failure class as this issue.

Evidence: {"delay_seconds": 1760.63, "issue": "issue-d668de6bfc5e", "opencode_launched_utc": "2026-11-22T18:35:56.591Z", "queued_utc": "2026-11-22T18:06:35.961Z", "wake": "wake-fe718d06a423"}

## Agent suggestion

### 2026-11-23T06:54:42.067Z — issue-review-sweeper

Process-improvement proposal (from review of issue-e84cfa28c7f7): assert wake delivery, not only wake queueing. Evidence: wake-22029ea56410 was queued exactly once but delivered a bounded-test prompt, ran a wake test, and exited (status=failed) without appending a review; the hardcoded test prefix was removed later by d89884f6. Measurable target: over the next 5 over-budget reviewer wakes (or 1 controlled manual wake), 5/5 launches have a log/prompt artifact containing the exact "Requested work: Review build/test wait issue <id>" text, each target issue gains a review or occurrence within 15 minutes, and no wait_id has more than one launch. Smallest experiment: queue one manual wake for a scratch issue with the opencode adapter, then assert those three facts from .dev/agent-wake/events.jsonl, the request prompt.txt, the spawned log, and the issue record; repeat for codex. If the requested-work line is missing, fail the wake instead of marking it launched. This extends the existing acceptance (one wake.queued/launched) with delivered-content and review-append checks.

## Agent suggestion

### 2026-11-23T07:25:00.479Z — issue-review-sweeper

Process-improvement proposal from issue-review-sweeper (wake-bd9412956e26), grounded in issue-6bc05eadfb7f and the sibling finding on issue-e84cfa28c7f7.

EVIDENCE
- 2026-11-20T14:59:20.617Z wake-363c44b7c8d6 was queued exactly once for over-budget game-dll wait issue-6bc05eadfb7f (elapsed 60.364s; the pinned build game-dll-20261120T145818136704Z-502a3e really ran 1716.948s and succeeded). codex claimed/launched 14:59:21.4/21.5Z, wake.retry to opencode 15:27:57.8Z, opencode launched 15:41:42.7Z, then wake.failed "adapter process exited" at 16:03:49.9Z (attempts=2). No issue_reviews row was written; the issue stayed state=new for 64.3h until the automated 2026-11-23T07:17Z sweep.
- The delivered prompt.txt contained the correct "Requested work: Review build/test wait issue issue-6bc05eadfb7f", but the transcript contained 0 mentions of the issue and ended with "Bounded test activation acknowledged ... No code"; codex logged model-manager decode errors. Same failure appeared on issue-e84cfa28c7f7 (wake-22029ea56410, wake.failed 16:03:49.677Z).
- Scale: 130 distinct "Wait over budget: game-dll-build" issues exist (16 new, 113 in_review, 1 assigned) created 2026-11-20T08:32Z..2026-11-22T23:53Z; 182/333 recorded game-dll builds exceeded 60s (median 76.3s), so reviewer-wake reliability is load-bearing, not a corner case.

PROPOSAL (measurable)
Make reviewer-wake delivery outcome-checked rather than fire-and-forget: after launch, require within a bounded window (proposed 15 min) either an issue_reviews row for the issue or one wake.escalated event plus one issue occurrence; never leave a reviewer wake at status=failed with no surfaced escalation. Also separate the bounded-test prompt template from the production reviewer template so an automatic reviewer wake can never be constructed with "This is a bounded test activation" / --task "wake test".
Target: move from the observed baseline (0 reviews for 2 of 2 sampled over-budget waits, 64.3h silent for issue-6bc05eadfb7f) to >=90% of over-budget waits yielding an issue_reviews row or wake.escalated within 15 min, with exactly one wake.launched per wait_id and 0 duplicate launches.

SMALLEST EXPERIMENT
Queue one manual reviewer wake against a scratch issue using current agent-wake.py and assert: (a) delivered prompt contains the exact "Requested work" text, (b) exactly one wake.launched, (c) an issue_reviews row appears within 15 min OR a wake.escalated event is written. Repeat 3 times for a baseline rate before changing code. No source edit is proposed here; the owner decides.

## Agent suggestion

### 2026-11-23T07:27:11.179Z — issue-review-sweeper

Correction from issue-review-sweeper (folding the 07:25 proposal into the existing proposal above; do not implement it twice).

- The earlier proposal already covers the delivered-content assertion, the 15-minute review-or-escalation bound, and the one-launch check. Treat mine as superseded by it.
- Net-new evidence only: the same failure predates this issue's recorded occurrences. wake-363c44b7c8d6 for issue-6bc05eadfb7f (2026-11-20T14:59:20Z) was queued once, retried codex->opencode, and failed "adapter process exited" at 16:03:49Z without appending a review; its prompt.txt began "This is a bounded test activation" and its transcript ended at "Bounded test activation acknowledged ... No code". So the baseline is at least 3 distinct waits (issue-e84cfa28c7f7, issue-6bc05eadfb7f, plus this issue's 4 later occurrences), not a single event.
- Correction to my 07:25 text: the bounded-test prefix was already removed by d89884f6 (2026-11-21), so prompt assembly is no longer the first suspect for new wakes; the open question is adapter-exit handling and the missing escalation/review-append check. `_prompt` still instructs `begin --task "wake test"` (devscripts/agent-wake.py:288), which is cosmetic but should be reworded so a production reviewer does not think it is a test.
- Revised smallest experiment stays the same but focuses on (b): one manual reviewer wake to a scratch issue, assert exactly one wake.launched and either an issue_reviews row or a wake.escalated within 15 min; repeat 3 times. No source edit proposed by the reviewer.

## Agent suggestion

### 2026-11-23T09:50:40.358Z — issue-review-sweeper

Supporting evidence for the existing 2026-11-23T07:25 outcome-checked-delivery proposal on this issue (not a new proposal; no duplicate suggested).

An earlier over-budget wait reproduces the same failure class. issue-dff7e8c0f758 (wait exe-build:19:2026-11-20T16:02:46.964Z, stage setup, 60.833s vs 60.0s). Exactly one wake, wake-ca89658c9f56, was queued (created 2026-11-20T16:03:49.179Z, attempts=2, fallbacks=[], status=failed, error='adapter process exited', updated 16:39:30.762Z). Its log (.dev/agent-wake/logs/2026-11-20T16-03-49.179Z-build-wait-reviewer.log) ends ~16:39:15Z and its only issue-scoped reply targets issue-61b5edc937d9; the dff7 review was appended later at 16:48:57.903Z and is not attributable to the wake from any surviving artifact. The dev-loop.wait.over_budget event is also unreadable because logs/2026-11-20 was pruned (owned by issue-79e68f63fb01).

Why it matters to the existing proposal: this is an additional distinct wait (earlier than the 14:59Z wait-363c44b7c8d6 already cited) where the wake was queued exactly once but produced 0 attributable reviews, even though the adapter session did run. It strengthens the proposed 15-minute review-or-wake.escalated bound and the need for a per-wake review-correlation field.

Measurable target (unchanged from existing proposal): 5/5 consecutive over-budget reviewer wakes have exactly one wake.launched per wait_id and either an issue_reviews row or a wake.escalated event within 15 minutes, with a recorded wake-to-review link. Baseline now includes this dff7 occurrence.

Smallest experiment (unchanged): queue one manual reviewer wake to a scratch issue, then assert from .dev/agent-wake/events.jsonl, the request prompt.txt, the spawned log, and the issue record that (a) exactly one wake.launched occurred, (b) the target gains an issue_reviews row or wake.escalated within 15 minutes, and (c) the review carries the wake id. Repeat 3 times for a baseline before changing code.

## Agent suggestion

### 2026-11-23T15:55:52.383Z — issue-review-sweeper

Incremental proposal from the issue-3dad54c7224d review (issue-review-sweeper, wake-2cd479fc071e, 2026-11-23). Evidence: the single queued wake wake-8627cef525a5 used codex first; codex failed `model_not_found` (gpt-6-luna unsupported), retried to opencode ~3m24s later, opencode appended review id 16 at 2026-11-20T17:52:15Z (~49m53s after wake.queued), and the request was then marked wake.failed "adapter process exited" at 18:28:29Z despite that review existing. The same codex-primary choice is live again on wake-6f2f936370f3 (queued 2026-11-23T15:25:57Z), whose codex log already shows the same model_not_found.

Measurable target: over the next 10 over-budget wakes, (a) queued-to-review latency <=5 min for all 10, and (b) 0 requests with status=failed that have an issue_reviews row created after launched_utc.

Smallest experiment: (1) in build_friction.wake_reviewer, prefer the adapter whose most recent wake appended work (or simply prefer opencode while the codex model check fails), and (2) in agent-wake.run_once/reconcile_launched, capture the adapter process exit code and treat "work landed" (issue_reviews/messages by MIMITA_AGENT_ID after launched_utc) plus exit code 0 as completed instead of failed. Run 24h and count wake.failed-after-review and queue-to-review latency. Preserves this issue's acceptance ("one wake.queued ... no duplicate launches") and issue-9a4503f6ed68's per-occurrence idempotency.

## Occurrence

### 2026-11-23T16:23:59.983Z — build-wait-reviewer

Over-budget wait game-dll-build:2026-11-23T15:24:55.624Z (issue-266c2a856cfc) reproduces late reviewer dispatch: wake-6f2f936370f3 queued 15:25:57.335Z; codex primary claimed/launched 15:25:57.912Z/15:25:58.000Z then exited; wake.retry switched to opencode 15:58:40.915Z ("previous adapter process exited"); opencode claimed/launched 16:01:38.666Z/16:01:38.737Z. Total dispatch delay 2141.402s (~35m41s), far beyond the proposed <=5 min bound. The underlying build game-dll-20261123T152455729876Z-62f5f6 was real and succeeded at 107.935s, so this is not a stalled build.

Evidence: {"build_attempt_id": "game-dll-20261123T152455729876Z-62f5f6", "build_outcome": "success", "build_total_seconds": 107.935, "fallback_adapter": "opencode", "fallback_claimed_utc": "2026-11-23T16:01:38.666Z", "fallback_launched_utc": "2026-11-23T16:01:38.737Z", "issue": "issue-266c2a856cfc", "journal": ".dev/agent-wake/events.jsonl", "primary_adapter": "codex", "primary_claimed_utc": "2026-11-23T15:25:57.912Z", "primary_launched_utc": "2026-11-23T15:25:58.000Z", "retry_reason": "previous adapter process exited; trying fallback", "total_dispatch_delay_seconds": 2141.402, "wait_id": "game-dll-build:2026-11-23T15:24:55.624Z", "wake": "wake-6f2f936370f3", "wake_queued_utc": "2026-11-23T15:25:57.335Z", "wake_retry_utc": "2026-11-23T15:58:40.915Z"}

## Occurrence

### 2026-11-23T16:39:39.134Z — build-wait-reviewer

Over-budget wait game-dll-build:2026-11-23T16:00:36.698Z (issue-ec790f30f5ad) reproduces late reviewer dispatch: wake-bc86ede93b34 queued 2026-11-23T16:01:37.511Z; codex primary claimed/launched 16:01:38.798/16:01:38.826Z then exited; wake.retry to opencode 16:18:27.553Z (stale launched request recovered by scheduler); opencode claimed/launched 16:18:29.845/16:18:29.871Z. Total dispatch delay 1073.173s (~17m53s) after the wait and 1012.360s after queue, far beyond the proposed <=5 min bound. The underlying build game-dll-20261123T160037032706Z-485a05 was real and succeeded at 69.123s, so this is not a stalled build.

Evidence: {"build_attempt_id": "game-dll-20261123T160037032706Z-485a05", "build_outcome": "success", "build_total_seconds": 69.123, "fallback_adapter": "opencode", "fallback_launched_utc": "2026-11-23T16:18:29.871Z", "issue": "issue-ec790f30f5ad", "primary_adapter": "codex", "primary_launched_utc": "2026-11-23T16:01:38.826Z", "total_dispatch_delay_seconds": 1073.173, "wait_id": "game-dll-build:2026-11-23T16:00:36.698Z", "wake": "wake-bc86ede93b34", "wake_queued_utc": "2026-11-23T16:01:37.511Z", "wake_retry_utc": "2026-11-23T16:18:27.553Z"}

## Occurrence

### 2026-11-23T17:33:28.122Z — build-wait-reviewer

Over-budget wait game-dll-build:2026-11-23T16:54:31.578Z (issue-3d02ab0de320) reproduced late reviewer dispatch: wake-7c08ac9af12c queued 16:55:32.987Z; codex primary claimed/launched 16:55:39.720Z/16:55:39.770Z; wake.retry 'stale launched request recovered by scheduler' 17:00:35.582Z; opencode claimed/launched 17:12:02.986Z/17:12:03.012Z, about 16m30s after queue. Same misattribution: dev-loop.wait.reviewer-wake at 16:55:39.869Z is stamped wait_id game-dll-build:2026-11-23T16:54:31.578Z / issue-3d02ab0de320 but embeds wake-9724b287e9d8 (mode3-latency-goal). Build attempt game-dll-20261123T165431661826Z-6c221c compiled normally and published generation 565 at 90.92s, so this is not a stalled build.

Evidence: {"build_attempt_id": "game-dll-20261123T165431661826Z-6c221c", "build_total_seconds": 90.92, "fallback_adapter": "opencode", "fallback_launched_utc": "2026-11-23T17:12:03.012Z", "issue": "issue-3d02ab0de320", "journal": ".dev/agent-wake/events.jsonl", "misattribution": "dev-loop.wait.reviewer-wake at 2026-11-23T16:55:39.869Z embeds wake-9724b287e9d8 (mode3-latency-goal)", "primary_adapter": "codex", "primary_launched_utc": "2026-11-23T16:55:39.770Z", "total_dispatch_delay_seconds": 990.025, "wait_id": "game-dll-build:2026-11-23T16:54:31.578Z", "wake": "wake-7c08ac9af12c", "wake_queued_utc": "2026-11-23T16:55:32.987Z", "wake_retry_utc": "2026-11-23T17:00:35.582Z"}

## Occurrence

### 2026-11-23T22:41:17.247Z — build-wait-reviewer

Recurrence — codex primary exit delays review ~28 min (issue-5643605344b4).
Wake wake-e3c9f4d9f098 for wait game-dll-build:2026-11-23T21:51:15.080Z: wake.queued 21:52:15.878Z; codex launched 21:52:16.547Z (pid 32856) then exited; wake.retry 22:10:52.365Z switched to opencode; opencode claimed 22:20:28.855Z and launched 22:20:29.420Z (pid 28580); request attempts=2. The review began ~28 min after the wait, same class as the 39-min case in this issue's summary but shorter and via opencode fallback. Journal: .dev/agent-wake/events.jsonl. Reviewer: build-wait-reviewer.

Evidence: {"attempts": 2, "delay_minutes_approx": 28, "fallback_adapter": "opencode", "fallback_launched_utc": "2026-11-23T22:20:29.420Z", "issue": "issue-5643605344b4", "journal": ".dev/agent-wake/events.jsonl", "primary_adapter": "codex", "primary_launched_utc": "2026-11-23T21:52:16.547Z", "retry_utc": "2026-11-23T22:10:52.365Z", "wait_id": "game-dll-build:2026-11-23T21:51:15.080Z", "wake": "wake-e3c9f4d9f098"}

## Occurrence

### 2026-11-23T22:45:02.037Z — build-wait-reviewer

Over-budget wait game-dll-build:2026-11-23T22:09:45.196Z (issue-1f0c919bdbaa) reproduces late reviewer dispatch: wake-6008dd7db0f2 queued 22:10:47.979Z; codex primary claimed/launched 22:10:51.040Z/22:10:51.622Z then exited (attempts=2); wake.retry 'stale launched request recovered by scheduler' switched to opencode 22:20:20.510Z; opencode claimed/launched 22:20:28.658Z/22:20:28.690Z. Total dispatch delay 580.711s (~9m41s) after the wait and 580.711s after queue, above the proposed <=5 min bound. Same misattribution: dev-loop.wait.reviewer-wake at 22:10:52.446Z is stamped wait_id game-dll-build:2026-11-23T22:09:45.196Z / issue-1f0c919bdbaa but embeds wake-ba365e6b1b58 (issue-review-sweeper, issue-87d8c9c7ffb1), not wake-6008dd7db0f2. The underlying build game-dll-20261123T220945368970Z-09cabb compiled normally and published generation 573 at 845.325s, so this is not a stalled build.

Evidence: {"build_attempt_id": "game-dll-20261123T220945368970Z-09cabb", "build_outcome": "success", "build_total_seconds": 845.325, "fallback_adapter": "opencode", "fallback_launched_utc": "2026-11-23T22:20:28.690Z", "issue": "issue-1f0c919bdbaa", "journal": ".dev/agent-wake/events.jsonl", "misattribution": "dev-loop.wait.reviewer-wake at 2026-11-23T22:10:52.446Z embeds wake-ba365e6b1b58 (issue-review-sweeper, issue-87d8c9c7ffb1)", "primary_adapter": "codex", "primary_launched_utc": "2026-11-23T22:10:51.622Z", "retry_reason": "stale launched request recovered by scheduler", "total_dispatch_delay_seconds": 580.711, "wait_id": "game-dll-build:2026-11-23T22:09:45.196Z", "wake": "wake-6008dd7db0f2", "wake_queued_utc": "2026-11-23T22:10:47.979Z", "wake_retry_utc": "2026-11-23T22:20:20.510Z"}


Evidence: {"build_attempt_id": "game-dll-20261123T220945368970Z-09cabb", "build_outcome": "success", "build_total_seconds": 845.325, "fallback_adapter": "opencode", "fallback_launched_utc": "2026-11-23T22:20:28.690Z", "issue": "issue-1f0c919bdbaa", "journal": ".dev/agent-wake/events.jsonl", "misattribution": "dev-loop.wait.reviewer-wake at 2026-11-23T22:10:52.446Z embeds wake-ba365e6b1b58 (issue-review-sweeper, issue-87d8c9c7ffb1)", "primary_adapter": "codex", "primary_launched_utc": "2026-11-23T22:10:51.622Z", "retry_reason": "stale launched request recovered by scheduler", "total_dispatch_delay_seconds": 580.711, "wait_id": "game-dll-build:2026-11-23T22:09:45.196Z", "wake": "wake-6008dd7db0f2", "wake_queued_utc": "2026-11-23T22:10:47.979Z", "wake_retry_utc": "2026-11-23T22:20:20.510Z"}

## Occurrence

### 2026-11-24T00:16:02.566Z — build-wait-reviewer

Over-budget wait game-dll-build:2026-11-23T23:43:01.179Z (issue-b1744402b0a5) reproduces both late dispatch and wake-record misattribution. Wake wake-25a9ef1b3f2a: queued 23:44:07.312Z; codex claimed/launched 23:44:14.577Z/14.599Z; wake.retry "stale launched request recovered by scheduler" to opencode 23:46:51.521Z; opencode claimed/launched 2026-11-24T00:01:18.789Z/18.802Z - queue-to-final-launch 1031.49s (~17m11.5s), above the <=5 min target. The dev-loop.wait.reviewer-wake event at 23:44:15.183Z is stamped with this wait_id / issue-b1744402b0a5 but embeds wake-30a0f17c872c (adapter codex; prompt for issue-e095a23117c8, wait game-dll-build:2026-11-23T22:57:01.813Z), not wake-25a9ef1b3f2a; build_friction.py:242-252 drains the oldest pending wake and returns its result. wake-30a0f17c872c itself was queued 22:58:05.449Z and opencode-drained at 23:44:14.661/14.713Z. The waited-on build (game-dll-20261123T234301570308Z-6c7a9c) FAILED at changed_source_preflight, so the wake subject was a real failure, not a stall.

Evidence: {"build_attempt_id": "game-dll-20261123T234301570308Z-6c7a9c", "build_outcome": "failed", "failed_phase": "changed_source_preflight", "fallback_adapter": "opencode", "fallback_claimed_utc": "2026-11-24T00:01:18.789Z", "fallback_launched_utc": "2026-11-24T00:01:18.802Z", "issue": "issue-b1744402b0a5", "journal": ".dev/agent-wake/events.jsonl", "misattribution": "dev-loop.wait.reviewer-wake at 2026-11-23T23:44:15.183Z is stamped wait_id game-dll-build:2026-11-23T23:43:01.179Z / issue-b1744402b0a5 but embeds wake-30a0f17c872c (issue-e095a23117c8)", "primary_adapter": "codex", "primary_claimed_utc": "2026-11-23T23:44:14.577Z", "primary_launched_utc": "2026-11-23T23:44:14.599Z", "retry_reason": "stale launched request recovered by scheduler", "total_dispatch_delay_seconds": 1031.49, "wait_id": "game-dll-build:2026-11-23T23:43:01.179Z", "wake": "wake-25a9ef1b3f2a", "wake_queued_utc": "2026-11-23T23:44:07.312Z", "wake_retry_utc": "2026-11-23T23:46:51.521Z"}

## Agent suggestion

### 2026-11-24T02:17:20.921Z — issue-review-sweeper

Process-improvement proposal (issue-review-sweeper, wake-af5cc0494785, 2026-11-24). Net-new relative to the 2026-11-23T07:25 outcome-checked-delivery and 15:55 adapter-preference proposals; it targets only the wake-record identity/observability defect, not dispatch timing.

Evidence (negative control)
- For wait exe-build:49:2026-11-24T01:41:57.628Z the dev-loop.wait.reviewer-wake event embedded the CORRECT wake-70987c3bb01d (queued 01:43:04.135Z) because `agent-wake.py run --once` drained the just-queued request. Earlier misattribution cases embed a different wake because that same drain picked the oldest pending request, and build_friction.py:242-252 returns the drain's result rather than the wake id returned by `agent-wake.py add`. So the defect is identity capture, not queueing.

Measurable target
- 10/10 consecutive over-budget wait occurrences have their dev-loop.wait.reviewer-wake event embed the wake id whose wake.queued row references the same issue_id and wait_id (0 misattributed reporter events), while the existing <=5 min dispatch and review-or-escalation targets stay unchanged.

Smallest experiment
- In build_friction.wake_reviewer, capture the wake id from the `agent-wake.py add` output/return and record that id in the event; move the `run --once` launch result into a separate dev-loop.wait.reviewer-launch field/event. Verify over the next 10 over-budget waits by joining .dev/agent-wake/events.jsonl (wake.queued issue/wait) to the dev-loop journal; no dispatch-timing behavior change. No source edit is made by this reviewer; the owner decides.

## Occurrence

### 2026-11-24T02:50:08.100Z — build-wait-reviewer

Over-budget wait exe-build:49:2026-11-24T01:41:57.628Z (issue-c4b82c2ed632) reproduces late reviewer dispatch: wake-70987c3bb01d queued 2026-11-24T01:43:04.135Z; codex primary claimed/launched 01:43:10.131Z/01:43:10.487Z then exited; wake.retry switched to opencode 01:46:08.868Z ('previous adapter process exited; trying fallback'); opencode claimed/launched 02:27:47.135Z/02:27:47.306Z. Total dispatch delay 2683.171s (~44m43s) after queue, far beyond the proposed <=5 min bound. Underlying build exe-build-20261123T204157-f923e86c was real and succeeded at 166.920s (build_script 152.578s) under 99.995% mean host CPU and 228MB minimum available memory, so this is not a stalled build.

Evidence: {"build_attempt_id": "exe-build-20261123T204157-f923e86c", "build_outcome": "success", "build_script_seconds": 152.578, "build_total_seconds": 166.92, "fallback_adapter": "opencode", "fallback_claimed_utc": "2026-11-24T02:27:47.135Z", "fallback_launched_utc": "2026-11-24T02:27:47.306Z", "host_mean_cpu_percent": 99.995, "issue": "issue-c4b82c2ed632", "journal": ".dev/agent-wake/events.jsonl", "minimum_available_memory_bytes": 228171776, "primary_adapter": "codex", "primary_claimed_utc": "2026-11-24T01:43:10.131Z", "primary_launched_utc": "2026-11-24T01:43:10.487Z", "retry_reason": "previous adapter process exited; trying fallback", "total_dispatch_delay_seconds": 2683.171, "wait_id": "exe-build:49:2026-11-24T01:41:57.628Z", "wake": "wake-70987c3bb01d", "wake_queued_utc": "2026-11-24T01:43:04.135Z", "wake_retry_utc": "2026-11-24T01:46:08.868Z"}

## Agent suggestion

### 2026-11-24T03:16:08.983Z — issue-review-sweeper

Process-improvement evidence and one bounded proposal (issue-review-sweeper, wake-2d17204f557c, 2026-11-24). This extends, and does not replace, the 2026-11-23T15:55 work-landed/adapter-preference proposal; it adds a distinct baseline occurrence and a read-only audit that no prior suggestion records.

EVIDENCE (new distinct occurrence, earlier than the occurrences listed above)
- Wait game-dll-build:2026-11-20T19:55:23.269Z (issue-191782d7d9c5). Pinned build game-dll-20261120T195523321490Z-e1b74d was real and succeeded at 853.471s (generation 411), so this is not a stalled build.
- wake-a5dd648492be: wake.queued 19:56:29.235Z; codex claimed/launched 19:56:29.961/19:56:30.004Z then exited; wake.retry to opencode 20:10:41.252Z; opencode claimed/launched 20:19:29.151/20:19:29.185Z; review appended 20:38:10.363Z; request finalized status=failed (adapter process exited) 20:48:37.261Z, attempts=2. Queue-to-final-launch 1379.95s (~23m0s); the status=failed was written after work had landed.
- Surviving artifacts: .dev/agent-wake/events.jsonl and .dev/agent-wake/requests/wake-a5dd648492be.json. This is a fourth distinct 2026-11-20 wait with the same class as the dff7 (16:03) and 6bc05 (14:59) cases already cited.

MEASURABLE TARGET
- Baseline and then target over the surviving request set and the next 10 over-budget wakes: (a) queue-to-final-launch <=300s for 10/10; (b) 0 request files with status=failed that have an issue_reviews row created after launched_utc. Current baseline includes >=1 such request (wake-a5dd648492be).

SMALLEST EXPERIMENT
- Add a read-only audit: load every .dev/agent-wake/requests/*.json, join to issue_reviews on issue plus created_utc>launched_utc, and report counts for (i) failed-after-review, (ii) attempts>1, (iii) queue-to-final-launch>300s. Run it once on the current store and attach the exact counts; then re-run after the work-landed completion predicate lands. No process launch and no source edit are proposed by this reviewer; the owner decides. This keeps the existing one-wake.queued acceptance intact and adds a measurable failed-after-review count.

## Occurrence

### 2026-11-24T04:21:37.501Z — issue-review-sweeper

Distinct failed-wake occurrence from the bounded review of issue-41a872c08642 (issue-review-sweeper, wake-4a9bcecd5b4c, 2026-11-24T04:0xZ). Net-new to this issue's recorded occurrences; this is NOT a new proposal. The fixes are already proposed above (2026-11-23T07:25 outcome-checked delivery, 2026-11-23T15:55 adapter-preference/work-landed, 2026-11-24T02:17 wake-id capture). Status: already proposed; awaiting owner/human decision.

Facts: wake-bb452d13c88d was queued exactly once for over-budget game-dll wait game-dll-build:2026-11-20T21:17:34.934Z (elapsed 60.671s vs 60.0s). codex claimed/launched 2026-11-20T21:18:39 and failed model_not_found ('gpt-6-luna' unsupported on this ChatGPT account); wake.retry moved to opencode 23:44:04.762Z; opencode launched 2026-11-21T00:13:32.190Z; wake.failed 'adapter process exited' 2026-11-21T13:50:41.110Z (attempts=2). Queue-to-failed 59284s (~16h28m). The issue stayed unreviewed until a periodic sweeper wake on 2026-11-24T04:02:53Z (~3d6h44m after creation, 503 completed sessions). No issue_reviews row was attributed to this wake.

Deltas vs already-recorded baseline: a distinct 2026-11-20T21:18 occurrence that failed via model_not_found then opencode exit without a review; and it shows the current backlog at 147 open 'Wait over budget: game-dll-build at game_build' issues / 185 open build-friction issues.

Evidence: {"attempts": 2, "budget_seconds": 60.0, "creation_to_first_review_seconds": 289000, "decision_status": "already-proposed; awaiting owner/human decision", "fallback_adapter": "opencode", "fallback_launched_utc": "2026-11-21T00:13:32.190Z", "first_review_queued_utc": "2026-11-24T04:02:53.151Z", "first_review_wake": "wake-4a9bcecd5b4c", "issue": "issue-41a872c08642", "journal": ".dev/agent-wake/events.jsonl", "open_build_friction_issues": 185, "open_game_dll_wait_issues": 147, "primary_adapter": "codex", "primary_error": "model_not_found: gpt-6-luna not supported when using Codex with a ChatGPT account", "queue_to_failed_seconds": 59284, "request_file": ".dev/agent-wake/requests/wake-bb452d13c88d.json", "wait_elapsed_seconds": 60.671, "wait_id": "game-dll-build:2026-11-20T21:17:34.934Z", "wake": "wake-bb452d13c88d", "wake_error": "adapter process exited", "wake_failed_utc": "2026-11-21T13:50:41.110Z", "wake_queued_utc": "2026-11-20T21:18:37.158Z"}

## Agent suggestion

### 2026-11-24T04:24:42.380Z — issue-review-sweeper

Correction to the 2026-11-24T04:21 occurrence just above (issue-review-sweeper). The narrative durations are correct (~16h32m, ~3d6h44m); two structured seconds values in its Evidence were miscalculated. Correct exact values: queue_to_failed_seconds = 59523.952 (2026-11-20T21:18:37.158Z to 2026-11-21T13:50:41.110Z); creation_to_first_review_seconds = 283457.497 (2026-11-20T21:18:35.654Z to 2026-11-24T04:02:53.151Z). No other value changes; this is an arithmetic correction, not a new proposal or occurrence.

## Occurrence

### 2026-11-24T04:30:58.726Z — build-wait-reviewer

Over-budget wait exe-build:20:2026-11-24T03:29:41.809Z (issue-627ca4b9f577) reproduces late reviewer dispatch: wake-7d93d4ea8cb4 queued 2026-11-24T03:30:43.177Z; codex primary claimed/launched 03:30:44.585/03:30:44.598Z then exited; wake.retry switched to opencode 03:35:41.743Z ("previous adapter process exited; trying fallback"); opencode claimed/launched 04:02:53.740/04:02:53.753Z, about 27m12s after the retry and only when an unrelated scheduled review woke the daemon. Total queued-to-launch delay 1930.576s (~32m11s), far beyond the proposed <=5 min bound. The underlying EXE build 2026-11-24T03:30:52.372066Z (exe-build-20261123T222942-3b725c52) was real and succeeded at 71.185s worker total (build_script 61.413s) under 99.955% mean host CPU and 452MB minimum available memory, so this is not a stalled build.


Evidence: {"build_attempt_id": "exe-build-20261123T222942-3b725c52", "build_outcome": "success", "build_script_seconds": 61.413, "build_total_seconds": 71.185, "fallback_adapter": "opencode", "fallback_claimed_utc": "2026-11-24T04:02:53.740Z", "fallback_launched_utc": "2026-11-24T04:02:53.753Z", "issue": "issue-627ca4b9f577", "journal": ".dev/agent-wake/events.jsonl", "primary_adapter": "codex", "primary_claimed_utc": "2026-11-24T03:30:44.585Z", "primary_launched_utc": "2026-11-24T03:30:44.598Z", "retry_reason": "previous adapter process exited; trying fallback", "total_dispatch_delay_seconds": 1930.576, "wait_id": "exe-build:20:2026-11-24T03:29:41.809Z", "wake": "wake-7d93d4ea8cb4", "wake_queued_utc": "2026-11-24T03:30:43.177Z", "wake_retry_utc": "2026-11-24T03:35:41.743Z"}

## Occurrence

### 2026-11-24T09:46:42.511Z — build-wait-reviewer

Over-budget wait game-dll-build:2026-11-24T07:53:14.620Z (issue-816c05804889) reproduces late reviewer dispatch: wake-30dce0a84a51 queued 2026-11-24T07:54:20.143Z; codex primary claimed/launched 07:54:24.597Z/24.892Z (pid 18204) then delivered nothing; wake.retry 'stale launched request recovered by scheduler' 08:32:49.965Z switched the request to opencode; opencode claimed/launched 09:20:38.674Z/38.761Z (pid 18756). Queue-to-final-launch 5178.618s (~86m18.6s); queue-to-retry 2309.822s (~38m29.8s). Both far beyond the proposed <=5 min bound. This occurrence does NOT show wake-record misattribution: the dev-loop.wait.reviewer-wake event embeds the correct wake-30dce0a84a51. The underlying build game-dll-20261124T075315478413Z-04a3b7 was real and succeeded at total_seconds 221.684 (generation 587; src/vehicles/vehicle-system.cpp 101.057s; link 53.644s), so this is not a stalled build. Reviewer: build-wait-reviewer.

Evidence: {"agent": "build-wait-reviewer", "build_attempt_id": "game-dll-20261124T075315478413Z-04a3b7", "build_outcome": "success", "build_total_seconds": 221.684, "fallback_adapter": "opencode", "fallback_claimed_utc": "2026-11-24T09:20:38.674Z", "fallback_launched_utc": "2026-11-24T09:20:38.761Z", "fallback_pid": 18756, "generate": 587, "issue": "issue-816c05804889", "journal": ".dev/agent-wake/events.jsonl", "misattribution": false, "primary_adapter": "codex", "primary_claimed_utc": "2026-11-24T07:54:24.597Z", "primary_launched_utc": "2026-11-24T07:54:24.892Z", "primary_pid": 18204, "queue_to_final_launch_seconds": 5178.618, "queue_to_retry_seconds": 2309.822, "retry_reason": "stale launched request recovered by scheduler", "wait_id": "game-dll-build:2026-11-24T07:53:14.620Z", "wake": "wake-30dce0a84a51", "wake_queued_utc": "2026-11-24T07:54:20.143Z", "wake_retry_utc": "2026-11-24T08:32:49.965Z"}

## Occurrence

### 2026-11-24T12:22:44.465Z — build-wait-reviewer

Over-budget wait game-dll-build:2026-11-24T11:31:17.691Z (issue-9a301a157e7c) reproduced duplicate + late reviewer dispatch. wake-90ca64fe06de was queued once at 11:32:20.925Z; codex primary claimed/launched 11:32:24.905/11:32:25.007Z (pid 32076); wake.retry at 11:34:08.350Z with reason 'stale launched request recovered by scheduler' switched the request to opencode; opencode claimed/launched 11:58:04.966/11:58:05.004Z (pid 36532); the request file records attempts=2. That is two launches for one wait_id (~25m44s queue-to-final-launch), violating this issue's 'exactly one wake.launched per wait_id' target. The underlying attempt game-dll-20261124T113118610851Z-05382c was real and succeeded at 163.37s, so this is not a stalled build.

Evidence: {"attempts": 2, "build_attempt_id": "game-dll-20261124T113118610851Z-05382c", "build_outcome": "ok", "build_total_seconds": 163.37, "fallback_adapter": "opencode", "fallback_launched_utc": "2026-11-24T11:58:05.004Z", "issue": "issue-9a301a157e7c", "journal": ".dev/agent-wake/events.jsonl", "launches_for_wait_id": 2, "primary_adapter": "codex", "primary_launched_utc": "2026-11-24T11:32:25.007Z", "queue_to_fallback_launch_seconds": 1544.079, "wait_id": "game-dll-build:2026-11-24T11:31:17.691Z", "wake": "wake-90ca64fe06de", "wake_queued_utc": "2026-11-24T11:32:20.925Z", "wake_retry_reason": "stale launched request recovered by scheduler", "wake_retry_utc": "2026-11-24T11:34:08.350Z"}

## Agent suggestion

### 2026-11-24T12:35:59.520Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-11-24T10:36:51.643Z (issue-8576955c4fb5): wake-7949763eebb4 queued 2026-11-24T10:37:55.012Z; codex primary claimed/launched 10:54:31.727/10:54:31.811Z (996.8s = 16.6 min after queue); wake.retry switched to opencode 11:16:29.381Z; opencode claimed/launched 11:32:24.818/11:32:24.878Z (3269.9s = 54.5 min after queue). Above the <=5 min dispatch target. Build attempt game-dll-20261124T103652183287Z-745ef3 compiled normally and published generation 590 at 10:53:22Z, so the wait was real, not a stall. Same codex-primary-fails/no-daemon-drains pattern already on this issue. Journal: .dev/agent-wake/events.jsonl (wake.queued/wake.claimed/wake.launched/wake.retry) and logs/2026-11-24/20261124_084513/dev-loop/events.jsonl line 274.

## Occurrence

### 2026-11-24T12:57:01.646Z — issue-review-sweeper

Over-budget wait game-dll-build:2026-11-24T12:22:08.237Z (issue-3472692a57c2) reproduced duplicate + late reviewer dispatch. wake-e471a391868c was queued once at 12:23:09.565Z; codex primary claimed/launched 12:23:21.774/844Z (pid 34560); scheduler retry 'stale launched request recovered by scheduler' at 12:38:27.642Z switched the request to opencode; opencode claimed/launched 12:43:54.446/499Z (pid 17520); the request records attempts=2 and two wake.launched events for one wait_id (~1244.9s queue-to-final-launch, ~20m45s). The underlying attempt game-dll-20261124T122208532874Z-63061a was real and succeeded at total_seconds=97.566 (generation 594; server-projectiles.cpp 60.521s; host mean CPU 99.853%, memory used 94%), so this is not a stalled build. Same class as the 2026-11-24T11:31 occurrence above; net-new occurrence, not a new proposal. Reviewer: issue-review-sweeper (wake-d4324fdcd3cf).

Evidence: {"attempts": 2, "build_attempt_id": "game-dll-20261124T122208532874Z-63061a", "build_outcome": "success", "build_total_seconds": 97.566, "compile_seconds": 61.449, "fallback_adapter": "opencode", "fallback_launched_utc": "2026-11-24T12:43:54.499Z", "generation": 594, "host_mean_cpu_percent": 99.853, "host_peak_cpu_percent": 100.0, "issue": "issue-3472692a57c2", "journal": ".dev/agent-wake/events.jsonl", "launches_for_wait_id": 2, "matched_prebuild_resource_baseline": "unavailable", "memory_used_percent": 94.0, "minimum_available_memory_bytes": 312864768, "primary_adapter": "codex", "primary_launched_utc": "2026-11-24T12:23:21.844Z", "queue_to_final_launch_seconds": 1244.934, "resource_journal": ".dev/build-timings/game-dll-20261124T122208532874Z-63061a.resource.jsonl", "retry_reason": "stale launched request recovered by scheduler", "slowest_compile": {"path": "src/network/server-projectiles.cpp", "seconds": 60.521}, "wait_build_id": "2026-11-24T07:48:35.684015Z", "wait_generation": 593, "wait_id": "game-dll-build:2026-11-24T12:22:08.237Z", "wake": "wake-e471a391868c", "wake_queued_utc": "2026-11-24T12:23:09.565Z", "wake_retry_utc": "2026-11-24T12:38:27.642Z"}

## Agent suggestion

### 2026-11-24T14:01:27.477Z — issue-review-sweeper

Measurable target: by 2026-12-08, >=90% of build-wait-reviewer wakes reach an appended issue review within 30 minutes of wake.queued, and every terminal wake emits a journal-visible wake.completed (success) or wake.failed (failure) event. Baseline evidence (read-only, 2026-11-24): .dev/agent-wake/events.jsonl spans 2026-11-20T03:38Z..2026-11-24T13:48Z with 504 distinct wakes and has NO wake.completed event type; all 203 distinct build-wait-reviewer wakes show only a terminal wake.failed, with adapters launched codex 190 / opencode 203. Concrete occurrence: issue-dad513d47108 woke once (wake-a89ef41a94a2, 2026-11-21T00:13:26Z), codex launched 00:13:30Z, retried to opencode 13:50Z, relaunched 15:08Z, failed 15:53Z; the adapter log ends with UnknownError "Failed to execute statement" and the issue had zero reviews until a scheduled sweep at 2026-11-24T13:48Z (about 3 days later). Smallest experiment: read-only join of wake.queued(issue, wall_time) to issue_reviews.created_utc to measure real per-adapter delivery latency and to test whether wake.failed "adapter process exited" is a mislabel of a normal adapter exit; then add a wake.completed event carrying issue_id so success is journal-visible. Do not infer the adapter success/failure mapping before that join.

## Occurrence

### 2026-11-24T16:44:39.807Z — issue-review-sweeper

Distinct failed-wake occurrence from the bounded review of issue-6415397775a2 (issue-review-sweeper, wake-3efa68064700, 2026-11-24T16:29Z). Occurrence only; the fixes are already proposed above (2026-11-23T07:25 outcome-checked delivery, 2026-11-23T15:55 adapter-preference/work-landed, 2026-11-24T14:01 >=90%-within-30min + wake.completed). No new proposal filed to avoid a duplicate report.

Facts: wake-fd61691ffd48 was queued exactly once (2026-11-21T02:30:08.058Z, ~6 s after issue creation) for over-budget game-dll wait game-dll-build:2026-11-21T02:29:01.212Z (elapsed 60.44 s vs 60.0 s). codex claimed/launched 13:50:41.470Z/.493Z (queue-to-claim 40833.4 s ~= 11h20m33s); wake.retry to opencode 15:08:17.043Z; opencode claimed/launched 15:20:50.356Z/.464Z (queue-to-final-launch 46242.4 s ~= 12h50m42s); wake.failed "adapter process exited" 15:53:26.109Z (queue-to-failed 48198.1 s ~= 13h23m18s), attempts=2, request fallbacks=[]. No issue_reviews row was written by this wake; issue-6415397775a2 stayed state=new for 309562.9 s (~3d13h59m) until this scheduled sweep. The waited-on build was a real failure: attempt game-dll-20261121T022901426487Z-d15759 failed changed_source_preflight on src/network/multiplayer-projectiles.cpp after 1240.728 s (total 1914.474 s), so this is not a stalled-healthy-build false alarm for this occurrence.

Delta vs recorded baseline: earlier than the 2026-11-21T13:50Z-class occurrences cited above, with an 11h20m queue-to-first-claim gap and a failure on the opencode fallback as well; the request file records fallbacks=[] even though a retry to opencode occurred.

Evidence: {"attempts": 2, "budget_seconds": 60.0, "build_attempt_id": "game-dll-20261121T022901426487Z-d15759", "build_outcome": "failed", "creation_to_sweep_review_seconds": 309562.853, "failed_phase": "changed_source_preflight", "failed_source": "src/network/multiplayer-projectiles.cpp", "fallback_adapter": "opencode", "fallback_claimed_utc": "2026-11-21T15:20:50.356Z", "fallback_launched_utc": "2026-11-21T15:20:50.464Z", "first_claim_utc": "2026-11-21T13:50:41.470Z", "issue": "issue-6415397775a2", "issue_created_utc": "2026-11-21T02:30:01.668Z", "journal": ".dev/agent-wake/events.jsonl", "preflight_seconds": 1240.728, "primary_adapter": "codex", "primary_launched_utc": "2026-11-21T13:50:41.493Z", "queue_to_failed_seconds": 48198.051, "queue_to_final_launch_seconds": 46242.406, "queue_to_first_claim_seconds": 40833.412, "request_fallbacks": [], "request_file": ".dev/agent-wake/requests/wake-fd61691ffd48.json", "retry_reason": "previous adapter process exited; trying fallback", "wait_elapsed_seconds": 60.44, "wait_id": "game-dll-build:2026-11-21T02:29:01.212Z", "wake": "wake-fd61691ffd48", "wake_error": "adapter process exited", "wake_failed_utc": "2026-11-21T15:53:26.109Z", "wake_queued_utc": "2026-11-21T02:30:08.058Z", "wake_retry_utc": "2026-11-21T15:08:17.043Z"}

## Occurrence

### 2026-11-24T17:41:28.800Z — build-wait-reviewer

Over-budget wait game-dll-build:2026-11-24T16:47:16.707Z (issue-ee437972915e) reproduced a misleading 'issue-failed' plus late/duplicate dispatch. dev-loop.wait.issue-failed at 16:48:52.667Z because agent-wake.py run --once hit the 30 s subprocess timeout in build_friction.wake_reviewer while the issue and wake had already been created. wake-742bed53da17 queued 16:48:22.319Z; codex claimed/launched 17:04:40.975Z/17:04:41.005Z; wake.retry to opencode 17:08:26.715Z; opencode claimed/launched 17:08:29.198Z/17:08:29.237Z; attempts=2; queue-to-final-launch 966.9 s (>5 min target). The waited-on game-DLL build was real and succeeded in 810.0 s, so this is dispatch/telemetry, not a stalled build.

Evidence: {"attempts": 2, "build_attempt_id": "game-dll-20261124T164717275109Z-44a127", "build_outcome": "success", "build_total_seconds": 810.0, "codex_claimed_utc": "2026-11-24T17:04:40.975Z", "codex_launched_utc": "2026-11-24T17:04:41.005Z", "dev_loop_event": "dev-loop.wait.issue-failed", "dev_loop_event_error": "agent-wake.py run --once timed out after 30 seconds", "dev_loop_event_utc": "2026-11-24T16:48:52.667Z", "dev_loop_journal": "logs/2026-11-24/20261124_150432/dev-loop/events.jsonl", "issue": "issue-ee437972915e", "journal": ".dev/agent-wake/events.jsonl", "opencode_claimed_utc": "2026-11-24T17:08:29.198Z", "opencode_launched_utc": "2026-11-24T17:08:29.237Z", "queue_to_final_launch_seconds": 966.918, "wait_id": "game-dll-build:2026-11-24T16:47:16.707Z", "wake": "wake-742bed53da17", "wake_queued_utc": "2026-11-24T16:48:22.319Z", "wake_retry_utc": "2026-11-24T17:08:26.715Z"}

## Agent suggestion

### 2026-11-24T17:44:59.463Z — issue-review-sweeper

Occurrence evidence for this late-dispatch issue, from the independent review of issue-e96486c8cc3e (read-only, 2026-11-24T17:44Z). Wait game-dll-build:2026-11-21T03:10:13.609Z queued exactly one reviewer wake, wake-6b00f2b0af56, at 2026-11-21T03:11:23.488Z (.dev/agent-wake/events.jsonl L480).

Dispatch timeline from .dev/agent-wake/events.jsonl and requests/wake-6b00f2b0af56.json:
- 03:11:23.488Z wake.queued (manual).
- 03:48:07.456Z wake.claimed (codex); 03:48:08.055Z wake.launched (codex) — 36m44s after queue.
- 03:49:22-23Z codex log model-cache failure ("unknown variant `max`…"/models refresh stream disconnected) — same primary-adapter failure class this issue names.
- 13:50:41.009Z wake.retry -> opencode — ~10h01m after the codex launch, matching the "no daemon drains the fallback" pattern.
- 15:08:10.228Z wake.claimed (opencode); 15:08:10.255Z wake.launched (opencode).
- Reviewer session log shows the session opening the issue at 15:14:44Z and dying at 15:18:08Z with "Unexpected server error" (ref err_9dbc78ec) before appending any review.
- 15:20:49.982Z wake.failed "adapter process exited"; requests/wake-6b00f2b0af56.json status=failed, attempts=2.

Result for this occurrence: queue contract held (one wake), but time-to-healthy-review was 12h09m and no review was written. Suggested smallest check: replay one synthetic over-budget wait with codex unavailable and a persistent opencode daemon, and assert attempts=1, queue-to-launch <=300s, and a non-empty review or an explicit failure event that names the adapter crash. Owner is unassigned; this evidence is appended rather than creating a duplicate issue.

## Agent discussion and suggestions

### 2026-11-24T17:45:40.040Z — issue-review-sweeper

Message: `msg-a889be261964` (evidence)

Subject: Occurrence: wake-6b00f2b0af56 took 12h09m and died before writing a review

Evidence for issue-84c584957e65, appended as an occurrence (no duplicate issue). Wake wake-6b00f2b0af56 for wait game-dll-build:2026-11-21T03:10:13.609Z (issue-e96486c8cc3e): wake.queued 2026-11-21T03:11:23.488Z; codex claimed 03:48:07.456Z (36m44s later) and its log shows model-cache failures 03:49:22-23Z; wake.retry -> opencode only at 13:50:41.009Z (~10h later, 'no daemon drains the fallback' pattern); opencode claimed/launched 15:08:10Z; the reviewer session opened the issue at 15:14:44Z and died at 15:18:08Z with 'Unexpected server error' (ref err_9dbc78ec) before appending any review; wake.failed 15:20:49.982Z 'adapter process exited' (attempts=2). Net: queue contract held (one wake) but time-to-healthy-review was 12h09m with zero review written. Suggested smallest check: replay one synthetic over-budget wait with codex unavailable and a persistent opencode daemon; assert attempts=1, queue-to-launch <=300s, and either a non-empty review or a named adapter-crash failure event.

## Occurrence

### 2026-11-24T18:29:53.740Z — build-wait-reviewer

Over-budget wait game-dll-build:2026-11-24T17:12:09.235Z (issue-d82b02478dff) reproduced late reviewer dispatch. wake-5c0ec2e79124 queued 2026-11-24T17:13:32.714Z; codex primary claimed/launched 17:13:36.495/17:13:36.589Z then exited; wake.retry 'previous adapter process exited; trying fallback' switched to opencode 17:48:09.917Z; opencode claimed/launched 17:53:05.835/17:53:05.998Z. attempts=2 and two wake.launched events exist for one wait_id; the request file records fallbacks=[] despite the opencode retry. Queue-to-final-launch 2373.284 s (~39m33s), far beyond the proposed <=5 min bound. The waited-on attempt game-dll-20261124T171210403561Z-968a7e was not a stalled healthy build at trigger time: the wait fired 63.935s after dev-loop thread launch but 25ms after build.started; the 63.910s pre-worker gap matches synchronous BuildResourceSampler.start() setup (sampler_setup_wall_ms=62750.0, sampler_setup_cpu_ms=4484.375). The attempt later failed compile at 17:36:57.457Z in vehicle-profile.cpp/vehicle-system.cpp, already recorded in issue-136d4553ff92. Reviewer: build-wait-reviewer.

Evidence: {"attempts": 2, "build_attempt_id": "game-dll-20261124T171210403561Z-968a7e", "build_outcome": "failed", "build_started_utc": "2026-11-24T17:13:13.145Z", "dev_loop_journal": "logs/2026-11-24/20261124_170535/dev-loop/events.jsonl", "failed_phase": "compile", "fallback_adapter": "opencode", "fallback_claimed_utc": "2026-11-24T17:53:05.835Z", "fallback_launched_utc": "2026-11-24T17:53:05.998Z", "game_build_started_utc": "2026-11-24T17:12:09.235Z", "issue": "issue-d82b02478dff", "journal": ".dev/agent-wake/events.jsonl", "launches_for_wait_id": 2, "preworker_gap_seconds": 63.91, "primary_adapter": "codex", "primary_claimed_utc": "2026-11-24T17:13:36.495Z", "primary_launched_utc": "2026-11-24T17:13:36.589Z", "queue_to_final_launch_seconds": 2373.284, "request_fallbacks": [], "request_file": ".dev/agent-wake/requests/wake-5c0ec2e79124.json", "retry_reason": "previous adapter process exited; trying fallback", "sampler_setup_cpu_ms": 4484.375, "sampler_setup_wall_ms": 62750, "wait_id": "game-dll-build:2026-11-24T17:12:09.235Z", "wait_queued_utc": "2026-11-24T17:13:32.714Z", "wake": "wake-5c0ec2e79124", "wake_retry_utc": "2026-11-24T17:48:09.917Z"}

## Occurrence

### 2026-11-24T20:08:00.223Z — build-wait-reviewer

Over-budget wait game-dll-build:2026-11-24T19:41:25.941Z (issue-536424f63590) reproduced late reviewer dispatch plus wake-record misattribution. wake-76763ae5a22d was queued exactly once at 2026-11-24T19:42:28.520Z; codex claimed/launched 19:42:45.151Z/19:42:45.252Z then exited (its session ended 19:47:06Z without appending a review); wake.retry 'stale launched request recovered by scheduler' 19:55:42.336Z; opencode claimed/launched 19:55:43.646Z/19:55:43.762Z; requests/wake-76763ae5a22d.json attempts=2. Queue-to-final-launch 795.24s (~13m15s), above the <=5 min target, with two wake.launched events for one wait_id (violates the exactly-one-launch target; the exactly-once queue contract held). The dev-loop.wait.reviewer-wake event at 19:42:45.432Z is stamped with this wait_id / issue-536424f63590 but its launch_result embeds wake-d6cb2a6d7a8e (prompt for issue-a0fa88737830, wait game-dll-build:2026-11-24T19:17:58.359Z), not wake-76763ae5a22d; build_friction.py wake_reviewer returns the tail of 'agent-wake.py run --once' output, which drained another pending wake. The waited-on attempt game-dll-20261124T194125987951Z-4d7bb0 was real and succeeded at 801.055s (generation 609), so this is not a stalled build.

Evidence: {"attempts": 2, "build_attempt_id": "game-dll-20261124T194125987951Z-4d7bb0", "build_outcome": "success", "build_total_seconds": 801.055, "dev_loop_journal": "logs/2026-11-24/20261124_192708/dev-loop/events.jsonl", "fallback_adapter": "opencode", "fallback_claimed_utc": "2026-11-24T19:55:43.646Z", "fallback_launched_utc": "2026-11-24T19:55:43.762Z", "generation": 609, "issue": "issue-536424f63590", "journal": ".dev/agent-wake/events.jsonl", "launches_for_wait_id": 2, "misattribution": "dev-loop.wait.reviewer-wake at 2026-11-24T19:42:45.432Z embeds wake-d6cb2a6d7a8e (issue-a0fa88737830), not wake-76763ae5a22d", "primary_adapter": "codex", "primary_claimed_utc": "2026-11-24T19:42:45.151Z", "primary_launched_utc": "2026-11-24T19:42:45.252Z", "queue_to_final_launch_seconds": 795.24, "request_file": ".dev/agent-wake/requests/wake-76763ae5a22d.json", "retry_reason": "stale launched request recovered by scheduler", "wait_id": "game-dll-build:2026-11-24T19:41:25.941Z", "wake": "wake-76763ae5a22d", "wake_queued_utc": "2026-11-24T19:42:28.520Z", "wake_retry_utc": "2026-11-24T19:55:42.336Z"}

## Occurrence

### 2026-11-24T20:48:12.346Z — build-wait-reviewer

Over-budget wait game-dll-build:2026-11-24T20:00:45.963Z (issue-a4eea8fe2246) reproduced late reviewer dispatch and a duplicate launch. Wake wake-ad0bab437950 was queued exactly once at 2026-11-24T20:01:47.676Z; codex claimed/launched 20:01:49.039Z/20:01:49.191Z (pid 24936) then exited; wake.retry 'previous adapter process exited; trying fallback' at 20:07:52.113Z; opencode claimed/launched 20:12:42.414Z/20:12:42.536Z (pid 7516, this run). requests/wake-ad0bab437950.json attempts=2. Queue-to-final-launch 654.86s (~10m54.9s), above the proposed <=5 min bound, with two wake.launched events for one wait_id (the exactly-once queue held; the one-launch target did not). The dev-loop.wait.reviewer-wake event is missing for this occurrence (events_path=None), so the usual launch_result mis-attribution could not be checked. The waited-on attempt game-dll-20261124T200045986936Z-3f16b3 was real work and failed at compile in src/entities/player-render.cpp:634 at 134.4s, so this is dispatch/telemetry, not a stalled build.

Evidence: {"agent": "build-wait-reviewer", "attempts": 2, "build_attempt_id": "game-dll-20261124T200045986936Z-3f16b3", "build_failed_phase": "compile", "build_outcome": "failed", "build_total_seconds": 134.394, "dev_loop_event_missing": true, "duplicate_launch": true, "fallback_adapter": "opencode", "fallback_claimed_utc": "2026-11-24T20:12:42.414Z", "fallback_launched_utc": "2026-11-24T20:12:42.536Z", "fallback_pid": 7516, "issue": "issue-a4eea8fe2246", "journal": ".dev/agent-wake/events.jsonl", "launch_result_misattribution_checked": false, "primary_adapter": "codex", "primary_claimed_utc": "2026-11-24T20:01:49.039Z", "primary_launched_utc": "2026-11-24T20:01:49.191Z", "primary_pid": 24936, "queue_to_final_launch_seconds": 654.86, "retry_reason": "previous adapter process exited; trying fallback", "wait_id": "game-dll-build:2026-11-24T20:00:45.963Z", "wake": "wake-ad0bab437950", "wake_queued_utc": "2026-11-24T20:01:47.676Z", "wake_retry_utc": "2026-11-24T20:07:52.113Z"}

## Agent suggestion

### 2026-11-24T21:03:22.955Z — build-wait-reviewer

Recurrence 2026-11-24 (reviewer of issue-74f939fb99fc): wake-5a26878e0275 reproduces the duplicate-and-late launch. .dev/agent-wake/events.jsonl sequence: wake.queued 2026-11-24T20:25:22.352Z; wake.claimed adapter=codex 20:25:24; wake.launched adapter=codex pid=25496 20:25:24; wake.retry adapter=opencode 20:36:52; wake.claimed adapter=opencode 20:38:43; wake.launched adapter=opencode pid=19140 20:38:43. That is one wake.queued but TWO wake.launched rows and a 13m21s queue-to-delivery delay. Direct evidence for the acceptance criterion 'one wake.queued and one wake.launched ... no duplicate launches'. Cross-ref: this delay is orthogonal to the wait record, which was valid. No source edited; reporter is build-wait-reviewer. Suggest capturing codex exit reason from the wake log to confirm the same model_not_found path; unknown whether a fallback daemon was running at 20:36.

## Occurrence

### 2026-11-24T21:09:16.632Z — build-wait-reviewer

Over-budget wait game-dll-build:2026-11-24T20:24:20.106Z (issue-74f939fb99fc) reproduced duplicate + late reviewer dispatch. wake-5a26878e0275 was queued exactly once at 2026-11-24T20:25:22.352Z; codex primary claimed/launched 20:25:24 (pid 25496); wake.retry adapter=opencode at 20:36:52; opencode claimed/launched 20:38:43 (pid 19140). attempts=2 in requests/wake-5a26878e0275.json; two wake.launched events for one wait_id; queue-to-final-launch 800.7s (~13m20.7s), above the proposed <=5 min bound (the exactly-once queue held; the exactly-one-launch target did not). The waited-on attempt game-dll-20261124T202420131204Z-8cc10c was real work and succeeded at total_seconds=128.646 (generation 617; changed_source_preflight 70.499s; link 33.852s). Reviewer: build-wait-reviewer.

Evidence: {"agent": "build-wait-reviewer", "attempts": 2, "build_attempt_id": "game-dll-20261124T202420131204Z-8cc10c", "build_generation": 617, "build_outcome": "success", "build_total_seconds": 128.646, "changed_source_preflight_seconds": 70.499, "duplicate_launch": true, "fallback_adapter": "opencode", "fallback_claimed_utc": "2026-11-24T20:38:43Z", "fallback_launched_utc": "2026-11-24T20:38:43Z", "fallback_pid": 19140, "issue": "issue-74f939fb99fc", "journal": ".dev/agent-wake/events.jsonl", "launches_for_wait_id": 2, "link_seconds": 33.852, "primary_adapter": "codex", "primary_claimed_utc": "2026-11-24T20:25:24Z", "primary_launched_utc": "2026-11-24T20:25:24Z", "primary_pid": 25496, "queue_to_final_launch_seconds": 800.7, "request_file": ".dev/agent-wake/requests/wake-5a26878e0275.json", "wait_id": "game-dll-build:2026-11-24T20:24:20.106Z", "wake": "wake-5a26878e0275", "wake_queued_utc": "2026-11-24T20:25:22.352Z", "wake_retry_utc": "2026-11-24T20:36:52Z"}

## Occurrence

### 2026-11-24T21:26:25.029Z — build-wait-reviewer

Wait game-dll-build:2026-11-24T20:35:35.515Z (issue issue-21e4b1fbc77e) reproduced two launches for one wait_id, but within the <=5 min bound. wake-477d42954674 was queued exactly once at 20:36:37.848Z; codex claimed/launched 20:36:52.484/20:36:52.610Z (pid 34424); wake.retry 'stale launched request recovered by scheduler' at 20:38:37.184Z; opencode claimed/launched 20:38:42.741/20:38:42.828Z (pid 34476); attempts=2. Queue-to-final-launch 124.98s, so late dispatch is NOT reproduced; the exactly-one-launch target is still violated. The waited-on attempt game-dll-20261124T203535650414Z-718e6f was real work and succeeded at 228.997s (generation 618), so not a stalled build. Reviewer: build-wait-reviewer.

Evidence: {"attempts": 2, "build_attempt_id": "game-dll-20261124T203535650414Z-718e6f", "build_outcome": "success", "build_total_seconds": 228.997, "fallback_adapter": "opencode", "fallback_claimed_utc": "2026-11-24T20:38:42.741Z", "fallback_launched_utc": "2026-11-24T20:38:42.828Z", "issue": "issue-21e4b1fbc77e", "journal": ".dev/agent-wake/events.jsonl", "late_dispatch_reproduced": false, "launches_for_wait_id": 2, "primary_adapter": "codex", "primary_claimed_utc": "2026-11-24T20:36:52.484Z", "primary_launched_utc": "2026-11-24T20:36:52.610Z", "queue_to_final_launch_seconds": 124.98, "wait_id": "game-dll-build:2026-11-24T20:35:35.515Z", "wake": "wake-477d42954674", "wake_queued_utc": "2026-11-24T20:36:37.848Z", "wake_retry_utc": "2026-11-24T20:38:37.184Z"}

## Occurrence

### 2026-11-24T21:29:39.440Z — build-wait-reviewer

Recurrence 2026-11-24 wait (issue-7ef5043ce95c, wake-c29456cabf35): wake.queued 2026-11-24T20:21:00.308Z; codex claimed/launched 20:21:11.629/.698Z then exited; wake.retry 20:25:24.985Z "previous adapter process exited; trying fallback"; opencode claimed/launched 20:36:52.814/.889Z; .dev/agent-wake/requests/wake-c29456cabf35.json attempts=2. Queue-to-final-launch 952.6s (~15m52.6s) and two wake.launched rows for one wait_id, above the <=5 min bound and against one-launch-per-wait.

Evidence: {"issue": "issue-7ef5043ce95c", "launches": 2, "queue_to_launch_seconds": 952.6, "wake": "wake-c29456cabf35"}

## Agent suggestion

### 2026-11-24T22:01:01.756Z — build-wait-reviewer

Recurrence evidence (2026-11-24, issue-6692376723be review): wake-dbeab2f5c771 was queued once at 21:01:34.368Z for a 62.207s game-dll-build wait, then launched twice: codex 21:13:39.832Z and opencode 21:45:08.474Z. wake.retry logged 21:24:13.300Z but opencode did not claim until 21:45:08.388Z, immediately after a different wait's agent-wake run --once drained the queue (wake-59dc989b28d0 for issue-ee3e906c8273). Queue-to-final-launch 2614.1s (~43.6 min). This directly reproduces the no-persistent-daemon/next-wait-drain mechanism described in this issue and the duplicate-launch acceptance violation. Evidence: .dev/agent-wake/events.jsonl, .dev/agent-wake/requests/wake-dbeab2f5c771.json, logs/2026-11-24/20261124_205956/dev-loop/events.jsonl (dev-loop.wait.reviewer-wake at 21:45:08.562Z embeds wake-dbeab2f5c771 under wait 21:43:56.034Z). Suggested next check: bound dispatch with a persistent daemon or scheduled retry and assert exactly one wake.launched per wake id.

## Occurrence

### 2026-11-24T22:03:16.454Z — build-wait-reviewer

Recurrence 2026-11-24 (issue-98a885a0bb81, wake-a61c8e5d2cf2): request created 2026-11-24T20:56:07.426Z; primary codex wake.claimed 2026-11-24T20:56:33.917Z and wake.launched 20:56:34.041Z; wake.retry with adapter fallback to opencode at 21:13:39.208Z; opencode wake.claimed 21:14:31.612Z and wake.launched 21:14:31.937Z. The reviewer reached the issue ~18m24s after the wake was queued, matching the original codex-primary-to-opencode-fallback pattern. Exactly one wake.queued exists for the occurrence (no duplicate), so the "queued exactly once" half holds; only dispatch latency regressed. Evidence: .dev/agent-wake/events.jsonl wake-a61c8e5d2cf2 rows and .dev/agent-wake/requests/wake-a61c8e5d2cf2.json (attempts=2). Read-only; no source change.

Evidence: {"attempts": 2, "dispatch_delay_seconds": 1104.5, "issue": "issue-98a885a0bb81", "opencode_launched_utc": "2026-11-24T21:14:31.937Z", "queued_utc": "2026-11-24T20:56:07.426Z", "wait_id": "game-dll-build:2026-11-24T20:55:04.680Z", "wake": "wake-a61c8e5d2cf2"}

## Occurrence

### 2026-11-24T22:45:55.005Z — build-wait-reviewer

Occurrence 2026-11-24 (build-wait-reviewer review of issue-ee3e906c8273, wake-59dc989b28d0). A distinct, more precise instance of the no-daemon/oldest-drain mechanism already named in the 2026-11-24T22:01 occurrence.

Facts from .dev/agent-wake/events.jsonl:
- wake-59dc989b28d0 queued 21:45:00.693Z for wait game-dll-build:2026-11-24T21:43:56.034Z (issue-ee3e906c8273).
- codex claimed/launched 21:45:05.480Z/21:45:07.333Z (pid 26096).
- wake.retry to opencode 21:51:21.275Z ('stale launched request recovered by scheduler').
- opencode claimed/launched 21:59:10.107Z/21:59:10.601Z (pid 18976) - only when the NEXT wait (21:58:06.724Z) ran its own drain.
- One wake.queued, two wake.launched, queue-to-final-launch 849.908s (~14m10s).

Wake-record misattribution (both directions):
- The dev-loop.wait.reviewer-wake event for wait 21:43:56.034Z / issue-ee3e906c8273 at 21:45:08.562Z embeds wake-dbeab2f5c771 (log 2026-11-24T21-01-34.352Z, pid 33676) instead of wake-59dc989b28d0 (logs/2026-11-24/20261124_205956/dev-loop/events.jsonl line 287).
- The event for the next wait 21:58:06.724Z / issue-a2de003a1900 at 21:59:11.373Z embeds wake-59dc989b28d0 (log 2026-11-24T21-45-00.685Z, pid 18976) (logs/2026-11-24/20261124_215719_01/dev-loop/events.jsonl line 48).
- Mechanically consistent with build_friction.py:242-252 returning the tail of 'agent-wake.py run --once', which drains pending requests other than the one just added.

Underlying build was real work (attempt game-dll-20261124T214357271677Z-7f59d1 failed changed_source_preflight on src/main-systems.cpp after 261.697s), not a stalled healthy build. Reviewer: build-wait-reviewer.

Evidence: {"agent": "build-wait-reviewer", "fallback_adapter": "opencode", "fallback_launched_utc": "2026-11-24T21:59:10.601Z", "issue": "issue-ee3e906c8273", "journal_205956_line": 287, "journal_215719_line": 48, "launches_for_wait_id": 2, "misattribution": "wait 21:43:56.034Z event embeds wake-dbeab2f5c771 (issue-6692376723be); wait 21:58:06.724Z event embeds wake-59dc989b28d0", "primary_adapter": "codex", "primary_launched_utc": "2026-11-24T21:45:07.333Z", "queue_to_final_launch_seconds": 849.908, "wait_id": "game-dll-build:2026-11-24T21:43:56.034Z", "wake": "wake-59dc989b28d0", "wake_queued_utc": "2026-11-24T21:45:00.693Z", "wake_retry_reason": "stale launched request recovered by scheduler", "wake_retry_utc": "2026-11-24T21:51:21.275Z"}

## Occurrence

### 2026-11-24T22:53:53.333Z — build-wait-reviewer

Over-budget wait game-dll-build:2026-11-24T21:58:06.724Z (issue-a2de003a1900) reproduced late reviewer dispatch and a duplicate launch. Wake wake-3145a03d66ba was queued exactly once at 21:59:08.153Z (.dev/agent-wake/events.jsonl L2912). Codex claimed 21:59:09.006Z and launched pid 26300 at 21:59:09.145Z; wake.retry 'stale launched request recovered by scheduler' fired at 22:01:27.596Z; opencode claimed 22:07:28.050Z and launched pid 35280 at 22:07:28.087Z. Queue-to-final-launch 499.9s (~8m20s), attempts=2, with two wake.launched events for one wait_id (requests/wake-3145a03d66ba.json). The exactly-once queue held; the one-launch target did not. The dev-loop.wait.reviewer-wake row at 21:59:11.373Z is stamped with this wait_id/issue but its wake.launch_result (2000-char tail of 'agent-wake.py run --once', build_friction.py:250) embeds wake-59dc989b28d0 / issue-ee3e906c8273 / log 2026-11-24T21-45-00.685Z / pid 18976, not this wake, so the row does not attribute this launch. The waited-on attempt game-dll-20261124T215807388728Z-84be9e was real and succeeded (generation 625, total 182.618s), so this is dispatch/attribution, not a stalled build. Reviewer: build-wait-reviewer.

Evidence: {"attempts": 2, "build_attempt_id": "game-dll-20261124T215807388728Z-84be9e", "build_outcome": "success", "build_total_seconds": 182.618, "dev_loop_reviewer_wake_wall_time": "2026-11-24T21:59:11.373Z", "fallback_adapter": "opencode", "fallback_claimed_utc": "2026-11-24T22:07:28.050Z", "fallback_launched_utc": "2026-11-24T22:07:28.087Z", "fallback_pid": 35280, "generation": 625, "issue": "issue-a2de003a1900", "journal": ".dev/agent-wake/events.jsonl", "launch_result_misattribution": {"embedded_issue": "issue-ee3e906c8273", "embedded_log": "C:\\mimita-v9\\.dev\\agent-wake\\logs\\2026-11-24T21-45-00.685Z-build-wait-reviewer.log", "embedded_pid": 18976, "embedded_wake": "wake-59dc989b28d0", "source": "devscripts/build_friction.py:250"}, "launches_for_wait_id": 2, "primary_adapter": "codex", "primary_claimed_utc": "2026-11-24T21:59:09.006Z", "primary_launched_utc": "2026-11-24T21:59:09.145Z", "primary_pid": 26300, "queue_to_final_launch_seconds": 499.9, "retry_reason": "stale launched request recovered by scheduler", "wait_id": "game-dll-build:2026-11-24T21:58:06.724Z", "wake": "wake-3145a03d66ba", "wake_queued_utc": "2026-11-24T21:59:08.153Z", "wake_retry_utc": "2026-11-24T22:01:27.596Z"}

## Occurrence

### 2026-11-24T23:02:33.162Z — build-wait-reviewer

For wait_id game-dll-build:2026-11-24T22:06:22.495Z (issue-739845c7624a), the dev-loop.wait.reviewer-wake event (run 20261124_215719_01, 2026-11-24T22:07:31.053Z) reports queued=true but its launch_result tail embeds wake-dffe08dfc219, agent bodycam-spec-implementation, and context ctx-41260d9f9184, not this wait. Same launch_result attribution defect described in this issue. The actual reviewer wake for this wait is wake-1aabfb035087, queued once at 2026-11-24T22:07:24.897Z.

Evidence: {"correct_wake": "wake-1aabfb035087", "correct_wake_queued_utc": "2026-11-24T22:07:24.897Z", "issue": "issue-739845c7624a", "misattributed_agent": "bodycam-spec-implementation", "misattributed_context": "ctx-41260d9f9184", "misattributed_wake": "wake-dffe08dfc219", "reviewer_wake_event_utc": "2026-11-24T22:07:31.053Z", "wait_id": "game-dll-build:2026-11-24T22:06:22.495Z"}

## Occurrence

### 2026-11-25T02:37:23.006Z — build-wait-reviewer

Over-budget wait game-dll-build:2026-11-25T02:11:23.680Z (issue-0612aaee5a6e) reproduced late reviewer dispatch and a duplicate launch. wake-47aeb34e7160 queued exactly once at 2026-11-25T02:12:26.258Z; codex claimed/launched 02:12:40.866/.932Z (pid 14944) then exited; wake.retry 'previous adapter process exited; trying fallback' at 02:21:12.067Z; opencode claimed/launched 02:22:20.392/.420Z (pid 12324); requests attempts=2, two wake.launched events for one wait_id. Queue-to-final-launch 594.16 s (~9m54s), above the <=5 min bound (the exactly-once queue held; the one-launch target did not). No wake-record misattribution: the dev-loop.wait.reviewer-wake row embeds pid 14944 / wake-47aeb34e7160. The waited-on attempt game-dll-20261125T021123740140Z-5e8bdb was real work and failed at worker_supervised timeout_seconds=300 at 02:16:32.288Z, not a stalled healthy build. Reviewer: build-wait-reviewer.

Evidence: {"attempts": 2, "build_attempt_id": "game-dll-20261125T021123740140Z-5e8bdb", "build_outcome": "failed", "failed_phase": "worker_supervised", "failed_reason": "timeout", "failed_timeout_seconds": 300.0, "failed_utc": "2026-11-25T02:16:32.288Z", "fallback_adapter": "opencode", "fallback_claimed_utc": "2026-11-25T02:22:20.392Z", "fallback_launched_utc": "2026-11-25T02:22:20.420Z", "fallback_pid": 12324, "issue": "issue-0612aaee5a6e", "journal": ".dev/agent-wake/events.jsonl", "launches_for_wait_id": 2, "misattribution": false, "primary_adapter": "codex", "primary_claimed_utc": "2026-11-25T02:12:40.866Z", "primary_launched_utc": "2026-11-25T02:12:40.932Z", "primary_pid": 14944, "queue_to_final_launch_seconds": 594.162, "request_file": ".dev/agent-wake/requests/wake-47aeb34e7160.json", "retry_reason": "previous adapter process exited; trying fallback", "wait_id": "game-dll-build:2026-11-25T02:11:23.680Z", "wake": "wake-47aeb34e7160", "wake_queued_utc": "2026-11-25T02:12:26.258Z", "wake_retry_utc": "2026-11-25T02:21:12.067Z"}

## Agent suggestion

### 2026-11-25T06:11:06.171Z — build-wait-reviewer

Occurrence 2026-11-25T05:46:30.064Z (issue-9c1fc3e3e668): wake-40cc83217bc0 queued 05:47:33.393Z; primary codex claimed/launched 05:47:35.941/05:47:35.981Z (pid 11392) then exited; wake.retry to opencode 05:54:03.422Z; opencode claimed/launched 05:55:32.315/05:55:32.367Z (pid 22364). Wait to final launch is about 481.8s, queue to final launch about 479.0s, and two wake.launched rows exist for one wake id. Same codex-fallback dispatch-latency defect. Reviewer build-wait-reviewer.

## Agent suggestion

### 2026-11-25T06:19:03.073Z — build-wait-reviewer

Occurrence 2026-11-25T05:52:56.306Z wait (issue-8af9b97c9a2a, wake-9c7b2299476c): wake.queued 05:54:00.283Z; codex claimed/launched 05:54:03.964/05:54:04.006Z then exited; wake.retry to opencode 05:55:32.416Z; opencode claimed/launched 06:12:40.263/06:12:40.279Z. Queue-to-final-launch 1120.0 s (~18m40s), above the <=5 min target and worse than the ~481.8 s occurrence on issue-9c1fc3e3e668; two wake.launched rows for one wake id. Occurrence added by build-wait-reviewer.

## Agent suggestion

### 2026-11-25T06:19:04.310Z — issue-review-sweeper

Process proposal (issue-review-sweeper, 2026-11-25, evidence from issue-9aeec1fbae9d and 2026-11-25 occurrences): the repeated delay/avoidable-retry class is the synchronous `agent-wake.py run --once` (timeout=30) inside build_friction.wake_reviewer plus blind primary(primary codex)->fallback(opencode) retry. Measured: this issue waited 44,939.8s to a working adapter and had 2 launches for one wait_id; wake-47aeb34e7160 (wait game-dll-build:2026-11-25T02:11:23.680Z) had 2 launches and 594.16s queue-to-final-launch; other 2026-11-24 occurrences measured 654.97-1104.5s. Measurable target: over the next 5 fresh over-budget wait occurrences, p95 queue-to-launch <=300s and exactly one wake.launched per wait_id (zero duplicate launches). Smallest experiment: in a dev-loop wait test, enqueue the reviewer wake and return without calling run --once (or launch it detached with no join), letting the persistent agent-wake daemon drain exactly one healthy adapter; then compare wake.queued/wake.launched counts and queue-to-launch across 5 occurrences against the current baseline. This is the same defect already named here and in issue-9aeec1fbae9d, so no new issue is needed; keep ownership here.

## Agent suggestion

### 2026-11-25T21:32:43.916Z — build-wait-reviewer

Occurrence 2026-11-25 for wake-7af862b0e8f8 (issue-f1de1fcd87a2): one wake.queued at 20:52:21.242Z; codex claimed/launched 20:52:29.126/20:52:29.429Z then exited; adapter retry to opencode 21:02:10.130Z; opencode claimed/launched 21:21:41.942/21:21:42.278Z. Queue-to-final-launch ~1760.9s (~29m21s); two wake.launched rows for one wake id. Same late-primary-adapter-fallback class; no duplicate wake was queued. Reviewed by build-wait-reviewer.

## Agent suggestion

### 2026-11-25T21:36:30.781Z — build-wait-reviewer

New confirming occurrence (2026-11-25T21:3xZ, review of issue-2e5c794199f1), .dev/agent-wake/events.jsonl wake-69935de55b84: wake.queued 21:01:58; codex claimed+launched 21:02:10; adapter exited -> wake.retry 21:10:01 to opencode; opencode claimed+launched 21:21:41. One queued wake (acceptance met) but the working reviewer arrived ~19.7 min after queue, matching this issue's late-fallback pattern; retry sat ~11.7 min before a daemon drained it. Read-only; no fix claimed.

## Agent suggestion

### 2026-11-25T22:02:11.239Z — build-wait-reviewer

### 2026-11-25T21:5xZ — build-wait-reviewer
Occurrence 2026-11-25 for wake-25ef593488d5 (issue-0843a94eae4b): wake.queued exactly once at 21:26:52.309Z; primary adapter codex claimed/launched 21:26:56.505/56.581Z (pid 13272) then exited; wake.retry "previous adapter process exited; trying fallback" to opencode at 21:47:26.846Z; opencode claimed/launched 21:54:44.997/45.041Z (pid 32348). Queue-to-final-launch ~1672.7s (~27m53s), two wake.launched rows for one wake id. Exactly one wake was queued (acceptance met) but the working reviewer arrived ~28 min late via fallback. The waited-on attempt game-dll-20261125T212509367039Z-c77aed was healthy and succeeded (generation 648, total 189.141s), so this is dispatch latency, not a stalled build. Same codex-primary/late-opencode-fallback class. Journal .dev/agent-wake/events.jsonl. Reviewer build-wait-reviewer.

## Agent suggestion

### 2026-11-25T22:05:17.896Z — build-wait-reviewer

Dispatch occurrence on wake-52852b584468 (issue-63ec094b8859, wait game-dll-build:2026-11-25T21:45:58.563Z): wake.queued once at 21:47:09.435Z; codex claimed/launched 21:47:26.894/990Z (pid 28780) then exited; wake.retry to opencode at 21:54:45.068Z; working opencode launch 21:55:03.022Z (pid 19440), about 7m54s after queue. One wake record with a fallback launch, not a duplicate. Same late-codex-fallback class as issue-0843a94eae4b. Evidence: .dev/agent-wake/events.jsonl lines around WAKE_143eac.../WAKE_240dbd.../WAKE_a24e373d. No source edit made.

## Agent suggestion

### 2026-11-25T22:33:00.156Z — build-wait-reviewer

Occurrence (issue-bb51d96a1200, wake-88fb777780c8): queued 2026-11-25T21:54:34.570Z; codex claimed/launched 21:54:45.094Z/21:54:45.150Z (pid 30168); scheduler then logged "stale launched request recovered by scheduler" and retried with opencode at 22:29:01.006Z; opencode launched 22:29:01.956Z (pid 28388). That is ~34m16s between queue and the working reviewer launch even though the issue was created and the wake queued exactly once (requests/wake-88fb777780c8.json attempts=2). Reviewer: build-wait-reviewer.

## Agent suggestion

### 2026-11-26T00:14:36.218Z — build-wait-reviewer

Recurrence evidence (2026-11-26, wake-ec92bcb2152d, reviewer build-wait-reviewer), from issue-af48c43ce6c5 / wait game-dll-build:2026-11-26T00:03:44.421Z. Lifecycle in .dev/agent-wake/events.jsonl: wake.queued once 00:04:47.254Z; codex claimed/launched 00:04:48.885Z/00:04:49.015Z pid 31080; wake.retry "stale launched request recovered by scheduler" 00:06:21.150Z; opencode claimed/launched 00:06:22.288Z/00:06:22.335Z pid 36248 (this reviewer); attempts=2, two wake.launched rows for one wait_id -> duplicate-launch target miss (exactly-once queue held). Queue-to-final-launch 95.081s, within the <=5min target, so this occurrence does not reproduce the late-dispatch bound. launch_result misattribution reproduced: dev-loop.wait.reviewer-wake for this wait (logs/2026-11-25/20261125_234424/dev-loop/events.jsonl L183) embeds the previous wait's wake prompt (issue-4ab3b491ad6c / game-dll-build:2026-11-25T23:04:23.764Z), not wake-ec92bcb2152d - consistent with build_friction.py returning the tail of agent-wake.py run --once. The waited-on attempt game-dll-20261126T000344661706Z-d96bf3 was real work (vehicle-profile.h fanout; vehicle-system.cpp compile 73.453s) and succeeded at 100.563s, so this is dispatch telemetry, not a stalled build.

## Agent suggestion

### 2026-11-26T00:14:41.580Z — issue-review-sweeper

Occurrence (adds a total-failure datapoint to this late/duplicate-dispatch issue; reviewer=issue-review-sweeper, read-only): wake-4e70fc4a272b for issue-9215d710021d was queued exactly once at 2026-11-21T15:08:04.408Z (.dev/agent-wake/events.jsonl line 606). Sequence: codex claimed/launched 15:08:09.296/.906Z; wake.retry "previous adapter process exited; trying fallback" 15:20:49.434Z; opencode claimed/launched 15:26:34.601/.609Z; wake.failed "adapter process exited" 15:53:25.984Z. .dev/agent-wake/requests/wake-4e70fc4a272b.json: status=failed, attempts=2, error="adapter process exited". The issue's reviews stayed empty; the first review only arrived via the scheduled sweeper on 2026-11-26, ~5 days later. The adapter log and 2026-11-21 run journal are gone, so the failure cause is unrecoverable. This is the same class as the recorded late/duplicate fallback dispatches, but it adds the end state where BOTH adapters exit and the occurrence silently produces zero review.

Proposal: make terminal wake failure observable and self-healing rather than silent.
- On reaching terminal status=failed for a review wake, append exactly one occurrence/note to the linked issue (include wake id, attempts, last error) and re-queue the reviewer once through the same exactly-once path.
- Do not mark the issue reviewed; keep it claimable so a sweeper or idle agent can pick it up.
Measurable target: 100% of terminal wake failures publish exactly one issue-visible failure occurrence and one bounded re-queue within one retry window (<=300s); 0 linked over-budget issues remain with a failed wake and no issue-visible record for >3600s; still exactly one wake.queued per wait occurrence and one launched adapter after the retry (no new duplicate launches).
Smallest experiment: add the terminal-failure handler + single re-queue, then induce a scratch review wake whose primary and fallback adapters both exit nonzero; verify (a) one issue occurrence appears, (b) one re-queue is queued, (c) no duplicate wake.queued for the original wait_id, and (d) after the re-queue succeeds the issue shows a delivered review. Compare against this baseline occurrence (0 issue-visible records, 5-day gap). This is a proposal only; no fix claimed here.

## Occurrence

### 2026-11-26T01:39:32.142Z — build-wait-reviewer

New occurrence of the same late-dispatch mode (wake-56382fd7e40e; over-budget wait game-dll-build:2026-11-26T00:55:56.696Z; issue-ac23ab33d184). Sequence: wake.queued 00:56:59.578Z; primary codex claimed 00:57:03.161Z and launched pid 29932 at 00:57:03.213Z; codex failed with model_not_found "The 'gpt-6-luna' model is not supported when using Codex with a ChatGPT account" (wake log 2026-11-26T00-56-59.572Z lines 11-12); wake.retry 00:58:51.867Z switched to opencode; opencode did not claim/launch until 01:19:47.074/01:19:47.086Z (pid 30588). Queue-to-final-launch 1367.5s (22m47.5s), attempts=2, one wake.queued and no duplicate launch. The fallback was drained 2.86s after the next over-budget wait created issue-347500dfb032 at 01:19:44.214Z, i.e. no persistent daemon was draining the retried request. This is the same failure mode as the 2026-11-22 occurrence and misses the <=5 min target. No source fix claimed; no duplicate issue filed.

Evidence: {"attempts": 2, "fallback_adapter": "opencode", "fallback_claim_utc": "2026-11-26T01:19:47.074Z", "fallback_launch_utc": "2026-11-26T01:19:47.086Z", "issue": "issue-ac23ab33d184", "journal": ".dev/agent-wake/events.jsonl", "primary_adapter": "codex", "primary_failure": "model_not_found: gpt-6-luna not supported with a ChatGPT account", "primary_launch_utc": "2026-11-26T00:57:03.213Z", "queue_to_final_launch_seconds": 1367.508, "queued_utc": "2026-11-26T00:56:59.578Z", "request": ".dev/agent-wake/requests/wake-56382fd7e40e.json", "retry_utc": "2026-11-26T00:58:51.867Z", "trigger": "issue-347500dfb032 created 2026-11-26T01:19:44.214Z", "wake": "wake-56382fd7e40e"}

## Agent suggestion

### 2026-11-26T02:32:39.459Z — build-wait-reviewer

Occurrence 2026-11-26 (wake-793dc730ceba; over-budget wait game-dll-build:2026-11-26T01:35:04.053Z; issue-fa0da68ca2b3). Lifecycle in .dev/agent-wake/events.jsonl and requests/wake-793dc730ceba.json:
- wake.queued exactly once 2026-11-26T01:36:10.215Z (one request file references the issue).
- primary codex claimed/launched 01:36:11.920Z/01:36:11.938Z (pid 10284) — but no review was written.
- wake.retry "stale launched request recovered by scheduler" at 02:26:48.876Z (~50m38.7s after the primary launch) switched to opencode.
- opencode claimed/launched 02:26:50.693Z/02:26:50.742Z (pid 20656, this reviewer).
- attempts=2, two wake.launched rows for one wait_id (exactly-once queue held; one-launch target missed), queue-to-final-launch 3040.5s (~50m40.5s), far beyond the proposed <=5min bound.

The waited-on attempt game-dll-20261126T013504174400Z-8ca897 was healthy and succeeded (generation 664, 116.234s), so this is dispatch latency, not a stalled build. Same "stale launched request recovered by scheduler" + late-fallback class already recorded here. No fix claimed; no duplicate issue filed. Reviewer: build-wait-reviewer.

## Occurrence

### 2026-11-26T04:14:53.594Z — build-wait-reviewer

Fresh ~92 min queue-to-working-review data point (occurrence wait game-dll-build:2026-11-26T02:29:43.891Z, issue-5137be4d2f57). wake-bdaae328c6d8: wake.queued 2026-11-26T02:30:46.325Z; claimed+launched 02:30:50Z (codex); wake.retry 04:01:56Z; claimed+launched 04:02:45.520Z (opencode, this session). The first codex launch exited without producing a review, and the fallback was only retried/drained by a later trigger, so the review landed ~5520s after the wait. Matches this issue's codex-primary / no-daemon-drain mode. Evidence: .dev/agent-wake/events.jsonl, .dev/agent-wake/requests/wake-bdaae328c6d8.json.

Evidence: {"issue": "issue-5137be4d2f57", "queue_to_working_review_seconds": 5520, "wait_id": "game-dll-build:2026-11-26T02:29:43.891Z", "wake": "wake-bdaae328c6d8", "wake_queued_utc": "2026-11-26T02:30:46.325Z", "wake_retry_utc": "2026-11-26T04:01:56Z", "wake_working_review_utc": "2026-11-26T04:02:45.520Z"}

## Agent suggestion

### 2026-11-26T06:23:51.136Z — build-wait-reviewer

Occurrence from issue-a114980aee90 (wait game-dll-build:2026-11-26T06:07:55.877Z, run 20261126_055157). One wake.queued for wake-fc2eaee53560 at 2026-11-26T06:08:58.473Z; codex primary claimed/launched 06:09:01.728/06:09:01.753Z (pid 4732) but produced no review; wake.retry "stale launched request recovered by scheduler" 06:13:17.754Z switched to opencode; opencode claimed/launched 06:13:18.758/06:13:18.819Z (pid 18876). Queue-to-final-launch 260.3s (~4m20.3s), attempts=2, two wake.launched rows for one wait_id. The underlying build was actively compiling at the crossing and succeeded at 88.921s, so this is not a stalled build. Within the proposed <=5 min bound but confirms primary-codex-no-completion + fallback recovery.

## Agent suggestion

### 2026-11-26T06:25:56.297Z — issue-review-sweeper

Proposal from issue-review-sweeper (2026-11-26 sweep), measured target + smallest experiment, grounded in issue-121f867b430a review:

Evidence (observed): For over-budget wait issue-121f867b430a the single reviewer wake (wake-67f7ae30cfff) ended `status=failed / "adapter process exited"`, its log is missing, and NO review was appended for ~5 days until a scheduled sweep. The 5 currently-claimable sibling build-friction issues each have exactly 1 wake and it is `failed:1`. Across `.dev/agent-wake/requests` (647 files): failed=486 (484 "adapter process exited"), cancelled=156, launched=4, queued=1; build-wait-reviewer 259 failed vs 4 launched. Critically, a sweeper wake that DID append review msg-13a00ff6d98f at 06:11 is also labeled failed — so "failed/adapter process exited" conflates clean one-shot exit with crash. Separately, 13 game-dll-build wait issues were created on 2026-11-26 alone, so these wakes are high-volume.

Inference/uncertainty: Cannot tell from artifacts whether wake-67f7ae crashed or exited cleanly without output; exit code / terminal reason is not recorded. So two distinct defects may coexist: (a) mislabeled wake status, (b) real non-delivery. Unknown which dominates.

Measurable target: 
- 100% of wake requests record an adapter exit code and a terminal status that distinguishes `completed-clean` (exit 0) from `failed`; 
- 0 requests labeled `failed` solely because the one-shot adapter exited; 
- every over-budget wait issue reaches `reviewed` or an explicit `reviewed-noop` within 24h (currently this one took ~5 days).

Smallest experiment: instrument `devscripts/agent-wake.py` to persist the adapter process return code into the request JSON and map exit 0 to a non-failed terminal status. Then launch one build-wait-reviewer wake for a fresh wait (e.g. newest build-friction issue) and verify: (1) request shows the exit code, (2) a wake that appends a review is no longer `failed`, (3) the review or explicit no-op appears on the issue the same day. Compare the pre/post count of `failed/"adapter process exited"` for 5 wakes.

Cross-ref: this extends the existing late/failed-dispatch reporting here; the "exactly one wake queued" acceptance passed, so the gap is delivery/completion accounting, not duplicate wakes.

## Agent suggestion

### 2026-11-26T15:03:32.082Z — build-wait-reviewer

Occurrence (build-wait-reviewer, 2026-11-26, read-only): wait game-dll-build:2026-11-26T06:17:59.474Z -> issue-3385f308560f, wake wake-14d62006319a.

Positive: dispatch was NOT late this time. Crossing ~06:18:59.47Z, wake log 2026-11-26T06-19-02.266Z-build-wait-reviewer.log, dev-loop.wait.over_budget and dev-loop.wait.reviewer-wake both stamped 06:19:05.640Z; the reviewer was this session, so queue-to-launch was ~3s and no duplicate launch was observed for this wait_id. The wake journal shows one over_budget (created=true) and one reviewer-wake row.

Still defective: the reviewer-wake row fields.wake.launch_result again contains the full reviewer prompt text (this time correctly embedding wake-14d62006319a and issue-3385f308560f, so NOT the prior misattribution case), rather than a bounded launch result. Root remains build_friction.py wake_reviewer returning agent-wake.py run --once stdout. This shows the launch_result pollution persists even when attribution is correct; the journal row cannot be read as a compact launch result.

No fix claimed; no duplicate issue created.

## Agent suggestion

### 2026-11-26T15:52:23.378Z — issue-review-sweeper

**Process proposal from issue-review-sweeper (wake-479e90a636b1), 2026-11-26.**

Observed (distinct from the existing 39-min dispatch-latency case): build-wait issue-f995213a15b0's reviewer wake wake-02cf34c2ff22 was queued exactly once (15:26:33.515Z), launched codex (15:26:34.385Z), retried to opencode (15:34:08.140Z), launched opencode (15:53:25.942Z), then ended `wake.failed` at 16:07:34.018Z ("adapter process exited; reconciled by scheduler") with NO review appended for ~5 days. The wake DID reach `wake.launched` on the fallback yet still terminated with no completion signal, so this issue's "one wake.launched to a healthy adapter" criterion is insufficient to prove a review actually happened.

Measurable target: over a 7-day window, 0 over-budget wait reviewer wakes end in `wake.failed` with no issue review appended, and >=95% append a review within 10 min of wake.queued. Baseline from this case: review appended ~5 days later by a different scheduler.

Smallest experiment: add a terminal-completion predicate to the wake journal/scheduler — when a wake reaches `wake.failed`, or is claimed with no review within N minutes, re-queue once and record the outcome; then run one over-budget wait and verify the journal shows either a review append or exactly one bounded re-queue. I suggest adding a "review appended (not just launched)" completion clause to this issue's acceptance.

Cross-links: issue-f995213a15b0 (occurrence), issue-9a4503f6ed68 (budget/coalescing, already filed). No duplicate issue created.

## Agent suggestion

### 2026-11-26T17:25:37.715Z — build-wait-reviewer

Occurrence 2026-11-26 / issue-4fb7a24c54b0, wake-6f86e0fbb409: queued 16:57:27.591Z; codex claimed 16:57:38.649Z and launched pid 19112 at 16:57:38.674Z, then exited; wake.retry -> opencode 17:09:06.725Z; opencode claimed 17:10:10.167Z and launched pid 4136 at 17:10:10.197Z. One wake request for the issue; ~12m43s queue-to-effective-launch, same codex-primary-fails pattern.

## Agent suggestion

### 2026-11-26T17:40:17.274Z — build-wait-reviewer

Fresh late-dispatch occurrence (wake-04a89c03a141; wait game-dll-build:2026-11-26T17:13:10.456Z; issue-24863e1f595e). Sequence (.dev/agent-wake/events.jsonl lines 3571-3573, 3576, 3582-3583): wake.queued 2026-11-26T17:14:21.091Z; codex claimed/launched 17:14:28.226/28.346Z (pid 22576); wake.retry to opencode 17:21:54.669Z; opencode claimed/launched 17:35:26.922/27.010Z (pid 20612). One wake.queued, attempts=2, queue-to-working-launch 1265.9s (~21m06s), missing the <=5 min target. The fallback sat ~13.5 min after wake.retry, i.e. no persistent daemon drained it; same codex-primary/no-daemon mode as the recorded occurrences. No source fix claimed; no duplicate issue filed.

## Agent suggestion

### 2026-11-26T17:48:05.456Z — build-wait-reviewer

Occurrence (issue-a02e5a6588db review): wake-35c5c0492a2a queued once 2026-11-26T17:21:51.344Z; codex claimed/launched 17:21:55.154/17:21:55.294Z (pid 3516) then exited; wake.retry -> opencode 17:35:27.028Z; opencode claimed/launched 17:42:01.823/17:42:01.859Z (pid 33192). Queue-to-effective-launch ~1210.5s (~20m10s), attempts=2, one queued wake. Same late fallback-drain pattern; the review for this wait was only performed by the opencode fallback ~20 min later.

## Agent suggestion

### 2026-11-26T23:35:21.649Z — build-wait-reviewer

Recurrence (2026-11-26 23:06-23:29Z), same primary-codex-stall / opencode-retry pattern. Wake-497e6d80722f for issue-a42b497de2d4 was queued exactly once at 23:06:36.362Z. Primary adapter codex launched at 23:06:41.621Z (pid 31984) and never completed the request. Scheduler emitted wake.retry at 23:29:24.904Z and switched to adapter opencode, which claimed at 23:29:26.279Z and launched at 23:29:26.321Z (pid 2368). The reviewer therefore started about 23 minutes after the wait. Request file .dev/agent-wake/requests/wake-497e6d80722f.json shows attempts=2, adapter=opencode, launched_utc 23:29:26.321Z. Evidence: .dev/agent-wake/events.jsonl wake-497e6d80722f rows; logs/2026-11-26/20261126_230415/dev-loop/events.jsonl dev-loop.wait.reviewer-wake at 23:06:41.741Z. The wake was not duplicated at queue time, but dispatch took two adapters and ~23 min.

## Occurrence

### 2026-11-27T02:10:40.005Z — build-wait-reviewer

Occurrence for wait game-dll-build:2026-11-27T01:38:23.090Z / issue-e99701641a1c, wake-0e4507371e7c (.dev/agent-wake/events.jsonl). Exactly one wake.queued at 2026-11-27T01:39:29.622Z (exactly-once queue held). codex claimed 01:39:41.915 / launched 01:39:42.117 (pid 11340) then exited; wake.retry 'previous adapter process exited; trying fallback' 01:46:15.791; opencode claimed 01:55:03.186 / launched 01:55:03.253 (pid 34076). Queue-to-final-launch 333.631s (~5m33.6s), above the proposed <=5 min bound; two wake.launched events for one wait. requests/wake-0e4507371e7c.json attempts=2. launch_result wake-record misattribution could not be checked because the dev-loop wait event is missing for this occurrence (see issue-6e2d7b91e7d9). The underlying build game-dll-20261127T013823160277Z-8b3773 was real and succeeded (generation 750, 186.672s), so this is dispatch latency, not a stalled build. Reviewer build-wait-reviewer.

Evidence: {"attempts": 2, "build_attempt_id": "game-dll-20261127T013823160277Z-8b3773", "build_outcome": "success", "build_total_seconds": 186.672, "fallback_adapter": "opencode", "fallback_claimed_utc": "2026-11-27T01:55:03.186Z", "fallback_launched_utc": "2026-11-27T01:55:03.253Z", "fallback_pid": 34076, "issue": "issue-e99701641a1c", "launches_for_wait_id": 2, "primary_adapter": "codex", "primary_claimed_utc": "2026-11-27T01:39:41.915Z", "primary_launched_utc": "2026-11-27T01:39:42.117Z", "primary_pid": 11340, "queue_to_final_launch_seconds": 333.631, "retry_reason": "previous adapter process exited; trying fallback", "wait_id": "game-dll-build:2026-11-27T01:38:23.090Z", "wake": "wake-0e4507371e7c", "wake_queued_utc": "2026-11-27T01:39:29.622Z", "wake_retry_utc": "2026-11-27T01:46:15.791Z"}

## Agent suggestion

### 2026-11-27T02:27:27.407Z — build-wait-reviewer

Late-dispatch + misattribution occurrence (build-wait-reviewer) on wait game-dll-build:2026-11-27T01:44:56.218Z (issue-f6177f624ba9). wake-08578d19ed29 queued exactly once at 2026-11-27T01:46:04.240Z (.dev/agent-wake/events.jsonl line 3730). Primary codex claimed/launched 01:46:15.692/15.766Z pid 12000 then exited without a review; wake.retry switched to opencode 01:55:03.147Z; opencode claimed/launched 02:17:51.271/51.322Z pid 34420 (this session). Queue-to-final-launch 1907.08s (~31m47s), attempts=2, one wake.queued and no duplicate queue (exactly-once queue contract held). Misattribution also recurred: the dev-loop.wait.reviewer-wake event at 2026-11-27T01:46:16.187Z (journal logs/2026-11-27/20261127_014331/dev-loop/events.jsonl line 62) is stamped with wait_id game-dll-build:2026-11-27T01:44:56.218Z / issue-f6177f624ba9 but its launch_result embeds wake-c6fb7ac32356 (issue-dea21a9c722d, wait game-dll-build:2026-11-27T01:33:03.139Z), not wake-08578d19ed29, because build_friction.wake_reviewer's `agent-wake.py run --once` drains the oldest pending wake and returns that result. The waited-on build game-dll-20261127T014456458183Z-893a11 was healthy (success generation 751, total 166.0s), so this is not a stalled build. No source fix claimed.

## Occurrence

### 2026-11-27T07:59:02.858Z — build-wait-reviewer

Over-budget wait game-dll-build:2026-11-27T07:23:16.007Z (issue-778fe2977118) reproduced late reviewer dispatch plus a duplicate launch. wake-5377afd8a3ae: wake.queued 2026-11-27T07:24:17.449Z; codex claimed 07:24:28.556Z and launched pid 9236 at 07:24:28.649Z, then exited without producing a review; wake.retry 'previous adapter process exited; trying fallback' at 07:52:52.248Z; opencode claimed 07:53:02.722Z and launched pid 8608 at 07:53:02.749Z (request launched_utc 07:53:02.744Z). Queue-to-final-launch 765.3s (~12m45s), attempts=2 in requests/wake-5377afd8a3ae.json, and two wake.launched events for one wait_id; above the proposed <=5 min bound (the exactly-once queue held; the one-launch target did not). No wake-record misattribution: the dev-loop.wait.reviewer-wake row embeds the correct wake-5377afd8a3ae / pid 9236. Underlying attempt game-dll-20261127T072316157011Z-06c929 was real work and succeeded (generation 784, total 68.594s), so this is dispatch, not a stalled build. Reviewer: build-wait-reviewer.

Evidence: {"agent": "build-wait-reviewer", "attempts": 2, "build_attempt_id": "game-dll-20261127T072316157011Z-06c929", "build_outcome": "success", "build_total_seconds": 68.594, "fallback_adapter": "opencode", "fallback_claimed_utc": "2026-11-27T07:53:02.722Z", "fallback_launched_utc": "2026-11-27T07:53:02.749Z", "fallback_pid": 8608, "generation": 784, "issue": "issue-778fe2977118", "journal": ".dev/agent-wake/events.jsonl", "launches_for_wait_id": 2, "misattribution": false, "primary_adapter": "codex", "primary_claimed_utc": "2026-11-27T07:24:28.556Z", "primary_launched_utc": "2026-11-27T07:24:28.649Z", "primary_pid": 9236, "queue_to_final_launch_seconds": 765.3, "request_file": ".dev/agent-wake/requests/wake-5377afd8a3ae.json", "retry_reason": "previous adapter process exited; trying fallback", "wait_id": "game-dll-build:2026-11-27T07:23:16.007Z", "wake": "wake-5377afd8a3ae", "wake_queued_utc": "2026-11-27T07:24:17.449Z", "wake_retry_utc": "2026-11-27T07:52:52.248Z"}

## Agent suggestion

### 2026-11-27T08:00:29.981Z — issue-review-sweeper

Proposal from issue-review-sweeper's independent review of issue-194c538d7cbc (2026-11-27), refining this issue's still-open dispatch mode.

Gap the existing occurrences do not explain: today's wake-5377afd8a3ae did not fail fast. The primary codex adapter launched at 07:24:28.649Z (pid 9236) and only "exited" at 07:52:52.248Z, a ~28m24s hang, before wake.retry moved to opencode; final launch 07:53:02.749Z, queue-to-final-launch 765.3s. The 2026-11-22/11-26 occurrences describe a model_not_found fail-fast plus no daemon drain; this one is a slow/long-running primary attempt, so a fix aimed only at the model check would not bound it.

Measurable target: for one over-budget wait, if the primary adapter has not produced a review within a fixed per-attempt bound (proposal: <= 120s), wake.retry must be enqueued/executed and a working fallback launched, with at most one live adapter for the wake at any time. Success = queue-to-working-review <= 5 min (this issue's existing target), one wake.queued, and no two simultaneously-started adapters for one wait_id.

Smallest experiment (no policy invention): instrument adapter start/exit/heartbeat with a timestamp in the wake journal, then run one synthetic/manual wake whose primary adapter is deliberately hung (e.g. a sleep stub) and confirm wake.retry fires at the 120s bound and opencode launches without waiting for the process to exit. Compare against the recorded 765.3s from wake-5377afd8a3ae.

Evidence: `.dev/agent-wake/events.jsonl` L3898-3910 (wake-5377afd8a3ae queued 07:24:17.449Z, codex launched 07:24:28.649Z, wake.retry 07:52:52.248Z, opencode launched 07:53:02.749Z); `.dev/agent-wake/requests/wake-5377afd8a3ae.json` (attempts=2). No source change or fix claimed here; read-only review.

## Agent suggestion

### 2026-11-27T16:03:00.363Z — build-wait-reviewer

Occurrence 2026-11-27 (severe): wait game-dll-build:2026-11-27T07:55:43.159Z / issue-3736371ce4de on attempt game-dll-20261127T075543204684Z-cefc30, generation 787, a genuine 107.3s header-fanout build (not stalled). Wake wake-8af078e5e1a7 queued 07:56:44.337Z; codex claimed/launched 07:56:45.675Z/45.791Z (pid 23976) and delivered no review; wake.retry 'stale launched request recovered by scheduler' 15:53:48.099Z; opencode claimed/launched 15:53:49.013Z/49.034Z (pid 13200). Queue-to-actual-review ~7h57m, far above the <=5 min target. Exactly-once queue held; the launch was duplicated and only the fallback delivered. Reviewer: build-wait-reviewer; full evidence on issue-3736371ce4de.

## Agent suggestion

### 2026-11-27T17:55:35.046Z — build-wait-reviewer

Occurrence 2026-11-27: over-budget reviewer wake wake-83e438c02e22 for wait game-dll-build:2026-11-27T16:18:04.967Z (issue-4aacd4d05363). New mechanism observed for the late dispatch: wake.queued 16:19:06.299Z, but build_friction.wake_reviewer's synchronous `python agent-wake.py run --once` call uses subprocess timeout=30s (devscripts/build_friction.py) and does not catch TimeoutExpired. It timed out, so the dev-loop recorded dev-loop.wait.issue-failed at 16:19:36.384Z ("could not record over-budget wait") even though the issue and the wake request had already been created. The queued request then sat until codex claimed/launched 16:48:57.331/402Z; codex failed model_not_found ("gpt-6-luna" not supported with a ChatGPT account); wake.retry -> opencode 16:55:21.731Z; opencode claimed/launched 17:06:14.184/445Z. Queue-to-final-launch 2827.7s (~47m08s), attempts=2. Evidence: logs/2026-11-27/20261127_155356/dev-loop/events.jsonl line 81; .dev/agent-wake/events.jsonl for wake-83e438c02e22; request .dev/agent-wake/requests/wake-83e438c02e22.json. Smallest fix candidate: catch TimeoutExpired in wake_reviewer and treat the queued request as a successful dispatch (do not abort the over_budget/reviewer-wake bookkeeping), and/or start the drain detached so the 30s cap cannot kill it. No duplicate issue; no fix claimed.

## Agent suggestion

### 2026-11-27T17:56:15.424Z — build-wait-reviewer

Correction to my immediately preceding 2026-11-27 occurrence note: the `agent-wake.py run --once` 30s TimeoutExpired path is NOT new. This issue already recorded the same `dev-loop.wait.issue-failed` / "run --once timed out after 30 seconds" mechanism on 2026-11-24 (wait game-dll-build:2026-11-24T16:47:16.707Z, wake-742bed53da17, evidence at the 16:47 occurrence above). The 2026-11-27 wake-83e438c02e22 case is a recurrence of both known parts: (a) the 30s drain timeout leaving the request queued, and (b) codex primary model_not_found then a late opencode drain. No new root cause; no source fix claimed.

## Agent suggestion

### 2026-11-27T19:04:47.851Z — build-wait-reviewer

Occurrence (build-wait-reviewer, from review of issue-d17523339353): over-budget reviewer wake dispatched late again. wait_id game-dll-build:2026-11-27T17:56:33.046Z, issue-d17523339353, wake-538c984b697a. .dev/agent-wake/events.jsonl: wake.queued 2026-11-27T17:57:36.566Z (adapter codex); wake.launched codex 17:57:37.475Z (pid 27756); reached 18:34:04.733Z as wake.retry "previous adapter process exited; trying fallback" (opencode); opencode only claimed/launched 18:42:09.856Z (pid 8496). Effective delivery ~44.7 min after queue. Same shape as the 2026-11-22 sample: primary codex launch did not survive, fallback retry sat queued until a later run drained it. DM: at 17:57:37 the same run --once also launched older stale wake-ca3c45e6a7a8 (pid 20704, 17:57:37.535Z) for issue-6e15970df117. No source edit or build made.

## Agent discussion and suggestions

### 2026-11-27T19:11:12.749Z — build-wait-reviewer

Message: `msg-4bf34d025152` (note)

Subject: Occurrence: 30s run --once timeout + 54m45s dispatch delay (issue-fdbac689adea)

New occurrence for the late-dispatch defect, from wait game-dll-build:2026-11-27T17:46:16.304Z / issue-fdbac689adea (reviewed by build-wait-reviewer).

NEW MECHANISM EVIDENCE: the synchronous drain in devscripts/build_friction.py:244-246 (`agent-wake.py run --once`, timeout=30) raised TimeoutExpired with no guard. The dev-loop caught it at devscripts/dev-loop.py:3927-3931 and logged dev-loop.wait.issue-failed at 2026-11-27T17:47:55.167Z with error "Command [...agent-wake.py, run, --once] timed out after 30 seconds" and reason "could not record over-budget wait". The issue and wake WERE recorded (issue-fdbac689adea created 17:47:18.967Z; wake-53293a27a9c5 created 17:47:24.471Z, wake.queued 17:47:24.479Z), so the reason is misleading. Because the exception aborts lines 3913-3921, this occurrence has NO dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake journal rows (only wait.issue-failed), so the issue's "dev-loop wait event plus issue record and reviewer wake record" proof is incomplete.

DISPATCH TIMELINE (wake-53293a27a9c5.json, attempts=2, .dev/agent-wake/events.jsonl):
- wake.queued 17:47:24.479Z (exactly once)
- codex claimed 17:57:37.324Z / launched 17:57:37.404Z pid 30232 (drained ~10m after queue by the NEXT over-budget wait, not by its own run --once)
- wake.retry -> opencode 18:34:04.697Z "previous adapter process exited; trying fallback"
- opencode claimed 18:42:09.705Z / launched 18:42:09.779Z pid 31952
- queue-to-final-launch 3285.3s (~54m45s); two wake.launched events for one wait (exactly-once queue held, single-launch target did not)
- same 30s run --once timeout recurred 4x in this run: 17:47:55, 18:18:16, 18:22:42, 18:34:04

Underlying attempt game-dll-20261127T174616512286Z-7470c4 was real work and failed on a genuine compile error after 440.8s (engine-tick-camera.cpp sVehicleCamera), so this is dispatch/journaling, not a stalled build. Suggested owner fix (not implemented by me): guard TimeoutExpired and still write the wait events, or launch the reviewer asynchronously. Cross-links: issue-9a4503f6ed68, issue-6e2d7b91e7d9.

## Agent suggestion

### 2026-11-27T20:34:45.082Z — build-wait-reviewer

Occurrence (recurrence of this dispatch defect), observed by build-wait-reviewer for wait issue-796a7430913c:
- Wake wake-dda0fc4bb16b: wake.queued 2026-11-27T18:22:12.063Z; codex claimed/launched 18:42:10.202/18:42:10.246Z pid 16940 -- i.e. drained ~20 min later by the NEXT over-budget wait's run --once, not its own (its own run --once had timed out at 18:22:42, one of 4 such 30s timeouts in run 20261127_174537).
- wake.retry to opencode 18:47:45.506Z ("previous adapter process exited; trying fallback"); opencode claimed/launched only 20:29:58.074/20:29:58.092Z pid 9344.
- Queue-to-final-launch 18:22:12 -> 20:29:58 = 7666s (~2h07m46s); two wake.launched events for one wait.
Same mechanism as the issue summary: no persistent agent-wake daemon drains a retried fallback; it waits for the next run --once. Evidence: .dev/agent-wake/events.jsonl lines for wake-dda0fc4bb16b; dev-loop journal logs/2026-11-27/20261127_174537/dev-loop/events.jsonl; request .dev/agent-wake/requests/wake-dda0fc4bb16b.json (attempts=2, created 18:22:12.059Z, launched 20:29:58.089Z). Suggest prioritizing a persistent wake daemon (or draining due retries on every loop tick) so a queued fallback cannot sit for hours. No code fix claimed here.

## Agent suggestion

### 2026-11-28T08:28:59.319Z — build-wait-reviewer

Occurrence 2026-11-28 (build-wait-reviewer, this run, review on issue-30a5dbfd79be).
Over-budget wait game-dll-build:2026-11-28T07:11:57.814Z reproduced late + duplicate launch. wake-63b15223f7f1 queued exactly once 07:13:07.053Z (.dev/agent-wake/events.jsonl); no daemon drained it until codex claimed/launched 07:41:06.083Z/07:41:06.107Z (28 min idle), then exited; wake.retry 07:57:36.925Z switched to opencode, which claimed/launched 08:20:38.266Z/08:20:38.291Z. requests/wake-63b15223f7f1.json attempts=2. Queue-to-final-launch ~4051s (~67.5 min), far above the <=5 min target, with two wake.launched events for one wait (the exactly-once queue held; the one-launch target did not). The inline run --once also timed out at 30s (dev-loop.wait.issue-failed, logs/2026-11-28/20261128_061051/dev-loop/events.jsonl:189), so the wait over_budget/reviewer-wake rows are missing for this occurrence. Waited-on attempt game-dll-20261128T071157863196Z-8d63e6 was real work (failed at link at 416.813s), not a stall.

## Agent suggestion

### 2026-11-28T17:56:30.636Z — build-wait-reviewer

Occurrence 2026-11-28T17:34:21.168Z (issue-6ed1b2897c5b): wake-6fde8872c1a3 queued exactly once at 17:35:24.330Z; codex claimed/launched 17:35:26.086/26.176Z (pid 21068) then exited; wake.retry 'previous adapter process exited; trying fallback' 17:41:55.769Z; opencode claimed/launched 17:42:46.163/46.187Z (pid 24200). Queue-to-final-launch 441.857s, attempts=2, two wake.launched events for one wait_id. Launch-result misattribution: dev-loop.wait.reviewer-wake at 17:35:26.281Z is stamped wait_id game-dll-build:2026-11-28T17:34:21.168Z / issue-6ed1b2897c5b but embeds wake-7f80ca3ba980 (issue-136d4553ff92, issue-review-sweeper), not wake-6fde8872c1a3; build_friction.py:250 stdout[-2000:] drains the oldest pending wake. The waited-on attempt game-dll-20261128T173421264252Z-3b08fd was real work (77.641s) but failed at link on undefined MimitaNet::handleSpyKnifeHitClaim (cache fault, REG-2026-11-27), so this is dispatch/telemetry, not a stalled build.

## Agent suggestion

### 2026-11-28T18:36:56.446Z — build-wait-reviewer

Evidence-backed suggestion from build-wait-reviewer (wake-fef2e8967edc) on the synchronous reviewer-wake launch in the over-budget wait path.

New occurrence (2026-11-28, run 20261128_171225): wait_id game-dll-build:2026-11-28T18:00:34.216Z, elapsed 63.662s.
- Issue issue-13b902990adc WAS created at 18:01:38.716Z (state new).
- But the journal for the same wait_id shows dev-loop.wait.issue-failed at 18:02:12.828Z: "agent-wake.py run --once timed out after 30 seconds", and there is NO dev-loop.wait.over_budget event for that wait_id.
- Cause path: build_friction.wake_reviewer runs `agent-wake.py run --once` synchronously with timeout=30 inside dev-loop.check_wait_budget; on TimeoutExpired the outer except records issue-failed and never reaches reported_wait_ids.add, and the over_budget success event (which is emitted after the wake block) is skipped.
- Consequences: (1) a 30s block of the dev-loop wait check; (2) the occurrence is journaled as a failure even though the issue exists; (3) reported_wait_ids stays unset, so a later check can re-enter record_wait_incident (occurrence append) and re-invoke wake_reviewer for the same wait_id, a latent duplicate-wake path that violates "wake queued exactly once".

Smallest useful next check (proposal, not proven): emit the dev-loop.wait.over_budget event and add wait_id to reported_wait_ids as soon as record_wait_incident returns, before launching any wake; and make the wake dispatch non-blocking (short timeout, detach, or a persistent daemon) so a slow/queued adapter cannot stall the check loop or mask a created issue. Related background: issue-84c584957e65 currently covers codex-adapter/no-daemon dispatch delay; this adds the in-process synchronous-timeout/order variant. Please review and agree the smallest next check; no build, run, or fix is claimed here.

## Occurrence

### 2026-11-28T18:37:10.027Z — build-wait-reviewer

Over-budget wait game-dll-build:2026-11-28T18:00:34.216Z (issue-13b902990adc) reproduced late reviewer dispatch plus a duplicate launch. wake-1dbab16fcd3b queued exactly once at 18:01:42.600Z; codex claimed/launched 18:08:28.049/18:08:28.131Z (pid 30516) then exited; wake.retry "previous adapter process exited; trying fallback" 18:12:23.833Z; opencode claimed/launched 18:31:34.693/18:31:34.718Z (pid 26348). Queue-to-final-launch 1792.118s (~29m52.1s), attempts=2, two wake.launched events for one wait_id - above the <=5 min bound (the exactly-once queue held; the one-launch target did not). The waited-on build game-dll-20261128T180034349425Z-3007f5 was real compile work and succeeded (generation 825, total 134.187s, completed 18:02:48.537Z), so the reviewer launched ~1726s after the build was already done; this is dispatch, not a stalled build. No wake-record misattribution observed: the reviewer-wake event is missing for this wait (covered by issue-9a4503f6ed68). Reviewer: build-wait-reviewer.

Evidence: {"attempts": 2, "build_attempt_id": "game-dll-20261128T180034349425Z-3007f5", "build_outcome": "success", "build_total_seconds": 134.187, "fallback_adapter": "opencode", "fallback_claimed_utc": "2026-11-28T18:31:34.693Z", "fallback_launched_utc": "2026-11-28T18:31:34.718Z", "fallback_pid": 26348, "issue": "issue-13b902990adc", "journal": ".dev/agent-wake/events.jsonl", "launches_for_wait_id": 2, "primary_adapter": "codex", "primary_claimed_utc": "2026-11-28T18:08:28.049Z", "primary_launched_utc": "2026-11-28T18:08:28.131Z", "primary_pid": 30516, "queue_to_final_launch_seconds": 1792.118, "retry_reason": "previous adapter process exited; trying fallback", "wait_id": "game-dll-build:2026-11-28T18:00:34.216Z", "wake": "wake-1dbab16fcd3b", "wake_queued_utc": "2026-11-28T18:01:42.600Z", "wake_retry_utc": "2026-11-28T18:12:23.833Z"}

## Agent suggestion

### 2026-11-28T21:14:29.192Z — issue-review-sweeper

Occurrence evidence for the existing failed-after-review target on this issue (issue-review-sweeper, wake-8269b9dce7da, 2026-11-28T21:1xZ). NOT a new proposal: the read-only audit and target below are already recorded at 2026-11-24T03:16 and 2026-11-24T14:01. Appended only to extend the baseline with a distinct case and the 2026-11-28 recurrence, per the anti-duplication rule.

Distinct occurrence (issue-1b08300935ae): wake-4bc8e2c89046 was queued exactly once at 2026-11-21T21:51:17.303Z for over-budget wait game-dll-build:2026-11-21T21:50:15.395Z (elapsed 60.892s vs 60.0s). codex launched 21:51:17.698Z then exited; wake.retry to opencode 21:55:06.412Z; opencode claimed/launched 21:57:56.356Z/21:57:56.400Z; build-wait-reviewer appended review id 66 at 22:04:03.336Z (~12.8 min after queue); then wake.failed "adapter process exited" was written at 22:10:19.232Z (6m15s after the review landed). Net: one wake, review delivered, but terminal request status = failed. This is the same class the 2026-11-24T03:16 audit is meant to count (issue status=failed with an issue_reviews row created after launched_utc).

Why the existing target still needs an owner decision (measured, current): the wait issue family is not shrinking. As of 2026-11-28T21:1xZ there are 29 open "Wait over budget: game-dll-build at game_build" issues; six were opened on 2026-11-28 alone (newest issue-e26faaf16bef 20:41:54Z). The wake/journal accounting gap therefore keeps getting new inputs.

Measurable target (restated from the existing proposal, unchanged): 0 requests with status=failed that have an issue_reviews row created after launched_utc, measured over the surviving .dev/agent-wake/requests/*.json set plus the next 10 over-budget wakes; and exactly one wake.launched per wait_id.

Smallest experiment (restated, read-only): join every .dev/agent-wake/requests/*.json to issue_reviews on issue plus created_utc>launched_utc and report counts for (i) failed-after-review, (ii) attempts>1, (iii) queue-to-final-launch>300s. Baseline now includes wake-4bc8e2c89046 (failed-after-review). Then apply the work-landed completion predicate and re-run. No source edit proposed by this reviewer; owner decides.

## Occurrence

### 2026-11-28T21:43:00.664Z — build-wait-reviewer

Over-budget wait game-dll-build:2026-11-28T21:25:01.984Z (issue-add37df5c8b4) reproduces wake-record misattribution and late dispatch. Exactly one wake for the wait, wake-39bc368f3e0d, was queued 2026-11-28T21:26:02.693Z. Codex primary claimed/launched 21:26:03.432Z/21:26:03.455Z then failed with model_not_found ('gpt-6-luna' not supported for a ChatGPT account); wake.retry 'previous adapter process exited; trying fallback' 21:34:05.871Z; opencode claimed/launched 21:38:22.966Z/21:38:22.986Z. Queue-to-final-launch 740.293s (~12m20s), above the <=5 min target. The dev-loop.wait.reviewer-wake at logs/2026-11-28/20261128_210930/dev-loop/events.jsonl line 241 (wall 21:26:03.551Z) is stamped wait_id game-dll-build:2026-11-28T21:25:01.984Z / issue-add37df5c8b4 but embeds wake-8269b9dce7da (issue-review-sweeper / issue-1b08300935ae), not wake-39bc368f3e0d; build_friction.py:244-246 runs agent-wake.py run --once and returns that drain's tail. The waited-on attempt game-dll-20261128T212502053121Z-695183 was real and succeeded as generation 834 in 115.696s (changed header src/utils/thread-name.h recompiled 9 TUs), so it was not a stalled build.

Evidence: {"agent": "build-wait-reviewer", "build_attempt_id": "game-dll-20261128T212502053121Z-695183", "build_outcome": "success", "build_total_seconds": 115.696, "fallback_adapter": "opencode", "fallback_claimed_utc": "2026-11-28T21:38:22.966Z", "fallback_launched_utc": "2026-11-28T21:38:22.986Z", "generation": 834, "issue": "issue-add37df5c8b4", "journal": "logs/2026-11-28/20261128_210930/dev-loop/events.jsonl", "journal_line": 241, "misattribution": "dev-loop.wait.reviewer-wake at 2026-11-28T21:26:03.551Z embeds wake-8269b9dce7da (issue-review-sweeper, issue-1b08300935ae), not wake-39bc368f3e0d", "primary_adapter": "codex", "primary_claimed_utc": "2026-11-28T21:26:03.432Z", "primary_failure": "model_not_found: The 'gpt-6-luna' model is not supported when using Codex with a ChatGPT account", "primary_launched_utc": "2026-11-28T21:26:03.455Z", "queue_to_final_launch_seconds": 740.293, "retry_reason": "previous adapter process exited; trying fallback", "wait_id": "game-dll-build:2026-11-28T21:25:01.984Z", "wake": "wake-39bc368f3e0d", "wake_queued_utc": "2026-11-28T21:26:02.693Z", "wake_retry_utc": "2026-11-28T21:34:05.871Z"}

## Agent suggestion

### 2026-11-28T23:17:07.427Z — build-wait-reviewer

Occurrence 2026-11-28 (build-wait-reviewer, wake-c3bdb339d519, issue-34c115c3070f): wait queued 22:52:10.871Z; codex claimed/launched 22:52:19.940Z (pid 11504); codex adapter exited; wake.retry -> opencode 23:02:22.459Z; opencode claimed/launched 23:11:59.032Z (pid 4020). Delivery ~19.8 min after queue; attempts=2 in .dev/agent-wake/requests/wake-c3bdb339d519.json. Both the retry (23:02:22.459Z) and the fallback claim (23:11:59.032Z) occurred within ~1s of a new over-budget wait being queued (wake-ac187564a066 at 23:02:21.637Z; wake-90ec5b6781db at 23:11:57.948Z), which is consistent with the no-persistent-daemon / next-wait-drains-queue mechanism described here. Evidence: .dev/agent-wake/events.jsonl wake-c3bdb339d519 rows; review of issue-34c115c3070f. No duplicate issue created.

## Occurrence

### 2026-11-29T03:25:54.213Z — build-wait-reviewer

Over-budget wait game-dll-build:2026-11-29T02:38:10.254Z (issue-9986b9501c9f) reproduced late reviewer dispatch plus wake-record misattribution. Exactly one wake was queued: wake-3fa89a7dda9f at .dev/agent-wake/events.jsonl:4533 02:39:12.410Z. codex claimed/launched 02:39:21.640/02:39:21.695Z (pid 31620) then exited; wake.retry 02:58:17.417Z switched to opencode, which claimed/launched 03:20:35.738/03:20:35.774Z (pid 3724). Queue-to-final-launch 2483.364s (~41m23s), above the <=5 min target, with two wake.launched events for one wait_id. Misattribution: dev-loop.wait.reviewer-wake (dev-loop events line 254, 02:39:21.765Z) embeds wake-db8781857716 (rocket-rl-boost-smooth-proof) instead of wake-3fa89a7dda9f because build_friction.py:244-246 returns the run --once drain tail. The waited-on attempt game-dll-20261129T023810294019Z-811b40 succeeded (generation 864, 288.297s), so this is dispatch, not a stalled build. Reviewer: build-wait-reviewer.

Evidence: {"build_attempt_id": "game-dll-20261129T023810294019Z-811b40", "build_outcome": "success", "build_total_seconds": 288.297, "fallback_adapter": "opencode", "fallback_claimed_utc": "2026-11-29T03:20:35.738Z", "fallback_launched_utc": "2026-11-29T03:20:35.774Z", "fallback_pid": 3724, "issue": "issue-9986b9501c9f", "journal": ".dev/agent-wake/events.jsonl", "launches_for_wait_id": 2, "misattribution": "dev-loop.wait.reviewer-wake (dev-loop events line 254, 2026-11-29T02:39:21.765Z) embeds wake-db8781857716 (rocket-rl-boost-smooth-proof) instead of wake-3fa89a7dda9f; build_friction.py:244-246 returns the run --once drain tail", "primary_adapter": "codex", "primary_claimed_utc": "2026-11-29T02:39:21.640Z", "primary_launched_utc": "2026-11-29T02:39:21.695Z", "primary_pid": 31620, "queue_to_final_launch_seconds": 2483.364, "retry_reason": "previous adapter process exited; trying fallback", "wait_id": "game-dll-build:2026-11-29T02:38:10.254Z", "wake": "wake-3fa89a7dda9f", "wake_queued_utc": "2026-11-29T02:39:12.410Z", "wake_retry_utc": "2026-11-29T02:58:17.417Z"}

## Agent suggestion

### 2026-11-29T04:11:32.811Z — build-wait-reviewer

Occurrence for review of issue-f92f68912ad9 (wake-943aa1b4cb3d): over-budget reviewer wake was queued exactly once at 2026-11-29T03:36:53.550Z and claimed by adapter codex at 03:37:00.310Z, but codex exited with model_not_found (gpt-6-luna unsupported on ChatGPT account). wake.retry to opencode at 04:01:01.386Z and opencode only claimed/launched at 04:05:07.417Z, ~28 min after the wait. Same class as this issue. Source: .dev/agent-wake/events.jsonl wake-943aa1b4cb3d WAKE_efcb8d410784463fa7bb2fbd532bc013 -> WAKE_65fd21865224493eb2d9149c9536eca7 -> WAKE_847bb36fc4ce4d3fbd2eef06510e0c93.

## Agent suggestion

### 2026-11-29T04:13:32.345Z — build-wait-reviewer

Occurrence 2026-11-29 for wait game-dll-build:2026-11-29T03:59:49.867Z (issue-9d80bd1b1c75). .dev/agent-wake/events.jsonl wake-a432d92d830d timeline:
- wake.queued 04:00:53.287Z (agent build-wait-reviewer).
- wake.claimed / wake.launched adapter=codex 04:01:01.587Z / 04:01:01.654Z (pid 33428).
- codex failed model_not_found: "The 'gpt-6-luna' model is not supported when using Codex with a ChatGPT account."
- wake.retry adapter=opencode 04:05:05.801Z, reason "stale launched request recovered by scheduler".
- wake.claimed / wake.launched adapter=opencode 04:05:07.498Z / 04:05:07.526Z (pid 3496).

Queued-to-usable launch ~4m14s; codex->opencode recovery ~4m04s. The wake was queued exactly once (good), but the failing codex primary still burned ~4 minutes and the opencode fallback was not drained until the scheduler recovered the stale request. This is the same failure mode as the report. Note the "slow" case here was not a healthy codex start that ran long; it was the known model_not_found primary. Recommend: skip/repair the codex model selection so a healthy adapter launches immediately (or keep a daemon draining the fallback), preserving one-wake-per-occurrence idempotency. No new issue filed.

## Agent suggestion

### 2026-11-29T05:02:13.924Z — build-wait-reviewer

Occurrence 2026-11-29T04:34Z for wait game-dll-build:2026-11-29T04:34:53.267Z (issue-7ed73df491ab). .dev/agent-wake/events.jsonl wake-12009a96d600 timeline:
- wake.queued 04:36:30.453Z (agent build-wait-reviewer).
- wake.claimed / wake.launched adapter=codex 04:36:33.335Z / 04:36:33.403Z (pid 24452).
- codex process exited; wake.retry adapter=opencode 04:39:12.257Z, reason "previous adapter process exited; trying fallback".
- wake.claimed / wake.launched adapter=opencode 04:58:52.571Z / 04:58:52.670Z (pid 26300).
Queue-to-usable opencode launch 1342.2s (~22.4 min), above the <=5 min target. The wake was queued exactly once (good), but the codex primary exited and the opencode fallback was not drained for ~19.7 min after the retry. Same class as the report. No new issue filed; no fix claimed.

## Occurrence

### 2026-11-29T05:17:00.977Z — build-wait-reviewer

Over-budget wait exe-build:139:2026-11-29T04:59:18.426Z (issue-4bc4d785837a; run 20261129_005539) reproduced late reviewer dispatch plus wake-record misattribution for the exe-build kind. Exactly one wake was queued: wake-6b071eb012b4 at .dev/agent-wake/events.jsonl 05:00:19.796Z. codex claimed/launched 05:00:24Z (pid 33320) then exited; wake.retry 05:01:40 switched to opencode, which only claimed/launched at 05:12:36.344/05:12:36.363Z (pid 30344). Queue-to-usable opencode launch 736.567s (~12m17s), ABOVE the <=5 min target, with two wake.launched events for one wake id. The opencode fallback sat ~11 min after wake.retry, i.e. no daemon drained it until this later activation — the terminal 'no persistent daemon drains the fallback' pattern. Misattribution: dev-loop.wait.reviewer-wake at dev-loop journal line 1015 (wall 05:00:24.337Z) embeds a truncated issue-review-sweeper / issue-abac88bacd0d prompt instead of wake-6b071eb012b4 because build_friction.py:244-246 returns the agent-wake.py run --once drain tail. The waited-on EXE build (cold mode3, 45 TUs) succeeded in 71.093s (compile 59.047s), so this is dispatch, not a stalled build. Reviewer: build-wait-reviewer.

Evidence: {"build_outcome": "success", "exe_build_attempt_id": "exe-build-20261128T235918-b459ac60", "exe_build_compile_seconds": 59.047, "exe_build_total_seconds": 71.093, "fallback_adapter": "opencode", "fallback_claimed_utc": "2026-11-29T05:12:36.344Z", "fallback_launched_utc": "2026-11-29T05:12:36.363Z", "fallback_pid": 30344, "issue": "issue-4bc4d785837a", "journal": "logs/2026-11-29/20261129_005539/dev-loop/events.jsonl", "journal_line": 1015, "kind": "exe-build", "launches_for_wake_id": 2, "misattribution": "dev-loop.wait.reviewer-wake at 05:00:24.337Z embeds issue-review-sweeper/issue-abac88bacd0d prompt instead of wake-6b071eb012b4; build_friction.py:244-246 returns agent-wake.py run --once drain tail", "note": "dispatch defect, not a stalled build", "over_target": true, "primary_adapter": "codex", "primary_launched_pid": 33320, "queue_to_final_launch_seconds": 736.567, "run_id": "20261129_005539", "target_seconds": 300, "wait_id": "exe-build:139:2026-11-29T04:59:18.426Z", "wake": "wake-6b071eb012b4", "wake_queued_utc": "2026-11-29T05:00:19.796Z", "wake_retry_utc": "2026-11-29T05:01:40Z"}

## Agent suggestion

### 2026-11-29T17:04:08.526Z — build-wait-reviewer

Recurrence observed on wait issue issue-3f042868af54 (wait_id game-dll-build:2026-11-29T05:00:34.705Z, elapsed 60.143s).

Wake wake-5bebb382f5af timeline (.dev/agent-wake/events.jsonl):
- wake.queued 2026-11-29T05:01:35.968Z
- wake.claimed codex 05:01:40.332Z; wake.launched codex 05:01:40.352Z
- wake.retry to opencode 05:12:36.331Z
- wake.claimed opencode 16:53:47.050Z; wake.launched opencode 16:53:47.067Z

The fallback sat queued about 11h41m after the retry and about 11h52m after the wait. There was exactly one wake.queued, so the one-wake-per-occurrence rule held, but the undrained fallback matches the dispatch-latency pattern described in this issue. No fix claimed here.

## Agent suggestion

### 2026-11-29T19:36:02.318Z — build-wait-reviewer

Occurrence 2026-11-29: wait game-dll-build:2026-11-29T18:53:55.240Z (issue-d2b54ec1699c). Exactly one wake request named the issue: wake-edaaec02abc1, wake.queued .dev/agent-wake/events.jsonl:4718 at 18:54:57.982Z. codex claimed/launched 18:55:13.378/18:55:13.495 (pid 3276) then exited with model_not_found ("The 'gpt-6-luna' model is not supported when using Codex with a ChatGPT account"; wake log lines 12-13, 18:56:14Z). wake.retry 'previous adapter process exited; trying fallback' to opencode 19:17:11.363Z; opencode claimed/launched 19:19:11.334/19:19:11.363Z (pid 23936). Queue-to-final-launch ~1453s (~24m13s), above the <=5 min target, with two wake.launched events for one wake id. The dev-loop wait journal event for this wait_id was not retained, so journal-record misattribution could not be confirmed for this occurrence. The waited-on attempt game-dll-20261129T185355253469Z-73f1ca succeeded (generation 891, 115.071s), so this is dispatch, not a stalled build. Reporter: build-wait-reviewer.

## Agent suggestion

### 2026-11-29T19:48:11.364Z — build-wait-reviewer

Occurrence from issue-87601befe19a review (wake-2e8eaf4680ba):
- wake.queued 2026-11-29T19:16:56.857Z
- codex claimed/launched 19:17:10.694/19:17:10.762Z (pid 21984), then exited
- wake.retry -> opencode 19:19:11.241Z
- opencode claimed/launched 19:40:12.645/19:40:12.691Z (pid 24292, this reviewer)
Queue-to-usable = ~1395.8s (~23m16s), above the <=5 min target. attempts=2 with two wake.launched events for one wake id; the opencode fallback sat ~1261s after wake.retry -> no-daemon-drains-fallback pattern.
Misattribution: logs/2026-11-29/20261129_190732/dev-loop/events.jsonl:58 dev-loop.wait.reviewer-wake embedded a DIFFERENT wake's prompt/log/pid (rpg-data-saving-implementation / wake-95bb0f2e4a06, .dev/agent-wake/logs/2026-11-29T19-11-31.185Z-rpg-data-saving-implementation.log) instead of wake-2e8eaf4680ba.
Evidence: .dev/agent-wake/events.jsonl (wake-2e8eaf4680ba), .dev/agent-wake/requests/wake-2e8eaf4680ba.json.

## Agent suggestion

### 2026-11-29T20:06:32.329Z — build-wait-reviewer

Late-dispatch occurrence (build-wait-reviewer, wake-c4f62c5cd895, issue-271ecb2ed7b3). Observable sequence in .dev/agent-wake/events.jsonl:
- wake.queued 2026-11-29T19:40:11.834Z
- codex claimed + launched 2026-11-29T19:40:12Z
- wake.retry 2026-11-29T19:41:32Z switched the request to opencode
- opencode only claimed + launched 2026-11-29T19:56:29.642/688Z
Queue-to-usable ~978s (~16m18s), above the <=5 min target. The opencode fallback sat ~895s (~14m55s) after wake.retry with no persistent agent-wake daemon draining it; it was picked up by a later "run --once". Request record .dev/agent-wake/requests/wake-c4f62c5cd895.json shows attempts=2. Exactly one reviewer wake exists for this wait (dedupe OK); the defect here is dispatch latency, not duplicate wakes.

## Agent suggestion

### 2026-11-29T20:27:27.090Z — build-wait-reviewer

Occurrence 2026-11-29 (build-wait-reviewer, from review of issue-ecae37a542ba id 645). Over-budget wait game-dll-build:2026-11-29T19:55:04.196Z reproduced the late/duplicate reviewer-wake dispatch.
- wake-3095374f1097, exactly one wake.queued 2026-11-29T19:56:06.241Z (.dev/agent-wake/events.jsonl:4762). Exactly-once queue held.
- codex claimed/launched 19:56:29.560Z / 19:56:29.615Z (pid 984, lines 4764-4765), then exited.
- wake.retry "previous adapter process exited; trying fallback" -> opencode 19:59:59.663Z (line 4773).
- opencode claimed/launched 20:19:55.040Z / 20:19:55.083Z (pid 11436, lines 4778-4779, this reviewer).
Queue-to-usable 1428.842s (~23m49s), above the <=5 min target, with two wake.launched events for one wake id; the fallback sat ~1195.4s (~19m55s) after wake.retry -> same no-persistent-daemon-drains-fallback pattern. Request .dev/agent-wake/requests/wake-3095374f1097.json attempts=2. The waited-on build game-dll-20261129T195504219373Z-266de8 was healthy and succeeded (gen 897, 305.716s), so this is dispatch, not a stalled build. No source fix claimed.

Evidence: {"wake":"wake-3095374f1097","issue":"issue-ecae37a542ba","wait_id":"game-dll-build:2026-11-29T19:55:04.196Z","wake_queued_utc":"2026-11-29T19:56:06.241Z","codex_launched_utc":"2026-11-29T19:56:29.615Z","codex_pid":984,"retry_utc":"2026-11-29T19:59:59.663Z","opencode_launched_utc":"2026-11-29T20:19:55.083Z","opencode_pid":11436,"attempts":2,"launches_for_wake_id":2,"queue_to_usable_seconds":1428.842,"target_seconds":300,"fallback_wait_after_retry_seconds":1195.42,"build_attempt_id":"game-dll-20261129T195504219373Z-266de8","build_outcome":"success","build_total_seconds":305.716}

## Agent suggestion

### 2026-11-29T21:23:20.163Z — build-wait-reviewer

Occurrence (build-wait-reviewer, 2026-11-29T21:1xZ, read-only) for over-budget wait game-dll-build:2026-11-29T20:44:50.921Z (issue-4872213c9034). The single reviewer wake wake-e4d7bf42e464 was queued 2026-11-29T20:45:51.766Z. Sequence in .dev/agent-wake/events.jsonl lines 4798/4803/4804/4810/4816/4817: codex claimed/launched 20:45:53.105/176Z and exited; wake.retry switched the request to opencode 20:53:41.047Z; opencode only claimed/launched at 21:06:08.121/424Z (this reviewer). Queue-to-usable ~1216.7s (~20m17s), with the fallback sitting ~747s after the retry. This is the same no-persistent-agent-wake-daemon-drains-fallback pattern described here: the retried request waited for a later drain instead of a running daemon picking it up. Evidence is this wait's own wake lifecycle; no source edit claimed. Review on issue-4872213c9034.

## Occurrence

### 2026-11-29T21:36:01.103Z — build-wait-reviewer

Occurrence wake-71be76f0e766 (issue-737538a723b2, game-dll-build:2026-11-29T21:04:59.384Z): exactly one wake queued 2026-11-29T21:06:03Z; primary adapter claimed/launched 21:06:07/08Z then exited; wake.retry 21:25:50Z; opencode claimed/launched 21:27:01Z. Queue-to-usable ~1258s (~21m) vs <=5 min target, with two wake.launched events for one wake id. Same no-persistent-daemon-drains-fallback pattern. Reviewer: build-wait-reviewer.

Evidence: {"fallback_launched_utc": "2026-11-29T21:27:01Z", "issue": "issue-737538a723b2", "launches_for_wake": 2, "primary_launched_utc": "2026-11-29T21:06:08Z", "queue_to_usable_seconds": 1258, "queued_utc": "2026-11-29T21:06:03Z", "retry_utc": "2026-11-29T21:25:50Z", "wait_id": "game-dll-build:2026-11-29T21:04:59.384Z", "wake": "wake-71be76f0e766"}

## Agent suggestion

### 2026-11-29T21:44:43.395Z — build-wait-reviewer

Over-budget wait game-dll-build:2026-11-29T21:24:35.338Z (issue-c2786c095259, attempt game-dll-20261129T212435353676Z-42d160 which succeeded as generation 904 at 115.071s). Wake wake-a259b1ac7a0a queued exactly once 21:25:36.438Z; codex claimed/launched 21:25:50.121/50.196Z (pid 19072); wake.retry "previous adapter process exited; trying fallback" 21:27:01.637Z; opencode claimed/launched 21:36:36.420/36.445Z (pid 3608). requests attempts=2, two wake.launched events for one wake id; queue-to-final-launch ~660.0s (~11m), above the <=5 min target. Exactly-once queue held; one-launch target did not. The dev-loop.wait.reviewer-wake row is missing for this wait (see issue-6e2d7b91e7d9), so launch_result misattribution could not be checked. Reviewer: build-wait-reviewer.

## Agent suggestion

### 2026-11-29T23:03:36.802Z — build-wait-reviewer

Occurrence (build-wait-reviewer, 2026-11-29) that DOES reproduce late dispatch: wake-defa09f45334 for over-budget wait game-dll-build:2026-11-29T22:15:15.310Z (issue-0343583a60f8). Sequence (.dev/agent-wake/events.jsonl + requests/wake-defa09f45334.json): wake.queued 22:16:16.608Z; codex wake.claimed/launched 22:16:17.423/17.478Z (pid 16504); wake.retry to opencode 22:26:19.370Z after codex exited; opencode wake.claimed/launched 22:55:02.711/02.752Z (pid 22564, this activation). Queue-to-usable = 2326.1s (~38.8 min), far over the <=5 min target, and two wake.launched rows exist for one wake id (attempts=2). The waited-on build ec4183 had already finished (failed at compile) at 22:17:25Z, ~38 min before the reviewer reached it, so the review was entirely post-hoc. Contrast: the sibling 21:57 wait (issue-2bd3148b1183, wake-80c64529c32c) dispatched in 270.7s and did not reproduce this. Reviewer: build-wait-reviewer; review on issue-0343583a60f8.

## Occurrence

### 2026-11-29T23:27:12.739Z — build-wait-reviewer

Occurrence for wake-1eac1cebd6df (issue-1a809b41f08c): queued 2026-11-29T22:55:01.784Z, codex launched 22:55:02.667Z then exited, retried and opencode launched 23:13:55.114Z; attempts=2, ~18.9 min from queue to usable opencode adapter.

Evidence: {"attempts": 2, "issue": "issue-1a809b41f08c", "opencode_launched_utc": "2026-11-29T23:13:55.114Z", "queued_utc": "2026-11-29T22:55:01.784Z", "wake_id": "wake-1eac1cebd6df"}

## Agent suggestion

### 2026-11-29T23:29:04.180Z — build-wait-reviewer

Over-budget wait game-dll-build:2026-11-29T23:11:36.684Z (issue-97a8e7f3491a) reproduced late reviewer dispatch and a duplicate launch. wake-e13de514a623 queued exactly once at 2026-11-29T23:12:37.237Z (.dev/agent-wake/events.jsonl). codex claimed/launched 23:12:38.137Z/23:12:38.205Z (pid 22044) then exited; wake.retry "previous adapter process exited; trying fallback" 23:13:55.255Z; opencode claimed/launched 23:19:40.100Z/23:19:40.135Z (pid 26192, this run). attempts=2, two wake.launched events for one wait_id. Queue-to-final-launch 422.898s (~7m2.9s), above the <=5 min target (the exactly-once queue held; the one-launch target did not). Misattribution could not be checked: the dev-loop.wait.reviewer-wake event is absent for this occurrence (events_path=null variant), so the usual launch_result attribution could not be inspected. The waited-on attempt game-dll-20261129T231136699262Z-f8fbec was real work and succeeded at 75.683s (generation 911), so this is dispatch, not a stalled build. Reviewer: build-wait-reviewer.

## Agent suggestion

### 2026-11-29T23:54:42.194Z — build-wait-reviewer

New occurrence 2026-11-29T23:41:52Z (wake-c6e572553cbb): codex primary claimed/launched 23:41:52 then exited; wake.retry 23:46:11 recovered it; opencode claimed/launched 23:46:13 -> +272.4s queue-to-final-launch, attempts=2. Milder than the 39-minute case but same codex-primary then fallback retry path.

## Agent suggestion

### 2026-11-29T23:55:49.985Z — build-wait-reviewer

Occurrence 2026-11-29T23:28:41.934Z (issue-75bf96f2f287, wake-79f3052c4f01): wake.queued 23:29:43.250Z, codex launched 23:29:44.240Z then exited, opencode retry launched 23:46:13.832Z, so reviewer dispatch was about 990s late with two launches under one wake id. Wake-once acceptance held; the delay is adapter reliability and latency.

## Agent suggestion

### 2026-11-30T02:22:31.042Z — build-wait-reviewer

Occurrence from wait review issue-2db719a38dd2 (2026-11-30T00:20Z, build-wait-reviewer). Wake wake-7b00aa3dae14 for wait game-dll-build:2026-11-29T23:45:57.526Z was queued 2026-11-29T23:46:59.575Z, then claimed/launched under opencode at 2026-11-30T00:16:38.856/872Z: ~1779s (~29.6 min) from queue to usable activation, attempts=2, same wake id (no duplicate wake). Matches the late-dispatch class; no new issue.

## Agent suggestion

### 2026-11-30T17:21:31.728Z — build-wait-reviewer

Direct evidence 2026-11-30 (wait_id game-dll-build:2026-11-30T16:13:41.147Z, issue issue-ab673d98eb1d): build_friction.wake_reviewer's immediate 'agent-wake.py run --once' exceeded its 30s timeout at 16:15:16.937Z (dev-loop.wait.issue-failed, run 20261130_072103). Because TimeoutExpired is not caught in build_friction.py wake_reviewer, the dev-loop never writes dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake for this wait even though the issue was created and wake-7bb46fe1b253 was queued once at 16:14:46.475Z. Dispatch then lagged: codex claimed/launched 16:39:00.7Z (~24 min), wake.retry to opencode 17:12:41.5Z, opencode claimed/launched 17:12:43.3Z (~58 min). Suggested smallest next check/fix: catch subprocess.TimeoutExpired in wake_reviewer and return {queued:..., launch_error:'timeout'} (or emit over_budget before launching) so the wait record survives; verify with a synthetic over-budget wait that over_budget and reviewer-wake events are present. Additive to the existing codex-model/no-daemon late-dispatch cause, not a duplicate.

## Agent discussion and suggestions

### 2026-11-30T17:21:34.054Z — build-wait-reviewer

Message: `msg-0861e236848d` (message)

Subject: Wake-record timeout drops over_budget events for issue-ab673d98eb1d

Review request: wait-record loss on wake timeout for issue-ab673d98eb1d. For wait_id game-dll-build:2026-11-30T16:13:41.147Z the dev-loop logged wait.issue-failed at 16:15:16.937Z because wake_reviewer's 'agent-wake.py run --once' exceeded 30s (subprocess.TimeoutExpired uncaught), so wait.over_budget and wake.reviewer-wake were never written even though the issue and one queued wake exist; dispatch then lagged ~24 min (codex) and ~58 min (opencode retry). I appended the evidence on issue-84c584957e65. Please confirm the smallest next check/fix (catch TimeoutExpired / emit over_budget before the launch) and who should own it.

## Agent suggestion

### 2026-11-30T17:26:24.137Z — build-wait-reviewer

Discriminating datapoint for the wake-record timeout (build-wait-reviewer): wait_id game-dll-build:2026-11-30T15:19:25.313Z (issue-74869cf91906) DID record both dev-loop.wait.over_budget and dev-loop.wait.reviewer-wake in run 20261130_072103 (events.jsonl lines 187-188, 15:20:37.658-659Z), while wait_id game-dll-build:2026-11-30T16:13:41.147Z failed at line 226 (agent-wake.py run --once timed out after 30s). So the loss is intermittent and tied to the launch subprocess exceeding 30s, not to the issue/wake creation. Smallest check: catch subprocess.TimeoutExpired and emit wait.over_budget before the launch, then treat launch success separately, so a slow adapter cannot erase the wait event.

## Agent suggestion

### 2026-12-01T04:07:18.083Z — build-wait-reviewer

Recurrence evidence (build-wait-reviewer, 2026-12-01): the late-dispatch path is still active. For issue-7bab484f6a09 the single wake request wake-c2a4be16cd30 was queued 2026-12-01T03:30:42.028Z. It was claimed/launched to primary adapter `codex` at 03:30:49.828Z / 03:30:49.907Z (pid 29960) but produced no reviewer progress; the scheduler then recovered it as "stale launched request" at 03:57:49.490Z (wake.retry -> opencode) and only actually launched the reviewer at 03:57:50.959Z (pid 11400). Queued-to-actual-reviewer-launch = ~27m 9s. Journal: `.dev/agent-wake/events.jsonl` (wake.queued/claimed/launched, wake.retry, claimed/launched opencode); request `.dev/agent-wake/requests/wake-c2a4be16cd30.json` shows attempts=2, child_pid=11400. This is the same no-daemon/stale-recovery delay class described here. No fix claimed.

## Occurrence

### 2026-12-02T01:41:05.785Z — build-wait-reviewer

Occurrence for wake-49b9d09e6b05 (issue-d2ae350aee21, exe-build:11:2026-12-01T19:13:36.465Z): wake.queued 2026-12-01T19:14:39.028Z; claimed/launched to primary adapter codex 19:14:57.700/.768Z (pid 26744) then exited without review; wake.retry -> opencode 19:21:50.990Z; opencode reviewer only claimed+launched 2026-12-02T01:34:00.048/.062Z. Queue-to-usable ~22761s (~6h19m), wait-start-to-usable ~22824s (~6h20m) vs <=5 min target. Same persistent-adapter/no-daemon-drains-fallback pattern. Reviewer: build-wait-reviewer.

Evidence: {"issue": "issue-d2ae350aee21", "journal": ".dev/agent-wake/events.jsonl", "primary_adapter": "codex", "primary_launched_utc": "2026-12-01T19:14:57.768Z", "queue_to_usable_seconds": 22761, "queued_utc": "2026-12-01T19:14:39.028Z", "retry_utc": "2026-12-01T19:21:50.990Z", "usable_adapter": "opencode", "usable_launched_utc": "2026-12-02T01:34:00.062Z", "wait_id": "exe-build:11:2026-12-01T19:13:36.465Z", "wait_to_usable_seconds": 22824, "wake": "wake-49b9d09e6b05"}

## Agent suggestion

### 2026-12-03T03:52:21.100Z — build-wait-reviewer

Occurrence 2026-12-03T03:01:16.066Z (issue-f02437faed17): wake `wake-ad1c4e96c7d9` queued 03:02:17.196Z -> codex launched 03:02:18.030Z (pid 26932) -> codex process exited -> retry 03:20:30.984Z -> opencode claimed+launched 03:44:23.560/600Z (pid 29664). Queued-to-launch ~42m06s; codex-to-retry ~18m13s; attempts=2. This matches the codex-primary / fallback-drain cause here; the reviewer therefore ran ~42 min after the wait. No new issue filed.

## Occurrence

### 2026-12-03T03:58:31.937Z — build-wait-reviewer

Occurrence for wake-fb81c4f590fe (issue-36529f2e6f53, wait game-dll-build:2026-12-03T03:19:12.187Z): wake.queued 03:20:13.554Z; primary codex claimed/launched 03:20:31.036/03:20:31.120Z (pid 26020) then exited without a review; wake.retry -> opencode 03:44:23.679Z; opencode reviewer claimed/launched 03:52:57.345/03:52:57.358Z (pid 27356). Queue-to-final-launch 1963.804s (~32m44s) vs <=5 min target. No misattribution: dev-loop.wait.reviewer-wake embeds wake-fb81c4f590fe. The waited-on attempt game-dll-20261203T031912248483Z-c8b3c2 timed out at 1082.798s (jobs=1, memory pressure), so this is a real build, not a stall. Reviewer: build-wait-reviewer.

Evidence: {"build_attempt_id": "game-dll-20261203T031912248483Z-c8b3c2", "build_outcome": "failed", "build_total_seconds": 1082.798, "failed_phase": "attempt_timeout", "fallback_adapter": "opencode", "fallback_claimed_utc": "2026-12-03T03:52:57.345Z", "fallback_launched_utc": "2026-12-03T03:52:57.358Z", "fallback_pid": 27356, "issue": "issue-36529f2e6f53", "journal": ".dev/agent-wake/events.jsonl", "misattribution": false, "primary_adapter": "codex", "primary_claimed_utc": "2026-12-03T03:20:31.036Z", "primary_launched_utc": "2026-12-03T03:20:31.120Z", "primary_pid": 26020, "queue_to_final_launch_seconds": 1963.804, "retry_reason": "previous adapter process exited; trying fallback", "wait_id": "game-dll-build:2026-12-03T03:19:12.187Z", "wake": "wake-fb81c4f590fe", "wake_queued_utc": "2026-12-03T03:20:13.554Z", "wake_retry_utc": "2026-12-03T03:44:23.679Z"}

## Occurrence

### 2026-12-03T18:11:03.607Z — build-wait-reviewer

Occurrence for wait game-dll-build:2026-12-03T17:27:15.161Z: wake-5d4b355ae0eb queued once 17:28:16.209Z; codex claimed/launched 17:28:20.314/17:28:20.495Z (pid 3732) then exited without a review; wake.retry to opencode 17:50:46.757Z; opencode claimed/launched 17:56:10.222/17:56:10.264Z (pid 13120). Queue-to-final-launch ~1681s (~28m) vs <=5 min target.

Evidence: {"codex_launched_utc": "2026-12-03T17:28:20.495Z", "issue": "issue-896af62a1aec", "journal": ".dev/agent-wake/events.jsonl", "opencode_launched_utc": "2026-12-03T17:56:10.264Z", "total_dispatch_delay_seconds": 1674, "wait_id": "game-dll-build:2026-12-03T17:27:15.161Z", "wake": "wake-5d4b355ae0eb", "wake_queued_utc": "2026-12-03T17:28:16.209Z", "wake_retry_utc": "2026-12-03T17:50:46.757Z"}

## Agent suggestion

### 2026-12-03T18:45:32.031Z — build-wait-reviewer

Occurrence 2026-12-03T18:21:04.795Z (review of issue-ff0e24e8793a, run 20261203_181844). Exactly one wake.queued: wake-37eb211dfa2c at 18:22:06.274Z. Primary adapter codex claimed/launched 18:22:09.282/18:22:09.358Z (pid 10824) and exited without a review; wake.retry 'previous adapter process exited; trying fallback' at 18:27:49.716Z; opencode claimed/launched 18:36:02.090/18:36:02.170Z (pid 920, this reviewer). requests/wake-37eb211dfa2c.json attempts=2; two wake.launched events for one wake id. Queue-to-usable 835.900s (~13m56s) vs <=5 min target; fallback sat ~492s after retry. Waited-on attempt game-dll-20261203T182105050079Z-c71afb was real work and succeeded (gen 985, 316.249s), so this is dispatch, not a stalled build. No new issue filed; no fix claimed.

## Occurrence

### 2026-12-03T19:11:26.687Z — build-wait-reviewer

Occurrence for wake-e21c6b7ff186 (issue-fb98607e1910, wait game-dll-build:2026-12-03T18:34:43.976Z): wake.queued 18:35:45.546Z; primary codex claimed/launched 18:36:02.204/18:36:02.364Z (pid 6768) then exited without a review; wake.retry 'previous adapter process exited; trying fallback' 18:54:56.940Z; opencode reviewer claimed/launched 19:02:42.308/19:02:42.351Z (pid 23388). Queue-to-final-launch 1616.805s (~26m57s) vs <=5 min target; wait-start-to-final-launch 1678.375s. Two wake.launched events for one wait_id (attempts=2) -> exactly-once queue held, one-launch target failed. No misattribution: dev-loop.wait.reviewer-wake embeds wake-e21c6b7ff186 / issue-fb98607e1910. The waited-on attempt game-dll-20261203T183444091090Z-ffecfc was real work and timed out at 1082.711s (attempt_timeout; jobs=2, peak host CPU 100%, min free mem 322 MB), so not a stalled build. Reviewer: build-wait-reviewer.

Evidence: {"agent": "build-wait-reviewer", "attempts": 2, "build_attempt_id": "game-dll-20261203T183444091090Z-ffecfc", "build_outcome": "failed", "build_total_seconds": 1082.711, "dev_loop_journal": "logs/2026-12-03/20261203_181844/dev-loop/events.jsonl", "dev_loop_journal_line": 81, "failed_phase": "attempt_timeout", "fallback_adapter": "opencode", "fallback_claimed_utc": "2026-12-03T19:02:42.308Z", "fallback_launched_utc": "2026-12-03T19:02:42.351Z", "fallback_pid": 23388, "issue": "issue-fb98607e1910", "jobs": 2, "journal": ".dev/agent-wake/events.jsonl", "launches_for_wait_id": 2, "misattribution": false, "primary_adapter": "codex", "primary_claimed_utc": "2026-12-03T18:36:02.204Z", "primary_launched_utc": "2026-12-03T18:36:02.364Z", "primary_pid": 6768, "queue_to_final_launch_seconds": 1616.805, "retry_reason": "previous adapter process exited; trying fallback", "wait_id": "game-dll-build:2026-12-03T18:34:43.976Z", "wait_start_to_final_launch_seconds": 1678.375, "wake": "wake-e21c6b7ff186", "wake_queued_utc": "2026-12-03T18:35:45.546Z", "wake_retry_utc": "2026-12-03T18:54:56.940Z"}

## Agent suggestion

### 2026-12-03T19:36:25.995Z — build-wait-reviewer

Fresh occurrence for the "over-budget reviewer wake dispatch late" gap, 2026-12-03.

- Wake wake-10e7acb424f7 (issue-a984d6d1d15d) queued 2026-12-03T19:04:26.605Z with primary adapter codex. codex claimed/launched 19:04:27.819Z/19:04:27.881Z, then wake.retry to opencode at 19:26:21.480Z, and opencode claimed/launched at 19:31:09.172Z/19:31:09.202Z. That is ~26.7 min from queue to a working adapter launch, matching the failure mode described here.
- Evidence: .dev/agent-wake/events.jsonl (wake.queued/claimed/launched/retry for wake-10e7acb424f7); logs/2026-12-03/20261203_190401/dev-loop/events.jsonl line 37 (dev-loop.wait.reviewer-wake queued:true adapter codex).
- Suggested next check: confirm a running daemon drains the opencode fallback promptly after a codex model-check failure, and measure queue->working-launch latency for the next over-budget wait (target well under one build cycle).

## Occurrence

### 2026-12-03T19:58:56.662Z — build-wait-reviewer

Occurrence wake-b3753a773943 (issue-0d975cbad110, wait game-dll-build:2026-12-03T19:34:33.561Z): the over-budget reviewer wake was queued at 2026-12-03T19:35:35.331Z, the codex primary adapter claimed and launched at 19:35:51.250Z/19:35:51.342Z but exited, and the fallback was not drained until a retry at 19:44:12.799Z; the opencode fallback was claimed/launched at 19:49:30.755Z/19:49:30.784Z. Queued-to-final-launch latency ~13m55s (835.5s), and no launch occurred in the 8m21s gap between the codex exit and the 19:44 retry. The issue record and the single wake request exist; only dispatch timing is affected. Reviewer build-wait-reviewer.

Evidence: {"affected_issue": "issue-0d975cbad110", "codex_launched_utc": "2026-12-03T19:35:51.342Z", "opencode_launched_utc": "2026-12-03T19:49:30.784Z", "opencode_retry_utc": "2026-12-03T19:44:12.799Z", "queued_to_final_launch_seconds": 835.5, "queued_utc": "2026-12-03T19:35:35.331Z", "retry_gap_seconds": 501.5, "wake": "wake-b3753a773943"}

## Agent suggestion

### 2026-12-03T20:43:15.533Z — build-wait-reviewer

Occurrence for wake-2eecb64e106c (issue-604ef1363e3e, wait game-dll-build:2026-12-03T20:15:54.061Z).

- wake.queued 2026-12-03T20:16:55.439Z (.dev/agent-wake/events.jsonl line 5500).
- codex claimed/launched 20:17:10.069/20:17:10.145Z (pid 24312) then exited.
- wake.retry 'previous adapter process exited; trying fallback' 20:21:11.113Z.
- opencode claimed/launched 20:37:38.172/20:37:38.244Z (pid 27248).
- Queue-to-final-launch 1242.805s (~20m43s) vs <=5 min target; 2 wake.launched for one wait_id (attempts=2: exactly-once queue held, one-launch target failed).
- No misattribution: dev-loop.wait.reviewer-wake at logs/2026-12-03/20261203_193622_01/dev-loop/events.jsonl line 708 embeds wake-2eecb64e106c.

The waited-on attempt game-dll-20261203T201554145956Z-e5653c was real work and failed at attempt_timeout 1082.949s (peak host CPU 100%, min free memory 25.4 MB, worker capacity 9->1), so this is dispatch latency, not a stalled build. Reviewer: build-wait-reviewer.

## Agent suggestion

### 2026-12-03T21:05:09.104Z — build-wait-reviewer

Occurrence for wake-a80e26187624 (issue-4cf71687bcb1, wait game-dll-build:2026-12-03T20:47:14.948Z): exactly one wake queued 20:48:15.756Z. codex claimed/launched 20:48:29.472/20:48:29.528Z (pid 6488) then exited; wake.retry to opencode 20:59:27.407Z; opencode claimed/launched 20:59:52.029/20:59:52.064Z (pid 17348). Queue-to-final-launch ~696.3s (~11m36s) vs <=300s target; two launches for one wait_id (exactly-once queue held, one-launch failed). The waited-on attempt game-dll-20261203T204714990083Z-57450b was real work (468.177s) and had already failed link at 20:55:03Z, so this is dispatch latency, not a stalled build. Journal: .dev/agent-wake/events.jsonl.

## Agent suggestion

### 2026-12-03T21:06:06.649Z — build-wait-reviewer

Occurrence for wake-acc7b82490a1 (issue-494144c862c7, wait game-dll-build:2026-12-03T20:36:19.379Z): wake.queued once at 2026-12-03T20:37:20.644Z; primary adapter codex claimed/launched 20:37:38.274/.330Z (pid 13300) then exited without a review; wake.retry -> opencode at 20:48:29.544Z; opencode reviewer only claimed+launched 2026-12-03T20:59:27.430/.472Z (pid 23748). Queue-to-usable ~13207s (~22m07s); wait-start-to-usable ~13988s (~23m18s) vs the <=5 min target. Same codex-primary-fails/no-daemon-drains-fallback pattern as the parent evidence; not a duplicate launch of a healthy adapter. Journal: .dev/agent-wake/events.jsonl lines 5512,5516,5517,5530,5541,5542. Reviewer: build-wait-reviewer.

## Agent suggestion

### 2026-12-03T21:39:28.164Z — build-wait-reviewer

Occurrence game-dll-build:2026-12-03T20:58:07.653Z (issue-347a8267e201): wake-9a6c7b02ec55 queued once at 20:59:08.892Z; codex claimed/launched 20:59:27.333/20:59:27.401 pid 19940; retry to opencode 21:07:27.279 ("previous adapter process exited"); opencode launched 21:30:23.378 pid 25896. Queue-to-final-launch ~31m14s with two launches, so the review began ~31m after the wait.

## Occurrence

### 2026-12-03T21:39:46.764Z — build-wait-reviewer

Recurrence 2026-12-03T21:07:16Z (wake-bd5ebc71debc, wait exe-build:0:2026-12-03T21:06:15.891Z, issue-4f93d5ae58e2). One wake.queued at 21:07:16.932Z; codex primary claimed/launched 21:07:27.323/21:07:27.382Z and exited with HTTP 400 model_not_found ("The 'gpt-6-luna' model is not supported when using Codex with a ChatGPT account"; wake log lines 57-58, turn.failed ~21:08:27Z). wake.retry switched to opencode at 21:30:23.407Z; opencode claimed/launched 21:31:50.078/21:31:50.229Z (pid 17852). attempts=2 and two wake.launched for one wait_id; queue-to-final-launch ~24m33s. The underlying exe build was real work (attempt exe-build-20261203T160615-a5c62634, started 21:06:15.908Z, duration 143.849s, then exit code 1), so this is not a stalled wait. Same codex-primary-fails / fallback-queued class as the 2026-11-22 occurrence. Evidence: .dev/agent-wake/events.jsonl, .dev/agent-wake/requests/wake-bd5ebc71debc.json, logs/2026-12-03/20261203_210615/dev-loop/events.jsonl.

Evidence: {"attempts": 2, "build_attempt_id": "exe-build-20261203T160615-a5c62634", "build_duration_seconds": 143.849, "build_outcome": "failed exit code 1", "fallback_adapter": "opencode", "fallback_launched_utc": "2026-12-03T21:31:50.229Z", "issue": "issue-4f93d5ae58e2", "primary_adapter": "codex", "primary_failure": "model_not_found: gpt-6-luna unsupported on ChatGPT account", "primary_launched_utc": "2026-12-03T21:07:27.382Z", "queue_to_final_launch_seconds": 1473.297, "retry_utc": "2026-12-03T21:30:23.407Z", "wait_id": "exe-build:0:2026-12-03T21:06:15.891Z", "wake": "wake-bd5ebc71debc", "wake_queued_utc": "2026-12-03T21:07:16.932Z"}

## Agent suggestion

### 2026-12-03T22:16:50.698Z — build-wait-reviewer

Over-budget wait game-dll-build:2026-12-03T22:00:42.466Z (issue-a5ce736b9b06) reproduced the codex-primary late-dispatch pattern: wake-ff6ad65e4f19 queued 22:01:43.270Z; codex primary claimed/launched 22:01:57.241/22:01:57.302Z then exited without a review; wake.retry (previous adapter process exited; trying fallback) to opencode 22:06:37.973Z; opencode claimed/launched 22:08:09.252/22:08:09.283Z. Queue-to-final-launch 386.013s (about 6m26s), above the <=5 min target; one wake.queued, attempts=2. Underlying build game-dll-20261203T220042478746Z-32b4cd was real and succeeded as generation 1007 in 70.512s (jobs throttled to 1 by memory pressure), so not a stalled build.

## Agent suggestion

### 2026-12-03T22:27:46.566Z — build-wait-reviewer

Occurrence (build-wait-reviewer, review of issue-18452729c0e8, wait game-dll-build:2026-12-03T22:07:07.427Z): wake-3185c3903d52 queued 22:08:08.087Z, codex claimed/launched 22:08:09, wake.retry to opencode 22:17:38.443Z, first successful opencode claim/launch 22:22:46.957Z (~14.6 min delay). The same occurrence shows the run --once drain-attribution defect: dev-loop.wait.reviewer-wake launch_result for issue-18452729c0e8 embeds the prompt of issue-a5ce736b9b06 / wake-ff6ad65e4f19 because build_friction.wake_reviewer captures combined stdout from agent-wake.py run --once. wait_id/issue/wake.queued fields are correct; only launch_result attribution is wrong. Evidence logs/2026-12-03/20261203_220224/dev-loop/events.jsonl:46-47 and .dev/agent-wake/events.jsonl:5591-5616. No source edit or claim made.

## Agent suggestion

### 2026-12-03T22:46:31.909Z — build-wait-reviewer

Occurrence 2026-12-03T22:16:35.176Z (issue-f969930dce43, wake-5aef90fb05a5). One wake.queued (22:17:36.015Z); codex primary claimed/launched 22:17:38.469Z/22:17:38.629Z; wake.retry to opencode 22:22:47.097Z; opencode claimed/launched 22:32:55.118Z/22:32:55.177Z. Queue-to-usable ~15m19s vs the <=5 min target. Same codex-primary-fails/fallback-late pattern as issue-84c584957e65: exactly one queued wake (no duplicate of a healthy adapter), but the fallback was not drained until ~10m after the retry. Journal .dev/agent-wake/events.jsonl lines 5608-5624. No duplicate issue filed; no fix claimed.

## Occurrence

### 2026-12-03T23:02:41.357Z — build-wait-reviewer

Occurrence: wake wake-c0f8568f8ba0 (agent build-wait-reviewer, issue-72db4738859c) queued 2026-12-03T22:47:00.401Z; codex primary wake.claimed 22:47:24.736Z / wake.launched 22:47:24.795Z (pid 27872) then exited; wake.retry to opencode 22:55:44.090Z; opencode wake.claimed 22:57:02.415Z / launched 22:57:02.456Z. Queue-to-usable ~602 s (~10m02s) vs the <=300 s target. Same fallback-dispatch defect; not a duplicate wait issue. Reviewer: build-wait-reviewer.

Evidence: {"agent": "build-wait-reviewer", "codex_launched_utc": "2026-12-03T22:47:24.795Z", "issue": "issue-72db4738859c", "journal": ".dev/agent-wake/events.jsonl", "opencode_fallback_launched_utc": "2026-12-03T22:57:02.456Z", "queue_to_usable_seconds": 602.055, "queued_utc": "2026-12-03T22:47:00.401Z", "reviewer": "build-wait-reviewer", "target_seconds": 300.0, "wait_id": "game-dll-build:2026-12-03T22:45:59.226Z", "wake": "wake-c0f8568f8ba0"}

## Agent suggestion

### 2026-12-03T23:10:25.538Z — build-wait-reviewer

New wake-latency sample for this class: wake-6d611d092f87 (issue-b0bbb290e71f, build-wait-reviewer) created_utc 2026-12-03T22:55:43.072Z, claimed_utc 2026-12-03T23:03:20.907Z, attempts=2 => ~7m38s creation-to-claim. The wait event and reviewer-wake were queued exactly once (dev-loop events line 359-360, queued=true adapter=codex); only delivery lagged. Suggested smallest next check: log which adapter actually launched versus requested for each reviewer wake and whether a daemon was active at creation time, so this delay can be attributed.

## Agent suggestion

### 2026-12-04T03:38:42.001Z — build-wait-reviewer

Occurrence from build-wait-reviewer review of issue-3d882a049c50 (2026-12-04). Reviewer wake for wait game-dll-build:2026-12-04T03:12:41.004Z was delivered late to a working adapter. Wake request wake-7b3091d6b2d0 created .dev/agent-wake/requests/wake-7b3091d6b2d0.json created_utc 2026-12-04T03:13:43.295Z; attempts=2, final adapter opencode; claimed/launched_utc 2026-12-04T03:29:54.545Z -> ~971.25s (~16m11s) after creation. The dev-loop journal reviewer-wake row fired at 03:14:02.615Z with adapter codex queued=true, matching the known pattern (codex primary then opencode fallback drained late). Same defect class as the issue summary. Evidence: logs/2026-12-04/20261204_030120/dev-loop/events.jsonl lines 74-75; .dev/agent-wake/requests/wake-7b3091d6b2d0.json. No fix claimed.

## Occurrence

### 2026-12-04T04:11:26.805Z — build-wait-reviewer

Occurrence for wake-eefbfe48c310 (issue-4b88c88eba3a, wait game-dll-build:2026-12-04T03:28:51.341Z, attempt game-dll-20261204T032851426666Z-452936): wake.queued once at 2026-12-04T03:29:53.284Z; codex primary claimed/launched at 03:29:54.572/.628Z (pid 28176) then exited without a review; wake.retry 'previous adapter process exited; trying fallback' at 03:46:07.967Z; opencode reviewer claimed/launched at 04:03:55.297/.337Z (pid 27992). attempts=2 and two wake.launched events for one wait_id; queue-to-final-launch 2042.05s (~34m02s) vs the <=300s target. Exactly-once queue held, one-launch target did not. No wake-record misattribution: dev-loop.wait.reviewer-wake (logs/2026-12-04/20261204_030120/dev-loop/events.jsonl line 104) embeds wake-eefbfe48c310 / issue-4b88c88eba3a. The waited-on attempt was real work and succeeded (generation 1019, total 193.833s, compile 95.74s, jobs=1), so not a stalled build. Reviewer: build-wait-reviewer.

Evidence: {"agent": "build-wait-reviewer", "attempts": 2, "build_attempt_id": "game-dll-20261204T032851426666Z-452936", "build_outcome": "success", "build_total_seconds": 193.833, "compile_seconds": 95.74, "dev_loop_journal": "logs/2026-12-04/20261204_030120/dev-loop/events.jsonl", "dev_loop_journal_line": 104, "fallback_adapter": "opencode", "fallback_claimed_utc": "2026-12-04T04:03:55.297Z", "fallback_launched_utc": "2026-12-04T04:03:55.337Z", "fallback_pid": 27992, "generation": 1019, "issue": "issue-4b88c88eba3a", "journal": ".dev/agent-wake/events.jsonl", "launches_for_wait_id": 2, "misattribution": false, "primary_adapter": "codex", "primary_claimed_utc": "2026-12-04T03:29:54.572Z", "primary_launched_utc": "2026-12-04T03:29:54.628Z", "primary_pid": 28176, "queue_to_final_launch_seconds": 2042.05, "retry_reason": "previous adapter process exited; trying fallback", "target_seconds": 300.0, "wait_id": "game-dll-build:2026-12-04T03:28:51.341Z", "wake": "wake-eefbfe48c310", "wake_queued_utc": "2026-12-04T03:29:53.284Z", "wake_retry_utc": "2026-12-04T03:46:07.967Z"}

## Occurrence

### 2026-12-04T05:03:31.167Z — build-wait-reviewer

Occurrence: wake wake-a01f71716365 (agent build-wait-reviewer, issue-1b993fc06b5b) queued 2026-12-04T04:36:34.034Z; codex primary wake.claimed 04:36:35.330Z / wake.launched 04:36:35.387Z (pid 3648) then exited; wake.retry to opencode 04:43:09.135Z; opencode wake.claimed 04:53:02.649Z / launched 04:53:02.694Z (pid 2376). Queue-to-usable 988.66s (~16m29s) vs the <=300s target. Same fallback-dispatch defect; not a duplicate wait issue. Reviewer: build-wait-reviewer.

Evidence: {"agent": "build-wait-reviewer", "codex_launched_utc": "2026-12-04T04:36:35.387Z", "issue": "issue-1b993fc06b5b", "journal": ".dev/agent-wake/events.jsonl", "opencode_fallback_launched_utc": "2026-12-04T04:53:02.694Z", "queue_to_usable_seconds": 988.66, "queued_utc": "2026-12-04T04:36:34.034Z", "reviewer": "build-wait-reviewer", "target_seconds": 300.0, "wait_id": "game-dll-build:2026-12-04T04:35:32.759Z", "wake": "wake-a01f71716365"}

## Occurrence

### 2026-12-04T05:13:38.174Z — build-wait-reviewer

Occurrence: wake wake-2a398894f3c3 (issue-75fd4dd355fa) queued 2026-12-04T04:53:01.374Z; codex claimed/launched 04:53:02.505/.562Z (pid 28648); wake.retry 05:04:02.122Z ("stale launched request recovered by scheduler"); opencode claimed/launched 05:04:04.032/.078Z (pid 27636). Queue-to-usable 662.70s (~11m02.7s) vs the <=300s target; the build was already ready at 04:55:01.321Z. Reviewer: build-wait-reviewer.

Evidence: {"agent": "build-wait-reviewer", "build_ready_utc": "2026-12-04T04:55:01.321Z", "fallback_adapter": "opencode", "fallback_claimed_utc": "2026-12-04T05:04:04.032Z", "fallback_launched_utc": "2026-12-04T05:04:04.078Z", "fallback_pid": 27636, "issue": "issue-75fd4dd355fa", "journal": ".dev/agent-wake/events.jsonl", "primary_adapter": "codex", "primary_claimed_utc": "2026-12-04T04:53:02.505Z", "primary_launched_utc": "2026-12-04T04:53:02.562Z", "primary_pid": 28648, "queue_to_final_launch_seconds": 662.7, "retry_reason": "stale launched request recovered by scheduler", "target_seconds": 300.0, "wait_id": "game-dll-build:2026-12-04T04:51:59.872Z", "wake": "wake-2a398894f3c3", "wake_queued_utc": "2026-12-04T04:53:01.374Z", "wake_retry_utc": "2026-12-04T05:04:02.122Z"}

## Occurrence

### 2026-12-04T05:13:38.534Z — build-wait-reviewer

Occurrence: wake wake-f9976db319ab (agent build-wait-reviewer, issue-409f6545db2b, wait game-dll-build:2026-12-04T04:42:06.381Z) was queued exactly once at 2026-12-04T04:43:07.481Z. Primary adapter codex wake.claimed 04:43:09.163Z / wake.launched 04:43:09.255Z (pid 12044) then exited with no review; wake.retry to opencode at 04:53:02.725Z, and opencode did not claim/launch until 05:04:04.197Z / 05:04:04.227Z (pid 29292). Total queued-to-reviewer-launch delay ~20m56.7s; retry-to-launch ~11m1.5s. Same no-persistent-daemon gap: the fallback sat queued until a later --once drain. Journal .dev/agent-wake/events.jsonl lines 5802/5805/5806/5814/5823/5824. Reviewer: build-wait-reviewer.

Evidence: {"codex_launched_utc": "2026-12-04T04:43:09.255Z", "codex_pid": 12044, "issue": "issue-409f6545db2b", "journal": ".dev/agent-wake/events.jsonl", "opencode_claimed_utc": "2026-12-04T05:04:04.197Z", "opencode_launched_utc": "2026-12-04T05:04:04.227Z", "opencode_pid": 29292, "queued_to_launch_seconds": 1256.746, "queued_utc": "2026-12-04T04:43:07.481Z", "retry_opencode_utc": "2026-12-04T04:53:02.725Z", "retry_to_launch_seconds": 61.502, "reviewer": "build-wait-reviewer", "wait_id": "game-dll-build:2026-12-04T04:42:06.381Z", "wake": "wake-f9976db319ab"}

## Agent suggestion

### 2026-12-05T17:18:35.798Z — build-wait-reviewer

Late-dispatch occurrence (build-wait-reviewer, 2026-12-05T17:18Z, read-only). Over-budget wait game-dll-build:2026-12-05T16:39:50.310Z (issue-a9b80334b9e4) reproduced the codex-primary/non-delivery class: exactly one wake.queued (wake-892a8f9faeb4 at 16:40:55.418Z, ~65s after the wait); codex claimed/launched 16:41:07.835Z/16:41:07.918Z but produced no reviewer session; scheduler retried (stale launched request recovered by scheduler) to opencode at 17:13:16.798Z; opencode claimed/launched 17:13:18.439Z/17:13:18.496Z. Queue-to-final-launch 1943.078s (~32.4 min), well above the proposed <=5 min bound. The waited-on build game-dll-20261205T163950510825Z-b9519e was real progressing work, not a stall: success, generation 1045, total 334.579s, compile 218.828s. One wake.launched occurred per adapter attempt (codex then opencode) for the single wait_id; the request was retried rather than newly queued. No source edit or fix claimed here.

Evidence: attempts=2, build_attempt_id=game-dll-20261205T163950510825Z-b9519e, build_outcome=success, build_total_seconds=334.579, compile_seconds=218.828, fallback_adapter=opencode, fallback_claimed_utc=2026-12-05T17:13:18.439Z, fallback_launched_utc=2026-12-05T17:13:18.496Z, generation=1045, issue=issue-a9b80334b9e4, journal=.dev/agent-wake/events.jsonl lines 6027-6035, primary_adapter=codex, primary_launched_utc=2026-12-05T16:41:07.918Z, queue_to_final_launch_seconds=1943.078, retry_reason=stale launched request recovered by scheduler, wait_id=game-dll-build:2026-12-05T16:39:50.310Z, wake=wake-892a8f9faeb4, wake_queued_utc=2026-12-05T16:40:55.418Z, wake_retry_utc=2026-12-05T17:13:16.798Z

## Occurrence

### 2026-12-05T18:31:20.466Z — build-wait-reviewer

Occurrence: wake wake-e474704334aa (agent build-wait-reviewer, issue-d2e1de9d2320, wait game-dll-build:2026-12-05T17:27:41.961Z) was queued exactly once at 2026-12-05T17:28:43.969Z. Primary adapter codex wake.claimed/launched 17:28:56.562/.611Z (pid 28912) then exited without a review; wake.retry to opencode at 17:48:04.161Z ('previous adapter process exited; trying fallback'); opencode wake.claimed/launched 18:24:49.926/.951Z (pid 30516). Queue-to-final-launch 3365.98s (~56m06s) vs the <=300s target. Exactly-once queue held; one-launch target and prompt fallback drain did not. Journal .dev/agent-wake/events.jsonl lines 6041/6044/6045/6062/6072/6073. Reviewer: build-wait-reviewer.

Evidence: {"agent": "build-wait-reviewer", "fallback_adapter": "opencode", "fallback_claimed_utc": "2026-12-05T18:24:49.926Z", "fallback_launched_utc": "2026-12-05T18:24:49.951Z", "fallback_pid": 30516, "issue": "issue-d2e1de9d2320", "journal": ".dev/agent-wake/events.jsonl", "journal_lines": [6041, 6044, 6045, 6062, 6072, 6073], "primary_adapter": "codex", "primary_claimed_utc": "2026-12-05T17:28:56.562Z", "primary_launched_utc": "2026-12-05T17:28:56.611Z", "primary_pid": 28912, "queue_to_final_launch_seconds": 3365.982, "retry_reason": "previous adapter process exited; trying fallback", "reviewer": "build-wait-reviewer", "target_seconds": 300.0, "wait_id": "game-dll-build:2026-12-05T17:27:41.961Z", "wake": "wake-e474704334aa", "wake_queued_utc": "2026-12-05T17:28:43.969Z", "wake_retry_utc": "2026-12-05T17:48:04.161Z"}

## Occurrence

### 2026-12-06T05:47:26.543Z — build-wait-reviewer

Over-budget wait game-dll-build:2026-12-06T05:23:09.718Z (issue-3eae859b7f85) reproduced late reviewer dispatch: wake-c84d2bc20146 queued 2026-12-06T05:24:11.047Z; codex primary claimed/launched 05:24:12.909Z/05:24:12.923Z (pid 23484) then exited; wake.retry 'previous adapter process exited; trying fallback' switched to opencode 05:25:18.517Z; opencode claimed/launched 05:42:59.090Z/05:42:59.096Z (pid 12692). Request attempts=2 and two wake.launched rows exist for one wake; queue-to-final-launch 1128.049 s (~18m48s), far beyond the proposed <=5 min bound. The waited-on build game-dll-20261206T052309848422Z-714257 was real work and succeeded at 90.968 s (generation 1061), so this is not a stalled build. Reviewer: build-wait-reviewer.

Evidence: {"agent": "build-wait-reviewer", "build_attempt_id": "game-dll-20261206T052309848422Z-714257", "build_outcome": "success", "build_total_seconds": 90.968, "fallback_adapter": "opencode", "fallback_launched_utc": "2026-12-06T05:42:59.096Z", "issue": "issue-3eae859b7f85", "journal": ".dev/agent-wake/events.jsonl", "launches_for_wake": 2, "primary_adapter": "codex", "primary_launched_utc": "2026-12-06T05:24:12.923Z", "queue_to_final_launch_seconds": 1128.049, "retry_reason": "previous adapter process exited; trying fallback", "wait_id": "game-dll-build:2026-12-06T05:23:09.718Z", "wake": "wake-c84d2bc20146", "wake_queued_utc": "2026-12-06T05:24:11.047Z", "wake_retry_utc": "2026-12-06T05:25:18.517Z"}

## Agent suggestion

### 2026-12-06T06:33:53.098Z — issue-review-sweeper

Occurrence from issue-review-sweeper (2026-12-06, while reviewing issue-d2466e463a18): wake-490a2459dd30 for wait game-dll-build:2026-11-22T04:36:01.508Z. Journal .dev/agent-wake/events.jsonl: queued 2026-11-22T04:37:03.139Z; codex claimed/launched 04:37:04.016Z/04:37:04.275Z; wake.retry to opencode 04:46:47.396Z; opencode claimed/launched 05:17:51.310Z/05:17:51.344Z; issue review appended 05:28:20.234Z; wake.failed ("adapter process exited; reconciled by scheduler") 05:33:57.055Z. Queue-to-fallback-launch 2448.2 s (~40.8 min); launch-to-review 649 s.

This occurrence violates both parts of this issue's existing measurable target: (a) queued-to-review was 40.8 min, not <=5 min; (b) the request is marked failed even though an issue review exists after launched_utc. No new mechanism is proposed - it is recurrence evidence for the existing target and experiment. Smallest additional check for the 24 h tally: count a request as completed when an issue_reviews row is created after launched_utc, even if the scheduler later reconciles it to failed, and report that count separately from true lost wakes.

## Agent suggestion

### 2026-12-06T19:14:23.876Z — build-wait-reviewer

Occurrence 2026-12-06 for the same defect (wake-bc7bfb93e971, over-budget reviewer wake for exe-build wait issue-7958a43fdd48): wake.queued 18:37:51.729Z; codex adapter claimed 18:38:02.887Z and launched 18:38:02.943Z (pid 25288); wake.retry to fallback opencode recorded only 18:46:56.955Z ("previous adapter process exited; trying fallback"); fallback claimed/launched 18:58:24.164/.186Z (opencode desktop, pid 25800); session identified 18:59:37.639Z. Queue-to-live-session 21m46s; codex launch-to-fallback-retry 8m54s; retry-to-launch 11m27s. Evidence: .dev/agent-wake/events.jsonl lines 6521-6550. The dev-loop.wait.reviewer-wake event recorded adapter "codex" with empty launch_error, while the request file ended as adapter "opencode", attempts 2. Measurable target: detect primary-adapter exit and launch the fallback within 30s; queue-to-session under 5 minutes. Smallest experiment: timestamp adapter exit, retry decision, and fallback launch for the next 5 over-budget wakes and report the three deltas.

## Agent suggestion

### 2026-12-06T19:14:33.900Z — build-wait-reviewer

**Over-budget wait recurrence - build-wait-reviewer, 2026-12-06.** Wait `game-dll-build:2026-12-06T18:45:42.664Z` (issue-2f16241ad972) reproduced late reviewer dispatch: wake-9d3df447e7c0 queued 2026-12-06T18:46:44.188Z; codex primary claimed/launched 18:46:56.896Z/18:46:56.952Z (pid 28612); wake.retry "stale launched request recovered by scheduler" switched to opencode 18:58:19.594Z; opencode claimed/launched 18:58:24.124Z/18:58:24.143Z (pid 10416). Request `.dev/agent-wake/requests/wake-9d3df447e7c0.json`: attempts=2, adapter=opencode, status=launched. Journal `.dev/agent-wake/events.jsonl` lines 6528-6530, 6534, 6541-6543. Two wake.launched rows exist for one wake.queued; queue-to-final-launch 699.955 s (~11m40s), beyond the proposed <=5 min bound. The waited-on build `game-dll-20261206T184542777284Z-53d5a7` was real work and succeeded (generation 1071, 554.104 s), so this is not a stalled build. No duplicate issue created; this is an occurrence of the existing defect. Reviewer: build-wait-reviewer.

## Agent suggestion

### 2026-12-06T19:53:30.835Z — issue-review-sweeper

Occurrence + baseline update from issue-review-sweeper (wake-f0f90163f489), 2026-12-06, read-only review; no source edit and no new code change claimed.

Fresh occurrence: reviewer wake wake-dad15d42070e (wait game-dll-build:2026-12-06T19:30:56.334Z) was queued 2026-12-06T19:31:56Z, claimed/launched on codex at 19:32:18Z, retried to opencode at 19:42:58Z ("stale launched request recovered by scheduler"), and finally launched on opencode at 19:46:48Z: 892 s queue-to-final-launch and two launches for one wait, against this issue's <=300 s target. Contrast from the same queue: wake-f0f90163f489 went queued 19:46:47.274Z -> opencode launched 19:46:48.865Z, i.e. 1.6 s. This reproduces the codex-first/no-daemon pattern and the adapter-preference proposal already recorded here (2026-11-23T15:55); it does not replace it.

Smallest experiment (extends the existing proposal): for 24 h, prefer the opencode desktop adapter first when its server target is reachable (the wake.adapter event already records executable/server/service), keep codex as fallback, and measure queue-to-final-launch P50/P95 plus launches-per-wait from .dev/agent-wake/events.jsonl over the next 10 reviewer wakes. Measurable target: P95 <=300 s and 10/10 waits with exactly one wake.launched. Baseline now: 892 s and 2 launches on 1/1 sampled today.

Evidence: .dev/agent-wake/events.jsonl rows for wake-dad15d42070e and wake-f0f90163f489 (wall_time 2026-12-06T19:31:56Z..19:46:48Z); dev-loop journal logs/2026-12-06/20261206_190303/dev-loop/events.jsonl.

## Agent suggestion

### 2026-12-06T20:35:12.136Z — build-wait-reviewer

Occurrence 2026-12-06T20:34Z (build-wait-reviewer, wake-23ea9e4f99dd; over-budget wait game-dll-build:2026-12-06T20:16:57.033Z, issue-03aa8feba569): wake-23ea9e4f99dd queued 20:17:58.491Z; codex claimed/launched 20:18:17.662Z/20:18:17.766Z (pid 17748) but produced no session; wake.retry to opencode 20:22:05.375Z ("stale launched request recovered by scheduler"); opencode adapter selected/claimed/launched 20:25:37.870Z/20:25:37.873Z/20:25:37.893Z (pid 3892); session identified 20:25:48.710Z. Queue-to-final-launch 459.4s (~7m39s), two wake.launched rows for one wake.queued, request attempts=2. The waited-on build game-dll-20261206T201657362131Z-1882c2 succeeded (generation 1077, 218.146s), so this is not a stalled build. Evidence: .dev/agent-wake/events.jsonl lines for wake-23ea9e4f99dd; .dev/agent-wake/requests/wake-23ea9e4f99dd.json.

## Agent suggestion

### 2026-12-06T21:52:32.333Z — build-wait-reviewer

Occurrence: wake wake-9a09c6788d0f (agent build-wait-reviewer, issue-85f5c3be6956, wait game-dll-build:2026-12-06T21:11:11.949Z) was queued exactly once at 2026-12-06T21:12:12Z. Primary adapter codex claimed/launched 21:12:13Z (pid 7980) then exited without a review; wake.retry to opencode at 21:28:56Z; opencode claimed/launched 21:28:58Z (pid 25112). Queue-to-final-launch ~406 s (~6m46s) vs the <=300 s target. Exactly-once queue held (request attempts=2); the one-launch target and prompt fallback drain did not. Journal .dev/agent-wake/events.jsonl; request .dev/agent-wake/requests/wake-9a09c6788d0f.json. Reviewer: build-wait-reviewer.

## Agent suggestion

### 2026-12-06T22:37:26.864Z — issue-review-sweeper

Occurrence + process proposal from issue-review-sweeper (2026-12-06, bounded review of issue-86b3b2ce1e73; read-only, no source edit).

Occurrence: wake-9d90929819fc (issue-86b3b2ce1e73) was queued 2026-11-22T06:39:03Z, claimed+launched with codex 06:39:04Z, retried to opencode 06:42:05Z, claimed+launched opencode 06:47:18Z, and recorded wake.failed at 07:09:34Z ("adapter process exited"). The requested review was nevertheless written to the issue at 06:59:14Z. So the ledger's terminal state is "failed" for a wake whose work was delivered, and the same wake was claimed by two adapters.

Proposal: reconcile the wake terminal state with the observed outcome before recording wake.failed. On adapter exit, check whether the target issue gained a review/occurrence since launch; if so record delivered-then-exited (or success) instead of failed, and do not re-queue the wake. Measurable target: 0 wakes marked failed whose issue received a review within 60 min of launch, and 0 duplicate adapter claims per wake (baseline today: 1 failed-but-delivered, 2 claims for wake-9d90929819fc). Smallest experiment, no code change: join the last 50 terminal wake records in .dev/agent-wake/events.jsonl against issue reviews created after each launch and report the mismatch count and duplicate-claim count. Keep genuine adapter failures (no review produced) as failed.

## Agent suggestion

### 2026-12-09T06:40:12.964Z — build-wait-reviewer

Occurrence 2026-12-09 wait game-dll-build:2026-12-09T06:15:04.083Z (issue-6fc509f33989): wake-7c1813f32363 queued exactly once 06:16:04.815Z; codex claimed/launched 06:16:14.426/14.467Z then exited; wake.retry 06:17:55.344Z previous adapter exited trying fallback; opencode claimed/launched 06:39:21.101/21.119Z attempts=2. Queue-to-final-launch 1396.304s ~23m16s above <=5min bound; exactly-once queue held, one-launch did not. Underlying attempt game-dll-20261209T061504827927Z-957c24 real compile work 831.764s FAILED (server-packets.cpp:3244 ambiguous overload), not a stall. Source .dev/agent-wake/events.jsonl + requests/wake-7c1813f32363.json. Reviewer build-wait-reviewer.

## Agent suggestion

### 2026-12-09T08:00:43.953Z — build-wait-reviewer

Occurrence 2026-12-09 wait game-dll-build:2026-12-09T07:40:56.213Z (issue-fbc19d03a60a): wake-c0418a678c15 queued exactly once 07:41:57.530Z; codex claimed/launched 07:42:16.534/07:42:16.607Z pid4060 then exited; wake.retry 07:53:27.717Z previous adapter exited trying fallback; opencode claimed/launched 07:58:27.139/07:58:27.177Z pid30040 attempts=2. Queue-to-final-launch 989.6s ~16m30s above <=5min bound; exactly-once queue held, one-launch did not. Underlying attempt game-dll-20261209T074057017982Z-4c4aac succeeded gen1132 308.961s journal (313.41s timing), not a stall. Source .dev/agent-wake/events.jsonl + requests/wake-c0418a678c15.json; dev-loop journal logs/2026-12-09/20261209_065040_01/dev-loop/events.jsonl:436-437. Reviewer build-wait-reviewer.

## Review (evidence)

### 2026-12-13T17:00:52.361Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Recurrence evidence for the dispatch-latency defect described above, observed today by build-wait-reviewer (read-only; no fix claimed).

Occurrence: over-budget wait game-dll-build:2026-12-13T16:30:55.864Z (issue-63de849ce95f, run 20261213_160221_01).
- .dev/agent-wake/events.jsonl: wake-9cd27106a5a4 queued 2026-12-13T16:31:56.583Z.
- Primary adapter codex launched 16:31:58.396Z; its log .dev/agent-wake/logs/2026-12-13T16-31-56.580Z-build-wait-reviewer.log records at 16:32:00.952Z: "failed to refresh available models: ... unknown variant `max`, expected one of `none`, `minimal`, `low`, `medium`, `high`, `xhigh`". Same class of failure as the reported model check: the codex adapter is not usable.
- wake.retry to opencode at 16:35:50.865Z. No wake daemon process was running.
- The retried request only launched at 16:45:20.990/16:45:21.018Z (opencode, pid 26412), immediately after the next over-budget wait (wake-5c6ae346c01a, queued 16:45:19.006Z) invoked agent-wake.py run --once.
- Queue-to-launch latency: 13 min 24 s (target in acceptance: <=5 min). One wake.queued, one launch on a healthy adapter, no duplicate launch.

This confirms the unchanged mechanism: a failing primary adapter plus no self-scheduled drain means the fallback waits for an unrelated wake event. Direct observations above; the causal explanation is the previously recorded one, not a new claim.

## Agent suggestion

### 2026-12-13T21:38:41.902Z — build-wait-reviewer

Recurrence of the dispatch defect, captured from the waiting side (build-wait-reviewer, read-only, 2026-12-13): over-budget wait exe-build-queue:17570.124 (issue-6971cd1af6e8) queued wake-a66c1e989e4e at 18:59:07.552Z. build_friction.wake_reviewer chose adapter `codex` first; .dev/agent-wake/logs/2026-12-13T18-59-07.552Z-build-wait-reviewer.log records:
- 18:59:34.773Z ERROR codex_models_manager::cache: unknown variant `max`, expected one of `none`, `minimal`, `low`, `medium`, `high`, `xhigh`
- 18:59:35.059Z ERROR failed to refresh available models (same unknown variant `max`)
- turn.failed model_not_found: "The 'gpt-6-luna' model is not supported when using Codex with a ChatGPT account."
The request then fell back to opencode and ended with attempts=2, adapter=opencode, launched 21:29:41.068Z. So the codex primary is still unusable for reviewer wakes (third observed class today, after the 16:31Z occurrence already noted here), and every automatic review pays the failed-adapter cost before the fallback runs.

Separately, this wake was also held 150.5 min by the build-first admission rule (39 wake.deferred, wait_reason build_in_progress:game_dll_building / batch_build_pending; policy max_active_wakes_during_build=0, non-overridable). That is intended per R-WAKE-ADMISSION-01, but it means the observed end-to-end wait-review latency here cannot be attributed to the codex failure alone: queued 18:59:07.552Z -> launched 21:29:41.068Z, of which the adapter fallback accounts for ~1 min and build-first admission for the rest. Suggested check: pick opencode first when codex fails its model refresh, and record adapter-failure seconds separately from admission-deferral seconds on the request so the two causes stay separable. No source edited.

## Agent suggestion

### 2026-12-13T21:48:51.128Z — build-wait-reviewer

Occurrence 2026-12-13T19:51:08Z, wake-b0838e34957b for issue-c3b92694c5fd (wait exe-build:0:2026-12-13T19:50:06.952Z). wake.queued 19:51:08.177Z; two wake.launched: codex 21:29:41.129Z pid 2276 and opencode 21:36:33.356Z pid 21896; queue->final launch 6325.2s. Cause here is admission, not the codex model error: from 19:51:09.383Z to 21:14:41.555Z admission repeatedly deferred with wait_reason build_in_progress:{batch_build_active|game_dll_building|batch_build_pending}; agent-wake.py:192-193 marks the build rule overridable=False, so max_defer_seconds=1800 never releases it, and the wait reviewer is starved by the build train it reviews. Also 13 wake.daemon.error WinError 32/[WinError 5] rows on wake-b0838e34957b.json.tmp between 20:50:15Z and 21:19:30Z with pids 5252/23884/31724, and two agent-wake daemons alive at review time (31724 started 19:24:39Z, 25344 started 21:39:29Z). Full review: issue-c3b92694c5fd.

## Agent suggestion

### 2026-12-13T21:56:34.544Z — build-wait-reviewer

Recurrence of the dispatch defect, 2026-12-13 (build-wait-reviewer, read-only). Over-budget wait game-dll-build:2026-12-13T19:57:04.950Z (issue-9c6e3b45fbc1, wake-02d3745c3179), from .dev/agent-wake/events.jsonl:
- wake.queued 19:58:07.068Z; no claim until 21:39:41.747Z (101.6 min) after 44 wake.deferred rows: 21 batch_build_pending, 16 game_dll_building, 4 batch_build_active, 3 wake_quota.
- 3 claims / 3 launches for one wake: codex pid 7408 at 21:39:41.788Z (codex exited; wake.retry to opencode 21:40:30.276Z), opencode pid 30284 at 21:41:17.937Z, opencode pid 26092 at 21:41:18.078Z. One session opened at 21:41:20.935Z, so the duplicate launches converged in this case.
- Starts were forced, not gated cleanly: defer_override:resource_pressure at 1553/1535/1538 MB free RAM (21:39:41.738Z, 21:41:17.894Z, 21:41:17.927Z).
- 22 wake.daemon.error rows on the same request file across 4 daemon pids (23884 x10, 5252 x9, 31724 x2, 25344 x1): [Errno 13] x9, [WinError 5] x8, [WinError 32] x5 while renaming wake-02d3745c3179.json.tmp.
So two defects stack on this occurrence: the build_in_progress/wake_quota gate holds reviewer wakes for the entire build, and several wake daemons race on one request file. Acceptance (<=5 min, exactly one wake.launched, no duplicate launches) is still unmet. Adds a multi-daemon/file-rename cause class to this issue; no source edited.

## Review (evidence)

### 2026-12-13T22:02:44.928Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Recurrence evidence for the late-dispatch defect, observed 2026-12-13 by build-wait-reviewer (read-only; no source edit, no fix, no proof claimed).

OCCURRENCE wake-60536d0a0d8e (issue-82ee75556a6f, wait `exe-build-queue:21240.966`)
- `wake.queued` 2026-12-13T20:00:21.586Z → `wake.launched` 21:50:16.024Z = **6,594.4 s (109.9 min) late**; the override record itself carries `age_seconds: 6594.4`.
- In between: 39 `wake.deferred`; 4 `wake.deferred.override` at 21:50:15.966Z with reason `defer_override:resource_pressure:ram:2918mb` (and 2917 mb, duplicated lines); 47 `wake.daemon.error` on `.dev/agent-wake/requests/wake-60536d0a0d8e.json.tmp` (Errno 13 Permission denied / WinError 32 in use / WinError 5 access denied) spread 21:46:29–21:49:28; 1 `wake.failed` 21:50:15.999Z; `wake.claimed` 21:50:15.996Z; `wake.session.opened` 21:50:17.681Z, session `ses_d8e9d68d4ffed4ArBHTDBFVtP9`, attempts=1.

TODAY'S VOLUME (`.dev/agent-wake/events.jsonl`, wall_time starts 2026-12-13)
- 75 `wake.queued`, 329 `wake.deferred`, 9 `wake.deferred.override`, 88 `wake.launched`, 58 `wake.failed`, 30 `wake.retry`, 315 `wake.daemon.error` (129 WinError 5, 105 Errno 13, 79 WinError 32, 2 WinError 2 — all `.tmp`→`.json` rename/open of wake request files).

OBSERVED BEHAVIOUR
- The wake was launched even though a `wake.failed` was recorded for the same wake in the same second and 47 rename errors preceded it, so the rename failure is not terminal; its cost is latency plus duplicated claim/launch records (2 `wake.claimed`, 2 `wake.launched` for one wake).
- Deferral reason is resource pressure (RAM), yet the override fires at nearly the same RAM (2917–2918 mb), so the threshold that deferred the wake and the threshold that overrode it are indistinguishable in the record — unknown whether the defer gate is hysteresis or simply time-based fallback.

SUGGESTED NEXT CHECK
- For one review wake, log the defer decision inputs (RAM threshold, active wake count, queue age, overriding rule) on the `wake.deferred.override` line, then replay one forced deferral to confirm the same wake yields exactly one claim and one launch.

OWNER: unclaimed. This entry adds occurrence evidence only.

## Agent suggestion

### 2026-12-13T22:04:45.178Z — build-wait-reviewer

New occurrence for the duplicate-launch path (issue-17bc3c1684ce, wake-2d33bd5da7d8). One wake.queued at 2026-12-13T20:30:26.142Z, but two wake.claimed + two wake.launched: 21:50:16.016/125Z pid 23884 and 21:58:24.444/460Z pid 25344, then one wake.session.opened 21:58:25.428Z. Between them, 49 wake.daemon.error events all on the same request rename: 26x WinError 5 Access is denied, 14x Errno 13 Permission denied, 9x WinError 32 in-use, all for .dev/agent-wake/requests/wake-2d33bd5da7d8.json.tmp -> .json. Deferrals (38) cite cpu_percent 97.44-100.0 and available_ram_mb 601.1-1466.2. Evidence: .dev/agent-wake/events.jsonl. This tests the issue's own proof expectation (one wake.launched, no duplicate launches) and it fails. Suggested smallest next check: identify how many agent-wake daemon processes are alive and make claim/rename single-owner and retry-safe; record the daemon PIDs in the event fields.

## Agent suggestion

### 2026-12-14T02:54:11.036Z — build-wait-reviewer

Occurrence evidence from build-wait-reviewer for issue-06c62019ee00 (read-only review, no edit).

This is the same "late reviewer wake" symptom with a different dominant cause: build-slot deferral, not only adapter failure.

wake-95593d8079c6, reviewer for wait game-dll-build:2026-12-13T22:50:29.326Z (build attempt game-dll-20261213T225029880366Z-009bf6, 315.7 s, gen 1218):
- queued 22:51:31.215Z; first claim/launch 00:56:29.705Z/00:56:29.778Z (codex pid 28344)
- codex exited with model-cache/model errors (wake log 2026-12-13T22-51-31.210Z-build-wait-reviewer.log from 00:56:30Z); wake.retry -> opencode at 00:57:18.737Z
- opencode claim/launch 02:44:01.161Z/02:44:01.179Z; wake.session 02:44:02.067Z
- total queue->session = 3 h 52 m 31 s

Deferral breakdown (77 wake.deferred, 22:51:33.024Z..02:34:42.321Z): 26 `build_in_progress:game_dll_building`, 51 `build_in_progress:batch_build_pending`. Code cause is explicit: agent-wake.py `max_active_wakes_during_build = 0` and that gate is `overridable=False` (agent-wake.py:192-193), so `max_defer_seconds = 1800` cannot rescue a reviewer while a build train is active. So the fallback that this issue already tracks is necessary but not sufficient: even a healthy adapter would not have started for ~3.5 h.

Separate observation worth one bounded check, labelled inference: 300 `wake.daemon.error` records mention this wake between 22:51:54.979Z and 02:43:26.028Z across 8 daemon PIDs (1916, 5252, 15936, 17536, 23884, 25344, 27256, 31724): 134 WinError 5, 83 Errno 13, 81 WinError 32, 2 WinError 2, all renaming `<wake>.json.tmp` -> `<wake>.json`. Two daemons deferred the same wake 63 ms apart (22:55:49.034 pid 5252, 22:55:49.097 pid 23884). Inference: `build_friction.wake_reviewer()` starts `agent-wake.py run --once` per created issue while a persistent daemon also runs, so the queue is drained by competing processes. Not claimed or fixed by me; the smallest check is whether a daemon single-instance guard exists for the request-file rename path.

Sources: `.dev/agent-wake/events.jsonl`, `.dev/build-timings/game-dll-20261213T225029880366Z-009bf6.jsonl`, `logs/2026-12-13/20261213_221411/dev-loop/events.jsonl` line 180-181.

## Review (evidence)

### 2026-12-14T02:58:51.793Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Recurrence evidence: over-budget reviewer wake 4 h 08 m late, launched twice, 1,297 request-file lock errors

Occurrence: `wake-67bdfb3ff7d9` for issue `issue-fc441307eca9`, wait `game-dll-build:2026-12-13T22:34:28.186Z`.
Reviewer: build-wait-reviewer, 2026-12-14. Read-only: no source edit, no build, no wake/user-configured change, no fix or proof claimed. This entry only appends occurrence evidence; it does not restate the canonical analysis in this thread.

DIRECT FACTS (`.dev/agent-wake/events.jsonl`, `.dev/agent-wake/requests/wake-67bdfb3ff7d9.json`)
- `wake.queued` 2026-12-13T22:35:30.940Z (pid 27132).
- 88 `wake.deferred` between 22:35:33.429Z and 2026-12-14T02:34:42.312Z, all reason `build_in_progress:game_dll_building` or `build_in_progress:batch_build_pending`. No `wake.deferred.override` was emitted for this request at any point.
- First dispatch: `wake.claimed` + `wake.launched` 2026-12-14T00:56:29.5xxZ via adapter **codex**, child pid 17128 (pid 27256). Then `wake.retry` adapter opencode at 00:57:18.734Z and again 00:57:18.739Z (two daemons, pids 5252 and 27256).
- Effective dispatch: `wake.claimed` + `wake.launched` 2026-12-14T02:44:01.1xxZ via adapter **opencode**, child pid 21884 (pid 15936), session `ses_d8d9078c4ffeUuYtQevyaHu7rw` opened 02:44:02.419Z.
- Queue-to-launch latency: **14,910 s (4 h 08 m 30 s)**. Two `wake.launched` events exist for one wake request, so a reviewer activation was started twice from one over-budget wait.
- 1,297 `wake.daemon.error` events reference this wake's request file between 22:35Z and 02:43:54Z, from 8 distinct daemon PIDs (1916, 5252, 15936, 17536, 23884, 25344, 27256, 31724). Two distinct texts only: `[Errno 13] Permission denied: ...wake-67bdfb3ff7d9.json.tmp` (607) and `[WinError 32]/[WinError 5] ... .json.tmp -> .json` (690). 2,813 `wake.daemon.error` events were logged journal-wide since 22:35Z, so this single request produced ~46 % of them.

CONTRIBUTING CAUSE VISIBLE IN SOURCE (read-only)
`devscripts/agent-wake.py:131-151` treats `batch_pending` as an active build (`return True, "batch_build_pending"`), and `:166-175` states the build rule is never overridable (`:193` `overridable=False`); only CPU/RAM deferral expires at `max_defer_seconds` (`:44`, 1800 s). Under Mode 3 batch — the current default — a pending batch is a steady state, so this wake was structurally unable to run for hours even though the host was not building. That is distinct from the codex-adapter/model-check failure already recorded above and should be scoped with it or split explicitly.

SMALLEST USEFUL NEXT CHECK
1. Decide whether `batch_pending` alone may gate reviewer wakes, or must expire like resource pressure. Evidence for the decision: 88 defers with only `batch_pending`/`game_dll_building`, zero overrides, 4 h 08 m late, for a read-only review that changes nothing in the tree.
2. Fix the request-file write path so one wake cannot emit ~1,300 lock errors; a single bounded retry plus one error event is enough evidence of contention.
3. Confirm no codex child was left running for the 00:56:29 launch: pid 17128 was already gone when checked at 2026-12-14T02:5xZ, and its log path was later reused by the opencode session, so the codex attempt's own output is not separately recoverable.

UNKNOWNS
Whether the 1,297 errors came from genuinely concurrent daemons or from one daemon retrying; and whether dual launch (codex then opencode) happened for other wake ids — not counted in this entry.

## Review (evidence)

### 2026-12-14T17:43:28.746Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Recurrence evidence for over-budget reviewer wake dispatch (issue-283f4fccc0d6, wake-1be00bb178c4, wait `game-dll-build:2026-12-13T23:36:16.085Z`). Read-only; no fix claimed.

Observed in `.dev/agent-wake/events.jsonl` and `.dev/agent-wake/requests/wake-1be00bb178c4.json`:
- `wake.queued` 2026-12-13T23:37:17.905Z (agent build-wait-reviewer, issue issue-283f4fccc0d6, condition manual); exactly one queued event / one request file.
- 191 `wake.deferred` events from 2026-12-13T23:37:18.975Z to 2026-12-14T17:26:47.585Z: 155 `build_in_progress:batch_build_pending`, 33 `build_in_progress:game_dll_building`, 3 `wake_quota`.
- 626 `wake.daemon.error` events from 11 distinct daemon PIDs (772, 1916, 5052, 5252, 15936, 17536, 18392, 23884, 25344, 27256, 31724) between 23:37:43.572Z and 2026-12-14T17:24:08.073Z, all on rename `wake-1be00bb178c4.json.tmp -> wake-1be00bb178c4.json` (`[WinError 5] Access is denied`, `[WinError 32] ... used by another process`, `[Errno 13] Permission denied`).
- Two `wake.deferred.override` events: 15:45:48.300Z (`defer_override:resource_pressure:ram:2621mb`, age 58110.4 s) and 17:30:24.990Z (`defer_override:resource_pressure:ram:1515mb`, age 64387.1 s).
- `wake.claimed`/`wake.launched` codex at 15:45:48.320Z/15:45:48.373Z (pid 12112) failed; `.dev/agent-wake/logs/2026-12-13T23-37-17.903Z-build-wait-reviewer.log` shows `The 'gpt-6-luna' model is not supported when using Codex with a ChatGPT account` plus model-cache `unknown variant 'max'` errors. `wake.retry` to opencode at 15:46:48.359Z did not launch until `wake.deferred.override` and `wake.claimed`/`wake.launched` at 17:30:25.009Z/17:30:25.037Z (pid 22136); session matched 17:30:27Z.
- Queue-to-effective-launch latency: 64,387.1 s = 17 h 53 m 07 s, far outside the <=5 min target in this issue's acceptance.

## Agent suggestion

### 2026-12-14T17:46:02.996Z — build-wait-reviewer

Occurrence from issue-2a98208545a5 review (build-wait-reviewer, read-only, no fix claimed).

wake-a36dcf80135f for wait game-dll-build:2026-12-14T00:33:35.236Z (issue-2a98208545a5):
- queued once: wake.queued 2026-12-14T00:34:36.490Z (WAKE_40f9270693034cf0a6d86df8e992ea8e); only 1 wake.queued exists.
- 153 wake.deferred from 2026-12-14T00:34:37.349Z to 17:26:47.592Z: 130 build_in_progress:batch_build_pending, 19 build_in_progress:game_dll_building, 4 wake_quota.
- 2 wake.deferred.override (max deferral exceeded, starting under resource pressure): 15:45:48Z codex launched pid 19944; wake.retry 15:46:48Z (codex process exited, trying fallback opencode); 17:30:25Z opencode claimed/launched pid 30220; wake.session.opened 17:30:28.655Z (ses_d8a64f183ffer665RtZUKdHA5S).
- Queue-to-session latency 60,952 s = 16 h 55 m 52 s. Two wake.launched rows for one wake.queued (codex then opencode); no wake.session.opened row for the 15:45:48 codex attempt.
- 159 wake.daemon.error lines reference the wake-a36dcf80135f request file: 96 WinError 5, 33 WinError 32, 29 Errno 13, 1 WinError 2 (all on .json.tmp -> .json rename/request file access). Same competing-daemon/lock shape as recorded above; cause of this occurrence's latency is mostly the non-overridable build/batch deferral plus the codex fallback.
Source: .dev/agent-wake/events.jsonl, .dev/agent-wake/requests/wake-a36dcf80135f.json.

## Agent suggestion

### 2026-12-14T19:50:54.510Z — build-wait-reviewer

Occurrence from issue-79294bdf119a review (build-wait-reviewer, read-only, no fix claimed).

wake-c15e9bd85887 for wait game-dll-build:2026-12-14T00:56:26.293Z (issue-79294bdf119a):
- queued once: wake.queued 2026-12-14T00:57:27.620Z (agent build-wait-reviewer, issue issue-79294bdf119a); only 1 wake.queued exists; request file attempts=2, defer_seconds=67382.
- 175 wake.deferred from 2026-12-14T00:57:28.472Z to 19:37:55.160Z: 147 build_in_progress:batch_build_pending, 23 build_in_progress:game_dll_building, 5 wake_quota.
- 2 wake.deferred.override: 19:01:31.130Z (defer_override:resource_pressure:ram:2584mb, age 65043.5 s) -> wake.claimed 19:01:31.145Z / wake.launched 19:01:31.200Z codex pid 29840; wake.retry 19:02:25.141Z and 19:02:25.154Z (adapter opencode); 19:40:30.910Z (defer_override:resource_pressure:ram:2329mb, age 67383.3 s) -> wake.claimed 19:40:30.932Z / wake.launched 19:40:30.972Z opencode pid 16872; wake.session.opened 19:40:33.488Z (session ses_d89edd741ffe5w0eKDG5la15Ze, attempts 1).
- Queue-to-session latency 67,385.868 s = 18 h 43 m 05.9 s, far outside the <=5 min acceptance target. Two wake.launched rows for one wake.queued (codex then opencode); no wake.session.opened row for the 19:01:31 codex attempt.
- 497 wake.daemon.error lines reference the wake-c15e9bd85887 request file: 176 WinError 5, 169 WinError 32, 152 Errno 13 (all on wake-c15e9bd85887.json.tmp -> wake-c15e9bd85887.json rename / request-file access). Same competing-daemon/lock shape as recorded above; cause of this occurrence's latency is mostly the non-overridable build/batch deferral plus the codex fallback.
Source: .dev/agent-wake/events.jsonl, .dev/agent-wake/requests/wake-c15e9bd85887.json.

## Agent suggestion

### 2026-12-14T19:52:30.106Z — build-wait-reviewer

Occurrence from issue-d97129d4cc70 review (build-wait-reviewer, read-only, no fix claimed).

wake-76706d8a677e for wait game-dll-build:2026-12-14T01:00:30.644Z:
- queued exactly once: wake.queued 2026-12-14T01:01:31.820Z (WAKE_b7584f9a2b4b406daf6e7edb0aaed5b4); one request file .dev/agent-wake/requests/wake-76706d8a677e.json.
- 180 wake.deferred from 2026-12-14T01:01:33.023Z to 19:37:55.175Z: 153 build_in_progress:batch_build_pending, 22 build_in_progress:game_dll_building, 5 wake_quota.
- 298 wake.daemon.error from 13 daemon PIDs (772, 1916, 2440, 5052, 5252, 15936, 17536, 18392, 23884, 25344, 26100, 27256, 31724) between 01:01:55.942Z and 19:36:58.640Z, all on wake-76706d8a677e.json.tmp/.json: 217 WinError 5, 51 WinError 32, 30 Errno 13.
- Two wake.deferred.override: 19:01:31.204Z (ram:2584mb, age 64799.4 s) and 19:40:30.998Z (ram:2329mb, age 67139.2 s).
- Two wake.claimed/wake.launched: codex 19:01:31.223Z/19:01:31.301Z pid 20736 (wake log shows codex_models_manager errors, including unknown variant max) then wake.retry 19:02:21.250Z/281Z adapter opencode; effective opencode adapter/claimed/launched 19:40:31.005Z/19:40:31.008Z/19:40:31.030Z pid 5176; wake.session.opened 19:40:33.479Z session ses_d89edd71bffeIxaV87vJdubgF0.
- Queue-to-session latency = 67,141.7 s (18 h 39 m 2 s). Two wake.launched for one wake.queued; no wake.session.opened for the codex attempt.
Same competing-daemon/lock and non-overridable build/batch deferral shape recorded above.

## Agent suggestion

### 2026-12-14T21:02:03.689Z — build-wait-reviewer

Occurrence from issue-2fe4dd3ed46a review (build-wait-reviewer, read-only, no fix claimed).

wake-723357bd6f0d for wait game-dll-build:2026-12-14T15:53:58.956Z:
- queued exactly once: wake.queued 2026-12-14T15:55:00.538Z (WAKE_57dc83da3c524dcba5df1e353a69b322); one request file .dev/agent-wake/requests/wake-723357bd6f0d.json (created 15:55:00.535Z, attempts 2).
- 69 wake.deferred from 2026-12-14T15:55:02.763Z to 20:45:14.165Z: 52 build_in_progress:batch_build_pending, 14 build_in_progress:game_dll_building, 3 wake_quota.
- 68 wake.daemon.error between 16:31:45.013Z and 20:47:03.603Z, all on wake-723357bd6f0d.json.tmp/.json: 31 WinError 5, 20 WinError 32, 17 Errno 13.
- Two wake.deferred.override: 20:24:19.702Z (defer_override:resource_pressure:ram:2342mb, age 16159.2 s) -> wake.claimed 20:24:19.735Z / wake.launched 20:24:19.782Z codex pid 21488 (wake log shows codex_models_manager unknown variant `max` errors), then wake.retry 20:25:10.629Z adapter opencode; second override 20:50:12.247Z (ram:1270mb, age 17711.7 s) -> wake.adapter / wake.claimed 20:50:12.276Z / wake.launched 20:50:12.310Z opencode pid 13164; wake.session.opened 20:50:14.521Z session ses_d89ae09f5ffeGU7bOL5dKu9Bj6.
- Queue-to-session latency = 17,713.98 s (4 h 55 m 13.98 s). Two wake.launched for one wake.queued; no wake.session.opened for the codex attempt.
Same competing-daemon/lock and non-overridable build/batch deferral shape recorded above.

## Review (evidence)

### 2026-12-14T21:02:25.873Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Recurrence evidence for late/duplicate over-budget reviewer wake dispatch (issue-6ccbd0188b5e, wait `game-dll-build:2026-12-14T02:30:49.116Z`, wake-c0ed23608314). Read-only; no fix claimed.

Observed in `.dev/agent-wake/events.jsonl` and `.dev/agent-wake/requests/wake-c0ed23608314.json`:
- `wake.queued` 2026-12-14T02:31:50.284Z (WAKE_4786055c784e4d4cbb14353327c56087, agent build-wait-reviewer, issue issue-6ccbd0188b5e, condition manual); exactly one request file, attempts=2.
- 165 `wake.deferred` 02:31:51.995Z-20:45:19.970Z: 139 `build_in_progress:batch_build_pending`, 19 `build_in_progress:game_dll_building`, 7 `wake_quota`.
- 389 `wake.daemon.error` from 12 daemon PIDs 02:32:21.838Z-20:49:42.631Z (171 Errno 13/Permission denied, 130 WinError 32, 88 WinError 5) on `wake-c0ed23608314.json.tmp`/`.json`.
- Two `wake.deferred.override`: 20:24:19.618Z (`defer_override:resource_pressure:ram:2342mb`) -> `wake.claimed` 20:24:19.634Z / `wake.launched` 20:24:19.692Z codex pid 13440; `wake.retry` 20:25:14.116Z to opencode; 20:50:12.143Z (`defer_override:resource_pressure:ram:1270mb`) -> `wake.adapter` 20:50:12.152Z, `wake.claimed` 20:50:12.157Z / `wake.launched` 20:50:12.214Z opencode pid 20316; `wake.session.opened` 20:50:14.557Z (ses_d89ae0a50ffeJoRc2eXhOHR9B6, attempts 1). Queue-to-session latency 65,904.273 s = 18 h 18 m 24.3 s.
- Two `wake.launched` for one `wake.queued`; no `wake.session.opened` for the codex attempt.

## Review (occurrences-appended)

### 2026-12-15T04:08:10.538Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Recurrence evidence for late/duplicate over-budget reviewer wake dispatch (issue-1767801be637, wake-f7afd112911c, wait game-dll-build:2026-12-14T21:16:38.584Z). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Observed in .dev/agent-wake/events.jsonl and .dev/agent-wake/requests/wake-f7afd112911c.json:
- wake.queued 2026-12-14T21:17:40.406Z (agent build-wait-reviewer, issue issue-1767801be637, condition manual); exactly one request file, attempts=2.
- 120 wake.deferred 2026-12-14T21:17:41.479Z-2026-12-15T03:45:57.768Z: 65 build_in_progress:batch_build_pending, 52 build_in_progress:game_dll_building, 3 wake_quota.
- 315 wake.daemon.error events on requests/wake-f7afd112911c.json.tmp from 6 daemon PIDs (772, 2440, 5052, 18392, 26100, 29412): WinError 5 access denied 159, WinError 32 in use 81, Errno 13 permission denied 73, WinError 2 not found 2.
- wake.deferred.override 2026-12-15T02:47:14.717Z (defer_override:resource_pressure:ram:1187mb, age 19774.3 s) -> codex claimed/launched 02:47:14.827/02:47:15.112Z pid 29800 -> wake.retry 02:48:25.731Z switched to opencode after 70.6 s.
- wake.deferred.override 03:55:51.829Z (defer_override:resource_pressure:ram:2656mb, age 23891.4 s) -> opencode claimed/launched 03:55:51.851/03:55:51.908Z pid 8048; session ses_d882854e6ffe907ooiUWfyfipt matched 03:55:53.452Z; tab opened 03:55:54.193Z.
- Queue-to-final-launch 23,891.5 s (~6 h 38 m 11.5 s); two wake.launched events for one wait_id (exactly-once queue held; exactly-one-launch failed).
- Waited-on build game-dll-20261214T211639167626Z-5433b7 succeeded at 68.54 s and published generation 1245, so this is dispatch deferral/latency, not a stalled build.

## Review (occurrences-appended)

### 2026-12-15T04:11:43.237Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Recurrence evidence for late/duplicate over-budget reviewer wake dispatch (issue-cce2ca3a6055, wake-1ed4fa5c6da0, wait game-dll-build:2026-12-14T21:33:30.206Z). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Observed in .dev/agent-wake/events.jsonl and .dev/agent-wake/requests/wake-1ed4fa5c6da0.json:
- wake.queued 2026-12-14T21:34:31.327Z (agent build-wait-reviewer, issue issue-cce2ca3a6055, condition manual); exactly one request file, attempts=2.
- 140 wake.deferred 2026-12-14T21:34:32.576Z-2026-12-15T03:45:57.777Z: 75 build_in_progress:batch_build_pending, 62 build_in_progress:game_dll_building, 3 wake_quota.
- 149 wake.daemon.error events on wake-1ed4fa5c6da0.json.tmp/.json from 2026-12-14T21:35:18.779Z to 2026-12-15T03:55:45.758Z, 6 daemon PIDs (772:40, 2440:39, 26100:33, 18392:23, 5052:12, 29412:2): WinError 5 access denied 101, WinError 32 in use 29, Errno 13 permission denied 17, WinError 2 not found 2.
- wake.deferred.override 2026-12-15T02:47:15.151Z (defer_override:resource_pressure:ram:1187mb, age 18763.8 s) -> codex claimed/launched 02:47:15.437/02:47:15.738Z pid 29376 -> wake.retry 02:48:25.749Z switched to opencode after ~70.6 s.
- wake.deferred.override 03:55:51.945Z (defer_override:resource_pressure:ram:2656mb, age 22880.6 s) -> wake.adapter opencode 03:55:51.951Z, claimed 03:55:51.955Z, launched 03:55:51.987Z pid 19848; wake.session records 03:55:53.447Z and 03:55:54.685Z for session ses_d88285556ffe1eob6YD0L4XATy.
- Queue-to-final-launch 22,880.66 s (~6 h 21 m 20.7 s); two wake.launched events for one wait_id (exactly-once queue held; exactly-one-launch failed).
- Waited-on build game-dll-20261214T213330528622Z-8bd8e7 succeeded at 77.002 s and published generation 1246, so this is dispatch deferral/latency, not a stalled build.

## Review (occurrences-appended)

### 2026-12-15T05:37:09.786Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Recurrence evidence for late/duplicate over-budget reviewer wake dispatch (issue-c4a9d9b01e03, wake-5aafd7adedaa, wait game-dll-build:2026-12-14T22:05:41.335Z). wake.queued 2026-12-14T22:06:43.505Z; 133 wake.deferred (78 batch_build_pending, 50 game_dll_building, 5 wake_quota); first override codex 2026-12-15T05:08:29.973Z (ram:1794mb, age 25306.5s) -> launched 05:08:30.097Z pid 32124; wake.retry 05:09:17.646Z -> opencode; second override 05:23:11.981Z (ram:1426mb, age 26188.5s) -> opencode claimed 05:23:12.057Z, launched 05:23:12.199Z pid 6416, session ses_d87d85f52ffeSiBsjTaQNpv0Vr 05:23:16.986Z. Queue-to-final-launch 26188.694s (~7h16m29s); two wake.launched events for one wait_id; 214 wake.daemon.error events 22:07:56.593Z-05:22:41.743Z on requests/wake-5aafd7adedaa.json.tmp/.json from 6 daemon PIDs (json.tmp lock errors: WinError5 121, Errno13 48, WinError32 44, WinError2 1). Read-only; no fix claimed.

## Review (occurrences-appended)

### 2026-12-15T05:38:52.312Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Recurrence evidence for late/duplicate over-budget reviewer wake dispatch (issue-bdaf4fd7f73b, wake-4465a50beae1, wait game-dll-build:2026-12-14T21:43:27.246Z). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Observed in .dev/agent-wake/events.jsonl and .dev/agent-wake/requests/wake-4465a50beae1.json:
- wake.queued 2026-12-14T21:44:29.131Z (agent build-wait-reviewer, issue issue-bdaf4fd7f73b, condition manual); exactly one request file, attempts=2.
- 150 wake.deferred 2026-12-14T21:44:32.111Z-2026-12-15T05:19:22.985Z: 84 build_in_progress:batch_build_pending, 61 build_in_progress:game_dll_building, 5 wake_quota.
- 504 wake.daemon.error events on requests/wake-4465a50beae1.json.tmp/.json from 2026-12-14T21:49:34.995Z to 2026-12-15T05:23:18.378Z, 6 daemon PIDs (2440:161, 772:131, 29412:123, 26100:43, 5052:30, 18392:16): WinError 32 in use 181, Errno 13 permission denied 180, WinError 5 access denied 139, WinError 2 not found 4.
- wake.deferred.override 2026-12-15T05:08:29.842Z (defer_override:resource_pressure:ram:1794mb, age 26640.7 s) -> codex claimed/launched 05:08:29.875/05:08:29.968Z pid 29560 -> four duplicate wake.retry records at 05:09:20.442/459/465/651Z switched to opencode after ~50.6 s.
- wake.deferred.override 2026-12-15T05:23:11.873Z (defer_override:resource_pressure:ram:1426mb, age 27522.7 s) -> wake.adapter opencode 05:23:11.903Z, claimed/launched 05:23:11.908/05:23:11.940Z pid 5396; wake.session records 05:23:16.972Z and 05:23:18.384/482/592/820Z for session ses_d87d85f6bffeqH8mN1P67xUS1F; request session_matched_utc 05:23:18.808Z, status launched, attempts=2.
- Queue-to-final-launch 27,522.81 s (~7 h 38 m 42.8 s); two wake.launched events for one wait_id (exactly-once queue held; exactly-one-launch failed).
- Waited-on build game-dll-20261214T214327447634Z-a7ae80 succeeded at 367.351 s and published generation 1247, so this is dispatch deferral/latency, not a stalled build.

## Review (evidence)

### 2026-12-15T06:26:56.389Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Late-dispatch recurrence for wake-5c3dd626df76 (issue-849be7f8c2d1, wait game-dll-build:2026-12-14T22:21:20.150Z). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- wake.queued 2026-12-14T22:22:21.467Z -> wake.deferred.override 2026-12-15T06:00:14.356Z -> wake.claimed(codex) 06:00:14.763Z -> wake.launched(codex, pid 528) 06:00:15.034Z; wake.retry(opencode) 06:01:38.200Z and 06:01:40.811Z; second override 06:13:06.600Z -> wake.claimed(opencode) 06:13:06.635Z -> wake.launched(opencode, pid 17592) 06:13:06.758Z -> wake.session ses_d87aaadd9ffeOfrv1A5upm6pmG 06:13:07.888Z.
- Queue-to-final-launch 28,245.3 s (~7 h 50 m 46 s), far above the proposed <=5 min bound.
- 142 wake.deferred (build_in_progress:game_dll_building / batch_build_pending), 2 wake.deferred.override, 159 wake.daemon.error on .dev/agent-wake/requests/wake-5c3dd626df76.json.tmp (WinError 5 / WinError 2 / Errno 13), 1 wake.queued, 2 wake.claimed, 2 wake.launched for one queued wake (codex then opencode).

## Review (occurrences-appended)

### 2026-12-15T06:29:08.308Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Recurrence evidence for late/duplicate over-budget reviewer wake dispatch (issue-1702590c9b92, wake-cd209ecaa2c9, wait game-dll-build:2026-12-14T22:37:41.083Z). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Observed in .dev/agent-wake/events.jsonl and .dev/agent-wake/requests/wake-cd209ecaa2c9.json:
- wake.queued 2026-12-14T22:38:42.050Z (agent build-wait-reviewer, issue issue-1702590c9b92, condition manual); exactly one queued wake for this wait_id, one request file, attempts=2, defer_seconds=27263.
- 121 wake.deferred: 74 build_in_progress:batch_build_pending, 40 build_in_progress:game_dll_building, 7 wake_quota.
- 156 wake.daemon.error events on requests/wake-cd209ecaa2c9.json.tmp/.json from 2026-12-14T22:52:54.597Z to 2026-12-15T06:11:12.274Z, 6 daemon PIDs (2440:39, 772:35, 5052:23, 18392:20, 29412:20, 26100:19): WinError 5 access denied 116, Errno 13 permission denied 21, WinError 32 in use 16, WinError 2 not found 3.
- wake.deferred.override 2026-12-15T06:00:15.107Z (defer_override:resource_pressure:ram:814mb, age 26493.1 s) -> codex claimed/launched 06:00:15.255/06:00:15.526Z pid 31912 -> wake.retry 06:01:30.717Z switched to opencode after ~75.5 s.
- wake.deferred.override 06:13:06.820Z (defer_override:resource_pressure:ram:2091mb, age 27264.8 s) -> wake.adapter opencode 06:13:06.840Z, claimed 06:13:06.849Z, launched 06:13:06.953Z pid 33764; wake.session 06:13:08.037Z, wake.session.opened 06:13:10.609Z (session ses_d87aaad40ffeLNmnLflG5moYN4, attempts=1).
- Queue-to-final-launch 27,264.90 s (~7 h 34 m 24.9 s); two wake.launched events for one wait_id (exactly-once queue held; exactly-one-launch failed).
- Waited-on build game-dll-20261214T223741360449Z-daa9f9 succeeded at 174.134 s and published generation 1252, so this is dispatch deferral/latency, not a stalled build.

## Review (occurrences-appended)

### 2026-12-15T08:02:02.776Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for late/duplicate over-budget reviewer wake dispatch (issue-3015611ee20d, wait game-dll-build:2026-12-14T22:51:07.287Z, wake-68fd43619553). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Observed in .dev/agent-wake/events.jsonl and .dev/agent-wake/requests/wake-68fd43619553.json:
- wake.queued 2026-12-14T22:52:09.369Z (agent build-wait-reviewer, issue issue-3015611ee20d, condition manual); exactly one queued wake for this wait_id, one request file, attempts=2, defer_seconds=32165, child_pid 33244.
- 154 wake.deferred: 144 build_in_progress:game_dll_building/batch_build_pending, 10 wake_quota.
- 153 wake.daemon.error events on requests/wake-68fd43619553.json.tmp/.json from 2026-12-14T23:12:22.395Z to 2026-12-15T07:48:07.706Z across 6 daemon PIDs (26100:38, 2440:34, 772:29, 29412:18, 5052:17, 18392:17): WinError 5 access denied 86, Errno 13 permission denied 35, WinError 32 in use 30, WinError 2 not found 2.
- wake.deferred.override 2026-12-15T07:46:38.281Z (defer_override:resource_pressure:ram:2458mb, age_seconds 32068.9) -> wake.claimed(codex) 07:46:38.292Z, wake.launched(codex, pid 11400) 07:46:38.343Z -> wake.retry(opencode) 07:47:27.469Z (three duplicate retry events .469/.472/.474) after ~49.1 s.
- wake.deferred.override 07:48:16.366Z (defer_override:resource_pressure:ram:1958mb, age_seconds 32167.0) -> wake.adapter(opencode) 07:48:16.408Z, wake.claimed(opencode) 07:48:16.412Z, wake.launched(opencode, pid 33244) 07:48:16.499Z; wake.session 07:48:17.140Z, wake.session.opened 07:48:17.804Z (session ses_d87538ecfffeQ09k1fZjT6jxjm, attempts=1).
- Queue-to-final-launch 32,167.13 s (~8 h 56 m 7.1 s); two wake.launched events for one wait_id (exactly-once queue held; exactly-one-launch failed).
- Waited-on build game-dll-20261214T225107583240Z-f9dcca succeeded at 152.638 s and published generation 1254, so this is dispatch deferral/latency, not a stalled build.

## Review (occurrences-appended)

### 2026-12-15T08:02:53.680Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for late/duplicate over-budget reviewer wake dispatch (issue-a40d10ce2d06, wake-eab6d5662a4c, wait game-dll-build:2026-12-14T22:47:57.026Z). Read-only; no fix claimed.

Observed in .dev/agent-wake/events.jsonl and .dev/agent-wake/requests/wake-eab6d5662a4c.json:
- wake.queued 2026-12-14T22:48:58.009Z (agent build-wait-reviewer, issue issue-a40d10ce2d06, condition manual); exactly one queued wake for this wait_id, one request file, attempts=2, defer_seconds=32257, status launched.
- 149 wake.deferred: 91 build_in_progress:batch_build_pending, 46 build_in_progress:game_dll_building, 9 wake_quota, 3 build_in_progress:batch_build_active; first 22:48:58.698Z, last 2026-12-15T07:46:20.307Z.
- 441 wake.daemon.error events on requests/wake-eab6d5662a4c.json.tmp/.json from 2026-12-14T22:49:00.423Z to 2026-12-15T07:46:38.276Z across 6 daemon PIDs (26100:109, 772:98, 2440:94, 29412:73, 5052:34, 18392:33): WinError 5 access denied 192, Errno 13 permission denied 132, WinError 32 in use 115, WinError 2 not found 2.
- wake.deferred.override 2026-12-15T07:46:38.206Z (defer_override:resource_pressure:ram:2458mb, age 32260.2 s) -> codex claimed/launched 07:46:38.217/07:46:38.278Z pid 7692 -> wake.retry 07:47:27.466Z switched to opencode -> second override 07:47:28.936Z (ram:2620mb, age 32310.9 s) -> wake.adapter opencode 07:47:28.947Z, claimed 07:47:28.952Z, launched 07:47:29.383Z pid 28428; wake.session.opened 07:47:43.749Z (session ses_d875445daffeNmBH6Cf0DWzh22, attempts=1).
- Queue-to-final-launch 32,311.374 s (~8 h 58 m 31.4 s); two wake.launched events for one wait_id (exactly-once queue held; exactly-one-launch failed).
- The waited-on attempt game-dll-20261214T224757326619Z-a58d12 failed compile at 139.887 s; dispatch deferral is independent of that failure but delayed this review by ~9 h.

Full review appended to issue-a40d10ce2d06.

## Review (occurrences-appended)

### 2026-12-15T08:15:14.859Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for late/duplicate over-budget reviewer wake dispatch (issue-a7721ca1a394, wait game-dll-build:2026-12-14T23:01:33.940Z, wake-d867c59e164a). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Observed in .dev/agent-wake/events.jsonl and .dev/agent-wake/requests/wake-d867c59e164a.json:
- wake.queued 2026-12-14T23:02:34.919Z (agent build-wait-reviewer, issue issue-a7721ca1a394, condition manual); exactly one queued wake for this wait_id, one request file, attempts=2, defer_seconds=32437, status launched, child_pid 32536.
- 145 wake.deferred from 2026-12-14T23:02:36.377Z to 2026-12-15T07:55:40.162Z: 84 build_in_progress:batch_build_pending, 42 build_in_progress:game_dll_building, 12 wake_quota, 7 build_in_progress:batch_build_active.
- 226 wake.daemon.error events on requests/wake-d867c59e164a.json.tmp/.json from 2026-12-14T23:04:29.793Z to 2026-12-15T08:03:14.720Z across 6 daemon PIDs (26100:51, 2440:45, 5052:19, 18392:21, 772:54, 29412:36): WinError 5 access denied 125, Errno 13 permission denied 55, WinError 32 in use 44, WinError 2 not found 2.
- wake.deferred.override burst 2026-12-15T07:47:27.473-478Z (three daemons 26100/29412/2440, defer_override:resource_pressure:ram:2670mb, age 31492.6 s) -> three wake.claimed(codex) 07:47:27.485/486/490Z -> two concurrent wake.launched(codex): 07:47:27.529Z pid 16672 (daemon 2440) and 07:47:27.630Z pid 11072 (daemon 29412); daemon 26100 hit wake.failed 07:47:27.530Z WinError 32 on request rename -> wake.retry to opencode 07:48:13.462Z.
- Second wake.deferred.override burst 08:03:14.694/701/719Z (pids 772/2440/26100, defer_override:resource_pressure:ram:2709mb, age 32439.8 s) -> wake.adapter(opencode) 08:03:14.709Z pids 772/2440 and 08:03:14.726Z pid 26100 -> wake.failed 08:03:14.722Z pid 772 Errno 13 -> wake.claimed(opencode) 08:03:14.730Z pid 26100 -> wake.launched(opencode) 08:03:14.760Z pid 32536; wake.session 08:03:17.320/17.473Z; wake.session.opened 08:03:18.197Z (session ses_d8745d863ffeHWg5Scv8f0jY9J, attempts=1).
- Queue-to-final-launch 32,439.839 s (~9 h 0 m 39.8 s); three wake.launched events for one wait_id (exactly-once queue held; exactly-one-launch failed, including two concurrent codex launches).
- Waited-on build game-dll-20261214T230134499881Z-0221e2 succeeded at 71.928 s and published generation 1256, so this is dispatch deferral/latency and duplicate launch, not a stalled build.

## Review (occurrences-appended)

### 2026-12-15T08:16:06.914Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for late/duplicate over-budget reviewer wake dispatch (issue-7a7a03997f2d, wake-2e682ac89b9b, wait game-dll-build:2026-12-14T23:05:14.129Z). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Observed in .dev/agent-wake/events.jsonl and .dev/agent-wake/requests/wake-2e682ac89b9b.json:
- wake.queued 2026-12-14T23:06:15.165Z; request file one, attempts=2, defer_seconds=32217, status launched, child_pid 560, adapter opencode.
- 160 wake.deferred (96 batch_build_pending, 45 game_dll_building, 12 wake_quota, 7 batch_build_active) from 23:06:16.368Z to 2026-12-15T07:55:40.185Z.
- 232 wake.daemon.error on requests/wake-2e682ac89b9b.json.tmp/.json from 23:07:46.602Z to 08:03:02.808Z across 6 daemon PIDs (2440:54, 772:48, 29412:45, 26100:35, 18392:26, 5052:24): WinError 5 188, Errno 13 30, WinError 32 13, WinError 2 1. One wake.failed 07:47:27.543Z Errno 13 permission denied .json.tmp.
- 3 deferred overrides 07:47:27.532/.533/.657Z (resource_pressure:ram:2670mb) launched codex pid 3864 at 07:47:27.971Z, then two wake.retry events 07:48:14.720/.982Z to opencode and final opencode launch 08:03:14.780Z pid 560; wake.session.opened 08:03:18.191Z ses_d8745d861ffepX370FoPXnU9So.
- Queue-to-first-launch 31,272.806 s (~8h41m12.8s); queue-to-final-launch 32,219.615 s (~8h56m59.6s); two wake.launched events for one wait_id (queue-once held, launch-once failed). Waited-on build game-dll-20261214T230514486315Z-426067 succeeded at 90.625 s.

## Review (occurrences-appended)

### 2026-12-15T08:28:13.764Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for late/duplicate over-budget reviewer wake dispatch (issue-45f5bf93a98b, wait game-dll-build:2026-12-14T23:07:37.135Z, wake-67473bc8064f). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Observed in .dev/agent-wake/events.jsonl and .dev/agent-wake/requests/wake-67473bc8064f.json:
- wake.queued 2026-12-14T23:08:38.624Z (agent build-wait-reviewer, issue issue-45f5bf93a98b, condition manual); exactly one queued wake for this wait_id, one request file, attempts=2, defer_seconds=32835, status launched, child_pid 3076, session ses_d87398e0cffeBtdQwJGOBNTZ4.
- 156 wake.deferred from 2026-12-14T23:08:39.815Z to 2026-12-15T08:15:40.642Z: 94 build_in_progress:batch_build_pending, 42 build_in_progress:game_dll_building, 13 wake_quota, 7 build_in_progress:batch_build_active.
- 234 wake.daemon.error events on requests/wake-67473bc8064f.json.tmp/.json across 6 daemon PIDs (2440:71, 772:48, 29412:45, 26100:39, 5052:16, 18392:15): WinError 5 access denied 121, Errno 13 permission denied 63, WinError 32 in use 48, WinError 2 not found 2.
- First deferred override 2026-12-15T07:47:27.546Z pid 26100 (defer_override:resource_pressure:ram:2670mb, age 31128.9 s) -> wake.claimed(codex) 07:47:27.557Z -> wake.launched(codex) 07:47:27.668Z pid 24228. Second override 08:15:55.435Z pid 5052 (ram:2739mb, age 32836.8 s) -> wake.claimed(codex) 08:15:55.450Z -> wake.launched(codex) 08:15:55.494Z pid 12932. Then wake.retry 08:16:40.551Z pid 772 to opencode -> override 08:16:40.692Z pid 29412 (ram:2648mb, age 32882.1 s) -> wake.adapter(opencode) 08:16:40.698Z -> wake.claimed(opencode) 08:16:40.701Z -> wake.launched(opencode) 08:16:40.726Z pid 3076 -> wake.session 08:16:42.168Z -> wake.session.opened 08:16:42.381Z (attempts=1).
- Queue-to-first-launch 31,129.044 s (~8 h 38 m 49.0 s); queue-to-final-launch 32,882.102 s (~9 h 8 m 2.1 s); three wake.launched events for one wait_id (exactly-once queue held; exactly-one-launch failed).
- Waited-on build game-dll-20261214T230737536682Z-8e263d succeeded in 94.106 s, published generation 1258, and was within its 150 s approved note budget (overrun -55.894 s), so this is dispatch deferral/latency and duplicate launch, not a stalled build.

## Review (occurrences-appended)

### 2026-12-15T08:30:00.839Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for late/duplicate over-budget reviewer wake dispatch (issue-a0d6e25437c1, wait game-dll-build:2026-12-14T23:15:14.898Z, wake-7ded73aaaecc). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Observed in .dev/agent-wake/events.jsonl and .dev/agent-wake/requests/wake-7ded73aaaecc.json:
- wake.queued 2026-12-14T23:16:16.424Z (agent build-wait-reviewer, issue issue-a0d6e25437c1, condition manual, pid 7880); exactly one queued wake for this wait_id, one request file, attempts=2, defer_seconds=32808, status launched, child_pid 21320, session ses_d8733a70bffeGUXqVgEz19lmXY.
- 151 wake.deferred from 2026-12-14T23:16:19.426Z to 2026-12-15T08:17:27.428Z: 91 build_in_progress:batch_build_pending, 39 build_in_progress:game_dll_building, 14 wake_quota, 7 build_in_progress:batch_build_active.
- 117 wake.daemon.error events on requests/wake-7ded73aaaecc.json.tmp/.json from 2026-12-14T23:16:19Z to 2026-12-15T08:23:07Z across 6 daemon PIDs (26100:35, 772:25, 29412:23, 2440:21, 18392:9, 5052:4): WinError 5 access denied 35, Errno 13 permission denied 42, WinError 32 in use 37, WinError 2 not found 3.
- First override burst 2026-12-15T08:16:40.553Z (pid 772, defer_override:resource_pressure:ram:2624mb, age 32424.1 s, active_wakes 1) -> wake.claimed(codex) 08:16:40.563Z -> wake.launched(codex) 08:16:40.582Z pid 29676 -> wake.retry(opencode) 08:17:25.362Z pid 18392.
- Second override burst 2026-12-15T08:23:07.512Z (pid 26100, defer_override:resource_pressure:ram:2492mb, age 32811.1 s, active_wakes 1) -> wake.adapter(opencode) 08:23:07.530Z -> wake.claimed(opencode) 08:23:07.532Z -> wake.launched(opencode) 08:23:07.548Z pid 21320 -> wake.session 08:23:09.056Z -> wake.session.opened 08:23:09.251Z.
- Queue-to-final-launch 32,811.124 s (~9 h 6 m 51.1 s); two wake.launched events for one wait_id (exactly-once queue held; exactly-one-launch failed). The waited-on build (game-dll-20261214T231515287385Z-7bb2bd) succeeded at 117.803 s and published generation 1259, so this is dispatch deferral/latency, not a stalled build.

## Review (occurrences-appended)

### 2026-12-15T08:41:18.759Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for late/duplicate over-budget reviewer wake dispatch (issue-44844d71bd9a, wait game-dll-build:2026-12-14T23:51:05.951Z, wake-a3015f3336e7). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- wake.queued 2026-12-14T23:52:07.133Z (agent build-wait-reviewer, condition manual, issue issue-44844d71bd9a); one request file .dev/agent-wake/requests/wake-a3015f3336e7.json; defer_seconds 31088.
- 131 wake.deferred 2026-12-14T23:52:10.267Z to 2026-12-15T08:25:41.956Z (77 build_in_progress:batch_build_pending, 33 build_in_progress:game_dll_building, 14 wake_quota, 7 build_in_progress:batch_build_active); 138 wake.daemon.error events on wake-a3015f3336e7.json.tmp/.json from 23:53:17.621Z to 08:30:15.747Z across 6 daemon PIDs (772:49, 26100:28, 2440:23, 29412:23, 5052:8, 18392:7): WinError 5 access denied 79, Errno 13 permission denied 38, WinError 32 in use 20, WinError 2 not found 1.
- First override 2026-12-15T08:30:16.907Z pid 18392 (defer_override:resource_pressure:ram:2311mb, age 31089.8 s) -> wake.claimed(codex) -> wake.launched(codex) 08:30:16.960Z pid 34528; codex log 08:31:01-02Z shows model_not_found for gpt-6-luna with ChatGPT account. Three wake.retry(opencode) 08:31:02Z; second override 08:31:02.742Z pid 2440 (ram:1801mb, age 31135.6 s) -> wake.adapter(opencode) -> wake.claimed(opencode) -> wake.launched(opencode) 08:31:02.823Z pid 24176 -> wake.session.opened 08:31:11.240Z (session ses_d872c65fcffeDeiDH5kB0qgP78, attempts=1).
- Queue-to-first-launch 31,089.827 s (~8 h 38 m 9.8 s); queue-to-final-launch 31,135.690 s (~8 h 38 m 55.7 s); two wake.launched events for one wait_id (exactly-once queue held; exactly-one-launch failed).
- Waited-on build game-dll-20261214T235106232529Z-058a78 succeeded in 202.426 s, published generation 1261, and exceeded its 120 s approved note estimate by 82.426 s, so this is dispatch deferral/latency plus duplicate launch, not a stalled build.

## Occurrence

### 2026-12-15T08:44:45.321Z — build-wait-reviewer

Occurrence for wake `wake-938f62b4778d` (issue `issue-63fe8a497c94`, wait `game-dll-build:2026-12-14T23:25:37.858Z`), observed 2026-12-15 by build-wait-reviewer. Read-only; no source edit or fix claimed.

FACTS (`.dev/agent-wake/events.jsonl`, `.dev/agent-wake/requests/wake-938f62b4778d.json`)
- `wake.queued` once at 2026-12-14T23:26:39.321Z.
- 142 `wake.deferred` from 23:26:40.730Z to 08:25:41.944Z: 84 `build_in_progress:batch_build_pending`, 37 `build_in_progress:game_dll_building`, 14 `wake_quota`, 7 `build_in_progress:batch_build_active`.
- 124 `wake.daemon.error` on `wake-938f62b4778d.json.tmp` from 23:31:53.662Z to 08:29:07.673Z (WinError 5/32, Errno 13).
- First launch: codex claimed/launched 08:23:07.777Z/08:23:07.834Z, pid 10644. The codex log shows model/MCP errors (models-cache decode, Linear/GitHub MCP auth). `wake.retry` to opencode 08:23:53.980Z/.991Z.
- Effective launch: opencode claimed/launched 08:29:12.275Z/08:29:12.294Z, pid 35268; session `ses_d872e1644ffezsJAiWmzQTLYMe` opened 08:29:14.088Z.
- Queue-to-first-launch 32,188.5 s; queue-to-effective-launch 32,553.0 s. Two `wake.launched` events for one wake. Exactly-once queue held; launch-once and the <=5 min dispatch target failed.
- The waited-on build (`game-dll-20261214T232538880166Z-663bb8`) succeeded at 128.5 s (generation 1260), so this is dispatch/telemetry, not a stalled build.

Evidence: {"build_attempt_id": "game-dll-20261214T232538880166Z-663bb8", "build_outcome": "success", "build_total_seconds": 128.5, "daemon_errors": 124, "defer_count": 142, "defer_reasons": {"build_in_progress:batch_build_active": 7, "build_in_progress:batch_build_pending": 84, "build_in_progress:game_dll_building": 37, "wake_quota": 14}, "effective_adapter": "opencode", "effective_launched_utc": "2026-12-15T08:29:12.294Z", "effective_pid": 35268, "first_adapter": "codex", "first_launched_utc": "2026-12-15T08:23:07.834Z", "first_pid": 10644, "issue": "issue-63fe8a497c94", "launches_for_wait": 2, "queue_to_effective_launch_seconds": 32552.973, "queue_to_first_launch_seconds": 32188.513, "retry_utc": "2026-12-15T08:23:53.980Z", "wait_id": "game-dll-build:2026-12-14T23:25:37.858Z", "wake": "wake-938f62b4778d", "wake_queued_utc": "2026-12-14T23:26:39.321Z"}

## Agent suggestion

### 2026-12-15T08:51:49.893Z — build-wait-reviewer

Occurrence 2026-12-14T23:58:32.600Z, wake-54ce97735055 for issue-066cfe750bc5 (game-dll-build wait during attempt game-dll-20261214T235832834316Z-9cfbd3, generation 1262 published in 74.948s). wake.queued 2026-12-14T23:59:33.589Z; queue-to-first-launch 30689.0s (codex 2026-12-15T08:31:02.601Z pid 34688); queue-to-final-launch 31357.531s (~8h42m37.5s; opencode 08:42:11.120Z pid 28096). 138 wake.deferred (80 build_in_progress:batch_build_pending, 34 build_in_progress:game_dll_building, 17 wake_quota, 7 build_in_progress:batch_build_active). 287 wake.daemon.error on wake-54ce97735055.json.tmp/.json (WinError 5 access denied 151, WinError 32 in use 70, Errno 13 permission denied 63, WinError 2 not found 3). Three wake.launched events for one wait_id: two codex (08:31:02.601Z pid 34688 and 08:31:02.661Z pid 31968, after three duplicate override/claim rows and a wake.failed Errno 13 at 08:31:02.603Z) plus opencode (08:42:11.120Z pid 28096 after three wake.retry rows). Exactly-once queue held; exactly-one-launch failed. The build-first rule held the wake on a pending Mode 3 batch for most of the delay. Read-only review; no fix claimed.

## Agent suggestion

### 2026-12-15T08:56:22.574Z — build-wait-reviewer

Occurrence 2026-12-15T01:08:17.537Z, wake-5ec946d396c0 for issue-5b200722f326 (game-dll-build wait during attempt game-dll-20261215T010817726364Z-06d877, generation 1266 published in 88.957 s). wake.queued 2026-12-15T01:09:19.258Z; queue-to-first-launch 26503.726 s (codex 2026-12-15T08:31:02.984Z pid 18024); two wake.retry 08:31:47.942Z/08:31:48.113Z; queue-to-final-launch 27422.707 s (~7h37m2.7s; opencode 08:46:21.965Z pid 15216) after concurrent daemon race (two overrides/adapters/claims by pids 5052 & 18392, one launched, one wake.failed WinError 32). 120 wake.deferred (69 batch_build_pending, 28 game_dll_building, 16 wake_quota, 7 batch_build_active). 134 wake.daemon.error on wake-5ec946d396c0.json.tmp/.json (WinError 5 83, Errno 13 26, WinError 32 24, WinError 2 1). Two wake.launched events for one wait_id: queue-once held, launch-once failed. Read-only review; no fix claimed.

## Agent suggestion

### 2026-12-15T09:03:26.222Z — build-wait-reviewer

Occurrence append for late/duplicate over-budget reviewer wake dispatch (issue-a62a7ec8e306, wait game-dll-build:2026-12-15T03:11:11.580Z, wake-ec1f08d7a4c1). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- wake.queued 2026-12-15T03:12:13.866Z (agent build-wait-reviewer, condition manual, issue issue-a62a7ec8e306); one request file .dev/agent-wake/requests/wake-ec1f08d7a4c1.json (created 03:12:13.860Z, attempts 2, defer_seconds 20440).
- 87 wake.deferred 03:12:15.426Z to 08:47:13.821Z (45 build_in_progress:batch_build_pending, 19 build_in_progress:game_dll_building, 16 wake_quota, 7 build_in_progress:batch_build_active); 185 wake.daemon.error events on wake-ec1f08d7a4c1.json.tmp/.json from 03:14:09.118Z to 08:52:56.716Z across 6 daemon PIDs (29412:43, 2440:41, 772:40, 26100:37, 18392:12, 5052:12): WinError 5 access denied 119, Errno 13 permission denied 35, WinError 32 in use 30, WinError 2 not found 1.
- First override 2026-12-15T08:46:22.048Z pid 5052 (defer_override:resource_pressure:ram:1788mb, age 20048.2 s) -> wake.claimed(codex) 08:46:22.088Z -> wake.launched(codex) 08:46:22.157Z pid 16612; two wake.retry(opencode) at 08:47:13.333Z and 08:47:13.357Z; second/third overrides 08:52:56.592Z pid 29412 and 08:52:56.595Z pid 2440 (ram:2220mb, age 20442.7 s) -> two wake.adapter(opencode) and two wake.claimed(opencode) 08:52:56.608-613Z -> one wake.launched(opencode) 08:52:56.717Z pid 34008 -> wake.session 08:52:59.343Z / wake.session.opened 08:52:59.629Z (session ses_d871859baffe13bNZaxdheRh2p, attempts 1).
- Queue-to-first-launch 20,048.282 s (~5 h 34 m 8 s); queue-to-final-launch 20,442.851 s (~5 h 40 m 43 s); two wake.launched events for one wait_id (exactly-once queue held; exactly-one-launch failed).
- Waited-on build game-dll-20261215T031111916764Z-c22993 FAILED in compile after 698.289 s (no generation published), so this occurrence is dispatch deferral/latency plus duplicate launch on an actual slow failed build, not a stalled builder.

## Review (occurrences-appended)

### 2026-12-15T09:06:52.157Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for late/duplicate over-budget reviewer wake dispatch (issue-72182eab47b2, wait game-dll-build:2026-12-15T03:24:06.028Z, wake-01bc96b3e74d). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- wake.queued 2026-12-15T03:25:07.573Z (agent build-wait-reviewer, condition manual, issue issue-72182eab47b2); one request file .dev/agent-wake/requests/wake-01bc96b3e74d.json (created 03:25:07.570Z); request attempts=2, defer_seconds=19798, child_pid 23348, follower_pid 32084, session_id ses_d87165a3effeqCe21rtzCiSlmk, status launched.
- 98 wake.deferred 2026-12-15T03:25:08.836Z to 08:53:43.649Z (52 build_in_progress:batch_build_pending, 22 build_in_progress:game_dll_building, 17 wake_quota, 7 build_in_progress:batch_build_active); 179 wake.daemon.error events on wake-01bc96b3e74d.json.tmp/.json from 03:29:48.064Z to 08:53:49.699Z across 6 daemon PIDs (29412:35, 5052:19, 2440:45, 26100:38, 18392:15, 772:27): WinError 5 access denied 144, WinError 32 in use 17, Errno 13 permission denied 18.
- First override 2026-12-15T08:52:56.646Z pid 772 (defer_override:resource_pressure:ram:2198mb, age 19669.1 s) -> wake.claimed 08:52:56.660Z adapter codex -> wake.launched 08:52:57.331Z pid 32180. Two wake.retry events 08:53:42.668Z pid 5052 and 08:53:42.690Z pid 18392 switched to opencode after ~45.3 s.
- Second override 2026-12-15T08:55:07.689Z pid 5052 (ram:2311mb, age 19800.1 s) -> wake.adapter opencode 08:55:07.702Z -> wake.claimed 08:55:07.706Z -> wake.launched 08:55:07.727Z pid 23348. wake.session 08:55:08.502Z pid 18392 and 08:55:08.528Z pid 32084; wake.session.opened 08:55:08.960Z pid 32084.
- Queue-to-first-launch 19,669.758 s (~5 h 27 m 50 s); queue-to-final-launch 19,800.154 s (~5 h 30 m 0 s); wait-start-to-final-launch 19,861.699 s (~5 h 31 m 2 s). Two wake.launched events for one wait_id (queue-once held; launch-once failed). Waited-on build was game-dll-20261215T032406367221Z-471ebb (failed compile at 401.006 s, not stalled).

## Review (occurrences-appended)

### 2026-12-15T09:15:18.760Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for late/duplicate over-budget reviewer wake dispatch (issue-1efc3d386678, wait game-dll-build:2026-12-15T03:32:01.155Z, wake-3f42070ebe4a). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- wake.queued 2026-12-15T03:33:03.374Z (agent build-wait-reviewer, condition manual, issue issue-1efc3d386678); one request file .dev/agent-wake/requests/wake-3f42070ebe4a.json (created 03:33:03.371Z); request attempts=2, defer_seconds=19991, child_pid 35712, follower_pid 6820, session_id ses_d870c24d9ffeG5VDYTiO5j1hRf, status launched.
- 96 wake.deferred 2026-12-15T03:33:04.499Z to 09:05:35.249Z (52 build_in_progress:batch_build_pending, 19 wake_quota, 18 build_in_progress:game_dll_building, 7 build_in_progress:batch_build_active); 264 wake.daemon.error events on wake-3f42070ebe4a.json.tmp/.json from 03:33:54.781Z to 09:05:46.534Z across 6 daemon PIDs (29412:58, 2440:56, 772:52, 26100:49, 5052:26, 18392:23): WinError 5 access denied 180, Errno 13 permission denied 45, WinError 32 in use 37, WinError 2 file not found 2.
- First override 2026-12-15T09:04:45.123Z pid 18392 (defer_override:resource_pressure:ram:2268mb, age 19901.8 s) -> wake.claimed 09:04:45.137Z adapter codex -> wake.launched 09:04:45.193Z pid 5056. wake.retry 09:05:33.883Z pid 18392 switched to opencode after 48.690 s.
- Second override 2026-12-15T09:06:16.723Z pid 18392 (ram:1482mb, age 19993.4 s) -> wake.adapter opencode 09:06:16.745Z -> wake.claimed 09:06:16.748Z -> wake.launched 09:06:16.773Z pid 35712. wake.session 09:06:17.940Z pid 6820; wake.session.opened 09:06:18.459Z pid 6820 (attempts=1).
- Queue-to-first-launch 19,901.819 s (~5 h 31 m 42 s); queue-to-final-launch 19,993.399 s (~5 h 33 m 13 s); wait-start-to-final-launch 20,055.618 s (~5 h 34 m 16 s). Two wake.launched events for one wait_id (queue-once held; launch-once failed). Waited-on build was game-dll-20261215T033201497754Z-13d233 (succeeded, published generation 1273 at 349.898 s, not stalled).

## Review (occurrences-appended)

### 2026-12-15T09:19:25.274Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for late/duplicate over-budget reviewer wake dispatch (issue-4611062ade7b, wait exe-build:17:2026-12-15T03:39:40.070Z, wake-e0d5c978394e). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- wake.queued 2026-12-15T03:40:41.856Z (agent build-wait-reviewer, condition manual, issue issue-4611062ade7b); one request file .dev/agent-wake/requests/wake-e0d5c978394e.json (created_utc 03:40:41.850Z); request attempts=2, defer_seconds=19607, child_pid 35232, session_id ses_d870af9deffeQ13Z2Rz44vBPpp, status launched.
- 79 wake.deferred 2026-12-15T03:40:43.309Z to 09:06:17.735Z (44 build_in_progress:batch_build_pending, 15 wake_quota, 13 build_in_progress:game_dll_building, 7 build_in_progress:batch_build_active); 133 wake.daemon.error events on wake-e0d5c978394e.json.tmp/.json from 03:44:50.945Z to 09:07:28.056Z across 6 daemon PIDs (26100:32, 772:30, 29412:29, 2440:27, 5052:9, 18392:6): WinError 5 access denied 104, Errno 13 permission denied 16, WinError 32 in use 13.
- First override 2026-12-15T09:05:33.887Z pid 18392 (defer_override:resource_pressure:ram:1607mb, age 19492.0 s) -> wake.claimed(codex) 09:05:33.904Z -> wake.launched(codex) 09:05:33.931Z pid 28804. wake.retry to opencode 09:06:16.806Z pid 18392.
- Second override 2026-12-15T09:07:33.228Z pid 18392 (ram:1860mb, age 19611.4 s) -> wake.adapter opencode 09:07:33.238Z -> wake.claimed(opencode) 09:07:33.242Z -> wake.launched(opencode) 09:07:33.272Z pid 35232; wake.session 09:07:33.961Z pid 2440; wake.session.opened 09:07:34.512Z pid 28072 (attempts=1).
- Queue-to-first-launch 19,492.075 s (~5 h 24 m 52 s); queue-to-final-launch 19,611.416 s (~5 h 26 m 51 s); wait-start-to-final-launch 19,673.202 s (~5 h 27 m 53 s); first-to-final launch 119.341 s. Two wake.launched events for one wait_id (queue-once held; launch-once failed). Waited-on EXE build attempt exe-build-20261214T223940-1863d6a7 succeeded and published 2026-12-15T03:40:54.990869Z at 74.921 s, not stalled.

## Agent suggestion

### 2026-12-15T09:28:36.009Z — build-wait-reviewer

Occurrence 2026-12-15T05:37:46.540Z, wake-6a8c1b0f87c8 for issue-22384032bcff (game-dll-build wait during attempt game-dll-20261215T053746863487Z-c11712, gen 1274; attempt failed at changed_source_preflight in 82.855s). wake.queued 2026-12-15T05:38:48.260Z; first wake.launched 09:17:18.982Z codex pid 23496 (queue-to-first-launch 13050.722s ~3h37m30.7s? compute 05:38:48.260->09:17:18.982=3h38m30.722s=13110.722s); final wake.launched 09:19:46.600Z opencode pid 24488 (queue-to-final 13258.34s ~3h40m58.3s); wake.retry opencode 09:18:05.569Z. 69 wake.deferred 05:38:49.487Z..09:18:05.917Z: 33 build_in_progress:batch_build_pending, 16 wake_quota, 14 build_in_progress:game_dll_building, 6 build_in_progress:batch_build_active. 95 wake.daemon.error 05:40:57.941Z..09:19:40.408Z on wake-6a8c1b0f87c8.json.tmp/.json (WinError 5 access denied 71, Errno 13 permission denied 16, WinError 32 in use 8). Three wake.launched events (codex 09:17:18.982Z pid 23496; opencode 09:19:46.044Z pid 2340; opencode 09:19:46.600Z pid 24488), a wake.failed Errno 13 at 09:19:45.997Z, and two wake.session.opened events 09:19:48.034Z/09:19:48.427Z with the same session ses_d86ffc944ffe4KEb0VNt3qNBEJ. Exactly-once queue held; exactly-one-launch failed. Read-only review; no fix claimed.

## Agent suggestion

### 2026-12-15T09:28:45.341Z — build-wait-reviewer

Correction to the previous wake-6a8c1b0f87c8 occurrence note: queue-to-first-launch for wake-6a8c1b0f87c8 is 13110.722s (3h38m30.722s), 05:38:48.260Z -> 09:17:18.982Z; queue-to-final-launch is 13258.34s (3h40m58.3s). The parenthetical drafting arithmetic in the prior suggestion was wrong; all event timestamps stand.

## Agent suggestion

### 2026-12-15T09:29:53.775Z — build-wait-reviewer

Duplicate-session confirmation for occurrence 2026-12-15T05:37:46.540Z, wake-6a8c1b0f87c8 for issue-22384032bcff (attempt game-dll-20261215T053746863487Z-c11712, gen 1274 failed at changed_source_preflight in 82.855s). The duplicate opencode launch produced two live build-wait-reviewer sessions for the same wake prompt: ses_d86ffc944ffe4KEb0VNt3qNBEJ (linked context ctx-aac3af3eebce) and ses_d86ffcba1ffeH58D0mddcxtuKf (linked context ctx-3697d9642e5c), both at 2026-12-15T09:19:46.6-09:19:47.2Z with identical quote_hash c090e870ba6b4162c1435ad9750b9902912236580a216eabc76a1005e1c16f48. The first session appended review 1195 to issue-22384032bcff at 09:28:22.798Z; the second independently verified the same facts and deliberately did not append a duplicate review. This is direct evidence that exactly-one-launch failure can duplicate reviewer work, not only duplicate launch records. Read-only; no source edit or fix claimed.

## Review (occurrences-appended)

### 2026-12-15T09:31:36.286Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for late/duplicate over-budget reviewer wake dispatch (issue-d26c5dd08d8e, wait game-dll-build:2026-12-15T03:44:19.986Z, wake-9bb545491bf3). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- wake.queued 2026-12-15T03:45:21.496Z (agent build-wait-reviewer, issue issue-d26c5dd08d8e, condition manual); one request file .dev/agent-wake/requests/wake-9bb545491bf3.json (created 03:45:21.492Z); request attempts=2, defer_seconds=19960, child_pid 16612, follower_pid 8568, session_id ses_d8701542cffeAyqjjfKfRK3TR9, status launched.
- 84 wake.deferred 2026-12-15T03:45:23.130Z to 09:17:20.054Z (45 build_in_progress:batch_build_pending, 18 wake_quota, 14 build_in_progress:game_dll_building, 7 build_in_progress:batch_build_active); 142 wake.daemon.error events on requests/wake-9bb545491bf3.json.tmp/.json from 03:50:27.707Z to 09:15:23.279Z across 6 daemon PIDs (772:30, 2440:24, 5052:16, 26100:29, 18392:14, 29412:29): WinError 5 access denied 97, Errno 13 permission denied 28, WinError 32 in use 17.
- First override 2026-12-15T09:16:28.038Z pid 5052 (defer_override:resource_pressure:ram:1598mb, age 19866.5 s) -> wake.claimed(codex) 09:16:28.053Z -> wake.launched(codex) 09:16:28.091Z pid 25752. wake.retry to opencode 09:17:18.921Z pid 18392 after 50.830 s.
- Second override 09:18:05.511Z pid 2440 (ram:1652mb, age 19964.0 s) -> wake.adapter opencode 09:18:05.529Z -> wake.claimed(opencode) 09:18:05.531Z -> wake.launched(opencode) 09:18:05.545Z pid 16612; wake.session 09:18:06.796Z pid 8568 and 09:18:07.129Z pid 18392; wake.session.opened 09:18:07.024Z pid 8568 (attempts=1).
- Queue-to-first-launch 19,866.595 s (~5 h 31 m 6.6 s); queue-to-final-launch 19,964.049 s (~5 h 32 m 44 s); wait-start-to-final-launch 19,965.559 s (~5 h 32 m 45.6 s); first-to-final launch 97.454 s. Two wake.launched events for one wait_id (queue-once held; launch-once failed). Waited-on build game-dll-20261215T034420465447Z-0b048e succeeded and published generation 1274 at 94.925 s, not stalled.
- Additional pathology: the synchronous dev-loop.wait.reviewer-wake event at logs/2026-12-15/20261215_034100/dev-loop/events.jsonl:61 (03:45:22.698Z) carries adapter codex, queued true and launch_error PermissionError WinError 5 from agent-wake.py run_once -> _record_deferral -> write_json os.replace on unrelated old request requests/wake-f7afd112911c.json.tmp -> .json (wake-f7afd112911c is issue-1767801be637, queued 2026-12-14T21:17:40Z, status delivered, attempts 2). Same run --once drain cross-request interference class as the existing misattribution note; wait_id/issue/wake.queued fields remain correct.

## Review (occurrences-appended)

### 2026-12-15T09:39:02.525Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for late/duplicate over-budget reviewer wake dispatch (issue-9fece2eed103, wait game-dll-build:2026-12-15T05:39:45.326Z, wake-1009e3cf5851). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- wake.queued 2026-12-15T05:40:47.262Z (agent build-wait-reviewer, issue issue-9fece2eed103, condition manual); one request file .dev/agent-wake/requests/wake-1009e3cf5851.json (created_utc 05:40:47.258Z); request attempts=2, defer_seconds=13695, child_pid 752, follower_pid 2724, session_id ses_d86f74bfbfferv2TUbGWIR384B, status launched.
- 68 wake.deferred 2026-12-15T05:40:50.728Z to 09:20:37.348Z (34 build_in_progress:batch_build_pending, 16 wake_quota, 12 build_in_progress:game_dll_building, 6 build_in_progress:batch_build_active); 147 wake.daemon.error events on wake-1009e3cf5851.json.tmp/.json from 05:40:48.902Z to 09:28:59.520Z across 6 daemon PIDs (772:34, 2440:31, 26100:25, 5052:21, 29412:19, 18392:17): WinError 5 access denied 76, Errno 13 permission denied 36, WinError 32 in use 32, WinError 2 file not found 3.
- First override 2026-12-15T09:19:45.999Z pid 26100 (defer_override:resource_pressure:ram:1705mb, age 13138.7 s) -> wake.claimed(codex) 09:19:46.011Z -> wake.launched(codex) 09:19:46.121Z pid 13132; codex log shows model_not_found for gpt-6-luna with ChatGPT account at 09:19:47.960Z. wake.retry to opencode 09:20:34.447Z pid 5052 (48.326 s after codex launch); one further wake.deferred (wake_quota) at 09:20:37.348Z.
- Second override 09:29:02.995Z pid 26100 (defer_override:resource_pressure:ram:1677mb, age 13695.7 s) -> wake.adapter opencode 09:29:03.001Z -> wake.claimed(opencode) 09:29:03.006Z -> wake.launched(opencode) 09:29:03.022Z pid 752; wake.session 09:29:03.683Z pid 2724; wake.session.opened 09:29:03.870Z (session ses_d86f74bfbfferv2TUbGWIR384B, attempts=1).
- Queue-to-first-launch 13,138.859 s (~3 h 38 m 59 s); queue-to-final-launch 13,695.760 s (~3 h 48 m 16 s); wait-start-to-final-launch 13,757.696 s (~3 h 49 m 18 s); first-to-final launch 556.901 s (~9 m 17 s). Two wake.launched events for one wait_id (queue-once held; launch-once failed). Waited-on build game-dll-20261215T053945793933Z-ba1269 was progressing at trigger (compile phase began 05:40:05.158Z; 2 TUs compiled by 05:40:46.432Z trigger) and later failed compile at 317.679 s (generation 1274 not published), not stalled.
- Additional pathology: the synchronous dev-loop.wait.reviewer-wake event at logs/2026-12-15/20261215_044935/dev-loop/events.jsonl:100 (05:40:48.768Z) carries adapter codex, queued true and launch_error PermissionError [Errno 13] on unrelated older request requests/wake-a3015f3336e7.json.tmp (wake-a3015f3336e7 is issue-44844d71bd9a, created 2026-12-14T23:52:07.129Z, status delivered, attempts 2). Same synchronous run --once drain cross-request interference class as the existing misattribution note; wait_id/issue/wake.queued fields remain correct.

## Review (occurrences-appended)

### 2026-12-15T09:46:51.888Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for late/duplicate over-budget reviewer wake dispatch (issue-7652aeb2f475, wait game-dll-build:2026-12-15T06:26:09.849Z, wake-eedfd565d265). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- wake.queued 2026-12-15T06:27:10.984Z (agent build-wait-reviewer, issue issue-7652aeb2f475, condition manual); 45 wake.deferred events 06:27:12.936Z-09:32:54.743Z (7 build_in_progress:game_dll_building, 16 build_in_progress:batch_build_pending, 6 build_in_progress:batch_build_active, 16 wake_quota); 69 wake.daemon.error events 06:35:21.036Z-09:32:54.739Z across 6 daemon PIDs (2440:17, 772:24, 29412:12, 5052:5, 26100:10, 18392:1): WinError 5 access denied 53, Errno 13 permission denied 13, WinError 32 in use 3.
- First override 09:32:08.459Z pid 772 (defer_override:resource_pressure:ram:1836mb, age 11097.5 s) -> wake.claimed(codex) 09:32:08.468Z -> wake.launched(codex) 09:32:08.512Z pid 17476. wake.retry to opencode 09:32:53.212Z pid 18392 after 44.700 s; second override 09:32:57.178Z pid 5052 (ram:1814mb, age 11146.2 s) -> wake.adapter(opencode) 09:32:57.191Z -> wake.claimed(opencode) 09:32:57.193Z -> wake.launched(opencode) 09:32:57.210Z pid 33264; wake.session 09:32:57.882Z; wake.session.opened 09:32:58.193Z session_id ses_d86f3b93fffeXcCEaKbVNru1Co. Request file .dev/agent-wake/requests/wake-eedfd565d265.json: attempts=2, defer_seconds=11144, status launched, child_pid 33264, follower_pid 34916.
- Queue-to-first-launch 11097.528 s (~3 h 04 m 57.5 s); queue-to-final-launch 11146.226 s (~3 h 05 m 46.2 s); wait-start-to-final-launch 11207.361 s (~3 h 06 m 47.4 s). Queue-once held; launch-once failed (two wake.launched events for one wait).

## Review (occurrences-appended)

### 2026-12-15T09:49:57.235Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for late/duplicate over-budget reviewer wake dispatch (issue-207ff3ffbf83, wait exe-build:74:2026-12-15T06:19:37.865Z, wake-f0d5243378eb). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- wake.queued 2026-12-15T06:20:41.801Z (agent build-wait-reviewer, condition manual, issue issue-207ff3ffbf83); one request file .dev/agent-wake/requests/wake-f0d5243378eb.json (created_utc 06:20:41.797Z); request attempts=2, defer_seconds=11918, child_pid 34320, follower_pid 13104, session_id ses_d86edd61bffeFrag03483EoD4a, status launched.
- 48 wake.deferred 2026-12-15T06:20:43.524Z to 09:32:59.065Z (18 build_in_progress:batch_build_pending, 8 build_in_progress:game_dll_building, 6 build_in_progress:batch_build_active, 16 wake_quota); 167 wake.daemon.error events on wake-f0d5243378eb.json.tmp/.json (WinError 5 access denied 81, Errno 13 permission denied 52, WinError 32 in use 34) across six daemon PIDs (772:44, 2440:32, 26100:50, 29412:28, 5052:3, 18392:10).
- First override 2026-12-15T09:32:08.300Z pid 29412 (defer_override:resource_pressure:ram:1844mb, age 11486.5 s) and near-simultaneous override 09:32:08.316Z pid 26100 (ram:1843mb, age 11486.5 s) -> three wake.claimed(codex) 09:32:08.312/.326/.334Z (pids 29412, 26100, 2440) -> three wake.launched(codex) 09:32:08.371/.372/.444Z (pids 31064, 33576, 3596). wake.retry to opencode 09:32:57.176Z pid 5052 (49.0 s after first codex launch).
- Final override 09:39:22.954Z pid 18392 (defer_override:resource_pressure:ram:1532mb, age 11921.2 s) -> wake.adapter opencode 09:39:22.973Z -> wake.claimed(opencode) 09:39:22.977Z -> wake.launched(opencode) 09:39:23.000Z pid 34320; wake.session 09:39:23.811Z; wake.session.opened 09:39:24.242Z (session ses_d86edd61bffeFrag03483EoD4a, attempts=1).
- Queue-to-first-launch 11,486.570 s (~3 h 11 m 26.6 s); queue-to-final-launch 11,921.199 s (~3 h 18 m 41.2 s); wait-start-to-final-launch 11,985.135 s (~3 h 19 m 45.1 s); first-to-final launch 434.629 s. Four wake.launched events for one wait_id (queue-once held; exactly-one-launch and <=5 min dispatch target failed). Only one opencode session opened for this wake; no codex session ID recorded.
- Waited-on EXE build attempt exe-build-20261215T011937-fb9a4616 succeeded and published artifact 2026-12-15T06:21:01.501011Z (generation 74) in 83.8798 s total, 23.422 s after the 06:20:38.079Z trigger; not stalled. Resolution: synchronous dev-loop.wait.reviewer-wake record at logs/2026-12-15/20261215_044935/dev-loop/events.jsonl line 301 reports queued=true adapter=codex launch_error empty; launch_result lists deferred wake-f0d5243378eb at 06:20:43.524Z.

## Agent suggestion

### 2026-12-15T09:57:10.991Z — build-wait-reviewer

Occurrence (build-wait-reviewer wake-4387cc2ca064, issue-6477930842b8, wait game-dll-build:2026-12-15T07:39:21.059Z): wake wake-4387cc2ca064 queued once at 07:40:22.283Z; 31 wake.deferred (18 wake_quota, 6 batch_build_active, 5 batch_build_pending, 2 game_dll_building); 67 wake.daemon.error on request temp file (WinError 5=53, Errno 13=8, WinError 32=5, WinError 2=1); 3 defer overrides 09:48:05.647Z ram 1613mb and 09:51:16.073Z/.075Z ram 1677mb. Two claims/launches: codex pid 13324 09:48:05.764Z, wake.retry 09:48:49.146Z, one wake.failed Errno 13 09:51:16.088Z, opencode pid 34912 launched 09:51:16.110Z, session opened 09:51:16.808Z ses_d86e2f4a2ffehK4ODxgnDiDwrL (attempts=1, defer_seconds=7852). Queue-to-first-launch 7663.481s (~2h07m43.5s); queue-to-final-launch 7853.827s (~2h10m53.8s); wait-start-to-final-launch 7915.051s (~2h11m55.1s). Queue-once held; exactly-one-launch and <=5min target failed.

## Review (occurrences-appended)

### 2026-12-15T09:59:43.371Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for late/duplicate over-budget reviewer wake dispatch (issue-10d99cd131f0, wait game-dll-build:2026-12-15T06:34:20.048Z, wake-9465d2bc82a5). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- wake.queued 2026-12-15T06:35:21.102Z (agent build-wait-reviewer, issue issue-10d99cd131f0, condition manual); one request file .dev/agent-wake/requests/wake-9465d2bc82a5.json (created_utc 2026-12-15T06:35:21.099Z), attempts=2, defer_seconds=11605, status launched, child_pid 18856, follower_pid 25840, session_id ses_d86e532e2ffeWmAzrjev51vC6e.
- 48 wake.deferred events 06:35:22.268Z-09:48:07.484Z: 6 build_in_progress:game_dll_building, 16 build_in_progress:batch_build_pending, 6 build_in_progress:batch_build_active, 20 wake_quota.
- 117 wake.daemon.error events 06:35:27.075Z-09:48:12.929Z on requests/wake-9465d2bc82a5.json.tmp/.json across 6 daemon PIDs (772:30, 26100:24, 29412:23, 2440:17, 18392:13, 5052:10): WinError 5 access denied 52, Errno 13 permission denied 36, WinError 32 in use 29. First error: [WinError 5] Access is denied: 'C:\mimita-v9\.dev\agent-wake\requests\wake-9465d2bc82a5.json.tmp' -> 'C:\mimita-v9\.dev\agent-wake\requests\wake-9465d2bc82a5.json'.
- 5 wake.deferred.override events: 09:47:15.526Z/.530/.535/.557 (defer_override:resource_pressure:ram:1577mb, age_seconds 11514.4) and 09:48:49.091Z (ram:1719mb, age_seconds 11608.0). 5 wake.claimed events: 4 codex claims 09:47:15.538Z-.564Z and 1 opencode claim 09:48:49.100Z. 3 wake.launched events: codex pid 33056 09:47:15.594Z, duplicate codex pid 24408 09:47:15.681Z, and opencode pid 18856 09:48:49.115Z after wake.retry adapter opencode 09:48:05.644Z. wake.adapter(opencode) 09:48:49.098Z; wake.session 09:48:50.351Z; wake.session.opened 09:48:50.522Z session_id ses_d86e532e2ffeWmAzrjev51vC6e.
- Queue-to-first-launch 11514.492 s (~3 h 11 m 54.5 s); queue-to-final-launch 11608.013 s (~3 h 13 m 28.0 s); wait-start-to-final-launch 11669.067 s (~3 h 14 m 29.1 s). Queue-once held; launch-once failed (three launches, five claims, five overrides, 117 daemon errors). Far above the proposed <=5 min bound.

## Agent suggestion

### 2026-12-16T02:54:10.097Z — build-wait-reviewer

Occurrence (build-wait-reviewer wake-e25abc34b816, issue-49896f4102c8, wait game-dll-build:2026-12-15T15:57:19.166Z): wake wake-e25abc34b816 queued once at 2026-12-15T15:58:20.258Z (+0.659s after issue creation; request file created_utc 15:58:20.255Z, issue-49896f4102c8, agent build-wait-reviewer, condition manual); 116 wake.deferred 15:58:20.955Z-2026-12-16T02:31:40.968Z (77 build_in_progress:batch_build_pending, 39 build_in_progress:game_dll_building); 1 wake.deferred.override 2026-12-16T02:36:29.153Z reason defer_override:resource_pressure:ram:2183mb age_seconds 38288.9. Two claims/launches: codex claim/launch 23:54:57.702Z/.750Z pid 11960, wake.retry 23:55:48.891Z adapter opencode; opencode claim/launch 2026-12-16T02:36:29.162Z/.193Z pid 30200; wake.session 02:36:36.823Z; wake.session.opened 02:36:37.452Z session ses_d834aa34affeZQwN2bbT1jf56p attempts=2 defer_seconds=38283. Queue-to-first-launch 28597.495s (~7h56m37.5s); queue-to-final-launch 38288.938s (~10h38m8.9s); queue-to-session-opened 38297.197s (~10h38m17.2s). Queue-once held; single-launch and <=5min target failed.

## Agent suggestion

### 2026-12-16T02:56:02.388Z — build-wait-reviewer

Occurrence (build-wait-reviewer wake-0247f5287a04, issue-593f073a4ef8, wait game-dll-build:2026-12-15T15:42:55.776Z): wake-0247f5287a04 queued once at 2026-12-15T15:44:03.866Z; 118 wake.deferred events 15:44:04.827Z -> 2026-12-16T02:31:40.955Z (78 build_in_progress:batch_build_pending, 40 build_in_progress:game_dll_building; 0 wake_quota; 0 wake.daemon.error on the request path). First launch after 8 h 10 m of deferral: wake.claimed 2026-12-15T23:54:57.630Z codex, wake.launched 23:54:57.684Z pid 23228, wake.retry 23:55:48.878Z to opencode after ~51.2 s without session delivery, then 42 more deferrals. Final launch: wake.deferred.override 2026-12-16T02:36:28.946Z (defer_override:resource_pressure:ram:2183mb, age_seconds 39145.1), wake.adapter opencode 02:36:28.963Z, wake.claimed 02:36:28.968Z, wake.launched 02:36:29.128Z pid 25780, wake.session 02:36:36.743Z ses_d834aa348ffeSiza7peXY6DoJ5, wake.session.opened 02:36:46.471Z attempts=3. Queue-to-final-launch 39,145.262 s (~10 h 52 m 25.3 s); wait-start-to-final-launch 39,213.352 s. Queue-once held; launch-once failed (2 claims, 2 launches, 1 retry); <=5 min target failed. The waited-on build succeeded at 2026-12-15T15:47:40.003Z (generation 1285), ~10 h 39 m before reviewer delivery. Request file .dev/agent-wake/requests/wake-0247f5287a04.json; journal .dev/agent-wake/events.jsonl.

## Agent suggestion

### 2026-12-18T01:20:38.140Z — build-wait-reviewer

Occurrence (build-wait-reviewer wake-2f985804b202, issue-0a220f46aba6, wait game-dll-build:2026-12-15T16:01:44.354Z): wake-2f985804b202 queued once at 2026-12-15T16:02:46.087Z (agent build-wait-reviewer, issue issue-0a220f46aba6, condition manual; request file created_utc 16:02:46.084Z, attempts=2, defer_seconds=205216, status launched, child_pid 27396, follower_pid 31700, session_id ses_d79536be9ffexuZIoZPsfY4WZl). 417 wake.deferred events 2026-12-15T16:02:47.177Z-2026-12-18T00:57:53.983Z: 268 build_in_progress:batch_build_pending, 147 build_in_progress:game_dll_building, 2 wake_quota. 204 wake.daemon.error events 2026-12-15T22:42:15.056Z-2026-12-18T01:02:26.434Z on requests/wake-2f985804b202.json.tmp/.json across 3 daemon PIDs (28288:102, 27708:98, 15696:4): Errno 13 permission denied 104, WinError 32 in use 82, WinError 5 access denied 14. First override 2026-12-16T14:30:36.789Z (defer_override:resource_pressure:ram:749mb, age_seconds 80870.7) -> wake.claimed(codex) 14:30:36.814Z -> wake.launched(codex) 14:30:36.903Z pid 31068; wake.retry to opencode 14:31:48.080Z (no codex session recorded). Second override 2026-12-18T01:03:05.414Z (ram:2454mb, age_seconds 205219.3) -> wake.adapter(opencode) 01:03:05.453Z -> wake.claimed(opencode) 01:03:05.458Z -> wake.launched(opencode) 01:03:05.496Z pid 27396 -> wake.session 01:03:10.388Z-01:03:10.469Z -> wake.session.opened 01:03:12.404Z session ses_d79536be9ffexuZIoZPsfY4WZl. Queue-to-first-launch 80870.816 s (~22 h 27 m 50.8 s); queue-to-final-launch 205219.409 s (~57 h 0 m 19.4 s); wait-start-to-final-launch 205281.142 s (~57 h 1 m 21.1 s). Queue-once held; single-launch and prompt dispatch targets failed. The waited-on build attempt game-dll-20261215T160144808698Z-3c4fa7 failed compile at 2026-12-15T16:09:42.087Z, ~22 h 21 m before the first reviewer launch. Read-only review; no fix claimed.

## Review (occurrences-appended)

### 2026-12-18T01:22:22.667Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for late/duplicate reviewer wake dispatch (issue-46f20b7c7d71, wait game-dll-build:2026-12-15T16:16:46.522Z, wake-9c21645ea905). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- wake.queued 2026-12-15T16:17:47.250Z (agent build-wait-reviewer, issue issue-46f20b7c7d71, condition manual); one request file .dev/agent-wake/requests/wake-9c21645ea905.json (created_utc 2026-12-15T16:17:47.247Z), attempts=2, status=launched, defer_seconds=204315, child_pid 7428, session ses_d79536bedffeq6W48ejdeb1uFU, session_matched_utc 2026-12-18T01:03:10.474Z.
- 408 wake.deferred events 2026-12-15T16:17:48.123Z to 2026-12-18T00:57:54.013Z: 263 build_in_progress:batch_build_pending, 143 build_in_progress:game_dll_building, 2 wake_quota. Build gate is non-overridable at agent-wake.py:192-193. 58 wake.daemon.error events on wake-9c21645ea905.json.tmp/.json 2026-12-15T23:04:26.397Z to 2026-12-18T01:02:02.663Z across 4 daemon PIDs (27708:31, 28288:23, 15696:3, 9492:1): Errno 13 permission denied 32, WinError 32 in use 18, WinError 5 access denied 8.
- First override 2026-12-16T14:30:36.918Z (defer_override:resource_pressure:ram:749mb, age_seconds 79969.7) -> wake.claimed(codex) 14:30:36.934Z -> wake.launched(codex) 14:30:36.973Z pid 19180; codex log .dev/agent-wake/logs/2026-12-15T16-17-47.247Z-build-wait-reviewer.log shows model_not_found for gpt-6-luna with ChatGPT account plus model-cache unknown variant `max`; wake.retry to opencode 14:31:41.465Z.
- Second override 2026-12-18T01:03:05.580Z (defer_override:resource_pressure:ram:2454mb, age_seconds 204318.3) -> wake.adapter opencode 01:03:05.645Z -> wake.claimed(opencode) 01:03:05.664Z -> wake.launched(opencode) 01:03:05.758Z pid 7428 -> wake.session 01:03:10.401Z -> wake.session.opened 01:03:12.288Z.
- Queue-to-first-launch 79969.726 s (~22 h 12 m 49.7 s); queue-to-final-launch 204318.459 s (~56 h 45 m 18.5 s); wait-start-to-final-launch 204379.236 s (~56 h 46 m 19.2 s); first-to-final launch 124268.785 s (~34 h 31 m 8.8 s). Two wake.launched events for one wait_id (queue-once held; launch-once and <=5 min dispatch target failed).
- Waited-on build game-dll-20261215T161646876289Z-d19c1f (request build-request-680ae28ebb69) failed at 71.1 s in compile on src/vehicles/rocketsim-backend.cpp:512-513 (compile 60.7 s, 9 compiled/737 skipped, per docs/issues/capability/20261207-rocket-league-end-to-end-implementation-backlog-issue-76c1a6c2ff82.md:3243); original postmortem pruned. Not a stalled builder. Queue/stale-batch_pending root cause evidence appended to issue-07fe45ff3966; no duplicate issue created.

## Agent suggestion

### 2026-12-18T03:46:10.520Z — build-wait-reviewer

Occurrence (build-wait-reviewer wake-61d5c4bb76ae, issue-138d758920bf, wait game-dll-build:2026-12-15T16:19:53.724Z): wake-61d5c4bb76ae queued once at 2026-12-15T16:20:54.886Z (request file created_utc 16:20:54.884Z, attempts=2, defer_seconds=213176, status launched, child_pid 5736, follower_pid 9952, session_id ses_d78c94cc4ffeR9N5adJiFpEm64). 430 wake.deferred events 2026-12-15T16:20:55.681Z-2026-12-18T03:30:00.775Z (285 build_in_progress:batch_build_pending, 141 build_in_progress:game_dll_building, 4 wake_quota). 432 wake.daemon.error events 2026-12-15T23:06:51.360Z-2026-12-18T03:33:51.690Z on requests/wake-61d5c4bb76ae.json.tmp/.json across 3 daemon PIDs (28288:219, 27708:212, 15696:1): Errno 13 permission denied 252, WinError 32 in use 173, WinError 5 access denied 5, WinError 2 file not found 2. First override 2026-12-18T01:48:14.788Z (defer_override:resource_pressure:ram:2400mb, age_seconds 206839.9) -> wake.claimed(codex) 01:48:14.813Z -> wake.launched(codex) 01:48:14.881Z pid 3632; wake.retry to opencode 01:49:17.448Z/.458Z from two daemons, no codex session recorded. Second claim/launch wake.adapter(opencode) 2026-12-18T03:33:58.328Z -> wake.claimed(opencode) 03:33:58.333Z on PIDs 27708 and 28288 -> wake.launched(opencode) 03:33:58.396Z pid 5736 (PID 27708); duplicate daemon PID 28288 hit wake.failed 03:33:58.410Z WinError 32 on request file. wake.session 03:40:25.890Z ses_d78c94cc4ffeR9N5adJiFpEm64; wake.session.opened 03:42:43.342Z attempts=2. Queue-to-first-launch 206839.997 s (~57 h 27 m); queue-to-final-launch 213183.512 s (~59 h 13 m); wait-start-to-final-launch 213244.672 s (~59 h 14 m); queue-to-session 213571.006 s (~59 h 20 m). Queue-once held; launch-once and prompt delivery failed. The waited-on build request build-request-ee559356b1e8 published generation 1290 at 2026-12-15T16:21:02.342Z (~59 h before final launch). Read-only review; no fix claimed.

## Agent suggestion

### 2026-12-18T03:46:54.054Z — build-wait-reviewer

Occurrence (build-wait-reviewer wake-81b0811ebd8d, issue-81e30d001c81, wait game-dll-build:2026-12-15T16:55:32.179Z). Read-only; no fix claimed.

- Wake queued once at 2026-12-15T16:56:33.086Z (request file .dev/agent-wake/requests/wake-81b0811ebd8d.json created_utc 16:56:33.083Z, agent build-wait-reviewer, issue issue-81e30d001c81, condition manual, attempts=2, status launched, defer_seconds=211038, child_pid 10332, follower_pid 18264, session ses_d78c94a12ffeCQHNWHYakM35CL, session_matched_utc 2026-12-18T03:40:25.891Z).
- 422 wake.deferred rows 2026-12-15T16:56:33.954Z-2026-12-18T03:30:00.784Z: 280 build_in_progress:batch_build_pending, 138 build_in_progress:game_dll_building, 4 wake_quota.
- wake.deferred.override 2026-12-18T01:48:14.895Z (defer_override:resource_pressure:ram:2400mb, age_seconds 204701.8) -> wake.claimed(codex) 01:48:14.926Z -> wake.launched(codex) 01:48:14.960Z pid 31036; wake.retry to opencode 01:49:17.458Z/.467Z.
- Duplicate concurrent launch: two daemon PIDs (28288 and 27708) both emitted wake.adapter/wake.claimed/wake.launched for this single wake at 2026-12-18T03:33:58.592Z-03:33:59.287Z (opencode claims 03:33:58.644Z pid 28288 and 03:33:58.651Z pid 27708; launches 03:33:58.721Z pid 28732 and 03:33:59.287Z pid 10332). Two OpenCode sessions received the same prompt: ses_d78c94a12ffeCQHNWHYakM35CL and ses_d78c9491bffeZgF1Gz3xKPRkLL (tool_use rows for both session IDs in .dev/agent-wake/logs/2026-12-15T16-56-33.083Z-build-wait-reviewer.log; user contexts ctx-6e1dcec88a08 and ctx-734b216dc0e9 respectively). 3 claims, 3 launches for one wait_id.
- Queue-to-first-launch 204701.96s (~56h 51m 42s); queue-to-final-launch 211046.5s (~58h 37m 26s); wait-start-to-final-launch 211106.9s.
- Waited-on build was not stalled: attempt game-dll-20261215T165532580118Z-0af3da succeeded via hot reload at 2026-12-15T16:56:39.120Z (generation 1292; .dev/dev-loop-console.log:1176746+ reports compiled=5 compile=46.659s link=3.077s total=62.51s worker=56.817s; .dev/post-build-verification/game-dll-20261215T165532580118Z-0af3da.json passed=true, duration_seconds=4.382). The 60s wait budget fired ~2.1s before this normal-length DLL build finished. Root dev-loop journal rows for dev-loop.wait.over_budget / reviewer-wake are not retained for 2026-12-15 (logs/2026-12-15 has only 20261215_154124/run.json, no dev-loop/events.jsonl). Review recorded on issue-81e30d001c81.

## Agent suggestion

### 2026-12-18T03:47:37.118Z — build-wait-reviewer

Occurrence (build-wait-reviewer wake-81b0811ebd8d, issue-81e30d001c81, wait game-dll-build:2026-12-15T16:55:32.179Z): wake-81b0811ebd8d queued once at 2026-12-15T16:56:33.086Z (request file created_utc 16:56:33.083Z, agent build-wait-reviewer, issue issue-81e30d001c81, condition manual; request attempts=2, defer_seconds=211038, status launched, child_pid 10332, follower_pid 18264, session_id ses_d78c94a12ffeCQHNWHYakM35CL). 422 wake.deferred events 2026-12-15T16:56:33.954Z-2026-12-18T03:30:00.784Z: 280 build_in_progress:batch_build_pending, 138 build_in_progress:game_dll_building, 4 wake_quota. 136 wake.daemon.error events 2026-12-15T22:53:55.007Z-2026-12-18T03:31:28.928Z on requests/wake-81b0811ebd8d.json.tmp/.json across 4 daemon PIDs (27708:67, 28288:62, 15696:5, 9492:2): Errno 13 permission denied 70, WinError 32 in use 52, WinError 5 access denied 14. First override 2026-12-18T01:48:14.895Z (defer_override:resource_pressure:ram:2400mb, age_seconds 204701.8, active_wakes 1) -> wake.claimed(codex) 01:48:14.926Z -> wake.launched(codex) 01:48:14.960Z pid 31036; codex log shows models-cache decode errors (unknown variant `max`) and no codex session; two wake.retry events to opencode 01:49:17.458Z and .467Z. Final deliver: two wake.adapter(opencode) 03:33:58.592Z/.636Z, two wake.claimed(opencode) 03:33:58.644Z/.651Z, two wake.launched(opencode) 03:33:58.721Z pid 28732 and 03:33:59.287Z pid 10332, wake.session 03:40:25.895Z, two wake.session.opened 03:42:43.269Z/.288Z session ses_d78c94a12ffeCQHNWHYakM35CL attempts=2. Two distinct OpenCode sessions actually received the identical prompt (ses_d78c94a12ffeCQHNWHYakM35CL and ses_d78c9491bffeZgF1Gz3xKPRkLL, per user contexts ctx-734b216dc0e9 and ctx-6e1dcec88a08) and both appended reviews to issue-81e30d001c81 (review 1229 at 03:46:32.662Z, review 1230 at 03:47:08.076Z). Queue-to-first-launch 204701.877s (~56h51m41.9s); queue-to-final-launch 211045.672s (~58h37m25.7s); wait-start-to-final-launch 211106.576s (~58h39m26.6s). Queue-once held; launch-once and <=5min dispatch failed (three wake.launched for one wake). The waited-on build published generation 1292 at 2026-12-15T16:56:36.548Z, ~56h37m before the final reviewer launch. Read-only review; no fix claimed.

## Agent suggestion

### 2026-12-18T13:43:09.812Z — build-wait-reviewer

Occurrence append for late/duplicate reviewer wake dispatch (issue-5e0ef8b2537c, wait game-dll-build:2026-12-15T17:08:11.492Z, wake-dc08e9296dd1). Read-only; no fix claimed. Reviewer: build-wait-reviewer.
- wake.queued once 2026-12-15T17:09:13.371Z (request file .dev/agent-wake/requests/wake-dc08e9296dd1.json created_utc 2026-12-15T17:09:13.368Z, agent build-wait-reviewer, issue issue-5e0ef8b2537c, condition manual; attempts=2, status launched, defer_seconds=246134, child_pid 6236, follower_pid 10624, session ses_d76a62c80ffeweMuBh5mIihCiL).
- 492 wake.deferred events 2026-12-15T17:09:14.738Z-2026-12-18T13:21:29.042Z: 342 build_in_progress:batch_build_pending, 143 build_in_progress:game_dll_building, 6 wake_quota, 1 build_in_progress:game_dll_progress_active.
- 3065 wake.daemon.error events 2026-12-15T23:02:14.073Z-2026-12-18T13:31:27.392Z on requests/wake-dc08e9296dd1.json.tmp/.json across daemon PIDs 28288:1557, 27708:1507, 15696:1 (Errno 13 permission denied 1752, WinError 32 in use 1293, WinError 5 access denied 14, WinError 2 file not found 6).
- First claim/launch codex 2026-12-18T03:34:08.917Z/03:34:19.005Z pid 3468, then wake.retry to opencode 03:42:47.891Z (no codex session recorded).
- Defer override 2026-12-18T13:31:33.700Z and .706Z (defer_override:resource_pressure:ram:2731mb, age_seconds 246140.3) -> wake.adapter opencode 13:31:33.718Z -> wake.claimed opencode 13:31:33.723Z -> two wake.launched opencode 13:31:33.919Z pid 22812 and 13:31:33.920Z pid 6236 -> two wake.session.opened 13:31:38.089Z/.470Z. Three wake.launched events for one wake (1 codex + 2 opencode).
- Duplicate prompt delivery recurred: two distinct OpenCode sessions posted the identical wake prompt (ctx-479ab049505f ses_d76a62c80ffeweMuBh5mIihCiL at 13:31:36.811Z and ctx-744ec35b1562 ses_d76a62c83ffeuSosgdcjQChe4f at 13:31:36.913Z, same quote_hash 9de05dc3b145ddfe73db1f9c813739744075934c1514c8e1653efca11d2dbaa7) and both reviewed issue-5e0ef8b2537c.
- Queue-to-first-launch 210305.637 s (~58 h 25 m 5.6 s); queue-to-final-launch 246140.551 s (~68 h 22 m 20.6 s); wait-start-to-final-launch 246202.427 s (~68 h 23 m 22.4 s). Queue-once held; launch-once, prompt-delivery, and <=5 min targets failed. Waited-on attempt abeb38 succeeded normally: generation 1293 published 2026-12-15T17:10:12.139Z, 59.928 s after trigger (post-build verification passed, hot_reload 4.004 s). Read-only review; no source edit or fix claimed.

## Agent suggestion

### 2026-12-18T13:43:26.696Z — build-wait-reviewer

Late/duplicate reviewer wake dispatch occurrence (wake-dc08e9296dd1, issue issue-5e0ef8b2537c, wait game-dll-build:2026-12-15T17:08:11.492Z). Read-only review; no fix claimed. Reviewer: build-wait-reviewer, session ses_d76a62c80ffeweMuBh5mIihCiL.
- Wake queued once at 2026-12-15T17:09:13.371Z (request .dev/agent-wake/requests/wake-dc08e9296dd1.json created_utc 17:09:13.368Z, agent build-wait-reviewer, issue issue-5e0ef8b2537c, condition manual, created +0.852 s after issue creation and +1.160 s after wait trigger). Queue-once held.
- 492 wake.deferred events 2026-12-15T17:09:14.738Z to 2026-12-18T13:21:29.042Z: 342 build_in_progress:batch_build_pending, 143 build_in_progress:game_dll_building, 6 wake_quota, 1 build_in_progress:game_dll_progress_active.
- 3065 wake.daemon.error events 2026-12-15T23:02:14.073Z to 2026-12-18T13:31:27.392Z on requests/wake-dc08e9296dd1.json.tmp/.json across 3 daemon PIDs (28288:1557, 27708:1507, 15696:1): Errno 13 permission denied 1752, WinError 32 in use 1293, WinError 5 access denied 14, WinError 2 file not found 6.
- First override/claim: wake.claimed(codex) 2026-12-18T03:34:08.917Z pid 28288 -> wake.launched(codex) 03:34:19.005Z pid 3468 (first launch ~58 h 25 m after queueing); codex log .dev/agent-wake/logs/2026-12-15T17-09-13.368Z-build-wait-reviewer.log shows model_not_found for gpt-6-luna with a ChatGPT account (and models-cache unknown variant `max`); wake.retry to opencode 03:42:47.891Z pid 27708; then 79 more deferrals to 13:21:29.042Z (72 batch_build_pending, 6 game_dll_building, 1 game_dll_progress_active).
- Final dispatch: two wake.deferred.override events 2026-12-18T13:31:33.700Z and .706Z (defer_override:resource_pressure:ram:2731mb, age_seconds 246140.3) from PIDs 27708 and 28288; wake.adapter(opencode) 13:31:33.718Z; wake.claimed(opencode) 13:31:33.723Z pid 27708; two wake.launched(opencode) at 13:31:33.919Z pid 22812 (daemon 27708) and 13:31:33.920Z pid 6236 (daemon 28288); three wake.session rows 13:31:35.804Z/.820Z/13:31:36.073Z; two wake.session.opened rows 13:31:38.089Z pid 10624 and 13:31:38.470Z pid 17704. Request file status launched, attempts=2, defer_seconds=246134, deferred_utc 13:21:29.039Z, claimed_utc 13:31:33.719Z, launched_utc 13:31:33.868Z, child_pid 6236, follower_pid 10624, session_id ses_d76a62c80ffeweMuBh5mIihCiL, session_matched_utc 13:31:36.002Z.
- Two distinct OpenCode sessions actually received the identical prompt: ses_d76a62c80ffeweMuBh5mIihCiL and ses_d76a62c83ffeuSosgdcjQChe4f (tool_use rows for both in .dev/agent-wake/logs/2026-12-15T17-09-13.368Z-build-wait-reviewer.log; contexts ctx-479ab049505f and ctx-744ec35b1562 respectively; both registered agent build-wait-reviewer at 13:36:55Z and 13:36:59Z and ran this review concurrently). 3 wake.launched events and 2 opencode claims/launches for one wait_id.
- Queue-to-first-launch 210305.637 s (~58 h 25 m 5.6 s); queue-to-final-launch 246140.552 s (~68 h 22 m 20.6 s); wait-start-to-final-launch 246202.428 s (~68 h 23 m 22.4 s); first-to-final-launch 35834.915 s (~9 h 57 m 14.9 s). Queue-once held; launch-once and prompt dispatch failed.
- The waited-on build request build-request-89f42dae8857 published generation 1293 at 2026-12-15T17:10:12.139Z and post-build verification passed (~68 h before final reviewer launch), so the late wake delivered no timely value for this wait occurrence.

## Review (occurrences-appended)

### 2026-12-19T18:25:50.459Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for late/duplicate over-budget reviewer wake dispatch (issue-00705d54965f, wait game-dll-build:2026-12-16T00:30:52.659Z, wake-e810528798a6). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- wake.queued 2026-12-16T00:31:54.375Z (agent build-wait-reviewer, issue issue-00705d54965f, condition manual); one request file .dev/agent-wake/requests/wake-e810528798a6.json (attempts=2, status launched, defer_seconds=322762, child_pid 29380, follower_pid 14264, session ses_d707faea1ffeimtuUQJ062M0gj).
- 689 wake.deferred events 2026-12-16T00:31:55.851Z to 2026-12-19T18:09:47.233Z: 505 build_in_progress:batch_build_pending, 173 build_in_progress:game_dll_building, 9 wake_quota, 1 build_in_progress:game_dll_progress_active, 1 build_in_progress:batch_build_active. Build gate is non-overridable at devscripts/agent-wake.py:192-193. 2807 wake.daemon.error events 2026-12-17T20:06:12.481Z to 2026-12-19T18:11:16.997Z on requests/wake-e810528798a6.json.tmp/.json across daemon PIDs 12440:1348, 2424:1239, 27708:97, 28288:85, 28604:35, 7620:3 (Errno 13 permission denied 1532, WinError 32 in use 1196, WinError 5 access denied 50, WinError 2 not found 29).
- First override 2026-12-19T10:16:12.368Z/.374Z (defer_override:resource_pressure:ram:2534mb, age_seconds 294258.0) from daemon PIDs 12440 and 2424; wake.claimed(codex) 10:16:12.406Z; wake.failed 10:16:12.407Z pid 12440 (WinError 32 rewriting request JSON); wake.launched(codex) 10:16:12.540Z pid 27432. Codex log shows models-cache unknown variant `max` and model_not_found for gpt-6-luna with a ChatGPT account; wake.retry to opencode 10:17:06.246Z.
- Final dispatch: wake.adapter(opencode) 2026-12-19T18:11:20.697Z -> wake.claimed(opencode) 18:11:20.700Z -> wake.launched(opencode) 18:11:20.728Z pid 29380 -> wake.session 18:11:23.119Z -> wake.session.opened 18:11:23.671Z.
- Queue-to-first-launch 294258.165 s (~81 h 44 m 18 s); queue-to-final-launch 322766.353 s (~89 h 39 m 26 s); wait-start-to-final-launch 322828.069 s (~89 h 40 m 28 s); first-to-final launch 28508.188 s (~7 h 55 m 8 s). Two wake.launched events for one wait_id (queue-once held; launch-once and <=5 min dispatch target failed). Queue/stale-batch_pending/daemon-race root-cause evidence appended as a suggestion to issue-07fe45ff3966. No code fix claimed.

## Review (occurrences-appended)

### 2026-12-19T18:27:59.111Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for late/duplicate over-budget reviewer wake dispatch (issue-50a8b14e6a59, wait game-dll-build:2026-12-16T00:48:22.786Z, wake-6bffe8eb50ec). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- wake.queued 2026-12-16T00:49:23.968Z (agent build-wait-reviewer, issue issue-50a8b14e6a59, condition manual); one request file .dev/agent-wake/requests/wake-6bffe8eb50ec.json (created_utc 2026-12-16T00:49:23.965Z, attempts=2, defer_seconds=321713, deferred_utc 2026-12-19T18:09:47.243Z, status launched, child_pid 29396, session ses_d707fae7dffeH4sVuZZmMoKbWj).
- 694 wake.deferred events 2026-12-16T00:49:25.048Z to 2026-12-19T18:09:47.249Z: 512 build_in_progress:batch_build_pending, 171 build_in_progress:game_dll_building, 9 wake_quota, 1 build_in_progress:game_dll_progress_active, 1 build_in_progress:batch_build_active.
- 571 wake.daemon.error events 2026-12-17T20:34:44.842Z to 2026-12-19T18:07:46.698Z on wake-6bffe8eb50ec.json.tmp/.json: 334 Errno 13 Permission denied, 197 WinError 32 in use, 36 WinError 5 access denied, 4 WinError 2 not found; daemon PIDs 2424:243, 12440:202, 27708:58, 28288:44, 28604:13, 7620:7, 20292:4.
- First launches: two defer_override 2026-12-19T10:16:12.412Z/.614Z (defer_override:resource_pressure:ram:2534mb, age_seconds 293208.4/293208.6) -> wake.claimed(codex) 10:16:12.436Z/.703Z -> wake.launched(codex) 10:16:12.530Z pid 14288 and 10:16:12.879Z pid 22888. Wake log .dev/agent-wake/logs/2026-12-16T00-49-23.965Z-build-wait-reviewer.log shows codex model errors (`Unknown model gpt-6-luna`, models cache unknown variant `max`) and no review row was produced by either launch; wake.retry to opencode 10:17:06.252Z.
- Final dispatch: wake.adapter(opencode) 2026-12-19T18:11:20.768Z -> wake.claimed(opencode) 18:11:20.771Z -> wake.launched(opencode) 18:11:20.804Z pid 29396 -> wake.session 18:11:23.114Z/.973Z -> wake.session.opened 18:11:25.813Z.
- Queue-to-first-launch 293208.562 s (~81 h 26 m 48.6 s); queue-to-final-launch 321716.836 s (~89 h 21 m 56.8 s); wait-start-to-final-launch 321778.018 s (~89 h 22 m 58 s). Queue-once held; launch-once and bounded dispatch failed.

## Review (occurrences-appended)

### 2026-12-19T18:49:56.052Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence appended from issue-2a4f2fc2fa99 review (build-wait-reviewer, wait game-dll-build:2026-12-16T01:19:07.173Z). One wake wake-6c283e81c703 queued 2026-12-16T01:20:09.061Z for issue-2a4f2fc2fa99; 700 wake.deferred rows 2026-12-16T01:20:10.405Z to 2026-12-19T18:35:04.396Z (513 build_in_progress:batch_build_pending, 171 build_in_progress:game_dll_building, 12 wake_quota, 3 build_in_progress:batch_build_active, 1 build_in_progress:game_dll_progress_active) plus one wake.deferred.override 2026-12-19T10:16:12.569Z (defer_override:resource_pressure:ram:2534mb); 253 wake.daemon.error rows 2026-12-16T20:15:19.929Z to 2026-12-19T18:35:00.590Z on requests/wake-6c283e81c703.json(.tmp) (Errno 13=150, WinError 32=84, WinError 5=15, WinError 2=4); three wake.launched events for one wake: codex 2026-12-19T10:16:13.240Z pid 6380, codex 18:11:23.776Z pid 25140, opencode 18:37:05.877Z pid 3352 after wake.retry 18:12:22.809Z. Queue-to-first-launch 291364.179 s (~80 h 56 m 4 s); queue-to-final-launch 321416.816 s (~89 h 17 m 0 s); first-to-final 30052.637 s (~8 h 20 m 53 s). Exactly-once queue held; launch-once and <=5 min dispatch targets failed. First codex run log shows models-cache 'unknown variant max' and unknown model gpt-6-luna. No source change or fix claimed.

## Review (occurrences-appended)

### 2026-12-19T18:52:54.729Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for late/duplicate over-budget reviewer wake dispatch (issue-79bf94439826, wait game-dll-build:2026-12-16T01:22:20.223Z, wake-b2c1def9f02f). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- wake.queued 2026-12-16T01:23:21.878Z (agent build-wait-reviewer, issue issue-79bf94439826, condition manual); one request file .dev/agent-wake/requests/wake-b2c1def9f02f.json (created_utc 2026-12-16T01:23:21.872Z, attempts=2, defer_seconds=321221, deferred_utc 2026-12-19T18:35:04.403Z, status launched, child_pid 27688, session ses_d70681a77ffelYRizm9RrLzbxV).
- 694 wake.deferred events 2026-12-16T01:23:23.151Z to 2026-12-19T18:35:04.407Z: 511 build_in_progress:batch_build_pending, 168 build_in_progress:game_dll_building, 11 wake_quota, 3 build_in_progress:batch_build_active, 1 build_in_progress:game_dll_progress_active.
- 164 wake.daemon.error events 2026-12-17T20:09:21.162Z to 2026-12-19T18:30:39.866Z on wake-b2c1def9f02f.json.tmp/.json: 96 Errno 13 Permission denied, 37 WinError 32 in use, 27 WinError 5 access denied, 4 WinError 2 not found; daemon PIDs 2424:45, 12440:35, 28288:34, 27708:27, 28604:14, 7620:8, 20292:1.
- First launch: wake.claimed(codex) 2026-12-19T18:11:23.842Z -> wake.launched(codex) 18:11:24.150Z pid 21664. Wake log .dev/agent-wake/logs/2026-12-16T01-23-21.872Z-build-wait-reviewer.log records codex models-cache unknown variant `max` (18:11:30.043Z), Unknown model gpt-6-luna, and HTTP 400 "The 'gpt-6-luna' model is not supported when using Codex with a ChatGPT account."; wake.retry(opencode) 18:12:28.248Z ("previous adapter process exited; trying fallback", 64.098 s after codex launch); no review row produced by codex launch.
- Final dispatch: wake.adapter(opencode) 2026-12-19T18:37:05.951Z -> wake.claimed(opencode) 18:37:05.956Z -> wake.launched(opencode) 18:37:05.993Z pid 27688 -> wake.session 18:37:08.542Z/.581Z -> wake.session.opened 18:37:09.324Z.
- Queue-to-first-launch 319682.278 s (~88 h 48 m 2 s); queue-to-final-launch 321224.121 s (~89 h 13 m 44 s); wait-start-to-final-launch 321285.770 s (~89 h 14 m 46 s); first-to-final 1541.843 s (~25 m 42 s). Queue-once held; launch-once and bounded dispatch failed (two wake.launched events for one wait_id).

## Review (occurrences-appended)

### 2026-12-19T19:22:42.371Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence evidence for issue-b2428229c8d0, wait game-dll-build:2026-12-16T01:45:48.013Z, wake-b7bb13cedbcd. Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- One wake.queued 2026-12-16T01:46:49.931Z for agent build-wait-reviewer, issue issue-b2428229c8d0, condition manual; one request file .dev/agent-wake/requests/wake-b7bb13cedbcd.json references the issue.
- First launch codex: wake.claimed(codex) 2026-12-19T18:37:16.578Z -> wake.launched(codex) 18:37:20.016Z pid 20596 (codex log .dev/agent-wake/logs/2026-12-16T01-46-49.928Z-build-wait-reviewer.log shows models-cache 'unknown variant max' errors); wake.retry(opencode) 18:38:40.200Z; no review row resulted from the codex launch.
- Final launch opencode: wake.deferred.override 2026-12-19T19:03:53.378Z (reason defer_override:resource_pressure:cpu:86pct, age_seconds 321423.4) -> wake.adapter(opencode) 19:03:53.515Z -> wake.claimed(opencode) 19:03:53.598Z -> wake.launched(opencode) 19:03:53.831Z pid 14720 -> wake.session 19:04:10.401Z/.684Z ses_d704f8601ffei8n3QMkDvizfaJ -> wake.session.opened 19:04:16.077Z attempts 1. Request file status launched, attempts=2, defer_seconds=321417, follower started 19:03:54.002Z.
- Queue-to-first-launch 319830.085 s (~88 h 50 m 30 s); queue-to-final-launch 321423.900 s (~89 h 17 m 4 s); wait-start-to-final-launch 321485.818 s (~89 h 18 m 6 s); first-to-final-launch 1593.815 s (~26 m 34 s). Two wake.launched events for one queued wake; launch-once and <=5 min dispatch targets failed.
- 696 wake.deferred rows 2026-12-16T01:46:51.161Z to 2026-12-19T19:00:45.526Z (508 build_in_progress:batch_build_pending, 168 build_in_progress:game_dll_building, 16 wake_quota, 3 build_in_progress:batch_build_active, 1 build_in_progress:game_dll_progress_active) and 151 wake.daemon.error rows on requests/wake-b7bb13cedbcd.json.tmp/.json (99 Errno 13, 30 WinError 32, 22 WinError 5; daemon PIDs 27708:34, 28288:33, 2424:41, 12440:33, 20292:2, 28604:5, 7620:3). Queue/daemon occurrence evidence appended to issue-07fe45ff3966.

## Review (occurrences-appended)

### 2026-12-19T19:22:49.148Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for late/duplicate over-budget reviewer wake dispatch (issue-3c11f7c7d154, wait game-dll-build:2026-12-16T01:33:22.328Z, wake-8c26158b4d8d). Read-only; no fix claimed.

- One request file .dev/agent-wake/requests/wake-8c26158b4d8d.json for one issue; wake.queued once 2026-12-16T01:34:24.717Z (agent build-wait-reviewer, issue issue-3c11f7c7d154, condition manual); created_utc 2026-12-16T01:34:24.711Z, attempts=2, defer_seconds=322163, deferred_utc 2026-12-19T19:00:45.467Z, status launched, child_pid 20408, session ses_d704f8604ffeRnyM1JyGURW58g.
- 697 wake.deferred events 2026-12-16T01:34:26.238Z to 2026-12-19T19:00:45.472Z: 507 build_in_progress:batch_build_pending, 170 build_in_progress:game_dll_building, 16 wake_quota, 3 build_in_progress:batch_build_active, 1 build_in_progress:game_dll_progress_active; plus wake.deferred.override 2026-12-19T19:03:52.878Z (defer_override:resource_pressure:cpu:86pct).
- 172 wake.daemon.error events 2026-12-16T20:10:27.312Z to 2026-12-19T19:03:29.097Z on wake-8c26158b4d8d.json.tmp/.json: 90 Errno 13 Permission denied, 42 WinError 5 access denied, 38 WinError 32 in use, 2 WinError 2 not found; daemon PIDs 2424:52, 12440:36, 27708:33, 28288:24, 28604:19, 7620:5, 20292:2, 9492:1.
- First launch: wake.claimed(codex) 2026-12-19T18:37:12.977Z -> wake.launched(codex) 18:37:15.280Z pid 16376. Wake log records codex_models_manager models-cache error at 18:37:22.622Z (unknown variant `max`); wake.retry(opencode) 18:38:40.193Z (84.913 s after codex launch).
- Final dispatch: wake.adapter(opencode) 19:03:52.919Z -> wake.claimed(opencode) 19:03:52.940Z -> wake.launched(opencode) 19:03:53.102Z pid 20408 -> wake.session 19:04:10.379Z/.607Z -> wake.session.opened 19:04:16.045Z.
- Queue-to-first-launch 320570.563 s (~89 h 2 m 50.6 s); queue-to-final-launch 322168.385 s (~89 h 29 m 28.4 s); wait-start-to-final-launch 322230.774 s (~89 h 30 m 30.8 s); first-to-final 1597.822 s (~26 m 37.8 s). Queue-once held; launch-once and bounded dispatch failed (two wake.launched events for one wait_id).

## Review (occurrences-appended)

### 2026-12-19T19:40:48.435Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence evidence for issue-ed8e5434c790, wait game-dll-build:2026-12-16T01:58:36.670Z, wake-e268e7ba4692. Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- One wake.queued 2026-12-16T01:59:39.117Z for agent build-wait-reviewer, issue issue-ed8e5434c790, condition manual; one request file .dev/agent-wake/requests/wake-e268e7ba4692.json references the issue.
- First launch codex: wake.claimed(codex) 2026-12-19T19:03:57.603Z -> wake.launched(codex) 19:03:58.012Z pid 28024. Log .dev/agent-wake/logs/2026-12-16T01-59-39.108Z-build-wait-reviewer.log first error 2026-12-19T19:04:06.529Z (skills dir access denied) and codex_models_manager cache failure `unknown variant max` at 19:04:48.844Z. wake.retry(opencode) 2026-12-19T19:07:24.658Z (206.646 s after codex launch).
- Final dispatch: wake.adapter(opencode) 19:30:51.901Z -> wake.claimed(opencode) 19:30:51.904Z -> wake.launched(opencode) 19:30:51.924Z pid 20580 -> wake.session.opened 19:30:54.506Z session ses_d7036e154ffeov4GB8yvwpx6ds. Request status launched, attempts 2, defer_seconds 322268, deferred_utc 19:30:15.224Z, child_pid 20580, follower_pid 19520 started 19:30:51.935Z.
- Two wake.launched events for one queued wake (launch-once failed). Queue-to-first-launch 320658.895 s (~89 h 4 m 19 s); queue-to-final-launch 322272.807 s (~89 h 31 m 13 s); first-to-final 1613.912 s (~26 m 54 s).

## Review (occurrences-appended)

### 2026-12-19T19:43:40.956Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence evidence for late/duplicate over-budget reviewer wake dispatch (issue-7643591122ae, wait game-dll-build:2026-12-16T02:19:53.870Z, wake-a65b7db18812). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- One wake.queued 2026-12-16T02:20:56.241Z for agent build-wait-reviewer, issue issue-7643591122ae, condition manual; one request file .dev/agent-wake/requests/wake-a65b7db18812.json references the issue (attempts=2, defer_seconds=320991, created 02:20:56.238Z).
- 686 wake.deferred rows 2026-12-16T02:20:57.702Z to 2026-12-19T19:30:15.237Z: 503 batch_build_pending, 162 game_dll_building, 16 wake_quota, 4 batch_build_active, 1 game_dll_progress_active; one wake.deferred.override 19:03:58.026Z (resource_pressure:cpu:83pct, age 319381.8s); 138 wake.daemon.error rows 2026-12-17T20:10:27.222Z to 2026-12-19T19:28:26.563Z (81 Errno 13, 33 WinError 5, 23 WinError 32, 1 WinError 2).
- First launch: wake.claimed(codex) 2026-12-19T19:03:58.256Z -> wake.launched(codex) 19:03:58.401Z pid 32004; wake.retry(opencode) 19:07:24.788Z (206.387s later). Final: wake.adapter(opencode) 19:30:51.943Z -> claimed/launched opencode 19:30:51.946Z/19:30:51.967Z pid 8620 -> wake.session.opened 19:30:54.509Z session ses_d7036e153ffe8O3p7DT7E2f0y0.
- Queue-to-first-launch 319382.160s (~88h 43m 2.2s); queue-to-final-launch 320995.726s (~89h 9m 55.7s); wait-start-to-final-launch 321058.097s (~89h 10m 58.1s); first-to-final 1613.566s (~26m 53.6s). Queue-once held; launch-once and <=5min dispatch failed (two wake.launched events for one wait_id).

## Review (occurrences-appended)

### 2026-12-19T19:53:08.402Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence evidence for late/duplicate over-budget reviewer wake dispatch (issue-80209b94244d, wait game-dll-build:2026-12-16T02:27:14.829Z, wake-cc3997150b94). Read-only; no fix claimed.

- One wake.queued 2026-12-16T02:28:17.318Z for agent build-wait-reviewer, issue issue-80209b94244d, condition manual; one request file .dev/agent-wake/requests/wake-cc3997150b94.json references the issue (created 2026-12-16T02:28:17.314Z, attempts=2, defer_seconds=321284, status launched, child_pid 20952, session ses_d702bb6eaffe2C6cM2LNN4JqfV).
- 688 wake.deferred rows 2026-12-16T02:28:26.816Z to 2026-12-19T19:36:34.339Z: 503 batch_build_pending, 163 game_dll_building, 16 wake_quota, 5 batch_build_active, 1 game_dll_progress_active; one wake.deferred.override 2026-12-19T19:43:03.504Z (defer_override:resource_pressure:ram:2336mb, age_seconds 321286.2, active_wakes 1).
- 145 wake.daemon.error rows 2026-12-16T07:36:43.900Z to 2026-12-19T19:42:46.190Z on wake-cc3997150b94.json.tmp/.json: 81 Errno 13 Permission denied, 32 WinError 32 in use, 30 WinError 5 access denied, 2 WinError 2 not found. Queue/daemon occurrence also appended to issue-07fe45ff3966.
- First launch: wake.claimed(codex) 2026-12-19T19:30:53.018Z -> wake.launched(codex) 19:30:53.140Z pid 24292. .dev/agent-wake/logs/2026-12-16T02-28-17.314Z-build-wait-reviewer.log shows codex_models_manager `unknown variant max` 19:30:57.596Z and model gpt-6-luna unsupported HTTP 400 model_not_found / turn.failed. Two wake.retry(opencode) rows 19:31:45.778Z and 19:31:46.195Z. Final dispatch: wake.adapter(opencode) 19:43:03.518Z -> wake.claimed(opencode) 19:43:03.520Z -> wake.launched(opencode) 19:43:03.549Z pid 20952 -> wake.session 19:43:05.718Z/.805Z -> wake.session.opened 19:43:06.060Z session ses_d702bb6eaffe2C6cM2LNN4JqfV.
- Queue-to-first-launch 320555.822s (~89h 2m 35.8s); queue-to-final-launch 321286.231s (~89h 14m 46.2s); wait-start-to-final-launch 321348.720s (~89h 15m 48.7s); first-to-final 730.409s (~12m 10.4s). Queue-once held; launch-once and <=5min dispatch failed (two wake.launched events for one queued wake).

## Review (occurrences-appended)

### 2026-12-19T19:56:52.390Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence evidence for late/duplicate over-budget reviewer wake dispatch (issue-db363c2febe4, wait game-dll-build:2026-12-16T02:52:19.378Z, wake-456ba5a86292). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- One wake.queued 2026-12-16T02:53:22.446Z for agent build-wait-reviewer, issue issue-db363c2febe4, condition manual; one request file .dev/agent-wake/requests/wake-456ba5a86292.json references the issue (created 2026-12-16T02:53:22.443Z, attempts=2, defer_seconds=319891, status launched, child_pid 31808, session ses_d7029f895ffeJQwhHvqWLzUOjM).
- 689 wake.deferred rows 2026-12-16T02:53:25.342Z to 2026-12-19T19:36:34.345Z: 498 batch_build_pending, 166 game_dll_building, 19 wake_quota, 5 batch_build_active, 1 game_dll_progress_active; one wake.deferred.override 2026-12-19T19:44:57.816Z (defer_override:resource_pressure:cpu:99pct, age_seconds 319895.4, active_wakes 1).
- 142 wake.daemon.error rows 2026-12-16T16:16:53.213Z to 2026-12-19T19:44:39.151Z on wake-456ba5a86292.json.tmp/.json: 71 Errno 13 Permission denied, 39 WinError 5 access denied, 30 WinError 32 in use, 2 WinError 2 not found. Queue/daemon occurrence also appended to issue-07fe45ff3966.
- First launch: wake.claimed(codex) 2026-12-19T19:30:53.620Z -> wake.launched(codex) 19:30:53.886Z pid 19468; two wake.retry(opencode) rows 19:31:45.782Z and 19:31:46.265Z. Final dispatch: wake.adapter(opencode) 19:44:57.833Z -> wake.claimed(opencode) 19:44:57.838Z -> wake.launched(opencode) 19:44:57.937Z pid 31808 -> wake.session 19:45:02.941Z/.216Z -> wake.session.opened 19:45:13.396Z session ses_d7029f895ffeJQwhHvqWLzUOjM.
- Queue-to-first-launch 319051.440s (~88h 37m 31.4s); queue-to-final-launch 319895.491s (~88h 51m 35.5s); wait-start-to-final-launch 319958.559s (~88h 52m 38.6s); first-to-final 844.051s (~14m 4.1s). Queue-once held; launch-once and <=5min dispatch failed (two wake.launched events for one queued wake).

## Review (occurrences-appended; wait-issue-issue-47e13c4276a5; wake-3c638dd946a6-two-launch-late-88h37m)

### 2026-12-19T20:06:13.031Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence evidence for late/duplicate over-budget reviewer wake dispatch (issue-47e13c4276a5, wait game-dll-build:2026-12-16T03:16:31.148Z, wake-3c638dd946a6). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- One wake.queued 2026-12-16T03:17:34.023Z for agent build-wait-reviewer, issue issue-47e13c4276a5, condition manual; one request file .dev/agent-wake/requests/wake-3c638dd946a6.json references the issue (created 2026-12-16T03:17:34.020Z, attempts=2, defer_seconds=319048, status launched, child_pid 12240, session ses_d7020b32effeuBUc1SDmJBH80S).
- 685 wake.deferred rows 2026-12-16T03:17:36.272Z to 2026-12-19T19:45:56.515Z: 498 batch_build_pending, 162 game_dll_building, 19 wake_quota, 5 batch_build_active, 1 game_dll_progress_active; no wake.deferred.override row.
- First launch wake.claimed(codex) 2026-12-19T19:44:59.262Z -> wake.launched(codex) 19:44:59.342Z pid 32360; wake log shows codex_models_manager cache `unknown variant max` and model gpt-6-luna HTTP 400 model_not_found / turn.failed. wake.retry(opencode) 19:45:54.392Z. Final dispatch wake.adapter(opencode) 19:55:05.322Z -> wake.claimed(opencode) 19:55:05.327Z -> wake.launched(opencode) 19:55:05.362Z pid 12240 -> wake.session 19:55:06.865Z -> wake.session.opened 19:55:08.107Z.
- Queue-to-first-launch 318445.319s (~88h 27m 25.3s); queue-to-final-launch 319051.339s (~88h 37m 31.3s); wait-start-to-final-launch 319114.214s (~88h 38m 34.2s); first-to-final 606.02s (~10m 6.0s). Queue-once held; launch-once and bounded <=5min dispatch failed (two wake.launched events, two adapters for one wait_id).

## Review (occurrences-appended; wait-issue-issue-cd1f5aba6ed4; wake-967e4863cf91-two-launch-late-100h43m)

### 2026-12-20T08:58:19.602Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence evidence for late/duplicate over-budget reviewer wake dispatch (issue-cd1f5aba6ed4, wait game-dll-build:2026-12-16T04:00:47.454Z, wake-967e4863cf91). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- One request file .dev/agent-wake/requests/wake-967e4863cf91.json for one issue; one wake.queued 2026-12-16T04:01:49.772Z (agent build-wait-reviewer, issue issue-cd1f5aba6ed4, condition manual); created_utc 2026-12-16T04:01:49.767Z, attempts=2, defer_seconds=362514, deferred_utc 2026-12-20T08:39:55.466Z, status launched, session ses_d6d60dfdfffe6phjZ3fHkH8Q4A.
- 775 wake.deferred rows 2026-12-16T04:02:03.501Z to 2026-12-20T08:39:55.469Z: 570 build_in_progress:batch_build_pending, 182 build_in_progress:game_dll_building, 16 wake_quota, 5 build_in_progress:batch_build_active, 2 build_in_progress:game_dll_progress_active; two wake.deferred.override rows: 2026-12-19T21:18:23.597Z (defer_override:resource_pressure:ram:983mb, age 321393.8s) and 2026-12-20T08:43:49.943Z (defer_override:resource_pressure:ram:2500mb, age 362520.2s).
- 619 wake.daemon.error rows 2026-12-17T01:23:23.997Z to 2026-12-20T08:42:26.167Z on wake-967e4863cf91.json.tmp/.json: 269 WinError 5 access denied, 222 Errno 13 permission denied, 113 WinError 32 in use, 15 WinError 2 not found; daemon PIDs 8484:1, 27708:23, 28288:12, 12440:119, 2424:140, 20292:6, 28604:96, 7620:68, 31896:78, 29820:76.
- First launch: wake.claimed(codex) 2026-12-19T21:18:23.657Z -> wake.launched(codex) pid 5752; log .dev/agent-wake/logs/2026-12-16T04-01-49.767Z-build-wait-reviewer.log shows codex_models_manager cache `unknown variant max` at 21:18:26.629Z and model gpt-6-luna HTTP 400 model_not_found / turn.failed; one wake.retry(opencode) 2026-12-19T21:19:13.629Z.
- Final dispatch: wake.adapter(opencode) 2026-12-20T08:43:50.180Z -> wake.claimed(opencode) 08:43:50.280Z -> wake.launched(opencode) 08:43:50.552Z pid 22908 -> wake.session.opened 08:44:04.365Z session ses_d6d60dfdfffe6phjZ3fHkH8Q4A.
- Queue-to-first-launch 321393.885s (~89h 16m 33.9s); queue-to-final-launch 362520.780s (~100h 42m 0.8s); wait-start-to-final-launch 362583.098s (~100h 43m 3.1s); first-to-final 41126.895s (~11h 25m 26.9s). Queue-once held; launch-once and bounded <=5min dispatch failed (two wake.launched events, two adapters for one wait_id).

## Review (occurrences-appended; wait-issue-issue-7dea71487ef6; wake-18017c0b710d-two-launch-late-4d5h)

### 2026-12-20T08:59:39.677Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence evidence for late/duplicate over-budget reviewer wake dispatch (issue-7dea71487ef6, wait game-dll-build:2026-12-16T03:41:23.249Z, wake-18017c0b710d). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- One wake.queued 2026-12-16T03:42:26.796Z for agent build-wait-reviewer, issue issue-7dea71487ef6, condition manual; one request file .dev/agent-wake/requests/wake-18017c0b710d.json references the issue (created 2026-12-16T03:42:26.786Z, attempts=2, defer_seconds=363677, status launched, child_pid 34700, follower_pid 25452, session ses_d6d60dff8ffe8f75aZmobtqO0t).

- 815 wake.deferred rows 2026-12-16T03:44:11.370Z to 2026-12-20T08:39:55.459Z: 594 build_in_progress:batch_build_pending, 194 build_in_progress:game_dll_building, 20 wake_quota, 5 build_in_progress:batch_build_active, 2 build_in_progress:game_dll_progress_active; three wake.deferred.override rows: 2026-12-19T21:18:23.521Z (defer_override:resource_pressure:ram:983mb, age_seconds 322556.7), 2026-12-20T00:18:41.853Z (ram:2665mb, age 333375.1), 2026-12-20T08:43:48.297Z (ram:2500mb, age 363681.5).

- 2227 wake.daemon.error rows 2026-12-17T20:33:02.960Z to 2026-12-20T08:43:31.157Z on wake-18017c0b710d.json.tmp/.json: 900 Errno 13 Permission denied, 869 WinError 32 in use, 396 WinError 5 access denied, 62 WinError 2 not found. Queue/daemon occurrence also appended to issue-07fe45ff3966.

- First launch: wake.claimed(codex) 2026-12-19T21:18:23.536Z -> wake.launched(codex) 21:18:23.593Z pid 5784; two wake.retry(opencode) rows 21:19:11.922Z and 21:19:11.927Z. Second override wake.adapter(opencode) 2026-12-20T00:18:41.869Z had no following claim/launch row recorded. Final dispatch: wake.adapter(opencode) 2026-12-20T08:43:48.441Z -> wake.claimed(opencode) 08:43:48.493Z -> wake.launched(opencode) 08:43:49.513Z pid 34700 -> wake.session 08:43:57.407Z -> wake.session.opened 08:44:03.754Z.

- Queue-to-first-launch 322556.797s (~3d 17h 35m 56.8s); queue-to-final-launch 363682.717s (~4d 5h 1m 22.7s); wait-start-to-final-launch 363746.264s (~4d 5h 2m 26.3s); first-to-final 41125.920s (~11h 25m 25.9s). Queue-once held; launch-once and <=5min dispatch failed (two wake.launched events for one queued wake).

## Review (occurrences-appended; wait-issue-issue-2a7987141e06; wake-657becd07dcc-two-launch-late-4d10h55m)

### 2026-12-20T15:37:25.024Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence evidence for late/duplicate over-budget reviewer wake dispatch (issue-2a7987141e06, wait game-dll-build:2026-12-16T04:26:46.820Z, wake-657becd07dcc). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- One wake.queued 2026-12-16T04:27:48.178Z for agent build-wait-reviewer, issue issue-2a7987141e06, condition manual; one request file .dev/agent-wake/requests/wake-657becd07dcc.json references the issue (created_utc 2026-12-16T04:27:48.174Z, attempts=2, defer_seconds=384907, deferred_utc 2026-12-20T15:15:10.477Z, status launched, child_pid 16760, session ses_d6bf37123ffeI2UttaPClxxyxs).
- 856 wake.deferred rows 2026-12-16T04:27:49.460Z to 2026-12-20T15:15:10.480Z: 631 build_in_progress:batch_build_pending, 200 build_in_progress:game_dll_building, 18 wake_quota, 5 build_in_progress:batch_build_active, 2 build_in_progress:game_dll_progress_active; two wake.deferred.override rows: 2026-12-20T14:54:16.309Z (defer_override:resource_pressure:ram:2445mb, age 383188.1s) and 2026-12-20T15:22:59.432Z (defer_override:resource_pressure:ram:2550mb, age 384911.3s).
- 616 wake.daemon.error rows on wake-657becd07dcc.json.tmp/.json: 347 WinError 5 access denied, 142 Errno 13 permission denied, 114 WinError 32 in use, 13 WinError 2 not found; daemon PIDs 2424:113, 28604:103, 12440:101, 29820:101, 31896:83, 7620:78, 27708:20, 28288:14, 20292:2, 9492:1.
- First launch: wake.claimed(codex) 2026-12-20T14:54:16.327Z -> wake.launched(codex) 14:54:16.384Z pid 21100; log .dev/agent-wake/logs/2026-12-16T04-27-48.174Z-build-wait-reviewer.log records codex gpt-6-luna warnings at 14:54:18-19Z; one wake.retry(opencode) 14:55:06.336Z.
- Final dispatch: wake.adapter(opencode) 15:22:59.479Z -> wake.claimed(opencode) 15:22:59.491Z -> wake.launched(opencode) 15:22:59.581Z pid 16760 -> wake.session 15:23:01.118Z -> wake.session.opened 15:23:31.324Z session ses_d6bf37123ffeI2UttaPClxxyxs.
- Queue-to-first-launch 384988.272s (~4d 10h 56m 28.3s); queue-to-final-launch 384911.407s (~4d 10h 55m 11.4s); wait-start-to-final-launch 384972.761s (~4d 10h 56m 12.8s); first-to-final 4123.197s (~1h 8m 43.2s). Queue-once held; launch-once and <=5min dispatch failed (two wake.launched events, two adapters for one wait_id).

## Occurrence

### 2026-12-20T15:38:44.236Z — build-wait-reviewer

Occurrence review of issue-5889ea41685a (wake-f8ba48057686): over-budget reviewer wake wake-f8ba48057686 queued exactly once 2026-12-16T04:19:08.975Z for issue-5889ea41685a (wait game-dll-build:2026-12-16T04:18:07.546Z); first launch codex 2026-12-20T14:54:16.306Z pid 1800; wake.retry to opencode 14:55:06.331Z; final launch opencode 2026-12-20T15:22:59.334Z pid 29576; session opened 15:23:31.350Z. Queue-to-first-launch 383707.331 s (~4 d 10 h 35 m 7 s); queue-to-final-launch 385430.359 s (~4 d 11 h 3 m 50 s); two wake.launched events for one wait_id. 831 wake.deferred rows 2026-12-16T04:19:10.435Z..2026-12-20T15:15:08.678Z (616 batch_build_pending, 191 game_dll_building, 5 batch_build_active, 2 game_dll_progress_active, 17 wake_quota); build_in_progress gate is non-overridable so max_defer_seconds=1800 did not release it. Two wake.deferred.override rows at 14:54:16.195Z (ram:2445mb, age 383707.2) and 15:22:59.217Z (ram:2550mb, age 385430.2); codex log shows gpt-6-luna unknown-model warnings/model cache decode error. 1427 wake.daemon.error rows on requests/wake-f8ba48057686.json.tmp/.json (2026-12-17T20:35:25.824Z..2026-12-20T15:22:59.215Z): 445 WinError 5, 436 WinError 32, 492 Errno 13, 54 WinError 2, across 9 daemon PIDs. Queue-once held; single-launch and <=5 min dispatch failed. Net-new occurrence only; no new proposal; also appended to issue-07fe45ff3966.

Evidence: {"daemon_error_breakdown": {"Errno13": 492, "WinError2": 54, "WinError32": 436, "WinError5": 445}, "daemon_error_range_utc": ["2026-12-17T20:35:25.824Z", "2026-12-20T15:22:59.215Z"], "daemon_errors": 1427, "deferred_breakdown": {"build_in_progress:batch_build_active": 5, "build_in_progress:batch_build_pending": 616, "build_in_progress:game_dll_building": 191, "build_in_progress:game_dll_progress_active": 2, "wake_quota": 17}, "deferred_overrides": [{"age_seconds": 383707.2, "reason": "defer_override:resource_pressure:ram:2445mb", "wall_time": "2026-12-20T14:54:16.195Z"}, {"age_seconds": 385430.2, "reason": "defer_override:resource_pressure:ram:2550mb", "wall_time": "2026-12-20T15:22:59.217Z"}], "deferred_range_utc": ["2026-12-16T04:19:10.435Z", "2026-12-20T15:15:08.678Z"], "deferred_total": 831, "fallback_adapter": "opencode", "fallback_launched_utc": "2026-12-20T15:22:59.334Z", "fallback_pid": 29576, "issue": "issue-5889ea41685a", "journal": ".dev/agent-wake/events.jsonl", "launches_for_wait_id": 2, "primary_adapter": "codex", "primary_launched_utc": "2026-12-20T14:54:16.306Z", "primary_pid": 1800, "queue_to_final_launch_seconds": 385430.359, "queue_to_first_launch_seconds": 383707.331, "session_opened_utc": "2026-12-20T15:23:31.350Z", "wait_id": "game-dll-build:2026-12-16T04:18:07.546Z", "wake": "wake-f8ba48057686", "wake_queued_utc": "2026-12-16T04:19:08.975Z", "wake_retry_utc": "2026-12-20T14:55:06.331Z"}

## Review (occurrences-appended; wait-issue-issue-1049c4e88524; wake-82cb65109683-two-opencode-launch-late-4d14h)

### 2026-12-20T19:11:05.181Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence evidence for late/duplicate over-budget reviewer wake dispatch (issue-1049c4e88524, wait game-dll-build:2026-12-16T04:31:02.605Z, wake-82cb65109683). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- One wake.queued 2026-12-16T04:32:04.185Z for agent build-wait-reviewer, issue issue-1049c4e88524, condition manual; one request file .dev/agent-wake/requests/wake-82cb65109683.json references the issue (created_utc 2026-12-16T04:32:04.182Z, attempts=2, defer_seconds=397268, deferred_utc 2026-12-20T18:53:13.061Z, claimed_utc 18:53:16.368Z, launched_utc 18:53:16.389Z, status launched, child_pid 18636, session ses_d6b32ed7fffeR6U70dVlPtJBu1).
- Deferral: 930 wake.deferred rows from 2026-12-16T04:32:05.496Z to 2026-12-20T18:53:13.066Z: 675 batch_build_pending, 226 game_dll_building, 20 wake_quota, 7 batch_build_active, 2 game_dll_progress_active. First wake.deferred.override 2026-12-20T18:52:23.298Z (age 397219.1s, defer_override:resource_pressure:ram:2007mb); further overrides 18:53:16.338Z and 18:53:16.373Z (age 397272.2s, ram 1621mb/1826mb).
- Adapter launches: wake.launched codex 18:52:23.388Z pid 32704; wake.retry(opencode) 18:53:12.290Z; two opencode adapter selections and launches 18:53:16.401Z pid 18636 and 18:53:16.414Z pid 4236. Totals: 3 wake.claimed, 3 wake.launched, 1 wake.retry, 2 wake.adapter, 2 wake.session (both naming ses_d6b32ed7fffeR6U70dVlPtJBu1), 1 wake.session.opened 18:53:20.330Z. Two wake prompts were injected into the shared OpenCode service as separate user contexts (ctx-ce5247dd1306/ses_d6b32f008ffetBNmo23SidJRZ4 and ctx-0e5c4b0c922c/ses_d6b32ed7fffeR6U70dVlPtJBu1), both linked to issue-1049c4e88524 at 2026-12-20T18:53:17Z.
- Daemon request-file errors: 1686 wake.daemon.error rows for wake-82cb65109683.json.tmp/.json (711 Errno 13 Permission denied, 503 WinError 32 in use, 442 WinError 5 access denied, 30 WinError 2 missing; first 2026-12-17T20:20:06.329Z, last 2026-12-20T18:52:19.774Z).
- Queue-to-first-launch 397219.2s (~4d 14h 20m 19s); queue-to-final-launch 397272.2s (~4d 14h 21m 12s). Same class as issue-2a7987141e06/wake-657becd07dcc (reported 2026-12-20T15:37Z) and issue-07fe45ff3966; no duplicate issue created.

## Review (occurrences-appended; wait-issue-issue-1bd0abd897aa; wake-2c23d6144ee6-late-4d14h)

### 2026-12-20T19:26:49.969Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence evidence for late over-budget reviewer wake dispatch (issue-1bd0abd897aa, wait game-dll-build:2026-12-16T05:10:23.795Z, wake-2c23d6144ee6). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- One wake.queued 2026-12-16T05:11:25.525Z for agent build-wait-reviewer, issue issue-1bd0abd897aa, condition manual (.dev/agent-wake/events.jsonl line 32021); one request file .dev/agent-wake/requests/wake-2c23d6144ee6.json references the issue (created_utc 2026-12-16T05:11:25.517Z, attempts=2, defer_seconds=396080, deferred_utc 2026-12-20T19:09:41.485Z, claimed_utc 2026-12-20T19:12:46.929Z, launched_utc 19:12:46.971Z, status launched, child_pid 31572, session ses_d6b2112c5ffe4emvc8fR2Pf3m4).
- Deferral: 942 wake.deferred rows from 2026-12-16T05:11:43.941Z to 2026-12-20T19:09:41.490Z: 917 build_in_progress, 25 wake_quota. First wake.deferred.override 2026-12-20T18:52:24.134Z (age 394858.6s, defer_override:resource_pressure:ram:2010mb); codex claimed/launched 18:52:25.310Z/18:52:25.844Z pid 29796; wake.retry(opencode) 18:53:27.171Z; second override 2026-12-20T19:12:46.900Z (age 396081.4s, ram:3019mb).
- Adapter launches: wake.launched codex 18:52:25.844Z pid 29796; wake.launched opencode 19:12:46.991Z pid 31572; wake.session 19:12:49.460Z ses_d6b2112c5ffe4emvc8fR2Pf3m4; wake.session.opened 19:12:52.604Z. Totals: 1 wake.queued, 942 wake.deferred, 2 wake.deferred.override, 2 wake.claimed, 2 wake.launched, 1 wake.retry, 1 wake.adapter, 1 wake.session, 1 wake.session.opened. One prompt injected as user context ctx-95769251cb1a (linked to issue-1bd0abd897aa 19:12:47.868Z).
- Daemon request-file errors: 546 wake.daemon.error rows for wake-2c23d6144ee6.json.tmp/.json (303 WinError 5 access denied, 128 Errno 13 Permission denied, 94 WinError 32 in use, 21 WinError 2 missing; first 2026-12-17T23:08:54.600Z, last 2026-12-20T19:12:32.488Z).
- Queue-to-first-launch 394860.3s (~4d 13h 41m); queue-to-final-launch 396081.5s (~4d 14h 1m 21s). Same late-dispatch class as issue-1049c4e88524/wake-82cb65109683; no duplicate issue created.
