# issue-eba1d7c8a2b3: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-real-over-budget-build-successful-stale-identity-missing-wait-event)

### 2026-12-02T15:13:42.064Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake-4fcde0262dfb). Read-only: no source edit, no build/test/process started by this agent, no fix/close/proof claimed.

ACCEPTANCE CHECK (observability record, not a behavior claim)
- wait_id game-dll-build:2026-12-02T14:15:07.964Z; kind game-dll-build; stage game_build; elapsed 60.94s vs budget 60.0s (+0.94s); started_utc 2026-12-02T14:15:07.964Z.
- request_ids [build-request-c22719e79372]; source_generation 67.
- Exactly one issue for this wait_id: the build-friction issue list shows only issue-eba1d7c8a2b3 carries this wait_id. No duplicate issue.
- Reviewer wake queued exactly once: .dev/agent-wake/events.jsonl has one wake.queued (wake-4fcde0262dfb, issue-eba1d7c8a2b3) at 2026-12-02T14:16:09.924Z; the issue opened once at 2026-12-02T14:16:09.004Z. One queue entry, one issue.
- Field completeness: wait_id, stage, elapsed present. reason is present but corrupted (mid-JSON tail, head lost). build_id=2026-12-02T11:50:21.385428Z is the PREVIOUS EXE artifact (state.json latest_successful_build_id), not the in-flight DLL attempt; generation=971 is the last COMPLETED generation while the attempt was 972; no run_id. The identity portion of acceptance is NOT met.
- Proof expectation "Dev-loop wait event plus the issue record and reviewer wake record": issue record and reviewer wake record exist, but the dev-loop wait event is MISSING. The running daemon (pid 24184, started 2026-12-02T11:07:56Z) has "events_path": null in .dev/state.json, so record_runtime_event() returns at devscripts/dev-loop.py:2351-2352 without writing. No dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake record exists for this wait_id in any logs/*/dev-loop/events.jsonl.

WHAT THE WAIT WAS (real progressing incremental build; it succeeded)
- .dev/build-timings/game-dll-20261202T141507994604Z-5d0011.json: started 2026-12-02T14:15:07.996Z, completed 2026-12-02T14:17:36.199Z, success=true, total 148.203s, generation 972, revision 0600d318f3689ab074a0d930d285331430ee5e2e40e4ce42b3cceb166b657250, changed_paths [src/perf/perf-frame.cpp, src/perf/perf-overlay.cpp, src/perf/perf.cpp, src/perf/perf-accounting.h]; compiled 4, skipped 656; note cc5e99bb5820 (horde-perf-2, expected_seconds 240, header_fanout 2).
- Phases: object_scan 19.618s, compile 87.549s (slowest src/perf/perf-frame.cpp 53.495s, src/perf/perf.cpp 17.03s, src/perf/perf-overlay.cpp 8.835s), link 9.314s, publish 1.23s; queue_wait_max 62.393s, mean 28.983s; worker_total 124.396s.
- Resource: mean host CPU 91.787%, peak 100%, minimum available memory 1105.9 MB (144 samples, status captured).
- At the 60s crossing (~14:16:08.9) src/perf/perf-frame.cpp was still compiling; it completed ~14:16:57.887Z (slowest_dev_loop_output_handlers). Progressing, not stalled.
- Postmortem budget: expected_seconds 240.0, class "under", overrun -91.797s. The flat 60s wait alarm is ~4x stricter than the build author's own estimate.

FIRST DIVERGENCE
No stalled stage. The flat 60s wall budget crossed during a routine single-TU compile (src/perf/perf-frame.cpp 53.5s) inside a successful 148.2s incremental build. True positive but low-value per occurrence.

DEFECTS (each already has an umbrella; occurrences appended)
1. Stale/wrong identity: devscripts/dev-loop.py:3919-3920 sets build_id=self.latest_build (prior EXE artifact) and generation=self.game_build_generation (only set on completion at :3277) for the game-dll branch. Umbrella issue-7d3dcfd7433b.
2. Reason is a raw truncated JSON tail: _record_game_build_output stores the last 240 chars of every worker line in game_build_detail, then check_wait_budget copies it verbatim at :3915. Umbrella issue-6e08d89b55e3.
3. Missing dev-loop wait event while events_path is null: devscripts/dev-loop.py:2351-2352. This makes proof_expectation unmet for every auto wait issue created by a daemon started without a run dir. Umbrella issue-9a4503f6ed68.
4. Flat 60s budget ignores the build-note expected_seconds (240s here): umbrella issue-9a4503f6ed68.
5. Wait-issue flood: 3 open game-dll-build wait issues were created today (issue-eba1d7c8a2b3 at 14:16, issue-5cf4bb471896 at 14:59, plus older ones), consistent with the issue's own risk "a noisy wait policy could create duplicate friction issues."

CONFIDENCE
- High: exactly-once issue and wake, the real successful 148.203s build, phases/paths/generation, stale build_id + stale generation, and truncated reason (direct timing JSON, state.json, and logs).
- Medium: that host saturation (mean CPU 91.8%, peak 100%, min free 1.10GB) versus the single slow TU explains the exact overrun; correlation only, no matched pre-build resource baseline.
- No runtime/behavior proof applies to this observability record; none claimed.

NEXT DISCRIMINATING CHECKS
1. Populate evidence.build_id from the in-flight game DLL attempt (active game-build id) and generation from the building generation, then confirm one over-budget wait names the attempt that overran.
2. Store a synthesized stage reason from the parsed [GAME_STAGE] payload (or a human label) instead of the raw -240 chars.
3. Make the wait budget build-note/mode aware (e.g., expected_seconds) or start it at first compile progress; a 148s build with a 240s declared estimate should not wake a reviewer.
4. Set/fallback events_path so dev-loop.wait.over_budget is recorded, then re-check proof_expectation on the next wait.
5. Dedupe by kind+stage+cause+window (umbrella proposal) to bound the per-occurrence issue flood.
