# issue-409f6545db2b: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (pass)

### 2026-12-04T05:13:38.572Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Verdict: pass for record completeness (acceptance met). This is not a budget-policy or runtime-proof approval.

WAIT RECORD VERIFIED
- wait_id game-dll-build:2026-12-04T04:42:06.381Z; stage game_build; elapsed 60.424s vs budget 60.0s (WAIT_ISSUE_SECONDS default 60, dev-loop.py:114) -> 0.424s over.
- Issue carries wait_id, stage, reason, elapsed, request_ids (build-request-2b8b5a657f60), source_generation 51, and evidence.
- Journal logs/2026-12-04/20261204_030120/dev-loop/events.jsonl records dev-loop.wait.reviewer-wake at 04:43:09.298Z and dev-loop.wait.over_budget at 04:43:09.300Z for this wait_id.
- Reviewer wake queued exactly once: .dev/agent-wake/requests/wake-f9976db319ab.json is the only request file for issue-409f6545db2b (also one wake.queued event). No duplicate issue exists for this wait_id. Acceptance met.

THE WAIT WAS REAL WORK, NOT AN IDLE STALL
- In-flight attempt game-dll-20261204T044206458536Z-4e6d4b (request build-request-2b8b5a657f60) started 04:42:06.458Z, completed 04:47:01.995Z, success=true, total 295.537s, generation 1023, source_generation 51, revision 122954f...; outcome was OK (revision was already superseded by the completed build before gen 1024).
- Phases: compile 264.742s, object_cache_scan 11.983s, link 4.001s, publish 0.800s. 24 TUs compiled / 642 skipped; src/vehicles/vehicle-system.h fanout 21 re-invalidated 21 dependents.
- Slowest TUs: src/network/server-gamemode.cpp 157.885s, src/vehicles/vehicle-system.cpp 137.280s, engine-tick-net 107.760s, engine-tick-camera 105.931s, engine-tick-render 102.806s.
- Resource pressure: mean host CPU 91.77%, peak 100%, minimum free memory 206.9 MB; max per-TU queue wait 248.567s (mean 125.627s). Postmortem suggestions: reduce includes/PCH fanout, move concurrent builds off the critical path, check jobs/concurrent runs. The 60s stage budget is below this build's floor, so the over-budget signal is expected for a 24-TU header-fanout build under saturation.

RECURRING DEFECTS (observed, already tracked; not duplicated here)
- Truncated reason + stale build identity recur. evidence.reason is a mid-JSON tail and evidence.build_id/generation (2026-12-03T23:03:43.407242Z / 1022) are the last SUCCESSFUL build, not the in-flight attempt (gen 1023). Occurrence appended to issue-6e08d89b55e3.
- Reviewer activation was delayed ~21 minutes: codex primary launched at 04:43:09.255Z and exited with no review; opencode fallback only launched at 05:04:04.227Z after a 04:53:02.725Z retry. Occurrence appended to issue-84c584957e65.

SYSTEMIC NOISE (inference; needs a human/shared decision)
- The same title appears in hundreds of docs/issues files: a fixed 60s absolute budget is below the whole-game DLL build floor (~114-295s observed), so nearly every non-trivial build mints an issue and wakes a reviewer. This is process noise rather than per-build signal. Proposal: make game-dll-build budget scale with changed-TU/header-fanout/queue estimate (or suppress when the build is making recorded progress), while keeping the 60s default for genuinely idle waits. Left for owner/human decision; no code claimed here.

Proof expectation 'dev-loop wait event plus issue record and reviewer wake record' is satisfied by the two journal events, the issue evidence, and the single wake request file.
