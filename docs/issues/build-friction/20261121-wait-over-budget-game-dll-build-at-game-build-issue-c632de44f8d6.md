# issue-c632de44f8d6: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-build-friction)

### 2026-11-21T21:58:36.090Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (independent bounded review)

Verdict: confirmed real wait, not a false alarm; not a queue/worker stall.

Evidence (exact journal, .dev/build-timings):
- Wait occurrence: wait_id game-dll-build:2026-11-21T21:40:24.143Z, elapsed 60.566s, attempt game-dll-20261121T214024518362Z-449ec0, generation 432.
- That attempt was a no-op build (no_op=true, 0 compiled, 630 skipped) yet still took 98.895s wall:
  - manifest_snapshot 48,146ms (21:40:30.158 -> 21:41:18.514)
  - manifest_validation 33ms
  - source_snapshot 24,252ms (21:41:19.635 -> 21:41:44.164)
  - codegen packet_registry 3,458ms; resident_state 695ms
  - worker_input_validation 9.7ms; initial_source_coherence 85ms; toolchain_setup 27ms; object_cache_scan 1,062ms; no_op 4.7ms
  The 60s budget is crossed inside game_build before the worker even starts, dominated by manifest_snapshot + source_snapshot + codegen.
- Next automatic attempt game-dll-20261121T215015817067Z-d501fb (generation 433, real change, non-no-op) took 395.54s:
  - manifest_snapshot 137,377ms; source_snapshot 26,382ms
  - unexplained 43.4s gap between source_snapshot completion (169,849ms) and worker_input_validation start (213,176ms)
  - changed_source_preflight 36,386ms; object_cache_scan 4,903ms
  - compile 40,592ms; link 61,980ms; publish 29,101ms; coherence_validation 1,103ms
  So the over-budget wait recurs on every build, not just this occurrence.

Root cause owner: this is the same systemic pre-worker cost tracked by issue-136d4553ff92 ("Account for every DLL build stage...", owner build-coordinator), open tasks dll-build-stage-accounting and dll-snapshot-cause-and-incremental-index. The 60s wait is a correct symptom; widening the budget would hide a real regression, so the fix belongs in stage cost reduction, not in the threshold.

Evidence-integrity defect found while reviewing (actionable):
- In attempt 449ec0's summary, no_op=true/compiled=0/wall=98.895s, but worker_metrics still reports the previous compile's numbers: compile_seconds 32.645, compiled 12, worker_total_seconds 143.658, total_seconds 170.04 (these equal generation-432's 20:14 attempt). This misattributes time and undercuts the umbrella issue's "account for every stage" goal. The per-attempt no-op summary should clear or recompute worker_metrics, or copy only metrics belonging to the current worker invocation.
- In attempt d501fb, publish phase is 29,101ms in the dev-loop but worker_metrics.publish_seconds is 0.497, so published-stage time is largely unattributed.

Duplicate-issue policy: this is the ~10th identical "game-dll-build at game_build" build-friction record today (e.g. issue-c3ecfab72cba 21:38, issue-1b08300935ae 21:51, plus earlier occurrences). build_friction.record_wait_incident intentionally creates one issue per wait_id even for identical stage/reason, and its own risk field flags noisy duplicates. Recommend either one rolling occurrence issue per (kind, stage) signature with occurrences appended, or suppress/link new issues to issue-136d4553ff92 while it is open. No new duplicate issue created by this review.

Acceptance review: the issue record already carries wait_id, stage, reason, elapsed, build IDs, and evidence, and the reviewer wake fired once; the record is complete. No behavior task here, so no runtime proof is claimed. Recommend linking this issue to issue-136d4553ff92 and closing it as a duplicate symptom once that root cause is owned and tracked.

## Scheduled independent review

### 2026-11-28T20:46:33.257Z — rocket-league-full

A bounded independent review was queued as wake wake-531e1ccd2c8e after 924 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (confirmed-build-friction)

### 2026-11-28T20:55:34.308Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent review by issue-review-sweeper (wake-531e1ccd2c8e), 2026-11-28T20:5xZ UTC. Read-only: no source edit, no build requested by this agent, no fix/close claimed, prior text preserved.

READINESS / PROOF
- issue readiness: ready=true, score 8/8, state=in_review, 0 tasks. No missing fields.
- proof: this issue has 0 tasks, so no task-proof rows exist. Its acceptance is record-completeness (wait_id, stage, reason, elapsed, build/run IDs, one reviewer wake), not runtime behavior, so no runtime_proven claim applies. Record completeness is only PARTIALLY met today (identity fields below).

OBSERVED FACTS (latest root dev-loop attempts, run 20261128_203120)
- game-dll-20261128T202656860438Z-1a2187 (request build-request-3acdff411cc9, source_generation 107, real generation 828, revision 77f0f71f...): SUCCESS, total 173.938s (worker 141.547s), 6 compiled / 641 skipped of 646, link 58.625s, object_cache_scan 2.797s, changed_source_preflight 0.0s. Slowest compiles: main-systems.cpp 73.012s, player-avatar-animations.cpp 49.181s, weapon-json-config.cpp 48.023s, main-init.cpp 45.073s, hot-status-tips.cpp 44.119s. Wait game-dll-build:2026-11-28T20:26:56.658Z fired at 61.708s -> issue-2168d51a41aa.
- game-dll-20261128T203801989772Z-d9b6a5 (generation 828): FAILED at compile in 52.059s; 2 compiled; whole-game-entry.cpp failed after 30.107s because it called the private DuelQueue::endPolling(). This is a source-visibility error, not a stall or resource fault.
- game-dll-20261128T204054281833Z-f985d2 (request build-request-3bb1112b24f0, note 709848bbf222 "Build repair: expose DuelQueue::endPolling()", source_generation 62, real generation 830, revision c8934580...): total 621.195s, worker 617.15s, 205 compiled / 442 skipped of 646, compile phase 593.406s (jsonl phase.completed compile 593412ms), link 18647ms then FAILED. Wait game-dll-build:2026-11-28T20:40:54.211Z fired at 60.104s, i.e. during that compile, and queued exactly one reviewer wake (wake-b94146016a57, issue-e26faaf16bef).
  - Pre-worker stages are now FAST in this sample: manifest_snapshot 549.6ms, manifest_validation 11.6ms, source_snapshot 241.1ms, packet_registry codegen 622.2ms, object_cache_scan 4376.1ms. This does NOT reproduce the 2026-11-21 review's dominant cause (manifest_snapshot 137.4s / source_snapshot 26.4s). That specific root cause is absent here.
  - Resource sidecar (.dev/build-timings/...f985d2.resource.json): mean host CPU 99.732%, peak 100.0%, minimum available memory 1,167,360 B (~1.1 MiB) over 492 samples / 621.2s. Extreme host pressure while the 205-TU fan-out compiled.

FIRST DIVERGENCE (separate defect, not this issue's wait budget)
- f985d2 link failed with undefined `shutdownAnimationFileWatch()` and `WeaponData::shutdownWeaponFileWatch()`, referenced from src/engine/whole-game-entry.cpp:158-159. Both definitions EXIST in the tree (src/entities/player-avatar-animations.cpp:61 and src/combat/weapon-json-config.cpp:101, confirmed by rg). Flags identity b10e3a31b3ae8637 is the SAME object-cache identity quarantined on 2026-11-27 04:00Z per docs/regressions/dev-loop/game-dll-link-loses-translation-units-REG-2026-11-27.md. This is a recurrence of the cache/link-loses-TU regression after that quarantine.
- New variant: the link lost TUs while `compiled=205` (not `compiled==0`), so the regression's proposed self-repair trigger ("compiled == 0 link failure") would NOT catch this occurrence. Existing owners: issue-4ad4db42be02, issue-0cf7ef35cb04, issue-70b27f66e00e. No fix claimed here.

WAIT-RECORD EVIDENCE DEFECTS STILL PRESENT (today)
- issue-e26faaf16bef evidence: build_id=2026-11-28T20:17:44.094847Z (last published artifact), generation=null, run_id absent, while the in-flight attempt was f985d2 (generation 830, source_generation 62). The true attempt id survives ONLY inside a truncated reason tail (JSON fragment `...6976.724,"build_attempt_id":"game-dll-...f985d2"...`). issue-2168d51a41aa shows the same shape. This reproduces the identity defect and reason-field contamination separately tracked on issue-6e08d89b55e3. So the acceptance "carries build/run IDs" is only partly satisfied: wait_id/stage/elapsed are correct; first-class in-flight attempt/generation/run are not.
- Duplicate-issue risk this issue names is still live: 3 same-day wait issues (issue-e5836bb7264f exe-build 20:15, issue-2168d51a41aa game-dll 20:26, issue-e26faaf16bef game-dll 20:40), each state=new, owner none, 0 occurrences, identical risk text. The per-signature roll-up recommendation from the 2026-11-21 review on this issue is unimplemented. It is already recorded repeatedly on issue-9a4503f6ed68 (8+ re-derivations by 2026-11-24, latest around its line 374), so this review intentionally does NOT re-file it.

INFERENCE / UNCERTAINTY
- The flat 60s budget now crosses during legitimate compile/fan-out work, not pre-worker prep or a stalled queue: 61.708s into a healthy 173.9s build and 60.104s into a 593s compile. Confidence high on the stage numbers.
- Attributing f985d2's 593s compile mainly to host CPU/memory pressure vs the 205-TU header fan-out volume is medium confidence; the resource sampler is host+process aggregate with no per-compiler attribution, and runtime_alignment was "unavailable" (no matched live pair). Both factors are plausible and not separated here.
- No-op stale-worker_metrics (the 2026-11-21 review's evidence-integrity defect) is UNTESTED in this sample: d9b6a5/f985d2 both compiled, and publish_seconds is null on failed builds. Unknown, not fixed.
- run 20261128_203120 shows no server PID / mode unset at inspection, so no runtime/behavior claim is made or implied by any build here.

CONTRARY EVIDENCE
- 1a2187's pre-worker stages were already fast, and manifest/source snapshot in f985d2 were sub-second, so the prior review's "pre-worker dominates" conclusion does not generalize to today.
- d9b6a5's failure was a plain source-visibility compile error (whole-game-entry.cpp calling private endPolling()), not resource pressure or a loop stall.
- The f985d2 link failure is a build-cache correctness fault, not evidence that the wait budget is wrong; the two must be tracked separately.

NEXT DISCRIMINATING CHECKS (ordered)
1. Record first-class in-flight build_attempt_id, real generation, and run_id in the wait evidence and stop storing the reason as a raw JSON tail; re-check on the next over-budget wait (see issue-6e08d89b55e3).
2. Before linking, reconcile source list vs object set and emit the FULL missing-TU list (not the first undefined symbol); flag missing objects even when compiled>0. Validate with one intentionally-missing object object without a full rebuild.
3. Rerun the same src/duel/duel-queue.h edit with the game pair stopped vs running and compare per-TU queue_wait, compile wall, host CPU, and minimum available memory to separate fan-out volume from resource pressure.
4. Derive the game-dll-build budget from measured p95 (today's samples are 173.9s and 621.2s) or alert on absence of new attempt/progress events (stall) rather than raw elapsed; do not widen the fixed 60s without the stall signal.

Verdict: confirmed-build-friction. The wait is real and recurring; the current driver is compile/fan-out under severe host pressure, not the 2026-11-21 pre-worker cause. Root cause remains issue-136d4553ff92 (owner build-coordinator). This issue stays open/in_review; no task state changed and no fix/close claimed.
