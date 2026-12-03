# issue-9e1ea8eac698: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (pass)

### 2026-12-03T03:57:38.633Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewed against the dev-loop journal for the exact attempt. Verdict: validated occurrence; the wait fired on a healthy large build (not a wedged/no-op build), but the issue's evidence identity is stale.

Observed (journal C:\mimita-v9\logs\2026-12-03\20261203_024203_01\dev-loop\events.jsonl, run 20261203_024203_01):
- Wait fired once for this occurrence: dev-loop.wait.over_budget wait_id game-dll-build:2026-12-03T03:43:13.510Z, elapsed 60.974s vs budget 60.0s (journal line 148).
- Reviewer wake fired exactly once for this wait: dev-loop.wait.reviewer-wake -> issue-9e1ea8eac698, adapter codex, queued=true (line 147). Acceptance "reviewer wake queued exactly once for this wait occurrence" is met.
- In-flight attempt: game-dll-20261203T034313557380Z-926bbe, request build-request-9a80ea6a6da4 (agent horde-perf-3).
- It completed successfully: dev-loop.game-build.result status=ok, no_op=false, generation=979, revision=114a845c59ab19398a94052021818c2d646c6c754cd3bc7342fdd6d2efc85a04, compiled=95, skipped=565, compile_seconds=392.2, total_seconds=405.994 (line 231); game-generation.ready success=true, duration 406.456s (line 232).
- This is a large header-fanout build: src/npc/npc-behavior.h fanout 91 (current.json changed_header_fanout) plus 3 changed sources. The build note declared expected_seconds=180; postmortem class=over-2x, peak host CPU 98.85%, min free memory 197.3 MB, max per-TU queue wait 382.05s.

Inference (not direct observation):
- The flat 60s WAIT_ISSUE_SECONDS (dev-loop.py:114) applied in check_wait_budget (dev-loop.py:3907-3923) is far below this build's declared 180s expected time and below any realistic header-fanout rebuild, so it necessarily fires while a healthy build is still compiling. It is "correct" under the current one-minute spec but noisy by design; the issue's own risk field predicts this. It was not a stuck worker: translation units completed continuously throughout the wait.
- No source edit or build was performed in this review.

Identity defect (observed; same class as umbrella issue-7d3dcfd7433b):
- This issue's evidence carries generation=null and build_id=2026-12-02T11:50:21.385428Z (the previous EXE/artifact build), not the in-flight DLL attempt. The real attempt/generation appear only inside the truncated reason tail, which is itself unreadable mid-JSON (tech-debt issue-6e08d89b55e3). Cause per source: check_wait_budget sets build_id=self.latest_build and generation=self.game_build_generation (None until completion) for the game-dll branch.

Follow-ups stay with the existing umbrella/tech-debt issues (issue-7d3dcfd7433b for stale wait identity + flat-budget noise; issue-6e08d89b55e3 for the reason field); I did not create a duplicate issue.
