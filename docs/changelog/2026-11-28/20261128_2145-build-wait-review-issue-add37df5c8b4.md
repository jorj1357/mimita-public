# Issue-add37df5c8b4 Build-Wait Review

# Task

- Task ID: review build/test wait issue-add37df5c8b4 (wake-39bc368f3e0d)
- Owner: build-wait-reviewer
- Focus: game-dll-build wait at game_build, elapsed 60.365s, wait_id game-dll-build:2026-11-28T21:25:01.984Z
- Summary: Reviewed the issue, run 20261128_210930 dev-loop journal, pinned attempt timing/resource summary, and the reviewer-wake events. Appended review id 590 (verdict `confirmed-real-build-wait-not-stalled`) to issue-add37df5c8b4; set related_build to the in-flight attempt; appended occurrences to the three owner issues (reason tail, stale identity, wake attribution) and one bounded resource observation to issue-2a5c5da53565. No source, build, runtime, or fix was performed.
- Status: REVIEW_RECORDED_OPEN
- Date, time, timezone: 2026-11-28T21:44:00Z

# Pre-existing changes

- The shared checkout already contained other agents' uncommitted source and docs edits (multiple active leases). This session edited no source and reverted nothing.
- Files created by this session: this changelog. The append-only review, occurrences, and resource observation were written through `agent-coord.py`.

# Requested behavior

Review the over-budget game-DLL wait, inspect the issue and dev-loop journal, complete any missing issue fields, and append the review and evidence. If the wait recurs, add the occurrence instead of creating a duplicate issue. Report a code fix with evidence and claim it separately rather than editing another agent's files.

# Findings

- Wait: issue-add37df5c8b4, wait_id `game-dll-build:2026-11-28T21:25:01.984Z`, stage `game_build`, elapsed 60.365s vs budget 60.0s, source_generation 11, request `build-request-0b75c3a2869b`. Run 20261128_210930 events.jsonl line 241 `dev-loop.wait.reviewer-wake` at 21:26:03.551Z and line 242 `dev-loop.wait.over_budget` at 21:26:03.552Z created=true. Both required journal events are present.
- In-flight attempt `game-dll-20261128T212502053121Z-695183` was target generation 834 (revision 52e6e55f...). It SUCCEEDED: compile 105.79s, link 2.685s, worker_total 111.418s, generation-ready duration 115.696s, published 21:26:57.976Z. At the 60s crossing it was actively compiling, so this is a genuine "still busy over 60s", not a stall/wedge. issue.related_build was set to this attempt.
- Workload: changed source `src/physics/physical-entity.cpp` plus changed header `src/utils/thread-name.h` forced 7 TUs to recompile ("dependency newer than object: ...\src\utils\thread-name.h") and physical-entity.cpp had a missing depfile; jobs=1; per-TU queue wait max 95.591s (mean 44.318s); slowest TU src/audio/audio.cpp 20.202s.
- Resource pressure (direct observation, 114 samples @1.0s): host logical CPUs 12; mean host CPU 71.675%, peak 100.0%, minimum available memory ~1246.4 MiB; mid-build memory_used 84-87%, pagefile_used ~31.3 GB. Concurrent non-build load: firefox 44.9% of one logical CPU, obs64 38.4%, msedgewebview2 27.0%. No matched pre-build baseline; contention as singular cause is not proven.
- First defect (evidence accuracy - reason): wait evidence `reason` is the last 240 chars of the `src/audio/music-manager.cpp` translation-unit row (mid-JSON tail), not a stage summary. Source `dev-loop.py _record_game_build_output detail=line.rstrip()[-240:]` (~:3160), read at `check_wait_budget reason=self.game_build_detail` (~:3912). Occurrence appended to issue-6e08d89b55e3.
- Second defect (evidence accuracy - identity): wait evidence `build_id`=2026-11-28T20:17:44.094847Z (last published build) and `generation`=833, both lagging the in-flight attempt generation 834; build_attempt_id was only inside the free-text reason. Source `check_wait_budget` still uses `self.latest_build` (~:3916) and `self.game_build_generation` (~:3917, assigned only on completion). Occurrence appended to issue-9a4503f6ed68; `related_build` corrected on the issue.
- Third defect (wake attribution): the `dev-loop.wait.reviewer-wake` row for this wait embeds wake-8269b9dce7da (issue-review-sweeper / issue-1b08300935ae), not the wait's own wake-39bc368f3e0d, because `build_friction.wake_reviewer` returns the tail of `agent-wake.py run --once` which drained another pending request (build_friction.py:244-246). The queue invariant held (exactly one wake for this issue). Occurrence appended to issue-84c584957e65. Dispatch was also late (codex model_not_found -> opencode, ~12m20s to final launch).
- Policy: fixed `WAIT_ISSUE_SECONDS=60` is below normal header-change game-DLL latency; the wait fired on total stage age, not on lack of progress. Already tracked on issue-9a4503f6ed68 / issue-84c584957e65.

# Specification alignment

- Followed AGENTS.md gates 0b/0c/0d/4: read coordination state, appended evidence to existing umbrella issues instead of creating duplicates, kept build evidence separate from runtime proof, and made no source or build change.
- No file leased by another agent was edited; `devscripts/dev-loop.py` budget policy is shared, human-approved authority.

# Exact implementation changes

- None. Append-only issue review, three occurrences, and one resource observation.

# Validation

- Build status: no build requested; no compiler, worker, dev-loop, or second loop invoked.
- Evidence read: issue observe/readiness/show, run 20261128_210930 `events.jsonl` (wait.reviewer-wake L241, wait.over_budget L242, game-build.stage/file/result, game-generation.ready L259), `.dev/build-timings/game-dll-20261128T212502053121Z-695183.json` + `.jsonl` + `.resource.json` + `.resource.jsonl`, `.dev/agent-wake/events.jsonl` and `requests/wake-39bc368f3e0d.json`.
- Review artifact: review id 590 on issue-add37df5c8b4 (state `in_review`).
- Cross-links: issue-6e08d89b55e3, issue-9a4503f6ed68, issue-84c584957e65, issue-2a5c5da53565.

# Measured evidence

- Wait: elapsed 60.365s, budget 60.0s, timed from 2026-11-28T21:25:01.984Z.
- Attempt: generation 834, success=true, compile 105.79s, link 2.685s, worker_total 111.418s, generation-ready 115.696s.
- Resources: mean host CPU 71.675%, peak 100.0%, min free memory ~1246.4 MiB, 114 samples @1s.
- Wake: wake-39bc368f3e0d queued once 21:26:02.693Z; codex model_not_found; opencode launched 21:38:22.986Z (~740.293s queue-to-launch).

# Limits

- The reason-tail, stale-identity, wake-attribution, and flat-budget issues are reported to their owners, not fixed. `devscripts/dev-loop.py` is a shared build path and the budget/spec change needs owner/human approval.
- No runtime or behavior proof is claimed. The build published successfully; the review relies on the dev-loop build journal, timing, and resource sidecar.
