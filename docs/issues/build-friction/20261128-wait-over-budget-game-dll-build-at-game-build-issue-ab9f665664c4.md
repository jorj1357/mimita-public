# issue-ab9f665664c4: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed)

### 2026-11-28T22:22:15.142Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Independent bounded review by build-wait-reviewer (wake-5ed28f29680c), read-only, 2026-11-28. No source edit, build, close, or fix claimed. Build != behavior: this is a build-friction/tooling issue, so the proof expectation is the persisted dev-loop wait event + issue record + reviewer wake, not runtime gameplay.

ACCEPTANCE CHECK (the issue's own criteria)
- wait_id: game-dll-build:2026-11-28T21:53:17.699Z — present.
- stage: game_build — present.
- elapsed: 60.274s vs budget_seconds 60.0 — present.
- reason: present but composed of a raw truncated worker-output tail ("379.576,\"build_attempt_id\":..."), i.e. the known reason-field defect tracked on issue-6e08d89b55e3; the wait record is otherwise valid.
- build/run IDs: request_ids ["build-request-10425e839233"]; evidence.build_id "2026-11-28T20:17:44.094847Z" (runtime artifact identity, not the attempt); the real build_attempt_id game-dll-20261128T215317795141Z-eb3629 survives only inside the garbled reason; no run id (none tied to a build wait).
- evidence JSON: present (budget/stage/reason/generation/source_generation/request/stage/started/wait_id).
- reviewer wake exactly once: PASS. In logs/2026-11-28/20261128_213858/dev-loop/events.jsonl the wait_id appears on exactly two lines — one dev-loop.wait.over_budget and one dev-loop.wait.reviewer-wake (wall 2026-11-28T21:54:19.3Z, adapter codex, wake-5ed28f29680c). One issue, one wake for this occurrence.

PINNED ATTEMPT EVIDENCE (.dev/build-timings/game-dll-20261128T215317795141Z-eb3629.json)
- Attempt eb3629 = generation 836, success=true, no_op=false, total_seconds 569.025. Phases: compile 549.062s, link 8.079s, publish 1.555s, object_scan 1.519s, toolchain 0.234s.
- jobs=2; queue_wait_max 511.318s, mean 180.34s. Two dominant TUs engine-tick-ui.cpp 386.728s and engine-tick.cpp 383.937s ran concurrently and consumed nearly the whole wall; next are 49.4 / 43.8 / 43.4s. Under jobs=2 the remaining 13 TUs were serialized behind those two.
- Accepted work: src/mapeditor/map-editor.h (fanout 13) + map-editor.cpp + aim-commands.cpp, comment-only revision bump; 15 TUs compiled, 633 skipped. Note expected 120s -> actual 569.025s, class over-2x, overrun 449.025s.
- Resource: peak host CPU 100.0%, mean 74.77%, minimum free memory 223.9-234.8 MB; a vehicle_freeplay live pair (server 29008 / client 29584) was on the same host.
- Conclusion: the 60s threshold expired ~508s before completion and compile alone was ~9x the budget; this is a real, expected-duration header-fanout rebuild, not a wedged build.

FIELD-ACCURACY DEFECT (distinct from the truncation issue-6e08d89b55e3)
- evidence.generation=835 while the in-flight attempt eb3629 is generation 836 (835 is the prior published gen). evidence.build_id is a runtime artifact identity, not the build attempt. So both "generation" and "build_id" point away from the in-progress attempt, and the attempt identity is recoverable only from the truncated reason. Recommend top-level build_attempt_id + in-flight generation fields.

RECURRENCE (occurrence recorded here; no new issue created)
- Same signature recurred 2026-11-28T22:18:21.582Z, elapsed 60.361s, request build-request-19447321e694, source_generation 16, in-flight attempt game-dll-20261128T221821617689Z-ca2828 (generation 837). The dev-loop auto-minted a separate issue issue-1d82970038df (state=new) and queued its own single reviewer wake (events.jsonl wall 22:19:31.3Z). Per task guidance this recurrence is recorded here instead of creating a duplicate; note that the tooling itself already produced two distinct issues for the same condition.

DUPLICATE-CLUSTER EVIDENCE
- ~35 open issues titled "Wait over budget: game-dll-build at game_build" (through 22:19Z on 2026-11-28), 16 created on 2026-11-28 alone. Cause: devscripts/build_friction.py record_wait_incident dedupes only by exact evidence.wait_id (lines 143-169) and the wait_id embeds each attempt's start time, so every attempt mints a new issue even when stage/reason are identical (docstring lines 145-148 state this explicitly). The _existing(title) helper (line 125) is used only for cold-change findings (line 260), not for waits. This is the issue's own stated risk materializing.

RECOMMENDATION (review-only; claim separately, do not apply here)
1. Budget: replace the flat 60s for game-dll-build with a per-kind/phase budget or progress-based rule (flag only when no new stage event arrives for N s). For header-fanout rebuilds 60s is below the compile phase.
2. Dedup: when a wait recurs for the same kind/stage class (or same build_attempt_id/revision), append an occurrence to one canonical issue using issue_occurrence instead of minting a new one, or cap to one rolling umbrella per day.
3. Evidence schema: add top-level build_attempt_id and in-flight generation; sanitize reason to the last structured stage token rather than a mid-JSON tail (cross-ref issue-6e08d89b55e3).
4. Job policy: eb3629 ran jobs=2 with 511s queue wait. The active user request (ctx-518ef1754631) to make resource-pressure job assignment aggressive targets exactly this; current dev status already shows 11 jobs policy=auto. Re-measure one header-fanout rebuild under the aggressive policy before recalibrating the budget.

Searches performed / cross-links: issue-6e08d89b55e3 (reason truncation), issue-44d82d8626ad (canonical re-review: flat-budget policy, per-attempt minting), issue-1d82970038df (this recurrence), issue-8358938e06c8 (C0-C5 preflight/fail-fast), user ctx-518ef1754631 (aggressive jobs).

CONFIDENCE
- High: acceptance met (one issue + one wake per wait_id) and pinned attempt phase metrics (persisted summary + journal).
- Medium: attribution of the long wall time to jobs=2 plus host pressure — one attempt, concurrent vehicle_freeplay pair, and the matched-prebuild-baseline / host-commit fields were unavailable (resource_sampling.unavailable_fields), so host pressure is not proven as the cause.
