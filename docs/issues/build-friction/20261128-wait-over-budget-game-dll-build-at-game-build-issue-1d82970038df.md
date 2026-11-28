# issue-1d82970038df: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (pass)

### 2026-11-28T22:35:37.868Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded reviewer wake wake-8d1f01a7658e (read-only: no source edits, no build, no close, no fix claimed here). This launch is the delayed fallback (~7 min); the codex primary exited at 22:19:33Z, matching open issue-84c584957e65 (late wake dispatch).

RECORD / ACCEPTANCE (met)
- Readiness ready=true, missing=[], score 8/8. The issue carries wait_id, stage, reason (present; quality defect below), elapsed, budget, build_id, request_ids, source_generation, paths, acceptance, and proof expectation.
- Exactly one issue and one reviewer wake exist for this wait: `dev-loop.wait.over_budget` run_id=20261128_213858 at 2026-11-28T22:19:31.337Z, wait_id `game-dll-build:2026-11-28T22:18:21.582Z`, elapsed=60.361s / budget 60.0s, created=true; one `wake.queued` wake-8d1f01a7658e at 22:19:22.364Z (attempts=2, launched 22:26:39.069Z). No duplicate issue or wake.
- Journals: logs/2026-11-28/20261128_213858/dev-loop/events.jsonl (over_budget + reviewer-wake, lines 221-222); .dev/agent-wake/events.jsonl; .dev/agent-wake/requests/wake-8d1f01a7658e.json.

ROOT CAUSE (genuine over-budget build, not a lifecycle/no-op wait)
- In-flight attempt game-dll-20261128T221821617689Z-ca2828, generation 837, started 22:18:21.617Z, completed 22:21:39.685Z, success=true, total 198.067s (worker 194.121s). Source: .dev/build-timings/game-dll-20261128T221821617689Z-ca2828.json.
- Header-fanout rebuild: 7 changed paths incl src/physics/physical-entity.h and src/vehicles/vehicle-types.h; 52 compiled / 596 skipped; 32 cache invalidations dominated by physical-entity.h and vehicle-types.h dependents.
- Dominant phase compile 185.363s; slowest TUs src/network/server-gamemode.cpp 112.116s, src/mapeditor/map-editor.cpp 93.759s, src/network/server-npcs.cpp 84.655s, src/vehicles/vehicle-system.cpp 78.763s, src/main-systems.cpp 73.258s. Also queue_wait_max 163.489s (mean 70.945s), link 4.317s, scan 1.410s, publish 0.869s (phase_durations_ms).
- Conclusion: the 60s wait correctly fired; the build itself exceeded budget by ~138s. No policy false positive and no stall.

RESOURCE CORROBORATION (correlated, not proof of cause)
- Sidecar: 196 samples @1s, mean host CPU 63.76%, peak 96.03%, minimum available memory 6,213,632 B (~5.93 MiB). Near-exhausted free RAM during a 52-TU wave is consistent with the 163.5s max queue wait and 112s TU, but matched pre-build baseline, host commit charge, and journal-aligned workload are still unavailable, so causal attribution is unproven. These gap_keys (build-resource-sampling:...ca2828) were already recorded on issue-2a5c5da53565 by the prior activation (thread-1d8770ebd6b9); not duplicated.

NEW FINDING (report-only; independent of this wait's acceptance)
- Postmortem reads only notes[0]. devscripts/dev_loop/build_postmortem.py:70 `note = notes[0]` and :75 `fanout = note.get("header_fanout")`. ca2828 has two notes: notes[0] (vainfboost command, expected 120s, no header_fanout) and notes[1] (client car parity, expected 300s, header_fanout 41, files include physical-entity.h / vehicle-types.h). Result: postmortem.header_fanout=null and the misleading suggestion "A header changed without a recorded fanout", even though note[1] recorded fanout 41 — the exact dominant cause. The postmortem also uses only notes[0].why, dropping notes[1].why. Appended to issue-136d4553ff92 (build-postmortem umbrella, owner build-coordinator) with the smallest proposed fix; no source edited here.

KNOWN CANONICAL EVIDENCE DEFECT (not duplicated)
- evidence.reason is a truncated mid-JSON worker-progress tail; evidence.build_id=2026-11-28T20:17:44.094847Z is the EXE build id, not the game-DLL attempt id; evidence.generation=null while the in-flight attempt was 837. Same canonical defect tracked in issue-c3ecfab72cba / issue-136d4553ff92 (dev-loop.py check_wait_budget uses previously-published latest_build/game_build_generation and the raw game_build_detail tail). Do not duplicate here.

NEXT DISCRIMINATING CHECK
- This occurrence needs no further check: the actual attempt is fully accounted for (real header-fanout compile, success in 198.1s).
- Fleet-level: keep the resource check already proposed to build-resource-policy (matched pre-build baseline + top competing process for one pinned header-fanout rebuild at jobs=2 vs current policy), and apply the postmortem multi-note fix on issue-136d4553ff92.

VERDICT: pass — occurrence-confirmed and fully explained (real 198s header-fanout rebuild under severe memory pressure; the 60s wait policy is correct). No code fix or budget change for this wait; canonical evidence, resource, and postmortem follow-ups live on their existing issues. Issue left open/in_review, not closed; no runtime or behavior proof claimed.
