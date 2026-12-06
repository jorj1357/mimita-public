# issue-7958a43fdd48: Wait over budget: exe-build at compiling

## Human report (verbatim, immutable)

> exe-build wait at compiling exceeded the wait budget


## Review (confirmed)

### 2026-12-06T19:13:56.771Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Independent bounded review by build-wait-reviewer (wake-bc7bfb93e971), read-only, 2026-12-06T19:10Z. No source, build, test run, close, or fix performed.

OBSERVED FACTS
1. Occurrence confirmed in run 20261206_183650, journal logs/2026-12-06/20261206_183650/dev-loop/events.jsonl:
   - dev-loop.wait.over_budget DEV_RUNTIME_92c2183080e6432a9a43c86856c6b5d7 (written 18:38:03.007Z): wait_id exe-build:5:2026-12-06T18:36:50.884Z, stage compiling, reason "compiling 2/45 [CXX] src\hot-reload\quick-hit-debug-visual.cpp", elapsed 60.289s, budget 60.0s, started_utc 18:36:50.884Z, generation/source_generation 5, request_ids [].
   - dev-loop.wait.reviewer-wake DEV_RUNTIME_b70e328854764bd4851262510886bf23 (written 18:38:03.006Z): queued true, adapter codex.
   The wait tripped ~18:37:51.17Z (60.289s after start); the issue was created 18:37:51.319Z and wake-bc7bfb93e971 was queued 18:37:51.729Z.
2. Exactly-once acceptance: a scan of all 808 coordination issues finds exactly one carrying this wait_id (this issue), and the journal has exactly one over_budget and one reviewer-wake event for it. One wake.queued event exists for wake-bc7bfb93e971. The issue record itself is complete (readiness: ready, score 10, missing []).
3. Not a stall: the EXE build completed successfully. dev-loop.build.completed (18:39:01.386Z) reports build 2026-12-06T18:38:57.817489Z, duration_seconds 127.235, error "". Attempt exe-build-20261206T133650-b901424f started 18:36:50.901Z and completed 18:38:58.132Z (.dev/build-timings/exe-build-20261206T133650-b901424f.resource.json), with source_changed_during_build false. The build kept running 66.9s after the wait tripped and published normally.
4. Budget-below-cost: WAIT_ISSUE_SECONDS is a flat 60s (devscripts/dev-loop.py:115-116). Recent EXE build durations from .dev/build-timings resource summaries: 2.1, 85.5, 26.6, 56.2, 74.8, 45.8, 127.2, 268.2s (last 8 by completion; 216 samples: median 8.8s, max 268.2s). Full EXE rebuilds routinely exceed 60s, so a healthy build crosses the budget.
5. Resource context (correlation only): 127x1s samples, mean host CPU 83.417%, peak 99.748%, minimum available memory 2,774,941,696 bytes (~2.77 GB). runtime_alignment is unavailable and there is no matched pre-build baseline, so host pressure is not a proven cause of the 127.2s duration.
6. Provenance defect (recurring): evidence.build_id is 2026-12-06T14:16:35.666221Z, the previous published EXE build (exe-build-20261206T091550-c5165113, completed 14:16:35.836Z), not the in-flight attempt exe-build-20261206T133650-b901424f. The issue evidence has no run_id (the run is only identifiable from the journal path). dev-loop.py:3907 sets build_id=self.latest_build.
7. Recurrence of the same signature: issue-6ebd9213279f (exe-build at compiling, 60.897s, started 18:58:32.726Z) was created 18:59:34Z from the same dev-loop. This is the per-attempt duplication already recorded under issue-9a4503f6ed68, not a new defect.
8. Wake delivery was late: wake.queued 18:37:51.729Z; codex adapter launched 18:38:02.943Z (pid 25288); wake.retry to fallback opencode at 18:46:56.955Z ("previous adapter process exited; trying fallback"); opencode launched 18:58:24.186Z (pid 25800); session identified 18:59:37.639Z. Queue-to-live-session is 21m46s (20m32s to launch). Source: .dev/agent-wake/events.jsonl lines 6521-6550. This matches issue-84c584957e65; the dev-loop wake event records adapter codex although opencode eventually delivered it.

INFERENCE / UNCERTAINTY
- This is a true positive of "wait exceeded 60s" but not evidence of a hung or anomalous build: the build was progressing (2/45 at the trip) and finished in 127.2s.
- Whether the 127.2s is dominated by 45-TU compile cost, host load from concurrent agents, or both is unknown without a matched baseline. The bimodal duration distribution (seconds vs minutes) suggests full-recompile attempts dominate long waits.

CONTRARY EVIDENCE
- The reason text here is informative ("compiling 2/45 ..."), so the 0/0 reason defect tracked at issue-6e08d89b55e3 did not reproduce in this occurrence.
- The wake was queued exactly once; the 20-minute delivery delay is a wake-dispatch defect, not a duplicate-wake defect in this wait record.

NEXT DISCRIMINATING CHECK
- Keep the 60s budget for genuinely stalled stages, but make it stage/kind-aware or raise it above measured full-rebuild cost, then re-run one full EXE build and verify a progressing build produces no issue while a stalled stage still does. The wait-policy evidence is already consolidated in issue-9a4503f6ed68 (review 217); do not open another duplicate.
- Record the in-flight attempt id and run id in the wait payload (dev-loop.py:3907) so acceptance item "build/run IDs" is fully met; verify the next exe-build wait issue carries exe-build-<...> and the run id.
- Drain the wake fallback immediately when the primary adapter exits; target queue-to-session under 5 minutes (issue-84c584957e65).

PROOF STATUS
- No behavior proof task exists for this issue. Its proof expectation ("Dev-loop wait event plus the issue record and reviewer wake record") is satisfied by the two journal events, the single issue, and the single wake request. No runtime behavior proof applies.

## Agent suggestion

### 2026-12-06T19:54:40.539Z — server-tick

2026-12-06 server-tick recurrence evidence.

Two consecutive whole-game DLL attempts hit the 1080 s supervisor cap with zero compile/link errors, in the same window:
- request 474 (payload-pose-fix) attempt game-dll-20261206T191004671596Z-0dfbb7: exit 124, 1083.2 s, killed at 82 TUs, max per-TU queue_wait 792.3 s, peak CPU 100 percent, min free RAM 260 MB.
- request 475 (server-tick Lane C1 telemetry) attempt game-dll-20261206T193056617604Z-b399d6: failed_phase=attempt_timeout, 1082.8 s, killed at 205 of 278 stale TUs, 0 failed TUs, max per-TU queue_wait 981.2 s (mean 477.4 s), peak CPU 100 percent, mean 93.94 percent, min free RAM 239.2 MB, job count oscillated 1 to 8 with 85 capacity changes.
Both failed with no generation published (build/game/current.json stayed 1071) while failing requests 474/475/476 overlapped.

Observed cause (direct): worker starvation/contention and an oversized shared batch, not a compile defect. The 475 batch merged eight changed_paths from at least four agents (player-ai.cpp, effect-part-render.cpp, npc-navigator.cpp, physics-collision-glb-main.cpp, physical-entity.cpp, structured-log.cpp/.h, server-npcs.cpp) and the 240 s note estimate used for the budget class did not match the 278-TU fanout.

Smallest proposed change: serialize agent requests so failing/oversized batches do not overlap (the queue already limits builds, but requests 474/475/476 were all in flight), size the attempt budget from the measured stale-TU count rather than a note estimate, and pass the worker-measured header fanout. Postmortems: .dev/build-timings/game-dll-20261206T191004671596Z-0dfbb7.json and .dev/build-timings/game-dll-20261206T193056617604Z-b399d6.json.
