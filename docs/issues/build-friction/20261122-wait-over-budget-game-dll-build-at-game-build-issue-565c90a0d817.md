# issue-565c90a0d817: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-wait-policy-noise)

### 2026-11-22T02:36:09.786Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review by build-wait-reviewer, wake-ed4b3fb12444, 2026-11-22. Read-only: no source edit, no build/test requested, no fix or closure claimed.

CONCLUSION
Not a hung build. The exact attempt behind this wait completed successfully as a no-op reuse of generation 440, 296.7s after it started. The wait fired on a flat 60s budget while a legitimate codegen stage was still running; two later stages alone exceeded 60s. Record completeness and one-wake-per-occurrence acceptance pass; two evidence-attribution gaps remain.

VERIFIED WAIT OCCURRENCE
- wait_id game-dll-build:2026-11-22T02:05:41.793Z; kind game-dll-build; stage game_build; elapsed 63.949s; budget 60.0s; started_utc 02:05:41.793Z; request_ids [2026-11-22T02:05:18.283Z-d162f9e9, 2026-11-22T02:05:48.661Z-0af8a79d].
- reason: codegen:packet_registry_codegen.py started 02:05:52.484Z, elapsed_ms 8179.074, build_attempt_id game-dll-20261122T020544305357Z-268306.
- Journal logs/2026-11-22/20261122_011031/dev-loop/events.jsonl has exactly one dev-loop.wait.over_budget for this wait_id (created=true, wall_time 02:06:52.078Z) and one dev-loop.wait.reviewer-wake for the same wait_id (wall_time 02:06:52.076Z).
- Deadline 02:06:41.793Z fell inside packet_registry_codegen (started 02:05:52.484Z, ended 02:07:06.841Z, duration 74.357s). No stall or error event.

PINNED ATTEMPT EVIDENCE (.dev/build-timings/game-dll-20261122T020544305357Z-268306.json; build current.json)
- attempt game-dll-20261122T020544305357Z-268306; started 02:05:44.305Z; completed 02:10:41.039Z; total_seconds 296.731; success true; no_op true; generation 440; code_hash c9099e1bd97c81f640df89170b2ac41dedb091aef4ba82495173221c55a1a51c.
- Stage durations from the journal: resident_state_codegen 4.961s; packet_registry_codegen 74.357s; manifest_snapshot 197.512s (source_count 1008); manifest_validation 0.161s; source_snapshot 0.005s (reused_generation 440).
- Worker time 1.222s; the remaining ~295s was snapshot/codegen/validation overhead. Roughly 3m59s of legitimate work remained after the wait fired (02:06:41.793Z -> 02:10:41.039Z).

ACCEPTANCE CHECK
- wait_id, stage, reason, elapsed, build/run IDs, evidence: present (issue readiness ready=true, missing=[]).
- One reviewer wake for this occurrence: yes, exactly one. .dev/agent-wake/events.jsonl: wake-ed4b3fb12444 queued 02:06:51.056Z, claimed by codex 02:06:51.785Z, launched 02:06:51.862Z; codex exited; retry opencode 02:10:05.913Z; claimed/launched by opencode 02:30:44.489Z/02:30:44.581Z (pid 19672). Delivery was ~24 min late due to the adapter fallback.
- Attribution gaps (first divergence):
  1. Evidence build_id is the latest EXE artifact 2026-11-21T02:26:50.306117Z, generation null, source_generation 0; the actual attempt game-dll-20261122T020544305357Z-268306 and generation 440 appear only inside the nested reason string. dev-loop.py:3532-3533 sets build_id to self.latest_build and generation to self.game_build_generation (assigned only after success, dev-loop.py:2967), so a wait is labelled with the previous artifact.
  2. occurrences stays empty: build_friction.record_wait_incident can append via issue_occurrence (build_friction.py:164-169), but dev-loop.py:3539 suppresses repeats of the same wait_id via reported_wait_ids. The terminal result (296.731s, generation 440) is never attached to this issue.
  3. The reviewer-wake launch_result captured in this wait's event describes a different queued wake (issue-17abc587c89a, wake-ff9869ed026f, log 2026-11-22T01-48-34.891Z-b...), because wake_reviewer records agent-wake.py run --once stdout, which may serve another queued wake.

POLICY NOISE
- Budget source is a flat 60s; the spec asks for measured per-class budgets (docs/specs/dev-loop/change-to-evidence-latency.md, Budgets and outliers: measured baselines; a human approves budget changes).
- Corpus .dev/build-timings/*.json, 171 samples with total_seconds: p50 131.9s, p75 375.9s, p90 1005.1s; 104/171 (60.8%) exceed 60s. For whole-game DLL builds the flat 60s budget is below the median, so recurrence is expected and is not per-occurrence evidence of a fault.
- Brain now holds 75 build-friction issues, 64 Wait over budget, 53 game-dll; 63 unowned, states new=19 / in_review=45. Dedupe is per exact wait_id (build_friction.py record_wait_incident), so each occurrence intentionally creates a new issue.

RECOMMENDATION (not claimed here)
- Systemic fix is owned by issue-136d4553ff92 (build-coordinator: account for every DLL build stage and speed) and issue-e044a931c54b (build-runtime-subagents: remove avoidable waits). Stage evidence added as a suggestion on issue-136d4553ff92: dominant stage here was manifest_snapshot 197.5s, then packet_registry_codegen 74.4s, while the worker did 1.2s of real work.
- Attribution: record the in-flight attempt_id and target generation (or parse them from the reason) in wait evidence; append the terminal result as an occurrence instead of suppressing it; attribute launch_result to the wake actually launched.
- Do not lower or raise the 60s budget here; a measured class budget needs human approval.
- Keep in_review until attribution/occurrence evidence is fixed and verified in a journal.

Confidence: high (pinned attempt JSON/current.json, journal over_budget and reviewer-wake events, wake events, 171-sample timing corpus). No source, build, or runtime behavior changed.

## Scheduled independent review

### 2026-11-30T16:38:59.293Z — rocket-league-redesign

A bounded independent review was queued as wake wake-419c6311133b after 1087 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-02T15:31:14.074Z — rocket-league-physics-comparison

A bounded independent review was queued as wake wake-9f4caacf4c78 after 1159 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (confirmed-real-wait-identity-gap-persists-artifacts-pruned)

### 2026-12-02T15:36:41.708Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bound independent review by issue-review-sweeper (wake-9f4caacf4c78), 2026-12-02. Read-only: no source edit, no build/test/process started, no fix, close, or proof-state change claimed. Prior review text (review id 95) is preserved unchanged.

CONCLUSION
Confirmed: this 2026-11-22 wait was real work, not a hang. The specific occurrence is now cold: its journal and pinned attempt JSON are pruned, so I can only re-verify the persisted prior review, not the raw artifacts. The underlying attribution defects the prior review named are still present in current code and reproduced by a fresh same-class occurrence on 2026-12-02. Keep in_review.

ISSUE STATE / PROOF
- issue-565c90a0d817: readiness ready=true, missing=[], state in_review, tasks=0, one prior review (id 95, verdict confirmed-wait-policy-noise), occurrences=[]; no new evidence attached to this issue since 2026-11-22T02:36Z.
- Proof: no proof task/record for this issue; acceptance is an observability record, not runtime behavior. Strict acceptance ('build/run IDs') is only partly met: build_id is present but stale, run_id is absent.

OBSERVED FACTS (this review)
1. Linked artifacts are gone. logs/2026-11-22 does not exist, and there is no .dev/build-timings/game-dll-20261122* file. Journals are pruned by policy, so the prior review's raw journal/attempt JSON cannot be re-derived today; the durable record is its issue text.
2. Current code still mislabels a game-dll-build wait: dev-loop.py:3919-3921 sets evidence build_id=self.latest_build (the prior published EXE artifact) and generation=self.game_build_generation, which is assigned only after success (dev-loop.py:3277), so it is null during the wait. source_generation is now set at build start (dev-loop.py:3185-3187), an improvement over the original issue's source_generation=0.
3. Fresh same-class occurrence proves the gap is current. issue-63ee521eafcd (wait game-dll-build:2026-12-02T06:55:44.146Z, run 20261202_061614_01, journal logs/2026-12-02/20261202_061614_01/dev-loop/events.jsonl lines 100-101) records generation=null, build_id=2026-12-02T06:31:40.956610Z (prior EXE artifact), no run_id, and the true attempt id game-dll-20261202T065544476753Z-a5baaa surviving only inside a truncated reason tail. That issue's reviewer already cross-links umbrella issue-7d3dcfd7433b (identity) and issue-6e08d89b55e3 (reason truncation).
4. Reviewer-wake attribution is still wrong. In the same journal, the game-dll wait's dev-loop.wait.reviewer-wake launch_result contains a different issue's prompt (issue-e5a086b0a441) than the wake's own issue-63ee521eafcd. Root: build_friction.py:266-268 runs `agent-wake.py run --once`, whose stdout describes whichever queued wake it served, not necessarily this wait's wake.
5. Flat-budget recurrence is expected. Current .dev/build-timings corpus: n=424 with total_seconds; p50 39.2s, p75 122.1s, p90 326.8s; 165/424 (38.9%) exceed 60s. The 60s flat budget remains below p75 for whole-game DLL builds.
6. Backlog is large: 410 build-friction issues, 377 titled 'Wait over budget', 396 unowned, states in_review=361 / new=42 / assigned=6 / deferred=1. Dedupe is per exact wait_id (build_friction.py:144-201; dev-loop.py:3926), so each new occurrence intentionally adds an issue.

INFERENCE / UNCERTAINTY
- The original wait's stage timings (296.731s no-op, generation 440, packet_registry_codegen 74.4s, manifest_snapshot 197.5s) are taken from the persisted prior review; I could not independently re-measure them because the artifacts are pruned. Confidence in that part is prior-record, not this-review measurement.
- The pervasive identical titles make the brain hard to scan, but I have not proven unowned backlog causes missed work; it is an awareness/triage risk, not a measured behavior loss.

CONTRARY EVIDENCE
- Exactly-once issue + reviewer wake per occurrence still works (the fresh occurrence clearly shows one over_budget and one reviewer-wake).
- The fresh wait was a true positive on real progress and the build later failed at link, i.e. the wait signal itself is not spurious.
- source_generation is now populated, and the attempt id/generation are partially recoverable from reason, so identity is not wholly lost.

NEXT DISCRIMINATING CHECK
- Wait for the identity umbrella fix (issue-7d3dcfd7433b) and reason fix (issue-6e08d89b55e3), then inspect one new game-dll-build wait event and require: build_attempt_id and target generation in first-class evidence fields (not only inside a truncated reason), a non-null generation during the wait, a run_id, and the terminal build result appended as an occurrence. As of generation 974 the code is unchanged, so this check cannot pass yet.
- Do not lower/raise the 60s budget here; a measured per-class budget needs human approval.

Confidence: high for current-code attribution gaps (direct source + fresh journal), medium for any causal claim about budget policy. No source/build/runtime behavior changed by this review.
