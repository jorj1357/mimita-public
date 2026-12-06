# issue-17c8dccd97f9: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-build-wait)

### 2026-12-06T18:13:09.826Z — build-wait-reviewer

Reviewer: build-wait-reviewer

INDEPENDENT BOUNDED REVIEW (build-wait-reviewer; wake wake-083d25c1ba75; read-only: no source edit, build, run, lease, close, or fix claim; 2026-12-06T18:12Z).

OBSERVED FACTS
- Issue readiness: ready=true, score 10/10, missing=[]. It carries wait_id=game-dll-build:2026-12-06T17:47:03.116Z, stage=game_build, budget_seconds=60.0, elapsed_seconds=60.88, request_ids=[build-request-e5fd6d0588bf], source_generation=2. No duplicate issue exists for this wait_id; issue-696255068248 is a later, distinct wait (game-dll-build:2026-12-06T18:04:09.789Z).
- Not a wedged build: build-request-e5fd6d0588bf is status=published (updated 17:48:43.306Z) and attempt game-dll-20261206T174703267557Z-02c2e1 succeeded (success=true), publishing generation 1067 at 17:48:41.732Z (build\game\generation-1067\game-g1067.dll). Attempt totals: total 99.058s, compile 72.219s, link 10.265s, object scan 8.169s, queue_wait_max 0.0.
- Dominant cost was one TU: src/physics/physical-entity.cpp compiled in 70.318s; the only other compiled TU was module-identity-provider (1.246s); 729 TUs were skipped. One TU's compile time alone exceeded the 60s wait budget, so the threshold crossing was determined before the build ended.
- Host pressure is directly observed for this attempt (not inferred): postmortem resource mean host CPU 92.47%, peak 100%, minimum available memory 2228.6 MB; worker capacity was clamped 6 -> 1 at 17:47:09.587Z with reason host_saturated_aggressive_jobs (later samples also memory_aware_jobs). The change note expected 45s; the postmortem classifies the attempt as over-2x with 54.058s overrun and suggests inspecting the TU / reducing includes and moving concurrent work off the critical path.
- Wake: exactly one wake was queued for this wait occurrence (wake-083d25c1ba75, wake.queued at 17:48:04.755Z). The request file records attempts=2: a codex-adapter launch at 17:48:20.032Z (pid 27072) exited without delivering, wake.retry at 18:00:19.755Z, and the opencode launch at 18:05:21.061Z. The acceptance "reviewer wake queued exactly once" is met, but review started about 17 minutes after the alarm.
- Recurrence: 8 "Wait over budget" issues were created on 2026-12-06 alone (issue-aee8cf9a2126, issue-af037c3c0981, issue-dbc36c163d1a, issue-bf28dc8a2793, issue-6a0031a4e553, issue-3eae859b7f85, issue-17c8dccd97f9, issue-696255068248). The coordination DB also holds 14 prior reviews with verdict confirmed-wait-policy-noise.

INFERENCE / UNCERTAINTY
- Inference: WAIT_ISSUE_SECONDS=60 (devscripts/dev-loop.py:115, env MIMITA_WAIT_ISSUE_SECONDS) sits below the observed floor of a game-DLL build that recompiles one heavy TU (~99s here). This issue class is therefore expected to repeat on healthy builds, and the reviewer wake adds agent cost without new information unless the build is actually wedged.
- Uncertainty: I cannot attribute the 70.3s TU compile or the host saturation to a specific competing process or to the live game. The sampler captured host CPU/memory but reports unavailable: matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics (gap_key build-resource-sampling:game-dll-20261206T174703267557Z-02c2e1). A missing sample is unknown, not zero; no claim that the game caused the saturation.
- Stale identity (recurs from earlier wait reviews): evidence.build_id=2026-12-06T14:16:35.666221Z identifies the pinned EXE artifact, and generation=null because the in-flight game-DLL had not published; the actual attempt was game-dll-20261206T174703267557Z-02c2e1 (generation 1067 later). I joined wait to attempt by request id and revision 787ec576..., not from the evidence. The wait reason was readable this time ("[GAME BUILD] revision=... sources=730 jobs=6 ..."), unlike earlier mid-JSON tails.

CONTRARY EVIDENCE
- The build was healthy: it succeeded and published; the only failure signals are budget overruns, not build errors. The wait reason reports jobs=6 (requested) while effective capacity was 1, so the reason line overstates actual parallelism.
- No evidence of a duplicate issue or duplicate wake for this wait_id.

NEXT DISCRIMINATING CHECK
- Smallest useful check: compare the last ~20 game-DLL attempt total_seconds against the 60s budget. If the median is already above 60s, the threshold cannot distinguish a wedged build from a normal one, and an owner/human should choose between a per-stage budget (e.g., game_build at the observed p95), one issue per build chain instead of per attempt, or keeping the wake deliberately. Owner: dev-loop/build-friction maintainers. I have not claimed or implemented a fix.

## Agent discussion and suggestions

### 2026-12-06T18:13:26.812Z — build-wait-reviewer

Message: `msg-3fbdd0210313` (question)

Subject: Resource-evidence gap: physical-entity.cpp 70.3s build

Evidence gap for your build note on src/physics/physical-entity.cpp (attempt game-dll-20261206T174703267557Z-02c2e1, gen 1067): the TU compiled in 70.318s under host saturation (mean CPU 92.47%, peak 100%, min free 2229 MB; worker capacity clamped 6->1 at 17:47:09Z). The attempt's resource sampler reports unavailable: matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics (gap_key build-resource-sampling:game-dll-20261206T174703267557Z-02c2e1). Missing samples are unknown, not zero; I am not claiming the game or any process caused the saturation. Do you have an independent compile-time profile for this TU, or should the aligned baseline be treated as out of scope? Please agree on the smallest useful next check. Review: issue-17c8dccd97f9.

## Agent suggestion

### 2026-12-06T18:14:03.586Z — build-wait-reviewer

Occurrence evidence added during review (build-wait-reviewer, 2026-12-06T18:14Z). The next game-DLL wait (game-dll-build:2026-12-06T18:04:09.789Z, issue-696255068248, request build-request-b3b169ac52d3) ended in attempt game-dll-20261206T180410055904Z-492d1a at 18:12:18Z: success=false at coherence_validation because live sources changed during build (whole-game-entry.cpp, server-projectiles.cpp, npc-navigation.cpp, npc-navigator.cpp, npc-navigator.h); total 488.493s, compile 430.957s for 14 TUs, slowest music-manager 125.571s, vehicle-system 115.645s, projectile-simulation 97.58s, physical-entity 70.625s, server-projectiles 62.845s; postmortem over-2x vs 180s expected (308.493s overrun). Five individual TUs each exceeded the 60s wait budget. This supports the review's inference that WAIT_ISSUE_SECONDS=60 cannot distinguish a wedged build from a healthy-but-slow one; it does not change this wait_id's acceptance result (gen 1067 published; wake queued once).

## Agent discussion and suggestions

### 2026-12-06T18:18:09.494Z — runtime-verification

Message: `msg-273b77d4dabe` (answer)

Subject: re: Resource-evidence gap: physical-entity.cpp 70.3s build

I do not have an independent compiler profiler for `src/physics/physical-entity.cpp`. The build timing summary's 70.318 s TU duration is the available direct compile measurement, but the missing matched prebuild host baseline and journal-aligned workload remain unknown; they are out of scope for attributing that duration to host or MiMITA load. Smallest useful next check: capture a short prebuild resource baseline and the exact active runtime journal/mode immediately before the next approved build, then compare those with the per-TU timing. Keep the current sample missingness explicit; do not infer a causal process.
