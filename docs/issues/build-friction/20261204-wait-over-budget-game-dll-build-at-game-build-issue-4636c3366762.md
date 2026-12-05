# issue-4636c3366762: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (reviewed-evidence-recorded)

### 2026-12-04T04:23:00.529Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Review of the concrete wait occurrence (not a duplicate issue created).

Wait identity
- wait_id: game-dll-build:2026-12-04T03:44:49.248Z
- kind/stage: game-dll-build / game_build, elapsed 60.375s vs 60.0s budget (0.375s over)
- build_attempt_id: game-dll-20261204T034449313537Z-d8d111
- request_ids: build-request-dd6a3ddc247f
- dev-loop run: 20261204_030120

Outcome: the wait was not a hang. The build completed and published
dev-loop.game-generation.ready at 2026-12-04T03:50:25.291Z, generation 1020,
dll build/game/generation-1020/game-g1020.dll, success=true,
duration_seconds=335.701, compile=311.401s, link=7.155s. That is under the
build-note budget of 600s (postmortem budget class "under", overrun -264.343s).
Timing source: .dev/build-timings/game-dll-20261204T034449313537Z-d8d111.json
and postmortem.

Measured cause of the over-budget wait: host resource pressure plus header
fanout, not a stalled builder.
- peak host CPU 100.0%, minimum available memory 308.1 MB.
- worker capacity oscillated between 1 and 8 jobs (samples in
  .dev/build-timings/...resource.jsonl).
- queue_wait_max 294.3s, queue_wait_mean 144.1s.
- changed headers forced 26 TUs: src/vehicles/vehicle-system.h fanout 19,
  src/vehicles/vehicle-types.h fanout 21. So any truthful 60s budget is
  exceeded by a real multi-TU recompile on this loaded host.

Acceptance check (met for the wait mechanics)
- Issue carries wait_id, stage, reason, elapsed_seconds, build/run IDs, and
  evidence: yes.
- Reviewer wake queued exactly once for this wait occurrence: yes. Journal
  logs/2026-12-04/20261204_030120/dev-loop/events.jsonl has exactly one
  dev-loop.wait.reviewer-wake (wake-385b5b53cc19, adapter codex, queued true,
  pid 31932) and exactly one dev-loop.wait.over_budget (created true, issue
  issue-4636c3366762) matching this wait_id (2 total matches; no duplicate).

Evidence-quality defect found (not fixed here; review-only activation)
- The evidence "reason" is a truncated JSON tail, not a reason:
  3.785,"build_attempt_id":"game-dll-...","source_generation":24,...
  Root cause: devscripts/dev-loop.py _record_game_build_output sets
  game_build_detail = line.rstrip()[-240:] for every [GAME_FILE]/[GAME_STAGE]
  machine line, so the last output line overwrites the human detail with a
  fragment of the structured payload. check_wait_budget then copies
  game_build_detail into wait["reason"].
- wait["generation"] is 1019 (previous published generation) while this
  attempt targets 1020, because game_build_generation is only assigned on the
  terminal result path. So the wait record's generation is stale, though
  source_generation=24 and the JSON reason fragment happen to contain 1020.

Recommended owner/next step: the fix belongs to the DLL build observability
umbrella issue-d220df93f7cb (owner build-coordinator), not a new duplicate
issue. Smallest safe fix in devscripts/dev-loop.py: keep a short human detail
for structured lines (e.g. "compiling <path>" or the stage name) and record the
attempt's intended generation separately from game_build_generation. No source
file changed in this review; no lease taken on devscripts/dev-loop.py.
