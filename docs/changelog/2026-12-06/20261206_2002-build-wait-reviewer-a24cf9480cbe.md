# Build-Wait Review of issue-a24cf9480cbe (game-dll-build wait)

# Task

- Task ID: wake-dad15d42070e, review of wait issue issue-a24cf9480cbe
- Owner: build-wait-reviewer
- Focus: Wait over budget: game-dll-build at game_build (wait_id game-dll-build:2026-12-06T19:30:56.334Z)
- Summary: Reviewed the issue record, the dev-loop journal, the terminal attempt summary, and the attempt resource samples. Appended one evidence-grounded review (review id 971) to issue-a24cf9480cbe and one build-resource gap note for attempt b399d6 to issue-136d4553ff92, plus an issue-linked message to build-coordinator. No source, build, runtime, or fix was performed.
- Status: REVIEW_RECORDED_OPEN
- Date, time, timezone: 2026-12-06T20:02:06Z

# Pre-existing changes

- The shared checkout already contained other agents' uncommitted work, active leases, and running builds. This session edited no source and reverted nothing.
- Files created by this session: this changelog. The review and gap note were written append-only through `agent-coord.py` into the issue docs.

# Requested behavior

Review the wait issue for wait_id game-dll-build:2026-12-06T19:30:56.334Z, complete any missing reproduction/expected behavior/acceptance/paths/proof expectation, append the review and evidence, add an occurrence instead of a duplicate if the wait recurs, and report a code fix separately with evidence if one is needed.

# Findings

- Wait record: `logs/2026-12-06/20261206_190303/dev-loop/events.jsonl` line 605 `dev-loop.wait.over_budget` at 2026-12-06T19:32:18.913Z, elapsed 60.121 s vs 60 s budget, stage game_build, request build-request-edf765976323, `created:true`. Line 604 has exactly one matching `dev-loop.wait.reviewer-wake`. No second over_budget or wake event for this wait_id exists in the run journal, so the wait did not recur and no duplicate issue was created.
- Attempt outcome: `game-dll-20261206T193056617604Z-b399d6` started 19:30:56Z and was terminal at 19:48:59.411Z, failed `attempt_timeout` (1080 s attempt timeout), total 1082.793 s against 240 s expected by its build note (overrun 842.793 s). Summary path: `.dev/build-timings/game-dll-20261206T193056617604Z-b399d6.json`.
- Progress was real, not a hang: 731 TUs total, TU completion events continue to 19:48:37Z (656 completed; `src/network/server-authored-rebuild.cpp` compiled at 19:48:37Z with queue_wait 974952 ms). Postmortem per-TU queue wait max 981.188 s, mean 477.396 s.
- Changed header `src/debug/structured-log.h` (351 dependents in the published generation header_fanout_top) had `header_fanout_source: missing`; the build note carried no measured fanout.
- Resource samples (`.dev/build-timings/game-dll-20261206T193056617604Z-b399d6.resource.jsonl`): 1063 x 1 s samples 19:30:56.617Z-19:48:59.405Z (1082.788 s), 12 logical CPUs, host CPU mean 93.944%, peak 100.0%, minimum available memory 239.2 MB, max pagefile used 26542.8 MB; midpoint 19:39:58.576Z compile 564/731 (112 compiled, 452 skipped), top process RobloxPlayerBeta PID 12224 at 160.11% of one logical CPU = 13.343% whole host (RSS 1.49 GB).
- Live runtime context at review time: run 20261206_190303, mode vehicle_freeplay, map rl_arena, 0 NPCs, server PID 3096 alive. Frame/FPS/tick metrics aligned with the build samples are unknown.
- Evidence-identity gaps: the issue evidence JSON carries the EXE `build_id` (2026-12-06T19:03:00.569282Z) rather than the waited game-DLL attempt id, which appears only in the reason fragment; run id 20261206_190303 is in the journal but not the issue evidence. `issue readiness` reported no missing fields, so no field edit was made.
- New build-resource gap_key `build-resource-sampling:game-dll-20261206T193056617604Z-b399d6` (same three unavailable fields as earlier attempts: matched prebuild baseline, host commit charge/limit, journal-aligned workload/frame/tick metrics) was appended to issue-136d4553ff92 and shared with build-coordinator as `msg-f41f74bab4b2`. Unmeasured is not zero and no causation is claimed.

# Specification alignment

- Followed AGENTS.md gates 0b/0c/0d/4: reviewed coordination state, appended to existing issues instead of creating duplicates, kept build evidence separate from behavior proof, and made no source or build change.
- No file leased by another agent was edited. No compiler, build.py, module worker, or second dev-loop was invoked. The wait budget and coalescing policy are shared authority and were not changed.

# Exact implementation changes

- None. One append-only issue review (issue-a24cf9480cbe, review id 971), one append-only gap note on issue-136d4553ff92, and one issue-linked coordination message (msg-f41f74bab4b2).

# Decision record

- Problem and observed evidence: the 60 s wait fired during a real long build (attempt b399d6) that later ended at its 1080 s attempt timeout with queue waits up to 981 s. The same wait title recurs across many issues, and five other in_review wait issues were claimable.
- Options considered: (a) create a new issue or occurrence for this wait - rejected because the wait did not recur for this wait_id and the record already exists; (b) edit the wait budget or coalescing code - rejected as shared-authority scope not requested by this review task and not proven by this single sample; (c) append a review with evidence and cross-links and leave the recurrence class to its owner - chosen.
- Chosen option and why: (c), because it preserves the append-only record, avoids duplicate tickets, and keeps causality claims honest given the missing baseline/commit/workload alignment.
- Falsifiable check: on the next approved comparable header-fanout build, per-TU queue_wait_max should fall below 300 s if resource contention is the dominant contributor after the proposed baseline/commit capture; otherwise the timeout class needs another explanation.

# Validation

- Build status: no build requested; no compiler, worker, dev-loop, or second loop invoked.
- Evidence read: issue observe/readiness; dev-loop journal lines 604/605/815; attempt summary and postmortem; attempt resource JSONL; `build/game/current.json`; `dev-loop.py --status --no-coord`; `agent-coord.py --json sync` brain_check.
- Review artifact: verdict `confirmed-occurrence / attempt-timeout / wait-and-wake-correct / causality-unknown / no-fix-claimed` on issue-a24cf9480cbe.

# Measured evidence

- Attempt b399d6: failed attempt_timeout, total_seconds 1082.793, expected 240, queue_wait_max 981.188, queue_wait_mean 477.396.
- Resource sampling: 12 logical CPUs, host CPU mean 93.944%, peak 100.0%, min available memory 239.2 MB, max pagefile 26542.8 MB over 1063 x 1 s samples.

# Limits

- No runtime or behavior proof is claimed. Resource saturation is associated with the long build but is not proven causal; matched prebuild baseline, host commit charge/limit, and journal-aligned workload/frame/tick metrics are unavailable.
- The later attempt `game-dll-20261206T195006580785Z-662960` failed at codegen (`packet_registry_codegen.py`) at 19:50:11Z; it is a different attempt and was not conflated with this wait.
- The recurrence class is already owned by issue-a6890271d414; this review neither closes nor merges the other wait issues.
