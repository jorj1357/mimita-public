# issue-117433e04240: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-healthy-build-wait-observability-defect)

### 2026-11-29T01:07:01.188Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review by build-wait-reviewer (wake-123bac323ada, session build-wait-reviewer) at 2026-11-29T01:0xZ. READ-ONLY: no source edit, no compiler/build/test invoked by this agent, no fix or closure claimed. Only this issue record and reviewer wake were inspected.

EVIDENCE SOURCES
- Dev-loop journal: logs/2026-11-28/20261128_235837/dev-loop/events.jsonl lines 602-603 (this run_id 20261128_235837 is the loop that emitted the wait/wake).
- Build timings: .dev/build-timings/game-dll-20261129T003256085104Z-2bfc62.json and .jsonl
- Build note: note_id 937568770c52 (agent rocket-rl-boost-smooth-proof)
- Issue payload: issue-117433e04240 evidence/reproduction fields.

ACCEPTANCE CHECK (observability-friction record, not a behavior claim)
- Present: wait_id game-dll-build:2026-11-29T00:32:56.029Z, stage game_build, elapsed 60.187s, budget 60.0s, source_generation 18, request_ids [2026-11-29T00:32:55.762Z-cefa6e8c:mode3:game].
- Exactly-once wake CONFIRMED: events.jsonl:602 dev-loop.wait.reviewer-wake (wait_id matches, issue issue-117433e04240, queued=true, adapter=codex) and :603 dev-loop.wait.over_budget (created=true). One issue + one wake for this occurrence.
- DEFECT in the record (evidence high): build_id is stale, generation is null, reason is malformed. See below.

WAIT WAS NOT A STALL - THIS IS A HEALTHY BUILD
- Attempt game-dll-20261129T003256085104Z-2bfc62, generation 855, revision 016b9f8aa37074e162f707308f18f4d683f72b913d77f8d18f70a95edcfab08b.
- Result: success=true. total 275.0s; compile 258.989s; link 4.277s; publish 0.472s; object_scan 5.402s; compiled 146, skipped 506, jobs 7. completed_utc 2026-11-29T00:37:31.085Z.
- The wait fired at 60.187s while src/physics/physics-mini.cpp completed normally (events.jsonl:600, elapsed_ms 59302.721). The loop kept streaming game-build.file events through the wait. No worker error, no failed_phase, exit_code 0. The build then published generation 855.
- At the 60s mark compile had barely started to produce completions (first TUs land ~50-60s). A cold/resumed-cold DLL compile on this tree is ~4-5 min, so a fixed 60s wait budget is below the normal duration of a legitimate full build.

FIRST DIVERGENCE / RECORD-QUALITY DEFECTS (not a code fix claimed)
1. reason is a truncated raw worker JSON tail, not a stage detail. dev-loop.py:3129-3161 sets `detail = line.rstrip()[-240:]`, so game_build_detail is the last 240 chars of the raw `[GAME_FILE] {...}` line. In this occurrence the issue's reason literally begins mid-number `02.721,"build_attempt_id":"game-dll-20261129T003256085104Z-2bfc62",... "progress_write_ms":12.841,"record_overhead_ms":14.883}` - byte-for-byte the tail of events.jsonl:600 (physics-mini.cpp). A reader cannot tell which stage/file it is.
2. build_id is stale. The wait payload's build_id is 2026-11-28T20:17:44.094847Z (the last published build, dev-loop.py:3916 `self.latest_build`), not the active attempt game-dll-20261129T003256085104Z-2bfc62.
3. generation is null. dev-loop.py:3917 uses self.game_build_generation, which is only set at result time (dev-loop.py:3277); during building it is None. The real generation (855) and attempt id survive only inside the truncated reason.
Net: the acceptance requirement "carries ... build/run IDs" is only partially met; the authoritative attempt id/gen are not fields, and no run_id is present.

RECURRENCE (systemic) - DO NOT CREATE MORE DUPLICATES
- Agent-coord issue list shows 283 issues with the exact title "Wait over budget: game-dll-build at game_build" still open (261 in_review, 21 new, 1 assigned) - i.e. this class is generated per occurrence with no dedup/close path. This issue is one occurrence of that class, not a unique defect.
- Related canonical homes: issue-136d4553ff92 (Account for every DLL build stage / end-to-end speed, umbrella) and issue-d220df93f7cb (owner build-coordinator, "attach evidence to the DLL build observability umbrella"). Future recurrences should be appended to the umbrella, not opened as new issues.
- Policy context: user context ctx-9a389023276d (2026-11-29T00:48:26Z) directs agents to move waits to the background and keep doing review/evidence work rather than block. This reviewer did not block the build; the build was allowed to finish.

RECOMMENDATIONS (for owner build-coordinator / umbrella; not implemented here)
1. Dedup + close path: coalesce over-budget `game-dll-build` waits into one rolling issue (or attach an occurrence counter to the umbrella) instead of one issue per occurrence; auto-move to in_review is not a close.
2. Budget: make the DLL-build wait budget account for real cold-build duration (e.g. scale to the note's expected_seconds, or don't warn while compile is actively completing TUs) so a healthy 4-5 min cold build does not raise a "wait over budget" every time.
3. Fix the record fields: set wait.build_id to the active build_attempt_id and wait.generation to the active generation (available from the build worker), and make wait.reason a semantic stage string (e.g. "compile 146/651, 60s") rather than `line[-240:]` of raw JSON.
4. Optional: include run_id in the wait payload so the issue links straight to the run journal.

CONFIDENCE
- High: real (non-stall) successful gen-855 build; exactly-once issue+wake; stale build_id / null generation / truncated-JSON reason (exact byte match to events.jsonl:600); the 60s budget being below normal cold compile; 283 open duplicates of this title.
- Medium: the exact best policy fix (budget scaling vs. progress-based suppression) - needs owner decision.
- No runtime/behavior proof applies to this observability record; the live vehicle_freeplay pair (server pid 31160) was left untouched.
