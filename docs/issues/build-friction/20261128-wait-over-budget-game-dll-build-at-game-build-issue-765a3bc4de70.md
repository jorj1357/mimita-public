# issue-765a3bc4de70: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-recurring-flat-wait-budget)

### 2026-11-28T21:38:02.432Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Read-only review (build-wait-reviewer, wake-5ca440a7c193, session-a2d41b199a6a). No source edited; no build, run, or issue-close; no fix claimed.

READINESS / PROOF
- issue readiness before review: ready=true, score=8, missing=[], occurrences=[], tasks=[], reviews=[]. Fields are present. proof_expectation = dev-loop wait event + issue record + reviewer wake record; all three exist below, so the wait-record acceptance is satisfied. No behavior proof is claimed (this is a build-friction record, not gameplay).

DIRECT OBSERVED FACTS (UTC)
1. Wait event: logs/2026-11-28/20261128_210930/dev-loop/events.jsonl `dev-loop.wait.over_budget` at 2026-11-28T21:17:07.756Z (run 20261128_210930, dev-loop pid 28220). wait_id=game-dll-build:2026-11-28T21:16:03.194Z, kind=game-dll-build, stage=game_build, elapsed=61.185s vs budget=60.0s, started_utc=2026-11-28T21:16:03.194Z, request_ids=[build-request-f1183e15de17, build-request-b7d828b14f6d], created=true, issue=issue-765a3bc4de70.
2. One reviewer wake, queued exactly once: same journal `dev-loop.wait.reviewer-wake` at 21:17:07.755Z (1 ms before the wait record), adapter=codex, wake=wake-5ca440a7c193 (this session). No second issue and no second wake for this wait_id.
3. In-flight build (the real attempt; see defect): build_attempt_id=game-dll-20261128T211603364320Z-5d8baa, generation=833, revision=725ba4f8... (matches the wait reason). game-build.started 21:16:25.695Z; first TUs submitted 21:16:27.98Z; two TUs ran concurrently (jobs=2, policy=fallback, priority=high): src/physics/physical-entity.cpp 95.313s (done 21:18:03.306Z) and src/network/vehicle-networking.cpp 97.707s (done 21:18:05.695Z); link 5.464s; result ok 21:18:13.529Z; published generation 833 at 21:18:15.575Z. Total 131.691s (worker_total 106.135s). Source: .dev/build-timings/game-dll-20261128T211603364320Z-5d8baa.json plus the same journal game-build.file/result/generation.ready events.
4. Not a stall: at the 60s crossing (21:17:04Z) both TUs had been compiling ~36-37s of their ~95-98s work, i.e. the build was actively compiling and progressed to a successful publish ~68s later. The wait is a true "still busy over 60s", not a wedge.
5. Resource sidecar (same attempt): status=captured, 112 samples @1.0s over 131.672s, host 12 logical CPUs, mean_host_cpu_percent=95.83, peak=99.89, minimum_available_memory_bytes=19,906,560 (~19.0 MiB). runtime_alignment=mode_unverified (pair observed: client pid 8412 ~21.5 fps / 10 remote NPCs, server pid 13124 team_deathmatch 10 NPCs). unavailable_fields include matched_prebuild_resource_baseline, host_commit_charge_and_limit, client_mode_independent_confirmation.

ROOT CAUSE
- Two changed TUs are inherently heavy and were compiled together: vehicle-networking.cpp (gcc --ftime-report: parsing 53.88s, template instantiation 35.11s, ~950 MiB GGC across phases) and physical-entity.cpp (~95s). Compile alone = 98.5s, above the 60s stage budget before link/publish.
- Concurrent near-memory-exhaustion (min free 19.0 MiB) and ~99.9% host CPU plausibly lengthened the compiles, but this is INFERENCE, not proven (no matched pre-build baseline).

FIRST DEFECT (evidence accuracy, not a stall)
- The wait evidence build_id=2026-11-28T20:17:44.094847Z (the previous EXE build) and generation=832 (already published 21:11:23Z) both lag the in-flight attempt (generation 833). Pattern: check_wait_budget sets build_id=self.latest_build and the generation from the prior artifact; the real attempt id is only in the free-text reason (revision 725ba4f8..., jobs=2). Same stale-id defect documented in issue-e5836bb7264f and issue-551c405dc80c. This issue's acceptance requires it to carry build/run IDs; request_ids and the reason are correct, but build_id/generation are misleading. Fix is an evidence-accuracy change in dev-loop.py check_wait_budget, unowned, not made here.

RECURRENCE / CROSS-LINKS
- Recurrence of the flat-60s game_build budget signature already tracked under umbrella issue-e044a931c54b (owner build-runtime-subagents). docs/issues/build-friction holds 269 files titled "Wait over budget: game-dll-build at game_build" (15 created 2026-11-28); each build crossing 60s opens a fresh issue because dedupe keys on a time-derived wait_id. This issue is the single auto-created record for this wait_id; this review created no duplicate.
- Resource handoff appended to issue-2a5c5da53565 (dev-loop reliability under high CPU/memory).

NEXT DISCRIMINATING CHECK (unowned; needs owner/human approval)
- Policy: make WAIT_ISSUE_SECONDS kind+stage aware and progress-based (flag only when stage detail/timeline has not advanced for >=120s), and dedupe by (kind,stage,active build attempt/generation) reusing one issue with appended occurrences, per the existing proposals in issue-e044a931c54b. Changing the spec/dev-loop.py rule is a human/root decision; dev-loop.py may be leased. Not claimed here.
- Evidence: in check_wait_budget, populate build_attempt_id/generation/stage from the active build state (not the previous published artifact). Separate, unowned; no edit made.

CONCLUSION
- Verdict: confirmed-recurring-flat-wait-budget. The wait is genuine (build actively compiling over 60s) and expected for two heavy TUs under severe host memory/CPU pressure; the primary defects are the flat 60s stage budget and stale build_id/generation in the wait evidence. The build published successfully; no live-process disruption is claimed. No source fix claimed; no behavior proof beyond the dev-loop build evidence.
