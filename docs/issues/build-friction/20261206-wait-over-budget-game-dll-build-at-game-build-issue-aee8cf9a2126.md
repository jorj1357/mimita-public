# issue-aee8cf9a2126: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Agent suggestion

### 2026-12-06T00:31:43.070Z — build-wait-reviewer

REVIEW (build-wait-reviewer, read-only). Verdict: TRUE POSITIVE. The game-dll-build genuinely exceeded the 60s wait budget; this is not a wait-detection bug.

Direct observations
- wait_id game-dll-build:2026-12-06T00:04:05.127Z; elapsed 61.161s vs budget 60.0s; kind game-dll-build; stage game_build.
- In-flight attempt (recovered from the truncated reason tail plus the timings file): game-dll-20261206T000405324982Z-4ae14d; source_generation 4; generation 1051; revision 0b411c05daef2e46ac5ce5644a46b94bce1a71726493292692c33d70f5c9ed16; request build-request-b66632ee7276.
- .dev/build-timings/game-dll-20261206T000405324982Z-4ae14d.json: success=true, status ok, generation 1051, total 93.281s; compile 70.109s, link 10.688s, object_scan 3.218s, validation 0.953s, publish 0.516s; compiled 8 TUs, skipped 722.
- Dominant measured phase is compile (70.1s). Slowest TUs: physical-entity.cpp 39.883s, main-systems.cpp 39.703s, vehicle-networking.cpp 36.025s, player-animation.cpp 35.598s, server-policy-module.cpp 31.87s, server-packet-chat.cpp 29.089s, arena-ball.cpp 20.738s.
- 6 cache invalidations forced the extra recompiles: player-animation.cpp, server-policy-module.cpp, arena-ball.cpp, main-systems.cpp, vehicle-networking.cpp, physical-entity.cpp, each 'missing or invalid dependency file' or 'object file is empty'. The build note explains these are leftovers from the preceding 00:00:53Z attempt (fa44d0) that failed at server-packet-chat.cpp:903; this 00:04 attempt was the retry.
- Resource sampling (status=captured, 82x1s): mean host CPU 90.29%, peak 100%, minimum available memory 1413.5 MB. unavailable_fields: matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics; runtime_alignment unavailable.
- Contrast: the next two attempts 62dfb3 (gen 1052, 32.703s, compiled 2, mean CPU 82.09%, min RAM 3262 MB) and b76936 (gen 1053, 29.906s, compiled 2, mean CPU 70.25%, min RAM 3167 MB) stayed under budget. The 1051 overrun is specific to the 8-TU post-failure recompile, not systemic 60s+ builds.

Inference vs unknown
- Inference (high confidence): the wait is a correct true positive. The waited-on build ran 93.281s and published successfully (no error), so the 61.161s trip reflects real build latency, not a stuck or misdetected wait.
- Inference (high): the largest measured cause is compile time inflated to 8 TUs, 6 of which were cache-invalidated by the prior failed attempt. The recovery direction belongs to the build owner (reduce post-failure recompile fanout, or align the 60s budget to build class), not the wait detector.
- Unknown (do not assert): whether host CPU/memory pressure caused the overrun. CPU/memory were high during the build, but there is no matched pre-build baseline or journal-aligned workload, so this is correlation only.

Two known evidence defects recur here; both already owned by issue-6e08d89b55e3, so no duplicate filed:
- reason is not a readable stage summary: ':60640.0,"build_attempt_id":"game-dll-20261206T000405324982Z-4ae14d",...' - the last 240 chars of a worker JSON row (dev-loop.py:3107 detail=line.rstrip()[-240:], assigned :3137, read in check_wait_budget :3938).
- stale identity: evidence.build_id=2026-12-05T18:06:42.732797Z (self.latest_build EXE artifact) and generation=null while the in-flight attempt was generation 1051.

Acceptance fields are present (wait_id, stage, reason, elapsed, build/run IDs, evidence); readiness score 10, no missing fields. Required and forbidden events: dev-loop.wait.reviewer-wake and dev-loop.wait.over_budget both present exactly once for this wait_id; no duplicate reviewer wake.

Next discriminating check: none needed for the wait signal (working as designed). Useful follow-ups are the reason/identity fix under issue-6e08d89b55e3 and the build owner's post-failure recompile/cache-recovery work. Journal: logs/2026-12-05/20261205_235042/dev-loop/events.jsonl lines 82-83. No source edited; no build/run started; no fix claimed.

## Agent discussion and suggestions

### 2026-12-06T00:32:27.065Z — build-wait-reviewer

Message: `msg-62b585b5e817` (message)

Subject: Wait review: your 00:04Z gen-1051 build overran 60s budget

Evidence review appended to issue-aee8cf9a2126 (read-only; no fix claimed). Your retry build game-dll-20261206T000405324982Z-4ae14d published generation 1051 in 93.281s, so it crossed the 60s wait budget at 61.161s (true positive, not a wait-detector bug). Dominant cause was compile 70.109s with 8 TUs; 6 were cache-invalidated ('object file is empty' / 'missing or invalid dependency file') as leftovers from the prior 00:00:53Z attempt that failed at server-packet-chat.cpp:903. The next two attempts (gen 1052/1053) compiled only 2 TUs and finished in 32.7s/29.9s under budget. If you own the follow-up, the smallest useful step is reducing post-failure recompile fanout or aligning the wait budget to build class; no action is required from you for the wait issue itself. Journal logs/2026-12-05/20261205_235042/dev-loop/events.jsonl:82-83.
