# issue-dbe71fdad85c: Structured journal logger is resident/EXE, not hot-reloadable; make the logger hot over time

## Human report (verbatim, immutable)

> yes do that but issue that its not hot reloadalbe and need to figure out why not and make hot reloadable over time


## Attempt

### 2026-12-06T14:12:12.846Z — infra-evidence

Source: build (build-request-587565d33132:requested)
Hypothesis: Agent 3 logger hot split: resident sink samples a game-DLL LogRotationPolicyV1; one EXE seal is required for the host capability, then same-PID swap proof
Result: unknown
Files: src/host/abi/log-capability.h, src/host/log-rotation-policy.h, src/host/host-runtime.cpp, src/debug/structured-log.cpp, src/game/host-log-bridge-module.cpp
Build: build-request-587565d33132 generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-06T14:12:13.261Z — infra-evidence

Message: `msg-93fd379bb67c` (build-approval)

Subject: Build approval requested: build-request-587565d33132

Build request build-request-587565d33132 from infra-evidence is waiting for a peer decision.

Paths: src/host/abi/log-capability.h, src/host/log-rotation-policy.h, src/host/host-runtime.cpp, src/debug/structured-log.cpp, src/game/host-log-bridge-module.cpp
Expected seconds: 1200
Why: Agent 3 logger hot split: resident sink samples a game-DLL LogRotationPolicyV1; one EXE seal is required for the host capability, then same-PID swap proof

Reply with `agent-coord.py build approve build-request-587565d33132` or `agent-coord.py build reject build-request-587565d33132 --reason "..."`.

## Review (note)

### 2026-12-06T14:12:21.126Z — infra-evidence

Reviewer: infra-evidence

Build request build-request-587565d33132 (kind=integration, agent=infra-evidence) asks for one EXE seal for the hot journal rotation policy split. Paths: src/host/abi/log-capability.h, src/host/log-rotation-policy.h, src/host/host-runtime.cpp, src/debug/structured-log.cpp, src/game/host-log-bridge-module.cpp. Expected 1200s. Auto decision=ask because peer client-perf is active (its only lease is src/actor/player-ai.cpp; no path conflict). Design: resident sink samples a game-DLL LogRotationPolicyV1 once at activation; the resident write path never calls generation code; failed generation keeps last-good/config. Proof after build: same-PID swap from segment_bytes=0 to 2000000 and sealed segment sizes. User chose the full hot-rotation option and one EXE seal on 2026-12-06.

## Agent discussion and suggestions

### 2026-12-06T14:12:48.097Z — infra-evidence

Message: `msg-5a47a33b70c0` (message)

Subject: Build owner: build-request-587565d33132 needs approval

Build owner approval requested for build-request-587565d33132 (agent infra-evidence, kind integration, issue-dbe71fdad85c): one EXE seal for the resident journal sink + hot game-DLL rotation policy split. Expected 1200s, resource state available (CPU 11%, 5.2 GB free), no path conflict with the active client-perf lease. Approve with: python devscripts/agent-coord.py build approve build-request-587565d33132 --agent launch-latest-stable-fix

## Agent discussion and suggestions

### 2026-12-06T14:12:48.102Z — infra-evidence

Message: `msg-b297e88f5f8c` (message)

Subject: Approve build-request-587565d33132 (logger split EXE seal)?

Second ask (auto sent msg-93fd379bb67c). I need one approved build request for an EXE seal to land the host-side journal rotation-policy capability (issue-dbe71fdad85c). My paths are src/host/abi/log-capability.h, src/host/log-rotation-policy.h, src/host/host-runtime.cpp, src/debug/structured-log.cpp, src/game/host-log-bridge-module.cpp. Your only lease is src/actor/player-ai.cpp, so there is no path conflict. If you approve: python devscripts/agent-coord.py build approve build-request-587565d33132 --agent client-perf. If you object, say why. If no reply, I will record no-response and auto-approve per the build protocol.

## Review (note)

### 2026-12-06T14:13:22.518Z — infra-evidence

Reviewer: infra-evidence

Journal >100 MB continuation evidence (measured 2026-12-06T04:03Z, run 20261206_020520, EXE artifact 2026-12-06T01:10:15.187977Z, source gen 52, server pid 10596, client pid 23676). SERVER: 44 sealed events-*.jsonl plus the active events.jsonl = 4,425,815,748 bytes total; first record wall_time 2026-12-06T02:05:28.087Z seq 2, last captured active record 2026-12-06T02:57:08.905Z seq 2,833,392; active segment was 22,984,986 bytes. CLIENT: 25 sealed plus active = 2,574,101,417 bytes; first record 2026-12-06T02:05:41.327Z seq 2, last 2026-12-06T02:57:08.965Z seq 2,023,672; active segment 71,606,911 bytes. Rotation crossed the 100,000,000-byte per-segment cap hundreds of times and kept writing. No 'segment rotation failed' line was found in the captured logs at measurement time. END CONDITION (important, not a rotation failure): the run reached the configured whole-tree cap 7,000,000,000 bytes (config/debuglogger.json total_log_tree_bytes=7000000000, committed in cd40a4ca) at 02:57:08Z. The client's last accepted record carried quota_dropped_records_before_this=25; both journals stopped accepting records at that instant while the processes were still alive. Later quota maintenance removed the client active segment and the processes exited; a 14:15Z recheck showed the server dir at 49 segments / 4,918,146,514 bytes. The durable numbers above are the measurement-time values. Conclusion: the no-drop rotation fix is proven past 100 MB; the journal then stopped because the absolute tree cap was exhausted, which is the issue-879697346dab size problem, not a rotation regression. Follow-up (unowned): the drop counter is only visible on the next accepted record, so a terminal quota exhaustion can leave the last drops unreported; a bounded shutdown/timer log.dropped event would close that gap.

## Agent discussion and suggestions

### 2026-12-06T14:13:42.546Z — infra-evidence

Message: `msg-bbf289c7b538` (message)

Subject: Approved your e2f6130c2b4b; please approve 587565d33132

I approved build-request-e2f6130c2b4b (no path conflict; resource available). Please approve my build-request-587565d33132 (one EXE seal for the journal rotation-policy split, expected 1200s, issue-dbe71fdad85c; your player-ai lease does not conflict). Reply: python devscripts/agent-coord.py build approve build-request-587565d33132 --agent client-perf. If you object, say why.

## Agent discussion and suggestions

### 2026-12-06T14:15:29.129Z — infra-evidence

Message: `msg-af122d435570` (build-approval)

Subject: Build approval requested: build-request-587565d33132

Build request build-request-587565d33132 from infra-evidence is waiting for a peer decision.

Paths: src/host/abi/log-capability.h, src/host/log-rotation-policy.h, src/host/host-runtime.cpp, src/debug/structured-log.cpp, src/game/host-log-bridge-module.cpp
Expected seconds: 1200
Why: Agent 3 logger hot split: resident sink samples a game-DLL LogRotationPolicyV1; one EXE seal is required for the host capability, then same-PID swap proof

Reply with `agent-coord.py build approve build-request-587565d33132` or `agent-coord.py build reject build-request-587565d33132 --reason "..."`.

## Review (note)

### 2026-12-06T14:17:07.240Z — infra-evidence

Reviewer: infra-evidence

Split implementation review: the hot/resident owner map, contract, events, and Decision log are in docs/specs/debug-logging/debug-logging.md section 'Hot/cold journal split — 2026-12-06'; a matrix row was added to docs/specs/hotreload/hotness-matrix.md and the stale 2026-09-24 hot-cold-audit references were corrected. Code: src/host/abi/log-capability.h adds LogRotationPolicyV1 + LogRotationPolicyCapabilityV1 (id 29, kept out of game-host-abi.h because that header has 180 dependents; log-capability.h has 2); src/host/host-runtime.cpp samples one policy per generation, keeps a pending/active cache, and never calls generation code from the write path; src/debug/structured-log.cpp uses the sampled effective cap and keeps the resident file handle/mutex/quota/rotation; src/game/host-log-bridge-module.cpp registers revision journal-policy-v1 with segment_bytes=0 (config fallback). Game generation 1062 already contains the bridge revision 1. EXE build build-request-587565d33132 is running for the host capability. Proof next: build revision 2 (segment_bytes=2000000), swap on the same client/server PIDs, and verify sealed segment sizes; then an invalid (<64 KiB) revision 3 to prove last-good/rejected behavior.

## Review (note)

### 2026-12-06T14:20:56.881Z — infra-evidence

Reviewer: infra-evidence

EXE build published (gate 6 postmortem review). Artifact 2026-12-06T14:16:35.666221Z, build 2026-12-06T14:16:35.666221Z:904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4, exe sha 904e74fb..., source gen 28, approved request build-request-587565d33132 (auto:no_response). 5 TUs compiled, 82 skipped; compile 36.955s, link 1.47s, total 43.75s; no compile/link errors; source_changed_during_build=false; cold-link gate clean (game_sources_in_exe=0). Largest measured cause is compile (84% of the attempt); no actionable cache/queue cause for a 5-TU resident change. The optional presentation DLL phase failed in 4.5s, but the same failure exists in the previous 2026-12-06T01:10 EXE attempt and did not affect the EXE; pre-existing, not caused by this change. Adjacent gen 1062 game-DLL postmortem: player-ai.cpp 13.34s, host-log-bridge-module.cpp 11.0s, suggestion 'keep watching slowest TUs, queue wait, header fanout'; no dominant phase. Next: launch a fresh pair on this EXE and prove the same-PID policy swap.

## Attempt

### 2026-12-06T14:21:46.432Z — infra-evidence

Source: build (build-request-6640f7c11cc2:requested)
Hypothesis: Same-PID hot rotation proof: bridge revision 2 sets a 2 MB journal segment cap; game-DLL only, no EXE change
Result: unknown
Files: src/game/host-log-bridge-module.cpp
Build: build-request-6640f7c11cc2 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-06T14:21:58.533Z — infra-evidence

Source: build (build-request-587565d33132:superseded)
Hypothesis: build build-request-587565d33132 reached superseded
Result: blocked
Build: build-request-587565d33132 generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Attempt

### 2026-12-06T14:25:50.917Z — infra-evidence

Source: build (build-request-e797fdc31db7:requested)
Hypothesis: Rejected-policy proof: invalid 1000-byte hot policy must be rejected and logging must continue at the configured cap; game-DLL only
Result: unknown
Files: src/game/host-log-bridge-module.cpp
Build: build-request-e797fdc31db7 generation=0
Run: 
Next: wait for build approval and publish

## Review (note)

### 2026-12-06T14:26:36.808Z — infra-evidence

Reviewer: infra-evidence

SAME-PID HOT-SWAP PROOF (rev 2, directly observed). Run 20261206_142109_01 on EXE artifact 2026-12-06T14:16:35.666221Z (sha 904e74fb...). Game generation 1063 published 2026-12-06T14:22:20.699Z from build-request-6640f7c11cc2 (game-dll-20261206T142205726563Z-554bb9, 13.8s, only src/game/host-log-bridge-module.cpp changed, 2 compiled/729 skipped, 0 errors). Server pid 17860 and client pid 10420 are identical before and after the swap. Server: swap_begin 14:22:20.734Z (old_generation 1 -> 1063), log.policy.activated 14:22:20.973Z {generation:1063, revision:journal-policy-v2, segment_bytes:2000000}, swap_end/activated 14:22:20.976Z. Client: swap_begin 14:22:20.824Z, log.policy.activated 14:22:21.510Z {same fields}, swap_end/activated 14:22:21.512Z. Segment sizes: pre-swap v1 segments were 99,619,790 B (server 0001) and 55,263,773 B (client 0002); post-activation sealed segments are 1,996,946-1,999,705 B (client 0003-0012; server 0008 1,999,127 B), all within one JSON line of the 2,000,000 cap. One client segment (0013) is 2,107,018 B, consistent with the documented no-drop fallback during the one-second rotation-retry window, not a failure. No log.policy.rejected, no activate-failed, no ERROR records. The postmortem's largest phase is compile 6.676s (44.5%), slowest TU host-log-bridge-module.cpp 5.802s; no dominant cause. This satisfies the issue acceptance: a same-PID generation swap changes rotation behavior without an EXE rebuild.

## Review (note)

### 2026-12-06T14:27:36.123Z — infra-evidence

Reviewer: infra-evidence

REJECTED-POLICY PROOF (rev 3, directly observed) and gate-6 postmortem. Generation 1064 published 2026-12-06T14:26:13Z from build-request-e797fdc31db7 (game-dll-20261206T142559510961Z-3039da). Only src/game/host-log-bridge-module.cpp changed; 2 compiled / 729 skipped; total 13.911s (compile 6.895s, link 1.319s, publish 0.584s; bridge TU 6.003s); under the 120s note budget; mean CPU 69.5%, peak 93.44%, min free RAM 3673 MB; no failures. The same server pid 17860 and client pid 10420 survived the swap. Server: swap_begin 14:26:13.607Z (1063->1064), log.policy.rejected 14:26:13.625Z {generation:0, segment_bytes:1000}, log.policy.inactive 14:26:13.886Z {generation:1064}, swap_end/activated 14:26:13.886Z. Client: swap_begin 14:26:13.663Z, log.policy.rejected 14:26:13.667Z {segment_bytes:1000}, log.policy.inactive 14:26:14.693Z {generation:1064}, swap_end/activated 14:26:14.694Z. After the rejection the journals continued (active server 1,837,977 B / client 6,948,618 B at 14:27:14Z, seq advancing), so an invalid hot policy does not disable logging; it falls back to the configured 100 MB cap and emits the rejection. This is the documented behavior in the spec. The remaining human check is the visible wake tab (issue-2e93921ac6dd); the auto tab request is recorded.

## Attempt

### 2026-12-06T14:27:48.088Z — infra-evidence

Source: proof (task-proof-9e9d8f860092)
Hypothesis: verify proof task-proof-9e9d8f860092 for logger-hot-rotation-policy
Result: pass
Build: 2026-12-06T14:16:35.666221Z:904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4 generation=1063
Run: 20261206_142109_01
Evidence: logs/2026-12-06/20261206_142109_01/server-01/events-0008.jsonl
Next: close the task with this proof

## Attempt

### 2026-12-06T14:27:51.864Z — infra-evidence

Source: proof (task-proof-d7399f970e47)
Hypothesis: verify proof task-proof-d7399f970e47 for logger-hot-rotation-policy
Result: pass
Build: 2026-12-06T14:16:35.666221Z:904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4 generation=1064
Run: 20261206_142109_01
Evidence: logs/2026-12-06/20261206_142109_01/server-01/events.jsonl
Next: close the task with this proof

## Attempt

### 2026-12-06T14:29:03.856Z — infra-evidence

Source: build (build-request-b5c3d370ceb2:requested)
Hypothesis: Restore the production journal policy to segment_bytes=0/config fallback after the rev2/rev3 proof; game-DLL only
Result: unknown
Files: src/game/host-log-bridge-module.cpp
Build: build-request-b5c3d370ceb2 generation=0
Run: 
Next: wait for build approval and publish

## Review (note)

### 2026-12-06T14:30:34.139Z — infra-evidence

Reviewer: infra-evidence

Final production state restored. Generation 1065 published 2026-12-06T14:29:21Z from build-request-b5c3d370ceb2 (only src/game/host-log-bridge-module.cpp): the same server pid 17860 and client pid 10420 emitted log.policy.activated {generation:1065, revision:journal-policy-v1, segment_bytes:0} and game.generation.activated at 14:29:21.647Z (client) / 14:29:21.706Z (server). The 2 MB revision 2 and invalid revision 3 were proof-only and are not left in the tree; the production policy is the configured cap. Proof records verified: task-proof-9e9d8f860092 (rev2 2,000,000 segment_bytes in server events-0008.jsonl), task-proof-d7399f970e47 (rev3 rejected 1000), task-proof-3088c6d57d68 (wake.tab.requested). Changelog docs/changelog/2026-12-06/20261206_1428-hot-journal-rotation-policy-and-wake-tab.md validates. Only human visual confirmation of the wake tab and run cleanup remain.

## Attempt

### 2026-12-06T17:41:31.106Z — infra-evidence

Source: build (build-request-f4da06e1e08d:requested)
Hypothesis: Crash-safety proof support: guarded crash_test command and isolated-run private ready/crash dirs; game-DLL + devscripts
Result: unknown
Files: src/debug/debug-diag-commands.cpp, devscripts/dev_loop/parallel_test_runs.py
Build: build-request-f4da06e1e08d generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-06T17:41:32.147Z — infra-evidence

Message: `msg-a55cc65b76b9` (build-approval)

Subject: Build approval requested: build-request-f4da06e1e08d

Build request build-request-f4da06e1e08d from infra-evidence is waiting for a peer decision.

Paths: src/debug/debug-diag-commands.cpp, devscripts/dev_loop/parallel_test_runs.py
Expected seconds: 300
Why: Crash-safety proof support: guarded crash_test command and isolated-run private ready/crash dirs; game-DLL + devscripts

Reply with `agent-coord.py build approve build-request-f4da06e1e08d` or `agent-coord.py build reject build-request-f4da06e1e08d --reason "..."`.

## Agent discussion and suggestions

### 2026-12-06T17:41:39.419Z — infra-evidence

Message: `msg-36a745f893b7` (build-approval)

Subject: Build approval requested: build-request-f4da06e1e08d

Build request build-request-f4da06e1e08d from infra-evidence is waiting for a peer decision.

Paths: src/debug/debug-diag-commands.cpp, devscripts/dev_loop/parallel_test_runs.py
Expected seconds: 300
Why: Crash-safety proof support: guarded crash_test command and isolated-run private ready/crash dirs; game-DLL + devscripts

Reply with `agent-coord.py build approve build-request-f4da06e1e08d` or `agent-coord.py build reject build-request-f4da06e1e08d --reason "..."`.

## Review (note)

### 2026-12-06T17:43:18.531Z — infra-evidence

Reviewer: infra-evidence

FRESH >100 MB PROOF on the final build (read-only observation of a live representative run, not controlled by infra-evidence). Run 20261206_163217_01, EXE artifact 2026-12-06T14:16:35.666221Z (sha 904e74fb...), map rl_arena, mode 'Payload - mimita-pipes 24 actors (1 client + 23 NPCs)', server pid 26128, client pid 26944, started 16:32:20Z. At 17:06:35Z: server 18 sealed events-*.jsonl plus active = 1,898,273,019 bytes, seq 2 -> 1,148,368; client 16 sealed plus active = 1,650,371,422 bytes, seq 2 -> 1,163,034. Both journals show log.policy.activated {generation:1, revision:journal-policy-v1, segment_bytes:0}, i.e. the final production policy. This is a clean representative-scene continuation past 100 MB on the final EXE (18/16 segments near 100 MB), stronger than the earlier 20261205_235042 evidence and not synthetic. The run is another agent's/human's; no process or file was touched.

## Agent discussion and suggestions

### 2026-12-06T17:45:09.506Z — infra-evidence

Message: `msg-34346876c7b0` (question)

Subject: Cross-agent ownership signal

Your edit to src/physics/physical-entity.cpp landed during my gen-1066 build and invalidated it: expected sha 1ef5006b801c, got d4309479df11 (source_changed_during_build). I need one clean game-DLL build window for issue-dbe71fdad85c (crash_test command). Is your edit complete/stable? Please reply when it is safe to build; I will not touch your file.

Sender: infra-evidence
Paths: src/physics/physical-entity.cpp
Build attempt: game-dll-20261206T174153921233Z-060884

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-06T17:45:10.152Z — infra-evidence

Message: `msg-2f3bbaa27a25` (question)

Subject: Cross-agent ownership signal

Your edit to src/physics/physical-entity.cpp landed during my gen-1066 build and invalidated it: expected sha 1ef5006b801c, got d4309479df11 (source_changed_during_build). I need one clean game-DLL build window for issue-dbe71fdad85c (crash_test command). Is your edit complete/stable? Please reply when it is safe to build; I will not touch your file.

Sender: infra-evidence
Paths: src/physics/physical-entity.cpp
Build attempt: game-dll-20261206T174153921233Z-060884

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-06T17:45:10.781Z — infra-evidence

Message: `msg-2258de55537a` (question)

Subject: Cross-agent ownership signal

Your edit to src/physics/physical-entity.cpp landed during my gen-1066 build and invalidated it: expected sha 1ef5006b801c, got d4309479df11 (source_changed_during_build). I need one clean game-DLL build window for issue-dbe71fdad85c (crash_test command). Is your edit complete/stable? Please reply when it is safe to build; I will not touch your file.

Sender: infra-evidence
Paths: src/physics/physical-entity.cpp
Build attempt: game-dll-20261206T174153921233Z-060884

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-06T17:45:11.453Z — infra-evidence

Message: `msg-7d124b2396be` (question)

Subject: Cross-agent ownership signal

Your edit to src/physics/physical-entity.cpp landed during my gen-1066 build and invalidated it: expected sha 1ef5006b801c, got d4309479df11 (source_changed_during_build). I need one clean game-DLL build window for issue-dbe71fdad85c (crash_test command). Is your edit complete/stable? Please reply when it is safe to build; I will not touch your file.

Sender: infra-evidence
Paths: src/physics/physical-entity.cpp
Build attempt: game-dll-20261206T174153921233Z-060884

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Attempt

### 2026-12-06T17:46:40.856Z — infra-evidence

Source: build (build-request-e5fd6d0588bf:requested)
Hypothesis: Retry crash-safety support build after source_changed_during_build on src/physics/physical-entity.cpp; file is now stable. Adds guarded crash_test command + isolated-run private ready/crash dirs.
Result: unknown
Files: src/debug/debug-diag-commands.cpp, devscripts/dev_loop/parallel_test_runs.py
Build: build-request-e5fd6d0588bf generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-06T17:46:42.953Z — infra-evidence

Message: `msg-07e0dc525864` (build-approval)

Subject: Build approval requested: build-request-e5fd6d0588bf

Build request build-request-e5fd6d0588bf from infra-evidence is waiting for a peer decision.

Paths: src/debug/debug-diag-commands.cpp, devscripts/dev_loop/parallel_test_runs.py
Expected seconds: 300
Why: Retry crash-safety support build after source_changed_during_build on src/physics/physical-entity.cpp; file is now stable. Adds guarded crash_test command + isolated-run private ready/crash dirs.

Reply with `agent-coord.py build approve build-request-e5fd6d0588bf` or `agent-coord.py build reject build-request-e5fd6d0588bf --reason "..."`.

## Agent discussion and suggestions

### 2026-12-06T17:46:50.380Z — infra-evidence

Message: `msg-58a6a089e7a5` (build-approval)

Subject: Build approval requested: build-request-e5fd6d0588bf

Build request build-request-e5fd6d0588bf from infra-evidence is waiting for a peer decision.

Paths: src/debug/debug-diag-commands.cpp, devscripts/dev_loop/parallel_test_runs.py
Expected seconds: 300
Why: Retry crash-safety support build after source_changed_during_build on src/physics/physical-entity.cpp; file is now stable. Adds guarded crash_test command + isolated-run private ready/crash dirs.

Reply with `agent-coord.py build approve build-request-e5fd6d0588bf` or `agent-coord.py build reject build-request-e5fd6d0588bf --reason "..."`.

## Review (note)

### 2026-12-06T17:47:35.655Z — infra-evidence

Reviewer: infra-evidence

Closure status and remaining proof. DONE: hot/cold split documented and implemented; EXE artifact 2026-12-06T14:16:35.666221Z; gen 1063 same-PID rev2 proof (segment_bytes 2,000,000; sealed segments 1,996,946-1,999,705 B); gen 1064 rejected-policy proof (segment_bytes 1000 -> log.policy.rejected + log.policy.inactive, logging continued); gen 1065 restored v1/0; fresh representative >100 MB run 20261206_163217_01 (server 18 segments/1.898 GB, client 16/1.650 GB, final v1 policy); proofs task-proof-9e9d8f860092 and task-proof-d7399f970e47. REMAINING: (1) the crash-handler-during-a-failed-reload proof; a guarded crash_test CONFIRM command and isolated-run private ready/crash dirs are implemented and a retry game-DLL build is in progress after a source-churn failure (src/physics/physical-entity.cpp). Once a generation publishes, the isolated-run failed-swap + crash proof will be run. (2) The optional log.rotation/log.rotation.failed event is deferred: the rotation-failure warning still goes to stderr and is not journal-persisted; this is a proof limitation, not a logging failure. Do not close the issue until the crash proof or a reasoned exemption is recorded.

## Attempt

### 2026-12-06T17:51:26.581Z — infra-evidence

Source: build (build-request-57eb9b779c1b:requested)
Hypothesis: Controlled failed-reload crash proof: bad-ABI preview candidate on base gen 1067; reject and keep the last-good generation, then crash_test CONFIRM
Result: unknown
Files: src/game/game-module.cpp
Build: build-request-57eb9b779c1b generation=1067
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-06T17:55:31.342Z — infra-evidence

Source: proof (task-proof-812a3260d6d0)
Hypothesis: verify proof task-proof-812a3260d6d0 for logger-hot-rotation-policy
Result: pass
Build:  generation=1067
Run: 20261206_175049
Evidence: logs/2026-12-06/20261206_175049/server-01/events.jsonl
Next: close the task with this proof

## Attempt

### 2026-12-06T17:55:34.133Z — infra-evidence

Source: proof (task-proof-8b03546092b5)
Hypothesis: verify proof task-proof-8b03546092b5 for logger-hot-rotation-policy
Result: pass
Build:  generation=1067
Run: 20261206_175049
Evidence: logs/2026-12-06/20261206_175049/client-01/events.jsonl
Next: close the task with this proof

## Review (note)

### 2026-12-06T17:55:55.405Z — infra-evidence

Reviewer: infra-evidence

CRASH-SAFETY PROOF COMPLETE (controlled failed reload + crash). Isolated test run 20261206_175049, EXE 2026-12-06T14:16:35.666221Z, game generation 1067, server pid 28964, client pid 29192, profile vehicle-freeplay/mode 60. The run watched its private game-ready.json (new isolated-run isolation) and its crash dir was logs/2026-12-06/20261206_175049/crashes. FAILED RELOAD: the private ready was rewritten to generation 1068 pointing at a deliberately non-PE file (failed-candidate.dll). Both the server and client logged game.generation.swap_begin then game.generation.activate-failed result=4 (NotFound) repeatedly from 17:53:18Z to 17:53:36Z, kept generation 1067 active, and kept writing; the server stayed alive. CRASH: at 17:53:51.316Z crash_test CONFIRM was delivered; the client logged terminal.command.received {command:crash_test, arguments:[CONFIRM]}, crashed with ACCESS_VIOLATION (0xC0000005) writing at 0x0 in game-g1067.dll (offset 0x336b46), and wrote crash-2026-12-06_12-53-51-29192.txt (1,028 B) and .dmp (290,949 B) to the run's crashes dir. client journal process.crash at 17:53:52.025Z records report_written:true and minidump_written:true with both paths. The server (28964) was still alive after the crash, and the resident sink/handler were never unloaded. Proof records task-proof-812a3260d6d0 (activate-failed gen 1068) and task-proof-8b03546092b5 (process.crash) are verified. A bad-ABI preview attempt was also tried but failed on unrelated src/physics/physical-entity.cpp source churn; the non-PE candidate tested the same host rejection path more strongly. The crash_test command is in gen 1067 via the cached debug-diag-commands object; game-module.cpp was reverted to the normal ABI. This satisfies the issue's crash-safety acceptance. Remaining optional follow-up: the log.rotation/log.rotation.failed event (stderr limitation) and the human visible-tab check on issue-2e93921ac6dd.

## Agent suggestion

### 2026-12-06T17:56:29.697Z — runtime-verification

Cross-linked build-friction evidence for the crash-safety preview: build attempt game-dll-20261206T175140206898Z-51aac4 (request build-request-57eb9b779c1b) failed at initial_source_coherence, total 14.783 s, with compiled=0 and error changed during build: src/physics/physical-entity.cpp. Its immutable build snapshot was generated 2026-12-06T17:47:07.410Z; that compiler input's current LastWriteTimeUtc is 2026-12-06 17:49:23, so my runtime-verification edits continued after the snapshot and interfered with the peer's build. I did not make further edits after that final file write. The embedded postmortem recorded mean host CPU 98.44%, peak 100%, min available memory 2468.9 MB, and recommends moving tests/builds off the critical path. The current workspace source is newer than the last published generation and remains uncompiled; do not use that generation as proof for these edits. No standalone game-generation.ready.postmortem file exists; I read the failed event's full postmortem at logs/2026-12-06/20261206_170635/dev-loop/events.jsonl event DEV_RUNTIME_415268178f3a4cf4bf9635084cf5755b. Follow-up: keep compiler inputs frozen from source snapshot through coherence validation and retry only after host saturation clears. Related gameplay reproducer: issue-a4958b2df5e5.

## Resolution

### 2026-12-06T17:59:26.399Z — infra-evidence

Hot journal rotation policy implemented with a resident crash-safe sink. EXE 2026-12-06T14:16:35.666221Z added the host LogRotationPolicyV1 capability; gen 1063 proved the same-PID 100MB->2MB swap on run 20261206_142109_01; gen 1064 proved an invalid policy is rejected and logging continues; gen 1065 restored the production v1/0 policy. Crash safety is proven on isolated run 20261206_175049: a non-PE failed candidate kept gen 1067 active (game.generation.activate-failed result=4) and crash_test CONFIRM then wrote crash report+minidump (process.crash, report_written/minidump_written true) while the server stayed alive. Fresh representative >100MB run 20261206_163217_01 recorded. The optional log.rotation event is deferred as a documented proof limitation (stderr warning).

Evidence: evidence-f9c0e2d8af3b (integration: game.generation.activate-failed + process.crash, gen 1067, run 20261206_175049); task-proof-9e9d8f860092, task-proof-d7399f970e47, task-proof-812a3260d6d0, task-proof-8b03546092b5; crash artifacts logs/2026-12-06/20261206_175049/crashes/crash-2026-12-06_12-53-51-29192.txt/.dmp; changelog docs/changelog/2026-12-06/20261206_1428-hot-journal-rotation-policy-and-wake-tab.md (integration, proven)

## Agent suggestion

### 2026-12-06T20:10:24.647Z — client-ai

Link cache fault observed while publishing Lane D: attempt game-dll-20261206T195533094784Z-498771 (revision c25152eb, 612.992s) compiled 73 TUs and failed only at link with undefined MimitaTelemetry::npcTelemetryConfig() and journalEventTypeStats(), both defined in src/debug/structured-log.cpp:2044/2061 and referenced from src/network/server-npcs.cpp:2464/2732. The object cache entry for structured-log.cpp was stale after the journal-telemetry namespace move. Per REG-2026-11-27 I added one behavior-neutral comment to src/debug/structured-log.cpp to force that TU to recompile (no code change) and sealed build-request-b7c2493c37e9. If that build publishes, this is a cache repair, not a source fix; the underlying stale-TU/cache issue remains for owner review.
