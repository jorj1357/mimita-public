# issue-1a809b41f08c: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-build-friction)

### 2026-11-29T23:24:07.077Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewed by build-wait-reviewer (wake-1eac1cebd6df). Verdict: CONFIRMED build friction (true-positive wait, build eventually succeeded).

WAIT OCCURRENCE (this issue)
- wait_id game-dll-build:2026-11-29T22:54:01.359Z, kind game-dll-build, stage game_build, elapsed 60.077s, budget 60.0s, source_generation 0.
- Underlying attempt: game-dll-20261129T225401369935Z-028661, started_utc 2026-11-29T22:54:01.370Z, completed 23:08:12.676Z, total 851.306s, success=true, generation 910, revision 089355eb4cea4a9c8f3f65fa507959f50954554dfce084dd943d5635c8866dbf.
- Build note 24ef22dd495d: "Retry RPG profile-sync integration from partial generation-909 object cache", header_fanout=185, expected_seconds=900. Postmortem budget class=under (overrun -48.694s).

MEASURED CAUSE (pinned, .dev/build-timings/game-dll-20261129T225401369935Z-028661.*)
- compile 836.448s of 851.306s total; link 6.859s; publish 0.692s; object_scan 2.261s. jobs=2.
- Cache: compiled=53, skipped=605 of 657; the 53 recompiles are driven by network/packets.h fanout (185 headers).
- Slowest TUs are genuinely heavy (not just queue time): src/procedural/infinite-world-runtime.cpp 265.068s, src/physics/physics-mini.cpp 222.735s, src/procedural/procedural-world.cpp 177.825s, src/ragdoll/ragdoll-commands.cpp 162.724s.
- Per-TU queue wait max 818.305s, mean 503.832s: the 2-job pool was contended for most of the run, but this attempt did NOT starve to timeout (unlike the prior 22:25 attempt c849 that hit the 1080s timeout).
- Resource (direct): mean host CPU 82.723%, peak 100.0%, minimum available memory 239,304,704 bytes (~228 MiB). Concurrent competing load inferred; not isolated by this sample.

INTERPRETATION (direct vs inference)
- Direct: total 851s > 60s; compile dominated; 53 fanout TUs at 2 jobs; host near saturation.
- Inference: the 60s wait is an early, correct indicator of a large fan-out incremental rebuild, not record noise. Root work is the 185-header fanout and 2-job contention, i.e. same umbrella as issue-af918e14ab2f / issue-136d4553ff92.

RECORD/ACCEPTANCE CHECK
- wait_id, stage, elapsed, budget, source_generation, request_ids are present; readiness ready=true, missing=[]. OK.
- Reviewer wake queued exactly once: .dev/agent-wake/requests/wake-1eac1cebd6df.json + one wake.queued event in .dev/agent-wake/events.jsonl (retried codex->opencode under the same id; not a duplicate wake). OK.
- DEFECT (already tracked, not re-filed): evidence.reason is a truncated JSON tail, not a human reason. Root dev-loop.py:3130 [-240:] and :3915 verbatim store. Already reported with the same gen-910 example in issue-136d4553ff92 (23:04:09Z); do not duplicate there.
- EVIDENCE GAP: the dev-loop.wait.over_budget runtime event for this exact wait_id is not in retained journals (nearest retained dev-loop journals are 20261129_213821, holding the 21:45 wait, and 20261129_230828 starting 23:08). Missing journal sample = unknown, not zero; wake record and build-timings remain.

RECURRENCE
- Duplicate "Wait over budget: game-dll-build at game_build" issues continue because build_friction.py keys uniqueness on wait_id (new build start => new issue). Siblings include issue-c849020d1a36 (22:25), issue-0343583a60f8 (22:15), issue-b20b6d6005eb (21:45). This occurrence is appended here, not re-created.

RECOMMENDATION (not self-approved)
- Track under umbrella issue-af918e14ab2f / issue-136d4553ff92 / issue-d220df93f7cb rather than a per-attempt fix. Smallest next checks: (1) split/reduce the 185-header fanout so profile-only edits do not recompile 53 TUs; (2) confirm whether jobs=2 is the intended cap under host saturation; (3) after the reason-truncation fix lands, verify a fresh wait issue carries a readable reason.
- No source edited or claimed by me. Resource gap_key build-resource-sampling:game-dll-20261129T225401369935Z-028661 is already covered by the 22:59 sample in issue-af918e14ab2f; recorded once there. Unknowns: which concurrent process/build owned the remaining host capacity, and the exact live MiMITA mode/workload during the build.

## Occurrence

### 2026-11-29T23:25:22.990Z — build-wait-reviewer

Recurrence confirmed: another duplicate 'Wait over budget: game-dll-build at game_build' occurrence for the same stage, not a new defect. Sibling wait issues include issue-c849020d1a36 (22:25, gen 909, timed out at 1080s), issue-0343583a60f8 (22:15), and issue-b20b6d6005eb (21:45, gen 905). build_friction.py keys uniqueness on wait_id, so each fresh build start mints a new issue. Track under umbrella issue-af918e14ab2f (185-source packet header rebuild) and issue-136d4553ff92 (per-stage build latency), not per-attempt. This occurrence is appended to the existing issue rather than creating another.

Evidence: {"build_attempt_id": "game-dll-20261129T225401369935Z-028661", "generation": 910, "recurrence_siblings": ["issue-c849020d1a36", "issue-0343583a60f8", "issue-b20b6d6005eb"], "reviewer_wake_id": "wake-1eac1cebd6df", "umbrella_issues": ["issue-af918e14ab2f", "issue-136d4553ff92", "issue-d220df93f7cb"], "wait_id": "game-dll-build:2026-11-29T22:54:01.359Z"}
