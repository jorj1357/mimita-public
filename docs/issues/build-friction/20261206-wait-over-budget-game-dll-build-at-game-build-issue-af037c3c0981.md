# issue-af037c3c0981: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (reviewed)

### 2026-12-06T01:18:02.391Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded read-only review by build-wait-reviewer (wake-4ffe5f6dbd3e) at 2026-12-06T01:1xZ. No source edit, no compiler, no build/test started, no fix or closure claimed.

ACCEPTANCE CHECK
- wait_id present: pass (game-dll-build:2026-12-06T00:56:45.191Z).
- stage present: pass (game_build).
- reason present and readable: pass ("[GAME BUILD] change 1e1665d223... -> 0652927403... added=0 removed=0 changed=3 headers=0"); the known JSON-tail reason defect did NOT reproduce here.
- elapsed/budget: pass (60.373s vs 60.0s).
- build/run IDs: PARTIAL. request_ids [build-request-89f93f0babd8] and source_generation 16 are correct for the in-flight attempt, but the recorded build_id 2026-12-05T18:06:42.732797Z is the PRIOR successful build and the recorded generation 1053 is the prior published generation. The actual in-flight attempt was game-dll-20261206T005645458024Z-0131d1, generation 1054, source_generation 16, request build-request-89f93f0babd8 (build/game/current.json generation 1054; .dev/build-timings/game-dll-20261206T005645458024Z-0131d1.json generation 1054). This is the existing stale-identity defect at dev-loop.py:3942-3943 (self.latest_build / self.game_build_generation), not a new defect.
- evidence: pass (full wait dict stored).
- exactly one reviewer wake: pass. Run 20261206_002739 dev-loop events line 59 (dev-loop.wait.reviewer-wake) embeds wake-4ffe5f6dbd3e (queued true, adapter codex, pid 21888); line 60 (dev-loop.wait.over_budget) has created true for issue-af037c3c0981. One wake request file, no duplicate.

WAIT SEMANTICS / FIRST DIVERGENCE
- Not a stall: the waited-on build game-dll-20261206T005645458024Z-0131d1 SUCCEEDED in 60.187s (started 00:56:45.458, completed 00:57:45.638; status ok) against build-note expected_seconds=120 (under by 59.813s). Phases: compile 32.828s, object_scan 4.281s, link 8.094s, publish 0.672s, validation 0.594s, queue_wait_max 0.015s; 3 compiled / 727 skipped.
- The wait fired at 60.373s, i.e. ~0.56s past budget and only ~0.187s after the build's own wall time crossed 60s. This was a marginal over-budget on a successful warm rebuild, not an idle wait.
- Resource pressure contributed: postmortem mean host CPU 89.13%, peak 98.5%, minimum free memory 2233.4 MB; worker capacity throttled 4 -> 1 (memory_aware, 00:57:01.994Z) -> 2 (00:57:06.623Z), host_saturated_aggressive_jobs at CPU 98.2%. Slowest TUs: src/perf/perf-frame.cpp 27.934s, src/game/render-bridge-module.cpp 18.337s.
- Same class as prior occurrences in issue-7d3dcfd7433b and issue-9a4503f6ed68: the flat 60s WAIT_ISSUE_SECONDS (dev-loop.py:115) is roughly equal to a normal 3-TU warm rebuild under host pressure, so an otherwise-healthy successful build trips it.

WAKE DISPATCH
- One wake queued exactly once but dispatched late: wake-4ffe5f6dbd3e created 00:57:46.510Z, claimed 01:10:30.734Z, launched 01:10:31.002Z via opencode fallback (attempts 2, child pid 21068) -> ~764s (~12m44s) queue-to-launch, above the <=5 min target. Known delayed-dispatch pattern, separate from the wait record itself.

CROSS-LINKS / NEXT STEP
- Occurrence appended to canonical tracker issue-7d3dcfd7433b (stale identity + flat budget). No new duplicate fix issue created. No runtime/behavior proof applies to this observability record; build evidence only.
