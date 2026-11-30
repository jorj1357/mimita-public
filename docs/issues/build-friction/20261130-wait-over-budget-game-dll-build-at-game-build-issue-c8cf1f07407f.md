# issue-c8cf1f07407f: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (correctly-filed; real-build wait; evidence build_id/reason/stage inaccurate)

### 2026-11-30T05:54:26.839Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review by build-wait-reviewer (wake-0a0810b21031) at 2026-11-30T05:5xZ. Read-only: no source edit, no build/test started by this agent, no fix or closure claimed.

ACCEPTANCE CHECK (observability/friction record, not a behavior claim)
- Issue carries wait_id game-dll-build:2026-11-30T05:39:50.792Z, stage game_build, reason, elapsed 60.809s, request_ids [build-request-f0ced823ec66], started_utc 2026-11-30T05:39:50.792Z. Readiness ready=true score 8 possible=8 missing=[].
- Exactly one issue exists for this wait_id (queried build-friction issues; 1 match = issue-c8cf1f07407f). Exactly one reviewer wake exists: .dev/agent-wake/requests/wake-0a0810b21031.json (agent build-wait-reviewer, status launched, created 2026-11-30T05:40:52.277Z); events.jsonl has 1 occurrence. So the "one issue and one reviewer wake per occurrence" half of acceptance is satisfied.
- The "carries build/run IDs and evidence" half is only weakly satisfied: see EVIDENCE-QUALITY DEFECT below (build_id points at a prior EXE build; the real DLL attempt id is truncated inside `reason`; `generation` is null).

ROOT CAUSE OF THE WAIT (this occurrence is a REAL build, not a no-op or a stalled stage)
- Attempt game-dll-20261130T053950813925Z-d42eda, generation 927, revision 70bdd3538a83c71e98ed941129cfc214cbb49bacb707e829dc5cef16a0b6e115, no_op=false, exit_code 0, total 329.9s; changed src/network/server-npcs.cpp, src/mapeditor/map-editor.cpp, src/physics/physical-entity.cpp (+ new header src/network/server-perf-flags.h). Source: .dev/build-timings/game-dll-20261130T053950813925Z-d42eda.jsonl.
- Stage timeline (elapsed from build.started 05:39:50): snapshots+codegen 0->7.6s; worker_input_validation/coherence/admission/toolchain/identity 8.4->10.2s; object_cache_scan 10.2->20.7s (10.4s); compile phase 20.8s->216.4s; link 216.4s->269.2s (52.8s); coherence_validation 269.2s->312.8s (43.6s); publish 312.8s->329.9s (17.1s).
- The 60.809s budget fired at 2026-11-30T05:40:51.6Z, i.e. ~40s INTO the compile phase, while map-editor (123.8s) and server-npcs (107.5s) were still compiling and physical-entity (215.9s) had just started at 107.4s. Compile is correctly the dominant cost: three heavy TUs; physical-entity.cpp 215.9s, map-editor.cpp 123.8s, server-npcs.cpp 107.5s (parallel, jobs=2). No stuck or unaccounted interval surfaced at the time of the wake.
- Conclusion: the wait trigger is behaving as designed. A real 329.9s multi-TU build legitimately crosses the fixed 60s budget during compile. The friction is build speed / evidence quality, not a defect in the wait detector itself.

EVIDENCE-QUALITY DEFECT (first divergence from the issue's own acceptance)
1. `build_id` in the issue evidence is 2026-11-29T23:30:59.272025Z, which is the PREVIOUS EXE/artifact build (state.json latest_build_id/latest_artifact_id), not this DLL attempt. The actual attempt id game-dll-20261130T053950813925Z-d42eda and generation 927 appear only inside the free-text `reason`, and the structured `generation` field is null. Cause: check_wait_budget() sets "build_id": self.latest_build for the game-dll branch.
2. `reason` is the last 240 chars of the most recent [GAME_STAGE] line (game_build_detail = line.rstrip()[-240:]), so it is a truncated JSON fragment ending in `...progress_write_ms":23.965,"record_overhead_ms":25.263}`. Because no stage lines are emitted during the compile phase, at fire time (60.8s) that text still described the codegen completion at ~7.6s, i.e. ~53s stale and ~40s removed from the activity that actually exceeded the budget.
3. `stage` is hardcoded "game_build" for the whole attempt and does not distinguish compile/link/publish; the over-budget activity was compile.
These are directly observed (code: devscripts/dev-loop.py:3129-3164 _record_game_build_output and :3907-3923 check_wait_budget) and high confidence. They do not invalidate the wait, but they make the durable record misattribute the cause.

RECURRENCE
- Same over-budget game-dll-build class as umbrella issue-136d4553ff92 and sibling waits issue-0e50c0a1a408, issue-e6f6fd819ff3, issue-a15bb4ed1d42. Treated as one occurrence of the existing class; no duplicate issue created. This review adds the concrete real-build (non-no-op) case to the umbrella.

RECOMMENDATIONS (for owner build-coordinator / umbrella issue-136d4553ff92; no fix claimed here)
1. In check_wait_budget() game-dll branch, populate first-class build_attempt_id (game-dll-<start>-<short>), revision, and the eventual generation from the parsed [GAME_NOTE]/[GAME_STAGE] payload instead of self.latest_build; keep generation null only until it is actually known.
2. Replace the raw 240-char JSON tail with a structured last-stage summary (name, state, elapsed) and emit a compile-phase heartbeat/progress row so `reason` is current and human-readable when the budget fires.
3. Reconsider whether a legitimately progressing multi-TU compile (196s wall, 3 TUs at jobs=2) should raise a "stall" budget at 60s at all, versus a progress/percentage signal; this also aligns with the reported missing completion-percentage UX in the umbrella's user context.

CONFIDENCE
- High: latency timeline, generation 927 success, once-only issue and wake for this wait_id, and the build_id/reason/stage mismatches (direct code + artifact observation).
- Medium: how much the per-stage reason fix changes reviewer triage until implemented (not measured).
- No runtime/behavior proof applies to this observability record; no build/test was requested by this agent.

Evidence paths: .dev/build-timings/game-dll-20261130T053950813925Z-d42eda.jsonl; .dev/build-timings/game-dll-20261130T053950813925Z-d42eda.json; .dev/agent-wake/requests/wake-0a0810b21031.json; .dev/agent-wake/events.jsonl; build/game/current.json (generation 927); build/game/ready.json.
