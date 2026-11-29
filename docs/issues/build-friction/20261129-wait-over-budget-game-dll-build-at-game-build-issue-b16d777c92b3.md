# issue-b16d777c92b3: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Context

### 2026-11-29T04:39:24.767Z — build-wait-reviewer

related_build: game-dll-20261129T040440195332Z-8f7cf7
related_run: 20261129_005539

## Review (confirmed-with-open-defects)

### 2026-11-29T04:39:45.575Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake-651a4fabb786), read-only: no source edit, build, close, or self-approved runtime proof.

OBSERVED FACTS (direct)
1. Wait event: logs/2026-11-29/20261129_005539/dev-loop/events.jsonl:732 dev-loop.wait.over_budget, wall 2026-11-29T04:05:43.686Z, wait_id game-dll-build:2026-11-29T04:04:39.512Z, kind=game-dll-build, stage=game_build, elapsed=60.991s vs budget=60.0s, started_utc=04:04:39.512Z, created=true. Evidence fields: build_id=2026-11-29T00:39:01.809092Z, generation=874, source_generation=120, request_ids=["build-request-34717d0d1016"]. Exactly one over_budget event for this wait_id in the run journal.
2. Exactly one reviewer wake for this occurrence: line 731 dev-loop.wait.reviewer-wake, wall 04:05:43.531Z, wake=wake-651a4fabb786, adapter=codex, queued=true. Wake timeline (.dev/agent-wake/events.jsonl): wake.queued 04:05:41.520Z; codex wake.claimed/launched 04:05:42.847/905Z (pid 21108); codex process exited; wake.retry -> opencode 04:15:40.971Z; opencode claimed/launched 04:31:40.806/842Z (pid 32892). Queued-to-usable opencode launch ~26 min.
3. The monitored attempt is game-dll-20261129T040440195332Z-8f7cf7 (.dev/build-timings/game-dll-20261129T040440195332Z-8f7cf7.json): request build-request-34717d0d1016, started 04:04:40.195Z, completed 04:12:58.341Z, total_seconds=498.157, generation=874, success=FALSE, failed_phase=compile. Not a hang: compile phase 477.047s, 7 TUs compiled, 569 skipped.
4. First/only compile error: src/combat/weapon-viewmodel.cpp:30 includes src/entities/player.h:306 `struct WeaponPoseConfig`, redefining src/combat/weapon-pose.h:44 `class WeaponPoseConfig` (worker_errors[0]). changed_paths: src/combat/weapon-pose.cpp, src/vehicles/vehicle-system.cpp.
5. Resource pressure during the attempt (.dev/build-timings/...8f7cf7.resource.json): peak host CPU 99.6%, mean 88.17%, minimum available memory 476.7 MB; jobs=4; queue_wait_max 38.984s. Slowest compiles: vehicle-system.cpp 430.409s, weapon-pose.cpp 275.834s.
6. Build note / why: postmortem.why="" with why_missing=true and notes []; no --why recorded for this attempt.
7. Recovery (BUILD evidence only, not runtime): generation 878 attempt game-dll-20261129T041436879362Z-ae6821 (started 04:14:36) SUCCEEDED and compiled src/combat/weapon-pose.cpp, src/combat/weapon-viewmodel.cpp, src/combat/weapon-pose.h, src/mapeditor/map-editor.cpp, src/terminal/weapon-commands.cpp. Working tree renames the weapon-pose.h class to `WeaponPoseCatalog` (git diff), which removes the redefinition; current.json generation 880 status=ok. This reviewer ran no build, so the fix is observed in-tree, not claimed.

ACCEPTANCE CHECK: wait_id, stage, a readable reason, elapsed, evidence and request_ids are present, and exactly one over_budget event and one reviewer-wake were emitted (wake queued once), so the core acceptance is met. It is NOT fully met on identity: build_id is the last EXE build artifact (2026-11-29T00:39:01.809092Z), not the DLL attempt; generation=874 is the target generation, shared by six attempts between 03:35 and 04:04 (f60e7c success, 64fcb6/e611ed resource_blocked, f74ded changed_source_preflight-fail, aa954b/8f7cf7 compile-fail), so it does not identify the in-flight attempt; and no run_id is stored in evidence. The reason was readable this occurrence (the issue-6e08d89b55e3 truncation defect did not recur).

DEFECTS (existing owners; no duplicate wait issue filed)
A. Flat 60s budget below normal game-DLL build duration: this wait crossed at 60.991s while the build ran 498s (gen 878 later ran 531s). Routed to issue-9a4503f6ed68 (b16d already listed there). True for ">60s" but a policy false positive as friction.
B. Stale/ambiguous build identity: build_id=self.latest_build (EXE artifact) and generation=self.game_build_generation (assigned on completion) are wrong during a build; no run_id/journal/build-timing path in evidence. Routed to issue-136d4553ff92 and issue-6e08d89b55e3. The real attempt id survives only in .dev/build-timings.
C. Late wake dispatch: codex adapter exit + opencode retry pushed usable review ~26 min after queue (issue-84c584957e65).
D. Compile defect (duplicate `WeaponPoseConfig`) is already resolved in the working tree and compiled in gen 878; reported here, not claimed or re-filed.

NEXT DISCRIMINATING CHECKS: (1) set a per-kind budget from the build-note expected_seconds + margin and/or one issue + one wake per run/batch instead of per wait_id; (2) store the in-flight build_attempt_id, run_id, dev-loop journal path and build-timing path in wait evidence; (3) keep the duplicate-type fix and confirm it compiles/publishes (done at gen 878/880).

Conclusion: confirmed real over-budget wait, but a policy false positive as friction, and the waited-on build FAILED at compile on a duplicate `WeaponPoseConfig` that is now resolved in-tree (compiled in gen 878). Leave open under the routed defects; no duplicate wait issue; no fix claimed.

Evidence: {"wait_id":"game-dll-build:2026-11-29T04:04:39.512Z","issue":"issue-b16d777c92b3","run_id":"20261129_005539","journal":"logs/2026-11-29/20261129_005539/dev-loop/events.jsonl","journal_lines":{"over_budget":732,"reviewer_wake":731},"wake":"wake-651a4fabb786","wake_queued_utc":"2026-11-29T04:05:41.520Z","wake_usable_opencode_utc":"2026-11-29T04:31:40.842Z","wake_dispatch_seconds":959,"wait_elapsed_seconds":60.991,"wait_budget_seconds":60.0,"wait_build_id":"2026-11-29T00:39:01.809092Z","wait_build_id_kind":"exe_artifact_not_dll_attempt","wait_generation":874,"in_flight_build_attempt_id":"game-dll-20261129T040440195332Z-8f7cf7","in_flight_generation_shared_by_6_attempts":true,"build_outcome":"failed","failed_phase":"compile","build_total_seconds":498.157,"compile_seconds":477.047,"first_error":"src/combat/weapon-viewmodel.cpp:30 redefinition of struct WeaponPoseConfig (player.h:306 vs weapon-pose.h:44)","changed_paths":["src/combat/weapon-pose.cpp","src/vehicles/vehicle-system.cpp"],"slowest_compiles":[{"path":"src/vehicles/vehicle-system.cpp","seconds":430.409},{"path":"src/combat/weapon-pose.cpp","seconds":275.834}],"peak_host_cpu_percent":99.6,"mean_host_cpu_percent":88.17,"minimum_available_memory_bytes":499879936,"jobs":4,"queue_wait_max_seconds":38.984,"why_missing":true,"reason_readable":true,"recovery_generation":878,"recovery_success":true,"current_generation":880,"current_status":"ok","routed_defects":["issue-9a4503f6ed68","issue-136d4553ff92","issue-6e08d89b55e3","issue-84c584957e65"],"duplicate_wait_issue":false,"fix_claimed":false}
