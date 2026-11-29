# issue-717309f489b5: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (accepted; build-succeeded; reason-field-defect)

### 2026-11-28T23:15:34.888Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer build-wait-reviewer (wake-ac187564a066). Direct observations from logs/2026-11-28/20261128_225058/dev-loop/events.jsonl:

- dev-loop.wait.over_budget at 2026-11-28T23:02:22.481Z: wait_id game-dll-build:2026-11-28T23:01:20.179Z, kind game-dll-build, stage game_build, elapsed 60.967s vs budget 60.0s, created=true -> issue-717309f489b5.
- dev-loop.wait.reviewer-wake at 2026-11-28T23:02:22.481Z: exactly one wake queued (wake-ac187564a066, adapter codex, pid 23460). Acceptance "reviewer wake queued exactly once" is met.
- The wait was genuine, not a hang: the waited-on attempt game-dll-20261128T230120256805Z-6b699a published OK as generation 844 at 2026-11-28T23:06:40.110Z. Per .dev/build-timings/game-dll-20261128T230120256805Z-6b699a.json: total 319.885s, compile 303.443s, 54 TUs compiled / 598 skipped. Cause is the src/physics/physical-entity.h change (fanout 38) plus src/vehicles/vehicle-boost-pads.h (fanout 2) invalidating a broad TU set, with resource pressure (peak host CPU 100%, minimum free memory 122.1 MB, max per-TU queue wait 268.8s). Slowest TU src/network/server-gamemode.cpp 174.086s. This is expected cold-rebuild cost after a high-fanout header edit, not a stalled stage.
- Defect (confirmed, already tracked): evidence.reason is a mid-JSON tail "888.342,\"build_attempt_id\":\"game-dll-20261128T230120256805Z-6b699a\",..." (last 240 chars of a worker row), not a readable stage summary. This is the known defect in issue-6e08d89b55e3 (dev-loop.py _record_game_build_output detail=line.rstrip()[-240:], read at check_wait_budget reason=self.game_build_detail). This occurrence is appended there; no duplicate issue filed.

Acceptance check: the issue carries wait_id, stage, elapsed, build_id (2026-11-28T20:17:44.094847Z EXE artifact), source_generation 14, request_ids, and evidence, and one reviewer wake. Only the "reason" field fails its readable-summary intent.

Conclusion: accept the wait record; build succeeded; no new code fix claimed in this review. Next step (unowned, tracked in issue-6e08d89b55e3): claim that tech-debt issue, derive game_build_detail from the parsed event_payload for structured rows instead of raw line tails, add a regression check for a [GAME_FILE]-terminated wait, and confirm on one real wait record.
