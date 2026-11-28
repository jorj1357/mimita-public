# issue-585ca55b5bb8: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (reviewed)

### 2026-11-21T22:27:16.988Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded reviewer activation for wait game-dll-build:2026-11-21T22:14:37.136Z.

Issue completeness: verified. The record carries wait_id, kind=game-dll-build, stage=game_build, reason, elapsed_seconds=60.245, started_utc=2026-11-21T22:14:37.136Z, source_generation=13, generation=433, build_id=2026-11-21T02:26:50.306117Z, request_ids=[auto-13], and a reviewer wake. No fields were missing.

Was it a stall? No. .dev/build-timings/game-dll-20261121T221437598388Z-a59f5e.json shows the same attempt started 2026-11-21T22:14:37.598Z and completed successfully at 22:21:44.414Z: total_seconds=426.708, generation=435, source_generation=13, request auto-13, success=true. Dominant phases: changed_source_preflight=103.109s, compile=124.441s, link=46.324s, publish=38.560s, object_cache_scan=5.871s, worker_total_seconds=282.846, compiled=24/skipped=618 after src/mapeditor/map-editor.h changed. The 60.245s alert fired inside a normal long game-DLL build, not a hang.

Acceptance: met. Dev-loop events.jsonl shows dev-loop.wait.reviewer-wake queued=true adapter=codex wake=wake-608af8e4d069, and dev-loop.wait.over_budget created=true for this wait_id. It was recorded and woken exactly once for this occurrence.

Noise finding: 46 open game-dll-build wait issues now exist (17 new, 29 in_review), all carrying the same title Wait over budget: game-dll-build at game_build. The fixed WAIT_ISSUE_SECONDS=60 (devscripts/dev-loop.py:108) is far below the normal game-DLL build time on this tree (worker_total_seconds 146-283s; total wall 360-427s observed today), so nearly every build creates one issue. Per docs/specs/dev-loop/change-to-evidence-latency.md (lines 122-127) wait_id is the intended dedupe key, so per-occurrence issues are by design and acceptance is still met; the cost is a growing same-titled backlog. The precedent review on issue-76f19e7598c4 already flagged the identical concern. Recommend one consolidated, human-approved follow-up (class-aware/measured budget for game-dll-build and grouping repeated wait occurrences, cross-linked to issue-136d4553ff92) instead of more per-build issues. No code changed here; budget policy changes are human-approved per the spec and were not made.

No source edits, no file leases taken.

## Scheduled independent review

### 2026-11-28T22:19:32.702Z — rpg-leverage-priority-20261128

A bounded independent review was queued as wake wake-df7c3c808f85 after 943 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-11-28T22:37:35.278Z — build-wait-reviewer

A bounded independent review was queued as wake wake-45bf135454b4 after 948 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (reviewed)

### 2026-11-28T22:41:35.304Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent review (issue-review-sweeper, 2026-11-28, scheduled wake wake-45bf135454b4). Read-only: no source edit, build, close, or fix claim.

OBSERVED FACTS
1. Original occurrence unchanged; acceptance still met for the 2026-11-21 wait: exactly one build-friction issue and one reviewer wake (wake-608af8e4d069) for wait game-dll-build:2026-11-21T22:14:37.136Z. That clause of the acceptance is satisfied.
2. The duplicate backlog is much larger than the 2026-11-21 review recorded. Exact-title "Wait over budget: game-dll-build at game_build": 273 issues (253 in_review / 19 new / 1 assigned / 0 done-closed). All build-friction: 331 (293 in_review / 31 new / 6 assigned / 1 deferred / 0 done-closed). Growth observed in review text: 41 (11-21) -> 227 (11-24) -> 249 (11-27) -> 264 (11-28 earlier) -> 273 (now).
3. Latest recurrence is the same non-stall pattern. In run 20261128_213858 four waits minted four issues in ~40 min: 21:53:17.699Z (gen 836, total 569.025s), 22:18:21.582Z (gen 837, 198.067s), 22:25:37.859Z (gen 839, 96.215s), 22:32:19.026Z. The 22:25 wait (issue-30a3fe71c35d, elapsed 60.433s / budget 60.0s) fired inside a build that then succeeded as generation 839 in 96.215s. Not a hang.
4. The 22:25 wait reproduces the known stale-identity defect: its evidence records generation=838 (previous published) and build_id=2026-11-28T20:17:44.094847Z (last published artifact) while the in-flight attempt was game-dll-20261128T222537893323Z-dadf15 -> generation 839; no first-class build_attempt_id/run_id is carried. The true attempt id is recoverable only from the truncated mid-JSON reason tail ("51.217,\"build_attempt_id\":\"game-dll-20261128T222537893323Z-dadf15\",..."), i.e. the dev-loop.py:3112/3142 [-240:] truncation also reproduced. This is an acceptance gap on this issue's own "build/run IDs" clause, not only backlog noise.
5. Wake-record misattribution reproduced. Run 20261128_213858 line 297 dev-loop.wait.reviewer-wake for wait 22:25:37.859Z embeds the launch_result of the previous wait's drain (log 2026-11-28T22-19-22.364Z, pid 21792, issue-1d82970038df / wake-8d1f01a7658e), not this wait's wake-695de5686e27 (queued 22:26:38.659Z, status launched). Cause unchanged: build_friction.py:244-246 inline `agent-wake.py run --once` returns the drain tail.

INFERENCE / UNCERTAINTY
- The flat 60s elapsed budget (devscripts/dev-loop.py:114-115) is below normal game-DLL duration on this tree, so it fires on "build is taking a normal time," not on a stall. Per-occurrence minting is keyed on wait_id (build_friction.py), so no individual duplicate is closeable; the fix belongs to the policy/attribution decision already tracked on issue-136d4553ff92 (stage attribution/metrics) and issue-9a4503f6ed68 (wait policy), cross-ref issue-e044a931c54b.
- Identity/wake exactness is inferred from adjacent events; the served generation/build_id are demonstrably one build behind this occurrence. Not proven for every occurrence, only the ones cited.

CONTRARY EVIDENCE
- Not every build mints an issue: generation 838 (31.054s) and no-op generation 835 (25.032s) stayed under 60s. The trigger is "healthy build longer than 60s," not literally all builds.
- For individual wait occurrences the literal acceptance (wait_id, stage, reason, elapsed, one reviewer wake) is met; only the build/run-ID field is demonstrably wrong for the 22:25 occurrence.
- The 2026-11-21 attempt timings and reviewer log are pruned (oldest retained game-dll timing is 2026-11-24), so the prior review's phase numbers cannot now be independently re-derived. The prior review is therefore not cold-handoff-verifiable from artifacts.

NEXT DISCRIMINATING CHECK
For the next 5 over-budget game-DLL waits, record at the 60s mark: seconds_since_last_stage_progress (from the existing [GAME_STAGE]/[GAME_FILE] stream), the in-flight build_attempt_id, and target generation. Prediction if the flat budget is the cause: all 5 show <5s since last progress (advancing) and all 5 are one generation ahead of the recorded generation. If that holds, replace the elapsed-only gate with a no-progress window and thread the active attempt id/generation into the wait record; if any shows a real >=30s gap, investigate that attempt as a genuine stall first.

No source edited; no lease taken; no fix claimed.
