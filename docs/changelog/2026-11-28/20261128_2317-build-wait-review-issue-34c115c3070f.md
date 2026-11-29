# issue-34c115c3070f game-dll-build wait review

# Task

- Task ID: wake-c3bdb339d519 / work-96fcb60bd577
- Owner: build-wait-reviewer
- Focus: game-dll-build wait at game_build, elapsed 60.053s, wait_id game-dll-build:2026-11-28T22:51:10.370Z
- Summary: Verified the wait against the dev-loop journal and the completed attempt, recorded one review (verdict `confirmed_legitimate_wait`) on issue-34c115c3070f, added one late-delivery occurrence to issue-84c584957e65 and three build-resource gap_keys to issue-136d4553ff92, and sent one issue-linked question to build-coordinator. No source, build, or runtime change was made.
- Status: REVIEW_RECORDED_OPEN
- Date, time, timezone: 2026-11-28T23:17Z

# Pre-existing changes

- The shared checkout already contained other agents' uncommitted source and docs edits; this session edited no source and reverted nothing.
- Files created by this session: this changelog. Records written through `agent-coord.py` / `CoordStore`: one review on issue-34c115c3070f, one suggestion each on issue-34c115c3070f, issue-84c584957e65, and issue-136d4553ff92, one coordination message msg-d8abe5734b90, and the coordination database.

# Requested behavior

Review build/test wait issue issue-34c115c3070f, inspect the issue and dev-loop journal, complete any missing reproduction/expected behavior/acceptance/paths/proof expectation, and append the review and evidence. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately. Do not edit source.

# Findings

- Legitimate wait, not a stall or wrong timestamp. Attempt `game-dll-20261128T225110505421Z-f32b55` started 22:51:14, compiled 18 TUs (634 skipped), and published generation 843 at 22:52:56 with total 104.017s and compile 92.455s. The 60s wait fired at 22:52:20 while compile was actively completing TUs.
- Resource sidecar `.dev/build-timings/game-dll-20261128T225110505421Z-f32b55.resource.json`: mean host CPU 68.47%, peak 99.87%, minimum available memory 13.1 MB; per-TU queue waits 26.5-48.2s. Cache invalidations were real work (4 TUs from `src/mapeditor/map-editor.h` newer than object, 8 from missing/invalid dep files, 4 empty object files).
- Acceptance held for this occurrence: required fields present; one `dev-loop.wait.over_budget` created the issue; exactly one reviewer wake was queued (wake-c3bdb339d519 at 22:52:10.871Z). No duplicate issue was created by this review.
- Delivery was late: codex launched 22:52:19.940Z, adapter exited, retry to opencode 23:02:22.459Z, opencode launched 23:11:59.032Z (attempts=2, ~19.8 min after queue). Both the retry and the fallback claim happened within ~1s of a new over-budget wait being queued, matching issue-84c584957e65.
- Metadata gap: the structured wait record's `build_id` (2026-11-28T20:17:44.094847Z) and `generation` (840) are not the in-flight attempt/generation 843; the true attempt id and revision appear only inside `reason`. `related_build`/`related_run` are empty and no `run_id` is stored.
- Resource attribution is partial: the sidecar lacks `matched_prebuild_resource_baseline`, `host_commit_charge_and_limit`, and `client_mode_independent_confirmation`, so host saturation is observed but not causally isolated from compile cost.
- Recurrence: same class fired on run 20261128_225058 at 23:02:22 (issue-717309f489b5) and 23:11:59 (issue-cd4419a21129). No duplicate issue created.

# Specification alignment

- Followed AGENTS.md gates 0b/0c/4: read coordination state and journals, kept build/resource evidence separate from behavior proof, made no source or build change, did not create a duplicate issue, and did not infer causality from unavailable samples.
- Preserved all prior issue text; every record is append-only. Review used the sanctioned `issue review` path.

# Exact implementation changes

- None. Append-only coordination records only.

# Validation

- Build status: no build requested; no compiler, worker, dev-loop, or second loop invoked.
- Evidence read: `logs/2026-11-28/20261128_225058/dev-loop/events.jsonl` (lines 45, 57-58, 67-68), `.dev/build-timings/game-dll-20261128T225110505421Z-f32b55.json` and `.resource.json`, `.dev/agent-wake/events.jsonl` wake-c3bdb339d519 rows, `.dev/agent-wake/requests/wake-c3bdb339d519.json`, and `devscripts/dev-loop.py:3859-3950`.
- Review artifact: review id 601 on issue-34c115c3070f (state `in_review`).

# Measured evidence

- Wait elapsed 60.053s at budget 60.0s; issue created 22:52:20.
- Attempt f32b55 total 104.017s (compile 92.455s, link 1.766s, publish 0.691s); generation 843 published 22:52:56.
- Peak host CPU 99.87%, mean 68.47%, minimum available memory 13.1 MB; max per-TU queue wait 48.158s.
- Reviewer wake: queued 22:52:10.871Z, codex launched 22:52:19.940Z, opencode launched 23:11:59.032Z.

# Regression review

- Regression entry appended: no. No behavior or code change was made.

# Human acceptance

- Visual review: not performed.
- Gameplay review: not applicable.
- Still unverified: whether owners will add attempt/run identity to the wait record, capture a matched pre-build baseline, or change the reviewer-wake fallback draining. These are shared tooling/policy changes and were not made here.

# Agent handoff context

- Wait/stage identity and resource gaps owner: build-coordinator on issue-136d4553ff92.
- Wake delivery owner: issue-84c584957e65 (no owner).
- Recommended next step: add structured build_attempt_id/revision/run_id to the wait record; capture a matched pre-build baseline plus host commit charge for the next approved DLL build; fix fallback draining. None claimed by this review.
- Do not redo: this occurrence's evidence collection.
- Do not close as a build defect without owner/human review.

# How to reverse

- No source or build to reverse. Remove this changelog only through normal review if created in error; preserve the append-only issue records.
