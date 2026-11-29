# issue-e169ab78817a: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Context

### 2026-11-29T04:46:05.245Z — build-wait-reviewer

related_build: game-dll-20261129T041436879362Z-ae6821
related_run: 20261129_005539

## Review (confirmed-with-open-defects)

### 2026-11-29T04:46:10.634Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake-0e30b6c81fa0), read-only: no source edit, no build, no close, no self-approved runtime proof.

OBSERVED FACTS (direct)
1. Wait event: logs/2026-11-29/20261129_005539/dev-loop/events.jsonl:766 dev-loop.wait.over_budget, wall 2026-11-29T04:15:41.060Z, wait_id game-dll-build:2026-11-29T04:14:36.777Z, kind=game-dll-build, stage=game_build, elapsed=61.102s vs budget=60.0s, started_utc=04:14:36.777Z, created=true. Wait evidence fields: build_id=2026-11-29T00:39:01.809092Z, generation=874, source_generation=122, request_ids=["build-request-e8e59d060cde"]. Exactly one over_budget event exists for this wait_id in this run journal, so no duplicate issue is warranted (the duplication defect is cross-wait, see below).
2. Exactly one reviewer wake for this occurrence: line 765 dev-loop.wait.reviewer-wake, wall 04:15:41.059Z, issue=issue-e169ab78817a, wake=wake-0e30b6c81fa0, adapter=codex, queued=true. Wake timeline (.dev/agent-wake/events.jsonl): wake.queued 04:15:39.025Z; codex wake.claimed/launched 04:15:40.852/926Z (launch pid 29060); codex process exited; wake.retry -> opencode 04:36:33.298Z; opencode claimed/launched 04:39:12.189/236Z (pid 20840). Queued-to-usable opencode launch ~23.8 min.
3. The monitored attempt is game-dll-20261129T041436879362Z-ae6821 (.dev/build-timings/game-dll-20261129T041436879362Z-ae6821.json): started 04:14:36.879Z, completed 04:23:27.895Z, total_seconds=531.015, success=TRUE, generation=878, source_generation=122, compiled=81, skipped=574, jobs=7. Not a hang: compile phase 496.5s, link 9.5s.
4. Resource pressure during the attempt (postmortem.resource): peak host CPU 99.6%, mean 83.18%, minimum available memory 186.2 MB; per-TU queue_wait_max=470.766s, mean 240.664s. Slowest compiles: server-gamemode.cpp 120.72s, map-editor.cpp 119.942s, weapon-commands.cpp 78.182s. The build-note (agent animation-m4-rpg) declared expected_seconds=300, header_fanout=5, 4 changed sources; postmortem budget class "over" with overrun 231.015s.
5. Build why/note was present this time (why_missing=false): "Build 877 failed at compile: redefinition of WeaponPoseConfig in weapon-viewmodel.cpp". request_ids on the attempt: ["build-request-e8e59d060cde","2026-11-29T04:18:05.611Z-503b55f7:mode3:game"] (the second mode3 request arrived after the wait fired, so the wait correctly captured only the first).

ACCEPTANCE CHECK: wait_id, stage, elapsed, evidence and request_ids are present; exactly one over_budget event and exactly one reviewer-wake were emitted. Core acceptance ("one visible issue + one reviewer wake per occurrence") is MET. Identity and reason quality are NOT met: (a) build_id is the last EXE build artifact 2026-11-29T00:39:01.809092Z, not this DLL attempt; (b) generation=874 is stale/wrong — the in-flight generation is 878 (874 is the previously completed generation, assigned via game_build_generation on completion); (c) reason is raw, truncated worker output ("188.0,\"build_attempt_id\":...,\"record_overhead_ms\":52.679}") and is not human-readable; (d) no run_id or build-timing path is stored in evidence.

DEFECTS (existing owners; no duplicate wait issue filed)
A. Flat 60s budget below normal game-DLL build duration: this wait crossed at 61.102s while the build ran 531.015s. Policy false positive as friction. Routed to issue-9a4503f6ed68.
B. Stale/ambiguous build identity (build_id = EXE artifact; generation stale; no run_id/attempt id/journal path in evidence). Routed to issue-136d4553ff92.
C. Unreadable/truncated reason field (raw worker stdout tail). Routed to issue-6e08d89b55e3.
D. Late wake dispatch (codex adapter exit -> opencode retry, usable review ~23.8 min after queue). Routed to issue-84c584957e65.
E. Cross-wait issue duplication/noise: 100+ open "Wait over budget: game-dll-build at game_build" issues, one per wait_id, because every game-DLL build now exceeds 60s. This is the same root cause as A; recorded as evidence, not a new issue.

NEXT DISCRIMINATING CHECKS: (1) set a per-kind budget from build-note expected_seconds + margin, and/or coalesce to one issue + one wake per run/batch rather than per wait_id; (2) store the in-flight build_attempt_id, run_id, dev-loop journal path and build-timing path in wait evidence instead of the EXE build_id; (3) derive reason from the postmortem/why or build phase, not raw worker tail; (4) fix wake fallback latency (issue-84c584957e65).

Conclusion: confirmed real over-budget wait, but a policy false positive as friction; the waited-on build SUCCEEDED (gen 878) and the earlier compile defect is resolved. Leave open under the routed defects; no duplicate wait issue; no fix claimed. No runtime/behavior proof claimed.

Evidence JSON:
{"wait_id":"game-dll-build:2026-11-29T04:14:36.777Z","issue":"issue-e169ab78817a","run_id":"20261129_005539","journal":"logs/2026-11-29/20261129_005539/dev-loop/events.jsonl","journal_lines":{"over_budget":766,"reviewer_wake":765},"over_budget_events_for_wait":1,"reviewer_wakes_for_wait":1,"wake":"wake-0e30b6c81fa0","wake_queued_utc":"2026-11-29T04:15:39.025Z","wake_codex_launched_utc":"2026-11-29T04:15:40.926Z","wake_usable_opencode_utc":"2026-11-29T04:39:12.236Z","wake_dispatch_seconds":1413,"wait_elapsed_seconds":61.102,"wait_budget_seconds":60.0,"wait_build_id":"2026-11-29T00:39:01.809092Z","wait_build_id_kind":"exe_artifact_not_dll_attempt","wait_generation":874,"in_flight_generation":878,"in_flight_build_attempt_id":"game-dll-20261129T041436879362Z-ae6821","build_outcome":"success","build_total_seconds":531.015,"compile_seconds":496.5,"link_seconds":9.5,"compiled":81,"skipped":574,"jobs":7,"queue_wait_max_seconds":470.766,"queue_wait_mean_seconds":240.664,"peak_host_cpu_percent":99.6,"mean_host_cpu_percent":83.18,"minimum_available_memory_mb":186.2,"build_note_expected_seconds":300.0,"build_note_header_fanout":5,"postmortem_class":"over","reason_readable":false,"why_missing":false,"routed_defects":["issue-9a4503f6ed68","issue-136d4553ff92","issue-6e08d89b55e3","issue-84c584957e65"],"duplicate_wait_issue":false,"fix_claimed":false}
