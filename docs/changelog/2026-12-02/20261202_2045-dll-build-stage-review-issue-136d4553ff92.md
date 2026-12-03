# Independent DLL build-stage review (issue-136d4553ff92)

- Timestamp: `2026-12-03T01:45:00Z` (2026-12-02 20:45 America/New_York)
- Agent: `issue-review-sweeper`
- Wake: `wake-16701f0aa6df`
- Issue: `issue-136d4553ff92`
- Result: appended one evidence-grounded issue review (verdict `evidence-gap`). No source edit, no build, no test run, no process stopped, no fix/close/proof claimed.

Read-only evidence used (all in `.dev/build-timings/`):

- `game-dll-20261202T154041365737Z-1a6ed6` (gen976 success, 25.158s): 2 changed sources (`server-npcs.cpp`, `npc-nav-graph.cpp`); changed-TU preflight 16.883s, link 1.861s, object scan 0.026s. Resource: mean host CPU 57.472%, peak 89.54%, min available ~2.58 GiB.
- `game-dll-20261202T153307186632Z-26bf95` (gen975 success, 55.363s): 3 changed sources; preflight 38.134s, link 6.423s. Resource: mean CPU 83.413%, min available ~659.5 MiB.
- `game-dll-20261202T145833771222Z-4b032c` (gen974 success, 775.542s): 4 changed paths incl header `src/npc/npc-nav-graph.h`; compile 577.461s (three nav/server TUs at 276-292s), link 110.039s, publish 50.169s. Resource: 727 samples, mean host CPU 99.332%, min available ~16.0 MiB; a mid-sample shows pagefile 34.59/36.86 GB (~93.8%) with `RobloxPlayerBeta` (20.9% host) and `FL64.exe` (9.96% host) as top host consumers. This attempt was already independently reviewed under `issue-5cf4bb471896`; not duplicated.

Observability result: success-path stage accounting now reconciles. `phase.completed + manifest.subphase.completed + driver.subphase.completed` equals `build.completed.elapsed_ms` within -14 ms (gen976), +13 ms (gen975), and +3.58 s / 0.46% (gen974). Each jsonl carries 37 `manifest.subphase.progress` plus phase/subphase start/complete rows, so the old start/end-only gap is materially improved. The prior review (id 717) measured ~8-9 s unattributed on gen949; that specific gap is resolved for successful attempts. Failed/timeout-path preservation is still unverified.

Recurring defect (not fixed here): 137/133/135 background `snapshot.cleanup.failed` (`[WinError 5] Access is denied`) in the three timelines; `.dev/build-snapshot-trash` now holds 72 dirs / ~71.6 MB (oldest 2026-11-28). Already tracked as a measurement-first proposal on `issue-916633ab3313`; no blind delete/retry proposed.

Proof state: the 3 in-progress tasks `cpp-latency-compile-time-report`, `npc-behavior-root-candidate-dll`, `npc-one-tuple-pressure-probe` still have 0 `task_proofs`. This is missing evidence, not a zero.

Process proposal: measurement-only admission-pressure evidence persisted in the attempt summary (host CPU, available RAM, commit/pagefile, top processes, and the resource-gate decision), with a 3-build experiment and a 10-attempt acceptance target, appended to canonical `issue-b9edd402e658`. The three new gap keys from gen974/975/976 were recorded there once; no host-pressure causality is claimed.

Coordination writes (issue discussions only):
- Review: `issue-136d4553ff92`.
- Build-resource gap report + one process proposal: `issue-b9edd402e658`.
- No duplicate issue created; no message sent because `issue-b9edd402e658` has no assigned owner.

Claims: build/timing/resource evidence only. No runtime, gameplay, CPU-causality, or human-acceptance claim is made.
