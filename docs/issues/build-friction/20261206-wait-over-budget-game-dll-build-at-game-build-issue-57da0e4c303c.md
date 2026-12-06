# issue-57da0e4c303c: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-true-positive-wait; proof-incomplete)

### 2026-12-06T20:56:59.854Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded review by build-wait-reviewer (wake-b866e9466107), 2026-12-06. Read-only: no source edit, no build started, no fix or proof claimed.

WAIT: true positive, not a stall. wait_id game-dll-build:2026-12-06T20:34:01.695Z fired at 60.017s for attempt game-dll-20261206T203402395900Z-8ba370 (request build-request-7bbf443d48b4; attempt started 20:34:02.395Z, completed 20:42:17.409Z). The attempt succeeded: generation 1079 published 2026-12-06T20:42:17.387Z, total 495.014s (compile 433.791s, link 30.083s), slowest TU src/network/server-npcs.cpp 419.37s. Its build note expected 180s (postmortem budget class over-2x, overrun 315.014s), so the 60s budget is below both the expected and the observed duration.

PROOF: partial. Issue record is present (readiness ready=true, score 10, missing=[]). Reviewer wake was queued exactly once for this issue: wake-b866e9466107 queued 2026-12-06T20:35:03.156Z; codex claimed/launched 20:35:08.272Z/20:35:08.351Z; wake.retry 20:36:37.821Z switched to opencode; opencode claimed/launched 20:43:00.136Z/20:43:00.172Z; session matched 20:45:19.806Z. Wait-to-final-launch is about 538.5s (8m58.5s), above the <=5 min target referenced by issue-84c584957e65; the exactly-once queue contract held but the launch was late (requests/wake-b866e9466107.json attempts=2). The expected dev-loop wait event is missing: no dev-loop.wait.* row exists in any logs/**/dev-loop/events.jsonl on 2026-12-06 (.dev/state.json points events_path at logs/2026-12-06/20261206_190303/dev-loop/events.jsonl, but that run directory holds only run.json and server-01; the dev-loop directory is absent). .dev/dev-loop-watch.log contains 3367 "unable to record launch evidence: [Errno 2]" and 91 "[Errno 28] No space left on device" lines, direct console evidence that runtime-event writes are being dropped; C: currently has 26.6 GB free, so the disk-full sample is historical. The exact cause of the missing directory is unknown; journal loss is inferred from the absent rows, the missing directory, and the ENOENT console lines.

IDENTITY: evidence fields are partly stale, the same defect as the sibling wait issues. generation=1078 is the pre-build published generation (the waited-on attempt published 1079); build_id=2026-12-06T19:03:00.569282Z is the latest EXE build id (.dev/builds/2026-12-06T19-03-00.569282Z), not the game-DLL attempt id; reason is a truncated JSON fragment from the build detail; request_ids correctly names build-request-7bbf443d48b4. related_build and related_run are empty.

RESOURCE: attempt-level sampling captured 470 samples at 1s: mean host CPU 99.235%, peak 100%, minimum available memory 456,253,440 bytes (~435 MiB); the dev-loop cut worker capacity 3->1 at 20:34:24.356Z with reason host_saturated_aggressive_jobs. Matched pre-build resource baseline, host commit charge/limit, and journal-aligned live mode/workload/frame/tick metrics are unavailable (gap_key build-resource-sampling:game-dll-20261206T203402395900Z-8ba370 recorded on issue-136d4553ff92), and runtime alignment is unverified, so host pressure is an association, not proven causation of the 419.37s TU compile.

RECURRENCE: at least 76 open issues share this exact title (count at review time: 66 in_review + 10 new), growing by one per game-DLL attempt because build_friction.record_wait_incident keys on wait_id. Same-hour siblings: issue-7f7b7d9d04b7 (20:09:55), issue-03aa8feba569 (20:16:57), issue-beeddfdb4801 (20:24:34), this issue (20:34:01), issue-c3076c2f5822 (20:44:06). Cross-links: issue-7d3dcfd7433b (measure wait stages), issue-e044a931c54b (remove avoidable waits), issue-84c584957e65 (late wake dispatch), issue-136d4553ff92 (build stage accounting), issue-1198a47be544 (disk gate).

CONFIDENCE: high for build timing and wake evidence; high for missing wait rows in retained journals; medium for the journal-loss cause. NEXT: agree whether the 60s budget should apply to an active game-DLL build (or dedupe per lane/build family), restore or rotate the dev-loop journal path, and capture the missing resource samples on the next approved attempt. Owner suggestion: build-coordinator.
