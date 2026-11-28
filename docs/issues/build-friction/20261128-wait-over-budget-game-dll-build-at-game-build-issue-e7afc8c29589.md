# issue-e7afc8c29589: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-recurrence-no-fix)

### 2026-11-28T22:41:29.750Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewed by build-wait-reviewer (wake-6d84b91969a5). Read-only; no source edit, no build requested, no fix claimed.

WAIT UNDER REVIEW: game-dll-build:2026-11-28T22:32:19.026Z, stage game_build, elapsed 60.417s vs budget 60.0s (crossed by 0.417s). request build-request-b8e2a3722b70, build_id 2026-11-28T20:17:44.094847Z, recorded generation 839 / source_generation 38.

ACCEPTANCE CHECK (this occurrence):
- Issue created once: dev-loop.wait.over_budget for this wait_id at 2026-11-28T22:33:21.514Z, created=true (logs/2026-11-28/20261128_213858/dev-loop/events.jsonl, ~L339).
- Reviewer wake recorded once: dev-loop.wait.reviewer-wake at 2026-11-28T22:33:21.514Z, queued=true (~L338).
- Actual reviewer wake wake-6d84b91969a5 queued exactly once at 2026-11-28T22:33:20.385Z (.dev/agent-wake/events.jsonl L4386; requests/wake-6d84b91969a5.json).

UNDERLYING BUILD WAS REAL WORK, NOT A STALL: the waited-on attempt game-dll-20261128T223219080465Z-6c8b5c started 22:32:19.246Z and was still compiling at the wait crossing. Timing jsonl shows changed sources aim-commands.cpp, map-editor.cpp/.h, vehicle-system.cpp, animation-clip-sampling.cpp, animation-overrides.cpp; at 60s it was still in the compile phase (map-editor.cpp completed 52.604s at 22:37:06, vehicle-system.cpp still running). dev-loop --status at review time shows game-build status=building, generation=839, compile phase, jobs=1, cpu=91.03, ram_mb=826.3, host-saturated-aggressive-jobs. So the over-budget crossing reflects a genuinely long build, not a stalled/misreported build.

DISPATCH TIMELINE (this wake): queued 22:33:20.385Z; primary adapter codex claimed 22:33:21.387Z / launched 22:33:21.438Z (pid 15644) and produced no review; wake.retry "stale launched request recovered by scheduler" 22:37:34.356Z; opencode claimed 22:37:35.831Z / launched 22:37:35.857Z (pid 1808, this session). Queue-to-final-launch ~255.5s (~4m15s), within the <=5 min target; attempts=2 and two wake.launched rows for one wait_id, so the exactly-once QUEUE held but the one-launch target was missed. Same codex-primary/two-launch class recorded under issue-84c584957e65.

MISATTRIBUTED LAUNCH RESULT (recurrence): the dev-loop.wait.reviewer-wake row for THIS wait (22:33:21.514Z) embeds wake-df7c3c808f85 (issue-review-sweeper, issue-585ca55b5bb8) in fields.wake.launch_result, not wake-6d84b91969a5. Cause path remains build_friction.py running `agent-wake.py run --once` synchronously and returning the drained (oldest pending) wake's stdout tail. This is the same telemetry defect already tracked in issue-84c584957e65, not a new root cause.

INFERENCE / UNCERTAINTY: The 60s budget is below the typical whole-game DLL build duration (this attempt's note expected 90s; concurrent builds this session took 96-198s and one 569s). That is why over-budget friction issues recur on nearly every build (~100 of this exact "Wait over budget: game-dll-build at game_build" issue in the list, ~90% at 60.0-63s). This is a noisy-budget/coalescing symptom already owned by issue-9a4503f6ed68 (owner wake-proof-wait); this review does not re-propose it. The per-build issue creation itself is working as specified; the friction is budget tuning + the known dispatch/telemetry defects.

NEXT DISCRIMINATING CHECK: confirm generation-840 publication of attempt 6c8b5c completes and record its total seconds; if it exceeds its 90s note expectation, add the measured overrun to issue-136d4553ff92 (build lifecycle) rather than opening a new issue. No duplicate issue created.
