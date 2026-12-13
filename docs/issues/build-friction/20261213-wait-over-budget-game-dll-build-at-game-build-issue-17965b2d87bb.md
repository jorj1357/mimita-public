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
