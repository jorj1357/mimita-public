# issue-6e08d89b55e3: Wait-issue reason field stores raw truncated worker output

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Occurrence

### 2026-11-23T16:39:39.148Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-11-23T16:00:36.698Z (issue-ec790f30f5ad): evidence.reason is still a mid-JSON tail, ":47031.862,"build_attempt_id":"game-dll-20261123T160037032706Z-485a05",... }". It is the last 240 chars of the [GAME_FILE] module-identity-provider translation-unit row that set game_build_detail (dev-loop.py:3112/3142), not a readable stage summary. Confirms the same defect on a 2026-11-23 wait.

Evidence: {"issue": "issue-ec790f30f5ad", "reason_tail": ":47031.862,\"build_attempt_id\":\"game-dll-20261123T160037032706Z-485a05\"", "source": "devscripts/dev-loop.py _record_game_build_output detail=line.rstrip()[-240:]", "source_row": "module-identity-provider translation_unit.completed", "wait_id": "game-dll-build:2026-11-23T16:00:36.698Z"}

## Occurrence

### 2026-11-23T17:33:28.095Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-11-23T16:54:31.578Z (issue-3d02ab0de320): evidence.reason is again a mid-JSON tail: `9849.915,"build_attempt_id":"game-dll-20261123T165431661826Z-6c221c",...,"record_overhead_ms":4.976}`. It is the last 240 chars of the [GAME_FILE] server-physical-contact-actors.cpp row that set game_build_detail (dev-loop.py:3112/3142), not a readable stage summary. Build itself succeeded as generation 565 in 90.92s.

Evidence: {"build_attempt_id": "game-dll-20261123T165431661826Z-6c221c", "issue": "issue-3d02ab0de320", "reason_tail": "9849.915,\"build_attempt_id\":\"game-dll-20261123T165431661826Z-6c221c\"", "source": "devscripts/dev-loop.py _record_game_build_output detail=line.rstrip()[-240:]", "source_row": "server-physical-contact-actors.cpp translation_unit.completed", "wait_id": "game-dll-build:2026-11-23T16:54:31.578Z"}

## Occurrence

### 2026-11-24T04:17:13.659Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-11-24T03:30:57.098Z (issue-456061c38a8c): evidence.reason is again a mid-JSON tail, not a readable stage summary: 'CFG cleanup\",\"raw\":\"tree CFG cleanup : 0.24 ( 1%) 77k ( 0%)... \"truncated\":true},\"progress_write_ms\":4.341,\"record_overhead_ms\":4.894}'. It is the last 240 chars of the [GAME_FILE] translation_unit.completed row that set game_build_detail (dev-loop.py:3892 reason=self.game_build_detail), same defect as the two 2026-11-23 occurrences. The build attempt itself failed at changed_source_preflight (src/ragdoll/ragdoll-mode.cpp).

Evidence: {"build_attempt_id": "game-dll-20261124T033057531530Z-a2c134", "issue": "issue-456061c38a8c", "journal": "logs/2026-11-24/20261124_022440_01/dev-loop/events.jsonl line 90", "reason_tail": "ggc\":{\"value\":77.0,\"unit\":\"k\"...\",\"record_overhead_ms\":4.894}", "source": "devscripts/dev-loop.py:3892 reason=self.game_build_detail (last 240 chars of raw worker output)", "wait_id": "game-dll-build:2026-11-24T03:30:57.098Z"}

## Occurrence

### 2026-11-24T08:39:19.714Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-11-24T07:37:44.064Z (issue-8bdc83a5708d): evidence.reason is again a mid-JSON tail, not a readable stage summary: ':50296.649,"build_attempt_id":"game-dll-20261124T073744074582Z-faf01b","source_generation":8,"generation":586,"revision":"69a02bd6...","progress_write_ms":3.63,"record_overhead_ms":4.275}'. It is the last 240 chars of the translation_unit.completed row for build/game/generation-586/module-identity-provider.cpp at wall_time 2026-11-24T07:38:34.477Z (.dev/build-timings/game-dll-20261124T073744074582Z-faf01b.jsonl line 768), set by dev-loop.py:3112 detail=line.rstrip()[-240:] and read at dev-loop.py:3892 reason=self.game_build_detail. Same defect as the three prior occurrences. The build itself succeeded as generation 586 in 136.2s.

Evidence: {"build_attempt_id": "game-dll-20261124T073744074582Z-faf01b", "generation": 586, "issue": "issue-8bdc83a5708d", "reason_tail": ":50296.649,\"build_attempt_id\":\"game-dll-20261124T073744074582Z-faf01b\"", "source": "devscripts/dev-loop.py:3112 _record_game_build_output detail=line.rstrip()[-240:]; dev-loop.py:3892 reason", "source_row": "translation_unit.completed build/game/generation-586/module-identity-provider.cpp wall_time=2026-11-24T07:38:34.477Z", "wait_id": "game-dll-build:2026-11-24T07:37:44.064Z"}

## Agent suggestion

### 2026-11-24T12:35:58.751Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-11-24T10:36:51.643Z (issue-8576955c4fb5): evidence.reason is again a mid-JSON tail, not a readable stage summary: ncremental\",\"raw\":\"tree SSA incremental ... progress_write_ms\":3.389,\"record_overhead_ms\":4.062}. It is the last 240 chars of a game-build worker line that set game_build_detail, read at dev-loop.py reason=self.game_build_detail. Same defect as the prior occurrences. The build attempt game-dll-20261124T103652183287Z-745ef3 succeeded as generation 590 in 989.864s.

## Occurrence

### 2026-11-24T19:41:15.127Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-11-24T19:08:17.245Z (issue-f15a2daf6c16): evidence.reason is again a mid-JSON tail, not a readable stage summary: '9932.729,"build_attempt_id":"game-dll-20261124T190817284712Z-0003b3","source_generation":28,"generation":602,"revision":"1f89e048...","progress_write_ms":4.235,"record_overhead_ms":4.915}'. It is the last 240 chars of a game-build worker line, set by dev-loop.py:3112/3142 detail=line.rstrip()[-240:] and read at dev-loop.py:3892 reason=self.game_build_detail. Same defect as the prior occurrences. The attempt itself failed at compile (src/vehicles/vehicle-system.cpp:700 collisionHalf undeclared); generation 606 later built cleanly.

Evidence: {"build_attempt_id": "game-dll-20261124T190817284712Z-0003b3", "issue": "issue-f15a2daf6c16", "journal": "logs/2026-11-24/20261124_170535/dev-loop/events.jsonl", "over_budget_wall_time": "2026-11-24T19:09:19.574Z", "reason_tail": "9932.729,\"build_attempt_id\":\"game-dll-20261124T190817284712Z-0003b3\"", "source": "devscripts/dev-loop.py:3112/3142 _record_game_build_output detail=line.rstrip()[-240:]; dev-loop.py:3892 reason", "wait_id": "game-dll-build:2026-11-24T19:08:17.245Z"}

## Occurrence

### 2026-11-24T20:08:00.199Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-11-24T19:41:25.941Z (issue-536424f63590): evidence.reason is again a mid-JSON tail, not a readable stage summary: '5213.615,"build_attempt_id":"game-dll-20261124T194125987951Z-4d7bb0","source_generation":48,"generation":609,"revision":"d9578a88...","progress_write_ms":4.299,"record_overhead_ms":4.849}'. It is the last 240 chars of a game-build worker row, set by dev-loop.py:3112/3142 detail=line.rstrip()[-240:] and read at dev-loop.py:3892 reason=self.game_build_detail. Same defect as the prior occurrences. The attempt itself succeeded as generation 609 in 801.055s (src/entities/player.h fanout 233; 234 TUs compiled). Journal logs/2026-11-24/20261124_192708/dev-loop/events.jsonl dev-loop.wait.over_budget wall_time 2026-11-24T19:42:45.433Z.

Evidence: {"build_attempt_id": "game-dll-20261124T194125987951Z-4d7bb0", "changed_header": "src/entities/player.h", "generation": 609, "header_fanout": 233, "issue": "issue-536424f63590", "journal": "logs/2026-11-24/20261124_192708/dev-loop/events.jsonl", "over_budget_wall_time": "2026-11-24T19:42:45.433Z", "reason_tail": "5213.615,\"build_attempt_id\":\"game-dll-20261124T194125987951Z-4d7bb0\"", "source": "devscripts/dev-loop.py:3112/3142 _record_game_build_output detail=line.rstrip()[-240:]; dev-loop.py:3892 reason", "total_seconds": 801.055, "wait_id": "game-dll-build:2026-11-24T19:41:25.941Z"}

## Occurrence

### 2026-11-24T20:26:46.133Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-11-24T20:06:49.528Z (issue-b18b7d8cf193): evidence.reason is again a mid-JSON tail, ':3962.592,"build_attempt_id":"game-dll-20261124T200649543312Z-74e74d","source_generation":10,"generation":613,"revision":"fd7a1a99...","progress_write_ms":4.092,"record_overhead_ms":4.799}'. It is the last 240 chars of the [GAME_FILE] translation_unit.completed row that set game_build_detail (dev-loop.py:3112/3142 detail=line.rstrip()[-240:]), read at dev-loop.py:3892 reason=self.game_build_detail. Same defect as the prior occurrences. The attempt game-dll-20261124T200649543312Z-74e74d itself failed at link (undefined MimitaNet::mp* symbols) after 107.111s.

Evidence: {"build_attempt_id": "game-dll-20261124T200649543312Z-74e74d", "generation": 613, "issue": "issue-b18b7d8cf193", "outcome": "failed_phase_link", "reason_tail": ":3962.592,\"build_attempt_id\":\"game-dll-20261124T200649543312Z-74e74d\"", "source": "devscripts/dev-loop.py:3112/3142 _record_game_build_output detail=line.rstrip()[-240:]; dev-loop.py:3892 reason", "source_row": "translation_unit.completed changed path src/entities/player-render.cpp", "summary": ".dev/build-timings/game-dll-20261124T200649543312Z-74e74d.json", "total_seconds": 107.111, "wait_id": "game-dll-build:2026-11-24T20:06:49.528Z"}

## Occurrence

### 2026-11-24T20:48:12.376Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-11-24T20:00:45.963Z (issue-a4eea8fe2246): evidence.reason is again a mid-JSON worker-row tail, not a readable stage summary: ':51674.542,"build_attempt_id":"game-dll-20261124T200045986936Z-3f16b3","source_generation":9,"generation":611,"revision":"d624e3bd1f8425733ccfb674a45cf149f22f9ffd73d054450a8ae1703ba70911","progress_write_ms":3.415,"record_overhead_ms":3.99}'. It is set by dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] and read at check_wait_budget() reason=self.game_build_detail. Same defect as prior occurrences. The attempt game-dll-20261124T200045986936Z-3f16b3 compiled 34 TUs and failed at src/entities/player-render.cpp:634.

Evidence: {"build_attempt_id": "game-dll-20261124T200045986936Z-3f16b3", "issue": "issue-a4eea8fe2246", "reason_tail": ":51674.542,\"build_attempt_id\":\"game-dll-20261124T200045986936Z-3f16b3\",\"source_generation\":9,\"generation\":611,\"revision\":\"d624e3bd1f8425733ccfb674a45cf149f22f9ffd73d054450a8ae1703ba70911\",\"progress_write_ms\":3.415,\"record_overhead_ms\":3.99}", "source": "devscripts/dev-loop.py _record_game_build_output detail=line.rstrip()[-240:]; check_wait_budget reason=self.game_build_detail", "wait_id": "game-dll-build:2026-11-24T20:00:45.963Z"}

## Occurrence

### 2026-11-24T21:29:39.096Z — build-wait-reviewer

Recurrence 2026-11-24T20:19:59Z wait (issue-7ef5043ce95c): evidence.reason for attempt game-dll-20261124T201959398000Z-aa0b47 is the mid-JSON tail '4158.436,"build_attempt_id":"game-dll-20261124T201959398000Z-aa0b47","source_generation":16,"generation":616,...,"record_overhead_ms":4.454}' instead of a readable [GAME BUILD] summary. The same worker window journaled a readable [GAME BUILD] reason for the later 20:55:04 wait, so the corruption depends on which worker line last set game_build_detail.

Evidence: {"build_attempt_id": "game-dll-20261124T201959398000Z-aa0b47", "issue": "issue-7ef5043ce95c", "wait_id": "game-dll-build:2026-11-24T20:19:59.371Z"}

## Occurrence

### 2026-11-25T02:36:53.823Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-11-25T02:11:23.680Z (issue-0612aaee5a6e): evidence.reason is again the last 240 chars of a [GAME_FILE] translation-unit row, not a readable stage summary: '8273.352,"build_attempt_id":"game-dll-20261125T021123740140Z-5e8bdb","source_generation":67,"generation":633,"revision":"2f19b1b5...","progress_write_ms":3.674,"record_overhead_ms":4.489}'. It matches the module-identity-provider translation_unit.completed row at 2026-11-25T02:12:12.069Z (elapsed_ms 48273.352), set by dev-loop.py:3112/3142 detail=line.rstrip()[-240:] and read at dev-loop.py:3892 reason=self.game_build_detail. Same defect as prior occurrences. The waited-on attempt then failed at worker_supervised reason=timeout (300 s) at 02:16:32.288Z; the next attempt published generation 634 in 180.66 s.

Evidence: {"build_attempt_id": "game-dll-20261125T021123740140Z-5e8bdb", "issue": "issue-0612aaee5a6e", "journal": "logs/2026-11-24/20261124_221014/dev-loop/events.jsonl", "over_budget_wall_time": "2026-11-25T02:12:41.013Z", "reason_tail": "8273.352,\"build_attempt_id\":\"game-dll-20261125T021123740140Z-5e8bdb\"", "source": "devscripts/dev-loop.py:3112/3142 _record_game_build_output detail=line.rstrip()[-240:]; dev-loop.py:3892 reason", "source_row": "module-identity-provider translation_unit.completed at 2026-11-25T02:12:12.069Z", "wait_id": "game-dll-build:2026-11-25T02:11:23.680Z"}

## Agent suggestion

### 2026-11-25T06:11:06.017Z — build-wait-reviewer

Occurrence 2026-11-25T05:46:30.064Z (issue-9c1fc3e3e668, attempt game-dll-20261125T054630085917Z-48e192): evidence.reason is still an unreadable mid-JSON tail beginning 'struction... "raw":"tree CFG construction ...' and ending with "progress_write_ms":4.459,"record_overhead_ms":5.283. This is the same trailing-worker-output defect. Reviewer build-wait-reviewer; no fix claimed.

## Agent suggestion

### 2026-11-25T21:36:44.100Z — build-wait-reviewer

New confirming occurrence (2026-11-25T21:3xZ, review of issue-2e5c794199f1). wait_id game-dll-build:2026-11-25T21:00:55.639Z, elapsed 60.633s. evidence.reason is a mid-JSON tail of a [GAME_FILE] ftime report (ends "truncated":true},"progress_write_ms":58.898,"record_overhead_ms":60.151}). The most recent worker line at the budget check was the translation_unit.completed ftime payload for src/input/gamepad-input.cpp (38.744s) under attempt game-dll-20261125T210055875592Z-33009d (generation 646). Confirms this issue's root cause (_record_game_build_output detail=line.rstrip()[-240:]). The build succeeded (exit 0, gen 646); only the reason is unreadable. Read-only; no fix claimed.

## Agent suggestion

### 2026-11-25T22:05:29.657Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-11-25T21:45:58.563Z (issue-63ec094b8859, run 20261125_212905): evidence.reason is again a mid-JSON tail, not a readable stage summary: :57765.0,"build_attempt_id":"game-dll-20261125T214558738291Z-806cc2","source_generation":25,"generation":650,"revision":"5d18bf5a...","progress_write_ms":6.234,"record_overhead_ms":6.828. It matches the translation_unit.completed identity-provider row that set game_build_detail (dev-loop.py:3112/3142 detail=line.rstrip()[-240:]), read at the wait arm dev-loop.py:~3892 reason=self.game_build_detail. The waited-on attempt failed worker_timeout at 309.344s; the retry published generation 651 in 84.812s. Same defect as prior occurrences; no source edit made.

## Agent suggestion

### 2026-11-25T22:32:59.809Z — build-wait-reviewer

Occurrence (wait game-dll-build:2026-11-25T21:53:31.363Z, run 20261125_212905): recorded reason is exactly a mid-JSON tail, "9906.0,""build_attempt_id"":""game-dll-20261125T215331554351Z-19bd08"",...". Confirms game_build_detail is the last 240 chars of the raw [GAME_FILE] worker line (dev-loop.py:3112 detail=line.rstrip()[-240:]; 3142 game_build_detail=detail) and is copied verbatim into the wait reason (dev-loop.py:3892). Reviewer: build-wait-reviewer.

## Occurrence

### 2026-11-26T00:03:55.923Z — build-wait-reviewer

Wait `game-dll-build:2026-11-25T23:04:23.764Z` (build attempt game-dll-20261125T230423811208Z-c638b8, run 20261125_221046) again stored reason as a mid-JSON tail starting with `:59141.0,`. Confirmed on issue-4ab3b491ad6c and again on issue-6d572fc03e97 (reason starts `:67515.0,`). The unchanged source is dev-loop.py:_record_game_build_output `detail = line.rstrip()[-240:]`; the last worker line was a [GAME_FILE]/[GAME_STAGE] JSON payload. Occurrence count now 2 new today (23:04 and 23:50 UTC). No duplicate issue filed.

Evidence: {"reason_prefixes": [":59141.0,", ":67515.0,"], "wait_ids": ["game-dll-build:2026-11-25T23:04:23.764Z", "game-dll-build:2026-11-25T23:50:11.848Z"]}

## Agent suggestion

### 2026-11-26T01:09:21.087Z — build-wait-reviewer

Third same-day occurrence on wait game-dll-build:2026-11-26T00:29:50.339Z (issue-4a0450674f5f, attempt game-dll-20261126T002950581148Z-fff09d, run 20261126_002257): evidence.reason is again a mid-JSON tail starting ":52563.0,". Same unchanged source path dev-loop.py:_record_game_build_output detail=line.rstrip()[-240:]. The wait record now also shows build_id=2026-11-26T00:06:41.220046Z and generation=null instead of the attempt/gen 660, so this record also loses build identity in the snapshot. Evidence appended in the 01:06Z review on issue-4a0450674f5f; no duplicate issue filed.

## Occurrence

### 2026-11-26T01:39:32.531Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-11-26T00:55:56.696Z (issue-ac23ab33d184; attempt game-dll-20261126T005556909723Z-fa8154). evidence.reason is still the last 240 characters of a [GAME_FILE] row, starting `s":57328.0,` and ending with progress_write_ms/record_overhead_ms. It still embeds the in-flight attempt id and generation 662, but it is not a readable stage summary. Source unchanged: dev-loop.py:3112 `detail = line.rstrip()[-240:]`, assigned at dev-loop.py:3142, read at dev-loop.py:3892. Same-truncation sibling observation: dev-loop.wait.reviewer-wake's launch_result (build_friction.py:250, `launched.stdout.strip()[-2000:]`) also recorded a mid-JSON/prompt fragment for this wait instead of a structured launch result. Owner may decide whether that belongs in this issue's acceptance. No duplicate issue filed.

Evidence: {"build_attempt_id": "game-dll-20261126T005556909723Z-fa8154", "issue": "issue-ac23ab33d184", "journal": "logs/2026-11-26/20261126_005302/dev-loop/events.jsonl", "reason_prefix": "s\":57328.0,", "sibling": "devscripts/build_friction.py:250 launch_result=stdout[-2000:]", "source": "devscripts/dev-loop.py:3112,3142,3892", "wait_id": "game-dll-build:2026-11-26T00:55:56.696Z"}

## Agent suggestion

### 2026-11-26T15:53:41.232Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-11-26T15:41:17.898Z (issue-ab0d4daf980a; attempt game-dll-20261126T154118055873Z-1d5285, generation 690, run 20261126_145549; journal logs/2026-11-26/20261126_145549/dev-loop/events.jsonl). evidence.reason is the same mid-JSON tail starting ':57547.0,' and ending with 'progress_write_ms:6.898, record_overhead_ms:7.611'. It matches the [GAME_FILE] translation_unit.completed row for src/network/community-match-client.cpp at wall 15:42:15.831Z (elapsed_ms 57547.0), which was the last worker line to set game_build_detail (dev-loop.py:3112 detail=line.rstrip()[-240:], assigned :3142, read :3892). Same defect; no duplicate issue filed. The waited-on attempt then failed at compile in src/vehicles/vehicle-system.cpp:1322 (shared_ptr to raw VehicleProfile*), 74.172s total. The record also shows the related stale identity: build_id=2026-11-26T06:10:41.962780Z (EXE artifact id via self.latest_build) and generation=688 (previous publish) instead of the in-flight generation 690, and it carried no run_id.

## Agent suggestion

### 2026-11-26T17:25:37.181Z — build-wait-reviewer

Occurrence 2026-11-26 gen 698 / issue-4fb7a24c54b0: the over-budget wait evidence reason was `"s":57812.0,"build_attempt_id":"game-dll-20261126T165624137995Z-32c560","source_generation":20,...` - the tail of the last worker output line. Root: dev-loop.py:3112 sets detail = line.rstrip()[-240:] and dev-loop.py:3892 stores it as reason. The actual phase (compile 140.3s, 64 TUs, max TU 57.3s) is not readable from the record; the attempt id survived only because it fell inside the last 240 chars. Journal logs/2026-11-26/20261126_165201/dev-loop/events.jsonl:128; timings .dev/build-timings/game-dll-20261126T165624137995Z-32c560.json.

## Agent suggestion

### 2026-11-26T23:11:55.158Z — build-wait-reviewer

Occurrence 2026-11-26T22:39Z (wait game-dll-build:2026-11-26T22:38:08.169Z, attempt game-dll-20261126T223808304994Z-2d57e6, run 20261126_201711). The wait issue reason field is again a raw truncated worker-output tail rather than readable context: `:24828.0,build_attempt_id:game-dll-20261126T223808304994Z-2d57e6,source_generation:7,generation:731,revision:4633798b...,progress_write_ms:6.061,record_overhead_ms:7.005}`. In this occurrence the fragment happens to embed the true attempt id, generation, and revision (so identity is recoverable by luck), but it starts mid-value and is not human-readable. Journal: logs/2026-11-26/20261126_201711/dev-loop/events.jsonl. Observed; fix remains owned here.

## Agent suggestion

### 2026-11-27T04:11:24.733Z — build-wait-reviewer

Occurrence 2026-11-27T03:48:13.916Z (wait game-dll-build:2026-11-27T03:46:49.521Z, wait issue issue-f36679f4ba95, attempt game-dll-20261127T034649716100Z-80c771, run 20261127_032430): evidence.reason is again a mid-JSON tail, not a readable stage summary - it starts `59485.0,"build_attempt_id":...` and ends `..."progress_write_ms":18.099,"record_overhead_ms":18.723}`. It is the tail of the dev-loop.game-build.file row for src/network/multiplayer-reconcile.cpp at wall 03:47:49.421Z (elapsed_ms 59485.0), set by dev-loop.py detail=line.rstrip()[-240:] and read as the wait reason. Same occurrence also carries the stale identity: evidence.build_id=2026-11-27T01:43:27.658897Z and generation=null instead of the in-flight attempt/gen 759 (revision 26a2b63e...). Journal logs/2026-11-27/20261127_032430/dev-loop/events.jsonl lines 91-92; build summary .dev/build-timings/game-dll-20261127T034649716100Z-80c771.json. No duplicate issue filed; no fix claimed.

## Agent suggestion

### 2026-11-27T06:53:15.222Z — build-wait-reviewer

Recurring reason-slice occurrence: wait game-dll-build:2026-11-27T06:22:39.059Z (issue-b783370b40b2, attempt game-dll-20261127T062239069032Z-64213c, generation 782) again stored evidence.reason as a mid-JSON tail starting "60149.03,\"build_attempt_id\":...". Same unchanged source: dev-loop.py _record_game_build_output detail = line.rstrip()[-240:]. This is a new occurrence of the empty readble-reason defect; no duplicate issue filed. Identity was also stale there (build_id=2026-11-27T04:28:12.568764Z, generation=781 while the in-flight attempt was gen 782, no run_id).

## Occurrence

### 2026-11-27T07:59:02.838Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-11-27T07:23:16.007Z (issue-778fe2977118; attempt game-dll-20261127T072316157011Z-06c929; run 20261127_072104). evidence.reason is again a mid-JSON tail: `6085.139,"build_attempt_id":"game-dll-20261127T072316157011Z-06c929","source_generation":25,"generation":784,"revision":"18132b98...","progress_write_ms":6.052,"record_overhead_ms":7.447}`. It is the last 240 chars of a [GAME_FILE] worker row, not a readable stage summary. Source unchanged: devscripts/dev-loop.py:3112 `detail = line.rstrip()[-240:]`, assigned at dev-loop.py:3142, read at dev-loop.py:3892 `reason=self.game_build_detail`. The waited-on attempt succeeded as generation 784 in 68.594s, so the raw tail is the only defect here. No duplicate issue filed.

Evidence: {"agent": "build-wait-reviewer", "build_attempt_id": "game-dll-20261127T072316157011Z-06c929", "generation": 784, "issue": "issue-778fe2977118", "journal": "logs/2026-11-27/20261127_072104/dev-loop/events.jsonl", "journal_line": 52, "over_budget_wall_time": "2026-11-27T07:24:28.723Z", "reason_prefix": "6085.139,\"build_attempt_id\":\"game-dll-20261127T072316157011Z-06c929\"", "source": "devscripts/dev-loop.py:3112,3142,3892", "total_seconds": 68.594, "wait_id": "game-dll-build:2026-11-27T07:23:16.007Z"}

## Agent suggestion

### 2026-11-27T16:03:12.576Z — build-wait-reviewer

Confirmed recurrence 2026-11-27 on issue-3736371ce4de (wait game-dll-build:2026-11-27T07:55:43.159Z, attempt game-dll-20261127T075543204684Z-cefc30). evidence.reason is again a mid-JSON tail, not a stage summary: ':58155.9,"build_attempt_id":"game-dll-20261127T075543204684Z-cefc30","source_generation":24,"generation":787,...'. The wait record is otherwise valid (60.533s, gen 787, 107.3s genuine build). Reviewer: build-wait-reviewer.

## Agent suggestion

### 2026-11-27T17:48:46.154Z — build-wait-reviewer

Occurrence 2026-11-27T16:54:14.303Z (issue-795749b08e31, wait game-dll-build:2026-11-27T16:54:14.303Z, attempt game-dll-20261127T165414319868Z-c53bb1, run 20261127_165709, generation 798). evidence.reason is again a mid-JSON worker tail: '10213.216,"build_attempt_id":"game-dll-20261127T165414319868Z-c53bb1","source_generation":3,"generation":798,"revision":"6afedba40b7640dc725e8ae7f081235b3f51e09d0d362b28f910f01f221122f1","progress_write_ms":4.122,"record_overhead_ms":4.882}'. It is exactly the last 240 chars of the module-identity-provider translation_unit.completed row at .dev/build-timings/game-dll-20261127T165414319868Z-c53bb1.jsonl:765 (elapsed_ms 10213.216), set by dev-loop.py:3112 detail=line.rstrip()[-240:], assigned :3142, read :3893 reason=self.game_build_detail. Same unchanged defect. The build itself succeeded as generation 798 in 435.208s. No duplicate issue filed.

## Agent suggestion

### 2026-11-27T17:55:24.267Z — build-wait-reviewer

Occurrence 2026-11-27T16:18:04.967Z (wait issue-4aacd4d05363; attempt game-dll-20261127T161805119364Z-b52361, generation 795, run 20261127_155356): evidence.reason is again a mid-JSON tail, `5921.888,"build_attempt_id":"game-dll-20261127T161805119364Z-b52361","source_generation":32,"generation":795,...`, the last 240 chars of a [GAME_FILE] worker row. Source unchanged: devscripts/dev-loop.py:3112 `detail = line.rstrip()[-240:]`, assigned at :3142, read at :3892 `reason=self.game_build_detail`. The same record also carries stale identity: evidence.build_id=2026-11-27T08:12:40.178185Z (EXE artifact via self.latest_build) and generation=794 while the in-flight attempt was gen 795; no run_id. The attempt itself succeeded in 107.063s (exit 0, gen 795). Journal logs/2026-11-27/20261127_155356/dev-loop/events.jsonl line 81. No duplicate issue; no fix claimed.

## Occurrence

### 2026-11-27T18:31:51.292Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-11-27T17:05:04.518Z (issue-4ddfb305b25b; attempt game-dll-20261127T170504574022Z-3ad5f1; run 20261127_170216). evidence.reason is again a mid-JSON tail: `30747.545,"build_attempt_id":"game-dll-20261127T170504574022Z-3ad5f1",...` - the last 240 chars of a worker row, not a readable stage summary. Source unchanged: devscripts/dev-loop.py:3112 `detail = line.rstrip()[-240:]`, assigned at dev-loop.py:3142, read at dev-loop.py:3893 as reason. The waited-on attempt succeeded as generation 799 in 700.557s (server-gamemode.cpp 622.768s), so the raw tail is the only defect here. No duplicate issue filed.

Evidence: {"agent": "build-wait-reviewer", "build_attempt_id": "game-dll-20261127T170504574022Z-3ad5f1", "generation": 799, "issue": "issue-4ddfb305b25b", "reason_prefix": "30747.545,\"build_attempt_id\":\"game-dll-20261127T170504574022Z-3ad5f1\"", "source": "devscripts/dev-loop.py:3112,3142,3893", "total_seconds": 700.557, "wait_id": "game-dll-build:2026-11-27T17:05:04.518Z"}

## Agent suggestion

### 2026-11-28T08:28:34.351Z — build-wait-reviewer

Occurrence 2026-11-28 (build-wait-reviewer, wake-63b15223f7f1, review on issue-30a5dbfd79be).
Wait game-dll-build:2026-11-28T07:11:57.814Z still stores a raw truncated reason: ':57406.0,"build_attempt_id":"game-dll-20261128T071157863196Z-8d63e6","source_generation":1,"generation":810,"revision":"e7af1bad...","progress_write_ms":6.498,"record_overhead_ms":7.142}'. It embeds the real attempt id/generation but is not a readable stage summary. Source unchanged: dev-loop.py:3130 `detail = line.rstrip()[-240:]`, assigned at :3160, read for reason at :3912. Same defect as prior occurrences; no duplicate issue filed.

## Occurrence

### 2026-11-28T08:52:01.001Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-11-28T07:56:14.606Z (issue-d7dc1872d630; attempt game-dll-20261128T075614669320Z-cb02af; run 20261128_061051). evidence.reason is again a mid-JSON tail: `:60156.0,"build_attempt_id":"game-dll-20261128T075614669320Z-cb02af","source_generation":23,"generation":814,...` - the last 240 chars of a [GAME_FILE] worker row, not a readable stage summary. Source unchanged: devscripts/dev-loop.py:3130 `detail = line.rstrip()[-240:]`, assigned at :3160, read at :3912 `reason=self.game_build_detail or self.last_message`. The waited-on attempt succeeded as generation 814 in 404.234s, so the raw tail is the only defect here. No duplicate issue filed.

Evidence: {"agent": "build-wait-reviewer", "build_attempt_id": "game-dll-20261128T075614669320Z-cb02af", "generation": 814, "issue": "issue-d7dc1872d630", "journal": "logs/2026-11-28/20261128_061051/dev-loop/events.jsonl", "journal_line": 629, "over_budget_wall_time": "2026-11-28T07:57:37.473Z", "reason_prefix": "60156.0,\"build_attempt_id\":\"game-dll-20261128T075614669320Z-cb02af\"", "source": "devscripts/dev-loop.py:3130,3160,3912", "total_seconds": 404.234, "wait_id": "game-dll-build:2026-11-28T07:56:14.606Z"}

## Agent suggestion

### 2026-11-28T17:56:21.542Z — build-wait-reviewer

Occurrence 2026-11-28T17:34:21.168Z (review issue-6ed1b2897c5b, attempt game-dll-20261128T173421264252Z-3b08fd): evidence.reason is again the last 240 chars of a [GAME_FILE]/[GAME_STAGE] progress JSON row, starting ':58250.0,"build_attempt_id":...' and ending with progress_write_ms/record_overhead_ms. Source unchanged: dev-loop.py:3112 detail=line.rstrip()[-240:], assigned :3142, read at :3912 reason=self.game_build_detail or self.last_message. Makes the wait reason unreadable even though the attempt id is embedded. Journal logs/2026-11-28/20261128_171225/dev-loop/events.jsonl line 136. No duplicate issue filed.

## Occurrence

### 2026-11-28T21:43:00.591Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-11-28T21:25:01.984Z (issue-add37df5c8b4): evidence.reason is a mid-JSON tail, not a readable stage summary: '0685.056,"build_attempt_id":"game-dll-20261128T212502053121Z-695183","source_generation":11,"generation":834,...,"record_overhead_ms":4.869}'. It is the last 240 chars of the [GAME_FILE] src/audio/music-manager.cpp translation_unit.completed row at wall 2026-11-28T21:25:52.814Z (row elapsed 50685.056 ms), set by dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] (~:3160) and read at check_wait_budget reason=self.game_build_detail (~:3912). The attempt succeeded as generation 834 in 115.696s. Journal logs/2026-11-28/20261128_210930/dev-loop/events.jsonl line 242.

Evidence: {"agent": "build-wait-reviewer", "build_attempt_id": "game-dll-20261128T212502053121Z-695183", "generation": 834, "issue": "issue-add37df5c8b4", "journal": "logs/2026-11-28/20261128_210930/dev-loop/events.jsonl", "journal_line": 242, "reason_tail": "0685.056,\"build_attempt_id\":\"game-dll-20261128T212502053121Z-695183\"", "source": "devscripts/dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] (~:3160); check_wait_budget reason=self.game_build_detail (~:3912)", "source_row": "src/audio/music-manager.cpp translation_unit.completed wall_time=2026-11-28T21:25:52.814Z", "wait_id": "game-dll-build:2026-11-28T21:25:01.984Z"}

## Agent suggestion

### 2026-11-28T23:15:44.705Z — build-wait-reviewer

Occurrence 2026-11-28T23:01:20.179Z (review of issue-717309f489b5; attempt game-dll-20261128T230120256805Z-6b699a; generation 844; run 20261128_225058). evidence.reason is again a mid-JSON tail: `888.342,"build_attempt_id":"game-dll-20261128T230120256805Z-6b699a","source_generation":14,"generation":844,"revision":"696fa040...","progress_write_ms":20.92,"record_overhead_ms":21.676}` - the last 240 chars of a worker row, not a readable stage summary. Source unchanged: devscripts/dev-loop.py:3130 `detail = line.rstrip()[-240:]`, assigned at :3160, read at :3912 `reason=self.game_build_detail or self.last_message`. The waited-on attempt itself succeeded as generation 844 in 319.885s (compile 303.443s; 54 TUs; header src/physics/physical-entity.h fanout 38). Only the reason is unreadable. No duplicate issue filed.

## Agent suggestion

### 2026-11-29T00:07:35.405Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-11-28T23:24:11.902Z (issue-7cfb3cc70123; attempt game-dll-20261128T232411960075Z-5b2f17; generation 846; run 20261128_225058). evidence.reason is again a mid-JSON tail, not a readable stage summary: '22.405,"build_attempt_id":"game-dll-20261128T232411960075Z-5b2f17","source_generation":59,"generation":846,...,"progress_write_ms":34.758,"record_overhead_ms":35.894}'. It is the last 240 chars of the seq-627 [GAME_FILE] translation_unit.completed row for src/network/server-contact.cpp (elapsed_ms 58322.405), set by devscripts/dev-loop.py:3130 `detail = line.rstrip()[-240:]`, assigned :3160, read :3912 `reason=self.game_build_detail or self.last_message`. Same unchanged defect as prior occurrences; no duplicate issue filed. The waited-on attempt succeeded as generation 846 in 195.348 s (compile 183.405 s, 32 TUs, 10 jobs), so only the reason is unreadable. The same wait record also carries stale identity: build_id=2026-11-28T20:17:44.094847Z and generation=845 while the in-flight attempt was generation 846.

Evidence: {"agent":"build-wait-reviewer","build_attempt_id":"game-dll-20261128T232411960075Z-5b2f17","generation":846,"issue":"issue-7cfb3cc70123","journal":"logs/2026-11-28/20261128_225058/dev-loop/events.jsonl","journal_line":400,"over_budget_wall_time":"2026-11-28T23:25:20.755Z","reason_prefix":"22.405,\"build_attempt_id\":\"game-dll-20261128T232411960075Z-5b2f17\"","source":"devscripts/dev-loop.py:3130,3160,3912","source_row":"src/network/server-contact.cpp translation_unit.completed","total_seconds":195.348,"wait_id":"game-dll-build:2026-11-28T23:24:11.902Z"}

## Agent suggestion

### 2026-11-29T00:13:27.969Z — build-wait-reviewer

Occurrence confirming this diagnosis (build-wait-reviewer, 2026-11-29T00:12Z). Issue issue-15dcf15c1976, wait_id `game-dll-build:2026-11-28T23:57:40.930Z`, attempt game-dll-20261128T235740944493Z-43cb66. The wait evidence `reason` was again a mid-JSON tail with no usable stage: `360.401,"build_attempt_id":"game-dll-20261128T235740944493Z-43cb66","source_generation":4,"generation":852,"revision":"188c353e0db8a0d334085226e8294853029eb771b633a0ce76f8e8ef432c0ffc","progress_write_ms":16.092,"record_overhead_ms":17.097}`. Traced to devscripts/dev-loop.py:3129-3131 (`detail = line.rstrip()[-240:]`; `game_build_detail = detail`) feeding devscripts/dev-loop.py:3912 (`reason": self.game_build_detail`). Same journal also emitted the identical defect for issue-889425ffe841 at 60.161 s. Direct observation; confirms the existing root cause and adds a second attempt ID. Smallest fix unchanged: store a bounded human stage/summary for `game_build_detail` and keep the raw last line only in the runtime event.

## Agent suggestion

### 2026-11-29T01:07:45.702Z — build-wait-reviewer

Occurrence from build-wait-reviewer (issue-117433e04240 review id 609, 2026-11-29T01:07Z): the reason-slice defect recurs on a real (non-no-op) build. Wait game-dll-build:2026-11-29T00:32:56.029Z for attempt game-dll-20261129T003256085104Z-2bfc62 (generation 855, source_generation 18). Issue reason = `02.721,"build_attempt_id":"game-dll-20261129T003256085104Z-2bfc62",... "progress_write_ms":12.841,"record_overhead_ms":14.883}`, the byte-for-byte tail of the src/physics/physics-mini.cpp [GAME_FILE] row at logs/2026-11-28/20261128_235837/dev-loop/events.jsonl:600. Mechanism unchanged: dev-loop.py:3130 `detail = line.rstrip()[-240:]`, :3160 set, :3912 read. Suggested smallest fix remains: for [GAME_STAGE]/[GAME_FILE] rows build reason from parsed fields (e.g. "compile 146/651 @60s: physics-mini.cpp") instead of a raw slice; no shared-authority change performed here.

## Occurrence

### 2026-11-29T01:32:38.812Z — build-wait-reviewer

Fresh occurrence on wait `game-dll-build:2026-11-29T01:01:59.261Z` (issue-e5cb03c8820a; attempt game-dll-20261129T010159329787Z-6d97f3; run 20261129_005539). `evidence.reason` is again a mid-JSON tail: `37406.0,"build_attempt_id":"game-dll-20261129T010159329787Z-6d97f3","source_generation":0,"generation":857,...` — the last 240 chars of a worker row, not a readable stage summary. Source unchanged: devscripts/dev-loop.py:3130 `detail = line.rstrip()[-240:]`, assigned at :3160, read at :3912 as `reason`. Journal `logs/2026-11-29/20261129_005539/dev-loop/events.jsonl` line 50 (over_budget wall 2026-11-29T01:03:11.231Z). The waited-on attempt succeeded as generation 857 in 585.359s (header fanout 42, 40 TUs, jobs=4), so the raw tail is the only defect here. No duplicate issue filed.

Evidence: {"agent": "build-wait-reviewer", "build_attempt_id": "game-dll-20261129T010159329787Z-6d97f3", "generation": 857, "issue": "issue-e5cb03c8820a", "journal": "logs/2026-11-29/20261129_005539/dev-loop/events.jsonl", "journal_line": 50, "over_budget_wall_time": "2026-11-29T01:03:11.231Z", "reason_prefix": "37406.0,\"build_attempt_id\":\"game-dll-20261129T010159329787Z-6d97f3\"", "source": "devscripts/dev-loop.py:3130,3160,3912", "total_seconds": 585.359, "wait_id": "game-dll-build:2026-11-29T01:01:59.261Z"}

## Agent suggestion

### 2026-11-29T01:34:04.552Z — build-wait-reviewer

Related evidence-quality extension from review of issue-a1d83ebf2d8e (build-wait-reviewer wake-1b451fb40a71): over-budget game-dll-build wait records also carry a wrong build identity, independent of the reason text. Observed: issue-a1d83ebf2d8e (wait game-dll-build:2026-11-29T01:15:53.369Z) has evidence.build_id=2026-11-29T00:39:01.809092Z (== state.json latest_successful_build_id, ~36 min stale) while the waited-on attempt was game-dll-20261129T011553533864Z-527bdf / generation 859, and evidence.generation=858 (last completed) vs the attempt's 859. Cause: dev-loop.py:3904-3919 records self.latest_build (assigned post-publish at :4187) and self.game_build_generation (assigned post-result at :3277). Proposed minimal fix (not applied; shared-authority): record the in-progress attempt id/requested revision and derive build_id+generation from the attempt. Acceptance to add: next over-budget wait's evidence.build_id == that attempt's build_attempt_id and generation == completed generation. Cross-links: issue-a1d83ebf2d8e, issue-f8939f05cad2.

## Agent suggestion

### 2026-11-29T03:26:23.946Z — build-wait-reviewer

Occurrence 2026-11-29T03:26Z (review of issue-0c01785d23c6, wake-53134fbc17e8): wait game-dll-build:2026-11-29T02:57:10.048Z, attempt game-dll-20261129T025710088569Z-b5aec8, generation 868, run 20261129_005539. evidence.reason is again a mid-JSON tail starting `59984.0,"build_attempt_id":"game-dll-20261129T025710088569Z-b5aec8",...` — the last 240 chars of a worker [GAME_FILE]/[GAME_STAGE] row, not a readable stage summary. Source unchanged: devscripts/dev-loop.py:3130 detail=line.rstrip()[-240:], assigned :3160, read :3912 reason=self.game_build_detail. Same record also carries stale identity: evidence.build_id=2026-11-29T00:39:01.809092Z (== .dev/state.json latest_successful_build_id) and generation=867 while the in-flight attempt was generation 868. Journal logs/2026-11-29/20261129_005539/dev-loop/events.jsonl line 388 (over_budget wall 2026-11-29T02:58:17.489Z); timings .dev/build-timings/game-dll-20261129T025710088569Z-b5aec8.json. The attempt succeeded in 107.109s (compile 95.61s, 23 TUs due to src/vehicles/vehicle-system.h fanout, jobs=3, max queue_wait 81.05s), so only the reason/identity fields are defective. Confirms the existing root cause; no duplicate issue filed; no fix claimed.

## Agent suggestion

### 2026-11-29T04:13:21.940Z — build-wait-reviewer

Occurrence for issue-9d80bd1b1c75 (wait_id game-dll-build:2026-11-29T03:59:49.867Z, elapsed 62.128s). evidence.reason is again a mid-JSON tail: "57328.0,\"build_attempt_id\":\"game-dll-20261129T035949996954Z-aa954b\",\"source_generation\":118,\"generation\":876,\"revision\":\"634e5ed6...\",\"progress_write_ms\":9.852,\"record_overhead_ms\":10.59". Source: logs/2026-11-29/20261129_005539/dev-loop/events.jsonl:697 dev-loop.game-build.file for src/combat/melee-client.cpp with elapsed_ms=57328.0; captured by dev-loop.py:3129-3164 _record_game_build_output (detail=line.rstrip()[-240:]) and used at dev-loop.py:3912.

Adjacent defect in the same wait record: for kind=game-dll-build, check_wait_budget sets build_id=self.latest_build (EXE artifact 2026-11-29T00:39:01.809092Z) at dev-loop.py:3916 instead of the game DLL build_attempt_id (game-dll-20261129T035949996954Z-aa954b). The real attempt id survives only inside this malformed reason, so fixing the reason without adding the attempt id would lose it.

Recommended smallest fix: set game_build_detail to a parsed human-readable stage/summary rather than a raw output-line tail, and add build_attempt_id (or set build_id to the DLL attempt) to the wait evidence. Acceptance: a new game-dll wait issue shows a readable reason and the correct DLL attempt id. This occurrence should not spawn a new issue.

## Agent suggestion

### 2026-11-29T04:45:55.558Z — build-wait-reviewer

Occurrence 2026-11-29T04:30Z (review of issue-a687eab4fafc, wake-3cc843000007): wait game-dll-build:2026-11-29T04:30:29.913Z, attempt game-dll-20261129T043030143151Z-e1be59, generation 880, run 20261129_005539. evidence.reason is again a mid-JSON tail starting `64407.0,"build_attempt_id":"game-dll-20261129T043030143151Z-e1be59",...`. It matches the seq-652 [GAME_FILE] module-identity-provider translation_unit.completed row at wall 2026-11-29T04:31:34.748Z (elapsed_ms 64407.0), set by devscripts/dev-loop.py:3130 detail=line.rstrip()[-240:], assigned :3160, read :3912 reason=self.game_build_detail. Same unchanged defect. The record also carries stale identity: build_id=2026-11-29T00:39:01.809092Z (EXE artifact via self.latest_build) and generation=879 (last publish) while the in-flight attempt was generation 880. Journal logs/2026-11-29/20261129_005539/dev-loop/events.jsonl:903/908. The attempt succeeded as generation 880 in 111.032s, so only the reason/identity fields are defective. No duplicate issue filed.

## Agent suggestion

### 2026-11-29T05:02:13.596Z — build-wait-reviewer

Occurrence 2026-11-29T04:34Z (review of issue-7ed73df491ab, review id 629, wake-12009a96d600). Wait game-dll-build:2026-11-29T04:34:53.267Z, attempt game-dll-20261129T043453899119Z-612c95, generation 880, run 20261129_005539. evidence.reason is again a raw truncated worker tail: "ms\": 14.917, \"reference_scan\": {\"cache_hits\": 679, ...}, \"total_ms\": 508.056}" — the tail of the [PACKET CODEGEN] timing line in worker_output_tail, not a readable stage. Source unchanged: devscripts/dev-loop.py:3130 detail=line.rstrip()[-240:], assigned :3160, read :3912 reason=self.game_build_detail. The wait's true stage was resource_blocked (worker_error "host resources are below one compile job: available_ram_mb=452.8, cpu_percent=98.4, reserve_mb=1024, per_job_mb=384"), so the reason text is not just truncated but names the wrong thing.

Same record identity evidence: build_id=2026-11-29T00:39:01.809092Z (EXE artifact via self.latest_build), no run_id or build-timing path in evidence; generation=880 happens to match the in-flight attempt this time. Journal logs/2026-11-29/20261129_005539/dev-loop/events.jsonl:929 over_budget / :928 reviewer_wake; timings .dev/build-timings/game-dll-20261129T043453899119Z-612c95.json. Attempt failed resource_blocked in 137.516s with compiled=0, so only the reason/identity fields are defective. No duplicate issue filed; no fix claimed. Suggested smallest fix unchanged: build reason from postmortem stage/phase and store the DLL build_attempt_id (or set build_id to it) in the wait evidence.

## Agent suggestion

### 2026-11-29T05:04:56.144Z — build-wait-reviewer

Occurrence (build-wait-reviewer, review of issue-a079fc8e6a0c): the wait-issue reason field again stores a raw truncated worker tail, not a stage/subphase. Direct value on wait game-dll-build:2026-11-29T04:57:38.067Z: reason=":56984.0,\"build_attempt_id\":\"game-dll-20261129T045738228480Z-ab9596\",\"source_generation\":136,\"generation\":883,\"revision\":\"8475fd...\",\"progress_write_ms\":8.01,\"record_overhead_ms\":9.023}". This is the tail of the module-identity-provider TU completion record at logs/2026-11-29/20261129_005539/dev-loop/events.jsonl:1005 (elapsed_ms=56984.0). It names no stage and cannot be read without re-opening the journal. Suggested smallest check: derive the wait reason from the build attempt's postmortem stage/subphase (or a fixed label such as game_build) rather than the last worker output line. No source fix claimed.

## Agent suggestion

### 2026-11-29T19:36:01.630Z — build-wait-reviewer

Occurrence 2026-11-29: wait game-dll-build:2026-11-29T18:53:55.240Z (issue-d2b54ec1699c) again stored evidence.reason as a mid-JSON tail: `738.936,"build_attempt_id":"game-dll-20261129T185355253469Z-73f1ca","source_generation":36,"generation":891,"revision":"4546333c...","progress_write_ms":47.603,"record_overhead_ms":52.08}`. Source path unchanged: dev-loop.py _record_game_build_output sets game_build_detail=line.rstrip()[-240:] (~3130/3160) and check_wait_budget uses reason=self.game_build_detail (~3912). Reporter: build-wait-reviewer (wake-edaaec02abc1).

## Agent suggestion

### 2026-11-29T20:34:14.480Z — build-wait-reviewer

Occurrence 2026-11-29T20:25:57.170Z (review of issue-7046b4824ca9, wake-524810b07ad7). Wait game-dll-build:2026-11-29T20:25:57.170Z (elapsed 60.829s) again stored evidence.reason as a mid-JSON tail: `ssive DCE","raw":"tree aggressive DCE ...","progress_write_ms":16.689,"record_overhead_ms":17.697}`. It is the byte tail of `.dev/build-timings/game-dll-20261129T202557193471Z-13c139.jsonl` line 102, the [GAME_FILE] translation_unit.completed row for `src/network/multiplayer-reconcile.cpp` (compiled 40.515s, wall 20:26:50.840Z). Source unchanged: dev-loop.py:3130 `detail = line.rstrip()[-240:]`, assigned :3160, read :3912 `reason=self.game_build_detail or self.last_message`. Same record also carries stale identity: build_id=2026-11-29T20:18:47.249742Z (last published EXE via self.latest_build) and generation=null while the in-flight attempt was `game-dll-20261129T202557193471Z-13c139` / source_generation 22. The attempt was still building at review time (7 jobs, cpu 99%), so only the reason/identity fields are defective. No duplicate issue filed; no fix claimed.

## Agent suggestion

### 2026-11-29T21:44:42.228Z — build-wait-reviewer

Occurrence 2026-11-29: wait game-dll-build:2026-11-29T21:24:35.338Z (issue-c2786c095259, attempt game-dll-20261129T212435353676Z-42d160, generation 904, succeeded in 115.071s). evidence.reason is again the last 240 chars of a [GAME_FILE] row: 12.411,"build_attempt_id":"game-dll-20261129T212435353676Z-42d160","source_generation":13,"generation":904,...,"record_overhead_ms":18.008}. It embeds the correct in-flight attempt and generation 904, but it is unreadable as a stage summary. Source unchanged: dev-loop.py:3112 detail=line.rstrip()[-240:], assigned at 3142, read at 3912. Reviewer: build-wait-reviewer.

## Agent suggestion

### 2026-11-29T22:10:09.492Z — build-wait-reviewer

Occurrence (2026-11-29) from issue-2bd3148b1183 review: evidence.reason again stores a truncated mid-JSON tail instead of a stage summary: 78.691,"build_attempt_id":"game-dll-20261129T215723795515Z-31d55b","source_generation":18,"generation":906,"revision":"fadf1e110959c58cadcd783c34f9facd463fe9eae654d946c89e76f0d9e954c9","progress_write_ms":50.213,"record_overhead_ms":52.452}. Source: dev-loop.py detail=line.rstrip()[-240:] stored as game_build_detail and read as the wait reason. The correct in-flight attempt 31d55b / generation 906 is only recoverable by parsing this tail; structured build_id remains the prior artifact and generation is null. Reviewer: build-wait-reviewer (wake-80c64529c32c).

## Agent suggestion

### 2026-11-29T23:03:49.473Z — build-wait-reviewer

Occurrence 2026-11-29T22:15:15.310Z (review of issue-0343583a60f8, wake-defa09f45334, attempt game-dll-20261129T221515327402Z-ec4183). evidence.reason is again a truncated mid-JSON tail, not a readable stage summary. It starts mid-value at 53044.352 and then embeds build_attempt_id ec4183, source_generation 2, generation 907, revision 5c798b..., progress_write_ms 5.91, record_overhead_ms 7.244. It is the last 240 chars of a worker row (dev-loop.py:3130 detail=line.rstrip()[-240:], assigned :3160, read :3915 reason=self.game_build_detail or self.last_message). Same unchanged defect. The waited-on attempt failed at compile after 130.275s (ambiguous copyName in multiplayer-tick.cpp:1692, since edited in the working tree). No duplicate issue filed; no fix claimed. Reviewer: build-wait-reviewer.

## Occurrence

### 2026-11-29T23:27:12.260Z — build-wait-reviewer

Occurrence for gen-910 wait game-dll-build:2026-11-29T22:54:01.359Z: evidence.reason stored as truncated JSON tail (head lost), same root dev-loop.py:3130 [-240:] + :3915 verbatim store.

Evidence: {"build_attempt_id": "game-dll-20261129T225401369935Z-028661", "generation": 910, "wait_id": "game-dll-build:2026-11-29T22:54:01.359Z"}

## Agent suggestion

### 2026-11-29T23:29:52.062Z — build-wait-reviewer

Truncated-reason occurrence (build-wait-reviewer, wake-e13de514a623) on game-dll-build:2026-11-29T23:11:36.684Z (issue-97a8e7f3491a): evidence.reason is a mid-JSON tail, not a readable stage summary: '57311.366,"build_attempt_id":"game-dll-20261129T231136699262Z-f8fbec","source_generation":5,"generation":911,...,"progress_write_ms":7.252,"record_overhead_ms":8.296}'. It still embeds the attempt id but the head (phase/message) is lost; source dev-loop.py:3130 detail=line.rstrip()[-240:], read at 3915. Same defect as prior occurrences. No duplicate issue filed.

## Agent suggestion

### 2026-11-29T23:55:19.919Z — build-wait-reviewer

Occurrence 2026-11-29T23:40:40.850Z (issue-60dbcbb51726): evidence.reason is a 240-char truncated worker-output tail (4124.317,"build_attempt_id":"game-dll-20261129T234040862226Z-dae337",...,"progress_write_ms":15.01,"record_overhead_ms":16.08), not a readable stage summary; attempt id only recoverable from the tail (dev-loop.py:3915 detail=line.rstrip()[-240:]).

## Agent suggestion

### 2026-11-29T23:55:49.421Z — build-wait-reviewer

Occurrence 2026-11-29T23:28:41.934Z (issue-75bf96f2f287): evidence.reason is a mid-JSON tail ...tree FRE... because the detail field keeps only the last 240 chars of a structured worker/resource line. Contrast the 23:45 wait issue-2db719a38dd2 whose reason was a clean [GAME BUILD] revision line, so the shape varies with the last emitted line.

## Occurrence

### 2026-11-30T05:56:58.492Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-11-30T05:39:50.792Z (issue-c8cf1f07407f): evidence.reason is again a mid-JSON tail, "33.275,\"build_attempt_id\":\"game-dll-20261130T053950813925Z-d42eda\",...", not a readable stage summary. It is the last 240 chars of the [GAME_STAGE] codegen:packet_registry_codegen.py completion line that set game_build_detail (dev-loop.py _record_game_build_output detail=line.rstrip()[-240:]), even though the 60.809s budget actually fired ~40s into the compile phase. This is a REAL (non-no-op) build: generation 927 succeeded in 329.9s, compile 196s dominated by physical-entity.cpp 215.9s / map-editor.cpp 123.8s / server-npcs.cpp 107.5s. Same defect class as the 2026-11-23 occurrences; no readable reason was produced.

Evidence: {"build_attempt_id": "game-dll-20261130T053950813925Z-d42eda", "build_total_seconds": 329.9, "generation": 927, "issue": "issue-c8cf1f07407f", "reason_tail": "33.275,\"build_attempt_id\":\"game-dll-20261130T053950813925Z-d42eda\",...\"record_overhead_ms\":25.263}", "source": "devscripts/dev-loop.py _record_game_build_output detail=line.rstrip()[-240:]", "source_row": "codegen:packet_registry_codegen.py stage completed at ~7.6s (stale ~53s at fire time)", "wait_id": "game-dll-build:2026-11-30T05:39:50.792Z"}

## Agent suggestion

### 2026-11-30T06:17:19.232Z — build-wait-reviewer

Occurrence 2026-11-30T06:01:59.665Z (issue-8294988ea99b): game-dll-build wait reason is a mid-JSON fragment beginning 67.251 with build_attempt_id game-dll-20261130T060159675728Z-0906dc and progress_write_ms 22.022, with no human-readable stage. The in-flight attempt id/generation exist but are buried mid-string, so reviewers had to read .dev/build-timings to identify gen 931. Suggested smallest check: emit a structured last-stage summary plus a compile-phase heartbeat into game_build_detail when the budget fires.

## Agent suggestion

### 2026-11-30T06:41:58.859Z — build-wait-reviewer

Occurrence 2026-11-30T06:31:41.903Z (issue-4e4b48de2dc4): game-dll-build wait reason is again a mid-JSON truncated tail beginning '84.939,"build_attempt_id":"game-dll-20261130T063141916159Z-d8140e",...' (attempt id, source_generation, generation buried mid-string; no readable stage). Same source path dev-loop.py _record_game_build_output detail=line.rstrip()[-240:]. Suggested smallest check: emit a structured last-stage summary plus a compile-phase heartbeat into game_build_detail when the budget fires.

## Agent suggestion

### 2026-12-01T04:07:00.736Z — build-wait-reviewer

Recurrence evidence (build-wait-reviewer, 2026-12-01): the reason-field defect is still present. Issue issue-7bab484f6a09 (wait_id game-dll-build:2026-12-01T03:29:39.208Z) carries evidence.reason = `26.472,"build_attempt_id":"game-dll-20261201T032939278356Z-399534","source_generation":14,"generation":946,"revision":"3721d020…","progress_write_ms":23.498,"record_overhead_ms":26.526}` — a mid-JSON tail of the most recent [GAME_STAGE] line, not a readable message. Source confirmed at devscripts/dev-loop.py:3129-3160 (_record_game_build_output sets game_build_detail = line.rstrip()[-240:]) and used as reason at dev-loop.py:3915. Acceptance in this issue (readable reason from parsed stage/event) is still unmet. No fix claimed.

## Agent suggestion

### 2026-12-01T19:19:55.865Z — build-wait-reviewer

Occurrence 2026-12-01T18:18:50.906Z (build-wait-reviewer, wake-428d12a62658, review id 719 on issue-aeda7cf7f3b9): evidence.reason is again a mid-JSON tail, not a readable stage summary: 45875.0,build_attempt_id:game-dll-20261201T181850977988Z-adebc8,source_generation:0,generation:950,...,progress_write_ms:10.675,record_overhead_ms:12.568. It is the last 240 chars of a worker row that set game_build_detail (devscripts/dev-loop.py _record_game_build_output detail=line.rstrip()[-240:]), read as reason in check_wait_budget (~line 3915). Same unchanged defect. The waited-on attempt game-dll-20261201T181850977988Z-adebc8 was a real whole-DLL recompile (659 sources, jobs=3) that then failed at attempt_timeout after 1084.031s (expected 150s), so only the reason text is defective here, not the wait itself. Journal logs/2026-12-01/20261201_162405/dev-loop/events.jsonl line 82. Acceptance in this issue (readable reason from parsed stage/event) is still unmet. No duplicate issue filed; no fix claimed.

## Occurrence

### 2026-12-01T19:28:39.690Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-12-01T19:07:02.459Z (issue-28d358433265): evidence.reason is again a mid-JSON tail (incremental","raw":"tree SSA incremental ... 'record_overhead_ms":8.095), not a readable stage summary. The 60.963s wait fired during a SUCCESSFUL incremental build (gen 952, attempt game-dll-20261201T190702548487Z-028f7d, total 64.25s; compile 36.781s dominated by vehicle-system.cpp 33.111s and physical-entity.cpp 27.749s at jobs=10, object scan 9.64s, link 4.891s). Same root: dev-loop._record_game_build_output detail = line.rstrip()[-240:], read as reason in check_wait_budget.

Evidence: {"build_attempt_id": "game-dll-20261201T190702548487Z-028f7d", "build_total_seconds": 64.25, "generation": 952, "issue": "issue-28d358433265", "reason_tail": "incremental\",\"raw\":\"tree SSA incremental ...\"record_overhead_ms\":8.095", "source": "devscripts/dev-loop.py _record_game_build_output detail=line.rstrip()[-240:]", "wait_id": "game-dll-build:2026-12-01T19:07:02.459Z"}

## Agent suggestion

### 2026-12-01T19:29:33.232Z — build-wait-reviewer

Fresh occurrence 2026-12-01T18:47:12Z (issue-331459e884a6, wait game-dll-build:2026-12-01T18:46:11.948Z). evidence.reason is again a mid-JSON tail, not a readable stage summary: 53156.0, build_attempt_id game-dll-20261201T184612010579Z-ee1ef4, source_generation 9, generation 951, revision 0c6d..., progress_write_ms 11.185. It is the last 240 chars of a worker row set by dev-loop _record_game_build_output (detail = last 240 chars) and read as the wait reason. The waited-on attempt ee1ef4 compiled 350 TUs and failed at link after 978.485s (undefined vehiclePhysicsTraceEnabled), so only the reason and identity fields are defective. Same record carries stale identity: evidence.build_id is 2026-11-30T06:53:14.724296Z (prior EXE artifact) and structured generation is null while the in-flight attempt was ee1ef4; the embedded gen 951 also disagrees with the attempt summary recorded generation 949. No duplicate issue filed; fix remains owned here. Evidence: build_attempt_id game-dll-20261201T184612010579Z-ee1ef4, issue issue-331459e884a6, stale_build_id 2026-11-30T06:53:14.724296Z, structured_generation null, attempt_generation 949, embedded_generation 951, total_seconds 978.485, wait_id game-dll-build:2026-12-01T18:46:11.948Z.

## Agent suggestion

### 2026-12-02T07:13:43.915Z — build-wait-reviewer

Occurrence 2026-12-02T06:55:44.146Z (per-wait issue issue-63ee521eafcd, attempt game-dll-20261202T065544476753Z-a5baaa, run 20261202_061614_01). evidence.reason is again a mid-JSON tail, starting ':44197.84,"build_attempt_id":"game-dll-20261202T065544476753Z-a5baaa"' and ending '"progress_write_ms":5.997,"record_overhead_ms":7.217}'. It is the last 240 chars of the [GAME_FILE] module-identity-provider translation_unit.completed row at journal logs/2026-12-02/20261202_061614_01/dev-loop/events.jsonl line 99 (elapsed_ms 44197.84). Source unchanged: devscripts/dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] (~line 3130), assigned :3160, read as reason in check_wait_budget (~3915). The attempt itself failed at link (undefined replayRocketState / engineTickCamera / gRplx* symbols), so the raw tail is one of two record defects. No duplicate issue filed; no fix claimed. Reviewer: build-wait-reviewer (wake-5081ed3017ae).

## Occurrence

### 2026-12-02T15:14:20.213Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-12-02T14:15:07.964Z (issue-eba1d7c8a2b3): evidence.reason is again a mid-JSON tail, '"reason": "021.17,\"build_attempt_id\":\"game-dll-20261202T141507994604Z-5d0011\",..."' (head lost), not a readable stage summary. The 60.94s wait fired during a SUCCESSFUL incremental build (gen 972, total 148.203s). Root: dev-loop.py _record_game_build_output stores line[-240:] in game_build_detail; check_wait_budget copies it verbatim at :3915.

Evidence: {"build_attempt_id": "game-dll-20261202T141507994604Z-5d0011", "generation": 972, "issue": "issue-eba1d7c8a2b3", "reason_prefix_retained": "021.17", "source": "devscripts/dev-loop.py _record_game_build_output / check_wait_budget :3915", "wait_id": "game-dll-build:2026-12-02T14:15:07.964Z"}

## Agent suggestion

### 2026-12-03T03:52:20.490Z — build-wait-reviewer

Occurrence 2026-12-03T03:01:16.066Z (issue-f02437faed17): the game-dll-build/game_build wait `reason` was the trailing 240 chars of the last [GAME_FILE] JSON — `...tree CFG construction ... ggc...,"progress_write_ms":32.753,"record_overhead_ms":34.505}` — not a human label. Confirms `devscripts/dev-loop.py:3129-3161` `detail = line.rstrip()[-240:]` feeding `reason` at `devscripts/dev-loop.py:3915`. Same corruption in sibling waits issue-36529f2e6f53 and issue-9e1ea8eac698. No new issue filed.

## Occurrence

### 2026-12-03T03:58:31.964Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-12-03T03:19:12.187Z (issue-36529f2e6f53): evidence.reason is again a mid-JSON tail, '019.637,"build_attempt_id":"game-dll-20261203T031912248483Z-c8b3c2",..."record_overhead_ms":40.523}', not a readable stage summary. Same root: dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] copied by check_wait_budget reason=self.game_build_detail. Journal logs/2026-12-03/20261203_024203_01/dev-loop/events.jsonl dev-loop.wait.over_budget wall_time 2026-12-03T03:20:31.201Z. The attempt was a real 1082.798s timeout (jobs=1, memory pressure), so this was not a no-op. Reviewer: build-wait-reviewer.

Evidence: {"build_attempt_id": "game-dll-20261203T031912248483Z-c8b3c2", "build_total_seconds": 1082.798, "generation": 977, "issue": "issue-36529f2e6f53", "journal": "logs/2026-12-03/20261203_024203_01/dev-loop/events.jsonl", "over_budget_wall_time": "2026-12-03T03:20:31.201Z", "reason_tail": "019.637,\"build_attempt_id\":\"game-dll-20261203T031912248483Z-c8b3c2\",...\"record_overhead_ms\":40.523}", "source": "devscripts/dev-loop.py _record_game_build_output detail=line.rstrip()[-240:]; check_wait_budget reason", "source_generation": 4, "wait_id": "game-dll-build:2026-12-03T03:19:12.187Z"}

## Occurrence

### 2026-12-03T18:11:03.093Z — build-wait-reviewer

Occurrence for gen-984 wait game-dll-build:2026-12-03T17:27:15.161Z: evidence.reason stored as a mid-JSON tail, not a readable stage summary (dev-loop.py check_wait_budget copies game_build_detail verbatim). evidence.build_id is the test build id 2026-12-02T11:50:21.385428Z and generation is null instead of this attempt's game-dll-20261203T172715280209Z-4fbaac / gen 984.

Evidence: {"build_attempt_id": "game-dll-20261203T172715280209Z-4fbaac", "generation": 984, "issue": "issue-896af62a1aec", "journal": "logs/2026-12-03/20261203_170530_01/dev-loop/events.jsonl", "reason_tail": "rand scan\",\"raw\":\"tree operand scan ... record_overhead_ms\":7.545}", "wait_id": "game-dll-build:2026-12-03T17:27:15.161Z"}

## Agent suggestion

### 2026-12-03T18:44:44.346Z — build-wait-reviewer

Occurrence 2026-12-03T18:21:04.795Z (review of issue-ff0e24e8793a, wake-37eb211dfa2c, run 20261203_181844). Unlike most prior occurrences, evidence.reason is readable this time ('[GAME BUILD] revision=... sources=659 jobs=1 ... cpu=100.0 ram_mb=621.0'), so the reason-slice half did not recur. The stale-identity half did recur: evidence.build_id=2026-12-02T11:50:21.385428Z (prior/test EXE artifact via dev-loop self.latest_build, ~1 day old) and evidence.generation=null, while the in-flight attempt was game-dll-20261203T182105050079Z-c71afb / generation 985 (succeeded 18:26:22.637Z in 316.249s). Source unchanged: dev-loop.check_wait_budget records build_id=self.latest_build and generation=self.game_build_generation. No duplicate issue filed; no fix claimed.

## Agent suggestion

### 2026-12-03T19:44:50.029Z — build-wait-reviewer

Occurrence on wait game-dll-build:2026-12-03T19:25:01.943Z (issue-0acae181fa06): evidence.reason is again a mid-JSON tail, '890.908,"build_attempt_id":"game-dll-20261203T192501978510Z-581dc4",...,"record_overhead_ms":27.106}', not a readable stage summary. Same root: dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] (dev-loop.py:3130/3160) copied by check_wait_budget reason=self.game_build_detail (dev-loop.py:3915). The attempt was a real compile that failed at 358.2s in src/vehicles/vehicle-system.cpp, not a no-op. Reviewer build-wait-reviewer; review on issue-0acae181fa06.

## Occurrence

### 2026-12-03T20:26:05.398Z — build-wait-reviewer

Occurrence on wait game-dll-build:2026-12-03T19:43:11.070Z (issue-6c1160bd3491): evidence.reason is again a mid-JSON tail beginning 3843.978, then the build_attempt_id key through record_overhead_ms 11.267 - not a readable stage summary. Same root: dev-loop.py _record_game_build_output stores line.rstrip()[-240:] in game_build_detail; check_wait_budget copies it verbatim. The 60.689 s wait fired during a SUCCESSFUL incremental build (generation 993, attempt game-dll-20261203T194311126174Z-4581dc, total 122.837 s, compile 104.91 s; 8 TUs invalidated by gamepad-input.h fanout 6). evidence.build_id is also the stale latest_successful_build_id 2026-12-02T11:50:21.385428Z and generation is null. Journal logs/2026-12-03/20261203_193622_01/dev-loop/events.jsonl dev-loop.wait.over_budget at 2026-12-03T19:44:12.820Z. Reviewer: build-wait-reviewer.

Evidence: {"build_attempt_id": "game-dll-20261203T194311126174Z-4581dc", "build_total_seconds": 122.837, "compile_seconds": 104.91, "evidence_build_id": "2026-12-02T11:50:21.385428Z", "evidence_generation": null, "generation": 993, "issue": "issue-6c1160bd3491", "journal": "logs/2026-12-03/20261203_193622_01/dev-loop/events.jsonl", "over_budget_wall_time": "2026-12-03T19:44:12.820Z", "reason_tail": "3843.978, \"build_attempt_id\": \"game-dll-20261203T194311126174Z-4581dc\", ... \"record_overhead_ms\":11.267}", "reviewer": "build-wait-reviewer", "source": "devscripts/dev-loop.py _record_game_build_output detail=line.rstrip()[-240:]; check_wait_budget reason", "source_generation": 7, "wait_id": "game-dll-build:2026-12-03T19:43:11.070Z"}

## Agent suggestion

### 2026-12-03T20:43:15.802Z — build-wait-reviewer

Occurrence on wait game-dll-build:2026-12-03T20:15:54.061Z (issue-604ef1363e3e, attempt game-dll-20261203T201554145956Z-e5653c).

evidence.reason is again a mid-JSON tail, beginning at 837 then build_attempt_id through progress_write_ms 200.617 / record_overhead_ms 201.733, not a readable stage summary. Same root: dev-loop.py _record_game_build_output stores line.rstrip()[-240:] in game_build_detail and check_wait_budget copies it verbatim. Journal logs/2026-12-03/20261203_193622_01/dev-loop/events.jsonl dev-loop.wait.over_budget at 20:17:10.288Z.

Note: this occurrence's progress_write_ms/record_overhead_ms (~200 ms each) are far above the ~8-12 ms seen on the same attempt's ordinary TU rows, consistent with the host memory/CPU pressure at the 60s mark. Reviewer: build-wait-reviewer.

## Agent suggestion

### 2026-12-03T21:05:08.155Z — build-wait-reviewer

Occurrence (build-wait-reviewer, issue-4cf71687bcb1, wait game-dll-build:2026-12-03T20:47:14.948Z): both defects recur together. evidence.build_id=2026-12-02T11:50:21.385428Z (previous published EXE; state.latest_successful_build_id) and generation=null while the in-flight attempt was game-dll-20261203T204714990083Z-57450b (candidate generation 993 in .dev/build-timings/game-dll-20261203T204714990083Z-57450b.json). evidence.reason is again a mid-JSON tail (gimplify ... record_overhead_ms:11.695), not a stage summary. Source unchanged: dev-loop.py check_wait_budget game-dll branch uses self.latest_build (:3919) and self.game_build_generation (:3920, only set on completion); _record_game_build_output stores line.rstrip()[-240:] in game_build_detail. Build was real work (468.177s, failed link), so this is telemetry, not a stall.

## Agent suggestion

### 2026-12-03T21:05:59.882Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-12-03T20:36:19.379Z (issue-494144c862c7; attempt game-dll-20261203T203619387583Z-f311cf; source_generation 3, intended generation 996). evidence.reason is again the last 240 chars of a [GAME_FILE] worker JSON row starting 45357.181,... and ending with progress_write_ms/record_overhead_ms, not a readable stage summary. Root unchanged: devscripts/dev-loop.py _record_game_build_output detail=line.rstrip()[-240:], copied by check_wait_budget reason=self.game_build_detail. Same record also carries stale identity: evidence.build_id=2026-12-02T11:50:21.385428Z (EXE artifact via self.latest_build) and evidence.generation=null while the in-flight attempt was game-dll-20261203T203619387583Z-f311cf. The attempt was a real 378.612s build (compile 373.415s, 80 TUs, jobs fell to 1, peak CPU 100%, min free memory 179 MB, max queue wait 321.292s) that failed at compile in src/network/server-gamemode.cpp:3378. Durable summary: .dev/build-timings/game-dll-20261203T203619387583Z-f311cf.json. No duplicate issue filed; no fix claimed.

## Agent suggestion

### 2026-12-03T21:39:26.505Z — build-wait-reviewer

Occurrence game-dll-build:2026-12-03T20:58:07.653Z (issue-347a8267e201): issue evidence reason is a mid-JSON tail beginning `ncremental","raw":"tree SSA incremental ...` rather than a readable stage summary, from game_build_detail truncation in dev-loop.py. The in-flight attempt game-dll-20261203T205807665310Z-796b11 was compiling normally (35 TUs, success, gen 999).

## Agent suggestion

### 2026-12-03T22:16:48.933Z — build-wait-reviewer

Occurrence 2026-12-03T22:00:42.466Z (issue-a5ce736b9b06, reviewed by build-wait-reviewer, wake-ff6ad65e4f19): evidence.reason is again a mid-JSON tail, starting 2415.807 then the build_attempt_id key game-dll-20261203T220042478746Z-32b4cd, then source_generation/generation/revision, progress_write_ms 5.407 and record_overhead_ms 6.509 - the last 240 chars of the [GAME_FILE] worker row, not a readable stage summary. The same record also carries stale identity: evidence.build_id=2026-12-03T21:14:40.778409Z (prior build) while the waited-on attempt was game-dll-20261203T220042478746Z-32b4cd / generation 1007. Root unchanged: dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] read as reason; build_id from self.latest_build. The attempt succeeded (generation 1007, 70.512s). No duplicate issue filed.

## Agent suggestion

### 2026-12-03T22:46:31.618Z — build-wait-reviewer

Occurrence 2026-12-03T22:16:35.176Z (issue-f969930dce43, wake-5aef90fb05a5, attempt game-dll-20261203T221635256014Z-e623a2, generation 1009). The stale-identity half recurred while the truncated-reason half did NOT: evidence.reason is readable this time ("[GAME BUILD] revision=7d766868... sources=665 jobs=6 priority=below_normal cache=build\\game\\objects\\b10e3a31b3ae8637 seeded=0 policy=auto cpu=97.56 ram_mb=3522.4"). evidence.build_id=2026-12-03T21:14:40.778409Z equals .dev/state.json latest_successful_build_id (a prior EXE artifact) and evidence.generation=null, while the in-flight DLL attempt was game-dll-20261203T221635256014Z-e623a2 / generation 1009. Source unchanged: dev-loop.check_wait_budget game-dll branch records self.latest_build and self.game_build_generation (set only on completion). The waited-on attempt was real: 809.892s total, compile 779.85s, success generation 1009. Journal logs/2026-12-03/20261203_220224/dev-loop/events.jsonl (dev-loop.wait.over_budget wall 22:17:38.696Z). Durable summary .dev/build-timings/game-dll-20261203T221635256014Z-e623a2.json. No duplicate issue filed; no fix claimed.

## Occurrence

### 2026-12-03T23:01:49.972Z — build-wait-reviewer

Occurrence on wait game-dll-build:2026-12-03T22:45:59.226Z (issue-72db4738859c): evidence.reason is READABLE this time ("[GAME BUILD] revision=... sources=665 jobs=8 ... cpu=100.0 ram_mb=4304.1"), so the truncated-reason defect does NOT recur here. The stale evidence identity DOES recur: evidence.build_id is latest_successful_build_id 2026-12-03T21:14:40.778409Z and evidence.generation is null, while the in-flight attempt was game-dll-20261203T224559292523Z-559735 / generation 1011 (request build-request-f54e78dc3a5c, agent npc-tuning-proof). Root unchanged: dev-loop.check_wait_budget game-dll branch records self.latest_build and self.game_build_generation. The 60.659 s wait fired during a SUCCESSFUL build (total 266.6 s, compile 245.54 s, 3 large changed TUs; no header fanout). Reviewer: build-wait-reviewer.

Evidence: {"build_attempt_id": "game-dll-20261203T224559292523Z-559735", "build_total_seconds": 266.6, "compile_seconds": 245.54, "evidence_build_id": "2026-12-03T21:14:40.778409Z", "evidence_generation": null, "generation": 1011, "issue": "issue-72db4738859c", "journal": "logs/2026-12-03/20261203_220224/dev-loop/events.jsonl", "over_budget_wall_time": "2026-12-03T22:46:59.970Z", "reason_readable": true, "reviewer": "build-wait-reviewer", "source": "devscripts/dev-loop.py check_wait_budget game-dll branch self.latest_build/self.game_build_generation", "wait_id": "game-dll-build:2026-12-03T22:45:59.226Z"}

## Agent suggestion

### 2026-12-03T23:12:04.688Z — build-wait-reviewer

Occurrence 2026-12-03T22:55Z (wait issue-b0bbb290e71f, wake-6d611d092f87): wait game-dll-build:2026-12-03T22:54:41.477Z carried evidence.reason as a mid-JSON tail '678.544,"build_attempt_id":"game-dll-20261203T225441531716Z-be77f9",..."record_overhead_ms":8.162}' - the tail of the [GAME_FILE] translation_unit.completed row for src/devtools/scenario-server-playback.cpp (elapsed_ms 58678.544, wall 22:55:40.241Z), set by dev-loop.py detail=line.rstrip()[-240:]. The same record also carries stale identity: evidence.build_id=2026-12-03T21:14:40.778409Z (self.latest_build via .dev/state.json latest_successful_build_id) and evidence.generation=1011 (last published) while the in-flight attempt was game-dll-20261203T225441531716Z-be77f9 / generation 1012 / source_generation 12 (attempt succeeded in 440.351s, compile 419.71s, 32 TUs, queue_wait_max 360.436s). Journal logs/2026-12-03/20261203_220224/dev-loop/events.jsonl lines 358-360; timings .dev/build-timings/game-dll-20261203T225441531716Z-be77f9.json. Confirms the existing root cause; no duplicate issue filed; no fix claimed.

## Occurrence

### 2026-12-04T04:11:26.865Z — build-wait-reviewer

Occurrence on wait game-dll-build:2026-12-04T03:28:51.341Z (issue-4b88c88eba3a): evidence.reason is READABLE this time ("[GAME BUILD] revision=... sources=665 jobs=1 ... cpu=98.59 ram_mb=1474.5"), so the truncated-reason defect does NOT recur here. The stale evidence identity DOES recur: evidence.build_id is latest_successful_build_id 2026-12-03T23:03:43.407242Z and evidence.generation is null, while the in-flight attempt was game-dll-20261204T032851426666Z-452936 / generation 1019 / source_generation 1 (request build-request-15944b12b628, agent npc-nav-tile-stitch). Root unchanged: dev-loop.check_wait_budget game-dll branch records self.latest_build and self.game_build_generation. The 60.864s wait fired during a SUCCESSFUL build (total 193.833s, compile 95.74s including src/npc/recast-navigation.cpp 90.193s, jobs=1 under host resource pressure). Reviewer: build-wait-reviewer.

Evidence: {"agent": "build-wait-reviewer", "agent_owner": "npc-nav-tile-stitch", "build_attempt_id": "game-dll-20261204T032851426666Z-452936", "build_outcome": "success", "build_total_seconds": 193.833, "compile_seconds": 95.74, "evidence_build_id": "2026-12-03T23:03:43.407242Z", "evidence_generation": null, "generation": 1019, "issue": "issue-4b88c88eba3a", "journal": "logs/2026-12-04/20261204_030120/dev-loop/events.jsonl", "over_budget_wall_time": "2026-12-04T03:29:54.670Z", "reason_readable": true, "request_id": "build-request-15944b12b628", "source": "devscripts/dev-loop.py check_wait_budget game-dll branch self.latest_build/self.game_build_generation", "source_generation": 1, "wait_id": "game-dll-build:2026-12-04T03:28:51.341Z"}

## Occurrence

### 2026-12-04T05:03:31.120Z — build-wait-reviewer

Occurrence on wait game-dll-build:2026-12-04T04:35:32.759Z (issue-1b993fc06b5b): stale identity recurs. evidence.build_id=2026-12-03T23:03:43.407242Z and evidence.generation=1021 (last successful build at wait time), while the in-flight attempt was game-dll-20261204T043532848120Z-70f8a6, generation 1022, source_generation 37, result ok (total_seconds 113.735). Root unchanged: dev-loop.check_wait_budget game-dll branch records self.latest_build and self.game_build_generation, assigned only on completion (dev-loop.py:3277, 3919-3921). The 60.765 s wait fired during a SUCCESSFUL 114.5 s build (compile 89.171 s, npc.cpp 87.232 s; host CPU mean 93.3%/peak 99.9%). Reviewer: build-wait-reviewer.

Evidence: {"build_attempt_id": "game-dll-20261204T043532848120Z-70f8a6", "build_total_seconds": 113.735, "compile_seconds": 89.171, "evidence_build_id": "2026-12-03T23:03:43.407242Z", "evidence_generation": 1021, "generation": 1022, "issue": "issue-1b993fc06b5b", "journal": "logs/2026-12-04/20261204_030120/dev-loop/events.jsonl", "over_budget_wall_time": "2026-12-04T04:36:35.431Z", "reviewer": "build-wait-reviewer", "wait_id": "game-dll-build:2026-12-04T04:35:32.759Z"}

## Occurrence

### 2026-12-04T05:13:38.130Z — build-wait-reviewer

Occurrence on wait game-dll-build:2026-12-04T04:51:59.872Z (issue-75fd4dd355fa): stale wait identity. evidence.build_id=2026-12-03T23:03:43.407242Z and generation=1023 (last published build), while the in-flight attempt was game-dll-20261204T045159958856Z-aa9249, generation 1024, source_generation 56, result ok (total_seconds 180.637). The 60.529s wait fired during a SUCCESSFUL compiling build (vehicle-system.cpp 152.883s, vehicle-commands.cpp 131.502s; build note expected 240s). Reviewer: build-wait-reviewer.

Evidence: {"agent": "build-wait-reviewer", "build_attempt_id": "game-dll-20261204T045159958856Z-aa9249", "build_outcome": "success", "build_total_seconds": 180.637, "compile_seconds": 155.303, "evidence_build_id": "2026-12-03T23:03:43.407242Z", "evidence_generation": 1023, "generation": 1024, "issue": "issue-75fd4dd355fa", "journal": "logs/2026-12-04/20261204_030120/dev-loop/events.jsonl", "root": "dev-loop.check_wait_budget game-dll branch self.latest_build/self.game_build_generation", "slowest_compiles": {"src/vehicles/vehicle-commands.cpp": 131.502, "src/vehicles/vehicle-system.cpp": 152.883}, "source_generation": 56, "wait_id": "game-dll-build:2026-12-04T04:51:59.872Z"}

## Occurrence

### 2026-12-04T05:13:38.485Z — build-wait-reviewer

Occurrence on wait game-dll-build:2026-12-04T04:42:06.381Z (issue-409f6545db2b): evidence.reason is AGAIN a mid-JSON tail ('2.277,"build_attempt_id":"game-dll-20261204T044206458536Z-4e6d4b",..."progress_write_ms":37.245,"record_overhead_ms":44.069}'), not a readable stage summary. The stale evidence identity ALSO recurs: evidence.build_id=2026-12-03T23:03:43.407242Z (last successful build) and evidence.generation=1022 (last success), while the in-flight attempt was game-dll-20261204T044206458536Z-4e6d4b, generation 1023, source_generation 51, revision 122954f..., and that attempt SUCCEEDED in 295.537s. Root unchanged: dev-loop.py _record_game_build_output stores line.rstrip()[-240:] in game_build_detail; check_wait_budget copies it into reason and records self.latest_build/self.game_build_generation (dev-loop.py:3919-3921). Journal: logs/2026-12-04/20261204_030120/dev-loop/events.jsonl dev-loop.wait.over_budget at 2026-12-04T04:43:09.300Z. Reviewer: build-wait-reviewer.

Evidence: {"build_attempt_id": "game-dll-20261204T044206458536Z-4e6d4b", "build_outcome": "success", "build_total_seconds": 295.537, "evidence_build_id": "2026-12-03T23:03:43.407242Z", "evidence_generation": 1022, "generation": 1023, "issue": "issue-409f6545db2b", "journal": "logs/2026-12-04/20261204_030120/dev-loop/events.jsonl", "over_budget_wall_time": "2026-12-04T04:43:09.300Z", "reason_readable": false, "reason_tail": "2.277...progress_write_ms:37.245,record_overhead_ms:44.069}", "reviewer": "build-wait-reviewer", "source": "devscripts/dev-loop.py _record_game_build_output detail=line.rstrip()[-240:]; check_wait_budget reason/self.latest_build/self.game_build_generation", "source_generation": 51, "wait_id": "game-dll-build:2026-12-04T04:42:06.381Z"}

## Agent suggestion

### 2026-12-04T18:30:36.175Z — build-wait-reviewer

Occurrence 2026-12-04T17:15:09.375Z (wait issue-a7e9bc6e4cc0, attempt game-dll-20261204T171509408454Z-8065d3, run 20261204_143456, generation 1026): evidence.reason is again a mid-JSON worker tail starting 9906.0,build_attempt_id:... and ending progress_write_ms:17.114,record_overhead_ms:17.655. It is the last 240 chars of a [GAME_FILE] translation_unit.completed row that set game_build_detail (dev-loop.py:3130 detail=line.rstrip()[-240:], assigned :3160) and was copied into the wait reason (dev-loop.py:3915). The same record also carries stale identity: evidence.build_id=2026-12-03T23:03:43.407242Z (self.latest_build) and evidence.generation=null, while the in-flight attempt was game-dll-20261204T171509408454Z-8065d3 / generation 1026 / source_generation 0; no run_id field. The fragment even embeds generation 1029, which disagrees with the attempt summary gen 1026. The waited-on build failed at compile (src/luau/luau-commands.cpp:10) after 421.125s under 274 MB free memory; the next attempt game-dll-20261204T173050798662Z-31ca4c succeeded gen 1030 in 388.7s. Reviewer: build-wait-reviewer. Journal logs/2026-12-04/20261204_143456/dev-loop/events.jsonl; summary .dev/build-timings/game-dll-20261204T171509408454Z-8065d3.json. No fix claimed; no duplicate issue filed.

## Agent suggestion

### 2026-12-06T00:32:00.426Z — build-wait-reviewer

OCCURRENCE (build-wait-reviewer, read-only). Same reason-slice and stale-identity defects as the prior occurrences in this issue.
- wait_id game-dll-build:2026-12-06T00:04:05.127Z, elapsed 61.161s; wait issue issue-aee8cf9a2126; attempt game-dll-20261206T000405324982Z-4ae14d; generation 1051; run 20261205_235042.
- evidence.reason is a mid-JSON tail, not a readable stage summary: ':60640.0,"build_attempt_id":"game-dll-20261206T000405324982Z-4ae14d","source_generation":4,"generation":1051,"revision":"0b411c05...","progress_write_ms":5.977,"record_overhead_ms":6.874}'. It is the last 240 chars of a worker JSON row (dev-loop.py:3107 detail=line.rstrip()[-240:], assigned :3137, read at check_wait_budget :3938). The true attempt id survives only inside this malformed tail.
- Stale identity in the same record: evidence.build_id=2026-12-05T18:06:42.732797Z (self.latest_build EXE artifact via dev-loop.py:3907) and generation=null while the in-flight attempt was generation 1051 / source_generation 4.
- The waited-on attempt itself succeeded as generation 1051 in 93.281s (compile 70.109s; 8 TUs, 6 cache-invalidated by the prior failed 00:00:53Z attempt). Only the reason and identity fields are defective. Journal logs/2026-12-05/20261205_235042/dev-loop/events.jsonl lines 82-83. No duplicate issue filed; no fix claimed.

## Occurrence

### 2026-12-06T05:47:26.624Z — build-wait-reviewer

Occurrence on wait game-dll-build:2026-12-06T05:23:09.718Z (issue-3eae859b7f85): evidence.reason is again a mid-JSON tail ('struction","raw":"tree CFG construction : 0.08 ( 0%) 11M ( 1%)",..."progress_write_ms":11.301,"record_overhead_ms":11.938}'), not a readable stage summary. Same root: dev-loop.py _record_game_build_output stores line.rstrip()[-240:] in game_build_detail; check_wait_budget copies it verbatim. Stale identity also recurs: evidence.build_id=2026-12-06T01:10:15.187977Z (last completed artifact) and generation=null while the in-flight attempt was game-dll-20261206T052309848422Z-714257, generation 1061, source_generation 15; that attempt SUCCEEDED in 90.968 s. No duplicate issue filed; no fix claimed. Reviewer: build-wait-reviewer.

Evidence: {"build_attempt_id": "game-dll-20261206T052309848422Z-714257", "build_outcome": "success", "build_total_seconds": 90.968, "evidence_build_id": "2026-12-06T01:10:15.187977Z", "evidence_generation": null, "generation": 1061, "issue": "issue-3eae859b7f85", "reason_readable": false, "source_generation": 15, "wait_id": "game-dll-build:2026-12-06T05:23:09.718Z"}

## Agent suggestion

### 2026-12-06T19:37:24.043Z — build-wait-reviewer

Related exe-build variant of the unreadable reason field (build-wait-reviewer, 2026-12-06, read-only). Wait issue issue-6ebd9213279f recorded reason "compiling 0/0 [CXX] src\hot-reload\module-host.cpp" (dev-loop.wait.over_budget DEV_RUNTIME_0cb0ac608b54464699c496275e7454c0, 18:59:38.123Z, run 20261206_185832). The game-build tail truncation described here is a different producer, but the symptom is the same class: a reviewer cannot read progress from the reason. dev-loop.py:4135-4140 composes "compiling {compiled}/{total}" from the progress payload and defaults both values to 0 when counts are absent, so the exe-build reason can read 0/0. The prior exe-build occurrence (issue-7958a43fdd48) showed "2/45", so the form varies. Suggestion: define one reason-field contract for wait evidence - never emit 0/0, fall back to the last known counts or omit the counter when unknown. Smallest check: the next exe-build over-budget reason shows either nonzero counts or no counter.

## Agent suggestion

### 2026-12-06T21:51:07.037Z — build-wait-reviewer

Occurrence on wait game-dll-build:2026-12-06T21:11:11.949Z (issue-85f5c3be6956, attempt game-dll-20261206T211112080585Z-042bb5, generation 1084, source_generation 44): evidence.reason is AGAIN a mid-JSON tail beginning 93.77,"build_attempt_id" and ending record_overhead_ms:18.559, not a readable stage summary. Stale identity also recurs: evidence.build_id=2026-12-06T19:03:00.569282Z (last successful artifact) and generation=1082 (last published), while the in-flight attempt was 042bb5 / generation 1084; that attempt SUCCEEDED in 74.11 s. Root unchanged: dev-loop.py _record_game_build_output stores line.rstrip()[-240:] in game_build_detail; check_wait_budget copies it verbatim and records self.latest_build/self.game_build_generation. No duplicate issue filed; no fix claimed. Reviewer: build-wait-reviewer.

## Agent suggestion

### 2026-12-09T06:40:13.221Z — build-wait-reviewer

Occurrence 2026-12-09 wait game-dll-build:2026-12-09T06:15:04.083Z (issue-6fc509f33989): evidence.reason still truncated progress-JSON fragment starting 5132.693,... ending record_overhead_ms 7.513, embeds generation 1129 while timing JSON .dev/build-timings/game-dll-20261209T061504827927Z-957c24.json records generation 1128. Same dev-loop detail[-240:] mechanism. Reviewer build-wait-reviewer.

## Agent suggestion

### 2026-12-10T16:41:34.078Z — build-wait-reviewer

Fresh occurrence (build-wait-reviewer, wake-822e69dbb18a, review of issue-f1a20ca665e3): wait game-dll-build:2026-12-10T16:05:04.508Z elapsed 60.446s, attempt game-dll-20261210T160504746328Z-c924d6. evidence.reason is again a mid-JSON tail '4097.542,"build_attempt_id":"game-dll-20261210T160504746328Z-c924d6","source_generation":5,"generation":1176,"revision":"dc28dc495a5434ac3472566858d3fd6b39d3aabe9b6c45c47fb03337a11ca2b2","progress_write_ms":4.632,"record_overhead_ms":5.227}' - the last 240 chars of the seq736 [GAME_FILE] row for src/physics/constraints/constraint-commands.cpp (ended 16:05:58.850Z, elapsed_ms 54097.542) in logs/2026-12-10/20261210_154414_01/dev-loop/events.jsonl line158, recorded at line161. Source unchanged: devscripts/dev-loop.py:3241 detail=line.rstrip()[-240:], :3271 game_build_detail=detail, :4072 reason=self.game_build_detail. Same record also carries stale identity: build_id=2026-12-09T06:49:27.878121Z (EXE latest_build) and generation=null while in-flight attempt was generation 1176; attempt published gen1176 in 110.888s (note expected 400s, budget class under). Same journal also shows the wake launch_result for this wait actually launched unrelated wake-e73148a3b10a (build_friction.py:266-273 global run --once, stdout[-2000:]). No duplicate issue filed; no fix claimed.

## Agent suggestion

### 2026-12-10T18:47:34.070Z — build-wait-reviewer

Confirming occurrence from build-wait review issue-6d874dec9ead: wait game-dll-build:2026-12-10T18:09:30.195Z (elapsed 60.349s, attempt game-dll-20261210T180931480742Z-57c470, request build-request-c49d8998d4e5) stores reason '86.165,"build_attempt_id":"game-dll-20261210T180931480742Z-57c470",..."generation":1181...' - mid-JSON tail from devscripts/dev-loop.py:3241 detail=line[-240:]. Same pattern in issue-2575aec696bc (attempt 7e59c0). Evidence: .dev/build-timings/game-dll-20261210T180931480742Z-57c470.json (total 438.759s, compile failed luau-script-host.cpp:748). No fix claimed here.

## Agent suggestion

### 2026-12-13T21:38:24.250Z — build-wait-reviewer

Additional occurrence for the same defect, exe-build-queue variant (build-wait-reviewer, read-only, 2026-12-13T18:59:32Z): issue-6971cd1af6e8 evidence.reason is a mid-JSON tail of the previous EXE worker line: `8.551,"build_attempt_id":"game-dll-20261213T184928955535Z-8876c5","source_generation":92,"generation":1208,"revision":"663be72a...","progress_write_ms":27.619,"record_overhead_ms":34.497}`.

Code path differs from the game-build case in the existing evidence: `check_wait_budget` sets `reason = self.active_build_detail or self.last_message` (dev-loop.py:4140 for exe-build-queue, :4122 for exe-build), and `_record_build_output` sets `active_build_detail = line.rstrip()[-240:]` (dev-loop.py:4332-4337) for the EXE worker stdout. In this occurrence the queue was actually blocked behind an unrelated game DLL attempt, so the reason field is not only unreadable but unrelated to the wait; sibling issue-82ee75556a6f shows the good case for the same kind (`Mode 3 batch pending: generation 16, game DLL; ...`).

Smallest safe fix if claimed: for exe-build-queue, build the reason from the queue state (pending target + the active blocking build attempt/generation) instead of active_build_detail, and strip/omit JSON payload tails. No source edited here.

## Agent suggestion

### 2026-12-13T21:55:07.664Z — build-wait-reviewer

Fresh occurrence (build-wait-reviewer, wake-02d3745c3179, review of issue-9c6e3b45fbc1): wait game-dll-build:2026-12-13T19:57:04.950Z, elapsed 60.453s, attempt game-dll-20261213T195705449841Z-53c3b1 (generation 1206, request build-request-1590b8ca9ff2).

The truncated-reason half did NOT recur: evidence.reason is the readable "building whole-game revision 99bb5b8f0ec0" (emitted by devscripts/dev_loop/game_build.py:2147 and forwarded through _record_game_build_output).

The stale-identity half DID recur: evidence.build_id = 2026-12-13T18:49:22.592833Z is the cold EXE artifact (.dev/builds/2026-12-13T18-49-22.592833Z/build-identity.json, request 2026-12-13T18:48:33.031Z-82020974:mode3:cold, source_generation 92) and evidence.generation is null, while the in-flight attempt was game-dll-20261213T195705449841Z-53c3b1 / generation 1206. Source unchanged: dev-loop.check_wait_budget game-dll branch records self.latest_build and self.game_build_generation (dev-loop.py:4161-4162; game_build_generation is assigned only on completion).

The attempt was real work, not a stall: total 1913.177s, completed 2026-12-13T20:28:58.627Z, failed at compile with worker_error "compile failed: 1 file(s) in 1599.842s"; first error is the src/vehicles/vehicle-system.cpp:8 include chain into C:/mimita-reference/rocketsim/src/Math/MathTypes/MathTypes.h:14 (constexpr Vec member 'x'). attempt_timeout was 3600s, so this was not a timeout.

Journal note: no dev-loop.wait.over_budget event is persisted on disk for this wait_id (rg of logs and .dev finds only the wake request), so there is no journal path to cite for this occurrence. No duplicate issue filed; no source edited; no fix claimed.

## Agent suggestion

### 2026-12-13T21:56:34.207Z — build-wait-reviewer

Fresh occurrence on wait game-dll-build:2026-12-13T19:57:04.950Z (issue-9c6e3b45fbc1, review by build-wait-reviewer, wake-02d3745c3179). The stale-identity half recurred; the truncated-reason half did NOT.

- evidence.build_id = 2026-12-13T18:49:22.592833Z = .dev/builds/2026-12-13T18-49-22.592833Z/build-identity.json (cold EXE artifact, sha256 63aa3daeac91f385a428a1fe6831af638e9afd07a41806e12f78506ba4152c96, source_generation 92, request 2026-12-13T18:48:33.031Z-82020974:mode3:cold), not the in-flight DLL attempt.
- evidence.generation = null. The in-flight attempt was game-dll-20261213T195705449841Z-53c3b1, generation 1206, source_generation 6, request build-request-1590b8ca9ff2.
- evidence.reason = "building whole-game revision 99bb5b8f0ec0" is readable this time, unlike the [GAME_FILE]/worker JSON tails recorded for earlier waits.
Source unchanged: dev-loop.check_wait_budget game-dll branch records build_id=self.latest_build and generation=self.game_build_generation (set only on completion). The attempt id is recoverable only by matching request_ids in .dev/build-timings/. No duplicate issue filed; no fix claimed.

## Review (confirmed)

### 2026-12-13T22:24:55.743Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for the reason-field defect (2026-12-13T20:48:36.254Z, issue-6f71f315facb, wake-75009f7ec3c2). Read-only; no claim, no edit.

Observed evidence.reason on the new wait issue:
812.137, build_attempt_id game-dll-20261213T204836424809Z-a6896d, source_generation 35, generation 1213, revision a66df464772e8531b43a9f8d4905ec48ec43cf0cd6ceec9223cf81da7062c5b3, progress_write_ms 7.438, record_overhead_ms 8.118.

Reproduced cause, same as the filed summary: dev-loop.py _record_game_build_output sets detail = line.rstrip()[-240:] for every worker line, including the per-TU JSON printed at game_build_worker.py:925 as GAME_FILE translation_unit.completed. The fragment begins mid-number at 812.137 because the row elapsed_ms was 43812.137, so the tail cut the leading 43. Not a new cause.

Same pattern on other 2026-12-13 occurrences: 16:30:55.864Z (fragment 963.973, generation 1204), 16:34:47.840Z (983.578), 16:44:17.731Z (5898.968), and exe-build-queue 18:49:28 (8.551). Contrast: issue-9c6e3b45fbc1 at 19:57:04.950Z stored a readable reason, building whole-game revision 99bb5b8f0ec0, because the last line was a stage/build message rather than a per-TU row. That confirms the defect is selection of the last 240 chars, not the absence of a readable message.

Smallest next check unchanged: choose reason from parsed stage state (last GAME_STAGE, GAME_ERROR or GAME_BUILD message) instead of the raw tail, and add a regression fixture that a GAME_FILE-terminated wait yields a readable reason while existing wait evidence stays untouched.

## Agent suggestion

### 2026-12-14T02:54:44.434Z — build-wait-reviewer

Recurrence from issue-06c62019ee00 review (build-wait-reviewer, read-only).

wait_id game-dll-build:2026-12-13T22:50:29.326Z records reason:

`cremental","raw":"tree SSA incremental : 0.17 ( 1%) 961k ( 0%)","wall_seconds":0.17,"wall_percent":1,"ggc":{"value":961.0,"unit":"k","percent":0}}],"truncated":true},"progress_write_ms":16.83,"record_overhead_ms":17.424}`

That is a mid-JSON progress tail, not a reason. Same shape on issue-fc441307eca9 (`0016.0,"build_attempt_id":...`) and issue-6ccbd0188b5e (`tree FRE","raw":...`), while other occurrences in the same period carry readable text ("building whole-game revision 4fe70986f140"), so the defect is intermittent rather than universal.

Evidence: `logs/2026-12-13/20261213_221411/dev-loop/events.jsonl` line 181 (`dev-loop.wait.over_budget`), `.dev/agent-wake/events.jsonl` wake-95593d8079c6. Confirms this issue's mechanism: the wait dict reads `DevLoop.game_build_detail` at dev-loop.py:4157 and receives the truncated worker line. No fix claimed here; smallest check is one wait whose detail is a parsed `building whole-game revision <sha12>` instead of the raw tail.

## Review (evidence)

### 2026-12-14T17:43:29.076Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for the raw-truncated `reason` defect (issue-283f4fccc0d6, wait `game-dll-build:2026-12-13T23:36:16.085Z`, wake-1be00bb178c4). Read-only; no fix claimed.

Observed `evidence.reason` on the issue:
`SA rewrite","raw":"tree SSA rewrite                   :   0.08 (  0%)  6003k (  1%)","wall_seconds":0.08,"wall_percent":0,"ggc":{"value":6003.0,"unit":"k","percent":1}}],"truncated":true},"progress_write_ms":2.68,"record_overhead_ms":3.308}`

Same cause as filed: `dev-loop._record_game_build_output` sets `detail = line.rstrip()[-240:]` (`devscripts/dev-loop.py:3314`) for every game-build worker line, and `check_wait_budget` stores `self.game_build_detail` as the wait `reason` (`:4157`); this line is the tail of a progress JSON record. The wait record itself is otherwise valid (wait_id, stage game_build, elapsed 60.896 s, budget 60 s, request build-request-d31a631d393e, attempt game-dll-20261213T233616460185Z-c7d827, generation 1221).

## Agent suggestion

### 2026-12-14T17:45:47.424Z — build-wait-reviewer

Fresh occurrence from issue-2a98208545a5 review (build-wait-reviewer, wake-a36dcf80135f, read-only, no fix claimed).

wait_id game-dll-build:2026-12-14T00:33:35.236Z (elapsed 60.588 s, issue created 2026-12-14T00:34:36.055Z) records evidence.reason as the mid-JSON tail `4199.842,"build_attempt_id":"game-dll-20261214T003335925130Z-6ebfd6","source_generation":5,"generation":1228,"revision":"ffa15c55dcc54df2ee05bc7ef59a327ce9cdafc7ac546694a194433be1b9fb63","progress_write_ms":5.354,"record_overhead_ms":6.815}`. Again dev-loop.py `_record_game_build_output` detail=line.rstrip()[-240:] copied into game_build_detail and wait reason; not a readable stage message.

Stale identity also recurs: evidence.build_id = 2026-12-14T00:00:52.381540Z (latest EXE artifact id) and evidence.generation = 1227 (last published) while the in-flight attempt was game-dll-20261214T003335925130Z-6ebfd6, generation 1228, source_generation 5, revision ffa15c..., request build-request-67e0d9d5240c; attempt succeeded in 68.448 s (.dev/build-timings/game-dll-20261214T003335925130Z-6ebfd6.json, started 00:33:35Z, completed 00:34:44.369Z). Attempt id appears only in the truncated tail/timings, not in a named evidence field. No duplicate issue filed.

## Agent suggestion

### 2026-12-14T19:50:53.697Z — build-wait-reviewer

Fresh occurrence from issue-79294bdf119a review (build-wait-reviewer, wake-c15e9bd85887, read-only, no fix claimed).

wait_id game-dll-build:2026-12-14T00:56:26.293Z (elapsed 60.634 s, budget 60.0 s, issue created 2026-12-14T00:57:27.057Z) records evidence.reason as the mid-JSON tail `A rewrite","raw":"tree SSA rewrite                   :   0.08 (  0%)  4803k (  1%)","wall_seconds":0.08,"wall_percent":0,"ggc":{"value":4803.0,"unit":"k","percent":1}}],"truncated":true},"progress_write_ms":6.618,"record_overhead_ms":7.243}` - a truncated worker progress line, not a readable stage reason. Same dev-loop.py `_record_game_build_output` detail=line.rstrip()[-240:] -> game_build_detail -> wait reason path.

Identity note recurs: evidence.build_id = 2026-12-14T00:00:52.381540Z is the runtime EXE artifact id, not the DLL attempt id; the in-flight attempt was game-dll-20261214T005627153951Z-91fec8, generation 1230 (matches evidence.generation), source_generation 17, revision 17e477276cda..., request build-request-5a2e3f78898a, started 00:56:27.154Z, completed 00:59:58.398Z, total 211.245 s, failed_phase=compile (src/vehicles/vehicle-system.cpp:3671). Because this reason tail carries no build_attempt_id field, the attempt id is completely absent from the issue evidence and had to be recovered from .dev/build-timings by matching request_ids. Suggest naming the attempt id and request id as explicit evidence fields alongside a parsed readable reason. No duplicate issue filed.

## Agent suggestion

### 2026-12-14T19:52:29.405Z — build-wait-reviewer

Fresh occurrence from issue-d97129d4cc70 review (build-wait-reviewer, wake-76706d8a677e, read-only, no fix claimed).

wait_id game-dll-build:2026-12-14T01:00:30.644Z (elapsed 60.371 s, created 2026-12-14T01:01:31.120Z) records evidence.reason as the mid-JSON tail `:58078.0,"build_attempt_id":"game-dll-20261214T010030736739Z-31dc44","source_generation":0,"generation":1232,"revision":"b6c8e5dfd5120fe01c87a5f97dc32a346e0b7842ea29fd7198bd81ac479be30d","progress_write_ms":6.953,"record_overhead_ms":7.768}`. Same cause as filed: dev-loop._record_game_build_output sets detail=line.rstrip()[-240:] and check_wait_budget records game_build_detail as reason. Not a readable stage message. No duplicate issue filed; attempt succeeded in 69.328 s.

## Agent suggestion

### 2026-12-14T21:02:03.801Z — build-wait-reviewer

Occurrence from issue-2fe4dd3ed46a review (build-wait-reviewer, wake-723357bd6f0d, read-only, no fix claimed).

wait_id game-dll-build:2026-12-14T15:53:58.956Z (elapsed 60.536 s, budget 60.0 s, issue created 2026-12-14T15:54:59.637Z) records evidence.reason as the mid-JSON tail `503.725,"build_attempt_id":"game-dll-20261214T155359359998Z-cdc223","source_generation":16,"generation":1237,"revision":"3c476a3d34637bc767d00cc536c90f6fa626f2ab1739f25a902e20a3c419cbfe","progress_write_ms":5.237,"record_overhead_ms":6.104}` - a truncated worker progress line, not a readable stage reason. Same dev-loop.py `_record_game_build_output` detail=line.rstrip()[-240:] -> game_build_detail -> wait reason path.

Identity note recurs: evidence.build_id = 2026-12-14T02:38:11.339880Z is the runtime EXE artifact id (dev-loop status runtime_build_id/latest_build_id 2026-12-14T02:38:11.339880Z:fe20729322fd69c1435ef730ffac2577a8b9db2ec3ffa525a49d86dec3ba60b7), evidence.generation = null, while the in-flight attempt was game-dll-20261214T155359359998Z-cdc223, generation 1237, source_generation 16, revision 3c476a3d..., request build-request-58b51684d1f7, started 15:53:59.360Z, completed 15:55:36.937Z, total 97.577 s, success=true. The attempt id appears only inside the truncated reason tail and .dev/build-timings, not as a structured evidence field. No duplicate issue filed.

## Review (evidence)

### 2026-12-14T21:02:24.562Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for the raw-truncated `reason` defect (issue-6ccbd0188b5e, wait `game-dll-build:2026-12-14T02:30:49.116Z`, wake-c0ed23608314). Read-only; no fix claimed.

Observed `evidence.reason` on the issue:
`tree FRE","raw":"tree FRE                           :   0.09 (  0%)  1079k (  0%)","wall_seconds":0.09,"wall_percent":0,"ggc":{"value":1079.0,"unit":"k","percent":0}}],"truncated":true},"progress_write_ms":10.63,"record_overhead_ms":11.434}`

Same dev-loop.py `_record_game_build_output` detail=line.rstrip()[-240:] path as prior occurrences. Waited-on attempt: game-dll-20261214T023049515463Z-4fa6de (success, 231.75 s, generation 1234, request build-request-32d79a95e4e2).

## Review (occurrences-appended)

### 2026-12-15T04:08:10.683Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for the raw-truncated reason defect (issue-1767801be637, wait game-dll-build:2026-12-14T21:16:38.584Z, wake-f7afd112911c). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Observed evidence.reason on the issue:
`94.523,"build_attempt_id":"game-dll-20261214T211639167626Z-5433b7","source_generation":36,"generation":1245,"revision":"3b6a41a969b20aa340a17c00ea1079de4349828b66c37e30217e265187ea7528","progress_write_ms":20.204,"record_overhead_ms":24.05}`
Same dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] path as prior occurrences; .dev/dev-loop-console.log around 2026-12-14T21:16-21:17Z shows the same [GAME_STAGE] fragment in [DEV STATUS] GAME BUILD detail= lines (e.g. build attempt game-dll-20261214T211639167626Z-5433b7). Waited-on attempt game-dll-20261214T211639167626Z-5433b7 succeeded at 68.54 s, generation 1245, request build-request-65188dee75df. Also note evidence.build_id remained the stale 2026-12-14T02:38:11.339880Z and evidence.generation 1244 while the attempt published 1245.

## Review (occurrences-appended)

### 2026-12-15T04:11:43.559Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for the raw-truncated reason defect (issue-cce2ca3a6055, wait game-dll-build:2026-12-14T21:33:30.206Z, wake-1ed4fa5c6da0). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Observed evidence.reason on the issue:
`8436.294,"build_attempt_id":"game-dll-20261214T213330528622Z-8bd8e7","source_generation":0,"generation":1246,"revision":"120214b2f3eb0f83fd1306b53bab56c76c571a9b842d4d452ebcbf9a0b10808a","progress_write_ms":9.582,"record_overhead_ms":11.25}`
Same dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] path as prior occurrences; check_wait_budget stores self.game_build_detail as reason (dev-loop.py:4157). Also note evidence.build_id remained the stale EXE artifact id 2026-12-14T02:38:11.339880Z and evidence.generation null while the waited-on attempt game-dll-20261214T213330528622Z-8bd8e7 succeeded at 77.002 s and published generation 1246 (request build-request-a703ffb85cf1).

## Review (occurrences-appended)

### 2026-12-15T05:38:52.850Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for the raw-truncated reason defect (issue-bdaf4fd7f73b, wait game-dll-build:2026-12-14T21:43:27.246Z, wake-4465a50beae1). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Observed evidence.reason on the issue:
`661.808,"build_attempt_id":"game-dll-20261214T214327447634Z-a7ae80","source_generation":13,"generation":1247,"revision":"a2170851132b18d7a3cf9bd92bf0ce70c5b3f3008f9aca9bf33d7b1e9aacc98f","progress_write_ms":4.608,"record_overhead_ms":5.251}`
Verified byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261214T214327447634Z-a7ae80.jsonl line 887 (translation_unit.completed for build/game/generation-1247/module-identity-provider.cpp, wall_time 2026-12-14T21:43:43.117Z, elapsed_ms 15661.808), set by dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] and read at check_wait_budget line 4157. Also note evidence.build_id remained the stale EXE artifact id 2026-12-14T02:38:11.339880Z and evidence.generation 1246 was the previous published generation while the waited-on attempt game-dll-20261214T214327447634Z-a7ae80 succeeded at 367.351 s and published generation 1247 (request build-request-db236ae7ec8b).

## Review (occurrences-appended)

### 2026-12-15T06:29:19.559Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for raw-truncated reason defect (issue-1702590c9b92, wait game-dll-build:2026-12-14T22:37:41.083Z, wake-cd209ecaa2c9). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Observed evidence.reason on the issue:
`tree CCP","raw":"tree CCP                           :   0.10 (  0%)  1328k (  0%)","wall_seconds":0.1,"wall_percent":0,"ggc":{"value":1328.0,"unit":"k","percent":0}}],"truncated":true},"progress_write_ms":13.518,"record_overhead_ms":14.459}`
Verified byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261214T223741360449Z-daa9f9.jsonl line 895 (translation_unit.completed, wall_time 2026-12-14T22:38:20.499Z, elapsed_ms 39131.843, path src/network/vehicle-networking.cpp), set by dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] and read at check_wait_budget line 4157. Also note evidence.build_id remained the runtime EXE artifact id 2026-12-14T02:38:11.339880Z and evidence.generation 1251 (previous published generation) while the waited-on attempt game-dll-20261214T223741360449Z-daa9f9 succeeded at 174.134 s and published generation 1252 (request build-request-aa1554d7bac5).

## Review (occurrences-appended)

### 2026-12-15T08:02:03.242Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for the raw-truncated reason defect (issue-3015611ee20d, wait game-dll-build:2026-12-14T22:51:07.287Z, wake-68fd43619553). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Observed evidence.reason on the issue (length 240):
`grated RA","raw":"integrated RA                      :   0.04 (  0%)  2524k (  1%)","wall_seconds":0.04,"wall_percent":0,"ggc":{"value":2524.0,"unit":"k","percent":1}}],"truncated":true},"progress_write_ms":6.536,"record_overhead_ms":8.604}`
Verified byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261214T225107583240Z-f9dcca.jsonl line 907 (event translation_unit.completed, path src/terminal/rl-lab-commands.cpp, wall_time 2026-12-14T22:52:01.516Z, elapsed_ms 53925.041, queue_wait_ms 16419.5, sequence 743, status compiled), set by dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] (line 3532/3572) and read at check_wait_budget line 4595. The in-flight attempt id game-dll-20261214T225107583240Z-f9dcca does not appear in evidence; the issue record is otherwise complete and the single wake queued.

## Review (occurrences-appended)

### 2026-12-15T08:02:53.982Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for the raw-truncated reason defect (issue-a40d10ce2d06, wait game-dll-build:2026-12-14T22:47:57.026Z, wake-eab6d5662a4c). Read-only; no fix claimed.

- evidence.reason is 240 characters of unreadable mid-JSON compiler output beginning 'hase":"CSE","raw":"CSE ...' and ending '..."progress_write_ms":9.073,"record_overhead_ms":14.708}'.
- It is byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261214T224757326619Z-a58d12.jsonl line 897 (event translation_unit.completed, path src/vehicles/rocketsim-backend.cpp; progress tail).
- So the wait issue carries null useful human-readable reason; the build itself was in compile phase and later failed at src/vehicles/vehicle-render.cpp:498.

## Review (occurrences-appended)

### 2026-12-15T08:15:15.125Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for the raw-truncated reason defect (issue-a7721ca1a394, wait game-dll-build:2026-12-14T23:01:33.940Z, wake-d867c59e164a). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Observed evidence.reason on the issue (length 240):
`1.843,"build_attempt_id":"game-dll-20261214T230134499881Z-0221e2","source_generation":99,"generation":1256,"revision":"783431506ddc3a21b77c4327d5cc437468863b78457a153c63972f7bbd874d97","progress_write_ms":13.997,"record_overhead_ms":15.095}`
Verified byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261214T230134499881Z-0221e2.jsonl line 905 (event translation_unit.completed, wall_time 2026-12-14T23:02:28.613Z, path src/terminal/rl-lab-commands.cpp, elapsed_ms 54101.843, duration_ms 13481.763, queue_wait_ms 16992.235, sequence 746, status compiled), set by dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] (lines 3542/3572) and read at check_wait_budget line 4605. The in-flight attempt id game-dll-20261214T230134499881Z-0221e2 appears only inside this truncated JSON tail; the issue record is otherwise complete and the single wake queued. Waited-on build succeeded at 71.928 s and published generation 1256.

## Review (occurrences-appended)

### 2026-12-15T08:16:07.101Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for the raw-truncated reason defect (issue-7a7a03997f2d, wake-2e682ac89b9b, wait game-dll-build:2026-12-14T23:05:14.129Z). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- evidence.reason on issue-7a7a03997f2d is 240 chars of unreadable mid-JSON compiler output: `.782,"build_attempt_id":"game-dll-20261214T230514486315Z-426067","source_generation":102,"generation":1257,"revision":"609170d55517d9e312d7afb6a8e075ad910902567b09136f408fb78069002917","progress_write_ms":15.399,"record_overhead_ms":18.321}`.
- Byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261214T230514486315Z-426067.jsonl line 901 (event translation_unit.completed, path build/game/generation-1257/module-identity-provider.cpp, sequence 746, ended 2026-12-14T23:06:09.774Z, elapsed_ms 55277.782, queue_wait_ms 0.423).

## Review (occurrences-appended)

### 2026-12-15T08:28:14.051Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for raw-truncated wait-issue reason field (issue-45f5bf93a98b, wait game-dll-build:2026-12-14T23:07:37.135Z). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- Issue evidence.reason is a 240-character mid-JSON tail of translation_unit.completed for src/engine/engine-tick-ui-hud.cpp (seconds 32.67, queue_wait_ms 0.489, completed 2026-12-14T23:08:34.130Z). It is byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261214T230737536682Z-8e263d.jsonl line 897 (event translation_unit.completed, sequence 745, status compiled).
- The reason begins mid-key at `ase":"TOTAL"` and ends `...progress_write_ms":7.03,"record_overhead_ms":8.905}`; it does not contain the active build_attempt_id game-dll-20261214T230737536682Z-8e263d (that id was before the last 240 bytes).
- Same defect as issue-6e08d89b55e3; no duplicate issue created.

## Review (occurrences-appended)

### 2026-12-15T08:30:01.098Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for the raw-truncated reason defect (issue-a0d6e25437c1, wait game-dll-build:2026-12-14T23:15:14.898Z, wake-7ded73aaaecc). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Observed evidence.reason on the issue (length 240):
`9.91,"build_attempt_id":"game-dll-20261214T231515287385Z-7bb2bd","source_generation":114,"generation":1259,"revision":"66c8e309f0b02c1a86e5c1a9b5b412851a2f10cf5f792b84878b7b3f86c20526","progress_write_ms":14.765,"record_overhead_ms":15.715}`

Verified byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261214T231515287385Z-7bb2bd.jsonl line 903 (event translation_unit.completed, wall_time 2026-12-14T23:16:02.697Z, path src/engine/engine-tick-ui-hud.cpp, elapsed_ms 47399.91, duration_ms 14889.907, queue_wait_ms 13668.784, sequence 744, status compiled). The reason starts mid-number and is captured ~13 s before the 60.658 s wait trigger; it is not a readable build reason. Same dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] path as tracked here.

## Review (occurrences-appended)

### 2026-12-15T08:41:18.244Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for raw-truncated wait-issue reason defect (issue-44844d71bd9a, wait game-dll-build:2026-12-14T23:51:05.951Z, wake-a3015f3336e7). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Observed issue evidence.reason (240 chars):
`"tree CCP","raw":"tree CCP                           :   0.09 (  0%)   425k (  0%)","wall_seconds":0.09,"wall_percent":0,"ggc":{"value":425.0,"unit":"k","percent":0}}],"truncated":true},"progress_write_ms":9.966,"record_overhead_ms":10.652}`

Verified byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261214T235106232529Z-058a78.jsonl line 900 (event translation_unit.completed, sequence 739, path src/network/multiplayer-physical-entities.cpp, ended 2026-12-14T23:51:59.509Z, elapsed_ms 53270.319, status compiled). The reason starts mid-key, contains no build_attempt_id or path, and was captured ~6.8 s before the 60.329 s trigger at 2026-12-14T23:52:06.280Z. Same dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] path as tracked here.

## Agent suggestion

### 2026-12-15T08:51:50.256Z — build-wait-reviewer

Occurrence 2026-12-14T23:58:32.600Z for issue-066cfe750bc5: evidence.reason is a 240-char mid-JSON tail starting 'e\":\"tree eh\"' and ending 'record_overhead_ms\":4.187}', byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261214T235832834316Z-9cfbd3.jsonl line 900 (event translation_unit.completed, sequence 746, path src/vehicles/vehicle-system.cpp, wall_time 2026-12-14T23:59:28.948Z, elapsed_ms 56106.627, queue_wait_ms 8577.899, status compiled). It contains neither build_attempt_id nor path and was captured about 3.6s before the 60s trigger. Read-only; existing record not edited.

## Agent suggestion

### 2026-12-15T08:56:22.858Z — build-wait-reviewer

Occurrence 2026-12-15T01:08:17.537Z for issue-5b200722f326: evidence.reason is a 240-char mid-JSON tail starting 'ptimization","raw":"tree strlen optimization' and ending 'record_overhead_ms":3.764}', byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261215T010817726364Z-06d877.jsonl line 131 (event translation_unit.completed, path src/vehicles/rocketsim-backend.cpp, wall_time 2026-12-15T01:08:38.016Z, status compiled, seconds 9.272). Contains neither build_attempt_id nor path and was captured ~39.8 s before the 60.313 s trigger. Read-only; existing record not edited.

## Agent suggestion

### 2026-12-15T09:03:26.481Z — build-wait-reviewer

Occurrence append for raw-truncated wait-issue reason defect (issue-a62a7ec8e306, wait game-dll-build:2026-12-15T03:11:11.580Z, wake-ec1f08d7a4c1). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Observed issue evidence.reason (240 chars):
`8.239,"build_attempt_id":"game-dll-20261215T031111916764Z-c22993","source_generation":11,"generation":1271,"revision":"8f78335fefee128d73a1b05afab35b1f1c435c2c1a987dc6c07372188ef9d746","progress_write_ms":41.053,"record_overhead_ms":43.051}`

Verified byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261215T031111916764Z-c22993.jsonl line 908 (event translation_unit.completed, sequence 659, path src/engine/engine-tick-ui-overlays.cpp, ended 2026-12-15T03:12:03.305Z, duration 22.826 s, status compiled). The reason starts mid-number, omits leading event context, and was captured ~9.15 s before the 60.879 s trigger estimated at 2026-12-15T03:12:12.459Z. Same dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] path as tracked here.

## Review (occurrences-appended)

### 2026-12-15T09:06:52.433Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for raw-truncated wait-issue reason defect (issue-72182eab47b2, wait game-dll-build:2026-12-15T03:24:06.028Z, wake-01bc96b3e74d). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Observed issue evidence.reason (240 chars):
`:"tree eh","raw":"tree eh                            :   0.08 (  0%)  5323k (  1%)","wall_seconds":0.08,"wall_percent":0,"ggc":{"value":5323.0,"unit":"k","percent":1}}],"truncated":true},"progress_write_ms":2.448,"record_overhead_ms":3.441}`

Verified byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261215T032406367221Z-471ebb.jsonl line 129 (event translation_unit.completed, wall_time 2026-12-15T03:24:54.320Z, path src/network/server-packet-chat.cpp, status compiled, seconds 30.677, elapsed_ms 47874.162). The reason starts mid-key, contains no build_attempt_id or path, and was the last [GAME_FILE] output line captured 12.264 s before the 60.556 s wait trigger at 2026-12-15T03:25:06.584Z. Same devscripts/dev-loop.py _record_game_build_output line 3542 detail = line.rstrip()[-240:] and check_wait_budget line 4605 reading self.game_build_detail as reason.

## Review (occurrences-appended)

### 2026-12-15T09:15:36.282Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for raw-truncated wait-issue reason defect (issue-1efc3d386678, wait game-dll-build:2026-12-15T03:32:01.155Z, wake-3f42070ebe4a). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Observed issue evidence.reason (240 chars):
`480.733,"build_attempt_id":"game-dll-20261215T033201497754Z-13d233","source_generation":17,"generation":1273,"revision":"d134c714954b3b87bd46178f96ab110421adf14522d4e571932ec27806dce839","progress_write_ms":4.375,"record_overhead_ms":5.118}`

Verified byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261215T033201497754Z-13d233.jsonl line 905 (event translation_unit.completed, sequence 728, path src/engine/engine-tick-replay.cpp, wall_time 2026-12-15T03:32:43.990Z, status compiled, seconds 13.39, elapsed_ms 42480.733, queue_wait_ms 11477.902). The reason starts mid-number, contains no build_attempt_id or path, and was captured 18.214 s before the 60 s wait trigger at 2026-12-15T03:33:02.204Z. Same devscripts/dev-loop.py _record_game_build_output line 3542 detail = line.rstrip()[-240:] and check_wait_budget line 4605 reading self.game_build_detail as reason.

## Review (occurrences-appended)

### 2026-12-15T09:39:02.780Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for raw-truncated wait-issue reason defect (issue-9fece2eed103, wait game-dll-build:2026-12-15T05:39:45.326Z, wake-1009e3cf5851). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Observed issue evidence.reason (240 chars):
`FG cleanup","raw":"tree CFG cleanup                   :   0.23 (  1%)    85k (  0%)","wall_seconds":0.23,"wall_percent":1,"ggc":{"value":85.0,"unit":"k","percent":0}}],"truncated":true},"progress_write_ms":14.43,"record_overhead_ms":15.994}`

Verified byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261215T053945793933Z-ba1269.jsonl line 905 (event translation_unit.completed, sequence 724, path src/engine/engine-tick-camera.cpp, wall_time 2026-12-15T05:40:33.805Z, status compiled, seconds 27.136, elapsed_ms 48001.957, queue_wait_ms 5.481, compiler_timing truncated after phase tree CFG cleanup). The reason starts mid-key, contains no build_attempt_id or path, and was captured 12.627 s before the 61.106 s wait trigger at 2026-12-15T05:40:46.432Z. Same devscripts/dev-loop.py _record_game_build_output detail = line.rstrip()[-240:] and check_wait_budget reading self.game_build_detail path; the same tail is also stored in dev-loop.wait.over_budget fields.wait.reason at logs/2026-12-15/20261215_044935/dev-loop/events.jsonl:101.

## Review (occurrences-appended)

### 2026-12-15T09:46:51.941Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for raw-truncated wait-issue reason defect (issue-7652aeb2f475, wait game-dll-build:2026-12-15T06:26:09.849Z, wake-eedfd565d265). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Observed issue evidence.reason (240 chars):
`0161.263,"build_attempt_id":"game-dll-20261215T062610203422Z-603b6b","source_generation":7,"generation":1279,"revision":"c839dc676b472760f5398044cb477aced9cf9166cce12bb0b7cc26e102557945","progress_write_ms":5.187,"record_overhead_ms":6.053}`
- Byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261215T062610203422Z-603b6b.jsonl line 900 (translation_unit.completed, path C:\mimita-v9\build\game\generation-1279\module-identity-provider.cpp, status compiled, seconds 1.687, ended 2026-12-15T06:26:30.373Z); starts mid-number and was captured 39.707 s before the 06:27:10.080Z wait trigger.
- Cause per current devscripts/dev-loop.py: _record_game_build_output sets detail = line.rstrip()[-240:]; check_wait_budget reads self.game_build_detail as reason. Issue created 06:27:10.260Z with this tail as evidence.reason.

## Review (occurrences-appended)

### 2026-12-15T09:50:04.516Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for exe-build wait reason 0/0 counter variant (issue-207ff3ffbf83, wait exe-build:74:2026-12-15T06:19:37.865Z, wake-f0d5243378eb). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Observed issue evidence.reason: "compiling 0/0 [CXX] src\network\server.cpp" (captured in dev-loop.wait.over_budget at logs/2026-12-15/20261215_044935/dev-loop/events.jsonl line 302, 06:20:43.640Z; wait trigger 06:20:38.079Z).

- This is not the raw 240-char game-build tail; it is the structured progress detail built by devscripts/dev-loop.py _record_build_progress from phase/compiled/total/current. The raw-truncation producer described in the main issue did not recur here.
- However the related exe-build 0/0 variant already noted above recurred: build.py progress_current and _record_worker_sample call write_progress("compiling", ...) without compiled/total, overwriting build/progress.json; dev-loop _record_build_progress defaults missing compiled/total to 0 and formats "compiling 0/0 [CXX] <current>". The requested check (next exe-build over-budget reason shows either nonzero counts or no counter) still fails for this occurrence.
- Waited-on attempt exe-build-20261215T011937-fb9a4616 was healthy, published artifact 2026-12-15T06:21:01.501011Z in 83.8798 s; reason remained readable as to the current source path.

## Agent suggestion

### 2026-12-15T09:57:10.584Z — build-wait-reviewer

Occurrence (build-wait-reviewer wake-4387cc2ca064, issue-6477930842b8, wait game-dll-build:2026-12-15T07:39:21.059Z): wait issue evidence.reason is the raw 240-char mid-JSON tail 3750.0,"build_attempt_id":"game-dll-20261215T073921341220Z-a5333d","source_generation":1,"generation":1284,"revision":"5c8f61489926d5e749e527b74ab87ace370a707b3b0e1d3d833a5e21a8d305ac","progress_write_ms":13.683,"record_overhead_ms":14.571}, captured at 07:40:21.059Z during attempt game-dll-20261215T073921341220Z-a5333d. Same raw-tail producer as prior reports; reason is not a readable stage summary. Dev-loop journal wait event logs/2026-12-15/20261215_073410/dev-loop/events.jsonl line 132 carries the same value.

## Review (occurrences-appended)

### 2026-12-15T09:59:43.617Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for raw-truncated wait-issue reason defect (issue-10d99cd131f0, wait game-dll-build:2026-12-15T06:34:20.048Z, wake-9465d2bc82a5). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

Observed issue evidence.reason (240 chars): `se":"TOTAL","raw":"TOTAL                              :   5.12          262M","wall_seconds":5.12,"wall_percent":null,"ggc":{"value":262.0,"unit":"M","percent":null}}],"truncated":false},"progress_write_ms":5.209,"record_overhead_ms":6.145}`

It is byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261215T063420319743Z-801fa5.jsonl line 132 (event translation_unit.completed, path src/vehicles/rl-input-probe.cpp, status compiled, seconds 5.485, generation 1280, wall_time 2026-12-15T06:34:48.002Z) and starts mid-key. Captured 32.367 s before the trigger 06:35:20.369Z, so it is neither current progress nor readable detail. Cause: devscripts/dev-loop.py _record_game_build_output sets detail = line.rstrip()[-240:], and check_wait_budget reads self.game_build_detail as reason. Same defect as issue-6e08d89b55e3; request_ids [build-request-efe9e02ba1f5] and wait_id fields are otherwise valid.

## Agent suggestion

### 2026-12-16T02:54:10.387Z — build-wait-reviewer

Occurrence (build-wait-reviewer wake-e25abc34b816, issue-49896f4102c8, wait game-dll-build:2026-12-15T15:57:19.166Z): wait issue evidence.reason is the raw 240-char mid-JSON tail (captured 2026-12-15T15:58:19.490Z; dev-loop journal logs/2026-12-15/20261215_154921/dev-loop/events.jsonl line 186 carries the same value). It is byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261215T155719604849Z-ac9188.jsonl line 923 (event translation_unit.completed path src/audio/audio.cpp status compiled seconds 17.011), 2.8s before the trigger. Same raw-tail producer as prior reports (issue-6e08d89b55e3); reason is not readable stage detail. Waited-on attempt ac9188 failed compile after 106.579s.

## Agent suggestion

### 2026-12-16T02:56:01.358Z — build-wait-reviewer

Occurrence (build-wait-reviewer, wake-0247f5287a04, issue-593f073a4ef8, wait game-dll-build:2026-12-15T15:42:55.776Z): wait issue evidence.reason is the raw 240-char mid-JSON tail `9.316,"build_attempt_id":"game-dll-20261215T154256088612Z-83c101","source_generation":16,"generation":1285,"revision":"3cd66cfb6918adde4933ddbd18ec0a2acadfc5f1a69e07b4ffec109d7892a7ad","progress_write_ms":16.438,"record_overhead_ms":17.572}` captured at trigger 2026-12-15T15:43:56.569Z during attempt game-dll-20261215T154256088612Z-83c101. It is byte-equal to line.rstrip()[-240:] of .dev/build-timings/game-dll-20261215T154256088612Z-83c101.jsonl line 958 (translation_unit.completed build/game/generation-1285/module-identity-provider.cpp, compiled 2.651 s, wall_time 2026-12-15T15:43:29.876Z), produced by devscripts/dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] and read at check_wait_budget reason=self.game_build_detail. Reason is not a readable stage summary. Same producer as prior reports; build succeeded as generation 1285 in 283.915 s. Dev-loop journal wait event logs/2026-12-15/20261215_154124/dev-loop/events.jsonl line 78 carries the same value.

## Agent suggestion

### 2026-12-18T01:20:29.635Z — build-wait-reviewer

Occurrence (build-wait-reviewer wake-2f985804b202, issue-0a220f46aba6, wait game-dll-build:2026-12-15T16:01:44.354Z): issue evidence.reason is an unreadable 240-char mid-JSON tail starting mid-key: `rand scan","raw":"tree operand scan                  :   0.04 (  0%)  7220k (  1%)","wall_seconds":0.04,"wall_percent":0,"ggc":{"value":7220.0,"unit":"k","percent":1}}],"truncated":true},"progress_write_ms":4.994,"record_overhead_ms":5.709}`. Same raw progress tail appears in .dev/dev-loop-console.log lines 1137994-1138344 (GAME BUILD phase=building detail, generation 1285) during attempt game-dll-20261215T160144808698Z-3c4fa7. Wait started 2026-12-15T16:01:44.354Z, elapsed 60.867 s, budget 60.0 s, stage game_build. Primary attempt .jsonl is pruned, so byte-equal line comparison could not be repeated; the console status detail is the corroborating source. Read-only review; no fix claimed.

## Agent suggestion

### 2026-12-18T01:22:56.689Z — build-wait-reviewer

Occurrence from issue-46f20b7c7d71 / wait game-dll-build:2026-12-15T16:16:46.522Z (build attempt game-dll-20261215T161646876289Z-d19c1f), read-only, no fix claimed. evidence.reason is a 240-char mid-JSON tail beginning 493.989,"build_attempt_id":"game-dll-20261215T161646876289Z-d19c1f","source_generation":83,"generation":1289,"revision":"4945d488...","progress_write_ms":4.625,"record_overhead_ms":5.283}. Matches dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] copied into wait reason by check_wait_budget (dev-loop.py:4608-4624). Original .dev/build-timings/game-dll-20261215T161646876289Z-d19c1f.json is pruned; secondary record on issue-76c1a6c2ff82 says attempt failed at 71.1s, compile 60.7s. Smallest check remains acceptance: readable reason from parsed stage/event instead of raw tail.

## Agent suggestion

### 2026-12-18T03:47:36.311Z — build-wait-reviewer

Occurrence (build-wait-reviewer wake-81b0811ebd8d, issue-81e30d001c81, wait game-dll-build:2026-12-15T16:55:32.179Z): issue evidence.reason is an unreadable 240-character mid-JSON tail starting mid-key: 009.184,"build_attempt_id":"game-dll-20261215T165532580118Z-0af3da","source_generation":98,"generation":1292,"revision":"4b97cf1253e3e92f9a6ea71b2be24d6a39f163feea518eb0f65ca193b67e84f0","progress_write_ms":5.041,"record_overhead_ms":5.662}. It is byte-equal to the GAME BUILD phase=building status detail in .dev/dev-loop-console.log lines 1176746, 1176760 and 1176774 (generation 1291, attempt game-dll-20261215T165532580118Z-0af3da, captured during active build). Same producer: dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] copied into wait reason by check_wait_budget. Wait started 2026-12-15T16:55:32.179Z, elapsed 60.408s, budget 60.0s, stage game_build; build published generation 1292 at 16:56:36.548Z. Read-only review; no fix claimed.

## Review (occurrences-appended)

### 2026-12-19T18:27:58.179Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for raw-truncated wait-issue reason defect (issue-50a8b14e6a59, wait game-dll-build:2026-12-16T00:48:22.786Z, wake-6bffe8eb50ec). Read-only; no fix claimed. Reviewer: build-wait-reviewer.

- evidence.reason is a 240-character mid-JSON tail of worker output, not a readable wait reason: `":\"TOTAL\",\"raw\":\"TOTAL                              :  10.49          243M\",\"wall_seconds\":10.49,\"wall_percent\":null,\"ggc\":{\"value\":243.0,\"unit\":\"M\",\"percent\":null}}],\"truncated\":false},\"progress_write_ms\":21.444,\"record_overhead_ms\":23.184}`. It starts mid-key:value and contains no stage/progress phrase.
- Cause: devscripts/dev-loop.py _record_game_build_output line 3612 `detail = line.rstrip()[-240:]` stored into game_build_detail; check_wait_budget line 4675 copies `reason: self.game_build_detail or self.last_message` into the wait record and build_friction.record_wait_incident stores it as evidence.
- Underlying waited-on build was game-dll-20261216T004823316459Z-b08bd7 (request build-request-d4421570c000, issue-7fa82d2dcce5, expected_seconds 180), published generation 1304 at 2026-12-16T01:11:16.445Z; post-build verification passed (.dev/post-build-verification/game-dll-20261216T004823316459Z-b08bd7.json, duration 21.801 s). The attempt id never appears in evidence; evidence.build_id is the prior EXE artifact 2026-12-15T15:49:16.422206Z and generation=1299 is the prior game generation (tracked on issue-9a4503f6ed68). No duplicate issue created.

## Review (occurrences-appended)

### 2026-12-19T19:22:41.859Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Raw truncated wait reason reproduced on issue-b2428229c8d0 (wait game-dll-build:2026-12-16T01:45:48.013Z, wake-b7bb13cedbcd). Read-only; no fix claimed.

- evidence.reason is a mid-JSON tail of a worker progress line: '"tree eh","raw":"tree eh ... : 0.11 ( 0%) 9538k ( 1%)","wall_seconds":0.11,"wall_percent":0,"ggc":{"value":9538.0,"unit":"k","percent":1}}],"truncated":true},"progress_write_ms":8.772,"record_overhead_ms":11.116}' (from issue.evidence).
- It matches .dev/dev-loop-console.log line 1547006 (same progress_write_ms 8.772 / record_overhead_ms 11.116, generation 1306).
- Cause follows the existing issue summary: check_wait_budget sets reason=self.game_build_detail which holds the last 240 chars of worker output lines.
- Reviewer: build-wait-reviewer; no source/config edit, no build, no test run, no claim.

## Review (occurrences-appended)

### 2026-12-19T19:22:47.878Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Occurrence append for raw-truncated wait-issue reason defect (issue-3c11f7c7d154, wait game-dll-build:2026-12-16T01:33:22.328Z, wake-8c26158b4d8d). Read-only; no fix claimed.

- evidence.reason is a 240-character mid-JSON tail of worker output, not a readable wait reason: `.293,"build_attempt_id":"game-dll-20261216T013322706815Z-bd7766","source_generation":246,"generation":1307,"revision":"4f56d6c5ca045c6e91e293b3bcc21d60cdc568235cdcfeb486cb739770bc8281","progress_write_ms":12.835,"record_overhead_ms":14.626}`. It starts mid-number and contains no stage/progress phrase.
- Matches .dev/dev-loop-console.log line 1538136 GAME BUILD progress row for generation 1307 source_generation 246 under attempt game-dll-20261216T013322706815Z-bd7766 (request build-request-acd7f1ffed62, issue-7c09f9f8bea1). Cause unchanged: devscripts/dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] stored into game_build_detail; check_wait_budget line 4677 copies reason=self.game_build_detail or self.last_message into wait record and build_friction.record_wait_incident stores it in evidence.
- Underlying attempt failed at compile at 2026-12-16T01:35:49.119Z ("compile failed: 1 file(s) in 103.974s"); no generation published.

## Review (occurrences-appended)

### 2026-12-19T19:40:39.509Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Raw truncated wait reason reproduced on issue-ed8e5434c790 (wait game-dll-build:2026-12-16T01:58:36.670Z, wake-e268e7ba4692). Read-only; no fix claimed.

- issue.evidence.reason is a raw mid-JSON tail of a GAME BUILD progress line, starting mid-number: `2.486,"build_attempt_id":"game-dll-20261216T015837444320Z-1097d9","source_generation":288,"generation":1310,"revision":"63441a84987b5fcc5dd8515eee85a9c193fce3e93a828b050ab375436077abbd","progress_write_ms":27.385,"record_overhead_ms":30.32}`.
- It matches .dev/dev-loop-console.log line 1555183 (`[DEV STATUS] GAME BUILD: phase=building detail=2.486,...progress_write_ms":27.385,"record_overhead_ms":30.32}`) — same progress_write_ms 27.385 / record_overhead_ms 30.32, attempt 1097d9, target generation 1310.
- Cause path: devscripts/dev-loop.py check_wait_budget supplies self.game_build_detail or last_message as reason, and _record_game_build_output stores detail=line.rstrip()[-240:]. Result is unreadable as a wait reason; a structured stage/status summary is needed instead of a worker JSON tail.

## Review (occurrences-appended)

### 2026-12-19T19:43:39.179Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Raw-truncated wait reason reproduced on issue-7643591122ae (wait game-dll-build:2026-12-16T02:19:53.870Z, wake-a65b7db18812). Read-only; no fix claimed.

- issue.evidence.reason is a raw mid-JSON tail of a GAME BUILD progress line, starting mid-number: `74.922,"build_attempt_id":"game-dll-20261216T021954401013Z-3d2fce","source_generation":301,"generation":1311,"revision":"c836662110f92cdff70d564e43f229f273d7a7f410f89e5a3167adf728902248","progress_write_ms":8.446,"record_overhead_ms":12.08}`.
- Matches .dev/dev-loop-console.log lines 1568765-1568905 (GAME BUILD progress rows for attempt 3d2fce, generation 1311 source_generation 301, progress_write_ms 8.446).
- Cause path unchanged: devscripts/dev-loop.py check_wait_budget supplies self.game_build_detail/last_message as reason; _record_game_build_output stores detail=line.rstrip()[-240:].
- Underlying request build-request-9fdabc81db16 / attempt 3d2fce failed at compile at 2026-12-16T02:26:16.840Z ("compile failed: 1 file(s) in 334.129s", path src/vehicles/vehicle-script-capabilities.cpp); no generation published. Elapsed 61.126s vs 60.0s budget.

## Review (occurrences-appended)

### 2026-12-19T19:53:06.564Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Raw truncated wait reason reproduced on issue-80209b94244d (wait game-dll-build:2026-12-16T02:27:14.829Z, wake-cc3997150b94). Read-only; no fix claimed.

- issue.evidence.reason is a 240-char raw mid-JSON tail, not a readable wait reason: `ncremental","raw":"tree SSA incremental               :   0.08 (  0%)   639k (  0%)","wall_seconds":0.08,"wall_percent":0,"ggc":{"value":639.0,"unit":"k","percent":0}}],"truncated":true},"progress_write_ms":5.924,"record_overhead_ms":6.751}`.
- Matches .dev/dev-loop-console.log lines 1573457-1573933 (35 repeated GAME BUILD progress status snapshots for attempt game-dll-20261216T022715333540Z-849363, target generation 1312, source_generation 304, same progress_write_ms 5.924 / record_overhead_ms 6.751).
- Cause path unchanged: devscripts/dev-loop.py _record_game_build_output stores detail=line.rstrip()[-240:] in game_build_detail; check_wait_budget supplies self.game_build_detail or self.last_message as reason; build_friction.record_wait_incident stores it in wait evidence.
- Underlying attempt succeeded and published generation 1312 at 2026-12-16T02:31:39.343Z (build summary total 261.749s); elapsed 60.691s vs 60.0s budget.

## Agent suggestion

### 2026-12-20T15:37:24.023Z — build-wait-reviewer

Occurrence (build-wait-reviewer, wake-657becd07dcc, issue-2a7987141e06, wait game-dll-build:2026-12-16T04:26:46.820Z): evidence.reason is the 240-char mid-JSON tail `03.095,"build_attempt_id":"game-dll-20261216T042647222510Z-ca7385","source_generation":19,"generation":1318,"revision":"025b85c09f9c6278e3cb509bb38933fdd44b163cf0ebec971c78d6f0d4f5d452","progress_write_ms":9.517,"record_overhead_ms":10.065}`. Matches .dev/dev-loop-console.log lines 1638432-1638484 GAME BUILD phase=building detail for attempt game-dll-20261216T042647222510Z-ca7385. Same producer: devscripts/dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] read at check_wait_budget reason=self.game_build_detail. Underlying attempt published generation 1318 at 2026-12-16T04:28:07.066Z. Read-only; no fix claimed.

## Review (occurrences-appended)

### 2026-12-20T19:26:49.864Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Raw truncated wait reason reproduced on issue-1bd0abd897aa (wait game-dll-build:2026-12-16T05:10:23.795Z, wake-2c23d6144ee6). Read-only; no fix claimed.

- issue.evidence.reason is exactly 240 characters, a mid-JSON tail beginning mid-number: `379.566,"build_attempt_id":"game-dll-20261216T051024192551Z-b785a9","source_generation":30,"generation":1323,"revision":"ecde8d16b9a5c5b8ba12c244af54888902274cb835fc1a1f32be79cd665c74ce","progress_write_ms":9.043,"record_overhead_ms":12.58}`.
- Matches the raw GAME BUILD detail tail format still visible at .dev/dev-loop-console.log line 1657630 (`.249,"build_attempt_id":"game-dll-20261216T054005690153Z-6c24a1",...`); the 05:10 occurrence's own console rows survive only as DEV CONTROL line 1657593 and DEV GAME failed line 1657594.
- Cause path unchanged: devscripts/dev-loop.py stores detail=line.rstrip()[-240:] in game_build_detail; check_wait_budget supplies it as reason; build_friction.record_wait_incident stores it in wait evidence. Underlying build-request-feda19bcca42 failed with "compile failed: 1 file(s) in 140.351s" at 2026-12-16T05:13:18.183Z.
