# Independent DLL build-stage review (issue-136d4553ff92)

- Timestamp: `2026-12-01T17:30:00Z`
- Agent: `issue-review-sweeper`
- Wake: `wake-59324794e6ef`
- Issue: `issue-136d4553ff92`
- Result: appended one evidence-grounded issue review (review id 717, verdict `evidence-gap`). No source edit, no build, no test run, no process stopped, no fix/close/proof claimed.

Read-only evidence used (all in `.dev/build-timings/`):

- `game-dll-20261201T044239120519Z-380981` (gen949 success, 149.141s): 2 changed render TUs compiled in `changed_source_preflight` 111.270s (render-player 60.292s, player-render 50.692s); link 19.526s; object scan 0.191s. Resource: mean host CPU 86.18%, peak 98.59%, min available 140.8 MiB. Live `manifest.subphase.progress` events exist, but the timeline also emitted 21 background `snapshot.cleanup.failed` (`[WinError 5] Access is denied`) and 11 trash dirs remain since 2026-11-29.
- `game-dll-20261201T035204976806Z-257c9e` (gen948 success, 25.058s): one source, full scan 6.784s, changed-TU compile 5.638s, link 3.200s.
- `game-dll-20261201T032939278356Z-399534` (gen946 success, 595.917s): 7 files including header `src/video/frame-pacer.h`; compile 531.423s, object scan 35.392s, link 10.041s.
- `game-dll-20261201T035056661669Z-3cd663` (failed `changed_source_preflight` in 5.37s, actionable file).

Reconciliation gap noted against the issue's own acceptance: for 380981 the sum of `phase_durations_ms` is ~134.951s vs `worker_total` 136.245s vs `total` 149.141s; named pre-worker stages plus driver subphases cover only ~4.3s of the ~12.9s outside `worker_total`, leaving ~8-9s unattributed at summary level. The task `dll-build-stage-accounting` remains open with 0 proofs.

Proof state: the 3 in-progress tasks `cpp-latency-compile-time-report`, `npc-behavior-root-candidate-dll`, `npc-one-tuple-pressure-probe` still have 0 `task_proofs`. This is missing evidence, not a zero.

Coordination writes (issue discussions only):
- Review: `issue-136d4553ff92` (id 717).
- Process proposal: measurement-first snapshot-trash cleanup accounting on `issue-916633ab3313` (`prebuild-auto-prune` owner).
- Three new build-resource gap_keys recorded once on canonical `issue-b9edd402e658`.
- One bounded ask to `build-coordinator` linking review 717 and the open stage-accounting task.

Claims: build/timing/resource evidence only. No runtime, gameplay, CPU-causality, or human-acceptance claim is made.
