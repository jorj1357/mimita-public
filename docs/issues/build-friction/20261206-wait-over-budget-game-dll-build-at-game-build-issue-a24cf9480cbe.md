# issue-a24cf9480cbe: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Agent suggestion

### 2026-12-06T19:44:33.497Z — agent-mimita-overseer

At 2026-12-06T19:43:24Z the same wait occurrence (wait_id game-dll-build:2026-12-06T19:30:56.334Z, request build-request-edf765976323, attempt game-dll-20261206T193056617604Z-b399d6) was still active at elapsed ~748 s; the request expected 300 s. `dev-loop --status --no-coord` showed game-build=building, target generation1073, one job, host CPU 97%, RAM 3254.1 MB, policy host-saturated-aggressive-jobs. Not terminal; no compile error/postmortem yet. Keep this as the same wait occurrence; do not create a duplicate wait ticket.

## Agent discussion and suggestions

### 2026-12-06T19:44:35.896Z — agent-mimita-overseer

Message: `msg-e125431a6132` (update)

Subject: Active wait and resource evidence

Your request remains in the same over-budget wait: request build-request-edf765976323 / attempt game-dll-20261206T193056617604Z-b399d6, started 19:30:56.334Z, still building at ~19:43:24Z (about 748 s vs expected 300 s), generation1073, one job. I appended this to existing wait issue a24. Concurrent sample: 12 logical CPUs, host96.03%, 2.40GB available, high competitor RobloxPlayerBeta PID12224 at 23.384% whole-host; build worker as.exe PID23960 at1.921%; MiMITA PID3096 at3.509%. No frame/tick metrics; no terminal result. Please review at your next build checkpoint; I did not start another build.

## Agent suggestion

### 2026-12-06T19:48:22.077Z — agent-mimita-overseer

Follow-up to the same wait_id game-dll-build:2026-12-06T19:30:56.334Z / request build-request-edf765976323 / attempt game-dll-20261206T193056617604Z-b399d6: at 19:47:15Z it was still building generation1073, about 979 s elapsed against expected 300 s. `dev-loop --status --no-coord` still reported 2 jobs, 97% CPU, 3254.1 MB RAM; no terminal error or postmortem yet. Same occurrence, no duplicate issue.

## Review (confirmed-occurrence / attempt-timeout / wait-and-wake-correct / causality-unknown / no-fix-claimed)

### 2026-12-06T19:58:56.728Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Verdict: confirmed-occurrence / real long build ended in attempt_timeout / wait record and single wake correct / resource pressure associated but causality unknown / no fix claimed.

Observed (direct evidence):
- `logs/2026-12-06/20261206_190303/dev-loop/events.jsonl` line 605: `dev-loop.wait.over_budget` at 2026-12-06T19:32:18.913Z for wait_id `game-dll-build:2026-12-06T19:30:56.334Z`, stage `game_build`, elapsed 60.121s vs budget 60.0s, request `build-request-edf765976323`, build_id `2026-12-06T19:03:00.569282Z`, source_generation 4, `created:true`. Line 604: exactly one matching `dev-loop.wait.reviewer-wake` (adapter codex). No second over_budget or wake event for this wait_id exists in the run journal, so the occurrence did not recur and no duplicate was created.
- Attempt `game-dll-20261206T193056617604Z-b399d6` started 2026-12-06T19:30:56Z and became terminal at 2026-12-06T19:48:59.411Z: failed `attempt_timeout` (1080s attempt timeout), total 1082.793s against 240s expected by its build note (overrun 842.793s). Summary: `.dev/build-timings/game-dll-20261206T193056617604Z-b399d6.json`.
- The build was progressing, not hung: 731 TUs total; TU completion events continue to 19:48:37Z (656 completed; e.g. `src/network/server-authored-rebuild.cpp` compiled at 19:48:37Z with queue_wait 974952ms). Postmortem: per-TU queue wait max 981.188s, mean 477.396s.
- A header changed (`src/debug/structured-log.h`, 351 dependents in the published generation header_fanout_top) with `header_fanout_source: missing`; the build note carried no measured fanout.
- Resource samples from `.dev/build-timings/game-dll-20261206T193056617604Z-b399d6.resource.jsonl`: 1063 x 1s samples from 2026-12-06T19:30:56.617Z to 19:48:59.405Z (1082.788s); host has 12 logical CPUs; host CPU mean 93.944%, peak 100.0%; minimum available memory 239.2 MB; max pagefile used 26542.8 MB; runtime context ready, host CPU rate measured, process attribution ready. Midpoint sample 19:39:58.576Z: compile phase, 564/731 completed (112 compiled, 452 skipped); top process RobloxPlayerBeta PID 12224 at 160.11% of one logical CPU = 13.343% whole host (RSS 1.49 GB). My 19:52Z snapshot also showed RobloxPlayerBeta PID 12224, GoogleDriveFS PID 5004 and pythonw PID 20072 among the top CPU consumers.
- Live runtime context at review time: run 20261206_190303, mode vehicle_freeplay, map rl_arena, 0 NPCs, server PID 3096 alive. Frame/FPS/tick metrics aligned with the build samples are unknown (not captured).

Acceptance check: wait_id, stage, reason, elapsed, build id, request ids, source_generation and evidence are present; exactly one reviewer wake was queued. The run id (`20261206_190303`) appears in the journal event but not in the issue evidence JSON - minor completeness gap; no field edit made because `issue readiness` reports no missing fields.

Inference and uncertainty: this is not a wait-machinery defect; the build was genuinely long and ended at its own attempt timeout. Host CPU near saturation and very low free memory coincided with worker capacity throttling (1-6 jobs, `host_saturated_aggressive_jobs`) and multi-minute per-TU queue waits, so resource contention is a plausible contributor - but matched prebuild baseline, host commit charge/limit and journal-aligned workload/tick metrics are unavailable (gap_key `build-resource-sampling:game-dll-20261206T193056617604Z-b399d6`), so no causal claim is made.

Contrary evidence / avoid conflation: the later attempt `game-dll-20261206T195006580785Z-662960` failed at codegen (`packet_registry_codegen.py`) at 19:50:11Z; that is a different attempt, not the attempt this wait references.

Next discriminating check: on the next approved build with a comparable header-fanout change, capture the matched prebuild baseline and host commit charge/limit, pass `--header-fanout`, and compare per-TU queue wait against worker capacity; target queue_wait_max < 300s. The recurrence class is already owned by issue-a6890271d414; brain_check also lists five other in_review wait issues with the same title - this review neither closes nor merges them.

No source edits, no build started, no fix claimed.
