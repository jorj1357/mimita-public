# issue-a5ce736b9b06: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-real-build-completed-evidence-defects-tracked)

### 2026-12-03T22:16:34.998Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Build-wait review (read-only). Wait game-dll-build:2026-12-03T22:00:42.466Z, stage game_build, elapsed 60.271s vs 60.0s budget, request build-request-360aa6576506.

OBSERVED FACTS
- Waited-on attempt game-dll-20261203T220042478746Z-32b4cd started 22:00:42.478Z and published generation 1007 successfully at 22:01:52.990Z (success=true, total 70.512s). The wait fired while the build was still compiling/linking and it finished 10.5s later. Real progressing build, not a stalled/hung build.
- Compile 52.939s = two TUs serialized: generated module-identity-provider.cpp 30.701s plus src/npc/recast-navigation.cpp 21.769s. recast-navigation was recompiled due to cache_invalidation reason = missing or invalid dependency file (the post-bad871 cache self-repair retry); changed_sources=[] so this was not a source change.
- Dominant measured cause of crossing 60s: memory-aware jobs throttled compile capacity 10 to 1 at 22:00:54 (available_ram_mb=5641.3, reason=memory_aware_jobs) and it stayed at 1 for the whole attempt, so the two 22-31s compiles ran serially instead of in parallel. Resource: peak host CPU 99.23%, mean 83.82%, minimum free memory 4970.8 MB. This matches the existing resource-pressure class (issue-2a5c5da53565) and the flat-60s false-positive class (issue-7d3dcfd7433b).
- Link 3.578s, object scan 2.917s, publish 1.392s; those stages are not the cause.
- Postmortem budget class over-5x (derived 8s for changed_sources=0, overrun 62.5s) is misleading here because the derived budget ignores the 2 cache-invalidation compiles. Not the wait trigger, but a build-explainability expectation gap.
- why_missing=true for this attempt is expected, not a defect: note f53d2b818f66 was queued at 22:01:33 (after this attempt started at 22:00:42) and was consumed by the next attempt game-dll-20261203T220707575424Z-de96d1. It was not the cause.

ACCEPTANCE CHECK (issue-a5ce736b9b06)
- wait_id, stage, elapsed, request id, evidence: present.
- Reviewer wake: queued exactly once (wake-ff6ad65e4f19, wake.queued at 22:01:43.270Z). The one-reviewer-wake-queued-once acceptance is met.
- Known evidence-quality defect, already tracked in issue-6e08d89b55e3 (occurrence appended there): evidence.reason is a mid-JSON worker tail, and evidence.build_id is the stale 2026-12-03T21:14:40.778409Z (vs attempt -32b4cd). generation 1007 is correct this time.
- Journal availability gap (unknown, not zero): the exact dev-loop.wait.over_budget row for this wait_id is not on disk - session 20261203_215753 ends 22:00:54.263Z and the next session 20261203_220224 begins 22:02:24, so the row fell in a dev-loop restart gap. The wait is corroborated by coord.issue.opened at 22:01:42.811Z and wake.queued at 22:01:43.270Z, plus the surviving .dev/build-timings/game-dll-20261203T220042478746Z-32b4cd.json.

DISPATCH LATENCY (separate, already tracked in issue-84c584957e65; occurrence appended there)
- wake queued 22:01:43.270Z; codex primary claimed/launched 22:01:57.241/22:01:57.302Z then delivered nothing; wake.retry to opencode 22:06:37.973Z; opencode claimed/launched 22:08:09.252/22:08:09.283Z (about 6m26s queue-to-launch). Acceptance only requires queue-once, so this is not this issue failure.

VERDICT: valid wait on a real, memory-throttled incremental build that published successfully; no hang. The reason/build_id defects and late fallback dispatch are already-tracked issues, not new ones. No source edit, build, run, or fix claimed. Suggested next check for the owner: schedule game-DLL builds when fewer concurrent heavy test/build tasks hold memory, or make the 60s flat budget account for jobs=1 memory throttling (existing umbrella issue-7d3dcfd7433b).
