# issue-1b08300935ae: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-preworker-wait-attribution-gap)

### 2026-11-21T22:04:03.336Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (independent bounded review)

Verdict: confirmed real over-budget wait, not a hung or failed build. The 60s budget was crossed during pre-worker manifest snapshot on a healthy attempt that later published generation 433. Same systemic attribution/noise gap seen in sibling reviews.

WAIT OCCURRENCE (verified)
- wait_id game-dll-build:2026-11-21T21:50:15.395Z; started 21:50:15.395Z; elapsed 60.892s; budget 60.0s; reported stage "game_build"; generation 432 (stale); build_id 2026-11-21T02:26:50.306117Z (latest EXE artifact, not the waiting DLL attempt); source_generation 0; request 2026-11-21T21:50:15.046Z-84e61847.
- The 60s threshold was reached at 21:51:15.4, inside manifest_snapshot. No compile, link, or worker stall caused it.
- Wake: wake-4bc8e2c89046 queued exactly once at 21:51:17.303Z for this issue (acceptance met). Codex adapter launched 21:51:17.698Z then exited; fallback retried 21:55:06.412Z; opencode claimed/launched 21:57:56.356Z/21:57:56.400Z. Queue-to-review was ~6.5 min from adapter fallback, not a wait-policy fault.

PINNED BUILD ATTEMPT (game-dll-20261121T215015817067Z-d501fb)
- Triggered by note live-cpp-compile-link-trial "Add behavior-neutral comment to trigger a one-source incremental DLL measurement" (changed src/effects/zombie-tower-effects.cpp).
- Pre-worker: codegen resident_state 0.75s; codegen packet_registry 3.61s; manifest_snapshot 137.38s (21:50:21.264 -> 21:52:39.006, source_count 1008); manifest_validation 0.01s; source_snapshot 26.38s (21:52:39.232 -> 21:53:05.666).
- Unexplained 43.33s gap 21:53:05.666 -> 21:53:48.993 with no recorded stage, before worker_input_validation (0.013s).
- Worker phases: initial_source_coherence 0.13s; toolchain_setup 0.10s; changed_source_preflight 36.39s; object_cache_scan 4.90s; compile 40.59s (12 TU, slowest zombie-tower-effects 36.30s); link 61.98s (642 objects, 242,552,947 B DLL); coherence_validation 1.10s; publish 29.10s (external_dependency_manifest 27.79s over 642 depfiles).
- Result: status ok, generation 433 published 21:56:52.632Z, no_op false, compiled 12, skipped 630; total 359.611s, worker_total 146.435s. No failure, retry, or timeout.

ROOT CAUSE / OWNER
- The flat WAIT_ISSUE_SECONDS=60 (devscripts/dev-loop.py:108, applied at 3391-3407) is below the normal healthy game-DLL build duration (here 359-396s; manifest_snapshot alone 137s), so a healthy build files an over-budget wait and wakes a reviewer on nearly every build.
- The pre-worker cost and the wait-attribution gap are already tracked by issue-136d4553ff92 (owner build-coordinator, tasks dll-build-stage-accounting and dll-snapshot-cause-and-incremental-index). The 60s wait is a correct symptom of real pre-worker cost; widening the threshold alone would hide it.
- 40+ identical "game-dll-build at game_build" issues exist today (e.g. issue-c632de44f8d6, issue-2235461bb31b, issue-44d82d8626ad). build_friction.record_wait_incident creates one issue per wait_id even for identical signatures, and its own risk field flags the noise. Recommend one rolling occurrence issue per (kind, stage) with occurrences appended, or link new ones to issue-136d4553ff92 while it is open. No new duplicate created by this review.

ACCEPTANCE
- Issue already carries wait_id, stage, reason, elapsed, budget, build_id, generation, source_generation, request_ids, and evidence; reproduction, expected behavior, acceptance, paths, and proof expectation are present; readiness ready=true, missing=[]. One reviewer wake per occurrence verified. No behavior task, so no runtime proof is claimed; build/link is compilation evidence only.

NEXT
- No source edited, no build or test requested (review only). Recommend linking this issue to issue-136d4553ff92 and closing it as a duplicate symptom once the pre-worker cost and wait attribution are owned there. The default-budget question remains open (docs/specs/dev-loop/agent-build-queue.md open review questions).
- Confidence: high (pinned attempt JSONL/JSON, dev-loop wait event, wake journal). No runtime behavior involved.

## Scheduled independent review

### 2026-11-28T21:07:14.944Z — rocket-league-input2

A bounded independent review was queued as wake wake-8269b9dce7da after 929 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (confirmed-recurrence-and-wake-status-mismatch)

### 2026-11-28T21:13:48.724Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Reviewer: issue-review-sweeper (independent bounded review, wake-8269b9dce7da, 2026-11-28T21:1xZ). Review only: no source edited, no build/test requested, nothing closed, no fix claimed.

VERDICT: confirmed original occurrence + static acceptance met; recurring symptom still live; the wake record understates delivered review.

OBSERVED FACTS
1. Original occurrence (unchanged): wait_id game-dll-build:2026-11-21T21:50:15.395Z, stage game_build, elapsed 60.892s vs budget 60.0s, generation 432 (stale), source_generation 0, request 2026-11-21T21:50:15.046Z-84e61847. Static acceptance fields all present (wait_id, stage, reason, elapsed, build_id, generation, request_ids, evidence, reproduction, expected behavior, acceptance, paths, proof expectation); readiness ready=true, missing=[], score=8, state in_review.
2. Exactly-once reviewer wake is verified in .dev/agent-wake/events.jsonl: one wake.queued for issue-1b08300935ae (wake-4bc8e2c89046) at 2026-11-21T21:51:17.303Z. No second wake.queued for that occurrence. Acceptance clause met.
3. Wake terminal record and delivered review DIVERGE for that wake: codex launched 21:51:17.698Z then exited; wake.retry to opencode 21:55:06.412Z; opencode claimed/launched 21:57:56.356Z/21:57:56.400Z; build-wait-reviewer review id 66 was appended 22:04:03.336Z (~12.8 min after queue); then wake.failed "adapter process exited" was written 22:10:19.232Z. So the request ends status=failed even though a review landed. Any aggregator using wake status alone would call this issue unreviewed.
4. Root condition still in current source. devscripts/dev-loop.py:114-115 still defaults WAIT_ISSUE_SECONDS to 60.0; check_wait_budget (3860-3920) still emits kind=game-dll-build, stage=game_build; devscripts/build_friction.py:131-148 still dedupes only by exact wait_id, and the wait_id is game-dll-build:<started_utc> (unique per attempt), so each over-budget build still opens a new issue.
5. Recurrence is measured, not hypothetical: 29 open "Wait over budget: game-dll-build at game_build" issues now, six opened on 2026-11-28 alone (newest issue-e26faaf16bef 2026-11-28T20:41:54Z; issue-2168d51a41aa 20:27:59Z; issue-0e64599cd133 18:12:02Z; issue-13b902990adc 18:01:38Z; issue-004c549df353 17:41:47Z; issue-6ed1b2897c5b 17:35:22Z).

INFERENCE / UNCERTAINTY
- The flat 60s budget remains below a healthy full game-DLL build (sibling gen799 wait game-dll-build:2026-11-27T17:56:33.046Z crossed at 60.912s during game_build), so a healthy full build still files a true-but-low-information new issue.
- Whether a given over-budget wait is healthy-vs-failed is not recorded in the wait issue; it must be recovered from the attempt JSONL.

CONTRARY EVIDENCE
- Not every current build trips it: the latest published build (build/game/current.json, generation 831, 2026-11-28T21:04:47Z) was a 4-TU incremental build totaling 45.258s (compiled 4, skipped 643) and never reached 60s. The crossing tracks build duration, not a hung loop.
- The newest over-budget wait is NOT a healthy-build false positive: issue-e26faaf16bef (wait 2026-11-28T20:40:54.211Z, gen828, attempt game-dll-20261128T204054281833Z-f985d2) is a real FAILED build: total 621.2s, failed_phase=link in 18.4s on undefined symbols shutdownAnimationFileWatch() and WeaponData::shutdownWeaponFileWatch(). Its resource sample recorded mean_host_cpu_percent 99.732 and minimum_available_memory_bytes 1,167,360. So today's over-budget waits mix healthy crossings with genuine failures under severe resource pressure and cannot be treated as one homogeneous noise class.

NEXT DISCRIMINATING CHECK
- For the next over-budget game-dll-build wait, classify the attempt from .dev/build-timings/<attempt>.jsonl as (a) healthy published, (b) failed phase, or (c) hung/no-progress, and record elapsed-at-threshold, threshold stage, and peak host CPU / minimum available memory. If a healthy published build still crosses 60s during pre-worker/compile, the flat-budget + issue-flood hypothesis holds. If over-budget waits coincide with failure or CPU saturation, priority is the failure/resource work in issue-136d4553ff92 and issue-8358938e06c8, not the threshold.

CONCLUSION / NEXT OWNER
- Confirmed: static acceptance met and exactly one reviewer wake queued; no runtime/behavior proof is claimed (this is build/telemetry, not gameplay behavior). Systemic owner remains issue-136d4553ff92 (build-coordinator, in_review). Recommend linking this issue there and treating it as a duplicate symptom; do not close here (review only). Confidence high for the wake/issue facts above; medium for attributing future wait floods without the per-attempt classification.
