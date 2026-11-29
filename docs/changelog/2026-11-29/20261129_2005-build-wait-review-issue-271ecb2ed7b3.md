# Issue-271ecb2ed7b3 Build-Wait Review

# Task

- Task ID: review build/test wait issue-271ecb2ed7b3 (wake-c4f62c5cd895)
- Owner: build-wait-reviewer
- Focus: game-dll-build wait at game_build, elapsed 60.374s, wait_id game-dll-build:2026-11-29T19:39:10.853Z
- Summary: Reviewed the issue, matched it to build attempt game-dll-20261129T193910864941Z-e78db5 (gen 896), inspect the build worker timing and resource sidecar, corrected the prior note's build mis-attribution, cross-linked the recurring wait issue-ecae37a542ba, and appended one late-dispatch occurrence to issue-84c584957e65. No source, build, runtime, or fix was performed.
- Status: REVIEW_RECORDED_OPEN (issue state `in_review`, verdict `confirmed`)
- Date, time, timezone: 2026-11-29T20:05:00Z

# Pre-existing changes

- The shared checkout already contained other agents' uncommitted source and docs edits. This session edited no source and reverted nothing.
- Files created by this session: this changelog. The append-only review and cross-link/occurrence entries were written through `agent-coord.py` / `CoordStore`.

# Requested behavior

Review the over-budget game-DLL wait, inspect the issue and dev-loop journal, complete any missing issue fields, and append the review and evidence. If the wait recurs, add the occurrence instead of creating a duplicate issue. Report a code fix with evidence and claim it separately rather than editing another agent's files.

# Findings

- Wait record complete: issue-271ecb2ed7b3, wait_id `game-dll-build:2026-11-29T19:39:10.853Z`, kind `game-dll-build`, stage `game_build`, elapsed 60.374s vs budget 60.0s, started 19:39:10.853Z, request `2026-11-29T19:39:10.584Z-f15cf910:mode3:game`, source_generation 78. Readiness missing=[], ready=true.
- Matched build attempt: `game-dll-20261129T193910864941Z-e78db5`, started 2026-11-29T19:39:10.865Z, completed 2026-11-29T19:52:33.368Z, total 802.503s, success=true, generation 896. Evidence `.dev/build-timings/game-dll-20261129T193910864941Z-e78db5.json` (+ `.jsonl`, `.resource.json`).
- Why it took over budget: compile 764.482s, 70 TUs compiled / 587 skipped. Slowest TUs engine-tick-net 194.789s, multiplayer-projectiles 192.569s, multiplayer-interpolation 187.326s, engine-tick-setup 186.890s, server-packets 105.705s. jobs=4; per-TU queue_wait max 746.284s, mean 451.230s. Resource: mean host CPU 89.83%, peak 100.0%, minimum available memory 47.6 MB. Postmortem itself calls out compile dominance, peak host CPU 100%, min free memory 48 MB, and a starved worker pool.
- Conclusion: a 60.374s wait at game_build is expected for an 802.5s build. The detector fired correctly; the 60s budget is far below the actual build duration for this compile-dominated, resource-starved batch.
- Correction to the prior entry (19:48:23Z): it attributed this issue to the 1082.753s `attempt_timeout` build `game-dll-20261129T191722584637Z-fc578f` (gen 895, request ...76ffeed8:mode3:cold+game). That timed-out attempt precedes this wait and is a different build. issue-271 belongs to e78db5 / gen 896, which succeeded in 802.503s. The shared resource-pressure cause stands; the build identity was corrected.
- Recurrence: issue-ecae37a542ba is the next wait for the same phenomenon, wait_id `game-dll-build:2026-11-29T19:55:04.196Z`, attempt `game-dll-20261129T195504219373Z-266de8`, gen 897, total 305.716s, success, compile 214.8s, link 56.2s, min free memory 2.8 MB, peak CPU 98.46%. Cross-linked, not merged and not re-filed.
- Reviewer-wake uniqueness: exactly one `wake.queued` for issue-271 (wake-c4f62c5cd895, created 19:40:11.834Z). The recurrence issued its own single wake (wake-3095374f1097). Acceptance met.
- Evidence-quality defect (non-blocking): the stored `reason` is a mid-string fragment `"ssive DCE..."` because `devscripts/dev-loop.py:3130` sets `detail = line.rstrip()[-240:]` over the last worker output line; a long link-stats JSON line yields a meaningless 240-char tail. Suggested separate fix: keep a clean stage label for `reason` and store the raw tail under a separate `detail_tail` field.

# Specification alignment

- Followed AGENTS.md gates 0b/0c/0d/4: read coordination state, appended evidence to the existing wait issue and its existing dispatch owner instead of opening duplicates, kept build evidence separate from runtime proof, and made no source or build change. Did not start a build/compiler/dev-loop.
- No file leased by another agent was edited; `devscripts/dev-loop.py` and `devscripts/build_friction.py` are shared build infrastructure and were not changed.

# Exact implementation changes

- None. Append-only review (verdict `confirmed`) on issue-271ecb2ed7b3; cross-link suggestion on issue-ecae37a542ba; one late-dispatch occurrence on issue-84c584957e65.
- No new issue was created: the resource/latency class already has owners in issue-136d4553ff92 and issue-87601befe19a; the dispatch class is issue-84c584957e65.

# Validation

- Build status: no build requested; no compiler, worker, dev-loop, or second loop invoked.
- Evidence read: `issue show`/`observe`/`sync`, `.dev/build-timings/game-dll-20261129T193910864941Z-e78db5.json` and `.resource.json`, `.dev/build-timings/game-dll-20261129T195504219373Z-266de8.json`, `.dev/agent-wake/events.jsonl`, `.dev/agent-wake/requests/wake-c4f62c5cd895.json`, and `devscripts/dev-loop.py` (`check_wait_budget`, `_record_game_build_output`).
- Review artifact: issue-271ecb2ed7b3 state now `in_review`, verdict `confirmed` (review id 643).

# Measured evidence

- Wait: elapsed 60.374s, budget 60.0s, timed from 2026-11-29T19:39:10.853Z.
- Build e78db5: gen 896, success, total 802.503s, compile 764.482s, 70 TUs, link 13.205s, max per-TU queue wait 746.284s.
- Resources e78db5: mean host CPU 89.83%, peak 100.0%, min available memory 47.6 MB.
- Recurrence 266de8: gen 897, success, total 305.716s, min available memory 2.8 MB, peak CPU 98.46%.
- Wake: wake-c4f62c5cd895 queued 19:40:11.834Z, codex launched 19:40:12Z, wake.retry 19:41:32Z to opencode, opencode launched 19:56:29.688Z; queue-to-usable ~978s.

# Limits

- The resource-pressure root cause, flat 60s budget, and late-dispatch defect are reported to their existing issues and not fixed; `devscripts/dev-loop.py`, `devscripts/build_friction.py`, and `devscripts/agent-wake.py` are shared build infrastructure and fixes need an explicit claim and the normal build-approval rules.
- No runtime or gameplay proof is claimed. This is tooling/build friction; the durable evidence is the dev-loop build timing/resource sidecars and the wake events above.
