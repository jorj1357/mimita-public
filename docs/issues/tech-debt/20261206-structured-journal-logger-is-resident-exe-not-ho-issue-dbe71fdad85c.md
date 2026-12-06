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
