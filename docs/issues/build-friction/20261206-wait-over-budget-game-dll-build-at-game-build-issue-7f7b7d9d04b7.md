# issue-7f7b7d9d04b7: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (needs-evidence)

### 2026-12-06T20:38:30.589Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake-0a5b24e3c63a), 2026-12-06. Scope: this issue only.

OBSERVED (direct)
1. The wait is real and recorded once. logs/2026-12-06/20261206_190303/dev-loop/events.jsonl:1193 dev-loop.wait.over_budget (wall 20:11:24.179Z): wait_id game-dll-build:2026-12-06T20:09:55.157Z, kind game-dll-build, stage game_build, elapsed 60.808s, budget 60.0s, request_ids [build-request-b7c2493c37e9], source_generation 11, build_id 2026-12-06T19:03:00.569282Z, generation null, created=true. Issue created 20:10:56.076Z.
2. Exactly one reviewer wake for this wait_id. events.jsonl:1192 dev-loop.wait.reviewer-wake (same wall time); wake-0a5b24e3c63a queued 20:10:56.669Z (.dev/agent-wake/events.jsonl:6601), and .dev/agent-wake/requests/wake-0a5b24e3c63a.json is the only request file containing this issue or wait_id. _wait_issue (devscripts/build_friction.py:132) dedupes by evidence.wait_id; no other docs/issues file contains this wait_id.
3. The waited-on attempt was NOT stalled and did not fail: game-dll-20261206T200955366332Z-257463 (started 20:09:55.367Z, revision 7c8e283d, source_generation 11) succeeded and published generation 1076 at 20:13:40.321Z (events.jsonl:1229-1230; .dev/build-timings/game-dll-20261206T200955366332Z-257463.json): total 224.521s, compile 174.329s, link 22.1s, object_scan 13.087s, validation 5.645s, publish 0.91s, 2 compiled / 729 skipped. TUs completed during the wait window: module-identity-provider 35.723s (events.jsonl:1182, wall 20:10:51.711Z), server-npcs.cpp 138.098s (events.jsonl:1222, wall 20:13:10.075Z; GCC ftime: preprocessing 50.88s, template instantiation 18.1s, opt/generate 24.84s). The wait fired at 60.808s, ~27% of the attempt wall time, while compile work was progressing.
4. Evidence identity is stale/truncated (acceptance "build/run IDs" not met): build_id 2026-12-06T19:03:00.569282Z is the previously published EXE/artifact id (dev-loop.py --status latest_artifact_id), not the DLL attempt; generation is null; the actual attempt id appears only inside the reason, which is the last 240 chars of the module-identity-provider [GAME_FILE] row (elapsed_ms 56319.991, progress_write_ms 8.424). Source: dev-loop.py:3939 reason=self.game_build_detail; :3943-3944 build_id=self.latest_build, generation=self.game_build_generation (set only at terminal result). Same class already tracked on issue-7d3dcfd7433b (identity/stage measurement) and issue-6e08d89b55e3 (reason truncation); no new duplicate issue created.
5. Wake delivery was slow: codex claimed/launched 20:11:23.850Z/20:11:23.970Z, retry to opencode 20:18:17.632Z, opencode claimed/launched 20:25:37.778Z/20:25:37.854Z, session identified 20:25:48.705Z (.dev/agent-wake/events.jsonl:6604-6626). Queue-to-opencode-launch 14m41s, above the <=5 min target; the codex attempt produced no review here. Tracked on issue-84c584957e65.
6. Recurrence: 392 game-dll wait issue documents exist (15 dated 2026-12-06) plus 48 exe-build wait documents; dedupe is per wait_id, so every new attempt creates a new issue. Budget/coalescing policy is issue-9a4503f6ed68 (owner wake-proof-wait); this occurrence is appended there, not filed as a duplicate issue.
7. Resource capture for this attempt: 216 one-second samples; mean/peak host CPU 96.237%/100.0%; minimum available memory 1,763,278,848 B (1681.6 MB); 12 logical CPUs (.dev/build-timings/game-dll-20261206T200955366332Z-257463.resource.json). Unavailable: matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics; runtime alignment unverified. The gap_key build-resource-sampling:game-dll-20261206T200955366332Z-257463 is already appended to issue-b9edd402e658, issue-ca5eb16d9e21 and issue-9e89c73e5209, so it is not re-appended here.

INFERENCE / UNCERTAINTY
- The flat 60s default is far below normal whole-game wall time (this attempt 224.5s), so every real DLL build trips it; it behaves as a "long build" probe, not a stall detector. I cannot prove intent (open decision on issue-9a4503f6ed68).
- Host was saturated (mean CPU 96%, peak 100%) but the sampler lacks a prebuild baseline and commit charge, so I do not claim resource pressure caused compile time.
- I did not verify what the codex adapter did before exiting; only that a fallback retry occurred and this review was delivered by opencode.

CONTRARY EVIDENCE
- If the 60s budget is intentionally a "look at every long build" probe, the mechanism worked as specified: one issue, one wake, no duplicate. The build itself succeeded.

NEXT DISCRIMINATING CHECK
- Record progress_age_seconds plus active attempt id/generation in the wait dict and classify healthy vs no-progress occurrences (existing proposal on issue-9a4503f6ed68); compare with build-note expected_seconds. No source fix claimed in this review.

PROOF STATE
- proof_expectation ("Dev-loop wait event plus the issue record and reviewer wake record") is met for the wait and wake; build identity is not pinned. No runtime/gameplay proof claimed.
