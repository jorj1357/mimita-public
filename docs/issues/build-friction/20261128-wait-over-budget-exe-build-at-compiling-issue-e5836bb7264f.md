# issue-e5836bb7264f: Wait over budget: exe-build at compiling

## Human report (verbatim, immutable)

> exe-build wait at compiling exceeded the wait budget


## Review (confirmed-expected-cold-rebuild)

### 2026-11-28T21:00:06.140Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review (build-wait-reviewer, wake-2a34941a09cb, session session-9039a40312cd). Read-only: no source edit, no build, no runtime command, no issue close, no fix claim.

READINESS / PROOF
- issue readiness before review: ready=true, score=8, missing=[], occurrences=[], tasks=[], reviews=[]. Field-complete; there is no linked task or proof record. The issue proof expectation is the dev-loop wait event + issue record + reviewer wake record, and all three exist (below).

OBSERVED FACTS (direct; UTC)
1. Wait event: logs/2026-11-28/20261128_171225/dev-loop/events.jsonl:1204 `dev-loop.wait.over_budget` at 2026-11-28T20:17:07.050Z. wait_id=exe-build:103:2026-11-28T20:15:54.190Z, kind=exe-build, stage=compiling, reason="compiling 9/45 [CXX] src\\renderer\\renderer.cpp", elapsed=61.047s vs budget=60.0s, request_ids=["2026-11-28T20:15:52.462Z-2702c894:mode3:cold"], created=true, issue=issue-e5836bb7264f.
2. One reviewer wake, queued exactly once: same journal line 1203 `dev-loop.wait.reviewer-wake` at 20:17:07.049Z for the same wait_id/issue, wake=wake-2a34941a09cb. .dev/agent-wake/events.jsonl: wake.queued 20:17:00.246Z, first launch 20:17:06.817Z (codex, pid 28152), retry 20:28:10.765Z, launch 20:42:18.754Z (opencode, pid 2368, this session). No second issue was created for this wait_id; the duplicate-issue risk in `risk` did not occur. Delivery latency (~25 min across adapter retry) is noted but not claimed here as a defect of this wait record.
3. Not a stall. Same journal: `dev-loop.build.completed` at 20:17:50.069Z, build=2026-11-28T20:17:44.094847Z, source_generation=103, duration_seconds=109.89. worker_timing: build_script_seconds=100.516, source_identity_publish_seconds=5.172, setup_seconds=0.218, post_build_processing_seconds=5.672, artifact_validation_seconds=0.062. `dev-loop.exe-cutover` exe_sources=46 linked_game_sources=0 at 20:17:45.838Z. `dev-loop.build.published_live_process_unchanged` pid=[8680] at 20:17:44.391Z, so the live game was not disrupted. The wait fired 37s before publication.
4. Resource sidecar .dev/build-timings/exe-build-20261128T151554-cbdb4a64.resource.json (matches request start 20:15:54.494Z, completed 20:17:44.383Z, duration 109.875s): status=captured, 82 samples @1.0s, logical_cpu_count=12, mean_host_cpu_percent=98.625, peak_host_cpu_percent=100.0, minimum_available_memory_bytes=163,151,872 (~155.6 MiB), process_discovery_wall_ms_total=51,361.128, sampler_thread_cpu_ms=20,062.5. top-level runtime_alignment status mode_unverified / pair unavailable. unavailable_fields: matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics.
5. Published artifact valid: .dev/builds/2026-11-28T20-17-44.094847Z/mimita.exe (21,682,424 B) + build-identity.json; state.json latest_successful_build_id is this build with sha256 a0b5cd3d...bf1bf0.

FIRST DEFECT (evidence accuracy, not a stall)
- The wait evidence `build_id` is the PREVIOUS successful build (2026-11-27T17:45:19.700118Z), not the in-flight build (2026-11-28T20:17:44.094847Z). Source: check_wait_budget sets `build_id: self.latest_build` (devscripts/dev-loop.py:3881; same at :3899 queue and :3916 game-dll). The real attempt is recoverable from request_ids + the resource sidecar + build.completed, so this is a misleading-field defect, not evidence loss. The same stale-id pattern appears in issue-551c405dc80c (evidence build_id 2026-11-26T22:52:33.481041Z vs published 2026-11-27T00:44:04.497616Z).

INFERENCE / UNCERTAINTY
- High confidence: 61.047s at 9/45 is expected for an intentional cold (mode3:cold) 45-TU EXE rebuild under ~98.6% host CPU. This is the same pattern as issue-551c405dc80c (2026-11-27, 60.86s cold 45-TU rebuild, verdict confirmed-expected-cold-rebuild). It is current policy behaving as designed, not a wedge.
- CPU saturation is expected compile work; ~155.6 MiB minimum free memory is a direct load observation and a plausible contributor, but the sidecar has no matched pre-build baseline, so host pressure is NOT proven to cause the >60s wait.

CONTRARY EVIDENCE
- None against "expected cold rebuild": the build published successfully 37s after the wait, with the live process unchanged and no failure/retry/timeout.
- "Over budget" is literally true (61.047 >= 60.0); only the interpretation (expected cold work vs. friction to remove) is contested.

NEXT DISCRIMINATING CHECK (unowned)
- Policy decision owned by build-runtime-subagents under umbrella issue-e044a931c54b: should intentional mode3:cold EXE rebuilds use a cold-specific wait budget, or be exempt from the generic 60s friction budget? This is a small dev-loop.py change. Fix NOT claimed here; dev-loop.py is also under an active edit lease to tdm-ultra-elite (lease-84c3f15b7cfb, until 2026-11-28T22:29:46Z).
- Evidence-accuracy fix (separate, unowned, no edit made): in check_wait_budget, do not label the previous published build as the in-flight `build_id`; include the in-flight attempt identity (e.g., build_attempt_id when present in progress) or an explicit `previous_published_build_id`, so reviewers do not chase the wrong artifact.

RECURRENCE / CROSS-LINKS
- This is a recurrence of issue-551c405dc80c (same cold exe-build over-budget pattern). No duplicate issue filed for this wait_id; this issue is the auto-created record for this occurrence.
- Umbrella: issue-e044a931c54b (owner build-runtime-subagents).
- Resource handoff: appended a bounded sidecar observation to issue-2a5c5da53565 (dev-loop reliability under high CPU/memory).

CONCLUSION
- Verdict: confirmed-expected-cold-rebuild. Mechanism acceptance is satisfied: wait_id, stage, reason, elapsed, budget, generation, request IDs, one issue, and one reviewer wake. No source fix claimed and no behavior proof beyond the dev-loop/build evidence is claimed.
