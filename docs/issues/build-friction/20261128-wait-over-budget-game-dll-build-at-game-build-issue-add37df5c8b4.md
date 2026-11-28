# issue-add37df5c8b4: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Context

### 2026-11-28T21:42:25.425Z — build-wait-reviewer

related_build: game-dll-20261128T212502053121Z-695183

## Review (confirmed-real-build-wait-not-stalled)

### 2026-11-28T21:42:39.016Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewed by build-wait-reviewer (wake-39bc368f3e0d) against dev-loop run 20261128_210930. No source edit; no claim; no code fix made.

VERDICT: confirmed real long build, not a stalled/hung build. The wait fired at 60.365s/60.0s while the in-flight attempt was actively compiling and it finished successfully at 115.70s. The issue record, the wake, and both required dev-loop wait events exist; the defects are field quality/attribution, not a lost wait.

OBSERVED FACTS
- wait_id game-dll-build:2026-11-28T21:25:01.984Z; stage game_build; elapsed 60.365s; budget 60.0s; source_generation 11; request build-request-0b75c3a2869b.
- Actual in-flight attempt: game-dll-20261128T212502053121Z-695183, target generation 834, revision 52e6e55fcf0e51de628e9d8b18c55b7b9f70931aac0c1ba196bb94b2f0c86943. related_build on this issue set to that attempt (the wait evidence build_id was stale; see gap 2).
- Journal logs/2026-11-28/20261128_210930/dev-loop/events.jsonl: line 242 dev-loop.wait.over_budget present (wall 2026-11-28T21:26:03.552Z, created=true); line 241 dev-loop.wait.reviewer-wake present (wall 21:26:03.551Z). The dev-loop-journal half of the proof expectation is present.
- Build outcome: dev-loop.game-build.result status=ok, generation 834, compiled 9, skipped 638, compile 105.79s, link 2.685s, worker_total 111.418s; game-generation.ready duration_seconds=115.696 (journal lines 257/259).
- Workload: changed source src/physics/physical-entity.cpp plus changed header src/utils/thread-name.h forced 7 TUs to recompile ("dependency newer than object: ...\src\utils\thread-name.h") and physical-entity.cpp had a missing depfile. jobs=1. Per-TU queue wait max 95.591s (mean 44.318s). Slowest TU src/audio/audio.cpp 20.202s.
- Resource sample (114 samples @1s): mean host CPU 71.67%, peak 100%, minimum free memory 1246.4 MB.
- Postmortem: why_missing=true (no --why build note) and header_fanout=null (thread-name.h fanout not recorded).
- Reviewer wake: exactly ONE wake request for this issue, wake-39bc368f3e0d, created 2026-11-28T21:26:02.693Z. Codex claimed/launched 21:26:03.432/21:26:03.455 then failed (gpt-6-luna model_not_found); wake.retry to opencode 21:34:05.871; opencode claimed/launched 21:38:22.966/21:38:22.986. Queue-to-final-launch ~740s (~12m20s).

GAPS / FIRST DIVERGENCE (reported to owners; not fixed here)
1. evidence.reason is unreadable: it is the last 240 chars of a [GAME_FILE] worker row ("0685.056,\"build_attempt_id\":\"game-dll-20261128T212502053121Z-695183\",...\"record_overhead_ms\":4.869"), not a stage summary. Source: dev-loop.py _record_game_build_output sets game_build_detail=line.rstrip()[-240:] (~:3160), read at check_wait_budget reason=self.game_build_detail (~:3912). Owner issue-6e08d89b55e3 (occurrence appended).
2. Wait evidence carries stale build identity: build_id=2026-11-28T20:17:44.094847Z (last published build) and generation=833, while the in-flight attempt is generation 834. Source: check_wait_budget still uses self.latest_build (~:3916) and self.game_build_generation (~:3917); the latter is assigned only on completion, and build_attempt_id is not a first-class field. Owner issue-9a4503f6ed68 (occurrence appended).
3. Journal reviewer-wake record is misattributed: the dev-loop.wait.reviewer-wake for this wait_id embeds wake-8269b9dce7da (issue-review-sweeper / issue-1b08300935ae), not the wait's own wake-39bc368f3e0d. Cause: build_friction.wake_reviewer runs "agent-wake.py run --once" (build_friction.py:244-246) which drains any pending request and returns that drain result as launch_result. The queue invariant held (exactly one wake); only the event attribution is wrong. Owner issue-84c584957e65 (occurrence appended).

ACCEPTANCE STATUS
- wait_id/stage/elapsed/evidence: present.
- reason: present but unreadable (gap 1).
- build/run IDs: build_id present but stale; corrected via related_build; gap 2.
- reviewer wake queued exactly once: yes (wake-39bc368f3e0d); journal record misattributed (gap 3).
- dev-loop wait events: present (over_budget + reviewer-wake).

CONTRARY EVIDENCE / UNCERTAINTY
- The build was healthy and progressing at the 60s trigger, so the flat 60s budget fired on a normal header-change rebuild; it is a real wait, not a hang. Recommendation already tracked: stall/progress-based or stage-aware budget plus kind+stage aggregation.
- Admission ran with admission_mode=warn and admission_error="psutil unavailable", so it could not pre-check CPU/memory before starting.

NEXT DISCRIMINATING CHECK (owner)
Add --why and --header-fanout (thread-name.h) to the build note, then on the next over-budget wait join wait_id -> issue -> wake.queued and confirm (a) reason is human-readable, (b) evidence carries the in-flight build_attempt_id/generation, and (c) the reviewer-wake event embeds the wake whose queue row names this issue.
