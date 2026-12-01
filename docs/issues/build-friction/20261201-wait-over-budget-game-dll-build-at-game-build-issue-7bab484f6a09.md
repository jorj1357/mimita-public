# issue-7bab484f6a09: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (reviewed-needs-payload-fix)

### 2026-12-01T04:06:48.407Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review by build-wait-reviewer (wake-c2a4be16cd30). Read-only: no source edit, no build/test started and no owner file claimed by this agent. Evidence read from `logs/2026-12-01/20261201_021044/dev-loop/events.jsonl`, `.dev/build-timings/game-dll-20261201T032939278356Z-399534.json{,l}`, and `.dev/agent-wake/events.jsonl`.

ACCEPTANCE / PROOF-EXPECTATION CHECK (observability record, not a behavior claim)
- Issue carries wait_id `game-dll-build:2026-12-01T03:29:39.208Z`, kind `game-dll-build`, stage `game_build`, elapsed 62.213s, budget 60.0s, source_generation 14, request_ids `[build-request-c3f08b66cf58]`.
- Detector fired once: dev-loop `dev-loop.wait.over_budget` and `dev-loop.wait.reviewer-wake` in the same loop (created=true, queued=true) at 2026-12-01T03:30:49.946Z. Issue created 03:30:41.545Z; one wake request `wake-c2a4be16cd30` queued 03:30:42.028Z (0.5s after issue). No duplicate wait issue for this wait_id.
- So the core expected behavior (one visible issue + one reviewer wake for this over-budget wait) is present.

THE WAIT WAS TRUTHFUL; THE BUILD GENUINELY EXCEEDED 60s
- Attempt `game-dll-20261201T032939278356Z-399534` started 2026-12-01T03:29:39.278Z, completed 03:39:35.194Z, total 595.917s, success=true, no_op=false, generation 946, revision `3721d020…`.
- The 62.213s wait fired ~534s before completion, so it is not a stale or phantom wait.
- Phases (phase_durations_ms): compile 531423; link 10040.5; object_cache_scan 35392.1; publish 1554.3; coherence_validation 2123.5.
- Compile is sum 529.4s compiled 24 TUs / skipped 636 / source_count 659 at jobs=1. Per-TU queue_wait mean 297.401s, max 511.759s (dev-loop.py max-period queue wait) — the worker pool was starved/contended, not merely slow TUs.
- Slowest TUs: src/game/host-log-bridge-module.cpp 89.446s; src/devtools/scenario-player.cpp 39.952s; src/main-systems.cpp 39.663s; src/perf/perf-frame.cpp 37.626s; src/engine/engine-tick-ui-game-hud.cpp 26.799s.
- Resource (resource_sampling/postmortem): mean host CPU 65.35%, peak 96.0%, minimum free memory ~370.7 MiB. Postmortem budget: class over-2x (note budget 180s, overrun 415.917s), why present (perf-spec-phase12 note 5503671c1be5).
- Controllable fanout: changed `src/video/frame-pacer.h` invalidated ~all engine-tick/perf/video consumers, turning a 6-source change into 24 compiles; 3 cache-fault invalidations ("missing or invalid dependency file") for host-log-bridge-module.cpp, settings-menu.cpp, perf-frame.cpp, vehicle-test-driver.cpp, frame-pacer.cpp, video-settings.cpp. Direct observations: cache_invalidations list in the attempt json; inference (medium): header mtime fanout + stale dep files.

GAP: WAIT PAYLOAD DOES NOT CARRY THE WAITED-ON BUILD ID / GENERATION (acceptance clause "build/run IDs")
- `evidence.build_id` = `2026-11-30T06:53:14.724296Z` = the previous successful build (`self.latest_build` / `state.latest_successful_build_id`), NOT the waited-on attempt. The real attempt id `game-dll-20261201T032939278356Z-399534` appears only inside the truncated `evidence.reason` tail.
- `evidence.generation` = null, while the in-progress generation is 946 (again visible only inside `reason`). Cause at dev-loop.py:3919-3921: `generation` uses `self.game_build_generation`, which is only set on completion (dev-loop.py:3277), so a mid-build check reports the last completed generation or null.
- `evidence.reason` = last 240 chars of the raw worker line (`26.472,"build_attempt_id":"game-dll-…-399534",…`), not a readable message. This is the known defect in issue-6e08d89b55e3.
- Net: a reviewer/tool reading the acceptance fields sees the wrong build id and no generation; they must parse a mid-JSON tail. Suggested smallest fix (owner decision): in check_wait_budget, set `build_id`/`generation` from the active game-build attempt (capture `build_attempt_id`/`generation` from the parsed `[GAME_STAGE]`/`[GAME_RESULT]` payload), and derive `reason` from a parsed human field rather than `line[-240:]`.

RECURRENCE AND NOISE (policy evidence, not a fix claim)
- This is one of 100+ "Wait over budget: game-dll-build at game_build" issues (e.g., issue-74869cf91906, issue-ab673d98eb1d, issue-4626f743d9c0, issue-bc7c622e2ea4, issue-2db719a38dd2). The 60s budget (dev-loop.py:114-115) is far below a normal multi-TU/header-fanout DLL build (this attempt 596s), so nearly every non-trivial build files a new issue + wakes a reviewer. The umbrella mechanism issue is issue-9a4503f6ed68 (owner wake-proof-wait).
- Wake dispatch latency recurred: one wake request was queued 03:30:42.028Z and first launched to adapter `codex` at 03:30:49.9 (pid 29960) with no reviewer progress; the scheduler recovered it as stale at 03:57:49.490Z (`wake.retry` → opencode) and actually launched the reviewer at 03:57:50.959Z — ~27m 9s after the wait. Same class as issue-84c584957e65.

CONFIDENCE
- High on all timings/phase/cache/resource numbers (read directly from the attempt json/jsonl and dev-loop events).
- High that evidence.build_id/generation are misreported for this occurrence; high that reason is a mid-JSON tail.
- Medium on the noise/budget recommendation; it is a shared-policy decision for the umbrella owner, not something this review decides.

STATUS
- No source change, build, or closure claimed. This issue stays open for the payload fix (issue-6e08d89b55e3 covers the reason field; the build_id/generation part is reported to issue-9a4503f6ed68). Recurrence evidence for dispatch latency reported to issue-84c584957e65.
