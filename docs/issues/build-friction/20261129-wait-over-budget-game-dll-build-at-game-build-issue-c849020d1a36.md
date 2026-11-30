# issue-c849020d1a36: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-build-friction)

### 2026-11-29T23:03:44.838Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewed by build-wait-reviewer (wake-682a42493506). Verdict: CONFIRMED build friction. The 60s wait is real; it is the early indicator of an attempt that later exceeded the 1080s attempt timeout.

WAIT OCCURRENCE (this issue)
- wait_id game-dll-build:2026-11-29T22:25:17.539Z, kind game-dll-build, stage game_build, elapsed 60.376s, budget 60.0s, source_generation 7.
- Underlying attempt: game-dll-20261129T222517576582Z-005f9b, started_utc 2026-11-29T22:25:17.578Z (matches .dev/build-timings/*.resource.json).

MEASURED CAUSE (pinned, .dev/build-timings/game-dll-20261129T222517576582Z-005f9b.*)
- Attempt outcome: FAILED by attempt timeout. jsonl tail: stage.failed stage=worker_supervised reason=timeout attempt_timeout_seconds=1080.0; build.failed exit_code=124 failed_phase=attempt_timeout, duration 1082.319s.
- Dominant phase: compile started at t=13.1s and never completed before the 1080s timeout.
- Bottleneck is compile-queue starvation, not per-TU compile time. TUs carried queue_wait_ms ~1.0e6, e.g. src/network/server-projectiles.cpp submitted 22:25:32, started 22:42:58 => queue_wait_ms 1,046,274, compiled 17.68s; src/network/server-world-destruction.cpp queue_wait_ms 1,063,962.
- Other phases were normal: object_cache_scan 7.07s, identity_and_cache 0.056s, vendor_compile 0.013s.
- Resource evidence: .resource.json duration 1082.4s, samples 1069 @1s, host CPU mean 58.6% / peak 99.4%, minimum available memory 733,396,992 bytes. Concurrent dev-loop status showed "BUILD JOBS: 2 jobs cpu=60% ram_mb=2156.2" (two whole-DLL builds active on this host during the attempt).

INTERPRETATION (direct vs inference)
- Direct: the 22:25 attempt timed out at 1080s after compile.queue_wait dominated.
- Inference: a concurrent whole-DLL build plus large header fan-out starved the compile pool. The 60s wait fires long before the real, much larger timeout. Consistent with issue-af918e14ab2f (large fan-out rebuild past estimate, 492 objects reused).

RECORD/ACCEPTANCE CHECK
- Readiness ready=true, missing=[]. wait_id, stage, elapsed, budget, source_generation and request_ids are present. Record side largely meets acceptance.
- Reviewer wake queued exactly once: wake-682a42493506 for issue-c849020d1a36, status launched (one wake for this wait_id). OK.
- DEFECT: evidence.reason is a truncated JSON tail, not a human reason: 668.118,"build_attempt_id":"...","source_generation":7,"generation":909,... . Root: dev-loop.py:3130 truncates each build line to its last 240 chars (line.rstrip()[-240:]) so the [GAME_STAGE] {... head is lost, then dev-loop.py:3915 stores game_build_detail verbatim as reason. The "reason" the acceptance requires is therefore unparseable.
- EVIDENCE GAP: the dev-loop.wait.over_budget runtime event for this exact wait_id was not found in retained dev-loop journals (logs/2026-11-29/20261129_213821/dev-loop/events.jsonl holds the 21:45:04 wait, not 22:25:17). Only the wake request and build-timings remain. Missing journal sample = unknown, not zero.

RECURRENCE
- One of many duplicate "Wait over budget: game-dll-build at game_build" issues for the same stage (siblings include issue-0343583a60f8 22:15, issue-b20b6d6005eb 21:45 gen905, issue-1a809b41f08c, issue-bccd816a3abd, ...). build_friction.py:138 keys uniqueness on wait_id, so each new build start mints a new issue. Recurrence is appended here, not re-created.

RECOMMENDATION (not self-approved)
- Treat this as a sample for umbrella issue-136d4553ff92 / issue-d220df93f7cb instead of a per-attempt fix. Smallest useful next checks: (1) record per-attempt compile.queue_wait distribution and whether >1 whole-DLL build was active; (2) fix the truncated reason (store the parsed stage/message, not the 240-char line tail). No source edited or claimed by me. Unknowns: which request owned the concurrent second build at 22:25, and whether the compile job count should adapt to concurrent builds.
