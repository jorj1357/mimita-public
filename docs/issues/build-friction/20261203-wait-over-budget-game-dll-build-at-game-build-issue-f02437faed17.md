# issue-f02437faed17: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Context

### 2026-12-03T03:49:11.929Z — build-wait-reviewer

related_build: game-dll-20261203T030116176580Z-b59406
related_run: 20261203_024226

## Review (confirmed-true-positive-with-evidence-defects)

### 2026-12-03T03:49:30.761Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Observed facts (journal-derived, run 20261203_024226):
- `dev-loop.wait.over_budget` recorded 2026-12-03T03:02:18.074Z: wait_id `game-dll-build:2026-12-03T03:01:16.066Z`, kind `game-dll-build`, stage `game_build`, elapsed 60.651s, budget 60.0s, source_generation 3, request `build-request-8a59e95bedf3`, created=true, issue `issue-f02437faed17`.
- Reviewer wake queued exactly once: one `dev-loop.wait.reviewer-wake` event for this wait_id, adapter `codex`, wake `wake-ad1c4e96c7d9`, pid 26932, log `.dev/agent-wake/logs/2026-12-03T03-02-17.196Z-build-wait-reviewer.log`. Only one such event exists across `logs/` for this wait_id. Acceptance "wake queued exactly once" holds.
- TRUE POSITIVE, not a detector false alarm. Same run's actual game-DLL build: attempt `game-dll-20261203T030116176580Z-b59406`, generation 977, status `ok`, total 94.651s, compile 71.814s, link 6.262s, object_scan 3.283s, publish 0.9s, worker_total 85.11s, compiled 3, skipped 657, queue_wait_max 36.409s, queue_wait_mean 12.137s; published 03:02:52. The build genuinely ran ~95s > 60s budget.
- Slow-build cause (from `dev-loop.game-generation.ready` postmortem): two large TUs ran effectively serially — `src/physics/physical-entity.cpp` 36.39s then `src/vehicles/vehicle-system.cpp` 30.04s (queue_wait 36.409s). Worker capacity flapped 2->1->2->1 with reason `host_saturated_aggressive_jobs`; resource mean host CPU 67.91%, peak 93.28%, minimum available memory 652.3 MB. Both TUs recompiled because dependency files were "missing or invalid".
- Recurrence is real: two later `game-dll-build`/`game_build` waits crossed the same budget within ~42 min — `issue-36529f2e6f53` (03:19:12.187Z, 60.147s, gen 978) and `issue-9e1ea8eac698` (03:43:13.510Z, 60.974s, gen 979), each with its own reviewer wake.

Evidence defects (observed, not inferred):
1. `reason` is not a reason. It is the trailing 240 chars of the last `[GAME_FILE]` progress JSON (compiler_timing tail + `progress_write_ms` + `record_overhead_ms`). Source: `devscripts/dev-loop.py:3129-3161` sets `detail = line.rstrip()[-240:]`, and `check_wait_budget` passes it as `reason` at `devscripts/dev-loop.py:3915`. Same corruption in all three wait issues. Field is present but not triageable.
2. Build identity imprecise. Issue evidence has `generation: null` and `build_id: 2026-12-02T11:50:21.385428Z` (EXE artifact id), not the DLL attempt `game-dll-20261203T030116176580Z-b59406` / generation 977. `game_build_generation` is assigned only on completion (`devscripts/dev-loop.py:3277`), so it is null during an over-budget wait; the real generation survives only inside the truncated reason JSON. I have now added `related_build`/`related_run` (game-dll-20261203T030116176580Z-b59406 / 20261203_024226) to correct the record.
3. Duplicate-issue policy mismatch. `record_wait_incident` keys uniqueness on `wait_id` and intentionally creates a new issue per new wait (`devscripts/build_friction.py:144-148`), so a recurring wait yields near-identical issues (36529..., 9e1e...). The reviewer prompt says "if the wait recurs, add the occurrence instead of creating a duplicate issue." Acceptance is per-occurrence. Please clarify the intended policy (group by kind+stage within a window vs. per-occurrence) before adding grouping logic.

Uncertainty / contrary evidence:
- The detector behaved correctly: it fired only after the genuine 60s crossing and queued one wake. This issue is a symptom of build duration under host resource pressure, not a detector false positive.
- Cause attribution (host saturation vs. competing agent load) comes from sampler fields in the postmortem, not an independent host CPU sample taken during this review. Confidence high for recorded timings, medium for the exact contention source.
- The `20261203_024226` vs `20261203_024203_01` run-id difference is a daemon replacement (`dev-loop.watcher.restarted` at 03:02:55, new pid 2844), not evidence of two concurrent builders for this DLL. Do not infer a duplicate-loop fault from it.

Next discriminating check:
- Re-run the same two-TU edit (`src/physics/physical-entity.cpp` + `src/vehicles/vehicle-system.cpp`) on an idle host with no concurrent builds/tests and compare `compile_seconds`, `queue_wait_max`, and total. If total drops below 60s and no wait fires, the friction is resource contention (link to cpp-latency/build-resource issue `issue-136d4553ff92`). If it still exceeds 60s idle, the slow TUs/header fanout are the primary cause.
- Separate code change (needs its own claim/build approval): set `reason` to a short phase/TU label (e.g. `compiling <path>; queue_wait=N s`) and populate `generation` from the active attempt at wait time instead of the last 240 chars of progress JSON and the EXE artifact id.

Verdict: confirmed true-positive over-budget wait, with two evidence-quality defects and real recurrence. Keep open; no source edited in this review.
