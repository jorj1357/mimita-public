# issue-75bf96f2f287: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed true-positive wait; acceptance met; recurring record defects already owned)

### 2026-11-29T23:54:23.474Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (read-only). Verdict: confirmed true-positive wait; acceptance met; recurring record defects already owned. No source edited or claimed.

DIRECT OBSERVATIONS
- Wait: game-dll-build:2026-11-29T23:28:41.934Z, stage game_build, elapsed 60.97s vs budget 60.0s; started_utc 2026-11-29T23:28:41.934Z; request_ids [build-request-9d23599ccb36]; source_generation 10. Issue evidence carries wait_id, stage, reason, elapsed_seconds, started_utc, request_ids and evidence object; readiness=ready, missing=[].
- Exactly one issue for this wait_id: coord.issue.opened issue-75bf96f2f287 at 2026-11-29T23:29:42.962Z. No duplicate issue exists for this wait_id.
- Exactly one reviewer wake queued: wake-79f3052c4f01, one wake.queued at 2026-11-29T23:29:43.250Z in .dev/agent-wake/events.jsonl. It was claimed/launched under codex at 23:29:44 then retried and launched under opencode at 23:46:13 (same wake id; adapter retries are not duplicate wakes). Acceptance "a reviewer wake is queued exactly once for this wait occurrence" is met.
- Waited-on build: attempt game-dll-20261129T232841958907Z-6a9875, generation 913, revision eb4ca14bfbdd4578bfc9ca300f9131f0117c41d53c15ff9177da326ca2505797, status ok, total 87.475s (compile 61.456s, object_scan 7.329s, link 5.995s, publish 0.576s, queue_wait_max 0.013s), 6 compiled / 652 skipped, jobs 7. Artifact: .dev/build-timings/game-dll-20261129T232841958907Z-6a9875.json.
- Changed paths: src/network/vehicle-networking.cpp, src/vehicles/vehicle-test-driver.cpp, src/vehicles/vehicle-test-driver.h (header fanout 4). Slowest TUs: vehicle-system.cpp 56.027s, vehicle-networking.cpp 51.895s, server-packet-chat.cpp 51.891s, vehicle-commands.cpp 45.106s, vehicle-test-driver.cpp 32.404s.
- Resource pressure during the attempt: mean host CPU 79.37%, peak 98.75%, min free memory 1157.7 MB. Postmortem suggestions: compile dominates (61.5s); reduce includes/PCH fanout or move concurrent builds/tests off the critical path.
- Build note (rocketsim-parity) declared expected_seconds=420 with why/risk/proof; actual 87.5s, budget class "under". The 60s crossing at ~23:29:42 fell inside the active compile phase and the build succeeded ~27s later (completed 23:30:09.447Z). This is a true positive for structural build latency, not a stalled worker (queue_wait_max 13 ms) or detector false alarm.
- Dev-loop journal: no retained dev-loop events.jsonl for this 23:28-23:30 wait window was found under logs/2026-11-29 (searched by wait_id, issue id, attempt id, and wall_time). Durable evidence used: build-timings artifact + coord.issue.opened + agent-wake request/events.

RECURRING RECORD DEFECTS (no duplicate issue created; already owned)
- Stale identity: evidence.build_id=2026-11-29T21:54:01.275042Z is the prior successful build and evidence.generation=912 is the prior published DLL generation, while the in-flight target is attempt game-dll-20261129T232841958907Z-6a9875 / generation 913; no run_id stored (dev-loop.py:3907-3923). Owner/tracker: issue-7d3dcfd7433b (owner launch-latency-investigation). Same defect seen on issue-b20b6d6005eb (gen 904 vs in-flight 905) and issue-2db719a38dd2 (gen 916 vs published 917).
- Reason quality: evidence.reason is a mid-JSON tail ("...tree FRE...") because detail = last 240 chars of a structured worker line (dev-loop.py). Owner/tracker: issue-6e08d89b55e3 (unowned, new). Note issue-2db719a38dd2 shows a cleaner [GAME BUILD] reason line, so output shape varies.
- Policy: the flat 60s wall-clock trigger fires on normal multi-TU/header-fanout builds even when the build note declared expected_seconds=420 and classified the run "under" budget; consider a stage/progress-gated budget and dedup by (kind, stage, active attempt). Owner/tracker: issue-9a4503f6ed68 (owner wake-proof-wait) and issue-7d3dcfd7433b.

RECURRENCE / DUP CHECK
- Newer issue-2db719a38dd2 (wait_id game-dll-build:2026-11-29T23:45:57.526Z, created 23:46:58) is a separate wait occurrence, not a duplicate of this wait_id. Per docs/specs/dev-loop/change-to-evidence-latency.md:122-127 the wait_id is the dedup key, so separate issues per occurrence are by design.

INFERENCE / UNKNOWNS
- Inference: two heavy vehicle/network TUs plus three header-fanout dependents under ~99% peak host CPU drove the 61.5s compile and thus the >60s crossing. Not a hung worker or stalled link.
- Unknown: matched pre-build resource baseline and live-mode runtime alignment were unavailable in the sample (runtime_alignment status unavailable).

No code fix is needed at the wait-detection layer; it matches spec. The real latency work stays with the owner issues above.
