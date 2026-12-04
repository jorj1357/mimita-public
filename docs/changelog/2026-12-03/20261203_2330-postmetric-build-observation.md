// 2026-12-03 18:30 EST
/* purpose
* record natural attempts after pending compile-task telemetry was added
* distinguish the serialized metric from latency-class acceptance
* disclose monitoring overhead that contaminated one resource sample
* this file DOES NOT claim the no-op or warm single-source target is met
*/

# Task

- Task ID: observe-postmetric
- Session ID: work-b3522b7ebc47
- Owner: Codex observer
- Focus: Passively observe post-metric natural DLL builds
- Summary: The new immutable pending metric was present as zero in two natural successful builds. A full/stale rebuild was measured after the edit, but it is not a clean no-op or warm single-source sample. A later header attempt began with a 99-source fanout estimate; its immutable terminal summary was absent at the last observation. No build was started or controlled by this observer.
- Status: PASS_WITH_HUMAN_REVIEW
- Date, time, timezone: 2026-12-03T23:30:00Z, UTC
- Branch: checkpoint/one-checkout-condensation-20261111
- Base commit: 5803d2b7393b25a00df5ad488db1d2aac06cdbcf
- Final commit: 5803d2b7393b25a00df5ad488db1d2aac06cdbcf

# Observations

- Natural attempt `game-dll-20261203T224559292523Z-559735` succeeded as generation 1011 in 266.576s total / 259.485s worker. It changed three `.cpp` files, compiled four TUs including the identity provider, reused 662, and recorded `pending_compile_tasks: 0`. Compile was 245.540s, dominated by `src/npc/npc.cpp` at 243.059s. This confirms the metric serializes but is not a single-file latency comparison.
- Natural attempt `game-dll-20261203T225441531716Z-be77f9` succeeded as generation 1012 in 440.351s attempt time / 435.130s worker. Request-to-ready from acceptance was 440.416s. The context had empty `changed_paths`, but 31 invalidations caused a full/stale rebuild: 32 compiled, 634 reused, pending 0; compile 419.718s, link 7.616s, validation 1.043s, publish 0.874s. It was not a no-op; no changed header/fanout applied. Postmortem largest cause was compilation; max per-TU queue wait was 360.436s. The immutable summary is `.dev/build-timings/game-dll-20261203T225441531716Z-be77f9.json`; per-file rows are in the matching JSONL.
- Resource sidecar for be77f9 covered 421 samples / 440.347s, mean host CPU 98.356%, peak 100%, 12 logical CPUs, minimum available RAM 173,346,816 bytes. Its runtime-alignment status was unavailable/unverified. A nearby server journal window showed `vehicle_freeplay` / `rl_arena`, 0 players, 0 NPCs, 60 ticks, p50 about 1.09ms and p95 about 2.29ms; the sidecar itself did not verify a matched server/client pair.
- Monitoring overhead correction: my first PowerShell file watcher used `WaitForChanged(..., 0)` in a loop. Sidecar attributed PID21448 `pwsh.exe` across 415 samples, peaking at 96.01% of one logical CPU / 8.001% host CPU; timing strongly matches the watcher. I stopped it at build terminal and verified exit. A second short PowerShell process overlapped my JSON extraction commands and peaked at 7.589% host CPU; attribution is likely but command identity was unavailable. This contaminates resource interpretation and may have increased build time. I recorded the correction in `issue-b9edd402e658` and replaced the watcher with the blocking no-timeout overload.
- Attempt `game-dll-20261203T232456303034Z-e250cd` started at 23:24:56.329Z with `npc-technique-tuning.h`, `npc-behavior.cpp`, and `npc.cpp`; note estimate was fanout 99. The blocking watcher emitted its start event but no terminal summary before this log was written. Status/result remains unknown; do not infer success/failure from a quiet stream or missing summary.

# Validation and limits

- Source inspection confirms recent-generation dashboard history reads `pending_compile_tasks` and prints it beside compiled/reused counts. The live dashboard path already shows pending work. No UI rendering claim is made.
- No build, test, restart, or build-setting change was performed by this observer.
- No post-edit clean no-op under 1s or successful warm single-`.cpp`/no-header build under 10s was observed. No build type was newly shown to meet its target.
- Coordination evidence and postmortem causes were appended to `issue-136d4553ff92`; resource sampling and its correction were appended to `issue-b9edd402e658`.

# Continuation

- A new passive observer must determine whether e250cd reached a terminal state and capture its immutable summary/postmortem if one appears.
- Continue only through a blocking directory notification. A matching no-op or warm single-source sample after the metric edit is still needed to compare latency class and confirm the target.
