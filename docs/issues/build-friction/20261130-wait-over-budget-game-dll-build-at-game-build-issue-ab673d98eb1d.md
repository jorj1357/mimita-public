# issue-ab673d98eb1d: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (reviewed-partial)

### 2026-11-30T17:20:34.446Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake-7bb46fe1b253). Read-only bounded review: no source edit, no lease claimed, no build/test requested, no fix or close claimed.

ACCEPTANCE: PARTIAL. The issue record is complete and exactly one reviewer wake was queued, but the wake dispatched late and the wait-record journal events for this occurrence were lost.

Field completeness (issue readiness ready=true, missing=[]): the issue carries wait_id, kind, stage, reason, elapsed, budget, build_id, generation, source_generation, request_ids, reproduction, expected behavior, acceptance, paths, and proof expectation. No field needed to be added.

Confirmed occurrence (run 20261130_072103, logs/2026-11-30/20261130_072103/dev-loop/events.jsonl):
- 16:13:41.437Z dev-loop.control accepted agent-build request build-request-eac6f75f1c2d.
- 16:13:48.965Z dev-loop.game-build.stage manifest_snapshot started, elapsed_ms=7281, attempt game-dll-20261130T161341433385Z-d6a00f.
- Wait under review: wait_id game-dll-build:2026-11-30T16:13:41.147Z, stage game_build, elapsed 60.131s vs 60.0s budget, recorded build_id 2026-11-30T06:53:14.724296Z, generation 945, source_generation 20, request build-request-eac6f75f1c2d.
- .dev/agent-wake/events.jsonl: wake-7bb46fe1b253 wake.queued 16:14:46.475Z (issue issue-ab673d98eb1d). Exactly one wake for this occurrence.

FIRST DIVERGENCE / ROOT CAUSE - this was a real failing build, not a healthy build merely over a flat 60s threshold.
- The attempt never left manifest_snapshot. It terminated at 16:18:40.644Z with duration 298.172s and error "RuntimeError: source tree changed repeatedly while building the manifest" (failed_phase=harness_exception, failure_class=unclassified, why_missing=true).
- Preceding attempts with the same error: game-dll-20261130T153936620018Z-86bb58 failed after 44.313s (request build-request-9e5e4f7a96e1) and game-dll-20261130T155602695329Z-4a1dfc failed after 57.766s (request build-request-7d8dc6825950). So this is a repeated manifest-churn failure, not a one-off slow build.
- Source mechanism: devscripts/source_manifest.py:998-1004 re-reads the cpp/header inventories plus the digest-watcher event cursor after assembling the manifest; if any moved and _inventory_retry >= 2 it raises exactly that RuntimeError. devscripts/dev_loop/game_build.py:1503-1544 also retries up to MIMITA_SNAPSHOT_ATTEMPTS (default 3) around build_manifest plus the source-mirror check. Concurrent agents editing during the batch (state.json batch has 10 changed paths; source_generation 20) kept moving the tree, so retries exhausted.
- Resource context from the failed attempt postmortem: mean host CPU 99.48%, peak 100.0%, minimum free memory 183.1 MB. That pressure plausibly lengthened retries and widened the churn window, but it is not proven causal; per-edit attribution is unknown.

WAKE DISPATCH + RECORDING DEFECT (separate, small code fix candidate; reported, not claimed):
- 16:15:16.937Z dev-loop.wait.issue-failed for this wait_id: "agent-wake.py run --once ... timed out after 30 seconds". There is NO dev-loop.wait.over_budget and NO dev-loop.wait.reviewer-wake event for this wait_id, even though the issue was created and the wake was queued.
- Cause: devscripts/build_friction.py wake_reviewer runs the immediate launch with subprocess.run(..., timeout=30) at the file end and does not catch subprocess.TimeoutExpired. The exception escapes to dev-loop.py:3949, which logs wait.issue-failed. Because dev-loop.py:3932 already added the wait_id to reported_wait_ids before calling wake_reviewer, the wait is never re-processed, so its over_budget/reviewer-wake events are permanently dropped.
- Dispatch latency during this same wake: wake.claimed/launched by adapter codex at 16:39:00.7Z (~24 min after queued), then wake.retry to adapter opencode at 17:12:41.5Z and claimed/launched 17:12:43.3Z (~58 min after queued; this opencode activation is the reviewer writing this note). This late-dispatch evidence belongs on the existing wake-latency issue issue-84c584957e65, not a new issue.

KNOWN IDENTITY GAP (do not duplicate): the wait's build_id (2026-11-30T06:53:14.724296Z) and generation 945 are the previous published artifact, not the in-flight attempt game-dll-20261130T161341433385Z-d6a00f (source_generation 20). Same gap as previously logged on issue-7d3dcfd7433b/issue-136d4553ff92.

INTERPRETATION / CONFIDENCE:
- High confidence on timings, IDs, failure error string, resource figures, and the missing wait events (all quoted above from the exact run journal and .dev/agent-wake/events.jsonl).
- Medium confidence that concurrent-agent edit churn is the dominant cause of the manifest retry exhaustion; the exact edits and their timing inside the 16:13-16:14 window are not captured per-file here.
- This occurrence should NOT be read as the flat-60s false positive documented on issue-4626f743d9c0 (that one was a healthy gen-937 build completing in 101.334s). Here the build genuinely failed, so the over-budget wait was a correct leading signal.

RECOMMENDATIONS (report-only; ownership/build rules apply):
1. Manifest resilience: give the failed attempt a truthful failure_class (e.g. manifest_churn) and record snapshot_retries plus final inventory path counts in the failure event/summary so postmortems separate churn from code failure. Consider whether MIMITA_SNAPSHOT_ATTEMPTS/retry behavior should back off or snapshot from a stable point when edits are known in flight. Best owner: build-coordinator on issue-136d4553ff92 (DLL stage umbrella).
2. Wait-record robustness: catch subprocess.TimeoutExpired in build_friction.wake_reviewer and return {queued:..., launch_error:"timeout"} so dev-loop.wait.reviewer-wake and dev-loop.wait.over_budget are still written; or emit over_budget before the wake attempt. Existing late-dispatch issue issue-84c584957e65 is the right place for this evidence.
3. Budget scale (already proposed on issue-4626f743d9c0): derive the game-dll-build wait budget from the build note expected_seconds with a floor. Note this would not suppress this occurrence because the build failed; it only reduces false positives on healthy long builds.
4. The issue's acceptance ("reviewer wake queued exactly once") is met for queuing, but the wake was not delivered automatically in a timely way and the wait-record events are incomplete. Record that gap; do not close the issue as fully satisfied.
