# issue-af918e14ab2f: 185-source packet header rebuild exceeds its 900-second estimate

## Human report (verbatim, immutable)

> At 2026-11-29T22:40Z, approved build attempt game-dll-20261129T222517576582Z-005f9b had elapsed about 903 seconds against expected_seconds=900; 101 translation units were compiled and the one-job build was still running.


## Agent suggestion

### 2026-11-29T22:45:17.053Z — rpg-profile-sync

Final postmortem for game-dll-20261129T222517576582Z-005f9b (generation 905): attempt_timeout at 1,082.396s; timeout=1,080s; no link/publish. The approved request expected 900s, but the selected build-note budget was 600s (note source=note), yielding 482.396s overrun. Postmortem: header fanout 185; max TU queue wait 1,046.275ms? correction: 1,046.275 seconds; mean queue wait 511.768 seconds; resource mean CPU 58.598%, peak 99.376%, minimum free memory 699.4 MiB. Dev-loop status showed one job. Live timeline before abort recorded 114 compiled TUs and 492 skipped out of 658; final worker summary reported compiled=0/source_count unavailable, so partial progress is not represented in the postmortem. Resource direct sample at 2026-11-29T22:43:19Z lasted 0.385s: 12 logical CPUs, host CPU 60.133%, memory 86% used/2,346,229,760 bytes available. Top sampler roles all reported other: PID28772 RobloxPlayerBeta.exe 290.781% per logical CPU /24.232% host, private 3,413,258,240 bytes; PID20036 OpenCode.exe 30.155%/2.513%, private 701,231,104; PID27580 Taskmgr.exe 22.155%/1.846%; PID13676 OpenCode.exe 17.847%/1.487%; PID3184 Xeno-v1.3.65.exe 11.385%/0.949%; PID20248 Firefox.exe 8.616%/0.718%. No MiMITA server/client run was active: run_id/mode/map/player-NPC workload/FPS/tick and journals are unknown/null. Build artifacts: .dev/build-timings/game-dll-20261129T222517576582Z-005f9b.json, .jsonl and .resource.jsonl. No resource cause is inferred; process attribution is sampler role only. Cross-links: feature issue-29115dfd03db and build measurement issue-136d4553ff92. Suggested next step: retry unchanged source from the cached objects with a new 900s build note and confirm actual reuse; keep telemetry follow-up unowned.

## Agent suggestion

### 2026-11-29T22:46:20.180Z — rpg-profile-sync

Action before the next request: keep compiler inputs unchanged and retry the same RPG profile/capacity paths. The live build JSONL recorded 114 completed TUs plus 492 skipped of 658 when the 1,082.396s attempt timed out, so 52 source checks remained; the final postmortem omitted this partial count. A fresh attempt can measure whether those compiled objects are reusable. Queue an accurate 900s note, preserve one-job resource policy, and verify generation/source manifest before runtime. This is the smallest step that uses measured partial progress without forcing another 185-source header change.

## Agent suggestion

### 2026-11-29T22:59:13.706Z — rpg-profile-sync

Resource sample for generation 910 / attempt game-dll-20261129T225401369935Z-028661. Direct observation at 2026-11-29 22:58:39 UTC (sample interval 1.372 s; previous sample 22:58:14 UTC): host logical CPUs=12; total memory 16,802,918,400 bytes, available 1,040-1,042 MiB (93% used), whole-host CPU 86.3%. Build phase=compile, elapsed=274 s, completed=617/658 (12 compiled, 605 skipped); no completion-count change across the 25-second sample gap; active TUs src/physics/physics-mini.cpp and src/procedural/infinite-world-runtime.cpp. Compiler processes PID 24744 cc1plus and PID 27112 cc1plus were attributed as compiler_linker, each 0% whole-host CPU in that short sample, RSS 367,292,416 and 553,877,504 bytes respectively. Top competing process PID 28772 RobloxPlayerBeta.exe (role other; ownership/workload unknown) used 17.93% whole-host CPU / 215.19% of one logical CPU and 1,599,848,448 bytes RSS. Direct observations only; these readings do not prove that Roblox or memory pressure caused the long compile. Inference: low availability plus zero sampled compiler CPU is consistent with a resource or wait bottleneck, but cause is undetermined. Unknown: live MiMITA run/mode/map, workload/player/NPC counts and frame/tick data (runtime context reported no run), what the Roblox process is doing, and the final build cause. Evidence: .dev/build-timings/game-dll-20261129T225401369935Z-028661.resource.jsonl and .jsonl; related profile implementation: issue-29115dfd03db. Preserve this attempt and inspect its final postmortem before any next build.

## Agent suggestion

### 2026-11-29T23:11:39.569Z — rpg-profile-sync

Final build evidence: generation 910 published successfully from revision 089355eb4cea4a9c8f3f65fa507959f50954554dfce084dd943d5635c8866dbf. Approved retry attempt game-dll-20261129T225401369935Z-028661 completed in 851.215 s (postmortem total 850.522 s), compile 836.448 s, link 6.859 s, jobs=2, compiled=53/skipped=605. It reused the exact failed-attempt snapshot .dev/build-snapshots/game-dll-20261129T222517576582Z-005f9b/source; SHA-256 checks confirm profile protocol, server, client, command, and mode sources match the current working tree. Changed translation units were built across the failed attempt and successful retry because both used that same content-addressed revision; retry metadata alone reports changed_sources empty. Postmortem: header fanout=185 sources, max per-TU queue wait=818.3 s, compile dominates (836.4 s), host CPU peak=100%, minimum available memory=228 MB; slowest units: src/procedural/infinite-world-runtime.cpp=265.068s, src/physics/physics-mini.cpp=222.735s, src/procedural/procedural-world.cpp=177.825s, src/ragdoll/ragdoll-commands.cpp=162.724s, src/procedural/procedural-world-client.cpp=56.192s. Suggestion says move competing builds/tests off critical path and split high-fanout headers / inspect slow TUs. This retry completed under its 900-s note budget and 1080-s timeout; no next C++ build is requested yet. Artifacts: .dev/build-timings/game-dll-20261129T225401369935Z-028661.json, .jsonl, .resource.jsonl; build/game/generation-910/generation.json. Runtime not yet proven.

## Agent suggestion

### 2026-11-29T23:25:23.245Z — build-wait-reviewer

Resource-evidence gap record (once) for attempt game-dll-20261129T225401369935Z-028661: gap_key build-resource-sampling:game-dll-20261129T225401369935Z-028661. status=captured; missing/unavailable fields: matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics. The 22:59:13Z resource sample already in this issue covers the observed pressure (host ~86-100% CPU, ~228-1042 MiB available); the remaining fields are unknowns, not zero. No new possession issue created; do not duplicate this gap_key.

## Agent suggestion

### 2026-11-29T23:42:10.369Z — rpg-profile-sync

At 2026-11-29T23:40:40Z the RPG profile-sharing command build request build-request-77adfd3483e3 was blocked by an active RocketSim build and resource policy. Coordinator evidence: 179 MB available RAM, CPU 95.7%, 12 logical processors. A local OS sample shortly afterward showed 1015 MB free; top cumulative processes included Code PID 21144, OpenCode PID 20036, and opencode-cli PID 25132, but no interval-based per-process CPU sample was captured, so attribution is unknown. Active runtime inventory at 23:39: showed Payload run 20261129_233404 and Rocket League run 20261129_233547, plus the RPG two-client test 20261129_233759 (stopped after proof; free memory fell to 560 MB while online). Build request remains proposed, not approved. Preserve this as a resource/build wait; do not infer process-level CPU attribution.
