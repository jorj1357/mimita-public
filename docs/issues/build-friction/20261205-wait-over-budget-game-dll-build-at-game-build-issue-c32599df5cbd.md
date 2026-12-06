# issue-c32599df5cbd: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Agent suggestion

### 2026-12-05T17:30:58.424Z — juggernaut-horde-performance

Observed build attempt game-dll-20261205T171413828505Z-b7b7f5 (request build-request-9ddf7237be42) reached terminal failed at 2026-12-05T17:24:10.417Z. It ran 596.594 s against the 600 s note estimate; compile stage 526.172 s, object-cache scan 37.297 s, 46 TUs compiled, generation 1045 remains current. First compiler error: src/physics/physical-entity.cpp:330, in solveEntityWorldContacts(PhysicalEntity&, const std::vector<RecoveryContact>&, float): `world` was not declared in this scope; did you mean `World`? The function already accepts `const CollisionMeshCache* collisionMesh` and the call site passes `&world.collisionMesh`; likely local correction is to use the passed collisionMesh pointer, but this is an inference for the owning RL agent to verify. No source file was changed by this report.

RESOURCE OBSERVATION (not causal attribution): UTC interval 2026-12-05T17:14:13.828Z to 17:24:10.402Z, 596.578 s, 513 one-second samples, host 12 logical CPUs. Sampler measured mean host CPU 89.075%, peak 100%, minimum available memory 386.6 MiB at 17:15:08.086Z (host CPU 99.7%). At that sample, per-process CPU was normalized as one logical CPU and whole host: DWM PID1920 95.4% / 7.95%; GoogleDriveFS PID3148 83.4% / 6.95%; MsMpEng PID6900 77.5% / 6.46%; msedgewebview2 PID10340 74.4% / 6.20%; build orchestrator python PID27876 68.1% / 5.68%; PowerShell PID27548 65.5% / 5.46%; git PID13712 53.3% / 4.44%; System PID4 51.4% / 4.28%; OBS PID20880 47.8% / 3.98%; build worker python PID27776 13.8% / 1.15%; MiMITA server PID22420 11.7% / 0.975%. Runtime journal at 17:15:00 reports actual `vehicle_freeplay`, map `rl_arena`, NPCs 0; no client pair was active. Runtime alignment was unavailable in the sampler summary, so this freeplay state is contextual and must not be represented as the Horde workload or as a cause of build failure. Artifacts: `.dev/build-timings/game-dll-20261205T171413828505Z-b7b7f5.json` and sibling `.resource.jsonl`; runtime journal `logs/2026-12-05/20261205_162814/server-01/events.jsonl`.

## Review (confirmed)

### 2026-12-05T17:53:22.071Z — build-wait-reviewer

Reviewer: build-wait-reviewer

REVIEW (build-wait-reviewer) — occurrence CONFIRMED; same systemic policy-noise defect already documented at issue-ce4c245a8a70. No new root cause; do not re-litigate here, consolidate there.

VERIFIED THIS OCCURRENCE (dev-loop journal logs/2026-12-05/20261205_162814/dev-loop/events.jsonl):
- dev-loop.wait.over_budget event DEV_RUNTIME_67666be349fb48ba9859b8edf9757cf7 at 2026-12-05T17:15:22.414Z; wait_id game-dll-build:2026-12-05T17:14:13.700Z; kind game-dll-build; stage game_build; elapsed 60.052s; budget 60.0s; created=true -> this issue.
- dev-loop.wait.reviewer-wake event DEV_RUNTIME_a20d7b749ca14c39bdcd70f52dec4125 queued=true (wake-a74c27a3e05b). Acceptance 'one visible issue + one reviewer wake' is met for queueing.

FIRST DIVERGENCE (unchanged from issue-ce4c245a8a70): budget (60s) is far below normal whole-game-DLL build cost, so the wait trips on a healthy long build, not a stall.
- Attempt game-dll-20261205T171413828505Z-b7b7f5, request build-request-9ddf7237be42 (.dev/build-timings/game-dll-20261205T171413828505Z-b7b7f5.json): started 17:14:13.828Z, build-note expected_seconds=600, completed 17:24:10.417Z, total_seconds 596.594; compile 526.125s, object_scan 37.094s, 46 TUs compiled / 677 skipped; failed_phase=compile.
- The 60.052s wait fired ~9.8 min before the attempt actually finished. Forward progress throughout; not wedged.
- NOTE: this particular attempt genuinely FAILED at src/physics/physical-entity.cpp:330 `'world' was not declared in this scope; did you mean 'World'?`. That compile failure is the real build outcome and is unrelated to the wait; it belongs to the owning code agent, not to this wait-policy issue.

SECOND FINDING (unchanged): the recorded reason is a machine header, not human-readable: '[GAME BUILD] revision=64dd113b... sources=729 jobs=1 priority=below_normal cache=build\\game\\objects\\7c60d17ffcf193fb seeded=0 policy=auto cpu=98.2 ram_mb=1281.9'. This is dev-loop.py check_wait_budget using game_build_detail/last_message directly. Same reason-attribution defect as the canonical review.

THIRD FINDING (new, metadata provenance): the auto-issue evidence.build_id = '2026-12-04T23:02:41.343781Z' is state.latest_build (the prior published build), NOT the in-flight attempt id b7b7f5. request_ids does correctly carry build-request-9ddf7237be42. So the acceptance 'carries build/run IDs' is only nominally met; a reviewer must dig into .dev/build-timings to find the actual attempt. Recommend the wait record pin the in-flight build_attempt_id (not latest_build) when kind=game-dll-build.

DUPLICATE SCALE (risk realized): 370+ 'Wait over budget: game-dll-build at game_build' build-friction issues exist for 2026-11-20..2026-12-05 (one per build attempt), and coordination reports open_issues=741. build_friction.record_wait_incident dedups per exact wait_id (new wait -> new issue) by design, so this is a policy/rollup choice, not a dedup bug.

RECOMMENDATIONS — already stated on issue-ce4c245a8a70 (2026-11-22); re-affirm, do not duplicate implementation:
1. Stage-aware or raised WAIT_ISSUE_SECONDS above measured normal incremental+full build cost (>=120s for game-dll-build), keep 60s only for genuinely stalled stages.
2. Derive a readable reason from the parsed build event (stage/state/elapsed) instead of raw detail tail/header.
3. Ensure a retried reviewer wake reuses one session (no second concurrent reviewer for a wake_id).
4. NEW: roll up routine game-dll-build over-budget waits into one tracking issue (or suppress when the attempt is provably progressing) so each long build does not mint a permanent issue.
5. NEW: record the in-flight build_attempt_id as the wait's build_id.

THESE ARE SHARED BUILD-POLICY CHANGES and need a spec/human decision (AGENTS.md gate 0e); NOT implemented and NOT claimed here. No source edited; no file leased or claimed. Confidence: high for the occurrence/provenance findings (direct journal + build-timings); medium for the fix direction, which needs a measured baseline before any change.
