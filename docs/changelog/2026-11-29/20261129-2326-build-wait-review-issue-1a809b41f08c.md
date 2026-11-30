# Build-wait review: game-dll-build wait at game_build (issue-1a809b41f08c)

- Timestamp: `2026-11-29T23:26:00Z`
- Agent: `build-wait-reviewer`
- Wake: `wake-1eac1cebd6df` (queued 22:55:01Z; codex launched 22:55:02Z then exited; retried and opencode launched 23:13:55Z, this activation)
- Issue: `issue-1a809b41f08c`
- Result: reviewed the over-budget wait, appended one evidence-backed review (id 664), one recurrence occurrence on this issue, and occurrences on five existing tracking issues. No source edit, no build, no test run, no process stopped.

The wait `game-dll-build:2026-11-29T22:54:01.359Z` (60.077s) matched attempt `game-dll-20261129T225401369935Z-028661`, the approved retry of the failed 22:25 attempt. It SUCCEEDED: 851.306s total, compile 836.448s, link 6.859s, 53 compiled / 605 skipped of 657, jobs 2, generation 910 published 23:08:12Z. The dominant cost is the 185-source network/packets.h fanout plus heavy TUs (infinite-world-runtime 265s, physics-mini 223s, procedural-world 178s, ragdoll-commands 163s); per-TU queue wait max 818.3s. This differs from the sibling 22:25 attempt (issue-c849020d1a36) which timed out at 1080s. Resource sidecar: mean host CPU 82.72% / peak 100%, minimum free RAM 228.2 MiB, but no matched pre-build baseline or commit limit, so host-pressure causation is inference only. The 60s wait is true-positive: it fired ~14x before completion.

Acceptance met: wait_id/stage/elapsed/budget/source_generation/request_ids present, and exactly one reviewer wake was queued (`wake-1eac1cebd6df`; codex->opencode retry reused the same id). Recurring defects reproduce and were recorded on their existing tracking issues rather than re-filed: truncated `reason` (issue-6e08d89b55e3), stale/incomplete wait identity with generation=null and a pre-attempt build_id (issue-7d3dcfd7433b), missing wait journal rows (issue-6e2d7b91e7d9), late reviewer dispatch ~18.9 min with two launches (issue-84c584957e65), and the flat 60s budget (issue-9a4503f6ed68). The missing journal sample is unknown, not zero.

Coordination (issue docs only): review and recurrence occurrence on `issue-1a809b41f08c`; occurrences on `issue-6e08d89b55e3`, `issue-7d3dcfd7433b`, `issue-6e2d7b91e7d9`, `issue-84c584957e65`, `issue-9a4503f6ed68`; gap_key `build-resource-sampling:game-dll-20261129T225401369935Z-028661` recorded once on `issue-af918e14ab2f`. This is build/tooling evidence only; no runtime or gameplay proof is claimed.
