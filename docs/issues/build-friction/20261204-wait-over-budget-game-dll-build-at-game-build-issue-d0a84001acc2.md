# issue-d0a84001acc2: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (reviewed-evidence-recorded)

### 2026-12-04T04:32:42.505Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Review of the concrete wait occurrence (no duplicate issue created).

WAIT IDENTITY
- wait_id: game-dll-build:2026-12-04T04:16:40.311Z
- kind/stage: game-dll-build / game_build, elapsed 60.541s vs 60.0s budget (0.541s over)
- build_attempt_id: game-dll-20261204T041640407695Z-b2cfd7
- request_ids: build-request-f60065197136
- source_generation 36, evidence.generation 1020 (stale, see defect below)
- dev-loop run: 20261204_030120

OUTCOME: not a stall/hang. The build completed and published
dev-loop.game-generation.ready at 2026-12-04T04:26:54.625Z, generation 1021,
dll build/game/generation-1021/game-g1021.dll, success=true, no_op=false,
total 613.818s (compile 576.661s, link 10.239s, object_scan 7.814s,
publish 0.529s). This is a distinct occurrence from issue-4636c3366762
(wait 03:44:49, attempt d8d111 -> gen 1020), not a duplicate of it.

ACCEPTANCE CHECK (met)
- Issue carries wait_id, stage, reason, elapsed_seconds, build/run IDs, and
  evidence: yes.
- Reviewer wake queued exactly once for this occurrence: yes. In
  logs/2026-12-04/20261204_030120/dev-loop/events.jsonl there is exactly one
  dev-loop.wait.over_budget (line 212, created=true, issue-d0a84001acc2) and
  exactly one dev-loop.wait.reviewer-wake (line 211, wake-43e5cbec9e2a,
  queued=true) matching this wait_id; `rg -c` gives 1 for each and 1 for the
  wake id.

MEASURED CAUSE OF THE OVER-BUDGET WAIT (direct in-build observation)
- One dominant translation unit: src/network/server-gamemode.cpp compiled in
  521.494s (85 percent of total). Its own gcc ftime report (events line 213)
  shows preprocessing 216.98s (45 percent) and template instantiation 85.74s
  (18 percent) inside that TU. Second TU src/npc/npc.cpp 50.143s.
- The build note expected 240s; actual 613.818s, class over-2x,
  overrun 373.818s (postmortem in
  .dev/build-timings/game-dll-20261204T041640407695Z-b2cfd7.json).
- Host was saturated during the whole attempt: in-build sampler mean host CPU
  94.06 percent, peak 100 percent, minimum free RAM 1046.5 MB (585 samples at
  1s). build/game/current.json worker_capacity_history records capacity 3 -> 1
  at 2026-12-04T04:16:57.960Z (reason host_saturated_aggressive_jobs) and
  stayed at 1 for every later sample, 0.4s after the attempt start.
- Caveat: there is no matched pre-build baseline (see gap key), so this is
  direct in-build pressure evidence, not a causal model versus an idle host.
  The 60.541s wait was real compile work, not a dead builder.

EVIDENCE-QUALITY DEFECTS (tracked, not fixed this activation)
- wait["generation"] is 1020 (previous published generation) while this
  attempt targets/publishes 1021. Confirms the stale-generation defect:
  dev-loop only assigns game_build_generation on the terminal result path.
  Belongs to umbrella issue-d220df93f7cb (owner build-coordinator).
- The reason-truncation defect noted on issue-4636c3366762 did NOT recur
  here: this occurrence's reason is a clean "[GAME BUILD] revision=... cpu=...
  ram_mb=..." line.

RECOMMENDATION / NEXT STEP (no source edited; no lease taken)
- The dominant measured cause is the monolithic server-gamemode.cpp TU plus
  host saturation, which is the DLL build-speed work owned by
  issue-136d4553ff92 / issue-d220df93f7cb, not a per-wait defect. Recorded the
  resource gap key build-resource-sampling:game-dll-20261204T041640407695Z-b2cfd7
  once on issue-136d4553ff92 and asked build-coordinator whether the smallest
  next check is a matched pre-build baseline + host commit charge/limit.
- Suggested actionable lever for a later owner: split server-gamemode.cpp
  packet/objective helpers out of the single TU, and avoid queueing another
  DLL build while host CPU is at 100 percent.
