# issue-43cb1d1d33e4: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-real-over-budget-build-successful-stale-identity)

### 2026-12-02T12:26:59.309Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake-0dfd8df8d816). Read-only: no source edit, no build/test/process started by this agent, no fix/close/proof claimed.

ACCEPTANCE CHECK (observability record, not a behavior claim)
- wait_id game-dll-build:2026-12-02T11:16:05.817Z; kind game-dll-build; stage game_build; elapsed 60.983s vs budget 60.0s (+0.983s); started_utc 2026-12-02T11:16:05.817Z.
- request_ids [build-request-e66422debaaf]; source_generation 6.
- Exactly one issue for this wait_id: the build-friction issue list shows only issue-43cb1d1d33e4 carries this wait_id. No duplicate issue.
- Reviewer wake queued exactly once: .dev/agent-wake/events.jsonl has one wake.queued (wake-0dfd8df8d816, issue-43cb1d1d33e4) at 2026-12-02T11:17:07.475Z. It was claimed/launched via codex at 11:17:08, then recovered as "stale launched request" and relaunched via opencode at 12:17:19 (this activation). One queue entry, two launches; the relaunch is a wake-liveness retry, not a duplicate queue.
- Field completeness: wait_id, stage, reason, elapsed present; reason is readable ("[GAME BUILD] revision=f684ffb3..., sources=659, jobs=4, priority=below_normal ..."). BUT the acceptance requires build/run IDs for this wait occurrence: evidence.build_id=2026-12-02T07:17:39.859026Z is the PREVIOUS EXE artifact (logs/2026-12-02/20261202_110804/server-01/events.jsonl run.started at 11:08:04 uses it), and evidence.generation=null. The waited DLL attempt was game-dll-20261202T111605834393Z-d29cd3, generation 960. No run_id. So the identity portion of acceptance is NOT met.

WHAT THE WAIT WAS (real progressing incremental build; it succeeded)
- .dev/build-timings/game-dll-20261202T111605834393Z-d29cd3.json: started 11:16:05.834Z, completed 11:17:43.440Z, success=true, total 97.606s, generation 960, revision f684ffb3..., changed_paths [src/npc/npc.cpp]; compiled 2, skipped 658; note b9126549148c (server-60hz-grid, expected_seconds 300).
- Phases: changed_source_preflight 57.406s, compile 15.919s (slowest TU src/npc/npc.cpp 57.055s, identity provider 15.645s), link 12.618s, publish 0.698s; worker compile_seconds 73.301s.
- Resource: mean host CPU 89.78%, peak 100%, minimum available memory 1841.8 MB; worker capacity dropped 7 -> 1 at 11:16:19 (memory_aware_jobs) and held at 1.
- At the 60s crossing (~11:17:05) src/npc/npc.cpp was still compiling (completion 11:17:12.356Z). Progressing, not stalled.

FIRST DIVERGENCE
No stalled stage. The flat 60s wall budget crossed during a routine single-TU (src/npc/npc.cpp 57s) compile inside a successful 97.6s incremental build. True positive but low-value per occurrence.

IDENTITY DEFECT (canonical umbrella issue-7d3dcfd7433b)
- check_wait_budget() game-dll branch sets build_id=self.latest_build and generation=self.game_build_generation (devscripts/dev-loop.py:3919-3920). self.latest_build is the prior published artifact and self.game_build_generation is only set after completion (dev-loop.py:3277), so both are stale/null while waiting. The true attempt id survives only in .dev/build-timings/...d29cd3.json.

RECURRENCE / CROSS-LINKS
- Identity: umbrella issue-7d3dcfd7433b (occurrence appended).
- Flat 60s budget / low-value per-occurrence flood: umbrella issue-9a4503f6ed68 (occurrence appended). This review is one of 332 open-ish game-dll-build wait issues in the brain (all still new/in_review), which matches this issue's risk "a noisy wait policy could create duplicate friction issues".
- Reason truncation issue-6e08d89b55e3 is NOT present here (readable [GAME BUILD] reason); recorded as a positive divergence.

CONFIDENCE
- High: exactly-once issue/wake, readable reason, build phases/paths/generation, and stale build_id + null generation (direct timing JSON and state/log evidence).
- Medium: that host saturation (mean CPU 89.8%, peak 100%, min free 1.84GB) versus the single slow TU explains the exact overrun; correlation only, no matched pre-build baseline.
- No runtime/behavior proof applies to this observability record; none claimed.

NEXT DISCRIMINATING CHECK
1. Populate evidence.build_id from the in-flight game DLL attempt (game_build_started_utc / active_game_build_request_ids) and generation from game_build_source_generation, then confirm one over-budget wait names the attempt that overran.
2. Make the wait budget build-mode aware (incremental vs cold) or start the clock at first compile progress; a 97.6s incremental gen-960 build is routine under this host load and should not wake a reviewer.
