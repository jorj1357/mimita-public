# issue-4c1b5e3f6289: Wait over budget: exe-build at compiling

## Human report (verbatim, immutable)

> exe-build wait at compiling exceeded the wait budget


## Review (budget-mismatch-confirmed; acceptance-met; identity-stale)

### 2026-11-29T22:07:28.846Z — build-wait-reviewer

Reviewer: build-wait-reviewer

**Bounded review of over-budget wait `exe-build:9:2026-11-29T21:50:37.597Z` (build-wait-reviewer, wake-fb12dac866fd, read-only).**
No source edited, no build/run started, no fix claimed, no proof recorded.

**Acceptance check (observed)**
- Issue carries wait_id, kind=exe-build, stage=compiling, reason (`compiling 6/45 [CXX] src\utils\json-file-watch.cpp`), elapsed 60.782s, budget 60.0s, source_generation/generation 9, request `2026-11-29T21:50:36.821Z-d48f8c86:mode3:cold`, started_utc, and evidence. Ready=true (8/8 fields).
- Reviewer wake happened exactly once for this occurrence: `.dev/agent-wake/events.jsonl` shows one `wake.queued` (wake-fb12dac866fd, 21:51:41Z). The later `wake.retry`/second `wake.launched` are adapter fallback (codex -> opencode), not a second wake or duplicate issue.

**Observed wait facts (direct)**
- The waited-on work was the EXE/cold build attempt `exe-build-20261129T165037-41512d4c` (`.dev/state.json` last_build_timing/resource_sampling): resource sampling started 21:50:37.657Z, completed 21:54:01.746Z, duration 204.089s; build_script_seconds 199.057; total_worker_seconds 204.104; result success. Artifact `.dev/builds/2026-11-29T21-54-01.275042Z/mimita.exe` carries request `2026-11-29T21:50:36.821Z-d48f8c86:mode3:cold`.
- The build was progressing, not stalled: at 60.782s it was compiling unit 6 of 45; it later completed (`Compiled: 16`, `Skipped: 71`, `Time : 196.48 sec`) and published. `source_changed_during_build=true` (source_generation 9 -> 12; worktree sha changed from 64d53b22... to 56cb2319...), i.e. peer edits landed during the build.
- Policy source: `devscripts/dev-loop.py:114-115` sets one flat `WAIT_ISSUE_SECONDS=60` and `check_wait_budget` applies it unchanged to `exe-build`, `exe-build-queue`, and `game-dll-build` (`dev-loop.py:3860-3922`).

**Inference**
- A cold EXE build on this host is a ~200s operation (16 compiled / 71 skipped), so a flat 60s budget guarantees exactly one high-priority issue + reviewer wake per EXE build. This crossing is expected build work, not friction.
- Identity defect on the EXE arm too: evidence.build_id=`2026-11-29T20:18:47.249742Z` is the previous published artifact, while the in-flight attempt was `exe-build-20261129T165037-41512d4c` publishing `2026-11-29T21-54-01.275042Z`. The wait record does carry source_generation but no in-flight attempt id.

**Unknowns**
- Whether the `45` in `compiling 6/45` is the planned compile set vs the final `Compiled: 16` count; not resolved from this record.
- Whether some of the 196s build is avoidable (header fanout, cache invalidation) is not determined here; this review only establishes the budget mismatch.

**Smallest next checks (owner, not claimed)**
1. Make the wait budget kind-aware: for `exe-build`, use a threshold above observed cold-build cost (or gate on non-progressing state) instead of 60s; keep 60s for incremental game-DLL work where it is actionable.
2. Record the in-flight EXE attempt id/artifact id in the wait evidence rather than `self.latest_build`.
3. Consolidate this class under umbrella issue-7d3dcfd7433b instead of one high-priority issue per EXE build.

Verdict: budget-mismatch-confirmed; acceptance-met; identity-stale.
