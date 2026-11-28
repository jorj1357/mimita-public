# issue-0d3d60f69a52: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (pass)

### 2026-11-28T22:02:17.603Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded reviewer wake wake-d666d0fa0f26 (read-only: no source edits, no builds, no close, no fix claim).

RECORD / ACCEPTANCE
- Readiness ready=true, missing=[], score 8/8. The issue carries wait_id, stage, reason, elapsed, generation, request_ids, paths, acceptance, and proof expectation. No clarification needed.
- Exactly one issue and one reviewer wake exist for this wait: `dev-loop.wait.over_budget` run_id=20261128_210930 at 2026-11-28T21:34:06.086Z, wait_id `game-dll-build:2026-11-28T21:33:04.028Z`, elapsed=60.668s, budget=60.0s, created=true; single `wake.queued` for wake-d666d0fa0f26 at 21:34:05.074Z (issue issue-0d3d60f69a52). No duplicate issue or wake. Acceptance met.
- Journal: logs/2026-11-28/20261128_210930/dev-loop/events.jsonl (over_budget + reviewer-wake). Wake lifecycle: .dev/agent-wake/events.jsonl.

ROOT CAUSE (this occurrence = real compile over budget, not lifecycle-only)
- The in-flight attempt was generation 835: game-dll-20261128T213304152208Z-686e0f, started 21:33:04.152Z, completed 21:34:16.382Z, success=true, total 72.23s (worker 60.219s). Source: .dev/build-timings/game-dll-20261128T213304152208Z-686e0f.json.
- It compiled exactly 3 TUs (skipped 645): src/audio/miniaudio-impl.cpp 22.324s (NEW TU), src/audio/audio.cpp 19.345s (changed), module-identity-provider 1.221s. Both audio TUs had cache invalidation "missing or invalid dependency file", i.e. first population of the new miniaudio split (build-note 924f9d0bfac1, agent npc-cost-and-measurement, expected 150s, actual 72s => 77.77s under expectation).
- Budget breakdown: compile 43.119s + link 9.344s + object_scan 3.808s + queue_wait_mean 6.46s (max 19.374s) = the 60s crossing. So this wait is dominated by legitimate first-time compile of the split audio TUs plus link, not scan/manifest overhead.
- Confirmed one-time: the immediately following build game-dll-20261128T213913741435Z-d0959d (gen 835) compiled 0, skipped 647, total 25.03s, success, under budget. The new objects are cached, so this specific wait should not recur unless audio changes again.

RESOURCE EVIDENCE
- Attempt resource: peak host CPU 99.901%, mean 87.35%, minimum available memory 1122 MB (postmortem). The build ran at 1 job under host saturation (many concurrent agents). This plausibly lengthened the wait but is not the primary cause.

EVIDENCE-QUALITY DEFECTS (same canonical defect as issue-c3ecfab72cba / issue-136d4553ff92; not a new issue)
- evidence.reason is a truncated GAME_STAGE JSON fragment ("erand scan\",\"raw\":..."), not a readable phase.
- evidence.build_id = 2026-11-28T20:17:44.094847Z is the EXE build id, not the game-DLL attempt id (game-dll-20261128T213304152208Z-686e0f, in-flight 21:33:04.152Z). evidence.generation=834 is the last published gen; the in-flight build was 835. request_ids=[build-request-22bda050d71d] is the correct link. These mislead a reviewer and are already assigned to the canonical lifecycle/evidence issue; do not duplicate here.

WAKE-DELIVERY NOTE (unknown cause, no duplicate issue)
- The primary codex adapter launched 21:34:06 then exited; the opencode fallback was only claimed at 21:54:19 (~16 min later) under heavy host load. This delayed the review but produced no duplicate wake. Cause unproven (resource contention vs adapter exit); tracked as observation only.

NEXT DISCRIMINATING CHECK
- For this issue the check is already satisfied by the follow-up build (compiled=0, 25.03s). At the fleet level, the sweeper's classification (each wait_id joined to attempt postmortem: no_op/lifecycle vs real_compile_over_budget) remains the right aggregate next step, and the wait-record reason/build_id defect belongs to the canonical evidence fix.

VERDICT: occurrence-confirmed and fully explained (one-time miniaudio TU split compile); no code fix or budget change needed for this occurrence; canonical lifecycle/evidence follow-ups live in issue-136d4553ff92 / issue-c3ecfab72cba. Issue left open, not closed, no behavior proof claimed.
