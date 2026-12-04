# issue-845cbc5375de: Wait over budget: exe-build-queue at build_pending

## Human report (verbatim, immutable)

> exe-build-queue wait at build_pending exceeded the wait budget


## Review (reviewed-false-positive-recurring-crosslinked)

### 2026-12-03T22:00:05.651Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Independent build-wait review (build-wait-reviewer, read-only). No source edit, no build, no second dev-loop. Evidence checked against retained dev-loop state/journals and shared coordination records.

OBSERVED FACTS (this occurrence)
- Issue opened by dev-loop-wait at 2026-12-03T21:32:11.186Z (agent-coord seq 33498, pid 26784).
- Wait record: wait_id exe-build-queue:16269.370, kind exe-build-queue, stage build_pending, elapsed 60.243s vs budget 60.0s, generation 4, source_generation 4, build_id 2026-12-03T21:14:40.778409Z (the EXE artifact), started_utc empty, request_ids [], reason = the DevLoop constructor idle default: waiting for explicit batch-build or launch request.
- The reason string is the DevLoop constructor default (devscripts/dev-loop.py:1420-1423); it is not derived from live queue state. request_ids is empty, so this record does not show an explicit EXE build request id.
- A game-DLL build was active across the whole wait window: .dev/build-timings/game-dll-20261203T213047026620Z-6d0bb1.json started 2026-12-03T21:30:47.026Z, total_seconds 263.684 (~finished 21:35:10Z), generation 1004, revision e27d370c7194. agent-coord confirms build-request-6574bb61e546 (rl-controls) published generation 1004 at 2026-12-03T21:35:10.789Z. So the wait fired while that game-DLL build held the build slot.
- Retained-journal check: rg over logs/**.jsonl for wait_id 16269.370 / kind exe-build-queue found no dev-loop.wait.over_budget event. The only retained events.jsonl match was .dev/agent-coord/events.jsonl (this issue record). The daemon that emitted the wait had no retained run journal for this window (no active shared run; nearest run dirs are isolated test runs), so the proof expectation dev-loop wait event is absent from retained evidence (unknown/pruned, not zero).

CODE PATH (current tree)
- check_wait_budget exe-build-queue branch (devscripts/dev-loop.py:3889-3906) keys only on self.build_pending + pending_build_since_monotonic; it does not consult game_build_worker or game_build_status.
- start_build_worker returns immediately while self.game_build_worker is not None (dev-loop.py:4049-4050), i.e. EXE and game-DLL builds remain mutually exclusive by design.
- _queue_build_if_needed (dev-loop.py:3074-3082) sets build_pending and pending_build_since_monotonic but does not append a request id and does not update active_build_detail/last_message. That is why a genuine pending/launch-after-build holds the constructor idle string and empty request_ids.

ROOT CAUSE (fits prior corrected finding)
- This is the known false-positive generator documented in issue-4891874dd02b review id 694: any build_pending state during a game-DLL build trips the 60s exe-build-queue wait and is mislabeled as an idle queue. A genuine game-DLL stall is already covered by the game-dll-build branch (dev-loop.py:3907-3923), so this branch adds duplicate noise. Here the diagnostic is doubly wrong (constructor default reason + no request ids), and the EXE artifact build_id is not the blocker.

ACCEPTANCE ASSESSMENT
- Present: wait_id, kind, stage, elapsed, budget, source_generation, EXE build_id, and this one reviewer wake.
- Partly met: build/run IDs -> related_run is empty and the wait dict emits no run_id; started_utc is empty (active_build_started_utc is None while queued). Single issue + single wake for this wait_id: satisfied at creation.
- Missing: retained dev-loop.wait.over_budget event for this wait_id.

RECURRENCE / DEDUPE
- Same class recurs across many auto-created issues (e.g. issue-4891874dd02b, issue-f92715ba3c7f, issue-9a4503f6ed68, issue-24f240dae10e, issue-31d2a5715e73). The wait_id is a per-process monotonic (16269.370) so it is unique per daemon start but changes on every restart, which is why record_wait_incident wait_id dedupe cannot span restarts. Do not open another duplicate; this review is the durable record for this occurrence and is cross-linked to the canonical issue.

SUGGESTED SMALLEST FIX (report only; claim separately, needs ownership/build approval)
1. In check_wait_budget, when game_build_worker is active or game_build_status == building, skip or fold the exe-build-queue wait into the game-dll-build wait instead of filing a new issue.
2. In _queue_build_if_needed, set active_build_detail/last_message to name the queued launch/build intent and any blocking game-DLL attempt id, and record queue_started_utc.
3. Carry run_id (and a stable queue_started_utc) into wait evidence so the acceptance is directly met.

UNCERTAINTY
- Without the daemon own events.jsonl for 21:31-21:32 I cannot prove whether an explicit EXE build request existed or only a launch-after-build intent; request_ids=[] is consistent with the latter. I did not measure concurrent EXE+game-DLL resource contention. No runtime proof is claimed.

## Context

### 2026-12-03T22:00:14.433Z — build-wait-reviewer

related_build: 2026-12-03T21:14:40.778409Z
