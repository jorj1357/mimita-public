# issue-30a3fe71c35d: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (pass)

### 2026-11-28T22:42:03.961Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded reviewer wake wake-695de5686e27 (read-only: no source edits, no build, no close, no fix claimed). Second adapter attempt: codex primary launched 22:26:39 and exited; opencode fallback launched 22:37:35 (attempts=2), matching the known late-dispatch defect on issue-84c584957e65. This review covers only this occurrence.

ACCEPTANCE (met)
- Readiness ready=true, missing=[], 8/8. The issue carries wait_id, stage, reason (present; canonical truncation defect below), elapsed=60.433s vs budget_seconds=60.0, started_utc, request_ids ["build-request-d8f53eb5b8bd"], source_generation=24, paths, acceptance, and proof expectation.
- Exactly one issue and one reviewer wake for this wait: logs/2026-11-28/20261128_213858/dev-loop/events.jsonl line 298 dev-loop.wait.over_budget (created=true) and line 297 dev-loop.wait.reviewer-wake; the wait_id appears on no other lines. One wake wake-695de5686e27 (this). No duplicate issue/wake for this wait_id.

PINNED ATTEMPT (genuine over-budget build, not a stall)
- In-flight attempt game-dll-20261128T222537893323Z-dadf15, generation 839, started 22:25:37.893Z, success=true, no_op=false, build.completed 22:27:14.075Z total 96.147s (worker_total 86.524s). Source .dev/build-timings/game-dll-20261128T222537893323Z-dadf15.json (+ .jsonl).
- Changed: only 2 sources, NO header fanout (changed_headers=[]). 3 compiled / 645 skipped; jobs=12; queue_wait_max 0.001s (no queueing).
- Phases (phase_durations_ms): changed_source_preflight 39.992s, compile 0.889s, link 5.120s, coherence_validation 4.000s, publish 41.976s, object_scan 0.385s.
- The wait fired at 60s while the attempt was inside publish.rename_and_hash (started elapsed_ms 54611, finished 88344).

DISTINCT COMPOSITION VS THE EARLIER 2026-11-28 OCCURRENCES
- Earlier waits were header-fanout rebuilds: ca2828/gen837 compiled 52 TUs in 198s (compile 185s); eb3629/gen836 jobs=2 with 511s max queue wait in 569s. dadf15 has no header fanout and no queueing, yet still exceeds 60s.
- Structural floor for even a 2-file change here: slowest single TU server-packet-chat.cpp 39.887s (parallel ~40s window), link+coherence ~9.1s, publish subphase ~34s -> ~86s worker. The preflight phase's 39.99s wall is the eager compile window of the two changed TUs (both translation_unit.completed events land inside 22:25:40.611-22:26:20.603); the later "compile" phase (0.889s) is only the identity provider. So the flat 60s budget is below the floor for a normal 2-source debug build with one ~40s TU on this host, independent of contention.

NEW MEASUREMENT (report-only; appended to issue-136d4553ff92)
- publish.rename_and_hash = os.replace + sha256_file(228.2 MiB DLL) took 33.733s here (~7.1 MB/s) versus 1.142s in d501fb (issue-136d4553ff92 line 326) and a 1.5s total publish in eb3629. The step is pure rename + 1 MiB-chunked SHA-256 (game_build_worker.py:196-201, 3101-3120); ~7 MB/s is roughly two orders below warm SHA-256 throughput, so it is I/O/AV/disk-bound, not CPU. Cause is INFERRED and unproven (no disk/AV sampling). For this occurrence it is the #2 contributor and pushes an otherwise ~62s build past the 60s wait.

RESOURCE (correlated only)
- Sidecar 95 samples @1s: mean host CPU 61.63%, peak 88.44%, minimum available memory 2,804.5 MiB (~2.74 GiB) — no memory exhaustion, unlike ca2828 (~5.9 MiB free) / eb3629 (~224 MiB free). A payload live pair (server 23036 / client 8240, run 20261128_222552) shared the host; client mode unverified. Memory pressure is NOT a plausible cause here.

KNOWN CANONICAL DEFECTS (not duplicated here)
- evidence.reason is a truncated mid-JSON worker-progress tail; evidence.build_id=2026-11-28T20:17:44.094847Z is the EXE build id, not the DLL attempt; evidence.generation=838 is the previously published generation, not the in-flight 839. Same defects on issue-6e08d89b55e3 and issue-c3ecfab72cba (dev-loop.py check_wait_budget uses latest_build plus the raw game_build_detail tail).
- Postmortem reads only notes[0] (this attempt has a single note, so no impact here) — issue-136d4553ff92.

RECURRENCE / NOISE (recorded, not re-minted here)
- This wait_id is a fresh occurrence on its own auto-minted issue; it is one of ~20 same-titled 2026-11-28 issues. Dedup keys on exact evidence.wait_id (build_friction.py:131-140, docstring :146-147), so every attempt start time mints a new issue. The budget/dedup fix belongs to issue-d220df93f7cb (owner build-coordinator) and issue-44d82d8626ad (owner cpu-investigation); no source edited here.

NEXT DISCRIMINATING CHECK
- Measure one controlled 2-file edit with the live pair stopped, sampling disk/AV, to attribute the 33.7s rename_and_hash; if it stays high without contention, derive the publish identity from the already-staged DLL (hash during link or reuse the linker artifact) instead of re-reading 228 MiB.
- Recalibrate the game-dll wait budget from the build note expected_seconds (90s here; actual total 96.2s, 6.2s over) or a progress-based rule, not a flat 60s.

VERDICT: pass — occurrence confirmed and fully explained (real 96.1s two-file build, no fanout, no queueing; the 60s budget correctly fired; publish hash is the variable #2 phase). No code fix or budget change applied here; canonical evidence, budget, and publish-hash follow-ups live on their existing issues. Issue left open; no runtime/behavior proof claimed.
