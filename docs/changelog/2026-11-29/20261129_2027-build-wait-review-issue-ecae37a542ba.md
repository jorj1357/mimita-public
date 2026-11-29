# Issue-ecae37a542ba Build-Wait Review

# Task

- Task ID: review build/test wait issue-ecae37a542ba (wake-3095374f1097)
- Owner: build-wait-reviewer
- Focus: game-dll-build wait at game_build, elapsed 60.776s, wait_id game-dll-build:2026-11-29T19:55:04.196Z
- Summary: Reviewed the issue, matched it to build attempt game-dll-20261129T195504219373Z-266de8 (gen 897), inspected the build worker timing, resource sidecar, and the wake dispatch, appended a full confirmed review (id 645), noted the later same-root-cause wait issue-357a00126b5c, and appended one late-dispatch occurrence to issue-84c584957e65 plus one resource occurrence to issue-136d4553ff92. No source, build, runtime, or fix was performed.
- Status: REVIEW_RECORDED_OPEN (issue state `in_review`, verdict `confirmed`)
- Date, time, timezone: 2026-11-29T20:27Z

# Pre-existing changes

- The shared checkout already contained other agents' uncommitted source and docs edits. This session edited no source and reverted nothing.
- Files created by this session: this changelog. The append-only review and occurrence entries were written through `agent-coord.py` / `CoordStore`.

# Requested behavior

Review the over-budget game-DLL wait, inspect the issue and dev-loop journal, complete any missing issue fields, and append the review and evidence. If the wait recurs, add the occurrence instead of creating a duplicate issue. Report a code fix with evidence and claim it separately rather than editing another agent's files.

# Findings

- Wait record complete: issue-ecae37a542ba, wait_id `game-dll-build:2026-11-29T19:55:04.196Z`, kind `game-dll-build`, stage `game_build`, elapsed 60.776s vs budget 60.0s, started 19:55:04.196Z, source_generation 3, request `2026-11-29T19:54:42.371Z-f0fb3183:mode3:game` plus `build-request-e6c926625e3c`. Readiness missing=[], ready=true.
- Matched build attempt: `game-dll-20261129T195504219373Z-266de8`, started 19:55:04.220Z, completed 20:00:09.936Z, total 305.716s, success=true, generation 897. Evidence `.dev/build-timings/game-dll-20261129T195504219373Z-266de8.json` (+ `.jsonl`, `.resource.json`).
- Why it took over budget: compile-dominated. compile 214.8s wall, compile_sum 400.993s over 2 heavy TUs; vehicle-system.cpp 211.704s and engine-tick-camera.cpp 187.129s; changed_source_preflight 212.008s; link 56.221s; object_scan 21.609s. queue_wait_max 0.003s, so per-TU compile cost, not slot starvation.
- Resource: mean host CPU 76.827%, peak 98.465%, minimum available memory 2,973,696 bytes (~2.84 MiB), 290 samples @1s over 305.713s. Direct observation; specific-process causation is inference because the matched pre-build baseline, host commit charge/limit, and journal-aligned live workload were unavailable.
- Conclusion: a 60.776s wait at game_build is expected for a 305.7s compile-dominated build under acute memory pressure. The detector fired correctly; the flat 60s budget is far below the actual duration.
- Recurrence: the later wait `game-dll-build:2026-11-29T20:18:52.579Z` (issue-357a00126b5c), gen 899, elapsed 60.141s, is the same phenomenon. Cross-linked, not merged and not re-filed.
- Reviewer-wake dispatch: exactly one wake (wake-3095374f1097) was queued 19:56:06.241Z; codex claimed/launched 19:56:29.560/29.615Z then exited; wake.retry switched to opencode 19:59:59.663Z; opencode claimed/launched 20:19:55.040/55.083Z (this reviewer). Queue-to-usable 1428.842s (~23m49s), two wake.launched events for one wake id; the fallback sat ~1195.4s after retry. Same no-persistent-daemon-drains-fallback pattern.
- Evidence gap (non-blocking): the dev-loop `wait.over_budget` / `wait.reviewer-wake` rows for this exact wait_id are not retained in the `logs/2026-11-29` dev-loop journals (retained main-loop family ends at 19:17:11Z). The durable record is the coord issue evidence, the build-timing/resource sidecars, and the wake events. This matches issue-6e2d7b91e7d9.

# Specification alignment

- Followed AGENTS.md gates 0b/0c/0d/4: read coordination state, appended evidence to the existing wait issue and its existing dispatch/resource owners instead of opening duplicates, kept build evidence separate from runtime proof, and made no source or build change. Did not start a build/compiler/dev-loop.
- No file leased by another agent was edited; `devscripts/dev-loop.py`, `devscripts/build_friction.py`, and `devscripts/agent-wake.py` are shared build infrastructure and were not changed.

# Exact implementation changes

- None. Append-only review (verdict `confirmed`, id 645) on issue-ecae37a542ba; one late-dispatch occurrence on issue-84c584957e65; one build-resource occurrence on issue-136d4553ff92.
- No new issue was created: the resource/policy class already has owners in issue-136d4553ff92 and issue-9a4503f6ed68; the dispatch class is issue-84c584957e65; the missing-journal class is issue-6e2d7b91e7d9.

# Validation

- Build status: no build requested; no compiler, worker, dev-loop, or second loop invoked.
- Evidence read: `issue show`/`observe`/`sync`, `.dev/build-timings/game-dll-20261129T195504219373Z-266de8.json` and `.resource.json`, `.dev/agent-wake/events.jsonl` lines 4762-4779, `.dev/agent-wake/requests/wake-3095374f1097.json`, and the issue-357a00126b5c evidence.
- Review artifact: issue-ecae37a542ba state now `in_review`, verdict `confirmed` (review id 645).

# Measured evidence

- Wait: elapsed 60.776s, budget 60.0s, timed from 2026-11-29T19:55:04.196Z.
- Build 266de8: gen 897, success, total 305.716s, compile 214.8s, link 56.221s, object_scan 21.609s, queue_wait_max 0.003s, 2 TUs at 211.704s and 187.129s.
- Resources 266de8: mean host CPU 76.827%, peak 98.465%, min available memory 2,973,696 bytes (~2.84 MiB).
- Wake wake-3095374f1097: queued 19:56:06.241Z, codex launched 19:56:29.615Z, retry 19:59:59.663Z, opencode launched 20:19:55.083Z; queue-to-usable ~1428.842s.

# Limits

- The resource-pressure root cause, flat 60s budget, and late-dispatch defect are reported to their existing issues and not fixed; `devscripts/dev-loop.py`, `devscripts/build_friction.py`, and `devscripts/agent-wake.py` are shared build infrastructure and fixes need an explicit claim and the normal build-approval rules.
- No runtime or gameplay proof is claimed. This is tooling/build friction; the durable evidence is the build timing/resource sidecars and the wake events above.
