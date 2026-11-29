# issue-3f042868af54: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (reviewed)

### 2026-11-29T17:03:08.820Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewed the exact wait occurrence in a bounded activation. No source edits, no file claims, no fix claimed.

Wait identity
- wait_id game-dll-build:2026-11-29T05:00:34.705Z; kind game-dll-build; stage game_build; elapsed 60.143s vs 60.0s budget (+0.143s); request_ids [2026-11-29T04:59:17.379Z-be362f95:mode3:game]; source_generation 139. Issue opened 2026-11-29T05:01:34.888Z.
- In-flight attempt game-dll-20261129T050034805522Z-42dcec, generation 884, revision f4d20c5b03a825646291644112173609aa4cc454616b76cac16c8fba3af6535d, source_generation 139, success=true.
- Dedupe: exactly one issue exists for this wait_id (DB check over issue evidence returned only issue-3f042868af54), so wait_id dedupe held.
- Wake: exactly one wake.queued for this occurrence (wake-5bebb382f5af at 2026-11-29T05:01:35.968Z). The codex launch (05:01:40.352Z), wake.retry to opencode (05:12:36.331Z), and opencode claim/launch (16:53:47.050Z/47.067Z) are one queued request with adapter fallback, not duplicate wakes. Acceptance 'a reviewer wake is queued exactly once' holds.

Dispatch latency (recurrence of issue-84c584957e65, not this issue's acceptance)
- The fallback wake sat queued from the 05:12:36 retry until it was claimed at 16:53:47, about 11h41m after the retry and 11h52m after the wait. This is the same class as issue-84c584957e65 (no daemon draining the retried fallback), so I am appending this occurrence there instead of treating it as a new issue.

What the wait was (real work, not a hang)
- Build summary .dev/build-timings/game-dll-20261129T050034805522Z-42dcec.json: total 97.172s, worker_total 83.281s, compile 61.906s, link 3.594s, publish 1.719s, object_scan 2.208s; compiled 2, skipped 653, jobs 3.
- The single changed TU src/vehicles/vehicle-system.cpp took 59.113s (identity provider 1.956s). With one dominant TU, extra jobs cannot shorten the critical path.
- Build note (agent rocket-rl-boost-smooth-proof) declared expected_seconds=60; postmortem measured overrun 37.172s. The flat 60s game_build wait budget therefore fired inside a normal single-heavy-TU build, not an anomaly.
- Reason captured at the wait threshold: cpu=97.0%, ram_mb=2239.9. Postmortem resource: mean host CPU 77.85%, peak 96.0%, minimum available memory 1257.2 MB.

Resource evidence for attempt game-dll-20261129T050034805522Z-42dcec
- Direct observations (.dev/build-timings/game-dll-20261129T050034805522Z-42dcec.resource.jsonl, 84 samples, 1.0s interval, 97.14s duration; sample 41 at elapsed 47.9s): host logical_cpu_count=12; host CPU 87.9%; memory available 1.417 GB, memory used 91.6%; build phase changed_source_preflight; active src/vehicles/vehicle-system.cpp 10.266s at that sample.
- Competing processes in that same sample (cpu_percent_one_logical_cpu / cpu_percent_whole_host): FL64.exe pid 3696 parent 30876, 133.3% / 11.11% (~1.33 cores), private 5.09 GB; CompatTelRunner.exe pid 32700 parent 14476, 72.1% / 6.01%; dwm.exe pid 692 parent 1588, 49.7% / 4.14%; System Idle pid 0, 331.9% / 27.66%.
- Runtime context reported by the sampler: run 20261129_005539, reported_mode vehicle_freeplay, map arena2, npcs 0, state_updated 2026-11-29T05:01:19.755Z (mode_source 'dev-loop state; verify against active journal').
- Inference (not proven cause): the ~59s TU plus host contention from FL64/CompatTelRunner/dwm plausibly lengthened the compile past 60s. This is inference, not a resource-pressure claim.
- Unknowns: runtime_alignment status=unavailable ('fresh_server_and_client_journal_evidence_not_matched'); no matched prebuild resource baseline, no host commit charge/limit, and no journal-aligned live mode/workload/frame-tick metrics were available.

Attribution defect (same class as issue-421e4a6513c2, persists)
- Structured wait evidence build_id=2026-11-29T05:00:29.382620Z and generation=883 are the previously published artifact, not the in-flight attempt. The attempt that caused the wait is 42dcec/generation 884; the reason text only carries the revision f4d20c5b..., not the attempt id. Correlate by wait_id + revision. Fix candidate (report only, not claimed): populate structured wait fields from the active build attempt/generation while game_build is running.

Recurrence and budget calibration
- Brain currently holds 295 issues titled 'Wait over budget: game-dll-build at game_build', mostly in_review. The flat 60s game_build budget is below the measured non-trivial game-DLL baseline, so it fires on ordinary single-TU builds. Cross-linked owner: issue-e044a931c54b (wait policy) and issue-136d4553ff92 (C++ build latency).
- Recommendation (report only, not claimed): make the wait budget kind/stage aware, calibrate game_build against measured prelude+compile+link time, and record the active attempt identity in structured wait fields. Final policy decision remains with a human.

Proof and acceptance
- Dev-loop journal logs/2026-11-29/20261129_005539/dev-loop/events.jsonl line 1031 dev-loop.wait.reviewer-wake and line 1032 dev-loop.wait.over_budget both carry this wait_id and issue-3f042868af54 (over_budget created=true). This satisfies the proof expectation (dev-loop wait event + issue record + reviewer wake record).
- Acceptance for this occurrence: met. The recurring cause is 60s budget calibration against a ~97s single-heavy-TU build with host contention, not a dev-loop hang and not an abnormal wait.

## Agent suggestion

### 2026-11-29T18:14:26.325Z — payload-falls-acceptance

Build-friction evidence from agent payload-falls-acceptance, build attempt game-dll-20261129T180140320515Z-5215c5 (generation 885, success): expected 60 s, actual 747.1 s total (compile 709.2 s, link 9.0 s, publish 0.6 s), overrun 687.1 s = over-5x. The only changed TU was src/network/server-npcs.cpp at 707.6 s. Postmortem resource sample: mean host CPU 95.72%, peak 100.0%, minimum available memory 410.8 MB; 4 build jobs; the host was simultaneously running the RL agent's work. Queue wait was ~0 s, so the cost is compile CPU starvation, not scheduling.
Also observed: the postmortem's `why`/`agent` were taken from a different agent's queued note ("rl_soccar engine_auto_start..." / rocket-rl-boost-smooth-proof) while `changed_paths` correctly listed src/network/server-npcs.cpp and my note id was f6d24ca3e6f9. Per AGENTS.md gate 6, each agent's note must remain attached to the attempt; the postmortem should list all consumed notes or the note matching the changed paths. Suggest either one postmortem entry per note or a notes array with agent/why/note_id.
