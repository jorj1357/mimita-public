# Independent bounded review of issue-cc0a03f471ad

- Task ID: wake-e4835f3412c6
- Agent: issue-review-sweeper
- Focus: one read-only review of the "Wait over budget: game-dll-build at game_build" issue, its acceptance, current dev-loop wait code, the 2026-11-29 dev-loop journal, and the per-attempt build-timing summaries bracketing the 60s budget
- Summary: Appended one independent review (review id 610, verdict `confirmed-recurring-threshold-noise-attribution-still-stale`) to `issue-cc0a03f471ad`, and one process proposal to the systemic build owner `issue-136d4553ff92`. No source edit, build request, test run, close, proof exemption, owner change, or fix claim.
- Status: complete (review only)
- Date, time, timezone: 2026-11-29T01:30Z, ISO 8601

# Pre-existing changes

- The shared checkout contains extensive pre-existing modifications from other agents. This session edited no source, reverted nothing, and touched only the issue records through `agent-coord`, coordination state, and this changelog. No compiler, `build.py`, module worker, second dev-loop, or game runtime was invoked.

# Requested behavior

Run one bounded independent review of `issue-cc0a03f471ad`: inspect issue brief/readiness, proof status, linked artifacts, and the latest relevant journals; append one evidence-grounded review with observed facts, inference/uncertainty, contrary evidence, and a next discriminating check; then a short development-process review with one specific proposal to the best existing improvement issue (or none if unsupported). Do not edit source, build, close, or claim a fix.

# Specification alignment

- AGENTS.md gates 0b/0c, 2, 3, 4: coordination begin/sync/observe; observations separated from inference; no compiler/build/second dev-loop in a review wake; a build is not behavior proof.
- `docs/specs/dev-loop/change-to-evidence-latency.md`: exact build IDs and appended later observations; a wait over the measured budget or an avoidable wait creates a `build-friction` issue.

# Exact implementation changes

None. No source, specification, or configuration change.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/issues/build-friction/20261121-wait-over-budget-game-dll-build-at-game-build-issue-cc0a03f471ad.md` | review id 72 | + review id 610 | required independent review record | remove only the appended review text |
| `docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md` | prior suggestions | + one process proposal | required process-review proposal | remove only the appended suggestion text |
| `.dev/agent-coord/brain.db` | no review id 610 | review id 610 + suggestion | coordination record | restore from backup if withdrawn |
| `docs/changelog/2026-11-29/20261129_0130-issue-cc0a03f471ad-independent-review.md` | absent | new changelog | one changelog per repository-touching session | delete file |

# Contract / ABI changes

None.

# State / schema changes

- `issue_review` added review id 610 to `issue-cc0a03f471ad` (verdict `confirmed-recurring-threshold-noise-attribution-still-stale`; state stays `in_review`, owner unchanged).
- `issue_suggest` appended one process proposal to `issue-136d4553ff92`. No proof, task, owner, or issue-state mutation.

# Diagnostics

- Readiness: `ready=true`, score 8/8, missing=[], state `in_review`, 0 tasks. Acceptance for the recorded occurrence remains met (one issue + one reviewer wake with complete fields).
- Current code still uses a flat wall budget: `devscripts/dev-loop.py:114-115` `WAIT_ISSUE_SECONDS` defaults to 60; the `game-dll-build` branch at `devscripts/dev-loop.py:3904-3920` fires when elapsed >= 60 and records `build_id: self.latest_build` (last EXE artifact) and `generation: self.game_build_generation` (previous published generation), not the in-flight attempt/target generation.
- Recurrence on 2026-11-29 in `logs/2026-11-29/20261129_005539/dev-loop/events.jsonl`: `dev-loop.wait.over_budget` at 01:03:11.231Z for `game-dll-build:2026-11-29T01:01:59.261Z` (60.895s, created `issue-e5cb03c8820a`, build_id `2026-11-29T00:39:01.809092Z`, generation null, attempt 6d97f3) and at 01:16:57.963Z for `game-dll-build:2026-11-29T01:15:53.369Z` (61.128s, created `issue-a1d83ebf2d8e`, generation recorded 858 while in-flight attempt 527bdf published 859). Two near-duplicate sibling issues in ~14 minutes, each with a reviewer wake.
- Threshold bracket: `game-dll-20261129T011553533864Z-527bdf.json` gen 859 success total 93.484s, one changed source `src/map/map-authored-geometry.cpp` compiled 77.034s, scan 0.089s, link 1.672s, publish 2.843s, peak CPU 91.6%, min free 2.65GB (fired a wait issue). `game-dll-20261129T012018779799Z-e71ebb.json` gen 860 success total 60.219s (worker 59.157s), one changed source `src/debug/jitter-probe.cpp` compiled 37.744s (did NOT fire). `game-dll-20261129T012716924827Z-072576.json` failed `resource_blocked` in 36.906s, free RAM ~1024MB, peak CPU 99.6% (no wait issue).
- Contrary to the 2026-11-21 review's inference that the 60s budget must fire on essentially every build: current warm one-source builds are ~60-95s and gen 860 completed under budget.

# Validation

- `agent-coord.py begin/sync/observe`, `issue readiness` for the reviewed issue and the systemic owner, `proof status`, `next --mode waiting`, dev-loop journal reads, `.dev/build-timings` JSON reads, current-code reads of `dev-loop.py`.
- `issue_review` appended review id 610; `issue_suggest` appended one proposal to `issue-136d4553ff92`.
- No compiler, build request, module worker, second dev-loop, or game runtime was invoked.

# Findings

1. The reviewed occurrence's acceptance is still met; nothing reopens it.
2. The recurring family continues: two new sibling wait issues were auto-created on 2026-11-29 within ~14 minutes, each waking a reviewer.
3. The problem is now threshold noise, not a hung build: whether an issue is filed is decided by a few seconds around 60s (93.5s single-TU build fires, 60.2s build does not); the dominant current cost is the single changed-TU compile (37-77s).
4. The wait evidence attribution defect persists in current code (records the last EXE `build_id` and previous `generation`, not the in-flight attempt).

# Confidence

High on the journal timing/attribution facts and the per-attempt summaries (direct reads). Medium on threshold-noise-vs-host-load attribution, since gen 859's 77s TU compile cannot be separated from host load without a matched idle baseline.

# Proof

No proof claim. Read-only review; evidence is source-tier, journal-tier, and build-timing-tier. No behavior change introduced.

# Regression review

- Regression entry appended: no
- Why: no confirmed code change or fix; the recurring symptom is recorded on the issue, and the systemic owner is existing `issue-136d4553ff92`.

# Human acceptance

- Visual, gameplay, multiplayer review: none (not applicable).

# Agent handoff context

- Owner: `build-coordinator` (`issue-136d4553ff92`).
- Next exact step: tabulate `total_seconds` and slowest-compile seconds for the last ~10 successful one-source builds from `.dev/build-timings`; report the fraction whose changed-TU compile alone is >=60s; choose between a no-stage-progress budget and a stage-aware budget; then run one workday with the no-progress timer behind a dev-loop flag and count issues created while confirming a deliberately stalled build still fires.
- What another agent should not redo: do not assume every build exceeds 60s (gen 860 completed at 60.2s), do not re-review this same occurrence as a novel defect, and do not claim the attribution fix or budget change without repeated evidence.

# Automatic evidence

- Git status: shared dirty tree preserved; this session added one issue review, one issue suggestion, coordination DB changes, and this changelog.
- Build identity: latest published generation 860 (`build/game/current.json`, status ready, one changed source `src/debug/jitter-probe.cpp`); unrelated to this review; no build requested.
- Journal paths checked: `logs/2026-11-29/20261129_005539/dev-loop/events.jsonl`; attempt summaries `.dev/build-timings/game-dll-20261129T011553533864Z-527bdf.json`, `...012018779799Z-e71ebb.json`, `...012716924827Z-072576.json`.

# How to reverse

- Remove only the appended review (id 610) text from the `issue-cc0a03f471ad` doc and the appended process proposal from the `issue-136d4553ff92` doc; do not rewrite prior text.
- Restore `.dev/agent-coord/brain.db` from backup if the review is withdrawn.
- Delete this changelog. No commit to revert.
