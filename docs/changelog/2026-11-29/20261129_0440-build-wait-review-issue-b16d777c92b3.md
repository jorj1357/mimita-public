# Issue-b16d777c92b3 Build-Wait Review

# Task

- Task ID: review build/test wait issue-b16d777c92b3 (wake-651a4fabb786)
- Owner: build-wait-reviewer
- Focus: game-dll-build wait at game_build, elapsed 60.991s, wait_id game-dll-build:2026-11-29T04:04:39.512Z
- Summary: Reviewed the issue, run 20261129_005539 dev-loop journal, the pinned attempt timing/resource sidecars, the agent-wake lifecycle, and the later recovery build. Appended review (verdict `confirmed-with-open-defects`) to issue-b16d777c92b3 and set related_build/related_run to the true attempt/run. No source, build, runtime, or fix was performed.
- Status: REVIEW_RECORDED_OPEN (issue state `in_review`)
- Date, time, timezone: 2026-11-29T04:40:00Z

# Pre-existing changes

- The shared checkout already contained other agents' uncommitted source and docs edits. This session edited no source and reverted nothing.
- Files created by this session: this changelog. The append-only review and related_build/related_run pointers were written through `agent-coord.py`.
- The `WeaponPoseConfig` -> `WeaponPoseCatalog` rename and other weapon-pose edits are another agent's working-tree change (see `docs/changelog/2026-11-29/20261129_0445-animation-gait-weapon-pose.md`), not this session's.

# Requested behavior

Review the over-budget game-DLL wait, inspect the issue and dev-loop journal, complete any missing issue fields, and append the review and evidence. If the wait recurs, add the occurrence instead of creating a duplicate issue. Report a code fix with evidence and claim it separately rather than editing another agent's files.

# Findings

- Wait record complete: issue-b16d777c92b3, wait_id `game-dll-build:2026-11-29T04:04:39.512Z`, stage `game_build`, elapsed 60.991s vs budget 60.0s, request `build-request-34717d0d1016`. Run 20261129_005539 `logs/2026-11-29/20261129_005539/dev-loop/events.jsonl`: `dev-loop.wait.reviewer-wake` line 731 and `dev-loop.wait.over_budget` line 732 (exactly one over_budget for this wait_id). Reproduction, expected behavior, acceptance, paths, and proof expectation are all present; no missing field in readiness.
- Reviewer wake queued exactly once: `.dev/agent-wake/events.jsonl` `wake.queued` 04:05:41.520Z; `wake.claimed`/`wake.launched` adapter=codex pid 21108 04:05:42.847/905Z. The codex adapter exited without completing, so `wake.retry` selected opencode 04:15:40.971Z, then `wake.claimed`/`wake.launched` opencode pid 32892 04:31:40.806/842Z (this session). The fallback retry is resilience, so "queued exactly once" holds; the ~26 min queued-to-usable gap is separate friction (issue-84c584957e65), not a duplicate wake.
- Ground-truth waited-on attempt (`.dev/build-timings/game-dll-20261129T040440195332Z-8f7cf7.json`): attempt 8f7cf7, request build-request-34717d0d1016, started 04:04:40.195Z, completed 04:12:58.341Z, total_seconds=498.157 (compile 477.047, 7 compiled, 569 skipped), success=false, failed_phase=compile. It was a real 8m18s build, so the 60s crossing is a true >60s wait, not a hang.
- First/only compile error (worker_errors[0]): `src/combat/weapon-viewmodel.cpp:30` includes `src/entities/player.h:306 struct WeaponPoseConfig`, redefining `src/combat/weapon-pose.h:44 class WeaponPoseConfig`. changed_paths: `src/combat/weapon-pose.cpp`, `src/vehicles/vehicle-system.cpp`.
- Resource pressure during the attempt (`.dev/build-timings/...8f7cf7.resource.json`): peak host CPU 99.6%, mean 88.17%, minimum available memory 476.7 MB, jobs=4, queue_wait_max 38.984s. Slowest compiles: vehicle-system.cpp 430.409s, weapon-pose.cpp 275.834s.
- Build note / why: `postmortem.why=""`, `why_missing=true`, `notes=[]`; no `--why` for this attempt.
- Recovery (BUILD evidence only, not runtime): generation 878 attempt game-dll-20261129T041436879362Z-ae6821 (started 04:14:36) succeeded and compiled `src/combat/weapon-pose.cpp`, `src/combat/weapon-viewmodel.cpp`, `src/combat/weapon-pose.h`, `src/mapeditor/map-editor.cpp`, `src/terminal/weapon-commands.cpp`. `build/game/current.json` generation 880 status=ok. The animation-m4-rpg changelog records the rename that removes the collision. This reviewer ran no build, so the fix is observed, not claimed.
- Confirmed record defects (not fixed, already owned): (1) evidence.build_id=2026-11-29T00:39:01.809092Z is the last EXE build artifact, not the DLL attempt (dev-loop.py:3916 uses self.latest_build); (2) evidence.generation=874 is the target generation, shared by six attempts between 03:35 and 04:04 (f60e7c success, 64fcb6/e611ed resource_blocked, f74ded changed_source_preflight-fail, aa954b/8f7cf7 compile-fail; the 8f7cf7 module identity provider was generation-877), so it does not identify the in-flight attempt; (3) no run_id is stored in evidence. The real attempt id survives only in `.dev/build-timings`. reason was readable this occurrence (the issue-6e08d89b55e3 truncation defect did not recur).
- Recurrence (run 20261129_005539): the umbrella issue-9a4503f6ed68 already lists this 04:04:39 wait among 8 over-budget game-dll-build waits in the run, so no duplicate wait issue or duplicate recurrence suggestion was added.

# Specification alignment

- Followed AGENTS.md gates 0b/0c/0d/4: read coordination state, appended evidence to the existing wait issue and routed recurring defects to their existing owners instead of opening duplicates, kept build evidence separate from runtime proof, and made no source or build change. Did not start a build/compiler/dev-loop.
- No file leased by another agent was edited; `devscripts/dev-loop.py` budget/identity policy and `devscripts/build_friction.py` dedup policy are shared authority and were not changed.

# Exact implementation changes

- None. Append-only issue review (verdict `confirmed-with-open-defects`) on issue-b16d777c92b3 plus related_build=`game-dll-20261129T040440195332Z-8f7cf7` and related_run=`20261129_005539`.
- No new umbrella suggestion was added: the fixed-60s-budget ask is already on issue-9a4503f6ed68, the reason/identity ask on issue-136d4553ff92/issue-6e08d89b55e3, and the late-dispatch ask on issue-84c584957e65.

# Validation

- Build status: no build requested; no compiler, worker, dev-loop, or second loop invoked.
- Evidence read: `issue show`/`observe`/`readiness`, run 20261129_005539 `events.jsonl` (wait.over_budget line 732, wait.reviewer-wake line 731), `.dev/agent-wake/events.jsonl` (queued/claimed/launched/retry for wake-651a4fabb786), `.dev/build-timings/game-dll-20261129T040440195332Z-8f7cf7.json`/`.resource.json`, later attempts ae6821/585667/89b9fc/e1be59, and `build/game/current.json`.
- Review artifact: issue-b16d777c92b3 state now `in_review`, verdict `confirmed-with-open-defects`, related_build/related_run set.
- Cross-link: issue-9a4503f6ed68 (budget noise), issue-136d4553ff92 (per-stage accounting/identity), issue-6e08d89b55e3 (reason/identity), issue-84c584957e65 (late wake dispatch), and the animation-m4-rpg changelog for the weapon-pose rename.

# Measured evidence

- Wait: elapsed 60.991s, budget 60.0s, timed from 2026-11-29T04:04:39.512Z.
- Attempt: generation target 874 (identity provider gen 877), success=false, failed_phase=compile, compile 477.047s, total 498.157s, 7 compiled / 569 skipped, jobs 4, queue_wait_max 38.984s.
- Resources: mean host CPU 88.17%, peak 99.6%, min available memory 499,879,936 B (~476.7 MiB), 380 samples @1s, sampler status `captured`.
- Wake: wake-651a4fabb786 queued once 2026-11-29T04:05:41.520Z; codex launch pid 21108 then opencode fallback pid 32892 (this session) at 04:31:40.842Z (~26 min).
- Recovery: generation 878 success compiled weapon-pose.{cpp,h}/weapon-viewmodel.cpp; current generation 880 status=ok.

# Limits

- The stale-identity and late-dispatch defects are reported to issue-136d4553ff92/issue-6e08d89b55e3 and issue-84c584957e65 and not fixed; `devscripts/dev-loop.py` is shared build infrastructure and a fix needs an explicit claim and the normal build-approval rules.
- No runtime or gameplay proof is claimed. The waited-on build failed to compile; the recovery claim is build-only (gen 878/880), not a runtime or feature acceptance.
- Causal attribution of the 498s duration to resource pressure/header fanout is direct (resource sidecar + slowest TU list); attribution of the 26 min wake gap to a codex adapter exit is inferred from the `wake.retry` reason text and the gap between events, not independently timed.
- The build_resource_gaps in this sync (612c95, e1be59, 89b9fc) are for other attempts and their unavailable optional fields are the same class already tracked on issue-136d4553ff92; not re-reported to avoid duplicate chatter.
