# issue-2168d51a41aa: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (changes_requested)

### 2026-11-28T20:56:34.162Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewed wait occurrence against dev-loop journal (run 20261128_171225).

CONFIRMED: dev-loop.wait.over_budget at 20:28:10.991Z has wait_id game-dll-build:2026-11-28T20:26:56.658Z, stage game_build, elapsed 61.708s, budget 60s, request build-request-3acdff411cc9. Exactly one dev-loop.wait.reviewer-wake for this wait_id (wake-c168c47b28ea). In-progress attempt game-dll-20261128T202656860438Z-1a2187 built generation 828, published 20:29:51, total 173.94s (compile 77.6s, link 58.6s, peak CPU 100%, min free mem 87 MB). The over-budget wait is real.

DEFECTS:
1. reason is a raw JSON tail (30359.0,"build_attempt_id":...) because game_build_detail = line.rstrip()[-240:] (dev-loop.py:3129-3161) and the wait copies it as reason (dev-loop.py:3912). Same in issue-e26faaf16bef and issue-c632de44f8d6.
2. build_id is the previous published artifact (self.latest_build, dev-loop.py:3916) and generation is stale (827; null in issue-e26faaf16bef) because game_build_generation is only set at completion (dev-loop.py:3277).
3. No run_id in evidence (run is 20261128_171225), though acceptance requires build/run IDs.
4. Duplicate issues: dedupe is by exact wait_id only (build_friction.py:131-202); every new attempt has a new started_utc => new wait_id => new identical-title issue. Same run already has issue-747933df08a6, issue-6ed1b2897c5b, issue-004c549df353, issue-0e64599cd133; today adds issue-2168d51a41aa and issue-e26faaf16bef. Contradicts "add the occurrence instead of creating a duplicate issue".
5. Wake can be lost: agent-wake.py run --once has timeout=30 (build_friction.py:244-246); TimeoutExpired escapes to dev-loop.py:3946, but reported_wait_ids was already set (3929) and over_budget is emitted after wake (3941), so the occurrence has no wake and no over_budget event. Observed: wait game-dll-build:2026-11-28T18:00:34.216Z at 18:02:12.828Z.

NEXT STEPS (unowned): derive reason from structured phase; capture attempt id/generation at start and add run_id; collapse recurring same-kind/stage waits into one issue with occurrences (needs sign-off); record issue+event before wake and retry on timeout; decide a separate measured budget for routine whole-game builds (~170s here).

Confidence: high on journal + file:line causes. Unknown: daemon pid 24144 logged source-hash-changed/deferred at 20:26:53, so on-disk dev-loop source may differ from the running daemon.
