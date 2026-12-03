# issue-ff0e24e8793a: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (reviewed-expected-friction-known-record-defects)

### 2026-12-03T18:44:31.643Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewed by build-wait-reviewer (wake-37eb211dfa2c), read-only. Verdict: correct over-budget report for a real build; two known record/dispatch defects recur, both already tracked. No new issue; no code fix claimed.

IDENTITY / BUILD EVIDENCE
- wait_id game-dll-build:2026-12-03T18:21:04.795Z, stage game_build, elapsed 60.454s (budget 60.0s), run 20261203_181844, request build-request-d65c2abd791e.
- Actual attempt game-dll-20261203T182105050079Z-c71afb, generation 985, exit 0, completed 2026-12-03T18:26:22.637Z, total 316.249s. Real work, not a stall.
- Phases (.dev/build-timings/game-dll-20261203T182105050079Z-c71afb.json/.jsonl): dependency_check 17.07s; object_scan 67.39s; compile 158.48s (physics-collision-glb-main.cpp 96.166s, physics-collision-glb-safety.cpp 51.637s, identity-provider 9.418s); link 28.70s; publish 1.44s. jobs=1, queue_wait 96.18s per physics TU.
- Resource cause: host saturated. Resource sampler mean host CPU 99.2%, peak 100%, min available RAM 465 MB; every worker sample reason=host_saturated_aggressive_jobs, capacity=1. Concurrent live game: server pid 25020 jugger_horde gen 984, 99 NPCs/1 player; client pid 14172 ~23.8 FPS. A 60s budget is far below a legitimate build time under this load, so firing is correct.

ACCEPTANCE
- wait_id/stage/reason/elapsed/evidence + one issue for this wait: PASS. Reason is readable this occurrence: '[GAME BUILD] revision=... sources=659 jobs=1 ... cpu=100.0 ram_mb=621.0'.
- Exactly-once reviewer wake (queue): PASS. One wake.queued, wake-37eb211dfa2c at 18:22:06.274Z.
- Build/run IDs: FAIL (known defect). evidence.build_id=2026-12-02T11:50:21.385428Z (prior/test EXE artifact via self.latest_build, ~1 day stale) and evidence.generation=null; true attempt/gen only recoverable from the build journal. Tracked in issue-6e08d89b55e3.
- Dispatch latency + single launch: FAIL (known defect). codex claimed/launched 18:22:09.282/358Z (pid 10824) then exited; wake.retry 18:27:49.716Z; opencode claimed/launched 18:36:02.090/170Z (pid 920, this review). Queue->usable 835.9s (~13m56s) vs <=300s, attempts=2, two wake.launched for one wake id. Tracked in issue-84c584957e65.

NEXT STEP: no fix here. The wait detector is behaving; reduce build time/budget mismatch under live-game load (jobs=1, CPU/RAM saturation) is the underlying friction. The reason/identity and dispatch defects have owners pending in the two linked issues.
