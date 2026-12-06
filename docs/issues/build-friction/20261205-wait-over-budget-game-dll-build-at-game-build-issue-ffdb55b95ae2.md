# issue-ffdb55b95ae2: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (reviewed)

### 2026-12-06T00:27:34.411Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewed occurrence wait_id game-dll-build:2026-12-05T23:57:01.580Z (build attempt game-dll-20261205T235701725415Z-4a3224, generation 1049, request build-request-90a764c43414, run 20261205_235042).

OBSERVED (journal C:\mimita-v9\logs\2026-12-05\20261205_235042\dev-loop\events.jsonl):
- Wait start 23:57:01.580Z; budget crossed at ~23:58:02 (60.915s). Build was NOT hung: codegen cache-hit, then TUs completed continuously. effect-part-render.cpp compiled at 23:57:52.228; vehicle-system.cpp was enforcing at the 60s mark and failed at 23:58:17.405 after 25.212s compile with 20.063s queue_wait. Build result: failed phase=compile ("spec was not declared", vehicle-system.cpp:3429 etc.).
- Postmortem: mean host CPU 83.61%, peak 100.0%, min free memory 236.3 MB, queue_wait_max 20.063s. So the >60s wait is a slow whole-game DLL build under host saturation, not a deadlock.
- Reviewer wake queued exactly once: events "dev-loop.wait.reviewer-wake" (wake-3aa796475791, issue-ffdb55b95ae2) and "dev-loop.wait.over_budget" created=true. Wake request/claim/launch confirmed in .dev/agent-wake/events.jsonl. Acceptance (wait_id/stage/elapsed/build/run IDs; one reviewer wake) is met.

DEFECT (diagnostic, low risk): the issue `reason` is a corrupted JSON fragment, e.g. "9015.0,\"build_attempt_id\":\"...\",...\"record_overhead_ms\":39.783}". Cause: dev-loop.py _record_game_build_output (dev-loop.py:3107,3137) sets self.game_build_detail = line.rstrip()[-240:] for EVERY worker stdout line, including recognized structured [GAME_*] JSON lines, and check_wait_budget (dev-loop.py:3938) copies that into the issue reason. The 240-char truncation cuts into the JSON, so the human-facing detail is a raw fragment. Second occurrence issue-aee8cf9a2126 shows the same pattern (":60640.0, ..."). Suggested fix: when a line is a recognized structured event, set game_build_detail to a compact human string (e.g. "compiling <path>" / "<stage> <state>") instead of the raw tail; keep the raw line in the structured event only. Owner: dev-loop.py (unclaimed).

RECURRENCE/POLICY NOTE: Same wait recurred at 00:04:05Z and was recorded as issue-aee8cf9a2126 (separate issue). build_friction.record_wait_incident keys uniqueness on wait_id, so each distinct wait start deliberately opens a new issue even for identical stage/reason, which conflicts with the reviewer prompt's "add the occurrence instead of creating a duplicate issue." Not changing behavior here; flag for a product decision on whether to coalesce same-kind waits within a window. Recurring root cause on both is the same resource pressure (CPU ~100%, low free RAM) during the rl-physics retry series.

SCOPE: review only; no source edits, no build, no run started, no issue closed. Next discriminating check for an owner: capture host CPU/RAM and per-TU queue_wait during a reproduction to confirm the budget is resource-bound, and, separately, decide if the 60s fixed wait budget should be stage-aware for whole-game builds.
