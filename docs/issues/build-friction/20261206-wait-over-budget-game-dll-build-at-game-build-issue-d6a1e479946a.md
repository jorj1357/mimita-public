# issue-d6a1e479946a: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (wait-explained-build-succeeded; proof-partial-missing-dev-loop-wait-event)

### 2026-12-06T21:35:28.885Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Independent review by build-wait-reviewer (wake-d4d7c92ede3a, activation 2026-12-06T21:12Z). Read-only: no source edit, no build, no fix claimed.

OBSERVED (direct)
1. Wait: wait_id game-dll-build:2026-12-06T20:54:32.149Z, stage game_build, elapsed 61.057s vs budget 60s (devscripts/dev-loop.py:116 WAIT_ISSUE_SECONDS default 60). Source: issue evidence JSON.
2. Waited-on attempt: game-dll-20261206T205432322240Z-1cd4fc, started 20:54:32.322Z, completed 20:56:30.634Z, success=true, published generation 1081, total 118.312s (compile 90.994s, link 14.36s, publish 1.183s). Slowest TUs: src/vehicles/vehicle-system.cpp 89.56s, src/npc/npc-navigator.cpp 53.1s; cache 3 compiled / 728 skipped. Resource sampling: mean host CPU 92.736%, peak 100%, minimum free memory 1691.3 MB. Source: .dev/build-timings/game-dll-20261206T205432322240Z-1cd4fc.json (postmortem in the same file).
3. Build request build-request-57962b9744d9 is status=published, updated 20:56:30.714Z, wait_reason empty.
4. Issue record created 20:55:33.317Z. Exactly one reviewer wake exists: wake-d4d7c92ede3a queued 20:55:33.924Z, claimed 20:55:44.250Z, launched via codex then retried with the opencode adapter at 21:12:13Z (.dev/agent-wake/events.jsonl; .dev/agent-wake/requests/wake-d4d7c92ede3a.json). The acceptance criterion "reviewer wake queued exactly once" is met.
5. Journal half of proof is MISSING: no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake row for this wait_id exists in logs/**/dev-loop/events.jsonl or .dev/dev-loop-watch.log (rg for the wait_id: 0 hits outside .dev/agent-wake). .dev/state.json events_path is C:\mimita-v9\logs\2026-12-06\20261206_190303\dev-loop\events.jsonl and that file/directory does not exist (the run dir holds only run.json and server-01/). .dev/dev-loop-watch-22564.log contains 740 ENOENT lines for exactly that path from 20:28:45Z to 21:32:31Z, spanning the 20:55 wait, e.g. "unable to append journal event dev-loop.watcher.source-change-deferred: [Errno 2] No such file or directory: '...\20261206_190303\dev-loop\events.jsonl'". dev-loop.py record_runtime_event (2325-2350) appends to the same events_path and only catches/prints OSError, so wait rows are dropped the same way.
6. Recurrence (cross-link, not a duplicate): issue-c3076c2f5822 covers the previous wait game-dll-build:2026-12-06T20:44:06.705Z (elapsed 61.22s) on attempt game-dll-20261206T204406953814Z-a1bab7: success, generation 1080, total 335.38s, compile 290.39s (vehicle-system 275.541s, server-npcs 265.387s), minimum free memory 675.9 MB.
7. Base rate: across 354 retained game-dll attempts with success=true and compiled>0, total seconds p50=58.281, p90=347.44, max=994.517; 171 (48.3%) are >=60s. The 60s budget sits below the normal duration distribution of whole-DLL builds.

INFERENCE / UNCERTAINTY
- Inference (high confidence for the wait cause): this is not a stalled build. At the 60s trigger both attempts were still actively compiling a heavy TU and both completed successfully (118s and 335s). The wait is the expected consequence of a 60s budget applied to a build whose p50 is ~58s and whose heavy-TU compile alone is 90-276s under host saturation (peak CPU 100%).
- Inference (moderate): the missing wait event is the known journal-path defect issue-6e2d7b91e7d9 (missing dev-loop parent dir plus append without mkdir). The ENOENT stream for the exact events_path is directly captured around the wait; the specific 20:55 dropped write is inferred from the shared writer and absent rows, not from a wait-specific error line.
- Unknown: why the 20261206_190303 dev-loop directory is absent; whether the event went to a rotated journal that was pruned. No retained artifact shows either.
- Contrary evidence: the wake record exists and was later launched, so only the dev-loop journal half is missing; the issue and wake pipeline worked end to end.

NEXT DISCRIMINATING CHECK
1. Journal: after the events_path repair (or with a scratch parent dir), trigger one over-budget wait and verify the current run's dev-loop/events.jsonl gains both dev-loop.wait.over_budget and dev-loop.wait.reviewer-wake; this is also the proof expectation of issue-6e2d7b91e7d9.
2. Noise/policy: if the 60s budget is meant to catch stalls rather than normal builds, make the trigger compile-progress-aware (e.g. fire only when no compile task completed in the last N seconds) or raise the default above the measured p90. Acceptance: zero over-budget issues for successful builds that keep completing TUs, while a genuinely stalled build still opens exactly one issue and one wake. This is a policy decision, not claimed here.

PROOF STATUS: issue record plus single wake = proven; dev-loop wait event = not found (proof expectation partially unmet). No source fix claimed.
