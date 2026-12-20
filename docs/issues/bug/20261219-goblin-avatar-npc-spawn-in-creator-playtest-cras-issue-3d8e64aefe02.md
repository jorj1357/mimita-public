# issue-3d8e64aefe02: Goblin-avatar NPC spawn in creator playtest crashes client after dialogue interaction

## Human report (verbatim, immutable)

> No user quote; agent observed process crash during visible creator NPC scenario.


## Agent suggestion

### 2026-12-19T14:58:24.180Z — creative-rpg-cont

Investigation update (creative-rpg-cont), 2026-12-19:
1) Symbolized crash stack with build/game/generation-1390/game-g1390.map (image base 0x180000000): frame 04 game-g1390.dll+0x223238 = return after operator delete inside std::_Vector_base<double>::~_Vector_base at 0x223220. Frame 05 +0x930fc from export GetMimitaNpcPerceptionModuleAPI = RVA 0xea14e1 = call to that destructor in perfAggregateScopes (src/perf/perf-spike.cpp:319 local std::vector<double> childInclusiveSum). Frame 06 = 0xeaff32 in Perf::endFrame (src/perf/perf.cpp:1138); frame 07 = 0x677fc0 inside engineTickRenderFrame; frame 08 = 0x678d0a inside renderWholeGame; frame 09 = 0x729812 in game-module export path. Minidump ntdll fault at +0x9566 reads at 0xffffffffffffffff in the allocator/free path. Crash-local frame snapshot at 0xf3393fd9c0 shows vector begin=0x24e47091ad0 end=cap=0x24e47091fb8 (0x4e8 bytes = 1256 = 157 doubles => gPerfScopeCount=157 in that frame).
2) Reproduction: copied the exact command/script from .dev/agent-command-20261219_060930-client-01.jsonl into devscripts/scenarios/rpg_creator_goblin_crash_repro_v1.json (role=goblin, names Village Guide A/B, x=3/-3, two interactions, same settle_dialogue=1s before return, project rpg_goblin_probe, pinned game_generation 1390 sha 2cd8b4f9d6dbedce...). Ran 6 isolated visible runs through root dev-loop: 20261219_144552, 20261219_144708, and 4 further runs: all PASS 12/12 (goblin spawn x2, interaction activate x2, announce x2, return, no process.crash). Passing runs show gPerfScopeCount up to 137 at frame 1 and normal playtest completion. So the crash is not a deterministic golbin-avatar scenario defect under current runtime/load.
3) Separate concrete memory-safety defect found in the same call path: perfWriteSpikeReport (src/perf/perf-spike.cpp:440) uses char msg[8192] with unchecked `pos += snprintf(msg+pos, sizeof(msg)-pos, ...)`; once pos exceeds 8192 the size argument underflows and writes past the stack buffer. Passing gen-1390 run 20261219_144708 has 8 PERFORMANCE_SPIKE events whose message field lengths reach 8320 bytes (> 8192), proving the overwrite executes in normal logged spikes; overflow reaches perfWriteSpikeReport local vector `entries` and saved registers at slightly larger lengths, and with 157 scopes (crash frame vs ~137 in passing runs) can be larger. This is a proven defect in the crash stack path and a plausible contributor; not yet proven to be the sole cause of the issue-3d8e64aefe02 heap fault. Also note passing journal events.jsonl can show PERFORMANCE_SPIKE for scenario-command stalls; the frame 1 spike is startup.
Next: fix bounded append in perfWriteSpikeReport (owner: perf-spike.cpp, shared file - check coordination), add regression evidence (message length capped, spike event still emitted, pinned gen-1390+ spike run), and keep this issue open until a pinned post-fix goblin scenario run proves clean and cause is established.

## Attempt

### 2026-12-19T14:59:19.087Z — creative-rpg-cont

Source: build (build-request-3065ec394d1a:requested)
Hypothesis: Fix proven perfWriteSpikeReport stack buffer overflow in goblin crash call path (issue-3d8e64aefe02)
Result: unknown
Files: src/perf/perf-spike.cpp
Build: build-request-3065ec394d1a generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-19T15:18:17.135Z — creative-rpg-cont

ROOT CAUSE FOUND (2026-12-19, creative-rpg-cont) for issue-3d8e64aefe02 and the run-20261219_061221 abrupt exit.

Evidence:
1) Reproduced on gen 1391 in fresh-process reopen run 20261219_150332 (goblin avatars) with full journals now retained: same stack game-g1391.dll+0x223238 -> perfAggregateScopes (frame 05) -> Perf::endFrame -> engineTickRenderFrame -> renderWholeGame; ntdll fault read at 0xffffffffffffffff.
2) Counter-avatar reopen run 20261219_150512 failed the same way (client-01 pid 6268 gone before fire_interact, no process.crash event) while a later identical reopen run 150658 passed; so this is not goblin-avatar-specific.
3) Minidump frame inspection shows the heap-overflow mechanism inside perfAggregateScopes: gen-1391 crash 150332 local frame at R=0xe8687fd700: vector<double> childInclusiveSum at R+0x90 = begin 0x26841d53870 end/cap 0x26841d53da8 => 0x538 bytes = 1336 = 167 doubles; vector<Entry> entries at R+0x70 = begin 0x2683b1c3400 end/cap 0x2683b1c4940 => 0x1540 = 5440 = 170 * 32-byte Entry. gen-1390 crash 20261219_060930: childInclusiveSum = 1256 bytes (157 doubles) but entries = 5152 bytes (161 entries). gPerfScopeCount therefore changed between the vector allocation and the fill loops while perfAggregateScopes was running.
4) Cause of the concurrent change: the in-process listen-server thread ("listen-server-sim", started by MapEditor::playTest via MimitaNet::startListenServer in src/network/server.cpp:2518) enters game/perf-guarded functions while the main client thread is in Perf::endFrame. gPerfScopeCount/gPerfScopes/gPerfScopeStack are unsynchronized globals. When the count grew, `if (cap.parentIndex >= 0 && cap.parentIndex < gPerfScopeCount)` admitted parent indices above the already-sized childInclusiveSum vector and `childInclusiveSum[cap.parentIndex] += inclMs` wrote past its heap buffer, corrupting adjacent block metadata; the destructor's free then faulted in ntdll. That matches editor-playtest-only failures (listen server shares process) and the load/timing dependence (167->170 and 157->161).
5) Correction to my earlier note: the 8320-byte PERFORMANCE_SPIKE message field is not itself proof of the perfWriteSpikeReport msg[8192] overflow; that total includes the separately appended 131-byte status suffix and a 8189-byte body that still fit. The perfBoundedAppend fix (gen 1391) is still retained as a real latent memory-safety hardening (unguarded pos += snprintf underflows once the body exceeds 8191), but gen 1391 still crashed in 150332, confirming it was not this root cause.

Fix in progress (rule R-PERF-SCOPE-THREAD-01 in docs/specs/performance/performance.md): bind frame-scope capture to the thread calling Perf::beginFrame(); PerfScopeGuard and correlation push/pop ignore non-owner threads; perfAggregateScopes, perfCaptureFrame and currentScopeSelfMs snapshot gPerfScopeCount once. Files: src/perf/perf-spike.cpp, src/perf/perf.cpp, src/perf/perf-frame.cpp.
Next: build through dev-loop, then prove with pinned gen 1391+ runs: repeated editor playtest with two Luau NPCs (goblin + counter avatars), fresh-process reopen + dialogue + return, zero process.crash, healthy listen server and client, and journal evidence that scope counts match/frames stay stable. Keep issue open until pinned post-fix proof.

## Attempt

### 2026-12-19T15:18:37.310Z — creative-rpg-cont

Source: build (build-request-ed32c9858078:requested)
Hypothesis: Fix root cause of editor playtest crash: perf frame scopes must be owned by one thread; snapshot count to stop childInclusiveSum heap overwrite from listen-server thread
Result: unknown
Files: src/perf/perf-spike.cpp, src/perf/perf.cpp, src/perf/perf-frame.cpp
Build: build-request-ed32c9858078 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-19T15:27:18.285Z — creative-rpg-cont

Source: proof (task-proof-f6c3f45c3114)
Hypothesis: verify proof task-proof-f6c3f45c3114 for goblin-npc-crash-investigation
Result: pass
Build: build-request-ed32c9858078 generation=1392
Run: 20261219_152104
Evidence: logs/2026-12-19/20261219_152104/client-01/events.jsonl
Next: close the task with this proof

## Attempt

### 2026-12-19T15:27:36.894Z — creative-rpg-cont

Source: proof (task-proof-13f0b8d866f2)
Hypothesis: verify proof task-proof-13f0b8d866f2 for fresh-process-reopen-abrupt-exit
Result: pass
Build: build-request-ed32c9858078 generation=1392
Run: 20261219_152215
Evidence: logs/2026-12-19/20261219_152215/client-01/events.jsonl
Next: close the task with this proof

## Agent suggestion

### 2026-12-19T15:27:49.064Z — creative-rpg-cont

Post-fix proof (creative-rpg-cont, 2026-12-19): build-request-ed32c9858078 published generation 1392, DLL sha256 908a3bc759df4021c3bb71d83f63b2b4f9b3235dccfaa1feaf56bce1ef8ba2b0 (postmortem .dev/build-timings/game-dll-20261219T151848430640Z-41a1f7.json: 74.937s total, compile 20.359s, link 18.437s, 3 sources; largest pressure host CPU peak 100%, min free RAM 2727.9MB). Rule R-PERF-SCOPE-THREAD-01 implemented in src/perf/perf-spike.cpp, src/perf/perf.cpp, src/perf/perf-frame.cpp; persisted evidence docs/evidence/creative-rpg/npc-scope-crash-fix-20261219.md.
Pinned gen-1392 visible isolated runtime proof (all client/server journals retained, 0 process.crash, 0 client warn/error events):
- 20261219_152104 rpg_creator_goblin_crash_repro_v1: PASS 12/12; spawn x2 actors 100/101 avatar/role goblin, activate x2, announce x2, returned, 14 kinds NPC animation events.
- 20261219_152215 and 20261219_152257 rpg_creator_restart_reopen_goblin_v1: PASS 9/9 each (fresh-process open rpg_goblin_probe, playtest, spawn x2, activate x2, announce x2, returned, crash 0).
- 20261219_152520 rpg_creator_restart_reopen_v1: PASS 8/8 after correcting stale A-EDITOR assertion (fresh-process open rpg_slice5_probe, persisted script, spawn x2 avatar abusiveboy role counter_terrorist, activate x2, announce x2, returned, crash 0); functional flow had already completed without crash in 152342 and 152419, only the stale assertion failed.
Proof records: evidence-9e88c90e0df8 (152104), evidence-9a835ffe38ff (152215), evidence-a68dc56565b1 (152520). Proof tasks: task-proof-f6c3f45c3114 (proven, goblin-npc-crash-investigation) and task-proof-13f0b8d866f2 (proven, fresh-process-reopen-abrupt-exit). Measurement extracts: docs/evidence/creative-rpg/measure-20261219_152104.md, measure-20261219_152215.md, measure-20261219_152520.md.
Scope note: goblin crash root cause and fresh-process reopen/dialogue regression are proven on gen 1392; authored idle animation/template modes, script safety, continuous Play/Pause, two-client collaboration, and final combined RPG reward/inventory proof remain open (no human visual acceptance claimed).
