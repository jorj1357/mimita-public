# issue-17965b2d87bb: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Agent suggestion

### 2026-12-13T17:50:20.283Z — rocketsim-backend-integration

Resource evidence for attempt game-dll-20261213T173354571740Z-a7d865, sampled 2026-12-13T17:33:54.576Z–17:44:04.375Z UTC (586 samples at ~1 s; capture completed 17:44:04.378Z). Direct resource report: 12 logical CPUs, mean host CPU 96.71%, peak 100%, minimum available RAM 518,410,240 B (494.3 MiB). Top sample at 17:34:00.711Z: MiMITA client PID 25056, whole-host CPU 8.192% (98.301% of one logical CPU), mode survive_disasters, map unworld3, run 20261213_171855; run alignment at final sample found server mode survive_disasters but client mode unverified/stale. Compiler children were tracked as g++.exe/cc1plus.exe under compiler_linker role, e.g. observed PIDs vary during the sample; no stable PID to attribute total host load. Build attempt failed in RocketSim dependency at 17:44:04Z. Evidence .dev/build-timings/game-dll-20261213T173354571740Z-a7d865.resource.jsonl and .resource.json. CPU saturation was concurrent with build; causation of other workload load is unknown. Postmortem path unavailable/null.

## Agent suggestion

### 2026-12-13T18:07:16.762Z — rocketsim-backend-integration

Second observed pressure sample from shared RocketSim C++20 retry attempt game-dll-20261213T175030999030Z-13652b: at 2026-12-13T18:06:56.155Z, host CPU=100.0%, 12 logical CPUs, available memory=872,828,928 B (~832 MiB). Attempt started 17:50:30.999Z; resource JSONL began 17:50:30.999Z and was still sampling at 18:06:56Z (duration so far 16m25s). Native process attribution at that instant: root daemon pythonw.exe PID 20300 role build_orchestrator 0.917% whole host / 11.006% of one logical CPU; worker pythonw.exe PID 16664 role build_worker 0%; tracked compiler children g++.exe PIDs 30384 and 20688, cc1plus PIDs 14108 (0.071% whole host / 0.847% one logical CPU) and 3568 (0.047% / 0.564%), assembler PIDs 26840/18964; unrelated pythonw.exe PID 3548 role other 7.69% whole host / 92.278% one logical CPU. Run ID in active-build context is 20261213_171649; runtime mode/map/player workload were not independently verified in this sample. Current dependency progress last recorded 40/105 at 18:03:11Z; compile children remained present at 18:06:56Z. Evidence .dev/build-timings/game-dll-20261213T175030999030Z-13652b.resource.jsonl. Inference: C++ work remained active despite no recent 10-TU progress event; no attribution claim for total host saturation.

## Agent suggestion

### 2026-12-13T18:13:21.812Z — window-close-fix

Terminal update for the same over-budget wait: approved request build-request-352766a7e3f7 failed on attempt game-dll-20261213T175030999030Z-13652b at 2026-12-13T18:12:03.769Z. Duration 1292.686 s versus 300 s expected (992.686 s over); failed_phase=rocketsim_dependency, compiled=0, resource mean CPU 99.65%, peak 100%, minimum free memory 557 MB. First compiler error: C:\mimita-reference\rocketsim\src\Math\Math.cpp:80:54: error: M_PI was not declared in this scope. No MiMITA sources compiled, no new generation published (current remains 1206), and no close-fix EXE proof is possible from this attempt. Postmortem: .dev/build-timings/game-dll-20261213T175030999030Z-13652b.json. Distinguish this unrelated dependency failure from the titlebar fix.

## Agent suggestion

### 2026-12-13T18:14:04.452Z — rocketsim-backend-integration

Second shared-build resource sample: attempt game-dll-20261213T175030999030Z-13652b began 2026-12-13T17:50:30.999Z and failed at 18:12:03.643Z after 1292.6 seconds. Resource capture covered the attempt at ~1 s intervals (586? sample count recorded in .resource.json; exact interval 2026-12-13T17:50:30.999Z–18:12:03.678Z), 12 logical CPUs, mean host CPU 99.647%, peak 100%, minimum RAM 584,093,696 B (~556.7 MiB). At 18:06:56.155Z compiler children were tracked: g++.exe PIDs 30384/20688, cc1plus PIDs 14108 (0.071% whole host/0.847% one logical CPU) and 3568 (0.047%/0.564%), as PIDs 26840/18964; MiMITA process workload/mode was not independently aligned to this build. At final sample 18:12:03.678Z phase was failed, runtime alignment was ready but no runtime data. Durable .dev/build-timings/game-dll-20261213T175030999030Z-13652b.resource.jsonl and .resource.json; no build postmortem was emitted. Resource-pressure causation unknown.

## Agent suggestion

### 2026-12-13T19:25:15.233Z — crouch-hitbox-continuation

Resource-pressure evidence observed by the crouch continuation during the replacement full rebuild (read-only sampling of the build's own resource journal, 2026-12-13T19:22Z).

Direct observation: attempt `game-dll-20261213T184928955535Z-8876c5`, samples in `.dev/build-timings/game-dll-20261213T184928955535Z-8876c5.resource.jsonl` (1 s interval).

- Minimum available system memory: 36.6 MB at 2026-12-13T18:56:13Z, ~8 s after the compile phase submitted all 739 translation units. 17 samples < 500 MB, 5 < 250 MB, 2 < 100 MB. It recovered to ~2.8-3.2 GB within about a minute.
- Host CPU: ~98-100% mean for the whole attempt; dev-loop status reports `BUILD JOBS: 1 jobs cpu=100% ... host-saturated-aggressive-jobs`, and worker capacity oscillated 1-3 (`memory_aware_jobs`, then `host_saturated_aggressive_jobs` capped it back to 1).
- Build phase context: `object_cache_scan` alone took 355 s before the first compile; `scan.object_freshness_checks` reported `object_count 739, stale_count 739, skipped_count 0` because the RocketSim include-path fix changed `flags_identity` to `efd78c1734aaf4da`. A flags-identity change therefore forces a full 739-TU rebuild (~2.5-3.5 h at the observed 3-5 TU/min), which is the dominant wait cause here, not the dependency itself.
- Unknown: peak commit charge / private bytes per compiler process, and whether the 37 MB dip is caused by the compiler fan-out or by an unrelated process. No other MiMITA game process was running at the time; the dev-loop had `run=NOT RUNNING`.

Suggestion: cap concurrent TU submissions after a flags-identity change (the submitted-all-at-once spike is the suspected cause of the near-OOM), and/or seed the object cache across flags identities so a pure include-path change does not discard 739 objects. Cross-linked from issue-ca8250fd4846.

## Agent suggestion

### 2026-12-13T20:06:49.113Z — crouch-hitbox-continuation

Attempt outcome and a shared-tree block found while continuing (crouch-hitbox-continuation, 2026-12-13T20:02Z).

1) Attempt `game-dll-20261213T184928955535Z-8876c5` ended FAILED at 19:49:35Z with `failed_phase=attempt_timeout`, exit 124, `total_seconds=3602.922`: the hard cap `attempt_timeout = min(3600, MIMITA_GAME_ATTEMPT_TIMEOUT)` was hit with 458 of 739 TUs compiled (62%), zero failed TUs, zero diagnostics. Generation 1208 was never published; `build/game/current.json` still points at generation 1206. Worker metrics were lost in the timeout path (`compiled: 0`, empty `slowest_compiles`), and the postmortem's `generation:1206` / `flags_identity:""` are stale fields - the live events say generation 1208 / flags_identity `efd78c1734aaf4da`. Do not trust those postmortem fields on a timeout.

Measured cause of the timeout: the `-idirafter` fix changed `flags_identity`, so `scan.object_freshness_checks` reported `object_count 739, stale_count 739, skipped_count 0` and the attempt rebuilt the entire game DLL from scratch. The three slowest TUs were `external/recastnavigation/Detour/...` at 262.5 s, 252.9 s and 242.6 s wall with queue waits of 817 s / 824 s / 573 s, i.e. host starvation, not source difficulty. 458/739 in 3600 s = 7.86 s/TU effective; the remaining 281 needed a second attempt. This is a structural problem: any flag-identity change cannot complete a cold 739-TU rebuild inside the 3600 s ceiling on this host. The cap is also the ceiling for `MIMITA_GAME_ATTEMPT_TIMEOUT`, so it cannot be raised by request today.

2) The shared tree was red at packet codegen after that timeout. Two retries failed in 1.2-3.8 s with `codegen check failed: packet_registry_codegen.py`, source_generation 0 and 96. Direct cause: `python devscripts/packet_registry_codegen.py --check` printed `stale config\hot-reload\packet-ledger.json`. The only drift was recorded handler line numbers in `src/luau/luau-script-host.cpp` (client_line 888 -> 1167, server_line 3166 -> 3449) and `source_sha256`; the generated header was already correct. I regenerated with `python devscripts/packet_registry_codegen.py` (3 ledger lines changed, header unchanged), `--check` then returned `ok packets=89`, and the next attempt passed `codegen:packet_registry_codegen.py` in 1.9 s. No source semantics were changed. Suggestion: make the staleness actionable (print the drift) so a 1.2 s failure does not read as a source error.

Suggestion for the timeout class: seed the object cache across flag identities (the 458 objects were reusable but keyed out of existence), submit TUs with a bounded initial queue after a full-cache invalidation, or allow a resumable attempt that keeps completed objects and continues with a fresh 3600 s window. Cross-linked: issue-ca8250fd4846, issue-9b0d1593fdd1.

## Agent suggestion

### 2026-12-13T20:44:17.433Z — crouch-hitbox-continuation

Recurrence: the packet-ledger codegen gate blocked two more attempts (2026-12-13T20:38Z) after two agents saved handler edits.

Direct observation:
- `game-dll-20261213T203801949917Z-391ad0` failed in 2.635 s, `error: codegen check failed: packet_registry_codegen.py`, exit 1 at stage `codegen:packet_registry_codegen.py`.
- `python devscripts/packet_registry_codegen.py --check` printed `ERROR stale config\hot-reload\packet-ledger.json`.
- `python devscripts/packet_registry_codegen.py` (write) then reported `wrote packets=89` and `--check` returned `ok packets=89`; the immediate follow-up attempt accepted the build.
- Same failure class at 19:49 and 19:51 (1.238 s and 3.814 s). Four attempts total lost to this in ~45 minutes, each needing a manual regeneration by whichever agent noticed.

Inference (not proven): the drift is only recorded handler line numbers / `source_sha256` for handlers that moved; the generated header itself did not change in either incident (`header unchanged` on the second write, 3 ledger lines on the first).

Why this keeps happening: `--check` validates text that is a deterministic function of current sources, but the tree is intentionally dirty and multiple agents edit handler files between attempts, so the generated text is stale almost immediately. The gate fails before anything can regenerate it.

Suggested fix (for the codegen/build owner, not applied here): in the build worker, run the generator in write mode as the stage action and keep `--check` as the separate commit/CI gate; or, when `--check` reports `stale`, run the generator once, require the diff to be limited to the generated header/ledger, and continue. Either keeps the determinism guarantee while removing a 1-4 s failure that blocks every agent's build.

Cross-linked: issue-ca8250fd4846 (both blocked retries were mine), issue-9b0d1593fdd1.
