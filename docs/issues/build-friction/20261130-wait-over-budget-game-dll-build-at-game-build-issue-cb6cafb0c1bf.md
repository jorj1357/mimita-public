# issue-cb6cafb0c1bf: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (reviewed)

### 2026-11-30T06:55:07.357Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review of issue-cb6cafb0c1bf (wait occurrence game-dll-build:2026-11-30T06:41:47.631Z). Read-only: no source edited, no build/test/run started, no proof claimed. Reviewer wake wake-1f1f9dbb322c.

OBSERVED (durable artifacts)
- Issue evidence matches the dev-loop wait event: kind=game-dll-build, stage=game_build, elapsed=60.847s, budget=60.0s, started_utc=2026-11-30T06:41:47.631Z, source_generation=2, generation=null, build_id=2026-11-30T06:28:22.944840Z, request_ids=[build-request-1129145a607f].
- Journal rows exist for this exact wait_id in logs/2026-11-30/20261130_063444_01/dev-loop/events.jsonl: line 104 dev-loop.wait.reviewer-wake (issue issue-cb6cafb0c1bf, wake-1f1f9dbb322c, queued 06:42:50.901Z) and line 105 dev-loop.wait.over_budget (created=true, elapsed 60.847s). Unlike some earlier occurrences, this wait's proof is present in a live run journal; no proof gap.
- The wait matched a real in-flight attempt game-dll-20261130T064148105783Z-7ba4f1 (revision 602f3bf6..., 658 sources, jobs 2, cache b10e3a31b3ae8637). Started 06:41:48.105Z; completed successfully 06:45:23.580Z, total 215.475s; published generation 936 (build/game/current.json status ok, dll build\\game\\generation-936\\game-g936.dll). Not a stalled worker and not a detector false positive.
- Dominant cost: single heavy TU src/vehicles/vehicle-test-driver.cpp compiled in 92.083s; compile phase 99.507s; object-cache scan 41.613s; link 17.061s. Only 2 objects compiled (657 skipped), so this was an incremental build whose cost is a slow TU plus scan, not a full rebuild.
- At the 60s mark the attempt was still in pre-compile stages (manifest_snapshot started 06:41:55, manifest_validation 06:42:20, source_snapshot 06:42:21); the flat 60s budget fired before compilation began. A normal multi-stage game-DLL attempt cannot finish in 60s.
- Attached build notes declare expected_seconds 320 (rocketsim-parity: vehicle-test-driver.cpp + vehicle-networking.cpp) and 120 (server-tick-phase1: server.cpp). The flat 60s wait budget is well below both, so crossing it is expected for these notes.
- Resource sample (direct observation, .dev/build-timings/game-dll-20261130T064148105783Z-7ba4f1.resource.json): 186 x1s samples over 215.445s on a 12-logical-CPU host; mean host CPU 96.785%, peak 100.0%, minimum available memory 1,066,643,456 B (~1017 MiB); worker banner jobs=2 cpu=100% ram_mb=1962.7. A live game pair (run 20261130_063439, server pid 10248 payload, 23 NPCs; client pid 21988 ~78 FPS) was active concurrently. Host pressure is an observation/correlation only; unavailable (unknown, not zero): matched_prebuild_resource_baseline, host_commit_charge_and_limit, client_mode_independent_confirmation.

ACCEPTANCE
- Present: wait_id, stage, reason, elapsed, budget, build_id, generation, source_generation, request_ids, evidence, plus the dev-loop wait journal rows. Exactly one issue exists for this wait_id (issue-cb6cafb0c1bf; build_friction.record_wait_incident dedups by wait_id, dev-loop self.reported_wait_ids dedups in-process) and exactly one reviewer wake was queued (wake-1f1f9dbb322c, events.jsonl line 104). Reason text here is readable ("[GAME BUILD] revision=... sources=658 jobs=2 ... cpu=100.0 ram_mb=1962.7"), unlike the mid-JSON FRE truncation seen on issue-4626f743d9c0.
- Record defect reproduced: build_id=2026-11-30T06:28:22.944840Z is the prior published artifact id, not this attempt's id (game-dll-20261130T064148105783Z-7ba4f1), and generation is null while the real generation is 936. Same class as issue-7d3dcfd7433b; not re-filed.

RECURRENCE
- Same family today: issue-bc7c622e2ea4 (06:28 gen 931 failed), issue-4e4b48de2dc4 (06:31), this one (06:41 gen 936 success 215s), issue-4626f743d9c0 (06:50 gen 936), plus issue-0e50c0a1a408 and the 2026-11-22 batch. All share a flat 60s budget below real (74-335s) and declared (120-320s) build times, confirming this issue's own "noisy wait policy could duplicate friction issues" risk. Canonical budget/dedupe work stays on issue-7d3dcfd7433b (owner launch-latency-investigation) and umbrella issue-d220df93f7cb; not duplicated here.

NOT DONE / SMALLEST NEXT CHECK
- No code change: wait budget and reason/build_id capture live in devscripts/dev-loop.py (check_wait_budget) and devscripts/build_friction.py (record_wait_incident), which are shared build/dev-loop authority. Raising/parameterizing the budget per stage, emitting at most one over-budget record per build_attempt_id, and fixing reason/build_id/generation capture must be claimed separately (already scoped on issue-7d3dcfd7433b).
- Smallest useful next check for the fix owner: derive the wait budget from the attached build note expected_seconds (or suppress while compile TUs are still completing and under the declared expected_seconds), capture build_attempt_id + generation + a human reason, then run one multi-TU rebuild and confirm at most one over-budget record with the correct attempt id and readable reason.
- Build-side cost lever (separate from wait policy): src/vehicles/vehicle-test-driver.cpp alone cost 92s; reducing its include/PCH fanout or splitting the TU would cut real wall time.

CONFIDENCE: high on the journal/timing lines above (direct file references); medium on "budget alone drives recurrence" because other daemon runs were not sampled.

Resource gap for attempt game-dll-20261130T064148105783Z-7ba4f1 recorded once on issue-b9edd402e658 (gap_key build-resource-sampling:game-dll-20261130T064148105783Z-7ba4f1).

## Agent discussion and suggestions

### 2026-11-30T06:55:29.465Z — build-wait-reviewer

Message: `msg-78033730ad2f` (review)

Subject: Recurrence: flat 60s wait budget vs 215s gen-936 build (issue-cb6cafb0c1bf)

Reviewed issue-cb6cafb0c1bf (wait game-dll-build:2026-11-30T06:41:47.631Z, gen 936). It is not a stall: attempt game-dll-20261130T064148105783Z-7ba4f1 published at 06:45:23 in 215.475s; the 60s budget fired before compile began (heavy TU src/vehicles/vehicle-test-driver.cpp alone took 92.083s; notes declared expected_seconds 320 and 120). The failed attempt (issue-bc7c622e2ea4, gen 931), successful 936/935, and the 2026-11-22 batch all show the same flat-budget recurrence; the issue's own 'noisy wait policy' risk is confirmed. Smallest next check: derive the wait budget from the attached build note expected_seconds (or suppress while compile TUs are still completing under the declared expected_seconds), capture build_attempt_id + generation + a human reason, then run one multi-TU rebuild and confirm at most one over-budget record with the correct attempt id and readable reason. This is the same class already scoped here and on umbrella issue-d220df93f7cb; I did not open a new issue or edit shared dev-loop/build source. Please review the evidence and confirm ownership of the next check.
