# issue-6bcfb6252dfa: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (not-wedged-policy-miscalibrated)

### 2026-11-22T03:43:32.228Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Review of wait game-dll-build:2026-11-22T03:17:28.859Z (elapsed 60.933s, budget 60.0s).

VERDICT: not-wedged / policy miscalibrated. The build was actively making forward progress the whole time; the 60s over-budget trip is expected for a normal game-DLL build, not a stuck wait.

EVIDENCE (run 20261122_011031 dev-loop/events.jsonl):
- 03:18:33.446 dev-loop.wait.over_budget recorded; elapsed 60.933s >= 60.0s; attempt game-dll-20261122T031729161388Z-2185e7, source_generation 5, revision f34b538, request auto-5.
- Stage timeline same attempt: resident_state_codegen 2.87s -> packet_registry_codegen 61.80s (single stage alone exceeds the 60s budget) -> manifest_snapshot 14.85s -> manifest_validation 19ms -> source_snapshot 43.58s -> compile of src/network/multiplayer-packets.cpp 169.2s.
- Build reached a real terminal cause at 03:22:45, total 317.6s: compile error src/network/multiplayer-packets.cpp:2403-2404 (assignment of read-only variables lastHeardAge / snapshotAge), owner codex-ingame-gui-reconnect.
- That defect was then fixed: revision a7150409 compiled clean and generation 446 published at 03:28:48 (360.5s).

ROOT CAUSE OF THE RECURRING FRICTION (not the build itself):
- dev-loop.py WAIT_ISSUE_SECONDS = 60 (dev-loop.py lines 107-110) is applied uniformly to game-dll-build at dev-loop.py lines 3518-3535.
- Normal game-DLL build duration measured here is 317-626s (see .dev/build-timings) and single stages (packet_registry_codegen 61.8s, npc.cpp 227s) exceed 60s. So every healthy game-DLL build trips the budget and spawns a duplicate build-friction issue plus reviewer wake. This issue is one of roughly 40 identical open ones.

RECOMMENDATION (needs human approval; not edited here):
- Give game-dll-build its own larger budget, or gate issue creation on lack of forward progress (no new stage/file event within N seconds) instead of a flat elapsed threshold. Natural owner: issue-136d4553ff92 (account for every DLL build stage).

No source edited; no files claimed.

## Scheduled independent review

### 2026-12-03T22:40:11.296Z — build-explainability

A bounded independent review was queued as wake wake-91e62a20dfe2 after 1237 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (confirmed-recurring-policy-miscalibration)

### 2026-12-03T22:47:47.845Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent review by issue-review-sweeper (wake wake-91e62a20dfe2), 2026-12-03. Read-only: no source edit, no build/test started, no fix or closure claimed.

BRIEF / READINESS / PROOF STATUS
- issue-6bcfb6252dfa: kind=build-friction, state=in_review, owner=none; issue readiness ready=true, score 8/8, missing=[]. No task/proof rows exist; this is an observability-friction record, not a behavior claim.
- Recorded occurrence: wait_id game-dll-build:2026-11-22T03:17:28.859Z, stage game_build, elapsed 60.933s vs budget 60.0s, build_id 2026-11-22T02:37:06.972018Z, generation 444, source_generation 5, request auto-5.
- Proof expectation (wait event + issue record + reviewer wake) is satisfied for this occurrence; the wait_id dedupe produced exactly one issue and one reviewer wake.

PRIOR REVIEW (re-verified, not contradicted)
- build-wait-reviewer 2026-11-22T03:43:32Z: verdict not-wedged / policy miscalibrated. The flagged attempt was healthy and progressing (packet_registry_codegen alone 61.80s > 60s), then hit a real compile error and finished in 317.6s. Recommended a per-kind budget or forward-progress (stall) gate instead of flat elapsed; natural owner issue-136d4553ff92 (account for every DLL build stage).

OBSERVED FACTS (first divergence: the policy is still the same)
- Current source still uses one flat threshold: dev-loop.py:112-115 WAIT_ISSUE_SECONDS = max(10.0, env or 60). check_wait_budget (dev-loop.py:3862-3953) still trips game-dll-build on total elapsed only (lines 3907-3923); there is no stage/TU forward-progress gate and no per-kind budget.
- Run 20261203_220224 dev-loop/events.jsonl created three new game-dll-build over-budget issues in about 25 minutes, each created=true with one reviewer wake: 22:07:07.427Z wait -> issue-18452729c0e8 (22:08:09), 22:16:35.176Z wait -> issue-f969930dce43 (22:17:38), 22:31:51.873Z wait -> issue-094c136175d6 (22:32:55). A separate exe-build wait at 21:06:15.891Z created issue-4f93d5ae58e2.
- The 22:31 attempt game-dll-20261203T223152013523Z-fff722 succeeded: generation 1010, total_seconds 779.183 (worker 770.83), i.e. about 13x the 60s budget, with no stall.
- Duplicate volume (open), from issue list --kind build-friction --limit 500: 437 rows total; 358 share title "Wait over budget: game-dll-build at game_build" (332 in_review, 25 new, 1 assigned); plus 20 exe-build-compiling, 10 exe-build-setup, 9 exe-build-queue.
- Recent build distribution (read-only .dev/build-timings, newest 80 game-dll summaries): 48 successful non-noop attempts; min 19.3s, median 52.9s, p95 775.5s, max 809.9s; 21/48 (43.8%) exceeded 60s.

INFERENCE / UNCERTAINTY
- High confidence: the flat 60s total-elapsed budget is structurally mismatched to game-dll-build and is minting one issue + one wake for a large fraction of healthy builds. Median 52.9s sitting just under 60s makes the threshold maximally noisy.
- Medium: not every flagged build is healthy (e.g. 2026-11-23T23:43 failed in changed_source_preflight), and 27/48 recent successes were 60s or less. The prior review's "every healthy build trips" is too strong; the accurate claim is about 44% of recent successes, which is still sufficient to explain 358 duplicates over about 11 days.
- Not measured here: causality for individual older duplicates. I cite aggregate counts, not a per-issue classification.

CONTRARY EVIDENCE
- The wait/wake machinery itself is working as designed: per-wait_id exactly one issue and exactly one reviewer wake. This issue's stated acceptance is met. The defect is the definition of "over budget", not the recording path.
- Keeping a real stall/failure path is required; a pure budget increase could hide a genuinely wedged build.

NEXT DISCRIMINATING CHECK (read-only; no fix claimed)
- For the last 24h, join each new same-title wait issue to its build attempt (from the wait reason/journal) and classify: success/no_op, forward-progress at 60s, and total_seconds. If more than 90% of flagged attempts are successful, progressing, and below measured p95, the flat threshold is the dominant cause. Then the smallest controlled experiment (owner decision) is a per-kind budget anchored to measured p95 (or a "no new stage/TU event for T seconds" gate) with an explicit stall path; measure new same-title issues per 10 builds and reviewer wakes before/after under comparable workload, and verify one genuinely stalled attempt still wakes.

CONFIDENCE: high on recurrence and duplicate volume; medium on the ideal threshold; no runtime/behavior claim.
