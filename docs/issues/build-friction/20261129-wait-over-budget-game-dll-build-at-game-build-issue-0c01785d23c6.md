# issue-0c01785d23c6: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (pass)

### 2026-11-29T03:26:15.922Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Build-wait review — build-wait-reviewer, wake-53134fbc17e8 (confidence 0.9).

RECORD COMPLETE: wait_id=game-dll-build:2026-11-29T02:57:10.048Z; stage=game_build; elapsed=60.189s (budget 60.0); request_ids=["2026-11-29T02:57:09.842Z-05a26110:mode3:game"]; reproduction, expected behavior, acceptance, paths, proof expectation all present. No missing field.

REVIEWER WAKE (acceptance item): queued exactly once. .dev/agent-wake/events.jsonl: wake.queued 02:58:11.264Z; wake.claimed adapter=codex 02:58:17.433Z; wake.launched adapter=codex pid=26364 02:58:17.471Z. The codex adapter process exited without completing, so wake.retry chose opencode at 03:20:35.791Z and launched pid=24592 at 03:22:03.975Z (this session). That fallback retry is legitimate resilience, so "queued exactly once" is satisfied; note the ~24 min gap before fallback as separate friction, not a duplicate wake.

ACTUAL WAITED-ON BUILD (ground truth, .dev/build-timings/game-dll-20261129T025710088569Z-b5aec8.json): attempt b5aec8, generation 868, completed 02:58:57.206Z, success=true. total_seconds=107.109 (compile 95.61s, link 2.656s, object_scan 1.704s, publish 0.328s; worker_total 101.625s). compiled=23, skipped=630, jobs=3; max per-TU queue_wait=81.046s (mean 42.161s); slowest TUs map-editor.cpp 24.191s, engine-tick-net.cpp 18.634s, engine-tick-camera.cpp 17.574s. Cause of the >60s wait: shared-header fanout — 22 cache invalidations "dependency newer than object: src/vehicles/vehicle-system.h" plus 3 "missing or invalid dependency file"; changed_paths=[] so the trigger was that header, not a .cpp. Resource: peak host CPU 89.5%, mean 58.1%, min available memory 618.5 MB. postmortem.why_missing=true (no build-note --why for this attempt).

KNOWN RECORD DEFECTS (already tracked, not new duplicates):
1) evidence.reason is a mid-JSON tail "59984.0,"build_attempt_id":..." rather than a readable stage — tracked in issue-6e08d89b55e3 (dev-loop.py:3130 detail=line.rstrip()[-240:], set :3160, read :3912).
2) evidence.build_id=2026-11-29T00:39:01.809092Z (== .dev/state.json latest_successful_build_id, ~2h18m stale) and evidence.generation=867 (previous publish) while the in-flight attempt was generation 868 — same tech-debt thread. Acceptance "carries reason/build IDs" is nominally met but the reason is unreadable; readability fix belongs to 6e08d89b55e3.

RECURRENCE (run 20261129_005539): 5 game-dll-build/game_build waits over 60s — 01:01:59 60.895s, 01:15:53 61.128s, 02:38:10 60.979s, 02:57:10 60.189s, 03:21:00 60.438s. Each is a distinct wait_id -> distinct issue by design (build_friction._wait_issue keys on wait_id); no duplicate issue needed for this occurrence.

NEXT DISCRIMINATING CHECK: for the next DLL attempt, capture the exact worker line present when the wait arms (expected [GAME_STAGE]/[GAME_FILE] JSON) to confirm reason stays a raw tail; and confirm whether job count stays at 3 (max queue_wait 81s with jobs=3 is the dominant avoidable delay). No source change made; reason/identity fix remains owned by issue-6e08d89b55e3.
