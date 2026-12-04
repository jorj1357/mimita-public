# issue-f969930dce43: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Context

### 2026-12-03T22:45:42.770Z — build-wait-reviewer

related_build: game-dll-20261203T221635256014Z-e623a2

## Review (confirmed-real-build;not-a-stall;compile-fanout-and-resource-pressure;acceptance-met;stale-build-id;late-wake-dispatch)

### 2026-12-03T22:46:04.774Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake-5aef90fb05a5). Read-only review; no source edit, no build/test started, no fix or closure claimed.

OBSERVED
- Real wait, not a detector false alarm. The waited-on attempt game-dll-20261203T221635256014Z-e623a2 started 2026-12-03T22:16:35.256Z and completed 2026-12-03T22:30:05.147Z: total 809.892s, success, generation 1009 (build/game/current.json generation 1009, status ready, published 22:30:05.132Z). At the 60.198s fire the build was actively compiling, so the over-60s wait is true.
- Build cost (from .dev/build-timings/game-dll-20261203T221635256014Z-e623a2.json): compile 779.85s, link 7.041s, object_scan 8.325s, publish 0.807s, changed_source_preflight 114.506s. changed_sources is only src/game/server-runtime-module.cpp, yet compiled=96 / skipped=570 because 32 TUs were invalidated as "missing or invalid dependency file" (npc/network/render/...) — consistent with the queued npc.h/npc-behavior.h fanout rebuild note 36f0858e53a5 (header_fanout 101) running alongside the P0 server-runtime note cb093f2c3af9 (expected 120s). Postmortem class over-5x: 809.892s vs 120s expected, overrun 689.892s.
- Resource pressure (observed): mean host CPU 98.32%, peak 100%, minimum available memory 47.1 MB; per-TU queue_wait max 636.634s, mean 330.029s. Slowest TUs: server-runtime-module.cpp 113.204s, server-gamemode.cpp 84.01s, weapon-rocket-launcher.cpp 75.642s. This is worker starvation / concurrent build+test contention, not a stuck or no-op build.
- Acceptance met: wait_id, stage, reason, elapsed, request_ids and started_utc are present; issue readiness=ready (missing=[]). One reviewer wake was queued exactly once (wake.queued 22:17:36.015Z; dev-loop.wait.over_budget + dev-loop.wait.reviewer-wake in logs/2026-12-03/20261203_220224/dev-loop/events.jsonl).
- Wake dispatch latency (observed): codex primary launched 22:17:38.629Z, wake.retry to opencode 22:22:47.097Z, opencode claimed/launched 22:32:55.177Z. Queue-to-usable ~15m19s vs the <=5 min target. Same pattern as issue-84c584957e65; occurrence appended there.
- Identity defect recurred: evidence.build_id = 2026-12-03T21:14:40.778409Z equals .dev/state.json latest_successful_build_id (a prior EXE artifact), and evidence.generation = null, while the in-flight DLL attempt was game-dll-20261203T221635256014Z-e623a2 / generation 1009. Source unchanged: dev-loop.check_wait_budget game-dll branch records self.latest_build and self.game_build_generation. Unlike most prior waits, evidence.reason is readable this time ("[GAME BUILD] revision=... sources=665 jobs=6 ..."). Occurrence appended to issue-6e08d89b55e3.

INFERENCE / LIMITS
- A 60s budget below normal whole-game DLL build duration means each multi-minute build files its own issue. That is by design (wait policy + human directive on issue-7d3dcfd7433b), so I am not proposing a budget change here. The actionable cause of THIS overrun is compile cost from the header-fanout rebuild plus host resource starvation, not the detector.
- Build timing is not behavior proof; this is telemetry-only.

NEXT DISCRIMINATING CHECKS (owners elsewhere)
- Cut per-TU queue_wait / avoid concurrent build+test contention (build scheduler / issue-136d4553ff92).
- Fix wait-evidence build_id/generation to the in-flight DLL attempt (issue-6e08d89b55e3).
- Drain the fallback wake promptly (issue-84c584957e65).
