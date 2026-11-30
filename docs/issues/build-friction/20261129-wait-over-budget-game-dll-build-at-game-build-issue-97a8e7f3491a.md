# issue-97a8e7f3491a: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (valid-not-a-stall)

### 2026-11-29T23:28:39.674Z — build-wait-reviewer

Reviewer: build-wait-reviewer

REVIEW by build-wait-reviewer (wake-e13de514a623) — verdict: VALID over-budget elapsed, but NOT a stalled build; no duplicate issue created.

OBSERVED (facts)
- Wait: wait_id game-dll-build:2026-11-29T23:11:36.684Z, stage game_build, elapsed 60.076s vs budget 60.0s.
- In-flight attempt: game-dll-20261129T231136699262Z-f8fbec -> generation 911, revision 9b5b4980..., request 2026-11-29T23:11:36.415Z-f27441ab:mode3:game; started 23:11:36.699Z, completed 23:12:52.383Z, success, total_seconds 75.683.
- Phase breakdown (postmortem): compile 46.478s (npc.cpp 45.404, engine-tick-ui-overlays.cpp 39.274, npc-navigator.cpp 33.883, vehicle-test-driver.cpp 27.424), link 14.27, publish 0.522, object_scan 0.058. Changed paths: 4 game TUs.
- Resource during build: mean host CPU 91.09%, peak 99.52%, minimum available memory 860.6 MB (.dev/build-timings/game-dll-20261129T231136699262Z-f8fbec.json).
- Author budget: note by rocket-rl-parity expected 120s; postmortem budget class "under", overrun -44.317s. The flat 60s wait budget is stricter than the author's own estimate.
- Journal: .dev/state.json at review time shows events_path=null, run_id=null (daemon pid 7424, started 22:51:45Z, between game runs). Consequently record_runtime_event returns early (devscripts/dev-loop.py:2351-2353) and NO dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake event exists for this wait_id in any retained logs/2026-11-29 journal. Proof expectation met 2/3: issue record + wake record present, dev-loop wait event absent.
- Wake: wake-e13de514a623 queued 23:12:37.237Z; codex primary claimed/launched 23:12:38.137Z/23:12:38.205Z (pid 22044) then exited; wake.retry "previous adapter process exited; trying fallback" 23:13:55.255Z; opencode claimed/launched 23:19:40.100Z/23:19:40.135Z (pid 26192, this run). attempts=2, two wake.launched for one wait_id; queue-to-final-launch 422.898s (~7m2.9s).

CONTRARY / INFERENCE
- At the 60s crossing the build was actively compiling the 4 changed TUs and published generation 911 ~16s later. No evidence of a stall.
- The adjacent later wait game-dll-build:2026-11-29T23:12:52.617Z (issue-0da0bdd0ac65) ran the same TU under far worse pressure (mean host CPU 97%, min free 335 MB, compile 160.563s, total 240.863s). This build did not show that degradation (min free 860.6 MB, compile 46.5s). Inference, not proof: the 60s trigger is the flat policy; resource pressure is a separate, later occurrence.

EVIDENCE-RECORD DEFECTS (same signature as prior occurrences)
- evidence.build_id=2026-11-29T21:54:01.275042Z and generation=910 lag the in-flight attempt; dev-loop.py:3919-3920 stores self.latest_build / self.game_build_generation instead of the active game attempt.
- evidence.reason is a 240-char truncated JSON tail (e.g. "57311.366,\"build_attempt_id\":\"game-dll-...\""), not a readable stage summary; the real attempt id is only recoverable from that tail (dev-loop.py:3130 detail=line.rstrip()[-240:], read at 3915).
- CROSS-LINK: late dispatch tracked on issue-84c584957e65; missing events_path=None wait events on issue-6e2d7b91e7d9; recurrence recorded on umbrella issue-e044a931c54b.

RESOURCE GAPS (unknown, not zero)
- gap_key build-resource-sampling:game-dll-20261129T231136699262Z-f8fbec: unavailable matched_prebuild_resource_baseline, host_commit_charge_and_limit, client_mode_independent_confirmation.
- gap_key build-resource-sampling:game-dll-20261129T231252632739Z-ba256d: unavailable matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics.

CROSS-LINK / DUPLICATE POLICY
- This is a recurrence of the flat-60s game_build wait budget, not a new defect; not creating a duplicate issue. Adjacent wait is issue-0da0bdd0ac65 (already reviewed); recorded occurrence on issue-e044a931c54b.

No source edited. Code fixes (stage-aware budget, structured in-flight attempt id, events_path=None wait events) are proposed on the linked issues and remain unowned.
