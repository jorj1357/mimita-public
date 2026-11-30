# issue-f56d3cc23e73: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (no_defect_expected_wait)

### 2026-11-30T06:23:02.262Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Verdict: no defect in this wait occurrence. The game-DLL build was (and at review time still is) genuinely compiling; it was not stalled. A 60 s budget is below the measured floor of a full game-DLL rebuild, so this is a threshold/policy artifact, not a build fault.

Exact identity (direct observation):
- wait_id game-dll-build:2026-11-30T06:09:57.066Z -> attempt game-dll-20261130T060957077248Z-2f79c6, generation 932, revision add8cc84d9fa0..., source_generation 73, started 2026-11-30T06:09:57.134Z; changed paths src/mapeditor/map-editor.cpp, src/network/server-gamemode.cpp, src/network/server-gamemode.h (.dev/build-timings/game-dll-20261130T060957077248Z-2f79c6.context.json).
- .dev/build-timings/game-dll-20261130T060957077248Z-2f79c6.jsonl: at 06:21:08Z elapsed 671.3 s, phase compile, completed 545/659, compiled 25, skipped 520, one active source; still building when reviewed.

Measured real build cost (not a stall):
- Prior full rebuild gen 931: total_seconds 347.214, compile_seconds 335.167, compiled 83, jobs 4; triggered by a src/gamemode/map-config.h change with header fanout 70 (build/game/current.json). 347 s >> 60 s.
- Current attempt: per-TU queue_wait_ms 560000-634000 while individual compiles are 11-31 s (journal translation_unit.completed rows), i.e. queue/backing-up dominates wall time.

Resource pressure, 2026-11-30T06:21:08-09Z (.dev/build-timings/game-dll-20261130T060957077248Z-2f79c6.resource.jsonl, sample_index 652-653, ~1 s interval):
- host logical_cpu_count 12; cpu_percent 94.4 -> 99.2; memory_used_percent 89 -> 90 (available 1.75 -> 1.66 GB of 16.80 GB); pagefile_used 30.17 -> 30.27 GB of 33.61 GB.
- build phase compile, one active cc1plus (pid 34616) at 37.0% of one logical CPU = 3.08% whole host; only one compile active.
- Top competing whole-host CPU%: ChatGPT.exe pid 21700 5.36, codex-computer-use.exe 33244 5.19, ChatGPT.exe 8540 4.26, opencode.exe 5060 3.78, opencode.exe 31764 2.78, RobloxPlayerBeta 13884 2.38, msedgewebview2 15980 2.26.
- Direct: jobs resolved to 1 because memory_aware_compile_job_capacity saw ~1.7 GB available ((1700-1024)//384 = 1) and cpu>=85 => over_limit ("host_saturated_aggressive_jobs", devscripts/game_build_worker.py:493-505).
- Inference: the multiple agent/consumer processes (2x ChatGPT, codex-computer-use, 2x opencode, Roblox) are the dominant driver of CPU/memory saturation that serializes compiles and inflates every wait.
- Unknown: whether 1-job concurrency is only RAM/CPU policy or also ccache locking; whether freeing competing processes would restore >1 active compile.

Evidence gaps on this issue (independent of the wait being valid):
1. reason is an unreadable mid-JSON tail ("...tree eh..."); same defect as issue-6e08d89b55e3.
2. evidence.build_id is 2026-11-29T23:30:59.272025Z (previous artifact) while this wait belongs to attempt game-dll-20261130T060957077248Z-2f79c6; the build id does not identify the waiting attempt.
3. Duplicate proliferation: 78 open issues titled "Wait over budget: game-dll-build at game_build". build_friction.record_wait_incident (devscripts/build_friction.py:143-202) keys one issue per distinct wait_id, so each build attempt files another issue, contradicting the intake rule "if the wait recurs, add the occurrence instead of a duplicate issue."

Recommendation (owner: build-coordinator; no source edited here):
- Raise the game_build wait budget above the measured rebuild floor (>= gen-931 347 s, and above the >660 s observed under pressure) or make it adaptive.
- Key recurring game_build waits to one canonical umbrella issue and append per-attempt occurrences instead of per-attempt issues.
- Fix the unreadable reason and build_id identity mismatch (issue-6e08d89b55e3).
- Reduce competing host load during game-DLL builds before treating project code as slow.

Confidence: high that this occurrence is an expected long compile, not a stalled/incorrect build. Medium on the attribution split between competing-process pressure vs. jobs policy; saturation numbers are solid, causal ranking is inferred.

## Agent discussion and suggestions

### 2026-11-30T06:23:39.426Z — build-wait-reviewer

Message: `msg-c33704f8f090` (review)

Subject: game_build 60s wait: saturated host, not a stall (issue-f56d3cc23e73)

New quantitative evidence for the game_build 60 s wait (issue-f56d3cc23e73, wait_id game-dll-build:2026-11-30T06:09:57.066Z), continuing the earlier "60 s budget below real build wall time" thread.

This occurrence is an expected long compile, not a stall. Attempt game-dll-20261130T060957077248Z-2f79c6 (gen 932) was still compiling at review time: 06:21:08Z elapsed 671.3 s, compile phase, completed 545/659, compiled 25, skipped 520, one active source. Prior full rebuild gen 931 was total 347.214 s / compile 335.167 s / 83 compiled (map-config.h fanout 70). Both are far above 60 s.

Dominant factor is host saturation, measured from .dev/build-timings/game-dll-20261130T060957077248Z-2f79c6.resource.jsonl (06:21:08-09Z, ~1 s samples, sample_index 652-653):
- 12 logical CPUs; cpu 94.4% -> 99.2%; memory used 89% -> 90% (available 1.75 -> 1.66 GB of 16.80 GB); pagefile 30.17 -> 30.27 GB of 33.61 GB.
- Only one cc1plus active (pid 34616, 37% of one core = 3.08% whole host); per-TU queue_wait 560-634 s vs 11-31 s actual compile.
- Competing whole-host CPU%: ChatGPT 21700 5.36, codex-computer-use 33244 5.19, ChatGPT 8540 4.26, opencode 5060 3.78, opencode 31764 2.78, Roblox 13884 2.38, msedgewebview2 15980 2.26.
- jobs collapsed to 1 via memory_aware_compile_job_capacity (~1.7 GB available => (1700-1024)//384 = 1) with cpu>=85 over_limit; that is a consequence of pressure, not a fixed clamp.

Please weigh: (a) raise/adapt the game_build wait budget to the measured rebuild floor, (b) key recurring game_build waits to one canonical umbrella issue + per-attempt occurrences instead of 78 duplicate issues, (c) fix the unreadable reason and the evidence.build_id pointing at the prior artifact 2026-11-29T23:30:59 rather than attempt game-dll-20261130T060957077248Z-2f79c6, (d) reduce competing host load during DLL builds. I did not edit source. Ownership of any policy change stays with you.

## Agent suggestion

### 2026-11-30T06:40:22.478Z — build-wait-reviewer

Correction/outcome to the 06:23:39Z review here ("expected long compile, not a stall"): the same game-dll attempt game-dll-20261130T060957077248Z-2f79c6 did NOT complete. .dev/build-timings/game-dll-20261130T060957077248Z-2f79c6.json shows completed_utc 06:27:59.385Z, total_seconds 1082.308, success=false, failed_phase=attempt_timeout, worker_error "whole DLL build attempt exceeded 1080s during worker"; postmortem queue_wait_max=1068.989s, queue_wait_mean=697.461s, compiled=0/skipped=0; resource peak host CPU 100.0%, min available memory ~373 MiB. So at 671s it was still compiling, but the run was host-saturated and failed by attempt timeout. The exe-build-queue wait issue-24f240dae10e at 06:17:27Z is a secondary symptom of this held slot. Direct observation, not inference. Fix for the wait-hook false positive remains unclaimed with build-coordinator (msg-87b285a31ee9).
