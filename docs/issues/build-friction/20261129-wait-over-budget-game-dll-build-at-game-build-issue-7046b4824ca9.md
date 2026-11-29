# issue-7046b4824ca9: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (partial: wake-once-ok, reason+build-identity defective)

### 2026-11-29T20:34:02.744Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake-524810b07ad7, prompted 2026-11-29T20:26:58Z). Read-only: no source edit, no build request, no file claim.

VERDICT: partial. The wait was recorded and exactly one reviewer wake was queued for it, but the evidence `reason` and build identity are defective (both are already-tracked defects). The over-budget wait itself is a healthy compile, not a stall.

ACCEPTANCE CHECK (issue-7046b4824ca9)
- wait_id: present `game-dll-build:2026-11-29T20:25:57.170Z` OK.
- stage: `game_build` OK.
- elapsed: 60.829s vs budget 60.0s OK.
- reason: FAIL. The stored reason is the last 240 chars of a raw [GAME_FILE] worker row and starts mid-token: `ssive DCE","raw":"tree aggressive DCE ...","progress_write_ms":16.689,"record_overhead_ms":17.697}`. It is the byte tail of `.dev/build-timings/game-dll-20261129T202557193471Z-13c139.jsonl` line 102, `translation_unit.completed` for `src/network/multiplayer-reconcile.cpp` (compiled 40.515s, wall 20:26:50.840Z). Source: `dev-loop.py:3130 detail = line.rstrip()[-240:]`, assigned `:3160 game_build_detail`, read `:3912 reason=self.game_build_detail or self.last_message`. Not a readable stage summary.
- build/run IDs: PARTIAL/STALE. `evidence.build_id = 2026-11-29T20:18:47.249742Z` is the last published EXE artifact id (`self.latest_build`) and `generation = null`; the actual in-flight attempt was `game-dll-20261129T202557193471Z-13c139`, source_generation 22, requested by `2026-11-29T20:25:56.819Z-572ca91c:mode3:game` (present in request_ids). No run_id (N/A for a build). Same stale-identity defect as issue-9a4503f6ed68.
- evidence: present and otherwise complete (budget/kind/elapsed/request_ids/source_generation/stage/started/wait_id).
- reviewer wake exactly once: OK. `.dev/agent-wake/events.jsonl` has exactly one `wake.queued` referencing issue-7046b4824ca9 (wake-524810b07ad7, created 20:26:58.558Z). The request was claimed/launched 20:28:21Z after one internal retry (attempts=2) - one request, no duplicate issue and no duplicate wake.

BUILD CONTEXT (is the wait justified?)
Attempt `game-dll-20261129T202557193471Z-13c139` (revision 95069a27..., debug) was still `status=building` when this review ran (dev-loop `game-building`, jobs=7, cpu=99%, host-saturated-aggressive-jobs). It invalidated 23 TUs because `src/vehicles/vehicle-profile.h` was newer, and completed `multiplayer-reconcile.cpp` 40.5s, `payload-runtime.cpp` 31.7s, `input-poll.cpp` 42.8s, `engine-tick-setup.cpp` 98.6s, `server-policy-module.cpp` 98.4s. The most recent finished game-DLL builds took 150.253s and 164.847s. The flat `WAIT_ISSUE_SECONDS=60` (dev-loop.py:114) is below normal incremental whole-game DLL cost, so this is the expected fixed-budget false positive, not a stalled loop.

DISPOSITION
No new issue filed and no duplicate. This occurrence's reason-field evidence is appended to the existing owner issue-6e08d89b55e3; the fixed-60s noise and stale identity already belong to issue-9a4503f6ed68 (root build-timing issue-136d4553ff92). No fix claimed here: dev-loop.py is a shared path and a fix needs a separate claim plus build/test proof.
