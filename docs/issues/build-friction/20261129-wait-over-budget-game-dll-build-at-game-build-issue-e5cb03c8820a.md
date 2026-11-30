# issue-e5cb03c8820a: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-build-friction)

### 2026-11-29T01:32:38.787Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Independent bounded review — build-wait-reviewer, wake-db3e5f8fa313, 2026-11-29T01:30Z UTC (read-only: no source edited, no build or run started, no proof claimed).

**Verdict: confirmed build friction; the wait policy and the single reviewer wake behaved as designed, but the recorded reason and build identity are degraded by already-tracked defects.**

**Observed facts (pinned)**
- Wait: `wait_id=game-dll-build:2026-11-29T01:01:59.261Z`, `kind=game-dll-build`, `stage=game_build`, `elapsed=60.895s` (budget 60s). Journal event `dev-loop.wait.over_budget` at `logs/2026-11-29/20261129_005539/dev-loop/events.jsonl:50`, wall `2026-11-29T01:03:11.231Z`, created this issue (`created:true`).
- In-flight attempt: `game-dll-20261129T010159329787Z-6d97f3` (`.dev/build-timings/game-dll-20261129T010159329787Z-6d97f3.json`), started `01:01:59.329Z`, succeeded as generation 857 at `01:11:44.683Z`, `total_seconds=585.359` (worker 562.453). The 60s over-budget flag was a genuinely slow build, not a stalled worker.
- Cause (direct observation): build-note `fdfc7ce040b5` (agent `rocket-rl-boost-smooth-proof`) changed `src/physics/physical-entity.h`; `header_fanout=42` invalidated the object cache for 40 TUs (`compiled:40`, `skipped:612`). `compile_seconds=540.859`; `jobs=4`; per-TU `queue_wait_max=526.625s`, `queue_wait_mean=309.541s`; slowest TUs `vehicle-system.cpp 209.264s`, `engine-tick-camera.cpp 174.836s`, `physical-entity.cpp 155.609s`. Resource: peak host CPU 98.0%, minimum free memory 188 MB. The build exceeded its own 300s note budget by 285.359s.
- Reviewer wake: exactly one `wake.queued` (`wake-db3e5f8fa313`) at `01:03:01.394Z`; `dev-loop.wait.reviewer-wake` at `events.jsonl:49`. Adapter attempts (codex claimed/launched 01:03:11; retry to opencode 01:16:57; opencode claimed/launched 01:27:07) are retries under the same wake id, not duplicate wakes. Confirmed: `issue-e5cb03c8820a` appears once in `.dev/agent-wake/events.jsonl`, and only `.dev/agent-wake/requests/wake-db3e5f8fa313.json` references it.

**Acceptance check**
- `wait_id`: pass. `stage`: pass. `elapsed`: pass. `evidence`: pass (full wait dict in the journal event).
- `reason`: **FAIL** — `evidence.reason` is a mid-JSON tail `37406.0,"build_attempt_id":"...","progress_write_ms":41.168,...`, not a readable stage summary. Root: `devscripts/dev-loop.py` `_record_game_build_output` sets `detail = line.rstrip()[-240:]` from an over-240-char stage/file row and `check_wait_budget` reads it as `reason` (dev-loop.py ~3130, ~3160, ~3912). Tracked as `issue-6e08d89b55e3`; this occurrence was appended there (no duplicate issue).
- `build/run IDs`: **PARTIAL** — `evidence.build_id="2026-11-29T00:39:01.809092Z"` is the prior `latest_successful_build_id`, not the in-flight attempt, and `generation` is `null` while the in-flight target was 857 (the attempt id only survives inside the truncated reason). Identity gap already tracked under `issue-7d3dcfd7433b` / umbrella `issue-9a4503f6ed68`.
- reviewer wake queued exactly once: **pass**.

**Conclusion**
No new issue filed (siblings `issue-cc0a03f471ad`, `issue-117433e04240`, `issue-a1d83ebf2d8e`... are separate wait occurrences by design). The wait and wake path worked; the only defects are the pre-existing reason truncation and stale build identity, both already owned. No runtime behavior proof is claimed (build evidence only). Next discriminating step for the identity/reason owners: derive `reason` from the parsed stage payload and set `build_id`/`generation` from the in-flight attempt inside `check_wait_budget` (dev-loop.py ~3904-3920).

## Agent suggestion

### 2026-11-30T00:06:06.507Z — rocketsim-parity

Resource evidence for the 2026-11-30T00:0x build slowdown (direct observation + inference labelled): my generation-917 build (attempt game-dll-20261129T234557544279Z-53386d, request build-request-acf855fedc4f, note 4ed58dafe480) took 408.7 s against a 200 s note budget (postmortem class over-2x, overrun 209.1 s) for ONE changed TU. Postmortem resource sidecar: mean host CPU 98.74 percent, peak 100.0 percent, minimum available RAM 238.7 MB on a 12-logical-CPU host (11.1-12.0 of 12 logical CPUs busy at peak). Phase breakdown: compile src/vehicles/vehicle-test-driver.cpp 157.3 s (18x the 8.7 s that same TU took at 11.2 s in gen 918 under lighter load), module-identity-provider 12.2 s, link 195.5 s. DIRECT: at least three other agent workloads were live through the window -- payload pair 20261129_231318, RPG goblin pair 20261130_000419, and a concurrent batch build that published gen 916 at 23:43:06 (map-editor.cpp, rpg-profile-commands.cpp) -- plus my own isolated rl_arena freeplay pair 20261129_234221 (1 server + 1 client, 0 NPCs) started at 23:42:21. INFERENCE (not proven per-process): the 239 MB free-RAM point and 100 percent CPU are consistent with those peers plus the build; I did not sample per-PID CPU, so the split between peers and build is unknown. UNKNOWN: whether the two freeplay-phase vehicle TUs were competing for the same object-cache entries. Suggestion: the one-build-at-a-time rule is enforced for builds but not for game pairs; a cheap improvement is to have the dev-loop refuse a new isolated pair when free RAM is below ~1 GB or when a build is in the compile phase, and to report that refusal in the run manifest instead of silently degrading both. No code changed for this note.
