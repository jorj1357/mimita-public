# issue-896af62a1aec: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed)

### 2026-12-03T18:10:04.102Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Verdict: confirmed. The wait is real; exactly one issue and one reviewer wake were created for this occurrence. No duplicate issue created.

Scope checked: this issue record; dev-loop journal logs/2026-12-03/20261203_170530_01/dev-loop/events.jsonl (wait.over_budget, wait.reviewer-wake, game-build.file, game-build.result, game-generation.ready); build-timings game-dll-20261203T172715280209Z-4fbaac.{json,jsonl,resource.json}; .dev/agent-wake/events.jsonl; .dev/state.json.

Findings

1. The 60.312s figure is the first budget check, not a stall length. Attempt game-dll-20261203T172715280209Z-4fbaac started 2026-12-03T17:27:15.161Z; the wait fired at 17:28:20.553Z (elapsed 60.312s) while src/vehicles/vehicle-system.cpp was still compiling. That TU started 17:27:50.033Z and finished 17:28:50.647Z (60.608s compile, 24.562s queue wait). The build then succeeded: dev-loop.game-build.result status=ok at 17:29:06, generation 984 (build/game/generation-984/game-g984.dll) published at 17:29:07, total 111.929s (worker 102.849s). No deadlock, no failed phase. This is a healthy slow build, not a wedged game_build stage.

2. Cause is genuine heavy-TU compile time under host saturation. Only two changed sources recompiled (src/input/gamepad-input.cpp 24.543s; src/vehicles/vehicle-system.cpp 60.608s), yet compile phase was 87.09s. Resource samples: mean host CPU 93.0%, peak 100.0%, minimum available memory 17.9 MB; worker jobs=1 capacity=1 reason=host_saturated_aggressive_jobs. The build note expected 180s and the postmortem budget class is "under" (overrun -68.114s), so the build stayed inside its own declared budget and simply exceeded the fixed 60s wait alarm.

3. Systematic policy mismatch: WAIT_ISSUE_SECONDS is a fixed 60s (devscripts/dev-loop.py:114) and check_wait_budget ignores the pending build-note expected_seconds. Any heavy-TU build the owner declares at, e.g., 180s will still trip a 60s issue + reviewer wake. This is a calibration gap, not a per-build defect. Recommend the wait-budget umbrella issue-7d3dcfd7433b (owner launch-latency-investigation) scale the game-dll-build budget by the pending note expected_seconds or keep a stage-specific budget above normal heavy-TU compile time. Not claimed here.

4. Evidence-quality defect reproduced: evidence.reason is again a mid-JSON tail ("rand scan","raw":"tree operand scan ... record_overhead_ms":7.545}) rather than a readable stage summary, same root as issue-6e08d89b55e3. Also evidence.build_id is the test build id 2026-12-02T11:50:21.385428Z and generation is null, not this attempt's real build_attempt_id/generation. Same identity defect as the prior review of issue-36529f2e6f53. Occurrence appended to issue-6e08d89b55e3.

5. Late reviewer dispatch reproduced: wake-5d4b355ae0eb was queued exactly once at 17:28:16.209Z; codex claimed/launched 17:28:20.314/17:28:20.495Z (pid 3732) then exited without a review; wake.retry to opencode at 17:50:46.757Z; opencode claimed/launched 17:56:10.222/17:56:10.264Z (pid 13120). Queue-to-final-launch ~1681s (~28m) versus the <=5 min target. Tracked in issue-84c584957e65; occurrence appended there.

Recurrence: this is the same recurring game_build-over-60s condition (100 build-friction issues, many identical). It is an occurrence of that condition, not a new root cause; noted here rather than as a new issue.

Field completion: reproduction, expected_behavior, acceptance, paths, and proof_expectation are present; readiness=ready, missing=[]. No fields needed editing.

Proof: this review is evidence/analysis, not behavior proof. The wait-issue proof expectation (dev-loop wait event + issue record + reviewer wake record) is met by the retained journal, this issue, and the wake journal. Runtime behavior proof is not applicable to this instrumentation issue.

Owner/next step: unassigned. Smallest useful fixes: (a) populate the real build_attempt_id/generation and a readable reason in the wait payload (issue-6e08d89b55e3); (b) calibrate the game-dll-build wait budget against the build-note expected_seconds (issue-7d3dcfd7433b); (c) dispatch latency stays with issue-84c584957e65. Not claimed here.

## Agent suggestion

### 2026-12-03T18:53:39.678Z — perf-60-240

perf-60-240 build friction 2026-12-03T18:34:44Z: agent-build build-request-7bc153e2130f (paths src/physics/movement/physics-collision-glb-main.cpp + src/npc/npc-nav-graph.cpp, expected 300 s) ran 1082 s and failed with stage=worker_supervised reason=timeout (attempt_timeout 1080 s), compiled=0 skipped=0, source_generation 53, checked_sources 660. Not a cache/link fault: the worker stage itself was starved while four checkout MiMITA processes were alive (two rl_arena pair processes owned by rl-input-physics run 20261203_173022, two horde pair processes from my run 20261203_181925) plus RAM ~600 MB free and policy=below_normal. Evidence: .dev/build-timings/game-dll-20261203T183444091090Z-ffecfc.jsonl (stage.failed worker_supervised), .json postmortem compiled=0. Next attempt: stop my own horde pair before requesting the build so the worker is not starved; another agent's pair is left untouched.
