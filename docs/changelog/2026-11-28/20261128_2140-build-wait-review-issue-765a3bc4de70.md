# Issue-765a3bc4de70 Build-Wait Review

# Task

- Task ID: review build/test wait issue-765a3bc4de70 (wake-5ca440a7c193)
- Owner: build-wait-reviewer
- Focus: game-dll-build wait at game_build, elapsed 61.185s, wait_id game-dll-build:2026-11-28T21:16:03.194Z
- Summary: Reviewed the issue, run 20261128_210930 dev-loop journal, pinned attempt timing/resource summary, and the reviewer-wake events. Appended review id 589 (verdict `confirmed-recurring-flat-wait-budget`) to issue-765a3bc4de70 and one bounded resource observation to issue-2a5c5da53565. No source, build, runtime, or fix was performed.
- Status: REVIEW_RECORDED_OPEN
- Date, time, timezone: 2026-11-28T21:40:00Z

# Pre-existing changes

- The shared checkout already contained other agents' uncommitted source and docs edits (multiple active leases). This session edited no source and reverted nothing.
- Files created by this session: this changelog. The append-only review and resource observation were written through `agent-coord.py`.

# Requested behavior

Review the over-budget game-DLL wait, inspect the issue and dev-loop journal, complete any missing issue fields, and append the review and evidence. If the wait recurs, add the occurrence instead of creating a duplicate issue. Report a code fix with evidence and claim it separately rather than editing another agent's files.

# Findings

- Wait: issue-765a3bc4de70, wait_id `game-dll-build:2026-11-28T21:16:03.194Z`, stage `game_build`, elapsed 61.185s vs budget 60.0s, source_generation 7, request `build-request-f1183e15de17` and `build-request-b7d828b14f6d`. Run 20261128_210930 events.jsonl `dev-loop.wait.reviewer-wake` at 21:17:07.755Z (wake-5ca440a7c193, adapter codex) and `dev-loop.wait.over_budget` at 21:17:07.756Z created=true. Exactly one issue and one wake for this wait_id. Issue record already carried wait_id/stage/reason/elapsed/build IDs/evidence, so no field was missing.
- In-flight attempt `game-dll-20261128T211603364320Z-5d8baa` was generation 833 (revision 725ba4f8...). It SUCCEEDED: total 131.691s, compile 98.508s, link 5.464s, published generation 833 at 21:18:15.575Z. Two heavy TUs compiled concurrently (jobs=2, policy=fallback): src/network/vehicle-networking.cpp 97.707s (gcc --ftime-report parsing 53.88s, template instantiation 35.11s) and src/physics/physical-entity.cpp 95.313s. At the 60s crossing both TUs were mid-compile, so this is a genuine "still busy over 60s", not a stall/wedge.
- Resource pressure (direct observation, 112 samples @1.0s): mean host CPU 95.83%, peak 99.89%, minimum available memory ~19.0 MiB. runtime_alignment mode_unverified (pair observed: client pid 8412 ~21.5 fps/10 remote NPCs; server pid 13124 team_deathmatch 10 NPCs). No matched pre-build baseline, so pressure is observed, not proven singular cause.
- First defect (evidence accuracy): wait evidence `build_id`=2026-11-28T20:17:44.094847Z (previous EXE build) and `generation`=832 (published 21:11:23Z) both lag the in-flight attempt (generation 833). The real attempt id is only in the free-text reason. Same stale-id pattern as issue-e5836bb7264f and issue-551c405dc80c.
- Policy: fixed `WAIT_ISSUE_SECONDS=60` (devscripts/dev-loop.py) is below normal two-heavy-TU game-DLL latency; docs/issues/build-friction holds 269 files titled "Wait over budget: game-dll-build at game_build" (15 created 2026-11-28). The wait fired on total stage age, not on lack of progress.

# Specification alignment

- Followed AGENTS.md gates 0b/0c/0d/4: read coordination state, appended evidence to an existing umbrella issue instead of creating a duplicate, kept build evidence separate from runtime proof, and made no source or build change.
- No file leased by another agent was edited; `devscripts/dev-loop.py` budget policy is shared, human-approved authority.

# Exact implementation changes

- None. Append-only issue review and one resource-observation suggestion.

# Validation

- Build status: no build requested; no compiler, worker, dev-loop, or second loop invoked.
- Evidence read: issue observe/readiness, run 20261128_210930 `events.jsonl` (over_budget/reviewer-wake/game-build.stage/file/result/generation.ready rows), `.dev/build-timings/game-dll-20261128T211603364320Z-5d8baa.json` + `.resource.json`.
- Review artifact: review id 589 on issue-765a3bc4de70 (state `in_review`).
- Cross-links: resource observation appended to issue-2a5c5da53565; umbrella issue-e044a931c54b; prior occurrences issue-e5836bb7264f and issue-551c405dc80c.

# Measured evidence

- Wait: elapsed 61.185s, budget 60.0s, timed from 2026-11-28T21:16:03.194Z.
- Attempt: total 131.691s, worker_total 106.135s, compile 98.508s, link 5.464s, success=true, generation 833.
- Resources: mean host CPU 95.83%, peak 99.89%, min free memory ~19.0 MiB, 112 samples.

# Limits

- The stale `build_id`/`generation` evidence defect and the flat wait budget are reported, not fixed. Both are separate unowned items; the budget/spec change needs owner/human approval and dev-loop.py may be leased.
- No runtime or behavior proof is claimed. The build published successfully; the review relies on the dev-loop build journal and the resource sidecar.
