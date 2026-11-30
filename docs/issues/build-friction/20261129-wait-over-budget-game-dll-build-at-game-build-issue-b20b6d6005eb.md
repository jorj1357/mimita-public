# issue-b20b6d6005eb: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed true-positive wait, acceptance met, defects owned)

### 2026-11-29T22:08:01.147Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (read-only). Verdict: confirmed true-positive wait; acceptance met; the two reproduced record defects are already owned. No source edited.

DIRECT OBSERVATIONS
- Wait: game-dll-build:2026-11-29T21:45:04.857Z, stage game_build, elapsed 60.259s vs budget 60.0s. started_utc 2026-11-29T21:45:04.857Z; request_ids [2026-11-29T21:45:04.538Z-09550dbb:mode3:game, build-request-1fe26191abf0].
- Dev-loop journal logs/2026-11-29/20261129_213821/dev-loop/events.jsonl lines 59-60 (run_id 20261129_213821): exactly one dev-loop.wait.over_budget at 21:46:14.527Z (created=true) and exactly one dev-loop.wait.reviewer-wake at 21:46:14.526Z.
- Reviewer wake: exactly one request for this issue, wake-0f74faf75eed; one wake.queued in .dev/agent-wake/events.jsonl; the reviewer-wake event embeds wake-0f74faf75eed. Acceptance "reviewer wake queued exactly once" is met.
- Issue fields: wait_id, stage, reason, elapsed_seconds, started_utc, request_ids and evidence all present; readiness ready, missing=[]. Nothing to add.
- Waited-on build: attempt game-dll-20261129T214504914001Z-2b3763, in-flight generation 905, source_generation 24, revision 486075e89d106ac3082e2aff93afab6cf1c4a0106fb7019ec418eb303a0b5e1a, status ok, total 151.567s (compile 102.418s, object_scan 24.115s, link 13.043s, publish 0.478s), 10 compiled / 648 skipped, jobs 4. Artifact: .dev/build-timings/game-dll-20261129T214504914001Z-2b3763.json.
- Resource during the attempt: mean host CPU 86.56%, peak 100%, min free memory 603 MB, max per-TU queue_wait 64.5s. Slowest TU src/network/server-gamemode.cpp 63.838s (completed 21:47:16.770Z).
- The 60s crossing at 21:46:05Z landed inside the active compile phase and the build finished successfully. This is a true positive for structural build latency under CPU saturation (header fanout from src/rpg/rpg-profile-store.h, build_cause mixed), not a stalled worker and not a detector false alarm.

REPRODUCED RECORD DEFECTS (no duplicate issue created; existing owners)
- Stale identity: evidence.build_id=2026-11-29T20:18:47.249742Z is the prior successful EXE artifact and evidence.generation=904 is the prior published DLL generation, while the in-flight target is attempt ...2b3763 / generation 905. dev-loop.py:3909-3919 emits self.game_build_generation (only set on completion at 3277) and self.latest_build, and stores no run_id. Owner/tracker: issue-7d3dcfd7433b.
- Reason quality: reason is the last 240 chars of a structured worker line (dev-loop.py:3130 detail = line.rstrip()[-240:]), yielding a mid-JSON tail "39079.508,\\"build_attempt_id\\":...". Owner/tracker: issue-6e08d89b55e3.
- Policy: the flat 60s wall-clock trigger fires on normal multi-TU/header-fanout builds; consider a stage/progress-gated budget plus dedup by (kind, stage, active attempt). Owner/tracker: issue-9a4503f6ed68 and issue-7d3dcfd7433b.

INFERENCE / UNKNOWNS
- Inference: the single rpg-profile-store.h changed header plus 10 recompiled TUs and jobs=4 under 100% peak CPU drove the 151.6s total; max queue_wait 64.5s indicates mild worker contention, not starvation.
- Unknown: matched pre-build resource baseline and live-mode journal alignment were unavailable in the resource sample (runtime_alignment status unavailable).

No source edit claimed; dev-loop changes stay with the owner issues above.
