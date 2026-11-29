# issue-2895d4f8e677: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Context

### 2026-11-29T00:11:12.775Z — build-wait-reviewer

related_build: game-dll-20261128T232727565887Z-a91980
related_run: 20261128_225058

## Review (reviewed)

### 2026-11-29T00:11:22.622Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review by build-wait-reviewer (wake-052a3c3aa2d2). Read-only: no source edit, no build/test started, no fix or closure claimed.

VERDICT
Reviewed — this wait is a legitimate long whole-game rebuild, not a wedged/hung build. The build completed and published. The over-budget wake path fired correctly (one issue, one reviewer wake). Acceptance for this occurrence is met only nominally: the `reason` is a truncated raw worker-output tail and the `build_id`/`generation` fields carry the previous build's identity, not the in-flight attempt. Both are already tracked (cross-links below); not duplicated here.

DIRECT OBSERVATIONS (journal + artifacts)
- Wait event: `dev-loop.wait.over_budget` at 2026-11-28T23:28:29Z in `logs/2026-11-28/20261128_225058/dev-loop/events.jsonl`; wait_id `game-dll-build:2026-11-28T23:27:27.485Z`, kind game-dll-build, stage game_build, elapsed 60.678 s, budget 60.0 s, created=true.
- Reviewer wake: `dev-loop.wait.reviewer-wake` same second, issue issue-2895d4f8e677, queued=true. The injected wake request is `.dev/agent-wake/requests/wake-052a3c3aa2d2.json`: issue issue-2895d4f8e677, adapter opencode, created 2026-11-28T23:28:28.735Z, claimed/launched 2026-11-29T00:02:58.7Z. Exactly one wake for this wait_id.
- Build outcome (same attempt): `game-dll-20261128T232727565887Z-a91980`, generation 847, source_generation 85, revision 677935a05e3d…, status ok, published 2026-11-28T23:36:59Z. Totals: 571.631 s (compile 559.701 s, link 2.763 s, object-cache scan 3.657 s); compiled 114, skipped 538. `dev-loop.game-build.file` rows show TUs completing continuously from 23:27:35 to 23:36:54, so the worker was progressing, and the attempt timeout was never approached.
- Cause of the long rebuild (direct): `changed_paths` included headers `src/physics/physical-entity.h`, `src/npc/npc.h`, `src/npc/npc-combat.h`, `src/npc/npc-traversal.h`, `src/vehicles/vehicle-types.h` plus 6 .cpp. Cache invalidations record `dependency newer than object: …physical-entity.h` (constraint-*, actor-triangle-solver, physics-collision-glb-sweep-slide, …) and `missing or invalid dependency file` for npc.cpp / npc-traversal.cpp / physical-entity.cpp. This is an ordinary header-fanout rebuild, not an error loop.
- Postmortem `.dev/build-timings/game-dll-20261128T232727565887Z-a91980.json`: budget derived 20 s (5 changed sources), class over-5x, overrun 551.631 s; slowest TUs scenario-recorder 251.6 s, vehicle-system 249.7 s, terminal 231.3 s, engine-tick-camera 220.8 s, engine-tick-net 215.1 s; `notes: []` and `why_missing: true` (no build note attached to this attempt).
- Resource samples (direct, host only): 559 × 1 s samples; mean host CPU 77.937 %, peak 100.0 %, minimum available memory 137,723,904 B (~131 MiB). `resource_sampling.runtime_alignment.status = unavailable` (reason fresh_server_and_client_journal_evidence_not_matched), so no matched live workload/frame evidence exists for this attempt.

INFERENCE (labeled)
The 60 s budget is flat (`WAIT_ISSUE_SECONDS`) while this attempt's derived postmortem budget was 20 s; a multi-minute header-fanout rebuild therefore trips friction at 60 s. High host CPU was present, but whether it lengthened the build is UNKNOWN because runtime-aligned samples are unavailable.

FIELDS / ACCEPTANCE
Readiness was ready=true, missing=[]. `related_build`/`related_run` were empty for this occurrence; this review sets them to `game-dll-20261128T232727565887Z-a91980` and `20261128_225058`. Note the acceptance clause "carries … reason … build/run IDs" is only nominally satisfied by the stored evidence:
- `evidence.reason` = `71.351,"build_attempt_id":"game-dll-20261128T232727565887Z-a91980",…}` — a mid-JSON tail, not a readable reason. Origin: `dev-loop.py:3130` sets `game_build_detail = line.rstrip()[-240:]` for every `[GAME_*]` line, then `:3912` uses it as `reason`. Tracked by issue-6e08d89b55e3.
- `evidence.build_id` = `2026-11-28T20:17:44.094847Z` and `evidence.generation` = 846 — the previous successful build, not this attempt (a91980 / gen 847). `self.latest_build` and `self.game_build_generation` update only on completion (`dev-loop.py:3277`). Tracked as item 3 of issue-9a4503f6ed68.
- Wake delivery was late: created 23:28:28Z, launched 00:02:58Z (~34.5 min). Tracked by issue-84c584957e65 (late over-budget reviewer dispatch / fallback adapter).

CROSS-LINKS (do not duplicate)
- Canonical same-signature analysis and dedup/budget recommendation: issue-cd4419a21129 (reviewed 2026-11-28T23:32:05Z).
- Feature umbrella (stale in-flight identity + per-attempt duplication, owner wake-proof-wait): issue-9a4503f6ed68.
- Truncated raw reason field: issue-6e08d89b55e3.
- Late reviewer-wake dispatch: issue-84c584957e65.

RECOMMENDED NEXT STEP (not implemented here; shared dev-loop/coordination path needs an owner decision)
Under umbrella issue-9a4503f6ed68: carry the in-flight `build_attempt_id`/`generation`/`revision` in wait evidence (from worker progress, not completion state) and derive the budget from the build note's `expected_seconds` plus a liveness signal instead of a flat 60 s. Reason readability stays with issue-6e08d89b55e3. This issue can remain as the concrete occurrence record for a91980.

Confidence: high on wait/build facts (journal + postmortem + cached resource samples); medium on budget-policy proposal; unknown on resource causality. No build or test was started by this review.
