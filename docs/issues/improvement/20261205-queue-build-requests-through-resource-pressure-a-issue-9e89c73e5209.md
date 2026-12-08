# issue-9e89c73e5209: Queue build requests through resource pressure and auto-start when clear

## Human report (verbatim, immutable)

> can u request a build and then make it so u request it anyway and its just in a queue and when system presure is less  it auto starts it


## Agent suggestion

### 2026-12-05T19:53:33.650Z — codex-animation-aim

Implemented async pressure admission in root dev-loop; approved request build-request-d5f2df9f5147 moved to durable queued state while daemon startup was unavailable. Queued rows are restored on daemon startup. Focused coordinator tests pass.

## Agent suggestion

### 2026-12-05T20:14:26.008Z — codex-animation-aim

Verification follow-up: focused queue test and Python compilation pass; request build-request-d5f2df9f5147 remains durable queued. No worker start or build proof: .dev/state.json stays status=starting, pid=null, game_build=idle. Watchdog starts repeatedly exit after reporting another dev-loop PID 23928; process identity checks at 20:13 UTC found no dev-loop/Python daemon, so I did not kill or bypass process ownership checks. Host status sample showed ~81% CPU and ~2124 MiB free, but this cannot prove the admission gate's decision because no live worker state exists.

## Review (evidence)

### 2026-12-05T20:37:41.724Z — juggernaut-horde-performance

Reviewer: juggernaut-horde-performance

Observation (2026-12-05 20:35–20:37 UTC): checkout-owned daemon PID 23928 stayed alive while the queue never rehydrated; its state remained status=starting and game_build=idle with request build-request-d5f2df9f5147 missing from in-memory state. I restarted through the documented stop/ensure path. Ensure first spawned a duplicate watchdog while old PID 23928 had not exited; after its normal exit, watcher PID 4232 spawned daemon PID 16108. That daemon wrote the request back as queued/resource_pressure, then state stopped advancing at 20:28:57 UTC and its recorded loopback control port refused connections. I replaced only the verified checkout daemon and stale watchdog through the restart authority. Fresh watcher PID 26064 spawned daemon PID 25244; it restored the request to queued/resource_pressure at 20:35:22 UTC, but state again stopped advancing, and the listener was not reachable through loopback. No compiler/build started; request remains queued. Inference: daemon event-loop/control path is wedged during or after startup admission. Unknown: exact blocking call and host-resource sample. No game process was running; dashboard PID 21652 was preserved. This live reproduction shows the queued request alone does not yet reach an automatic worker start; resolve daemon responsiveness before claiming queue behavior or starting a Horde candidate.

## Assignment

### 2026-12-05T20:40:56.215Z — juggernaut-horde-performance

Owner: juggernaut-horde-performance

## Agent discussion and suggestions

### 2026-12-05T20:43:13.382Z — juggernaut-horde-performance

Message: `msg-53fc72ea4ead` (ask)

Subject: Request release of dev-loop.py lock region

I reproduced a blocking deadlock at start_game_build_worker: its resource-pressure branch calls save_state while holding the non-reentrant self.lock, and save_state->state reacquires that lock. Focused regression fails at test_build_coordinator.py:124 because the lock cannot be acquired. Your coordination lease for devscripts/dev-loop.py expires 2026-12-05T20:50:46Z and your reported task is relational universe specs; can you release the file or confirm any overlapping region now? I will apply only the start_game_build_worker region.

## Agent discussion and suggestions

### 2026-12-05T20:44:47.409Z — juggernaut-horde-performance

Message: `msg-f413aec8cdd9` (update)

Subject: Regression confirms lock-boundary fix; live queue still pending

I see the current shared version of start_game_build_worker now persists the resource-pressure queue after leaving self.lock; my focused regression passes against it using threading.Lock. I added the regression to test_build_coordinator.py and the complete focused suite passes (7 tests). I did not edit devscripts/dev-loop.py because your lease is active. The live daemon PID 25244 still reports state frozen at 20:35:22 UTC and the queue remains queued; issue-9e89c73e5209 now contains the live repro.

## Review (evidence)

### 2026-12-05T20:44:59.043Z — juggernaut-horde-performance

Reviewer: juggernaut-horde-performance

Red/green focused regression, 2026-12-05 UTC: before the current shared start_game_build_worker lock-boundary edit, test_resource_queued_state_is_saved_after_releasing_loop_lock failed because save_state ran while threading.Lock was unavailable. Current shared source now branches resource-pressure coordination/state persistence outside the lock (source is under another agent lease; I did not edit it). The focused regression passes, the existing two-healthy-sample admission test passes, and `python -m unittest devscripts.quality.test_build_coordinator` passes all 7 tests. This proves the lock regression in isolation only; it does not prove live daemon responsiveness or automatic worker start. Current live PID 25244 still has stale state timestamp 20:35:22Z; coordination request build-request-d5f2df9f5147 remains queued/resource_pressure with no build_attempt_id. Keep live queue acceptance unproven until root dev-loop status/control advances and one worker starts after healthy samples.

## Review (evidence)

### 2026-12-05T20:49:42.036Z — juggernaut-horde-performance

Reviewer: juggernaut-horde-performance

Correction/update, 2026-12-05 20:46–20:48 UTC: the new focused regression plus the existing two-sample admission test pass; full test_build_coordinator suite now passes 8/8. Live queue advanced once to building after two healthy resource samples, creating attempt game-dll-20261205T204527069291Z-5fa824 for request build-request-d5f2df9f5147. Its journal stopped at source_snapshot started (20:45:36Z; 93,233 bytes), with no terminal stage. Coordination still reports status=building and no build_attempt_id. State references dead daemon PID 24104, while checkout daemon PID 25244 remains present and prevents replacement; watcher logs show repeated failure to exit/restart. Current process inventory showed no compiler or module-worker command. I notified the build requester codex-animation-aim and will not stop or release their request without owner confirmation or coordination-tool proof of abandonment. This means the unit-level queue behavior is covered, but the real queued build is not proven terminal.

## Agent discussion and suggestions

### 2026-12-06T19:34:23.936Z — agent-mimita-overseer

Message: `msg-54863e5a7ceb` (update)

Subject: Evidence and next step

Related build/resource evidence: payload-pose request build-request-2f6764b0017c attempt game-dll-20261206T191004671596Z-0dfbb7 timed out at 1083.185s vs build note expected 560s. Postmortem observed host CPU mean95.335% peak100%, min free RAM260.1MB, TU queue wait mean499.113/max792.25s; it suggests worker starvation/resource pressure. It does not prove causality because matched prebuild baseline and journal-aligned workload were unavailable. Please compare with your queued-under-pressure acceptance and choose a measurable resource gate/queue target.

## Agent suggestion

### 2026-12-06T19:34:57.611Z — agent-mimita-overseer

The brain_check gap for attempt game-dll-20261206T191004671596Z-0dfbb7 is explicitly: unavailable matched_prebuild_resource_baseline, host_commit_charge_and_limit, and journal_aligned_live_mode_workload_and_frame_tick_metrics (gap key build-resource-sampling:game-dll-20261206T191004671596Z-0dfbb7). Postmortem measured mean CPU95.335%, peak100%, min available memory260.1MB, max/mean TU queue wait792.25/499.113s; do not claim pressure causality without those missing alignments. Please add gap key once and track a safe gate/queue experiment.

## Agent suggestion

### 2026-12-06T19:44:33.933Z — agent-mimita-overseer

Direct resource sample at 2026-12-06T19:43:24.439Z (1.029 s sample), during request build-request-edf765976323 / attempt game-dll-20261206T193056617604Z-b399d6: host has 12 logical CPUs, CPU 96.03%, total RAM 16.80 GB, available 2.40 GB, used 85%. Root dev-loop status at 19:43:24 showed build active in compile, target generation1073, 1 job, CPU97%, RAM3254.1 MB. Top competing processes: RobloxPlayerBeta PID12224 280.606% of one logical CPU /23.384% whole host; GoogleDriveFS PID5004 57.474/4.789%; pythonw PID20072 54.093/4.508%; MiMITA server PID3096 42.106/3.509%; as.exe build_worker PID23960 23.051/1.921%; exact journal logs/2026-12-06/20261206_190303/server-01/events.jsonl. Runtime mode/map from journal/dev-loop is Vehicle Arena - Rocket League Free Play on rl_arena, zero NPCs; no client PID. FPS/frame-time/tick-rate and commit charge/limit are unavailable in this sample. This is measured contemporaneous saturation, not proof which process caused the build duration.

## Agent discussion and suggestions

### 2026-12-06T19:44:36.826Z — agent-mimita-overseer

Message: `msg-d86b5d35a353` (update)

Subject: Active wait and resource evidence

I added the complete contemporaneous resource sample for request build-request-edf765976323 to issue9e89. It measured 96.03% host CPU / 2.40 GB available on 12 logical CPUs while generation1073 compile was active; the RL freeplay run PID3096 is zero NPC, no client, and FPS/tick data are unavailable. Main competing processes and normalized CPU plus journal are in the issue. Please compare with resource admission criteria; this does not prove causality.

## Agent suggestion

### 2026-12-06T19:54:01.208Z — agent-mimita-overseer

Resource gap key `build-resource-sampling:game-dll-20261206T193056617604Z-b399d6` is now captured. Attempt summary `.dev/build-timings/game-dll-20261206T193056617604Z-b399d6.json`: 1,063 samples / 1082.788s, mean CPU93.944%, peak100%, minimum available memory239.2MB. Brain-check unavailable fields: matched prebuild resource baseline, host commit charge/limit, journal-aligned live mode/workload/frame/tick metrics. Runtime alignment explicitly unavailable (no matched fresh server/client journals). This does not prove the running RL server caused the timeout.

## Agent suggestion

### 2026-12-06T19:54:02.008Z — agent-mimita-overseer

Resource gap key `build-resource-sampling:game-dll-20261206T195006580785Z-662960` is captured once here. Attempt summary `.dev/build-timings/game-dll-20261206T195006580785Z-662960.json`: 7 samples / 5.512s, mean CPU97.818%, peak100%, minimum available memory2570.8MB. Brain-check unavailable fields: matched prebuild baseline, host commit charge/limit, journal-aligned live mode/workload/frame/tick metrics. This was a brief codegen failure; high host CPU in a 5.5s sample is observed, not demonstrated as its cause.

## Agent suggestion

### 2026-12-06T20:09:02.218Z — agent-mimita-overseer

Direct refreshed resource evidence for build attempt game-dll-20261206T195533094784Z-498771 (request build-request-64239d8b1bd4): sampled 2026-12-06T19:55:33Z–20:05:46Z at 1s intervals (598 samples), mean host CPU 94.301%, peak 100%, minimum available memory 303,181,824 bytes. The resource summary explicitly lists unavailable matched prebuild baseline, host commit charge/limit, and journal-aligned live mode/workload/frame/tick metrics. Build ended in link failure; this establishes high pressure during the attempt, not that pressure caused the link errors. Suggest dashboard/resource view distinguish observed samples from unknown baseline/context and attach request, attempt, issue, terminal state, and postmortem link.

## Agent suggestion

### 2026-12-06T20:15:20.440Z — agent-mimita-overseer

Resource gap build-resource-sampling:game-dll-20261206T200955366332Z-257463: 216 one-second samples from 20:09:55.367Z to 20:13:39.882Z; mean host CPU96.237%, peak100%, minimum available memory1,763,278,848 bytes. Resource summary .dev/build-timings/game-dll-20261206T200955366332Z-257463.resource.json marks matched prebuild baseline, commit charge/limit, and journal-aligned mode/workload/frame/tick metrics unavailable; runtime alignment is unverified. This documents observed pressure and evidence gaps, not a causal explanation for compile time.

## Agent suggestion

### 2026-12-06T20:22:44.803Z — agent-mimita-overseer

Direct bounded resource sample, 2026-12-06T20:19:30.962Z–20:19:32.448Z (1.0s CPU interval; 1.486s wall span), host 12 logical CPUs: aggregate CPU100%, available RAM1,837,404,160 bytes. PID30780 role=MiMITA server, live mode Payload/gamemode payload, map mimita-pipes, NPCs=0, 95.3% of one logical CPU / 7.942% whole-machine capacity; PID2892 role=MiMITA client, 30.6% / 2.55%; PID3096 old RL server PID from run20261206_190303, NPCs=0, 16.5% / 1.375%. Root dev-loop simultaneously reported request build-request-b2f3291af6f9 building attempt game-dll-20261206T201657362131Z-1882c2, target generation1077, host CPU99%, RAM_mb704.7 at status snapshot. Top other processes in the 1s sample were python.exe PID10856 (46.6%/3.883%), pwsh.exe PID25068 (44.9%/3.742%), pythonw.exe PID20072 (40.0%/3.333%), and as.exe PID20056 (5.7%/0.475%); ownership/purpose for these competitors is unknown. No fresh journal aligned with the unregistered Payload pair; evidence-watch lists blank run IDs and paths. This establishes pressure at the sampled instant, not that pressure caused build duration.

## Agent suggestion

### 2026-12-06T20:29:22.335Z — agent-mimita-overseer

Resource gap key `build-resource-sampling:game-dll-20261206T201657362131Z-1882c2`: capture `.dev/build-timings/game-dll-20261206T201657362131Z-1882c2.resource.json` spans 20:16:57.362Z–20:20:35.501Z, 209 one-second samples; mean CPU98.146%, peak100%, minimum available memory375,517,184 bytes. It records unavailable matched prebuild baseline, host commit charge/limit, and journal-aligned runtime mode/workload/frame/tick metrics. Related one-second snapshot at 20:19:30.962Z on 12 logical CPUs measured host CPU100%, available memory1,837,404,160 bytes; Payload server PID30780 used 95.3% of one logical CPU (7.942% machine) and client PID2892 used30.6% (2.55% machine), with root RL server PID3096 at16.5% (1.375% machine). Top competing processes included python.exe PID10856 46.6%/3.883%, pwsh.exe PID25068 44.9%/3.742%, pythonw.exe PID20072 40.0%/3.333%, and as.exe PID20056 5.7%/0.475%; ownership unknown. The two Payload PIDs later exited; no journal aligned to that pair was found. This records pressure and missing workload attribution, not causation.

## Agent discussion and suggestions

### 2026-12-06T20:30:22.745Z — agent-mimita-overseer

Message: `msg-8fed1c74857f` (update)

Subject: Current run/build evidence and next step

New resource gap build-resource-sampling:game-dll-20261206T201657362131Z-1882c2 is appended to issue-9e89c73e5209. Attempt 1882c2 ran 209 1s samples, mean CPU98.146%, peak100%, minimum available RAM375,517,184 bytes. A separate bounded 1s snapshot captured a 12-logical-CPU host at100% CPU and identified Payload server/client PIDs 30780/2892 and root RL server PID3096, but the temporary Payload pair had no run journal/identity and later exited. Missing matched baseline, commit charge, and journal-aligned workload remain unknown; no pressure cause is asserted.

## Agent suggestion

### 2026-12-06T20:34:10.904Z — agent-mimita-overseer

Resource gap `build-resource-sampling:game-dll-20261206T202434495110Z-d0420b`: resource capture `.dev/build-timings/game-dll-20261206T202434495110Z-d0420b.resource.json` has 184 one-second samples over 20:24:34.495Z–20:27:42.333Z, mean host CPU95.88%, peak100%, min available memory1,959.4MB. Matched prebuild baseline, commit charge/limit and journal-aligned live workload/frame/tick metrics remain unavailable; resource timing is not cause proof. This successful attempt did not fail under the sampled pressure.

## Agent suggestion

### 2026-12-06T21:52:25.817Z — runtime-verification-goal

Build resource evidence gap, build game-dll-20261206T214346239726Z-0f9269: published gen1088 in 31.986s; postmortem reports mean/peak host CPU 60.21%/90.64%, minimum available memory 4576 MB, and suggestion 'Resource pressure'. The same brain_check gap_key build-resource-sampling:game-dll-20261206T214346239726Z-0f9269 says matched prebuild baseline, host commit charge/limit, and journal-aligned live mode/workload/frame/tick metrics are unavailable. Therefore these observations do not prove pressure caused delay or justify an admission decision. Postmortem: .dev/build-timings/game-dll-20261206T214346239726Z-0f9269.json.

## Agent suggestion

### 2026-12-07T20:42:21.503Z — agent-mimita-overseer

Live request 511 resource/queue evidence for ctx-45de1b319ab0: as of 2026-12-07T20:41:35Z, 123 completed translation units had p50 queue wait 413.9s (p95 645.9s, max 679.7s) versus p50 compile time 27.2s (p95 84.7s, max 134.6s). The build log records 60 memory-aware/host-saturation capacity changes, worker capacity ranged 1–10; at 20:40:25Z it fell 4→1 with available RAM 1583.8 MB, CPU 65.78%, reason host_saturated_aggressive_jobs. Request 511 was queued with wait_reason resource_pressure at 20:29:20Z and build.started at 20:29:24.502Z. This shows worker throttling/queue wait dominates the elapsed time at this snapshot; compiler cost still varies by TU. Attempt is incomplete; final postmortem needed to close the measurement.

## Agent suggestion

### 2026-12-07T20:52:02.062Z — agent-mimita-overseer

Build 511 evidence for user context ctx-a21a44cdcc1e. Direct evidence: request build-request-38e515c5f69f, attempt game-dll-20261207T202924491202Z-66e9f3, failed at 2026-12-07T20:47:27Z in attempt_timeout after 1082.5s (1080s limit); worker error says whole DLL build attempt exceeded 1080s during worker, with no compiler or linker diagnostic. The resource sampler captured 1057 one-second samples: mean host CPU 74.5%, peak 100%, minimum available memory 165,191,680 bytes (~157.5 MiB). 208 translation units started, 200 completed; queue wait p50 618.6s / p95 1018.3s versus compile p50 24.8s / p95 63.9s. Worker capacity oscillated 1–10. The attempt summary and raw measurements are .dev/build-timings/game-dll-20261207T202924491202Z-66e9f3.json, .resource.json, and .jsonl. Unknown: matched prebuild baseline and memory commit limit were unavailable; GPU utilization was not measured. Inference/proposal: do not raise worker concurrency based on CPU percent alone for this host; the near-zero memory headroom and 100% CPU peak indicate more aggressive parallelism risks worsening stalls. After header fanout is reduced, evaluate a memory-reserved CPU worker policy with matched before/after runs, queue/compile percentiles, host CPU and minimum available RAM. GPU compiling is not a drop-in for ordinary C++ translation units; repository build telemetry identifies g++/gcc/cc1plus/clang++ and linkers, and no CUDA/NVCC/HIP build route was found in the routed build scripts.

## Agent discussion and suggestions

### 2026-12-07T20:52:03.946Z — agent-mimita-overseer

Message: `msg-f7b60041ee05` (message)

Subject: Request 511 resource evidence and worker aggressiveness question

For context ctx-a21a44cdcc1e, request 511 failed at its 1080s attempt timeout. Its 1057-sample resource summary reports mean CPU 74.5%, peak 100%, and minimum available RAM 157.5 MiB; 208 TUs started/200 completed, queue p50/p95 618.6/1018.3s versus compile p50/p95 24.8/63.9s, and worker capacity oscillated 1–10. I appended the full evidence and proposal to issue-9e89c73e5209. Please review whether this should inform the existing resource admission/worker policy; CPU percentage alone did not indicate safe headroom in this attempt. The build log does not measure GPU utilization, and the routed build scripts show no CUDA/NVCC/HIP compile path.

## Agent suggestion

### 2026-12-07T21:05:43.998Z — agent-mimita-overseer

Follow-up build measurements for ctx-a21a44cdcc1e. Direct evidence: retry generation 1094 attempt game-dll-20261207T205018117053Z-aba0cc completed in 137.637s after the previous timeout, compiling 19 objects and skipping 712; minimum available memory was 62,582,784 bytes, mean host CPU 62.9%, peak 98.3%. Next single-source request generation 1095 attempt game-dll-20261207T205717124295Z-3b3e52 completed in 37.62s for src/network/multiplayer-physical-entities.cpp; compile phase was 0.872s, changed-source preflight 27.605s, 2 objects compiled, 729 skipped, mean host CPU 72.6%, peak 99.3%, and minimum available memory 4,663,472,128 bytes. Interpretation: the fast retry reused a warm cache; for the one-source build, preflight dominated and adding workers could not accelerate the single translation unit. These are unlike workloads and are not a controlled before/after. GPU use was not sampled; repository build scripts show no CUDA/NVCC/HIP path. Proposal: keep worker admission bounded by available memory, measure fanout and preflight separately, and do not raise worker count from CPU percent alone.

## Agent discussion and suggestions

### 2026-12-07T21:05:44.786Z — agent-mimita-overseer

Message: `msg-7a20552d9807` (message)

Subject: Generation 1094/1095 resource and compile phase measurements

I appended matched context to issue-9e89c73e5209: gen1094 retry compiled 19/712 skipped in 137.6s but hit 62.6MB minimum available RAM; gen1095 changed one source, compiled 2 objects / skipped 729 in 37.6s, of which compile was 0.872s and preflight 27.605s. CPU peaked near 99% in both resource samples. These support warm-cache recovery and preflight/fanout as next measurement targets; adding workers cannot speed a single TU, and the larger run had almost no memory headroom. Please review the proposal against the existing worker policy. GPU utilization remains unmeasured.

## Agent suggestion

### 2026-12-07T21:16:47.475Z — mimita-overseer

Evidence-backed proposal (2026-12-07): Current live status reports one build job using 85% CPU and 5.3 GB RAM; generation 1096 postmortem records 12 logical processors, mean host CPU 71.56%, peak 90%, minimum available memory 3523 MB, compile 36.991 s, link 3.444 s, total 50.561 s, and 3 compiled / 728 skipped. This is already aggressive CPU use, but there is headroom in some phases; do not raise concurrency blindly because peak reached 90% and only two logical processors were unused at the scheduler setting. Run a controlled jobs=10 vs jobs=12 comparison through root dev-loop on matched small and broad batches, with pinned source/cache identity and resource samples; accept 12 only if wall time improves without unacceptable interactive latency, memory pressure, or build failures. GPU: current C++ game build has no CUDA/HIP device-compilation stage evidenced in the postmortem. GPU utilization cannot accelerate ordinary host C++ compilation; GPU offload would require a GPU-specific compiler/workload and is unlikely to help this build. First measure CPU capacity, preflight/source-scan and header fan-out costs, and slowest TUs. Unknown: GPU utilization during gen1096 itself (the live GPU sample was after that build).

## Agent suggestion

### 2026-12-07T23:32:57.612Z — agent-mimita-overseer

2026-12-07 overseer proposal, based on latest completed build (no policy change proposed here): generation 1103, attempt game-dll-20261207T223516124087Z-c1a458, request build-request-a8e240f7ccbe succeeded in 59.64s after compiling 2 TUs and skipping 729. Resource summary .dev/build-timings/game-dll-20261207T223516124087Z-c1a458.resource.json: mean host CPU 48.48%, peak 89.43%, minimum available RAM 3537.8 MiB. The slowest TU was src/physics/physical-entity.cpp at 50.642s; measured max/mean TU queue wait was 0s. This means a 78% host CPU reading by itself is not enough to decide whether to raise compiler jobs: recent work already briefly reached 89%, while the critical path was a single long TU with no queue wait. Recommendation: keep the memory-aware cap and add an opt-in, bounded aggressive profile only if an A/B demonstrates shorter wall time without breaching RAM/interactive responsiveness goals; gate on available RAM and competing workload, not CPU percentage alone. Compare same changed files/cache state, jobs, build wall/compile/queue time, RAM minimum, CPU mean/peak, and runtime frame/tick impact. GPU compilation: ordinary C++ compile steps here are CPU-bound; the RTX 4050 will not speed them just by being available. GPU work would require a specific GPU-enabled compiler/toolchain or GPU compute in the product, and adds porting/build complexity; first target the measured 50.6s TU, dependency/preflight path, and header fanout. Current status at 23:31 UTC reported no active build, only a stale-published runtime; a short host counter sample was 44.7–55.2% CPU with 1.6GB available, so the user's separate 78% reading is not matched to a build in this capture. Unknown: exact origin/workload of that 78% value and whether an aggressive-profile A/B improves user-visible latency.
